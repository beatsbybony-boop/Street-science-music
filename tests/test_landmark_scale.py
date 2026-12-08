#!/usr/bin/env python3
"""Regression tests for pairwise landmark scale audit."""
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from audit_landmark_scale import audit, load_controls


def main():
    with tempfile.TemporaryDirectory() as temp:
        csv_path = Path(temp) / "controls.csv"
        csv_path.write_text(
            "name,tile_x,tile_y,longitude,latitude\\n"
            "A,0,0,-77.5800,40.6000\\n"
            "B,100,0,-77.5745,40.6000\\n"
            "C,0,100,-77.5800,40.5946\\n",
            encoding="utf-8",
        )
        report = audit(load_controls(csv_path), expected_tile_m=2.4)
        assert report["control_count"] == 3
        assert report["pair_count"] == 3
        assert report["median_metres_per_tile"] > 5.0
        assert report["runtime_scale_consistent_with_landmarks"] is False
        assert "do not establish" in report["warning"]
    print("Landmark scale audit tests passed.")


if __name__ == "__main__":
    main()
