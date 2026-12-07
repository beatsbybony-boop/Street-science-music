# Map coverage audit

## Verified by automated checks

- The checked-in ground map is 512 x 512 tiles.
- The 918-node vehicle route graph is a single reciprocal connected component.
- Every route node is within map bounds and falls on a road-class tile.
- Host preview renders the spawn/downtown scenes and remote samples at Middle Road Speedway, Mitchell Field, Train Station and Stone Arch.
- Automated on-foot movement tests attempt to leave each of the four map edges; all four remain inside the world.
- PSP EBOOT and host-preview CI both pass on the current development branch.

These checks establish structural map and edge-collision behavior. They do not yet prove every street can be driven, every building collision is correct, or the full map has been traversed in PPSSPP.

## Outstanding landmark coverage issue: Middle Road Speedway

The gameplay marker is at map tile (72, 408), while the POI marker is at (52, 408). The nearest vehicle-route node to the gameplay marker is about 76.4 tiles away. A 37 x 37 tile sample centered on the gameplay marker contains grass, water, dirt, walk and turf tiles, but no road or track tiles.

The real-world landmark is listed as Middle Road Speedway, 1904 Middle Road, Lewistown, and described by local visitor information as a dirt track used for tractor racing. The current map sample therefore does not show the expected track at the in-game marker.

Do not fabricate an oval or shift the marker by guesswork. The original map generator/source inputs and exact geographic-to-tile transform need to be recovered or re-established first. Then place the landmark and any track geometry against verified aerial/map references.

## Next validation steps

1. Recover the original map-generation inputs and tile/geographic transform.
2. Verify the Middle Road Speedway position against its real address and aerial imagery.
3. Check all named POIs for proximity to walkable surfaces and vehicle routes.
4. Add repeatable road-following tests and verify actual long-distance driving in PPSSPP.
