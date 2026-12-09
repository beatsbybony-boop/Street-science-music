#!/usr/bin/env python3
import json
import unittest
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from urllib.parse import parse_qs, urlparse
import tools.fetch_ngs_controls as ngs


class FakeResponse:
    def __init__(self, payload):
        self.payload = json.dumps(payload).encode()
    def __enter__(self): return self
    def __exit__(self, *args): return False
    def read(self): return self.payload


class NgsControlTests(unittest.TestCase):
    def setUp(self):
        self.candidate = {"metadata": {
            "projected_crs": "EPSG:32618", "width": 512, "height": 512,
            "bounds_local_m": [-2500.0, -2500.0, 2500.0, 2500.0],
            "origin": {"name": "Monument Square", "longitude": -77.57488, "latitude": 40.59761}}}

    def test_bbox_and_query(self):
        bbox = ngs.candidate_bbox(self.candidate)
        self.assertEqual(len(bbox), 4)
        self.assertLess(bbox[0], bbox[2])
        params = ngs.build_query_params(bbox)
        self.assertIn("COUNTY='Mifflin'", params["where"])
        self.assertEqual(params["outSR"], "4326")

    def test_normalize_preserves_quality_fields(self):
        got = ngs.normalize_features([{"attributes": {"PID": "AB1234", "POS_ORDER": "1",
            "POS_CHECK": "Y", "POS_SRCE": "ADJUSTED"}, "geometry": {"x": -77.57, "y": 40.60}}])
        self.assertEqual(got[0]["pid"], "AB1234")
        self.assertEqual(got[0]["position_order"], "1")
        self.assertEqual(got[0]["position_check"], "Y")

    def test_fetch_paginates(self):
        offsets = []
        def opener(request, timeout=0):
            params = parse_qs(urlparse(request.full_url).query)
            offset = int(params["resultOffset"][0])
            offsets.append(offset)
            n = 2 if offset == 0 else 1
            return FakeResponse({"features": [{"attributes": {"OBJECTID": offset+i+1},
                "geometry": {"x": -77.57, "y": 40.60}} for i in range(n)]})
        rows = ngs.fetch_controls([-77.61, 40.57, -77.54, 40.62], opener=opener, page_size=2)
        self.assertEqual(offsets, [0, 2])
        self.assertEqual(len(rows), 3)

    def test_rejects_wrong_candidate_scale(self):
        self.candidate["metadata"]["bounds_local_m"] = [-1200.0, -1200.0, 1200.0, 1200.0]
        with self.assertRaises(ValueError):
            ngs.candidate_bbox(self.candidate)


if __name__ == "__main__":
    unittest.main()
