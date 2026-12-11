# ChatGPT PSP Development Track

This branch is a parallel development track based on `psp-port`. It must not overwrite Claude's work or change the `psp-port`, `psp-dist`, or PS1 `play-build` branches.

## Baseline inspected (2026-12-07)

- Base branch: `psp-port`, commit `7da6b65011d0e17cceb3deea5cc64b5aceada558`.
- The project is a native C / PSPSDK PSP application using the PSP GU renderer at 480x272.
- The source includes a separate host renderer, PSP entry point, world/map renderer, procedural facade and ground textures, low-poly vehicle meshes, humanoid meshes, traffic and pedestrian simulation, player movement, car entry/exit, police heat, and drug-trading systems.
- The map data is generated into `src/map_data.c`; the PSP build uses `Makefile` and `psp-config`.
- GitHub Actions run 47795035960 completed successfully on the base commit and published an `EBOOT.PBP` (1,068,522 bytes) to `psp-dist`.
- This proves the current source compiles and packages as a PSP EBOOT in CI. It does not prove real-hardware performance, complete gameplay, or visual quality on a PSP.

## Visual target

Aim for an original, grounded mid-2000s PSP open-world look inspired by the technical presentation of GTA: Vice City Stories / Liberty City Stories, without copying their protected assets.

- Textured low-poly 3D buildings with distinct storefronts, windows, doors, awnings, signs, rooflines, grime and material variation.
- Recognizable, proportionate American cars with readable silhouettes, wheels, glass, lights and trim.
- Human-scale NPCs with varied clothing and silhouettes; avoid blocky Roblox-like proportions.
- Realistic small-town street dressing: curbs, asphalt wear, sidewalks, utility poles and wires, streetlights, signs, bins, hydrants, trees and distant Pennsylvania hills.
- Warm but restrained early-2000s color grading, baked lighting, fog and practical PSP draw distances.
- No top-down camera and no cartoon/plastic materials.

## Development rules

1. Keep this branch independent from Claude's active branch.
2. Preserve the PS1 project and all original gameplay systems as reference.
3. Make changes in small, reviewable commits.
4. Build with the repository's PSP CI workflow after every meaningful code change.
5. Treat CI success as compile/package evidence only; separately inspect PPSSPP screenshots and, when possible, real PSP performance.
6. Never claim a feature is tested unless the test evidence is recorded.

## Next milestone

Establish a repeatable visual test scene in the existing real Lewistown map: one complete street block, one player character, several parked and moving cars, a small pedestrian group, and a consistent third-person camera. Use this scene to measure visual quality, triangle count, texture memory, frame rate, and draw distance before scaling changes across the map.


## Latest terrain and placement pass (2026-12-07)

- Added bilinear sampling hooks for a compact 129 x 129 height grid and propagated sampled ground height into the ground mesh, building bases, road markings, railway details, trees, streetlights, pedestrian movement, and vehicle movement.
- Fixed the visible vehicle meshes and their blob shadows to render at the sampled ground height rather than world y=0. Raised deal-location and home markers from a hard-coded y=0.1 to the sampled local ground height.
- Fixed pedestrian map-boundary access and conformed road and rail details to terrain at their individual vertices.
- Latest code commit: `bb157140290ba1d0b530613ca47594fbc8403d2f`.
- CI run 47855954290 completed successfully; the PSP EBOOT artifact was uploaded (454,823 bytes). This is compile/package verification, not a PPSSPP or physical-PSP runtime test.
- The checked-in terrain grid is still deliberately flat. The USGS DEM fetch script is present, but its provisional map center must not be used until the missing OSM map-generator bounds and tile transform are recovered. No real Lewistown elevation has yet been baked into the game.


## Camera clearance and automated host-render validation (2026-12-07)

- The chase-camera obstruction check now requires sampled terrain clearance, and a final floor-height guard prevents the camera from ending below a sloped ground surface.
- Vehicle headlamp, tail-lamp, and police-light glow positions now use local ground height rather than a fixed world y coordinate.
- Shortened the first-run tutorial prompt so it no longer runs underneath the clock in the 480 x 272 HUD.
- Added `.github/workflows/host-preview.yml` and `tests/host-smoke.script`. CI compiles the software-renderer harness with the host C compiler, runs a spawn scene and a short driving scene, and uploads both PPM screenshots plus the harness binary.
- Host preview run 47856758233 completed successfully. Its screenshots show the existing 3D character, street/building scene, vehicle, and HUD in the host renderer. This is a useful automated rendering smoke test, but it is not PPSSPP or physical-PSP runtime validation.
- PSP build run 47856713840 completed successfully after the camera clearance change. The later HUD text polish is awaiting its own branch-tip CI run.
- Latest reviewed changes remain isolated to `chatgpt-psp-dev`; Claude's `psp-port` and published `psp-dist` branches are untouched.


