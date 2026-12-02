import sys, json, pcbnew

brd = pcbnew.LoadBoard(sys.argv[1])
out = {"F": [], "B": [], "holes": [], "edge": [], "pads": []}
mm = pcbnew.ToMM

def polys(item, layer):
    ps = pcbnew.SHAPE_POLY_SET()
    item.TransformShapeToPolygon(ps, layer, 0, pcbnew.FromMM(0.005), pcbnew.ERROR_INSIDE)
    res = []
    for i in range(ps.OutlineCount()):
        o = ps.Outline(i)
        ring = [[mm(o.CPoint(j).x), mm(o.CPoint(j).y)] for j in range(o.PointCount())]
        holes = []
        for h in range(ps.HoleCount(i)):
            hh = ps.Hole(i, h)
            holes.append([[mm(hh.CPoint(j).x), mm(hh.CPoint(j).y)] for j in range(hh.PointCount())])
        res.append([ring, holes])
    return res

for lname, lid in (("F", pcbnew.F_Cu), ("B", pcbnew.B_Cu)):
    for t in brd.GetTracks():
        if t.IsOnLayer(lid):
            out[lname] += polys(t, lid)
    for fp in brd.GetFootprints():
        for p in fp.Pads():
            if p.IsOnLayer(lid) and p.GetAttribute() != pcbnew.PAD_ATTRIB_NPTH:
                out[lname] += polys(p, lid)
    for d in brd.GetDrawings():
        if d.GetLayer() == lid:
            out[lname] += polys(d, lid)

for fp in brd.GetFootprints():
    for p in fp.Pads():
        pos = p.GetPosition()
        if p.GetDrillSizeX() > 0:
            out["holes"].append([mm(pos.x), mm(pos.y), mm(p.GetDrillSizeX())])
        out["pads"].append([str(fp.GetFPID().GetLibItemName())[:5], p.GetNumber(), mm(pos.x), mm(pos.y), p.GetNetname()])
for t in brd.GetTracks():
    if t.GetClass() == "PCB_VIA":
        pos = t.GetPosition()
        out["holes"].append([mm(pos.x), mm(pos.y), mm(t.GetDrillValue())])

for d in brd.GetDrawings():
    if d.GetLayer() == pcbnew.Edge_Cuts:
        out["edge"].append([mm(d.GetStart().x), mm(d.GetStart().y), mm(d.GetEnd().x), mm(d.GetEnd().y)])

json.dump(out, open(sys.argv[2], "w"))
print("ok", {k: len(v) for k, v in out.items()})
