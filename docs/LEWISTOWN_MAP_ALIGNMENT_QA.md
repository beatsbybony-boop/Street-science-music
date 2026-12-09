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
- The candidate is not yet wired into runtime `map_data.c`; no terrain has been baked into the runtime. Do not mark the map playable or aligned as a final accepted product until independent landmark residuals, spawn/collision behavior, and terrain integration are checked.
- Full candidate-area LiDAR coverage passed: 16 intersecting bare-earth tiles; 25,000,000 scanned pixels, all valid; 2,601/2,601 independent coverage samples valid.
- Isolated terrain sampling passed: 513 x 513 vertices (263,169 total), zero missing vertices, using 16 validated tiles. Elevations are NAVD88 (GEOID12B), metres; sampled range 135.347–302.920 m (167.573 m relief).
- The terrain candidate is sampled at approximately 9.77 m spacing, matching the map-tile grid. It preserves substantially more road-grade and hillside detail than the earlier 39.06 m prototype; local road-surface grading still requires validation.
- Host-preview terrain generation and spawn/driving smoke scenes passed; PSP build passed. Terrain output remains candidate-only and `runtime_map_modified` is false.
- All 16 bare-earth DEM tiles intersecting the complete 5 km candidate extent have been identified and coverage-audited. The current remaining terrain check is road-grade quality using the tile-resolution surface.

## Next step

Next: establish independent landmark checkpoints not used to create the candidate, report horizontal residuals in metres, and inspect the 39.06 m terrain mesh against the orthophoto and landmark elevations. Then test a runtime integration branch with a reversible map switch, verifying spawn position, collision, road graph traversal, traffic, and camera scale before replacing any existing runtime data. Preserve the old runtime map until every gate passes. Preserve the old runtime map until the candidate is accepted. Add finer local terrain detail around roads, buildings, and landmark areas after the broad base is verified.
