#!/usr/bin/env python3
"""Regression checks for the remote Middle Road Speedway placement."""
from collections import deque
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / "src/map_data.h").read_text(encoding="utf-8")
SOURCE = (ROOT / "src/map_data.c").read_text(encoding="utf-8")


def initializer(name):
    start = SOURCE.index(name)
    opening = SOURCE.index("{", start)
    closing = SOURCE.index("};", opening)
    return SOURCE[opening + 1:closing]


def token_rows(name):
    return [re.findall(r"\\bT_[A-Z0-9_]+\\b", row)
            for row in re.findall(r"\\{([^{}]*)\\}", initializer(name))]


def integer_rows(name):
    return [[int(v) for v in re.findall(r"-?\\d+", row)]
            for row in re.findall(r"\\{([^{}]*)\\}", initializer(name))]


def macro(name):
    match = re.search(r"^#define\\s+" + re.escape(name) + r"\\s+(\\d+)\\s*$", HEADER, re.M)
    assert match, f"missing {name}"
    return int(match.group(1))


def main():
    ground = token_rows("map_a[MAP_H][MAP_W]")
    buildings = integer_rows("map_b[MAP_H][MAP_W]")
    spots = integer_rows("spot_pos[6][2]")
    places = integer_rows("place_pos[N_PLACES][3]")
    positions = integer_rows("node_pos[N_NODES][2]")
    links = integer_rows("node_link[N_NODES][6]")

    assert macro("N_NODES") == 971
    assert macro("GIS_CORE_NODES") == 918
    assert (macro("SPW_X"), macro("SPW_Y")) == (40, 376)
    assert spots[1] == [40, 376]
    assert places[20][:2] == [40, 376]
    assert ((40 - 218) ** 2 + (376 - 127) ** 2) ** 0.5 > 300

    track = [(x, y) for y, row in enumerate(ground)
             for x, tile in enumerate(row) if tile == "T_DIRT_TRACK"]
    assert len(track) >= 90, f"too few dedicated dirt-track/access tiles: {len(track)}"
    assert min(x for x, _ in track) >= 26 and max(x for x, _ in track) <= 55
    assert min(y for _, y in track) >= 369 and max(y for _, y in track) <= 384
    for x, y in track:
        assert buildings[y][x] == 0, f"building footprint overlaps Speedway at {x},{y}"
        assert ground[y][x] not in ("T_WATER0", "T_WATER1")

    expected = [
        (43.5, 368.5), (42.5, 370.5), (48.5, 371.5),
        (52.5, 376.5), (48.5, 381.5), (40.5, 382.5),
        (32.5, 381.5), (28.5, 376.5), (32.5, 371.5)
    ]
    assert len(positions) == 971 and len(links) == 971
    for idx, (x, y) in enumerate(expected, start=962):
        px, py = positions[idx]
        assert (px / 64, py / 64) == (x, y), f"wrong Speedway node {idx}"
        assert ground[py // 64][px // 64] in ("T_DIRT_TRACK", "T_ROAD")

    assert 962 in links[937], "Speedway access spur is not connected to rural road node 937"
    assert set(v for v in links[962] if v >= 0) == {937, 963}
    loop_edges = {(963, 964), (964, 965), (965, 966), (966, 967),
                  (967, 968), (968, 969), (969, 970), (970, 963)}
    for a, b in loop_edges:
        assert b in links[a] and a in links[b], f"oval edge {a}<->{b} is missing"

    adjacency = [[v for v in row if v >= 0] for row in links]
    visited = {0}
    queue = deque([0])
    while queue:
        n = queue.popleft()
        for nxt in adjacency[n]:
            if nxt not in visited:
                visited.add(nxt)
                queue.append(nxt)
    assert len(visited) == len(positions), "Speedway nodes disconnect the vehicle graph"
    print(f"Remote Speedway layout passed: {len(track)} dirt-track/access tiles, "
          "8-node oval, town-connected access, no building or water overlap")


if __name__ == "__main__":
    main()
