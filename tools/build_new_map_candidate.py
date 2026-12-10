#!/usr/bin/env python3
"""Rasterize official County road centerlines into an isolated fresh-map candidate.

The candidate uses a documented 5 km square centered on Monument Square.
It is a road-layer prototype only: it does not overwrite runtime map data.
"""
import argparse
import csv
import json
import math
from pathlib import Path
from pyproj import Transformer

SIZE = 512
RADIUS_M = 2500.0
METRES_PER_TILE = 2 * RADIUS_M / SIZE


def read_anchor(path):
    with Path(path).open(newline="", encoding="utf-8") as stream:
        for row in csv.DictReader(stream):
            if row.get("name") == "Monument Square":
                return float(row["longitude"]), float(row["latitude"])
    raise ValueError("Monument Square anchor missing")


def iter_lines(geometry):
    kind = geometry.get("type")
    coords = geometry.get("coordinates", [])
    if kind == "LineString":
        yield coords
    elif kind == "MultiLineString":
        yield from coords


def rasterize_segment(grid, a, b, width=0):
    dx, dy = b[0] - a[0], b[1] - a[1]
    steps = max(1, int(math.ceil(max(abs(dx), abs(dy)) * 2)))
    for step in range(steps + 1):
        t = step / steps
        x = int(round(a[0] + dx * t))
        y = int(round(a[1] + dy * t))
        for oy in range(-width, width + 1):
            for ox in range(-width, width + 1):
                xx, yy = x + ox, y + oy
                if 0 <= xx < SIZE and 0 <= yy < SIZE:
                    grid[yy][xx] = 1


def rasterize_ring(grid, ring, to_utm, origin, value=1):
    projected = []
    for point in ring:
        east, north = to_utm.transform(float(point[0]), float(point[1]))
        tx = (east - origin[0] + RADIUS_M) / METRES_PER_TILE
        ty = (RADIUS_M - (north - origin[1])) / METRES_PER_TILE
        projected.append((tx, ty))
    if len(projected) < 3:
        return
    min_y = max(0, int(math.floor(min(p[1] for p in projected))))
    max_y = min(SIZE - 1, int(math.ceil(max(p[1] for p in projected))))
    for y in range(min_y, max_y + 1):
        scan_y = y + 0.5
        intersections = []
        for a, b in zip(projected, projected[1:] + projected[:1]):
            if (a[1] <= scan_y < b[1]) or (b[1] <= scan_y < a[1]):
                intersections.append(a[0] + (scan_y - a[1]) * (b[0] - a[0]) / (b[1] - a[1]))
        intersections.sort()
        for left, right in zip(intersections[0::2], intersections[1::2]):
            x0 = max(0, int(math.ceil(left - 0.5)))
            x1 = min(SIZE - 1, int(math.floor(right - 0.5)))
            for x in range(x0, x1 + 1):
                grid[y][x] = value


def rasterize_polygon(grid, rings, to_utm, origin):
    if not rings:
        return
    rasterize_ring(grid, rings[0], to_utm, origin, 1)
    # Preserve courtyards and other interior voids in mapped building/water
    # polygons instead of incorrectly filling every exterior ring solid.
    for hole in rings[1:]:
        rasterize_ring(grid, hole, to_utm, origin, 0)


def iter_polygons(geometry):
    kind = geometry.get("type")
    coords = geometry.get("coordinates", [])
    if kind == "Polygon":
        yield coords
    elif kind == "MultiPolygon":
        yield from coords


def road_label(properties):
    """Resolve a usable street label from OSM or common County GIS schemas."""
    props = properties or {}
    # County-hosted layers have changed field aliases over time. Restrict
    # discovery to known road-name fields so unrelated attributes aren't
    # accidentally promoted to street signs.
    def first(*keys):
        for key in keys:
            value = props.get(key)
            if value is not None and str(value).strip():
                return str(value).strip()
        return ""

    direct = first("name", "street_name", "streetname", "road_name",
                   "roadname", "full_name", "fullname", "st_name",
                   "street", "road")
    if direct:
        return direct
    base = first("feat_name", "feature_name", "stname", "name_base",
                 "basename", "street_base")
    if not base:
        return ""
    prefix = first("prefix", "pre_dir", "predir", "st_pre_dir")
    suffix = first("dir_suffix", "postdir", "post_dir", "st_post_dir")
    return " ".join(part for part in (prefix, base, suffix) if part).strip()


