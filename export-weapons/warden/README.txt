S-9 WARDEN -- the common sidearm of the Strategy maps, made in Blender and built onto the Mk23's models with SMAK
=================================================================================================================

An original design (no real gun or other game's gun copied): a tan polymer frame, a squared dark slide whose side plates and
top are parted by one slanted cut, and a stubby guard block fixed to the frame round the barrel's end; the slide runs behind
it. Three dim white-green dots on the sights, no other light. Both sides carry it.

WHAT IS HERE
  ts/models/h9/v_warden.mdl   first person: the Mk23's v_ model (its arms, 40 bones, all 13 animations in their order) with
                              its gun meshes emptied and the Warden put on the gun's bones
  ts/models/h9/p_warden.mdl   in another player's hand     ts/models/h9/w_warden.mdl   on the floor
  ts/sound/h9/warden/fire.wav the shot, synthesised        ts/sprites/weapons/warden.spr   the weapon bar's picture
  source/                     the Python that builds and paints the gun, the pictures and triangles it writes
  build/                      models.mjs, make_sounds.py
  Shared, in ../smartpistol: source/blocks.py, paint.py, uvexport.py; build/refkit.mjs, smartgun.mjs, hudsprite.mjs.

THE PARTS AND THE BONES (v_mk23)
  SW_frame   -> mk23     frame, grip, trigger guard, front guard, barrel   1294 tris
  SW_slide   -> carrel   slide and sights                                  1376 tris (goes back 1.4 units)
  SW_glow    -> carrel   the sights' dots                                    36 tris (fullbright, flag 4)
  SW_mag     -> caric    magazine and its foot                              100 tris (drops and comes back in the reload)
  SW_trigger -> grill    trigger                                             68 tris
  SW_hammer  -> cane     hammer                                              44 tris
  v_ gun 2918 triangles; p_/w_ 722 (parts SWL_*). Muzzle at (20.82, -5.93, -3.12) in the v_ model's space at idle frame 0.
  Attachments 0 and 1: the muzzle and six units ahead of it; 2 and 3 the donor's. Silencer and light bodies are emptied.

HOW TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/warden/source/run_warden.py
  node export-weapons/warden/build/models.mjs [--previews <folder>]
  python export-weapons/warden/build/make_sounds.py export-weapons/warden/ts/sound
  python tools/strategy/gun_sounds.py warden      (runs the line above by itself, then masters the report with the other nine: this is what ships)
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/warden/ts/models/h9/p_warden.mdl \
       export-weapons/warden/ts/sprites/weapons/warden.spr [preview.png]
  models.mjs lays the w_ model itself: the Mk23's w_ gun is not the same mesh as its p_ gun, so smartgun.mjs's fit finds no
  corners in common. It uses the donor's own directions, length, middle and lowest point.
