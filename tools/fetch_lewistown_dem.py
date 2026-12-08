#!/usr/bin/env python3
"""Deprecated centre-point DEM downloader; intentionally disabled.

A centre coordinate and a manually supplied acknowledgement do not establish
the source map's origin, rotation, axis direction, or tile-to-ground scale.
Use the verified affine workflow documented in
docs/LEWISTOWN-GEOREFERENCE-AUDIT.md instead.
"""
import sys


def main():
    print(
        "Refusing to bake terrain from a centre-point estimate. This legacy "
        "workflow is disabled because it can place real elevations at the "
        "wrong in-game streets. Recover and independently validate the map "
        "transform with tools/fit_map_georef.py, then use "
        "tools/bake_lidar_terrain.py with a local bare-earth GeoTIFF.",
        file=sys.stderr,
    )
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
