#!/usr/bin/env python3
"""Rank local road junctions against County intersections using street names.

The map_street raster supplies names from the legacy generated map. County
intersection candidates come from the official Mifflin County centerlines.
Scores are diagnostic only: no coordinate transform or georeference is solved.
"""
import argparse
import json
import re
import unicodedata
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from export_map_road_graph import array_body, parse_links, parse_pairs
MAP_C = ROOT / "src" / "map_data.c"
MAP_H = ROOT / "src" / "map_data.h"
REPLACEMENTS = {
    "NORTH": "N", "SOUTH": "S", "EAST": "E", "WEST": "W",
    "STREET": "ST", "AVENUE": "AVE", "ROAD": "RD", "DRIVE": "DR",
    "LANE": "LN", "BOULEVARD": "BLVD", "COURT": "CT", "CIRCLE": "CIR",
    "HIGHWAY": "HWY", "ALLEY": "ALY", "PARKWAY": "PKWY",
    "TERRACE": "TER", "PLACE": "PL", "EXTENSION": "EXT",
    "EXTENDED": "EXT", "ROUTE": "RTE",
}


def normalize_name(value):
    text = unicodedata.normalize("NFKD", str(value)).encode("ascii", "ignore").decode()
    tokens = re.findall(r"[A-Z0-9]+", text.upper())
    return tuple(REPLACEMENTS.get(token, token) for token in tokens)


def name_similarity(first, second):
    a, b = set(normalize_name(first)), set(normalize_name(second))
    if not a or not b:
        return 0.0
    if a == b:
        return 1.0
    overlap = len(a & b)
    if not overlap:
        return 0.0
    jaccard = overlap / len(a | b)
    containment = overlap / min(len(a), len(b))
    return 0.65 * jaccard + 0.35 * containment

DIRECTION_TOKENS = {"N", "S", "E", "W"}
ROAD_TYPE_TOKENS = {
    "ST", "AVE", "RD", "DR", "LN", "BLVD", "CT", "CIR", "HWY",
    "ALY", "PKWY", "TER", "PL", "EXT", "RTE",
}


def normalize_road_family(value):
    """Return a base street-name key when source datasets omit direction/type."""
    tokens = list(normalize_name(value))
    if tokens and tokens[0] in DIRECTION_TOKENS:
        tokens.pop(0)
    if tokens and tokens[-1] in ROAD_TYPE_TOKENS:
        tokens.pop()
    return tuple(tokens)


def road_family_similarity(first, second):
    a, b = set(normalize_road_family(first)), set(normalize_road_family(second))
    if not a or not b:
        return 0.0
    if a == b:
        return 1.0
    overlap = len(a & b)
    if not overlap:
        return 0.0
    jaccard = overlap / len(a | b)
    containment = overlap / min(len(a), len(b))
    return 0.65 * jaccard + 0.35 * containment


def family_intersection_score(local_names, county_names):
    """Compare distinct base road families, avoiding double-counting N/S Main."""
    def unique_families(names):
        result = {}
        for name in sorted({str(n) for n in names if str(n).strip()}):
            key = normalize_road_family(name)
            if key:
                result.setdefault(key, name)
        return list(result.values())

    local = unique_families(local_names)
    county = unique_families(county_names)
    if not local or not county:
        return 0.0
    forward = [max(road_family_similarity(a, b) for b in county) for a in local]
    reverse = [max(road_family_similarity(b, a) for a in local) for b in county]
    return (sum(forward) / len(forward) + sum(reverse) / len(reverse)) / 2.0


def matched_family_pairs(local_names, county_names, threshold=0.65):
    candidates = []
    for local_name in local_names:
        for county_name in county_names:
            score = road_family_similarity(local_name, county_name)
            if score >= threshold:
                candidates.append((score, local_name, county_name))
    candidates.sort(reverse=True)
    used_local, used_county, pairs = set(), set(), []
    for score, local_name, county_name in candidates:
        local_key = normalize_road_family(local_name)
        county_key = normalize_road_family(county_name)
        if local_key in used_local or county_key in used_county:
            continue
        used_local.add(local_key)
        used_county.add(county_key)
        pairs.append({
            "local": local_name, "county": county_name,
            "score": round(score, 4)
        })
    return pairs


