#!/usr/bin/env python3
"""Street cars from the five-view sheets in assets/vehicles/street-cars.
Writes src/car_tex.c: one 256x256 8-bit sheet and a near and far body mesh per car, plus the wheel sheet.
Each body is cut to the side-view outline (wheel arches included) and widened to the top and front views."""
from pathlib import Path
import colorsys
import numpy as np
from PIL import Image
from pal8 import emit

root = Path(__file__).resolve().parent.parent
D = root / "assets/vehicles/street-cars"
# name, length m, width m, ground clearance of the sill m, belt line (image row in the first side view), wheel sheet face
CARS = [  # order matches CARTEX_* in car_tex.h
    ("sedan", 4.5, 1.86, 0.24, 120, 3), ("coupe", 4.5, 1.84, 0.23, 117, 4), ("pickup", 5.0, 2.00, 0.36, 112, 9),
    ("trooper", 5.0, 1.96, 0.26, 128, 7), ("police", 4.7, 1.84, 0.24, 128, 7), ("suv", 4.7, 1.94, 0.30, 120, 8),
    ("beetle", 4.1, 1.76, 0.28, 108, 1), ("lowrider", 5.1, 2.00, 0.22, 113, 0), ("wagon", 4.7, 1.88, 0.32, 117, 2),
    ("riviera", 5.0, 1.86, 0.25, 122, 6),
    ("van", 5.2, 2.04, 0.34, 127, 2), ("candy", 5.2, 2.04, 0.34, 110, 7),
]
# police light bars: rectangle in the top view, and the roof row of the first side view under the bar
BARS = {"trooper": ((455, 621, 493, 777), 62), "police": ((456, 679, 499, 850), 65)}
BED = {"pickup": (482, 776)}   # open bed: columns of the top view

def load(name):
    return np.asarray(Image.open(D / (name + ".jpg")).convert("RGB")).astype(np.uint8)

def runs(flags, gap, least):
    out = []
    for i in np.where(flags)[0]:
        if out and i - out[-1][1] <= gap: out[-1][1] = i
        else: out.append([i, i])
    return [(int(a), int(b) + 1) for a, b in out if b - a >= least]

