#!/usr/bin/env python3
"""Validate the checked-in vector Lewistown map (src/map_vec_data.c) and its road graph."""
from collections import deque
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / "src/map_vec.h").read_text(encoding="utf-8")
SOURCE = (ROOT / "src/map_vec_data.c").read_text(encoding="utf-8")


def macro(name):
    match = re.search(r"^#define\s+" + re.escape(name) + r"\s+(-?\d+)\s*$", HEADER, re.M)
    if not match:
        raise AssertionError(f"missing map header constant {name}")
    return int(match.group(1))


def num(value):
    text = value.strip()
    if text.lower().startswith(("0x", "-0x")):
        return int(text, 16)
    return int(text, 10)


def table(name, required=True):
    marker = re.search(r"\b" + re.escape(name) + r"\b", SOURCE)
    if not marker:
        if required:
            raise AssertionError(f"missing table {name}")
        return []
    start = SOURCE.index("{", marker.end())
    depth = 0
    for pos in range(start, len(SOURCE)):
        if SOURCE[pos] == "{":
            depth += 1
        elif SOURCE[pos] == "}":
            depth -= 1
            if depth == 0:
                body = SOURCE[start + 1:pos]
                return [[num(value) for value in re.findall(r"-?(?:0x[0-9a-fA-F]+|\d+)", row)]
                        for row in re.findall(r"\{([^{}]*)\}", body)]
    raise AssertionError(f"unterminated table {name}")


def float_table(name):
    marker = re.search(r"\b" + re.escape(name) + r"\b", SOURCE)
    if not marker:
        raise AssertionError(f"missing float table {name}")
    start = SOURCE.index("{", marker.end())
    end = SOURCE.index("};", start)
    body = SOURCE[start + 1:end]
    token = r"[-+]?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][-+]?\d+)?"
    return [[float(value) for value in re.findall(token, row)]
            for row in re.findall(r"\{([^{}]*)\}", body)]


def scalar_table(name):
    """Flat numeric initializer with no inner braces (e.g. *_xy arrays)."""
    marker = re.search(r"\b" + re.escape(name) + r"\s*\[\s*\]\s*=\s*\{", SOURCE)
    if not marker:
        raise AssertionError(f"missing flat table {name}")
    start = marker.end()
    end = SOURCE.index("};", start)
    return [num(value) for value in re.findall(r"-?(?:0x[0-9a-fA-F]+|\d+)", SOURCE[start:end])]


def require_rows(name, expected, width):
    rows = table(name)
    if len(rows) != expected:
        raise AssertionError(f"{name} has {len(rows)} rows, expected {expected}")
    if any(len(row) != width for row in rows):
        raise AssertionError(f"{name} has a row with the wrong width (expected {width})")
    return rows


