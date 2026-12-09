import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("candidate_builder", ROOT / "tools/build_runtime_map_candidate_v2.py")
BUILDER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(BUILDER)


def grids():
    return [[0] * BUILDER.SIZE for _ in range(BUILDER.SIZE)]


def test_camera_prefers_clear_sidewalk_and_avoids_obstacles():
    building, water, rail, track, road, walk = (grids() for _ in range(6))
    # Block the closest nominal south tile and mark a slightly farther
    # unobstructed frontage cell as the preferred observation point.
    building[104][256] = 1
    walk[105][256] = 1
    x, y, sidewalk = BUILDER.choose_landmark_camera_tile(
        256.0, 100.0, building, water, rail, track, road, walk
    )
    ix, iy = int(x), int(y)
    assert sidewalk is True
    assert iy > 102
    assert not (building[iy][ix] or water[iy][ix] or rail[iy][ix] or track[iy][ix] or road[iy][ix])


def test_camera_falls_back_to_clear_ground_without_sidewalk():
    building, water, rail, track, road, walk = (grids() for _ in range(6))
    x, y, sidewalk = BUILDER.choose_landmark_camera_tile(
        256.0, 100.0, building, water, rail, track, road, walk
    )
    assert 101.5 <= y <= 107.5
    assert sidewalk is False
    assert not (building[int(y)][int(x)] or water[int(y)][int(x)] or rail[int(y)][int(x)] or track[int(y)][int(x)] or road[int(y)][int(x)])


def test_camera_fails_when_south_side_is_fully_blocked():
    building, water, rail, track, road, walk = (grids() for _ in range(6))
    for yy in range(101, 110):
        for xx in range(250, 263):
            building[yy][xx] = 1
    try:
        BUILDER.choose_landmark_camera_tile(
            256.0, 100.0, building, water, rail, track, road, walk
        )
    except ValueError as exc:
        assert "no unobstructed" in str(exc)
    else:
        raise AssertionError("blocked landmark camera search should fail explicitly")


def test_speedway_camera_is_outside_oval_and_faces_track():
    building, water, rail, track, road, walk = (grids() for _ in range(6))
    # Simulate the candidate's dirt oval ring around tile (152, 80).
    for yy in range(69, 92):
        for xx in range(134, 171):
            q = ((xx-152)/18.0)**2 + ((yy-80)/11.0)**2
            if 0.82 <= q <= 1.22:
                track[yy][xx] = 1
    x, y, sidewalk = BUILDER.choose_landmark_camera_tile(
        152.0, 80.0, building, water, rail, track, road, walk
    )
    assert 92.0 < y < 95.0, "Speedway preview camera must be just outside the oval's south edge so the track is visible"
    assert not track[int(y)][int(x)]
    assert sidewalk is False


if __name__ == "__main__":
    test_camera_prefers_clear_sidewalk_and_avoids_obstacles()
    test_camera_falls_back_to_clear_ground_without_sidewalk()
    test_camera_fails_when_south_side_is_fully_blocked()
    test_speedway_camera_is_outside_oval_and_faces_track()
    print("Candidate landmark camera tests passed.")
