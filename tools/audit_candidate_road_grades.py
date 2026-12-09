#!/usr/bin/env python3
"""Diagnostic road-grade report for the isolated Lewistown LiDAR terrain candidate."""
import argparse
import json
from pathlib import Path


def bilinear(grid, gx, gy):
    height = len(grid)
    width = len(grid[0]) if height else 0
    if width < 1 or height < 1:
        raise ValueError("terrain grid is empty")
    gx = max(0.0, min(width - 1.0, gx))
    gy = max(0.0, min(height - 1.0, gy))
    x0, y0 = int(gx), int(gy)
    x1, y1 = min(width - 1, x0 + 1), min(height - 1, y0 + 1)
    fx, fy = gx - x0, gy - y0
    a = float(grid[y0][x0]) * (1.0 - fx) + float(grid[y0][x1]) * fx
    b = float(grid[y1][x0]) * (1.0 - fx) + float(grid[y1][x1]) * fx
    return a * (1.0 - fy) + b * fy


def hotspot_clusters(grades, threshold_pct=20.0):
    """Group connected road cells touching at least one over-threshold grade."""
    hot = set()
    peak_by_cell = {}
    for item in grades:
        if item["grade_pct"] <= threshold_pct:
            continue
        a = tuple(item["start_tile"])
        b = tuple(item["end_tile"])
        hot.update((a, b))
        peak_by_cell[a] = max(peak_by_cell.get(a, 0.0), item["grade_pct"])
        peak_by_cell[b] = max(peak_by_cell.get(b, 0.0), item["grade_pct"])
    clusters = []
    while hot:
        seed = min(hot, key=lambda p: (p[1], p[0]))
        hot.remove(seed)
        stack = [seed]
        cells = []
        while stack:
            p = stack.pop()
            cells.append(p)
            x, y = p
            for q in ((x-1,y), (x+1,y), (x,y-1), (x,y+1)):
                if q in hot:
                    hot.remove(q)
                    stack.append(q)
        xs = [p[0] for p in cells]
        ys = [p[1] for p in cells]
        clusters.append({
            "cell_count": len(cells),
            "bounds_tiles": [min(xs), min(ys), max(xs), max(ys)],
            "center_tile": [round(sum(xs)/len(xs), 2), round(sum(ys)/len(ys), 2)],
            "max_touching_grade_pct": round(max(peak_by_cell[p] for p in cells), 2)
        })
    return sorted(clusters, key=lambda c: (-c["cell_count"], -c["max_touching_grade_pct"]))


def audit(candidate, terrain, top_n=20, hotspot_threshold_pct=20.0):
    road = candidate["road_grid"]
    meta = candidate["metadata"]
    width, height = int(meta["width"]), int(meta["height"])
    if len(road) != height or any(len(row) != width for row in road):
        raise ValueError("road grid dimensions do not match candidate metadata")
    elev = terrain["elevation_m"]
    gh, gw = int(terrain["grid_height"]), int(terrain["grid_width"])
    if len(elev) != gh or any(len(row) != gw for row in elev):
        raise ValueError("terrain grid dimensions do not match terrain metadata")
    if terrain.get("missing_vertex_count", 0):
        raise ValueError("terrain candidate contains missing vertices")
    mpt = float(meta["metres_per_tile"])
    if mpt <= 0:
        raise ValueError("candidate tile scale must be positive")

    samples = {}
    for y, row in enumerate(road):
        for x, occupied in enumerate(row):
            if occupied:
                gx = (x + 0.5) / width * (gw - 1)
                gy = (y + 0.5) / height * (gh - 1)
                samples[(x, y)] = bilinear(elev, gx, gy)

    grades = []
    for (x, y), z0 in samples.items():
        for dx, dy in ((1, 0), (0, 1)):
            key = (x + dx, y + dy)
            if key not in samples:
                continue
            z1 = samples[key]
            delta = z1 - z0
            grades.append({
                "grade_pct": abs(delta) / mpt * 100.0,
                "elevation_delta_m": delta,
                "start_tile": [x, y],
                "end_tile": [key[0], key[1]]
            })
    if not grades:
        raise ValueError("candidate road raster has no adjacent road-cell pairs")
    ordered = sorted(grades, key=lambda item: item["grade_pct"])
    def percentile(p):
        index = round((len(ordered) - 1) * p / 100.0)
        return ordered[index]["grade_pct"]
    thresholds = (8, 12, 16, 20, 25, 30)
    clusters = hotspot_clusters(grades, hotspot_threshold_pct)
    return {
        "status": "diagnostic_candidate_only",
        "scope": "absolute grade between adjacent 4-connected road raster cells using bilinear LiDAR terrain samples",
        "terrain_grid": [gw, gh],
        "terrain_vertex_spacing_m": terrain.get("grid_vertex_spacing_m"),
        "metres_per_tile": mpt,
        "road_tiles_sampled": len(samples),
        "adjacent_road_pairs": len(grades),
        "grade_percentiles": {str(p): round(percentile(p), 2) for p in (50, 75, 90, 95, 99, 99.5, 100)},
        "pairs_over_grade_pct": {str(t): sum(1 for item in grades if item["grade_pct"] > t) for t in thresholds},
        "hotspot_threshold_pct": hotspot_threshold_pct,
        "hotspot_cell_count": sum(c["cell_count"] for c in clusters),
        "hotspot_cluster_count": len(clusters),
        "hotspot_clusters": clusters[:50],
        "steepest_segments": [
            {**item, "grade_pct": round(item["grade_pct"], 2),
             "elevation_delta_m": round(item["elevation_delta_m"], 3)}
            for item in sorted(grades, key=lambda item: item["grade_pct"], reverse=True)[:top_n]
        ],
        "runtime_map_modified": False,
        "warning": "Diagnostic only. Hotspots need orthophoto and source-road review; raster-cell grades can exaggerate real road slope. Do not flatten measured terrain solely to satisfy this report."
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate", required=True)
    parser.add_argument("--terrain", required=True)
    parser.add_argument("--out", required=True)
    args = parser.parse_args()
    candidate = json.loads(Path(args.candidate).read_text(encoding="utf-8"))
    terrain = json.loads(Path(args.terrain).read_text(encoding="utf-8"))
    report = audit(candidate, terrain)
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in ("status", "terrain_grid", "road_tiles_sampled",
                                             "adjacent_road_pairs", "grade_percentiles",
                                             "pairs_over_grade_pct", "hotspot_cluster_count")}, indent=2))


if __name__ == "__main__":
    main()
