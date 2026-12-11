#!/usr/bin/env python3
"""Regression tests for keeping mapped streams distinct from waterbody tiles."""
import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "build_runtime_map_candidate_v2",
    ROOT / "tools" / "build_runtime_map_candidate_v2.py",
)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


def test_flowlines_do_not_become_full_water_tiles():
    water = [[0] * MODULE.SIZE for _ in range(MODULE.SIZE)]
    streams = [[0] * MODULE.SIZE for _ in range(MODULE.SIZE)]
    water[10][11] = 1
    streams[20][21] = 1
    result_water, result_streams = MODULE.hydro_grids({
        "water_grid": water,
        "stream_grid": streams,
    })
    assert result_water is water
    assert result_streams is streams
    assert result_water[10][11] == 1
    assert result_water[20][21] == 0
    assert result_streams[20][21] == 1


def test_missing_stream_layer_defaults_to_empty():
    water = [[0] * MODULE.SIZE for _ in range(MODULE.SIZE)]
    result_water, result_streams = MODULE.hydro_grids({"water_grid": water})
    assert result_water is water
    assert sum(map(sum, result_streams)) == 0


def test_invalid_hydro_raster_is_rejected():
    try:
        MODULE.hydro_grids({"water_grid": [[0]], "stream_grid": [[0]]})
    except ValueError as exc:
        assert "512x512" in str(exc)
    else:
        raise AssertionError("invalid hydro raster dimensions were accepted")


if __name__ == "__main__":
    test_flowlines_do_not_become_full_water_tiles()
    test_missing_stream_layer_defaults_to_empty()
    test_invalid_hydro_raster_is_rejected()
    print("hydro layer separation tests passed")
