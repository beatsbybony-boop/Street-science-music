#!/usr/bin/env python3
"""Turn real Lewistown vector data into the PSP map: src/map_vec_data.c and src/map_vec.h.

Buildings: Mifflin County GIS footprints. Streets, rail, water: (c) OpenStreetMap contributors (ODbL).
Roof colours are sampled from USDA NAIP 2022 aerial imagery.
usage: gen_vector_map.py DATA_DIR   (the folder the fetch-map-data workflow publishes, gunzipped)
"""
import json, math, random, sys, collections
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

D = Path(sys.argv[1]); SRC = Path(__file__).resolve().parent.parent / "src"
R = 6378137.0
def merc(lon, lat): return (math.radians(lon)*R, R*math.log(math.tan(math.pi/4+math.radians(lat)/2)))
MX, MY = merc(-77.57488, 40.59761); K = math.cos(math.radians(40.59761))
TS, N = 2.5, 2048; SIZE = TS*N; HALF = SIZE/2
U = SIZE/65536.0                      # stored coordinate unit, metres
NODE_SUB = 16
def local(p): return ((p[0]-MX)*K+HALF, HALF-(p[1]-MY)*K)
def q(v): return max(0, min(65535, int(round(v/U))))
def inside(p, m=0): return m <= p[0] < SIZE-m and m <= p[1] < SIZE-m
def lines(g): return [g["coordinates"]] if g["type"] == "LineString" else g["coordinates"]
def polys(g): return [g["coordinates"]] if g["type"] == "Polygon" else g["coordinates"]

def simplify(pts, tol):
    if len(pts) < 3: return pts
    a, b = np.array(pts[0]), np.array(pts[-1]); ab = b-a; L = np.hypot(*ab)
    d = [abs(ab[0]*(p[1]-a[1])-ab[1]*(p[0]-a[0]))/L if L > 1e-6 else math.dist(p, pts[0]) for p in pts[1:-1]]
    i = int(np.argmax(d))+1
    if d[i-1] <= tol: return [pts[0], pts[-1]]
    return simplify(pts[:i+1], tol)[:-1] + simplify(pts[i:], tol)
def area(r): return 0.5*sum(a[0]*b[1]-b[0]*a[1] for a, b in zip(r, r[1:]+r[:1]))

def ear_clip(r):
    """triangulate a simple ring; returns index triples"""
    idx = list(range(len(r))); out = []
    s = 1 if area(r) > 0 else -1
    def cross(a, b, c): return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
    guard = 0
    while len(idx) > 3 and guard < 2000:
        guard += 1
        for k in range(len(idx)):
            i, j, l = idx[k-1], idx[k], idx[(k+1) % len(idx)]
            if s*cross(r[i], r[j], r[l]) <= 0: continue
            if any(s*cross(r[i], r[j], r[m]) >= 0 and s*cross(r[j], r[l], r[m]) >= 0 and s*cross(r[l], r[i], r[m]) >= 0
                   for m in idx if m not in (i, j, l)): continue
            out.append((i, j, l)); idx.pop(k); break
        else:
            break
    if len(idx) == 3: out.append(tuple(idx))
    return out

# ---------------- streets ----------------
WIDTH = {"motorway": 11, "trunk": 11, "primary": 11, "secondary": 10, "tertiary": 9.5, "residential": 8,
         "unclassified": 7, "service": 4}
roads, names, stubs = [], [""], []
EDGE = 30.0                                   # streets are cut here, then joined by the outer loop
def clip(pts):
    """split a polyline to the playable square -> (piece, start_was_cut, end_was_cut)"""
    lo, hi = EDGE, SIZE-EDGE
    out, cur, cut0 = [], [], False
    for a, b in zip(pts, pts[1:]):
        t0, t1 = 0.0, 1.0
        for k in (0, 1):
            d = b[k]-a[k]
            for p, q_ in ((-d, a[k]-lo), (d, hi-a[k])):
                if p == 0:
                    if q_ < 0: t1 = -1.0
                elif p < 0: t0 = max(t0, q_/p)
                else: t1 = min(t1, q_/p)
        if t0 >= t1:
            if len(cur) > 1: out.append((cur, cut0, False))
            cur = []; continue
        pa = (a[0]+(b[0]-a[0])*t0, a[1]+(b[1]-a[1])*t0); pb = (a[0]+(b[0]-a[0])*t1, a[1]+(b[1]-a[1])*t1)
        if not cur: cur, cut0 = [pa], t0 > 0
        cur.append(pb)
        if t1 < 1: out.append((cur, cut0, True)); cur = []
    if len(cur) > 1: out.append((cur, cut0, False))
    return out
