# Lewistown fresh-map alignment QA

Status: **fresh-map source alignment visually checked; candidate remains isolated from runtime map**

Validated on branch `chatgpt-psp-dev`, commit `e02f661a583bb3660d3a68760bc724b8dc05d6bf`.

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
- Four audited LiDAR tiles cover named landmarks, not the complete 5 km candidate extent. The next terrain step must identify and audit every bare-earth tile intersecting the candidate bounds before any bake.

## Next step

Build a candidate-bounds LiDAR tile inventory and coverage audit for the full 5 km extent, then mosaic/reproject only verified bare-earth DEM tiles into the candidate grid. Keep terrain output separate until complete coverage, vertical datum, and no-data checks pass.
