#!/usr/bin/env python3
"""Build transparent, photo-derived car sprites from the real-car reference photos.

These are 2D photo cutouts, not painted UV maps or synthetic 3D renders.
Run with: python tools/build_photo_sprint_sprites.py
Requires: requests, Pillow, rembg[cpu]
"""
from pathlib import Path
from io import BytesIO
import json, time, urllib.request
from PIL import Image, ImageOps
from rembg import remove, new_session

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets/vehicles/sprint-cars/photo-sprites"
SOURCES = [
    {"id":"mello-42","driver":"Kyle Petty","number":"42","url":"https://images.launchbox-app.com/914a23d7-c93a-479e-b90e-dde1893bb1b3.jpg","source":"LaunchBox image archive","note":"Actual Mello Yello #42 stock-car reference; not a sprint car."},
    {"id":"larson-57","driver":"Kyle Larson","number":"57","url":"https://staticg.sportskeeda.com/editor/2025/07/7a1a4-17529532477994-1920.jpg","source":"Sportskeeda","note":"Actual #57 sprint-car photo reference."},
    {"id":"macri-39m","driver":"Anthony Macri","number":"39M","url":"https://s.yimg.com/ny/api/res/1.2/YZJVJhRlcp3l90JHgT2GXw--/YXBwaWQ9aGlnaGxhbmRlcjt3PTk2MDtoPTY0MDtjZj13ZWJw/https%3A/media.zenfs.com/en/pennlive_com_articles_353/f5efda02b2b8e21397117ac830b2e384","source":"PennLive / Yahoo image CDN","note":"Actual #39M sprint-car photo reference."},
    {"id":"dietrich-48","driver":"Danny Dietrich","number":"48","url":"https://cdn.myracepass.com/images/v2/s1280x640-wN86rEqW4Fx1155598.jpg","source":"MyRacePass","note":"Actual #48 Weikert's sprint-car photo reference."},
    {"id":"deitz-23","driver":"Chase Dietz","number":"23","url":"https://chasedietzracing.com/cdn/shop/files/93D53A1A-B639-430A-BDF4-67FFD4086E16_1_102_o.jpg?v=1779396740&width=2000","source":"Chase Dietz Racing","note":"Actual #23 sprint-car photo reference."},
    {"id":"day-14","driver":"Corey Day","number":"14","url":"https://i0.wp.com/speedsport.com/wp-content/uploads/2025/08/DMP_4293.jpg?fit=1200%2C762&ssl=1","source":"SPEED SPORT","note":"Actual #14 sprint-car photo reference."},
    {"id":"abreu-24","driver":"Rico Abreu","number":"24","url":"https://motorsports.media/wp-content/uploads/2023/09/WOO_9232023_2.jpg","source":"Motorsports Media","note":"Actual #24 sprint-car photo reference; this is the photographed white/blue ShopRico livery, not the 2025 Kubota variant."},
    {"id":"gravel-2","driver":"David Gravel","number":"2","url":"https://i0.wp.com/speedsport.com/wp-content/uploads/2025/06/David-Gravel-Ohsweken-WoO-May-15-Julia-Johnson-Photos-162.jpg?fit=1200%2C800&ssl=1","source":"SPEED SPORT / Julia Johnson Photos","note":"Actual #2 Huset's Speedway sprint-car photo reference."},
]

def download(url):
    req = urllib.request.Request(url, headers={"User-Agent":"Mozilla/5.0 (compatible; StreetScienceAssetBuilder/1.0)"})
    with urllib.request.urlopen(req, timeout=45) as response:
        data = response.read()
    if len(data) < 12000:
        raise RuntimeError("Source image response is unexpectedly small")
    image = Image.open(BytesIO(data))
    image.load()
    return ImageOps.exif_transpose(image).convert("RGBA")

def main():
    OUT.mkdir(parents=True, exist_ok=True)
    session = new_session("u2net")
    manifest = []
    for item in SOURCES:
        print("Downloading", item["driver"], item["number"], flush=True)
        source = download(item["url"])
        # Remove the photographic background; preserve the actual photographed car.
        cutout = remove(source, session=session).convert("RGBA")
        alpha = cutout.getchannel("A")
        bbox = alpha.getbbox()
        if not bbox:
            raise RuntimeError("Background removal produced an empty cutout for " + item["id"])
        cutout = cutout.crop(bbox)
        # Keep the full car visible with transparent margins; never redraw or repaint it.
        cutout.thumbnail((960, 760), Image.Resampling.LANCZOS)
        canvas = Image.new("RGBA", (1024, 1024), (0, 0, 0, 0))
        canvas.alpha_composite(cutout, ((1024-cutout.width)//2, (1024-cutout.height)//2))
        path = OUT / (item["id"] + ".png")
        canvas.save(path, optimize=True)
        record = dict(item)
        record["file"] = path.name
        record["source_dimensions"] = list(source.size)
        record["sprite_dimensions"] = [1024, 1024]
        manifest.append(record)
        print("Wrote", path, flush=True)
        time.sleep(1)
    (OUT / "sources.json").write_text(json.dumps(manifest, indent=2) + "\n")
    # Contact sheet for immediate visual review by Claude.
    thumb = Image.new("RGBA", (4*512, 2*512), (40, 40, 44, 255))
    for i, item in enumerate(SOURCES):
        im = Image.open(OUT / (item["id"] + ".png")).convert("RGBA")
        im.thumbnail((480, 420), Image.Resampling.LANCZOS)
        x, y = (i % 4)*512 + (512-im.width)//2, (i // 4)*512 + 24
        thumb.alpha_composite(im, (x, y))
    thumb.convert("RGB").save(OUT / "contact-sheet.jpg", quality=92)
    print("Completed all eight photo-derived sprites.", flush=True)

if __name__ == "__main__":
    main()
