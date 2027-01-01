#!/usr/bin/env python3
"""Bakes a cut-scene person (mouse, bony or dutch): a MakeHuman body (CC0) posed with CMU motion capture
(no usage restrictions) into src/cine_data.c.  Usage: bake_cine_human.py MPFB2_DIR BVH_DIR WHO"""
import sys, gzip, heapq, json, numpy as np
from PIL import Image, ImageDraw, ImageFilter
MH, BV, WHO = sys.argv[1], sys.argv[2], sys.argv[3]
LO = WHO == 'bonylo'   # the lighter Bony walked around in play (the full one is for cut scenes)
if LO: WHO = 'bony'
#            height, heavy, muscular, how much to thicken
BUILD = {'mouse': (1.92, 0.75, 0.25, 1.0), 'bony': (1.80, 0.45, 0.35, 0.45), 'dutch': (1.74, 0.30, 0.25, 0.35)}
DUTCH = WHO == 'dutch'   # Bill's old crew chief: grey stubble, seed-company cap, tan work shirt
HEIGHT, HEAVY, MUSCLE, THICK = BUILD[WHO]
D = MH + '/src/mpfb/data/'
V = []; F = {}; g = None
for l in open(D + '3dobjs/base.obj'):
    p = l.split()
    if not p: continue
    if p[0] == 'v': V.append([float(x) for x in p[1:4]])
    elif p[0] == 'g': g = p[1]
    elif p[0] == 'f': F.setdefault(g, []).append([int(a.split('/')[0]) - 1 for a in p[1:]])
V = np.array(V)
def morph(name, w):
    for l in gzip.open(D + 'targets/macrodetails/%s.target.gz' % name, 'rt'):
        p = l.split()
        if len(p) == 4 and p[0].isdigit(): V[int(p[0])] += w * np.array([float(x) for x in p[1:]])
# a very large man: mostly heavy, some muscle
morph('caucasian-male-young', 1.0)
morph('universal-male-young-averagemuscle-maxweight', HEAVY)
morph('universal-male-young-maxmuscle-maxweight', MUSCLE)
def cube(n): return V[sorted({i for f in F[n] for i in f})].mean(0)
floor = V[sorted({i for f in F['body'] for i in f})][:, 1].min()
top = V[sorted({i for f in F['body'] for i in f})][:, 1].max()
S = HEIGHT / (top - floor)                                   # metres per unit
def m(p): return (p - [0, floor, 0]) * S
J = {n: m(cube('joint-' + n)) for n in ['pelvis','spine-3','spine-2','neck','head','l-shoulder','l-elbow','l-hand','r-shoulder','r-elbow','r-hand',
                                       'l-upper-leg','l-knee','l-ankle','r-upper-leg','r-knee','r-ankle','l-eye','r-eye']}
NAMES = ['pelvis','spine','chest','neck','head','uarm_l','larm_l','hand_l','uarm_r','larm_r','hand_r','thigh_l','calf_l','foot_l','thigh_r','calf_r','foot_r']
PAR = [-1,0,1,2,3, 2,5,6, 2,8,9, 0,11,12, 0,14,15]
REST = np.array([J[n] for n in ['pelvis','spine-3','spine-2','neck','head','l-shoulder','l-elbow','l-hand','r-shoulder','r-elbow','r-hand',
                                'l-upper-leg','l-knee','l-ankle','r-upper-leg','r-knee','r-ankle']])
def bone_of(n):
    s = '_l' if n.endswith('_l') else '_r' if n.endswith('_r') else ''
    for pre, b in [('upperarm','uarm'),('lowerarm','larm'),('thigh','thigh'),('calf','calf'),('foot','foot'),('ball','foot'),('hand','hand'),
                   ('thumb','hand'),('index','hand'),('middle','hand'),('ring','hand'),('pinky','hand')]:
        if n.startswith(pre): return NAMES.index(b + s)
    return NAMES.index({'Root':'pelvis','pelvis':'pelvis','spine_01':'spine','spine_02':'spine','spine_03':'chest','clavicle_l':'chest',
                        'clavicle_r':'chest','neck_01':'neck','head':'head'}[n])
W = np.zeros((len(V), len(NAMES)))
for name, lst in json.load(open(D + 'rigs/standard/weights.game_engine.json'))['weights'].items():
    for i, w in lst: W[i, bone_of(name)] += w
