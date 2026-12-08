#!/usr/bin/env python3
"""Regression tests for exhaustive landmark fit/holdout split audit."""
import csv
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from pyproj import Transformer

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools" / "audit_landmark_splits.py"
TO_GEO = Transformer.from_crs("EPSG:32618", "EPSG:4326", always_xy=True)


def write_controls(path, tile_m=2.4, perturb=0.0):
    points = [(20, 20), (450, 25), (25, 450), (450, 450), (240, 250)]
    with path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.writer(handle)
        writer.writerow(["name", "tile_x", "tile_y", "longitude", "latitude"])
        for i, (x, y) in enumerate(points):
            east = 650000 + tile_m * x
            north = 4500000 - tile_m * y
            if i == 4:
                east += perturb
            lon, lat = TO_GEO.transform(east, north)
            writer.writerow([f"P{i}", x, y, lon, lat])


def main():
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        csv_path = root / "controls.csv"
        out_path = root / "audit.json"
        write_controls(csv_path)
        result = subprocess.run(
            [sys.executable, str(SCRIPT), str(csv_path), "--out", str(out_path)],
            text=True, capture_output=True, check=False,
        )
        assert result.returncode == 0, result.stderr
        report = json.loads(out_path.read_text())
        assert report["verified"] is True
        assert report["passing_split_count"] > 0
        assert report["candidate_split_count"] == 10

        write_controls(csv_path, tile_m=5.7)
        result = subprocess.run(
            [sys.executable, str(SCRIPT), str(csv_path), "--out", str(out_path)],
            text=True, capture_output=True, check=False,
        )
        report = json.loads(out_path.read_text())
        assert report["verified"] is False
        assert report["passing_split_count"] == 0

    print("Landmark split audit tests passed: valid independent splits and rejected scale mismatch.")


if __name__ == "__main__":
    main()
