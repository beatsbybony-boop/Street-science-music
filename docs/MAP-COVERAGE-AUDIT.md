# Map coverage audit

## Verified by automated checks

- The checked-in ground map is 512 x 512 tiles.
- The 962-node vehicle route graph is one reciprocal connected component.
- Every route node is within map bounds and falls on a road-class tile.
- A new narrow access road connects the existing west-edge road network to the established Middle Road Speedway gameplay marker at tile (72, 408).
- The access-road corridor preserves the existing Speedway location and its nearby dirt/grass track area; it does not move the landmark or invent a new oval.
- Host preview renders the spawn/downtown scenes and remote samples at Middle Road Speedway, Mitchell Field, Train Station and Stone Arch.
- Automated on-foot movement tests attempt to leave each of the four map edges; all four remain inside the world.
- PSP EBOOT and host-preview CI both pass on the current development branch.

These checks establish structural map and edge-collision behavior. They do not yet prove every street can be driven, every building collision is correct, or the full map has been traversed in PPSSPP. The Speedway access road is a gameplay connection added at the user's direction because the real landmark sits beyond the mapped town area; it should not be mistaken for a surveyed real-world street alignment.

## Middle Road Speedway access

The gameplay marker remains at map tile (72, 408), and the separate nearby Speedway POI marker remains at (52, 408). A 132-tile passable route was traced from the existing road network at the west edge to the gameplay marker. A two-to-three-tile-wide road corridor was added along that route, with 44 new vehicle-route nodes and reciprocal links back into the original graph.

The real-world landmark is listed as Middle Road Speedway, 1904 Middle Road, Lewistown, and local visitor information describes it as a dirt track used for tractor racing. The new access road is an intentional in-game connection to the retained landmark location, not a claim that this exact road exists in real life.

## Next validation steps

1. Add road-following smoke tests that drive a vehicle along the new access connection, rather than only teleporting to its destination.
2. Check all named POIs for proximity to walkable surfaces and vehicle routes.
3. Verify long-distance driving and the Speedway approach in PPSSPP on actual PSP-compatible rendering.
4. Continue checking the access-road visual transition and nearby dirt-track layout against map/aerial references.