## Starter vehicle placement and host scene check (2026-12-07)

- Replaced the starter lowrider's fixed offset and arbitrary heading with a search for the nearest road-graph node to the player's home spawn. The car is placed in a lane offset beside the longest connected road segment and checked against building/water collision before selecting the opposite lane.
- The host smoke test now renders a usable road-driving scene: the lowrider starts on the street and drives forward rather than immediately nosing into the nearby building.
- Host preview run 47857271801 completed successfully and uploaded spawn/driving screenshots. PSP build run 47857271735 completed successfully for commit `310a7355a0c073a64f5443a61ef81ce579deb24e`.
- The host-render image is only a software-renderer preview. The real PSP EBOOT still needs PPSSPP or hardware testing for camera feel, frame rate, and visual correctness.


## Expanded gameplay smoke coverage (2026-12-07)

- Extended the automated host script beyond the original spawn-and-drive checks.
- The next host run now exercises starter-car driving, exiting the car, a short on-foot movement segment, opening the trading interface, and leaving the trade screen.
- The workflow captures five separate screenshots so regressions in the third-person on-foot scene or trading HUD are visible in CI artifacts.
- This is input-path/render smoke coverage only; it does not replace controller testing in PPSSPP or on a PSP.


## Trade transaction validation (2026-12-07)

- Extended the host script to move to a stocked item, buy one unit, sell it back, and capture the resulting trade screen before leaving the menu.
- The script now brakes the starter car before attempting to exit; the first pass exposed that the player cannot exit while travelling above the game's safe exit speed. The corrected run confirms the on-foot character is rendered after the vehicle sequence.
- Host screenshots cover spawn, driving, on-foot movement, trade menu, completed buy/sell transaction, and return from trade.


## Downtown preview and test clarification (2026-12-07)

- Added a separate host-rendered capture at the map's Monument Square coordinate before returning to the starter-house spawn for the driving/on-foot/trading sequence.
- The host captures are actual 480x272 frames produced by the game's C game/world/model code through `gfx_host.c`, a PC software implementation of the same graphics API. They are useful for checking game logic, scene composition, HUD, and geometry, but are not PSP/PPSSPP screenshots and do not prove PSP frame rate or device compatibility.
- Corrected this terrain document's runtime status: terrain sampling is integrated, but the checked-in 129x129 DEM remains flat until the missing original map georeference is recovered and real USGS samples are safely aligned.


## Street surface smoothing pass (2026-12-07)
- Replaced per-tile stepped base-height lookup with bilinear interpolation between tile centres. Ground meshes, pedestrians, vehicles and placed props now share a continuous base surface, reducing abrupt height changes at sidewalk/plaza/terrain transitions.
- Ground tile corner heights now come from the same continuous `ground_y` sampler rather than mixing a tile's centre height with DEM-only corner samples.
- Changed sidewalk concrete from oversized, high-contrast 32px square joints to finer, staggered, low-contrast joints. This targets the visibly oversized paving blocks in the 480x272 host driving/on-foot captures while keeping the low-poly PSP budget.
- These changes are on `chatgpt-psp-dev` only. PSP build and host preview are being checked; host frames are software-renderer captures, not PPSSPP/hardware evidence.
- Remaining visual work: bevel/round road-corner geometry and improve curb transitions. The current DEM grid is still flat until the original map georeference is recovered, so this pass does not create real hills.


## Road-edge geometry pass (2026-12-07)
- Added six-segment rounded concrete returns at exposed outside road corners to soften square raster corners.
- Added per-vertex road-edge tint based on adjacent road coverage, softening diagonal transitions instead of leaving a hard one-tile silhouette.
- Added narrow continuous beveled curb strips wherever asphalt meets walkable sidewalk. The strips follow the same sampled ground height and are drawn through the existing curb bucket.
- PSP EBOOT build and host software-renderer smoke workflow both completed successfully for the curb pass. Host screenshots remain 480x272 software-renderer frames, not PPSSPP or PSP hardware captures.
- Visual limitation still being addressed: the current host smoke camera mostly shows a straight road segment, so it does not yet demonstrate the rounded intersection corners well. The map remains a 2.4m tile grid; larger-scale street-shape refinement and a more representative intersection capture remain next.


