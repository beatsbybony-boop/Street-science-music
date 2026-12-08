#!/usr/bin/env python3
"""Fetch Mifflin County building footprints for the fresh Lewistown map extent."""
import argparse
import json
import urllib.parse
import urllib.request
from pathlib import Path

SERVICE = "https://gis.mifflincountypa.gov/arcgis/rest/services/Hosted/buildings_101326/FeatureServer/0/query"


def query(params):
    url = SERVICE + "?" + urllib.parse.urlencode(params)
    request = urllib.request.Request(url, headers={"User-Agent": "StreetSciencePSP-map-builder/1.0"})
    with urllib.request.urlopen(request, timeout=90) as response:
        payload = json.loads(response.read().decode("utf-8"))
    if "error" in payload:
        raise RuntimeError(f"County building query failed: {payload['error']}")
    return payload


def fetch(extent):
    if len(extent) != 4 or extent[0] >= extent[2] or extent[1] >= extent[3]:
        raise ValueError('extent must be xmin, ymin, xmax, ymax with positive area')
    geometry = {"xmin": extent[0], "ymin": extent[1], "xmax": extent[2], "ymax": extent[3],
                "spatialReference": {"wkid": 3857}}
    base = {"where": "1=1", "geometry": json.dumps(geometry), "geometryType": "esriGeometryEnvelope",
            "inSR": 3857, "spatialRel": "esriSpatialRelIntersects", "returnGeometry": "true",
            "outSR": 3857, "outFields": "*", "f": "geojson"}
    ids = query({**base, "returnIdsOnly": "true", "returnGeometry": "false"})
    object_ids = ids.get("objectIds") or []
    features = []
    for start in range(0, len(object_ids), 400):
        chunk = object_ids[start:start + 400]
        result = query({**base, "objectIds": ",".join(map(str, chunk))})
        features.extend(result.get("features", []))
    return {"type": "FeatureCollection", "features": features,
            "metadata": {"source": SERVICE.rsplit("/query", 1)[0],
                         "source_crs": "EPSG:3857", "extent_epsg3857": extent,
                         "feature_count": len(features), "object_id_count": len(object_ids)}}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bbox", nargs=4, type=float, required=True, metavar=("XMIN", "YMIN", "XMAX", "YMAX"))
    parser.add_argument("--out", default="build/lewistown_buildings.geojson")
    args = parser.parse_args()
    if args.bbox[0] >= args.bbox[2] or args.bbox[1] >= args.bbox[3]:
        parser.error("bbox must be xmin ymin xmax ymax")
    data = fetch(args.bbox)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(data, separators=(",", ":")) + "\n", encoding="utf-8")
    print(json.dumps(data["metadata"], indent=2))


if __name__ == "__main__":
    main()
