import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("candidate_builder", ROOT / "tools/build_runtime_map_candidate_v2.py")
BUILDER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(BUILDER)

def grid():
    return [[0] * BUILDER.SIZE for _ in range(BUILDER.SIZE)]

def test_frontage_walk_is_only_between_building_and_road():
    road, building, water, rail, track = (grid() for _ in range(5))
    road[100][100] = 1
    building[100][102] = 1
    walk = BUILDER.build_frontage_walk_grid(road, building, water, rail, track)
    assert walk[100][101] == 1
    # No side or rear apron: those cells are not between a building and road.
    assert walk[99][102] == 0
    assert walk[100][103] == 0
    assert walk[101][102] == 0
    assert walk[99][101] == 0
    assert walk[100][100] == 0
    assert walk[100][102] == 0

def test_frontage_walk_never_covers_obstacles_or_isolated_buildings():
    road, building, water, rail, track = (grid() for _ in range(5))
    road[120][120] = 1
    building[120][122] = 1
    water[120][121] = 1
    walk = BUILDER.build_frontage_walk_grid(road, building, water, rail, track)
    assert walk[120][121] == 0
    # A building with no road immediately beyond its frontage cell gets no apron.
    building[200][200] = 1
    walk = BUILDER.build_frontage_walk_grid(road, building, water, rail, track)
    assert walk[200][199] == 0

def test_frontage_walk_never_covers_water_rail_or_speedway():
    road, building, water, rail, track = (grid() for _ in range(5))
    road[120][120] = 1
    building[120][122] = 1
    rail[120][121] = 1
    track[121][122] = 1
    walk = BUILDER.build_frontage_walk_grid(road, building, water, rail, track)
    assert walk[120][121] == 0
    assert walk[121][122] == 0

if __name__ == "__main__":
    test_frontage_walk_is_only_between_building_and_road()
    test_frontage_walk_never_covers_obstacles_or_isolated_buildings()
    test_frontage_walk_never_covers_water_rail_or_speedway()
    print("Candidate frontage sidewalk tests passed.")
