import sys, pcbnew

src, dst = sys.argv[1], sys.argv[2]
DRILL = float(sys.argv[3]) if len(sys.argv) > 3 else 1.0
PAD = float(sys.argv[4]) if len(sys.argv) > 4 else 2.0
WIREPAD = 2.0
MM = pcbnew.FromMM
V = lambda x, y: pcbnew.VECTOR2I(MM(x), MM(y))

b = pcbnew.LoadBoard(src)
bcu = pcbnew.LSET(); bcu.AddLayer(pcbnew.B_Cu); bcu.AddLayer(pcbnew.B_Mask)

refs = {"ESP32C3SUPERMINI": ("U1", "ESP32-C3 SuperMini"), "module_mpu6050": ("U2", "MPU6050"),
        "GC9A01_Round_1.28in_7pin": ("U3", "GC9A01"), "R_Axial_DIN0309_L9.0mm_D3.2mm_P12.70mm_Horizontal": ("R1", "1k")}
for fp in b.GetFootprints():
    name = str(fp.GetFPID().GetLibItemName())
    for k, (r, v) in refs.items():
        if name.startswith(k) or k in name:
            fp.SetReference(r); fp.SetValue(v)
    for p in fp.Pads():
        if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
            p.SetSize(p.GetDrillSize())
            continue
        p.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
        p.SetSize(pcbnew.VECTOR2I(MM(PAD), MM(PAD)))
        p.SetDrillSize(pcbnew.VECTOR2I(MM(DRILL), MM(DRILL)))
        p.SetLayerSet(bcu)
        if p.GetNumber() == "1" and fp.GetReference() in ("U3",):
            p.SetShape(pcbnew.PAD_SHAPE_RECT)

for d in list(b.GetDrawings()):
    if d.GetLayer() in (pcbnew.F_Cu, pcbnew.B_Cu):
        d.SetLayer(pcbnew.F_SilkS)

vias = []
for t in list(b.GetTracks()):
    if t.GetClass() == "PCB_VIA":
        vias.append((pcbnew.ToMM(t.GetPosition().x), pcbnew.ToMM(t.GetPosition().y)))
        b.Delete(t)
    elif t.GetWidth() < MM(0.8):
        b.Delete(t)
    else:
        t.SetLayer(pcbnew.B_Cu)

def connector(ref, val, pts, names):
    fp = pcbnew.FOOTPRINT(b)
    fp.SetReference(ref); fp.SetValue(val)
    fp.SetPosition(V(*pts[0]))
    b.Add(fp)
    for (x, y), n in zip(pts, names):
        p = pcbnew.PAD(fp)
        p.SetAttribute(pcbnew.PAD_ATTRIB_PTH)
        p.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
        p.SetSize(pcbnew.VECTOR2I(MM(WIREPAD), MM(WIREPAD)))
        p.SetDrillSize(pcbnew.VECTOR2I(MM(DRILL), MM(DRILL)))
        p.SetLayerSet(bcu)
        p.SetNumber(n)
        fp.Add(p)
        p.SetPosition(V(x, y))
    fp.Reference().SetVisible(False)
    fp.Value().SetVisible(False)
    for (x, y), n in zip(pts, names):
        t = pcbnew.PCB_TEXT(b)
        t.SetText(n); t.SetLayer(pcbnew.F_SilkS); t.SetPosition(V(x, y - 2.2))
        t.SetTextSize(pcbnew.VECTOR2I(MM(0.8), MM(0.8)))
        b.Add(t)
    return fp

vd = {(round(x, 1), round(y, 1)): (x, y) for x, y in vias}
def via(x, y):
    return vd[(x, y)]
connector("J1", "Bateria", [via(55.8, 17.7), via(55.7, 20.2)], ["+", "-"])
connector("J2", "Dedos", [via(23.0, 14.5), via(25.5, 14.5), via(62.5, 15.0), via(66.0, 15.0)], ["A", "B", "C", "D"])

# thumb wire pad next to R1 pin 1 (18.5, 14.15)
P = (18.5, 9.9)
connector("J3", "Pulgar", [P], ["P"])
tr = pcbnew.PCB_TRACK(b)
tr.SetStart(V(18.5, 14.15)); tr.SetEnd(V(*P)); tr.SetWidth(MM(0.8)); tr.SetLayer(pcbnew.B_Cu)
b.Add(tr)

ds = b.GetDesignSettings()
ds.SetCopperLayerCount(2)
b.Save(dst)
print("saved", dst, "vias->pads:", len(vias))
