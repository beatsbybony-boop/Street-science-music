#!/usr/bin/env python3
import importlib.util
from pathlib import Path

spec = importlib.util.spec_from_file_location("county_buildings", Path("tools/fetch_county_buildings.py"))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

def test_extent_guard():
    try:
        module.fetch([1, 2, 0, 3])
    except Exception:
        pass
    else:
        raise AssertionError("invalid extent should not be queried")

if __name__ == "__main__":
    test_extent_guard()
    print("PASS: County building fetch module imports")
