#!/usr/bin/env python3
"""Diagnostic comparison of OSM road centerlines against County GIS roads.

Both source files are EPSG:3857 GeoJSON. Distances are measured after
projection to UTM 18N (EPSG:32618). This report never edits map geometry.
"""
import argparse
import json
import math
from pathlib import Path

from pyproj import Transformer
from shapely.geometry import shape
from shapely.ops import transform
from shapely.strtree import STRtree

TO_UTM = Transformer.from_crs("EPSG:3857", "EPSG:32618", always_xy=True).transform


def clean_name(value):
    return " ".join(str(value or "").upper().replace(".", " ").split())


def sample_line(line, spacing=10.0):
    count = max(1, int(math.ceil(line.length / spacing)))
    return [line.interpolate(min(i * spacing, line.length)) for i in range(count + 1)]


def audit(county_doc, osm_doc, sample_spacing=10.0):
    county = []
    county_names = {}
    for feature in county_doc.get("features", []):
        geom = feature.get("geometry")
        if not geom:
            continue
        projected = transform(TO_UTM, shape(geom))
        if projected.is_empty:
            continue
        county.append(projected)
        props = feature.get("properties", {})
        name = clean_name(props.get("feat_name") or props.get("name"))
        if name:
            county_names.setdefault(name, []).append(projected)

    if not county:
        raise ValueError("County road source contains no usable line geometry")
    tree = STRtree(county)
    per_feature = []
    all_distances = []
    for feature in osm_doc.get("features", []):
        geom = feature.get("geometry")
        if not geom:
            continue
        line = transform(TO_UTM, shape(geom))
        if line.is_empty or line.length == 0:
            continue
        distances = [float(tree.query_nearest(p, all_matches=False, return_distance=True)[1][0])
                     for p in sample_line(line, sample_spacing)]
        distances.sort()
        n = len(distances)
        median = distances[n // 2]
        p90 = distances[min(n - 1, int(math.ceil(.90 * n)) - 1)]
        p95 = distances[min(n - 1, int(math.ceil(.95 * n)) - 1)]
        name = clean_name(feature.get("properties", {}).get("name"))
        same_name = county_names.get(name, []) if name else []
        same_name_dist = None
        if same_name:
            same_tree = STRtree(same_name)
            same_ds = [float(same_tree.query_nearest(p, all_matches=False, return_distance=True)[1][0])
                       for p in sample_line(line, sample_spacing)]
            same_ds.sort()
            same_name_dist = round(same_ds[len(same_ds) // 2], 2)
        category = "within_5m" if median <= 5 else ("5_to_15m" if median <= 15 else "over_15m")
        all_distances.extend(distances)
        props = feature.get("properties", {})
        per_feature.append({
            "osm_id": props.get("osm_id"),
            "name": props.get("name"),
            "highway": props.get("highway"),
            "length_m": round(line.length, 2),
            "sample_count": n,
            "nearest_county_median_m": round(median, 2),
            "nearest_county_p90_m": round(p90, 2),
            "nearest_county_p95_m": round(p95, 2),
            "same_name_county_median_m": same_name_dist,
            "classification": category,
        })

    all_distances.sort()
    def percentile(p):
        if not all_distances:
            return None
        return round(all_distances[min(len(all_distances)-1, int(math.ceil(p*len(all_distances)))-1)], 2)

    counts = {key: sum(x["classification"] == key for x in per_feature)
              for key in ("within_5m", "5_to_15m", "over_15m")}
    return {
        "status": "diagnostic_only_no_geometry_modified",
        "distance_crs": "EPSG:32618",
        "source_crs": "EPSG:3857",
        "sample_spacing_m": sample_spacing,
        "county_feature_count": len(county),
        "osm_feature_count": len(per_feature),
        "osm_feature_class_counts_by_median_nearest_distance": counts,
        "sample_count": len(all_distances),
        "sample_nearest_county_distance_m": {
            "p50": percentile(.50), "p90": percentile(.90),
            "p95": percentile(.95), "p99": percentile(.99),
            "max": round(all_distances[-1], 2) if all_distances else None,
        },
        "interpretation": [
            "Within 5 m is a likely geometric match, not proof of identical road identity.",
            "5–15 m may reflect centerline conventions, width, or source offsets.",
            "Over 15 m is a review candidate; it may be a genuinely supplemental road or a source disagreement.",
            "Do not merge OSM-only features into the drivable graph without topology and orthophoto review.",
        ],
        "runtime_map_modified": False,
        "features": per_feature,
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--county-roads", required=True)
    ap.add_argument("--osm-roads", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--sample-spacing-m", type=float, default=10.0)
    args = ap.parse_args()
    report = audit(json.loads(Path(args.county_roads).read_text()),
                   json.loads(Path(args.osm_roads).read_text()),
                   args.sample_spacing_m)
    Path(args.out).write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    summary = {k: v for k, v in report.items() if k != "features"}
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
