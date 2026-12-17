FLASHLIGHT (weapon 46) -- the ARP Flashlight held in the hand, its models and animations made with SMAK
========================================================================================================

Our own design (2026-12-16): a plain Maglite-style torch. In first person it is held low on the right where a pistol is held,
pointing into the scene; in third person overhand ("ice pick", the grip police use): the fist up beside the head, over the
shoulder, palm down, the torch through the fist with its lens out of the little finger's side and pointing where the player
looks, its tail cap at the thumb. A heavy duty torch, nothing gun-like and with no name or logo on it: a ribbed black rubber tail
cap with a click button, a long body of matte black anodised aluminium with a faint sheen, worn to bare metal at its edges and diamond
knurled where the hand holds it, a smooth cone out to a wider head with grip rings, a polished bezel, and under the glass a faceted
silver reflector round a bulb that glows (a fullbright picture); grime in the seams. No real torch or other game's model is copied.
Its light is the game's own flashlight cone, from the lens. (2026-12-16, later: the same mesh with new pictures; it was dark
blue-grey with plain rings before.)

WHAT IS HERE
  build/design.mjs     draws the torch with SMAK's solids in its own space (the axis +x, the fist's middle at 0) and paints its
                       pictures; writes source/torch.json (two levels of detail), flashlight.png (512 x 512, 8-bit in the models:
                       the sides wrapped round the axis, the lens and bezel front, the tail cap's end, the metal's ends),
                       flashlight_glow.png (64 x 64, fullbright) and source/design.png (four views). No chrome flag: the bezel's
                       polish is painted, so it looks the same in the old renderer
  build/models.mjs     builds v_, p_ and w_flashlight.mdl (below)
  build/check_arm.mjs  the first-person check: the fist low on the right, the arm no longer than the pistol's, its open end never
                       on the screen, no bone stretched
  build/pose.mjs       runs the client's third-person hold (reTS/cl_dll/h9_flashlightpose_calc.h, through its test program)
  build/check_pose.mjs the third-person check on player models through their own animations (head clearance, hand, wrists)
  build/previews.mjs   draws the pictures in previews/
  ts/models/h9/v_flashlight.mdl, p_flashlight.mdl, w_flashlight.mdl, ts/sprites/weapons/flashlight.spr (the weapon bar picture)

THE v_ MODEL (first person)
  One arm: the right forearm and hand of TS's own first-person arms (v_glock18.mdl's Bone23 and Bone24 with their fingers, and
  their arms256.bmp skin, which the team hands copies recolour). The pistol, its silencer and its light are taken out, and none
  of the pistol's animations stay. The left arm (Bone01, its hand and fingers) is kept but parked out of sight in every animation,
  its hand where the client's wrist raise takes a left arm first (models.mjs PARK, 4 11 -26, below the picture): the wrist raise
  (the inventory, the Apollo RP menu, the key J's grenade, the implant gestures; reTS/cl_dll/h9_ctxanim_pose.h ViewArm) needs a
  left arm with its skin to bring up, and found none while it was taken out. The torch is on the hand, through the fist where the pistol's grip was; the index
  finger is curled round it. The torch's axis goes through the middle of the hole the curled fingers leave (models.mjs SEAT: 1.1
  units toward the thumb from the middle of the pistol's grip, which is wider than the torch), so the fingers wrap round the knurling
  rather than lying beside it; only the torch moved, not the hand. The hold: the fist low on the right of the view, where v_glock18's hand holds the pistol, the torch
  pointing into the scene (a little in toward the middle and up), so its lens is seen ahead of the fist. The arm is the pistol
  arm at its own length: the forearm comes to the wrist the way the Glock's does (models.mjs ELBOW), nothing is lengthened, and
  its open end stays off the screen. Every animation is our own, keyed on the forearm's place and turn, the hand's turn and the
  thumb (no other bone moves from the donor's place):
    0 idle     the hold, a slow breathing sway (61 frames at 30, a loop)
    1 draw     brought up from below the screen into the hold (22)
    2 holster  taken down out of sight (16)
    3 toggle   the thumb presses the tail cap's button, a small click of the fist (16): the right mouse button and F
    4 swing    the smack (left mouse button): a short wind-up, then a short chop forward and down (19; lands at 8)
    5 swing2   the second smack (the miss): the same chop, following through down and a little to the left (25)
  Attachment 0 is the middle of the lens front (where the client starts the beam), 1 six units ahead of it along the torch.
  The smack is our own animation. Half-Life's crowbar swing was asked for, but HAVOC 9 ships no Valve files (H9XASH/valve holds
  replacements only, see its REPLACEMENTS.md) and there is no v_crowbar.mdl in the game data, so none of it is used.
  check_arm.mjs: in every frame of every animation, at every field of view a player can set (70 to 110) on 4:3, 16:9 and 21:9,
  the arm's open end is off the screen (with a unit of the view bob's room) and no bone but the forearm leaves its place on its
  parent. At fov 90 on the three screens: in the idle, the toggle, the draw's end and the holster's start the fist's middle is
  more than 55% across and 50% down; in a swing it is never above 35% of the height; the arm seen (the knuckle to the open end)
  is never longer than v_glock18's in its idle; at rest the torch is within 15 degrees of the view.

