KV-3 JACKAL -- the insurgents' submachine gun on Strategy maps: its models, made in Blender and built onto the UMP's with SMAK
=================================================================================================

An original design (no real gun or other game's gun copied): a length of pressed olive tube for a receiver with a rusty sleeve
clamped over a split, a folded trigger box welded under it, a barrel jacket full of holes, a drum hung on a long flat neck (the
donor's hand takes the neck in the reload), a cloth-wound foregrip and a bent wire stock with a rag on its butt. An amber
lamp on the tube faces the player; an amber window on each face of the drum.
This folder holds only the art and the scripts that make it; the weapon's code and tables are not here.

WHAT IS HERE
  ts/models/h9/v_jackal.mdl    first person: the UMP's v_ model (its arms and bones; the animations are this gun's own, under the donor's numbers and names) with its gun
                             meshes emptied and this gun put on the gun's bones
  ts/models/h9/p_jackal.mdl    in another player's hand (on Bip01 DX Mano, where the UMP's p_ gun is)
  ts/models/h9/w_jackal.mdl    on the floor (lying as the UMP's w_ lies)
  ts/sound/h9/jackal/fire.wav  the shot, synthesised (build/make_sounds.py; stored four times too slow, as TS plays it)
  ts/sound/h9/jackal/ the hands' sounds in the reload and the draw: magout, pouch, magin, rack, handle (build/make_reload_sounds.py)
  ts/sprites/weapons/jackal.spr   the weapon bar and buy menu picture (128 x 48, grey, additive)
  source/                    the Blender sources: Python that builds the gun (no hand edits), the painted pictures and the
                             exported triangles the build reads
  build/                     models.mjs (SMAK; no studiomdl) and make_sounds.py
  build/anims.mjs, make_reload_sounds.py   the first person's animations and the hands' sounds; tools/viewanim plays and draws them
  source/sound/              the CC0 recordings under the hands' sounds (SOURCES.md)
  Shared, in ../smartpistol: source/blocks.py, paint.py, uvexport.py and build/refkit.mjs, smartgun.mjs, hudsprite.mjs.

THE PARTS AND THE BONES (v_ump measured at idle frame 0)
  KJ_frame   -> Box04   receiver, trigger box, sleeve, grip, stock, jacket, barrel, foregrip, sights      1352 tris
  KJ_glow    -> Box04   the lamp                                                                           28 tris (fullbright)
  KJ_mag     -> Box25   magazine: neck and drum (drops and comes back in the reload)                      292 tris
  KJ_magglow -> Box25   the drum's windows                                                                 24 tris (fullbright)
  KJ_bolt    -> Box08   cocking handle on the left (ripped back and let fly in the reload)            48 tris
  KJ_trigger -> Box05   trigger                                                                            12 tris
  v_ gun: 1756 triangles. p_/w_: a lighter copy (KJL_*), 680 triangles.
  Attachments: 0 the muzzle (27.64, -6.22, -4.25 at idle frame 0), 1 six units ahead of it, both on Box04; 2 and 3 the donor's.
  Textures: v_ jackal.bmp 512 x 512 and jackal_glow.bmp 64 x 64 (fullbright, flag 4); p_/w_ jackal_p.bmp 256 x 256 and
  jackal_p_glow.bmp 32 x 32. arms256.bmp is the donor's, kept by name (team hands). The donor's unworn pictures stay in the
  v_ file; its scope and silencer bodies are emptied. The animation numbers are the donor's.

HOW TO MAKE THEM AGAIN (from the repository's root, Git Bash; no window opens)
  "/c/Program Files/Blender Foundation/Blender 5.3/blender.exe" --background --factory-startup --python export-weapons/jackal/source/run_jackal.py
  node export-weapons/jackal/build/models.mjs [--models <donors>] [--src <source>] [--out <folder>] [--previews <folder>]
  python export-weapons/jackal/build/make_sounds.py export-weapons/jackal/ts/sound
  python tools/strategy/gun_sounds.py jackal      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  python export-weapons/jackal/build/make_reload_sounds.py export-weapons/jackal/ts/sound      (needs pysdt, numpy and ffmpeg)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/jackal/ts/models/h9/p_jackal.mdl export-weapons/jackal/ts/sprites/weapons/jackal.spr
  To measure the donor again: node export-weapons/smartpistol/build/refkit.mjs H9XASH/ts/models/v_ump.mdl <folder>
  Shipping it: ../smartpistol/README.txt, steps 5 and 6.

THE ANIMATIONS (build/anims.mjs)
  Made here, on the UMP's arms (tools/viewanim, MAX_ARMS). Welded from scrap, and it fights back.
  reload   86 frames at 35 a second (2.46 s; the row's wait is 2.5). The drum sticks at the first tug and comes at the second (19);
           the new one goes in crooked (41.5), stops short (45) and a palm hammers it home from below (52); the handle is ripped
           back (61 to 63.7) and let fly (65.1).
  shots    one kick for all three: a jolt in two steps that never goes straight back, and the handle jumps with it. The client plays
           one of them for a whole burst (ts_weapon_info.cpp), as it blends 0.2 s between two different ones.
  draw     swung up by the grip, the drum's weight going on after it. idle 3 s, the server's own beat. stock: the drum first.
  Shipping a changed v_ model: ../halcyon/README.txt, SHIPPING.

WHAT IS ORIGINAL
  The gun's shape, pictures and sound: made here from scratch, no real gun or other game's gun copied, no names, logos or
  insignia (the strokes on its cover are only strokes). So are the animations and the
  hands' sounds, but for the recordings in source/sound (CC0). The arms and bones are the UMP model's.

CHECKS (2026-12-28)
  smak check --engine xash: PASS on all three (v_: the donor's own motion warning).
  The donor's w_ gun is about 8% larger than its p_ gun, so smartgun.mjs finds no exact fit between the two (used: 0); the w_
  gun still lies flat as the donor's does, but keeps the p_ gun's size.
  The donor's handle does not move with the shots; this one's does, by its own animations.
  Looked at: smak strip --view first of reload and shoot1, side views of the hands, p_ and w_ beside the donor's.
  Not looked at in the game.