P = m(V)
# ---- materials
SKIN, SHIRT, PANTS, SHOE, HEAD, EYE = range(6)
dom = W.argmax(1)
def mat_of(i):
    b = NAMES[dom[i]]; p = P[i]
    if b == 'head' or (b == 'neck' and p[1] > J['neck'][1] + 0.03): return HEAD
    if b in ('neck',): return SKIN
    if b.startswith('foot'): return SHOE
    if b.startswith('thigh') or b.startswith('calf'): return PANTS
    if b in ('pelvis',) or (b == 'spine' and p[1] < J['pelvis'][1] + 0.09): return PANTS
    if b in ('spine', 'chest'): return SHIRT
    if b.startswith('uarm'):
        s = b[-1]; a, e = J[s + '-shoulder'], J[s + '-elbow']
        return SHIRT if np.dot(p - a, e - a) / np.dot(e - a, e - a) < 0.72 else SKIN
    return SKIN
MAT = np.array([mat_of(i) for i in range(len(V))])
def tris_of(name): return [t for f in F[name] for t in ([(f[0], f[1], f[2])] + ([(f[0], f[2], f[3])] if len(f) == 4 else []))]
body = tris_of('body')
# cloth sits a little proud of the skin; shoes are a size bigger
N = np.zeros_like(P)
for a, b, c in body:
    n = np.cross(P[b] - P[a], P[c] - P[a]); N[a] += n; N[b] += n; N[c] += n
N /= np.maximum(np.linalg.norm(N, axis=1), 1e-9)[:, None]
# make him properly big: thicken everything around its own bone, most of all the belly
def segment(a, b): return (J[a], J[b])
AXIS = {'pelvis': segment('pelvis', 'spine-3'), 'spine': segment('pelvis', 'spine-2'), 'chest': segment('spine-2', 'neck'), 'neck': segment('neck', 'head')}
for s in 'lr':
    AXIS.update({'uarm_' + s: segment(s + '-shoulder', s + '-elbow'), 'larm_' + s: segment(s + '-elbow', s + '-hand'),
                 'thigh_' + s: segment(s + '-upper-leg', s + '-knee'), 'calf_' + s: segment(s + '-knee', s + '-ankle')})
FAT = {'pelvis': 1.20, 'spine': 1.30, 'chest': 1.15, 'neck': 1.22, 'uarm': 1.30, 'larm': 1.18, 'thigh': 1.16, 'calf': 1.10}
move = np.zeros_like(P); total = np.maximum(W.sum(1), 1e-9)
for b, name in enumerate(NAMES):
    if name not in AXIS: continue
    a, c = AXIS[name]; ab = c - a
    k = np.clip((P - a) @ ab / np.dot(ab, ab), 0, 1)
    off = P - (a + k[:, None] * ab)
    f = (FAT[name.split('_')[0]] - 1) * THICK
    off = off * f
    if name in ('spine', 'pelvis'): off[:, 2] *= np.where(off[:, 2] > 0, 1.7, 0.8)
    move += off * (W[:, b] / total)[:, None]
P = P + move
push = np.array([{SHIRT: 0.014, PANTS: 0.010, SHOE: 0.016}.get(x, 0.0) for x in MAT])
P = P + N * push[:, None]
for i in np.nonzero(MAT == SHOE)[0]: P[i, 1] = max(P[i, 1], 0.0) if P[i, 1] > 0.02 else 0.0
# ---- simplify: collapse edges onto an existing vertex, cheapest quadric error first
def simplify(tris, target, importance):
    tris = [list(t) for t in tris]; alive = [True] * len(tris); vt = {}
    Q = {}
    for ti, t in enumerate(tris):
        a, b, c = (P[i] for i in t); n = np.cross(b - a, c - a); ar = np.linalg.norm(n)
        n = n / ar if ar > 1e-12 else n
        q = np.append(n, -np.dot(n, a)); K = np.outer(q, q) * (ar + 1e-7)
        for i in t:
            vt.setdefault(i, set()).add(ti); Q[i] = Q.get(i, 0) + K
    def nbrs(i): return {j for ti in vt[i] for j in tris[ti] if j != i}
    ver = {i: 0 for i in vt}; heap = []
    def push_edge(i, j):   # remove i, keep j
        h = np.append(P[j], 1.0)
        cost = (h @ (Q[i] + Q[j]) @ h + 2e-9 * np.sum((P[i] - P[j]) ** 2)) * importance(i)
        if MAT[i] != MAT[j]: cost = cost * 30 + 1e-7
        heapq.heappush(heap, (cost, i, j, ver[i], ver[j]))
    for i in vt:
        for j in nbrs(i): push_edge(i, j)
    n = len(tris)
    while n > target and heap:
        _, i, j, vi, vj = heapq.heappop(heap)
        if i not in vt or j not in vt or ver[i] != vi or ver[j] != vj or j not in nbrs(i): continue
        shared = vt[i] & vt[j]
        common = nbrs(i) & nbrs(j)
        if len(common) > 2: continue
        bad = False
        for ti in vt[i] - shared:
            t = tris[ti]; a, b, c = (P[k] for k in t); n0 = np.cross(b - a, c - a)
            a, b, c = (P[j if k == i else k] for k in t); n1 = np.cross(b - a, c - a)
            if np.dot(n0, n1) <= 0.2 * np.linalg.norm(n0) * np.linalg.norm(n1): bad = True; break
        if bad: continue
        for ti in list(shared):
            alive[ti] = False; n -= 1
            for k in tris[ti]: vt[k].discard(ti)
        for ti in list(vt[i]):
            tris[ti] = [j if k == i else k for k in tris[ti]]; vt[j].add(ti)
        Q[j] = Q[j] + Q[i]; del vt[i]
        ring = nbrs(j); ver[j] += 1
        for k in ring: ver[k] += 1
        for k in ring | {j}:
            for l in nbrs(k): push_edge(k, l)
    return [tuple(t) for t, a in zip(tris, alive) if a]
