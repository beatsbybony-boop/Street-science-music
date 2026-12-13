#!/usr/bin/env python3
"""Guard the fresh-map scale declaration and default PSP build wiring."""
import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location(
    "runtime_candidate_v2", ROOT / "tools" / "build_runtime_map_candidate_v2.py"
)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def test_runtime_street_label_contract():
    names = ["", "MAIN STREET", "WATER STREET"]
    grid = [[0] * 256 for _ in range(256)]
    grid[128][127] = 1
    labels, raster = module.runtime_street_labels({"street_names": names, "street_grid": grid})
    assert labels[:3] == names
    assert len(labels) == 222
    assert raster[128][127] == 1
    assert sum(value != 0 for row in raster for value in row) == 1


def test_runtime_street_label_grid_rejects_unknown_name_id():
    grid = [[0] * 256 for _ in range(256)]
    grid[0][0] = 2
    try:
        module.runtime_street_labels({"street_names": ["", "MAIN"], "street_grid": grid})
    except ValueError as error:
        assert "unknown street name" in str(error)
    else:
        raise AssertionError("unknown street ID was accepted")


def main():
    assert module.world_scale_define() == "#define MAP_METRES_PER_TILE 9.765625000f"
    test_runtime_street_label_contract()
    test_runtime_street_label_grid_rejects_unknown_name_id()
    builder = (ROOT / "tools" / "build_runtime_map_candidate_v2.py").read_text()
    assert "{world_scale_define()}" in builder
    # Estimated candidate is accepted for gameplay/terrain; geodetic certification remains separate.
    assert '"runtime_integration_authorized":True' in builder
    assert '"preview_build_enabled":True' in builder
    assert '"production_promotion_authorized":True' in builder
    assert '"terrain_baking_authorized":True' in builder
    assert '"alignment_verified":False' in builder
    assert '"runtime_integration_gate":"estimated_game_scale_alignment_accepted_with_legacy_rollback"' in builder
    makefile = (ROOT / "Makefile").read_text()
    assert "ifeq ($(FRESH_MAP_CANDIDATE),1)" in makefile
    assert "build/map_data_candidate.o" in makefile
    assert "src/map_data.o" in makefile
    assert makefile.index("CFLAGS =") < makefile.index("CFLAGS += -DFRESH_MAP_CANDIDATE")
    # Generated 5 km map is the default when present; explicit legacy rollback remains.
    assert "FRESH_MAP_CANDIDATE ?= $(if $(filter 1,$(LEGACY_MAP)),0,$(if $(wildcard build/map_data_candidate.h),1,0))" in makefile
    assert "LEGACY_MAP=1" in makefile
    candidate_objects = "OBJS = src/main_psp.o src/game.o src/world.o src/model.o src/gfx_psp.o build/map_data_candidate.o"
    assert makefile.index(candidate_objects) < makefile.index("else\nOBJS = src/main_psp.o")
    world = (ROOT / "src" / "world.c").read_text()
    terrain_header_contract = "\n".join((
        "#ifdef FRESH_MAP_CANDIDATE",
        '#include "terrain_data_candidate.h"',
        "#else",
        '#include "terrain_data.h"',
        "#endif",
    ))
    assert terrain_header_contract in world
    assert "dem_sample" in world
    workflow = (ROOT / ".github" / "workflows" / "host-preview.yml").read_text()
    compile_line = next(line for line in workflow.splitlines() if "game_host_candidate" in line and line.strip().startswith("run: gcc"))
    assert "-DTS=9.765625f" not in compile_line
    assert "-DFRESH_MAP_CANDIDATE" in compile_line
    print("candidate scale and default PSP build contract passed")


if __name__ == "__main__":
    main()
