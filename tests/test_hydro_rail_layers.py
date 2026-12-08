#!/usr/bin/env python3
import importlib.util
from pathlib import Path
spec=importlib.util.spec_from_file_location("hydro_rail",Path("tools/fetch_hydro_rail_layers.py"))
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
def test_layers():
    assert m.LAYERS=={"active_rail":10,"inactive_rail":11,"waterbody":22,"flowline":23}
if __name__=="__main__":
    test_layers();print("PASS: hydro/rail layer catalog")
