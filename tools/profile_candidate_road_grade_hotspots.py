#!/usr/bin/env python3
"""Create fine-grained longitudinal profiles for suspicious road-grade samples.

This is a diagnostic-only refinement of the centerline grade audit. It samples
the existing terrain grid along each flagged short segment; it never modifies
runtime terrain or road geometry.
"""
import argparse
import json
import math
from pathlib import Path

from audit_candidate_road_centerline_grades import terrain_sampler


def profile_segment(segment, sample_elevation, spacing_m=2.0):
    start = segment["start_utm"]
    end = segment["end_utm"]
    dx, dy = float(end[0]) - float(start[0]), float(end[1]) - float(start[1])
    length = math.hypot(dx, dy)
    if length <= 0:
        return {"length_m": 0.0, "samples": [], "summary": {}}
    count = max(1, math.ceil(length / spacing_m))
    samples = []
    for i in range(count + 1):
        fraction = i / count
        x = float(start[0]) + dx * fraction
        y = float(start[1]) + dy * fraction
        samples.append({
            "distance_m": round(length * fraction, 3),
            "x_utm": round(x, 3),
            "y_utm": round(y, 3),
            "elevation_m": round(float(sample_elevation(x, y)), 3),
        })
    grades = []
    for a, b in zip(samples, samples[1:]):
        run = b["distance_m"] - a["distance_m"]
        rise = b["elevation_m"] - a["elevation_m"]
        grades.append(abs(rise) / run * 100.0 if run else 0.0)
    elevations = [p["elevation_m"] for p in samples]
    signed = (elevations[-1] - elevations[0]) / length * 100.0
    return {
        "length_m": round(length, 3),
        "samples": samples,
        "summary": {
            "sample_count": len(samples),
            "elevation_min_m": min(elevations),
            "elevation_max_m": max(elevations),
            "elevation_range_m": round(max(elevations) - min(elevations), 3),
            "net_grade_pct": round(signed, 2),
            "max_local_grade_pct": round(max(grades, default=0.0), 2),
            "local_intervals_over_20_pct": sum(g > 20.0 for g in grades),
        },
    }


def build_report(audit, terrain, limit=30, spacing_m=2.0):
    sample_elevation, _ = terrain_sampler(terrain)
    records = []
    for interval, data in audit.get("intervals", {}).items():
        ranked = data.get("worst_segments", [])[:limit]
        for rank, segment in enumerate(ranked, 1):
            result = profile_segment(segment, sample_elevation, spacing_m)
            records.append({
                "interval_target_m": int(interval),
                "rank": rank,
                "road_name": segment.get("road_name", "unnamed"),
                "reported_grade_pct": round(float(segment["grade_pct"]), 2),
                **result,
            })
    return {
        "status": "diagnostic_only_not_runtime",
        "profile_spacing_target_m": spacing_m,
        "segment_count": len(records),
        "profiles": records,
        "runtime_map_modified": False,
        "warning": (
            "Profiles refine sampling along the audit's straight sample segments; "
            "they do not validate horizontal registration, bridges, road crowns, "
            "or the underlying DEM. Compare flagged profiles with contours and "
            "source imagery before changing runtime terrain."
        ),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--audit", required=True, help="centerline grade audit JSON")
    parser.add_argument("--terrain", required=True, help="terrain candidate JSON")
    parser.add_argument("--out", required=True)
    parser.add_argument("--limit", type=int, default=30)
    parser.add_argument("--spacing-m", type=float, default=2.0)
    args = parser.parse_args()
    if args.limit < 1 or args.spacing_m <= 0:
        parser.error("--limit and --spacing-m must be positive")
    audit = json.loads(Path(args.audit).read_text(encoding="utf-8"))
    terrain = json.loads(Path(args.terrain).read_text(encoding="utf-8"))
    report = build_report(audit, terrain, args.limit, args.spacing_m)
    destination = Path(args.out)
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "status": report["status"],
        "segment_count": report["segment_count"],
        "runtime_map_modified": False,
    }, indent=2))


if __name__ == "__main__":
    main()
