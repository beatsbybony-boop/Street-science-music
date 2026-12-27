#!/usr/bin/env python3
"""Moves the features of a painted head box to where the head model expects them.
mouse_atlas_chat.png (as delivered) -> mouse_atlas.png (what the baker uses)."""
import os, numpy as np
from PIL import Image
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'characters', 'mouse')
A = np.array(Image.open(D + '/mouse_atlas_chat.png').convert('RGB').resize((1024, 1024), Image.LANCZOS)).astype(float)
# (position wanted, position in the painting): ears, eyes, face centre; hairline, brows, eyes, nose, mouth, beard
xt, xs = [0, 64, 160, 235, 256, 277, 352, 448, 512], [0, 22, 92, 208, 256, 305, 420, 490, 512]
yt, ys = [0, 130, 206, 238, 302, 358, 440, 512], [0, 72, 178, 206, 264, 322, 432, 512]
X = np.interp(np.arange(512), xt, xs); Y = np.interp(np.arange(512), yt, ys)
x0 = np.clip(X.astype(int), 0, 510); y0 = np.clip(Y.astype(int), 0, 510); fx = (X - x0)[None, :, None]; fy = (Y - y0)[:, None, None]
H = A[:512, :512]
A[:512, :512] = (H[y0][:, x0] * (1 - fx) * (1 - fy) + H[y0][:, x0 + 1] * fx * (1 - fy) + H[y0 + 1][:, x0] * (1 - fx) * fy + H[y0 + 1][:, x0 + 1] * fx * fy)
# shirt: bring the two stripes round to the front of the barrel chest
B = A[:512, 512:].copy(); X = np.interp(np.arange(512), [0, 222, 256, 290, 512], [0, 188, 260, 329, 512]); x0 = np.clip(X.astype(int), 0, 510); fx = (X - x0)[None, :, None]
A[:512, 512:] = B[:, x0] * (1 - fx) + B[:, x0 + 1] * fx
# bare skin matches the neck in the face painting
A[512:768, 512:768] *= A[470:505, 140:370].reshape(-1, 3).mean(0) / A[512:768, 512:768].reshape(-1, 3).mean(0)
Image.fromarray(np.clip(A + 0.5, 0, 255).astype(np.uint8)).save(D + '/mouse_atlas.png')
