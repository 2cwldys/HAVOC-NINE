ST_ARTY -- HAVOC 9 Strategy mode's self-propelled artillery piece, and its burnt wreck
=====================================================================================

Our own design, on the vehicles' library (..\README.txt): an apocalyptic-era wheeled 6x6 self-propelled howitzer. Nothing is
copied from any other game's names, shapes or art. Two crew: the driver in the cab, the gunner in the gun house at its roof hatch.
It travels with its gun forward over the cab, resting in a travel lock; to fire it puts down its spade and two legs (deploy) and
lifts a little onto them; the gun house turns all the way round and the gun lays from -5 to +70.

  ..\..\ts\models\h9\strategy\st_arty.mdl         the artillery piece
  ..\..\ts\models\h9\strategy\st_arty_wreck.mdl   the burnt wreck: the barrel broken off, the gun house's roof blown away

The look
--------
An armoured cab at the front (the windscreen plated over with vision slits, its upper sides leaning in, vision blocks in the
doors, the driver's hatch and a travel lock on its roof); a heavy bumper with a winch and tow hooks; a long, low hull on a V-shaped
belly, angular fenders over the wheels, the engine deck and its grille behind the cab, a spare wheel and a tool box on the left,
stowage boxes and a long muffler on the right, stowage bins over the rear wheels. At the rear a gun house on a turntable, open at
the back: front cheeks either side of the gun's slot, leaning walls with applique plates, a gunner's cupola with its hatch standing
open, the gun-layer's sight, ammunition boxes on its left side and an open rack of three rounds on its right, a loader's step with
hand rails at the back, two whip antennas. The howitzer: a thick breech with its lever, a cradle with two recuperator cylinders
over the barrel and a buffer under it, an elevating arc meshing with a pinion box, a mantlet, a long barrel with a fume extractor
and a double-baffle muzzle brake. Two hydraulic legs lie folded back along the hull's rear quarters behind the rear wheels and
swing down to the ground; a big toothed earth spade stands folded up at the tail and swings down and back to dig in.
Team colour on the cab doors and the cab roof's front, the gun house's applique plates, ammunition boxes and roof, the rear bins and
the fume extractor's band; badges on the doors, the gun house sides and its roof (read from above); the unit number on the gun
house sides, the rear bins, the cab's nose and roof and the spade's back; hazard stripes on the bumper, the legs, the spade's teeth,
the travel lock, the muzzle brake and the loader's step.

Sizes (units; a player is 72 tall: smak_scale.png)
--------------------------------------------------
  hull 355 long (x -187 the folded spade .. 168 the winch; the body -177..161), 129 wide over the wheels' hubs (134 with the spare
  wheel), cab roof 100 (the travel lock 109), gun house roof 125 (the cupola 130), the antennas' tips 200.
  The gun: trunnions at (-30, 0, 110); 230 from the trunnions to the muzzle (256 from the breech's face), the muzzle at (201, 0, 110)
  travelling, 33 past the winch. Overall 387 long with the barrel forward.
  Wheels: radius 21, 18 wide, twelve-sided (centres z 20.28, on a flat), axles at x 110 (front, steers), -40 and -90 (the rear
  tandem), y +-52.
  The gun house turns about (-60, 0, 80).
  triangles: st_arty 3,554; st_arty_wreck 3,228
  check: SMAK PASS for goldsrc; one warning, expected: "motion: lockstep" in drive (the wheels turn together). Form: 55% of the
  surface on the axes (Half-Life's vehicles: 95th in 100 62%), boxiness 0.299 (median 0.342)

The barrel over the cab (from the mesh, the gun house turned at rest): straight ahead at 0 it rests in the travel lock. Over the
cab, within 5 degrees of ahead, keep it at +2.5 or more while turning (the lock's arms); from 6 to 24 degrees either side, -1 or
more (the cab roof and the driver's hatch); 26 degrees and beyond, all the way round, the whole -5 is clear (over the back only 1
unit clears the folded spade at -5).

Skins: skin = colour + 3 x damage, burnt 9 (no treads: 10 skins)
  colour 0 neutral (unit 52), 1 MSR (1-31), 2 Insurrection (2-47); damage 0 whole, 1 damaged, 2 heavily damaged (the fenders and
  the gun house's applique plates torn: real holes, masked textures). Textures st_arty.bmp, st_arty_msr.bmp, st_arty_ins.bmp,
  st_arty_<colour>_d1.bmp, _d2.bmp, st_arty_burnt.bmp (512x512); the wreck's st_arty_wreck_<colour>.bmp.

Bones
  0 root (0, 0, 0)   1 hull (0, 0, 40)   2 turret (-60, 0, 80): the gun house's turntable, yaw   3 gun (-30, 0, 110): the cradle's
  trunnions, pitch   4 barrel (-30, 0, 110) on the gun: slides back along the bore to recoil
  5..10 wheel_l1..wheel_l3, wheel_r1..wheel_r3 on the root (front, then the tandem), each at its wheel's middle: spin about y
  11 leg_l (-128, 60, 40), 12 leg_r (-128, -60, 40) on the hull: the legs' hinges, about y (-75.8 puts the pad on the ground)
  13 spade (-181, 0, 36) on the hull: the spade's hinge, about y (-140.8 digs it in)
  source\rig.json "deploy" holds those turns and the hull's lift on them (dz +1.5, +0.8 about y: the tail up), as frame() takes them.

Bone controllers
  0  turret    ZR + RLOOP  -180 .. 180   SetController(0, yaw): 0 ahead, + to the left
  1  gun       YR          5 .. -70      SetController(1, elevation): -5 .. +70, + up (written backwards: the engine turns the sign;
                                         rest 17 = level)
  2  wheel_l1  ZR          -28 .. 28     SetController(2, steer) and SetController(3, steer) with the same value: + to the left
  3  wheel_r1  ZR          -28 .. 28
  No sequence turns the gun house or the gun: the yaw and elevation stay on the controllers in all of them.

Sequences
  0 idle      31 frames, 15 fps, loop: travelling, the legs and spade up, the engine's shiver
  1 drive     31 frames, 15 fps, loop: every wheel one turn (132 units round), the body pitching and rolling; at framerate 1 that
              is 66 units a second (pev->framerate = speed / 66)
  2 fire      54 frames, 30 fps (1.8 s), not a loop: deployed; the barrel slams back 36 along the bore in two frames and runs out
              again over 1.3 s; the hull rocks back on its legs and spade (about a point on the ground at its tail) and settles
  3 deploy    41 frames, 20 fps (2 s), not a loop: the spade swings down and digs in, the legs swing down to the ground, the hull
              lifts onto them (the code may play it slower)
  4 undeploy  41 frames, 20 fps, not a loop: the same backwards
  5 deployed  21 frames, 10 fps, loop: held down, a faint shiver

Attachments (the client keeps the first four)
  0 muzzle (barrel: the brake's mouth)   1 exhaust (hull: the muffler's outlet, right side)   2 gunner_eye (turret: at the cupola,
  20 behind and 21 above the trunnions)   3 driver_eye (hull)   4 driver_seat (hull)   5 gunner_seat (turret)   6 fx_engine
  7 foot_l (leg_l: the pad's sole)   8 foot_r   9 spade_tip (spade: its teeth)   10 breech (barrel: for the spent case's smoke)
  11 fx_house (turret: the roof)
source\rig.json "fx": 12 smoke and spark points (engine, exhaust, cab roof, cab sides, the gun house's sides, the ammunition boxes,
the shell rack, the gun house roof, a front wheel, the right hull side), each with bone, at, local, out and what it is for.
source\rig.json also has turret_pivot, gun_pivot, muzzle_rest, wheels, and "ground": frontDist 110 (the front axle ahead of the
origin), rearDist 90 (the rear axle behind it; tandemDist 65 to the tandem's middle), track 104, and the deployed feet.

st_arty_wreck.mdl: the same bones, one sequence (idle): settled on the right rear where that tyre burnt away (its hub low on the
ground) and on the burst front left tyre, the gun house turned 34 degrees, the barrel broken off at the fume extractor (its outer
half and brake lie on the ground by the left front wheel, the wreck's own) and the stub drooping, the gun house's front roof plate
blown off (on the ground on the right), the right leg collapsed half down, the spade hanging; no cupola lid, antennas, an
ammunition box, the right applique plate, two rounds, the front left fender, a lamp. Skins 0 burnt, 1 old and rusted, 2 old with
faded MSR blue, 3 with faded Insurrection red. Attachments 0 smoke_house, 1 smoke_engine, 2 fire_cab.

Building:  node ..\run.mjs arty [model] [mdl] [render] [previews]   (Blender: blender\arty_build.py; SMAK: build\arty.mjs;
           pictures: build\previews.mjs and the shots in build\shots.txt). blender ... --python arty_build.py -- --count prints the
           shape's triangles part by part without painting or writing anything.
For the game: precache st_arty.mdl and st_arty_wreck.mdl at map start. Untried in the game: the controllers, the attachments past 3,
the masked holes, the drive rate, the deploy timing.

THE GUNNER'S PLACE (2026-12-21; built into new\, not installed yet)
------------------------------------------------------------------
  The cupola is wide enough for him (23.2 inside, its middle at 0, 25 of the turret), its lid lies back. He stands on the gun house's
  floor (world z 83); he has no gun of his own, his hands rest on the ring's front. rig.json, crew_points.
