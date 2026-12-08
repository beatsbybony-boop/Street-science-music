#!/usr/bin/env python3
"""Tests for name-aware County/local road intersection ranking."""
import importlib.util
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1] / "tools" / "match_named_road_intersections.py"
spec = importlib.util.spec_from_file_location("named_matches", MODULE)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def main():
    assert module.normalize_name("NORTH MAIN STREET") == module.normalize_name("N Main St")
    assert module.normalize_name("West Water Avenue") == module.normalize_name("W WATER AVE")
    assert module.name_similarity("NORTH MAIN STREET", "N Main St") == 1.0
    assert module.name_similarity("NORTH MAIN STREET", "SOUTH MAIN STREET") < 1.0
    assert module.road_family_similarity("NORTH MAIN STREET", "MAIN") == 1.0
    assert module.road_family_similarity("WEST MARKET STREET", "MARKET") == 1.0
    assert module.family_intersection_score(
        ["NORTH MAIN STREET", "SOUTH MAIN STREET", "WEST MARKET STREET"],
        ["MAIN", "MARKET"]) == 1.0
    family_pairs = module.matched_family_pairs(
        ["NORTH MAIN STREET", "SOUTH MAIN STREET", "WEST MARKET STREET"],
        ["MAIN", "MARKET"])
    assert len(family_pairs) == 2, "north/south variants must count as one road family"
    assert module.intersection_name_score(
        ["NORTH MAIN STREET", "MILL STREET"],
        ["N Main St", "Mill St"]) == 1.0
    assert module.intersection_name_score(
        ["NORTH MAIN STREET", "MILL STREET"],
        ["RIVER ROAD", "PINE LANE"]) == 0.0
    assert module.intersection_name_score([], ["N Main St"]) == 0.0
    local = module.local_junctions(
        (Path(__file__).resolve().parents[1] / "src/map_data.c").read_text(encoding="utf-8"))
    assert len(local) > 0, "no named local junctions were extracted"
    assert any("NORTH MAIN STREET" in item["local_names"] for item in local)
    monument = next(item for item in local if item["node"] == 273)
    assert "WEST MARKET STREET" in monument["local_names"]
    assert "SOUTH MAIN STREET" in monument["local_names"]
    ranked = module.rank_matches(
        [{"node": 12, "degree": 4, "tile": [10, 20],
          "local_names": ["NORTH MAIN STREET", "MILL STREET"]}],
        [{"x": 1.0, "y": 2.0, "road_names": ["N Main St", "Mill St"]},
         {"x": 8.0, "y": 9.0, "road_names": ["River Road", "Pine Lane"]}]
    )
    assert ranked[0]["node"] == 12
    assert ranked[0]["top_score"] == 1.0
    assert ranked[0]["unique_strong_candidate"]
    assert ranked[0]["candidates"][0]["matched_name_count"] == 2
    assert ranked[0]["family_candidates"]
    assert ranked[0]["family_top_score"] == 1.0
    duplicated = module.rank_matches(
        [{"node": 12, "degree": 4, "tile": [10, 20], "local_names": ["NORTH MAIN STREET", "MILL STREET"]},
         {"node": 13, "degree": 3, "tile": [11, 20], "local_names": ["NORTH MAIN STREET", "MILL STREET"]}],
        [{"x": 1.0, "y": 2.0, "road_names": ["N Main St", "Mill St"]}]
    )
    assert not duplicated[0]["unique_strong_candidate"]
    assert not duplicated[1]["unique_strong_candidate"]
    print(f"Named road intersection tests passed: {len(local)} local junctions extracted.")


if __name__ == "__main__":
    main()
