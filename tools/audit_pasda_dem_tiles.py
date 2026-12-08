#!/usr/bin/env python3
"""Download and audit selected PASDA 2017 bare-earth DEM tiles.

Only explicitly named tiles are fetched. Archives are extracted into a temporary
directory, inspected, and discarded; this utility never changes game terrain.
"""
import argparse
import json
import tempfile
import zipfile
from pathlib import Path, PurePosixPath
from urllib.request import Request, urlopen

from inspect_lidar_dem import inspect_dataset

BASE = "https://www.pasda.psu.edu/download/usgs/LiDAR2017/Bare_Earth_DEM"
# Controls are independently published WGS84 coordinates, used only to confirm
# that the selected raster covers the named landmark.
CONTROLS = {
    "18TTK282497": {
        "Monument Square": (-77.57488, 40.59761),
        "Embassy Theatre": (-77.576111, 40.596944),
    },
    "18TTK280495": {"Lewistown Station": (-77.5803, 40.5882)},
    "18TTK282495": {"Mitchell Field": (-77.56368, 40.59113)},
    "18TTK283495": {"Old Stone Arch Bridge": (-77.55741, 40.58467)},
}
MAX_ARCHIVE_BYTES = 250 * 1024 * 1024


def download_archive(tile, destination, opener=urlopen):
    url = f"{BASE}/{tile}_BE_DEM.zip"
    request = Request(url, headers={"User-Agent": "StreetScienceMusic-LiDAR-Audit/1.0"})
    total = 0
    with opener(request, timeout=120) as response, destination.open("wb") as out:
        while True:
            chunk = response.read(1024 * 1024)
            if not chunk:
                break
            total += len(chunk)
            if total > MAX_ARCHIVE_BYTES:
                raise ValueError(f"{tile}: archive exceeds {MAX_ARCHIVE_BYTES} byte safety limit")
            out.write(chunk)
    if total == 0:
        raise ValueError(f"{tile}: empty archive download")
    return url, total


