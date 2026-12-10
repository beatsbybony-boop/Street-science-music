#!/usr/bin/env python3
"""Fetch Pennsylvania Atlas water and railroad vectors around Lewistown."""
import argparse, json, time, urllib.error, urllib.parse, urllib.request
from pathlib import Path

ROOT="https://maps.pasda.psu.edu/ArcGIS/rest/services/PA_Atlas2011/MapServer"
LAYERS={"active_rail":10,"inactive_rail":11,"waterbody":22,"flowline":23}


def esri_geometry_to_geojson(geometry):
    """Normalize ArcGIS REST or GeoJSON geometry objects."""
    if not geometry:
        return None
    # ArcGIS can return GeoJSON directly when f=geojson is requested.
    if geometry.get("type") in ("LineString", "MultiLineString", "Polygon", "MultiPolygon", "Point"):
        return geometry
    if "paths" in geometry or "curvePaths" in geometry:
        # ArcGIS may return true curves; request densified paths below and
        # retain a defensive endpoint fallback for curvePaths responses.
        paths = geometry.get("paths") or geometry.get("curvePaths") or []
        linear_paths = []
        for path in paths:
            points = []
            for segment in path:
                if isinstance(segment, (list, tuple)) and len(segment) >= 2 and all(
                    isinstance(value, (int, float)) for value in segment[:2]
                ):
                    points.append(segment)
                elif isinstance(segment, dict):
                    for key in ("c", "a", "b"):
                        value = segment.get(key)
                        if isinstance(value, list):
                            candidates = value if value and isinstance(value[0], list) else [value]
                            for candidate in candidates:
                                if len(candidate) >= 2 and all(isinstance(v, (int, float)) for v in candidate[:2]):
                                    points.append(candidate)
            if len(points) >= 2:
                linear_paths.append(points)
        if not linear_paths:
            return None
        if len(linear_paths) == 1:
            return {"type": "LineString", "coordinates": linear_paths[0]}
        return {"type": "MultiLineString", "coordinates": linear_paths}
    if "rings" in geometry:
        rings = geometry["rings"]
        if not rings:
            return None
        # ArcGIS polygon rings are already ordered with exterior rings clockwise
        # and holes counter-clockwise. Keep ring groupings intact for the
        # downstream rasterizer, which currently fills exterior rings only.
        return {"type": "Polygon", "coordinates": rings}
    if "x" in geometry and "y" in geometry:
        return {"type": "Point", "coordinates": [geometry["x"], geometry["y"]]}
    return None


