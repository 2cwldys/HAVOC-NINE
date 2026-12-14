SMART SMG (weapon 44) -- its models, made in Blender and built onto the MP7-PDW's with SMAK
=============================================================================================

An original design (no real gun or other game's gun copied): a gunmetal upper receiver with a top rail and a muzzle brake,
a dark olive polymer lower, handguard and vertical foregrip, a collapsed stock on two rods, a T cocking handle, the smart
sight on the rail (a teal screen facing the shooter with a lock bracket and three lock pips, a red lock lamp on its top and
a red sensor eye at its front), teal LED strips on the side modules. Blocky, made to read at GoldSrc's size.
The weapon's code is described in msscript/design/smartweapons.md and docs/ADDING_A_WEAPON.txt.

The scripts it shares live in export-weapons/smartpistol (source/blocks.py, paint.py, uvexport.py; build/refkit.mjs,
smartgun.mjs, holdkit.mjs, hudsprite.mjs): that README says how they work. Here:
  source/model_smartsmg.py, paint_smartsmg.py, run_smartsmg.py, smartsmg.blend, v_gun.json, p_gun.json, the PNGs
  build/models.mjs
  ts/models/h9/{v,p,w}_smartsmg.mdl, ts/sprites/weapons/smartsmg.spr

THE PARTS AND THE BONES (v_pdw: car the magazine, ott the cocking handle, Bone51 the trigger, calc the stock)
  SM_frame   -> pdw      receivers, rail, handguard, barrel, brake, grips, guard, sight, modules   816 tris
  SM_glow    -> pdw      the screen, the lock lamp, the sensor eye, the LED strips                 60 tris (fullbright, flag 4)
  SM_mag     -> car      magazine and its base plate                                               88 tris
  SM_bolt    -> ott      cocking handle (pulled in the reload)                                     88 tris
  SM_trigger -> Bone51   trigger                                                                   44 tris
  SM_stock   -> calc     butt plate and its two rods                                              132 tris
  v_ gun: 1228 triangles. p_/w_: a lighter copy (SML_*), 584 triangles, scaled as the MP7's p_ gun is to its v_ gun
  (0.94). Textures: v_ smartsmg.bmp 512 x 512 and smartsmg_glow.bmp 64 x 64 (fullbright); p_/w_ smartsmg_p.bmp 256 x 256
  and smartsmg_p_glow.bmp 32 x 32 (fullbright). arms256.bmp kept. The donor's unworn pictures stay in the file (706 KB);
  its silencer and scope bodies are emptied. Attachments 0 (the brake's bore) and 1 (six units ahead) on pdw; 2 the donor's.

HOW TO MAKE THEM AGAIN
  node ../smartpistol/build/refkit.mjs ../../H9XASH/ts/models/v_pdw.mdl C:/tmp/BL/ref    (import as smartpistol's README says)
  in Blender: D = "<repo>/export-weapons/smartsmg/source/"; exec(open(D + "run_smartsmg.py").read(), {"D": D})
  node build/models.mjs [--models ...] [--src ...] [--out ...] [--previews ...]
  node ../smartpistol/build/hudsprite.mjs ts/models/h9/p_smartsmg.mdl ts/sprites/weapons/smartsmg.spr
  then ship as smartpistol's README, 5 and 6.

CHECKS (2026-12-13)
  smak check --engine xash: PASS on all three (p_: a WARN "form", blocky on purpose). smak motion v_: PASS, no hard fault.
  smak strip --view first --screen 16:9 of all six sequences: the gun sits in the right hand on its pistol grip, the left hand
  takes the magazine out and puts the new one in, the handle is pulled. holdkit.mjs: the p_ model held as the MP7's p_ is.
  The w_ lies flat on its side as the donor's does.
