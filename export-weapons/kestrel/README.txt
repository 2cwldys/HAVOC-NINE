HR-3 KESTREL -- the MSR's submachine gun for Strategy maps, made in Blender and built onto the MP5K's with SMAK
===============================================================================================================

An original design (no real gun or other game's gun copied), the small sister of the HR-7 Halcyon in the same paint: pale
blue-grey ceramic plates over a dark core, navy bands, blue light. Its own shape: a short split shroud with a beaked nose over a
stub of a barrel, a foregrip with a pale foot, a slim raked magazine with a round lit window, twin-eared open sights with blue
dots, and a short open brace behind the receiver.
Donor: v_, p_ and w_mp5k.mdl. Its arms and bones stay; the animations are this gun's own, under the donor's numbers and names.

WHAT IS HERE
  ts/models/h9/{v,p,w}_kestrel.mdl         first person, in another player's hand, on the floor
  ts/sound/h9/kestrel/fire.wav            the shot: short, dry and quick, hardly any tail; arithmetic only, no recording
  ts/sound/h9/kestrel/ the hands' sounds in the reload and the draw: magout, pouch, magin, rack, handle (build/make_reload_sounds.py)
  ts/sprites/weapons/kestrel.spr          the weapon bar and buy menu picture (128 x 48, grey, additive)
  source/                               model_, paint_ and run_kestrel.py, and what they write: v_gun.json, p_gun.json, the PNGs
  build/                                models.mjs, make_sounds.py
  build/anims.mjs, make_reload_sounds.py   the first person's animations and the hands' sounds; tools/viewanim plays and draws them
  source/sound/              the CC0 recordings under the hands' sounds (SOURCES.md)
  Shared, in export-weapons/smartpistol: source/blocks.py, paint.py, uvexport.py; build/smartgun.mjs, refkit.mjs, hudsprite.mjs.

THE PARTS AND THE BONES (v_mp5k measured: car the magazine, ott the cocking handle on the left side, grill the trigger)
  HK_frame   -> mp5     receiver, shroud, grips, guard, brace, barrel, sights   1600 tris
  HK_glow    -> mp5     the strips, the shroud's lights, the sights' dots         84 tris (fullbright, flag 4)
  HK_mag     -> car     magazine, its foot and the window's frame                368 tris
  HK_magglow -> car     the rounds behind the round window                        88 tris (fullbright)
  HK_bolt    -> ott     cocking handle, in the shroud's slot                      88 tris
  HK_trigger -> grill   trigger                                                   44 tris
  v_ gun: 2272 triangles. p_/w_: a lighter copy (HKL_*), 768 triangles. Muzzle at 24.54, -6.15, -4.00 in v_ space (idle frame 0).
  Textures: v_ kestrel.bmp 512 x 512, kestrel_glow.bmp 128 x 128; p_/w_ kestrel_p.bmp 256 x 256, kestrel_p_glow.bmp 32 x 32.
  Attachments: 0 the muzzle, 1 six units ahead of it; the others are the donor's.

THE ANIMATIONS (build/anims.mjs)
  Reload  79 frames at 35, 2.26 s of the 2.3 s the game waits. A turn of the wrist throws the empty magazine out (7 to 9) while the left hand
          goes to the pouch; the new one goes up in one push (home at 36); two fingers flick the cocking handle (45 to 48). Dry or not.
  Shots   four frames each at 0.066 s: a buzz, not a kick. The table plays one sequence for all of them (reTS/dlls/ts_weapon_info.cpp).
  Second stance   one-handed, as the MP5K's is; its reload brings the left hand up only for its work.
  Shipping a changed v_ model: ../halcyon/README.txt, SHIPPING.

HOW TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/kestrel/source/run_kestrel.py        (Blender 5.3)
  node export-weapons/kestrel/build/models.mjs [--previews <folder>]
  python export-weapons/kestrel/build/make_sounds.py export-weapons/kestrel/ts/sound
  python tools/strategy/gun_sounds.py kestrel      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  python export-weapons/kestrel/build/make_reload_sounds.py export-weapons/kestrel/ts/sound      (needs pysdt, numpy and ffmpeg)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/kestrel/ts/models/h9/p_kestrel.mdl export-weapons/kestrel/ts/sprites/weapons/kestrel.spr [preview.png]
