#!/usr/bin/env python3
"""Regression checks for landmark-to-building footprint associations."""
from tools.audit_landmark_buildings import audit


def test_landmark_footprint_associations():
    report = audit(
        "build/lewistown_buildings.geojson",
        "data/lewistown_landmark_controls.csv",
    )
    # These controls should fall on/very near their actual County footprints.
    for name in ("Monument Square", "Embassy Theatre", "Lewistown Station"):
        assert report[name]["nearest_footprint_distance_m"] <= 2.0, (name, report[name])
    assert report["Old Stone Arch Bridge"]["nearest_footprint_distance_m"] <= 5.0
    # Mitchell Field is an open sports field, not a building footprint.
    assert report["Mitchell Field"]["nearest_footprint_distance_m"] >= 50.0
    assert report["Embassy Theatre"]["nearest_footprint_area_m2"] > 500.0
    assert report["Lewistown Station"]["nearest_footprint_area_m2"] > 1000.0


if __name__ == "__main__":
    test_landmark_footprint_associations()
    print("Landmark building-footprint association tests passed.")
