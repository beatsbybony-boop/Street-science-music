#!/usr/bin/env bash
# Build the host harness from the active game sources and run the host checks.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p artifacts
gcc -O2 -DHOSTDBG -Isrc \
  src/main_host.c src/game.c src/world_vec.c src/model.c src/gfx_host.c src/map_vec_data.c src/bld_class.c src/bony_tex.c src/npc_tex.c src/photo_tex.c src/bld_height.c src/bld_sign.c src/clay_tex.c src/found_tex.c src/sprint_tex.c src/sprint.c src/cine.c src/cine_mouse.c src/cine_bony.c src/cine_bonylo.c src/cine_dutch.c src/audio.c \
  -lm -o game_host
python3 tools/validate_vector_map.py
./game_host tests/traffic-smoke.script
./game_host tests/host-smoke.script
echo "PASS: host build and smoke checks"
