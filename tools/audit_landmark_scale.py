#!/usr/bin/env python3
"""Audit map-to-ground scale using landmark pair distances only.

This is a diagnostic, NOT a georeference fitter: pairwise distances cannot
establish translation, rotation, axis direction, or an affine transform.
It helps expose wrong landmark pins and inconsistent source/runtime scale.
Requires numpy and pyproj.
"""
import argparse
import csv
import json
from pathlib import Path

import numpy as np
from pyproj import Transformer


def load_controls(path):
    rows = []
    with open(path, newline="", encoding="utf-8-sig") as handle:
        for line, row in enumerate(csv.DictReader(handle), start=2):
            try:
                rows.append({
                    "name": row["name"].strip(),
                    "tile_x": float(row["tile_x"]),
                    "tile_y": float(row["tile_y"]),
                    "longitude": float(row["longitude"]),
                    "latitude": float(row["latitude"]),
                })
            except (KeyError, ValueError) as exc:
                raise SystemExit(f"Invalid control CSV line {line}: {exc}")
    if len(rows) < 3:
        raise SystemExit("At least three named landmark controls are required.")
    if len({r["name"] for r in rows}) != len(rows):
        raise SystemExit("Landmark names must be unique.")
    return rows


def audit(rows, expected_tile_m=2.4, outlier_factor=1.35):
    project = Transformer.from_crs("EPSG:4326", "EPSG:32618", always_xy=True)
    ground = np.asarray([
        project.transform(r["longitude"], r["latitude"]) for r in rows
    ], dtype=np.float64)
    pixels = np.asarray([[r["tile_x"], r["tile_y"]] for r in rows], dtype=np.float64)
    pairs = []
    for i in range(len(rows)):
        for j in range(i + 1, len(rows)):
            tile_distance = float(np.linalg.norm(pixels[i] - pixels[j]))
            ground_distance = float(np.linalg.norm(ground[i] - ground[j]))
            if tile_distance < 1e-6 or ground_distance < 0.1:
                raise SystemExit("Duplicate or degenerate landmark controls detected.")
            pairs.append({
                "a": rows[i]["name"], "b": rows[j]["name"],
                "tile_distance": tile_distance,
                "ground_distance_m": ground_distance,
                "metres_per_tile": ground_distance / tile_distance,
            })
    ratios = np.asarray([p["metres_per_tile"] for p in pairs])
    median = float(np.median(ratios))
    mad = float(np.median(np.abs(ratios - median)))
    for pair in pairs:
        value = pair["metres_per_tile"]
        pair["scale_outlier"] = value > median * outlier_factor or value < median / outlier_factor
    return {
        "control_count": len(rows),
        "pair_count": len(pairs),
        "median_metres_per_tile": median,
        "median_absolute_deviation": mad,
        "runtime_tile_size_m": expected_tile_m,
        "runtime_scale_ratio": median / expected_tile_m,
        "runtime_scale_consistent_with_landmarks": abs(median - expected_tile_m) <= expected_tile_m * 0.10,
        "pairs": pairs,
        "warning": "Pair distances do not establish map origin, rotation, axis direction, or a valid georeference.",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("controls", help="CSV: name,tile_x,tile_y,longitude,latitude")
    parser.add_argument("--expected-tile-m", type=float, default=2.4)
    parser.add_argument("--out", help="Optional JSON report path")
    args = parser.parse_args()
    if args.expected_tile_m <= 0:
        parser.error("--expected-tile-m must be positive")
    report = audit(load_controls(args.controls), args.expected_tile_m)
    rendered = json.dumps(report, indent=2)
    if args.out:
        path = Path(args.out)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(rendered + "\\n", encoding="utf-8")
    print(rendered)


if __name__ == "__main__":
    main()
