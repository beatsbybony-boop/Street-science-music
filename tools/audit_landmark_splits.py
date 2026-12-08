#!/usr/bin/env python3
"""Enumerate every 3-fit / 2-holdout split of provisional map controls.

This is a diagnostic, not a georeference writer. It reveals whether a transform
only looks good because a particular control was included in the fit. No
candidate is accepted unless independent holdouts and runtime scale both pass.
Requires numpy and pyproj.
"""
import argparse
import csv
import itertools
import json
import math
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
    if len(rows) < 5:
        raise SystemExit("Need at least five controls for independent 3-fit/2-check splits.")
    if len({r["name"] for r in rows}) != len(rows):
        raise SystemExit("Control names must be unique.")
    return rows


def audit(rows, expected_tile_m=2.4, tolerance=0.10, max_error_m=8.0):
    project = Transformer.from_crs("EPSG:4326", "EPSG:32618", always_xy=True)
    pixels = np.asarray([[r["tile_x"], r["tile_y"], 1.0] for r in rows])
    ground = np.asarray([
        project.transform(r["longitude"], r["latitude"]) for r in rows
    ])
    candidates = []
    for fit_ids in itertools.combinations(range(len(rows)), 3):
        check_ids = tuple(i for i in range(len(rows)) if i not in fit_ids)
        fit_a = pixels[list(fit_ids)]
        if np.linalg.matrix_rank(fit_a) < 3:
            continue
        coeff, _, _, _ = np.linalg.lstsq(fit_a, ground[list(fit_ids)], rcond=None)
        fit_errors = np.linalg.norm(fit_a @ coeff - ground[list(fit_ids)], axis=1)
        check_errors = np.linalg.norm(pixels[list(check_ids)] @ coeff - ground[list(check_ids)], axis=1)
        x_scale = float(math.hypot(*coeff[0, :2]))
        y_scale = float(math.hypot(*coeff[1, :2]))
        max_check = float(check_errors.max())
        check_rms = float(np.sqrt(np.mean(check_errors ** 2)))
        scale_ok = (
            abs(x_scale - expected_tile_m) <= expected_tile_m * tolerance
            and abs(y_scale - expected_tile_m) <= expected_tile_m * tolerance
        )
        error_ok = max_check <= max_error_m and float(fit_errors.max()) <= max_error_m
        candidates.append({
            "fit_controls": [rows[i]["name"] for i in fit_ids],
            "check_controls": [rows[i]["name"] for i in check_ids],
            "fit_max_residual_m": round(float(fit_errors.max()), 3),
            "check_rms_residual_m": round(check_rms, 3),
            "check_max_residual_m": round(max_check, 3),
            "tile_x_scale_m": round(x_scale, 4),
            "tile_y_scale_m": round(y_scale, 4),
            "scale_gate_passed": scale_ok,
            "residual_gate_passed": error_ok,
            "candidate_passed": scale_ok and error_ok,
        })
    if not candidates:
        raise SystemExit("No non-collinear 3-control fit groups found.")
    candidates.sort(key=lambda c: (c["check_max_residual_m"], c["check_rms_residual_m"]))
    passed = [c for c in candidates if c["candidate_passed"]]
    return {
        "control_count": len(rows),
        "candidate_split_count": len(candidates),
        "fit_controls_per_split": 3,
        "holdout_controls_per_split": len(rows) - 3,
        "expected_runtime_tile_size_m": expected_tile_m,
        "scale_tolerance_fraction": tolerance,
        "maximum_residual_m": max_error_m,
        "verified": bool(passed),
        "passing_split_count": len(passed),
        "best_candidate": candidates[0],
        "candidates": candidates,
        "warning": "Diagnostic only. Even a passing split requires control provenance review before terrain baking.",
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("controls")
    ap.add_argument("--expected-tile-m", type=float, default=2.4)
    ap.add_argument("--scale-tolerance", type=float, default=0.10)
    ap.add_argument("--max-error-m", type=float, default=8.0)
    ap.add_argument("--out", default="build/landmark_split_audit.json")
    args = ap.parse_args()
    if args.expected_tile_m <= 0 or args.max_error_m <= 0 or args.scale_tolerance < 0:
        ap.error("tile size and maximum error must be positive; tolerance cannot be negative")
    report = audit(load_controls(args.controls), args.expected_tile_m,
                   args.scale_tolerance, args.max_error_m)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in (
        "control_count", "candidate_split_count", "verified",
        "passing_split_count", "best_candidate"
    )}, indent=2))


if __name__ == "__main__":
    main()
