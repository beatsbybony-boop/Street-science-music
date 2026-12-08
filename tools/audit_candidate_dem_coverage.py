#!/usr/bin/env python3
"""Audit PASDA bare-earth DEM tile coverage over the isolated 5 km map candidate.

Downloads every indexed tile intersecting the candidate footprint, validates its
source metadata, then checks a 51x51 grid against the actual DEM raster bounds.
This is a coverage preflight only: no raster values are baked into game data.
"""
import argparse
import json
import math
import sys
import tempfile
from pathlib import Path

from pyproj import Transformer

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
from find_pasda_lidar_tiles import fetch_tiles
from audit_pasda_dem_tiles import inspect_tile


def candidate_bounds(metadata):
    origin = metadata["origin"]
    ox, oy = Transformer.from_crs(4326, 32618, always_xy=True).transform(
        origin["longitude"], origin["latitude"])
    half = 2500.0
    return (ox-half, oy-half, ox+half, oy+half), (ox, oy)


def bbox_wgs84(bounds):
    west, south, east, north = bounds
    transform = Transformer.from_crs(32618, 4326, always_xy=True)
    corners = [transform.transform(x, y) for x, y in (
        (west, south), (west, north), (east, south), (east, north))]
    return (min(p[0] for p in corners), min(p[1] for p in corners),
            max(p[0] for p in corners), max(p[1] for p in corners))


def geometry_bbox(geometry):
    points = []
    def walk(value):
        if isinstance(value, (list, tuple)):
            if len(value) >= 2 and all(isinstance(v, (int, float)) for v in value[:2]):
                points.append((float(value[0]), float(value[1])))
            else:
                for child in value:
                    walk(child)
    walk((geometry or {}).get("rings", []))
    if not points:
        return None
    return (min(p[0] for p in points), min(p[1] for p in points),
            max(p[0] for p in points), max(p[1] for p in points))


def intersects(a, b):
    return not (a[2] <= b[0] or a[0] >= b[2] or a[3] <= b[1] or a[1] >= b[3])


def point_covered(x, y, tile_reports):
    for report in tile_reports:
        b = report["bounds_utm_m"]
        if b["left"] <= x <= b["right"] and b["bottom"] <= y <= b["top"]:
            return True
    return False


