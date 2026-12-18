SAPPER'S TORCH (weapon 47) -- Strategy's build tool, its models and sounds made with SMAK and plain arithmetic
=============================================================================================================

Our own design (2026-12-17; the owner named it; redrawn the same day after the first pictures read as a gun): a heavy field
cutting-and-welding torch, HAVOC 9's own. A safety-orange gas bottle, dented, with a hazard band and two straps, lying along the forearm
on the right of the grip (where the first person sees it), its valve at the back end; a hose from the valve up into a round steel valve
block with a brass T-handle on top that the right hand holds; a rubber pistol grip with a long squeeze lever under the hand; a brass
mixing chamber, then a long steel lance with a thinner preheat pipe clamped under it, a small scorched heat shield; a padded fore-grip
slung under the lance; a head bent 20 degrees down with a copper nozzle and a white-hot tip (fullbright). No coloured knobs or lamps (the
first design's red, blue and green cubes were real geometry and are gone). No real product or other game's model is copied.

The UMP is the donor (the weapon's row is the UMP's too): its hands, bones, animations and the way its v_ and p_ are held stay;
our tool goes onto its bones as the mining laser went onto the M60's (../smartpistol/build/smartgun.mjs). In third person the
player models' own "twohanded" animations hold it.

WHAT IT DOES (docs\STRATEGY.txt 5.2b; reTS\dlls\ts_gun.cpp CTSGun::StrategyToolUse). Left mouse button held: every 0.2 seconds a
stroke along the look, 96 units long, played as events\h9_stwork.sc. The client draws the flame at its tip and the sparks where it
touches (reTS\cl_dll\ev_ts.cpp EV_H9StWork), and st_tools.amxx hands the stroke to st_build (st_build_work): a frame or a damaged
building of the holder's side is built up or repaired, an Engineer faster. Right mouse button: a whack with it (15). Only on
h9_st_ maps; never dropped.

WHAT IS HERE
  build/design.mjs      draws the tool with SMAK's solids in the UMP's first-person space and paints it; writes source/v_gun.json,
                        p_gun.json, sapperstorch.png (512 x 512), sapperstorch_glow.png (128 x 128, fullbright) and source/design.png
  build/models.mjs      builds v_, p_ and w_sapperstorch.mdl on the UMP's models, then gives the p_ model its tip as attachments 0
                        and 1 (build/ptip.mjs), where the client draws the flame in the third person
  build/previews.mjs    the pictures in previews/ (build/toolpreview.mjs, shared with ../buildkit): the first-person idle, in use
                        (the flame and sparks the client draws, laid over), the draw; in the hands of three player models; on the floor
  build/make_sounds.py  h9/sapperstorch/work.wav (a 0.3 s flame with soft ends: one every stroke is one steady hiss) and
                        h9/buildkit/open.wav (the kit's chirp), from arithmetic alone, deterministic
  ts/models/h9/v_, p_, w_sapperstorch.mdl, ts/sprites/weapons/sapperstorch.spr (the weapon bar), ts/sound/h9/sapperstorch/work.wav

HOW TO MAKE THEM AGAIN
  node export-weapons/sapperstorch/build/design.mjs
  node export-weapons/sapperstorch/build/models.mjs      (reads H9XASH/ts/models/{v,p,w}_ump.mdl; writes ts/models/h9)
  node export-weapons/sapperstorch/build/previews.mjs
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/sapperstorch/ts/models/h9/p_sapperstorch.mdl
       export-weapons/sapperstorch/ts/sprites/weapons/sapperstorch.spr export-weapons/sapperstorch/previews/hud_sapperstorch.png
  py -3 export-weapons/sapperstorch/build/make_sounds.py <out>   (then ts/sound/h9/...)
  Ship: ts/models/h9/*.mdl, the sprite and the sound into H9XASH/ts and xash3d-h9-patches/overlay/ts; events/h9_stwork.sc is in
  H9XASH/ts/events; the team hands copies:
       TS_MODELS=<repo>/H9XASH/ts/models/player node modelling/team-hands.mjs --only v_sapperstorch
  Every new v_ file needs its size and FNV-1a 64 in reTS/cl_dll/h9_ownweapons.cpp and a client build.

CHECKS (2026-12-17, the redrawn torch)
  smak check --engine xash: on the three models (see the build's own report; v_ carries the UMP's draw and shoot tails as one WARN).
  ctxanim_test, implantpose_test and shovepose_test view and player: 0 failures on v_sapperstorch and its eight team hands copies.
  The team hands copies: built, 8 written, 0 failed (modelling/team-hands.mjs --only v_sapperstorch).
  v_sapperstorch.mdl 1034816 bytes, FNV-1a 64 F373031D1EBE7230; reTS/cl_dll/h9_ownweapons.cpp holds both, and client.dll was rebuilt
  for it (client.dll.patch item 175; the Linux client.so is not rebuilt here).
