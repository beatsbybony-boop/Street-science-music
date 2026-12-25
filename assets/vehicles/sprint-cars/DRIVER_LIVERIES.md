# Driver-specific sprint-car liveries

This branch adds a reproducible, Pillow-only generator for the eight requested sprint-car paint atlases. It uses the actual UV rectangles documented in `assets/vehicles/sprint-cars/model/README.md`.

## Driver order used by the game

| Slot | File stem | Car |
|---:|---|---|
| 0 (player) | `mello-42` | #42 Kyle Petty Mello Yello tribute |
| 1 | `larson-57` | #57 Kyle Larson / Silva Motorsports |
| 2 | `macri-39m` | #39M Anthony Macri / J&S Classics |
| 3 | `dietrich-48` | #48 Danny Dietrich / Weikert's |
| 4 | `deitz-23` | #23 Chase Deitz / Mountain Ridge Metals |
| 5 | `day-14` | #14 Corey Day |
| 6 | `abreu-24` | #24 Rico Abreu / 2025 Kubota Genuine Parts |
| 7 | `gravel-2` | #2 David Gravel / Huset's Speedway |

## Generate the actual PNG and PSP C assets

From the repository root:

```sh
python3 tools/gen_sprint_tex.py
```

This first runs `tools/generate_driver_sprint_liveries.py`, creating eight 1024x1024 files under `assets/vehicles/sprint-cars/`, then packs them into `src/sprint_tex.c` at the 256x256 resolution used by the PSP build. Pillow is the only non-standard dependency; no Blender or online service is required.

## Render individual transparent sprites\n\nAfter generating the atlases, run:\n\n\`\`\`sh\npython3 tools/render_sprint_car_sprites.py\n\`\`\`\n\nThis uses the existing OBJ mesh and a small CPU triangle rasterizer (Pillow + numpy) to create eight separate transparent 640x640 PNGs in \`assets/vehicles/sprint-cars/sprites/\`. It uses the UV atlas for painted body panels and the OBJ/MTL material colours for the chassis, engine, driver, and wheels. It does not require Blender or a GPU.\n\n## Important visual limitation

These are driver-specific UV paint atlases, not finished photographic 3D renders. The sprint-car model's chassis, driver, engine, and wheels are untextured flat-colour geometry (as noted in the model README). A true transparent three-quarter-view sprite render still needs to be produced from the model and checked in-game. The atlas generator is the reproducible first stage and gives the existing model the requested numbers, team colours, and sponsor identifiers without replacing the model.