bridges_raw = []
for f in json.load(open(D/"roads.geojson"))["features"]:
    p = f["properties"]; cls = p["highway"].replace("_link", "")
    if cls not in WIDTH: continue
    name = str(p.get("name") or "").upper().encode("ascii", "ignore").decode()[:40]
    if name and name not in names: names.append(name)
    ring = p.get("junction") == "roundabout"
    # OSM says one-way but the borough ordinance (233-12A) does not list these, so keep them two-way until confirmed
    UNCONFIRMED = {"WEST FOURTH STREET", "NORTH PLAZA DRIVE", "SOUTH PLAZA DRIVE", "BELLE AVENUE", "RESERVOIR LANE", "RIDGE ROAD"}
    oneway = ring or (p.get("oneway") in ("yes", "1", "-1") and name not in UNCONFIRMED)
    for l in lines(f["geometry"]):
        raw = [local(c) for c in l]
        if p.get("bridge") in ("yes", "viaduct") and p.get("highway") != "service": bridges_raw.append((raw, WIDTH[cls]))
        if p.get("oneway") == "-1": raw = raw[::-1]          # stored order = direction of travel
        w = WIDTH[cls] * (0.7 if p["highway"].endswith("_link") else 1.0)
        walk = cls in ("primary", "secondary", "tertiary", "residential")
        for part, cut0, cut1 in clip(simplify(raw, 0.4)):
            r = dict(pts=part, w=w, walk=walk, cls=cls, name=names.index(name) if name else 0, oneway=oneway, ring=ring)
            roads.append(r)
            if cls != "service":
                if cut0: stubs.append((part[0], r))
                if cut1: stubs.append((part[-1], r))

# ---------------- crosswalks and traffic lights ----------------
# from the unsimplified OSM vertices: a junction is a point where three or more street arms meet
def along(pts, i, step, dist):
    """unit direction and reach of the street leaving vertex i"""
    j = i
    while 0 <= j+step < len(pts) and math.dist(pts[i], pts[j]) < dist: j += step
    L = math.dist(pts[i], pts[j])
    return ((pts[j][0]-pts[i][0])/L, (pts[j][1]-pts[i][1])/L, L) if L > 0.5 else None
junction = collections.defaultdict(list)      # point -> arms: (direction, width, inbound, on_ring)
for r_f in json.load(open(D/"roads.geojson"))["features"]:
    pr = r_f["properties"]; cls = pr["highway"].replace("_link", "")
    if cls not in ("primary", "secondary", "tertiary", "residential", "unclassified", "trunk"): continue
    ring = pr.get("junction") == "roundabout"
    nm_ = str(pr.get("name") or "").upper().encode("ascii", "ignore").decode()[:40]
    if nm_ in ("WEST FOURTH STREET", "NORTH PLAZA DRIVE", "SOUTH PLAZA DRIVE", "BELLE AVENUE", "RESERVOIR LANE", "RIDGE ROAD") and not ring: pr = dict(pr, oneway=None)
    one = -1 if pr.get("oneway") == "-1" else 1 if ring or pr.get("oneway") in ("yes", "1") else 0
    for l in lines(r_f["geometry"]):
        pts = [local(c) for c in l]
        for i, p in enumerate(pts):
            for step in (-1, 1):
                a = along(pts, i, step, 14.0)
                if a: junction[(round(p[0], 1), round(p[1], 1))].append((a, WIDTH[cls], one == 0 or one == -step, ring))

# signals as mapped in OpenStreetMap (tools/signals.json); railway crossings are not traffic lights
clusters = []
for n in json.load(open(Path(__file__).with_name("signals.json"))):
    if n.get("tags", {}).get("railway"): continue
    p = local(merc(n["lon"], n["lat"]))
    if not inside(p, EDGE): continue
    for c in clusters:
        if math.dist(p, c[0]) < 35: c.append(p); break
    else: clusters.append([p])
signal_at, missed = set(), []
for c in clusters:
    m = (sum(p[0] for p in c)/len(c), sum(p[1] for p in c)/len(c))
    near = [(math.dist(m, k), k) for k, arms in junction.items() if len(arms) >= 3 and math.dist(m, k) < 40 and not any(a[3] for a in arms)]
    if not near:   # divided highways: the junction can sit a little further from the mapped signal
        near = [(math.dist(m, k), k) for k, arms in junction.items() if len(arms) >= 3 and math.dist(m, k) < 90 and not any(a[3] for a in arms)]
    if near: signal_at.add(min(near)[1])
    else: missed.append((round(m[0]-HALF), round(HALF-m[1])))
print(f"signals: {len(signal_at)} junctions placed, {len(missed)} mapped points with no street junction nearby (east,north m): {missed}")

