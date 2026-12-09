# OpenStreetMap reference integration

Status: **source integration and candidate street-name export committed; full-area fetch, renderer validation, and visual review pending GitHub Actions results**

The candidate pipeline now supplements Mifflin County GIS with OpenStreetMap ways over the same 5 km x 5 km Lewistown extent.

## Imported OSM features

- Drivable highway classes and their tags, including mapped street names.
- Active and disused railway ways.
- Waterway centerlines and mapped water polygons (including riverbank ways).

The importer requests bounded way geometry from the read-only Overpass API and reprojects coordinates from WGS84 to EPSG:3857, matching the County source files. County roads remain the alignment authority; OSM is supplemental and is not assumed to be more accurate than the County orthophoto.

## Pipeline

1. `tools/fetch_osm_reference.py` downloads OSM ways and emits road GeoJSON, hydro/rail vectors, and an audit with the OSM database timestamp and feature counts.
2. `tools/merge_osm_candidate_sources.py` combines County and OSM roads and hydro/rail layers without discarding source tags or street names.
3. The existing 512 x 512 candidate rasterizer and isolated runtime-map generator consume the combined geometry.
4. The host-preview workflow reruns map validation, orthophoto overlay rendering, terrain generation, candidate renderer compilation, and traffic smoke tests.

The merge audit reports the unique OSM street-name inventory. The fresh-map candidate now rasterizes named highway ways into the existing half-resolution street-label grid and emits the corresponding street-name string table into its isolated C candidate. This makes the names available to the game data model; visible roadside signage and player-facing street-name UI remain separate presentation work.

## Licensing and attribution

OpenStreetMap data is available under the Open Database License (ODbL). Any distribution using the imported OSM database must retain appropriate attribution:

**© OpenStreetMap contributors**

See https://www.openstreetmap.org/copyright and https://www.openstreetmap.org.

## Known limits

- Overpass availability and response size can vary; the importer retries two public instances.
- Relation-only multipolygon water features are not reconstructed by this first pass.
- OSM geometry can be missing or misaligned; County aerial imagery and County building footprints remain the spatial checks.
- The candidate remains isolated. This change does not replace the shipped runtime map or bake the candidate terrain into the PSP runtime.
