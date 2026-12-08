#!/usr/bin/env python3
import importlib.util
from pathlib import Path

spec = importlib.util.spec_from_file_location("new_map", Path("tools/build_new_map_candidate.py"))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

def test_raster_line():
    grid = [[0] * module.SIZE for _ in range(module.SIZE)]
    module.rasterize_segment(grid, (10, 10), (20, 10))
    assert sum(grid[10]) >= 11

def test_bounds_and_scale():
    assert module.SIZE == 512
    assert abs(module.METRES_PER_TILE - 9.765625) < 1e-9
    assert module.RADIUS_M == 2500.0

if __name__ == "__main__":
    test_raster_line()
    test_bounds_and_scale()
    print("PASS: fresh-map candidate raster tests")