xings = []
for p, arms in sorted(junction.items()):
    on_ring = any(a[3] for a in arms)
    if len(arms) < 3 or not inside(p, EDGE+8) or (math.dist(p, (HALF, HALF)) > 1100 and p not in signal_at): continue
    light = p in signal_at
    for k, ((dx, dz, L), w, inbound, ring) in enumerate(arms):
        if ring: continue                                        # never stripe across the roundabout itself
        cross = max((ow for j, ((ox, oz, _), ow, _, _) in enumerate(arms) if j != k and abs(ox*dx+oz*dz) < 0.85), default=w)
        off = cross/2+(5.0 if on_ring else 2.0)
        if L < off+1: continue
        c = (p[0]+dx*off, p[1]+dz*off)
        if any(math.dist(c, (x[0], x[1])) < 6 for x in xings): continue
        flags = (1 if light else 0) | (2 if on_ring else 0) | (4 if inbound else 0)
        xings.append((c[0], c[1], math.atan2(dz, dx), w/2, flags))
print(f"crosswalks {len(xings)}  yield entries {sum(1 for x in xings if x[4] & 2 and x[4] & 4)}")

# ---------------- buildings ----------------
naip = np.asarray(Image.open(D/"naip.jpg").convert("RGB"), dtype=np.float32)
BOX = (-8638896.14, 4949869.19, -8632296.14, 4956469.19); PPM = naip.shape[1]/(BOX[2]-BOX[0])
def aerial(x, z):
    X = (x-HALF)/K+MX; Y = MY-(z-HALF)/K
    px, py = int((X-BOX[0])*PPM), int((BOX[3]-Y)*PPM)
    if not (1 <= px < naip.shape[1]-1 and 1 <= py < naip.shape[0]-1): return (120, 110, 105)
    c = naip[py-1:py+2, px-1:px+2].reshape(-1, 3).mean(0)
    g = c.mean(); c = np.clip((g + (c-g)*1.35)*0.95, 40, 225)   # punch up the washed-out photo
    return tuple(int(v) for v in c)

buildings = []
mon = (HALF, HALF)
rng = random.Random(7)
for f in json.load(open(D/"buildings.geojson"))["features"]:
    for poly in polys(f["geometry"]):
        ring = [local(c) for c in poly[0]]
        if len(ring) > 1 and math.dist(ring[0], ring[-1]) < 0.05: ring = ring[:-1]
        if len(ring) < 3 or not all(inside(c, 2) for c in ring): continue
        ring = simplify(ring+[ring[0]], 0.35)[:-1]
        if len(ring) < 3 or len(ring) > 60: ring = ring[:60]
        a = area(ring)
        if abs(a) < 12: continue
        if a < 0: ring = ring[::-1]; a = -a
        tris = ear_clip(ring)
        if not tris: continue
        cx = sum(p[0] for p in ring)/len(ring); cz = sum(p[1] for p in ring)/len(ring)
        downtown = math.dist((cx, cz), mon) < 330
        if a < 55: kind, floors, style = 2, 1, rng.choice([16, 17, 8])            # garage / shed
        elif downtown and a > 90: kind, floors, style = 1, rng.choice([2, 3, 3, 4]), rng.choice([0, 1, 2, 3, 4, 5, 9, 10, 11, 12])
        elif a > 700: kind, floors, style = 1, rng.choice([1, 2]), rng.choice([2, 3, 4, 5, 13, 14])
        else: kind, floors, style = 0, 2, rng.choice([6, 7, 8, 16, 17, 0])         # house
        buildings.append(dict(ring=ring, tris=tris, floors=floors, style=style, kind=kind,
                              roof=aerial(cx, cz), cx=cx, cz=cz))

# ---------------- water & rail ----------------
hydro = json.load(open(D/"hydro.json"))["layers"]
water_polys, water_lines, rails = [], [], []
for f in hydro.get("waterbody", []):
    if not f.get("geometry") or f["geometry"]["type"] not in ("Polygon", "MultiPolygon"): continue
    for p in polys(f["geometry"]): water_polys.append([local(c) for c in p[0]])
for f in hydro.get("flowline", []):
    if not f.get("geometry"): continue
    tags = f.get("properties") or {}
    nm = json.dumps(tags).lower()
    w = 55 if "juniata" in nm else 14 if "kishacoquillas" in nm else 4
    for l in lines(f["geometry"]): water_lines.append((simplify([local(c) for c in l], 0.8), w))
for key in ("active_rail",):
    for f in hydro.get(key, []):
        if f.get("geometry"):
            for l in lines(f["geometry"]): rails.append(simplify([local(c) for c in l], 0.3))

# ---------------- outer loop: join the streets that leave the map ----------------
import heapq
G = 8.0; GN = int(SIZE/G); BAND = int(260/G)
cost_img = Image.new("L", (GN, GN), 10); cd = ImageDraw.Draw(cost_img)
def gp(p): return (p[0]/G, p[1]/G)
for p in water_polys: cd.polygon([gp(c) for c in p], fill=90)
for l, w in water_lines: cd.line([gp(c) for c in l], fill=90, width=max(1, int(w/G)))
for r in roads:
    if r["cls"] != "service": cd.line([gp(c) for c in r["pts"]], fill=6, width=1)
