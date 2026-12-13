# Lewistown fresh-map alignment verification

Audit date: 2026-12-13
Branch: `chatgpt-psp-map-integration`

## Decision

**GAME-SCALE VISUAL CHECK PASSED; USER-APPROVED ESTIMATE ACCEPTED FOR GAMEPLAY.** The 2026-12-13 NAIP 2022 overlay was reviewed across the full 5 km extent and at a downtown detail scale. The major road corridors, town street grids, river bends, and building clusters show broad spatial correspondence. No consistent translation, rotation, or scale drift is apparent at the candidate's 9.765625 m cell scale. There is no evidence-based reason to alter the current transform, so freeze it as the best practical estimate and proceed with gameplay and terrain integration.

This is not survey-grade certification. The imagery's published horizontal accuracy is approximately +/-5 m, and the visual review is not a surveyed checkpoint residual analysis. Keep `alignment_verified=false` to distinguish pending geodetic certification from the now-authorized game map. Set runtime integration, gameplay promotion, and terrain baking to authorized under the estimated transform, retain `make LEGACY_MAP=1` as rollback, and correct only if later evidence reveals a systematic mismatch.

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
- `runtime_integration_authorized`: true (estimated game-scale transform)
- `preview_build_enabled`: true
- `production_promotion_authorized`: true (gameplay map; not survey certification)
- `terrain_baking_authorized`: true
- `geodetic_certification`: pending independent survey controls

This is a deliberate hold, not a failed map build. The fresh candidate's coordinate contract and visual overlay are useful progress; the missing piece is independent, geographically distributed checkpoint evidence.

## Independent imagery cross-check reviewed (2026-12-13)

The preview workflow fetched USDA NAIP 2022 imagery for the exact candidate extent and rendered a second road/building overlay. The successful evidence run is host-preview `49097930861` on commit `eefe06ee3df8716d740044bb67775b76150c948a`; its `StreetScience-map-alignment-evidence` artifact includes `lewistown_naip_2022.jpg`, its metadata sidecar, and `lewistown_naip_alignment_overlay.png`. The separate host-code smoke run `49097930873` also passed. The full preview workflow, including the opt-in 5 km PSP EBOOT build, completed successfully.

Visual review of the full overlay and a downtown detail shows the central street grid, the principal highway/bridge corridors, the Juniata river bends, and dense building blocks broadly occupy their expected aerial locations. Across the extent there is no obvious consistent shift, rotation, or scale drift large enough to justify changing the coordinate transform. At local detail, some road traces in wooded/rural areas do not correspond to clearly visible paved corridors; treat these as source-feature/content classification issues, not grounds for a global georeference correction. Building-footprint outlines generally track the visible structures, though individual footprint precision is limited by source data and image resolution.

The NAIP service describes 0.3-0.6 m imagery and the program's nominal horizontal accuracy as approximately +/-5 m relative to reference DOQQs. The image is a distinct imagery export from the County orthophoto, useful as an independent visual cross-check, but it is not survey control and does not prove sub-metre absolute position. No affine correction was applied. The candidate's EPSG:32618 projection, Monument Square origin, north-up orientation, and 9.765625 m cells are frozen for development/preview use.

**Practical disposition:** accept the current transform for game-scale preview and continue map/gameplay work on this basis. Do not represent the map as survey-verified or promote it as a final production georeference until the distributed-control workflow below is completed.

Source: USDA NAIP 2022 ImageServer metadata:
https://imagery.geoplatform.gov/iipp/rest/services/NAIP/NAIP2022_CONUS/ImageServer
