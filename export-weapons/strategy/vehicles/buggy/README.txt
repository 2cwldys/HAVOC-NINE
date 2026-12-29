ST_BUGGY -- HAVOC 9 Strategy mode's light buggy (a fast three-seat raider and scout), its crew, and its burnt wreck
=================================================================================================================

Our own design, on the vehicles' library (..\README.txt): an apocalyptic-era open buggy, a driver and a gunner on a light MG.
Nothing is copied from any other game's names, shapes or art.

  ..\..\ts\models\h9\strategy\st_buggy.mdl         the buggy, its driver and gunner as bodyparts of their own
  ..\..\ts\models\h9\strategy\st_buggy_wreck.mdl   the burnt wreck: upright (its front right wheel torn off, lying beside it) or
                                                   on its roof

The look
--------
An open tube space frame and roll cage (a dash hoop, A-pillars and roof rails, the main hoop behind the driver with its diagonal,
back stays down to a rear hoop), double wishbones at every corner with orange coil-over shocks in plain sight (long travel: their
outer ends stay with the wheels while the body moves, see Bones), big knobbly tyres on dished beadlock rims, a skid plate under a
short nose (the radiator behind a bolted-on armour plate, a second plate on the bonnet), a push bar with a lamp pair, thin armour
plates bolted to the cockpit's sides, two bucket seats (the driver's on the left, the passenger's on the right) with an ammo crate and a radio between them, a tread-plate locker for
the gunner to stand on, the ring on its stand with a light belt-fed MG and a small shield, mesh panels behind the cage with
jerry cans racked on them, the bare engine at the back (two finned banks in a vee, a red air filter drum, the headers into
silencers and two pipes out past the spare wheel), a scrap sheet for shade over the driver, a whip antenna with the side's pennant.
Team colour on the side plates, both nose plates, the bonnet's top, the shield's lower plate, the pennant, the crew's vests;
badges on the bonnet, the nose plate and the shield; the unit number on the side plates (large: it must read at 512x512) and the
lower nose plate; hazard stripes on the push bar, the rear hoop's top bar and the ring's stand.

The crew are the side's own PLAYER MODELS, put there by the game (rig.json, crew_points): the driver's hip (4, 16, 29), feet (35, 16, 18.7),
hands on the wheel at (25, 16, 47.5); the gunner's hip (-44.2, 0, 69), feet (-43.8, 0, 30), hands on the two spade grips (-28.55, +-3, 84.8).
The model's own two figures below stay in the file but are OFF: bodyparts 1 and 2 are 0 (nobody) unless pev->body is set.
The two figures (stylised low-poly, zone "crew, zone "crew"): a helmet with a band in the side's colour, goggles, a scarf over the lower
face, fatigues in the side's camouflage colour, a vest in its panel colour, dark gloves and boots. The driver sits with his hands on
the wheel; the gunner stands in the ring, his hands on the MG's spade grips (his forearms stretch to the gun bone, so his hands
follow the MG when it is raised). The damage states leave them alone (a little dirtier); in the burnt and aged paints they are
holes. Use body 0 with the burnt skin (9): the crew's island edges stay faintly visible on it.

Sizes (units; a player is 72 tall: smak_scale.png)
--------------------------------------------------
  length 213 (x -106.9..106.1, the exhaust pipes to the push bar's lamps); width 108 over the tyres (y +-54); the cage's roof 76.4
  (kept low so the MG swings over it), the shield's top 95, the gunner's helmet 103.5, the antenna and pennant 120.
  Wheels: radius 18 (a knob straight down stands on the ground), 14 wide, axles at x 68 (front) and x -64 (rear), y +-47; the
  four ground points (68, +-47, 0) and (-64, +-47, 0): front 68 and rear 64 from the origin, track 94.
  triangles: st_buggy 3,828 (the body 2,844, the driver 492, the gunner 492); st_buggy_wreck 2,476
  check: SMAK PASS for goldsrc; one warning, expected: "motion: lockstep" in drive (the wheels turn together). Form: 56% of the
  surface on the axes, boxiness 0.323. The body's submodel: 1,938 points (GoldSrc holds 2,048), 1,420 normals.

Skins: skin = colour + 3 x damage, burnt 9 (no treads: 10 skins); the crew wear the same skin
  colour 0 neutral (unit 44), 1 MSR (1-31), 2 Insurrection (2-58); damage 0 whole, 1 damaged, 2 heavily damaged (the side and nose
  plates torn: real holes, masked textures). Textures st_buggy.bmp, st_buggy_msr.bmp, st_buggy_ins.bmp,
  st_buggy_<colour>_d1.bmp, _d2.bmp, st_buggy_burnt.bmp (512x512); the wreck's st_buggy_wreck_<colour>.bmp.

Bodyparts (pev->body = driver + 2 x gunner)
  0 body     the buggy (one submodel)
  1 driver   0 nobody, 1 the driver (on the hull)
  2 gunner   0 nobody, 1 the gunner (on the ring: he turns with it; his hands on the gun bone)
  body 0 empty, 1 the driver only, 2 the gunner only, 3 both.

Bones
  0 root (0, 0, 0)   1 hull (0, 0, 30): the body on its springs   2 turret (-35, 0, 64): the gunner's ring, yaw
  3 gun (-25, 0, 85): the MG's trunnion, pitch   4 wheel_l1 (68, 47, 18)   5 wheel_l2 (-64, 47, 18)   6 wheel_r1 (68, -47, 18)
  7 wheel_r2 (-64, -47, 18): on the root, each at its wheel's middle, spinning about y
  rig.json "corner_bones": the wishbones' and knuckles' outer ends and the coil-overs' lower halves hang from the root (where the
  wheels are), their inner ends and tops from the hull: when the body moves (idle, drive, land) they swing and the springs work.

