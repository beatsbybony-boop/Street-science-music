#!/usr/bin/env python3
import importlib.util
from pathlib import Path
spec=importlib.util.spec_from_file_location("county_imagery",Path("tools/fetch_county_orthophoto.py"))
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
def test_guards():
    for bbox,size in [([0,1,0,2],512),([0,1,2,3],128)]:
        try:m.export_image(bbox,size)
        except ValueError:continue
        raise AssertionError("invalid export parameters accepted")
if __name__=="__main__":
    test_guards();print("PASS: County orthophoto export guards")
