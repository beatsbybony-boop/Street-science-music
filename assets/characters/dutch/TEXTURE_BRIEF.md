Make a realistic texture atlas for a game character named Dutch.

FILE
- Paint over dutch_template.png (same box layout as the Mouse atlas).
- Output: exactly 1024x1024 PNG, opaque, named dutch_atlas.png.
- Repository: beatsbybony-boop/Street-science-music, branch claude/true-lewistown,
  folder assets/characters/dutch/

RULES
- This is a flat texture map, not a picture of a person. Keep every box at exactly the same
  position and size. Do not move, rotate, crop or add a background.
- Flat, even light: no strong shadows, highlights or perspective.
- The game shrinks it to 256x256 and 256 colors, so use bold, clear detail. Fine pores and thin lines vanish.
- No logos, brand names or text. Do not copy a real person or a character from another game.
- Style: realistic but slightly painted, like a PSP-era crime game.

WHO HE IS
An old dirt-track crew chief, 60s, lean, sunburned and suspicious. Grey stubble and moustache,
grey hair under a faded green seed-company cap (plain yellow patch, no lettering), deep creases.

BOXES (pixel positions: left, top to right, bottom)
1. HEAD (0,0 to 512,512). The head unrolled like a label round a can. Face centre is x=256.
   Keep these positions: eyebrows y=206; eyes at x=235 and x=277, y=238; nose tip y=302;
   mouth y=358; chin y=406; ears centred x=160 and x=352, y=260; cap down to about y=180.
   Back of the head is at the left and right edges, so those edges must match. Hair above,
   neck skin below. The eyes are separate 3D balls, so paint lids and sockets, not eyeballs.
2. SHIRT (512,0 to 1024,512). Faded tan short-sleeve work shirt, two flap pockets at x=700 and x=836,
   small open collar at the top centre (x=768), buttons down x=768. Grease stains, folds, stitching.
   Left and right edges must match (they meet at his back).
3. JEANS (0,512 to 512,1024). Dark blue denim that wraps round both legs. Brown leather belt
   from y=512 to y=552 with a brass buckle at x=256. Below it: denim weave, seams, creases.
4. SKIN (512,512 to 768,768). Plain skin with slight variation and a little arm hair. No features.
5. EYE (768,512 to 1024,768). Off-white eyeball with a brown iris and black pupil centred at x=896, y=640.
   Iris about 80 pixels across.
6. SHOE (512,768 to 768,1024). Dark brown leather work shoe, lighter sole below y=976.
7. SHORT SLEEVE (768,768 to 1024,1024). Same tan fabric as the shirt, darker cuff below y=944.
