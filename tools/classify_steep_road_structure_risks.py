#!/usr/bin/env python3
"""Classify steep native-LiDAR road samples by proximity to mapped waterways.

Diagnostic only: stream proximity is a bridge/culvert/embankment review hint,
not proof of a bridge and never a terrain-edit instruction.
"""
import argparse
import json
from pathlib import Path

from pyproj import Transformer
from shapely.geometry import Point, shape
from shapely.ops import transform


def load_flowlines(payload):
    source_crs = payload.get("metadata", {}).get("output_crs", "EPSG:3857")
    to_utm = Transformer.from_crs(source_crs, "EPSG:32618", always_xy=True).transform
    lines = []
    for feature in payload.get("layers", {}).get("flowline", []):
        geom = feature.get("geometry")
        if geom:
            lines.append(transform(to_utm, shape(geom)))
    return lines


def classify(audit, hydro, threshold_pct=20.0, near_water_m=60.0):
    lines = load_flowlines(hydro)
    profiles = audit.get("profiles", {})
    rows = []
    for offset, profile in profiles.items():
        windows = profile.get("multi_scale_windows_m", {}).get("20", {})
        for segment in windows.get("worst_segments", []):
            grade = float(segment.get("grade_pct", 0.0))
            if grade <= threshold_pct:
                continue
            a, b = segment["start_utm"], segment["end_utm"]
            midpoint = Point((float(a[0]) + float(b[0])) / 2,
                             (float(a[1]) + float(b[1])) / 2)
            distance = min((midpoint.distance(line) for line in lines), default=None)
            rows.append({
                "offset_m": int(offset),
                "road": segment.get("road", "unnamed"),
                "grade_pct": round(grade, 2),
                "elevation_delta_m": round(float(segment.get("elevation_delta_m", 0.0)), 2),
                "midpoint_utm": [round(midpoint.x, 2), round(midpoint.y, 2)],
                "nearest_flowline_m": round(distance, 1) if distance is not None else None,
                "review_class": (
                    "waterway_structure_review" if distance is not None and distance <= near_water_m
                    else "road_surface_vs_bare_earth_review"
                ),
            })
    rows.sort(key=lambda row: row["grade_pct"], reverse=True)
    unique = []
    seen = set()
    for row in rows:
        key = (row["road"], tuple(round(v / 25) for v in row["midpoint_utm"]))
        if key in seen:
            continue
        seen.add(key)
        unique.append(row)
    return {
        "status": "diagnostic_only",
        "source_audit": "PASDA 1 m bare-earth LiDAR grade profiles",
        "waterway_source": hydro.get("metadata", {}).get("source", "unknown"),
        "flowline_count": len(lines),
        "threshold_grade_pct": threshold_pct,
        "near_water_threshold_m": near_water_m,
        "unique_review_locations": len(unique),
        "review_locations": unique[:100],
        "runtime_map_modified": False,
        "warning": "Mapped-flowline proximity is only a screening clue. Confirm bridge decks, culverts, road cuts, and embankments against orthophoto/engineering data before changing road or terrain elevations.",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--audit", required=True)
    parser.add_argument("--hydro", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--threshold-grade", type=float, default=20.0)
    parser.add_argument("--near-water-m", type=float, default=60.0)
    args = parser.parse_args()
    if args.threshold_grade <= 0 or args.near_water_m < 0:
        parser.error("threshold grade must be positive and near-water distance non-negative")
    result = classify(json.loads(Path(args.audit).read_text()),
                      json.loads(Path(args.hydro).read_text()),
                      args.threshold_grade, args.near_water_m)
    destination = Path(args.out)
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps({k: result[k] for k in ("status", "flowline_count", "unique_review_locations", "runtime_map_modified")}, indent=2))


if __name__ == "__main__":
    main()
