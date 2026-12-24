#!/usr/bin/env python3
"""Generate seamless PSP-friendly clay track source tiles for Middle Road Speedway."""
from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "assets/tracks/middle-road-speedway"
SIZE = 256
SEED = 241224

def periodic_noise(rng, size, grid):
    # Smooth periodic value noise; opposite edges meet exactly.
    g = rng.random((grid, grid), dtype=np.float32)
    x = np.arange(size, dtype=np.float32) * grid / size
    y = np.arange(size, dtype=np.float32) * grid / size
    x0 = np.floor(x).astype(int); y0 = np.floor(y).astype(int)
    xf = x - x0; yf = y - y0
    xf = xf * xf * (3.0 - 2.0 * xf)
    yf = yf * yf * (3.0 - 2.0 * yf)
    a = g[y0[:,None], x0[None,:]]
    b = g[y0[:,None], (x0[None,:]+1) % grid]
    c = g[(y0[:,None]+1) % grid, x0[None,:]]
    d = g[(y0[:,None]+1) % grid, (x0[None,:]+1) % grid]
    return ((a*(1-xf)[None,:] + b*xf[None,:])*(1-yf)[:,None] +
            (c*(1-xf)[None,:] + d*xf[None,:])*yf[:,None])

def make_tile(name, base, palette, roughness, rut_strength=0.0, damp=0.0, seed=0):
    rng = np.random.default_rng(SEED + seed)
    n1 = periodic_noise(rng, SIZE, 5)
    n2 = periodic_noise(rng, SIZE, 17)
    n3 = periodic_noise(rng, SIZE, 43)
    fine = rng.normal(0, 1, (SIZE, SIZE)).astype(np.float32)
    # Fine noise is blurred and tiled via wrap padding before filtering.
    pad = 8
    tiled = np.tile(fine, (3,3))
    blurred = np.asarray(Image.fromarray(np.uint8(np.clip((tiled+4)*28,0,255))).filter(ImageFilter.GaussianBlur(1.0)), dtype=np.float32)
    fine_smooth = (blurred[SIZE-pad:2*SIZE+pad, SIZE-pad:2*SIZE+pad] / 28.0 - 4.0)[pad:-pad,pad:-pad]
    field = (n1-.5)*0.48 + (n2-.5)*0.30 + (n3-.5)*0.16 + fine_smooth*0.06
    if rut_strength:
        yy, xx = np.mgrid[0:SIZE,0:SIZE]
        # Broad, gently curving, repeatable tire-packed lanes.
        wave = np.sin((yy/ SIZE * 5.0 + 0.35*np.sin(xx/SIZE*2*np.pi))*2*np.pi)
        rut = np.exp(-((wave)/0.20)**2)
        field += (rut-.22) * rut_strength
    field = np.clip(0.5 + field*roughness, 0, 1)
    lo = np.array(palette[0], dtype=np.float32)
    hi = np.array(palette[1], dtype=np.float32)
    rgb = lo[None,None,:] * (1-field[:,:,None]) + hi[None,None,:] * field[:,:,None]
    # Small embedded aggregate flecks, never isolated high-contrast gravel.
    flecks = rng.random((SIZE,SIZE)) > 0.994
    rgb[flecks] = np.clip(rgb[flecks] * np.array([1.10,1.06,1.02]),0,255)
    if damp:
        sheen = np.clip((n2-.56)*damp, 0, 0.10)
        rgb = rgb*(1-sheen[:,:,None]) + np.array([164,111,78],dtype=np.float32)*sheen[:,:,None]
    Image.fromarray(np.uint8(np.clip(rgb,0,255)), "RGB").save(OUT / name, optimize=True)

OUT.mkdir(parents=True, exist_ok=True)
make_tile("clay-packed-groove.png", 0, ((91,48,31),(151,91,58)), .95, rut_strength=.24, seed=1)
make_tile("clay-loose-cushion.png", 0, ((112,59,36),(174,108,68)), 1.18, rut_strength=.04, seed=2)
make_tile("clay-damp-racing-line.png", 0, ((74,42,31),(137,83,58)), .82, rut_strength=.32, damp=.8, seed=3)
make_tile("clay-tire-scrub.png", 0, ((81,46,34),(145,91,66)), 1.02, rut_strength=.52, seed=4)
print("Generated 4 seamless 256x256 Middle Road Speedway clay tiles.")
