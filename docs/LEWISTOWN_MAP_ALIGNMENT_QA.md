# Lewistown fresh-map alignment QA

Status: **provisional County-GIS candidate and orthophoto overlay recovered; independent alignment acceptance and runtime integration remain blocked**

## Current evidence

The latest available successful GIS artifact is from commit `43b552d` on `chatgpt-psp-map-integration` (GitHub Actions run `48333875242`). It contains a 5 km candidate, County orthophoto, road/building overlays, candidate terrain, and renderer previews. This is historical build output, not a fresh build of the current branch head.

The orthophoto overlay has been visually inspected. County road geometry and building footprints broadly follow the aerial imagery across the mapped Lewistown area. This is useful evidence of source consistency, but it is not a survey-grade or independent georeference acceptance test.

## Candidate coordinate contract

- Anchor: Monument Square, WGS84 `(-77.57488, 40.59761)`.
- Projection: EPSG:32618 (UTM zone 18N).
- Extent: 5,000 m x 5,000 m.
- Grid: 512 x 512, north-up, +X east, row 0 north.
- Cell spacing: 9.765625 m.
- Historical candidate road graph: 3,387 nodes / 10,161 edges.
- Historical candidate layers: 24,854 road tiles, 13,137 building tiles, 16,591 frontage/sidewalk tiles, 2,030 water tiles, and 5,945 rail tiles.
- Historical candidate contains 221 street-name entries; OSM was supplemental to County GIS, not the alignment authority.
- Middle Road Speedway is a synthetic oval at candidate tile (80, 408), in an open area, connected to a mapped road. It is not represented as a real-world venue inside this mapped area.

## What passed in the historical artifact

- County orthophoto overlay rendered at 2,048 x 2,048.
- County road and building data were combined with OSM supplements.
- The candidate road graph was connected after seven disconnected components were discarded.
- Five control pins (Monument Square, Embassy Theatre, Lewistown Station, Mitchell Field, Old Stone Arch Bridge) are internally consistent with the declared UTM grid. Residuals are 0.027–0.048 m because the audit compares rounded candidate pins with their own declared expected coordinates.
- DEM coverage audit identified 16 intersecting PASDA bare-earth tiles; 25,000,000 pixels in the candidate bounding rectangle were scanned with zero nodata/non-finite pixels. The 51 x 51 sample grid had 2,601/2,601 valid samples.
- The isolated terrain candidate contains 513 x 513 vertices, zero missing vertices, and NAVD88 (GEOID12B) elevations in metres, approximately 135.35–303.12 m.

## What has NOT passed

- The manifest explicitly says `alignment_verified: false`; its runtime integration gate is blocked.
- The control audit explicitly says it checks declared grid, scale, axis convention, origin, and pin consistency only. It does not independently verify source-road or orthophoto alignment.
- The terrain audit explicitly says DEM coverage does not authorize terrain baking while the candidate map transform remains a separate alignment decision.
- The historical artifact's four-tile landmark DEM audit is not a substitute for independent horizontal control.
- No current-branch PSP build or PSP/PPSSPP gameplay test has verified this candidate.
- Water/rail layers are supplemental and require separate orthophoto review; do not claim they are complete.
- The current workflow has been reordered so County/OSM roads, buildings, orthophoto, candidate overlay, and a dedicated alignment-evidence artifact are produced before the external PASDA DEM archive download. The current run is still in progress; if the runner again reports `Network is unreachable`, terrain work may stop, but the road/orthophoto evidence will already have been preserved.

## Acceptance gates

1. Obtain at least two independent horizontal checkpoints not used to set the map origin or candidate pins (preferably official surveyed/control points or independently geocoded landmark corners).
2. Compare those checkpoints against County road centerlines and orthophoto pixels; report residuals in metres and check for rotation/scale drift across the full 5 km extent.
3. Keep the candidate isolated until the independent residuals meet a documented tolerance.
4. Only after horizontal alignment passes, authorize LiDAR terrain baking and inspect road grades, slopes, map edges, and landmark elevations.
5. Integrate the candidate into runtime behind a tested rollback path, then build and test the PSP package.

## Current branch hygiene

The legacy runtime map remains the safe fallback. Do not force `FRESH_MAP_CANDIDATE=1`, remove the alignment gate, or mark the manifest verified merely to get a green build. The immediate workflow improvement is to preserve road/orthophoto alignment evidence before the independent DEM download step, so a PASDA network outage does not erase the useful map QA output.
