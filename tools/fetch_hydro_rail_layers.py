#!/usr/bin/env python3
"""Fetch Pennsylvania Atlas water and railroad vectors around Lewistown."""
import argparse, json, urllib.parse, urllib.request
from pathlib import Path

ROOT="https://apps.pasda.psu.edu/arcgis/rest/services/PA_Atlas2011/MapServer"
LAYERS={"active_rail":10,"inactive_rail":11,"waterbody":22,"flowline":23}


def esri_geometry_to_geojson(geometry):
    """Convert ArcGIS REST geometry objects to GeoJSON geometry objects."""
    if not geometry:
        return None
    if "paths" in geometry:
        paths = geometry["paths"]
        if len(paths) == 1:
            return {"type": "LineString", "coordinates": paths[0]}
        return {"type": "MultiLineString", "coordinates": paths}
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


def query(layer_id, bbox):
    params={"where":"1=1",
            "geometry":json.dumps({"xmin":bbox[0],"ymin":bbox[1],"xmax":bbox[2],"ymax":bbox[3],"spatialReference":{"wkid":4269}}),
            "geometryType":"esriGeometryEnvelope","inSR":4269,"spatialRel":"esriSpatialRelIntersects",
            "outFields":"*","returnGeometry":"true","outSR":3857,"f":"json"}
    url=f"{ROOT}/{layer_id}/query?"+urllib.parse.urlencode(params)
    req=urllib.request.Request(url,headers={"User-Agent":"StreetSciencePSP-map-builder/1.0"})
    with urllib.request.urlopen(req,timeout=90) as response: data=json.loads(response.read().decode("utf-8"))
    if "error" in data: raise RuntimeError(data["error"])
    features=[]
    for item in data.get("features",[]):
        features.append({"type":"Feature","id":item.get("attributes",{}).get("OBJECTID"),
                         "geometry":esri_geometry_to_geojson(item.get("geometry")),
                         "properties":item.get("attributes",{})})
    missing=sum(1 for item in features if item["geometry"] is None)
    if features and missing == len(features):
        raise RuntimeError(f"Layer {layer_id} returned {len(features)} records but no usable geometries")
    return features


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--bbox",nargs=4,type=float,required=True,metavar=("XMIN","YMIN","XMAX","YMAX"),help="EPSG:4269 lon/lat envelope")
    p.add_argument("--out",default="build/lewistown_hydro_rail.json")
    a=p.parse_args()
    if a.bbox[0]>=a.bbox[2] or a.bbox[1]>=a.bbox[3]: p.error("bbox must have positive area")
    layers={name:query(layer,a.bbox) for name,layer in LAYERS.items()}
    result={"metadata":{"source":ROOT,"query_crs":"EPSG:4269","output_crs":"EPSG:3857","bbox":a.bbox,
                        "counts":{name:len(items) for name,items in layers.items()},
                        "geometry_counts":{name:sum(1 for item in items if item["geometry"]) for name,items in layers.items()},
                        "note":"PA Atlas 2011 layer vintage; use County imagery and field checks for current rail status."},
            "layers":layers}
    out=Path(a.out);out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(result,separators=(",",":"))+"\n",encoding="utf-8")
    print(json.dumps(result["metadata"],indent=2))
if __name__=="__main__":main()
