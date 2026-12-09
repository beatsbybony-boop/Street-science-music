#!/usr/bin/env python3
"""Fetch NGS geodetic-control candidates intersecting the Lewistown map window.

This creates an independent control-source inventory, not an alignment pass.
Review each mark's position-quality and provenance fields before use.
"""
import argparse
import json
import urllib.parse
import urllib.request
import time
from pathlib import Path
from pyproj import Transformer

SERVICE = ("https://mapservices.pasda.psu.edu/server/rest/services/"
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


def build_query_params(bbox, offset=0, page_size=1000):
    w, s, e, n = bbox
    return {"where": "STATE='PA'",
            "geometry": json.dumps({"xmin": w, "ymin": s, "xmax": e, "ymax": n}),
            "geometryType": "esriGeometryEnvelope", "inSR": "4326",
            "spatialRel": "esriSpatialRelIntersects", "outFields": OUT_FIELDS,
            "returnGeometry": "true", "outSR": "4326", "orderByFields": "OBJECTID ASC",
            "resultOffset": str(offset), "resultRecordCount": str(page_size), "f": "json"}


def fetch_controls(bbox, opener=urllib.request.urlopen, page_size=1000):
    result, offset = [], 0
    while True:
        query = urllib.parse.urlencode(build_query_params(bbox, offset, page_size))
        req = urllib.request.Request(f"{SERVICE}?{query}", headers={"User-Agent": "StreetScience-Lewistown-Control-Audit/1.0"})
        payload = None
        last_error = None
        for attempt in range(3):
            try:
                with opener(req, timeout=25) as response:
                    payload = json.loads(response.read().decode("utf-8"))
                break
            except (OSError, TimeoutError, urllib.error.URLError) as exc:
                last_error = exc
                if attempt < 2:
                    time.sleep(2 ** attempt)
        if payload is None:
            raise RuntimeError(f"NGS control service unavailable after 3 attempts: {last_error}")
        if "error" in payload:
            raise RuntimeError(f"NGS control service error: {payload['error']}")
        page = payload.get("features", [])
        result.extend(page)
        if len(page) < page_size or not page:
            break
        offset += len(page)
    return result


def normalize_features(features):
    controls = []
    for f in features:
        a, g = f.get("attributes") or {}, f.get("geometry") or {}
        lon, lat = g.get("x"), g.get("y")
        if lon is None or lat is None:
            try:
                lon, lat = float(a.get("DEC_LONG")), float(a.get("DEC_LAT"))
            except (TypeError, ValueError):
                continue
        try:
            lon, lat = float(lon), float(lat)
        except (TypeError, ValueError):
            continue
        controls.append({
            "object_id": a.get("OBJECTID"), "pid": a.get("PID"), "name": a.get("NAME"),
            "county": a.get("COUNTY"), "state": a.get("STATE"), "longitude": lon, "latitude": lat,
            "data_date": a.get("DATA_DATE"), "data_source": a.get("DATA_SRCE"),
            "position_datum": a.get("POS_DATUM"), "datum_tag": a.get("DATUM_TAG"),
            "position_source": a.get("POS_SRCE"), "position_order": a.get("POS_ORDER"),
            "position_check": a.get("POS_CHECK"), "elevation": a.get("ELEVATION"),
            "elevation_datum": a.get("ELEV_DATUM"), "elevation_source": a.get("ELEV_SRCE"),
            "elevation_order": a.get("ELEV_ORDER"), "elevation_check": a.get("ELEV_CHECK"),
            "stability": a.get("STABILITY"), "last_condition": a.get("LAST_COND")})
    return controls


def audit(candidate_path, output_path, opener=urllib.request.urlopen):
    candidate = json.loads(Path(candidate_path).read_text(encoding="utf-8"))
    bbox = candidate_bbox(candidate)
    query_error = None
    try:
        raw = fetch_controls(bbox, opener=opener)
        controls = normalize_features(raw)
    except Exception as exc:
        raw, controls = [], []
        query_error = str(exc)
    report = {"source": "PASDA NGS Pennsylvania Geodetic Control Monumentation Feature Layer",
              "service_url": SERVICE, "candidate": str(candidate_path), "candidate_bbox_wgs84": bbox,
              "raw_feature_count": len(raw), "usable_coordinate_count": len(controls), "controls": controls,
              "query_error": query_error,
              "alignment_verified": False, "runtime_integration_authorized": False,
              "scope_note": "Independent NGS control-source inventory only. Review each mark's position datum, source, order, check status, and recovery description before using it as a horizontal checkpoint. Inventory alone does not prove County road or orthophoto alignment. A service outage is recorded as unavailable evidence and does not stop unrelated terrain and renderer diagnostics."}
    out = Path(output_path)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in ("raw_feature_count", "usable_coordinate_count", "alignment_verified", "runtime_integration_authorized")}, indent=2))
    return report


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--candidate", default="build/lewistown_new_map_candidate.json")
    p.add_argument("--out", default="build/ngs_control_candidates.json")
    a = p.parse_args()
    audit(a.candidate, a.out)


if __name__ == "__main__":
    main()