def inspect_tile(tile, temp_root, sample_points=None, scan_bounds=None):
    archive = temp_root / f"{tile}.zip"
    url, archive_bytes = download_archive(tile, archive)
    with zipfile.ZipFile(archive) as zf:
        rasters = [i for i in zf.infolist()
                   if PurePosixPath(i.filename).suffix.lower() in (".tif", ".tiff", ".img")]
        if not rasters:
            raise ValueError(f"{tile}: archive contains no GeoTIFF; members={zf.namelist()[:40]}")
        if len(rasters) != 1:
            raise ValueError(f"{tile}: expected one GeoTIFF, found {len(rasters)}")
        info = rasters[0]
        if info.file_size > 500 * 1024 * 1024:
            raise ValueError(f"{tile}: uncompressed raster exceeds safety limit")
        # PASDA supplies ERDAS Imagine IMG tiles; preserve the suffix for GDAL.
        import rasterio
        raster_path = temp_root / f"{tile}{PurePosixPath(info.filename).suffix.lower()}"
        with zf.open(info) as stream, raster_path.open("wb") as out:
            out.write(stream.read())
        xml_member = next((i for i in zf.infolist()
                           if PurePosixPath(i.filename).suffix.lower() == ".xml"), None)
        xml_text = ""
        if xml_member:
            with zf.open(xml_member) as stream:
                xml_text = stream.read(20000).decode("utf-8", errors="replace")
        xml_normalized = " ".join(xml_text.lower().split())
        required_xml = ("bare earth dem", "nad 1983 (2011)", "utm zone 18",
                        "navd 1988 (geoid 12b)", "1-meter raster dem")
        if not all(token in xml_normalized for token in required_xml):
            raise ValueError(f"{tile}: sidecar XML lacks required PASDA product/datum metadata")
        with rasterio.open(raster_path) as src:
            try:
                report = inspect_dataset(src, allow_nad83_2011_wkt=True)
            except ValueError as exc:
                raise ValueError(
                    f"{tile}: {exc}; raster_crs={src.crs!s}; "
                    f"raster_wkt={src.crs.to_wkt() if src.crs else None}; "
                    f"raster_tags={src.tags()}; xml_metadata={xml_text[:6000]}"
                ) from exc
            report["raster_driver"] = src.driver
            from pyproj import Transformer
            transform = Transformer.from_crs(4326, 6347, always_xy=True)
            covered = {}
            bounds = src.bounds
            for name, (lon, lat) in CONTROLS.get(tile, {}).items():
                x, y = transform.transform(lon, lat)
                covered[name] = (bounds.left <= x <= bounds.right and
                                 bounds.bottom <= y <= bounds.top)
            if not all(covered.values()):
                raise ValueError(f"{tile}: raster does not cover assigned controls: {covered}")
            valid_sample_ids = []
            if sample_points is not None:
                import numpy as np
                for sample_id, (sx, sy) in enumerate(sample_points):
                    if not (bounds.left <= sx <= bounds.right and
                            bounds.bottom <= sy <= bounds.top):
                        continue
                    value = next(src.sample([(sx, sy)], masked=True))[0]
                    if not np.ma.is_masked(value) and np.isfinite(float(value)):
                        valid_sample_ids.append(sample_id)

            full_scan = None
            if scan_bounds is not None:
                import numpy as np
                from rasterio.windows import Window, from_bounds
                requested = from_bounds(*scan_bounds, transform=src.transform)
                requested = requested.round_offsets().round_lengths()
                clipped = requested.intersection(Window(0, 0, src.width, src.height))
                if clipped.width <= 0 or clipped.height <= 0:
                    full_scan = {"scanned_pixel_count": 0, "valid_pixel_count": 0,
                                 "nodata_or_nonfinite_pixel_count": 0}
                else:
                    values = src.read(1, window=clipped, masked=True)
                    data = np.asarray(values.data)
                    invalid = np.ma.getmaskarray(values) | ~np.isfinite(data)
                    total = int(data.size)
                    invalid_count = int(np.count_nonzero(invalid))
                    full_scan = {
                        "window": [int(clipped.col_off), int(clipped.row_off),
                                   int(clipped.width), int(clipped.height)],
                        "scanned_pixel_count": total,
                        "valid_pixel_count": total - invalid_count,
                        "nodata_or_nonfinite_pixel_count": invalid_count,
                    }
    return {
        "tile": tile, "download_url": url, "archive_bytes": archive_bytes,
        "raster_member": info.filename, "raster_uncompressed_bytes": info.file_size,
        "landmark_coverage_checks": covered, **report,
        "valid_sample_ids": valid_sample_ids if sample_points is not None else None,
        "sampled_valid_pixel_count": len(valid_sample_ids) if sample_points is not None else None,\n        "full_resolution_scan": full_scan,
        "source_product": "PASDA USGS LiDAR 2017 Bare Earth DEM tile index",
        "source_bare_earth_verified": True,
        "vertical_datum_confirmation": "PASDA project metadata: NAVD88 (GEOID12B), metres",
        "warning": "Source product and tile coverage verified. Game-map georeference is still unverified; do not bake terrain yet."
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", default="build/pasda_selected_dem_audit.json")
    args = parser.parse_args()
    reports = []
    with tempfile.TemporaryDirectory(prefix="ss-pasda-dem-") as tmp:
        root = Path(tmp)
        for tile in CONTROLS:
            reports.append(inspect_tile(tile, root))
    output = Path(args.out)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps({"tiles": reports, "tile_count": len(reports),
                                  "terrain_baking_authorized": False}, indent=2) + "\n",
                      encoding="utf-8")
    print(json.dumps({"tile_count": len(reports),
                      "tiles": [r["tile"] for r in reports],
                      "cell_sizes_m": [r["cell_size_m"] for r in reports],
                      "terrain_baking_authorized": False}, indent=2))


if __name__ == "__main__":
    main()
