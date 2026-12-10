# Street Science PSP (3D)
Separate PSP port of Street Science - the real Lewistown PA map in 3D (OSM + the same tile map as the PS1 version). Build: `make` with pspdev (CI does it). Install: copy `PSP/GAME/StreetSciencePSP/EBOOT.PBP` to the memory stick (or open in PPSSPP).
Controls: left stick move, X sprint / accelerate, Square punch / brake, Circle handbrake, Triangle enter-exit car / deal at glowing spots, L/R camera.

## Map alignment decision — baseline frozen

The 5 km Lewistown candidate is the accepted working map for gameplay development.
Its horizontal reference is the Mifflin County road-centerline dataset, checked
visually against the County orthophoto, with Monument Square fixed at
(-77.57488, 40.59761), north-up in EPSG:32618. The runtime grid is 512 × 512
at 9.765625 metres per tile. The current overlay shows the town street pattern
tracking the aerial road corridors closely enough to proceed at this game scale.

This is a practical game-development acceptance, **not survey-grade certification**.
Do not hold gameplay work for additional NGS-control or sub-metre alignment
investigation. Keep the origin, projection, orientation, and scale fixed; only
reopen horizontal alignment for a concrete visible mismatch or a specific
landmark correction. Continue to preserve the legacy-map rollback.

Next priority: complete and test the full playable map loop (spawn, street
navigation, landmark access, traffic, and Speedway connection), then improve
building/road visuals. Texture polish remains downstream of gameplay coverage.
