#!/usr/bin/env python3
"""Download USGS 3DEP DEM tiles for the Street Science map and bake a PSP grid.

Requires: requests, rasterio, numpy.
The map is 512 x 512 tiles at TS=2.4 m (1,228.8 m square). The current
center coordinates are a downtown-Lewistown starting estimate; verify them
against the original OSM map-generator bounds before baking a release asset.
"""
import argparse
import math
from pathlib import Path

import numpy as np
import requests
import rasterio
from rasterio.merge import merge
from rasterio.warp import calculate_default_transform, reproject, Resampling
from rasterio.transform import from_origin
from rasterio.windows import from_bounds

API = "https://tnmaccess.nationalmap.gov/api/v1/products"
MAP_METERS = 512 * 2.4
GRID = 129
DATASET = "National Elevation Dataset (NED) 1/3 arc-second Current"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--center-lat", type=float, required=True,
                    help="Verified geographic latitude of the map-square centre.")
    ap.add_argument("--center-lon", type=float, required=True,
                    help="Verified geographic longitude of the map-square centre.")
    ap.add_argument("--georef-verified", action="store_true", required=True,
                    help="Acknowledge that the original map bounds, origin, axis direction, "
                         "and tile-to-ground transform have been independently verified.")
    ap.add_argument("--map-meters", type=float, default=MAP_METERS)
    ap.add_argument("--out", default="src/terrain_data.h")
    ap.add_argument("--cache", default="build/usgs_dem")
    args = ap.parse_args()

    # A small geographic search envelope around the projected map square.
    half = args.map_meters / 2
    dlat = half / 111320.0 + 0.002
    dlon = half / (111320.0 * math.cos(math.radians(args.center_lat))) + 0.002
    bbox = f"{args.center_lon-dlon},{args.center_lat-dlat},{args.center_lon+dlon},{args.center_lat+dlat}"
    response = requests.get(API, params={
        "datasets": DATASET, "bbox": bbox, "max": 100, "outputFormat": "JSON"
    }, timeout=60)
    response.raise_for_status()
    payload = response.json()
    items = payload.get("items", [])
    if not items:
        raise SystemExit("USGS TNM Access returned no DEM tiles for " + bbox)

    cache = Path(args.cache)
    cache.mkdir(parents=True, exist_ok=True)
    paths = []
    for item in items:
        url = item.get("downloadURL")
        if not url:
            continue
        dest = cache / Path(url.split("?")[0]).name
        if not dest.exists():
            print("Downloading", dest.name)
            with requests.get(url, stream=True, timeout=180) as r:
                r.raise_for_status()
                with dest.open("wb") as f:
                    for chunk in r.iter_content(1024 * 1024):
                        if chunk:
                            f.write(chunk)
        paths.append(str(dest))
    if not paths:
        raise SystemExit("USGS returned products but no download URLs.")

    # Mosaic source tiles, then reproject the mosaic into metric UTM 18N.
    dst_crs = "EPSG:32618"
    sources = [rasterio.open(p) for p in paths]
    try:
        mosaic, src_transform = merge(sources)
        src_profile = sources[0].profile.copy()
        src_crs = sources[0].crs
    finally:
        for src in sources:
            src.close()
    src_profile.update(height=mosaic.shape[1], width=mosaic.shape[2],
                       transform=src_transform, count=1)
    src_tmp = cache / "source_mosaic.tif"
    with rasterio.open(src_tmp, "w", **src_profile) as dst:
        dst.write(mosaic[0], 1)

    with rasterio.open(src_tmp) as src:
        dst_transform, dst_width, dst_height = calculate_default_transform(
            src.crs, dst_crs, src.width, src.height, *src.bounds,
            resolution=10.0)
        nodata_value = src.nodata if src.nodata is not None else -9999.0
        projected = np.full((dst_height, dst_width), nodata_value,
                            dtype=np.float32)
        reproject(
            source=rasterio.band(src, 1), destination=projected,
            src_transform=src.transform, src_crs=src.crs,
            dst_transform=dst_transform, dst_crs=dst_crs,
            src_nodata=src.nodata, dst_nodata=nodata_value,
            resampling=Resampling.bilinear)
        profile = src.profile.copy()
        profile.update(crs=dst_crs, transform=dst_transform,
                       width=dst_width, height=dst_height,
                       dtype="float32", count=1, nodata=nodata_value)
    projected_tmp = cache / "projected_mosaic.tif"
    with rasterio.open(projected_tmp, "w", **profile) as dst:
        dst.write(projected, 1)

    with rasterio.open(projected_tmp) as src:
        x, y = rasterio.warp.transform("EPSG:4326", dst_crs,
                                       [args.center_lon], [args.center_lat])
        cx, cy = x[0], y[0]
        left, bottom = cx-half, cy-half
        right, top = cx+half, cy+half
        window = from_bounds(left, bottom, right, top, src.transform)
        data = src.read(1, out_shape=(GRID, GRID), window=window,
                        resampling=Resampling.bilinear)
        nodata = src.nodata
        if nodata is not None and np.any(data == nodata):
            raise SystemExit("DEM mosaic does not fully cover the requested game map.")
        if not np.isfinite(data).all():
            raise SystemExit("DEM contains invalid elevation samples.")
    # Store decimetres relative to the lowest sampled point; PSP runtime
    # converts these to metres. Signed 16-bit values retain ample headroom.
    base = float(data.min())
    decimeters = np.rint((data - base) * 10.0).astype(np.int16)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    with out.open("w", encoding="utf-8") as f:
        f.write("/* Generated from USGS 3DEP bare-earth DEM. Do not hand edit. */\n")
        f.write("#ifndef STREET_SCIENCE_TERRAIN_DATA_H\n#define STREET_SCIENCE_TERRAIN_DATA_H\n")
        f.write("#define TERRAIN_GRID_W 129\n#define TERRAIN_GRID_H 129\n")
        f.write(f"#define TERRAIN_BASE_ELEVATION_M {base:.2f}f\n")
        f.write(f"#define TERRAIN_MAP_METERS {args.map_meters:.2f}f\n")
        f.write("static const short terrain_elev_dm[TERRAIN_GRID_H][TERRAIN_GRID_W] = {\n")
        for row in decimeters:
            f.write("{" + ",".join(str(int(v)) for v in row) + "},\n")
        f.write("};\n#endif\n")
    print(f"Wrote {out}; base elevation {base:.2f} m; sampled relief "
          f"{float(data.max()-data.min()):.1f} m; source: USGS 3DEP.")


if __name__ == "__main__":
    main()
