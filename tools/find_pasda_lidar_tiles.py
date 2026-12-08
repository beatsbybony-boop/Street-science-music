#!/usr/bin/env python3
"""Find PASDA 2017 bare-earth DEM tiles intersecting an explicit Lewistown search box.

This inventories candidate source tiles only. It does not infer the game-map
transform, download raster data, or authorize terrain baking.
"""
import argparse
import json
import time
from urllib.error import HTTPError, URLError
from pathlib import Path
from urllib.parse import urlencode
from urllib.request import Request, urlopen

LAYER_URL = "https://apps.pasda.psu.edu/arcgis/rest/services/PA_Lidar_Navigator/MapServer/31"
FIELDS = ["Name", "Bare_Earth_DEM", "First_Return_DSM", "Intensity", "LAS", "Nav_Source"]


def build_query_url(bbox, offset=0, page_size=2000):
    xmin, ymin, xmax, ymax = bbox
    params = {
        "where": "1=1",
        "geometry": f"{xmin},{ymin},{xmax},{ymax}",
        "geometryType": "esriGeometryEnvelope",
        "inSR": "4326",
        "spatialRel": "esriSpatialRelIntersects",
        "outFields": ",".join(FIELDS),
        "returnGeometry": "true",
        "outSR": "4326",
        "resultOffset": str(offset),
        "resultRecordCount": str(page_size),
        "f": "json",
    }
    return LAYER_URL + "/query?" + urlencode(params)


def parse_features(payload):
    if "error" in payload:
        err = payload["error"]
        raise ValueError(f"PASDA ArcGIS query failed: {err.get('message', err)}")
    rows = []
    for feature in payload.get("features", []):
        attrs = feature.get("attributes", {})
        geom = feature.get("geometry", {})
        rows.append({
            "tile_name": attrs.get("Name"),
            "bare_earth_dem": attrs.get("Bare_Earth_DEM"),
            "first_return_dsm": attrs.get("First_Return_DSM"),
            "intensity": attrs.get("Intensity"),
            "las": attrs.get("LAS"),
            "navigation_source": attrs.get("Nav_Source"),
            "geometry": geom,
        })
    return rows


def fetch_tiles(bbox, opener=urlopen, sleep=time.sleep, attempts=4):
    results = []
    offset = 0
    while True:
        request = Request(build_query_url(bbox, offset), headers={
            "User-Agent": "StreetScienceMusic-LiDAR-Source-Audit/1.0"
        })
        for attempt in range(attempts):
            try:
                with opener(request, timeout=60) as response:
                    payload = json.loads(response.read().decode("utf-8"))
                break
            except HTTPError as exc:
                if exc.code not in (429, 500, 502, 503, 504) or attempt == attempts - 1:
                    raise
                sleep(2 ** attempt)
            except URLError:
                if attempt == attempts - 1:
                    raise
                sleep(2 ** attempt)
        batch = parse_features(payload)
        results.extend(batch)
        if not payload.get("exceededTransferLimit"):
            break
        if not batch:
            raise ValueError("PASDA reports more records but returned an empty page.")
        offset += len(batch)
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bbox", nargs=4, type=float, required=True,
                        metavar=("WEST", "SOUTH", "EAST", "NORTH"),
                        help="Explicit WGS84 search bounds in decimal degrees.")
    parser.add_argument("--out", default="build/pasda_lidar_tile_candidates.json")
    args = parser.parse_args()
    west, south, east, north = args.bbox
    if not (-180 <= west < east <= 180 and -90 <= south < north <= 90):
        parser.error("bbox must be ordered WGS84 bounds: west south east north")
    rows = fetch_tiles(args.bbox)
    report = {
        "source": LAYER_URL,
        "query_bbox_wgs84": args.bbox,
        "feature_count": len(rows),
        "tiles": rows,
        "warning": (
            "Tile inventory only. Verify each Bare_Earth_DEM product and GeoTIFF "
            "metadata; this query does not georeference the game map or authorize "
            "terrain baking."
        ),
    }
    output = Path(args.out)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "feature_count": len(rows),
        "tile_names": [row["tile_name"] for row in rows],
        "dem_links_found": sum(bool(row["bare_earth_dem"]) for row in rows),
        "output": str(output),
    }, indent=2))


if __name__ == "__main__":
    main()