def intersection_name_score(local_names, county_names):
    local = sorted({str(n) for n in local_names if str(n).strip()})
    county = sorted({str(n) for n in county_names if str(n).strip()})
    if not local or not county:
        return 0.0
    forward = [max(name_similarity(a, b) for b in county) for a in local]
    reverse = [max(name_similarity(b, a) for a in local) for b in county]
    return (sum(forward) / len(forward) + sum(reverse) / len(reverse)) / 2.0


def local_junctions(source):
    nodes = parse_pairs(source, "const uint16_t node_pos[N_NODES][2]")
    links = parse_links(source)
    if len(nodes) != len(links):
        raise ValueError("local node and adjacency counts differ")
    match = re.search(
        r"const char \*const street_name\[\d+\]\s*=\s*\{([\s\S]*?)\};",
        source)
    if not match:
        raise ValueError("could not read local street-name table")
    names = [m.group(1) for m in re.finditer(r'"((?:[^"\\]|\\.)*)"', match.group(1))]
    body = array_body(source, "const uint8_t map_street[MAP_H/2][MAP_W/2]")
    values = [int(v) for v in re.findall(r"\d+", body)]
    if len(values) != 256 * 256:
        raise ValueError(f"map_street has {len(values)} values, expected 65536")
    street_grid = [values[y * 256:(y + 1) * 256] for y in range(256)]
    header = MAP_H.read_text(encoding="utf-8")
    core_match = re.search(r"^#define\s+GIS_CORE_NODES\s+(\d+)\s*$", header, re.M)
    if not core_match:
        raise ValueError("could not read GIS_CORE_NODES")
    core_count = int(core_match.group(1))
    result = []
    for index, ((sx, sy), adjacent) in enumerate(zip(nodes[:core_count], links[:core_count])):
        degree = sum(0 <= target < core_count for target in adjacent)
        if degree < 3:
            continue
        tx, ty = sx // 64, sy // 64
        cx, cy = tx // 2, ty // 2
        ids = set()
        for yy in range(max(0, cy - 1), min(255, cy + 1) + 1):
            for xx in range(max(0, cx - 1), min(255, cx + 1) + 1):
                sid = street_grid[yy][xx]
                if 0 < sid < len(names) and names[sid].strip():
                    ids.add(sid)
        # Sample along each incident road edge as well as around the junction.
        # map_street is a coarse 2x2-tile raster, so edge sampling often finds
        # the cross-street name that is absent from the junction cell itself.
        for target in adjacent:
            if not 0 <= target < core_count:
                continue
            ex, ey = nodes[target]
            edge_ids = []
            for fraction in (0.2, 0.4, 0.6, 0.8):
                px = sx + (ex - sx) * fraction
                py = sy + (ey - sy) * fraction
                gx = max(0, min(255, int(px // 128)))
                gy = max(0, min(255, int(py // 128)))
                sid = street_grid[gy][gx]
                if 0 < sid < len(names) and names[sid].strip():
                    edge_ids.append(sid)
            if edge_ids:
                counts = {sid: edge_ids.count(sid) for sid in set(edge_ids)}
                dominant = max(counts.values())
                ids.update(sid for sid, count in counts.items() if count == dominant)
        local_names = sorted(names[sid] for sid in ids)
        if local_names:
            result.append({
                "node": index, "degree": degree, "tile": [tx, ty],
                "local_names": local_names
            })
    return result


def matched_name_pairs(local_names, county_names, threshold=0.70):
    candidates = []
    for local_name in local_names:
        for county_name in county_names:
            score = name_similarity(local_name, county_name)
            if score >= threshold:
                candidates.append((score, local_name, county_name))
    candidates.sort(reverse=True)
    used_local, used_county, pairs = set(), set(), []
    for score, local_name, county_name in candidates:
        if local_name in used_local or county_name in used_county:
            continue
        used_local.add(local_name)
        used_county.add(county_name)
        pairs.append({
            "local": local_name, "county": county_name,
            "score": round(score, 4)
        })
    return pairs


def rank_matches(local, county, limit=5):
    ranked = []
    for junction in local:
        candidates = []
        family_candidates = []
        for point in county:
            road_names = sorted(set(point.get("road_names") or []))
            score = intersection_name_score(junction["local_names"], road_names)
            pairs = matched_name_pairs(junction["local_names"], road_names)
            if score > 0:
                candidates.append({
                    "score": round(score, 4),
                    "matched_name_count": len(pairs),
                    "matched_names": pairs,
                    "county_xy_m": [point.get("x"), point.get("y")],
                    "county_names": road_names
                })
            family_score = family_intersection_score(junction["local_names"], road_names)
            family_pairs = matched_family_pairs(junction["local_names"], road_names)
            if family_score > 0:
                family_candidates.append({
                    "score": round(family_score, 4),
                    "matched_name_count": len(family_pairs),
                    "matched_names": family_pairs,
                    "county_xy_m": [point.get("x"), point.get("y")],
                    "county_names": road_names
                })
        candidates.sort(key=lambda item: (item["score"], item["matched_name_count"]), reverse=True)
        family_candidates.sort(
            key=lambda item: (item["score"], item["matched_name_count"]), reverse=True)
        top = candidates[:limit]
        family_top = family_candidates[:limit]
        top_score = top[0]["score"] if top else 0.0
        second_score = top[1]["score"] if len(top) > 1 else 0.0
        ranked.append({
            "node": junction["node"], "degree": junction["degree"],
            "game_tile": junction["tile"], "local_names": junction["local_names"],
            "top_score": top_score,
            "top_margin": round(top_score - second_score, 4),
            "candidates": top,
            "family_top_score": family_top[0]["score"] if family_top else 0.0,
            "family_top_margin": round(
                family_top[0]["score"] - (family_top[1]["score"] if len(family_top) > 1 else 0.0), 4
            ) if family_top else 0.0,
            "family_candidates": family_top
        })
    ranked.sort(key=lambda item: (item["top_score"], item["top_margin"]), reverse=True)
    top_keys = {}
    for item in ranked:
        if item["candidates"]:
            xy = item["candidates"][0]["county_xy_m"]
            key = tuple(round(float(v), 1) for v in xy)
            top_keys[key] = top_keys.get(key, 0) + 1
    family_top_keys = {}
    for item in ranked:
        if item["family_candidates"]:
            xy = item["family_candidates"][0]["county_xy_m"]
            key = tuple(round(float(v), 1) for v in xy)
            family_top_keys[key] = family_top_keys.get(key, 0) + 1
    for item in ranked:
        best = item["candidates"][0] if item["candidates"] else None
        key = tuple(round(float(v), 1) for v in best["county_xy_m"]) if best else None
        item["unique_strong_candidate"] = bool(
            best
            and len(item["local_names"]) >= 2
            and len(best["county_names"]) >= 2
            and best["matched_name_count"] >= 2
            and item["top_score"] >= 0.75
            and item["top_margin"] >= 0.10
            and top_keys.get(key) == 1
        )
        family_best = item["family_candidates"][0] if item["family_candidates"] else None
        family_key = tuple(round(float(v), 1) for v in family_best["county_xy_m"]) if family_best else None
        item["unique_family_candidate"] = bool(
            family_best
            and len(family_best["county_names"]) >= 2
            and family_best["matched_name_count"] >= 2
            and item["family_top_score"] >= 0.75
            and item["family_top_margin"] >= 0.10
            and family_top_keys.get(family_key) == 1
        )
    return ranked

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--county", default="build/county_intersection_inventory.json")
    parser.add_argument("--source", default=str(MAP_C))
    parser.add_argument("--out", default="build/named_road_intersection_matches.json")
    args = parser.parse_args()
    source = Path(args.source).read_text(encoding="utf-8")
    county_data = json.loads(Path(args.county).read_text(encoding="utf-8"))
    local = local_junctions(source)
    ranked = rank_matches(local, county_data.get("intersections", []))
    strong = [item for item in ranked if item["unique_strong_candidate"]]
    family_strong = [item for item in ranked if item["unique_family_candidate"]]
    result = {
        "method": "normalized street-name overlap plus direction/type-insensitive road-family candidates",
        "unique_family_candidates_are_diagnostic_only": True,
        "unique_family_candidate_count": len(family_strong),
        "local_junctions_with_names": len(local),
        "county_intersections": county_data.get("intersection_count", 0),
        "ranked_junctions": len(ranked),
        "unique_strong_candidates": len(strong),
        "georeference_status": "not_attempted",
        "warning": (
            "Street-name matches are candidate controls only. Names can repeat, "
            "be missing, or differ between source datasets. Inspect each match "
            "against geometry and independent landmarks before fitting any transform."
        ),
        "matches": ranked
    }
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: result[k] for k in (
        "local_junctions_with_names", "county_intersections",
        "ranked_junctions", "unique_strong_candidates",
        "unique_family_candidate_count", "georeference_status")}))


if __name__ == "__main__":
    main()