## Continuous road-contour pass (2026-12-07)
- Replaced the one-quad-per-road-tile asphalt surface with a clipped contour mesh. Each visible road tile is sampled on a 6 x 6 patch grid and clipped against a bilinear road-coverage field, so diagonal streets and exposed corners follow a rounded boundary instead of the 2.4m map-cell staircase.
- Added a concrete underlay beneath clipped asphalt so the rounded road edge reveals shoulder material rather than a hole. The underlay is drawn before asphalt to preserve correct layering.
- This is a geometry change rather than the earlier subtle vertex-tint polish. It increases road-surface triangles; PSP CI and host smoke results are being checked before treating it as validated.

- Follow-up tuning keeps the contour threshold broad (0.30 road coverage) so the corner treatment rounds isolated/diagonal edges without visibly pinching ordinary straight road width.
- Tuned the road-contour isovalue down to 0.25 after the first host preview showed too much concrete intrusion at narrow road corners; this keeps the lane width closer to the source map while retaining corner clipping where the coverage field actually drops away.


## Procedural downtown rooftop detail pass (2026-12-07)

- Added deterministic rooftop HVAC housings with paired condenser-fan details to larger building roof runs in `src/world.c`.
- Details are generated from existing map/building geometry and procedural colors; no generated image textures or external assets are required.
- The new roof equipment is deliberately sparse and deterministic to keep the PSP geometry budget controlled.
- Commit: `66c1061e81e9f6fbec5536cd8388f48ea57e0643`. PSP/host CI verification is pending for this commit.


## Mapped courthouse landmark silhouette (2026-12-07)

- Added a compact raised belfry/cap silhouette to the courthouse roof using the existing `COURT_X` / `COURT_Y` map anchor.
- Geometry is emitted only when the mapped anchor is still a building tile and is part of the visible roof run; no floating landmark is added if the map footprint changes.
- Uses original low-poly geometry and existing daylight shading; no image assets or external models.
- Commit: `41916bd386c0c2a1ecb3ab5aa66ddeee50fa9787`. PSP and host-render checks pending.


## Projecting storefront awnings (2026-12-07)

- Added shallow low-poly canvas awnings to exposed ground-floor commercial facade runs, projecting from the wall with a front fascia and alternating muted panels.
- Awnings are emitted only for commercial-style buildings, not house-like or selected civic/industrial wall styles; the geometry stays in the facade-run scope and uses the existing roof/detail batch.
- This supplements the existing painted awning texture with actual depth and visible shadow-casting geometry.
- Code commit: `279e02719486d7c38e4956b5da260a8469573f61`. PSP and host-render checks pending.


## Downtown parapet coping pass (2026-12-07)

- Added narrow overhanging coping caps along exposed parapet edges, giving flat-roof commercial and civic buildings a clearer stepped masonry roofline.
- The caps reuse the existing roof/detail geometry batch and wall palette, so no new texture or draw call is introduced.
- Code commit: `7780545b2cf1617fc332ba73ac15e23dfa738ef2`. PSP and host-render checks are being run for this change.


## Upper-storey facade articulation pass (2026-12-07)

- Added style-dependent masonry quoins, window lintels/sills, and occasional horizontal stone courses to upper-floor facade textures.
- Details are baked into the existing 64×64 facade textures, so they add no geometry, texture slots, or draw calls; texture writes remain within the 64×64 bounds.
- Code commit: `8f31a677fb38e774f8121ce71dfaf36bc50ac94e`. PSP and host-render checks are being run.


## Lewistown storefront and cornice reference pass (2026-12-07)

- Checked Google Maps / Street View references around Lewistown's Main Street and Monument Square, alongside the county's Monument Square project material and the National Register description of the downtown commercial district.
- Updated procedural shop signboards to use restrained historic storefront palettes (deep green, navy, burgundy, charcoal, warm cream, and brown) with contrasting lettering instead of the previous uniformly bright sign colors.
- Added a shallow two-course projecting cornice to taller exposed masonry street fronts, echoing the 2–4 storey brick commercial blocks and stamped-metal / terra-cotta roofline trim documented for Lewistown's historic business district.
- Geometry reuses the existing roof/detail batch; no new texture slots or draw calls are introduced.
- Code commit and PSP/host validation: pending.


