#!/usr/bin/env python3
"""Guard the fresh-map Speedway against legacy-map coordinate regressions."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "tools/build_runtime_map_candidate_v2.py").read_text(encoding="utf-8")

def main():
    assert "speedway=(40.0,376.0)" not in SOURCE
    assert "speedway=(float(spw_x),float(spw_y))" in SOURCE
    assert "County-mask-verified open area" in SOURCE
    assert "nearest_road(start" in SOURCE
    assert "speedway_extension" in SOURCE
    print("Fresh-map Speedway coordinate guard passed.")

if __name__ == "__main__":
    main()
