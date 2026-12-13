#!/usr/bin/env python3
import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("naip_imagery", ROOT / "tools" / "fetch_naip_2022_orthophoto.py")
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)


def test_guards():
    for bbox, size in [([0, 1, 0, 2], 512), ([0, 1, 2, 3], 128), ([0, 1, 2, 3], 5000)]:
        try:
            m.export_image(bbox, size)
        except ValueError:
            continue
        raise AssertionError("invalid NAIP export parameters accepted")


if __name__ == "__main__":
    test_guards()
    print("PASS: independent NAIP imagery export guards")
