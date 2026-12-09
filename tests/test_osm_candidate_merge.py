#!/usr/bin/env python3
"""Regression test for preserving OSM reference geometry and attribution."""
import json, subprocess, sys, tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def write(path, value):
    path.write_text(json.dumps(value),encoding="utf-8")

def main():
    with tempfile.TemporaryDirectory() as td:
        d=Path(td)
        county_roads={"type":"FeatureCollection","features":[
            {"type":"Feature","properties":{"name":"County Road"},"geometry":{"type":"LineString","coordinates":[[0,0],[1,1]]}}]}
        osm_roads={"type":"FeatureCollection","features":[
            {"type":"Feature","properties":{"name":"Main Street","source":"OpenStreetMap"},"geometry":{"type":"LineString","coordinates":[[1,1],[2,2]]}},
            {"type":"Feature","properties":{"highway":"residential"},"geometry":{"type":"LineString","coordinates":[[2,2],[3,3]]}}]}
        county_hydro={"layers":{"waterbody":[],"active_rail":[],"inactive_rail":[],"flowline":[]}}
        osm_hydro={"layers":{"waterbody":[{"geometry":{"type":"Polygon","coordinates":[]}}],
                             "active_rail":[{"geometry":{"type":"LineString","coordinates":[]}}],
                             "inactive_rail":[],"flowline":[{"geometry":{"type":"LineString","coordinates":[]}}]}}
        for name,obj in (("county_roads.json",county_roads),("osm_roads.json",osm_roads),
                         ("county_hydro.json",county_hydro),("osm_hydro.json",osm_hydro)):
            write(d/name,obj)
        cmd=[sys.executable,str(ROOT/"tools/merge_osm_candidate_sources.py"),
             "--county-roads",str(d/"county_roads.json"),"--osm-roads",str(d/"osm_roads.json"),
             "--county-hydro",str(d/"county_hydro.json"),"--osm-hydro",str(d/"osm_hydro.json"),
             "--roads-out",str(d/"roads.json"),"--hydro-out",str(d/"hydro.json"),
             "--audit-out",str(d/"audit.json")]
        subprocess.run(cmd,check=True,capture_output=True,text=True)
        roads=json.loads((d/"roads.json").read_text())
        hydro=json.loads((d/"hydro.json").read_text())
        audit=json.loads((d/"audit.json").read_text())
        assert len(roads["features"])==3
        assert audit["osm_named_road_features"]==1
        assert audit["unique_osm_street_names"]==["Main Street"]
        assert len(hydro["layers"]["active_rail"])==1
        assert len(hydro["layers"]["flowline"])==1
        assert audit["runtime_map_modified"] is False
        assert "ODbL" in audit["osm_license"]
    print("OSM merge regression passed")

if __name__=="__main__": main()
