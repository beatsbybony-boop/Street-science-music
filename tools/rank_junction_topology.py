#!/usr/bin/env python3
"""Compare local-game and County road-junction topology without assuming a map transform.

This produces rotation-invariant junction signatures (degree and cyclic bearing
gaps). It is a candidate-ranking diagnostic, not a georeference solver.
"""
import argparse
import json
import math
from collections import defaultdict
from pathlib import Path


def junctions(features, local=False, snap=1.5):
    adjacency = defaultdict(list)
    points = {}
    neighbours = defaultdict(set)
    for feature in features:
        props = feature.get("properties") or {}
        if local and props.get("kind") != "road_segment":
            continue
        geometry = feature.get("geometry") or {}
        kind = geometry.get("type")
        lines = ([geometry.get("coordinates", [])] if kind == "LineString"
                 else geometry.get("coordinates", []) if kind == "MultiLineString" else [])
        for line in lines:
            for a, b in zip(line, line[1:]):
                if len(a) < 2 or len(b) < 2:
                    continue
                if local:
                    na = tuple(round(v, 4) for v in a[:2])
                    nb = tuple(round(v, 4) for v in b[:2])
                else:
                    na = (round(a[0] / snap), round(a[1] / snap))
                    nb = (round(b[0] / snap), round(b[1] / snap))
                if na == nb:
                    continue
                for node, point, other in ((na, a, b), (nb, b, a)):
                    points[node] = point[:2]
                    dx, dy = other[0] - point[0], other[1] - point[1]
                    adjacency[node].append(math.atan2(dy, dx) % (2 * math.pi))
                    neighbours[node].add(other_node := (nb if node == na else na))
    result = []
    degree_by_node = {node: len(bearings) for node, bearings in adjacency.items()}
    for node, bearings in adjacency.items():
        if len(bearings) < 3:
            continue
        bearings.sort()
        gaps = []
        for i, angle in enumerate(bearings):
            nxt = bearings[(i + 1) % len(bearings)]
            if i == len(bearings) - 1:
                nxt += 2 * math.pi
            gaps.append((nxt - angle) / (2 * math.pi))
        neighbour_degrees = sorted(degree_by_node.get(other, 0) for other in neighbours[node])
        result.append({"node": node, "xy": points[node], "degree": len(bearings),
                       "gaps": sorted(gaps), "neighbour_degrees": neighbour_degrees})
    return result


def signature_distance(a, b):
    if a["degree"] != b["degree"]:
        return None
    # Angular gaps ignore absolute orientation; neighbour degrees add local context.
    angular = sum(abs(x-y) for x, y in zip(a["gaps"], b["gaps"]))
    profile_a, profile_b = a["neighbour_degrees"], b["neighbour_degrees"]
    profile = sum(abs(x-y) for x, y in zip(profile_a, profile_b)) / max(1, len(profile_a))
    return angular + 0.15 * profile


def rank(local, county, limit=8):
    output = []
    for source in local:
        candidates = []
        for target in county:
            score = signature_distance(source, target)
            if score is not None:
                candidates.append((score, target))
        candidates.sort(key=lambda item: item[0])
        output.append({
            "local_node": source["node"],
            "local_xy_m": source["xy"],
            "degree": source["degree"],
            "matches": [{
                "signature_error": round(score, 6),
                "county_xy": target["xy"],
                "county_node_key": list(target["node"]) if isinstance(target["node"], tuple) else target["node"],
            } for score, target in candidates[:limit]],
            "unique_topology_match": bool(candidates and
                (len(candidates) == 1 or candidates[1][0] - candidates[0][0] > 0.08)),
        })
    return output


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--local", required=True)
    parser.add_argument("--county", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--limit", type=int, default=8)
    args = parser.parse_args()
    for input_path in (args.local, args.county):
        if not Path(input_path).is_file():
            raise SystemExit(
                f"Missing topology input: {input_path}. "
                "Run the local-road exporter and County-road fetch step first."
            )
    local_data = json.loads(Path(args.local).read_text())
    county_data = json.loads(Path(args.county).read_text())
    local = junctions(local_data.get("features", []), local=True)
    county = junctions(county_data.get("features", []), local=False)
    matches = rank(local, county, max(1, args.limit))
    result = {
        "method": "degree, sorted cyclic bearing-gap signature, and adjacent-node degree profile",
        "local_junction_count": len(local),
        "county_junction_count": len(county),
        "matches": matches,
        "warning": (
            "Topology-only candidates; repeated street patterns create ambiguity. "
            "No coordinates are transformed, no landmark correspondence is asserted, "
            "and this output is not a verified georeference."
        ),
    }
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text(json.dumps(result, indent=2) + "\n")
    print(f"Wrote {args.out}: {len(local)} local junctions, {len(county)} County junctions")


if __name__ == "__main__":
    main()
