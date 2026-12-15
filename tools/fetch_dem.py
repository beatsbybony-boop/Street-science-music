#!/usr/bin/env python3
"""USGS 3DEP bare-earth elevation for the game square, as a 513x513 grid at 10 m (ground) spacing.
Vertex (i,j) sits at local (x=10*i, z=10*j) metres; local x runs east, z runs south, origin at the square's north-west corner."""
import io, json, math, sys, urllib.request, urllib.parse
import numpy as np
from PIL import Image
R = 6378137.0
def merc(lon, lat): return (math.radians(lon)*R, R*math.log(math.tan(math.pi/4+math.radians(lat)/2)))
MX, MY = merc(-77.57488, 40.59761); K = math.cos(math.radians(40.59761)); HALF = 2560.0
N, STEP, SUPER = 513, 10.0, 3
x0, x1 = MX+(-STEP/2-HALF)/K, MX+((N-0.5)*STEP-HALF)/K
y1, y0 = MY-(-STEP/2-HALF)/K, MY-((N-0.5)*STEP-HALF)/K
size = N*SUPER
url = "https://elevation.nationalmap.gov/arcgis/rest/services/3DEPElevation/ImageServer/exportImage?" + urllib.parse.urlencode(dict(
    bbox=f"{x0},{y0},{x1},{y1}", bboxSR=3857, imageSR=3857, size=f"{size},{size}", format="tiff", pixelType="F32",
    interpolation="RSP_BilinearInterpolation", noData=-9999, f="image"))
print(url)
raw = urllib.request.urlopen(url, timeout=300).read()
print(len(raw), "bytes", raw[:4])
a = np.array(Image.open(io.BytesIO(raw)), dtype=np.float64)
print(a.shape, "min", np.nanmin(a), "max", np.nanmax(a), "nodata cells", int((a < -1000).sum()))
a[a < -1000] = np.nan
g = np.nanmean(a.reshape(N, SUPER, N, SUPER), axis=(1, 3))
if np.isnan(g).any(): g = np.where(np.isnan(g), np.nanmean(g), g)
print("grid", g.shape, "elevation m: min %.1f max %.1f at monument %.1f" % (g.min(), g.max(), g[256, 256]))
import os; os.makedirs("out", exist_ok=True)
json.dump(dict(n=N, step=STEP, dm=[int(round(v*10)) for v in g.ravel()]), open("out/dem.json", "w"))
for r in range(0, N, 64): print(" ".join("%4.0f" % g[r, c] for c in range(0, N, 64)))
