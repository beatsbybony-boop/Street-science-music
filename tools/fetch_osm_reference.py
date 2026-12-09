#!/usr/bin/env python3
"""Fetch a bounded OpenStreetMap reference layer for the Lewistown candidate.

County GIS remains the alignment authority for roads/buildings. OSM supplements
road connectivity/names and supplies missing railway/waterway geometry.
All output geometries are reprojected to EPSG:3857 to match the candidate builder.
"""
import argparse
import json
import time
from pathlib import Path
from urllib.parse import urlencode
from urllib.request import Request, urlopen
from pyproj import Transformer

ENDPOINTS = [
    "https://overpass-api.de/api/interpreter",
    "https://overpass.kumi.systems/api/interpreter",
    "https://overpass.nchc.org.tw/api/interpreter",
    "https://overpass.private.coffee/api/interpreter",
]
TO_3857 = Transformer.from_crs("EPSG:4326", "EPSG:3857", always_xy=True)
ROAD_CLASSES = {
    "motorway", "motorway_link", "trunk", "trunk_link", "primary",
    "primary_link", "secondary", "secondary_link", "tertiary",
    "tertiary_link", "unclassified", "residential", "living_street",
    "service", "road"
}


def mercator(point):
    x, y = TO_3857.transform(float(point["lon"]), float(point["lat"]))
    return [x, y]


def line_geometry(element):
    pts = [mercator(p) for p in element.get("geometry", [])]
    return {"type": "LineString", "coordinates": pts} if len(pts) >= 2 else None


def polygon_geometry(element):
    pts = [mercator(p) for p in element.get("geometry", [])]
    if len(pts) < 4:
        return None
    if pts[0] != pts[-1]:
        pts.append(pts[0])
    return {"type": "Polygon", "coordinates": [pts]}


