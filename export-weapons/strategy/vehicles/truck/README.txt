ST_TRUCK -- HAVOC 9 Strategy mode's supply truck (the Command Truck too), and its burnt wreck
==============================================================================================

Our own design, on the vehicles' library (..\README.txt): an apocalyptic-era 6x6 cargo truck. Nothing is copied from any other
game's names, shapes or art. With the MG ring on its cab it serves as the rules' Command Truck (the HQ on wheels: the commander
drives, a gunner on the MG, two passengers); as a plain supply truck the code can leave the ring unmanned.

  ..\..\ts\models\h9\strategy\st_truck.mdl         the truck
  ..\..\ts\models\h9\strategy\st_truck_wreck.mdl   the burnt wreck, its load thrown on the ground beside it (the map's set piece)

The look
--------
A long bonnet tapering to its top, a slatted grille behind a ram bar on a heavy bumper, angular fenders over the front wheels, an
armoured cab (the windscreen plated over with vision slits; its upper sides leaning in), a ring with a gun shield and a pintle MG
on the cab roof, an exhaust stack behind the cab, fuel tanks on the chassis, a flatbed on chamfered sills with flared drop sides
and a caged headboard, a load of crates (each turned a little where it was loaded), drums and a tarp. Team colour on the doors,
the drop sides, the bonnet's top and the tarp (badges on the bonnet and the tarp, read from above); hazard stripes on the bumper,
the fenders, the tailgate and the cage.

Sizes (units; a player is 72 tall: smak_scale.png)
--------------------------------------------------
  length 352 (x -180.5..172, the ram bar to the tailgate); width 126 over the fenders, 116 over the bed; cab roof 118, the MG's
  top 137, the antennas' tips 182. Wheels: radius 20, 18 wide, axles at x 122 (front), -72 and -118 (the rear tandem), y +-51.
  triangles: st_truck 2,262; st_truck_wreck 1,864
  check: SMAK PASS for goldsrc; one warning, expected: "motion: lockstep" in drive (the wheels turn together). Form: 61% of the
  surface on the axes (Half-Life's vehicles: 95th in 100 62%), boxiness 0.26 (median 0.342)

Skins: skin = colour + 3 x damage, burnt 9 (no treads: 10 skins)
  colour 0 neutral (unit 31), 1 MSR (1-07), 2 Insurrection (2-15); damage 0 whole, 1 damaged, 2 heavily damaged (the drop sides,
  tailgate and fenders torn: real holes, masked textures). Textures st_truck.bmp, st_truck_msr.bmp, st_truck_ins.bmp,
  st_truck_<colour>_d1.bmp, _d2.bmp, st_truck_burnt.bmp (512x512); the wreck's st_truck_wreck_<colour>.bmp.

Bones
  0 root (0, 0, 0)   1 hull (0, 0, 40)   2 turret (70, 0, 118): the MG ring on the cab roof, yaw   3 gun (4, 0, 16) on the ring: pitch
  4..9 wheel_l1..wheel_l3, wheel_r1..wheel_r3 on the root (front, then the tandem), each at its wheel's middle: spin about y

Bone controllers
  0  turret    ZR + RLOOP  -180 .. 180   SetController(0, yaw): 0 ahead, + to the left
  1  gun       YR          10 .. -50     SetController(1, elevation): -10 .. +50, + up (written backwards: the engine turns the sign)
  2  wheel_l1  ZR          -30 .. 30     SetController(2, steer) and SetController(3, steer) with the same value: + to the left
  3  wheel_r1  ZR          -30 .. 30

Sequences
  0 idle    31 frames, 15 fps, loop          1 drive   31 frames, 15 fps, loop: every wheel one turn (126 units round), the body
  pitching and rolling; at framerate 1 that is 63 units a second (pev->framerate = speed / 63)       2 fire   6 frames, loop: the MG

Attachments (the client keeps the first four)
  0 mg_muzzle (gun)   1 exhaust (the stack's top)   2 gunner_eye (gun)   3 driver_eye   4 driver_seat   5 gunner_seat (standing
  in the cab's roof hatch under the ring)   6 passenger_1 (the cab, right)   7 passenger_2 (the bed, front right)   8 fx_engine
  9 fx_bed
source\rig.json "fx": 12 smoke and spark points (engine, grille, cab roof, cab sides, the bed's sides, the load, the fuel tanks, a
front wheel, the ring), each with bone, at, local, out and what it is for.

st_truck_wreck.mdl: the same bones, one sequence (idle): down at the front left on a burst tyre, the body twisted a little, the ring
turned; no MG or shield, no antennas, a lamp, the left fender and a drop side gone; the bed's crates thrown off (three lie on the
ground beside it, the wreck's own), the tarp burnt away, two drums gone. Skins 0 burnt, 1 old and rusted, 2 old with faded MSR blue,
3 with faded Insurrection red. Attachments 0 smoke_cab, 1 smoke_engine, 2 fire_bed.

Building:  node ..\run.mjs truck [model] [mdl] [render] [previews]   (Blender: blender\truck_build.py; SMAK: build\truck.mjs;
           pictures: build\previews.mjs and the shots in build\shots.txt)
For the game: precache st_truck.mdl and st_truck_wreck.mdl at map start. Untried in the game: the controllers, the attachments past 3,
the masked holes, the drive rate.

THE GUNNER'S PLACE (2026-12-21; built into new\, not installed yet)
------------------------------------------------------------------
  The ring is wider (36.8 inside), the gun lies forward on its pivot and has two spade grips, so that the gunner stands in the ring and
  not in its rim or his gun. The shield is three plates with a slot for the barrel. Pivot (74, 0, 134), muzzle (120.5, 0, 134.4). Free of
  the cab and the bed all the way round at 10 down; ahead the gun goes 25 down. His place and his hands': rig.json, crew_points.