def median(a, k):
    p = np.pad(a, k // 2, mode="edge")
    return np.array([np.median(p[i:i + k]) for i in range(len(a))])

def bleed(img, mask, steps=12):
    """spread the paint into the black around it so that edges do not sample background"""
    img = img.astype(float); mask = mask.copy()
    for _ in range(steps):
        tot = np.zeros_like(img); n = np.zeros(mask.shape)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            m = np.roll(mask, (dy, dx), (0, 1))
            tot += np.roll(img, (dy, dx), (0, 1)) * m[:, :, None]; n += m
        new = (~mask) & (n > 0)
        img[new] = tot[new] / n[new][:, None]; mask |= new
    return np.uint8(img)

def simplify(cols, curves, tol):
    """Douglas-Peucker over several outlines at once: the columns that have to be kept"""
    keep = {0, len(cols) - 1}
    def rec(a, b):
        if b - a < 2: return
        worst, at = 0, None
        for c in curves:
            line = np.interp(cols[a:b + 1], [cols[a], cols[b]], [c[a], c[b]])
            d = np.abs(c[a:b + 1] - line); i = int(d.argmax())
            if d[i] > worst: worst, at = d[i], a + i
        if worst > tol and 0 < at - a and at < b:
            keep.add(at); rec(a, at); rec(at, b)
    rec(0, len(cols) - 1)
    return sorted(keep)

BEVEL = 0.13   # m

def car(name, L, W, clear, beltrow, wheel):
    a = load(name); H, Wd = a.shape[:2]
    mask = a.max(2) > 6
    rows = runs(mask.sum(1) > 12, 6, 60)
    assert len(rows) == 4, (name, rows)
    (s0, s1, top, ends) = rows
    atlas = Image.new("RGB", (256, 256), (10, 10, 12))

    # ---- the two side views: outline per column, in metres
    def side(band):
        y0, y1 = band
        m = mask[y0:y1]
        xs = runs(m.sum(0) > 6, 10, 200)[0]
        col = m[:, xs[0]:xs[1]]
        hi = np.array([np.argmax(c) if c.any() else len(c) for c in col.T]) + y0
        lo = np.array([len(c) - np.argmax(c[::-1]) if c.any() else 0 for c in col.T]) + y0
        return xs, median(hi, 9), median(lo, 7)
    x0, hi0, lo0 = side(s0); x1, hi1, lo1 = side(s1)
    ppm = (x0[1] - x0[0]) / L
    sill0 = np.percentile(lo0, 96); sill1 = np.percentile(lo1, 96)
    n = len(hi0)
    yt = clear + (sill0 - hi0) / ppm            # column 0 = front
    yb = clear + (sill0 - lo0) / ppm
    if name in BARS:
        roof = clear + (sill0 - BARS[name][1]) / ppm
        yt = np.minimum(yt, roof)
    belt = clear + (sill0 - beltrow) / ppm
    yb = np.maximum(yb, clear - 0.06)
    # the very tips are only bumper: take the height a little way in, so the front and back have a face
    k = int(n * 0.035)
    yt[:k] = np.maximum(yt[:k], yt[k]); yt[-k:] = np.maximum(yt[-k:], yt[-k - 1])
    yb[:k] = np.minimum(yb[:k], yb[k]); yb[-k:] = np.minimum(yb[-k:], yb[-k - 1])

    # wheel arches: where the lower edge stands well above the sill
    arches = runs((lo0 < sill0 - 0.16 * ppm) & (np.arange(n) > n * 0.08) & (np.arange(n) < n * 0.92), 6, int(0.5 * ppm))
    assert len(arches) == 2, (name, arches)
    wz = [L / 2 - (p + q) / 2 / ppm for p, q in arches]
    arch_r = np.mean([(q - p) / 2 / ppm for p, q in arches])
    arch_h = np.mean([yb[p:q].max() for p, q in arches])
    wr = float(min(arch_r * 0.90, arch_h * 0.53, 0.47))

    # ---- top view: half width along the car (mirrors cut off by the median)
    tm = mask[top[0]:top[1]]
    tx = runs(tm.sum(0) > 6, 10, 200)[0]
    col = tm[:, tx[0]:tx[1]]
    first = np.array([np.argmax(c) for c in col.T]); last = np.array([len(c) - np.argmax(c[::-1]) for c in col.T])
    width = median((last - first).astype(float), 61)
    mid = top[0] + np.median((first + last) / 2)
    body_px = np.percentile(width, 92)
    hw_top = np.clip(width / body_px, 0.72, 1.0) * W / 2
    hw = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(hw_top)), hw_top)

    # ---- front and rear views: body width, and how far the roof narrows
    em = mask[ends[0]:ends[1]]
    halves = runs(em.sum(0) > 4, 12, 100)
    assert len(halves) == 2, (name, halves)
    def endview(xr):
        m = em[:, xr[0]:xr[1]]
        ys = np.where(m.sum(1) > 4)[0]
        y0, y1 = ys[0] + ends[0], ys[-1] + 1 + ends[0]
        rowsw = []
        for r in range(y0, y1):
            c = np.where(mask[r, xr[0]:xr[1]])[0]
            rowsw.append((c[0] + xr[0], c[-1] + 1 + xr[0]) if len(c) > 1 else (0, 0))
        low = rowsw[int(len(rowsw) * 0.62):int(len(rowsw) * 0.88)]
        bx0 = int(np.median([p for p, q in low])); bx1 = int(np.median([q for p, q in low]))
        roofrow = rowsw[int(len(rowsw) * (0.22 if name in BARS else 0.10))]
        return (bx0, bx1, y0, y1), (roofrow[1] - roofrow[0]) / (bx1 - bx0), rowsw
    front, rf, frows = endview(halves[0]); rear, rr, brows = endview(halves[1])
    roof_ratio = float(np.clip((rf + rr) / 2, 0.66, 0.86))

    # ---- the sheet: side, side, top, front, rear
    def paste(box, dst, size, steps=12, ends=0.0):
        px0, py0, px1, py1 = box
        crop = a[py0:py1, px0:px1]; m = mask[py0:py1, px0:px1]
        if ends:   # the shadowed gaps behind the bumpers, seen from above, are painted over from the bodywork
            lum = crop @ np.array([0.30, 0.55, 0.15])
            w = crop.shape[1]; e = int(w * ends)
            med = np.median(lum[:, int(w * 0.14):int(w * 0.24)][m[:, int(w * 0.14):int(w * 0.24)]])
            zone = np.zeros(m.shape, bool); zone[:, :e] = zone[:, -e:] = True
            m = m & ~(zone & (lum < med * 0.55))
        atlas.paste(Image.fromarray(bleed(crop, m, steps)).resize(size, Image.Resampling.LANCZOS), dst)
    ymax = float(yt.max())
    r0 = int(round(sill0 - (ymax - clear) * ppm)); r0b = int(round(sill0 + 0.10 * ppm))
    r1 = int(round(sill1 - (ymax - clear) * ppm)); r1b = int(round(sill1 + 0.10 * ppm))
    paste((x0[0], r0, x0[1], r0b), (0, 0), (256, 72), 24, 0.06)
    paste((x1[0], r1, x1[1], r1b), (0, 72), (256, 72), 24, 0.06)
    half = body_px / 2
    t0, t1 = int(mid - half), int(mid + half)
    paste((tx[0], t0, tx[1], t1), (0, 144), (256, 68), 60, 0.11)
    # the bumpers stand off the body with black between: the painted top starts inside that gap
    core = mask[int(mid - half * 0.5):int(mid + half * 0.5), tx[0]:tx[1]]
    holes = np.where((~core).mean(0) > 0.2)[0]; tl = core.shape[1]
    lead = holes[holes < tl * 0.12]; trail = holes[holes > tl * 0.88]
    umin = max(0.02, (lead.max() + 4) / tl if len(lead) else 0)
    umax = min(0.98, (trail.min() - 4) / tl if len(trail) else 1)
    fppm = (front[1] - front[0]) / W; rppm = (rear[1] - rear[0]) / W
    paste((front[0], front[2], front[1], front[3]), (0, 212), (128, 44))
    paste((rear[0], rear[2], rear[1], rear[3]), (128, 212), (128, 44))
    atlas.paste((10, 10, 12), (250, 250, 256, 256))
    DARK = (253, 253)

    def uv_side(left, z, y):
        # the tips of the side view are only bumper with black round it: sample a little way in, inside the outline
        f = float(np.clip((L / 2 - z) / L, 0.02, 0.98))   # 0 at the front
        u = f if left else 1 - f
        i = int(f * (n - 1))
        y = float(np.clip(y, yb[i] + 0.03, max(yb[i] + 0.06, yt[i] - 0.025)))
        v = (ymax - y) / ((ymax - clear) + 0.10)
        return (float(np.clip(u * 256, 0.6, 255.4)), float(np.clip(v * 72, 0.8, 71.2)) + (0 if left else 72))
    def uv_top(x, z):
        u = float(np.clip((L / 2 - z) / L, umin, umax))
        v = 0.5 + x / W                              # the car's left is the bottom of the top view
        return (float(np.clip(u * 256, 0.6, 255.4)), 144 + float(np.clip(v * 68, 0.8, 67.2)))
    def uv_end(frontend, x, y):
        box, p = (front, fppm) if frontend else (rear, rppm)
        cx = (box[0] + box[1]) / 2
        px = cx + (x if frontend else -x) * p
        py = box[3] - (y - (clear - 0.04)) * p
        # stay inside the outline of that row: the corners above a wide bumper are background
        rows_ = frows if frontend else brows
        c0, c1 = rows_[int(np.clip(py - box[2], 2, len(rows_) - 3))]
        if c1 - c0 > (box[1] - box[0]) * 0.5: px = float(np.clip(px, c0 + 0.045 * (c1 - c0), c1 - 0.045 * (c1 - c0)))
        u = (px - box[0]) / (box[1] - box[0]); v = (py - box[2]) / (box[3] - box[2])
        return (float(np.clip(u * 128, 0.6, 127.4)) + (0 if frontend else 128), 212 + float(np.clip(v * 44, 0.8, 43.2)))

    # ---- the mesh
    cols = np.arange(n, dtype=float)
    bedz = None
    if name in BED:
        b0, b1 = BED[name]
        bedz = (L / 2 - (b1 - tx[0]) / (tx[1] - tx[0]) * L, L / 2 - (b0 - tx[0]) / (tx[1] - tx[0]) * L)
    def build(tol, detail):
        idx = simplify(cols, [yt, yb], tol)
        want = []
        for i, j in zip(idx, idx[1:]):       # no gap longer than 0.6 m, so the widths follow the top view
            m = max(1, int(np.ceil((j - i) / ppm / (0.55 if detail else 1.3))))
            want += [int(round(i + (j - i) * t / m)) for t in range(m)]
        want.append(idx[-1])
        # the two ends are a short rounded bevel: nothing else is cut closer to the tips than that
        inner = [(L / 2 - (i + 0.5) / n * L, i) for i in want]
        inner = [(z, i) for z, i in inner if abs(z) < L / 2 - BEVEL - 0.08]
        iF = int(BEVEL / L * n); iR = n - 1 - iF
        ends_w = lambda i: max(float(hw[i]), 0.93 * W / 2)
        prof = [(L / 2, iF, 0.88 * W / 2, -0.07, 0.04), (L / 2 - BEVEL, iF, ends_w(iF), 0.0, 0.0)]
        prof += [(z, i, float(hw[i]), 0.0, 0.0) for z, i in inner]
        prof += [(-L / 2 + BEVEL, iR, ends_w(iR), 0.0, 0.0), (-L / 2, iR, 0.88 * W / 2, -0.07, 0.04)]
        st = []
        for z, i, w, dt, db in prof:
            t, b = float(yt[i]) + dt, float(yb[i]) + db
            bl = min(belt, t)
            g = t - belt > 0.14
            if g:
                f = min(1.0, (t - belt) / max(0.2, ymax - belt))
                x3 = w * (0.95 + (roof_ratio - 0.95) * f)
            else:
                x3 = w * 0.85
            bed = bedz is not None and bedz[0] < z < bedz[1] - 0.05
            if bed:
                x3 = w * 0.88
                pts = [(w * 0.92, b), (w, b + 0.45 * (bl - b)), (w * 0.98, bl - 0.04), (x3, t), (x3 * 0.94, t - 0.42), (0, t - 0.42)]
            else:
                # the hood and deck are crowned a little, fading out toward the tips
                crown = float(np.clip((L / 2 - abs(z)) / 0.6, 0.0, 1.0))
                pts = [(w * 0.92, b), (w, b + 0.45 * (bl - b)), (w * 0.98, bl - (0.0 if g else 0.05)), (x3, t - (0 if g else 0.015)),
                       (x3 * 0.62, t + 0.022 * crown), (0, t + 0.03 * crown)]
            st.append((z, pts, g))
        tris = []    # each: three (pos, uv), and a group for smoothing
        def tri(p, uv, out, grp):
            q = [np.array(v, float) for v in p]
            nn = np.cross(q[1] - q[0], q[2] - q[0])
            if np.linalg.norm(nn) < 1e-7: return
            if np.dot(nn, out) < 0:
                q[1], q[2] = q[2], q[1]; uv = [uv[0], uv[2], uv[1]]; nn = -nn
            tris.append((q, uv, nn / np.linalg.norm(nn), grp))
        def quad(p, uv, out, grp):
            tri(p[:3], uv[:3], out, grp); tri([p[0], p[2], p[3]], [uv[0], uv[2], uv[3]], out, grp)
        for k, ((za, A, ga), (zb, B, gb)) in enumerate(zip(st, st[1:])):
            bevel = 1 if k == 0 else (-1 if k == len(st) - 2 else 0)
            for s in (1, -1):                       # +x is the left side
                for seg in range(5):
                    p = [(s * A[seg][0], A[seg][1], za), (s * B[seg][0], B[seg][1], zb),
                         (s * B[seg + 1][0], B[seg + 1][1], zb), (s * A[seg + 1][0], A[seg + 1][1], za)]
                    # near the tips the shoulder is painted from the side too: the plan view has its rounded corners there
                    sideways = seg < 2 or (seg == 2 and (ga or gb or max(abs(za), abs(zb)) > L / 2 - 0.75))
                    if bevel: uv = [uv_end(bevel > 0, q[0], q[1]) for q in p]
                    elif sideways: uv = [uv_side(s > 0, q[2], q[1]) for q in p]
                    else: uv = [uv_top(q[0], q[2]) for q in p]
                    out = (s, 0.15, 0) if seg < 3 else (0, 1, 0)
                    quad(p, uv, out, 0 if seg < 2 else 1)
            lo = [(-A[0][0], A[0][1], za), (-B[0][0], B[0][1], zb), (B[0][0], B[0][1], zb), (A[0][0], A[0][1], za)]
            quad(lo, [DARK] * 4, (0, -1, 0), 2)     # underside and the roof of the wheel arches
        for (z, P, g), frontend, grp in ((st[0], True, 3), (st[-1], False, 4)):
            ring = [(P[k][0], P[k][1], z) for k in range(6)] + [(-P[k][0], P[k][1], z) for k in range(4, -1, -1)]
            c = (0.0, (P[0][1] + P[3][1]) / 2, z)
            for p, q in zip(ring, ring[1:] + ring[:1]):
                tri([c, p, q], [uv_end(frontend, v[0], v[1]) for v in (c, p, q)], (0, 0, 1 if frontend else -1), grp)
        if name in BARS:
            (bx0, by0, bx1, by1), row = BARS[name]
            z0 = L / 2 - (bx1 - tx[0]) / (tx[1] - tx[0]) * L; z1 = L / 2 - (bx0 - tx[0]) / (tx[1] - tx[0]) * L
            bw = (by1 - by0) / body_px * W / 2
            ya = clear + (sill0 - row) / ppm; yz = ya + 0.16
            def bar(face, out):
                quad(face, [uv_top(v[0], v[2]) for v in face], out, 5)
            bar([(-bw, yz, z0), (bw, yz, z0), (bw, yz, z1), (-bw, yz, z1)], (0, 1, 0))
            for zz, o in ((z0, -1), (z1, 1)):
                f = [(-bw, ya, zz), (bw, ya, zz), (bw, yz, zz), (-bw, yz, zz)]
                quad(f, [uv_top(v[0], (z0 + z1) / 2) for v in f], (0, 0, o), 6)
            for s in (1, -1):
                f = [(s * bw, ya, z0), (s * bw, ya, z1), (s * bw, yz, z1), (s * bw, yz, z0)]
                quad(f, [uv_top(s * bw * 0.98, (z0 + z1) / 2)] * 4, (s, 0, 0), 7)
        # smooth the normals where neighbouring faces of one group meet at a gentle angle
        at = {}
        for q, uv, nn, g in tris:
            for v in q: at.setdefault((g,) + tuple(np.round(v, 3)), []).append(nn)
        out = []
        for q, uv, nn, g in tris:
            for v, t in zip(q, uv):
                acc = sum(m for m in at[(g,) + tuple(np.round(v, 3))] if np.dot(m, nn) > 0.75)
                acc = acc / np.linalg.norm(acc)
                out.append((int(round(v[0] * 1000)), int(round(v[1] * 1000)), int(round(v[2] * 1000)),
                            int(min(255, t[0])), int(min(255, t[1])),
                            int(round(acc[0] * 127)), int(round(acc[1] * 127)), int(round(acc[2] * 127))))
        return out
    near = build(0.035, True); far = build(0.11, False)
    wx = float(np.interp(L / 2 - wz[0], np.linspace(0, L, n), hw)) - 0.01
    info = dict(wx=wx, zf=wz[0], zr=wz[1], wr=wr, ln=L, wid=W, wheel=wheel)
    return atlas, near, far, info

