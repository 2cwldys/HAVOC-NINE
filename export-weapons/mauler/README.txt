KV-12 MAULER -- the insurgents' light machine gun on Strategy maps, made in Blender and built onto the M60's with SMAK
=========================================================================================================================

An original design (no real gun or other game's gun copied; no real name, logo or mark): a welded brute. A fat barrel jacket
with cooling fins, some rusted, and a flared flash hider; a gunmetal receiver with mismatched plates bolted on; an olive
sheet-metal ammunition box with a rusted strap, the belt going into it by a chute on the left; an olive feed cover with a
rusted patch; a pipe carry handle bent over to the left; bipod legs folded back along the jacket; cloth wound round both
grips; a bare recoil spring in front of the butt. Its lights are amber and small: a gauge that is the rear sight's housing
and a lamp on the box. The recipe is export-weapons/halcyon's; the shared tools are export-weapons/smartpistol's.

WHAT IS HERE
  ts/models/h9/v_mauler.mdl   first person: the M60's v_ model (its arms and 45 bones) with its gun emptied, the Mauler put on
                              the gun's bones, and six animations of its own in the donor's order
  ts/models/h9/p_mauler.mdl   in another player's hand (on Bip01 DX Mano, where the M60's p_ gun is)
  ts/models/h9/w_mauler.mdl   on the floor (lying as the M60's w_ lies)
  ts/sound/h9/mauler/fire.wav the shot, synthesised (build/make_sounds.py), stored four times too slow as TS wants it
  ts/sound/h9/mauler/{handle,open,belt,boxout,pouch,boxin,close}.wav   the draw's and the reload's
  ts/sprites/weapons/mauler.spr   the weapon bar and buy menu picture (128 x 48, grey, additive)
  source/                     the Python that builds and paints the gun (no hand edits), the painted pictures, the triangles
  source/sound/               the CC0 recordings laid under those sounds, with authors and links (SOURCES.md)
  build/                      models.mjs, anims.mjs (the six first-person animations), make_sounds.py, make_reload_sounds.py
  Shared, in tools/viewanim: what plays the animations' keys onto the arms, the contact sheets, the sound bodies (README.txt there).

THE PARTS AND THE BONES (v_m60 measured: its centre line y -2.86, the bore z -3.12)
  KM_frame, KM_glow    -> m60          everything that does not move; the gauge (fullbright, flag 4)
  KM_box, KM_boxglow   -> bullet7      the ammunition box and its lamp: they come off in the reload
  KM_cover             -> cover        the feed cover, hinged at its front (x 8.4); it stands open in the reload, so
                                       nothing tall may stand between x 8.4 and 9.1
  KM_round1 .. 7       -> bullet1..7   the belt. The box rides on its last bone, so it can leave the gun with the belt. The M60's own
                                       animations drop that bone six units: this model must have anims.mjs's
  KM_trigger           -> trigg        the trigger
  v_ gun: 3214 triangles. p_/w_: a lighter copy (KML_*), 912 triangles, its butt a fifth shorter.
  Textures: v_ mauler.bmp 512 x 512 and mauler_glow.bmp 64 x 64; p_/w_ mauler_p.bmp 256 x 256 and mauler_p_glow.bmp 32 x 32.
  arms256.bmp is the donor's, kept by name (team hands). The donor's m60.bmp stays in the file, unworn.
  Attachments: 0 the muzzle (26.64, -2.86, -3.12 at idle), 1 six units ahead of it, both on m60; 2 and 3 the donor's.
  The high part of the receiver and the cover end at x 4.5, a low tail behind them: nearer than 4 units the near plane cuts them open.
  Animations: 0 idle, 1 draw, 2 shoot, 3 shoot2, 4 reload, 5 stock.

HOW TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/mauler/source/run_mauler.py
  node export-weapons/mauler/build/models.mjs [--previews <folder>]     (reads H9XASH/ts/models/{v,p,w}_m60.mdl)
  python export-weapons/mauler/build/make_sounds.py export-weapons/mauler/ts/sound
  python tools/strategy/gun_sounds.py mauler      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  python export-weapons/mauler/build/make_reload_sounds.py export-weapons/mauler/ts/sound      (needs pysdt, numpy and ffmpeg)
  mkdir -p export-weapons/mauler/ts/sprites/weapons     (the sprite's tool does not make its folder)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/mauler/ts/models/h9/p_mauler.mdl export-weapons/mauler/ts/sprites/weapons/mauler.spr
  Shipping after a change to the v_ model: as export-weapons/halcyon/README.txt says.

THE ANIMATIONS (build/anims.mjs; frames at the sequence's own rate)
  Reload   105 frames at 35: the game waits 3.0 s. All of it by blows: the cover thrown up (12 to 17), the belt ripped out (21), the
           catch hit and the box let fall (33), a new one hung on its hook (54) and hit home with the heel of the hand (60), its belt
           thrown in (67 to 72), the cover slammed (79) and hit once more with the fist (85).
  Shot     0.12 s apart, one sequence that starts again: it bucks sideways too. The belt goes up by one round and is put back between
           two frames, where it looks the same. shoot and shoot2 are equal.
  Belt     six rounds ride on the box; each lies in the feed, or hangs over the box's chute (FED and HUNG).
  Muzzle   it goes up while the hand works at the box, which takes the butt down out of the picture; the gun sinks while the hand has
           the cover, or the forearm's open end would show.
  Idle     a loop of exactly 3 s, the time after which the game starts it again.
