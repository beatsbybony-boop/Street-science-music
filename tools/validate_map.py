#!/usr/bin/env python3
"""Validate the checked-in 512x512 map and its vehicle road graph."""
from collections import deque
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / "src/map_data.h").read_text(encoding="utf-8")
SOURCE = (ROOT / "src/map_data.c").read_text(encoding="utf-8")


def macro(name):
    match = re.search(r"^#define\s+" + re.escape(name) + r"\s+(\d+)\s*$", HEADER, re.M)
    if not match:
        raise AssertionError(f"missing map header constant {name}")
    return int(match.group(1))


def initializer(name):
    start = SOURCE.index(name)
    opening = SOURCE.index("{", start)
    closing = SOURCE.index("};", opening)
    return SOURCE[opening + 1:closing]


def integer_rows(name):
    rows = re.findall(r"\{([^{}]*)\}", initializer(name))
    return [[int(value) for value in re.findall(r"-?\d+", row)] for row in rows]


def token_rows(name):
    rows = re.findall(r"\{([^{}]*)\}", initializer(name))
    return [re.findall(r"\bT_[A-Z0-9_]+\b", row) for row in rows]


def main():
    width, height, nodes = macro("MAP_W"), macro("MAP_H"), macro("N_NODES")
    assert (width, height) == (512, 512), f"unexpected map dimensions: {width}x{height}"

    ground = token_rows("map_a[MAP_H][MAP_W]")
    assert len(ground) == height, f"map_a has {len(ground)} rows, expected {height}"
    assert all(len(row) == width for row in ground), "map_a contains a row with the wrong width"

    positions = integer_rows("node_pos[N_NODES][2]")
    links = integer_rows("node_link[N_NODES][6]")
    assert len(positions) == nodes and all(len(row) == 2 for row in positions), "bad road-node position table"
    assert len(links) == nodes and all(len(row) == 6 for row in links), "bad road-node link table"

    road_tiles = {
        "T_ROAD", "T_RD_N", "T_RD_S", "T_RD_W", "T_RD_E",
        "T_XWALK_H", "T_XWALK_V", "T_TRK_N", "T_TRK_S", "T_DIRT_TRACK",
    }
    adjacency = [[] for _ in range(nodes)]
    reciprocal_edges = set()
    for index, ((x, y), row) in enumerate(zip(positions, links)):
        assert 0 <= x < width * 64 and 0 <= y < height * 64, (
            f"road node {index} is outside map bounds: ({x}, {y})"
        )
        tile_x, tile_y = x // 64, y // 64
        assert ground[tile_y][tile_x] in road_tiles, (
            f"road node {index} ({tile_x}, {tile_y}) is on {ground[tile_y][tile_x]}, not a road tile"
        )

        ended = False
        for slot, target in enumerate(row):
            if target < 0:
                ended = True
                continue
            assert not ended, f"node {index} has a link after its -1 sentinel (slot {slot})"
            assert target < nodes, f"node {index} links to invalid node {target}"
            assert target != index, f"node {index} links to itself"
            adjacency[index].append(target)
            reciprocal_edges.add((index, target))

    assert all(adjacency), "one or more road nodes have no links"
    for source, target in reciprocal_edges:
        assert (target, source) in reciprocal_edges, f"road link {source}->{target} is not reciprocal"

    visited = {0}
    queue = deque([0])
    while queue:
        current = queue.popleft()
        for target in adjacency[current]:
            if target not in visited:
                visited.add(target)
                queue.append(target)
    assert len(visited) == nodes, f"road graph is disconnected: reached {len(visited)} of {nodes} nodes"

    # Check whether gameplay/deal landmarks are actually near the generated driving network.
    spot_positions = integer_rows("spot_pos[6][2]")
    spot_names = re.findall(r'"([^"]+)"', initializer("spot_name[6]"))
    assert len(spot_positions) == 6 and len(spot_names) == 6, "bad named spot table"
    for name, (tile_x, tile_y) in zip(spot_names, spot_positions):
        if name == "MIDDLE ROAD SPEEDWAY":
            assert nearest <= 10, f"Middle Road Speedway access road is disconnected ({nearest:.1f} tiles)"
        nearest = min(
            ((x / 64.0 - tile_x) ** 2 + (y / 64.0 - tile_y) ** 2) ** 0.5
            for x, y in positions
        )
        if nearest > 25:
            print(f"WARNING: {name} is {nearest:.1f} tiles from the nearest vehicle-route node")

    degrees = [len(row) for row in adjacency]
    print(f"Map dimensions: {width} x {height} ({width * height:,} tiles)")
    print(f"Road graph: {nodes} nodes, {len(reciprocal_edges) // 2} reciprocal edges")
    print(f"Connectivity: all {nodes} nodes in one component")
    print(f"Road alignment: all {nodes} nodes fall on road-class map tiles")
    print(f"Node degree range: {min(degrees)}-{max(degrees)}")
    print("PASS: map and vehicle road graph structural validation")


if __name__ == "__main__":
    try:
        main()
    except (AssertionError, OSError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        sys.exit(1)
