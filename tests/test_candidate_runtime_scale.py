#!/usr/bin/env python3
"""Guard the fresh-map scale declaration and opt-in PSP build wiring."""
import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location(
    "runtime_candidate_v2", ROOT / "tools" / "build_runtime_map_candidate_v2.py"
)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

def main():
    assert module.world_scale_define() == "#define MAP_METRES_PER_TILE 9.765625000f"
    builder = (ROOT / "tools" / "build_runtime_map_candidate_v2.py").read_text()
    assert "{world_scale_define()}" in builder
    makefile = (ROOT / "Makefile").read_text()
    assert "ifeq ($(FRESH_MAP_CANDIDATE),1)" in makefile
    assert "build/map_data_candidate.o" in makefile
    assert "src/map_data.o" in makefile
    assert makefile.index("CFLAGS =") < makefile.index("CFLAGS += -DFRESH_MAP_CANDIDATE")
    # Generated 5 km map becomes the normal build; legacy remains fallback.
    assert "FRESH_MAP_CANDIDATE ?= $(if $(wildcard build/map_data_candidate.h),1,0)" in makefile
    assert makefile.index("OBJS = src/main_psp.o src/game.o src/world.o src/model.o src/gfx_psp.o build/map_data_candidate.o") < makefile.index("else\nOBJS = src/main_psp.o")
    workflow = (ROOT / ".github" / "workflows" / "host-preview.yml").read_text()
    compile_line = next(line for line in workflow.splitlines() if "game_host_candidate" in line and line.strip().startswith("run: gcc"))
    assert "-DTS=9.765625f" not in compile_line
    assert "-DFRESH_MAP_CANDIDATE" in compile_line
    print("candidate scale and opt-in PSP build contract passed")

if __name__ == "__main__":
    main()
