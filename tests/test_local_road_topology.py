#!/usr/bin/env python3
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from audit_local_road_topology import analyse


class RoadTopologyTests(unittest.TestCase):
    def test_junctions_endpoints_and_components(self):
        nodes = [(0, 0), (64, 0), (128, 0), (64, 64), (0, 64), (256, 256)]
        links = [[1, 3, 4, -1, -1, -1],
                 [0, 2, -1, -1, -1, -1],
                 [1, -1, -1, -1, -1, -1],
                 [0, -1, -1, -1, -1, -1],
                 [0, -1, -1, -1, -1, -1],
                 [-1, -1, -1, -1, -1, -1]]
        result = analyse(nodes, links)
        self.assertEqual(result["node_count"], 6)
        self.assertEqual(result["edge_count"], 4)
        self.assertEqual(result["junction_count"], 1)
        self.assertEqual(result["endpoint_count"], 3)
        self.assertEqual(result["isolated_node_count"], 1)
        self.assertEqual(result["component_sizes"], [5, 1])
        self.assertEqual(result["junctions"][0]["node"], 0)

    def test_rejects_non_reciprocal_links(self):
        with self.assertRaisesRegex(ValueError, "non-reciprocal"):
            analyse([(0, 0), (64, 0)], [[1, -1, -1, -1, -1, -1],
                                      [-1, -1, -1, -1, -1, -1]])

    def test_rejects_invalid_link(self):
        with self.assertRaisesRegex(ValueError, "invalid graph link"):
            analyse([(0, 0)], [[2, -1, -1, -1, -1, -1]])


if __name__ == "__main__":
    unittest.main()
