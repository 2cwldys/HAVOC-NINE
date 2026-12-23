MEDPACK (weapon 49) -- Strategy's Medic tool, its models and sounds made with SMAK and plain arithmetic
====================================================================================================

Our own design (2026-12-18): a compact high-tech field medkit, HAVOC 9's own. An off-white polymer hard case on a graphite frame,
with panel seams and screws, a green accent band and a stencilled scale; graphite corner bumpers at the front (and the back, in third
person); a rubber pistol grip under it with a green trigger. On top a slim display with a green pulse line and three charge pips, and
behind it a folded carry handle on two hinge blocks. On the back panel, facing the holder, a LIVE status screen: a plus over four
charge bars, green when ready, amber while cooling down, an empty screen outlined in red at no charge (in third person a fixed
picture, full). Along the left flank a window on a green nanogel vial with bubbles, chrome-capped; on both flanks a green plus in a dark
hexagon (a plus, not a red cross: the red cross is a protected emblem, and green reads as healing in HAVOC 9). At the front a graphite
emitter collar with three green vents, a soft green ring and a short chrome injector nozzle, where the heal beam leaves it. On the right
flank a latch and, in third person, a clip of three spare capsules. No real product or other game's model is copied, and nothing of
Half-Life's medkit (model or sound) is used.

The Glock-18 is the donor (the weapon's row is the Glock-18's too): its hands, bones, animations and the way its v_ and p_ are held
stay; our medkit goes onto its bones (../smartpistol/build/smartgun.mjs). In third person the player models' own "onehanded"
animations hold it (TS's pistol idle).

Measured against TS: 12.3 units long, 3.7 wide and 9.0 high with the grip (about 31 x 9 x 23 cm at TS's inch to the unit), the size
of the Glock-18 it replaces in the hand, a little deeper.

WHAT IT DOES (docs\STRATEGY.txt 10.3; reTS\dlls\ts_gun.cpp CTSGun::MedpackUse; st_medic.amxx). st_loadout gives it to every Medic
(st_medpack_weapon 49). The left mouse button heals the teammate it points at (a line, then a head-sized hull, 96 units), the right one
the Medic himself at half the amount; E on a teammate (the Strategy UI's menu) calls the same heal. A heal channels for 1.5 seconds (a
green beam and motes from the nozzle to the patient, a hum, a bar under both crosshairs), then gives 40 health, flashes the patient's
screen green and shows "+40 HP"; it breaks off when they move apart or the medic is hit hard. Four charges, refilled at an Armory.
Only on h9_st_ maps; never dropped.

WHAT IS HERE
  build/design.mjs      draws the medpack with SMAK's solids in the Glock-18's first-person space and paints it; writes
                        source/v_gun.json (with the screen's middle), p_gun.json, medpack.png (512 x 512), medpack_glow.png (256 x 256,
                        fullbright: the displays, the vial, the ring and vents, the plus, the lamp) and source/design.png
  build/models.mjs      builds v_, p_ and w_medpack.mdl on the Glock-18's models, the p_ model's nozzle as attachments 0 and 1
                        (../sapperstorch/build/ptip.mjs), where the beam leaves it in the third person; and the v_ model's bodypart
                        "medpack_status": ten submodels, the back screen's plate on the gun bone showing a cell each of
                        source/medpack_status.png (256 x 128, fullbright; bars 0 to 4, plus 5 while cooling), which the client picks
                        from st_medic's message H9StMed (reTS cl_dll/h9_medpack_fx.cpp H9Medpack_ViewBody)
  build/previews.mjs    the pictures in previews/ (../sapperstorch/build/toolpreview.mjs, kind "medpack", hold idle_onehanded): the
                        first-person idle, in use (the beam and motes the client draws, laid over), the draw; in the hands of three
                        player models; on the floor; and the live screen at 4, 2 and 0 charges and at 2 cooling down
                        (v_medpack_charges_*.png)
  build/make_sounds.py  h9/medpack/open.wav (a latch click and a rising charge), channel.wav (1.6 s: a warm hum rising a little, a
                        shimmer, a pulse four times a second), done.wav (a soft rising three-note chime, C6 E6 G6) and denied.wav (two
                        short low buzzes), from arithmetic alone, deterministic
  ts/models/h9/v_, p_, w_medpack.mdl, ts/sprites/weapons/medpack.spr (the weapon bar), ts/sound/h9/medpack/*.wav

HOW TO MAKE THEM AGAIN (models.mjs and previews.mjs take the heavy-job lock, export-map/heavy.mjs)
  node export-weapons/medpack/build/design.mjs
  node export-weapons/medpack/build/models.mjs          (reads H9XASH/ts/models/{v,p,w}_glock18.mdl; writes ts/models/h9)
  node export-weapons/medpack/build/previews.mjs
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/medpack/ts/models/h9/p_medpack.mdl
       export-weapons/medpack/ts/sprites/weapons/medpack.spr export-weapons/medpack/previews/hud_medpack.png
  py -3 export-weapons/medpack/build/make_sounds.py export-weapons/medpack/ts/sound
  Ship: ts/models/h9/*.mdl, the sprite and the sounds into H9XASH/ts and xash3d-h9-patches/overlay/ts; the team hands copies:
       TS_MODELS=<repo>/H9XASH/ts/models/player node modelling/team-hands.mjs --only v_medpack
  Every new v_ file needs its size and FNV-1a 64 in reTS/cl_dll/h9_ownweapons.cpp and a client build.

CHECKS (2026-12-18)
  The team hands copies: 8 built, 8 written, 0 failed.
  make_sounds.py run twice: the same bytes.
  v_medpack.mdl 799916 bytes, FNV-1a 64 FC32689DAA32093D (with the live screen; 762040, D61F230C1D06956C before it);
  reTS/cl_dll/h9_ownweapons.cpp holds both. The team hands copies built again with it: 8 written, 0 failed.
