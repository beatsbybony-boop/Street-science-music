# Sprint-car texture pack (PSP)

Generated source textures for Claude to adapt to the sprint-car models in Street Science.
This pack adds **no game code and no model changes**.

## Files
- `livery-red-white.png`, `livery-blue-gold.png`, `livery-orange-black.png`, `livery-green-silver.png`: four distinct fictional race liveries. Each atlas has a large top-wing panel and separate side/nose/tail panel fields, numbered for easy identification.
- `tire-rubber.png`: subtle dark rubber surface.
- `brushed-aluminum.png`: metal finish for suspension, nerf bars, and hardware.
- `carbon-fiber.png`: dark woven composite finish.

## Integration notes
These are **UV-independent source atlases**, not guaranteed drop-in UV maps. Claude should inspect the sprint-car mesh UVs and crop/reposition the panel regions or use them as decal sheets. Keep body graphics readable at PSP resolution; use 256–512 px runtime textures where appropriate and mipmaps if supported. Tire and material maps are tileable surface sources.

All numbers and sponsor-style markings are fictional placeholders. Replace numbers/sponsors if the game needs specific identities.
