#!/usr/bin/env python3
"""Bake a 129x129 PSP height grid from a georeferenced bare-earth GeoTIFF.

The affine manifest must be produced by fit_map_georef.py from >=4 checked
Lewistown controls. Game-map tile controls are tile-centre coordinates.
Requires: rasterio, numpy, pyproj.
"""
import argparse
import json
from pathlib import Path

import numpy as np
import rasterio
from pyproj import Transformer

GRID = 129
MAP_TILES = 512


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dem", help="Bare-earth DEM GeoTIFF (not DSM)")
    ap.add_argument("--georef", default="build/lewistown_georef.json")
    ap.add_argument("--out", default="src/terrain_data.h")
    ap.add_argument("--max-relief-m", type=float, default=500.0)
    args = ap.parse_args()

    manifest = json.loads(Path(args.georef).read_text(encoding="utf-8"))
    if manifest.get("verified") is not True or manifest.get("crs") != "EPSG:32618":
        raise SystemExit("Georeference manifest is not verified or uses an unsupported CRS.")
    coeff = np.asarray(manifest["affine_tile_to_utm"], dtype=np.float64)
    if coeff.shape != (3, 2):
        raise SystemExit("Invalid affine transform in georeference manifest.")
    controls = manifest.get("controls", [])
    if (len(controls) < 5
            or int(manifest.get("fit_control_count", 0)) < 3
            or int(manifest.get("check_control_count", 0)) < 2):
        raise SystemExit(
            "Manifest needs at least three fit controls and two independent held-out check controls."
        )
    if (float(manifest.get("max_fit_residual_m", 1e9)) > 8.0
            or float(manifest.get("max_check_residual_m", 1e9)) > 8.0):
        raise SystemExit("Manifest fit or held-out check residual exceeds the 8 m requirement.")
    runtime_tile_m = 2.4
    manifest_tile_m = float(manifest.get("tile_size_m_runtime", -1))
    scales = (float(manifest.get("tile_x_scale_m", -1)),
              float(manifest.get("tile_y_scale_m", -1)))
    if abs(manifest_tile_m - runtime_tile_m) > 1e-4:
        raise SystemExit("Manifest runtime tile size does not match world.h TS=2.4 m.")
    if any(s <= 0 or abs(s - runtime_tile_m) > runtime_tile_m * 0.10
           for s in scales):
        raise SystemExit(
            "Fitted geographic scale does not match the 2.4 m runtime tile size "
            "within 10%; refusing to bake a horizontally distorted DEM."
        )

    # Terrain grid vertices span map edges. Convert each edge coordinate to
    # the corresponding tile-centre coordinate used by the fitted transform.
    gx = np.linspace(-0.5, MAP_TILES - 0.5, GRID)
    gy = np.linspace(-0.5, MAP_TILES - 0.5, GRID)
    xx, yy = np.meshgrid(gx, gy)
    easting = coeff[0, 0] * xx + coeff[1, 0] * yy + coeff[2, 0]
    northing = coeff[0, 1] * xx + coeff[1, 1] * yy + coeff[2, 1]

    with rasterio.open(args.dem) as src:
        if src.crs is None:
            raise SystemExit("DEM has no CRS; refusing to guess its coordinate system.")
        transform = Transformer.from_crs("EPSG:32618", src.crs, always_xy=True)
        sx, sy = transform.transform(easting.ravel().tolist(), northing.ravel().tolist())
        sampled = list(src.sample(zip(sx, sy), masked=True))
        samples = np.ma.vstack(sampled)[:, 0].reshape(GRID, GRID).filled(np.nan)
        samples = np.asarray(samples, dtype=np.float64)
        nodata = src.nodata
        if nodata is not None:
            samples[samples == nodata] = np.nan
    if not np.isfinite(samples).all():
        raise SystemExit("DEM does not cover every game-map sample; no output written.")
    relief = float(samples.max() - samples.min())
    if relief <= 0 or relief > args.max_relief_m:
        raise SystemExit(f"Implausible sampled relief {relief:.1f} m; check CRS, transform and DEM.")
    base = float(samples.min())
    dm = np.rint((samples - base) * 10.0)
    if dm.max() > 32767:
        raise SystemExit("Relief exceeds signed 16-bit decimetre storage.")
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    with out.open("w", encoding="utf-8") as f:
        f.write("/* Generated from local bare-earth LiDAR DEM; do not hand edit. */\n")
        f.write("#ifndef STREET_SCIENCE_TERRAIN_DATA_H\n#define STREET_SCIENCE_TERRAIN_DATA_H\n")
        f.write("#define TERRAIN_GRID_W 129\n#define TERRAIN_GRID_H 129\n")
        f.write(f"#define TERRAIN_BASE_ELEVATION_M {base:.2f}f\n")
        f.write(f"#define TERRAIN_MAP_METERS {MAP_TILES * runtime_tile_m:.2f}f\n")
        f.write("static const short terrain_elev_dm[TERRAIN_GRID_H][TERRAIN_GRID_W] = {\n")
        for row in dm.astype(np.int16):
            f.write("{" + ",".join(str(int(v)) for v in row) + "},\n")
        f.write("};\n#endif\n")
    print(f"Wrote {out}: base {base:.2f} m, relief {relief:.1f} m, grid {GRID}x{GRID}")


if __name__ == "__main__":
    main()
