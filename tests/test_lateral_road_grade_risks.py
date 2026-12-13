#!/usr/bin/env python3
"""Tests for conservative lateral-profile road-grade classification."""
import sys
from pathlib import Path
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from classify_lateral_road_grade_risks import classify


class LateralRoadGradeRiskTests(unittest.TestCase):
    def test_similar_offsets_are_classified_as_broad_terrain(self):
        result = classify({"roads": [{
            "road": "US HIGHWAY 322",
            "centerline_p95_pct": 21.94,
            "adjacent_offsets_p95_pct": {"5": 21.85, "-5": 20.06, "10": 22.14, "-10": 19.74, "15": 20.21, "-15": 20.56}
        }]})
        row = result["roads"][0]
        self.assertEqual(row["classification"], "terrain_grade_consistent_across_offsets")
        self.assertFalse(result["runtime_map_modified"])

    def test_centerline_only_spike_is_review_not_auto_corrected(self):
        result = classify({"roads": [{
            "road": "TEST ROAD",
            "centerline_p95_pct": 35.0,
            "adjacent_offsets_p95_pct": {"5": 10.0, "-5": 11.0, "10": 12.0, "-10": 9.0}
        }]})
        self.assertEqual(result["roads"][0]["classification"], "centerline_localized_grade_review")
        self.assertIn("before changing elevations", result["roads"][0]["interpretation"])

    def test_low_grade_roads_are_omitted(self):
        result = classify({"roads": [{
            "road": "FLAT ROAD",
            "centerline_p95_pct": 4.0,
            "adjacent_offsets_p95_pct": {"5": 3.0, "-5": 4.0}
        }]})
        self.assertEqual(result["reviewed_road_count"], 0)


if __name__ == "__main__":
    unittest.main()