def part(i): return NAMES[dom[i]]
head = [t for t in body if all(MAT[i] == HEAD for i in t)]
rest = [t for t in body if not all(MAT[i] == HEAD for i in t)]
def imp(i):
    p = P[i]
    if MAT[i] == HEAD:
        if p[2] > J['head'][2] + 0.02 and abs(p[1] - J['l-eye'][1] + 0.02) < 0.09: return 6.0   # eyes, nose, mouth
        return 1.5
    if part(i).startswith('hand'): return 1.2
    return 1.0
tri = simplify(body, 1350 if LO else 3000, imp)
for side in ('l', 'r'):
    e = simplify(tris_of('helper-%s-eye' % side), 24, lambda i: 1.0)
    for t in e:
        for i in t: MAT[i] = EYE; W[i] = 0; W[i, 4] = 1
    tri += e
print('triangles', len(tri))
# ---- texture atlas 256x256
rng = np.random.default_rng(42)
A = Image.new('RGB', (256, 256), (196, 148, 122)); d = ImageDraw.Draw(A)
hp = np.array([P[i] for i in range(len(V)) if MAT[i] == HEAD and any(True for _ in [0])])
hid = sorted({i for t in tri for i in t if MAT[i] == HEAD}); hp = P[hid]
hy0, hy1 = hp[:, 1].min(), hp[:, 1].max(); hz = J['head'][2]
def huv(p, ref=None):
    a = np.arctan2(p[0], p[2] - hz)
    u = 16 + (a + np.pi) / (2 * np.pi) * 96
    return [u, np.clip((hy1 - p[1]) / (hy1 - hy0) * 126 + 1, 1, 126)]
ey = J['l-eye']; ex_u, ey_v = huv(ey)
brow_v = ey_v - 8; mouth_v = ey_v + 30; nose_v = ey_v + 16; chin_v = ey_v + 42
SK = (196, 148, 122)
# hair: cropped, receding, with a full dark beard
hair = (150, 148, 142) if DUTCH else (44, 30, 22)
beard = (128, 122, 114) if DUTCH else (58, 40, 30)
brow = (112, 108, 102) if DUTCH else (40, 27, 20)
for x in range(256 // 2):
    a = (x - 16) / 96 * 2 * np.pi - np.pi; a = (a + np.pi) % (2 * np.pi) - np.pi; f = abs(a)
    hairline = (ey_v - 27) if f < 0.75 else (ey_v - 14) if f < 1.5 else (ey_v + 18)
    for y in range(int(max(hairline, 0))): A.putpixel((x, y), hair)
    if f < 1.45:                                                         # beard from the sideburn to under the chin
        for y in range(int(ey_v + 12 + (f < 0.9) * 13 + (f < 0.28) * 8), 128):
            if not (f < 0.36 and mouth_v - 3 < y < mouth_v + 4): A.putpixel((x, y), beard)
for s in (-1, 1):
    cx = 64 + s * (ex_u - 64)
    d.ellipse([cx - 7, ey_v - 4, cx + 7, ey_v + 5], fill=(170, 118, 98))       # socket shade
    d.line([cx - 7, brow_v + (1 if s < 0 else 0), cx + 7, brow_v - 1], fill=brow, width=3)
d.line([61, ey_v + 2, 60, nose_v], fill=(166, 112, 92)); d.ellipse([58, nose_v - 2, 70, nose_v + 4], fill=(184, 126, 106))
d.ellipse([57, mouth_v - 2, 71, mouth_v + 3], fill=(150, 80, 74)); d.line([57, mouth_v, 71, mouth_v], fill=(84, 40, 36))
d.ellipse([54, mouth_v - 6, 74, mouth_v - 2], fill=beard if DUTCH else (52, 36, 27))   # moustache
if DUTCH:
    for x in range(128):                                                 # cap pulled low, bill over the eyes
        a = (x - 16) / 96 * 2 * np.pi - np.pi; a = (a + np.pi) % (2 * np.pi) - np.pi
        for y in range(int(ey_v - 17)): A.putpixel((x, y), (52, 92, 58))
        for y in range(int(ey_v - 17), int(ey_v - 11)):
            if abs(a) < 1.0: A.putpixel((x, y), (30, 52, 34))
    d.rectangle([56, int(ey_v - 30), 72, int(ey_v - 21)], fill=(226, 208, 120))
    d.line([50, nose_v + 6, 56, mouth_v - 2], fill=(150, 100, 82)); d.line([78, nose_v + 6, 72, mouth_v - 2], fill=(150, 100, 82))
for cx in (16 + 24, 16 + 72): d.ellipse([cx - 4, ey_v - 2, cx + 4, ey_v + 16], fill=(184, 130, 108))  # ears
def speckle(box, amt):
    a = np.array(A.crop(box)).astype(int); a += rng.integers(-amt, amt + 1, a.shape[:2])[..., None]
    A.paste(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), box[:2])
