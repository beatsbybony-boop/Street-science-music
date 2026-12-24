#!/usr/bin/env python3
"""Draw the sprint car's UV layout from the exported OBJ: a transparent wireframe and a labelled guide."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root = Path(__file__).resolve().parent.parent / "assets/vehicles/sprint-cars"
S = 1024
V, T, faces, obj = [], [], [], None
for line in (root / "model/sprint-car.obj").read_text().splitlines():
    a = line.split()
    if not a: continue
    if a[0] == "o": obj = a[1]
    elif a[0] == "v": V.append(tuple(map(float, a[1:4])))
    elif a[0] == "vt": T.append((float(a[1]) * S, (1 - float(a[2])) * S))
    elif a[0] == "f" and obj == "painted_panels":
        faces.append([tuple(int(x) - 1 for x in p.split("/")) for p in a[1:]])
def name(tri):
    p = [V[f[0]] for f in tri]
    x = sum(q[0] for q in p) / 3; y = sum(q[1] for q in p) / 3; z = sum(q[2] for q in p) / 3
    u = sum(T[f[1]][0] for f in tri) / 3; v = sum(T[f[1]][1] for f in tri) / 3
    if v < 512 and u > 470: return "TOP WING"
    if v < 512: return "FRONT WING"
    if u < 512: return "WING SIDEBOARDS"
    if u < 660: return "HOOD + TAIL"
    return "COCKPIT SIDES"
wire = Image.new("RGBA", (S, S), (0, 0, 0, 0)); w = ImageDraw.Draw(wire)
guide = Image.open(root / "livery-red-white.png").convert("RGB").resize((S, S)); g = ImageDraw.Draw(guide)
boxes = {}
for f in faces:
    pts = [T[i[1]] for i in f]
    w.polygon(pts, outline=(255, 255, 255, 255)); g.polygon(pts, outline=(0, 255, 255))
    b = boxes.setdefault(name(f), [S, S, 0, 0])
    for x, y in pts:
        b[0] = min(b[0], x); b[1] = min(b[1], y); b[2] = max(b[2], x); b[3] = max(b[3], y)
try: font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 26)
except OSError: font = ImageFont.load_default()
for n, b in boxes.items():
    g.rectangle(b, outline=(255, 255, 0), width=4)
    g.rectangle((b[0] + 6, b[3] - 40, b[0] + 18 + g.textlength(n, font=font), b[3] - 6), fill=(0, 0, 0))
    g.text((b[0] + 12, b[3] - 37), n, font=font, fill=(255, 255, 0))
    print(n, [round(v) for v in b])
wire.save(root / "model/sprint-car-uv-layout.png")
guide.save(root / "model/sprint-car-uv-guide.png")
