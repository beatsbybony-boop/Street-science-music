# Lewistown elevation-data pipeline

The PSP map is 512 x 512 game tiles, each 2.4 m wide (1,228.8 m square).
The terrain source is the USGS 3DEP bare-earth DEM. The initial source target
is the current 1/3 arc-second product (about 10 m), which is appropriate for
broad street grades and hillsides at PSP scale. It will not reproduce curbs,
small retaining walls, or building pads.

## Bake the source data

Install Python 3, then:

```sh
python -m pip install requests rasterio numpy
python tools/fetch_lewistown_dem.py --center-lat VERIFIED_LAT --center-lon VERIFIED_LON --georef-verified
```

The script queries the official TNM Access API, downloads the intersecting DEM
tiles, mosaics them, resamples a 129 x 129 grid in UTM zone 18N, and writes
`src/terrain_data.h`. The generated grid stores elevations in decimetres
relative to the minimum sample, so the PSP renderer can use compact signed
16-bit values. Downloaded source tiles and the mosaic stay under `build/`
and are not committed.

## Source-map metadata audit

The checked-in tree currently contains the generated `src/map_data.c` and
`src/map_data.h`, but does not contain the referenced `tools/gen_map.py`
or a separate OSM bounds/transform manifest. The map header's generated-file
comment is therefore not enough to recover its geographic origin. Do not treat
the provisional center below as verified. Recover the exact source-map
bounding box and pixel/tile transform from the original map-generation source
or its archived inputs before baking and enabling a real DEM.

## Alignment requirement

The old default center (40.5990 N, 77.5710 W) was only an initial estimate and has
been removed. The downloader now requires explicit centre coordinates and a
--georef-verified acknowledgement. See docs/LEWISTOWN-GEOREFERENCE-AUDIT.md for the
repository-history findings and the outstanding alignment requirements. Before enabling terrain in gameplay, compare the map generator's
original geographic bounds and origin with these settings. Do not ship a DEM
that is shifted relative to roads/buildings.

## Runtime integration status

The PSP renderer now has a bilinear sampler for the 129 x 129 height grid.
Ground mesh vertices sample the grid, and sampled ground height is used by
terrain-aware building bases, road markings, railway details, trees,
streetlights, parked/moving cars, pedestrians, and the chase camera. The
checked-in grid is still deliberately flat (all zeroes), so no real USGS
elevation is visible in the game yet.

The remaining blocker is georeferencing: the original OSM map's geographic
bounding box and pixel/tile transform are absent from the checked-in source and
visible PSP branches. The explicit CLI acknowledgement is a safety interlock, not
proof of alignment. Recover the original generator or source inputs first, then
compare multiple known Lewistown landmarks and road alignments before enabling the
generated grid. See docs/LEWISTOWN-GEOREFERENCE-AUDIT.md.

## Source and attribution

Elevation source: U.S. Geological Survey, 3D Elevation Program (3DEP), via
The National Map / TNM Access. USGS 3DEP products are public domain. Credit:
"Data available from U.S. Geological Survey, National Geospatial Program."
