ENTITY MOVER (weapon 52) -- EntMod's phaser, held in the player's own right hand
================================================================================

EntMod's phaser came with an orange arm of its own (addons\EntMod\models\v_phaser.mdl). This is the same phaser, its own shape and pictures, in
the hand of TS's first-person arms, so the hands made from the player's model (h9_customhands 1, docs\FIRST_PERSON.txt) and the hand-made sets
show on it as on any gun. The phaser in others' hands and on the ground is EntMod's, unchanged.

  build\models.mjs                 node export-weapons/entmover/build/models.mjs [--out folder] [--at x,y,z] [--scale n] [--wide n] [--turn pitch,yaw]
                                   takes v_glock18.mdl's arms and draw, empties the gun out of it, puts the phaser on its bone with SMAK, and parks
                                   the left arm below the picture, as the held flashlight does (the wrist raise needs it there). The handle
                                   runs down through the fist, the thumb beside its ribs, the body clear of the hand: --at and --scale move the phaser in the hand
  ts\models\h9\v_entmover.mdl      the result: sequences 0 to 8 stand still, 9 draws, 10 puts away

After a change: copy it to H9XASH\ts\models\h9 and xash3d-h9-patches\overlay\ts\models\h9, make the default hands' copy (node
modelling/team-hands.mjs --only v_entmover, of which the folder default alone is kept), and write its size and FNV-1a 64 into
reTS\cl_dll\h9_ownweapons.cpp.

The game's side: reTS\dlls\h9_entmover.cpp (h9_entmover, h9_entmover_answer), ts_weapon_info (TSW_ENTMOVER), EntMod4\src\EntMod4\weaponcore.cpp.
The model is sent only where EntMod runs. Credits: the phaser is EntMod's; the arms are The Specialists 3.0's.
