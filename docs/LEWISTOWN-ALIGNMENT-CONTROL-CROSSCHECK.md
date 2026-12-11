# Lewistown alignment control cross-check

Audit date: 2026-12-11
Branch: `chatgpt-psp-map-integration`

## Decision

**NOT VERIFIED. Do not fit or shift the candidate from these points yet.**

The fresh candidate still uses a north-up EPSG:32618 grid, anchored at Monument Square
(40.59761, -77.57488), 5,000 m square, 512 x 512 cells (9.765625 m/cell).
The latest host-preview workflow completed successfully and exported the orthophoto
overlay and candidate renderer evidence. The overlay shows broad correspondence between
County road centerlines/building footprints and the County orthophoto. This is a
same-source visual QA check, not an independent geodetic validation.

## Independent-source cross-checks

The following public references were compared against the coordinate values already
used by the five-landmark candidate controls. Distances below are horizontal distances
between the published coordinate pairs after projection to EPSG:32618; they are not
candidate-map residuals and must not be interpreted as alignment error.

| Landmark | Existing candidate reference | Additional published reference | Difference | Interpretation |
|---|---|---|---:|---|
| Monument Square | 40.59761, -77.57488 | PA historical-marker listing gives 40.59761, -77.57488 | 0 m | Corroborates the origin coordinate; it is the anchor, not a holdout. |
| Embassy Theatre | Mapcarta/OSM point 40.59696, -77.57429 | coordinate published in the National Register listing index 40.596944, -77.576111 | about 154 m | Material disagreement. The NPS asset record confirms the address (6 S. Main St.) but its nomination PDF is not digitized; the indexed coordinate is not verified as a surveyed building point. Do not average the values or use it as a control. |
| Lewistown Station | 40.58820, -77.58030 | Mapcarta/OSM point 40.58819, -77.58010; Amtrak confirms the station address is 150 Helen Street | about 17 m between coordinate pairs | Plausible corroboration, but the Mapcarta point is OSM-derived and Amtrak's page supplies an address rather than an independent surveyed coordinate. |
| Mitchell Field | 40.59113, -77.56368 | Mapcarta/OSM point 40.59113, -77.56368 | 0 m | Same mapped point repeated; not an independent holdout. |
| Old Stone Arch Bridge | 40.58454, -77.55650 | National Register listing coordinate 40.58444, -77.55639 | about 14.5 m | Close cross-source agreement, but the published coordinate is rounded and not a survey monument coordinate. |
| Old Stone Arch Bridge marker | — | PHMC historical-marker listing coordinate 40.58467, -77.55741 | about 87 m from the NRHP bridge coordinate | The marker and bridge are distinct physical features; do not treat the marker coordinate as the bridge center. |

Sources:
- Mifflin County Monument Square project: https://www.mifflincountypa.gov/planning/monument-square
- PA historical-marker listing coordinates: https://en.wikipedia.org/wiki/List_of_Pennsylvania_state_historical_markers_in_Mifflin_County
- Embassy Theatre National Register record (address/record identity): https://npgallery.nps.gov/AssetDetail/NRIS/98000899
- Embassy Theatre public map point: https://mapcarta.com/N4708541985
- Lewistown Amtrak station address: https://www.amtrak.com/stations/lew.html
- Lewistown Station public map point: https://mapcarta.com/N7024572469
- Mitchell Field public map point: https://mapcarta.com/W119971834
- Old Stone Arch Bridge National Register coordinate as published in the listing: https://en.wikipedia.org/wiki/Old_Stone_Arch_Bridge_(Lewistown,_Pennsylvania)
- Old Stone Arch Bridge marker: https://www.hmdb.org/m.asp?m=24239

## NOAA NGS control screening

The latest alignment-evidence artifact contains 21 NGS marks with usable coordinates.
Four marks were provisionally selected for PID detail review (KW2925, KW2924, KW2920,
KW2918). The detailed review returns **zero checkpoint-ready marks**:
- the last recorded recoveries are old (2008 or 1935);
- one mark has a non-GOOD last condition;
- some lack suitable stability classification;
- none has a current field recovery or a surveyed tie to an identifiable orthophoto feature.

Do not use those marks as accepted fit or holdout points yet.

## Latest map-data cleanup

The runtime candidate builder previously merged every OSM flowline cell into the
full-tile water raster. This made 3,360 narrow-stream cells render as approximately
9.77 m square water tiles. The stream/waterbody separation fix (commit `be67b2f3be724d4069d3f902f25a007509375f71`)
separates the stream and waterbody rasters; regression tests passed in host-code smoke
and host-preview workflows. Streams remain available as a separate layer for later
narrow-channel rendering. This is a visual/data classification correction, not a
georeference change.

## Acceptance work still required

1. Resolve the Embassy Theatre coordinate disagreement by checking the NPS nomination
   map or a clearly identifiable building footprint/address entrance.
2. Recover at least three geographically distributed, current surveyed control marks
   (or equivalent authoritative surveyed points) for a fit.
3. Reserve at least two separate, geographically distributed points as holdouts.
4. Compute fit and holdout residuals in metres, plus rotation/scale/axis drift over the
   full 5 km extent.
5. Only if the holdout results meet a documented tolerance, mark alignment verified.
   Keep the current origin and runtime rollback path unchanged until then.

Current gates: `alignment_verified=false`; terrain baking remains unauthorized.


## Additional authoritative-source search (2026-12-11)

A further search identified two useful official resources, but neither has yet supplied
accepted control coordinates for this map:

- PennDOT's Surveying and Mapping Manual describes passive control marks and explicitly
  identifies PennDOT PAMS alongside NGS Data Explorer and NGS datasheets as a resource
  for locating survey-control marks. The current PAMS site exposes a Survey Control
  search by station name, project SR, and NGS PID. This is the next source to query for
  Mifflin County / Lewistown marks; merely finding the portal does not establish that
  any suitable marks exist in the 5 km map extent.
- PASDA lists a 2025 Mifflin County parcel dataset and links its ArcGIS REST service.
  Mifflin County also publishes its own GIS web mapping viewer and parcel viewer. These
  may help identify the parcel/building footprint corresponding to the Embassy Theatre's
  confirmed 6 South Main Street address. Parcel geometry is useful for resolving which
  building the address refers to, but parcel boundaries are assessment mapping and are
  not survey-control points.

The County's GIS data agreement explicitly says its data is representative and not for
legal use, and disclaims accuracy warranties. Treat parcel/footprint geometry as a
feature-identification aid, not a geodetic checkpoint.

Sources:
- PennDOT Surveying and Mapping Manual: https://www.pa.gov/content/dam/copapwp-pagov/en/penndot/documents/public/pubsforms/publications/pub%20122.pdf
- PennDOT PAMS Survey Control portal: https://www.surveycontrol.penndot.pa.gov/m.home.html
- PASDA 2025 Mifflin County parcels: https://www.pasda.psu.edu/uci/DataSummary.aspx?dataset=1791
- Mifflin County GIS web mapping: https://www.mifflincountypa.gov/gis/gis-web-mapping-e6e7ebd4f48c759be2a76b51e7892840
- Mifflin County GIS data agreement: https://www.mifflincountypa.gov/gis/gis-data-agreement

Next technical action: query PAMS for control stations in Mifflin County, then obtain
datasheets and check coordinate datum, survey method, recovery date, condition, and
distribution before considering any point for fit or holdout. In parallel, identify the
Embassy parcel/building footprint from County GIS and compare its actual footprint with
the two conflicting public map coordinates. Do not move the candidate origin based on
either unverified source.
