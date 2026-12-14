# Monument Square reconstruction brief

Status: reference-locked design brief; implementation must preserve the accepted 5 km map transform.

## Geographic anchor and street geometry

- Monument Square is the Main Street / Market Street intersection in central Lewistown.
- Keep the existing north-up EPSG:32618 candidate transform and its Monument Square anchor. Do not shift the map to make a scene composition fit.
- Existing landmark control: Monument Square at longitude -77.57488, latitude 40.59761; candidate raster tile 216,128. This is a map-control location, not a substitute for the actual monument-island footprint.
- Treat the square as a real four-way urban junction with a small central memorial island, not as an oversized empty plaza.
- Preserve the mapped approaches and neighboring block footprints. Verify curb returns, crosswalk placement, sidewalk widths and island boundaries against current aerial/Street View before editing raster geometry.

## Required visual landmarks

1. **Soldiers' and Sailors' Monument / central island**
   - The memorial was erected in 1906 and rededicated in 1969.
   - Model a recognizable stone memorial with a substantial stepped base, tall central shaft/column and sculptural top. Do not substitute a generic fountain or statue.
   - Keep the Lincoln Stone memorial detail as a small ground-level feature only if its exact position can be confirmed from a photo/map reference.
2. **Historic Mifflin County Courthouse**
   - Treat as the civic anchor on the square, with its own massing, roofline, masonry, entrance and window rhythm. Do not reuse a generic shop façade.
3. **Monument Square Center, 3 West Monument Square**
   - Former Montgomery Ward building, dating to 1929; model as a distinctive Art Deco commercial landmark.
   - Reference notes identify buff brick, clock tower, green awnings, glazed-tile panels and ornamental upper-façade detailing.
4. **Fosnot-Wilson Building, 13 East Market Street**
   - Distinct 1917 corner building at the northeast corner of the square.
   - Preserve its corner massing and narrow historic storefront character; do not assign unrelated modern business signage.
5. **Wollner Building, 16 West Market Street**
   - Distinct red-brick commercial building with tall arched upper-storey windows and a strong cornice.
6. **Surrounding frontage**
   - Keep adjoining three- and four-storey masonry commercial fronts as individual building widths and rooflines, with narrow storefront bays, display windows, transoms, doors, cornices and varied brick/stone finishes.

## Streetscape and traffic

- Follow the County Monument Square Streetscape Project: sidewalks, street trees, street lighting, crosswalks, benches, planters and outdoor café areas are documented elements.
- The central island's proposed redesign was reduced after public feedback; do not invent a large pedestrian plaza or remove the memorial island.
- Use plausible curb radii and crosswalks that connect to the actual sidewalks. Preserve vehicle circulation through the intersection.
- Use parked cars, traffic signals, utility poles and overhead wires selectively; avoid clutter that blocks the memorial or storefront silhouettes.

## Reference links

- Google Maps location: https://www.google.com/maps/search/?api=1&query=Monument+Square%2C+Lewistown%2C+PA
- Mifflin County Monument Square Streetscape Project: https://www.mifflincountypa.gov/planning/monument-square
- Monument Square history and historic memorial photographs: https://bpmproperty.com/monument-square-center/monument-square/
- Live webcam overlooking the square: https://bpmproperty.com/monument-square-center/webcam/
- Fosnot-Wilson Building history and historic storefront photographs: https://bpmproperty.com/fosnot-wilson-building/history/
- Monument Square Center / former Montgomery Ward building: https://bpmproperty.com/monument-square-center/
- Historic East Market Street photographs: https://commons.wikimedia.org/wiki/Category:Lewistown,_Pennsylvania

## Build and verification sequence

1. Inspect current Google Maps aerial and Street View around the Main/Market intersection, using the County plan and historic photo references as cross-checks.
2. Compare the actual island, road approaches, curb lines, sidewalks and individual building footprints against the candidate raster. Record any mismatch before changing geometry.
3. Give the courthouse, memorial, Monument Square Center, Fosnot-Wilson and Wollner Building dedicated landmark treatments, anchored to their real footprints.
4. Render a dedicated square-level preview from multiple approach directions, not only the existing downtown spawn screenshot.
5. Run host map/traffic/collision smoke tests and PSP build. Report the exact tested commit and artifact. Do not claim physical PSP testing.

## Accuracy guardrails

- The screenshot labelled downtown driving is not proof that the camera is at Monument Square.
- Do not infer exact building addresses from the nearest map tile alone.
- Do not copy a sign from one building onto another.
- Keep unknown details generic until a matching photo, map location or property source confirms them.
- Google Maps imagery is a visual reference, not a license to redistribute its tiles or imagery as game textures. Recreate the observed geometry and architecture with original game assets.