for b in buildings: cd.polygon([gp(c) for c in b["ring"]], fill=0, outline=0)
cost = np.asarray(cost_img).astype(np.int32)
def edge_dist(x, y): return min(x, y, GN-1-x, GN-1-y)
def open_cell(p):
    x, y = int(p[0]/G), int(p[1]/G)
    for rad in range(0, 12):
        c = [(x+i, y+j) for i in range(-rad, rad+1) for j in range(-rad, rad+1) if 0 <= x+i < GN and 0 <= y+j < GN and cost[y+j, x+i] > 0]
        if c: return min(c, key=lambda q_: math.dist(q_, (x, y)))
def route(a, b):
    todo, best, came = [(0, 0, a)], {a: 0}, {}
    while todo:
        _, g, v = heapq.heappop(todo)
        if v == b:
            path = [v]
            while v in came: v = came[v]; path.append(v)
            return path[::-1]
        if g > best[v]: continue
        for dx, dy in ((1,0),(-1,0),(0,1),(0,-1),(1,1),(1,-1),(-1,1),(-1,-1)):
            n = (v[0]+dx, v[1]+dy)
            if not (0 <= n[0] < GN and 0 <= n[1] < GN) or edge_dist(*n) < int(EDGE/G): continue
            c = int(cost[n[1], n[0]])
            if not c or (dx and dy and (not cost[v[1], n[0]] or not cost[n[1], v[0]])): continue
            if edge_dist(*n) > BAND: c *= 4                      # stay near the edge when possible
            ng = g + c*(14 if dx and dy else 10)
            if ng < best.get(n, 1 << 60):
                best[n] = ng; came[n] = v
                heapq.heappush(todo, (ng + int(math.dist(n, b)*60), ng, n))
    return None
def around(p):
    """position along the square's edge, clockwise from the north-west corner"""
    x, z = p; d = {z: x, SIZE-x: SIZE+z, SIZE-z: 2*SIZE+(SIZE-x), x: 3*SIZE+(SIZE-z)}
    return d[min(d)]
ends = []
for p, r in sorted(stubs, key=lambda s_: around(s_[0])):
    if not ends or math.dist(p, ends[-1]) > 40: ends.append(p)
loop_m, failed = 0.0, 0
for a, b in zip(ends, ends[1:]+ends[:1]):
    ca, cb = open_cell(a), open_cell(b)
    path = route(ca, cb) if ca and cb else None
    if not path: failed += 1; continue
    pts = [a] + [((x+0.5)*G, (y+0.5)*G) for x, y in path[1:-1]] + [b]
    pts = simplify(pts, 7.0)
    loop_m += sum(math.dist(u, v) for u, v in zip(pts, pts[1:]))
    if "OUTER LOOP" not in names: names.append("OUTER LOOP")
    roads.append(dict(pts=pts, w=9.5, walk=False, cls="connector", name=names.index("OUTER LOOP"), oneway=False, ring=False))
print(f"cut streets {len(stubs)} -> {len(ends)} joining points, outer loop {loop_m/1000:.1f} km, {failed} gaps not joined")

# ---------------- places, carried over from the PS1-derived map ----------------
ctrl = [(216,128,-77.57488,40.59761),(211,140,-77.57429,40.59696),(34,221,-77.5803,40.5882),(265,318,-77.56368,40.59113),(279,493,-77.55650,40.58454)]
A = np.array([[c[0], c[1], 1] for c in ctrl]); B = np.array([local(merc(c[2], c[3])) for c in ctrl])
M = np.linalg.lstsq(A, B, rcond=None)[0]
def legacy(tx, ty): return tuple(np.array([tx, ty, 1]) @ M)
resid = [math.dist(legacy(c[0], c[1]), B[i]) for i, c in enumerate(ctrl)]
print("legacy->real fit residual (m):", [round(r, 1) for r in resid])

# ---------------- collision/ground raster (same rules the game builds at load) ----------------
occ = Image.new("L", (N, N), 0); d = ImageDraw.Draw(occ)
def tp(p): return (p[0]/TS, p[1]/TS)
for p in water_polys: d.polygon([tp(c) for c in p], fill=1)
for l, w in water_lines: d.line([tp(c) for c in l], fill=1, width=max(1, int(w/TS)))
for b in buildings: d.polygon([tp(c) for c in b["ring"]], fill=2)
for r in roads: d.line([tp(c) for c in r["pts"]], fill=3, width=max(2, int(round(r["w"]/TS))))
occ = np.asarray(occ)
free = np.argwhere(occ == 3)[:, ::-1]           # road tiles (x, y)
def snap(p):
    t = np.array([p[0]/TS, p[1]/TS]); i = int(np.argmin(((free-t)**2).sum(1))); return (int(free[i][0]), int(free[i][1]))

