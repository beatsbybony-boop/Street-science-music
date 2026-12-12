#!/usr/bin/env python3
"""Synthetic tests for the OSM/County centerline alignment diagnostic."""
import unittest
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools.audit_osm_county_road_alignment import audit


def line(coords, **props):
    return {"type": "Feature", "properties": props,
            "geometry": {"type": "LineString", "coordinates": coords}}


class AlignmentAuditTests(unittest.TestCase):
    def test_aligned_offset_and_supplemental_roads_are_distinguished(self):
        county = {"type": "FeatureCollection", "features": [
            line([[-8635000, 4952000], [-8634900, 4952000]], feat_name="MAIN"),
            line([[-8635000, 4952300], [-8634900, 4952300]], feat_name="OAK"),
        ]}
        osm = {"type": "FeatureCollection", "features": [
            line([[-8635000, 4952001], [-8634900, 4952001]], name="Main", osm_id=1, highway="residential"),
            line([[-8635000, 4952330], [-8634900, 4952330]], name="Oak", osm_id=2, highway="residential"),
            line([[-8635000, 4952700], [-8634900, 4952700]], name="Pine", osm_id=3, highway="service"),
        ]}
        result = audit(county, osm, sample_spacing=20)
        classes = [f["classification"] for f in result["features"]]
        self.assertEqual(classes, ["within_5m", "over_15m", "over_15m"])
        self.assertGreater(result["features"][1]["same_name_county_median_m"], 15.0)
        self.assertLess(result["features"][1]["same_name_county_median_m"], 30.0)
        self.assertEqual(result["status"], "diagnostic_only_no_geometry_modified")
        self.assertFalse(result["runtime_map_modified"])


if __name__ == "__main__":
    unittest.main()
