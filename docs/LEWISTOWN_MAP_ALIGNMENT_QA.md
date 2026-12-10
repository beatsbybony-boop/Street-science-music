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


## Additional QA clarification and recovered terrain evidence (2026-12-09)

### Terrain evidence recovered from the prior successful run

The earlier successful host-preview artifact from run `48333875242` contains a full candidate DEM coverage audit and isolated terrain candidate. Its candidate bounds are exactly:

`[279625.66009002854, 4494776.489550483, 284625.66009002854, 4499776.489550483]` in EPSG:32618.

The latest County-only candidate from run `48370743853` has the same anchor, 5 km extent, projection, and computed bounds (all four bounds match exactly). Therefore the prior elevation grid is spatially reusable for diagnostic work against the current candidate; it is not a newly downloaded terrain verification for run `48370743853`.

Prior successful terrain evidence:
- 16 PASDA 2017 bare-earth DEM tiles selected for the full candidate.
- 2,601 / 2,601 points passed the 51 x 51 coverage sample.
- 25,000,000 pixels scanned; 25,000,000 valid; zero NoData/non-finite pixels.
- 513 x 513 terrain vertices; 263,169 valid; zero missing.
- Horizontal CRS EPSG:32618; vertical datum NAVD88 (GEOID12B); units metres.
- Elevation range approximately 135.346–303.117 m; relief approximately 167.771 m.

The newer run `48370743853` still failed its fresh PASDA archive download with `Network is unreachable`. Do not report a fresh terrain pipeline pass for that run. The historical terrain is retained as prior verified evidence and a diagnostic input only.

### Exploratory road-grade diagnostic against the current County-only road raster

The current 755-feature County-only road candidate was sampled against the prior terrain grid after confirming identical candidate bounds and 9.765625 m spacing. The exploratory calculation covered 13,013 occupied road cells and 11,814 adjacent road-cell pairs. Grade percentiles were approximately P50 2.88%, P75 6.76%, P90 12.48%, P95 16.91%, P99 27.64%, and maximum 58.67%; 381 pairs exceeded 20%.

These are diagnostics, not a pass/fail threshold. The steepest raster pairs need review against the orthophoto and source road geometry; raster edge effects and road-cell adjacency can create false steep segments. Do not flatten genuine terrain merely to make the report look better.

### Correct interpretation of the old landmark split report

`landmark_split_audit.json` uses `data/lewistown_landmark_controls.csv`, whose `tile_x/tile_y` values belong to the legacy runtime map, and its default expected tile size is 2.4 m. It is a diagnostic of the old map transform. It is **not** an acceptance test for the new 5 km candidate, whose tile spacing is 9.765625 m. Its historical 0/10 split result must not be presented as a failure of the fresh candidate. Conversely, the fresh candidate's five-pin coordinate audit remains internally self-consistency only and is not independent alignment proof.

### Independent control-source work added

The workflow now inventories nearby NGS geodetic-control candidates from the PASDA Pennsylvania NGS Monumentation layer, preserving each mark's PID, position datum/source/order/check status, and elevation metadata. This inventory is deliberately diagnostic: marks must be screened for horizontal-position quality and recovery/provenance before any are used as independent checkpoints. The inventory itself never sets `alignment_verified=true` or authorizes runtime integration.


## Latest current-branch evidence (2026-12-09, run 48376477589)

- County orthophoto, County roads, building footprints, and the 5 km candidate overlay were generated successfully. The road graph validation passed with 971 nodes, 1,095 reciprocal edges, one connected component, and every node on a road-class tile.
- The current candidate is County-only for this run: OSM roads = 0, named street count = 0, and the current water/rail raster layers are empty. Do not treat it as the fully populated historical candidate.
- Visual overlay review shows broad correspondence between the County road centerlines/building footprints and the aerial image. This remains a visual/source-consistency check, not independent georeference proof.
- The NGS query timed out and returned zero survey-control marks. This is unavailable evidence, not a zero-control finding.
- Fresh PASDA DEM archive retrieval failed with Network is unreachable. The workflow now has an explicit historical-terrain fallback that downloads the pinned successful artifact from run 48333875242 and verifies exact EPSG:32618 bounds, 513x513 grid dimensions, zero missing vertices, and the historical full-resolution coverage report before allowing diagnostic grade calculations. It labels the terrain as historical reuse and explicitly keeps alignment_verified=false and terrain_baking_authorized=false.
- The prior exact-bounds terrain remains diagnostic only. It must not be described as a fresh DEM download or independent horizontal alignment pass.