# speedway: nearest big open field to the south-west corner
blocked = (occ != 0).astype(np.int32); integ = np.zeros((N+1, N+1), np.int64); integ[1:, 1:] = blocked.cumsum(0).cumsum(1)
hw, hh = int(85/TS), int(145/TS); best = None
for cy in range(hh+4, N-hh-4, 8):
    for cx in range(hw+4, N-hw-4, 8):
        n = integ[cy+hh, cx+hw]-integ[cy-hh, cx+hw]-integ[cy+hh, cx-hw]+integ[cy-hh, cx-hw]
        if n: continue
        score = math.dist((cx, cy), (N*0.2, N*0.8))
        if best is None or score < best[0]: best = (score, cx, cy)
if not best: raise SystemExit("no open field for the speedway")
spw = (best[1], best[2])
rx, rz = 60.0, 100.0
oval = [(spw[0]*TS+math.cos(t)*rx*0.7, spw[1]*TS+math.sin(t)*rz*0.8) for t in np.linspace(0, 2*math.pi, 33)]
access_to = snap((spw[0]*TS, spw[1]*TS))
access = [(spw[0]*TS+rx*0.7, spw[1]*TS), ((access_to[0]+0.5)*TS, (access_to[1]+0.5)*TS)]
roads.append(dict(pts=oval, w=14, walk=False, cls="dirt", name=0, oneway=False, ring=False))
roads.append(dict(pts=access, w=7, walk=False, cls="dirt", name=0, oneway=False, ring=False))

# ---------------- traffic graph ----------------
node_id, pos, adj = {}, [], collections.defaultdict(set)     # adj: legal direction of travel only
degree = collections.defaultdict(set)
how, oneway_edge = collections.defaultdict(set), set()
def node(p):
    k = (round(p[0]/1.5), round(p[1]/1.5))
    if k not in node_id: node_id[k] = len(pos); pos.append(p)
    return node_id[k]
for r in roads:
    if r["cls"] == "service": continue
    for a, b in zip(r["pts"], r["pts"][1:]):
        if not (inside(a, 6) and inside(b, 6)): continue
        n = max(1, int(math.ceil(math.dist(a, b)/45.0)))
        prev = node(a)
        for i in range(1, n+1):
            cur = node((a[0]+(b[0]-a[0])*i/n, a[1]+(b[1]-a[1])*i/n))
            if cur != prev and (cur in degree[prev] or (len(degree[prev]) < 6 and len(degree[cur]) < 6)):
                degree[prev].add(cur); degree[cur].add(prev)
                adj[prev].add(cur); how[(prev, cur)].add(r["name"])
                if not r["oneway"]: adj[cur].add(prev); how[(cur, prev)].add(r["name"])
                else: oneway_edge.add((prev, cur))
            prev = cur
clash = collections.Counter()
for (a_, b_) in oneway_edge:
    if (b_, a_) in how:
        clash[tuple(sorted(names[i] for i in how[(a_, b_)] | how[(b_, a_)]))] += 1
print("one-way links that also have a legal reverse:", sum(clash.values()), dict(clash))
def strong_components():
    """Tarjan, iterative: groups of nodes a car can drive around in without getting trapped"""
    index, low, on, stack, out, i = {}, {}, set(), [], [], 0
    for s0 in range(len(pos)):
        if s0 in index: continue
        work = [(s0, iter(sorted(adj[s0])))]; index[s0] = low[s0] = i; i += 1; stack.append(s0); on.add(s0)
        while work:
            v, it = work[-1]
            for w in it:
                if w not in index:
                    index[w] = low[w] = i; i += 1; stack.append(w); on.add(w); work.append((w, iter(sorted(adj[w])))); break
                if w in on: low[v] = min(low[v], index[w])
            else:
                work.pop()
                if work: low[work[-1][0]] = min(low[work[-1][0]], low[v])
                if low[v] == index[v]:
                    comp = []
                    while True:
                        w = stack.pop(); on.discard(w); comp.append(w)
                        if w == v: break
                    out.append(comp)
    return out
comps = strong_components()
keep = sorted(max(comps, key=len)); ren = {o: i for i, o in enumerate(keep)}
nodes = [pos[o] for o in keep]; links = [sorted(ren[w] for w in adj[o] if w in ren) for o in keep]
print(f"drivable network keeps {len(keep)} of {len(pos)} nodes")