# shirt: burgundy bowling shirt, two cream panels, open collar, buttons
sh = (150, 122, 82) if DUTCH else (112, 30, 40); d.rectangle([128, 0, 255, 127], fill=sh)
for cx in (128 + 64 - 17, 128 + 64 + 17):
    if DUTCH: d.rectangle([cx - 8, 34, cx + 8, 52], fill=(134, 108, 70), outline=(92, 72, 46))   # flap pockets
    else: d.rectangle([cx - 5, 0, cx + 5, 127], fill=(214, 200, 168)); d.line([cx - 7, 0, cx - 7, 127], fill=(30, 22, 24))
collar = (104, 82, 52) if DUTCH else (72, 18, 26)
d.polygon([(184, 0), (200, 0), (192, 17)], fill=SK)                                 # open neck
d.line([184, 0, 192, 18], fill=collar, width=3); d.line([200, 0, 192, 18], fill=collar, width=3)
d.line([192, 18, 192, 127], fill=collar, width=2)
for y in range(40, 124, 17): d.ellipse([190, y, 195, y + 5], fill=(232, 226, 210))
if not DUTCH: d.ellipse([206, 40, 209, 43], fill=(214, 172, 60)); d.line([200, 33, 214, 33], fill=(214, 172, 60))  # gold chain glint and pocket
# trousers
d.rectangle([0, 128, 127, 255], fill=(52, 60, 82)); d.rectangle([0, 128, 127, 138], fill=(34, 24, 18)); d.rectangle([58, 129, 70, 137], fill=(196, 172, 100))
for x in (32, 64, 96): d.line([x, 139, x, 255], fill=(38, 44, 62))
d.rectangle([128, 128, 191, 191], fill=SK)                                          # bare skin
d.rectangle([128, 192, 191, 255], fill=(40, 30, 26)); d.rectangle([128, 244, 191, 255], fill=(180, 170, 150))   # shoe, sole
d.rectangle([192, 128, 255, 191], fill=(226, 222, 216)); d.ellipse([214, 150, 234, 170], fill=(92, 62, 38)); d.ellipse([220, 156, 228, 164], fill=(16, 10, 8))  # eye
d.rectangle([192, 192, 255, 255], fill=sh)                                          # sleeve
d.rectangle([192, 236, 255, 255], fill=collar if DUTCH else (214, 200, 168))
for box, a in [((0, 0, 128, 128), 6), ((128, 0, 256, 128), 5), ((0, 128, 128, 256), 9), ((128, 128, 192, 192), 7)]: speckle(box, a)
ylo, yhi = J['pelvis'][1] + 0.02, J['neck'][1] + 0.02
def above(p): return p[1] - (J['neck'][1] - 0.005 - 0.35 * (p[2] - J['neck'][2]))   # dips toward the front
def collar(i):
    """A close neckline: positive is skin, negative is shirt - a ring round the neck, lower in front."""
    p = P[i]; dy = p[1] - J['neck'][1]; z = p[2] - J['neck'][2]
    h = dy - (0.002 - 0.3 * z)
    if NAMES[dom[i]] == 'head' or dy > 0.04: return h
    return min(h, 0.1 * (1 - np.hypot(p[0], z) / 0.105))
def near_neck(t):
    if WHO == 'bony': return all(NAMES[dom[i]] in ('neck', 'chest', 'head') and abs(P[i][0]) < 0.24 and P[i][1] > J['neck'][1] - 0.16 for i in t)
    return all(NAMES[dom[i]] in ('neck', 'chest', 'head') and abs(P[i][0]) < 0.17 for i in t)
