#!/usr/bin/env python3
"""Synthetic tests for the candidate road-grade diagnostic."""
import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("road_grade_audit", ROOT / "tools" / "audit_candidate_road_grades.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

def main():
    candidate = {
        "metadata": {"width": 2, "height": 2, "metres_per_tile": 10.0},
        "road_grid": [[1, 1], [0, 0]]
    }
    terrain = {
        "grid_width": 3, "grid_height": 3,
        "grid_vertex_spacing_m": [10.0, 10.0],
        "missing_vertex_count": 0,
        "elevation_m": [[0, 10, 20], [0, 10, 20], [0, 10, 20]]
    }
    report = module.audit(candidate, terrain)
    assert report["road_tiles_sampled"] == 2
    assert report["adjacent_road_pairs"] == 1
    assert report["grade_percentiles"]["100"] == 100.0
    assert report["pairs_over_grade_pct"]["30"] == 1
    assert report["hotspot_cluster_count"] == 1
    assert report["hotspot_clusters"][0]["cell_count"] == 2
    assert report["hotspot_clusters"][0]["bounds_tiles"] == [0, 0, 1, 0]
    assert report["hotspot_clusters"][0]["max_touching_grade_pct"] == 100.0
    assert report["runtime_map_modified"] is False
    print("candidate road-grade audit tests passed")

if __name__ == "__main__":
    main()
