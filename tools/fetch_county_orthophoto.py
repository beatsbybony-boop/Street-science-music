#!/usr/bin/env python3
"""Export current Mifflin County orthophoto imagery for the fresh Lewistown map."""
import argparse
import json
import urllib.parse
import urllib.request
from pathlib import Path

SERVICE = "https://gis.mifflincountypa.gov/arcgis/rest/services/Mifflin_Imagery/MapServer/export"


def export_image(bbox, size):
    if len(bbox) != 4 or bbox[0] >= bbox[2] or bbox[1] >= bbox[3]:
        raise ValueError("bbox must be xmin,ymin,xmax,ymax with positive area")
    if size < 256 or size > 4096:
        raise ValueError("image size must be between 256 and 4096")
    params = {
        "bbox": ",".join(map(str, bbox)), "bboxSR": "3857", "imageSR": "3857",
        "size": f"{size},{size}", "format": "jpg", "transparent": "false",
        "f": "image"
    }
    url = SERVICE + "?" + urllib.parse.urlencode(params)
    request = urllib.request.Request(url, headers={"User-Agent": "StreetSciencePSP-map-builder/1.0"})
    with urllib.request.urlopen(request, timeout=120) as response:
        payload = response.read()
        content_type = response.headers.get("Content-Type", "")
    if not payload.startswith(b"\xff\xd8") and "image/jpeg" not in content_type.lower():
        raise RuntimeError("County imagery export did not return a JPEG image")
    return payload


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bbox", nargs=4, type=float, required=True)
    parser.add_argument("--size", type=int, default=2048)
    parser.add_argument("--out", default="build/lewistown_county_orthophoto.jpg")
    args = parser.parse_args()
    data = export_image(args.bbox, args.size)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)
    print(json.dumps({"source": SERVICE, "bbox_epsg3857": args.bbox,
                      "image_size": [args.size, args.size], "bytes": len(data),
                      "crs": "EPSG:3857", "file": str(out)}, indent=2))


if __name__ == "__main__":
    main()
