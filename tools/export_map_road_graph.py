#!/usr/bin/env python3
"""Export the generated Lewistown road graph for GIS alignment.

Coordinates are deliberately LOCAL map metres, not longitude/latitude. The
source generator's geographic bounds are missing, so this tool never invents
a CRS or writes a misleading georeferenced layer. Load the GeoJSON in QGIS as
a local-coordinate layer and compare its shape with county road centerlines;
only after control points are verified should a world CRS be assigned.
"""
import argparse
import json
import re
from pathlib import Path

MAP_C = Path("src/map_data.c")
TILE_METRES = 2.4
SUBTILES_PER_TILE = 64
MAP_TILES = 512


def array_body(source, declaration):
    match = re.search(re.escape(declaration) + r"\s*=\s*\{(.*?)\};",
                      source, re.S)
    if not match:
        raise ValueError("Could not find C array: " + declaration)
    return match.group(1)


def parse_pairs(source, declaration):
    body = array_body(source, declaration)
    return [(int(a), int(b)) for a, b in
            re.findall(r"\{\s*(-?\d+)\s*,\s*(-?\d+)\s*\}", body)]


def parse_links(source):
    body = array_body(source, "const int16_t node_link[N_NODES][6]")
    return [[int(v) for v in row.split(",")]
            for row in re.findall(r"\{([^{}]+)\}", body)]


def xy(x_sub, y_sub):
    return [round(x_sub / SUBTILES_PER_TILE * TILE_METRES, 3),
            round(y_sub / SUBTILES_PER_TILE * TILE_METRES, 3)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--source", default=str(MAP_C))
    ap.add_argument("--out", default="build/lewistown_local_roads.json")
    args = ap.parse_args()
    source = Path(args.source).read_text(encoding="utf-8")
    nodes = parse_pairs(source, "const uint16_t node_pos[N_NODES][2]")
    links = parse_links(source)
    header = Path("src/map_data.h").read_text(encoding="utf-8")
    declared = re.search(r"^#define\s+N_NODES\s+(\d+)\s*$", header, re.M)
    if not declared:
        raise SystemExit("Could not read N_NODES from src/map_data.h")
    expected_nodes = int(declared.group(1))
    core_declared = re.search(r"^#define\s+GIS_CORE_NODES\s+(\d+)\s*$", header, re.M)
    if not core_declared:
        raise SystemExit("Could not read GIS_CORE_NODES from src/map_data.h")
    core_nodes = int(core_declared.group(1))
    if len(nodes) != expected_nodes or len(links) != len(nodes):
        raise SystemExit(
            f"Unexpected road graph dimensions: {len(nodes)} nodes, "
            f"{len(links)} link rows; header declares {expected_nodes}"
        )
    if not 1 <= core_nodes <= len(nodes):
        raise SystemExit(f"Invalid GIS_CORE_NODES value: {core_nodes}")
    # Nodes after GIS_CORE_NODES are explicit gameplay-only additions
    # (the outer rural spur and Speedway loop), not source-town streets.
    nodes = nodes[:core_nodes]
    links = [[other for other in row if 0 <= other < core_nodes]
             for row in links[:core_nodes]]
    if any(not (0 <= x < MAP_TILES * SUBTILES_PER_TILE and
                0 <= y < MAP_TILES * SUBTILES_PER_TILE) for x, y in nodes):
        raise SystemExit("Road graph node outside the 512x512 tile map")
    features = []
    seen = set()
    for node_id, neighbours in enumerate(links):
        for other in neighbours:
            if other < 0:
                continue
            if other >= len(nodes):
                raise SystemExit(f"Invalid graph link {node_id}->{other}")
            edge = tuple(sorted((node_id, other)))
            if edge in seen:
                continue
            seen.add(edge)
            features.append({
                "type": "Feature",
                "properties": {"kind": "road_segment", "from_node": edge[0],
                               "to_node": edge[1]},
                "geometry": {"type": "LineString",
                             "coordinates": [xy(*nodes[edge[0]]), xy(*nodes[edge[1]])]}
            })
    for idx, (x, y) in enumerate(parse_pairs(source, "const uint16_t spot_pos[6][2]")):
        features.append({"type": "Feature",
                         "properties": {"kind": "landmark", "name_index": idx},
                         "geometry": {"type": "Point",
                                      "coordinates": [round(x*TILE_METRES,3),
                                                      round(y*TILE_METRES,3)]}})
    collection = {"type": "FeatureCollection",
                  "name": "Lewistown game map - local coordinates only",
                  "crs": None, "features": features}
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(collection, separators=(",", ":")) + "\n",
                   encoding="utf-8")
    print(f"Wrote {out}: {len(nodes)} core town-road nodes, {len(seen)} unique road segments, 6 landmarks")
    print("Coordinates are local metres; no geographic CRS or origin is asserted.")


if __name__ == "__main__":
    main()
