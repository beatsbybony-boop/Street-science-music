#!/usr/bin/env python3
"""Generate PSP-friendly sprint-car livery atlases and material maps.

These are UV-independent paint/decal source atlases for Claude to adapt to the
project's sprint-car meshes. No vehicle/game code is modified.
"""
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import math, random
from pathlib import Path

OUT = Path("assets/vehicles/sprint-cars")
OUT.mkdir(parents=True, exist_ok=True)
random.seed(42)

def font(size, bold=True):
    candidates = ["/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                  "/usr/share/fonts/truetype/liberation2/LiberationSans-Bold.ttf"]
    for p in candidates:
        try: return ImageFont.truetype(p, size)
        except OSError: pass
    return ImageFont.load_default()

def make_livery(name, base, accent, secondary, number):
    S=1024
    im=Image.new("RGB",(S,S),base); d=ImageDraw.Draw(im)
    # Four isolated, generic body-panel fields: top wing, side wing, nose, tail.
    panels=[(34,34,990,460),(34,526,490,990),(526,526,990,990)]
    for idx,(x0,y0,x1,y1) in enumerate(panels):
        d.rounded_rectangle((x0,y0,x1,y1),radius=28,fill=base,outline=(210,210,210),width=5)
        # diagonal speed bands with slight edge pinstripes
        w=x1-x0; h=y1-y0
        for j in range(3):
            off=int(j*w*.16)
            pts=[(x0+off,y0),(x0+off+int(w*.20),y0),(x0+off+int(w*.20)-int(h*.68),y1),(x0+off-int(h*.68),y1)]
            d.polygon(pts,fill=accent if j!=1 else secondary)
        d.line((x0+12,y0+h*.80,x1-12,y0+h*.80),fill=(238,238,232),width=5)
        # number roundel / panel number, large enough for PSP distance
        cx=x0+w*.72; cy=y0+h*.43; r=min(w,h)*.25
        d.ellipse((cx-r,cy-r,cx+r,cy+r),fill=(245,243,232),outline=(22,22,22),width=9)
        txt=str(number)
        f=font(int(r*1.25))
        bb=d.textbbox((0,0),txt,font=f,stroke_width=2)
        d.text((cx-(bb[2]-bb[0])/2,cy-(bb[3]-bb[1])/2-bb[1]),txt,font=f,fill=(18,18,18),stroke_width=2,stroke_fill=(18,18,18))
        # fictional small sponsor blocks / tiny lettering as visual decal texture
        for k in range(3):
            yy=y0+h*.10+k*h*.075
            d.rounded_rectangle((x0+w*.06,yy,x0+w*.34,yy+h*.045),radius=6,fill=(242,240,230))
            d.text((x0+w*.075,yy+2),["RACE FUEL","SPEED SHOP","TRACK TEAM"][k],font=font(max(12,int(h*.026))),fill=(25,25,25))
    # narrow trim lines
    d.rectangle((0,0,S-1,S-1),outline=(30,30,30),width=8)
    im.save(OUT/f"livery-{name}.png", optimize=True)

make_livery("red-white", (24,27,31), (184,25,35), (232,230,218), 7)
make_livery("blue-gold", (18,48,94), (230,174,36), (228,232,236), 21)
make_livery("orange-black", (218,75,18), (25,27,30), (244,229,202), 39)
make_livery("green-silver", (19,82,61), (194,203,202), (236,235,219), 88)

# Tileable material maps with controlled, subtle detail suitable for low-res hardware.
def noise_tile(path, base, amp, seed):
    random.seed(seed); S=512
    im=Image.new("RGB",(S,S)); p=im.load()
    for y in range(S):
        for x in range(S):
            n=random.gauss(0,amp)
            # very low-frequency variation without visible seams
            wave=3*math.sin(2*math.pi*x/S*4)*math.sin(2*math.pi*y/S*3)
            p[x,y]=tuple(max(0,min(255,int(c+n+wave))) for c in base)
    im.save(OUT/path,optimize=True)

noise_tile("tire-rubber.png",(35,35,33),10,11)
noise_tile("brushed-aluminum.png",(132,137,139),8,12)
# Carbon weave tile
S=512; im=Image.new("RGB",(S,S),(25,27,29)); d=ImageDraw.Draw(im)
for y in range(0,S,8):
    for x in range(0,S,8):
        v=35 if ((x//8+y//8)%2==0) else 22
        d.rectangle((x,y,x+7,y+7),fill=(v,v+1,v+2))
        d.line((x,y,x+7,y+7),fill=(48,49,50),width=1)
im.save(OUT/"carbon-fiber.png",optimize=True)

print("Generated 7 sprint-car texture assets in", OUT)
