#!/usr/bin/env python3
import importlib.util
from pathlib import Path

spec = importlib.util.spec_from_file_location("new_map", Path("tools/build_new_map_candidate.py"))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

def test_raster_line():
    grid = [[0] * module.SIZE for _ in range(module.SIZE)]
    module.rasterize_segment(grid, (10, 10), (20, 10))
    assert sum(grid[10]) >= 11

def test_road_centerline_default_is_single_cell_wide():
    grid = [[0] * module.SIZE for _ in range(module.SIZE)]
    module.rasterize_segment(grid, (10, 10), (20, 10))
    assert sum(sum(row) for row in grid) == 11
    assert sum(grid[9]) == 0 and sum(grid[11]) == 0

def test_polygon_raster():
    grid = [[0] * module.SIZE for _ in range(module.SIZE)]
    # Identity-like transformer and origin; a 10x10 tile square.
    class Identity:
        def transform(self, x, y):
            return x, y
    module.rasterize_ring(grid, [[0,0],[100,0],[100,100],[0,100],[0,0]], Identity(), (2500,2500))
    assert sum(sum(row) for row in grid) > 0

def test_polygon_holes_are_preserved():
    grid = [[0] * module.SIZE for _ in range(module.SIZE)]
    class Identity:
        def transform(self, x, y):
            return x, y
    exterior = [[0,0],[200,0],[200,200],[0,200],[0,0]]
    courtyard = [[60,60],[140,60],[140,140],[60,140],[60,60]]
    module.rasterize_polygon(grid, [exterior, courtyard], Identity(), (2500,2500))
    assert grid[256][256] == 1
    assert grid[246][266] == 0

def test_candidate_world_scale_define():
    assert module.world_scale_define() == "#define MAP_METRES_PER_TILE 9.765625000f"

def test_bounds_and_scale():
    assert module.SIZE == 512
    assert abs(module.METRES_PER_TILE - 9.765625) < 1e-9
    assert module.RADIUS_M == 2500.0


def test_county_feat_name_fallback_and_direction_fields():
    assert module.road_label({"feat_name": "MAIN", "prefix": "N", "dir_suffix": "W"}) == "N MAIN W"
    assert module.road_label({"feat_name": "WATER", "postdir": "E"}) == "WATER E"
    assert module.road_label({"name": "Main Street", "feat_name": "MAIN"}) == "Main Street"
    assert module.road_label({"feat_name": " "}) == ""


def test_common_county_street_name_aliases():
    assert module.road_label({"ST_NAME": "Market", "ST_PRE_DIR": "N"}) == "N Market"
    assert module.road_label({"FULLNAME": "South Main Street"}) == "South Main Street"
    assert module.road_label({"ROAD_NAME": "Water Street"}) == "Water Street"

def test_hydro_geometry_gaps_are_reported_not_hidden():
    from pyproj import Transformer
    project = Transformer.from_crs("EPSG:4326", "EPSG:3857", always_xy=True)
    line = [project.transform(-77.575, 40.597), project.transform(-77.574, 40.597)]
    source = {"features": [{
        "type": "Feature", "properties": {"feat_name": "MAIN", "feat_type": "DR"},
        "geometry": {"type": "LineString", "coordinates": line}
    }]}
    hydro = {"layers": {
        "waterbody": [],
        "active_rail": [{"geometry": None}, {"geometry": {"type": "LineString", "coordinates": line}}],
        "inactive_rail": [],
        "flowline": [{"geometry": None}]
    }}
    result = module.build(source, (-77.57488, 40.59761), hydro_rail=hydro)
    meta = result["metadata"]
    assert meta["hydro_source_feature_counts"]["active_rail"] == 2
    assert meta["hydro_features_with_geometry"]["active_rail"] == 1
    assert meta["hydro_features_missing_geometry"]["active_rail"] == 1
    assert meta["hydro_features_missing_geometry"]["flowline"] == 1
    assert any("active_rail: 1 of 2 source features lack geometry" in item for item in meta["limitations"])


def test_county_named_roads_populate_runtime_street_grid():
    from pyproj import Transformer
    project = Transformer.from_crs("EPSG:4326", "EPSG:3857", always_xy=True)
    line = [project.transform(-77.575, 40.597), project.transform(-77.574, 40.597)]
    source = {"features": [{
        "type": "Feature",
        "properties": {"feat_name": "MAIN", "feat_type": "DR"},
        "geometry": {"type": "LineString", "coordinates": line}
    }]}
    result = module.build(source, (-77.57488, 40.59761))
    assert result["street_names"] == ["MAIN"]
    assert sum(sum(row) for row in result["street_grid"]) > 0


if __name__ == "__main__":
    test_raster_line()
    test_road_centerline_default_is_single_cell_wide()
    test_polygon_raster()
    test_polygon_holes_are_preserved()
    test_bounds_and_scale()
    test_candidate_world_scale_define()
    test_county_feat_name_fallback_and_direction_fields()
    test_common_county_street_name_aliases()
    test_hydro_geometry_gaps_are_reported_not_hidden()
    test_county_named_roads_populate_runtime_street_grid()
    print("PASS: fresh-map candidate raster tests")
