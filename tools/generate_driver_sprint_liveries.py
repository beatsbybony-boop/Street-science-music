#!/usr/bin/env python3
"""Build the eight Street Science sprint-car UV liveries.

Run from repository root: python3 tools/generate_driver_sprint_liveries.py
The artwork follows the documented 1024x1024 sprint-car UV atlas.  It uses
Pillow only; no Blender, external fonts, or network access are required.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import math

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets/vehicles/sprint-cars"
OUT.mkdir(parents=True, exist_ok=True)
S = 1024

# name, number, driver, team/sponsor, base, accent, second, stripe
CARS = [
    ("mello-42", "42", "KYLE PETTY", "MELLO YELLO", (18, 23, 25), (207, 225, 31), (244, 205, 22), (238, 240, 230)),
    ("larson-57", "57", "KYLE LARSON", "SILVA MOTORSPORTS", (238, 239, 235), (20, 67, 116), (199, 37, 49), (22, 31, 46)),
    ("macri-39m", "39M", "ANTHONY MACRI", "J&S CLASSICS", (24, 27, 32), (194, 31, 39), (235, 235, 228), (26, 27, 31)),
    ("dietrich-48", "48", "DANNY DIETRICH", "WEIKERT'S LIVESTOCK", (242, 239, 225), (231, 91, 23), (28, 45, 62), (252, 252, 245)),
    ("deitz-23", "23", "CHASE DEITZ", "MOUNTAIN RIDGE METALS", (13, 31, 55), (26, 107, 173), (206, 216, 223), (245, 245, 239)),
    ("day-14", "14", "COREY DAY", "DAY MOTORSPORTS", (14, 20, 28), (26, 103, 165), (235, 238, 241), (23, 27, 35)),
    ("abreu-24", "24", "RICO ABREU", "KUBOTA GENUINE PARTS", (25, 27, 29), (238, 94, 20), (231, 232, 226), (192, 32, 28)),
    ("gravel-2", "2", "DAVID GRAVEL", "HUSET'S SPEEDWAY", (21, 23, 27), (238, 103, 22), (245, 239, 222), (31, 34, 39)),
]

def font(size, bold=True, italic=False):
    candidates = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-BoldOblique.ttf" if italic else "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Bold.ttf",
    ]
    for p in candidates:
        try: return ImageFont.truetype(p, size)
        except OSError: pass
    return ImageFont.load_default()

def centered(draw, xy, text, fnt, fill, stroke_width=0, stroke_fill=(0,0,0)):
    x, y = xy
    b = draw.textbbox((0,0), text, font=fnt, stroke_width=stroke_width)
    draw.text((x-(b[2]-b[0])/2, y-(b[3]-b[1])/2-b[1]), text, font=fnt,
              fill=fill, stroke_width=stroke_width, stroke_fill=stroke_fill)

def paint_panel(draw, rect, car, panel):
    x0,y0,x1,y1 = rect
    name,num,driver,sponsor,base,accent,second,trim = car
    w,h=x1-x0,y1-y0
    draw.rounded_rectangle(rect, radius=24, fill=base, outline=trim, width=9)
    # Broad asymmetric race livery bands, angled in the direction of travel.
    if panel == "wing":
        draw.polygon([(x0-20,y0+25),(x0+w*.18,y0),(x0+w*.77,y1),(x0+w*.58,y1)], fill=accent)
        draw.polygon([(x0+w*.18,y0),(x0+w*.26,y0),(x0+w*.86,y1),(x0+w*.77,y1)], fill=second)
        draw.polygon([(x0+w*.34,y0),(x0+w*.39,y0),(x0+w*.99,y1),(x0+w*.93,y1)], fill=trim)
        draw.rectangle((x0,y0+h*.78,x1,y1), fill=base)
        centered(draw,(x0+w*.28,y0+h*.19),driver,font(34,italic=True),trim)
        centered(draw,(x0+w*.28,y0+h*.29),sponsor,font(24),accent)
        cx,cy=x0+w*.76,y0+h*.48
        r=min(w,h)*.285
    elif panel == "side":
        draw.polygon([(x0-15,y0),(x0+w*.24,y0),(x0+w*.83,y1),(x0+w*.58,y1)], fill=accent)
        draw.polygon([(x0+w*.17,y0),(x0+w*.25,y0),(x0+w*.84,y1),(x0+w*.76,y1)], fill=second)
        draw.polygon([(x0,y0+h*.79),(x1,y0+h*.67),(x1,y1),(x0,y1)], fill=base)
        centered(draw,(x0+w*.33,y0+h*.20),sponsor,font(25),trim)
        cx,cy=x0+w*.70,y0+h*.48
        r=min(w,h)*.30
    else:
        draw.polygon([(x0,y0+h*.72),(x1,y0+h*.58),(x1,y1),(x0,y1)], fill=base)
        draw.polygon([(x0+w*.05,y0),(x0+w*.16,y0),(x0+w*.80,y1),(x0+w*.69,y1)], fill=accent)
        draw.polygon([(x0+w*.17,y0),(x0+w*.22,y0),(x0+w*.86,y1),(x0+w*.81,y1)], fill=second)
        centered(draw,(x0+w*.36,y0+h*.18),driver,font(27,italic=True),trim)
        cx,cy=x0+w*.73,y0+h*.48
        r=min(w,h)*.30
    # Number panel with double keyline and shadow for legibility in the PSP game.
    draw.ellipse((cx-r+7,cy-r+8,cx+r+7,cy+r+8),fill=(0,0,0))
    draw.ellipse((cx-r,cy-r,cx+r,cy+r),fill=(246,245,235),outline=trim,width=10)
    draw.ellipse((cx-r+9,cy-r+9,cx+r-9,cy+r-9),outline=accent,width=5)
    nsize=int(r*1.02) if len(num)<=2 else int(r*.78)
    centered(draw,(cx,cy-3),num,font(nsize,italic=True),base,2,base)
    # small sponsor bar / realistic decal blocks rather than random tiny fake text
    bx=x0+w*.055; by=y0+h*.84
    draw.rounded_rectangle((bx,by,bx+w*.34,by+h*.095),radius=7,fill=trim)
    centered(draw,(bx+w*.17,by+h*.047),sponsor,font(max(12,int(h*.027))),base)

def build(car):
    name=car[0]
    im=Image.new("RGB",(S,S),(18,20,22))
    d=ImageDraw.Draw(im)
    # Atlas regions from sprint-car-uv-layout.png / model README.
    paint_panel(d,(480,34,990,460),car,"wing")
    paint_panel(d,(34,600,490,850),car,"side")
    paint_panel(d,(526,526,990,990),car,"nose")
    # Unused UV areas remain a matching neutral dark, avoiding accidental
    # brightly-coloured paint on unassigned mesh regions.
    im.save(OUT/f"livery-{name}.png", optimize=True)

if __name__ == "__main__":
    for car in CARS: build(car)
    print("Generated 8 driver-specific 1024x1024 sprint-car UV liveries in", OUT)
