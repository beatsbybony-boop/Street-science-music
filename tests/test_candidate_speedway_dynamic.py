#!/usr/bin/env python3
"""Guard the fresh-map Speedway against legacy-map coordinate regressions."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "tools/build_runtime_map_candidate_v2.py").read_text(encoding="utf-8")

def main():
    assert "speedway=(40.0,376.0)" not in SOURCE
    assert "speedway=(float(spw_x),float(spw_y))" in SOURCE
    assert "County-mask-verified open area" in SOURCE
    assert "nearest_road(start" in SOURCE
    assert "speedway_extension" in SOURCE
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
    assert "links.extend([[-1]*6 for _ in range(9)])" in SOURCE
    print("Fresh-map Speedway coordinate guard passed.")

if __name__ == "__main__":
    main()
