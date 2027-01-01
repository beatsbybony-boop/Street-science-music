#!/usr/bin/env python3
"""Fit the OX 45 #42 wrap sheet (bony-42-wrap-source.jpg) onto the 1024px sprint-car UV layout in src/sprint.c."""
from pathlib import Path
from PIL import Image, ImageOps
d = Path(__file__).resolve().parent.parent / "assets/vehicles/sprint-cars"
src = ImageOps.exif_transpose(Image.open(d / "bony-42-wrap-source.jpg")).convert("RGB")
out = Image.new("RGB", (1024, 1024), (18, 20, 22))
def put(box, rect, turn=0):
    p = src.crop(box)
    if turn:
        p = p.rotate(turn, expand=True)
    x0, y0, x1, y1 = rect
    # bleed a few pixels past the rectangle so the 256px downscale has no dark rim
    out.paste(p.resize((x1 - x0 + 16, y1 - y0 + 16), Image.Resampling.LANCZOS), (x0 - 8, y0 - 8))
put((42, 101, 468, 262), (40, 60, 460, 200))       # front wing
put((514, 60, 998, 515), (480, 34, 990, 460))      # top wing
put((38, 645, 502, 896), (34, 600, 490, 850))      # sideboards
# cockpit sides: the sheet's two body panels, one per side, so the 42 sits at the tail end on both
put((858, 556, 1006, 962), (526, 526, 990, 990), -90)  # left of the car
put((690, 556, 838, 962), (40, 870, 480, 1010), 90)   # right of the car
put((540, 694, 670, 928), (40, 280, 164, 520), 90)   # hood, nose and tail: turned so the stripes run front to back
put((56, 668, 236, 790), (200, 300, 360, 442))       # number on the tail, seen from the chase camera
out.save(d / "livery-bony-42.png", optimize=True)
