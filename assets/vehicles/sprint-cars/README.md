# Sprint-car texture pack (PSP)

Generated source textures for Claude to adapt to the sprint-car models in Street Science.
This pack adds **no game code and no model changes**.

## Files
- `livery-red-white.png`, `livery-blue-gold.png`, `livery-orange-black.png`, `livery-green-silver.png`: four distinct fictional race liveries. Each atlas has a large top-wing panel and separate side/nose/tail panel fields, numbered for easy identification.
- `kyle-larson-57-source-atlas.svg`: original No. 57 Kyle Larson / Silva Motorsports-inspired white, navy, blue, and red source artwork. It is a high-resolution vector decal atlas that can be rasterized to the model's required texture size.
- `tire-rubber.png`: subtle dark rubber surface.
- `brushed-aluminum.png`: metal finish for suspension, nerf bars, and hardware.
- `carbon-fiber.png`: dark woven composite finish.

## Integration notes
The PNG livery atlases are **UV-independent source atlases**, not guaranteed drop-in UV maps. The Kyle Larson SVG is also a source decal atlas, not a confirmed UV unwrap. Claude should inspect the sprint-car mesh UVs and crop/reposition the panel regions or use them as decal sheets. Keep body graphics readable at PSP resolution; use 256–512 px runtime textures where appropriate and mipmaps if supported. Tire and material maps are tileable surface sources.

The No. 57 design is an original game-ready interpretation of Kyle Larson's Silva Motorsports sprint-car identity, not a claim that the artwork is an exact official race-weekend replica. The generic liveries use fictional numbers and sponsor-style markings.
