import json, math, argparse, os
from shapely.geometry import Polygon, MultiPolygon
from shapely.ops import unary_union

ap = argparse.ArgumentParser()
ap.add_argument("geo"); ap.add_argument("outdir")
ap.add_argument("--angle", type=float, default=60, help="angulo de la fresa en V")
ap.add_argument("--tip", type=float, default=0.2, help="ancho de la punta")
ap.add_argument("--iso-depth", type=float, default=0.10)
ap.add_argument("--iso-passes", type=int, default=2)
ap.add_argument("--iso-feed", type=float, default=100)
ap.add_argument("--mark-depth", type=float, default=0.4)
ap.add_argument("--drill", type=float, default=1.0, help="broca recta opcional para 2b")
ap.add_argument("--drill-depth", type=float, default=1.9)
ap.add_argument("--cut-depth", type=float, default=1.9)
ap.add_argument("--cut-step", type=float, default=0.3)
ap.add_argument("--cut-feed", type=float, default=120)
ap.add_argument("--tab-width", type=float, default=3.0)
ap.add_argument("--tab-height", type=float, default=0.6)
ap.add_argument("--plunge", type=float, default=30)
ap.add_argument("--safe", type=float, default=3.0)
ap.add_argument("--rpm", type=int, default=12000)
ap.add_argument("--margin", type=float, default=4.0)
a = ap.parse_args()

TAN = math.tan(math.radians(a.angle / 2))
def vwidth(z):
    return a.tip + 2 * z * TAN
ISO_W = vwidth(a.iso_depth)

d = json.load(open(a.geo))
ex = [v for e in d["edge"] for v in (e[0], e[2])]
ey = [v for e in d["edge"] for v in (e[1], e[3])]
XMIN, XMAX, YMIN, YMAX = min(ex), max(ex), min(ey), max(ey)
W, H = XMAX - XMIN, YMAX - YMIN
M = a.margin

def T(x, y):
    return XMAX - x + M, YMAX - y + M

def f(v):
    return f"{v:.4f}".rstrip("0").rstrip(".") if abs(v) > 1e-9 else "0"

def header(name, desc):
    return ["%", f"({name})", f"({desc})",
            f"(Placa {f(W)} x {f(H)} mm. Placa virgen minima {f(W + 2 * M)} x {f(H + 2 * M)} mm)",
            "(X0 Y0 = esquina inferior izquierda de la placa virgen, cobre hacia arriba. Z0 = superficie del cobre)",
            "G21 G90 G17 G94", f"G0 Z{f(a.safe)}", f"M3 S{a.rpm}", "G4 P2"]

def footer():
    return [f"G0 Z{f(a.safe + 10)}", "M5", "G0 X0 Y0", "M30", "%"]

def order(items, key):
    rest = items[:]; out = []; cur = (0, 0)
    while rest:
        i = min(range(len(rest)), key=lambda k: math.dist(cur, key(rest[k])))
        it = rest.pop(i); out.append(it); cur = key(it)
    return out

def write(fn, lines):
    with open(os.path.join(a.outdir, fn), "w", newline="\r\n") as fh:
        fh.write("\n".join(lines) + "\n")

for fn in os.listdir(a.outdir):
    if fn.endswith(".nc"):
        os.remove(os.path.join(a.outdir, fn))

# 0 prueba de profundidad: 4 lineas de 10 mm a distintas Z
L = header("0_prueba_profundidad.nc", "Prueba en un pedazo de placa sobrante: 4 lineas de 10 mm a Z -0.05 -0.08 -0.11 -0.14")
for i, z in enumerate((0.05, 0.08, 0.11, 0.14)):
    y = 3 + i * 3
    L += [f"G0 X3 Y{f(y)}", f"G1 Z{f(-z)} F{f(a.plunge)}", f"G1 X13 F{f(a.iso_feed)}", f"G0 Z{f(a.safe)}"]
write("0_prueba_profundidad.nc", L + footer())

# 1 aislamiento
copper = unary_union([Polygon([T(*p) for p in r], [[T(*p) for p in h] for h in hs]).buffer(0) for r, hs in d["B"]])
rings = []
for k in range(a.iso_passes):
    off = ISO_W / 2 + k * ISO_W * 0.7
    g = copper.buffer(off, quad_segs=16).simplify(0.01)
    for p in (g.geoms if isinstance(g, MultiPolygon) else [g]):
        for r in [p.exterior] + list(p.interiors):
            rings.append(list(r.coords))
rings = order(rings, key=lambda r: r[0])
L = header("1_aislamiento.nc", f"Aislamiento con fresa en V {f(a.angle)} grados, Z -{f(a.iso_depth)} mm, ancho de corte aprox {f(ISO_W)} mm, {a.iso_passes} pasadas")
for r in rings:
    L += [f"G0 X{f(r[0][0])} Y{f(r[0][1])}", f"G1 Z{f(-a.iso_depth)} F{f(a.plunge)}",
          f"G1 X{f(r[1][0])} Y{f(r[1][1])} F{f(a.iso_feed)}"]
    L += [f"X{f(x)} Y{f(y)}" for x, y in r[2:]]
    L.append(f"G0 Z{f(a.safe)}")
