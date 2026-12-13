#!/usr/bin/env python3
"""Audit US 322 grades directly against the original 1 m PASDA bare-earth DEM.

Unlike the 513x513 candidate terrain preview, this samples the source LiDAR
rasters at their native resolution. Diagnostic only; never changes game data.
"""
import argparse
import json
import tempfile
from pathlib import Path, PurePosixPath

import numpy as np
import rasterio
from pyproj import Transformer
from shapely.geometry import box, shape
from shapely.ops import transform

from audit_candidate_dem_coverage import candidate_bounds, bbox_wgs84
from audit_pasda_dem_tiles import inspect_tile
from find_pasda_lidar_tiles import fetch_tiles


def line_parts(geom):
    if geom.is_empty:
        return []
    if geom.geom_type == "LineString":
        return [geom]
    if geom.geom_type in ("MultiLineString", "GeometryCollection"):
        return [part for child in geom.geoms for part in line_parts(child)]
    return []


def percentile(values, p):
    values = sorted(values)
    return round(float(values[round((len(values) - 1) * p / 100)]), 2) if values else None


def build_profiles(roads, bounds, source_crs, offsets, interval, road_names=None):
    to_utm = Transformer.from_crs(source_crs, "EPSG:32618", always_xy=True).transform
    extent = box(*bounds)
    profiles = {str(offset): [] for offset in offsets}
    points = []
    for feature in roads.get("features", []):
        geom = feature.get("geometry")
        if not geom:
            continue
        props = feature.get("properties", {})
        name = str(props.get("feat_name") or props.get("name") or "")
        wanted = road_names if road_names else ["322"]
        if not any(token.upper() in name.upper() for token in wanted):
            continue
        projected = transform(to_utm, shape(geom)).intersection(extent)
        for line in line_parts(projected):
            if line.length < 10:
                continue
            for offset in offsets:
                shifted = [line] if offset == 0 else line_parts(
                    line.parallel_offset(abs(offset), "left" if offset > 0 else "right", join_style=2)
                )
                for part in shifted:
                    if part.length < 10:
                        continue
                    count = max(1, int(np.ceil(part.length / interval)))
                    indices = []
                    for i in range(count + 1):
                        p = part.interpolate(i / count, normalized=True)
                        indices.append(len(points))
                        points.append((p.x, p.y))
                    profiles[str(offset)].append({"road": name, "point_indices": indices})
    return profiles, points


