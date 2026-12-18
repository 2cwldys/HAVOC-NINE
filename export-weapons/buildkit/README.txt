CONSTRUCTION KIT (weapon 48) -- Strategy's field planner, its models made with SMAK
==================================================================================

Our own design (2026-12-17): a rugged builder's field planner held in two hands, HAVOC 9's own. A flat olive polymer case with a
deep orange rubber bumper at the front (and a thin one at the back, in third person); a rubber pistol grip with a trigger under
the right hand and an upright handle under the front for the left; on top a bezel tilted toward the holder's eye with a small screen
glowing a cyan site plan (a grid, plots, a road and a green footprint being placed: fullbright); a keypad and three status lights on
its left; a projector lens in a hood on its front, cyan, which "throws" the plan onto the ground (the placement ghost). The third
person's has a stub antenna with a red lamp. No real product or other game's model is copied.

The MP5K is the donor (the weapon's row is the MP5K's too): its hands, bones, animations and the way its v_ and p_ are held stay;
our kit goes onto its bones (../smartpistol/build/smartgun.mjs). In third person the player models' own "twohanded" animations
hold it.

WHAT IT DOES (docs\STRATEGY.txt 5.2b). The commander and every Combat Engineer carry it (st_loadout, st_kit_weapon 48). The left
mouse button, once a press, plays events\h9_stwork.sc: the client lights the lens and chirps (h9/buildkit/open.wav, made by
../sapperstorch/build/make_sounds.py), and st_tools.amxx opens the build menu (st_build_menu). It hurts nobody. Only on h9_st_
maps; never dropped.

WHAT IS HERE
  build/design.mjs      draws the kit in the MP5K's first-person space and paints it; writes source/v_gun.json (with the screen's
                        middle), p_gun.json, buildkit.png (512 x 512), buildkit_glow.png (256 x 256, fullbright: the screen, the
                        lens, the lights) and source/design.png
  build/models.mjs      builds v_, p_ and w_buildkit.mdl on the MP5K's models, the p_ model's lens as attachments 0 and 1
  build/previews.mjs    the pictures in previews/ (../sapperstorch/build/toolpreview.mjs)
  ts/models/h9/v_, p_, w_buildkit.mdl, ts/sprites/weapons/buildkit.spr, ts/sound/h9/buildkit/open.wav

HOW TO MAKE THEM AGAIN
  node export-weapons/buildkit/build/design.mjs
  node export-weapons/buildkit/build/models.mjs         (reads H9XASH/ts/models/{v,p,w}_mp5k.mdl; writes ts/models/h9)
  node export-weapons/buildkit/build/previews.mjs
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/buildkit/ts/models/h9/p_buildkit.mdl
       export-weapons/buildkit/ts/sprites/weapons/buildkit.spr export-weapons/buildkit/previews/hud_buildkit.png
  Ship as the torch's (../sapperstorch/README.txt), the team hands copies with --only v_buildkit.

CHECKS (2026-12-17)
  smak check --engine xash: PASS on all three (v_: two WARNs, the MP5K's own animations).
  ctxanim_test, implantpose_test and shovepose_test view on v_ and its eight team hands copies: 0 failures. Team hands: 0 failed.
  v_buildkit.mdl 875652 bytes, FNV-1a 64 9B29C64287482B7D.
