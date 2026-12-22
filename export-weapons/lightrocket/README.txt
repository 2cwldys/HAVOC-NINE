LIGHT ROCKET LAUNCHER -- a disposable single tube (weapon 41 for whoever carries the light one), its models made with SMAK
==========================================================================================================================

Our own design (2026-12-22): two tubes that slide into one another, a flared nozzle, folding sights, a firing box on top, two grips. One shot;
the empty tube is thrown away and the next one pulled open. The hands are The Specialists' own; every animation is ours.
NOT INSTALLED: the owner sees the pictures first.

  skins         0 neutral, 1 blue (Republic), 2 red (Insurrection), on v_, p_ and w_
  v_ sequences  numbered, long and fast as v_mechrocket.mdl's:  0 idle (31 frames, 30 a second)  1 draw (31, 33)  2 shoot (31, 33)
                3 shoot2 (31, 33)  4 reload (91, 30: let go at frame 15, pulled open 59 to 67, sight up at 76)  5 stock (31, 30)
  attachments   v_, p_: 0 the muzzle, 1 ten units before it, 2 the nozzle behind (back blast)    v_: 3 the ready lamp
  p_            for the "twohanded" player animations; its grips hang 2.8 lower than the v_ model's, so that the tube lies on the shoulder
  held          weapon 41's standing aim must be the LAST frame of "shoot_twohanded" (blends 60 down to 60 up), not "aim_twohanded": the male
                Republic soldiers' aim_twohanded (34 models: RepuHeavy, RepuTengu, MSR_Recon and theirs) holds a gun at the hip and puts the
                tube through the body. On every other soldier the two are the same pose. Nor "shoot_twohanded2" (hip, on all). Crouching
                (crouch_aim_, crouch_shoot_twohanded) is right as it is. The Heavy's launcher needs the same.
  icon          ts/sprites/weapons/lightrocket.spr, 128 x 48, additive

  build/shape.mjs, paints.mjs, hold.mjs, models.mjs, previews.mjs   as in ../satchel, whose build/lib.mjs, icon.mjs, hands3.mjs, eye.mjs,
  third.mjs and source/labels.* they use; pose.mjs: a soldier with it, body and legs from two sequences as the game puts them together;
  pose_sheet.mjs: the pictures of how it is held

HOW TO MAKE THEM AGAIN
  node export-weapons/lightrocket/build/models.mjs        (reads H9XASH/ts/models/{v,p,w}_mp5k.mdl)
  node export-weapons/lightrocket/build/previews.mjs

CHECKS (2026-12-22): smak check goldsrc PASS without remarks on all three, smak motion PASS, studio_attachments_check PASS.
  v_ 1,924 triangles and 582 of hands; p_ and w_ 1,064. Not looked at in the game.
  p_ and w_ made again the same day with longer grips: checked again, the same results.