cut = {}
def between(i, j, level, field):
    global P, W, MAT, dom
    k = (min(i, j), max(i, j), level)
    if k not in cut:
        a, b = field(i) - level, field(j) - level; f = a / (a - b)
        P = np.vstack([P, P[i] + (P[j] - P[i]) * f]); W = np.vstack([W, W[i] + (W[j] - W[i]) * f])
        dom = np.append(dom, dom[i] if f < 0.5 else dom[j]); MAT = np.append(MAT, HEAD); cut[k] = len(P) - 1
    return cut[k]
def split(t, level, field):
    """-> [(triangle, is_above)]"""
    up = [field(i) > level for i in t]
    if all(up): return [(t, True)]
    if not any(up): return [(t, False)]
    lone = up.index(True) if sum(up) == 1 else up.index(False)
    a, b, c = t[lone], t[(lone + 1) % 3], t[(lone + 2) % 3]; ab, ac = between(a, b, level, field), between(a, c, level, field)
    return [((a, ab, ac), up[lone]), ((ab, b, c), not up[lone]), ((ab, c, ac), not up[lone])]
RIB = 'rib'
field = collar if WHO == 'bony' else (lambda i: above(P[i]))
done = []
for t in tri:
    if MAT[t[0]] == EYE or not near_neck(t): done.append((t, None)); continue
    for u, skin in split(t, 0.0, field):
        if skin: done.append((u, HEAD))
        elif WHO != 'bony': done.append((u, SHIRT))           # only the tee has a ribbed band
        else: done += [(v, RIB if top else SHIRT) for v, top in split(u, -0.012, field)]
tri = [t for t, _ in done]; forced = [m for _, m in done]
def uv_of(mat, i, t):
    p = P[i]
    if mat == HEAD: return huv(p)
    if mat == 'rib': return [196, 208]                        # the ribbed collar band: a dark patch of the atlas
    if mat == SHIRT:
        arm = [NAMES[dom[j]][-1] for j in t if NAMES[dom[j]].startswith('uarm')]
        if len(arm) >= 2:
            s = arm[0]; a, e = J[s + '-shoulder'], J[s + '-elbow']; k = np.dot(p - a, e - a) / np.dot(e - a, e - a)
            return [224 + (p[2] - a[2]) * 150, 194 + np.clip(k, 0, 0.75) * 80]
        if WHO == 'bony':
            fn = np.cross(P[t[1]] - P[t[0]], P[t[2]] - P[t[0]]); front = fn[2] > -0.15 * np.linalg.norm(fn)
            if not front: return [224 + np.clip(p[0], -0.3, 0.3) * 95, 194 + np.clip((yhi - p[1]) / (yhi - ylo), 0, 1) * 30]   # plain black cloth
            return [128 + 64 - 0 + p[0] / 0.52 * 126, np.clip((yhi - p[1]) / (yhi - ylo), 0, 1) * 126 + 1]
        a = np.arctan2(p[0], p[2])
        return [128 + 64 + a / (2 * np.pi) * 96, np.clip((yhi - p[1]) / (yhi - ylo), 0, 1) * 126 + 1]
    if mat == PANTS:
        a = np.arctan2(p[0], p[2])
        return [64 + a / (2 * np.pi) * 96, np.clip((J['pelvis'][1] + 0.11 - p[1]) / (J['pelvis'][1] + 0.11), 0, 1) * 126 + 129]
    if mat == SKIN: return [160 + p[0] * 40, 160 + (p[1] - 1.2) * 40]
    if mat == SHOE: return [160 + p[2] * 100, 254 - np.clip(p[1], 0, 0.12) * 500]
    c = m(cube('joint-%s-eye' % ('l' if p[0] > 0 else 'r')))
    return [224 + (p[0] - c[0]) * 1500, 160 - (p[1] - c[1]) * 1500]
ids = sorted({i for t in tri for i in t}); at = {i: k for k, i in enumerate(ids)}
corner_uv = []
for t, force in zip(tri, forced):
    mats = [MAT[i] for i in t]; mat = max(set(mats), key=mats.count) if force is None else force
    uv = [uv_of(mat, i, t) for i in t]
    if mat in (HEAD, PANTS) or (mat == SHIRT and WHO != 'bony'):
        us = [u for u, _ in uv]
        if max(us) - min(us) > 48:
            for c in uv:
                if c[0] < (64 if mat != SHIRT else 192): c[0] += 96
    corner_uv += [[np.clip(u, 0.5, 255.5) / 256, np.clip(v, 0.5, 255.5) / 256] for u, v in uv]