def build(source, anchor, buildings=None, hydro_rail=None):
    to_utm = Transformer.from_crs("EPSG:3857", "EPSG:32618", always_xy=True)
    anchor_to_utm = Transformer.from_crs("EPSG:4326", "EPSG:32618", always_xy=True)
    ox, oy = anchor_to_utm.transform(*anchor)
    grid = [[0] * SIZE for _ in range(SIZE)]
    building_grid = [[0] * SIZE for _ in range(SIZE)]
    water_grid = [[0] * SIZE for _ in range(SIZE)]
    rail_grid = [[0] * SIZE for _ in range(SIZE)]
    stream_grid = [[0] * SIZE for _ in range(SIZE)]
    street_names = sorted({label for feature in source.get("features", [])
                           if (label := road_label(feature.get("properties")))})
    street_names = street_names[:221]
    street_ids = {name: index + 1 for index, name in enumerate(street_names)}
    street_grid = [[0] * (SIZE // 2) for _ in range(SIZE // 2)]
    kept, points = 0, 0
    for feature in source.get("features", []):
        for line in iter_lines(feature.get("geometry") or {}):
            projected = []
            for point in line:
                if len(point) < 2:
                    continue
                east, north = to_utm.transform(float(point[0]), float(point[1]))
                tx = (east - ox + RADIUS_M) / METRES_PER_TILE
                ty = (RADIUS_M - (north - oy)) / METRES_PER_TILE
                projected.append((tx, ty))
            touched = False
            for a, b in zip(projected, projected[1:]):
                if (max(a[0], b[0]) < -2 or min(a[0], b[0]) > SIZE + 2 or
                    max(a[1], b[1]) < -2 or min(a[1], b[1]) > SIZE + 2):
                    continue
                rasterize_segment(grid, a, b)
                touched = True
                points += 1
            props = feature.get("properties") or {}
            street_id = street_ids.get(road_label(props), 0)
            # County GIS uses feat_type=DR rather than OSM's highway tag.
            # Rasterize labels for both sources using the same half-resolution
            # label grid consumed by the runtime.
            if street_id and (props.get("highway") or props.get("feat_type") == "DR"):
                for a, b in zip(projected, projected[1:]):
                    ax, ay = a[0] / 2.0, a[1] / 2.0
                    bx, by = b[0] / 2.0, b[1] / 2.0
                    steps = max(1, int(math.ceil(max(abs(bx-ax), abs(by-ay)) * 2)))
                    for step in range(steps + 1):
                        t = step / steps
                        xx, yy = int(round(ax + (bx-ax)*t)), int(round(ay + (by-ay)*t))
                        if 0 <= xx < SIZE//2 and 0 <= yy < SIZE//2:
                            street_grid[yy][xx] = street_id
            if touched:
                kept += 1
    building_count = 0
    if buildings:
        for feature in buildings.get("features", []):
            geometry = feature.get("geometry") or {}
            touched = False
            for polygon in iter_polygons(geometry):
                if not polygon:
                    continue
                rasterize_polygon(building_grid, polygon, to_utm, (ox, oy))
                touched = True
            if touched:
                building_count += 1
    hydro_counts = {}
    hydro_source_counts = {}
    hydro_geometry_counts = {}
    hydro_missing_geometry_counts = {}
    if hydro_rail:
        for layer_name, target in (("waterbody", water_grid), ("active_rail", rail_grid),
                                   ("inactive_rail", rail_grid), ("rail_unknown", rail_grid), ("flowline", stream_grid)):
            features = hydro_rail.get("layers", {}).get(layer_name, [])
            hydro_source_counts[layer_name] = len(features)
            hydro_geometry_counts[layer_name] = sum(1 for feature in features if feature.get("geometry"))
            hydro_missing_geometry_counts[layer_name] = len(features) - hydro_geometry_counts[layer_name]
            layer_count = 0
            for feature in features:
                geometry = feature.get("geometry") or {}
                touched = False
                if layer_name == "waterbody":
                    for polygon in iter_polygons(geometry):
                        if polygon:
                            rasterize_polygon(target, polygon, to_utm, (ox, oy))
                            touched = True
                else:
                    for line in iter_lines(geometry):
                        projected = []
                        for point in line:
                            if len(point) < 2:
                                continue
                            east, north = to_utm.transform(float(point[0]), float(point[1]))
                            projected.append(((east - ox + RADIUS_M) / METRES_PER_TILE,
                                              (RADIUS_M - (north - oy)) / METRES_PER_TILE))
                        for a, b in zip(projected, projected[1:]):
                            rasterize_segment(target, a, b, width=1 if layer_name != "flowline" else 0)
                            touched = True
                if touched:
                    layer_count += 1
            hydro_counts[layer_name] = layer_count
    occupied = sum(sum(row) for row in grid)
    occupied_buildings = sum(sum(row) for row in building_grid)
    occupied_water = sum(sum(row) for row in water_grid)
    occupied_rail = sum(sum(row) for row in rail_grid)
    occupied_streams = sum(sum(row) for row in stream_grid)
    if kept < 10 or occupied < 100:
        raise ValueError(f"candidate road coverage suspiciously small: {kept} lines, {occupied} pixels")
    metadata = {
        "name": "Lewistown fresh-map road candidate",
        "source": "Mifflin County GIS roads_101326 FeatureServer + OpenStreetMap contributors",
        "osm_road_features": sum(1 for feature in source.get("features", []) if (feature.get("properties") or {}).get("source") == "OpenStreetMap"),
        "osm_named_road_features": sum(1 for feature in source.get("features", []) if (feature.get("properties") or {}).get("source") == "OpenStreetMap" and (feature.get("properties") or {}).get("name")),
        "osm_attribution": "© OpenStreetMap contributors",
        "source_crs": "EPSG:3857",
        "projected_crs": "EPSG:32618",
        "origin": {"name": "Monument Square", "longitude": anchor[0], "latitude": anchor[1]},
        "orientation": "north-up; +X east; raster row 0 is north",
        "bounds_local_m": [-RADIUS_M, -RADIUS_M, RADIUS_M, RADIUS_M],
        "width": SIZE, "height": SIZE,
        "metres_per_tile": METRES_PER_TILE,
        "road_features_with_in_extent_segments": kept,
        "building_features_rasterized": building_count,
        "occupied_building_pixels": occupied_buildings,
        "hydro_feature_counts": hydro_counts,
        "hydro_source_feature_counts": hydro_source_counts,
        "hydro_features_with_geometry": hydro_geometry_counts,
        "hydro_features_missing_geometry": hydro_missing_geometry_counts,
        "occupied_water_pixels": occupied_water,
        "occupied_rail_pixels": occupied_rail,
        "occupied_stream_pixels": occupied_streams,
        "street_name_count": len(street_names),
        "segments_rasterized": points,
        "occupied_road_pixels": occupied,
        "runtime_map_modified": False,
        "limitations": [
            "road and building footprint candidate; river mask, rail, terrain, and driving graph are separate pending layers",
            "5 km extent is a documented prototype window, not a claim that the oblique image supplies scale",
            "must be visually checked against orthographic imagery before runtime integration"
        ]
    }
    for layer_name, missing_count in hydro_missing_geometry_counts.items():
        if missing_count:
            metadata["limitations"].append(
                f"{layer_name}: {missing_count} of {hydro_source_counts[layer_name]} source features lack geometry; "
                "they were not rasterized and must be recovered before claiming complete hydro/rail coverage"
            )
    return {"metadata": metadata, "road_grid": grid, "building_grid": building_grid, "water_grid": water_grid, "rail_grid": rail_grid, "stream_grid": stream_grid, "street_grid": street_grid, "street_names": [""] + street_names}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--roads", required=True)
    parser.add_argument("--controls", default="data/lewistown_landmark_controls.csv")
    parser.add_argument("--buildings", help="County building-footprint GeoJSON in EPSG:3857")
    parser.add_argument("--hydro-rail", help="PA Atlas water and railroad JSON, geometries in EPSG:3857")
    parser.add_argument("--out", default="build/lewistown_new_map_candidate.json")
    args = parser.parse_args()
    source = json.loads(Path(args.roads).read_text(encoding="utf-8"))
    building_data = json.loads(Path(args.buildings).read_text(encoding="utf-8")) if args.buildings else None
    hydro_rail = json.loads(Path(args.hydro_rail).read_text(encoding="utf-8")) if args.hydro_rail else None
    result = build(source, read_anchor(args.controls), building_data, hydro_rail)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, separators=(",", ":")) + "\n", encoding="utf-8")
    print(json.dumps(result["metadata"], indent=2))


if __name__ == "__main__":
    main()
