HR-9 MONSOON -- the MSR's light machine gun for Strategy maps, made in Blender and built onto the M60's with SMAK
=================================================================================================================

An original design (no real gun or other game's gun copied), the big sister of the HR-7 Halcyon in the same paint. Its own shape:
a long pale handguard with a row of cooling slots and a roof over it, a carry handle, a sealed ceramic ammunition box under the
receiver with a lit window, a short belt of brass rounds up the left side, a feed cover, an open stock, and a bipod folded
forward under the barrel.
Donor: v_, p_ and w_m60.mdl. Its arms, bones and every animation stay, in their order; only its gun meshes are replaced.

WHAT IS HERE
  ts/models/h9/{v,p,w}_monsoon.mdl         first person, in another player's hand, on the floor
  ts/sound/h9/monsoon/fire.wav            the shot: heavy and controlled, with the belt's rattle and a slow bolt; arithmetic only, no recording
  ts/sprites/weapons/monsoon.spr          the weapon bar and buy menu picture (128 x 48, grey, additive)
  source/                               model_, paint_ and run_monsoon.py, and what they write: v_gun.json, p_gun.json, the PNGs
  build/                                models.mjs, make_sounds.py
  Shared, in export-weapons/smartpistol: source/blocks.py, paint.py, uvexport.py; build/smartgun.mjs, refkit.mjs, hudsprite.mjs.

THE PARTS AND THE BONES (v_m60 measured: cover the feed cover, hinged at its front; bullet1..bullet7 the belt; trigg the trigger)
  HM_frame     -> m60          receiver, stock, grip, guard, ammunition box       1308 tris
  HM_front     -> m60          handguard, foregrip, barrel, bipod, carry handle    876 tris
  HM_glow      -> m60          the strips, the front sight's light                  60 tris (fullbright, flag 4)
  HM_cover     -> cover        the feed cover (swings up in the reload)            200 tris
  HM_coverglow -> cover        its light                                            12 tris (fullbright)
  HM_round1..7 -> bullet1..7   the belt                                         7 x 72 tris
  HM_boxglow   -> m60          the rounds in the box's window                       24 tris (fullbright)
  HM_trigger   -> trigg        trigger                                              44 tris
  v_ gun: 3028 triangles. p_/w_: a lighter copy (HML_*), 852 triangles. Muzzle at 27.10, -2.85, -3.10 in v_ space (idle frame 0).
  In the donor's reload the bullet bones drop six units at the first frame and rise again at frames 52 to 60, and
  they swing while the gun is drawn and fired. So the ammunition box and its window are on m60; only the belt goes and comes back.
  The high part of the receiver and the cover end at x 4.6: nearer than 4 units the near plane cuts a view model open.
  Textures: v_ monsoon.bmp 512 x 512, monsoon_glow.bmp 128 x 128; p_/w_ monsoon_p.bmp 256 x 256, monsoon_p_glow.bmp 32 x 32.
  Attachments: 0 the muzzle, 1 six units ahead of it; the others are the donor's.

HOW TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/monsoon/source/run_monsoon.py        (Blender 5.3)
  node export-weapons/monsoon/build/models.mjs [--previews <folder>]
  python export-weapons/monsoon/build/make_sounds.py export-weapons/monsoon/ts/sound
  python tools/strategy/gun_sounds.py monsoon      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/monsoon/ts/models/h9/p_monsoon.mdl export-weapons/monsoon/ts/sprites/weapons/monsoon.spr [preview.png]
  Blender packs the seven like rounds' texture islands in a varying order, so v_monsoon.mdl's bytes can change from run to run (its look
  does not): take its size and hash from the file that ships, after the last build.
