#!/usr/bin/env python3
"""Validate the fresh 5 km map's AI road graph, road raster, and landmark access.

The visual road raster intentionally retains all County source roads, including
small disconnected source fragments. The vehicle/AI graph is separately built
from the largest connected source component (plus the synthetic Speedway loop).
Therefore raster islands are reported for review, not treated as proof that the
driving graph is disconnected.
"""
import json
import math
import sys
from collections import deque
from pathlib import Path


def load(path):
    return json.loads(Path(path).read_text(encoding="utf-8"))


def road_components_8(road):
    height = len(road)
    width = len(road[0]) if height else 0
    if not width or any(len(row) != width for row in road):
        raise ValueError("road raster must be non-empty and rectangular")
    occupied = {(x, y) for y, row in enumerate(road) for x, value in enumerate(row) if value}
    if not occupied:
        raise ValueError("road raster contains no road cells")
    components = []
    while occupied:
        seed = occupied.pop()
        queue = deque([seed])
        cells = []
        while queue:
            x, y = queue.popleft()
            cells.append((x, y))
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    point = (x + dx, y + dy)
                    if (dx or dy) and point in occupied:
                        occupied.remove(point)
                        queue.append(point)
        xs = [p[0] for p in cells]
        ys = [p[1] for p in cells]
        components.append({
            "cells": len(cells),
            "bounds_xyxy": [min(xs), min(ys), max(xs), max(ys)],
        })
    return sorted(components, key=lambda item: item["cells"], reverse=True)


def nearest_road_distance(road, point):
    px, py = point
    best = float("inf")
    for y, row in enumerate(road):
        for x, value in enumerate(row):
            if value:
                best = min(best, math.hypot(x + 0.5 - px, y + 0.5 - py))
    return best


def validate_drive_sector_coverage(manifest, minimum_sectors=12):
    """Require broad spatial coverage by real-edge driving smoke checks."""
    samples = manifest.get("full_map_drive_smoke_sectors")
    if not isinstance(samples, list):
        raise AssertionError("manifest has no full-map driving sector samples")
    sectors = []
    for sample in samples:
        sector = sample.get("sector") if isinstance(sample, dict) else None
        if (not isinstance(sector, list) or len(sector) != 2
                or any(not isinstance(v, int) or v < 0 or v > 3 for v in sector)):
            raise AssertionError(f"invalid full-map driving sector sample: {sample!r}")
        if not isinstance(sample.get("node"), int) or not isinstance(sample.get("neighbor"), int):
            raise AssertionError(f"sector {sector} has no real graph edge")
        if sample["node"] == sample["neighbor"]:
            raise AssertionError(f"sector {sector} has a self-linked driving edge")
        sectors.append(tuple(sector))
    if len(sectors) != len(set(sectors)):
        raise AssertionError("full-map driving sector samples contain duplicates")
    if len(sectors) < minimum_sectors:
        raise AssertionError(
            f"full-map driving coverage is too sparse: {len(sectors)} of 16 sectors"
        )
    declared = manifest.get("full_map_drive_smoke_sector_count")
    if declared is not None and declared != len(sectors):
        raise AssertionError("declared full-map driving sector count does not match samples")
    return len(sectors)


