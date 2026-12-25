# Photo-derived driver car sprites

This folder is generated from photographs of the actual cars. The build removes the photographic background and preserves the photographed vehicle as a transparent 2D PNG. It does **not** invent sponsor graphics, repaint the car, or render the existing low-detail OBJ.

## Build

The GitHub Actions workflow `.github/workflows/photo-sprint-sprites.yml` downloads the source photos, runs background removal, writes eight 1024x1024 transparent PNGs, and creates `contact-sheet.jpg` for review.

Run locally with:

```sh
python -m pip install "Pillow>=10" "rembg[cpu]>=2.0.60"
python tools/build_photo_sprint_sprites.py
```

## Important integration distinction

These are photo-based **2D sprites**. They are suitable for sprite-based vehicle presentation, garage/selection screens, or a camera-facing impostor. They are not UV texture maps for the 3D sprint-car mesh: a single photograph cannot correctly wrap the roof, opposite side, nose, tail, and wing onto that mesh. Claude should not claim these are 3D UV textures or silently replace the 3D car with a flat sprite in gameplay.

## Source and fidelity notes

Each image is a real photographic reference from the source listed in `sources.json`. Background removal is automated, so the contact sheet must be inspected for clipped wings, tires, or sponsor decals before integration. Kyle Petty's #42 Mello Yello reference is a stock car, not a real sprint car. Rico Abreu's linked image is the photographed white/blue ShopRico #24, not the 2025 Kubota variant. The photo sources remain subject to their respective rights and terms; this pack records source URLs and does not claim ownership.
