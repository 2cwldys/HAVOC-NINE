SENTRY KIT -- the packed turret an engineer carries before he places it (Strategy), its models made with SMAK
============================================================================================================

Our own design (2026-12-21): the placed turret's own head (export-map/h9_drainage/turret.mjs) lifted off its column and carried like a
heavy gun: armoured receiver, ringed barrels forward, yoke and turntable, a stub of the collar, the three legs folded up, the olive
ammunition box with its belt on the right, two round rubber grips. The same materials as the placed turret's.

The MP5K is the donor of the hands and bones only; the animations are the kit's own. In third person the players' "twohanded"
animations hold it: their left hand lies open under a rifle's fore-end, so the p_ and w_ model's left grip is a bar along the gun.

  skins       0 neutral (olive, amber lamps), 1 blue (Republic), 2 red (Insurrection)
  v_ sequences 0 idle (91 frames, 22/s), 1 draw (31, 30/s), 2 holster (19, 30/s), 3 place (41, 30/s: lowered to the ground, ends out of
              sight; play draw after it)
  attachments 0 the muzzle, 1 six units before it

WHAT IS HERE
  build/kit.mjs       the shape (part for part from the turret), the grips; low: the p_ and w_ model's
  build/bake.mjs      lays the parts out on one picture, samples place, edges and shade per texel
  build/paints.mjs    the materials and the three sides (one row per side: add a row for another faction)
  build/skins.mjs     adds the skin families
  build/models.mjs    builds v_, p_, w_sentrykit.mdl (about 10 seconds; source/layout_*.json keep the layout, delete them when the shape
                      changes)
  build/previews.mjs  previews/sheet.png
  source/sentrykit.png, ts/models/h9/{v,p,w}_sentrykit.mdl

THE PLACED TURRET IN NEUTRAL (build/turret_neutral.mjs -> ts/models/tsm_turret_neutral.mdl, previews/turret_sheet.png)
  The two turrets of the game (ts\models\tsm_turret_blue.mdl, _red.mdl) in olive with amber lamps: same bones, sequences, attachments,
  controllers and hit boxes, only the pictures are changed. Another side is one more line in its SIDES. Not installed.

HOW TO MAKE THEM AGAIN
  node export-weapons/sentrykit/build/models.mjs        (reads H9XASH/ts/models/{v,p,w}_mp5k.mdl; writes ts/models/h9)
  node export-weapons/sentrykit/build/previews.mjs

CHECKS (2026-12-21): smak check goldsrc and xash without errors or warnings on all three; smak motion PASS; studio_attachments_check PASS.
  v_ 2,884 triangles and 582 of hands; p_ and w_ 1,156. Not installed: the owner sees the pictures first.
