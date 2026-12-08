# Lewistown aerial reference — visual reconstruction guide

Status: reference received from the project owner on 2026-12-08.
Image: 2048 x 2048 pixel aerial/oblique view supplied from the earlier Claude build workflow.

## What this reference establishes

This image is now the primary visual reference for the overall town layout. It shows a broad view of Lewistown and its surroundings, including:

- The Juniata River and its large bends across the southern part of the view.
- The dense downtown street grid north of the river.
- The highway interchange and sweeping approach ramps west/northwest of the downtown grid.
- The rail/industrial corridor and larger industrial buildings along the river.
- Residential street grids spreading north, northeast, east, and southwest from downtown.
- Open agricultural fields and wooded hills around the developed area.
- Large recreational/school grounds and playing fields in the northern part of the developed area.

These are visual anchors for checking the shape and relative placement of the reconstructed map. The river, interchange, downtown grid, and industrial riverfront should read as one coherent layout, not as independently placed scenery.

## What it does not establish

The supplied image has no visible coordinate grid, scale bar, north arrow, camera metadata, or control-point coordinates. Its perspective is oblique rather than a documented orthorectified map export. Therefore:

- Do not use raw image pixel distances as ground distances.
- Do not infer a north-up rotation from the image edges.
- Do not use this image alone to fit the game's affine tile-to-ground transform.
- Do not use it to relax the independent 8 m georeference check or 2.4 m runtime tile-scale gate.
- Do not bake LiDAR elevations from image appearance.

## Reconstruction and verification workflow

1. Keep the official Mifflin County road centerlines as the geographic source of truth for road geometry and names.
2. Use this image as a visual morphology check: compare the river bends, interchange shape, downtown grid, residential blocks, and industrial riverfront together.
3. Use current orthographic County/GIS imagery and identifiable road intersections to establish geographic control points. The supplied oblique image can help locate candidate areas, but it is not itself a surveyed control source.
4. Record the final game-map extent, projected CRS, origin, orientation, and metres-per-tile in a versioned manifest before importing replacement roads or terrain.
5. Compare the in-game camera view and minimap against this reference after the road foundation is rebuilt. Keep Middle Road Speedway as the previously authorized gameplay placement in a suitable open area, with a connecting road; do not pretend it lies inside the real-world extent shown here.

## Acceptance checklist for the rebuilt map

- The river has the same overall bend pattern and relationship to downtown.
- The highway interchange is on the correct side of the downtown grid and its ramps connect coherently.
- The downtown grid, rail/industrial corridor, and riverfront industry occupy the right relative positions.
- Residential blocks transition into fields and wooded slopes in the same broad pattern.
- The County road network and the visual reference agree at multiple separated intersections.
- The game scale, player movement, vehicle handling, collision, and camera distances remain internally consistent after any map-scale change.

This document records the reference and its safe use. It does not claim that the current runtime map has been aligned or replaced.