# ---------------- paved or green, per 5 m cell, from the aerial ----------------
CN = int(SIZE/5)
xs = (np.arange(CN)+0.5)*5.0
px = np.clip(((((xs-HALF)/K+MX)-BOX[0])*PPM).astype(int), 0, naip.shape[1]-1)
py = np.clip(((BOX[3]-(MY-(xs-HALF)/K))*PPM).astype(int), 0, naip.shape[0]-1)
s = naip[py][:, px]
exg = 2*s[..., 1]-s[..., 0]-s[..., 2]
dt = np.hypot(*np.meshgrid(xs-HALF, xs-HALF)) < 320
paved = ((exg < 17) & (s.mean(2) > 70)) | (dt & (exg < 30))
paved = np.asarray(Image.fromarray((paved*255).astype(np.uint8)).filter(__import__("PIL.ImageFilter", fromlist=["x"]).MedianFilter(3))) > 127
# tidy the mask: drop specks and small yard blotches (shadows, bare soil, driveways) and round off jagged edges, keep real lots
from scipy import ndimage as _ndi
_lab, _nl = _ndi.label(paved)
_sz = np.bincount(_lab.ravel(), minlength=_nl+1)
_keep = _sz >= 40; _keep[0] = False
paved = _keep[_lab]
paved = _ndi.binary_opening(paved, structure=np.ones((3, 3), bool))
paved = _ndi.median_filter(paved.astype(np.uint8), size=5) > 0
cover = np.packbits(paved, axis=1, bitorder="little").flatten().tolist()
print("paved share %.2f" % paved.mean())

# ---------------- emit ----------------
def arr(vals, per=16): return "{\n" + ",\n".join(",".join(map(str, vals[i:i+per])) for i in range(0, len(vals), per)) + "}"
xy, bl, tri = [], [], []
for b in buildings:
    bl.append("{%d,%d,%d,%d,%d,%d,%d,0x%06x}" % (len(xy)//2, len(tri)//3, len(b["ring"]), len(b["tris"]), b["floors"], b["style"], b["kind"],
              b["roof"][0] | b["roof"][1] << 8 | b["roof"][2] << 16))
    for p in b["ring"]: xy += [q(p[0]), q(p[1])]
    for t in b["tris"]: tri += list(t)
