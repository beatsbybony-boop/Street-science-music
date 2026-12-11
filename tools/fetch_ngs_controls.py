#!/usr/bin/env python3
"""Inventory NOAA NGS and PASDA survey-control candidates for the Lewistown map.

The inventory is diagnostic only. It preserves provenance and quality metadata;
it never marks the map aligned or authorizes runtime integration.
"""
import argparse
import json
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path
from pyproj import Transformer

NOAA_SERVICE = "https://geodesy.noaa.gov/api/nde/bounds"
PASDA_SERVICE = ("https://mapservices.pasda.psu.edu/server/rest/services/"
                 "pasda/NGS_PA_Monumentation/MapServer/0/query")
OUT_FIELDS = ("OBJECTID,PID,NAME,STATE,COUNTY,DATA_DATE,DATA_SRCE,DEC_LONG,DEC_LAT,"
              "LATITUDE,LONGITUDE,POS_DATUM,DATUM_TAG,POS_SRCE,POS_ORDER,POS_CHECK,"
              "ELEVATION,ELEV_DATUM,ELEV_SRCE,ELEV_ORDER,ELEV_CHECK,STABILITY,LAST_COND")


def candidate_bbox(candidate):
    m = candidate["metadata"]
    if m.get("projected_crs") != "EPSG:32618" or int(m.get("width", 0)) != 512 or int(m.get("height", 0)) != 512:
        raise ValueError("candidate must be a 512x512 EPSG:32618 grid")
    if m.get("bounds_local_m") != [-2500.0, -2500.0, 2500.0, 2500.0]:
        raise ValueError("candidate must use the documented 5 km local bounds")
    o = m["origin"]
    ox, oy = Transformer.from_crs(4326, 32618, always_xy=True).transform(float(o["longitude"]), float(o["latitude"]))
    inv = Transformer.from_crs(32618, 4326, always_xy=True)
    pts = [inv.transform(x, y) for x, y in ((ox-2500, oy-2500), (ox-2500, oy+2500), (ox+2500, oy-2500), (ox+2500, oy+2500))]
    return [min(p[0] for p in pts), min(p[1] for p in pts), max(p[0] for p in pts), max(p[1] for p in pts)]


def _request_json(url, opener=urllib.request.urlopen, timeout=20):
    req = urllib.request.Request(url, headers={"User-Agent": "StreetScience-Lewistown-Control-Audit/1.1"})
    try:
        with opener(req, timeout=timeout) as response:
            payload = json.loads(response.read().decode("utf-8"))
    except (OSError, TimeoutError, urllib.error.URLError, ValueError) as exc:
        raise RuntimeError(f"request failed: {exc}") from exc
    if isinstance(payload, dict) and "error" in payload:
        raise RuntimeError(f"service error: {payload['error']}")
    return payload


def fetch_noaa_controls(bbox, opener=urllib.request.urlopen):
    west, south, east, north = bbox
    params = {"minlat": south, "maxlat": north, "minlon": west, "maxlon": east}
    url = NOAA_SERVICE + "?" + urllib.parse.urlencode(params)
    payload = _request_json(url, opener=opener)
    if isinstance(payload, dict):
        for key in ("results", "items", "features", "data"):
            if isinstance(payload.get(key), list):
                payload = payload[key]
                break
        else:
            payload = [payload] if payload.get("pid") else []
    if not isinstance(payload, list):
        raise RuntimeError("unexpected NOAA NGS response shape")
    return payload


def build_query_params(bbox, offset=0, page_size=1000):
    w, s, e, n = bbox
    return {"where": "STATE='PA'",
            "geometry": json.dumps({"xmin": w, "ymin": s, "xmax": e, "ymax": n}),
            "geometryType": "esriGeometryEnvelope", "inSR": "4326",
            "spatialRel": "esriSpatialRelIntersects", "outFields": OUT_FIELDS,
            "returnGeometry": "true", "outSR": "4326", "orderByFields": "OBJECTID ASC",
            "resultOffset": str(offset), "resultRecordCount": str(page_size), "f": "json"}


def fetch_pasda_controls(bbox, opener=urllib.request.urlopen, page_size=1000):
    result, offset = [], 0
    while True:
        query = urllib.parse.urlencode(build_query_params(bbox, offset, page_size))
        payload = _request_json(f"{PASDA_SERVICE}?{query}", opener=opener, timeout=12)
        page = payload.get("features", [])
        result.extend(page)
        if len(page) < page_size or not page:
            break
        offset += len(page)
    return result


def _first(row, *keys):
    for key in keys:
        value = row.get(key)
        if value not in (None, ""):
            return value
    return None


