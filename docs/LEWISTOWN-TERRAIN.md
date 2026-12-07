# Lewistown elevation-data pipeline

The PSP map is 512 x 512 game tiles, each 2.4 m wide (1,228.8 m square).
The runtime terrain grid is 129 x 129 and is sampled bilinearly. The best local
reference found so far is Mifflin County's official 10-foot contour feature
service; a 3 m Pennsylvania lidar-derived DEM is also catalogued by PASDA.

## Preferred local elevation reference

Mifflin County publishes a Lewistown-specific 10-foot contour layer:

`https://gis.mifflincountypa.gov/arcgis/rest/services/Hosted/Lewistown_10foot_contours/FeatureServer/0`

The ArcGIS layer is a polyline feature layer in EPSG:3857. It exposes a numeric
`elevation` field, has Z values, and supports JSON/GeoJSON queries. Its published
extent covers a much larger area than the game's 1.2288 km square. This gives us
a high-value local elevation reference and a way to validate the DEM's shape.

PASDA catalogs a Pennsylvania-wide 3 m lidar-derived DEM compilation sourced
primarily from the 2019 PA 3DEP lidar survey:

`https://www.pasda.psu.edu/uci/DataSummary.aspx?dataset=2600`

The 3 m raster is the preferred candidate for a detailed terrain bake if the
Lewistown tile and download access are confirmed. USGS 3DEP 1/3-arc-second
(about 10 m) bare-earth DEM remains the fallback:

`https://catalog.data.gov/dataset/1-3rd-arc-second-digital-elevation-models-dems-usgs-national-map-3dep-downloadable-data-co`

## Current bake tool

Install Python 3, then:

```sh
python -m pip install requests rasterio numpy
python tools/fetch_lewistown_dem.py --center-lat VERIFIED_LAT --center-lon VERIFIED_LON --georef-verified
```

The current tool queries the official TNM Access API, downloads intersecting DEM
tiles, mosaics them, resamples a 129 x 129 grid in UTM zone 18N, and writes
`src/terrain_data.h`. The generated grid stores elevations in decimetres
relative to the minimum sample, so the PSP renderer can use compact signed
16-bit values. Downloaded source tiles and the mosaic stay under `build/`
and are not committed.

This command is intentionally blocked until the map transform is independently
verified. Do not substitute a guessed centre.

## Source-map metadata audit

The checked-in tree currently contains the generated `src/map_data.c` and
`src/map_data.h`, but does not contain the referenced `tools/gen_map.py`
or a separate OSM bounds/transform manifest. The GitHub history has no recoverable
`tools/gen_map.py` path. The map header's generated-file comment is therefore
not enough to recover its geographic origin.

## Alignment requirement

The old default centre (40.5990 N, 77.5710 W) was only an initial estimate and has
been removed. Before enabling terrain in gameplay, compare the map generator's
original geographic bounds and origin with the real Lewistown geography. If the
generator cannot be recovered, reconstruct the transform from multiple matched
road intersections and landmarks. Check at least three well-separated controls
and verify the road overlay against Mifflin County's current GIS imagery and
10-foot contour layer. Do not ship a DEM that is shifted relative to roads/buildings.

See `docs/LEWISTOWN-GEOREFERENCE-AUDIT.md` for source URLs, extent details, and
the remaining verification tasks.

## Runtime integration status

The PSP renderer has a bilinear sampler for the 129 x 129 height grid. Ground
mesh vertices sample the grid, and sampled ground height is used by terrain-aware
building bases, road markings, railway details, trees, streetlights, parked/moving
cars, pedestrians, and the chase camera. The checked-in grid is still deliberately
flat (all zeroes), so no real Lewistown elevation is visible in the game yet.

The next implementation task is to recover or reconstruct the game-map transform,
query the county's 10-foot contours and/or obtain the PASDA 3 m DEM, generate the
129 x 129 height field, and validate it visually before switching the grid on.

## Source and attribution

- Mifflin County GIS: Lewistown 10-foot contour feature service.
- Pennsylvania Spatial Data Access (PASDA): Pennsylvania 3 m lidar DEM compilation.
- U.S. Geological Survey, 3D Elevation Program (3DEP), via The National Map / TNM Access.

Credit the source datasets and their providers in the game's documentation.