Bone controllers (as the truck's)
  0  turret    ZR + RLOOP  -180 .. 180   SetController(0, yaw): 0 ahead, + to the left; the ring, shield, gunner and MG clear the
                                         cage all the way round (smak_ring.png)
  1  gun       YR          24 .. -50     SetController(1, elevation): -24 .. +50, + up (written backwards: the engine turns the sign).
                                         mp.dll keeps it higher where the cage is under it (h9_vehicle_calc.h)
  2  wheel_l1  ZR          -32 .. 32     SetController(2, steer) and SetController(3, steer) with the same value: + to the left
  3  wheel_r1  ZR          -32 .. 32

Sequences
  0 idle    31 frames, 15 fps, loop: the engine running, the body shivering on its springs
  1 drive   31 frames, 15 fps, loop: every wheel one turn (2 pi 18 = 113.1 units round) in 2 seconds, the body pitching and rolling on
            its long springs; at framerate 1 that is 56.5 units a second (pev->framerate = speed / 56.5)
  2 fire    6 frames, 30 fps, loop: the MG's recoil
  3 land    20 frames, 30 fps, once: down from a jump, the body sinking 8 units on the coil-overs and bouncing back

Attachments (the client keeps the first four)
  0 mg_muzzle (gun) (8, 0, 85.4): 43 ahead of the ring's middle   1 exhaust (hull) (-107, 27.5, 36): the left pipe's mouth
  2 gunner_eye (gun) (-34, 0, 96): 9 behind the trunnion, 11 above it   3 driver_eye (hull) (8, 16, 62)
  4 driver_seat (hull) (5, 16, 24)   5 gunner_seat (hull) (-44, 0, 30): where he stands, on the locker's tread plate
  The passenger's seat is at (5, -16, 24), his eye at (8, -16, 62); the client draws him, he is no body part
  6 fx_engine (hull) (-71, 0, 60)   7 fx_nose (hull) (92, 0, 38)
source\rig.json "fx": 12 smoke and spark points (engine, exhaust, radiator, nose plate, the side plates, the jerry cans on each side,
a front and a rear wheel, the cockpit, the ring), each with bone, at, local, out and what it is for. rig.json also keeps "seats",
"wheels" (radius, width, axles, half track, centre height) and "crew" (each figure's parts).

st_buggy_wreck.mdl: the same bones, two sequences: 0 idle (upright): down on its front right on the bare wishbones, that wheel torn
off and lying on the ground beside it (the wreck's own, on the free wheel_r1 bone), the front left wheel splayed out, the rear right
leaning, the ring turned; 1 rolled: the same on its roof, resting on the cage and the rear hoop, the torn-off wheel beside it. Each
pose is set on the ground by measuring it (build\buggy.mjs). No crew, no MG, shield or cradle, no radio; the nose plates and the
right side plate gone, the jerry cans burnt up, the left lamp, the antenna and its pennant gone. Skins 0 burnt, 1 old and rusted,
2 old with faded MSR blue, 3 with faded Insurrection red. Attachments 0 smoke_engine, 1 smoke_cockpit, 2 fire_fuel.

Building:  node ..\run.mjs buggy [model] [mdl] [render] [previews]   (Blender: blender\buggy_build.py; SMAK: build\buggy.mjs;
           pictures: build\previews.mjs and the shots in build\shots.txt)
For the game: precache st_buggy.mdl and st_buggy_wreck.mdl at map start. Untried in the game: the controllers, the attachments past 3,
the masked holes, the drive rate, the crew bodyparts.
