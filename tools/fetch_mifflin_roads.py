#!/usr/bin/env python3
"""Download Mifflin County's official road centerlines for a verified map extent.

Requires an explicit EPSG:3857 bounding box. The game map currently lacks a
verified geographic transform, so no default Lewistown extent is supplied.
"""
import argparse
import json
import sys
import urllib.parse
import urllib.request
from pathlib import Path

SERVICE = "https://gis.mifflincountypa.gov/arcgis/rest/services/Hosted/roads_101326/FeatureServer"


def get_json(url, params=None):
    if params:
        url += ("&" if "?" in url else "?") + urllib.parse.urlencode(params)
    request = urllib.request.Request(url, headers={"User-Agent": "StreetScienceGIS/1.0"})
    with urllib.request.urlopen(request, timeout=45) as response:
        data = json.loads(response.read().decode("utf-8"))
    if "error" in data:
        raise RuntimeError(data["error"].get("message", str(data["error"])))
    return data


def arcgis_paths_to_geometry(paths):
    """Preserve ArcGIS multipart polyline paths in GeoJSON without joining gaps."""
    clean = [
        [[round(float(point[0]), 3), round(float(point[1]), 3)] for point in path]
        for path in paths if len(path) >= 2
    ]
    if not clean:
        return None
    if len(clean) == 1:
        return {"type": "LineString", "coordinates": clean[0]}
    return {"type": "MultiLineString", "coordinates": clean}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bbox", nargs=4, type=float, required=True,
                        metavar=("XMIN", "YMIN", "XMAX", "YMAX"),
                        help="Explicit EPSG:3857 extent; never guessed")
    parser.add_argument("--out", default="build/mifflin_county_roads.geojson")
    args = parser.parse_args()
    xmin, ymin, xmax, ymax = args.bbox
    if not (xmin < xmax and ymin < ymax):
        parser.error("bbox must have increasing min/max coordinates")

    service = get_json(SERVICE, {"f": "json"})
    layers = service.get("layers", [])
    if not layers:
        raise SystemExit("County road service returned no feature layers")
    features = []
    layer_report = []
    envelope = json.dumps({"xmin": xmin, "ymin": ymin, "xmax": xmax,
                           "spatialReference": {"wkid": 3857}})
    for layer in layers:
        lid = layer["id"]
        metadata = get_json(f"{SERVICE}/{lid}", {"f": "json"})
        if metadata.get("geometryType") not in ("esriGeometryPolyline", "esriGeometryLine"):
            continue
        ids = get_json(f"{SERVICE}/{lid}/query", {
            "f": "json", "where": "1=1", "returnIdsOnly": "true",
            "geometry": envelope, "geometryType": "esriGeometryEnvelope",
            "inSR": 3857, "spatialRel": "esriSpatialRelIntersects",
            "outSR": 3857
        }).get("objectIds", [])
        fields = ",".join(f["name"] for f in metadata.get("fields", [])
                          if f.get("type") != "esriFieldTypeBlob")
        for start in range(0, len(ids), 150):
            batch = ids[start:start + 150]
            result = get_json(f"{SERVICE}/{lid}/query", {
                "f": "json", "objectIds": ",".join(map(str, batch)),
                "outFields": fields or "*", "returnGeometry": "true",
                "outSR": 3857
            })
            for feature in result.get("features", []):
                geometry = feature.get("geometry", {})
                geom = arcgis_paths_to_geometry(geometry.get("paths", []))
                if geom is None:
                    continue
                features.append({"type": "Feature",
                                 "properties": feature.get("attributes", {}), "geometry": geom})
        layer_report.append({"id": lid, "name": metadata.get("name"),
                             "features_in_extent": len(ids)})
    if not layer_report:
        raise SystemExit("No polyline layers found in the County road service")
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps({"type": "FeatureCollection", "features": features},
                              separators=(",", ":")) + "\n", encoding="utf-8")
    print(json.dumps({"output": str(out), "layers": layer_report,
                      "feature_count": len(features), "spatial_reference": "EPSG:3857"}))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, json.JSONDecodeError) as exc:
        print(f"County road download failed: {exc}", file=sys.stderr)
        raise SystemExit(2)
