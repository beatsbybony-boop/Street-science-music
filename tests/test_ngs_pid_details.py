#!/usr/bin/env python3
"""Regression tests for NOAA PID control-quality screening."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools.audit_ngs_pid_details import assess_control, audit


class NgsPidDetailTests(unittest.TestCase):
    def setUp(self):
        self.inventory = {
            "pid": "KW2924", "name": "VISCOSE",
            "longitude": -77.5820459417, "latitude": 40.58592015,
            "eligible_for_alignment_check": True,
        }
        self.detail = {
            "pid": "KW2924", "name": "VISCOSE",
            "lon": "-77.5820459417", "lat": "40.58592015",
            "posDatum": "NAD 83(1992)", "posSource": "ADJUSTED",
            "posOrder": "1", "condition": "GOOD", "stability": "C",
            "lastRecovered": "20230706", "lastRecoveredBy": "SURVEYOR",
            "monumentType": "DD = SURVEY DISK", "stamping": "VISCOSE",
            "setting": "SET IN CONCRETE", "netAccHz": "2.0",
        }

    def test_recent_good_adjusted_stable_mark_is_screening_candidate(self):
        result = assess_control(self.inventory, self.detail)
        self.assertEqual(result["review_status"], "eligible_for_checkpoint_screening")
        self.assertEqual(result["review_reasons"], [])

    def test_old_recovery_and_missing_stability_are_not_ready(self):
        detail = dict(self.detail, lastRecovered="1935", stability=" ")
        result = assess_control(self.inventory, detail)
        self.assertEqual(result["review_status"], "needs_field_recovery_or_rejection")
        self.assertTrue(any("older than 2020" in reason for reason in result["review_reasons"]))
        self.assertTrue(any("stability" in reason for reason in result["review_reasons"]))

    def test_coordinate_mismatch_is_rejected(self):
        result = assess_control(self.inventory, dict(self.detail, lon="-77.50"))
        self.assertFalse(result["coordinates_match_inventory"])
        self.assertTrue(result["review_reasons"])

    def test_inventory_audit_preserves_alignment_gate(self):
        payload = {"controls": [self.inventory]}
        def fake_fetch(_pids):
            return [self.detail]
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / "input.json"
            output = Path(temp) / "output.json"
            import json
            source.write_text(json.dumps(payload), encoding="utf-8")
            report = audit(source, output, fetcher=fake_fetch)
            self.assertFalse(report["alignment_verified"])
            self.assertFalse(report["runtime_integration_authorized"])
            self.assertEqual(report["checkpoint_ready_count"], 1)


if __name__ == "__main__":
    unittest.main()
