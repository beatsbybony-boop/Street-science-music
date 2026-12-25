# Sprint-car sprite production task

Create and integrate eight driver-specific sprint-car sprites using the existing sprint-car OBJ/MTL model. Do not replace the model with generic illustrations and do not change gameplay code except what is needed to load the sprites.

## Required cars
1. #42 Kyle Petty Mello Yello tribute: black/green/yellow vintage Mello Yello-inspired scheme.
2. #57 Kyle Larson: white Silva Motorsports sprint-car scheme.
3. #39M Anthony Macri: red/white/black J&S Classics scheme.
4. #48 Danny Dietrich: white/orange Weikert's scheme.
5. #23 Chase Deitz: blue/black Mountain Ridge Metals scheme.
6. #14 Corey Day: black/blue/white scheme.
7. #24 Rico Abreu: 2025 Kubota Genuine Parts scheme, black/white/orange/red.
8. #2 David Gravel: black/orange Huset's Speedway scheme.

## Output and quality requirements
- Use the existing model and UV layout in assets/vehicles/sprint-cars/model/.
- Create eight separate high-resolution livery PNGs in the exact UV dimensions and map them in the model material. Preserve correct number placement on wing and side panels.
- Render eight separate transparent-background PNG sprites from the same three-quarter camera angle, with consistent scale, lighting, and shadow treatment. Use realistic materials, tires, wings, chassis, and cockpit; avoid cartoon/Roblox styling.
- Keep source liveries and rendered sprites in clearly named folders under assets/vehicles/sprint-cars/.
- Add a preview/contact sheet for review, but keep each car as its own individual sprite file.
- Add a manifest mapping driver, number, livery file, and sprite file. Update the asset-generation script/roster so all eight are included.
- Use Blender in headless mode if available; if not, install/use a suitable renderer in the build environment. Do not substitute flat generic artwork or claim photorealism if the render is not actually produced.
- Verify all eight files exist, have transparent backgrounds, and render correctly before committing.
- Commit changes on the ChatGPT branch only. Do not modify Claude's branch.
