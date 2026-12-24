# Sprint-car model and UV layout

The same model the game builds (`src/sprint.c`), exported with `sh tools/export_sprint.sh`.

- `sprint-car.obj` / `sprint-car.mtl`: metres, +Y up, +Z forward, the car's right side is -X. Only the object `painted_panels` has UVs.
- `sprint-car-uv-layout.png`: 1024x1024 transparent wireframe of the UVs.
- `sprint-car-uv-guide.png`: the same wireframe, labelled, over the red-white livery.
- `sprint-car-preview.png`: the model wearing the No. 57 livery.

## Painting a new livery
Make a 1024x1024 PNG named `../livery-<name>.png` with these areas (x0, y0 - x1, y1, origin top left):

| Area | Pixels | Notes |
|---|---|---|
| Top wing | 480,34 - 990,460 | top of the image is the front of the car |
| Front wing | 40,60 - 460,200 | |
| Wing sideboards | 34,600 - 490,850 | both sides share it |
| Cockpit sides (also tail back) | 526,526 - 990,990 | main number |
| Hood, nose and tail tank | 532,660 - 656,900 | stripes or colour only; reused on many faces |

Chassis, engine, driver and wheels are flat colours with no UVs. The game shrinks liveries to 256x256.
To use a new one in the game, add its name to `tools/gen_sprint_tex.py` and run it.