## Storefront frame and glazing pass (2026-12-07)

- Added masonry end piers and a shallow lintel around the procedural ground-floor commercial fronts.
- Added finer display-window mullions and a transom-like horizontal division to reduce the flat, single-pane look.
- This is a texture-only pass in the existing 64x64 facade atlas; no additional polygons, texture slots, UV changes, or draw calls.
- Reference direction: Lewistown's documented downtown commercial district is predominantly two-to-four-storey masonry, with the storefronts historically the most altered part of the street facade. Current local examples include the restored Fosnot-Wilson storefront at 13 East Market Street and the 1929 Art Deco Montgomery Ward building at Monument Square.
- Code commit and PSP/host validation: pending.


## Upper-storey window variation pass (2026-12-07)

- Replaced the identical two-window upper-floor pattern with three restrained style families: narrower/taller sash windows, broader openings, and the existing middle proportion.
- Added style-dependent transom or lower-sash divisions, adjusted lintel/sill positions to match each opening, and small keystone caps on selected older masonry facades.
- All changes are baked into the existing 64x64 facade textures; no new geometry, texture slots, UV changes, or draw calls.
- This is a general architectural variation pass, not a claim that any one facade reproduces a named Lewistown building. Specific landmark storefronts still need verified footprints and reference photography.
- Code commit: 9ae84e5150b540d51e9642592ae57018c86e753c. PSP and host-render validation pending.


## Road contour clipping correction (2026-12-07)

- Corrected the entering-edge interpolation in the clipped asphalt contour mesh to use the same 0.25 coverage threshold as the exiting edge and the polygon inclusion test.
- Previously, entering intersections used 0.50, shifting one side of each clipped patch inward and making the contour asymmetric. The corrected interpolation keeps both sides on the same isocontour and should reduce unintended road narrowing at diagonal transitions.
- No additional geometry or draw calls; this fixes the existing mesh clipping math.
- Code commit: fb1b5d49be970dcc24c20d1beee223f36e6f45c0. PSP and host-render validation pending.


## Storefront sign legibility pass (2026-12-07)

- Corrected the procedural sign lettering to use the font atlas's full 8-pixel glyph advance; the previous 7-pixel advance caused adjacent letters to overwrite one another.
- Added a restrained inset keyline to the painted signboard so the board reads as a framed shop sign at the game's low resolution.
- This remains within the existing 64x64 facade texture and adds no geometry, texture slots, or draw calls.
- Code commit: c14e65cff5769c0b71cd98624cfd61955cd61f9d. PSP and host-render validation pending.


## Storefront sign glyph bounds correction (2026-12-07)

- Follow-up inspection found that the 8x12 font glyphs were being clipped to an 8-pixel-high sign face by the inset frame.
- Increased the signboard's vertical face and repositioned its keyline so the full 12-pixel glyph height is visible while retaining the existing 8-pixel character advance.
- Texture-only correction in the existing 64x64 facade atlas; no geometry, UV, texture-slot, or draw-call changes.
- Code commit: 7fd991471300fa43e3aca13a982e59e6ab2c1cfd. PSP and host-render validation pending.


## Storefront sign frame/glyph separation (2026-12-07)

- Finalized the sign layout so its border no longer overwrites the top and bottom rows of the 8x12 font glyphs.
- The full glyph height now sits within the sign face with side keylines and separate outer top/bottom rules.
- Texture-only change; no geometry, UV, texture-slot, or draw-call changes.
- Code commit: 5476fa27558b98ad76dd2bb426cfa8e92016174b. Build validation pending.


## Per-building facade material variation (2026-12-07)

- Added a stable, subtle brightness variation derived from each building's map position.
- Applies consistently to both visible wall orientations, reducing the repeated-clone appearance where adjacent buildings share a facade style.
- Uses existing vertex tinting and facade batches; no new textures, polygons, UV changes, or draw calls.
- Code commit: 3bc54598343303a704a84b3a7a4dce4508caec31. Build validation pending.


## Facade tone consistency and build verification (2026-12-07)

