#!/usr/bin/env python3
"""Fit the wrap sheets (<name>-wrap-source.jpg) onto the 1024px sprint-car UV layout in src/sprint.c.
All sheets share one layout: front wing, top wing, sideboard, hood piece and the two body panels."""
from pathlib import Path
from PIL import Image, ImageOps
d = Path(__file__).resolve().parent.parent / "assets/vehicles/sprint-cars"
# livery name -> where its big number sits on the sideboard panel (goes on the tail, seen from the chase camera)
WRAPS = {"bony-42": (56, 668, 236, 790), "abreu-24": (52, 668, 222, 790), "larson-57": (272, 684, 482, 814),
         "macri-39m": (52, 668, 222, 778), "dietrich-48": (52, 672, 222, 780)}

def fit(name, number):
    src = ImageOps.exif_transpose(Image.open(d / (name + "-wrap-source.jpg"))).convert("RGB")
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
    # cockpit sides: one body panel per side, so the number sits at the tail end on both
    put((858, 556, 1006, 962), (526, 526, 990, 990), -90)  # left of the car
    put((690, 556, 838, 962), (40, 870, 480, 1010), 90)    # right of the car
    put((540, 694, 670, 928), (40, 280, 164, 520), 90)     # hood, nose and tail: stripes run front to back
    put(number, (200, 300, 360, 442))
    out.save(d / ("livery-%s.png" % name), optimize=True)

for name, number in WRAPS.items():
    fit(name, number)
