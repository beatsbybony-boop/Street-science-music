#!/usr/bin/env python3
"""Build a separate, north-up Lewistown road preview from County centerlines.

Input County GeoJSON is EPSG:3857. Output coordinates are local metres in
EPSG:32618 relative to the Monument Square geographic anchor. This is a
reference-map candidate only: it does not infer the legacy game's transform,
does not alter runtime map data, and does not claim Middle Road Speedway is
inside the selected preview extent.
"""
import argparse
import csv
import json
from pathlib import Path

from pyproj import Transformer


def load_anchor(controls_path, anchor_name):
    with Path(controls_path).open(newline="", encoding="utf-8") as stream:
        controls = list(csv.DictReader(stream))
    for row in controls:
        if row.get("name") == anchor_name:
            return float(row["longitude"]), float(row["latitude"])
    raise ValueError(f"anchor {anchor_name!r} not found in {controls_path}")


def lines_for_feature(geometry):
    kind = geometry.get("type")
    if kind == "LineString":
        return [geometry.get("coordinates", [])]
    if kind == "MultiLineString":
        return geometry.get("coordinates", [])
    return []


def clip_segment_to_square(a, b, radius_m):
    """Clip one local-metre segment to the square preview extent."""
    xmin = ymin = -radius_m
    xmax = ymax = radius_m
    dx, dy = b[0] - a[0], b[1] - a[1]
    t0, t1 = 0.0, 1.0
    for p, q in ((-dx, a[0] - xmin), (dx, xmax - a[0]),
                 (-dy, a[1] - ymin), (dy, ymax - a[1])):
        if abs(p) < 1e-12:
            if q < 0:
                return None
            continue
        t = q / p
        if p < 0:
            t0 = max(t0, t)
        else:
            t1 = min(t1, t)
        if t0 > t1:
            return None
    return ([a[0] + t0 * dx, a[1] + t0 * dy],
            [a[0] + t1 * dx, a[1] + t1 * dy])


def clip_polyline_to_square(points, radius_m):
    """Preserve every segment portion inside the preview, including crossings."""
    output, current = [], []
    for a, b in zip(points, points[1:]):
        clipped = clip_segment_to_square(a, b, radius_m)
        if clipped is None:
            if len(current) >= 2:
                output.append(current)
            current = []
            continue
        start, end = clipped
        if current and all(abs(current[-1][i] - start[i]) < 1e-6 for i in (0, 1)):
            if any(abs(current[-1][i] - end[i]) >= 1e-6 for i in (0, 1)):
                current.append(end)
        else:
            if len(current) >= 2:
                output.append(current)
            current = [start, end]
    if len(current) >= 2:
        output.append(current)
    return output


def build_preview(collection, anchor_lonlat, radius_m=2500.0):
    if not 250 <= radius_m <= 10000:
        raise ValueError("radius must be between 250 and 10000 metres")
    to_utm = Transformer.from_crs("EPSG:3857", "EPSG:32618", always_xy=True)
    anchor_to_utm = Transformer.from_crs("EPSG:4326", "EPSG:32618", always_xy=True)
    anchor_x, anchor_y = anchor_to_utm.transform(*anchor_lonlat)
    features = []
    for feature in collection.get("features", []):
        geometry = feature.get("geometry") or {}
        projected_lines = []
        for line in lines_for_feature(geometry):
            points = []
            for point in line:
                if len(point) < 2:
                    continue
                east, north = to_utm.transform(float(point[0]), float(point[1]))
                points.append([east - anchor_x, north - anchor_y])
            for clipped in clip_polyline_to_square(points, radius_m):
                projected_lines.append([[round(x, 2), round(y, 2)]
                                        for x, y in clipped])
        if not projected_lines:
            continue
        out_geom = ({"type": "LineString", "coordinates": projected_lines[0]}
                    if len(projected_lines) == 1 else
                    {"type": "MultiLineString", "coordinates": projected_lines})
        features.append({"type": "Feature",
                         "properties": feature.get("properties") or {},
                         "geometry": out_geom})
    metadata = {
        "name": "Lewistown County-road reference preview",
        "source": "Mifflin County GIS roads FeatureServer centerlines",
        "source_crs": "EPSG:3857",
        "output_crs": "EPSG:32618",
        "local_origin": {
            "name": "Monument Square",
            "longitude": anchor_lonlat[0],
            "latitude": anchor_lonlat[1],
            "definition": "UTM 18N coordinate of anchor is subtracted; local origin is [0,0]"
        },
        "orientation": "north-up; +X east, +Y north",
        "extent_local_m": [-radius_m, -radius_m, radius_m, radius_m],
        "extent_size_m": [2 * radius_m, 2 * radius_m],
        "feature_count": len(features),
        "georeference_status": "county_reference_preview_only",
        "legacy_game_alignment": "not_attempted",
        "runtime_map_modified": False,
        "middle_road_speedway_coverage": "not_verified",
        "warning": (
            "This is an independent County-road preview, not a replacement runtime map. "
            "The local origin is an explicit geographic anchor, not a fitted legacy-map "
            "transform. Roads are clipped by vertex window; inspect the preview before "
            "choosing final bounds or importing geometry."
        )
    }
    return {"type": "FeatureCollection", "name": metadata["name"],
            "crs": {"type": "name", "properties": {"name": "urn:ogc:def:crs:EPSG::32618"}},
            "metadata": metadata, "features": features}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--roads", required=True, help="County GeoJSON in EPSG:3857")
    parser.add_argument("--controls", default="data/lewistown_landmark_controls.csv")
    parser.add_argument("--anchor", default="Monument Square")
    parser.add_argument("--radius-m", type=float, default=2500.0)
    parser.add_argument("--out", default="build/lewistown_reference_preview.geojson")
    args = parser.parse_args()
    source = json.loads(Path(args.roads).read_text(encoding="utf-8"))
    anchor = load_anchor(args.controls, args.anchor)
    result = build_preview(source, anchor, args.radius_m)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result["metadata"], indent=2))


if __name__ == "__main__":
    main()