# two best bones per vertex
bw = []
for i in ids:
    o = np.argsort(-W[i])[:2]; a, b = W[i, o[0]], W[i, o[1]]
    bw.append((o[0], o[1], int(round(a / max(a + b, 1e-9) * 255))))
# normals on the simplified shape
NS = np.zeros((len(ids), 3))
for t in tri:
    n = np.cross(P[t[1]] - P[t[0]], P[t[2]] - P[t[0]])
    for i in t: NS[at[i]] += n
NS /= np.maximum(np.linalg.norm(NS, axis=1), 1e-9)[:, None]
# ---- motion capture
def load_bvh(path):
    tok = open(path).read().split(); i = 0; names = []; off = []; par = []; ch = []; stack = [-1]
    while tok[i] != 'MOTION':
        t = tok[i]
        if t in ('ROOT', 'JOINT'): names.append(tok[i + 1]); par.append(stack[-1]); off.append(None); ch.append([]); cur = len(names) - 1; i += 2
        elif t == 'End': i += 2; depth = 0
        elif t == '{':
            stack.append(cur); i += 1
        elif t == '}': stack.pop(); i += 1
        elif t == 'OFFSET':
            if off[cur] is None: off[cur] = np.array([float(x) for x in tok[i + 1:i + 4]])
            i += 4
        elif t == 'CHANNELS': n = int(tok[i + 1]); ch[cur] = tok[i + 2:i + 2 + n]; i += 2 + n
        else: i += 1
    nf = int(tok[i + 2]); ft = float(tok[i + 5]); data = np.array(tok[i + 6:], float).reshape(nf, -1)
    return names, off, par, ch, data, ft
def rot(axis, deg):
    c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg))
    if axis == 'X': return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
    if axis == 'Y': return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
def arc(a, b):
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b); v = np.cross(a, b); c = np.dot(a, b)
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K / (1 + c)
SRC = ['Hips','Spine','Spine1','Neck1','Head','LeftArm','LeftForeArm','LeftHand','RightArm','RightForeArm','RightHand',
       'LeftUpLeg','LeftLeg','LeftFoot','RightUpLeg','RightLeg','RightFoot']
CHILD = {5: 'LeftForeArm', 6: 'LeftHand', 8: 'RightForeArm', 9: 'RightHand', 11: 'LeftLeg', 12: 'LeftFoot', 14: 'RightLeg', 15: 'RightFoot'}
def clip(file, seconds, pick):
    names, off, par, ch, data, ft = load_bvh(BV + '/' + file)
    step = max(1, int(round(1 / 15 / ft))); frames = data[1::step]        # frame 0 is the T pose
    G = []; hips = []
    for row in frames:
        k = 0; R = [None] * len(names); pos = None
        for j in range(len(names)):
            L = np.eye(3); t = {}
            for c in ch[j]:
                if c.endswith('position'): t[c[0]] = row[k]
                else: L = L @ rot(c[0], row[k])
                k += 1
            R[j] = L if par[j] < 0 else R[par[j]] @ L
            if par[j] < 0: pos = np.array([t['X'], t['Y'], t['Z']])
        G.append([R[names.index(n)] for n in SRC]); hips.append(pos)
    n = int(seconds * 15)
    energy = [np.sum([np.abs(G[f + 1][b] - G[f][b]).sum() for b in (6, 9)]) for f in range(len(G) - 1)]
    scores = [(np.mean(energy[s:s + n]), s) for s in range(0, len(G) - n - 1, 5)]
    scores.sort(); s0 = scores[0][1] if pick == 'calm' else scores[int(len(scores) * pick)][1]
    G = G[s0:s0 + n]
    yaw = np.arctan2(np.mean([g[0][0, 2] for g in G]), np.mean([g[0][2, 2] for g in G]))
    Y = rot('Y', -np.degrees(yaw))
    C = [np.eye(3)] * len(NAMES)
    for b, child in CHILD.items():
        j = names.index(child)
        C[b] = arc(REST[b + 1] - REST[b], off[j])
    C[7] = C[6]; C[10] = C[9]
    for b, sgn in ((5, 1), (6, 1), (7, 1), (8, -1), (9, -1), (10, -1)):   # a big man's arms hang clear of his sides
        C[b] = C[b]
    out = []
    for f in range(n):
        R = [Y @ G[f][b] @ C[b] for b in range(len(NAMES))]
        for b, sgn in ((5, 1), (6, 1), (7, 1), (8, -1), (9, -1), (10, -1)): R[b] = rot('Z', sgn * 11) @ R[b]
        J2 = [REST[0].copy()]
        for b in range(1, len(NAMES)): J2.append(J2[PAR[b]] + R[PAR[b]] @ (REST[b] - REST[PAR[b]]))
        J2 = np.array(J2)
        J2[:, 1] += REST[13][1] - min(J2[13, 1], J2[16, 1])              # the lower foot stays on the floor
        T = [J2[b] - R[b] @ REST[b] for b in range(len(NAMES))]
        out.append((R, T))
    print(file, 'window', s0, 'of', len(frames))
    return out
