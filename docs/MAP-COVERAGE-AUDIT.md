# Map coverage audit

## Verified by automated checks

- The checked-in ground map is 512 x 512 tiles.
- The full 971-node vehicle route graph is one reciprocal connected component: 918 core town-road nodes, 44 outer-edge rural-spur nodes, and 9 Speedway access/oval nodes. GIS alignment exports intentionally exclude the 53 gameplay-only nodes so the fictional Speedway does not distort comparisons with County streets.
- Every route node is within map bounds and falls on a road-class tile.
- The relocated Middle Road Speedway sits at tile (40, 376) in a remote open field with no building footprints or water in the oval/access footprint.
- A dedicated dirt surface forms an eight-node oval and a short access throat connects it to the existing town road graph.
- Host preview renders the spawn/downtown scenes and remote samples at Middle Road Speedway, Mitchell Field, Train Station and Stone Arch.
- Automated on-foot movement tests attempt to leave each of the four map edges; all four remain inside the world.
- PSP EBOOT and host-preview CI both pass on the current development branch.

These checks establish structural map and edge-collision behavior. They do not yet prove every street can be driven, every building collision is correct, or the full map has been traversed in PPSSPP. The Speedway access road is a gameplay connection added at the user's direction because the real landmark sits beyond the mapped town area; it should not be mistaken for a surveyed real-world street alignment.

## Middle Road Speedway placement and dirt oval

The real Middle Road Speedway lies beyond the compact Lewistown section represented by this map. At the user's direction, the in-game venue is intentionally placed in a remote open parcel rather than presented as the surveyed real-world location.

The venue has been moved from the earlier west-central field to tile (40, 376), in an open field on the southwest side of the playable map. The selected oval and access footprint contains no building footprints or water tiles. It is more than 300 map tiles from Monument Square and farther from the mapped downtown than the earlier ChatGPT placement. The earlier Claude placement at (72, 408) was also checked; its proposed footprint contains water and building overlap in the current map data, so it was not reused.

A dedicated dirt oval uses the existing dirt material and an eight-node vehicle-route loop, approximately 58 m east-west by 29 m north-south. A short dirt access throat connects the north side of the oval to existing rural road node 937. The Speedway spot marker and POI marker are placed at the oval centre. The previous west-central oval tiles have been restored to grass.

Automated checks verify the new track/access surface does not overlap building or water tiles, every oval node sits on a drivable dirt-track tile, the oval links are reciprocal, and the access spur reconnects to the existing road graph. This is an intentional fictional gameplay placement, not a surveyed location for the real Speedway.

## Next validation steps

1. Inspect the new oval and access approach in the host-rendered smoke images.
2. Check all named POIs for proximity to walkable surfaces and vehicle routes.
3. Verify long-distance driving and the Speedway loop in PPSSPP on actual PSP-compatible rendering.
4. Continue checking the independent Lewistown road preview and map alignment before changing the main street layout.
