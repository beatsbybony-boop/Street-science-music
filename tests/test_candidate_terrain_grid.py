#!/usr/bin/env python3
"""Guard the map-matched LiDAR terrain grid resolution."""
import importlib.util
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
spec = importlib.util.spec_from_file_location("candidate_terrain", ROOT / "tools" / "build_candidate_terrain.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

def main():
    assert module.GRID == 513
    runtime_builder = (ROOT / "tools" / "build_runtime_map_candidate_v2.py").read_text()
    assert 'terrain["grid_width"]!=513' in runtime_builder
    assert 'terrain["grid_height"]!=513' in runtime_builder
    assert 'TERRAIN_GRID_W {terrain[\'grid_width\']}' in runtime_builder
    print("513x513 LiDAR terrain grid contract passed")

if __name__ == "__main__":
    main()