lxy, ln = [], []
def add_line(pts, w, kind, name=0, oneway=False):
    ln.append("{%d,%d,%d,%d,%d,%d}" % (len(lxy)//2, len(pts), int(w*10), name, kind, oneway))
    for p in pts: lxy.extend([q(min(max(p[0], 0), SIZE-U)), q(min(max(p[1], 0), SIZE-U))])
# kinds (draw order): 0 sidewalk+road street, 1 alley, 2 dirt, 3 water, 4 rail
for r in roads: add_line(r["pts"], r["w"], 2 if r["cls"] == "dirt" else 1 if not r["walk"] and r["cls"] == "service" else 0 if r["walk"] else 5, r["name"], r["oneway"])
for l, w in water_lines: add_line(l, w, 3)
for l in rails: add_line(l, 3.2, 4)
wp, wxy = [], []
for p in water_polys:
    if len(p) > 1 and math.dist(p[0], p[-1]) < 0.05: p = p[:-1]
    p = simplify(p+[p[0]], 2.0)[:-1]
    if len(p) < 3 or len(p) > 1500: continue
    wp.append((len(wxy)//2, len(p)))
    for c in p: wxy += [q(min(max(c[0], 0), SIZE-U)), q(min(max(c[1], 0), SIZE-U))]

spot_names = ["MONUMENT SQUARE", "MIDDLE ROAD SPEEDWAY", "MITCHELL FIELD", "EMBASSY THEATRE", "TRAIN STATION", "STONE ARCH BRIDGE"]
spots = [snap(legacy(216,128)), spw, snap(legacy(265,318)), snap(legacy(211,140)), snap(legacy(34,221)), snap(legacy(279,493))]
svcs = [snap(legacy(*p)) for p in [(157,102),(271,147),(229,72),(190,260),(196,261)]]
picks = [snap(legacy(x, y))+(k,) for x, y, k in [(238,124,1),(228,156,2),(188,156,3),(174,102,7),(223,73,8),(287,113,4),(259,195,5),(164,198,6),(123,96,0),(214,22,0),(329,81,1),(306,218,2),(156,252,0),(79,102,3),(179,15,7),(361,33,4)]]
parked = [(k,)+snap(legacy(x, y))+(h,) for k, x, y, h in [(0,223,125,0),(2,215,140,0),(5,253,318,0),(7,161,102,0),(6,42,220,1024),(0,278,483,0)]]
places = [(n, snap(legacy(x, y)), r) for n, x, y, r in [("MONUMENT SQUARE",218,127,12),("DOWNTOWN",218,127,60),("EMBASSY THEATER",211,137,5),("MIFFLIN COUNTY COURTHOUSE",184,131,5),("DOWNTOWN OIP AND GRILLE",233,134,5),("CVS PHARMACY",232,118,5),("D AND E TOYS AND COLLECTABLES",256,138,5),("MILLER CINEMAS 6",194,131,5),("MIFFLIN COUNTY LIBRARY",193,83,5),("MITCHELL FIELD",265,318,28),("TRAIN STATION",34,221,24),("STONE ARCH PARK",279,493,24)]]
places.append(("SPEEDWAY", spw, 40))
start = snap((HALF-25, HALF+18))

def cstr(l): return "{" + ",".join('"%s"' % s for s in l) + "}"
def tup(t): return "{" + ",".join(map(str, t)) + "}"
_dem = json.load(open(Path(__file__).with_name("dem.json")))
DEM_N = _dem["n"]; DEM_STEP = _dem["step"]; _dm = _dem["dm"]; _ref = _dm[(DEM_N//2)*DEM_N + DEM_N//2]
_rel = [v - _ref for v in _dm]
def _dem_at(x, z):
    fx = min(max(x/DEM_STEP, 0), DEM_N-1.001); fz = min(max(z/DEM_STEP, 0), DEM_N-1.001); i, j = int(fx), int(fz); fx -= i; fz -= j
    a, b, d, e = (_rel[j*DEM_N+i], _rel[j*DEM_N+i+1], _rel[(j+1)*DEM_N+i], _rel[(j+1)*DEM_N+i+1])
    return (a+fx*(b-a)+fz*(e-b) if fx >= fz else a+fx*(e-d)+fz*(d-a))/10.0
bridge_segs = []
for pts, w in bridges_raw:
    pts = [p for p in pts if 0 <= p[0] < SIZE and 0 <= p[1] < SIZE]
    if len(pts) < 2: continue
    L = [0.0]
    for a, b in zip(pts, pts[1:]): L.append(L[-1]+math.dist(a, b))
    if L[-1] < 14: continue
    ha, hb = _dem_at(*pts[0]), _dem_at(*pts[-1])
    for k in range(len(pts)-1):
        f0, f1 = L[k]/L[-1], L[k+1]/L[-1]
        bridge_segs.append((pts[k][0], pts[k][1], pts[k+1][0], pts[k+1][1], ha+(hb-ha)*f0, ha+(hb-ha)*f1, w/2+3.0))
print("bridge segments", len(bridge_segs))
H = f"""/* generated by tools/gen_vector_map.py - buildings: Mifflin County GIS; streets (c) OpenStreetMap contributors */
#ifndef MAP_VEC_H
#define MAP_VEC_H
#include <stdint.h>
#include "tiles.h"
#define MAP_W {N}
#define MAP_H {N}
#define MAP_METRES_PER_TILE {TS}f
#define MAP_U {U:.10f}f
#define NODE_SUB {NODE_SUB}.0f
#define DEM_N {DEM_N}
#define N_BRIDGE {len(bridge_segs)}
typedef struct {{ float ax, az, bx, bz, ha, hb, hw; }} VBridge;
extern const VBridge vbridge[N_BRIDGE+1];
#define DEM_STEP {DEM_STEP}f
typedef struct {{ uint32_t v; uint32_t t; uint8_t nv, nt, floors, style, kind; uint32_t roof; }} VBld;
typedef struct {{ uint32_t v; uint16_t n, w_dm, name; uint8_t kind, oneway; }} VLine;
/* crosswalk: centre, direction away from the junction as 0..255 of a turn, half width in dm,
   flags: 1 traffic light, 2 roundabout entry (yield), 4 traffic comes in from this arm */
typedef struct {{ uint16_t x, z; uint8_t ang, hw_dm, flags; }} VXing;
#define N_XING {len(xings)}
extern const VXing vxing[N_XING];
#define N_BLD {len(bl)}
#define N_LINES {len(ln)}
#define N_WPOLY {len(wp)}
extern const VBld vbld[N_BLD]; extern const uint16_t vbld_xy[]; extern const uint8_t vbld_tri[];
extern const VLine vline[N_LINES]; extern const uint16_t vline_xy[];
extern const uint32_t wpoly[][2]; extern const uint16_t wpoly_xy[];
/* two tiles per byte: 3 bits of ground class plus a building bit; filled by world_init */
extern uint8_t map_g[MAP_H][MAP_W/2];
static const uint8_t ground_class[8] = {{T_ROAD, T_WALK, T_GRASS, T_WATER0, T_RAIL, T_DIRT_TRACK, T_GRASS, T_GRASS}};
static inline int map_nib(int x, int y) {{ return (map_g[y][x >> 1] >> ((x & 1) * 4)) & 15; }}
static inline void map_set(int x, int y, int v) {{ uint8_t *p = &map_g[y][x >> 1]; int s = (x & 1) * 4; *p = (uint8_t)((*p & ~(15 << s)) | (v << s)); }}
#define MAP_GROUND(x, y) (ground_class[map_nib((x), (y)) & 7])
#define MAP_HT(x, y) (map_nib((x), (y)) >> 3)
#define COVER_N {CN}
extern const uint8_t cover_paved[COVER_N*COVER_N/8];
#define N_NODES {len(nodes)}
#define GIS_CORE_NODES {len(nodes)}
extern const int16_t dem_dm[DEM_N*DEM_N];
extern const uint16_t node_pos[N_NODES][2];
extern const int16_t node_link[N_NODES][6];
extern const char *const street_name[{len(names)}];
#define N_STREETS {len(names)}
extern const char *const spot_name[6]; extern const uint16_t spot_pos[6][2];
extern const char *const svc_name[5]; extern const uint16_t svc_pos[5][2];
#define N_PICKUPS {len(picks)}
extern const uint16_t pickup_pos[N_PICKUPS][3];
#define N_PARKED {len(parked)}
extern const int16_t parked_pos[N_PARKED][4];
#define N_PLACES {len(places)}
extern const char *const place_name[N_PLACES]; extern const uint16_t place_pos[N_PLACES][3];
#define MON_X {int(HALF/TS)}
#define MON_Y {int(HALF/TS)}
#define COURT_X {places[3][1][0]}
#define COURT_Y {places[3][1][1]}
#define START_X {start[0]}
#define START_Y {start[1]}
#define SPW_X {spw[0]}
#define SPW_Y {spw[1]}
#define SPW_RX {int(rx*16)}
#define SPW_RY {int(rz*16)}
#endif
"""
C = ['/* generated by tools/gen_vector_map.py */', '#include "map_vec.h"',
     "const VBld vbld[N_BLD] = " + arr(bl, 4) + ";", "const uint16_t vbld_xy[] = " + arr(xy) + ";", "const uint8_t vbld_tri[] = " + arr(tri, 30) + ";",
     "const VLine vline[N_LINES] = " + arr(ln, 6) + ";", "const uint16_t vline_xy[] = " + arr(lxy) + ";",
     "const VXing vxing[N_XING] = " + arr(["{%d,%d,%d,%d,%d}" % (q(x), q(z), int(round(a/(2*math.pi)*256)) & 255, int(h*10), l) for x, z, a, h, l in xings], 6) + ";",
     "const uint32_t wpoly[][2] = " + arr([tup(t) for t in wp] or ["{0,0}"], 6) + ";", "const uint16_t wpoly_xy[] = " + arr(wxy or [0]) + ";",
     "const uint8_t cover_paved[COVER_N*COVER_N/8] = " + arr(cover, 32) + ";",
     "const VBridge vbridge[N_BRIDGE+1] = {" + ",".join("{%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f}" % t for t in bridge_segs+[(0,0,0,0,0,0,0)]) + "};",
     "const int16_t dem_dm[DEM_N*DEM_N] = " + arr(_rel, 24) + ";",
     "const uint16_t node_pos[N_NODES][2] = " + arr([tup((int(p[0]/TS*NODE_SUB), int(p[1]/TS*NODE_SUB))) for p in nodes], 8) + ";",
     "const int16_t node_link[N_NODES][6] = " + arr([tup((l+[-1]*6)[:6]) for l in links], 4) + ";",
     f"const char *const street_name[{len(names)}] = " + cstr(names) + ";",
     "const char *const spot_name[6] = " + cstr(spot_names) + ";", "const uint16_t spot_pos[6][2] = " + arr([tup(s) for s in spots], 6) + ";",
     'const char *const svc_name[5] = ' + cstr(["SURPLUS GUNS", "BONY'S BODY SHOP", "HOSPITAL", "BONY'S HOUSE", "BONY'S GARAGE"]) + ";",
     "const uint16_t svc_pos[5][2] = " + arr([tup(s) for s in svcs], 5) + ";",
     "const uint16_t pickup_pos[N_PICKUPS][3] = " + arr([tup(s) for s in picks], 4) + ";",
     "const int16_t parked_pos[N_PARKED][4] = " + arr([tup(s) for s in parked], 3) + ";",
     "const char *const place_name[N_PLACES] = " + cstr([p[0] for p in places]) + ";",
     "const uint16_t place_pos[N_PLACES][3] = " + arr([tup(p[1]+(p[2],)) for p in places], 4) + ";"]
(SRC/"map_vec.h").write_text(H); (SRC/"map_vec_data.c").write_text("\n".join(C)+"\n")
print(f"buildings {len(bl)}  lines {len(ln)}  water polys {len(wp)}  nodes {len(nodes)} (largest of {len(comps)} groups)  streets {len(names)}  speedway tile {spw}")

# buildings back off the streets, and the stub of Fulton Alley straightened
import subprocess, sys
subprocess.run([sys.executable, "tools/setback_buildings.py"], check=True)
