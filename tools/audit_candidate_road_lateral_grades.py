#!/usr/bin/env python3
"""Compare LiDAR grades on road centerlines with terrain sampled beside them.

Diagnostic only. Parallel offsets help distinguish a steep road surface from
an adjacent cut slope, fill bank, or uncertain centerline/DEM registration.
No runtime road or terrain data is modified.
"""
import argparse
import json
from pathlib import Path

from audit_candidate_road_centerline_grades import terrain_sampler, line_grade_samples, summarize


def line_parts(geometry):
    if geometry.is_empty:
        return []
    if geometry.geom_type == "LineString":
        return [geometry]
    if geometry.geom_type in ("MultiLineString", "GeometryCollection"):
        return [part for child in geometry.geoms for part in line_parts(child)]
    return []


def audit(roads, terrain, source_crs="EPSG:3857", offsets=(0, 5, -5, 10, -10, 15, -15), interval_m=10.0):
    from pyproj import Transformer
    from shapely.geometry import shape, box
    from shapely.ops import transform

    sample_elevation, bounds = terrain_sampler(terrain)
    extent = box(*bounds)
    project = Transformer.from_crs(source_crs, "EPSG:32618", always_xy=True).transform
    results = {}
    for feature in roads.get("features", []):
        geometry = feature.get("geometry")
        if not geometry:
            continue
        props = feature.get("properties", {})
        name = str(props.get("feat_name") or props.get("name") or "unnamed")
        road_type = str(props.get("road_type") or props.get("highway") or "unknown")
        projected = transform(project, shape(geometry)).intersection(extent)
        for line in line_parts(projected):
            if line.length < 10.0:
                continue
            key = f"{name} [{road_type}]"
            record = results.setdefault(key, {str(off): [] for off in offsets})
            for offset in offsets:
                shifted = [line] if offset == 0 else line_parts(
                    line.parallel_offset(abs(offset), "left" if offset > 0 else "right", join_style=2)
                )
                for part in shifted:
                    if part.length >= 5.0:
                        record[str(offset)].extend(line_grade_samples(part, sample_elevation, interval_m))

    roads_out = []
    for name, profiles in results.items():
        summaries = {}
        for offset, samples in profiles.items():
            values = [sample["grade_pct"] for sample in samples]
            summaries[offset] = {
                **summarize(values),
                "max_sample": max(samples, key=lambda item: item["grade_pct"]) if samples else None,
            }
        center_p95 = summaries["0"]["grade_percentiles"].get("95", 0.0)
        adjacent = {str(off): summaries[str(off)]["grade_percentiles"].get("95", 0.0)
                    for off in offsets if off != 0}
        roads_out.append({
            "road": name,
            "centerline_p95_pct": center_p95,
            "adjacent_offsets_p95_pct": adjacent,
            "largest_adjacent_p95_minus_centerline_pct": round(max(adjacent.values(), default=center_p95) - center_p95, 2),
            "profiles": summaries,
        })
    roads_out.sort(key=lambda item: item["centerline_p95_pct"], reverse=True)
    return {
        "status": "diagnostic_only_not_runtime",
        "scope": "LiDAR elevation sampled along source road centerlines and parallel offsets",
        "terrain_crs": terrain.get("horizontal_crs"),
        "vertical_datum": terrain.get("vertical_datum"),
        "sample_interval_m": interval_m,
        "offsets_m": list(offsets),
        "roads": roads_out,
        "runtime_map_modified": False,
        "warning": "A high adjacent-offset grade does not prove a road cut; it indicates steep nearby terrain. A high centerline grade still requires checking pavement position, bridges, embankments, DEM seams, and horizontal alignment against imagery or surveyed road elevations.",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--roads", required=True)
    parser.add_argument("--terrain", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--source-crs", default="EPSG:3857")
    parser.add_argument("--interval-m", type=float, default=10.0)
    args = parser.parse_args()
    roads = json.loads(Path(args.roads).read_text(encoding="utf-8"))
    terrain = json.loads(Path(args.terrain).read_text(encoding="utf-8"))
    report = audit(roads, terrain, args.source_crs, interval_m=args.interval_m)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"status": report["status"], "road_count": len(report["roads"]),
                      "runtime_map_modified": report["runtime_map_modified"]}, indent=2))


if __name__ == "__main__":
    main()
