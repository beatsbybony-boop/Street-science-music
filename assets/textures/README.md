# Street Science – Realistic Texture Tiles

16 individual 256x256 PNG texture tiles generated for the PSP map/building environment.

## Materials
- asphalt.png — road surface
- worn-yellow-road-markings.png — worn yellow road paint
- concrete.png — concrete pavement/surfaces
- concrete-curb.png — curb material
- red-brick.png — brick building walls
- limestone.png — pale stone/masonry walls
- stone-pavers.png — stone paving
- painted-wood-siding.png — painted siding
- dark-roof-shingles.png — dark shingle roofs
- clay-roof-tiles.png — clay roof tiles
- gravel.png — gravel/lot surfaces
- grass.png — grass ground cover
- dirt.png — dirt ground cover
- weathered-corrugated-metal.png — metal siding/industrial surfaces
- stucco.png — stucco walls
- storefront-glass.png — storefront glazing

## Integration notes
- These are source texture assets, not yet wired into the game's material/UV pipeline.
- Use repeating/wrap sampling where supported; inspect seams before final use.
- For PSP memory/bandwidth, generate platform-specific compressed/mipmapped versions in the build pipeline rather than loading all full-resolution PNGs directly at runtime.
- Keep these originals in the repository so the asset pipeline can regenerate optimized runtime textures.
