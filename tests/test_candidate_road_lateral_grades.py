#!/usr/bin/env python3
"""Regression tests for lateral road-grade diagnostics."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from audit_candidate_road_lateral_grades import line_parts


def test_line_parts_accepts_lines_and_multilines():
    from shapely.geometry import LineString, MultiLineString
    line = LineString([(0, 0), (10, 0)])
    multi = MultiLineString([[(0, 0), (5, 0)], [(5, 0), (10, 0)]])
    assert len(line_parts(line)) == 1
    assert len(line_parts(multi)) == 2


if __name__ == "__main__":
    test_line_parts_accepts_lines_and_multilines()
    print("lateral road-grade diagnostic tests passed")
