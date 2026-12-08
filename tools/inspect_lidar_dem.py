#!/usr/bin/env python3
"""Inspect a candidate Lewistown LiDAR GeoTIFF without altering game terrain.

This is a source-quality preflight only. It does not infer the game-map origin,
fit a transform, or write terrain_data.h.
"""
import argparse
import json
from pathlib import Path


EXPECTED_EPSG = 6347  # NAD83(2011) / UTM zone 18N, metres


def inspect_dataset(src, allow_nad83_2011_wkt=False):
    if src.crs is None:
        raise ValueError("DEM has no CRS; refusing to interpret its coordinates.")
    epsg = src.crs.to_epsg()
    if epsg != EXPECTED_EPSG and allow_nad83_2011_wkt and epsg is None:
        # PASDA's ERDAS IMG tiles carry the correct NAD83(2011) datum and
        # UTM-18 projection in WKT, but GDAL cannot resolve the top-level
        # authority because the file labels the projected CRS as EPSG:26918.
        wkt = src.crs.to_wkt().lower()
        required = (
            "nad83_national_spatial_reference_system_2011",
            "transverse_mercator",
            "central_meridian",
            "-75",
            "false_easting",
            "500000",
            "scale_factor",
            "0.9996",
        )
        if src.crs.is_projected and all(token in wkt for token in required):
            epsg = EXPECTED_EPSG
    if epsg != EXPECTED_EPSG:
        raise ValueError(
            f"Expected EPSG:{EXPECTED_EPSG} (NAD83(2011) / UTM 18N), got {epsg!r}."
        )
    if src.count != 1:
        raise ValueError(f"Expected a single-band elevation raster, got {src.count} bands.")
    transform = src.transform
    xres, yres = abs(float(transform.a)), abs(float(transform.e))
    if not (0 < xres <= 2.0 and 0 < yres <= 2.0):
        raise ValueError(f"Unexpected DEM cell size {xres:.3f} x {yres:.3f} m; expected <=2 m.")
    if src.width < 2 or src.height < 2:
        raise ValueError("DEM raster is too small to be an elevation tile.")
    bounds = src.bounds
    if not all(map(lambda v: v == v and abs(v) != float("inf"),
                   (bounds.left, bounds.bottom, bounds.right, bounds.top))):
        raise ValueError("DEM bounds contain non-finite coordinates.")
    if bounds.left >= bounds.right or bounds.bottom >= bounds.top:
        raise ValueError("DEM bounds are invalid.")
    tags = src.tags()
    return {
        "width": int(src.width),
        "height": int(src.height),
        "bands": int(src.count),
        "crs": f"EPSG:{epsg}",
        "horizontal_datum": "NAD83(2011)",
        "units_xy": "metres",
        "cell_size_m": [xres, yres],
        "bounds_utm_m": {
            "left": float(bounds.left), "bottom": float(bounds.bottom),
            "right": float(bounds.right), "top": float(bounds.top)
        },
        "dtype": src.dtypes[0],
        "nodata": src.nodata,
        "tags": tags,
        "vertical_datum_tag": next(
            (v for k, v in tags.items() if "vertical" in k.lower() or "datum" in k.lower()),
            None
        ),
        "source_bare_earth_verified": False,
        "warning": (
            "Metadata preflight only. Confirm this is a bare-earth DEM and verify "
            "its vertical datum before terrain baking. This report does not georeference "
            "the game map or authorize writing terrain_data.h."
        )
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dem", help="Candidate GeoTIFF")
    parser.add_argument("--out", default="build/lidar_source_audit.json")
    args = parser.parse_args()
    try:
        import rasterio
    except ImportError as exc:
        raise SystemExit("Install rasterio to inspect GeoTIFF metadata.") from exc
    with rasterio.open(args.dem) as src:
        report = inspect_dataset(src)
    report["source_file"] = str(Path(args.dem))
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in (
        "source_file", "crs", "cell_size_m", "width", "height",
        "bounds_utm_m", "vertical_datum_tag", "source_bare_earth_verified"
    )}, indent=2))


if __name__ == "__main__":
    main()
