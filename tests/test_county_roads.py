#!/usr/bin/env python3
"""Tests that County multipart road features retain disconnected path parts."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from fetch_mifflin_roads import arcgis_paths_to_geometry


def main():
    single = arcgis_paths_to_geometry([[[1, 2], [3, 4]]])
    assert single == {"type": "LineString", "coordinates": [[1.0, 2.0], [3.0, 4.0]]}

    multipart = arcgis_paths_to_geometry([
        [[1, 2], [3, 4]],
        [[10, 20], [30, 40]],
    ])
    assert multipart["type"] == "MultiLineString"
    assert len(multipart["coordinates"]) == 2
    assert multipart["coordinates"][0][-1] == [3.0, 4.0]
    assert multipart["coordinates"][1][0] == [10.0, 20.0]

    assert arcgis_paths_to_geometry([]) is None
    assert arcgis_paths_to_geometry([[[1, 2]]]) is None
    print("County road geometry tests passed: single, multipart and empty paths.")


if __name__ == "__main__":
    main()
