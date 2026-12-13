# Lewistown elevation-data pipeline

The active PSP candidate is 512 x 512 game tiles over 5,000 m x 5,000 m (9.765625 m per tile), centered on Monument Square in Lewistown. The legacy 2.4 m-per-tile map remains available only as a rollback.
The runtime terrain grid is 129 x 129 and is sampled bilinearly. The best local
reference found so far is Mifflin County's official 10-foot contour feature
service; a 3 m Pennsylvania lidar-derived DEM is also catalogued by PASDA.

## Preferred local elevation references

**First choice: PASDA USGS QL2 LiDAR for Mifflin County, PA 2017.** The dedicated
county dataset includes 1 m bare-earth DEM tiles derived from a survey with nominal
0.7 m pulse spacing. Its horizontal CRS is NAD83(2011) UTM Zone 18 and its vertical
datum is NAVD88 GEOID12B in metres. It is local and substantially finer than 10 m
USGS 3DEP:
https://www.pasda.psu.edu/uci/SearchResults.aspx?originator=U+S+Geological+Survey

**Comparison source: Pennsylvania North Central LiDAR 2019 QL2 DEM - South.** Its
bare-earth DEM has 2.5 ft (about 0.76 m) cells and includes regional Mifflin coverage:
https://www.pasda.psu.edu/uci/DataSummary.aspx?dataset=1824

The county contour layer is an additional validation source, not a substitute for
the bare-earth raster when producing the final heightfield.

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

## Georeference fitting and local LiDAR bake

The original game-map transform is still absent, so the flat runtime grid remains
intentionally unchanged. Two new tools make the recovery and bake reproducible:

1. `tools/fit_map_georef.py` reads control points in `tile_x,tile_y,longitude,latitude`
   CSV format, fits an affine tile-centre-to-UTM transform, and writes a JSON manifest.
   It requires four or more independent controls, rejects collinear points, and rejects
   fits whose maximum residual exceeds 8 m.
2. `tools/bake_lidar_terrain.py` samples a local bare-earth GeoTIFF at all 129 x 129
   terrain grid vertices using that manifest. It refuses missing DEM coverage, invalid
   elevations, an unverified manifest, or implausible relief.

Install the dependencies and run only after the controls have been checked against
the county road/imagery layers:

```sh
python -m pip install numpy pyproj rasterio
python tools/fit_map_georef.py controls.csv --out build/lewistown_georef.json
python tools/bake_lidar_terrain.py path/to/mifflin_bare_earth.tif --georef build/lewistown_georef.json
```

## Current USGS fallback bake tool

Install Python 3, then:

```sh
python -m pip install requests rasterio numpy
python tools/fetch_lewistown_dem.py --center-lat VERIFIED_LAT --center-lon VERIFIED_LON --georef-verified
```

The current candidate workflow downloads intersecting LiDAR DEM tiles, mosaics them, resamples a 513 x 513 candidate heightfield, and compiles a 129 x 129 runtime terrain grid in the 5 km candidate build. The current Monument Square transform is accepted as the best practical gameplay estimate after full-extent NAIP 2022 visual comparison. Terrain baking is authorized under that estimate; inspect the hillshade, road grades, and landmark foundations before treating terrain QA as complete. Formal survey certification remains pending and is not a blocker for gameplay.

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

The next implementation task is to match the game's named road network against
Mifflin County GIS roads and imagery to obtain four or more independent control
points, then obtain the PASDA 2017/2019 bare-earth DEM tiles, generate the 129 x 129
height field, and validate it visually before switching the grid on.

## Source and attribution

- Mifflin County GIS: Lewistown 10-foot contour feature service.
- Pennsylvania Spatial Data Access (PASDA): Pennsylvania 3 m lidar DEM compilation.
- U.S. Geological Survey, 3D Elevation Program (3DEP), via The National Map / TNM Access.

Credit the source datasets and their providers in the game's documentation.