def quat(R):
    w = np.sqrt(max(0, 1 + R[0, 0] + R[1, 1] + R[2, 2])) / 2
    x = np.sqrt(max(0, 1 + R[0, 0] - R[1, 1] - R[2, 2])) / 2; y = np.sqrt(max(0, 1 - R[0, 0] + R[1, 1] - R[2, 2])) / 2; z = np.sqrt(max(0, 1 - R[0, 0] - R[1, 1] + R[2, 2])) / 2
    x = np.copysign(x, R[2, 1] - R[1, 2]); y = np.copysign(y, R[0, 2] - R[2, 0]); z = np.copysign(z, R[1, 0] - R[0, 1])
    q = np.array([x, y, z, w]); return q / np.linalg.norm(q)
CLIPS = [('IDLE', clip('18_08.bvh', 4, 'calm')), ('TALK', clip('18_08.bvh', 5, 0.7)), ('BIG', clip('18_10.bvh', 5, 0.75)), ('LISTEN', clip('19_08.bvh', 5, 0.35))]
# the in-game walk and run (Bony only): one whole stride cycle each, cut from the capture so that it loops
STRIDE = []
def gait(file, keys=24):
    names, off, par, ch, data, ft = load_bvh(BV + '/' + file)
    G = []; hips = []; swing = []
    for row in data[1:]:
        k = 0; R = [None] * len(names); pos = None
        for j in range(len(names)):
            L = np.eye(3); t = {}
            for c in ch[j]:
                if c.endswith('position'): t[c[0]] = row[k]
                else: L = L @ rot(c[0], row[k])
                k += 1
            R[j] = L if par[j] < 0 else R[par[j]] @ L
            if par[j] < 0: pos = np.array([t['X'], t['Y'], t['Z']])
        G.append([R[names.index(n)] for n in SRC]); hips.append(pos)
    hips = np.array(hips)
    yaw = np.arctan2(np.mean([g[0][0, 2] for g in G]), np.mean([g[0][2, 2] for g in G])); Y = rot('Y', -np.degrees(yaw))
    knee = off[names.index('LeftLeg')]
    for g in G: swing.append((Y @ g[11] @ off[names.index('LeftLeg')])[2] / np.linalg.norm(knee))   # left thigh, forward
    swing = np.convolve(swing, np.ones(7) / 7, 'same')
    peaks = []
    for f in range(8, len(swing) - 8):
        if swing[f] == swing[f - 8:f + 9].max() and (not peaks or f - peaks[-1] > 45): peaks.append(f)
    assert len(peaks) >= 2, (file, peaks)
    f0, f1 = peaks[0], peaks[1]
    leg_src = np.linalg.norm(off[names.index('LeftLeg')]) + np.linalg.norm(off[names.index('LeftFoot')])
    leg = np.linalg.norm(REST[12] - REST[11]) + np.linalg.norm(REST[13] - REST[12])
    d = hips[f1] - hips[f0]; STRIDE.append(float(np.hypot(d[0], d[2]) * leg / leg_src))
    C = [np.eye(3)] * len(NAMES)
    for b, child in CHILD.items(): C[b] = arc(REST[b + 1] - REST[b], off[names.index(child)])
    C[7] = C[6]; C[10] = C[9]
    out = []; bob = []
    for i in range(keys):
        f = int(round(f0 + (f1 - f0) * i / keys))
        R = [Y @ G[f][b] @ C[b] for b in range(len(NAMES))]
        for b, sgn in ((5, 1), (6, 1), (7, 1), (8, -1), (9, -1), (10, -1)): R[b] = rot('Z', sgn * 9) @ R[b]
        J2 = [REST[0].copy()]
        for b in range(1, len(NAMES)): J2.append(J2[PAR[b]] + R[PAR[b]] @ (REST[b] - REST[PAR[b]]))
        J2 = np.array(J2)
        bob.append((hips[f][1] * leg / leg_src, min(J2[13, 1], J2[16, 1])))
        out.append((R, J2))
    # keep the hips' own rise and fall (that is what makes it smooth) and set the lowest footfall on the floor
    h = np.array([b[0] for b in bob]); h -= h.mean(); lift = REST[13][1] - min(b[1] + h[i] for i, b in enumerate(bob))
    res = []
    for i, (R, J2) in enumerate(out):
        J2 = J2 + np.array([0, h[i] + lift, 0]); res.append((R, [J2[b] - R[b] @ REST[b] for b in range(len(NAMES))]))
    print(file, 'cycle', f0, f1, 'stride %.2f m' % STRIDE[-1])
    return res
