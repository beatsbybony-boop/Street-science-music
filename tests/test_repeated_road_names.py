#!/usr/bin/env python3
"""Tests for repeated County road-name spatial-instance inventory."""
import unittest
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools.audit_repeated_road_names import audit


def feature(name, coords, fid):
    return {"type": "Feature", "properties": {"feat_name": name, "fid": fid, "municipali": "LEWISTOWN"},
            "geometry": {"type": "LineString", "coordinates": coords}}


class RepeatedRoadNameTests(unittest.TestCase):
    def test_connected_segments_are_one_instance_and_disconnected_same_name_is_separate(self):
        doc = {"type": "FeatureCollection", "features": [
            feature("MAIN ST", [[-8635000, 4952000], [-8634900, 4952000]], 1),
            feature("MAIN ST", [[-8634900, 4952000], [-8634800, 4952000]], 2),
            feature("MAIN ST", [[-8635000, 4952400], [-8634900, 4952400]], 3),
            feature("OAK", [[-8635000, 4952600], [-8634900, 4952600]], 4),
        ]}
        result = audit(doc)
        main = next(x for x in result["repeated_names"] if x["name"] == "MAIN ST")
        self.assertEqual(main["source_feature_count"], 3)
        self.assertEqual(main["spatial_instance_count"], 2)
        self.assertEqual(result["runtime_map_modified"], False)

    def test_report_does_not_invent_instances_for_unnamed_features(self):
        doc = {"type": "FeatureCollection", "features": [
            feature("", [[-8635000, 4952000], [-8634900, 4952000]], 1),
        ]}
        result = audit(doc)
        self.assertEqual(result["named_road_count"], 0)
        self.assertEqual(result["unnamed_feature_count"], 1)


if __name__ == "__main__":
    unittest.main()
