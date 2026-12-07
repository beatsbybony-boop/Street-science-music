#!/usr/bin/env python3
"""Validate the checked-in 512x512 map and its vehicle road graph.

Run from the repository root: python3 tools/validate_map.py
This is a structural data check, not a substitute for driving the game in PPSSPP.
"""
from collections import deque
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / "src/map_data.h").read_text(encoding="utf-8")
SOURCE = (ROOT / "src/map_data.c").read_text(encoding="utf-8")


def macro(name):
    match = re.search(r"^#define\\s+" + re.escape(name) + r"\\s+(\\d+)\\s*$", HEADER, re.M)
    if not match:
        raise AssertionError(f"missing map header constant {name}")
    return int(match.group(1))


def initializer(name):
    match = re.search(
        r"\\b" + re.escape(name) + r"\\s*=\\s*\\{(.*?)\\n\\};",
        SOURCE,
        re.S,
    )
    if not match:
        raise AssertionError(f"could not find initializer for {name}")
    return match.group(1)


def integer_rows(name):
    body = initializer(name)
    rows = re.findall(r"\\{([^{}]*)\\}", body)
    return [[int(value) for value in re.findall(r"-?\\d+", row)] for row in rows]


def token_rows(name):
    body = initializer(name)
    rows = re.findall(r"\\{([^{}]*)\\}", body)
    return [re.findall(r"\\bT_[A-Z0-9_]+\\b", row) for row in rows]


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
        "T_XWALK_H", "T_XWALK_V", "T_TRK_N", "T_TRK_S",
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
    assert len(visited) == nodes, (
        f"road graph is disconnected: reached {len(visited)} of {nodes} nodes"
    )

    degrees = [len(row) for row in adjacency]
    directed_links = sum(degrees)
    print(f"Map dimensions: {width} x {height} ({width * height:,} tiles)")
    print(f"Road graph: {nodes} nodes, {directed_links // 2} reciprocal edges")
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