- Extended the per-building material-tone multiplier to the east/west wall faces as well as the north/south facade runs. Previously, only two wall orientations received the variation, leaving side walls noticeably more uniform.
- The tint remains deterministic per map location and uses existing vertex colors; no additional textures, geometry, or draw calls.
- Code commit: `db1206691287df73011e87396559a4240aec04e9`.
- The preceding code commit `3bc54598343303a704a84b3a7a4dce4508caec31` passed both automated checks: host-render smoke run `47910296929` and PSP EBOOT build run `47910296767`. The documentation-only commit `b9522d584f34a20f198588c475691c31c814660b` also passed the PSP build run `47910307751`. The latest east/west tint correction is queued for its own validation.


## Per-building roof tone variation (2026-12-07)

- Added a deterministic, restrained brightness variation to each mapped roof run. Roofs retain their existing material palette and texture; the change reduces large areas of identical flat roof tone when viewed from elevated camera angles.
- Uses the existing roof vertex color path only, with no extra textures, polygons, UV changes, or draw calls.
- Code commit: `9589e41678cb4399246edc674100b1171094b19f`.


## Rooftop condenser fan geometry (2026-12-07)

- Replaced the two square dark marks on each rooftop HVAC lid with low-poly octagonal fan faces, four radial blade strips, and a small central hub. The equipment remains in the existing roof/detail vertex batch and uses existing materials.
- This gives close and elevated views a more recognizable rooftop mechanical detail while keeping geometry modest for PSP rendering.
- Code commit: `e2f03c171bc9e3db958807bb7bd0e9f7b65c26aa`.


## Residential rooftop chimneys (2026-12-07)

- Added a small brick chimney, contrasting side faces, stone cap and dark flue opening to a deterministic subset of mapped residential roof footprints. Boundary checks limit placement to the leading corner of a footprint rather than repeating the feature on every roof tile.
- Geometry is batched with existing roof/detail geometry; no texture slots, image assets, or extra draw calls were added.
- Code commit: `1263d9f4aee5cf8cdab88e292c3c0b01595d38f3`.

## Terrain road-grade QA hold (2026-12-11)

- Reviewed the latest host-preview terrain diagnostics for the 5 km provisional Lewistown candidate. The isolated LiDAR surface is a 513 x 513 grid at approximately 9.77 m spacing, in EPSG:32618 with NAVD88 (GEOID12B) elevations.
- County road-centerline sampling covers 757 line parts and approximately 118.271 km of road. Grade percentiles at 10 m intervals are 2.03% median, 11.64% at the 95th percentile, and 72.30% maximum. At 30 m intervals the maximum remains 48.22%; at 100 m intervals it remains 28.35%.
- Several of the most extreme multi-scale readings are reported on US Highway 322. These values are not accepted as verified road grades: the map alignment remains provisional, and the 9.77 m terrain grid may alias bridges, cuts, embankments, or local DEM features.
- Decision: do not flatten terrain, adjust road heights, or promote the LiDAR candidate into a verified terrain surface from these diagnostics alone. Keep the current alignment frozen. The next terrain task is to visually inspect the worst multi-scale road segments against county orthophoto and elevation contours, then distinguish real slopes from road/DEM sampling mismatches.
- The diagnostic report is from the successful host-preview run for code commit `f3f94a7ceecaada2a88caef5f035ede028398848`; no runtime map or terrain data was modified by this QA review.


## LiDAR road-grade hotspot overlay review (2026-12-11)

- Overlaid the highest 10 m, 30 m, and 100 m road-centerline grade samples from the host-preview audit onto the county orthophoto/alignment overlay. This is a visual diagnostic only; no map geometry, terrain heights, or runtime data were changed.
- The short-interval outliers cluster along the western US 322 corridor and near the southern/eastern highway/river crossing area. The orthophoto shows these points in a mix of wooded hillside, highway embankment/interchange, and river-crossing context rather than a uniform downtown street grid.
- The persistent 100 m US 322 outliers (approximately 25–28%) remain a concern because they span longer distances; they cannot be dismissed as single-cell noise. However, the overlay is not sufficient to distinguish a real steep grade from a horizontal road/DEM registration offset or bridge/embankment sampling mismatch.
- Decision: keep the LiDAR terrain candidate diagnostic-only and do not flatten or bake it into runtime. Next validation must compare the DEM hillshade/contours and road centerline alignment at these exact corridors, then inspect a longitudinal elevation profile before any terrain correction.
- The map alignment remains provisional. This review does not certify the 5 km map georeference or terrain elevations.
