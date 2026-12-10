#!/usr/bin/env python3
"""Regression tests for centerline-based LiDAR grade diagnostics."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from audit_candidate_road_centerline_grades import (
    bilinear, line_grade_samples, summarize, terrain_sampler,
)


def test_bilinear_plane():
    # z = 100 + 0.1*x - 0.2*y, sampled on a 10 m grid.
    grid = [[100 + 0.1*x - 0.2*y for x in (0, 10)] for y in (0, 10)]
    assert abs(bilinear(grid, 0.5, 0.5) - 99.5) < 1e-9


class Point:\n    def __init__(self, x, y): self.x, self.y = x, y\n    def distance(self, other): return ((self.x-other.x)**2 + (self.y-other.y)**2)**0.5\n\n\nclass Line:\n    length = 10.0\n    def interpolate(self, fraction, normalized=True): return Point(10.0*fraction, 5.0)\n\n\ndef test_centerline_grade_on_planar_surface():
    terrain = {
        "elevation_m": [[100.0, 101.0], [100.0, 101.0]],
        "grid_width": 2, "grid_height": 2,
        "bounds_utm_m": [0.0, 0.0, 10.0, 10.0],
        "missing_vertex_count": 0,
    }
    sample, _ = terrain_sampler(terrain)
    grades = line_grade_samples(Line(), sample, 10.0)
    assert len(grades) == 1
    assert abs(grades[0]["grade_pct"] - 10.0) < 1e-9


def test_summary_thresholds():
    result = summarize([1.0, 5.0, 10.0, 25.0])
    assert result["sample_count"] == 4
    assert result["samples_over_pct"]["20"] == 1
    assert result["grade_percentiles"]["100"] == 25.0


if __name__ == "__main__":
    test_bilinear_plane()
    test_centerline_grade_on_planar_surface()
    test_summary_thresholds()
    print("centerline road-grade diagnostic tests passed")