def validate(candidate_path, manifest_path, max_landmark_distance=12.0):
    candidate = load(candidate_path)
    manifest = load(manifest_path)
    road = candidate["road_grid"]
    components = road_components_8(road)
    landmarks = manifest.get("landmarks", {})
    if not landmarks:
        raise AssertionError("runtime manifest has no landmark coordinates")
    drive_sector_count = validate_drive_sector_coverage(manifest)
    graph_nodes = manifest.get("road_graph_nodes")
    graph_connected = manifest.get("road_graph_connected_nodes")
    if not isinstance(graph_nodes, int) or graph_nodes <= 0:
        raise AssertionError("runtime manifest has no valid AI road-graph node count")
    if graph_connected != graph_nodes or manifest.get("road_graph_connected") is not True:
        raise AssertionError(
            f"AI road graph is disconnected: {graph_connected} of {graph_nodes} nodes reachable"
        )
    graph_distances = manifest.get("landmark_nearest_graph_node_distance_tiles")
    if not isinstance(graph_distances, dict) or set(graph_distances) != set(landmarks):
        raise AssertionError("manifest is missing nearest AI-graph-node distances for landmarks")
    for name, distance in graph_distances.items():
        if not isinstance(distance, (int, float)) or not math.isfinite(distance) or distance < 0:
            raise AssertionError(f"{name} has an invalid nearest AI-graph-node distance")
    route_distances = manifest.get("landmark_route_distance_from_monument_tiles")
    if not isinstance(route_distances, dict) or set(route_distances) != set(landmarks):
        raise AssertionError("manifest is missing Monument Square-to-landmark driving route distances")
    for name, distance in route_distances.items():
        if not isinstance(distance, (int, float)) or not math.isfinite(distance) or distance < 0:
            raise AssertionError(f"{name} has no valid drivable route from Monument Square")
    pairwise = manifest.get("landmark_pairwise_route_distance_tiles")
    landmark_names = set(landmarks)
    if not isinstance(pairwise, dict) or set(pairwise) != landmark_names:
        raise AssertionError("manifest is missing the complete landmark-to-landmark route matrix")
    for source, routes in pairwise.items():
        if not isinstance(routes, dict) or set(routes) != landmark_names:
            raise AssertionError(f"{source} is missing one or more landmark destinations")
        for target, distance in routes.items():
            if not isinstance(distance, (int, float)) or not math.isfinite(distance) or distance < 0:
                raise AssertionError(f"{source} to {target} has an invalid route distance")
            reverse = pairwise.get(target, {}).get(source)
            if reverse is None or abs(distance - reverse) > 0.02:
                raise AssertionError(f"{source} to {target} route is missing or asymmetric")
            straight = math.dist(landmarks[source], landmarks[target])
            if distance + 0.05 < straight:
                raise AssertionError(f"{source} to {target} route is shorter than straight-line distance")
            if distance > straight * 4.0 + 50.0:
                raise AssertionError(
                    f"{source} to {target} route is an excessive detour: "
                    f"{distance:.2f} tiles vs {straight:.2f} straight-line"
                )
    distances = {}
    for name, point in landmarks.items():
        distance = nearest_road_distance(road, point)
        distances[name] = round(distance, 2)
        if distance > max_landmark_distance:
            raise AssertionError(
                f"{name} is {distance:.2f} tiles from the road network "
                f"(limit {max_landmark_distance:.2f})"
            )
    return {
        "road_cells": sum(sum(bool(value) for value in row) for row in road),
        "road_raster_component_count": len(components),
        "road_raster_components_largest_first": components,
        "ai_road_graph_nodes": graph_nodes,
        "ai_road_graph_connected_nodes": graph_connected,
        "ai_road_graph_connected": True,
        "full_map_drive_smoke_sector_count": drive_sector_count,
        "landmark_nearest_graph_node_distance_tiles": graph_distances,
        "landmark_route_distance_from_monument_tiles": route_distances,
        "landmark_nearest_road_distance_tiles": distances,
        "note": "Raster fragments are reported separately; AI driveability is gated by the connected vehicle road graph.",
    }


def test_drive_sector_coverage():
    manifest = {"full_map_drive_smoke_sectors": [
        {"sector": [i % 4, i // 4], "node": i, "neighbor": i + 1}
        for i in range(12)
    ]}
    assert validate_drive_sector_coverage(manifest) == 12
    manifest["full_map_drive_smoke_sectors"].append(
        {"sector": [0, 0], "node": 20, "neighbor": 21}
    )
    try:
        validate_drive_sector_coverage(manifest)
    except AssertionError as exc:
        assert "duplicates" in str(exc)
    else:
        raise AssertionError("duplicate sectors were accepted")
    try:
        validate_drive_sector_coverage({"full_map_drive_smoke_sectors": [
            {"sector": [0, 0], "node": 0, "neighbor": 1}
        ]})
    except AssertionError as exc:
        assert "too sparse" in str(exc)
    else:
        raise AssertionError("sparse sector coverage was accepted")


def main():
    if len(sys.argv) != 3:
        raise SystemExit(
            "usage: test_candidate_road_connectivity.py CANDIDATE_JSON MANIFEST_JSON"
        )
    test_drive_sector_coverage()
    result = validate(sys.argv[1], sys.argv[2])
    print(json.dumps(result, indent=2))
    print("fresh-map AI road connectivity and landmark access passed")


if __name__ == "__main__":
    main()
