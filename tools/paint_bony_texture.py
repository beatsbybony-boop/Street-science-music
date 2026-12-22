#!/usr/bin/env python3
"""Add subtle, material-specific surface detail to the existing Bony UV template.

The source template remains the authority: no islands, silhouettes, UV coordinates,
or magenta background pixels are moved. Run from the repository root.
"""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import random

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "docs/character/bony_texture_template.png"
OUT = ROOT / "assets/characters/bony_texture_realistic.png"
W, H = 1536, 1024
rng = np.random.default_rng(20261222)

im = Image.open(SOURCE).convert("RGB")
if im.size != (W, H):
    raise SystemExit(f"Expected {W}x{H} UV sheet, got {im.size}")
base = np.asarray(im).astype(np.float32)
yy, xx = np.mgrid[0:H, 0:W]
# Exact magenta background is protected pixel-for-pixel.
occupied = ~((base[:,:,0] > 245) & (base[:,:,1] < 12) & (base[:,:,2] > 245))
out = base.copy()

def region(x1, y1, x2, y2):
    return occupied & (xx >= x1) & (xx < x2) & (yy >= y1) & (yy < y2)

def apply_material(mask, strength, grain_x=1.0, grain_y=1.0, warmth=(0,0,0), weave=0.0):
    if not mask.any():
        return
    noise = rng.normal(0, strength, (H, W)).astype(np.float32)
    fine = rng.normal(0, strength * 0.42, (H, W)).astype(np.float32)
    pattern = np.sin((xx * grain_x + yy * grain_y) * 0.22).astype(np.float32) * weave
    n = noise + fine + pattern
    for c in range(3):
        out[:,:,c][mask] = np.clip(base[:,:,c][mask] + n[mask] + warmth[c], 0, 255)

# Skin: fine pore variation and a gentle warm/cool tonal breakup.
skin = (region(245, 88, 356, 194) | region(808, 88, 916, 194) |
        region(112, 500, 153, 572) | region(448, 500, 489, 572) |
        region(676, 500, 754, 572) | region(972, 500, 1045, 572))
apply_material(skin, 2.5, 1.1, 0.8, (1.0, 0.2, -0.6), 0.55)

# Hoodie and sleeves: matte cotton fleece with subtle vertical grain and folds.
hoodie = (region(185, 165, 414, 520) | region(675, 165, 1045, 520))
apply_material(hoodie, 3.1, 0.5, 1.7, (0.0, 0.0, 1.0), 0.8)

# Denim: visible diagonal twill, slightly varied indigo dye.
denim = (region(202, 495, 399, 934) | region(760, 495, 960, 934))
apply_material(denim, 4.2, 1.0, 1.0, (-0.5, 0.0, 2.0), 1.8)

# Cap and red band: woven black fabric; band remains red.
cap = region(242, 38, 356, 96) | region(804, 38, 916, 96)
apply_material(cap, 2.0, 1.4, 0.5, (0,0,0), 0.55)

# Backpack: durable blue nylon with fine ripstop-like grain.
pack = region(1208, 310, 1430, 625)
apply_material(pack, 3.4, 1.5, 1.5, (0.0, 0.0, 1.5), 1.2)

# Sneakers: textured rubber and canvas, with restrained gray shading.
shoes = (region(205, 915, 280, 980) | region(318, 915, 400, 980) |
         region(758, 915, 844, 980) | region(895, 915, 966, 980))
apply_material(shoes, 2.0, 0.8, 1.3, (0.0, 0.0, 0.5), 0.35)

# Fine construction seams are drawn on a separate layer and clipped to occupied UV pixels.
detail = Image.new("RGB", (W, H), (0, 0, 0))
d = ImageDraw.Draw(detail)
# Hoodie seams, pocket edge, shoulder and cuff stitching.
for color, width in [((76,77,82), 2), ((19,20,24), 1)]:
    d.line([(205,214),(242,190),(300,185),(358,190),(397,216)], fill=color, width=width)
    d.line([(224,330),(244,346),(244,450),(224,465)], fill=color, width=width)
    d.line([(376,330),(356,346),(356,450),(376,465)], fill=color, width=width)
    d.line([(197,493),(235,500),(365,500),(405,493)], fill=color, width=width)
    d.line([(742,494),(780,501),(940,501),(980,494)], fill=color, width=width)
    # Backpack panel seams and zipper track.
    d.line([(1242,382),(1242,572),(1372,572),(1372,382)], fill=color, width=width)
    d.line([(1290,395),(1290,560)], fill=color, width=width)
# Denim fly, pocket seams and outseams.
d.line([(292,530),(300,570),(300,610)], fill=(48,59,91), width=2)
d.line([(221,548),(248,559),(266,548)], fill=(74,83,108), width=2)
d.line([(350,548),(373,559),(386,548)], fill=(74,83,108), width=2)
d.line([(795,545),(825,560),(842,548)], fill=(74,83,108), width=2)
d.line([(900,545),(930,560),(946,548)], fill=(74,83,108), width=2)
# Fine stitch dashes along selected seams.
random.seed(41)
for x in range(214, 396, 9):
    d.line([(x, 505), (x+3, 505)], fill=(104,105,112), width=1)
detail_arr = np.asarray(detail).astype(np.float32)
# Only blend detail where the original UV island exists; magenta remains untouched.
line_mask = occupied & (detail_arr.max(axis=2) > 0)
out[line_mask] = np.clip(out[line_mask] * 0.58 + detail_arr[line_mask] * 0.42, 0, 255)

# A restrained soft highlight/noise pass gives flat-shaded regions more material depth.
# Do not blur the silhouette or change the UV island boundaries.
final = Image.fromarray(np.uint8(np.clip(out, 0, 255)), "RGB")
final.save(OUT, optimize=True)
print(f"Wrote {OUT.relative_to(ROOT)} ({W}x{H}); magenta background and UV island bounds preserved.")
