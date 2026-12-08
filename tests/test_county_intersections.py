#!/usr/bin/env python3
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from audit_county_intersections import crossing, inventory, nearest_landmark_intersections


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

    def test_ranks_nearby_landmark_candidates_without_claiming_match(self):
        points = [
            {"x": -8639000.0, "y": 4952000.0, "road_names": ["Main", "Mill"]},
            {"x": -8639100.0, "y": 4952100.0, "road_names": ["Market", "Main"]}
        ]
        controls = [{"name": "Test Square", "tile_x": "10", "tile_y": "20",
                     "longitude": "-77.57488", "latitude": "40.59761"}]
        result = nearest_landmark_intersections(points, controls, 2)
        self.assertEqual(result[0]["name"], "Test Square")
        self.assertEqual(result[0]["game_tile_marker"], [10, 20])
        self.assertEqual(len(result[0]["nearest_county_intersections"]), 2)
        self.assertIn("distance_m", result[0]["nearest_county_intersections"][0])

    def test_ignores_same_feature_self_crossing(self):
        data = {"features": [
            {"properties": {"NAME": "Loop"},
             "geometry": {"type": "LineString",
                          "coordinates": [[0, 0], [10, 10], [0, 10], [10, 0]]}}
        ]}
        self.assertEqual(inventory(data), [])


if __name__ == "__main__":
    unittest.main()