def audit(roads, candidate, source_crs="EPSG:3857", offsets=(0, 5, -5, 10, -10, 15, -15), interval_m=1.0, road_names=None):
    bounds, _ = candidate_bounds(candidate["metadata"])
    profiles, points = build_profiles(roads, bounds, source_crs, offsets, interval_m, road_names)
    if not points:
        raise RuntimeError("No US 322 centerline geometry intersects the terrain extent.")
    to_dem = Transformer.from_crs("EPSG:32618", "EPSG:6347", always_xy=True)
    dx, dy = to_dem.transform([p[0] for p in points], [p[1] for p in points])
    dem_points = list(zip(dx, dy))
    elevations = np.full(len(points), np.nan, dtype=np.float64)
    tiles = fetch_tiles(bbox_wgs84(bounds))
    selected = {}
    for feature in tiles:
        name = feature.get("tile_name")
        if name and feature.get("bare_earth_dem"):
            selected[name] = feature
    tile_reports = []
    with tempfile.TemporaryDirectory(prefix="ss-322-native-lidar-") as tmp:
        root = Path(tmp)
        for name in sorted(selected):
            report = inspect_tile(name, root)
            raster_path = root / f"{name}{PurePosixPath(report['raster_member']).suffix.lower()}"
            tile_reports.append({"tile": name, "cell_size_m": report.get("cell_size_m"),
                                 "crs": report.get("crs"), "vertical_datum": report.get("vertical_datum")})
            with rasterio.open(raster_path) as src:
                b = src.bounds
                ids = [i for i, (x, y) in enumerate(dem_points)
                       if np.isnan(elevations[i]) and b.left <= x <= b.right and b.bottom <= y <= b.top]
                if ids:
                    vals = np.asarray([v[0] for v in src.sample([dem_points[i] for i in ids], masked=True)])
                    for idx, value in zip(ids, vals):
                        if not np.ma.is_masked(value) and np.isfinite(float(value)):
                            elevations[idx] = float(value)
    output = {}
    for offset, segments in profiles.items():
        grades = []
        missing = 0
        multi_scale = {str(w): [] for w in (1, 5, 10, 20)}
        for segment in segments:
            ids = segment["point_indices"]
            for a, b in zip(ids, ids[1:]):
                if not np.isfinite(elevations[a]) or not np.isfinite(elevations[b]):
                    missing += 1
                    continue
                distance = np.hypot(points[b][0] - points[a][0], points[b][1] - points[a][1])
                if distance <= 0:
                    continue
                delta = float(elevations[b] - elevations[a])
                grades.append({"grade_pct": abs(delta) / distance * 100.0,
                               "elevation_delta_m": delta,
                               "start_utm": [round(points[a][0], 2), round(points[a][1], 2)],
                               "end_utm": [round(points[b][0], 2), round(points[b][1], 2)],
                               "road": segment["road"]})
            # Adjacent 1 m cells can contain normal LiDAR surface roughness or
            # cut-slope edges. Compare longer baselines before interpreting
            # these as actual highway grades.
            for window_m in (1, 5, 10, 20):
                step = max(1, int(round(window_m / interval_m)))
                for start in range(0, max(0, len(ids) - step)):
                    a, b = ids[start], ids[start + step]
                    if not np.isfinite(elevations[a]) or not np.isfinite(elevations[b]):
                        continue
                    distance = np.hypot(points[b][0] - points[a][0], points[b][1] - points[a][1])
                    if distance <= 0:
                        continue
                    delta = float(elevations[b] - elevations[a])
                    multi_scale[str(window_m)].append({
                        "grade_pct": abs(delta) / distance * 100.0,
                        "elevation_delta_m": delta,
                        "start_utm": [round(points[a][0], 2), round(points[a][1], 2)],
                        "end_utm": [round(points[b][0], 2), round(points[b][1], 2)],
                        "road": segment["road"],
                    })
        vals = [g["grade_pct"] for g in grades]
        window_reports = {}
        for window_m, samples in multi_scale.items():
            window_values = [g["grade_pct"] for g in samples]
            # Group persistent steep intervals into 100 m UTM cells so
            # inspection can focus on a few geographic hotspots rather than
            # treating every overlapping 20 m window as an independent event.
            hotspots = {}
            for sample in samples:
                if sample["grade_pct"] <= 20:
                    continue
                mx = (sample["start_utm"][0] + sample["end_utm"][0]) / 2
                my = (sample["start_utm"][1] + sample["end_utm"][1]) / 2
                key = (int(mx // 100), int(my // 100))
                cell = hotspots.setdefault(key, {"count": 0, "max_grade_pct": 0.0,
                                                  "max_abs_delta_m": 0.0})
                cell["count"] += 1
                cell["max_grade_pct"] = max(cell["max_grade_pct"], sample["grade_pct"])
                cell["max_abs_delta_m"] = max(cell["max_abs_delta_m"], abs(sample["elevation_delta_m"]))
            hotspot_rows = [
                {"utm_100m_cell": [key[0], key[1]], "center_utm": [key[0] * 100 + 50, key[1] * 100 + 50],
                 "count_over_20pct": value["count"],
                 "max_grade_pct": round(value["max_grade_pct"], 2),
                 "max_abs_delta_m": round(value["max_abs_delta_m"], 2)}
                for key, value in hotspots.items()
            ]
            window_reports[window_m] = {
                "sample_count": len(samples),
                "grade_percentiles": {str(p): percentile(window_values, p) for p in (50, 75, 90, 95, 99, 100)},
                "intervals_over_pct": {str(t): int(sum(v > t for v in window_values)) for t in (8, 12, 16, 20, 25, 30, 40)},
                "worst_segments": sorted(samples, key=lambda g: g["grade_pct"], reverse=True)[:20],
                "hotspots_100m_over_20pct": sorted(hotspot_rows, key=lambda h: h["count_over_20pct"], reverse=True)[:30],
            }
        output[offset] = {
            "sample_count": len(vals), "missing_intervals": missing,
            "grade_percentiles": {str(p): percentile(vals, p) for p in (50, 75, 90, 95, 99, 100)},
            "intervals_over_pct": {str(t): int(sum(v > t for v in vals)) for t in (8, 12, 16, 20, 25, 30, 40)},
            "worst_segments": sorted(grades, key=lambda g: g["grade_pct"], reverse=True)[:20],
            "multi_scale_windows_m": window_reports,
        }
    return {
        "status": "native_1m_lidar_diagnostic_only",
        "scope": ("source road centerlines and parallel offsets matching " + ", ".join(road_names)) if road_names else "US 322 and named 322 ramps, source road centerlines and parallel offsets",
        "source": "PASDA USGS LiDAR 2017 Bare Earth DEM",
        "native_cell_size_m": 1.0,
        "horizontal_crs": "EPSG:6347 (NAD83 2011 UTM 18N)",
        "vertical_datum": "NAVD88 (GEOID12B), metres",
        "sample_interval_target_m": interval_m,
        "offsets_m": list(offsets),
        "tile_count": len(tile_reports), "tiles": tile_reports,
        "profiles": output,
        "runtime_map_modified": False,
        "warning": "Native-resolution ground elevations are not necessarily pavement elevations. Use the comparison to identify cut slopes and terrain artifacts; verify the highway surface against orthophoto/engineering profile before altering road grades.",
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--roads", required=True)
    ap.add_argument("--candidate", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--source-crs", default="EPSG:3857")
    ap.add_argument("--interval-m", type=float, default=1.0)
    ap.add_argument("--road-name", action="append", dest="road_names", help="case-insensitive road-name substring; repeat to audit multiple roads (default: US 322)")
    args = ap.parse_args()
    roads = json.loads(Path(args.roads).read_text(encoding="utf-8"))
    candidate = json.loads(Path(args.candidate).read_text(encoding="utf-8"))
    result = audit(roads, candidate, args.source_crs, interval_m=args.interval_m, road_names=args.road_names)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"status": result["status"], "tile_count": result["tile_count"],
                      "offsets_m": result["offsets_m"], "runtime_map_modified": False}, indent=2))


if __name__ == "__main__":
    main()
