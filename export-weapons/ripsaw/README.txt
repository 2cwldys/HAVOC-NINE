KV-7 RIPSAW -- the insurgents' assault rifle on Strategy maps: its models, made in Blender and built onto the AK-47's with SMAK
=================================================================================================

An original design (no real gun or other game's gun copied): a heavy gunmetal box under a folded olive sheet-metal cover, a
rusty patch bolted on the left, a fat straight magazine with ribbed sides, a rusty gas pipe out in the open over a handguard
wound in cloth, a square slab of a muzzle brake, a buffer tube in its spring and a slab butt. An amber pressure gauge on the
cover's left shoulder faces the player, an amber lamp under it.
This folder holds only the art and the scripts that make it; the weapon's code and tables are not here.

WHAT IS HERE
  ts/models/h9/v_ripsaw.mdl    first person: the AK-47's v_ model (its arms, bones and every animation kept in order) with its gun
                             meshes emptied and this gun put on the gun's bones
  ts/models/h9/p_ripsaw.mdl    in another player's hand (on Bip01 DX Mano, where the AK-47's p_ gun is)
  ts/models/h9/w_ripsaw.mdl    on the floor (lying as the AK-47's w_ lies)
  ts/sound/h9/ripsaw/fire.wav  the shot, synthesised (build/make_sounds.py; stored four times too slow, as TS plays it)
  ts/sprites/weapons/ripsaw.spr   the weapon bar and buy menu picture (128 x 48, grey, additive)
  source/                    the Blender sources: Python that builds the gun (no hand edits), the painted pictures and the
                             exported triangles the build reads
  build/                     models.mjs (SMAK; no studiomdl) and make_sounds.py
  Shared, in ../smartpistol: source/blocks.py, paint.py, uvexport.py and build/refkit.mjs, smartgun.mjs, hudsprite.mjs.

THE PARTS AND THE BONES (v_ak47 measured at idle frame 0)
  KR_frame   -> ak          receiver, cover, plates, grip, stock, handguard, gas pipe, barrel, sights    1836 tris
  KR_glow    -> ak          the gauge's face, the lamp                                                     48 tris (fullbright)
  KR_mag     -> carrazio    magazine (drops and comes back in the reload)                                 364 tris
  KR_bolt    -> otturazio   bolt slab and handle on the right (moves with the shots, pulled in the reload)   84 tris
  KR_trigger -> grillazio   trigger                                                                        12 tris
  v_ gun: 2344 triangles. p_/w_: a lighter copy (KRL_*), 816 triangles.
  Attachments: 0 the muzzle (33.45, -5.57, -4.75 at idle frame 0), 1 six units ahead of it, both on ak; 2 and 3 the donor's.
  Textures: v_ ripsaw.bmp 512 x 512 and ripsaw_glow.bmp 64 x 64 (fullbright, flag 4); p_/w_ ripsaw_p.bmp 256 x 256 and
  ripsaw_p_glow.bmp 32 x 32. arms256.bmp is the donor's, kept by name (team hands). The donor's unworn pictures stay in the
  v_ file; its scope body is emptied. The animation numbers are the donor's.

HOW TO MAKE THEM AGAIN (from the repository's root, Git Bash; no window opens)
  "/c/Program Files/Blender Foundation/Blender 5.3/blender.exe" --background --factory-startup --python export-weapons/ripsaw/source/run_ripsaw.py
  node export-weapons/ripsaw/build/models.mjs [--models <donors>] [--src <source>] [--out <folder>] [--previews <folder>]
  python export-weapons/ripsaw/build/make_sounds.py export-weapons/ripsaw/ts/sound
  python tools/strategy/gun_sounds.py ripsaw      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/ripsaw/ts/models/h9/p_ripsaw.mdl export-weapons/ripsaw/ts/sprites/weapons/ripsaw.spr
  To measure the donor again: node export-weapons/smartpistol/build/refkit.mjs H9XASH/ts/models/v_ak47.mdl <folder>
  Shipping it: ../smartpistol/README.txt, steps 5 and 6.

WHAT IS ORIGINAL
  The gun's shape, pictures and sound: made here from scratch, no real gun or other game's gun copied, no names, logos or
  insignia (the strokes on its cover are only strokes). The arms, bones and animations are the AK-47 model's.

CHECKS (2026-12-28)
  smak check --engine xash: PASS on all three (p_/w_: a WARN "form", blocky on purpose; v_: the donor's own motion warnings).
  Looked at: smak strip --view first of reload and shoot, side views of the hands, p_ and w_ beside the donor's.
  Not looked at in the game.
