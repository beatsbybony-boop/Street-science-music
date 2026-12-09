import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "fresh_control_audit", ROOT / "tools/audit_fresh_candidate_controls.py"
)
AUDIT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(AUDIT)


def fixture():
    controls = [
        {"name": "Monument Square", "longitude": "-77.57488", "latitude": "40.59761"},
        {"name": "Embassy Theatre", "longitude": "-77.57429", "latitude": "40.59696"},
        {"name": "Lewistown Station", "longitude": "-77.5803", "latitude": "40.5882"},
        {"name": "Mitchell Field", "longitude": "-77.56368", "latitude": "40.59113"},
        {"name": "Old Stone Arch Bridge", "longitude": "-77.55650", "latitude": "40.58454"},
    ]
    pins = {
        "Monument Square": [256.0, 256.0],
        "Embassy Theatre": [260.9, 263.54],
        "Lewistown Station": [205.9, 361.6],
        "Mitchell Field": [350.91, 332.5],
        "Old Stone Arch Bridge": [410.96, 409.23],
    }
    manifest = {
        "extent_m": [5000, 5000],
        "metres_per_tile": 5000 / 512,
        "projection": "EPSG:32618",
        "origin": {"name": "Monument Square", "longitude": -77.57488, "latitude": 40.59761},
        "orientation": "north-up; +X east; row 0 north",
        "landmarks": pins,
    }
    return controls, manifest


def test_candidate_landmark_pins_match_fresh_grid():
    controls, manifest = fixture()
    report = AUDIT.audit(controls, manifest)
    assert report["status"] == "candidate_control_coordinates_consistent"
    assert report["checked_count"] == 5
    assert report["alignment_verified"] is False
    assert report["runtime_integration_authorized"] is False


def test_pin_mismatch_fails_without_promoting_alignment():
    controls, manifest = fixture()
    manifest["landmarks"]["Mitchell Field"] = [300.0, 300.0]
    report = AUDIT.audit(controls, manifest)
    assert report["status"] == "candidate_control_audit_failed"
    assert report["errors"]
    assert report["alignment_verified"] is False


if __name__ == "__main__":
    test_candidate_landmark_pins_match_fresh_grid()
    test_pin_mismatch_fails_without_promoting_alignment()
    print("Fresh candidate control audit tests passed.")