def fetch(query, timeout_seconds=180, attempts_per_endpoint=4):
    """Fetch Overpass JSON with endpoint rotation and configurable bounded retry/backoff."""
    body = urlencode({"data": query}).encode()
    failures = []
    for endpoint in ENDPOINTS:
        for attempt in range(attempts_per_endpoint):
            try:
                req = Request(endpoint, data=body, headers={
                    "User-Agent": "StreetScience-LewistownMap/1.1 (OpenStreetMap reference import)",
                    "Content-Type": "application/x-www-form-urlencoded",
                    "Accept": "application/json"
                })
                with urlopen(req, timeout=timeout_seconds) as response:
                    raw = response.read()
                    content_type = response.headers.get("Content-Type", "")
                try:
                    data = json.loads(raw.decode("utf-8"))
                except (UnicodeDecodeError, json.JSONDecodeError) as exc:
                    preview = raw[:160].decode("utf-8", errors="replace").replace("\\n", " ")
                    raise RuntimeError(
                        f"non-JSON response (content-type={content_type!r}, body={preview!r})"
                    ) from exc
                if not isinstance(data, dict) or "elements" not in data:
                    raise RuntimeError("Overpass response is JSON but has no elements array")
                return data
            except Exception as exc:
                failures.append(f"{endpoint} attempt {attempt + 1}/{attempts_per_endpoint}: {exc}")
                if attempt + 1 < attempts_per_endpoint:
                    time.sleep(min(3 * (attempt + 1), 12))
    detail = " | ".join(failures[-8:])
    raise RuntimeError(f"all Overpass endpoints failed after retries: {detail}")

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--bbox", nargs=4, type=float, required=True,
                    metavar=("SOUTH", "WEST", "NORTH", "EAST"))
    ap.add_argument("--roads-out", default="build/lewistown_osm_roads.geojson")
    ap.add_argument("--hydro-out", default="build/lewistown_osm_hydro_rail.json")
    ap.add_argument("--audit-out", default="build/lewistown_osm_audit.json")
    ap.add_argument("--allow-empty", action="store_true", help="write empty supplemental layers if Overpass is unavailable; County GIS remains authoritative")
    ap.add_argument("--request-timeout-seconds", type=float, default=180,
                    help="per-request timeout for each Overpass endpoint")
    ap.add_argument("--attempts-per-endpoint", type=int, default=4,
                    help="bounded retry count for each Overpass endpoint")
    args = ap.parse_args()
    if args.request_timeout_seconds <= 0 or args.attempts_per_endpoint < 1:
        ap.error("request timeout must be positive and attempts per endpoint must be at least one")
    south, west, north, east = args.bbox
    bbox = f"{south},{west},{north},{east}"
    query = f"""[out:json][timeout:150];
(
 way["highway"]({bbox});
 way["railway"~"^(rail|light_rail|tram|narrow_gauge|disused|abandoned)$"]({bbox});
 way["waterway"]({bbox});
 way["natural"="water"]({bbox});
 way["water"~"^(lake|pond|reservoir|river|stream)$"]({bbox});
);
out body geom;"""
    fetch_error = None
    try:
        data = fetch(query, args.request_timeout_seconds, args.attempts_per_endpoint)
    except RuntimeError as exc:
        if not args.allow_empty:
            raise
        fetch_error = str(exc)
        data = {"elements": [], "osm3s": {}}
    road_features = []
    layers = {"waterbody": [], "active_rail": [], "inactive_rail": [], "flowline": []}
    names = {}
    counts = {"elements": len(data.get("elements", [])), "roads": 0,
              "named_roads": 0, "railways": 0, "waterways": 0, "waterbodies": 0}
    for el in data.get("elements", []):
        if el.get("type") != "way":
            continue
        tags = el.get("tags", {})
        line = line_geometry(el)
        if not line:
            continue
        highway = tags.get("highway")
        if highway in ROAD_CLASSES:
            props = dict(tags)
            props.update({"osm_id": el.get("id"), "source": "OpenStreetMap"})
            road_features.append({"type": "Feature", "properties": props, "geometry": line})
            counts["roads"] += 1
            if tags.get("name"):
                counts["named_roads"] += 1
                names[str(el.get("id"))] = tags["name"]
        railway = tags.get("railway")
        if railway in {"rail", "light_rail", "tram", "narrow_gauge"}:
            layers["active_rail"].append({"type": "Feature", "properties": tags, "geometry": line})
            counts["railways"] += 1
        elif railway in {"disused", "abandoned"}:
            layers["inactive_rail"].append({"type": "Feature", "properties": tags, "geometry": line})
            counts["railways"] += 1
        waterway = tags.get("waterway")
        natural = tags.get("natural")
        water = tags.get("water")
        if waterway == "riverbank" or natural == "water" or water in {"lake", "pond", "reservoir", "river"}:
            polygon = polygon_geometry(el)
            if polygon:
                layers["waterbody"].append({"type": "Feature", "properties": tags, "geometry": polygon})
                counts["waterbodies"] += 1
        elif waterway:
            layers["flowline"].append({"type": "Feature", "properties": tags, "geometry": line})
            counts["waterways"] += 1

    Path(args.roads_out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.roads_out).write_text(json.dumps({
        "type": "FeatureCollection", "features": road_features
    }, separators=(",", ":")) + "\n", encoding="utf-8")
    Path(args.hydro_out).write_text(json.dumps({
        "source": "OpenStreetMap", "source_crs": "EPSG:3857", "layers": layers
    }, separators=(",", ":")) + "\n", encoding="utf-8")
    audit = {
        "source": "OpenStreetMap via Overpass API",
        "license": "Open Database License (ODbL); attribution required",
        "attribution": "© OpenStreetMap contributors",
        "overpass_timestamp": data.get("osm3s", {}).get("timestamp_osm_base"),
        "fetch_status": "unavailable_empty_supplemental_layers" if fetch_error else "success",
        "fetch_error": fetch_error,
        "bbox_s_w_n_e": [south, west, north, east],
        "counts": counts,
        "outputs": [args.roads_out, args.hydro_out],
        "limitations": [
            "OSM is a community-maintained reference and may be incomplete or positionally different from County GIS",
            "County roads and orthophoto remain the map-alignment authority",
            "Only ways with directly returned geometry are imported; relation-only multipolygons are not reconstructed"
        ]
    }
    Path(args.audit_out).write_text(json.dumps(audit, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(audit, indent=2))


if __name__ == "__main__":
    main()
