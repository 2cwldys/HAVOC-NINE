ST_APC -- HAVOC 9 Strategy mode's armoured personnel carrier (and its wreck, upright and rolled over)
=======================================================================================================

Our own design, on the vehicles' library (..\README.txt): an apocalyptic-era 8x8 troop carrier and mobile spawn. Nothing is copied
from any other game's names, shapes or art.

  ..\..\ts\models\h9\strategy\st_apc.mdl          the APC
  ..\..\ts\models\h9\strategy\st_apc_wreck.mdl    the burnt wreck: sequence 0 upright, sequence 1 rolled onto its right side

The look
--------
A boat bow with a long glacis and a folded trim vane, the upper hull's sides leaning in over eight big tyres, bolt-on appliqué
plates along both sides in the team's colour (the third on the right gone, a scrap plate bolted over the gap), a small remote MG
turret with smoke dischargers on the roof, a rear ramp hinged at its foot, troop hatches (one standing open), vision blocks along
the sides, the engine at the front right (its grille on the roof and the side, the exhaust out of the right side), jerrycans beside
the ramp, two whip antennas, hazard stripes on the bow, the ramp and the vane. The roof carries a big team panel with the badge.

Sizes (units; a player is 72 tall: smak_scale.png)
--------------------------------------------------
  hull         297 long (x -147..150), 148 wide over the hull, 152 over the exhaust; roof 82 high; the turret's top 108
  wheels       radius 19, 17 wide, axles at x 102, 52, -50, -100 (y +-65.5, z 18.1)
  overall      303 x 152 x 157 (the antennas' tips)
  triangles    st_apc 2,242; st_apc_wreck 1,882
  check        SMAK: PASS for goldsrc. One warning, expected: "motion: lockstep" in drive (every wheel turns at the same rate,
               which is what wheels on one vehicle do). Form: boxiness 0.399 (Half-Life's vehicles: median 0.342, 95th 0.456)

Skins: skin = colour + 3 x damage, burnt 9 (no treads: 10 skins)
  colour 0 neutral (unit 12), 1 MSR (1-31), 2 Insurrection (2-48); damage 0 whole, 1 damaged, 2 heavily damaged (the appliqué
  plates torn: real holes, masked textures). Textures: st_apc.bmp, st_apc_msr.bmp, st_apc_ins.bmp, st_apc_<colour>_d1.bmp,
  st_apc_<colour>_d2.bmp, st_apc_burnt.bmp (512x512 each; the wreck's st_apc_wreck_<colour>.bmp). Pick the damage as the Mech
  does: 1 under two thirds of the health, 2 under a third.

Bones
  0 root (0, 0, 0)         1 hull (0, 0, 40)       2 turret (12, 0, 82) on the hull: yaw       3 gun (6, 0, 22) on the turret: pitch
  4 ramp (-148, 0, 24) on the hull: its hinge, at its foot (about y; -114 is down on the ground)
  5..12 wheel_l1..wheel_l4, wheel_r1..wheel_r4 on the root (front to back), each at its wheel's middle: spin about y

Bone controllers
  0  turret    ZR + RLOOP  -180 .. 180   SetController(0, yaw): 0 ahead, + to the left
  1  gun       YR          10 .. -45     SetController(1, elevation): -10 .. +45, + up (written backwards: the engine turns the sign)
  2  wheel_l1  ZR          -30 .. 30     SetController(2, steer) and SetController(3, steer) with the same value: + to the left.
  3  wheel_r1  ZR          -30 .. 30     Four controllers are all an entity has, so only the first axle steers.

Sequences
  0 idle        31 frames, 15 fps, loop: the engine running
  1 drive       31 frames, 15 fps, loop: every wheel one turn (119 units round), the hull pitching and rolling. At framerate 1 that
                is 60 units a second: the code sets pev->framerate = speed / 60 (negative backwards)
  2 fire        6 frames, 30 fps, loop: the MG's recoil, played while it fires
  3 ramp_open   30 frames, 30 fps: the ramp lowered to the ground          4 ramp_close  30 frames: raised again
  5 deployed    the ramp held down (a loop): the mobile spawn's pose

Attachments (the client keeps the first four: 0..3 are the MG, the exhaust and the two eyes)
  0 mg_muzzle (gun)   1 exhaust (hull, the right side)   2 gunner_eye (gun: the sight, pitching with the MG)   3 driver_eye (hull)
  4 driver_seat   5 gunner_seat   6..11 seat_1..seat_6 (the squad: three a side in the back)   12 ramp_exit (on the ground behind
  the ramp)   13 fx_engine   14 fx_hull_side   (all on the hull; 4..14 for the server's GET_ATTACHMENT, untried beyond 4)
source\rig.json also has:
  fx      12 smoke and spark points (engine, engine_side, hull sides, torn plates, turret ring, hatch, glacis, ramp, two wheels), each
          with its bone, its place at rest ("at"), in the bone ("local"), its way out ("out") and what it is for
  spawn   6 points on the ground behind the ramp, two rows of three, for the squad leaving it or spawning at it

st_apc_wreck.mdl: the same bones. Sequence 0 idle: sagging on burst tyres, the turret turned 38 degrees, the ramp hanging half open,
no MG barrel, antennas, open hatch, a wheel, two appliqué plates, a lamp and two jerrycans. Sequence 1 rolled: the same on its right
side (the root turned 90 degrees about x and lifted: it lies on the ground, the left wheels in the air). Skins 0 burnt, 1 old and
rusted, 2 old with faded MSR blue, 3 with faded Insurrection red. Attachments: 0 smoke_hatch, 1 smoke_engine, 2 fire_ramp (they turn
with the root in the rolled sequence).

Building:  node ..\run.mjs apc [model] [mdl] [render] [previews]   (Blender: blender\apc_build.py; SMAK: build\apc.mjs;
           pictures: build\previews.mjs and the shots in build\shots.txt)
For the game: precache st_apc.mdl and st_apc_wreck.mdl at map start. Untried in the game: the controllers, the attachments past 3,
the masked holes, the drive rate.

THE GUNNER'S PLACE (2026-12-21; built into new\, not installed yet)
------------------------------------------------------------------
  The turret has a hatch: a ring 23.6 wide inside behind the gun, its lid lying back. The gun lies forward on its pivot and has two spade
  grips. Pivot (18, 0, 107), muzzle (70.5, 0, 107.5); free all the way round to 25 down. The gunner's place and his hands': rig.json, crew_points.
