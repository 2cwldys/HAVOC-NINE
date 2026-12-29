HR-7 HALCYON -- the MSR's assault rifle on Strategy maps: its models, made in Blender and built onto the M4A1's with SMAK
=================================================================================================

An original design (no real gun or other game's gun copied): pale armour plates over a dark core, navy panels, a blue light line
along the receiver, a raked magazine with an amber window and an open sight with a blue ring.
This folder holds only the art and the scripts that make it; the weapon's code and tables are in reTS\dlls\ts_weapon_info.cpp.

WHAT IS HERE
  ts/models/h9/{v,p,w}_halcyon.mdl   first person, in another player's hand, on the floor
  ts/sound/h9/halcyon/fire.wav       the shot, synthesised (build/make_sounds.py; stored four times too slow, as TS plays it)
  ts/sprites/weapons/halcyon.spr     the weapon bar and buy menu picture
  source/                            the Blender sources (Python, no hand edits), the painted pictures, the exported triangles
  build/                             models.mjs (SMAK; no studiomdl) and make_sounds.py
  Shared, in ../smartpistol: source/blocks.py, paint.py, uvexport.py and build/refkit.mjs, smartgun.mjs, hudsprite.mjs.

THE PARTS AND THE BONES (v_m4 at idle frame 0)
  HC_frame, HC_glow -> m4   HC_mag, HC_magglow -> car   HC_bolt -> ott   HC_trigger -> grill

HOW TO MAKE THEM AGAIN (from the repository's root, Git Bash; no window opens)
  "/c/Program Files/Blender Foundation/Blender 5.3/blender.exe" --background --factory-startup --python export-weapons/halcyon/source/run_halcyon.py
  node export-weapons/halcyon/build/models.mjs
  python export-weapons/halcyon/build/make_sounds.py export-weapons/halcyon/ts/sound
  Shipping it: ../smartpistol/README.txt, steps 5 and 6. A changed v_ model needs its size and hash in reTS\cl_dll\h9_ownweapons.cpp.

WHAT IS ORIGINAL
  The gun's shape, pictures and sound. The arms, bones and animations are the M4A1 model's.
