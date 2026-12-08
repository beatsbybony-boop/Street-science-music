#!/usr/bin/env python3
"""Fit and independently validate an affine world transform from map controls.

CSV format: tile_x,tile_y,longitude,latitude,role
role must be "fit" for transform controls or "check" for held-out validation
controls. Use at least three well-separated fit controls and two independent
check controls. Tile coordinates refer to tile CENTRES (map_data.c convention).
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
    ap.add_argument("controls", help="CSV with tile_x,tile_y,longitude,latitude,role")
    ap.add_argument("--out", default="build/lewistown_georef.json")
    ap.add_argument("--max-error-m", type=float, default=8.0,
                    help="Maximum allowed residual on held-out check controls")
    ap.add_argument("--expected-tile-size-m", type=float, default=2.4,
                    help="Current runtime world tile size; scale mismatch blocks verification")
    ap.add_argument("--scale-tolerance", type=float, default=0.10,
                    help="Allowed fractional deviation from expected tile size")
    args = ap.parse_args()

    controls = []
    with open(args.controls, newline="", encoding="utf-8-sig") as f:
        for line, row in enumerate(csv.DictReader(f), start=2):
            role = row.get("role", "").strip().lower()
            if role not in ("fit", "check"):
                raise SystemExit(f"CSV line {line}: role must be 'fit' or 'check'.")
            controls.append({
                "tile_x": float(row["tile_x"]),
                "tile_y": float(row["tile_y"]),
                "longitude": float(row["longitude"]),
                "latitude": float(row["latitude"]),
                "role": role,
            })
    fit_controls = [c for c in controls if c["role"] == "fit"]
    check_controls = [c for c in controls if c["role"] == "check"]
    if len(fit_controls) < 3 or len(check_controls) < 2:
        raise SystemExit(
            "Need at least three fit controls plus two separate held-out check controls. "
            "Do not validate a transform using the same points used to fit it."
        )
    if args.max_error_m <= 0 or args.expected_tile_size_m <= 0 or args.scale_tolerance < 0:
        raise SystemExit("Error limit and expected tile size must be positive; scale tolerance non-negative.")

    to_utm = Transformer.from_crs("EPSG:4326", CRS, always_xy=True)
    def arrays(rows):
        pixels, ground = [], []
        for c in rows:
            east, north = to_utm.transform(c["longitude"], c["latitude"])
            pixels.append([c["tile_x"], c["tile_y"], 1.0])
            ground.append([east, north])
        return np.asarray(pixels, dtype=np.float64), np.asarray(ground, dtype=np.float64)

    A_fit, B_fit = arrays(fit_controls)
    A_check, B_check = arrays(check_controls)
    if np.linalg.matrix_rank(A_fit) < 3:
        raise SystemExit("Fit controls are collinear or too close together; spread them around the map.")

    coeff, _, _, _ = np.linalg.lstsq(A_fit, B_fit, rcond=None)
    fit_errors = np.sqrt(np.sum((A_fit @ coeff - B_fit) ** 2, axis=1))
    check_errors = np.sqrt(np.sum((A_check @ coeff - B_check) ** 2, axis=1))
    fit_rms = float(np.sqrt(np.mean(fit_errors ** 2)))
    check_rms = float(np.sqrt(np.mean(check_errors ** 2)))
    fit_worst = float(fit_errors.max())
    check_worst = float(check_errors.max())
    if check_worst > args.max_error_m:
        raise SystemExit(
            f"Georeference rejected: held-out check residual {check_worst:.2f} m "
            f"exceeds {args.max_error_m:.2f} m. Fit RMS={fit_rms:.2f} m; "
            "review control coordinates and map positions."
        )
    if fit_worst > args.max_error_m:
        raise SystemExit(f"Georeference rejected: fit residual {fit_worst:.2f} m exceeds the error limit.")

    # Rows are game tile X/Y; columns are easting/northing.
    x_vec = coeff[0].tolist()
    y_vec = coeff[1].tolist()
    determinant = x_vec[0] * y_vec[1] - x_vec[1] * y_vec[0]
    if abs(determinant) < 1e-6:
        raise SystemExit("Fitted transform is singular.")
    x_scale = math.hypot(x_vec[0], x_vec[1])
    y_scale = math.hypot(y_vec[0], y_vec[1])
    expected = args.expected_tile_size_m
    allowed = expected * args.scale_tolerance
    if abs(x_scale - expected) > allowed or abs(y_scale - expected) > allowed:
        raise SystemExit(
            "Georeference rejected: fitted tile scale "
            f"X={x_scale:.3f} m, Y={y_scale:.3f} m does not match "
            f"runtime TS={expected:.3f} m within {args.scale_tolerance:.0%}. "
            "Resolve the map/world scale mismatch before baking terrain."
        )

    error_by_index = {}
    for group, errors in ((fit_controls, fit_errors), (check_controls, check_errors)):
        for control, error in zip(group, errors):
            error_by_index[id(control)] = float(error)
    payload = {
        "crs": CRS,
        "tile_coordinate_convention": "tile-centres; tile_x increases east/right, tile_y increases down/south in source raster",
        "map_width_tiles": 512,
        "map_height_tiles": 512,
        "tile_size_m_runtime": expected,
        "affine_tile_to_utm": coeff.tolist(),
        "tile_x_scale_m": x_scale,
        "tile_y_scale_m": y_scale,
        "fit_rms_residual_m": fit_rms,
        "check_rms_residual_m": check_rms,
        "max_fit_residual_m": fit_worst,
        "max_check_residual_m": check_worst,
        "rms_residual_m": check_rms,
        "max_residual_m": check_worst,
        "fit_control_count": len(fit_controls),
        "check_control_count": len(check_controls),
        "controls": [
            {**c, "residual_m": error_by_index[id(c)]}
            for c in controls
        ],
        "verified": True
    }
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {out}; fit RMS {fit_rms:.2f} m, held-out check RMS {check_rms:.2f} m")
    print(f"Maximum held-out residual {check_worst:.2f} m; fitted scale X {x_scale:.3f}, Y {y_scale:.3f} m/tile")


if __name__ == "__main__":
    main()
