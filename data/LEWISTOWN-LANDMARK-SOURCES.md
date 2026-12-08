# Landmark control provenance

These are geographic control points for auditing the game-map transform. They are
not assumed to be road-junction coordinates.

| Control | Current coordinate (lat, lon) | Reference / interpretation |
|---|---|---|
| Monument Square | 40.59761, -77.57488 | Published Mifflin County historical-marker coordinate for Monument Square / courthouse block |
| Embassy Theatre | 40.59696, -77.57429 | Mapcarta / OpenStreetMap place record; verify against the theatre entrance/footprint before using as a high-precision control |
| Lewistown Station | 40.58820, -77.58030 | Amtrak identifies the station at 150 Helen Street; independent station listing places it around 40.5883, -77.5800 |
| Mitchell Field | 40.59113, -77.56368 | Mapcarta / OpenStreetMap place coordinate for Mitchell Field; this is a field-area point, not necessarily a road intersection |
| Old Stone Arch Bridge | 40.58454, -77.55650 | National Register location coordinate for the bridge over Jack's Creek |

## Reference links

- Monument Square marker: https://newikis.com/en/List_of_Pennsylvania_state_historical_markers_in_Mifflin_County
- Embassy Theatre: https://mapcarta.com/N4708541985
- Lewistown Amtrak station: https://www.amtrak.com/stations/lew.html
- Mitchell Field: https://mapcarta.com/W119971834
- Old Stone Arch Bridge, National Register record: https://treealive.com/nr/09000096
- National Park Service asset record: https://npgallery.nps.gov/AssetDetail/NRIS/09000096

## Important interpretation

A landmark control should represent the same physical feature in both datasets.
The centre of a sports field, the station building, the theatre building, a bridge
deck, and a road intersection are different kinds of points. The County junction
inventory's nearest-junction distances must not be used as control residuals unless
the game-map landmark is deliberately defined as that exact junction.

The station and Mitchell Field controls are not invalidated merely because their
nearest County junction is more than 100 m away. This distinction is important when
reconstructing the missing raster transform.
