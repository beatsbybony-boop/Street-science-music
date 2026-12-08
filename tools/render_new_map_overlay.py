#!/usr/bin/env python3
"""Render the fresh Lewistown candidate over County orthophoto for alignment QA."""
import argparse
import json
from pathlib import Path

import numpy as np
import rasterio
from PIL import Image
from pyproj import Transformer
from rasterio.transform import from_origin
from rasterio.warp import Resampling, reproject


def render(candidate_path, orthophoto_path, bbox, output_path):
    candidate = json.loads(Path(candidate_path).read_text(encoding="utf-8"))
    meta = candidate["metadata"]
    size = int(meta["width"])
    resolution = float(meta["metres_per_tile"])
    lon = float(meta["origin"]["longitude"])
    lat = float(meta["origin"]["latitude"])
    ox, oy = Transformer.from_crs("EPSG:4326", "EPSG:32618", always_xy=True).transform(lon, lat)
    target_transform = from_origin(ox - 2500.0, oy + 2500.0, resolution, resolution)

    source = np.asarray(Image.open(orthophoto_path).convert("RGB"))
    xmin, ymin, xmax, ymax = map(float, bbox)
    source_transform = from_origin(xmin, ymax, (xmax - xmin) / source.shape[1],
                                   (ymax - ymin) / source.shape[0])
    aerial_bands = np.zeros((3, size, size), dtype=np.uint8)
    for band in range(3):
        reproject(source=source[:, :, band], destination=aerial_bands[band],
                  src_transform=source_transform, src_crs="EPSG:3857",
                  dst_transform=target_transform, dst_crs="EPSG:32618",
                  resampling=Resampling.bilinear)
    image = np.moveaxis(aerial_bands, 0, -1).astype(np.float32)

    layers = [
        ("building_grid", np.array([255, 218, 45], dtype=np.float32)),
        ("water_grid", np.array([30, 145, 255], dtype=np.float32)),
        ("rail_grid", np.array([245, 245, 245], dtype=np.float32)),
        ("stream_grid", np.array([20, 220, 230], dtype=np.float32)),
        ("road_grid", np.array([235, 45, 40], dtype=np.float32)),
    ]
    for key, color in layers:
        mask = np.asarray(candidate[key], dtype=bool)
        image[mask] = image[mask] * 0.25 + color * 0.75

    output = Image.fromarray(np.clip(image, 0, 255).astype(np.uint8))
    output = output.resize((size * 2, size * 2), Image.Resampling.NEAREST)
    Path(output_path).parent.mkdir(parents=True, exist_ok=True)
    output.save(output_path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate", required=True)
    parser.add_argument("--orthophoto", required=True)
    parser.add_argument("--bbox", nargs=4, type=float, required=True,
                        metavar=("XMIN", "YMIN", "XMAX", "YMAX"),
                        help="Orthophoto bounds in EPSG:3857")
    parser.add_argument("--out", default="build/lewistown_alignment_overlay.png")
    args = parser.parse_args()
    render(args.candidate, args.orthophoto, args.bbox, args.out)
    print(json.dumps({"output": args.out, "candidate": args.candidate,
                      "crs": "EPSG:32618", "size": [1024, 1024]}))


if __name__ == "__main__":
    main()
