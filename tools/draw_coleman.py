"""The Coleman House front, drawn from scratch (no photo pixels). Coordinates: 1300 wide, 790 tall, sidewalk at 790."""
from PIL import Image, ImageDraw, ImageFont
CREAM, TRIM, RED, GLASS, DARK, INK = (228,220,200), (210,196,160), (128,52,44), (62,84,98), (48,44,52), (26,24,24)
BAYS = [65,172,278,418,549,674,802,937,1104,1236]
def serif(px): return ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf", px)
def wall():
    k = 2; im = Image.new("RGB", (1300*k, 790*k), CREAM); d = ImageDraw.Draw(im)
    def S(*v): return [c*k for c in v]
    def rect(x0,y0,x1,y1,c): d.rectangle(S(x0,y0,x1,y1), fill=c)
    def arch(x0,y0,x1,y1,c,rise):   # window with a curved head
        d.pieslice(S(x0,y0,x1,y0+2*rise), 180, 360, fill=c); rect(x0,y0+rise,x1,y1,c)
    for y in range(6, 780, 9): rect(0,y,1300,y+1,(218,209,188))       # painted brick courses
    for y0,y1 in ((343,362),(540,558)):                                 # dentil bands
        rect(0,y0,1300,y1,TRIM)
        for x in range(2,1300,8): rect(x,y0+4,x+3,y1-4,(176,160,124))
    rect(0,0,1300,14,TRIM); rect(0,14,1300,19,(170,156,124))
    for i,x in enumerate(BAYS):
        w = 62 if i in (3,7) else 50
        for y0,y1,curved in ((58,147,False),(222,326,True),(403,526,True)):
            x0,x1 = x-w/2, x+w/2
            if curved:
                arch(x0-7,y0-9,x1+7,y1,TRIM,16); arch(x0,y0,x1,y1,RED,12); arch(x0+6,y0+6,x1-6,y1-5,(226,224,214),9); arch(x0+9,y0+9,x1-9,y1-8,GLASS,8)
            else:
                rect(x0-6,y0-11,x1+6,y0,TRIM); rect(x0,y0,x1,y1,RED); rect(x0+6,y0+6,x1-6,y1-6,(226,224,214)); rect(x0+9,y0+9,x1-9,y1-9,GLASS)
            rect(x0+9,(y0+y1)/2-2,x1-9,(y0+y1)/2+3,(226,224,214)); rect(x-1,y0+9,x+2,y1-9,(226,224,214))
            rect(x0+11,y0+14,x0+19,(y0+y1)/2-6,(122,150,166))
            rect(x0-8,y1,x1+8,y1+7,TRIM)
    for bx,by in ((549,128),(1104,124),(1104,306),(549,510),(1104,506)):   # window air conditioners
        rect(bx-19,by-13,bx+19,by+11,(196,196,190)); 
        for y in range(by-9,by+9,5): rect(bx-15,y,bx+15,y+1,(120,120,116))
    for ch,x in zip("COLEMAN",(279,417,547,674,801,937,1104)):
        d.text((x*k,353*k), ch, font=serif(50*k), fill=INK, anchor="mm", stroke_width=k, stroke_fill=INK)
    # ground floor: arched windows with leaded fanlights
    for x in (590,763,1096,1270):
        d.pieslice(S(x-78,576,x+78,718), 180, 360, fill=TRIM); rect(x-78,646,x+78,745,TRIM)
        d.pieslice(S(x-62,590,x+62,704), 180, 360, fill=RED); rect(x-62,646,x+62,742,RED)
        d.pieslice(S(x-55,597,x+55,697), 180, 360, fill=DARK)
        for a in range(1,8):
            import math; t = math.pi*a/8
            d.line(S(x,647,x-55*math.cos(t),647-50*math.sin(t)), fill=(150,120,92), width=2*k)
        d.arc(S(x-28,622,x+28,672), 180, 360, fill=(170,140,100), width=2*k)
        rect(x-55,653,x+55,735,(38,36,40))
        for cx in (x-55,x+43): rect(cx,653,cx+12,735,(190,158,104))     # gold curtains
        rect(x-55,653,x+55,664,(190,158,104))
        for mx in (x-20,x+18): rect(mx,653,mx+4,735,RED)
        rect(x-70,745,x+70,753,TRIM)
    # main door
    d.pieslice(S(886,586,992,690), 180, 360, fill=TRIM); rect(886,638,992,778,TRIM)
    d.pieslice(S(899,598,979,678), 180, 360, fill=DARK); rect(899,638,979,778,RED)
    rect(910,650,968,736,(40,46,54)); rect(937,650,941,736,RED); rect(912,748,966,768,(104,40,34))
    for cx in (926,952): d.ellipse(S(cx-7,610,cx+7,624), fill=(255,214,120))
    # corner storefront on the left
    rect(0,558,470,778,(218,206,176)); rect(0,592,470,616,(40,46,50)); rect(0,630,375,738,TRIM)
    for x0,x1 in ((10,88),(122,172),(186,244),(254,318)): rect(x0,636,x1,730,(108,128,132)); rect(x0+5,641,x0+14,700,(158,178,180))
    for x in (0,96,178,247,322,366): rect(x,558,x+9,778,(236,228,204))
    rect(0,738,375,762,RED)
    arch(378,610,462,778,TRIM,22); rect(384,636,456,778,RED); rect(392,646,416,736,(150,150,156)); rect(424,646,448,736,(150,150,156))
    rect(470,766,1300,790,RED); rect(0,778,1300,790,(150,140,128))
    return im.resize((512,512), Image.LANCZOS)
def sign():
    im = Image.new("RGB", (1024,128), (236,228,204)); d = ImageDraw.Draw(im)
    d.rectangle((0,0,1023,14), fill=(172,142,96)); d.rectangle((0,110,1023,127), fill=(172,142,96))
    for x in range(8,1024,28): d.ellipse((x,111,x+14,126), fill=(236,228,204))
    d.text((512,62), "COLEMAN HOUSE", font=serif(78), fill=(148,44,36), anchor="mm")
    for x in (70,954):
        d.ellipse((x-16,46,x+16,78), fill=(148,44,36)); d.rectangle((x-46,59,x+46,65), fill=(148,44,36))
    return im.resize((256,32), Image.LANCZOS)
