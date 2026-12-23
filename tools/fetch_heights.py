#!/usr/bin/env python3
"""Measure building heights from USGS 3DEP lidar (public domain, AWS usgs-lidar-public).
Reads data/footprints.txt (index, then Web Mercator x,y corners); writes out/heights.csv:
index, points, eave, top, middle (metres above the ground around the building)."""
import io, json, math, urllib.request
from concurrent.futures import ThreadPoolExecutor
import numpy as np, laspy
from PIL import Image, ImageDraw
BASE = "https://s3-us-west-2.amazonaws.com/usgs-lidar-public/USGS_LPC_PA_South_Central_B1_2017_LAS_2019/"
def get(path, tries=4):
    for t in range(tries):
        try: return urllib.request.urlopen(BASE+path, timeout=120).read()
        except Exception:
            if t == tries-1: raise
polys = []
for line in open("data/footprints.txt"):
    p = line.split(); polys.append((int(p[0]), [tuple(map(float, q.split(","))) for q in p[1:]]))
x0 = min(x for _, p in polys for x, y in p)-20; x1 = max(x for _, p in polys for x, y in p)+20
y0 = min(y for _, p in polys for x, y in p)-20; y1 = max(y for _, p in polys for x, y in p)+20
RES = 0.6; W, H = int((x1-x0)/RES)+1, int((y1-y0)/RES)+1
print("area", W, H)
ids = Image.new("I", (W, H), 0); d = ImageDraw.Draw(ids)
for i, p in polys: d.polygon([((x-x0)/RES, (y-y0)/RES) for x, y in p], fill=i+1)
ids = np.array(ids, dtype=np.int32)
G = 4.0; gw, gh = int((x1-x0)/G)+1, int((y1-y0)/G)+1
ground = np.full((gh, gw), np.inf, np.float32)
ept = json.loads(get("ept.json")); b = ept["bounds"]; cube = b[3]-b[0]; span = ept["span"]
depth = 0
while cube/span/2**depth > 1.0: depth += 1
print("srs", ept["srs"].get("horizontal"), "cube", cube, "span", span, "depth", depth)
def hits(key):
    z, i, j, k = key; s = cube/2**z
    return b[0]+i*s < x1 and b[0]+(i+1)*s > x0 and b[1]+j*s < y1 and b[1]+(j+1)*s > y0
nodes = []; files = ["0-0-0-0"]
while files:
    h = json.loads(get("ept-hierarchy/%s.json" % files.pop()))
    for name, count in h.items():
        key = tuple(map(int, name.split("-")))
        if key[0] > depth or not hits(key): continue
        if count == -1: files.append(name)
        elif count > 0: nodes.append(name)
print("nodes", len(nodes))
def load(name):
    las = laspy.read(io.BytesIO(get("ept-data/%s.laz" % name)))
    x = np.asarray(las.x); y = np.asarray(las.y); z = np.asarray(las.z, dtype=np.float32); c = np.asarray(las.classification)
    m = (x >= x0) & (x < x1) & (y >= y0) & (y < y1)
    x, y, z, c = x[m], y[m], z[m], c[m]
    g = c == 2
    gi = (((y[g]-y0)/G).astype(np.int64))*gw + ((x[g]-x0)/G).astype(np.int64); gz = z[g]
    r = ~np.isin(c, (2, 7, 9, 18))
    bid = ids[((y[r]-y0)/RES).astype(np.int64), ((x[r]-x0)/RES).astype(np.int64)]
    k = bid > 0
    return gi, gz, bid[k]-1, z[r][k]
B, Z = [], []; flat = ground.ravel()
with ThreadPoolExecutor(12) as ex:
    for n, (gi, gz, bid, z) in enumerate(ex.map(load, nodes)):
        np.minimum.at(flat, gi, gz); B.append(bid); Z.append(z)
        if n % 200 == 0: print("loaded", n, flush=True)
B = np.concatenate(B); Z = np.concatenate(Z)
order = np.argsort(B, kind="stable"); B, Z = B[order], Z[order]
start = np.searchsorted(B, np.arange(len(polys)+1))
done = 0
with open("out/heights.csv", "w") as out:
    out.write("index,points,eave,top,middle\n")
    for i, p in polys:
        z = Z[start[i]:start[i+1]]
        xs = [q[0] for q in p]; ys = [q[1] for q in p]
        cell = ground[max(0, int((min(ys)-y0-8)/G)):int((max(ys)-y0+8)/G)+1, max(0, int((min(xs)-x0-8)/G)):int((max(xs)-x0+8)/G)+1]
        cell = cell[np.isfinite(cell)]
        if not len(cell): continue
        h = z - np.median(cell); h = h[(h > 1.8) & (h < 45)]
        if len(h) < 8: continue
        e, m, t = np.percentile(h, (15, 55, 95))
        out.write("%d,%d,%.2f,%.2f,%.2f\n" % (i, len(h), e, t, m)); done += 1
print("measured", done, "of", len(polys), "buildings from", len(B), "roof points")
