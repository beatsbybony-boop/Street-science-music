# Lewistown fresh-map alignment QA

Status: **fresh-map source alignment visually checked; candidate remains isolated from runtime map**

Validated on branch `chatgpt-psp-dev`, commit `e1eae06a75ff172b43842c7500e85096b9bcc702`.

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
- Alignment overlay: reprojected orthophoto into the candidate EPSG:32618 grid, then overlaid roads and building footprints.
- Road centerlines use a one-cell raster width (rather than the earlier three-cell stroke).
- Latest host-preview workflow completed successfully, including candidate generation, map validation, orthophoto overlay render, and host spawn/driving smoke scenes.
- Latest PSP build workflow completed successfully.

## Explicit limitations

- This validates the **new County-derived candidate's coordinate placement against County orthophoto**, not the old runtime map. The old map remains untouched and its prior landmark-fit audit still fails its scale/residual gates.
- PA Atlas queries return rail/flowline attributes but no usable geometries in the current response. The candidate therefore records zero water, rail, and stream pixels; these layers are not considered complete.
- The candidate is not yet wired into runtime `map_data.c`; no terrain has been baked into the runtime.
- Full candidate-area LiDAR coverage passed: 16 intersecting bare-earth tiles; 25,000,000 scanned pixels, all valid; 2,601/2,601 independent coverage samples valid.
- Isolated terrain sampling passed: 129 x 129 vertices (16,641 total), zero missing vertices, using 16 validated tiles. Elevations are NAVD88 (GEOID12B), metres; sampled range 135.347–302.920 m (167.573 m relief).
- The terrain candidate spacing is approximately 39.06 m per vertex. This is suitable as a broad terrain base, not final road-edge or building-scale detail; later local refinement will be needed.
- Host-preview terrain generation and spawn/driving smoke scenes passed; PSP build passed. Terrain output remains candidate-only and `runtime_map_modified` is false.
- Four audited LiDAR tiles cover named landmarks, not the complete 5 km candidate extent. The next terrain step must identify and audit every bare-earth tile intersecting the candidate bounds before any bake.

## Next step

Validate the candidate terrain's horizontal registration against the County orthophoto and known landmarks, then inspect the rendered terrain in-game scale. Only after those checks should the new road/building map and broad elevation base be integrated into the PSP runtime. Preserve the old runtime map until the candidate is accepted. Add finer local terrain detail around roads, buildings, and landmark areas after the broad base is verified.