write("1_aislamiento.nc", L + footer())

# 2 marcado de agujeros con la V, y 2b taladrado opcional con broca recta
holes = order([(*T(x, y), dia) for x, y, dia in d["holes"]], key=lambda h: h[:2])
L = header("2_marcado_agujeros.nc", f"Marca el centro de cada agujero con la fresa en V, Z -{f(a.mark_depth)} mm (cono de aprox {f(vwidth(a.mark_depth))} mm)")
for x, y, dia in holes:
    if dia > 1.5:
        rr = (dia - a.tip) / 2
        L += [f"(agujero M2 de {f(dia)} mm: se corta completo en circulo)", f"G0 X{f(x + rr)} Y{f(y)}", "G0 Z0.5"]
        z = 0
        while z > -a.cut_depth + 1e-6:
            z = max(z - a.cut_step, -a.cut_depth)
            L += [f"G1 Z{f(z)} F{f(a.plunge)}", f"G2 X{f(x + rr)} Y{f(y)} I{f(-rr)} J0 F{f(a.iso_feed)}"]
        L.append(f"G0 Z{f(a.safe)}")
    else:
        L += [f"G0 X{f(x)} Y{f(y)}", "G0 Z0.5", f"G1 Z{f(-a.mark_depth)} F{f(a.plunge)}", f"G0 Z{f(a.safe)}"]
write("2_marcado_agujeros.nc", L + footer())

L = header("2b_taladrado_broca_recta_OPCIONAL.nc", f"Solo si consigues una broca recta de {f(a.drill)} mm. Mismo X0 Y0, rehacer Z0")
for x, y, dia in holes:
    if dia > 1.5:
        continue
    L += [f"G0 X{f(x)} Y{f(y)}", "G0 Z0.5"]
    z = 0
    while z > -a.drill_depth + 1e-6:
        z = max(z - 0.6, -a.drill_depth)
        L += [f"G1 Z{f(z)} F{f(a.plunge)}", "G0 Z0.5"]
    L.append(f"G0 Z{f(a.safe)}")
write("2b_taladrado_broca_recta_OPCIONAL.nc", L + footer())

# 3 contorno con la V, linea central sobre el borde de la placa
o = a.tip / 2
pts = [(M - o, M - o), (M + W + o, M - o), (M + W + o, M + H + o), (M - o, M + H + o), (M - o, M - o)]
def segs():
    out = []
    for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
        ln = math.dist((x1, y1), (x2, y2)); half = (a.tab_width + vwidth(a.cut_depth)) / 2 / ln
        p1 = (x1 + (x2 - x1) * (0.5 - half), y1 + (y2 - y1) * (0.5 - half))
        p2 = (x1 + (x2 - x1) * (0.5 + half), y1 + (y2 - y1) * (0.5 + half))
        out += [(p1, False), (p2, True), ((x2, y2), False)]
    return out
L = header("3_contorno.nc", f"Contorno con la fresa en V, Z -{f(a.cut_depth)} mm en pasos de {f(a.cut_step)} mm, 4 pestanas")
L += [f"G0 X{f(pts[0][0])} Y{f(pts[0][1])}", "G0 Z0.5"]
z = 0; ztab = -a.cut_depth + a.tab_height
while z > -a.cut_depth + 1e-6:
    z = max(z - a.cut_step, -a.cut_depth)
    L.append(f"G1 Z{f(z)} F{f(a.plunge)}")
    for (x, y), tab in segs():
        if z < ztab and tab:
            L += [f"G1 Z{f(ztab)} F{f(a.plunge)}", f"G1 X{f(x)} Y{f(y)} F{f(a.cut_feed)}", f"G1 Z{f(z)} F{f(a.plunge)}"]
        else:
            L.append(f"G1 X{f(x)} Y{f(y)} F{f(a.cut_feed)}")
L.append(f"G0 Z{f(a.safe)}")
write("3_contorno.nc", L + footer())
print(f"iso width {ISO_W:.3f}; rings {len(rings)}; holes {len(holes)}; mark cone {vwidth(a.mark_depth):.2f}")

import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
fig, ax = plt.subplots(figsize=(8, 11.5))
for gg in (copper.geoms if isinstance(copper, MultiPolygon) else [copper]):
    ax.fill(*gg.exterior.xy, fc="#d9a066", ec="none")
for r in rings:
    xs, ys = zip(*r); ax.plot(xs, ys, "b-", lw=0.4)
for x, y, dia in holes:
    ax.add_patch(plt.Circle((x, y), dia / 2, fc="k"))
xs, ys = zip(*pts); ax.plot(xs, ys, "r-", lw=0.8)
ax.plot(0, 0, "go"); ax.text(1, 1, "X0 Y0", color="g")
ax.set_aspect("equal"); ax.set_title("Vista desde el lado del cobre (lo que ve la CNC)")
plt.savefig(os.path.join(a.outdir, "vista_previa_cnc.png"), dpi=130, bbox_inches="tight")