def audit(candidate_path, output_path, grid_size=51):
    candidate = json.loads(Path(candidate_path).read_text(encoding="utf-8"))
    metadata = candidate["metadata"]
    bounds, origin = candidate_bounds(metadata)
    bbox = bbox_wgs84(bounds)
    features = fetch_tiles(bbox)
    chosen = {}
    for feature in features:
        name = feature.get("tile_name")
        geom_box = geometry_bbox(feature.get("geometry"))
        if name and feature.get("bare_earth_dem") and geom_box and intersects(geom_box, bbox):
            chosen[name] = feature
    if not chosen:
        raise RuntimeError("PASDA returned no DEM tile polygons intersecting the candidate.")

    # Generate deterministic candidate-grid samples and transform them into
    # the DEM's NAD83(2011) / UTM18N coordinate system.
    to_dem = Transformer.from_crs(32618, 6347, always_xy=True)
    dem_corners = [to_dem.transform(x, y) for x, y in (
        (bounds[0], bounds[1]), (bounds[0], bounds[3]),
        (bounds[2], bounds[1]), (bounds[2], bounds[3]))]
    scan_bounds = (min(p[0] for p in dem_corners), min(p[1] for p in dem_corners),
                   max(p[0] for p in dem_corners), max(p[1] for p in dem_corners))
    sample_points = []
    sample_locations = []
    for row in range(grid_size):
        north = bounds[3] - (bounds[3]-bounds[1]) * row / (grid_size-1)
        for col in range(grid_size):
            east = bounds[0] + (bounds[2]-bounds[0]) * col / (grid_size-1)
            x, y = to_dem.transform(east, north)
            sample_points.append((x, y))
            sample_locations.append({"row": row, "column": col,
                                     "easting_32618": east, "northing_32618": north})

    reports = []
    failures = []
    valid_ids = set()
    with tempfile.TemporaryDirectory(prefix="ss-candidate-dem-") as tmp:
        root = Path(tmp)
        for name in sorted(chosen):
            try:
                report = inspect_tile(name, root, sample_points=sample_points, scan_bounds=scan_bounds)
                reports.append(report)
                valid_ids.update(report.get("valid_sample_ids") or [])
            except Exception as exc:
                failures.append({"tile": name, "error": str(exc)})

    missing_ids = [i for i in range(len(sample_points)) if i not in valid_ids]
    tested = [sample_locations[i] for i in missing_ids]
    complete = not failures and not tested and bool(reports)
    scan_reports = [r.get("full_resolution_scan") for r in reports]
    full_scan_pixels = sum((r or {}).get("scanned_pixel_count", 0) for r in scan_reports)
    full_scan_valid = sum((r or {}).get("valid_pixel_count", 0) for r in scan_reports)
    full_scan_nodata = sum((r or {}).get("nodata_or_nonfinite_pixel_count", 0) for r in scan_reports)
    full_scan_complete = (not failures and bool(scan_reports) and
                          all(r is not None and r.get("scanned_pixel_count", 0) > 0
                              for r in scan_reports) and full_scan_nodata == 0)
    result = {
        "candidate": str(candidate_path),
        "candidate_crs": "EPSG:32618",
        "candidate_bounds_utm_m": list(bounds),
        "candidate_bbox_wgs84": list(bbox),
        "tile_names_selected": sorted(chosen),
        "tile_count_selected": len(chosen),
        "tile_reports": reports,
        "tile_failures": failures,
        "coverage_grid": {"rows": grid_size, "columns": grid_size,
                          "samples_tested": grid_size*grid_size,
                          "uncovered_sample_count": len(tested),
                          "first_uncovered_samples": tested[:100]},
        "coverage_by_valid_dem_pixels_complete": complete,
        "valid_dem_sample_count": len(valid_ids),
        "nodata_or_masked_sample_count": len(tested),
        "nodata_pixel_sampling_performed": True,
        "full_resolution_candidate_scan": {
            "performed": True,
            "scanned_pixel_count": full_scan_pixels,
            "valid_pixel_count": full_scan_valid,
            "nodata_or_nonfinite_pixel_count": full_scan_nodata,
            "complete_with_zero_nodata": full_scan_complete
        },
        "terrain_baking_authorized": False,
        "limitations": [
            "Full-resolution scan covers the candidate bounding rectangle in the DEM CRS; tile overlaps may be counted more than once",
            "The candidate map transform remains a separate alignment decision",
            "No runtime map or terrain data is modified"
        ]
    }
    Path(output_path).parent.mkdir(parents=True, exist_ok=True)
    Path(output_path).write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: result[k] for k in (
        "tile_names_selected", "tile_count_selected", "tile_failures",
        "coverage_grid", "coverage_by_valid_dem_pixels_complete",
        "terrain_baking_authorized")}, indent=2))
    if failures:
        raise RuntimeError(f"{len(failures)} DEM tiles failed metadata/source validation.")
    if not complete:
        raise RuntimeError(f"DEM pixel coverage leaves {len(tested)} sampled map points uncovered or masked.")
    if not full_scan_complete:
        raise RuntimeError("Full-resolution DEM scan is incomplete or contains NoData/nonfinite pixels.")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate", default="build/lewistown_new_map_candidate.json")
    parser.add_argument("--out", default="build/pasda_candidate_dem_coverage.json")
    parser.add_argument("--grid-size", type=int, default=51)
    args = parser.parse_args()
    if args.grid_size < 3:
        parser.error("--grid-size must be at least 3")
    audit(args.candidate, args.out, args.grid_size)


if __name__ == "__main__":
    main()
