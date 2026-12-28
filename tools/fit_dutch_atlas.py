#!/usr/bin/env python3
"""dutch_atlas_chat.png (as delivered) -> dutch_atlas.png (the layout the baker uses)."""
import os, numpy as np
from PIL import Image
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'characters', 'dutch')
S = Image.open(D + '/dutch_atlas_chat.png').convert('RGB').resize((1024, 1024), Image.LANCZOS)
O = Image.new('RGB', (1024, 1024))
def box(src, dst): O.paste(S.crop(src).resize((dst[2] - dst[0], dst[3] - dst[1]), Image.LANCZOS), dst[:2])
# the painting's boxes are a little off the grid: cut each out inside its own edges
box((528, 0, 1024, 519), (512, 0, 1024, 512))          # shirt
box((0, 527, 525, 1024), (0, 512, 512, 1024))          # jeans
box((529, 528, 785, 784), (512, 512, 768, 768))        # skin
box((789, 528, 1024, 784), (768, 512, 1024, 768))      # eye
box((529, 788, 785, 1024), (512, 768, 768, 1024))      # shoe
box((789, 788, 1024, 1024), (768, 768, 1024, 1024))    # sleeve
def remap(A, X, Y):
    x0 = np.clip(X.astype(int), 0, A.shape[1] - 2); y0 = np.clip(Y.astype(int), 0, A.shape[0] - 2)
    fx = np.clip(X - x0, 0, 1)[None, :, None]; fy = np.clip(Y - y0, 0, 1)[:, None, None]
    return A[y0][:, x0] * (1 - fx) * (1 - fy) + A[y0][:, x0 + 1] * fx * (1 - fy) + A[y0 + 1][:, x0] * (1 - fx) * fy + A[y0 + 1][:, x0 + 1] * fx * fy
# head: move ears, eyes, bill, brows, nose, mouth and chin to where the head model has them
A = np.array(S.crop((0, 0, 525, 522))).astype(float)
X = np.interp(np.arange(512), [0, 64, 160, 235, 256, 277, 352, 448, 512], [0, 25, 95, 221, 270, 320, 437, 505, 524])
Y = np.interp(np.arange(512), [0, 130, 185, 206, 238, 302, 358, 440, 512], [0, 105, 170, 189, 208, 286, 330, 432, 521])
H = remap(A, X, Y)
# the cap goes all the way round: the same cloth on the sides and back, above the grey hair
cloth = A[100:128, 190:350].reshape(-1, 3).mean(0) + np.random.default_rng(3).integers(-6, 7, (200, 512, 1))
a = np.abs(np.arange(512) - 256)
edge = np.interp(a, [0, 90, 110, 150, 256], [0, 0, 135, 172, 188])      # nothing added over the painted cap in front
m = (np.arange(200)[:, None] < edge[None, :])[..., None]
H[:200] = np.where(m, cloth, H[:200])
O.paste(Image.fromarray(np.clip(H + .5, 0, 255).astype(np.uint8)), (0, 0))
B = np.array(O).astype(float)
# shirt: bring the two pockets round to the front of the chest
C = B[:512, 512:].copy(); X = np.interp(np.arange(512), [0, 188, 256, 324, 512], [0, 116, 260, 405, 511])
B[:512, 512:] = remap(C, X, np.arange(512.0))
# bare skin matches the neck
B[512:768, 512:768] *= B[470:505, 140:370].reshape(-1, 3).mean(0) / B[512:768, 512:768].reshape(-1, 3).mean(0)
# the head box runs down over the shoulders: shirt cloth there, leaving an open V at the throat
collar = np.interp(np.abs(np.arange(512) - 256), [0, 25, 55, 90, 256], [520, 500, 455, 435, 435])
m = (np.arange(512)[:, None] > collar[None, :])[..., None]
cloth = np.tile(B[30:130, 520:620], (6, 6, 1))[:512, :512]
B[:512, :512] = np.where(m, cloth, B[:512, :512])
Image.fromarray(np.clip(B + .5, 0, 255).astype(np.uint8)).save(D + '/dutch_atlas.png')
