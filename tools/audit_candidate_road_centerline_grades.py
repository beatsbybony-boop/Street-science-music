#!/usr/bin/env python3
"""Sample LiDAR elevation along mapped road centerlines at multiple distances.

This is a diagnostic only: it does not modify terrain or runtime map data.
"""
import argparse
import json
import math
from pathlib import Path



def bilinear(grid, gx, gy):
    height = len(grid)
    width = len(grid[0]) if height else 0
    if width < 2 or height < 2:
        raise ValueError("terrain grid must be at least 2x2")
    gx = max(0.0, min(width - 1.0, gx))
    gy = max(0.0, min(height - 1.0, gy))
    x0, y0 = int(gx), int(gy)
    x1, y1 = min(width - 1, x0 + 1), min(height - 1, y0 + 1)
    fx, fy = gx - x0, gy - y0
    a = float(grid[y0][x0]) * (1.0 - fx) + float(grid[y0][x1]) * fx
    b = float(grid[y1][x0]) * (1.0 - fx) + float(grid[y1][x1]) * fx
    return a * (1.0 - fy) + b * fy


def terrain_sampler(terrain):
    grid = terrain["elevation_m"]
    gh, gw = int(terrain["grid_height"]), int(terrain["grid_width"])
    if len(grid) != gh or any(len(row) != gw for row in grid):
        raise ValueError("terrain grid dimensions do not match metadata")
    if terrain.get("missing_vertex_count", 0):
        raise ValueError("terrain contains missing vertices")
    xmin, ymin, xmax, ymax = map(float, terrain["bounds_utm_m"])
    sx = (xmax - xmin) / (gw - 1)
    sy = (ymax - ymin) / (gh - 1)

    def sample(x, y):
        gx = (x - xmin) / sx
        gy = (ymax - y) / sy
        return bilinear(grid, gx, gy)
    return sample, (xmin, ymin, xmax, ymax)


def line_grade_samples(line, sample_elevation, interval_m):
    if line.length <= 0:
        return []
    count = max(1, math.ceil(line.length / interval_m))
    points = [line.interpolate(i / count, normalized=True) for i in range(count + 1)]
    elevations = [sample_elevation(p.x, p.y) for p in points]
    result = []
    for i in range(count):
        distance = points[i].distance(points[i + 1])
        if distance <= 0:
            continue
        delta = elevations[i + 1] - elevations[i]
        result.append({
            "grade_pct": abs(delta) / distance * 100.0,
            "distance_m": distance,
            "elevation_delta_m": delta,
            "start_utm": [points[i].x, points[i].y],
            "end_utm": [points[i + 1].x, points[i + 1].y],
        })
    return result


def summarize(values):
    if not values:
        return {"sample_count": 0, "grade_percentiles": {}, "samples_over_pct": {}}
    ordered = sorted(values)
    def percentile(p):
        return ordered[round((len(ordered) - 1) * p / 100.0)]
    return {
        "sample_count": len(ordered),
        "grade_percentiles": {
            str(p): round(percentile(p), 2) for p in (50, 75, 90, 95, 99, 99.5, 100)
        },
        "samples_over_pct": {
            str(t): sum(v > t for v in ordered) for t in (8, 12, 16, 20, 25, 30, 40)
        },
    }


def audit(roads, terrain, source_crs="EPSG:3857", intervals=(10, 30, 100)):
    from pyproj import Transformer
    from shapely.geometry import shape, box
    from shapely.ops import transform

    sample_elevation, bounds = terrain_sampler(terrain)
    extent = box(*bounds)
    project = Transformer.from_crs(source_crs, "EPSG:32618", always_xy=True).transform
    all_samples = {step: [] for step in intervals}
    road_stats = {}
    worst = {step: [] for step in intervals}
    feature_count = 0
    total_length = 0.0

    for feature in roads.get("features", []):
        geometry = feature.get("geometry")
        if not geometry:
            continue
        projected = transform(project, shape(geometry)).intersection(extent)
        lines = [projected] if projected.geom_type == "LineString" else [
            item for item in getattr(projected, "geoms", [])
            if item.geom_type == "LineString"
        ]
        props = feature.get("properties", {})
        name = str(props.get("feat_name") or props.get("name") or "unnamed")
        road_type = str(props.get("road_type") or props.get("highway") or "unknown")
        for line in lines:
            if line.length < 5:
                continue
            feature_count += 1
            total_length += line.length
            key = name + " [" + road_type + "]"
            for step in intervals:
                samples = line_grade_samples(line, sample_elevation, step)
                all_samples[step].extend(s["grade_pct"] for s in samples)
                bucket = road_stats.setdefault(str(step), {})
                item = bucket.setdefault(key, {"length_m": 0.0, "samples": []})
                item["length_m"] += line.length
                item["samples"].extend(s["grade_pct"] for s in samples)
                worst[step].extend({
                    **s, "road_name": name, "road_type": road_type,
                    "interval_target_m": step,
                } for s in samples)
    by_interval = {}
    for step in intervals:
        by_interval[str(step)] = {
            **summarize(all_samples[step]),
            "worst_segments": sorted(
                worst[step], key=lambda item: item["grade_pct"], reverse=True
            )[:30],
            "steepest_named_roads": [
                {
                    "road": key,
                    "length_m": round(value["length_m"], 1),
                    "sample_count": len(value["samples"]),
                    "median_grade_pct": round(sorted(value["samples"])[len(value["samples"]) // 2], 2),
                    "max_grade_pct": round(max(value["samples"]), 2),
                    "samples_over_20_pct": sum(v > 20 for v in value["samples"]),
                }
                for key, value in sorted(
                    road_stats[str(step)].items(),
                    key=lambda pair: max(pair[1]["samples"]),
                    reverse=True,
                )[:20]
            ],
        }
    return {
        "status": "diagnostic_only_not_runtime",
        "scope": "bilinear LiDAR terrain sampled along County road centerlines after EPSG:3857 to EPSG:32618 projection",
        "terrain_crs": terrain.get("horizontal_crs"),
        "terrain_vertical_datum": terrain.get("vertical_datum"),
        "terrain_grid_spacing_m": terrain.get("grid_vertex_spacing_m"),
        "road_centerline_parts_sampled": feature_count,
        "road_centerline_length_km": round(total_length / 1000.0, 3),
        "intervals": by_interval,
        "runtime_map_modified": False,
        "warning": "The terrain grid is resampled at approximately 9.77 m. Short-interval grades may reflect DEM cell interpolation, bridges, cuts, or alignment uncertainty. Compare multi-distance profiles and orthophoto before changing road surfaces; do not flatten terrain from this report alone.",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--roads", required=True)
    parser.add_argument("--terrain", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--source-crs", default="EPSG:3857")
    args = parser.parse_args()
    roads = json.loads(Path(args.roads).read_text(encoding="utf-8"))
    terrain = json.loads(Path(args.terrain).read_text(encoding="utf-8"))
    report = audit(roads, terrain, args.source_crs)
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "status": report["status"],
        "road_centerline_parts_sampled": report["road_centerline_parts_sampled"],
        "road_centerline_length_km": report["road_centerline_length_km"],
        "interval_summaries": {
            step: value["grade_percentiles"]
            for step, value in report["intervals"].items()
        },
    }, indent=2))


if __name__ == "__main__":
    main()