if LO: CLIPS += [('WALK', gait('07_01.bvh')), ('RUN', gait('35_17.bvh'))]
# a painted replacement (same layout, any square size) takes over when present
import os
if DUTCH:   # the flat paint as it stands, for whoever draws the real texture
    T = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'characters', WHO)
    os.makedirs(T, exist_ok=True); A.resize((1024, 1024)).save(os.path.join(T, WHO + '_template.png'))
OWN = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'characters', WHO, WHO + '_atlas.png')
print('landmarks ey_v %.1f ex_u %.1f nose_v %.1f mouth_v %.1f chin_v %.1f brow_v %.1f' % (ey_v, ex_u, nose_v, mouth_v, chin_v, brow_v))
if os.path.exists(OWN): A = Image.open(OWN).convert('RGB').resize((256, 256), Image.LANCZOS); print('using painted atlas')
pal = A.quantize(256, method=Image.MEDIANCUT, dither=Image.NONE)
A.save('/tmp/br/%s_tex.png' % WHO)
def arr(name, ty, vals, per=16):
    s = 'const %s %s[] = {\n' % (ty, name)
    for i in range(0, len(vals), per): s += ' ' + ','.join(str(v) for v in vals[i:i + per]) + ',\n'
    return s + '};\n'
OUT = '/tmp/br/cine_lo_tmp.c' if LO else 'src/cine_%s.c' % WHO
with open(OUT, 'w') as f:
    f.write('/* generated by tools/bake_cine_human.py - body: MakeHuman (CC0); movement: CMU motion capture database (mocap.cs.cmu.edu) */\n#include "cine_data.h"\n')
    f.write('static ' + arr('%s_pos' % WHO, 'short', [int(round(v * 8192)) for i in ids for v in P[i]]))
    f.write('static ' + arr('%s_nrm' % WHO, 'signed char', [int(round(v * 127)) for n in NS for v in n]))
    f.write('static ' + arr('%s_bw' % WHO, 'unsigned char', [int(v) for t in bw for v in t]))
    f.write('static ' + arr('%s_tri' % WHO, 'unsigned short', [at[i] for t in tri for i in t]))
    f.write('static ' + arr('%s_uv' % WHO, 'unsigned short', [int(round(v * 32767)) for c in corner_uv for v in c]))
    pc = pal.getpalette()[:768]; pc += [0] * (768 - len(pc))
    f.write('static ' + arr('%s_pal' % WHO, 'unsigned int __attribute__((aligned(16)))', ['0x%08xu' % (0xff000000 | pc[i*3+2] << 16 | pc[i*3+1] << 8 | pc[i*3]) for i in range(256)], 8))
    f.write('static ' + arr('%s_tex' % WHO, 'unsigned char __attribute__((aligned(16)))', list(pal.getdata()), 24))
    data = []; start = []; ln = []
    for name, c in CLIPS:
        start.append(len(data) // (17 * 7)); ln.append(len(c))
        prev = None
        for R, T in c:
            qs = [quat(r) for r in R]
            for q, t in zip(qs, T): data += [int(round(v * 32767)) for v in q] + [int(round(v * 8192)) for v in t]
    f.write('static ' + arr('%s_anim' % WHO, 'short', data, 14))
    f.write('static ' + arr('%s_rest' % WHO, 'short', [int(round(v * 8192)) for j in REST for v in j]))
    f.write('static ' + arr('%s_clip_start' % WHO, 'short', start)); f.write('static ' + arr('%s_clip_len' % WHO, 'short', ln))
    f.write('const CineModel cine_%s = { %d, %d, %s };\n' % (WHO, len(ids), len(tri), ', '.join(WHO + '_' + n for n in ['pos','nrm','bw','tri','uv','pal','tex','anim','clip_start','clip_len','rest'])))
    if STRIDE: f.write('const float cine_%s_stride[2] = { %.3ff, %.3ff };\n' % (WHO, STRIDE[0], STRIDE[1]))
if LO:
    t = open(OUT).read().replace('cine_bony =', 'cine_bonylo =').replace('bony_', 'bonylo_')
    open('src/cine_bonylo.c', 'w').write(t)
print('verts', len(ids), 'bytes about', len(ids) * 12 + len(tri) * 18 + len(data) * 2 + 66304)
