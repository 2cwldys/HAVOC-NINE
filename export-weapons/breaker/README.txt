S-12 BREAKER -- the common shotgun of the Strategy maps, made in Blender and built onto the M3's models with SMAK
=================================================================================================================

An original design (no real gun or other game's gun copied): a stout dark receiver, a wide barrel under a heat shield of
separate slats, a short magazine tube with a fat cap, a block at the muzzle, tan grip, ribbed tan forend and an open tan stock,
and a rack of four shells on the receiver's left. One dim white-green dot on the front sight. Both sides carry it.

WHAT IS HERE
  ts/models/h9/v_breaker.mdl   first person: the M3's v_ model (its arms and 40 bones) with its gun meshes emptied, the
                               Breaker put on the gun's bones, and 11 animations of its own in the donor's order
  ts/models/h9/p_breaker.mdl   in another player's hand     ts/models/h9/w_breaker.mdl   on the floor
  ts/sound/h9/breaker/fire.wav the shot, synthesised        ts/sprites/weapons/breaker.spr   the weapon bar's picture
  ts/sound/h9/breaker/{rack,insert,handle}.wav   the forend's stroke, a shell going in, the draw
  source/                      the Python that builds and paints the gun, the pictures and triangles it writes
  source/sound/                the CC0 recordings laid under those sounds, with authors and links (SOURCES.md)
  build/                       models.mjs, anims.mjs (the 11 first-person animations), make_sounds.py, make_reload_sounds.py
  Shared, in tools/viewanim: what plays the animations' keys onto the arms, the contact sheets, the sound bodies (README.txt there).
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
  emptied. The rack stands behind x = 10.6 because the M3's loading hand passed the receiver's left side ahead of that.

HOW TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/breaker/source/run_breaker.py
  node export-weapons/breaker/build/models.mjs [--previews <folder>]
  python export-weapons/breaker/build/make_sounds.py export-weapons/breaker/ts/sound
  python tools/strategy/gun_sounds.py breaker      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  python export-weapons/breaker/build/make_reload_sounds.py export-weapons/breaker/ts/sound      (needs pysdt, numpy and ffmpeg)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/breaker/ts/models/h9/p_breaker.mdl \
       export-weapons/breaker/ts/sprites/weapons/breaker.spr [preview.png]
  models.mjs lays the w_ model itself: the M3's w_ gun is not the same mesh as its p_ gun, so smartgun.mjs's fit finds no
  corners in common. It uses the donor's own directions, length, middle and lowest point. It rests on the shell rack.
  Shipping after a change to the v_ model: as export-weapons/halcyon/README.txt says.

THE ANIMATIONS (build/anims.mjs; frames at the sequence's own rate)
  The game plays a shot and a rack by turns, 0.225 s apart, and the reload as three sequences of 0.3 s: open, one insert for each shell,
  close. The client blends two different sequences for 0.2 s, so at 0.1 s half of a key shows: the kick and the stroke are keyed about
  twice as long as they are seen. Look at them blended, not alone.
  Shot, rack   60 frames a second. The kick is up by 0.05 s; the forend is back at 0.10 s and home at 0.19 s, with its sound.
  Reload       the gun is laid over, its loading port towards the eye. An insert begins and ends with a shell's nose in the port, so that
               the click the code plays at its start, and the catch 0.13 s after, are seen as well. The close sends the last one in, takes
               the forend and gives it one stroke (18 to 29.5).
  Place        0.65 units to the right of the M3's: nearer than 4 units the near plane cuts the stock open, and there it is off the screen.
  Idle         a loop of exactly 3 s, the time after which the game starts it again. idle and idle2, shootsemi and shootpump, pump and
               pump2 are equal.
