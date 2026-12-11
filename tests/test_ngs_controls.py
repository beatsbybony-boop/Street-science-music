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
        self.assertIn("STATE='PA'", params["where"])
        self.assertEqual(params["outSR"], "4326")

    def test_normalize_noaa_fields_and_scaled_flag(self):
        got = ngs.normalize_features([
            {"pid": "AB1234", "name": "GOOD", "lon": "-77.57", "lat": "40.60",
             "posSource": "ADJUSTED", "posDatum": "NAD83(2011)", "posOrder": "1"},
            {"pid": "CD1234", "name": "SCALED", "lon": "-77.58", "lat": "40.61",
             "posSource": "SCALED", "posDatum": "NAD83"}])
        self.assertEqual(got[0]["pid"], "AB1234")
        self.assertTrue(got[0]["eligible_for_alignment_check"])
        self.assertTrue(got[1]["scaled_position"])
        self.assertFalse(got[1]["eligible_for_alignment_check"])
        held = ngs.normalize_features([{"pid": "EF1234", "lat": "40.6", "lon": "-77.5", "posSource": "HD_HELD1", "posDatum": "NAD83"}])[0]
        self.assertFalse(held["eligible_for_alignment_check"])

    def test_noaa_bbox_request(self):
        seen = []
        def opener(request, timeout=0):
            seen.append(parse_qs(urlparse(request.full_url).query))
            return FakeResponse([{"pid": "AB1234", "lat": "40.60", "lon": "-77.57"}])
        rows = ngs.fetch_noaa_controls([-77.61, 40.57, -77.54, 40.62], opener=opener)
        self.assertEqual(len(rows), 1)
        self.assertEqual(seen[0]["minlon"], ["-77.61"])

    def test_falls_back_to_pasda_after_noaa_failure(self):
        def fail(_bbox):
            raise RuntimeError("NOAA offline")
        def pasda(_bbox):
            return [{"attributes": {"PID": "XY1234", "POS_SRCE": "ADJUSTED",
                                    "POS_DATUM": "NAD83"}, "geometry": {"x": -77.57, "y": 40.60}}]
        rows, attempts = ngs.collect_controls([0, 0, 1, 1], noaa_fetcher=fail, pasda_fetcher=pasda)
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["source"], "PASDA NGS monumentation layer")
        self.assertEqual(attempts[0]["status"], "unavailable")
        self.assertEqual(attempts[1]["status"], "success")

    def test_fetch_pasda_paginates(self):
        offsets = []
        def opener(request, timeout=0):
            params = parse_qs(urlparse(request.full_url).query)
            offset = int(params["resultOffset"][0])
            offsets.append(offset)
            n = 2 if offset == 0 else 1
            return FakeResponse({"features": [{"attributes": {"OBJECTID": offset+i+1},
                "geometry": {"x": -77.57, "y": 40.60}} for i in range(n)]})
        rows = ngs.fetch_pasda_controls([-77.61, 40.57, -77.54, 40.62], opener=opener, page_size=2)
        self.assertEqual(offsets, [0, 2])
        self.assertEqual(len(rows), 3)

    def test_queries_both_sources_and_deduplicates_by_pid(self):
        calls = []
        def noaa(_bbox):
            calls.append("noaa")
            return [{"pid": "AB1234", "name": "NOAA copy", "lon": -77.57, "lat": 40.60}]
        def pasda(_bbox):
            calls.append("pasda")
            return [
                {"attributes": {"PID": "AB1234", "NAME": "PASDA duplicate"},
                 "geometry": {"x": -77.57, "y": 40.60}},
                {"attributes": {"PID": "CD5678", "NAME": "PASDA unique"},
                 "geometry": {"x": -77.58, "y": 40.61}},
            ]
        rows, attempts = ngs.collect_controls([0, 0, 1, 1],
                                               noaa_fetcher=noaa, pasda_fetcher=pasda)
        self.assertEqual(calls, ["noaa", "pasda"])
        self.assertEqual({row["pid"] for row in rows}, {"AB1234", "CD5678"})
        self.assertEqual(len(rows), 2)
        self.assertEqual(rows[0]["source"], "NOAA NGS Data Explorer")
        self.assertEqual(rows[1]["source"], "PASDA NGS monumentation layer")
        self.assertEqual([a["status"] for a in attempts], ["success", "success"])

    def test_rejects_wrong_candidate_scale(self):
        self.candidate["metadata"]["bounds_local_m"] = [-1200.0, -1200.0, 1200.0, 1200.0]
        with self.assertRaises(ValueError):
            ngs.candidate_bbox(self.candidate)


if __name__ == "__main__":
    unittest.main()
