KV-50 VULTURE -- the insurgents' sniper rifle on Strategy maps, made in Blender and built onto the M82's with SMAK
=====================================================================================================================

An original design (no real gun or other game's gun copied; no real name, logo or mark): long, thin and salvaged. A very
long barrel of three pipes of different width, welded and sleeved, with a stiffening rod under it and a rag knotted round
it; a muzzle brake that is a slab of plate on edge, cut through twice; a slim open receiver with the bolt lying bare in it;
a scope whose eyepiece, tube and bell never belonged together, on two stilts with strap clamps; a strut stock, cloth wound
round it, the forend and the grip. Its lights are amber and small: a thin ring and cross in the eyepiece and a lamp on the
battery box. The recipe is export-weapons/halcyon's; the shared tools are export-weapons/smartpistol's.

WHAT IS HERE
  ts/models/h9/v_vulture.mdl   first person: the M82's v_ model (its arms, 39 bones, all six animations kept in order) with its
                               gun emptied and the Vulture put on the gun's bones
  ts/models/h9/p_vulture.mdl   in another player's hand (on Bip01 DX Mano, where the M82's p_ gun is)
  ts/models/h9/w_vulture.mdl   on the floor (lying as the M82's w_ lies)
  ts/sound/h9/vulture/fire.wav the shot, synthesised (build/make_sounds.py), stored four times too slow as TS wants it
  ts/sprites/weapons/vulture.spr   the weapon bar and buy menu picture (128 x 48, grey, additive)
  source/                      the Python that builds and paints the gun (no hand edits), the painted pictures, the triangles
  build/                       the Node script for the models, the Python for the sound

THE PARTS AND THE BONES (v_m82 measured: its centre line y -4.86, the bore z -5.23)
  KU_frame, KU_glow  -> m82      everything that does not move; the eyepiece's glass and the lamp (fullbright, flag 4)
  KU_mag             -> caric    the magazine (drops and comes back with the left hand in the reload)
  KU_bolt            -> ottura   the bolt and its handle: 7.5 units back in the shot, between the scope's stilts and over the
                                 stock's pipe, so that way must stay free
  KU_trigger         -> Bone49   the trigger
  v_ gun: 2044 triangles. p_/w_: a lighter copy (KUL_*), 860 triangles, its butt a fifth shorter and its bolt handle short.
  Textures: v_ vulture.bmp 512 x 512 and vulture_glow.bmp 128 x 128; p_/w_ vulture_p.bmp 256 x 256 and vulture_p_glow.bmp
  32 x 32. arms256.bmp is the donor's, kept by name (team hands). The donor's frame2 and barrell pictures stay, unworn.
  Attachments: 0 the muzzle (56.24, -4.86, -5.23 at idle), 1 six units ahead of it, both on m82; 2 and 3 the donor's.
  Animations, the M82's: 0 idle, 1 reload, 2 draw, 3 shoot, 4 shoot2, 5 stock. The reload's events play weapons/barrett/*.wav.

HOW TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/vulture/source/run_vulture.py
  node export-weapons/vulture/build/models.mjs [--previews <folder>]     (reads H9XASH/ts/models/{v,p,w}_m82.mdl)
  python export-weapons/vulture/build/make_sounds.py export-weapons/vulture/ts/sound
  python tools/strategy/gun_sounds.py vulture      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  mkdir -p export-weapons/vulture/ts/sprites/weapons     (the sprite's tool does not make its folder)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/vulture/ts/models/h9/p_vulture.mdl export-weapons/vulture/ts/sprites/weapons/vulture.spr
