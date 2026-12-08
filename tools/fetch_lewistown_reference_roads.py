#!/usr/bin/env python3
"""Fetch official County road centerlines around verified Lewistown landmarks.

The landmark coordinates define only a GIS search window. They are NOT used
as a game-map transform and do not georeference local road-graph coordinates.
"""
import argparse
import csv
import subprocess
import sys
from pathlib import Path

from pyproj import Transformer


def read_control_points(path):
    points = []
    with Path(path).open(newline="", encoding="utf-8") as stream:
        for row in csv.DictReader(stream):
            try:
                lon, lat = float(row["longitude"]), float(row["latitude"])
            except (KeyError, TypeError, ValueError) as exc:
                raise ValueError("controls CSV requires numeric longitude and latitude columns") from exc
            if not (-180 <= lon <= 180 and -90 <= lat <= 90):
                raise ValueError(f"invalid WGS84 control coordinate: {lon}, {lat}")
            points.append((lon, lat))
    if len(points) < 2:
        raise ValueError("at least two geographic controls are required")
    return points


def projected_search_bbox(points, margin_m=1500.0):
    if margin_m < 0 or margin_m > 10000:
        raise ValueError("margin must be between 0 and 10000 metres")
    if not points or any(not (-180 <= lon <= 180 and -90 <= lat <= 90) for lon, lat in points):
        raise ValueError("points must contain valid WGS84 longitude/latitude pairs")
    project = Transformer.from_crs(4326, 3857, always_xy=True)
    projected = [project.transform(lon, lat) for lon, lat in points]
    return (
        min(x for x, _ in projected) - margin_m,
        min(y for _, y in projected) - margin_m,
        max(x for x, _ in projected) + margin_m,
        max(y for _, y in projected) + margin_m,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--controls", default="data/lewistown_landmark_controls.csv")
    parser.add_argument("--margin-m", type=float, default=1500.0)
    parser.add_argument("--out", default="build/mifflin_reference_roads.geojson")
    args = parser.parse_args()
    bbox = projected_search_bbox(read_control_points(args.controls), args.margin_m)
    command = [
        sys.executable, str(Path(__file__).with_name("fetch_mifflin_roads.py")),
        "--bbox", *(f"{value:.3f}" for value in bbox), "--out", args.out,
    ]
    print("County GIS search bbox (EPSG:3857; search extent only):",
          " ".join(f"{value:.3f}" for value in bbox))
    subprocess.run(command, check=True)


if __name__ == "__main__":
    main()
