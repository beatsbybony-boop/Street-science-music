# Middle Road Speedway — clay track tiles

Four seamless 256×256 RGB source textures for the PSP dirt oval:
- `clay-packed-groove.png` — compacted, polished racing groove.
- `clay-loose-cushion.png` — lighter, rougher loose clay toward the cushion.
- `clay-damp-racing-line.png` — darker, slightly damp racing line.
- `clay-tire-scrub.png` — stronger repeated tire-scrub/rut variation.

## Use
These are source art assets, not yet assigned to a game material. Use repeat/wrap sampling and blend the packed groove into the preferred racing line, loose cushion toward the outer edge, and tire-scrub as a subtle variation layer. Keep contrast restrained at PSP viewing distance. Do not use the damp tile to imply standing water.

Generated deterministically by `tools/generate_clay_track_tiles.py`. The originals are 256×256 PNGs; create PSP-specific reduced/compressed versions in the asset build step.

Generation workflow: `.github/workflows/generate-clay-track-tiles.yml` builds the PNGs automatically on this branch.
