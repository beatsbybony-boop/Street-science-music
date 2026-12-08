#!/usr/bin/env python3
"""Regression tests for map georeference fit/hold-out/scale safety gates."""
import csv
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from pyproj import Transformer

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools" / "fit_map_georef.py"
TO_GEO = Transformer.from_crs("EPSG:32618", "EPSG:4326", always_xy=True)


def write_controls(path, tile_size=2.4, bad_check_m=0.0, roles=None):
    points = [
        (20, 20, "fit"),
        (450, 25, "fit"),
        (25, 450, "fit"),
        (450, 450, "check"),
        (240, 250, "check"),
    ]
    if roles is not None:
        points = [(x, y, roles[i]) for i, (x, y, _) in enumerate(points)]
    with path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.writer(handle)
        writer.writerow(["tile_x", "tile_y", "longitude", "latitude", "role"])
        for index, (x, y, role) in enumerate(points):
            east = 650000.0 + tile_size * x
            north = 4500000.0 - tile_size * y
            if role == "check" and index == 3:
                east += bad_check_m
            lon, lat = TO_GEO.transform(east, north)
            writer.writerow([x, y, lon, lat, role])


def run_case(directory, name, **kwargs):
    csv_path = directory / f"{name}.csv"
    out_path = directory / f"{name}.json"
    write_controls(csv_path, **kwargs)
    return subprocess.run(
        [sys.executable, str(SCRIPT), str(csv_path), "--out", str(out_path)],
        text=True, capture_output=True, check=False,
    ), out_path


def main():
    with tempfile.TemporaryDirectory() as temp:
        directory = Path(temp)

        result, manifest_path = run_case(directory, "valid")
        assert result.returncode == 0, result.stderr
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        assert manifest["verified"] is True
        assert manifest["fit_control_count"] == 3
        assert manifest["check_control_count"] == 2
        assert manifest["max_check_residual_m"] < 0.05

        result, _ = run_case(directory, "wrong_scale", tile_size=5.5)
        assert result.returncode != 0 and "tile scale" in result.stderr, result.stderr

        result, _ = run_case(directory, "bad_holdout", bad_check_m=20.0)
        assert result.returncode != 0 and "held-out check residual" in result.stderr, result.stderr

        result, _ = run_case(
            directory, "no_checks",
            roles=["fit", "fit", "fit", "fit", "fit"],
        )
        assert result.returncode != 0 and "held-out check controls" in result.stderr, result.stderr

    print("Georeference regression tests passed: valid fit, scale mismatch, held-out error, missing checks.")


if __name__ == "__main__":
    main()
