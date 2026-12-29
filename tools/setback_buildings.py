#!/usr/bin/env python3
"""Move building footprints in src/map_vec_data.c back off streets, sidewalks and alleys.
A whole building is slid away from the road it crowds (keeping its shape); only if it is squeezed
from two sides are single corners pulled in.  Run with --check to just count."""
import re, sys, math, collections
P = "src/map_vec_data.c"; U = 0.078125
src = open(P).read()
def block(name):
    m = re.search(r"%s\[[A-Z_]*\] = \{(.*?)\n?\};" % name, src, re.S); return m
def tuples(name): return [tuple(int(x, 0) for x in t.split(",")) for t in re.findall(r"\{([^{}]*)\}", block(name).group(1))]
def nums(name): return [int(x) for x in re.findall(r"\d+", block(name).group(1))]
bld = tuples("vbld"); line = tuples("vline"); xy = nums("vbld_xy"); lxy = nums("vline_xy")
# The north end of Fulton Alley (behind South Grand) comes out of the source data as a short stub
# set at an angle: line it up with the rest of the alley.
def pts_of(t): return [(lxy[(t[0]+k)*2]*U, lxy[(t[0]+k)*2+1]*U) for k in range(t[1])]
for stub in line:
    sp = pts_of(stub)
    if stub[4] == 1 and stub[1] == 2 and math.dist(sp[0], (2933.1, 3191.7)) < 1 and math.dist(sp[1], (2879.3, 3133.4)) < 1:
        main = next(pts_of(t) for t in line if t[4] == 1 and t[1] > 2 and math.dist(pts_of(t)[-1], sp[0]) < 1)
        a, b = main[-1], main[-2]; L = math.dist(*sp); l = math.dist(a, b)
        k = (stub[0]+1)*2; lxy[k] = round((a[0]+(a[0]-b[0])/l*L)/U); lxy[k+1] = round((a[1]+(a[1]-b[1])/l*L)/U)
grid = collections.defaultdict(list)
for v, n, w, name, kind, one in line:
    if kind > 2: continue
    half = w * 0.05; need = half + (3.3 if kind == 0 else 0.4)     # sidewalk runs to half + 2.5 m, then room for a front step
    for k in range(n - 1):
        a = (lxy[(v+k)*2]*U, lxy[(v+k)*2+1]*U); b = (lxy[(v+k+1)*2]*U, lxy[(v+k+1)*2+1]*U)
        for gx in range(int((min(a[0], b[0])-need)//32), int((max(a[0], b[0])+need)//32)+1):
            for gz in range(int((min(a[1], b[1])-need)//32), int((max(a[1], b[1])+need)//32)+1):
                grid[gx, gz].append((a, b, need, half, kind))
def worst(ring):
    """deepest intrusion: (depth, push x, push z)"""
    best = (0.0, 0.0, 0.0, -1)
    for i, p in enumerate(ring):
        q = ring[(i+1) % len(ring)]; m = max(1, int(math.hypot(q[0]-p[0], q[1]-p[1])/1.0))
        for s in range(m):
            x = p[0]+(q[0]-p[0])*s/m; z = p[1]+(q[1]-p[1])*s/m
            cx = sum(r[0] for r in ring)/len(ring); cz = sum(r[1] for r in ring)/len(ring)
            for a, b, need, half, kind in grid.get((int(x//32), int(z//32)), ()):
                ux, uz = b[0]-a[0], b[1]-a[1]; l2 = ux*ux+uz*uz+1e-9
                t = max(0, min(1, ((x-a[0])*ux+(z-a[1])*uz)/l2)); dx, dz = x-a[0]-ux*t, z-a[1]-uz*t; d = math.hypot(dx, dz)
                if need-d <= best[0]: continue
                # push toward the side of the road the building's middle is on
                nx, nz = -uz/math.sqrt(l2), ux/math.sqrt(l2); side = (cx-a[0])*nx+(cz-a[1])*nz
                if side < 0: nx, nz = -nx, -nz
                depth = need - ((x-a[0])*nx+(z-a[1])*nz)
                if t <= 0 or t >= 1:                      # off the end of the piece: push straight away from it
                    if d < 1e-3: continue
                    nx, nz, depth = dx/d, dz/d, need-d
                if depth > best[0]: best = (depth, nx, nz, i)
    return best
def ring_of(b): v, t, nv = b[0], b[1], b[2]; return [(xy[(v+k)*2]*U, xy[(v+k)*2+1]*U) for k in range(nv)]
check = "--check" in sys.argv
# hand-built landmarks are found by where they stand (tools/world_vec.body.inc): leave those where they are
LM = [(-10.6,-8),(-26,2.9),(6.7,65.4),(-3.7,-65),(55,71.7),(-36.3,119.2),(129.5,-19.4),(139.1,-21.5),(2.2,89.4)]
FIXED = [(x+2560, z+2560) for x, z in LM] + [(2640.3,2473.9),(2575.3,2520.3),(2933.3,3237),(2943.8,3242.4),(2927.5,3229.3)]
def pinned(r):
    cx = sum(p[0] for p in r)/len(r); cz = sum(p[1] for p in r)/len(r)
    return any(abs(cx-x) < 1.6 and abs(cz-z) < 1.6 for x, z in FIXED)
bad = []; slid = pulled = left = 0; hist = collections.Counter()
for idx, b in enumerate(bld):
    ring = ring_of(b); d = worst(ring)[0]
    if d <= 0.25 or pinned(ring): continue
    bad.append(idx); hist[min(int(d), 8)] += 1
    if check: continue
    moved = 0.0; r = ring
    for it in range(6):
        d, nx, nz, _ = worst(r)
        if d <= 0.1 or moved + d > 9.0: break
        r = [(x+nx*(d+0.05), z+nz*(d+0.05)) for x, z in r]; moved += d
    if worst(r)[0] <= 0.25: slid += 1
    else:
        # squeezed: pull the offending corners toward the middle
        for it in range(40):
            d = worst(r)[0]
            if d <= 0.25: break
            cx = sum(p[0] for p in r)/len(r); cz = sum(p[1] for p in r)/len(r)
            r = [((x-cx)*0.94+cx, (z-cz)*0.94+cz) for x, z in r]
            d2, nx, nz, _ = worst(r)
            if d2 > 0.25: r = [(x+nx*min(d2, 0.6), z+nz*min(d2, 0.6)) for x, z in r]
        if worst(r)[0] <= 0.25: pulled += 1
        else: left += 1
    for k, (x, z) in enumerate(r): xy[(b[0]+k)*2] = max(0, min(65535, round(x/U))); xy[(b[0]+k)*2+1] = max(0, min(65535, round(z/U)))
print("buildings", len(bld), "over the line", len(bad), "by metres", sorted(hist.items()))
if not check:
    print("slid", slid, "shrunk", pulled, "still over", left)
    m = block("vbld_xy"); body = ",\n".join(",".join(map(str, xy[i:i+16])) for i in range(0, len(xy), 16))
    src = src[:m.start(1)] + "\n" + body + src[m.end(1):]
    m = block("vline_xy"); body = ",\n".join(",".join(map(str, lxy[i:i+16])) for i in range(0, len(lxy), 16))
    src = src[:m.start(1)] + "\n" + body + src[m.end(1):]
    open(P, "w").write(src)
