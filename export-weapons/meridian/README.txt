HR-11 MERIDIAN -- the MSR's sniper rifle for Strategy maps, made in Blender and built onto the M82's with SMAK
==============================================================================================================

An original design (no real gun or other game's gun copied), the long sister of the HR-7 Halcyon in the same paint. Its own shape:
a squared optic grown out of the receiver, with a blue lens at each end and a slanted front hood; a shroud split into an upper and
a lower blade with the thin barrel bare between them; a slim two-part brake; a skeletal stock with a pale cheek rest.
Donor: v_, p_ and w_m82.mdl. Its arms, bones and the order of its animations stay; its gun meshes are replaced
and the first-person animations are the Meridian's own (below).

WHAT IS HERE
  ts/models/h9/{v,p,w}_meridian.mdl         first person, in another player's hand, on the floor
  ts/sound/h9/meridian/fire.wav            the shot: one sharp crack, a deep punch, then the shot rolling away over open ground; arithmetic only, no recording
  ts/sprites/weapons/meridian.spr          the weapon bar and buy menu picture (128 x 48, grey, additive)
  source/                               model_, paint_ and run_meridian.py, and what they write: v_gun.json, p_gun.json, the PNGs
  build/                                models.mjs, make_sounds.py
  ts/sound/h9/meridian/{handle,magout,pouch,magin,bolt}.wav   the hands' sounds in the reload and the draw
  source/sound/                the CC0 recordings laid under them, with authors and links (SOURCES.md)
  build/anims.mjs, make_reload_sounds.py    the six first-person animations, and those sounds
  Shared, in tools/viewanim: what plays the animations' keys onto the arms, the contact sheets, the sound bodies (README.txt there).
  Shared, in export-weapons/smartpistol: source/blocks.py, paint.py, uvexport.py; build/smartgun.mjs, refkit.mjs, hudsprite.mjs.

THE PARTS AND THE BONES (v_m82 measured: caric the magazine, ottura the bolt, Bone49 the trigger)
  HE_frame   -> m82      receiver, grip, guard, stock                936 tris
  HE_front   -> m82      handguard, the shroud's blades, barrel      624 tris
  HE_optic   -> m82      the optic                                   332 tris
  HE_glow    -> m82      the lenses, the strips, the split's lights  120 tris (fullbright, flag 4)
  HE_mag     -> caric    magazine and its foot                        88 tris
  HE_magglow -> caric    the rounds' window                           24 tris (fullbright)
  HE_bolt    -> ottura   the bolt's plate and handle on the right    132 tris (runs back with a shot)
  HE_trigger -> Bone49   trigger                                      44 tris
  v_ gun: 2300 triangles. p_/w_: a lighter copy (HEL_*), 668 triangles. Muzzle at 50.40, -4.90, -5.18 in v_ space (idle frame 0).
  Textures: v_ meridian.bmp 512 x 512, meridian_glow.bmp 128 x 128; p_/w_ meridian_p.bmp 256 x 256, meridian_p_glow.bmp 32 x 32.
  Attachments: 0 the muzzle, 1 six units ahead of it; the others are the donor's.

HOW TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/meridian/source/run_meridian.py        (Blender 5.3)
  node export-weapons/meridian/build/models.mjs [--previews <folder>]
  python export-weapons/meridian/build/make_sounds.py export-weapons/meridian/ts/sound
  python tools/strategy/gun_sounds.py meridian      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  python export-weapons/meridian/build/make_reload_sounds.py export-weapons/meridian/ts/sound      (needs pysdt, numpy and ffmpeg)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/meridian/ts/models/h9/p_meridian.mdl export-weapons/meridian/ts/sprites/weapons/meridian.spr [preview.png]
  Shipping after a change to the v_ model: as export-weapons/halcyon/README.txt says.

THE ANIMATIONS (build/anims.mjs; frames at the sequence's own rate)
  A precise gun, handled calmly: no hand has to force anything, and everything ends on a click.
  Reload  2.0 s, the game's own. The magazine is drawn out in the palm (14) and the bolt opens on its stop (17); the new one, its lit window
          to the eye, finds its lip (38) and clicks home (42); the bolt is let go and glides home by itself (44.5 to 48).
  Shot    one straight push back and a slow, even return; it is on its line again well inside the 1.0 s to the next shot. The last round
          leaves the bolt open (shoot2, block 6 in ts_weapon_info.cpp).
  Idle    a loop of exactly 3 s, the time after which the game starts it again.
