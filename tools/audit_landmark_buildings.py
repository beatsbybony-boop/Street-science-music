#!/usr/bin/env python3
"""Audit landmark controls against official County building footprints.

Distances are measured in the source GeoJSON CRS (EPSG:3857). This is a
footprint association check, not a georeference/alignment certification.
"""
import argparse
import csv
import json
from pathlib import Path

from pyproj import Transformer
from shapely.geometry import Point, shape


def audit(buildings_path, controls_path):
    data = json.loads(Path(buildings_path).read_text(encoding="utf-8"))
    footprints = []
    for feature in data.get("features", []):
        geom = feature.get("geometry")
        if not geom:
            continue
        polygon = shape(geom)
        if polygon.is_empty:
            continue
        props = feature.get("properties") or {}
        footprints.append((polygon, props.get("fid"), polygon.area))
    if not footprints:
        raise ValueError("County building footprint source is empty")

    project = Transformer.from_crs(4326, 3857, always_xy=True)
    report = {}
    with Path(controls_path).open(newline="", encoding="utf-8") as stream:
        for row in csv.DictReader(stream):
            name = row["name"]
            point = Point(*project.transform(float(row["longitude"]), float(row["latitude"])))
            nearest = min(
                ((geom.distance(point), fid, area) for geom, fid, area in footprints),
                key=lambda item: item[0],
            )
            report[name] = {
                "nearest_footprint_distance_m": round(nearest[0], 2),
                "county_footprint_fid": nearest[1],
                "nearest_footprint_area_m2": round(nearest[2], 1),
                "control_lon_lat": [float(row["longitude"]), float(row["latitude"])],
            }
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--buildings", required=True)
    parser.add_argument("--controls", default="data/lewistown_landmark_controls.csv")
    parser.add_argument("--out", required=True)
    args = parser.parse_args()
    report = audit(args.buildings, args.controls)
    Path(args.out).write_text(json.dumps({
        "source_crs": "EPSG:3857",
        "purpose": "nearest County building-footprint association only",
        "alignment_verified": False,
        "landmarks": report,
    }, indent=2) + "\\n", encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