def normalize_features(features, source="NOAA NGS Data Explorer"):
    controls = []
    for feature in features:
        a = feature.get("attributes") or feature
        g = feature.get("geometry") or {}
        lon = _first(a, "lon", "longitude", "DEC_LONG") or g.get("x")
        lat = _first(a, "lat", "latitude", "DEC_LAT") or g.get("y")
        try:
            lon, lat = float(lon), float(lat)
        except (TypeError, ValueError):
            continue
        pos_source = _first(a, "posSource", "POS_SRCE", "position_source")
        pos_order = _first(a, "posOrder", "POS_ORDER", "position_order")
        pos_datum = _first(a, "posDatum", "POS_DATUM", "position_datum")
        scaled = str(pos_source or "").strip().upper() in {"SCALED", "MAP SCALED", "MAP-SCALED"}
        controls.append({
            "source": source,
            "pid": _first(a, "pid", "PID"),
            "name": _first(a, "name", "NAME", "designation"),
            "county": _first(a, "county", "COUNTY", "stCounty"),
            "state": _first(a, "state", "STATE"),
            "longitude": lon, "latitude": lat,
            "position_datum": pos_datum,
            "position_epoch": _first(a, "epoch", "POS_EPOCH", "position_epoch"),
            "position_source": pos_source,
            "position_order": pos_order,
            "position_check": _first(a, "posCheck", "POS_CHECK", "position_check"),
            "elevation": _first(a, "orthoHt", "ELEVATION", "elevation"),
            "elevation_datum": _first(a, "vertDatum", "ELEV_DATUM", "elevation_datum"),
            "elevation_source": _first(a, "vertSource", "ELEV_SRCE", "elevation_source"),
            "elevation_order": _first(a, "vertOrder", "ELEV_ORDER", "elevation_order"),
            "stability": _first(a, "stability", "STABILITY"),
            "condition": _first(a, "condition", "CONDITION"),
            "last_recovered": _first(a, "lastRecovered", "LAST_RECOVERED"),
            "last_recovered_by": _first(a, "lastRecoveredBy", "LAST_RECOVERED_BY"),
            "last_condition": _first(a, "lastCondition", "LAST_COND"),
            "scaled_position": scaled,
            "quality_review_required": True,
            # Only explicitly adjusted positions with an order are provisionally eligible.
            # Legacy held positions require full datasheet review before checkpoint use.
            "eligible_for_alignment_check": str(pos_source or "").strip().upper() == "ADJUSTED" and bool(pos_order and str(pos_order).strip()),
        })
    return controls


def collect_controls(bbox, noaa_fetcher=fetch_noaa_controls, pasda_fetcher=fetch_pasda_controls):
    attempts, all_controls = [], []
    for label, fetcher in (("NOAA NGS Data Explorer", noaa_fetcher),
                           ("PASDA NGS monumentation layer", pasda_fetcher)):
        try:
            raw = fetcher(bbox)
            rows = normalize_features(raw, source=label)
            attempts.append({"source": label, "status": "success", "raw_count": len(raw),
                             "usable_coordinate_count": len(rows)})
            all_controls.extend(rows)
        except Exception as exc:
            attempts.append({"source": label, "status": "unavailable", "error": str(exc)})
    # Deduplicate repeated marks while retaining the best first-seen provenance.
    deduped, seen = [], set()
    for row in all_controls:
        key = row["pid"] or (round(row["longitude"], 8), round(row["latitude"], 8))
        if key not in seen:
            seen.add(key)
            deduped.append(row)
    return deduped, attempts


def audit(candidate_path, output_path, opener=urllib.request.urlopen):
    candidate = json.loads(Path(candidate_path).read_text(encoding="utf-8"))
    bbox = candidate_bbox(candidate)
    # Inject the opener into both providers so tests can simulate service responses.
    def noaa(b): return fetch_noaa_controls(b, opener=opener)
    def pasda(b): return fetch_pasda_controls(b, opener=opener)
    controls, attempts = collect_controls(bbox, noaa_fetcher=noaa, pasda_fetcher=pasda)
    report = {"source": "NOAA NGS Data Explorer and PASDA NGS monumentation layer (queried independently)",
              "service_urls": [NOAA_SERVICE, PASDA_SERVICE],
              "candidate": str(candidate_path), "candidate_bbox_wgs84": bbox,
              "source_attempts": attempts,
              "raw_feature_count": sum(x.get("raw_count", 0) for x in attempts),
              "usable_coordinate_count": len(controls), "controls": controls,
              "alignment_verified": False, "runtime_integration_authorized": False,
              "scope_note": "This is an authoritative control-mark inventory, not a surveyed alignment solution. NOAA NGS and the PASDA NGS monumentation layer are queried independently and their results are deduplicated by PID. Only explicitly ADJUSTED positions with a populated order are provisionally eligible for checkpoint review; all other position sources require datasheet review. SCALED/map-scaled positions are ineligible. The API provides limited attributes; consult each full datasheet for recovery history and complete accuracy metadata. A mark inventory alone does not prove County road or orthophoto alignment; independent checkpoints and residual analysis are still required."}
    out = Path(output_path)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in ("source_attempts", "raw_feature_count", "usable_coordinate_count",
                                             "alignment_verified", "runtime_integration_authorized")}, indent=2))
    return report


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--candidate", default="build/lewistown_new_map_candidate.json")
    p.add_argument("--out", default="build/ngs_control_candidates.json")
    a = p.parse_args()
    audit(a.candidate, a.out)


if __name__ == "__main__":
    main()
