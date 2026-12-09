# Lewistown fresh-map alignment QA

Status: **County-source alignment visually reviewed; candidate remains isolated from runtime map; independent landmark/terrain acceptance is still pending**

Current candidate specification is maintained on branch `chatgpt-psp-dev`. The manifest explicitly records `alignment_verified: false` and blocks runtime integration pending independent landmark and terrain validation.

## Coordinate model

- Anchor: Monument Square, WGS84 `(-77.57488, 40.59761)`.
- Projection: EPSG:32618 (UTM zone 18N).
- Extent: 5,000 m x 5,000 m, centered on Monument Square.
- Raster: 512 x 512, north-up, +X east, row 0 north.
- Scale: 9.765625 metres per map cell.

## Source and checks

- County road centerlines: 764 fetched features; 756 contain in-extent road segments.
- County building footprints: 8,068 fetched and rasterized features.
- Orthophoto: 2,048 x 2,048 County image export for the same documented EPSG:3857 envelope.
- Alignment overlay: reprojected orthophoto into the candidate EPSG:32618 grid, then overlaid roads and building footprints. This is a visual source-consistency check, not an independent survey-grade alignment proof.
- Road centerlines use a one-cell raster width (rather than the earlier three-cell stroke).
- Latest host-preview workflow completed successfully, including candidate generation, map validation, orthophoto overlay render, and host spawn/driving smoke scenes.
- Latest PSP build workflow completed successfully.

## Explicit limitations

- This validates the **new County-derived candidate's coordinate placement against County orthophoto**, not the old runtime map. The old map remains untouched and its prior landmark-fit audit still fails its scale/residual gates.
- PA Atlas queries return rail/flowline attributes but no usable geometries in the current response. The candidate therefore records zero water, rail, and stream pixels; these layers are not considered complete.
- The generated candidate is compiled into the default PSP CI EBOOT using `FRESH_MAP_CANDIDATE=1`; the legacy `src/map_data.c` remains intact as a rollback. Host smoke checks now cover road-graph traversal, traffic movement, player-car displacement, and landmark teleports. This is a provisional playable build, not proof of PSP hardware behavior or survey-grade alignment.
- Full candidate-area LiDAR coverage passed: 16 intersecting bare-earth tiles; 25,000,000 scanned pixels, all valid; 2,601/2,601 independent coverage samples valid.
- Isolated terrain sampling passed: 513 x 513 vertices (263,169 total), zero missing vertices, using 16 validated tiles. Elevations are NAVD88 (GEOID12B), metres; sampled range 135.347–302.920 m (167.573 m relief).
- The terrain candidate is sampled at approximately 9.77 m spacing, matching the map-tile grid. A road-grade diagnostic reports the downtown and outer-hill slope distribution; high-grade rural outliers are retained rather than flattening real relief.
- Host-preview terrain generation and spawn/driving smoke scenes passed; PSP build passed. Terrain output remains candidate-only and `runtime_map_modified` is false.
- All 16 bare-earth DEM tiles intersecting the complete 5 km candidate extent have been identified and coverage-audited. The current remaining terrain check is road-grade quality using the tile-resolution surface.

## Next step

Next: test the packaged EBOOT on PSP/PPSSPP hardware, refine landmark-specific buildings and storefront signage, and obtain independent landmark checkpoints for stronger georeference confidence. Keep the legacy map as rollback until the new build has been exercised on device.
