# Lewistown façade and streetscape reference pack

This is the visual reference set for the PSP town model. Use it to guide identifiable
landmarks and the architectural families of the downtown blocks. These are reference
photographs and descriptions, not a claim that every image shows the current condition
of the building.

## Monument Square and the Market Street core

- [Mifflin County — Monument Square Streetscape Project](https://www.mifflincountypa.gov/planning/monument-square)
  - Monument Square is formed by Main and Market Streets and is surrounded by the
    historic courthouse and commercial buildings. Keep the square's real street
    relationships and civic character rather than treating it as a generic plaza.
- [Fosnot-Wilson Building, 13 East Market Street](https://bpmproperty.com/fosnot-wilson-building/)
  - A 1917 corner landmark. The restored first floor exposes original leaded glass
    and oak woodwork. Give this property its own identifiable storefront treatment.
- [Montgomery Ward / Monument Square Center, 3 West Monument Square](https://sah-archipedia.org/buildings/PA-02-MI2)
  - Buff-brick Art Deco commercial building with a clock tower, green awnings,
    decorative glazed-tile panels, and ornamental upper-façade detailing. This
    should not be represented by the ordinary repeating shop texture.
- [Wollner Building, West Market Street](https://sah-archipedia.org/buildings/PA-02-MI3)
  - Red-brick commercial block with tall arched upper-storey windows and a strong
    horizontal cornice; useful as a distinct downtown building family.
- [Historic East Market Street storefront row](https://pahistoricpreservation.com/pennsylvania-at-risk-2016/)
  - Shows adjoining three- and four-storey masonry fronts, varied brick colours,
    narrow shop bays, large display windows, older signs, and a former bank with
    a prominent arched entrance. The photograph is historical and should not be
    treated as a current business directory.

## Street-level details

- [Lewistown downtown intersection reference](https://misc.icarusfilms.com/presskit/dtd_pk.html)
  - Street-level view with mixed brick and painted façades, parked cars, traffic
    signals, utility poles, and overhead wires.
- [Borough town-hall presentation — business-property photographs](https://lewistownborough.com/wp-content/uploads/2023/03/TOWN-HALL-MEETING-02232023-1.pdf)
  - Includes street-level storefront photographs and visible sign details for
    properties including 15 East Market, 16 East Market, and 145 East Market.
    Use individual photographs only for their matching properties.

## Implementation rules

1. Keep the existing OpenStreetMap-derived building footprints and street layout as
   the authoritative base. Do not move mapped buildings to make a façade fit.
2. Use the current deterministic façade variation as a fallback for ordinary,
   unidentified properties. It now breaks long frontage runs into narrower shop
   bays and varies window treatment, awnings, and cornice profiles without adding
   another large set of PSP textures.
3. Build bespoke geometry/material treatment for named landmarks from the references
   above. Prioritize the courthouse, Montgomery Ward building, Fosnot-Wilson building,
   and Wollner Building.
4. Do not invent business names or copy signs from an unrelated property. Add readable
   real-world signage only when the matching address/property is established.
5. Keep the design PSP-friendly: low polygon counts, shared materials, compact textures,
   and no per-frame allocations.

Reference audit date: 2026-12-07.
