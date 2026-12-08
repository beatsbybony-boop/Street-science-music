# Map coverage audit

## Verified by automated checks

- The checked-in ground map is 512 x 512 tiles.
- The full 971-node vehicle route graph is one reciprocal connected component: 918 core town-road nodes, 44 outer-edge rural-spur nodes, and 9 Speedway access/oval nodes. GIS alignment exports intentionally exclude the 53 gameplay-only nodes so the fictional Speedway does not distort comparisons with County streets.
- Every route node is within map bounds and falls on a road-class tile.
- The relocated Middle Road Speedway sits at tile (54, 291) in a field with no building footprints or water in the oval footprint.
- A dedicated dirt surface forms an eight-node oval and a short access throat connects it to the existing town road graph.
- Host preview renders the spawn/downtown scenes and remote samples at Middle Road Speedway, Mitchell Field, Train Station and Stone Arch.
- Automated on-foot movement tests attempt to leave each of the four map edges; all four remain inside the world.
- PSP EBOOT and host-preview CI both pass on the current development branch.

These checks establish structural map and edge-collision behavior. They do not yet prove every street can be driven, every building collision is correct, or the full map has been traversed in PPSSPP. The Speedway access road is a gameplay connection added at the user's direction because the real landmark sits beyond the mapped town area; it should not be mistaken for a surveyed real-world street alignment.

## Middle Road Speedway placement and dirt oval

The real Speedway lies beyond the compact Lewistown section represented by this map. At the user's direction, the in-game venue is placed at a suitable open parcel instead of being presented as an exact real-world location. The new center is tile (54, 291), in a north-central open field beside an existing town road and away from building footprints and water.

A dedicated dirt oval was cut into that field using a new `T_DIRT_TRACK` surface that renders with the existing dirt material while remaining drivable by the vehicle-route system. The eight-node centerline forms a closed loop approximately 58 m east-west by 29 m north-south. A short dirt access throat connects the north end of the oval to existing road node 46. The Speedway spot marker and POI marker now share the new location.

Automated checks verify that the oval and access tiles overlap no building footprints, the eight-node loop is reciprocal, all new nodes sit on dedicated dirt-track tiles, and the Speedway route remains connected to the town road graph. This is an intentional fictional placement within the playable map, not a surveyed location for the real Middle Road Speedway. The earlier outer-edge road spur remains as a rural connector and is no longer used as the Speedway approach.

## Next validation steps

1. Inspect the new oval and access approach in the host-rendered smoke images.
2. Check all named POIs for proximity to walkable surfaces and vehicle routes.
3. Verify long-distance driving and the Speedway loop in PPSSPP on actual PSP-compatible rendering.
4. Continue checking the independent Lewistown road preview and map alignment before changing the main street layout.
