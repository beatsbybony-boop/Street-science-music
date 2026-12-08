#!/usr/bin/env python3
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from audit_county_intersections import crossing, inventory


class CountyIntersectionTests(unittest.TestCase):
    def test_proper_crossing(self):
        self.assertAlmostEqual(crossing((0, 0), (10, 10), (0, 10), (10, 0))[0], 5)
        self.assertIsNone(crossing((0, 0), (5, 0), (5, 0), (10, 0)))

    def test_inventory_detects_named_crossing(self):
        data = {"features": [
            {"properties": {"STREET_NAME": "Main St"},
             "geometry": {"type": "LineString", "coordinates": [[0, 5], [10, 5]]}},
            {"properties": {"STREET_NAME": "Mill St"},
             "geometry": {"type": "LineString", "coordinates": [[5, 0], [5, 10]]}}
        ]}
        result = inventory(data)
        self.assertEqual(len(result), 1)
        self.assertEqual(result[0]["road_names"], ["Main St", "Mill St"])
        self.assertEqual(result[0]["source_feature_count"], 2)

    def test_ignores_same_feature_self_crossing(self):
        data = {"features": [
            {"properties": {"NAME": "Loop"},
             "geometry": {"type": "LineString",
                          "coordinates": [[0, 0], [10, 10], [0, 10], [10, 0]]}}
        ]}
        self.assertEqual(inventory(data), [])


if __name__ == "__main__":
    unittest.main()
