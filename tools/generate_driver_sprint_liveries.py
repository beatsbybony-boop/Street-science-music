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
    # the villain of the story: invented driver, invented outfit
    ("slade-13", "13", "TOMMY SLADE", "SLADE SALVAGE", (12, 12, 14), (158, 14, 20), (196, 160, 60), (196, 160, 60)),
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

INK, PAPER = (18, 20, 24), (246, 245, 235)

def readable(on):
    """Dark ink on light paint, light ink on dark paint."""
    return INK if 0.299*on[0] + 0.587*on[1] + 0.114*on[2] > 120 else PAPER

def label(draw, xy, text, size, max_w, fill, italic=False):
    """Centred text, shrunk to fit, outlined so it reads across the colour bands."""
    while size > 10 and draw.textlength(text, font=font(size, italic=italic)) > max_w:
        size -= 1
    centered(draw, xy, text, font(size, italic=italic), fill, 4, readable(fill))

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
        text = [(x0+w*.27,y0+h*.19,driver,34,w*.47,True),(x0+w*.27,y0+h*.30,sponsor,24,w*.47,False)]
        cx,cy=x0+w*.76,y0+h*.48
        r=min(w,h)*.285
    elif panel == "side":
        draw.polygon([(x0-15,y0),(x0+w*.24,y0),(x0+w*.83,y1),(x0+w*.58,y1)], fill=accent)
        draw.polygon([(x0+w*.17,y0),(x0+w*.25,y0),(x0+w*.84,y1),(x0+w*.76,y1)], fill=second)
        draw.polygon([(x0,y0+h*.79),(x1,y0+h*.67),(x1,y1),(x0,y1)], fill=base)
        text = [(x0+w*.27,y0+h*.20,sponsor,25,w*.50,False)]
        cx,cy=x0+w*.70,y0+h*.48
        r=min(w,h)*.30
    else:
        draw.polygon([(x0,y0+h*.72),(x1,y0+h*.58),(x1,y1),(x0,y1)], fill=base)
        draw.polygon([(x0+w*.05,y0),(x0+w*.16,y0),(x0+w*.80,y1),(x0+w*.69,y1)], fill=accent)
        draw.polygon([(x0+w*.17,y0),(x0+w*.22,y0),(x0+w*.86,y1),(x0+w*.81,y1)], fill=second)
        text = [(x0+w*.60,y0+h*.12,driver,34,w*.56,True)]
        cx,cy=x0+w*.73,y0+h*.48
        r=min(w,h)*.30
    # Number panel with double keyline and shadow for legibility in the PSP game.
    draw.ellipse((cx-r+7,cy-r+8,cx+r+7,cy+r+8),fill=(0,0,0))
    draw.ellipse((cx-r,cy-r,cx+r,cy+r),fill=PAPER,outline=accent,width=10)
    draw.ellipse((cx-r+9,cy-r+9,cx+r-9,cy+r-9),outline=accent,width=5)
    nsize=int(r*1.02) if len(num)<=2 else int(r*.78)
    centered(draw,(cx,cy-3),num,font(nsize,italic=True),INK,2,INK)
    # small sponsor bar / realistic decal blocks rather than random tiny fake text
    bx=x0+w*.055; by=y0+h*.84
    plate=readable(base)
    draw.rounded_rectangle((bx,by,bx+w*.40,by+h*.11),radius=7,fill=plate)
    label(draw,(bx+w*.20,by+h*.055),sponsor,max(14,int(h*.06)),w*.36,readable(plate))
    for tx,ty,t,size,max_w,italic in text:
        label(draw,(tx,ty),t,size,max_w,readable(base),italic)

def build(car):
    name=car[0]
    im=Image.new("RGB",(S,S),(18,20,22))
    d=ImageDraw.Draw(im)
    # Atlas regions from sprint-car-uv-layout.png / model README.
    paint_panel(d,(480,34,990,460),car,"wing")
    paint_panel(d,(34,600,490,850),car,"side")
    paint_panel(d,(526,526,990,990),car,"nose")
    # front wing top (40,60)-(460,200): bands and number, nothing else fits
    x0,y0,x1,y1=40,60,460,200
    d.rectangle((x0,y0,x1,y1),fill=car[4])
    d.polygon([(x0+40,y0),(x0+100,y0),(x0+170,y1),(x0+110,y1)],fill=car[5])
    d.polygon([(x1-170,y0),(x1-110,y0),(x1-40,y1),(x1-100,y1)],fill=car[5])
    d.ellipse((190,70,310,190),fill=PAPER,outline=car[5],width=7)
    label(d,(250,130),car[1],72,100,INK,True)
    # Unused UV areas remain a matching neutral dark, avoiding accidental
    # brightly-coloured paint on unassigned mesh regions.
    im.save(OUT/f"livery-{name}.png", optimize=True)

if __name__ == "__main__":
    for car in CARS: build(car)
    print("Generated", len(CARS), "driver-specific 1024x1024 sprint-car UV liveries in", OUT)
