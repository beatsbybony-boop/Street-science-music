#!/usr/bin/env python3
import importlib.util
from pathlib import Path
spec=importlib.util.spec_from_file_location("hydro_rail",Path("tools/fetch_hydro_rail_layers.py"))
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
def test_layers():
    assert m.LAYERS=={"active_rail":10,"inactive_rail":11,"waterbody":22,"flowline":23}

def test_curve_path_geometry():
    converted=m.esri_geometry_to_geojson({"curvePaths":[[
        [-8635000.0,4951000.0],
        {"c":[[-8634900.0,4951100.0],[-8634800.0,4951200.0]]},
        [-8634700.0,4951300.0]
    ]]})
    assert converted["type"]=="LineString"
    assert len(converted["coordinates"])==4

def test_empty_curve_path_is_rejected():
    assert m.esri_geometry_to_geojson({"curvePaths":[[{"a":[[1,2],[3,4]]}]]}) is None

def test_geojson_feature_shape_is_preserved(monkeypatch):
    class Response:
        def __enter__(self): return self
        def __exit__(self,*args): pass
        def read(self):
            import json
            return json.dumps({"features":[{
                "type":"Feature","id":42,
                "geometry":{"type":"LineString","coordinates":[[1,2],[3,4]]},
                "properties":{"OBJECTID":42,"NAME":"Test rail"}
            }]}).encode()
    monkeypatch.setattr(m.urllib.request,"urlopen",lambda *args,**kwargs:Response())
    features=m.query(10,[-77.6,40.5,-77.5,40.6])
    assert len(features)==1
    assert features[0]["id"]==42
    assert features[0]["properties"]["NAME"]=="Test rail"
    assert features[0]["geometry"]["type"]=="LineString"
    assert len(features[0]["geometry"]["coordinates"])==2

if __name__=="__main__":
    test_layers()
    test_curve_path_geometry()
    test_empty_curve_path_is_rejected()
    test_geojson_feature_shape_is_preserved(type("MonkeyPatch",(),{"setattr":staticmethod(setattr)})())
    print("PASS: hydro/rail layer catalog, curve geometry, and GeoJSON feature parsing")
