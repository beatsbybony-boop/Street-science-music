# Fresh Lewistown runtime map rebuild

Status: rebuild direction approved by project owner on 2026-12-08. The existing 512x512 map remains preserved as a fallback while the replacement is developed.

## Primary visual target

Use the owner-supplied 2048x2048 aerial image as the visual morphology reference. The new map must reproduce the relative arrangement of:
- the Juniata River's broad bends and crossings in the southern half;
- the highway interchange west/northwest of the downtown grid;
- the compact downtown street grid north of the river;
- the rail and industrial corridor along the river;
- residential street grids extending north, northeast, east, and southwest;
- wooded slopes and agricultural fields around the developed area.

The image is oblique and has no scale, north arrow, or ground control. It is not a georeferenced raster and must not be used as a pixel-to-world transform.

## Source-of-truth hierarchy

1. Mifflin County GIS road centerlines for real street geometry and names.
2. County GIS imagery / orthographic aerial imagery and identifiable intersections for visual checking.
3. County/USGS/PASDA elevation products for terrain after map bounds and transform are independently checked.
4. The supplied oblique aerial for broad layout, river morphology, development density, and visual acceptance.

## New map architecture

- Build a fresh map dataset rather than warping the legacy 512x512 tile raster.
- Choose a documented projected CRS and explicit map extent covering the complete visible town layout.
- Store the geographic origin, orientation, metres-per-tile, and bounds in a machine-readable manifest.
- Generate roads and intersections from the County source; keep road names and source IDs attached to features.
- Generate a connected driving graph from the new road network and validate all edges against road geometry.
- Rebuild the river/water mask, rail corridor, building footprints, parks, fields, and wooded areas as separate layers.
- Add terrain only after independent check points pass; do not use image shading as elevation data.
- Keep Middle Road Speedway as a clearly marked gameplay extension, not as a claim that it appears in the aerial's real-world coverage.

## Runtime integration safeguards

Do not replace src/map_data.c, change TS, or alter player/vehicle/camera tuning until the candidate map has:
- a verified scale and geographic extent;
- a road graph that passes connectivity and on-road checks;
- a visual preview compared with the supplied aerial and orthographic GIS imagery;
- a successful host renderer smoke test;
- a successful PSP build.

The legacy map stays available until the new map passes those checks. No unverified georeference or guessed elevation is allowed into the PSP runtime.
