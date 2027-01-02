#!/usr/bin/env python3
"""Fit the wrap sheets (<name>-wrap-source.jpg) onto the 1024px sprint-car UV layout in src/sprint.c.
All sheets share one layout: front wing, top wing, sideboard, hood piece and the two body panels."""
from pathlib import Path
from PIL import Image, ImageOps
d = Path(__file__).resolve().parent.parent / "assets/vehicles/sprint-cars"
# livery name -> where its big number sits on the sideboard panel (goes on the tail, seen from the chase camera)
WRAPS = {"bony-42": (56, 668, 236, 790), "abreu-24": (52, 668, 222, 790), "larson-57": (272, 684, 482, 814),
         "macri-39m": (52, 668, 222, 778), "dietrich-48": (52, 672, 222, 780)}

# sheets drawn to their own layout: front wing, top wing, sideboard, the two cockpit sides (these sheets have a strip
# drawn for each side of the car, used unturned), stripes (and turn), number
OWN = {
    "day-14": ((42, 62, 456, 209), (612, 50, 994, 468), (30, 617, 502, 758), (30, 617, 502, 758), (30, 773, 502, 915),
               ((618, 300, 700, 462), 0), (62, 630, 184, 732)),
    "gravel-2": ((42, 48, 386, 192), (424, 30, 836, 450), (28, 483, 420, 640), (28, 483, 420, 640), (28, 656, 420, 813),
                 ((282, 905, 392, 1118), 90), (50, 500, 178, 592)),
}
STANDARD = ((42, 101, 468, 262), (514, 60, 998, 515), (38, 645, 502, 896), (690, 556, 838, 962), (858, 556, 1006, 962),
            ((540, 694, 670, 928), 90))

def fit(name, boxes):
    src = ImageOps.exif_transpose(Image.open(d / (name + "-wrap-source.jpg"))).convert("RGB")
    out = Image.new("RGB", (1024, 1024), (18, 20, 22))
    def put(box, rect, turn=0):
        p = src.crop(box)
        if turn:
            p = p.rotate(turn, expand=True)
        x0, y0, x1, y1 = rect
        # bleed a few pixels past the rectangle so the 256px downscale has no dark rim
        out.paste(p.resize((x1 - x0 + 16, y1 - y0 + 16), Image.Resampling.LANCZOS), (x0 - 8, y0 - 8))
    front, top, sides, sheet_left, sheet_right, (stripes, turn), number = boxes
    put(front, (40, 60, 460, 200))                 # front wing
    put(top, (480, 34, 990, 460))                  # top wing
    put(sides, (34, 600, 490, 850))                # sideboards
    # cockpit sides: one body panel per side, so the number sits at the tail end on both
    strips = name in OWN
    put(sheet_right, (526, 526, 990, 990), 0 if strips else -90)    # left of the car
    put(sheet_left, (40, 870, 480, 1010), 0 if strips else 90)      # right of the car
    put(stripes, (40, 280, 164, 520), turn)        # hood, nose and tail: stripes run front to back
    put(number, (200, 300, 360, 442))
    out.save(d / ("livery-%s.png" % name), optimize=True)

for name, number in WRAPS.items():
    fit(name, STANDARD + (number,))
for name, boxes in OWN.items():
    fit(name, boxes)
