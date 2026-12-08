#!/usr/bin/env python3
"""Tests for the independent County-road reference preview."""
import importlib.util
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1] / "tools" / "build_reference_road_preview.py"
spec = importlib.util.spec_from_file_location("reference_preview", MODULE)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def main():
    # EPSG:3857 coordinates for a short east-west line near Monument Square.
    from pyproj import Transformer
    project = Transformer.from_crs("EPSG:4326", "EPSG:3857", always_xy=True)
    west = project.transform(-77.5755, 40.59761)
    east = project.transform(-77.5742, 40.59761)
    source = {"features": [{
        "type": "Feature", "properties": {"ROAD_NAME": "Test Street"},
        "geometry": {"type": "LineString", "coordinates": [west, east]}
    }]}
    result = module.build_preview(source, (-77.57488, 40.59761), 1000)
    meta = result["metadata"]
    assert meta["output_crs"] == "EPSG:32618"
    assert meta["local_origin"]["name"] == "Monument Square"
    assert meta["orientation"].startswith("north-up")
    assert meta["legacy_game_alignment"] == "not_attempted"
    assert meta["runtime_map_modified"] is False
    assert meta["middle_road_speedway_coverage"] == "not_verified"
    assert len(result["features"]) == 1
    points = result["features"][0]["geometry"]["coordinates"]
    assert points[0][0] < points[-1][0], "eastward road should increase local X"
    assert max(abs(v) for p in points for v in p) < 1000
    try:
        module.build_preview(source, (-77.57488, 40.59761), 100)
    except ValueError:
        pass
    else:
        raise AssertionError("invalid radius accepted")
    print("Reference preview tests passed.")


if __name__ == "__main__":
    main()
