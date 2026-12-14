SMART PISTOL (weapon 43) -- its models, made in Blender and built onto the Glock-18's with SMAK
=================================================================================================

An original design (no real gun or other game's gun copied): a chunky polymer frame in dark olive, a gunmetal slide with a
stepped compensator, a smart sight on the slide (a teal screen facing the shooter with a lock bracket, a red lock lamp on
its top front), teal LED strips on the frame's side modules. Blocky, made to read at GoldSrc's size.
The weapon's code, tables and plugins are described in msscript/design/smartweapons.md and docs/ADDING_A_WEAPON.txt; this
folder holds only the art and the scripts that make it.

WHAT IS HERE
  ts/models/h9/v_smartpistol.mdl   first person: the Glock-18's v_ model (its arms, 39 bones, all six animations kept in
                                   order) with its gun meshes emptied and the smart pistol put on the gun's bones
  ts/models/h9/p_smartpistol.mdl   in another player's hand (on Bip01 DX Mano, where the Glock-18's p_ gun is)
  ts/models/h9/w_smartpistol.mdl   on the floor (lying as the Glock-18's w_ lies)
  ts/sprites/weapons/smartpistol.spr   the weapon bar and buy menu picture (128 x 48, grey, additive)
  source/                          the Blender sources: Python that builds the gun (no hand edits), the painted pictures
                                   and the exported triangles the build reads, and smartpistol.blend (small, kept)
  build/                           the Node scripts (SMAK, the repository's SMAK/ submodule; no studiomdl)

  Shared with export-weapons/smartsmg: source/blocks.py, paint.py, uvexport.py and build/refkit.mjs, smartgun.mjs,
  holdkit.mjs, hudsprite.mjs.

THE PARTS AND THE BONES (v_glock18 measured: Bone48 is the slide, Bone46 the magazine, Bone50 the trigger)
  SP_frame   -> pistolaz   frame, grip, trigger guard, rail, side modules       572 tris
  SP_slide   -> Bone48     slide, compensator, sight housing, rear and front sight  288 tris (moves with the slide)
  SP_glow    -> Bone48     the screen, the lock lamp, the LED strips             48 tris  (fullbright texture, flag 4)
  SP_mag     -> Bone46     magazine and its base plate                           88 tris  (drops and comes back in the reload)
  SP_trigger -> Bone50     trigger                                               44 tris
  v_ gun: 1040 triangles. p_/w_: a lighter copy (SPL_*), 448 triangles.
  Textures: v_ smartpistol.bmp 512 x 512 and smartpistol_glow.bmp 64 x 64 (fullbright); p_/w_ smartpistol_p.bmp
  256 x 256 and smartpistol_p_glow.bmp 32 x 32 (fullbright). arms256.bmp is the donor's, kept by name (team hands).
  The donor's unused pictures (glock18e.bmp, the silencer's and flashlight's) stay in the file, unworn: that is why the
  v_ model is 725 KB; its silencer and light bodies are emptied (the smart guns take no attachment).
  Attachments: 0 the muzzle (the compensator's bore), 1 six units ahead of it along the barrel, both on pistolaz;
  2 and 3 the donor's.

HOW TO MAKE THEM AGAIN
  1. The reference kit (the donor at idle frame 0 as OBJ + PNG, every bone's matrix as JSON):
       node build/refkit.mjs ../../H9XASH/ts/models/v_glock18.mdl C:/tmp/BL/ref      (and p_glock18, w_glock18)
  2. In Blender: import C:/tmp/BL/ref/v_glock18.obj with forward Y, up Z (1 unit = 1 game unit, the model's own axes);
     then, in Blender's Python:
       D = "<repo>/export-weapons/smartpistol/source/"; exec(open(D + "run_smartpistol.py").read(), {"D": D})
     It builds the parts (model_smartpistol.py), unwraps them on one atlas (uvexport.py), paints the pictures
     (paint.py: the light baked into the colour, lit edges and worn corners, dark creases, the details by place on the
     gun in paint_smartpistol.py) and writes v_gun.json, p_gun.json and the PNGs into source/. Then the low copy.
  3. node build/models.mjs [--models <folder of the donors>] [--src <source>] [--out <folder>] [--previews <folder>]
     (defaults: H9XASH/ts/models, ../source, ../ts/models/h9). Deterministic: two runs give the same bytes.
  4. node build/hudsprite.mjs ts/models/h9/p_smartpistol.mdl ts/sprites/weapons/smartpistol.spr [preview.png]
  5. Ship: copy ts/models/h9/*.mdl and ts/sprites/weapons/smartpistol.spr into H9XASH/ts and xash3d-h9-patches/overlay/ts;
     node modelling/team-hands.mjs --only v_smartpistol,v_smartsmg (TS_MODELS=<repo>/H9XASH/ts/models if the Steam
     install is not at lib.mjs's path); the ARP picture: modelling/arpicons/weapons_h9.json, bake_final.mjs,
     make_arpicons.py, check_arpicons.py (ADDING_A_WEAPON.txt 7).
  6. Every new v_ file needs its size and FNV-1a 64 in reTS/cl_dll/h9_ownweapons.cpp and a client build.

CHECKS (2026-12-13)
  smak check --engine xash: PASS on all three (p_: a WARN "form", the faces on the axes: the blocky design, on purpose;
  v_: the donor's reload ends still moving, inherited). smak motion v_: the same inherited reload fault as v_glock18's.
  smak strip --view first --screen 16:9 of all six sequences: the gun sits in the hand as the Glock-18 does, the magazine
  drops and comes back in the reload, the slide moves with the shots. build/holdkit.mjs put the p_ model in a TS player's
  hand (aim_onehanded): held as the Glock-18's p_ is. The w_ lies flat on its side as the donor's does.
