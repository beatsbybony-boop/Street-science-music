#!/usr/bin/env python3
"""Fetch independent 2022 USDA NAIP orthophoto for Lewistown alignment QA.

NAIP imagery is independent of Mifflin County's road/orthophoto GIS source.
It is a visual cross-check only: published service metadata describes nominal
0.3-0.6 m imagery and NAIP program horizontal accuracy of about +/-5 m
relative to reference DOQQs. It is not a survey-control substitute.
"""
import argparse
import json
import urllib.parse
import urllib.request
import time
from pathlib import Path

SERVICE = ("https://imagery.geoplatform.gov/iipp/rest/services/"
           "NAIP/NAIP2022_CONUS/ImageServer/exportImage")


def export_image(bbox, size, opener=urllib.request.urlopen):
    if len(bbox) != 4 or bbox[0] >= bbox[2] or bbox[1] >= bbox[3]:
        raise ValueError("bbox must be xmin,ymin,xmax,ymax with positive area")
    if size < 256 or size > 4096:
        raise ValueError("image size must be between 256 and 4096")
    params = {
        "bbox": ",".join(map(str, bbox)),
        "bboxSR": "3857", "imageSR": "3857",
        "size": f"{size},{size}", "format": "jpg",
        "pixelType": "U8", "interpolation": "RSP_BilinearInterpolation",
        "f": "image",
    }
    request = urllib.request.Request(
        SERVICE + "?" + urllib.parse.urlencode(params),
        headers={"User-Agent": "StreetScience-Lewistown-Independent-Imagery-QA/1.0"},
    )
    last_error = None
    for attempt in range(3):
        try:
            with opener(request, timeout=120) as response:
                payload = response.read()
                content_type = response.headers.get("Content-Type", "")
            break
        except (urllib.error.URLError, TimeoutError) as exc:
            last_error = exc
            if attempt == 2:
                raise
            time.sleep(5 * (attempt + 1))
    else:
        raise RuntimeError("NAIP imagery export failed after retries") from last_error
    if not payload.startswith(b"\xff\xd8") and "image/jpeg" not in content_type.lower():
        raise RuntimeError("NAIP export did not return a JPEG image")
    return payload


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bbox", nargs=4, type=float, required=True,
                        metavar=("XMIN", "YMIN", "XMAX", "YMAX"))
    parser.add_argument("--size", type=int, default=2048)
    parser.add_argument("--out", default="build/lewistown_naip_2022.jpg")
    args = parser.parse_args()
    data = export_image(args.bbox, args.size)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)
    report = {
        "source": SERVICE, "imagery": "USDA NAIP 2022",
        "bbox_epsg3857": args.bbox, "image_size": [args.size, args.size],
        "bytes": len(data), "crs": "EPSG:3857",
        "nominal_ground_sample_distance_m": "0.3-0.6",
        "published_program_horizontal_accuracy_m": 5.0,
        "use": "independent visual cross-check only; not survey control",
        "file": str(out),
    }
    out.with_suffix(".json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