def wheels():
    atlas = Image.new("RGB", (256, 256), (14, 14, 16))
    i = 0
    for sheet, facex, treadx in (("wheels-a", (6, 199), (214, 1015)), ("wheels-b", (10, 201), (219, 600))):
        a = load(sheet); mask = a.max(2) > 10
        bands = runs(mask[:, :205].sum(1) > 2, 4, 100)
        for y0, y1 in bands:
            f = Image.fromarray(a[y0:y1, facex[0]:facex[1]]).resize((64, 64), Image.Resampling.LANCZOS)
            atlas.paste(f, ((i % 4) * 64, (i // 4) * 64))
            rows = runs(mask[y0:y1, 300:500].sum(1) > 50, 4, 40)[0]
            t = Image.fromarray(a[y0 + rows[0] + 3:y0 + rows[1] - 3, treadx[0]:treadx[1]]).resize((256, 6), Image.Resampling.LANCZOS)
            atlas.paste(t, (0, 192 + 6 * i))
            i += 1
    assert i == 10, i
    return atlas

# repaints: which palette colours are paint (hue range, least and most saturation, most brightness), then the
# new mid tones. Only palettes differ, so a colour costs 1 KB. Colour 0 is always the sheet as drawn.
RED, SILVER, BLACK, GREEN = (150, 24, 30), (168, 172, 178), (30, 30, 34), (32, 84, 58)
NAVY, WHITE, BLUE, PURPLE, GOLD = (36, 54, 104), (212, 214, 218), (44, 96, 160), (84, 40, 112), (196, 150, 40)
PAINT = {
    "sedan":    ((190, 250, 0.28, 1.0, 1.0), [RED, SILVER, BLACK, GREEN, GOLD]),
    "coupe":    ((130, 195, 0.20, 1.0, 1.0), [RED, WHITE, NAVY]),
    "pickup":   ((18, 46, 0.22, 0.66, 1.0), [RED, BLUE, WHITE]),
    "beetle":   ((33, 62, 0.45, 1.0, 1.0), [RED, BLUE, GREEN, WHITE]),
    "lowrider": ((192, 228, 0.45, 1.0, 1.0), [PURPLE, RED, BLACK]),
    "van":      ((198, 235, 0.25, 1.0, 1.0), [RED, BLACK, GREEN]),
    "riviera":  ((325, 20, 0.18, 1.0, 0.62), [NAVY, SILVER, BLACK]),
}

def palettes(name, atlas):
    """8-bit pixels and one palette per colour"""
    base = atlas.quantize(256, method=Image.Quantize.MEDIANCUT, kmeans=4)
    q = atlas.quantize(palette=base, dither=Image.Dither.NONE if name in PAINT else Image.Dither.FLOYDSTEINBERG)
    pal = np.array((q.getpalette() + [0] * 768)[:768]).reshape(256, 3) / 255.0
    px = np.asarray(q).copy()
    out = [pal]
    if name in PAINT:
        (h0, h1, s0, s1, v1), colours = PAINT[name]
        hsv = np.array([colorsys.rgb_to_hsv(*c) for c in pal])
        h = hsv[:, 0] * 360
        inh = (h >= h0) & (h <= h1) if h0 < h1 else (h >= h0) | (h <= h1)
        paint = inh & (hsv[:, 1] >= s0) & (hsv[:, 1] <= s1) & (hsv[:, 2] <= v1) & (hsv[:, 2] > 0.06)
        lum = pal @ np.array([0.30, 0.55, 0.15])
        uses = np.bincount(px.ravel(), minlength=256) * paint
        order = np.argsort(lum)
        mid = lum[order][np.searchsorted(np.cumsum(uses[order]), uses.sum() / 2)]
        for c in colours:
            t = np.array(c) / 255.0
            k = (lum / mid)[:, None]
            new = t * np.minimum(k, 1.35) + np.maximum(k - 1.35, 0) * 0.25
            out.append(np.where(paint[:, None], np.clip(new, 0, 1), pal))
        print(name, "paint covers %d%% of the painted sheet" % (100 * uses.sum() / (px != px[253, 253]).sum()))
    words = []
    for p in out:
        c = np.uint32(np.round(p * 255))
        words.append([int(0xFF000000 | r | g << 8 | b << 16) for r, g, b in c])
    return px, words

def emit_car(name, px, words):
    def rows(v, f, n): return ",\n".join(",".join(f % x for x in v[i:i+n]) for i in range(0, len(v), n))
    s = "static const uint8_t __attribute__((aligned(16))) ct_%s[256*256]={\n%s};\n" % (name, rows(px.ravel(), "%d", 32))
    for k, w in enumerate(words):
        s += "static const uint32_t __attribute__((aligned(16))) ct_%s_c%d[256]={\n%s};\n" % (name, k, rows(w, "0x%08x", 8))
    s += "static const uint32_t*const ct_%s_pals[]={%s};\n" % (name, ",".join("ct_%s_c%d" % (name, k) for k in range(len(words))))
    return s

def sprint_tyres():
    """sprint car wheels from their own sheet: four faces in a row (front, left rear, right rear, gold) and their treads"""
    a = Image.open(root / "assets/vehicles/sprint-cars/tires-source.jpg").convert("RGB")
    atlas = Image.new("RGB", (256, 128), (14, 14, 16))
    faces = [(417, 608, 475, 550), (7, 198, 34, 171), (212, 403, 239, 376), (621, 812, 649, 785)]
    for i, (y0, y1, t0, t1) in enumerate(faces):
        atlas.paste(a.crop((32, y0, 224, y1)).resize((64, 64), Image.Resampling.LANCZOS), (i * 64, 0))
        atlas.paste(a.crop((258, t0 + 2, 1020, t1 - 2)).resize((256, 16), Image.Resampling.LANCZOS), (0, 64 + 16 * i))
    return atlas

def main():
    out = ["/* generated by tools/gen_car_tex.py */\n#include <stdint.h>\n#include \"car_tex.h\"\n"]
    infos = []
    for c in CARS:
        atlas, near, far, info = car(*c)
        name = c[0]
        atlas.save("/tmp/car_%s.png" % name) if Path("/tmp").is_dir() else None
        px, words = palettes(name, atlas)
        out.append(emit_car(name, px, words))
        for lod, verts in (("near", near), ("far", far)):
            out.append("static const CarVtx ct_%s_%s[]={\n%s};\n" % (name, lod, ",\n".join("{%d,%d,%d,%d,%d,%d,%d,%d}" % v for v in verts)))
        infos.append((name, len(near), len(far), info, len(words)))
        print(name, "triangles", len(near) // 3, len(far) // 3, "wheel r %.2f front %.2f rear %.2f" % (info["wr"], info["zf"], info["zr"]))
    out.append(emit("ct_wheels", wheels()))
    out.append(emit("ct_tyres", sprint_tyres()))
    rows = []
    for name, nn, nf, i, colours in infos:
        rows.append(" {ct_%s,ct_%s_pals,{ct_%s_near,ct_%s_far},{%d,%d},%.3ff,%.3ff,%.3ff,%.3ff,%.2ff,%.2ff,%d,%d}" %
                    (name, name, name, name, nn, nf, i["wx"], i["zf"], i["zr"], i["wr"], i["ln"], i["wid"], i["wheel"], colours))
    out.append("const CarSkin car_skins[CARTEX_N]={\n%s};\n" % ",\n".join(rows))
    (root / "src/car_tex.c").write_text("".join(out))

main()