def query(layer_id, bbox, service_root=ROOT, input_wkid=4269):
    params={"where":"1=1",
            "geometry":json.dumps({"xmin":bbox[0],"ymin":bbox[1],"xmax":bbox[2],"ymax":bbox[3],"spatialReference":{"wkid":input_wkid}}),
            "geometryType":"esriGeometryEnvelope","inSR":input_wkid,"spatialRel":"esriSpatialRelIntersects",
            "outFields":"*","returnGeometry":"true","returnTrueCurves":"false","outSR":3857,"f":"json"}
    url=f"{service_root}/{layer_id}/query?"+urllib.parse.urlencode(params)
    req=urllib.request.Request(url,headers={"User-Agent":"StreetSciencePSP-map-builder/1.0"})
    # PASDA's public ArcGIS service occasionally returns transient HTTP 5xx
    # responses. Retry those failures with bounded backoff; fail loudly on
    # persistent errors rather than silently emitting incomplete map layers.
    for attempt in range(5):
        try:
            with urllib.request.urlopen(req,timeout=90) as response:
                data=json.loads(response.read().decode("utf-8"))
            break
        except urllib.error.HTTPError as exc:
            if exc.code not in (429, 500, 502, 503, 504) or attempt == 4:
                raise
            time.sleep(2 ** attempt)
        except (urllib.error.URLError, TimeoutError):
            if attempt == 4:
                raise
            time.sleep(2 ** attempt)
    if "error" in data: raise RuntimeError(data["error"])
    # Some PASDA layer replicas return feature attributes for f=geojson but
    # omit geometry. A second full-extent query can reproduce the same partial
    # response, so retry only the missing OBJECTIDs in small batches.
    raw_features = data.get("features", [])
    missing_ids = []
    for item in raw_features:
        if item.get("geometry"):
            continue
        props = item.get("properties") or item.get("attributes") or {}
        oid = item.get("id", props.get("OBJECTID"))
        if oid is not None:
            missing_ids.append(str(oid))
    for offset in range(0, len(missing_ids), 10):
        batch = missing_ids[offset:offset + 10]
        fallback_params = {
            "objectIds": ",".join(batch),
            "outFields": "*",
            "returnGeometry": "true",
            "returnTrueCurves": "false",
            "outSR": 3857,
            "f": "json",
        }
        fallback_url = f"{service_root}/{layer_id}/query?" + urllib.parse.urlencode(fallback_params)
        fallback_req = urllib.request.Request(
            fallback_url, headers={"User-Agent": "StreetSciencePSP-map-builder/1.0"}
        )
        try:
            with urllib.request.urlopen(fallback_req, timeout=90) as response:
                fallback_data = json.loads(response.read().decode("utf-8"))
            if "error" in fallback_data:
                continue
            fallback_by_id = {}
            for fallback_item in fallback_data.get("features", []):
                attrs = fallback_item.get("attributes") or fallback_item.get("properties") or {}
                oid = fallback_item.get("id", attrs.get("OBJECTID"))
                geometry = fallback_item.get("geometry")
                if oid is not None and geometry:
                    fallback_by_id[str(oid)] = geometry
            for item in raw_features:
                if item.get("geometry"):
                    continue
                props = item.get("properties") or item.get("attributes") or {}
                oid = item.get("id", props.get("OBJECTID"))
                fallback_geometry = fallback_by_id.get(str(oid))
                if fallback_geometry:
                    item["geometry"] = fallback_geometry
        except (urllib.error.URLError, TimeoutError, json.JSONDecodeError):
            # Keep missing geometry explicit; later batches can still recover.
            continue
    features=[]
    for item in raw_features:
        # `f=geojson` returns GeoJSON Feature objects (`properties`), while
        # ArcGIS JSON uses `attributes`. Accept both response shapes.
        properties=item.get("properties")
        if properties is None:
            properties=item.get("attributes",{})
        object_id=item.get("id")
        if object_id is None and isinstance(properties,dict):
            object_id=properties.get("OBJECTID")
        features.append({"type":"Feature","id":object_id,
                         "geometry":esri_geometry_to_geojson(item.get("geometry")),
                         "properties":properties or {}})
    # Preserve attributes even if this service replica omits geometries.
    # The candidate builder ignores null geometry safely; metadata records the
    # gap so the map is never presented as having complete hydro/rail coverage.
    return features


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--bbox",nargs=4,type=float,required=True,metavar=("XMIN","YMIN","XMAX","YMAX"),help="EPSG:4269 lon/lat envelope")
    p.add_argument("--out",default="build/lewistown_hydro_rail.json")
    a=p.parse_args()
    if a.bbox[0]>=a.bbox[2] or a.bbox[1]>=a.bbox[3]: p.error("bbox must have positive area")
    layers={name:query(layer,a.bbox) for name,layer in LAYERS.items()}
    provenance={name:"PA Atlas 2011" for name in LAYERS}
    # Use current official services when the legacy atlas is absent or returns
    # records without geometry. Both fallbacks return ArcGIS JSON coordinates.
    if not any(feature.get("geometry") for feature in layers["active_rail"] + layers["inactive_rail"]):
        rail_root="https://apps.pasda.psu.edu/arcgis/rest/services/pasda/PennDOT/MapServer"
        rail=query(22,a.bbox,rail_root,4269)
        for feature in rail:
            props=feature.setdefault("properties",{})
            props["source"]="PennDOT Pa Rail Lines 2026_07"
            props["operational_status"]="unknown"
        layers["rail_unknown"]=rail
        provenance["rail_unknown"]="PennDOT Pa Rail Lines 2026_07"
    if not any(feature.get("geometry") for feature in layers["flowline"]):
        hydro_root="https://gis.dep.pa.gov/depgisprd/rest/services/DepBaseLayers/NHD_DEP_STREAMS/MapServer"
        streams=query(0,a.bbox,hydro_root,4326)
        for feature in streams:
            feature.setdefault("properties",{})["source"]="Pennsylvania DEP NHD Streams"
        layers["flowline"]=streams
        provenance["flowline"]="Pennsylvania DEP NHD Streams"
    result={"metadata":{"source":ROOT,"fallback_sources":provenance,"query_crs":"EPSG:4269; DEP stream fallback EPSG:4326","output_crs":"EPSG:3857","bbox":a.bbox,
                        "counts":{name:len(items) for name,items in layers.items()},
                        "geometry_counts":{name:sum(1 for item in items if item.get("geometry")) for name,items in layers.items()},
                        "missing_geometry_counts":{name:sum(1 for item in items if not item.get("geometry")) for name,items in layers.items()},
                        "note":"PennDOT fallback rail status is unknown; do not label active/inactive without verification."},
            "layers":layers}
    out=Path(a.out);out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(result,separators=(",",":"))+"\n",encoding="utf-8")
    print(json.dumps(result["metadata"],indent=2))
if __name__=="__main__":main()
