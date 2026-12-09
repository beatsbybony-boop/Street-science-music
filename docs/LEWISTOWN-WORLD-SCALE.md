# Lewistown real-world map scale contract

Status: **provisional 5 km map is now the default PSP CI build on `chatgpt-psp-dev`; legacy map source remains available as rollback**

## User requirement

The playable world must cover the same geographic footprint as the real-world reference map: a 5,000 m x 5,000 m square centered on Monument Square in Lewistown. Do not retain the old 1,228.8 m runtime footprint as the final playable area.

## Fixed map grid, expanded geographic footprint

Keep the existing PSP-friendly 512 x 512 tile arrays. Their geographic meaning changes:

- Geographic extent: 5,000 m x 5,000 m.
- Tile grid: 512 x 512.
- Geographic spacing: 5,000 / 512 = 9.765625 m per tile.
- Projection: EPSG:32618, north-up, +X east, row 0 north.
- Anchor: Monument Square, WGS84 (-77.57488, 40.59761).
- The legacy source map still uses 2.4 units/tile and remains available as a rollback. The default PSP CI artifact now compiles the generated 5 km candidate with `FRESH_MAP_CANDIDATE=1`.

The runtime world coordinate system should use metres. Set the map tile spacing to 9.765625 world units and the terrain map span to 5,000 world units when the new map data is integrated. Keep the 512 x 512 arrays to avoid increasing the PSP map-grid memory footprint.

## Gameplay scale

Because world coordinates are metres, do not multiply car, pedestrian, building-height, tree, or camera dimensions by the 4.069 conversion ratio. Their existing metre-like dimensions and speeds should remain real-world sized unless in-game tests reveal a specific gameplay tuning issue. Recheck vehicle steering, collision radii, traffic spacing, camera follow distance, pedestrian spawn distances, and landmark interaction radii after changing tile spacing.

## Data-resolution caveat

A 512 x 512 grid over 5 km means each cell represents about 9.77 m. This is a deliberate PSP memory/performance trade-off, not survey-grade detail. Road centerlines and building footprints must be rasterized consistently to this grid; thin roads may need a carefully controlled road-class width, and detailed landmark/building geometry can be added as local overlays without changing the overall geographic footprint.

## Integration safety gates

1. Preserve the current runtime map and terrain as a fallback until the new candidate is complete.
2. Generate the new 512 x 512 map layers and a connected vehicle route graph from the aligned County GIS sources. Do not invent missing rail, stream, or water geometry.
3. Set runtime tile spacing and terrain span from the same documented 5 km extent; never mix the old 2.4-unit spacing with the new geographic map.
4. Verify Monument Square and the other surveyed landmarks against the orthophoto, check map edges and road connectivity, and inspect the full terrain in host preview.
5. Build the PSP ELF and test driving, collisions, camera, traffic, pedestrian scale, and landmark access before accepting the new runtime map.

## Current status

- The isolated County road/building candidate is aligned against the County orthophoto.
- The isolated LiDAR terrain candidate covers the full 5 km extent and has 129 x 129 valid samples.
- The legacy `src/map_data.c` source remains unchanged as a rollback; the default PSP CI EBOOT is built from the 5 km candidate dataset.
- Runtime map data, tile spacing, terrain span, and gameplay behavior have not been changed by this scale decision.
