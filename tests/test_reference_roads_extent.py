#!/usr/bin/env python3
"""Tests for geographic control-derived County GIS search bounds."""
import importlib.util
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1] / "tools" / "fetch_lewistown_reference_roads.py"
spec = importlib.util.spec_from_file_location("reference_roads", MODULE)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def main():
    points = [(-77.57488, 40.59761), (-77.5803, 40.5882),
              (-77.55741, 40.58467)]
    box = module.projected_search_bbox(points, 1500)
    assert len(box) == 4 and box[0] < box[2] and box[1] < box[3]
    tighter = module.projected_search_bbox(points, 500)
    assert tighter[0] > box[0] and tighter[1] > box[1]\n    assert tighter[2] < box[2] and tighter[3] < box[3]
    try:
        module.projected_search_bbox(points, -1)
    except ValueError:
        pass
    else:
        raise AssertionError("negative margin accepted")
    try:
        module.projected_search_bbox([(200, 40)], 100)
    except Exception:
        pass
    else:
        raise AssertionError("invalid geographic point accepted")
    print("Reference-road extent tests passed.")


if __name__ == "__main__":
    main()
