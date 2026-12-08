#!/usr/bin/env python3
"""Build an isolated 129x129 LiDAR height candidate for the County-aligned map.

This downloads and validates every intersecting PASDA bare-earth tile, samples
the 1 m DEMs at candidate-grid vertices, and writes JSON only. It never changes
runtime map or terrain data.
"""
import argparse
import json
import tempfile
from pathlib import Path

import numpy as np
import rasterio
from pyproj import Transformer

from audit_candidate_dem_coverage import candidate_bounds, bbox_wgs84, geometry_bbox, intersects
from audit_pasda_dem_tiles import inspect_tile
from find_pasda_lidar_tiles import fetch_tiles

GRID = 129


def build(candidate_path, output_path):
    candidate = json.loads(Path(candidate_path).read_text(encoding="utf-8"))
    bounds, _ = candidate_bounds(candidate["metadata"])
    bbox = bbox_wgs84(bounds)
    features = fetch_tiles(bbox)
    chosen = {}
    for feature in features:
        name = feature.get("tile_name")
        box = geometry_bbox(feature.get("geometry"))
        if name and feature.get("bare_earth_dem") and box and intersects(box, bbox):
            chosen[name] = feature
    if not chosen:
        raise RuntimeError("No PASDA bare-earth tiles intersect candidate bounds.")

    xs = np.linspace(bounds[0], bounds[2], GRID)
    ys = np.linspace(bounds[3], bounds[1], GRID)
    xx, yy = np.meshgrid(xs, ys)
    to_dem = Transformer.from_crs(32618, 6347, always_xy=True)
    dx, dy = to_dem.transform(xx.ravel().tolist(), yy.ravel().tolist())
    points = list(zip(dx, dy))
    elevations = np.full(GRID * GRID, np.nan, dtype=np.float64)
    tile_reports = []
    with tempfile.TemporaryDirectory(prefix="ss-terrain-candidate-") as tmp:
        root = Path(tmp)
        for name in sorted(chosen):
            report = inspect_tile(name, root)
            tile_reports.append({
                "tile": name,
                "crs": report.get("crs"),
                "cell_size_m": report.get("cell_size_m"),
                "vertical_datum": "NAVD88 (GEOID12B), metres"
            })
            raster_path = root / f"{name}.img"
            if not raster_path.exists():
                matches = list(root.glob(f"{name}.*"))
                raster_path = next((p for p in matches if p.suffix.lower() in (".img", ".tif", ".tiff")), None)
            if raster_path is None:
                raise RuntimeError(f"{name}: validated raster file was not retained.")
            with rasterio.open(raster_path) as src:
                b = src.bounds
                ids = [i for i, (x, y) in enumerate(points)
                       if np.isnan(elevations[i]) and
                       b.left <= x <= b.right and b.bottom <= y <= b.top]
                if ids:
                    vals = np.asarray([v[0] for v in src.sample([points[i] for i in ids], masked=True)])
                    for idx, value in zip(ids, vals):
                        if not np.ma.is_masked(value) and np.isfinite(float(value)):
                            elevations[idx] = float(value)

    missing = np.flatnonzero(~np.isfinite(elevations))
    if len(missing):
        raise RuntimeError(f"Terrain candidate has {len(missing)} uncovered or invalid grid vertices.")
    grid = elevations.reshape(GRID, GRID)
    base = float(grid.min())
    peak = float(grid.max())
    relief = peak - base
    if relief <= 0 or relief > 1000:
        raise RuntimeError(f"Implausible terrain relief: {relief:.2f} m.")
    result = {
        "name": "Lewistown isolated LiDAR terrain candidate",
        "status": "candidate_only_not_runtime",
        "horizontal_crs": "EPSG:32618",
        "vertical_datum": "NAVD88 (GEOID12B)",
        "vertical_units": "metres",
        "grid_width": GRID,
        "grid_height": GRID,
        "grid_vertex_spacing_m": [
            (bounds[2] - bounds[0]) / (GRID - 1),
            (bounds[3] - bounds[1]) / (GRID - 1)
        ],
        "bounds_utm_m": list(bounds),
        "source_tiles": tile_reports,
        "source_tile_count": len(tile_reports),
        "base_elevation_m": base,
        "peak_elevation_m": peak,
        "relief_m": relief,
        "valid_vertex_count": int(elevations.size),
        "missing_vertex_count": int(len(missing)),
        "elevation_m": grid.round(3).tolist(),
        "runtime_map_modified": False,
        "warning": "Candidate terrain only. Verify vertical datum, horizontal overlay, and terrain appearance before runtime integration."
    }
    out = Path(output_path)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, separators=(",", ":")) + "\n", encoding="utf-8")
    print(json.dumps({k: result[k] for k in (
        "status", "source_tile_count", "grid_width", "grid_height",
        "base_elevation_m", "peak_elevation_m", "relief_m",
        "valid_vertex_count", "missing_vertex_count", "runtime_map_modified"
    )}, indent=2))
    return result


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--candidate", default="build/lewistown_new_map_candidate.json")
    ap.add_argument("--out", default="build/lewistown_terrain_candidate.json")
    args = ap.parse_args()
    build(args.candidate, args.out)


if __name__ == "__main__":
    main()
