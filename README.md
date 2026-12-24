# Street Science PSP - true Lewistown
The town is built from real data: every building from its Mifflin County GIS footprint, streets, rail and water from OpenStreetMap
(c) OpenStreetMap contributors (ODbL), roof colours and paved/grass ground from USDA NAIP 2022 aerial imagery.

## Build
PSP: `make` with pspdev. Install: copy `EBOOT.PBP` to `PSP/GAME/StreetSciencePSP/`, or open it in PPSSPP.

Host checks: `bash tools/host_check.sh` builds the host harness, validates the vector map, and runs the traffic and gameplay smoke scripts. Screenshots go to `artifacts/`.
Map validator: `python3 tools/validate_vector_map.py`.

Regenerate the map: fetch the data (branch `claude/true-lewistown-data` does it), gunzip it, then `python3 tools/gen_vector_map.py DATA_DIR`.
After editing `tools/world_vec.head.inc`, `tools/world_vec.body.inc` or `tools/world_vec.tail.inc`, run `python3 tools/assemble_world.py` to regenerate `src/world_vec.c`.

## Controls
Controls follow GTA: Liberty City Stories (PSP). On foot: X sprint, Square jump, Circle attack, Triangle enter car, R aim, L camera, D-pad left/right weapons. Driving: X gas, Square brake, R handbrake, D-pad down horn. Start pause (lists them all).