## Current branch checkpoint — 2026-12-09 (commit 078950a)

The latest host-preview run (48402215163) and host-code smoke run (48402215066) both completed successfully on `chatgpt-psp-map-integration`. The latest map candidate and alignment-evidence artifacts were produced. This confirms the QA pipeline and host smoke tests run; it does not change the alignment acceptance status.

### Current decision

- **Map alignment: NOT VERIFIED.** The overlay remains a visual County-GIS/orthophoto correspondence check. No independent fit/holdout checkpoint set exists.
- **Runtime integration: BLOCKED.** Keep the legacy runtime map active; do not copy the isolated candidate into `src/map_data.c`.
- **Terrain bake: BLOCKED.** The 2017 PASDA LiDAR coverage and prior terrain grid are useful source/coverage evidence, but they do not validate the candidate's horizontal transform.
- **PSP package: BUILDABLE, NOT YET DEVICE-TESTED.** A valid EBOOT package was generated, but it has not been demonstrated running in PPSSPP or on PSP hardware.

### Five-step completion sequence

1. **Independent horizontal alignment (current step).** Obtain at least three well-distributed fit points and two separate holdout points, each identifying the same physical feature in the independent reference and candidate map. Do not use the Monument Square origin or candidate-generated pin coordinates as independent proof. Compute residuals in EPSG:32618 and inspect scale/rotation drift.
2. **Terrain and road-grade acceptance.** After step 1 passes, verify the LiDAR grid transform and datum, inspect steep road-grade clusters against the orthophoto, and authorize terrain baking only after those checks.
3. **Runtime map integration.** Convert the accepted 5 km candidate to runtime data behind a reversible fallback; verify roads, buildings, waterways, rail, street labels, landmark placement, and the synthetic Speedway access spur.
4. **Playable-map validation.** Drive the connected road network, test collision/navigation and map boundaries, and verify landmark-to-landmark routes in host builds.
5. **PSP visual/performance pass.** Replace placeholder scene assets progressively, then test the EBOOT in PPSSPP and on hardware where available.

### What the latest green checks mean

The current success signal is pipeline integrity: the candidate can be generated, audited, previewed, and packaged without breaking the host smoke tests. It is not a geographic certification or a claim that the full new map is playable. The immediate blocker is still independent checkpoint provenance, not another renderer or texture pass.

## Source-geometry completeness audit — 2026-12-09

The latest alignment-evidence artifact (run 48409442919) was inspected directly:

- The 5 km County road/building overlay follows the aerial imagery broadly and is useful for visual review. It is not an independent geodetic checkpoint test.
- The PASDA Atlas query returned 64 active-rail records and 42 flowline records, but all 106 records in this artifact had null geometry. There were no waterbody or inactive-rail records in the returned extent. Consequently none of those rail/stream features could be rasterized. The candidate must not be described as having complete rail or waterways.
- The NGS inventory returned 21 nearby marks. The four provisionally selected adjusted-position marks were reviewed against PID details; none passed the project's recovery/stability screen. This does not prove that no suitable control exists; it means this automated inventory did not produce a checkpoint-ready mark.
- The local legacy road graph and County road topology have not produced a unique, defensible match set. Street-name and junction-shape matches remain candidate clues only and are not being used to force a transform.

The candidate builder now records, per hydro/rail layer, source feature counts, features with geometry, and features missing geometry. Missing geometry is added to the candidate limitations instead of being silently mistaken for zero source features. This is a data-quality guard, not a repair of the PASDA source response.

