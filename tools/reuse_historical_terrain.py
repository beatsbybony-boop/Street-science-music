#!/usr/bin/env python3
"""Reuse a pinned historical terrain artifact for diagnostics only after exact bounds checks.

This is an outage fallback, not a fresh PASDA download or terrain acceptance pass.
It refuses to reuse data if the candidate footprint, CRS, grid, or historical
coverage report differs from the pinned baseline.
"""
import argparse
import json
import shutil
from pathlib import Path
from pyproj import Transformer

def bounds_from_candidate(candidate):
    meta = candidate["metadata"]
    origin = meta["origin"]
    ox, oy = Transformer.from_crs(4326, 32618, always_xy=True).transform(
        origin["longitude"], origin["latitude"])
    half_w = float(meta["width"]) * float(meta["metres_per_tile"]) / 2.0
    half_h = float(meta["height"]) * float(meta["metres_per_tile"]) / 2.0
    return [ox-half_w, oy-half_h, ox+half_w, oy+half_h]

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--candidate", required=True)
    ap.add_argument("--historical-terrain", required=True)
    ap.add_argument("--historical-coverage", required=True)
    ap.add_argument("--out-terrain", required=True)
    ap.add_argument("--out-coverage", required=True)
    a = ap.parse_args()
    candidate = json.loads(Path(a.candidate).read_text())
    terrain = json.loads(Path(a.historical_terrain).read_text())
    coverage = json.loads(Path(a.historical_coverage).read_text())
    expected = bounds_from_candidate(candidate)
    actual = [float(v) for v in terrain["bounds_utm_m"]]
    reported = [float(v) for v in coverage["candidate_bounds_utm_m"]]
    if terrain.get("horizontal_crs") != "EPSG:32618" or coverage.get("candidate_crs") != "EPSG:32618":
        raise SystemExit("Historical terrain CRS does not match EPSG:32618.")
    if any(abs(x-y) > 0.01 for x,y in zip(expected, actual)) or any(abs(x-y) > 0.01 for x,y in zip(expected, reported)):
        raise SystemExit("Historical terrain bounds do not exactly match this candidate; refusing reuse.")
    if terrain.get("grid_width") != 513 or terrain.get("grid_height") != 513:
        raise SystemExit("Historical terrain grid is not 513x513.")
    if terrain.get("missing_vertex_count") != 0 or terrain.get("valid_vertex_count") != 513*513:
        raise SystemExit("Historical terrain contains missing vertices.")
    if not coverage.get("coverage_by_valid_dem_pixels_complete"):
        raise SystemExit("Historical DEM coverage audit is not complete.")
    scan = coverage.get("full_resolution_candidate_scan", {})
    if not scan.get("complete_with_zero_nodata") or scan.get("scanned_pixel_count") != 25000000 or scan.get("nodata_or_nonfinite_pixel_count") != 0:
        raise SystemExit("Historical full-resolution DEM scan does not meet expected coverage checks.")
    terrain["reuse_classification"] = "historical_exact_bounds_diagnostic_only"
    terrain["fresh_download_for_current_run"] = False
    terrain["alignment_verified"] = False
    terrain["terrain_baking_authorized"] = False
    terrain["warning"] = "Historical PASDA terrain reused only for diagnostic work after exact candidate-bounds and coverage checks. This is not a fresh download, independent horizontal alignment proof, or runtime authorization."
    coverage["reuse_classification"] = "historical_exact_bounds_diagnostic_only"
    coverage["fresh_download_for_current_run"] = False
    coverage["terrain_baking_authorized"] = False
    Path(a.out_terrain).parent.mkdir(parents=True, exist_ok=True)
    Path(a.out_coverage).parent.mkdir(parents=True, exist_ok=True)
    Path(a.out_terrain).write_text(json.dumps(terrain, indent=2)+"\\n")
    Path(a.out_coverage).write_text(json.dumps(coverage, indent=2)+"\\n")
    print(json.dumps({"status":"HISTORICAL_DIAGNOSTIC_REUSE_ONLY","bounds_utm_m":actual,
                      "valid_vertices":terrain["valid_vertex_count"],"missing_vertices":terrain["missing_vertex_count"],
                      "terrain_baking_authorized":False,"alignment_verified":False},indent=2))

if __name__ == "__main__":
    main()
