#!/bin/sh
# Re-export the sprint car model and its UV layout into assets/vehicles/sprint-cars/model
set -e
mkdir -p assets/vehicles/sprint-cars/model
gcc -O2 -w -Isrc tools/export_sprint.c src/sprint.c src/model.c src/gfx_host.c -lm -o /tmp/export_sprint
/tmp/export_sprint
python3 tools/sprint_uv_layout.py