**Step 1 remains open.** The orthophoto overlay is encouraging, but independent horizontal checkpoints are still required before the new map transform can be certified. The runtime map and terrain-bake gates remain closed.



## Provisional runtime decision — user approved (2026-12-09)

The user explicitly approved using the current County GIS road/building geometry and County orthophoto correspondence as a provisional game-grade alignment so runtime integration can proceed while independent survey checkpoints remain outstanding.

- Runtime selection: when the GIS pipeline has generated `build/map_data_candidate.h`, normal PSP builds select the 5 km Lewistown candidate by default.
- Rollback: `make LEGACY_MAP=1` selects the original legacy map without deleting or overwriting either dataset.
- Alignment status remains `alignment_verified: false`; this is not survey-grade certification.
- Candidate manifest reports `alignment_mode: provisional_county_orthophoto`, `runtime_integration_authorized: true`, and `runtime_integration_gate: provisional_enabled_with_legacy_rollback`.
- Terrain remains a provisional visual/gameplay surface pending road-grade review. Do not represent missing water/rail source geometry as complete.
- Next validation: compile the provisional candidate for host and PSP, run map/traffic/gameplay smoke checks, inspect the six landmark camera scenes and road connectivity, then compare the resulting artifact against the legacy rollback build.

This approval changes runtime selection policy only. It does not change the geographic source coordinates, falsely promote the alignment audit, or claim PSP/emulator playability.


## Current host playable-map validation checkpoint — 2026-12-10

Latest full host-preview workflow: run 48540523634, commit 8f3fcb28eb4a5e80b145c748ce57cc20fd97d6d7. Result: **success**. Host-code smoke workflow for the same commit also completed successfully.

The generated 5 km candidate manifest reports:
- 606 AI road-graph nodes, all 606 reachable; 1,818 undirected links.
- The connected graph includes the synthetic Speedway entrance and oval loop.
- 13,437 road raster tiles, 13,137 building tiles, and 221 named-street entries.
- Landmark nearest-graph-node distances (tiles): Monument Square 2.23; Speedway 10.51; Mitchell Field 13.43; Embassy Theatre 2.67; Lewistown Station 8.73; Old Stone Arch Bridge 7.37.
- Shortest graph-route distances from Monument Square (tiles): Monument Square 0.00; Speedway 375.38; Mitchell Field 136.48; Embassy Theatre 14.99; Lewistown Station 121.78; Old Stone Arch Bridge 219.60.
- Speedway remains synthetic at tile (80, 408), with an access spur to the County road graph; its oval terrain relief is 3.097 m.
- The preview script ran the traffic audit, spawned five traffic vehicles, executed a vehicle movement check (expect-moved 5), and rendered the candidate overview plus all six landmark scenes. The workflow's candidate renderer, road-graph smoke test, landmark-access test, and render-scene test all passed.

This closes the current **host-side step 4 validation gate**: the candidate graph is connected, each named landmark has a graph route from Monument Square, and the host smoke scene demonstrates vehicle movement and landmark scene rendering. It does **not** mean the entire game has been manually driven end-to-end, nor does it establish PSP hardware/emulator compatibility. The PSP package still needs its own build and PPSSPP/device test.

Remaining limitations:
- Horizontal alignment remains provisional (alignment_verified: false); County orthophoto/road correspondence is not independent survey control.
- Water and rail raster layers are empty in this candidate (water_tiles: 0, rail_tiles: 0); do not imply those layers are complete.
- Road-grade audit remains diagnostic only: 13,013 road cells / 11,814 adjacent pairs sampled; P95 16.91%, P99 27.64%, maximum 58.67%; 206 clusters exceed the 20% hotspot threshold. These require review against road centerlines and orthophoto before terrain/road-grade acceptance.
- Building cells still use procedural facade styles; landmark-specific architecture and PSP visual polish remain later work.



## Road-centerline grade investigation and PSP package checkpoint (2026-12-10)

### Centerline-based diagnostic

