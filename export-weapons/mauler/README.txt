KV-12 MAULER -- the insurgents' light machine gun on Strategy maps, made in Blender and built onto the M60's with SMAK
=========================================================================================================================

An original design (no real gun or other game's gun copied; no real name, logo or mark): a welded brute. A fat barrel jacket
with cooling fins, some rusted, and a flared flash hider; a gunmetal receiver with mismatched plates bolted on; an olive
sheet-metal ammunition box with a rusted strap, the belt going into it by a chute on the left; an olive feed cover with a
rusted patch; a pipe carry handle bent over to the left; bipod legs folded back along the jacket; cloth wound round both
grips; a bare recoil spring in front of the butt. Its lights are amber and small: a gauge that is the rear sight's housing
and a lamp on the box. The recipe is export-weapons/halcyon's; the shared tools are export-weapons/smartpistol's.

WHAT IS HERE
  ts/models/h9/v_mauler.mdl   first person: the M60's v_ model (its arms, 45 bones, all six animations kept in order) with its
                              gun emptied and the Mauler put on the gun's bones
  ts/models/h9/p_mauler.mdl   in another player's hand (on Bip01 DX Mano, where the M60's p_ gun is)
  ts/models/h9/w_mauler.mdl   on the floor (lying as the M60's w_ lies)
  ts/sound/h9/mauler/fire.wav the shot, synthesised (build/make_sounds.py), stored four times too slow as TS wants it
  ts/sprites/weapons/mauler.spr   the weapon bar and buy menu picture (128 x 48, grey, additive)
  source/                     the Python that builds and paints the gun (no hand edits), the painted pictures, the triangles
  build/                      the Node script for the models, the Python for the sound

THE PARTS AND THE BONES (v_m60 measured: its centre line y -2.86, the bore z -3.12)
  KM_frame, KM_glow    -> m60          everything that does not move; the gauge and the lamp (fullbright, flag 4)
  KM_cover             -> cover        the feed cover, hinged at its front (x 8.4); it stands open in the reload, so
                                       nothing tall may stand between x 8.4 and 9.1
  KM_round1 .. 7       -> bullet1..7   the belt. In the reload the donor drops it six units (out of the player's sight) until
                                       frame 50 and raises it again by frame 60; the ammunition box itself stays on the gun
  KM_trigger           -> trigg        the trigger
  v_ gun: 3106 triangles. p_/w_: a lighter copy (KML_*), 896 triangles, its butt a fifth shorter.
  Textures: v_ mauler.bmp 512 x 512 and mauler_glow.bmp 64 x 64; p_/w_ mauler_p.bmp 256 x 256 and mauler_p_glow.bmp 32 x 32.
  arms256.bmp is the donor's, kept by name (team hands). The donor's m60.bmp stays in the file, unworn.
  Attachments: 0 the muzzle (26.64, -2.86, -3.12 at idle), 1 six units ahead of it, both on m60; 2 and 3 the donor's.
  Animations, the M60's: 0 idle, 1 draw, 2 shoot, 3 shoot2, 4 reload, 5 stock. The reload's events play weapons/m60/*.wav.

HOW TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/mauler/source/run_mauler.py
  node export-weapons/mauler/build/models.mjs [--previews <folder>]     (reads H9XASH/ts/models/{v,p,w}_m60.mdl)
  python export-weapons/mauler/build/make_sounds.py export-weapons/mauler/ts/sound
  python tools/strategy/gun_sounds.py mauler      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  mkdir -p export-weapons/mauler/ts/sprites/weapons     (the sprite's tool does not make its folder)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/mauler/ts/models/h9/p_mauler.mdl export-weapons/mauler/ts/sprites/weapons/mauler.spr
