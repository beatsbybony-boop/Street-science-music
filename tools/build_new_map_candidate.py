#!/usr/bin/env python3
"""Rasterize official County road centerlines into an isolated fresh-map candidate.

The candidate uses a documented 5 km square centered on Monument Square.
It is a road-layer prototype only: it does not overwrite runtime map data.
"""
import argparse
import csv
import json
import math
from pathlib import Path
from pyproj import Transformer

SIZE = 512
RADIUS_M = 2500.0
METRES_PER_TILE = 2 * RADIUS_M / SIZE


def read_anchor(path):
    with Path(path).open(newline="", encoding="utf-8") as stream:
        for row in csv.DictReader(stream):
            if row.get("name") == "Monument Square":
                return float(row["longitude"]), float(row["latitude"])
    raise ValueError("Monument Square anchor missing")


def iter_lines(geometry):
    kind = geometry.get("type")
    coords = geometry.get("coordinates", [])
    if kind == "LineString":
        yield coords
    elif kind == "MultiLineString":
        yield from coords


def rasterize_segment(grid, a, b, width=1):
    dx, dy = b[0] - a[0], b[1] - a[1]
    steps = max(1, int(math.ceil(max(abs(dx), abs(dy)) * 2)))
    for step in range(steps + 1):
        t = step / steps
        x = int(round(a[0] + dx * t))
        y = int(round(a[1] + dy * t))
        for oy in range(-width, width + 1):
            for ox in range(-width, width + 1):
                xx, yy = x + ox, y + oy
                if 0 <= xx < SIZE and 0 <= yy < SIZE:
                    grid[yy][xx] = 1


def build(source, anchor):
    to_utm = Transformer.from_crs("EPSG:3857", "EPSG:32618", always_xy=True)
    anchor_to_utm = Transformer.from_crs("EPSG:4326", "EPSG:32618", always_xy=True)
    ox, oy = anchor_to_utm.transform(*anchor)
    grid = [[0] * SIZE for _ in range(SIZE)]
    kept, points = 0, 0
    for feature in source.get("features", []):
        for line in iter_lines(feature.get("geometry") or {}):
            projected = []
            for point in line:
                if len(point) < 2:
                    continue
                east, north = to_utm.transform(float(point[0]), float(point[1]))
                tx = (east - ox + RADIUS_M) / METRES_PER_TILE
                ty = (RADIUS_M - (north - oy)) / METRES_PER_TILE
                projected.append((tx, ty))
            touched = False
            for a, b in zip(projected, projected[1:]):
                if (max(a[0], b[0]) < -2 or min(a[0], b[0]) > SIZE + 2 or
                    max(a[1], b[1]) < -2 or min(a[1], b[1]) > SIZE + 2):
                    continue
                rasterize_segment(grid, a, b)
                touched = True
                points += 1
            if touched:
                kept += 1
    occupied = sum(sum(row) for row in grid)
    if kept < 10 or occupied < 100:
        raise ValueError(f"candidate road coverage suspiciously small: {kept} lines, {occupied} pixels")
    metadata = {
        "name": "Lewistown fresh-map road candidate",
        "source": "Mifflin County GIS roads_101326 FeatureServer",
        "source_crs": "EPSG:3857",
        "projected_crs": "EPSG:32618",
        "origin": {"name": "Monument Square", "longitude": anchor[0], "latitude": anchor[1]},
        "orientation": "north-up; +X east; raster row 0 is north",
        "bounds_local_m": [-RADIUS_M, -RADIUS_M, RADIUS_M, RADIUS_M],
        "width": SIZE, "height": SIZE,
        "metres_per_tile": METRES_PER_TILE,
        "road_features_with_in_extent_segments": kept,
        "segments_rasterized": points,
        "occupied_road_pixels": occupied,
        "runtime_map_modified": False,
        "limitations": [
            "road-only candidate; no buildings, river mask, rail, terrain, or driving graph yet",
            "5 km extent is a documented prototype window, not a claim that the oblique image supplies scale",
            "must be visually checked against orthographic imagery before runtime integration"
        ]
    }
    return {"metadata": metadata, "road_grid": grid}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--roads", required=True)
    parser.add_argument("--controls", default="data/lewistown_landmark_controls.csv")
    parser.add_argument("--out", default="build/lewistown_new_map_candidate.json")
    args = parser.parse_args()
    source = json.loads(Path(args.roads).read_text(encoding="utf-8"))
    result = build(source, read_anchor(args.controls))
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, separators=(",", ":")) + "\n", encoding="utf-8")
    print(json.dumps(result["metadata"], indent=2))


if __name__ == "__main__":
    main()
