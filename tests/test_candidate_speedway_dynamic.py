#!/usr/bin/env python3
"""Guard the fresh-map Speedway against legacy-map coordinate regressions."""
from pathlib import Path
import importlib.util

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "tools/build_runtime_map_candidate_v2.py").read_text(encoding="utf-8")
SPEC = importlib.util.spec_from_file_location("runtime_map_v2", ROOT / "tools/build_runtime_map_candidate_v2.py")
BUILDER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(BUILDER)

def main():
    assert "speedway=(40.0,376.0)" not in SOURCE
    assert "speedway=(float(spw_x),float(spw_y))" in SOURCE
    assert "County-mask-verified open area" in SOURCE
    assert "nearest_road(start" in SOURCE
    assert "speedway_extension" in SOURCE
    assert "terrain_height_at_tile(terrain, xx, yy)" in SOURCE
    assert "speedway_site_score(dist, blocked, terrain_relief)" in SOURCE
    assert BUILDER.speedway_site_score(1.0, 0, 36.9) is None
    assert BUILDER.speedway_site_score(0.0, 0, 3.1) < BUILDER.speedway_site_score(5.4, 0, 2.6)
    assert "road_node_tiles" in SOURCE
    assert "road_nodes_by_tile = {}" in SOURCE
    assert "road_nodes_by_tile.get((xx,yy))" in SOURCE
    assert "track_blocked = False" in SOURCE
    assert "if track_blocked:" in SOURCE
    assert "Speedway oval contains a missing or one-way graph segment" in SOURCE
    assert "one or more Speedway gameplay nodes are disconnected" in SOURCE
    assert "for nx,ny,ni in road_node_tiles" in SOURCE
    assert "connect_graph(entry_idx,access_graph_node)" in SOURCE
    assert "connect_graph(loop_indices[k],loop_indices[(k+1)%8])" in SOURCE
    assert "sector_samples = []" in SOURCE
    assert "for sy in range(4):" in SOURCE
    assert "for sx in range(4):" in SOURCE
    assert "full-map road movement coverage too sparse" in SOURCE
    assert 'manifest["full_map_drive_smoke_sectors"] = sector_samples' in SOURCE
    assert '"mark-position", "run 30 0 0 1", "expect-moved 0.75"' in SOURCE
    assert "links.extend([[-1]*6 for _ in range(9)])" in SOURCE
    print("Fresh-map Speedway coordinate guard passed.")

if __name__ == "__main__":
    main()
