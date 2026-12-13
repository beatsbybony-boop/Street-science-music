# Lewistown fresh-map alignment verification

Audit date: 2026-12-09
Branch: `chatgpt-psp-map-integration`

## Decision

**NOT VERIFIED — production map promotion remains blocked.** The candidate is compiled in the development/preview branch so it can be exercised, with `make LEGACY_MAP=1` available as a rollback. That preview build is not acceptance of the map georeference.

The fresh 5 km candidate has a coherent, explicit geographic coordinate contract and its County-road overlay broadly follows the County orthophoto. That is useful progress, but it is not yet an independent checkpoint validation. Do not set `alignment_verified=true`, bake terrain, or replace the current runtime map on this evidence alone.

## Fresh candidate coordinate contract

Evidence: `StreetScience-map-alignment-evidence` from host-preview run `48397710314`.

- Source road/building geometry: Mifflin County GIS, with OSM merge support.
- Source CRS: EPSG:3857.
- Candidate CRS: EPSG:32618 (UTM zone 18N).
- Origin: Monument Square at longitude -77.57488, latitude 40.59761.
- Orientation: north-up; +X east; raster row 0 north.
- Bounds: 5,000 m × 5,000 m, local [-2500, -2500, 2500, 2500].
- Grid: 512 × 512 cells; 9.765625 m per cell.
- Candidate contains 756 County road features in extent and 8,068 building features rasterized.
- Candidate generation leaves the current runtime map untouched.

The coordinate contract fixes the projection, origin, orientation, extent, and scale for this newly generated candidate. It does not recover the missing georeference of the legacy 512 × 512 map.

## Independent visual comparison

The workflow exported a County orthophoto and overlaid the candidate County road centerlines and building footprints. The PSP preview build currently compiles this candidate by default when its generated header is present; `make LEGACY_MAP=1` selects the legacy map. Visual inspection shows broad correspondence between the red road lines, the visible road corridors, and the yellow building footprints. This supports the source geometry's local placement.

Limit: the road centerlines and building footprints are County GIS products, and the overlay is a visual comparison rather than surveyed checkpoint residuals. It cannot independently certify the origin coordinate or every part of the candidate.

## Why the old landmark split result is not applicable

The existing `data/lewistown_landmark_controls.csv` contains tile coordinates from the legacy map. Its exhaustive split audit assumes a 2.4 m runtime tile size. The fresh candidate uses 9.765625 m cells and a new coordinate transform. Therefore the legacy split report (0 passing splits) is not a valid fresh-candidate acceptance test and must not be used to tune or reject this 5 km candidate.

The five landmark coordinates are still useful for reference, but their old tile indices must not be transferred to the new grid as if they were surveyed positions.

## Survey-control inventory

The workflow found 21 NOAA NGS marks with usable coordinates inside the candidate search extent. Four are provisionally flagged by the inventory as having an explicitly ADJUSTED horizontal position and a populated order:

- KW2925 — LEWISTOWN STANDPIPE (order 3; NAD 83(1992))
- KW2924 — VISCOSE (order 1; NAD 83(1992))
- KW2920 — LEWISTOWN VISCOSE NORTH TANK (order 3; NAD 83(1992))
- KW2918 — LEWIS (order 1; NAD 83(1992))

These are candidate controls only. Their datasheets, datum/epoch compatibility, recovery history, stability, and exact physical monument locations still need review. The marks have not yet been independently identified in the orthophoto or tied to candidate-grid coordinates. The inventory therefore does not produce alignment residuals.

## Next acceptance work

1. Retrieve and review the full NGS datasheets for the four provisionally eligible marks; reject unsuitable or unrecovered marks.
2. Identify at least three well-distributed accepted marks or unmistakable surveyed landmarks in the County orthophoto, recording their image/map coordinates independently of the candidate road raster.
3. Hold back at least two geographically separated checkpoints from any fit.
4. Compute residuals in metres and report fit/check RMS and maximum error, scale, rotation, and axis direction. Use the fresh candidate's 9.765625 m grid, not the legacy 2.4 m runtime scale.
5. Only after the independent checks pass, update the candidate georeference manifest and reconsider production map promotion. Keep terrain baking gated until then.

## Current gate state

- `alignment_verified`: false
- `runtime_integration_authorized`: false (production promotion)
- `preview_build_enabled`: true (development branch only; legacy rollback available)
- `production_promotion_authorized`: false
- `terrain_baking_authorized`: false

This is a deliberate hold, not a failed map build. The fresh candidate's coordinate contract and visual overlay are useful progress; the missing piece is independent, geographically distributed checkpoint evidence.

## Independent imagery cross-check added (2026-12-13)

The preview workflow now fetches USDA NAIP 2022 imagery for the exact candidate extent
and renders a second road/building overlay against it, separate from the County's own
orthophoto. This reduces the risk of mistaking a same-provider road/imagery coincidence
for independent confirmation. The NAIP service describes 0.3-0.6 m imagery and the
program's nominal horizontal accuracy as approximately +/-5 m relative to reference
DOQQs. This is useful for a game-map visual cross-check, but it is not survey control
and does not prove a sub-metre absolute position.

The two overlays should be reviewed for systematic translation, rotation, scale drift,
and local mismatches across the full 5 km extent. The candidate's EPSG:32618 projection,
Monument Square origin, north-up orientation, and 9.765625 m cells remain unchanged
unless the independent imagery shows a consistent error. Do not fit an affine correction
to noisy visual features or count County road/orthophoto coincidence as independent
survey validation.

Source: USDA NAIP 2022 ImageServer metadata:
https://imagery.geoplatform.gov/iipp/rest/services/NAIP/NAIP2022_CONUS/ImageServer
