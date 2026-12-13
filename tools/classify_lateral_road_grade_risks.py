#!/usr/bin/env python3
"""Classify LiDAR road-grade anomalies using parallel bare-earth profiles.

This is a screening report only. Similar grades at the centerline and nearby
offsets suggest broad terrain relief; a centerline-only spike suggests a
localized road-surface/structure or sampling issue. Neither is proof of cause.
No terrain or runtime map values are changed.
"""
import argparse
import json
from pathlib import Path


def classify(report, grade_threshold=12.0, consistency_tolerance=5.0,
             spread_tolerance=10.0):
    records = []
    for road in report.get("roads", []):
        center = float(road.get("centerline_p95_pct", 0.0))
        offsets = road.get("adjacent_offsets_p95_pct") or {}
        adjacent = [float(v) for v in offsets.values() if v is not None]
        if center < grade_threshold or not adjacent:
            continue
        ordered = sorted(adjacent)
        median = ordered[len(ordered) // 2] if len(ordered) % 2 else (ordered[len(ordered)//2-1] + ordered[len(ordered)//2]) / 2
        spread = ordered[-1] - ordered[0]
        delta = center - median
        if abs(delta) <= consistency_tolerance and spread <= spread_tolerance:
            category = "terrain_grade_consistent_across_offsets"
        elif delta >= consistency_tolerance:
            category = "centerline_localized_grade_review"
        elif -delta >= consistency_tolerance or spread > spread_tolerance:
            category = "lateral_terrain_variation_review"
        else:
            category = "mixed_grade_review"
        records.append({
            "road": road.get("road", "unnamed"),
            "centerline_p95_pct": round(center, 2),
            "adjacent_median_p95_pct": round(median, 2),
            "adjacent_min_p95_pct": round(ordered[0], 2),
            "adjacent_max_p95_pct": round(ordered[-1], 2),
            "adjacent_spread_pct": round(spread, 2),
            "centerline_minus_adjacent_median_pct": round(delta, 2),
            "classification": category,
            "interpretation": (
                "Nearby bare-earth profiles show comparable grade; likely broad terrain relief, not proof of pavement grade."
                if category == "terrain_grade_consistent_across_offsets" else
                "Centerline differs from nearby bare-earth profiles; inspect road cut, embankment, structure, and sampling before changing elevations."
                if category == "centerline_localized_grade_review" else
                "Nearby profiles vary laterally; inspect terrain cross-slope and road placement before changing elevations."
                if category == "lateral_terrain_variation_review" else
                "Mixed profile evidence; manual review required."
            )
        })
    records.sort(key=lambda r: (-r["centerline_p95_pct"], r["road"]))
    counts = {}
    for row in records:
        counts[row["classification"]] = counts.get(row["classification"], 0) + 1
    return {
        "status": "diagnostic_only_no_runtime_changes",
        "source": "candidate road lateral LiDAR grade audit",
        "threshold_centerline_p95_pct": grade_threshold,
        "classification_counts": counts,
        "reviewed_road_count": len(records),
        "roads": records,
        "warning": "Bare-earth profiles are not pavement elevations. Classifications are screening clues only; do not flatten terrain or alter road grades from this report alone.",
        "runtime_map_modified": False,
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--audit", required=True)
    ap.add_argument("--out", required=True)
    args = ap.parse_args()
    result = classify(json.loads(Path(args.audit).read_text()))
    Path(args.out).write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: v for k, v in result.items() if k != "roads"}, indent=2))


if __name__ == "__main__":
    main()
