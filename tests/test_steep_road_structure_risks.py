#!/usr/bin/env python3
"""Tests for waterway-aware steep-road review classification."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from classify_steep_road_structure_risks import classify


def test_waterway_proximity_is_review_hint_not_runtime_edit():
    audit = {"profiles": {"0": {"multi_scale_windows_m": {"20": {
        "worst_segments": [{
            "grade_pct": 45.0, "road": "US HIGHWAY 322",
            "elevation_delta_m": 9.0,
            "start_utm": [500000.0, 4500000.0],
            "end_utm": [500020.0, 4500000.0],
        }]
    }}}}}
    # EPSG:3857 coordinate of the same approximate point, transformed from UTM 18N.
    from pyproj import Transformer
    to_web = Transformer.from_crs("EPSG:32618", "EPSG:3857", always_xy=True).transform
    x, y = to_web(500010.0, 4500000.0)
    hydro = {"metadata": {"output_crs": "EPSG:3857"}, "layers": {
        "flowline": [{"geometry": {"type": "LineString", "coordinates": [[x-100, y], [x+100, y]]}}]
    }}
    result = classify(audit, hydro)
    assert result["unique_review_locations"] == 1
    assert result["review_locations"][0]["review_class"] == "waterway_structure_review"
    assert result["review_locations"][0]["nearest_flowline_m"] == 0.0
    assert result["runtime_map_modified"] is False


def test_far_from_water_is_surface_review():
    audit = {"profiles": {"0": {"multi_scale_windows_m": {"20": {
        "worst_segments": [{
            "grade_pct": 25.0, "road": "US HIGHWAY 322",
            "elevation_delta_m": 5.0,
            "start_utm": [500000.0, 4500000.0],
            "end_utm": [500020.0, 4500000.0],
        }]
    }}}}}
    from pyproj import Transformer
    to_web = Transformer.from_crs("EPSG:32618", "EPSG:3857", always_xy=True).transform
    x, y = to_web(500010.0, 4500000.0)
    hydro = {"metadata": {"output_crs": "EPSG:3857"}, "layers": {
        "flowline": [{"geometry": {"type": "LineString", "coordinates": [[x-100, y+500], [x+100, y+500]]}}]
    }}
    result = classify(audit, hydro)
    assert result["review_locations"][0]["review_class"] == "road_surface_vs_bare_earth_review"


if __name__ == "__main__":
    test_waterway_proximity_is_review_hint_not_runtime_edit()
    test_far_from_water_is_surface_review()
    print("steep road structure-risk diagnostic tests passed")
