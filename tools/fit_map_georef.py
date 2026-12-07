#!/usr/bin/env python3
"""Fit and validate an affine world transform from game-map tile controls.

CSV format: tile_x,tile_y,longitude,latitude
Tile coordinates refer to tile CENTRES (same convention as map_data.c).
Use at least four well-separated controls; three fit an affine transform but
cannot provide an independent residual check.
Requires: numpy, pyproj.
"""
import argparse
import csv
import json
import math
from pathlib import Path

import numpy as np
from pyproj import Transformer

CRS = "EPSG:32618"  # WGS84 / UTM zone 18N; metric sampling CRS


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("controls", help="CSV with tile_x,tile_y,longitude,latitude")
    ap.add_argument("--out", default="build/lewistown_georef.json")
    ap.add_argument("--max-error-m", type=float, default=8.0)
    ap.add_argument("--expected-tile-size-m", type=float, default=2.4,
                    help="Current runtime world tile size; scale mismatch blocks verification")
    ap.add_argument("--scale-tolerance", type=float, default=0.10,
                    help="Allowed fractional deviation from expected tile size")
    args = ap.parse_args()

    controls = []
    with open(args.controls, newline="", encoding="utf-8-sig") as f:
        for row in csv.DictReader(f):
            controls.append((float(row["tile_x"]), float(row["tile_y"]),
                             float(row["longitude"]), float(row["latitude"])))
    if len(controls) < 4:
        raise SystemExit("Need at least four independent controls; three only fit, they do not validate.")

    to_utm = Transformer.from_crs("EPSG:4326", CRS, always_xy=True)
    pixels, ground = [], []
    for tx, ty, lon, lat in controls:
        east, north = to_utm.transform(lon, lat)
        pixels.append([tx, ty, 1.0])
        ground.append([east, north])
    A = np.asarray(pixels, dtype=np.float64)
    B = np.asarray(ground, dtype=np.float64)
    if np.linalg.matrix_rank(A) < 3:
        raise SystemExit("Controls are collinear or too close together; spread them around the map.")
    coeff, _, _, _ = np.linalg.lstsq(A, B, rcond=None)
    predicted = A @ coeff
    errors = np.sqrt(np.sum((predicted - B) ** 2, axis=1))
    rms = float(np.sqrt(np.mean(errors ** 2)))
    worst = float(errors.max())
    if worst > args.max_error_m:
        raise SystemExit(f"Georeference rejected: max residual {worst:.2f} m exceeds {args.max_error_m:.2f} m.")

    # Rows are game tile X/Y; columns are easting/northing.
    x_vec = coeff[0].tolist()
    y_vec = coeff[1].tolist()
    determinant = x_vec[0] * y_vec[1] - x_vec[1] * y_vec[0]
    if abs(determinant) < 1e-6:
        raise SystemExit("Fitted transform is singular.")
    x_scale = math.hypot(x_vec[0], x_vec[1])
    y_scale = math.hypot(y_vec[0], y_vec[1])
    expected = args.expected_tile_size_m
    if expected <= 0 or args.scale_tolerance < 0:
        raise SystemExit("Expected tile size must be positive and scale tolerance non-negative.")
    allowed = expected * args.scale_tolerance
    if abs(x_scale - expected) > allowed or abs(y_scale - expected) > allowed:
        raise SystemExit(
            "Georeference rejected: fitted tile scale "
            f"X={x_scale:.3f} m, Y={y_scale:.3f} m does not match "
            f"runtime TS={expected:.3f} m within {args.scale_tolerance:.0%}. "
            "Resolve the map/world scale mismatch before baking terrain."
        )
    payload = {
        "crs": CRS,
        "tile_coordinate_convention": "tile-centres; tile_x increases east/right, tile_y increases down/south in source raster",
        "map_width_tiles": 512,
        "map_height_tiles": 512,
        "tile_size_m_runtime": args.expected_tile_size_m,
        "affine_tile_to_utm": coeff.tolist(),
        "tile_x_scale_m": x_scale,
        "tile_y_scale_m": y_scale,
        "rms_residual_m": rms,
        "max_residual_m": worst,
        "controls": [
            {"tile_x": c[0], "tile_y": c[1], "longitude": c[2],
             "latitude": c[3], "residual_m": float(e)}
            for c, e in zip(controls, errors)
        ],
        "verified": True
    }
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {out}; {len(controls)} controls, RMS {rms:.2f} m, max {worst:.2f} m")
    print(f"Fitted scale: X {x_scale:.3f} m/tile, Y {y_scale:.3f} m/tile")


if __name__ == "__main__":
    main()
