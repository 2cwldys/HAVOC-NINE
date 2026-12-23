SATCHEL CHARGE -- the anti-vehicle charge of Strategy (weapon 51), its models made with SMAK
============================================================================================

Our own design (2026-12-22): a canvas carrier with four wrapped charges strapped in it, a fuse with a lit counter, a grip on its right and a
flat steel back with four magnets; in the left hand a small detonator with a button under a guard. The hands are The Specialists' own
(v_mp5k.mdl's, the same mesh as the Glock-18's); every animation is ours. NOT INSTALLED: the owner sees the pictures first.

  skins         0 neutral (amber), 1 blue (Republic), 2 red (Insurrection), on v_, p_ and w_
  v_ sequences  0 idle (67 frames, 22 a second, looping)    1 draw (24, 30)    2 holster (16, 30)
                3 place (24, 30): onto the wall at frame 11, let go at 13; the charge leaves the view between 13 and 14: put the w_ model
                  there then (0.43 s). Ends with both hands out of sight; play draw (or 6) after it
                4 fire (20, 30): the button is down at frame 11 (0.37 s)
                for the man whose last charge is out:  5 idle, 6 draw (18), 7 fire (20), with the detonator alone
  attachments   v_: 0 the charge's lamp, 1 its flat back, 2 the detonator's lamp, 3 its button    p_, w_: 0 the lamp (a blinking sprite), 1 the back
  w_            origin the middle of the flat back, z away from the surface, x towards the lid (up, on a wall), y to the lid's left
  p_            for the "onehanded" player animations
  icon          ts/sprites/weapons/satchel.spr, 128 x 48, additive

WHAT IS HERE
  build/shape.mjs, paints.mjs    the two shapes; their materials and the three sides (a row of SIDES a side)
  build/lib.mjs                  shared with ../lightrocket: pictures, lamps, skins, the hands closed on any two bars, a thumb laid on a point
  build/hold.mjs                 the hold before the eye and the animations      build/models.mjs   writes the models (12 seconds)
  build/previews.mjs, icon.mjs   previews/sheet.png and the icon                 build/try.mjs, eye.mjs, third.mjs, look.mjs   quick looks
  source/labels.py               the printing on both weapons (labels.png, labels.json); source/layout_*.json: the layouts, kept

HOW TO MAKE THEM AGAIN
  node export-weapons/satchel/build/models.mjs        (reads H9XASH/ts/models/{v_mp5k,p_glock18,w_glock18}.mdl)
  node export-weapons/satchel/build/previews.mjs

CHECKS (2026-12-22): smak check goldsrc PASS on all three (p_ and w_ with one remark: a boxy shape), smak motion PASS, studio_attachments_check
  PASS. v_ 1,952 triangles and 582 of hands; p_ and w_ 684. Not looked at in the game.
