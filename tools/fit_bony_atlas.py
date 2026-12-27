#!/usr/bin/env python3
"""bony_atlas_chat.png (as delivered) -> bony_atlas.png (the layout the baker uses)."""
import os, numpy as np
from PIL import Image
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'characters', 'bony')
S = Image.open(D + '/bony_atlas_chat.png').convert('RGB')
O = Image.new('RGB', (1024, 1024))
def box(src, dst): O.paste(S.crop(src).resize((dst[2] - dst[0], dst[3] - dst[1]), Image.LANCZOS), dst[:2])
# the other boxes are a few pixels off the grid: cut each out inside its own edges
box((519, 0, 1001, 511), (512, 0, 1024, 512))          # shirt
box((0, 517, 513, 1001), (0, 512, 512, 1024))          # jeans
box((519, 519, 769, 767), (512, 512, 768, 768))        # skin
box((775, 519, 1001, 767), (768, 512, 1024, 768))      # eye
box((519, 774, 769, 1000), (512, 768, 768, 1024))      # shoe
box((776, 774, 1001, 1000), (768, 768, 1024, 1024))    # sleeve
# head: move cap edge, brows, eyes, nose, mouth, ears to where the head model has them
A = np.array(S.crop((0, 0, 515, 515))).astype(float)
def remap(A, X, Y):
    x0 = np.clip(X.astype(int), 0, A.shape[1] - 2); y0 = np.clip(Y.astype(int), 0, A.shape[0] - 2)
    fx = np.clip(X - x0, 0, 1)[None, :, None]; fy = np.clip(Y - y0, 0, 1)[:, None, None]
    return A[y0][:, x0] * (1 - fx) * (1 - fy) + A[y0][:, x0 + 1] * fx * (1 - fy) + A[y0 + 1][:, x0] * (1 - fx) * fy + A[y0 + 1][:, x0 + 1] * fx * fy
X = np.interp(np.arange(512), [0, 64, 160, 235, 256, 277, 352, 448, 512], [0, 24, 93, 210, 258, 306, 421, 492, 514])
Y = np.interp(np.arange(512), [0, 45, 150, 206, 238, 302, 358, 440, 512], [14, 45, 146, 178, 204, 263, 322, 432, 513])
H = remap(A, X, Y)
# the cap goes all the way round: cap cloth on the sides and back, rounded off at its lower edge
cloth = A[30:90, 200:320].reshape(-1, 3).mean(0) + np.random.default_rng(3).integers(-5, 6, (232, 512, 1))
a = np.abs(np.arange(512) - 256)
edge = np.interp(a, [0, 80, 100, 150, 256], [0, 0, 160, 222, 230])      # nothing added over the painted cap in front
m = (np.arange(232)[:, None] < edge[None, :])[..., None]
H[:232] = np.where(m, cloth, H[:232])
O.paste(Image.fromarray(np.clip(H + .5, 0, 255).astype(np.uint8)), (0, 0))
# bare skin matches the neck
B = np.array(O).astype(float)
B[512:768, 512:768] *= B[470:505, 140:370].reshape(-1, 3).mean(0) / B[512:768, 512:768].reshape(-1, 3).mean(0)
Image.fromarray(np.clip(B + .5, 0, 255).astype(np.uint8)).save(D + '/bony_atlas.png')