The prior raster-cell audit measured adjacent occupied road tiles. A second diagnostic was added to sample the LiDAR terrain directly along County road centerlines at multiple distances (10 m, 30 m, and 100 m). It is diagnostic only and does not edit terrain or runtime map data.

The successful host-preview run 48558595738 for commit `51dc7fe6560eaf5ef5dcbad1a97b865543803a10` sampled 757 clipped road-centerline parts, approximately 118.271 km of source road geometry. The 10 m sample distribution was P50 2.03%, P75 4.43%, P90 8.27%, P95 11.64%, P99 21.94%, and maximum 72.30%; 158 intervals exceeded 20%. At 30 m, P50 was 1.92%, P75 4.29%, P90 8.33%, P95 11.61%, P99 19.95%, and maximum 48.22%; 43 intervals exceeded 20%. At 100 m, P50 was 1.92%, P75 4.34%, P90 7.96%, P95 10.63%, P99 16.62%, and maximum 28.35%; six intervals exceeded 20%.

These results suggest that most sampled road length has modest relief, while a small number of localized intervals remain extreme. The worst short-distance readings cluster on major corridors including US Highway 322, US Highway 22, and State Route 103 North. A high short-interval value is not proof of a bad road surface: the 9.765625 m terrain grid can reflect cuts, embankments, bridge approaches, DEM interpolation, and horizontal uncertainty. Do not flatten these areas globally. Inspect the identified road segments against orthophoto and longer-distance profiles before making localized road-surface decisions.

New files:
- `tools/audit_candidate_road_centerline_grades.py`: projects County road centerlines into EPSG:32618 and reports multi-distance LiDAR grade statistics.
- `tests/test_candidate_road_centerline_grades.py`: synthetic planar-surface and summary regression tests.
- The host-preview workflow now runs this audit when road and terrain inputs are present and uploads `candidate_road_centerline_grade_audit.json`.

### Current-branch PSP package confirmation

The successful host-preview run `48540523634` (candidate commit `8f3fcb28`) completed both jobs:
- `render-smoke-test`: success, including candidate map generation, host renderer, road connectivity, and landmark access.
- `build-psp`: success. It downloaded the validated host-preview artifact, checked the generated candidate map files and 9.765625 m scale contract, then ran `make -j2 FRESH_MAP_CANDIDATE=1` to build the PSP EBOOT.

The resulting `StreetSciencePSP` artifact contains `PSP/GAME/StreetSciencePSP/EBOOT.PBP` (1,595,466 bytes) and OSM attribution. This confirms the current 5 km candidate was included in a successful PSP toolchain build. It does **not** establish that the EBOOT has been launched in PPSSPP or on PSP hardware; runtime gameplay, controls, performance, and visual inspection on an emulator/device remain open.

### Alignment and data-quality gates remain

- Horizontal alignment remains provisional and not independently survey-verified.
- The latest build's terrain source was freshly generated in that successful run; road-grade analysis remains diagnostic, not acceptance.
- The source hydro/rail query still needs geometry recovery before those layers can be claimed complete.
- Do not promote the map to survey-grade status or claim PSP gameplay testing until independent alignment checks and emulator/device validation are completed.


### Corrected full validation checkpoint — 2026-12-10

Commit `51dc7fe6560eaf5ef5dcbad1a97b865543803a10` passed the `host-preview` workflow (run `48558595738`, including both `render-smoke-test` and `build-psp`) and `host-code-smoke` (run `48558595735`). The freshly built `StreetSciencePSP` artifact contains `PSP/GAME/StreetSciencePSP/EBOOT.PBP` (1,595,466 bytes) and `OSM-ATTRIBUTION.txt`. This verifies compilation/package contents only; PPSSPP and PSP hardware launch tests have not been performed.

The latest centerline report remains `diagnostic_only_not_runtime`; `runtime_map_modified` is false. The 100 m maximum of 28.35% is still high enough to warrant targeted review, particularly along US Highway 322, but it is not by itself evidence of a faulty road surface. Keep the measured terrain unchanged until the steep segments can be checked against source geometry and orthophoto.
