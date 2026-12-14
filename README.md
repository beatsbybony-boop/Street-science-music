# Street Science PSP - true Lewistown
The town is built from real data: every building from its Mifflin County GIS footprint, streets, rail and water from OpenStreetMap
(c) OpenStreetMap contributors (ODbL), roof colours and paved/grass ground from USDA NAIP 2022 aerial imagery.

Regenerate the map: fetch the data (branch claude/true-lewistown-data does it), gunzip it, then `python3 tools/gen_vector_map.py DATA_DIR`.
After editing `src/world_vec.body.inc`, run `python3 tools/assemble_world.py`.
Build: `make` with pspdev. Install: copy `EBOOT.PBP` to `PSP/GAME/StreetSciencePSP/`, or open it in PPSSPP.

Controls: left stick move, X sprint / accelerate, Square punch / brake, Circle handbrake, Triangle enter-exit car / deal, L/R camera.
