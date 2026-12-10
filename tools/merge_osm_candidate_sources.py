#!/usr/bin/env python3
"""Merge County GIS and OSM reference vectors without losing source attribution."""
import argparse, json
from pathlib import Path

def load(path):
    return json.loads(Path(path).read_text(encoding="utf-8"))

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--county-roads",required=True)
    ap.add_argument("--osm-roads",required=True)
    ap.add_argument("--county-hydro",required=True)
    ap.add_argument("--osm-hydro",required=True)
    ap.add_argument("--roads-out",required=True)
    ap.add_argument("--hydro-out",required=True)
    ap.add_argument("--audit-out",required=True)
    a=ap.parse_args()
    county=load(a.county_roads); osm=load(a.osm_roads)
    features=list(county.get("features",[]))+list(osm.get("features",[]))
    Path(a.roads_out).write_text(json.dumps({"type":"FeatureCollection","features":features},separators=(",",":"))+"\n")
    ch=load(a.county_hydro).get("layers",{})
    oh=load(a.osm_hydro).get("layers",{})
    merged={k:list(ch.get(k,[]))+list(oh.get(k,[])) for k in
            ("waterbody","active_rail","inactive_rail","rail_unknown","flowline")}
    Path(a.hydro_out).write_text(json.dumps({"source":"County GIS + OpenStreetMap","source_crs":"EPSG:3857","layers":merged},separators=(",",":"))+"\n")
    named=[f for f in osm.get("features",[]) if f.get("properties",{}).get("name")]
    names=sorted({f["properties"]["name"] for f in named})
    audit={
      "status":"merged_reference_sources_candidate_only",
      "county_road_features":len(county.get("features",[])),
      "osm_road_features":len(osm.get("features",[])),
      "osm_named_road_features":len(named),
      "unique_osm_street_names":names,
      "waterbody_features":len(merged["waterbody"]),
      "active_rail_features":len(merged["active_rail"]),
      "inactive_rail_features":len(merged["inactive_rail"]),
      "flowline_features":len(merged["flowline"]),
      "county_gis_remains_alignment_authority":True,
      "osm_license":"Open Database License (ODbL)",
      "osm_attribution":"© OpenStreetMap contributors",
      "runtime_map_modified":False,
      "limitations":["OSM geometry is supplemental and must be checked against County orthophoto",
                     "relation-only water polygons are not reconstructed",
                     "named-road list is reference metadata; in-game street-name signage is a later presentation task"]
    }
    Path(a.audit_out).write_text(json.dumps(audit,indent=2)+"\n")
    print(json.dumps(audit,indent=2))
if __name__=="__main__": main()
