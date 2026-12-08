#!/usr/bin/env python3
"""Inventory County road-centerline intersections without georeferencing the game.

The report is a GIS inspection aid only. It finds proper segment crossings in
County EPSG:3857 centerlines and lists nearby road names. It does not match
those points to local game-graph nodes or solve a map transform.
"""
import argparse
import json
import math
from collections import defaultdict
from pathlib import Path

NAME_KEYS = ("STREET", "ROAD", "NAME", "FULLNAME", "LABEL")


def road_name(properties):
    for key, value in properties.items():
        if any(token in key.upper() for token in NAME_KEYS) and value not in (None, ""):
            return str(value)
    return "unnamed road"


def segments(collection):
    result = []
    for feature_index, feature in enumerate(collection.get("features", [])):
        geom = feature.get("geometry") or {}
        kind = geom.get("type")
        lines = ([geom.get("coordinates", [])] if kind == "LineString"
                 else geom.get("coordinates", []) if kind == "MultiLineString" else [])
        name = road_name(feature.get("properties") or {})
        for line_index, line in enumerate(lines):
            for a, b in zip(line, line[1:]):
                if len(a) >= 2 and len(b) >= 2 and (a[0] != b[0] or a[1] != b[1]):
                    result.append((tuple(map(float, a[:2])), tuple(map(float, b[:2])),
                                   feature_index, line_index, name))
    return result


def crossing(a, b, c, d, eps=1e-9):
    """Return a proper interior segment crossing; endpoint joins are handled separately."""
    rx, ry = b[0]-a[0], b[1]-a[1]
    sx, sy = d[0]-c[0], d[1]-c[1]
    den = rx*sy-ry*sx
    if abs(den) <= eps:
        return None
    qx, qy = c[0]-a[0], c[1]-a[1]
    t = (qx*sy-qy*sx)/den
    u = (qx*ry-qy*rx)/den
    if eps < t < 1-eps and eps < u < 1-eps:
        return (a[0]+t*rx, a[1]+t*ry)
    return None


def endpoint_joins(items, tolerance=1.0):
    """Cluster endpoints from different features to retain split-at-junction nodes."""
    cells = defaultdict(list)
    points = []
    for a, b, feature, line, name in items:
        for p in (a, b):
            key = (math.floor(p[0]/tolerance), math.floor(p[1]/tolerance))
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    for idx in cells[(key[0]+dx, key[1]+dy)]:
                        q = points[idx]["xy"]
                        if points[idx]["features"] and feature not in points[idx]["features"] and math.dist(p, q) <= tolerance:
                            points[idx]["features"].add(feature)
                            points[idx]["names"].add(name)
                            break
                    else:
                        continue
                    break
                else:
                    continue
                break
            else:
                idx = len(points)
                points.append({"xy": p, "features": {feature}, "names": {name}})
                cells[key].append(idx)
    return points


def inventory(collection, tolerance=1.0):
    items = segments(collection)
    found = []
    # The county search area is compact; reject disjoint segment bounding boxes
    # before computing exact intersections.
    for i, first in enumerate(items):
        a, b, fi, li, ni = first
        minx1, maxx1 = sorted((a[0], b[0]))
        miny1, maxy1 = sorted((a[1], b[1]))
        for second in items[i+1:]:
            c, d, fj, lj, nj = second
            if fi == fj:
                continue
            if maxx1 < min(c[0], d[0])-tolerance or minx1 > max(c[0], d[0])+tolerance:
                continue
            if maxy1 < min(c[1], d[1])-tolerance or miny1 > max(c[1], d[1])+tolerance:
                continue
            point = crossing(a, b, c, d)
            if point is not None:
                found.append({"xy": point, "names": {ni, nj}, "features": {fi, fj}})
    # Merge crossings that arise from multiple segment pairs at one junction.
    clusters = []
    for item in found:
        for cluster in clusters:
            if math.dist(item["xy"], cluster["xy"]) <= tolerance:
                cluster["names"].update(item["names"])
                cluster["features"].update(item["features"])
                n = cluster["samples"] + 1
                cluster["xy"] = ((cluster["xy"][0]*(n-1)+item["xy"][0])/n,
                                 (cluster["xy"][1]*(n-1)+item["xy"][1])/n)
                cluster["samples"] = n
                break
        else:
            clusters.append({**item, "samples": 1})
    # Include endpoint-to-endpoint joins as separate candidates; don't merge
    # them with proper crossings unless they are within the same tolerance.
    for item in endpoint_joins(items, tolerance):
        if len(item["features"]) < 2:
            continue
        if any(math.dist(item["xy"], c["xy"]) <= tolerance for c in clusters):
            continue
        clusters.append({**item, "samples": 1})
    result = []
    for item in clusters:
        result.append({
            "x": round(item["xy"][0], 3), "y": round(item["xy"][1], 3),
            "road_names": sorted(item["names"]),
            "source_feature_count": len(item["features"]),
            "crossing_segment_pairs": item["samples"]
        })
    return sorted(result, key=lambda p: (p["x"], p["y"]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("roads", help="County centerline GeoJSON in EPSG:3857")
    parser.add_argument("--tolerance-m", type=float, default=1.0)
    parser.add_argument("--out", default="build/county_intersection_inventory.json")
    args = parser.parse_args()
    if not 0.1 <= args.tolerance_m <= 5:
        parser.error("--tolerance-m must be between 0.1 and 5 metres")
    source = json.loads(Path(args.roads).read_text(encoding="utf-8"))
    points = inventory(source, args.tolerance_m)
    result = {
        "coordinate_system": "EPSG:3857; County centerline coordinates",
        "tolerance_m": args.tolerance_m,
        "intersection_count": len(points),
        "source_feature_count": len(source.get("features", [])),
        "georeference_status": "not_attempted",
        "warning": "These are County-only intersection candidates. No game-road correspondence or map transform is asserted.",
        "intersections": points
    }
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2) + "\\n", encoding="utf-8")
    print(json.dumps({k: result[k] for k in (
        "source_feature_count", "intersection_count", "tolerance_m",
        "georeference_status")}))


if __name__ == "__main__":
    main()
