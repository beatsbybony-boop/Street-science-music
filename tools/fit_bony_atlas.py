#!/usr/bin/env python3
"""bony_sheet.png (the townsperson-style photo sheet of Bony) -> bony_atlas.png (the layout the baker uses)."""
import os, numpy as np
from PIL import Image
from scipy import ndimage
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'characters', 'bony')
a = np.array(Image.open(D + '/bony_sheet.png').convert('RGB').resize((1024, 1024), Image.LANCZOS))
r, g, b = [a[..., i].astype(int) for i in range(3)]
bg = (r > 150) & (b > 150) & (g < 110)
bg = ndimage.binary_dilation(bg | ((np.minimum(r, b) - g > 18) & ndimage.binary_dilation(bg, iterations=6)), iterations=2)
iy, ix = ndimage.distance_transform_edt(bg, return_distances=False, return_indices=True)
S = Image.fromarray(a[iy, ix]); A = np.array(S).astype(float)
O = Image.new('RGB', (1024, 1024))
def box(src, dst, im=S): O.paste(im.crop(src).resize((dst[2] - dst[0], dst[3] - dst[1]), Image.LANCZOS), dst[:2])
def sample(X, Y):
    x0 = np.clip(X.astype(int), 0, 1022); y0 = np.clip(Y.astype(int), 0, 1022)
    fx = np.clip(X - x0, 0, 1)[None, :, None]; fy = np.clip(Y - y0, 0, 1)[:, None, None]
    return A[y0][:, x0] * (1 - fx) * (1 - fy) + A[y0][:, x0 + 1] * fx * (1 - fy) + A[y0 + 1][:, x0] * (1 - fx) * fy + A[y0 + 1][:, x0 + 1] * fx * fy
# head: face in front (eyes, brows, mouth moved to where the head model has them), back-of-head photo round the rest
x = np.arange(512.0); y = np.arange(512.0)
face = sample(np.interp(x, [136, 160, 235, 256, 277, 352, 376], [12, 42, 185, 252, 318, 462, 490]),
              np.interp(y, [0, 45, 150, 236, 300, 358, 440, 512], [8, 40, 115, 185, 265, 318, 410, 498]))
d = np.where(x < 256, x - 64, x - 448)                   # distance from the back-of-head seam
back = sample(741 + d * 2.3, np.interp(y, [0, 360, 440, 512], [8, 300, 350, 365]))
w = np.clip((124 - np.abs(x - 256)) / 30, 0, 1)[None, :, None]
O.paste(Image.fromarray(np.clip(face * w + back * (1 - w) + .5, 0, 255).astype(np.uint8)), (0, 0))
box((506, 386, 754, 622), (512, 0, 1024, 512))           # the race-car tee
# jeans, wrapped round the body: front in the middle, back split across the two ends
box((10, 518, 253, 1006), (160, 512, 352, 1024))
bk = S.crop((272, 518, 492, 1006)).resize((192, 512), Image.LANCZOS)
O.paste(bk, (352, 512)); O.paste(bk.crop((32, 0, 192, 512)), (0, 512))
box((590, 665, 710, 715), (512, 512, 768, 768))          # skin, off the forearm
lens = tuple(int(v) for v in np.median(A[180:215, 140:200].reshape(-1, 3), 0))
O.paste(lens, (768, 512, 1024, 768))                     # the eyes are behind sunglasses
box((505, 884, 668, 1008), (512, 768, 768, 1024))        # boot
box((800, 420, 980, 600), (768, 768, 1024, 1024))        # sleeve: black tee...
box((590, 665, 710, 715), (768, 940, 1024, 1024))        # ...and bare arm below it
B = np.array(O).astype(float)
# the tee's painted-on collar goes (the model has its own), and a dark patch for the ribbed band
yy, xx = np.mgrid[0:512, 512:1024]
m = np.clip((1.25 - np.hypot((xx - 768) / 170.0, yy / 112.0)) / 0.25, 0, 1)[..., None]
cloth = B[120:150, 560:620].reshape(-1, 3).mean(0) + np.random.default_rng(5).integers(-5, 6, (512, 512, 1))
B[0:512, 512:1024] = B[0:512, 512:1024] * (1 - m) + cloth * m
B[776:930, 768:800] = (24, 23, 26)
B[512:768, 512:768] *= np.clip(B[470:505, 140:370].reshape(-1, 3).mean(0) / B[512:768, 512:768].reshape(-1, 3).mean(0), 0.8, 1.2)
Image.fromarray(np.clip(B + .5, 0, 255).astype(np.uint8)).save(D + '/bony_atlas.png')
