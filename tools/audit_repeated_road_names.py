#!/usr/bin/env python3
"""Inventory repeated County road names as spatially distinct road instances.

This is a diagnostic only: it does not rename, move, merge, or modify map roads.
Input County road GeoJSON is EPSG:3857; lengths are reported in UTM 18N metres.
"""
import argparse
import json
from collections import defaultdict
from pathlib import Path

from pyproj import Transformer
from shapely.geometry import shape
from shapely.ops import transform, unary_union

TO_UTM = Transformer.from_crs("EPSG:3857", "EPSG:32618", always_xy=True).transform


def normalize(value):
    return " ".join(str(value or "").upper().replace(".", " ").split())


def line_parts(geometry):
    if geometry.geom_type == "LineString":
        return [geometry]
    if geometry.geom_type == "MultiLineString":
        return list(geometry.geoms)
    if geometry.geom_type == "GeometryCollection":
        return [part for item in geometry.geoms for part in line_parts(item)]
    return []


def audit(document, connection_tolerance_m=1.0):
    groups = defaultdict(list)
    unnamed = 0
    for feature in document.get("features", []):
        props = feature.get("properties") or {}
        name = normalize(props.get("feat_name") or props.get("name"))
        if not name:
            unnamed += 1
            continue
        geom_data = feature.get("geometry")
        if not geom_data:
            continue
        geom = transform(TO_UTM, shape(geom_data))
        if geom.is_empty:
            continue
        groups[name].append({
            "geometry": geom,
            "fid": props.get("fid"),
            "municipality": normalize(props.get("municipali") or props.get("municipality")),
            "road_type": normalize(props.get("road_type")),
        })

    records = []
    for name, features in groups.items():
        # unary_union dissolves coincident overlaps and nodes intersections.
        dissolved = unary_union([item["geometry"] for item in features])
        parts = line_parts(dissolved)
        # Merge only endpoints that are within the stated tolerance. This is
        # a name-instance grouping, not a gameplay connectivity operation.
        components = []
        for part in sorted(parts, key=lambda g: g.length, reverse=True):
            nearby = [i for i, comp in enumerate(components)
                      if comp.distance(part) <= connection_tolerance_m]
            if not nearby:
                components.append(part)
            else:
                merged = unary_union([part] + [components[i] for i in nearby])
                for i in reversed(nearby):
                    components.pop(i)
                components.append(merged)
        components.sort(key=lambda g: g.length, reverse=True)
        records.append({
            "name": name,
            "source_feature_count": len(features),
            "spatial_instance_count": len(components),
            "total_length_m": round(sum(g.length for g in components), 1),
            "instances": [
                {"length_m": round(g.length, 1),
                 "bounds_utm18_m": [round(v, 1) for v in g.bounds]}
                for g in components
            ],
            "municipalities": sorted({x["municipality"] for x in features if x["municipality"]}),
            "road_types": sorted({x["road_type"] for x in features if x["road_type"]}),
        })
    records.sort(key=lambda x: (-x["spatial_instance_count"], -x["source_feature_count"], x["name"]))
    repeated = [x for x in records if x["spatial_instance_count"] > 1]
    return {
        "status": "diagnostic_only_no_geometry_modified",
        "source_crs": "EPSG:3857",
        "distance_crs": "EPSG:32618",
        "connection_tolerance_m": connection_tolerance_m,
        "named_road_count": len(records),
        "repeated_name_count": len(repeated),
        "unnamed_feature_count": unnamed,
        "interpretation": [
            "A repeated name may be one road split into disconnected mapped segments, a genuinely separate road with the same name, or a source-data gap.",
            "Spatial instances are grouped by geometric proximity only; they are not asserted to be the same legally named street.",
            "No gameplay road graph or map geometry is changed."
        ],
        "repeated_names": repeated,
        "all_names": records,
        "runtime_map_modified": False,
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--roads", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--connection-tolerance-m", type=float, default=1.0)
    args = parser.parse_args()
    report = audit(json.loads(Path(args.roads).read_text()), args.connection_tolerance_m)
    Path(args.out).write_text(json.dumps(report, indent=2) + "\\n", encoding="utf-8")
    print(json.dumps({k: v for k, v in report.items() if k not in ("all_names", "repeated_names")}, indent=2))


if __name__ == "__main__":
    main()
