#!/usr/bin/env python3
"""Unwrap the player model: OBJ with UVs, a painted-colour template and a wireframe layout.
usage: export_character.py mesh.txt outdir   (mesh.txt from export_character.c)"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
rows = [l.split() for l in open(sys.argv[1])]; out = Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
NAMES = ["LEG_L","LEG_R","TORSO","ARM_L","ARM_R","SHIN_L","SHIN_R","FORE_L","FORE_R"]
def rgb(c): return (c & 255, c >> 8 & 255, c >> 16 & 255)
PACK = {(44,66,156), (int(44*.65),int(66*.65),int(156*.65))}
tris = []
for i in range(0, len(rows), 3):
    part = int(rows[i][0]); P = [tuple(map(float, r[1:4])) for r in rows[i:i+3]]; col = rgb(int(rows[i][4]))
    n = [sum(float(r[5+k]) for r in rows[i:i+3]) for k in range(3)]
    y = sum(p[1] for p in P)/3; z = sum(p[2] for p in P)/3
    name = NAMES[part]; side = "RIGHT" if sum(p[0] for p in P) < 0 else "LEFT"   # the character faces +z
    if name == "TORSO":
        if any(all(abs(col[k]-c[k]) <= 3 for k in range(3)) for c in PACK) and z < -0.08: group = "BACKPACK"
        elif y > 0.92+0.846: group = "CAP"
        elif y > 0.92+0.70: group = "HEAD"
        else: group = "BODY"
    else: group = side + (" ARM" if name.startswith(("ARM","FORE")) else " LEG")
    if group == "BACKPACK": view = "PACK"
    else: view = "FRONT" if n[2] >= 0 else "BACK"
    tris.append((group, view, P, col, n))
# A two-figure character sheet is far easier for an image generator to repaint than many scraps.
W, H = 1536, 1024
ys = [p[1] for t in tris for p in t[2]]; y0, y1 = min(ys), max(ys)
S = 930/(y1-y0)
SPREAD = {"RIGHT ARM": -0.075, "LEFT ARM": 0.075, "RIGHT LEG": -0.012, "LEFT LEG": 0.012}   # pull limbs clear of the body
CX = {"FRONT": 300, "BACK": 860, "PACK": 1320}
def px(g, v, p):
    x = p[0] + SPREAD.get(g, 0)
    if v != "FRONT": x = -x
    if v == "PACK": return (CX[v] + x*S*1.5, 512 - (p[1]-1.30)*S*1.5)
    return (CX[v] + x*S, 970 - (p[1]-y0)*S)
def depth(t):
    z = sum(p[2] for p in t[2])/3
    return z if t[1] == "FRONT" else -z
colour = Image.new("RGB", (W, H), (255, 0, 255)); wire = Image.new("RGB", (W, H), (255, 255, 255))
dc, dw = ImageDraw.Draw(colour), ImageDraw.Draw(wire)
for t in sorted(tris, key=depth):
    g, v, P, col, _ = t; q = [px(g, v, p) for p in P]
    dc.polygon(q, fill=col, outline=col); dw.polygon(q, fill=(236,236,236), outline=(30,30,30))
try: font = ImageFont.truetype("DejaVuSans-Bold.ttf", 22)
except OSError: font = ImageFont.load_default()
for label, v in (("FRONT","FRONT"), ("BACK","BACK"), ("BACKPACK","PACK")):
    for d in (dc, dw): d.text((CX[v]-d.textlength(label, font=font)/2, 6), label, fill=(0,0,0), font=font)
colour.save(out/"bony_texture_template.png"); wire.save(out/"bony_uv_layout.png")
verts, uvs, faces = [], [], {}
for g, v, P, col, n in tris:
    a, b, c = P; e = [b[k]-a[k] for k in range(3)]; f = [c[k]-a[k] for k in range(3)]
    cr = (e[1]*f[2]-e[2]*f[1], e[2]*f[0]-e[0]*f[2], e[0]*f[1]-e[1]*f[0])
    order = (0,1,2) if sum(cr[k]*n[k] for k in range(3)) >= 0 else (0,2,1)
    face = []
    for k in order:
        verts.append(P[k]); u, w = px(g, v, P[k]); uvs.append((u/W, 1-w/H)); face.append(len(verts))
    faces.setdefault(g, []).append(face)
with open(out/"bony.obj", "w") as o:
    o.write("mtllib bony.mtl\n")
    for p in verts: o.write("v %.5f %.5f %.5f\n" % p)
    for u in uvs: o.write("vt %.6f %.6f\n" % u)
    for g, fs in faces.items():
        o.write("g %s\nusemtl bony\n" % g.replace(" ", "_"))
        for f in fs: o.write("f " + " ".join("%d/%d" % (i, i) for i in f) + "\n")
(out/"bony.mtl").write_text("newmtl bony\nKd 1 1 1\nmap_Kd bony_texture_template.png\n")
print("triangles", len(tris), "pixels per metre", round(S))
