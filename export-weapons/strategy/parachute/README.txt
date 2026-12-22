ST_PARACHUTE -- HAVOC 9 Strategy mode's parachute: opens when a player who left a helicopter holds jump in the air
================================================================================================================================

Our own design. NOT installed: the .mdl stays in this folder until its code goes in.

  st_parachute.mdl   746 triangles, 42 bones, 389 KB; checked for goldsrc and xash, 0 errors, 0 warnings

Building:  node build\run.mjs [paint] [mdl] [previews]     (seconds, one thread; H9_HEAVY_LOCK picks the lock; it does not start
             beside a measurement)
  build\paint.py        Python with Pillow and numpy: the paints into work\ (not kept in git)
  build\parachute.mjs   source\*.bmp and st_parachute.mdl
  build\previews.mjs    previews\sheet.png, movement.png, details.png: with a player model from the game's folder under it

Where it goes   its origin is the player's back: the player's origin + (-9, 0, +12), turned with him (+x is his front). The straps
                end on his chest and the pack is on his back, so the player's own model needs no change
Size            the canopy 209 wide (y +-104.6), 81 deep, its cloth 106 to 171 above the origin
Sequences       0 open (16 frames, 30 a second: 0.5 s), 1 idle (49 frames, 12 a second, loops), 2 close (13 frames, 30 a second)
Skins           0 neutral, 1 MSR (blue), 2 Insurrection (red). Only the texture st_para_side.bmp changes: the five coloured cells.
                In skin 0 they are pale grey, so a tint gives any other side's colour
Attachments     0 toggle_l, 1 toggle_r: the steering handles on the rear risers

Known: tried in pictures only, never in the game. The player's arms are not raised to the toggles: there is no such player sequence.
