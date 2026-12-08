#!/usr/bin/env python3
"""Check geographic landmark controls against official County road centerlines.

This is a control-coordinate sanity check only. It does not georeference the
game map or alter the source control positions.
"""
import argparse
import csv
import json
import math
from pathlib import Path


def point_segment_distance(px, py, a, b):
    ax, ay = a
    bx, by = b
    dx, dy = bx - ax, by - ay
    denom = dx * dx + dy * dy
    if denom == 0:
        return math.hypot(px - ax, py - ay)
    t = max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / denom))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))


def lonlat_to_web_mercator(lon, lat):
    radius = 6378137.0
    lat = max(-85.05112878, min(85.05112878, lat))
    return radius * math.radians(lon), radius * math.log(math.tan(math.pi / 4 + math.radians(lat) / 2))


def audit(controls, roads):
    segments = []
    for feature in roads.get("features", []):
        geom = feature.get("geometry") or {}
        paths = [geom.get("coordinates", [])] if geom.get("type") == "LineString" else geom.get("coordinates", []) if geom.get("type") == "MultiLineString" else []
        attrs = feature.get("properties") or {}
        name = " ".join(str(attrs.get(k, "")).strip() for k in ("prefix", "feat_name", "feat_type") if str(attrs.get(k, "")).strip())
        for path in paths:
            for a, b in zip(path, path[1:]):
                segments.append((a, b, name or "Unnamed road", attrs.get("municipali", "")))
    if not segments:
        raise ValueError("Road GeoJSON contains no line segments")
    reports = []
    for c in controls:
        px, py = lonlat_to_web_mercator(float(c["longitude"]), float(c["latitude"]))
        nearest = sorted((point_segment_distance(px, py, a, b), name, muni) for a, b, name, muni in segments)[:3]
        reports.append({
            "name": c["name"],
            "nearest_roads": [{"distance_m": round(d, 2), "name": n, "municipality": m} for d, n, m in nearest],
            "nearest_distance_m": round(nearest[0][0], 2)
        })
    return {"control_count": len(reports), "road_segment_count": len(segments),
            "coordinate_check_only": True, "controls": reports}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("controls_csv")
    ap.add_argument("roads_geojson")
    ap.add_argument("--out", default="build/landmark_road_proximity.json")
    args = ap.parse_args()
    with open(args.controls_csv, newline="", encoding="utf-8-sig") as f:
        controls = list(csv.DictReader(f))
    roads = json.loads(Path(args.roads_geojson).read_text(encoding="utf-8"))
    result = audit(controls, roads)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2) + "\\n", encoding="utf-8")
    print(json.dumps({"output": str(out), "control_count": result["control_count"],
                      "road_segment_count": result["road_segment_count"],
                      "nearest_distances_m": {x["name"]: x["nearest_distance_m"] for x in result["controls"]}}))


if __name__ == "__main__":
    main()
