#!/usr/bin/env python3
"""Extract a topology-only fingerprint of the generated local road network.

This does not assign a CRS or claim a match to County roads. It records graph
junctions, endpoints, connected components and edge lengths so a later
geographic alignment can compare network structure rather than landmark pins.
"""
import argparse
import json
import math
from pathlib import Path

from export_map_road_graph import MAP_C, TILE_METRES, SUBTILES_PER_TILE, array_body, parse_links, parse_pairs


def analyse(nodes, links):
    if len(nodes) != len(links):
        raise ValueError("node and adjacency counts differ")
    degrees = [0] * len(nodes)
    edges = set()
    adjacency = [[] for _ in nodes]
    for i, neighbours in enumerate(links):
        for j in neighbours:
            if j < 0:
                continue
            if j >= len(nodes) or j == i:
                raise ValueError(f"invalid graph link {i}->{j}")
            edge = tuple(sorted((i, j)))
            edges.add(edge)
            adjacency[i].append(j)
            degrees[i] += 1
    # The source adjacency is expected to be reciprocal. Check it rather than
    # silently treating a one-way entry as a valid road connection.
    for i, neighbours in enumerate(adjacency):
        for j in neighbours:
            if i not in adjacency[j]:
                raise ValueError(f"non-reciprocal graph link {i}->{j}")
    components = []
    seen = set()
    for start in range(len(nodes)):
        if start in seen:
            continue
        stack, members = [start], []
        seen.add(start)
        while stack:
            current = stack.pop()
            members.append(current)
            for nxt in adjacency[current]:
                if nxt not in seen:
                    seen.add(nxt)
                    stack.append(nxt)
        components.append(sorted(members))
    def local_xy(index):
        x, y = nodes[index]
        return [round(x / SUBTILES_PER_TILE * TILE_METRES, 3),
                round(y / SUBTILES_PER_TILE * TILE_METRES, 3)]
    junctions = [{"node": i, "degree": degrees[i], "xy_m": local_xy(i)}
                 for i in range(len(nodes)) if degrees[i] >= 3]
    endpoints = [{"node": i, "degree": degrees[i], "xy_m": local_xy(i)}
                 for i in range(len(nodes)) if degrees[i] == 1]
    lengths = [math.dist(nodes[a], nodes[b]) * TILE_METRES / SUBTILES_PER_TILE
               for a, b in sorted(edges)]
    return {
        "coordinate_system": "local game metres; not georeferenced",
        "node_count": len(nodes), "edge_count": len(edges),
        "junction_count": len(junctions), "endpoint_count": len(endpoints),
        "isolated_node_count": sum(d == 0 for d in degrees),
        "component_sizes": sorted((len(c) for c in components), reverse=True),
        "edge_length_m": {
            "min": round(min(lengths), 3) if lengths else 0,
            "median": round(sorted(lengths)[len(lengths)//2], 3) if lengths else 0,
            "max": round(max(lengths), 3) if lengths else 0
        },
        "junctions": junctions, "endpoints": endpoints
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", default=str(MAP_C))
    parser.add_argument("--out", default="build/local_road_topology.json")
    args = parser.parse_args()
    source = Path(args.source).read_text(encoding="utf-8")
    nodes = parse_pairs(source, "const uint16_t node_pos[N_NODES][2]")
    links = parse_links(source)
    header = Path("src/map_data.h").read_text(encoding="utf-8")
    declared = __import__("re").search(
        r"^#define\s+GIS_CORE_NODES\s+(\d+)\s*$", header, __import__("re").M)
    if not declared:
        raise SystemExit("Could not read GIS_CORE_NODES from src/map_data.h")
    core_nodes = int(declared.group(1))
    if not 1 <= core_nodes <= len(nodes) or len(links) != len(nodes):
        raise SystemExit("Invalid full/core road graph dimensions")
    nodes = nodes[:core_nodes]
    links = [[j for j in row if 0 <= j < core_nodes] for row in links[:core_nodes]]
    result = analyse(nodes, links)
    result["source_node_count"] = len(parse_pairs(source, "const uint16_t node_pos[N_NODES][2]"))
    result["excluded_gameplay_node_count"] = result["source_node_count"] - core_nodes
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: result[k] for k in (
        "node_count", "edge_count", "junction_count", "endpoint_count",
        "isolated_node_count", "component_sizes", "edge_length_m")}))


if __name__ == "__main__":
    main()
