S-12 BREAKER -- the common shotgun of the Strategy maps, made in Blender and built onto the M3's models with SMAK
=================================================================================================================

An original design (no real gun or other game's gun copied): a stout dark receiver, a wide barrel under a heat shield of
separate slats, a short magazine tube with a fat cap, a block at the muzzle, tan grip, ribbed tan forend and an open tan stock,
and a rack of four shells on the receiver's left. One dim white-green dot on the front sight. Both sides carry it.

WHAT IS HERE
  ts/models/h9/v_breaker.mdl   first person: the M3's v_ model (its arms, 40 bones, all 11 animations in their order) with
                               its gun meshes emptied and the Breaker put on the gun's bones
  ts/models/h9/p_breaker.mdl   in another player's hand     ts/models/h9/w_breaker.mdl   on the floor
  ts/sound/h9/breaker/fire.wav the shot, synthesised        ts/sprites/weapons/breaker.spr   the weapon bar's picture
  source/                      the Python that builds and paints the gun, the pictures and triangles it writes
  build/                       models.mjs, make_sounds.py
  Shared, in ../smartpistol: source/blocks.py, paint.py, uvexport.py; build/refkit.mjs, smartgun.mjs, hudsprite.mjs.

THE PARTS AND THE BONES (v_m3)
  SB_frame   -> m3        receiver, barrel, shield, tube, stock, grip, rack   2556 tris
  SB_glow    -> m3        the front sight's dot                                 12 tris (fullbright, flag 4)
  SB_pump    -> pompa     forend and its action bars                           484 tris (goes back 3.1 units with the hand)
  SB_bolt    -> winsozz   bolt and handle on the right                         132 tris (goes back with the forend)
  SB_shell   -> bossolo   the shell the hand loads                              72 tris (inside the receiver at rest)
  SB_trigger -> grill     trigger                                               68 tris
  v_ gun 3324 triangles; p_/w_ 860 (parts SBL_*, no loose shell). Muzzle at (33.34, -5.57, -2.90) in the v_ model's space at
  idle frame 0. Attachments 0 and 1: the muzzle and six units ahead of it; 2 and 3 the donor's. Scope and light bodies are
  emptied. The rack stands behind x = 10.6 because the loading hand passes the receiver's left side ahead of that.

HOW TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/breaker/source/run_breaker.py
  node export-weapons/breaker/build/models.mjs [--previews <folder>]
  python export-weapons/breaker/build/make_sounds.py export-weapons/breaker/ts/sound
  python tools/strategy/gun_sounds.py breaker      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/breaker/ts/models/h9/p_breaker.mdl \
       export-weapons/breaker/ts/sprites/weapons/breaker.spr [preview.png]
  models.mjs lays the w_ model itself: the M3's w_ gun is not the same mesh as its p_ gun, so smartgun.mjs's fit finds no
  corners in common. It uses the donor's own directions, length, middle and lowest point. It rests on the shell rack.