def main():
    width, height = macro("MAP_W"), macro("MAP_H")
    if (width, height) != (2048, 2048):
        raise AssertionError(f"unexpected map dimensions: {width}x{height}")
    ts_match = re.search(r"^#define\s+MAP_METRES_PER_TILE\s+([0-9.]+)f?\s*$", HEADER, re.M)
    if not ts_match:
        raise AssertionError("missing map header constant MAP_METRES_PER_TILE")
    ts = float(ts_match.group(1))
    if abs(ts - 2.5) > 1e-6:
        raise AssertionError(f"unexpected tile size: {ts}")
    world = width * ts
    nodes = macro("N_NODES")
    n_bld, n_lines, n_xing = macro("N_BLD"), macro("N_LINES"), macro("N_XING")
    n_bridge, n_parked, n_places = macro("N_BRIDGE"), macro("N_PARKED"), macro("N_PLACES")

    vbld = require_rows("vbld", n_bld, 8)
    vbld_xy = scalar_table("vbld_xy")
    vbld_tri_flat = scalar_table("vbld_tri")
    n_vertices = len(vbld_xy) // 2
    if len(vbld_xy) % 2:
        raise AssertionError("vbld_xy has an odd number of coordinates")
    if any(x > 65535 or z > 65535 for x, z in zip(vbld_xy[::2], vbld_xy[1::2])):
        raise AssertionError("vbld_xy coordinate outside uint16 range")
    if any(i >= n_vertices for i in vbld_tri_flat):
        raise AssertionError("vbld_tri references a vertex outside vbld_xy")
    for index, (v, t, nv, nt, floors, style, kind, roof) in enumerate(vbld):
        if nv < 3 or nt < 1:
            raise AssertionError(f"building {index} has bad vertex/triangle counts")
        if v + nv > n_vertices or t * 3 + nt * 3 > len(vbld_tri_flat):
            raise AssertionError(f"building {index} spans past its vertex/triangle tables")
        if floors < 1 or style >= 18 or kind > 2:
            raise AssertionError(f"building {index} has bad floors/style/kind")
        if roof == 0:
            raise AssertionError(f"building {index} has no roof colour")

    vline = require_rows("vline", n_lines, 6)
    vline_xy = scalar_table("vline_xy")
    n_line_pts = len(vline_xy) // 2
    if len(vline_xy) % 2:
        raise AssertionError("vline_xy has an odd number of coordinates")
    for index, (v, n, w_dm, name, kind, oneway) in enumerate(vline):
        if n < 2 or v + n > n_line_pts:
            raise AssertionError(f"line {index} spans past vline_xy")
        if kind > 5 or w_dm == 0:
            raise AssertionError(f"line {index} has bad kind/width")
        if name >= 341:
            raise AssertionError(f"line {index} has an invalid street name index")

    vxing = require_rows("vxing", n_xing, 5)
    for index, (x, z, ang, hw_dm, flags) in enumerate(vxing):
        if x <= 0 or z <= 0 or x > 65535 or z > 65535:
            raise AssertionError(f"crossing {index} is outside the map")
        if hw_dm == 0 or ang > 255 or flags > 7:
            raise AssertionError(f"crossing {index} has invalid angle/width/flags")

    wpoly = table("wpoly")
    wpoly_xy = scalar_table("wpoly_xy")
    n_wpoly_pts = len(wpoly_xy) // 2
    for index, row in enumerate(wpoly):
        if len(row) != 2 or row[0] + row[1] > n_wpoly_pts or row[1] < 3:
            raise AssertionError(f"water polygon {index} has a bad range")

    bridges = float_table("vbridge")
    if len(bridges) < n_bridge:
        raise AssertionError("vbridge is missing bridge rows")
    for index, row in enumerate(bridges[:n_bridge]):
        if len(row) != 7:
            raise AssertionError(f"bridge {index} has the wrong width")
        ax, az, bx, bz, ha, hb, hw = row
        if hw <= 0 or not (0 <= ax <= world and 0 <= bx <= world and 0 <= az <= world and 0 <= bz <= world):
            raise AssertionError(f"bridge {index} is outside the map or has bad width")
        if abs(ha) > 5000 or abs(hb) > 5000:
            raise AssertionError(f"bridge {index} has an implausible deck height")

    node_pos = require_rows("node_pos", nodes, 2)
    node_link = require_rows("node_link", nodes, 6)
    node_limit = int(round(width * 16))
    adjacency = [set() for _ in range(nodes)]
    reverse = [set() for _ in range(nodes)]
    edge_count = 0
    for index, ((x, y), row) in enumerate(zip(node_pos, node_link)):
        if not (0 <= x < node_limit and 0 <= y < node_limit):
            raise AssertionError(f"road node {index} is outside map bounds: ({x}, {y})")
        ended = False
        for slot, target in enumerate(row):
            if target < 0:
                ended = True
                continue
            if ended:
                raise AssertionError(f"node {index} has a link after its -1 sentinel (slot {slot})")
            if target >= nodes:
                raise AssertionError(f"node {index} links to invalid node {target}")
            if target == index:
                raise AssertionError(f"node {index} links to itself")
            if target in adjacency[index]:
                raise AssertionError(f"node {index} has duplicate link to {target}")
            adjacency[index].add(target)
            reverse[target].add(index)
            edge_count += 1
        if not adjacency[index]:
            raise AssertionError(f"road node {index} has no links")

    visited = {0}
    queue = deque([0])
    while queue:
        current = queue.popleft()
        for target in adjacency[current] | reverse[current]:
            if target not in visited:
                visited.add(target)
                queue.append(target)
    if len(visited) != nodes:
        raise AssertionError(f"road graph is disconnected: reached {len(visited)} of {nodes} nodes")

    def check_points(name, rows, cols, max_tile):
        if len(rows) != cols:
            raise AssertionError(f"{name} has {len(rows)} rows, expected {cols}")
        if any(len(row) != 2 for row in rows):
            raise AssertionError(f"{name} has a row with the wrong width")
        for index, (x, y) in enumerate(rows):
            if not (0 <= x < max_tile and 0 <= y < max_tile):
                raise AssertionError(f"{name}[{index}] is outside the map: ({x}, {y})")

    spots = require_rows("spot_pos", 6, 2)
    services = require_rows("svc_pos", 5, 2)
    places = require_rows("place_pos", n_places, 3)
    pickups = require_rows("pickup_pos", macro("N_PICKUPS"), 3)
    parked = require_rows("parked_pos", n_parked, 4)
    for name, rows in (("spot_pos", spots), ("svc_pos", services), ("place_pos", places),
                       ("pickup_pos", pickups), ("parked_pos", parked)):
        for index, row in enumerate(rows):
            x, y = (row[1], row[2]) if name == "parked_pos" else (row[0], row[1])
            if not (0 <= x < width and 0 <= y < height):
                raise AssertionError(f"{name}[{index}] is outside the map: ({x}, {y})")

    print(f"Vector map: {width} x {height} tiles ({world:.0f} m square)")
    print(f"Buildings: {n_bld}; lines: {n_lines}; crossings: {n_xing}; bridges: {n_bridge}")
    print(f"Road graph: {nodes} nodes, {edge_count} directed links in one component")
    print("Landmarks: 6 spots, 5 services, %d places, %d parked cars" % (n_places, n_parked))
    print("PASS: vector map and vehicle road graph structural validation")


if __name__ == "__main__":
    try:
        main()
    except (AssertionError, OSError, ValueError, LookupError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        sys.exit(1)