THE p_ MODEL (in another player's hand): the torch alone on one bone, in its own space (the fist's middle at the origin, the lens
  along +x). No player model has an animation for it and none is written into the models: the server plays the one-handed
  animations, and the client (reTS/cl_dll/h9_flashlightpose_calc.h, h9_flashlightpose.cpp) turns the holder's arms over them,
  solved in the world for any rig (the Italian biped and the English one alike): the right arm in the overhand hold, the fist
  beside the head over the shoulder (11 to 13 units out from its middle, 3 over it), the lens along his look, the wrist within its limits; the other arm hanging, swinging against his
  stride. It sets this bone to the fist, so the lens (attachments 0 and 1, as v_'s) is where the light starts.
  The torch is kept as a place in the right hand (Hold), and when the weapon is drawn it is put back in the hand as that hand is
  drawn (H9FlashPose_Grip, Place), so it moves with the fist after any later change to the arm (the left wrist's gestures, a
  ragdoll), in every pass: the player, his shadow and your own shadow in first person all go through the same draw.
  THE GRIP (2026-12-16, later): the fist holds the barrel just behind the head (models.mjs P_GRIP: the p_ origin 4 units nearer the
  lens than the knurl's middle; the tail cap 7.55 behind the fist, the lens 5.7 ahead), as the police overhand grip does, so the
  fist and the head are one shape, in a shadow too. And the torch goes through the closed fist: its place in the hand is the middle
  of the box round the hand's own vertices with the fingers curled as the hold curls them (Rig::Read, Rig::fist), read from each
  model (vertices within 1.4 hand lengths of the wrist, so a plate or blade hung on the hand is no part of it); before, a guess
  from the hand's length put the axis under the palm, out of the fist (merc 2.0 units, soldier 1.7). flashlightpose_test checks
  it on every player model: 292, 284 with a right arm, 0 failures, the fist's middle 0.00 from the axis. check_pose: 88 failures,
  all in the jump as before (64 before; the hand up to 35 degrees from the turn wanted for the jump's half second, none into the
  head). v_flashlight.mdl (first person) is unchanged.
THE w_ MODEL (on the floor): the torch alone, lying on its side, the bezel and the tail cap both on the floor.

HOW TO MAKE THEM AGAIN
  node export-weapons/flashlight/build/design.mjs
  node export-weapons/flashlight/build/models.mjs     (reads H9XASH/ts/models/{v,p}_glock18.mdl; writes ts/models/h9)
  node export-weapons/flashlight/build/check_arm.mjs
  node export-weapons/flashlight/build/previews.mjs   (merc.mdl, Urban.mdl and soldier.mdl; needs flashlightpose_test built:
       cmake --build reTS/build-win32 --config Release --target flashlightpose_test)
  node export-weapons/flashlight/build/check_pose.mjs
  node export-weapons/smartpistol/build/hudsprite.mjs export-weapons/flashlight/ts/models/h9/p_flashlight.mdl
       export-weapons/flashlight/ts/sprites/weapons/flashlight.spr export-weapons/flashlight/previews/hud_flashlight.png
  Ship: copy ts/models/h9/*.mdl and ts/sprites/weapons/flashlight.spr into H9XASH/ts and xash3d-h9-patches/overlay/ts; the team
  hands copies (H9XASH/ts/models/matchmode/<set>/h9/v_flashlight.mdl):
       TS_MODELS=<repo>/H9XASH/ts/models/player node modelling/team-hands.mjs --only v_flashlight
  Every new v_ file needs its size and FNV-1a 64 in reTS/cl_dll/h9_ownweapons.cpp and a client build.

CHECKS (2026-12-16)
  check_arm: 21942 checks, PASS; at rest the fist at least 66% across and 85% down, the torch at most 11 degrees from the view; in a
  swing the fist never above 88% down; the arm on the screen at most 0.87 times the Glock-18's.
  smak check --engine xash: PASS on all three (v_: two WARNs, the toggle's joints move in lockstep and the holster ends moving).
  flashlightpose_test: the rules ok; every player model's first frame (292, 284 with a right arm): 0 failures, the head at least
  2.2 units from the torch, the hand within 1.4 degrees.
  check_pose (33 models, 2592 poses): 64 failures, all in the jump (frames 9 and 18), nearly all looking 60 down: the wrist meets
  its 60-degree limit and the hand is up to 27 degrees from the turn wanted for the jump's half second. None touches the head.
  The eight team hands copies: built, 0 failed.
  Again after the new pictures (2026-12-16, later): the mesh, bones, attachments and animations are the same (every corner of
  torch.json in the same place, smak info the same but for the textures); the checks above give the same results; v_flashlight.mdl
  is 769244 bytes, FNV-1a 64 C783F53BFEB05346 (reTS/cl_dll/h9_ownweapons.cpp).
  Again after the torch was seated in the middle of the fist (2026-12-16, later; v_ only, p_ and w_ the same bytes): the hole's
  middle (the largest circle free of the hand across the fist) is within 0.1 unit of the torch's axis, it was 1.1 off; the hand,
  the arm, the animations and the aim are the same, the lens attachments moved with the torch. check_arm the same (21942 checks,
  PASS, the same figures); smak check PASS with the same two WARNs; the eight team hands copies built, 0 failed. v_flashlight.mdl
  is 769244 bytes, FNV-1a 64 F81BFC8198B4C6C2.
  Again with the left arm kept for the wrist raise (2026-12-16, later; v_ only): check_arm 26235 checks, PASS, the same figures, and
  two new checks: LEFT (the left arm never in view, every frame, field of view and screen) and RAISE (reTS's ctxanim_test view finds
  the left arm to raise, as the client does; the model before this failed both). ctxanim_test and implantpose_test view on it and on
  the eight team hands copies: 8 of 8 with a hand to raise, 0 failures. smak check PASS with the same two WARNs. v_flashlight.mdl is
  761868 bytes, FNV-1a 64 033E47A022F1A203. The third-person hold (h9_flashlightpose) poses player models only, not the view model.
