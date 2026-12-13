# Lewistown real-world map scale contract

Status: **estimated 5 km game-scale alignment accepted for gameplay; formal survey certification remains pending**

## Target world

The intended Street Science world covers a 5,000 m x 5,000 m square centered on Monument Square in Lewistown.

- Projection: EPSG:32618 (UTM zone 18N).
- Anchor: Monument Square, WGS84 (-77.57488, 40.59761).
- Grid: 512 x 512.
- Geographic spacing: 5,000 / 512 = 9.765625 m per cell.
- Orientation: north-up, +X east, row 0 north.

The legacy map uses a smaller 2.4-unit-per-cell footprint. Keep it available as the rollback until the new map is independently aligned and tested.

## Current alignment decision (2026-12-13)

The full 5 km candidate was compared against Mifflin County orthophoto and a separate USDA NAIP 2022 imagery export. The major street grid, highway and bridge corridors, river bends, and building clusters broadly correspond at the game's 9.765625 m cell scale. No consistent translation, rotation, or scale drift large enough to justify changing the transform was apparent. The current Monument Square anchor, EPSG:32618 projection, north-up orientation, and tile scale are frozen as the best practical estimate.

This is a gameplay acceptance, not survey-grade certification. The NAIP program's nominal horizontal accuracy is about +/-5 m, and the visual comparison is not a surveyed checkpoint residual analysis. `alignment_verified=false` remains the explicit geodetic-certification flag; runtime integration, gameplay promotion, and terrain baking are authorized using the estimate. Keep `make LEGACY_MAP=1` as rollback. Do not hold up game development solely for historical survey-mark recovery.

## Current candidate evidence

A successful historical workflow artifact (commit `43b552d`, run `48333875242`) contains the isolated 5 km road/building candidate, a County orthophoto overlay, a 513 x 513 LiDAR terrain candidate, and renderer preview images. It is useful for continued QA but is not a fresh build of the current branch head.

The candidate uses County road centerlines/building footprints as primary references and OSM as a supplemental source. The Speedway is a synthetic venue in an open area with a connecting access road; it is not a mapped real-world venue within the 5 km extent.

## Integration safety gates

1. Preserve the legacy runtime map as rollback.
2. Obtain independent horizontal checkpoints and compare them to the candidate's County roads and orthophoto. Internal coordinate-pin consistency is not independent alignment proof.
3. Verify the full 5 km extent for rotation, scale, and positional drift; record residuals in metres.
4. Only after horizontal alignment passes, authorize LiDAR terrain baking. Full DEM pixel coverage does not itself prove that the map transform is correct.
5. Verify road grades, terrain continuity, water/rail layers, and landmark placement.
6. Integrate the new map only behind a tested rollback path, then compile and test the PSP build in PPSSPP or on hardware.

## Current status

- Historical overlay visually reviewed; it broadly follows County aerial imagery.
- Historical candidate manifest still records `alignment_verified: false` and blocks runtime integration.
- Historical DEM coverage identified 16 intersecting PASDA tiles and scanned 25 million pixels with no nodata/non-finite values; the isolated terrain grid has 263,169 vertices and no missing values.
- Terrain remains candidate-only because horizontal alignment has not passed independent validation.
- The latest current-branch full GIS workflow is blocked at PASDA archive download by a GitHub runner network error, before it can regenerate the road/orthophoto candidate.
- The current runtime map has not been replaced by the 5 km candidate. Do not claim a playable, fully verified 5 km Lewistown map until the acceptance gates above pass.
