TELEPORTER KIT -- the folded transporter pad a player carries before he lays it (Strategy), its models made with SMAK
=====================================================================================================================

Our own design (2026-12-24), a folded plate with its lamps and two round rubber grips, in the sentry kit's materials. It is the CARRIED form:
what lies on the ground is the match mode's pad (ts\models\tsm_tpad_1.mdl, _2.mdl), 64 x 64 units, unchanged.

The MP5K is the donor of the hands and bones only; the animations are the kit's own.

  skins       0 neutral (olive, amber lamps), 1 blue (Republic), 2 red (Insurrection)
  v_ sequences as the sentry kit's: 0 idle, 1 draw, 2 holster, 3 place (ends out of sight; play draw after it)

WHAT IS HERE
  build/kit.mjs       the shape and the grips; low: the p_ and w_ model's
  build/models.mjs    builds v_, p_, w_teleporter.mdl (painter, materials and skins are ../sentrykit/build's; source/layout_*.json keep the
                      layout, delete them when the shape changes)
  build/previews.mjs  previews/sheet.png
  build/icon.mjs      ts/sprites/weapons/teleporter.spr, the weapon bar's picture, and previews/hud_teleporter.png
  source/teleporter.png, ts/models/h9/{v,p,w}_teleporter.mdl

HOW TO MAKE THEM AGAIN
  node export-weapons/teleporter/build/models.mjs
  node export-weapons/teleporter/build/previews.mjs
  node export-weapons/teleporter/build/icon.mjs
  node modelling/team-hands.mjs --only v_teleporter     (the hands of the sides' own models, H9XASH/ts/models/matchmode/*/h9)
A new v_ model needs its size and hash in reTS/cl_dll/h9_ownweapons.cpp.

CHECKS (2026-12-24): smak check xash PASS on all three (p_ and w_ with the "form" warning: a plate is flat); smak motion PASS.
Not looked at in a running game yet.
