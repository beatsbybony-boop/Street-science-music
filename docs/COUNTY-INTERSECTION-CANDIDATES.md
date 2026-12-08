# County road-intersection candidate audit

Audit run: 2026-12-08
Branch: `chatgpt-psp-dev`

## Verified host-preview result

The host-preview workflow completed successfully at commit
`eef3ad0b93e2bb00803f8083fec96bdd34a6c469`. The run produced the scene smoke-test
screenshots and the County intersection inventory artifact. The PSP build workflow
also passed at the same commit.

The inventory contains 476 candidate junctions derived from 764 County centerline
features. It includes five nearest candidates for each of the five geographic
landmark controls. These are proximity results only; no candidate is asserted to be
the matching node in the game map.

## Nearest County candidates to current landmark coordinates

| Landmark control | Nearest road names | Distance |
|---|---|---:|
| Monument Square | MAIN / MONUMENT | 28.66 m |
| Embassy Theatre | MAIN / MILL | 34.26 m |
| Lewistown Station | HENRIETTA / OLYMPIA | 112.43 m |
| Mitchell Field | GRAND PARKWAY NORTH / LINDBERGH | 208.47 m |
| Old Stone Arch Bridge | MAIN (near US 22 / JACKS CREEK candidates) | 94.78 m |

The downtown pair is close to plausible nearby road junctions. The station, Mitchell
Field and bridge controls are not close enough to treat their nearest junction as a
landmark match. In particular, a landmark coordinate need not sit on a road
intersection, so these distances are a warning to verify the control definitions,
not proof that the coordinates are wrong.

## Independent georeference gate remains failed

The five-control exhaustive affine split audit still has no valid fit/holdout split:
the best holdout RMS is 44.542 m and the best candidate scale is approximately
5.59 by 5.70 metres per map tile, versus the game's 2.4 m runtime tile size.
The pairwise median is 5.714 m per tile. Both the residual and scale gates fail.

Therefore:

- Do not alter `TS` or the 512 x 512 map dimensions based on this diagnostic.
- Do not write a geographic origin, rotation or axis direction into the map.
- Do not bake LiDAR/DEM elevation into the map yet.
- Do not use the nearest County junction as a replacement landmark without
  independent evidence.

## Next recovery work

The next useful step is to recover or reconstruct the original map raster transform,
then independently verify it against more than the current five landmark controls.
The missing `tools/gen_map.py`, original OSM extract and map bounds remain the
strongest source gap. Any candidate transform must pass held-out controls and the
runtime scale gate before terrain work is enabled.
