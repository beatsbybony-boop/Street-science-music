#!/usr/bin/env python3
"""Regression tests for fine-grained road hotspot profiles."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from profile_candidate_road_grade_hotspots import profile_segment, build_report


def test_profile_detects_constant_grade():
    segment = {"start_utm": [0, 0], "end_utm": [10, 0]}
    result = profile_segment(segment, lambda x, y: 100.0 + x * 0.1, 2.0)
    assert result["summary"]["sample_count"] == 6
    assert result["summary"]["net_grade_pct"] == 10.0
    assert result["summary"]["max_local_grade_pct"] == 10.0
    assert result["summary"]["elevation_range_m"] == 1.0


def test_profile_exposes_local_spike():
    segment = {"start_utm": [0, 0], "end_utm": [10, 0]}
    def elevation(x, y):
        return 10.0 if 4.0 <= x <= 6.0 else 0.0
    result = profile_segment(segment, elevation, 2.0)
    assert result["summary"]["elevation_range_m"] == 10.0
    assert result["summary"]["max_local_grade_pct"] == 500.0
    assert result["summary"]["net_grade_pct"] == 0.0


def test_report_stays_diagnostic_only():
    audit = {"intervals": {"10": {"worst_segments": [
        {"start_utm": [0, 0], "end_utm": [10, 0], "grade_pct": 10,
         "road_name": "Test Road"}
    ]}}}
    terrain = {
        "elevation_m": [[100, 101], [100, 101]],
        "grid_width": 2, "grid_height": 2,
        "bounds_utm_m": [0, 0, 10, 10], "missing_vertex_count": 0,
    }
    report = build_report(audit, terrain, limit=1, spacing_m=2)
    assert report["status"] == "diagnostic_only_not_runtime"
    assert report["runtime_map_modified"] is False
    assert report["segment_count"] == 1


if __name__ == "__main__":
    test_profile_detects_constant_grade()
    test_profile_exposes_local_spike()
    test_report_stays_diagnostic_only()
    print("road hotspot profile tests passed")
