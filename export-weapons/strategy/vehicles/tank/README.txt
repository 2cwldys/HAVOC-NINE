ST_TANK -- HAVOC 9 Strategy mode's main battle tank (and its wreck)
=====================================================================

Our own design: an apocalyptic-era tank, modelled and painted by script in Blender and made into GoldSrc models with SMAK, on the
vehicles' shared library (..\lib, see ..\README.txt). Nothing is copied from any other game (no C&C, Empires or PlanetSide names,
shapes or art).

  ..\..\ts\models\h9\strategy\st_tank.mdl         the tank      (export-weapons\strategy\ts\models\h9\strategy\)
  ..\..\ts\models\h9\strategy\st_tank_wreck.mdl   the wreck: a separate model, for wrecks in maps and after a kill

The look
--------
A low wedge hull with slab sides leaning in 8 degrees and a shallow glacis; big road wheels and the track runs left open under
partial side skirts (on the right the middle panel is gone, with a scrap plate welded over the gap); a flat, wide turret set well
back, with a long gun, a fume extractor and a muzzle brake; stowage boxes on the turret sides, a bustle rack with a tarp roll, the
commander's hatch standing open with a pintle gun, two tall whip antennas, smoke dischargers on the cheeks; scrap armour plates
welded on the glacis and the turret cheeks; fuel drums on the rear; a sloped engine deck with grilles. Dark, desaturated paint with
light edge wear, rust, soot and scorch, hazard stripes on the nose, the rear, the skirts' noses, the muzzle brake and the rack.
The team's colour is in big panels you read at a distance: the turret sides, the stowage boxes, the skirts' upper band, the
fume extractor's band, and the turret roof and front hull roof (with the side's badge, for the commander's view from above).

Sizes (units; a player is 72 tall: see smak_scale.png)
------------------------------------------------------
  hull                 301 long (x -150..151), 160 wide over the hull, 171 over the skirts, roof 62 high
  turret roof          95 high (the cupola 102.5; the antennas' tips 186)
  gun                  183 long from the mantlet's face to the muzzle; the muzzle 223 ahead of the origin (72 past the nose)
  overall              392 long (the rear drums to the muzzle) x 171 wide
  the origin           on the ground, under the middle of the hull; +x is the front
  triangles            st_tank 2,756 (2,468 on the body texture, 288 the track bands); st_tank_wreck 2,468
  check                SMAK check: PASS for goldsrc, no warnings (form: boxiness 0.377, beside Half-Life's vehicles' median 0.342
                       and 95th in 100 0.456)

THE SKINS: colour x damage x tread phase
----------------------------------------
  skin = colour + 3 x damage + 10 x phase          burnt out: skin = 9 + 10 x phase
    colour   0 neutral (worn olive and grey, grey panels, unit 07), 1 MSR (blue-grey, blue panels, two chevrons, 1-24),
             2 Insurrection (rust-brown, red panels, three claw slashes, 2-66)
    damage   0 whole; 1 damaged: dents ringed with bare metal, scorched panels, soot streaks up from the hits, torn skirt edges
             and shell holes through the skirts (real holes), broad scrapes of bare metal; 2 heavily damaged: three times the
             hits, much more soot and scorch, paint burnt away in patches, hot spots glowing at the newest hits, the skirts torn
             far up
    phase    0, 1, 2: the tracks' links a third of a link on each time. GoldSrc cannot scroll a model's texture, so the vehicle code
             runs the tracks by stepping the phase, about one step for every 2.33 units the track moves (a link is 7.0 units: 89
             links on a band 623 long)
  So 0..8 are the nine paints at phase 0, 9 is burnt, and 10..29 are the same with the treads moved: 30 skin families.
  As the Mech does it (ts_mechwarrior.sma mw_wear: tsm_mech_wear 66), the code would pick damage 1 under two thirds of the
  vehicle's health and 2 under a third, and smoke and spark at the fx points under a third (mw_wreck, tsm_mech_smoke 33).

Texture memory: shared where the paint allows. The track band (512x64) is one texture for each tread phase and one burnt, shared by
every colour and damage. The body's atlas (512x512) cannot be shared: it is the whole tank's paint, so there is one for each of the
nine colour-and-damage paints and one burnt; ten 512x512 8-bit atlases, 2.6 MB of the 2.87 MB file (about 10 MB of the card's memory
once, for every tank on the map). The damaged, heavily damaged and burnt atlases are masked (flag 64, palette index 255 a hole,
coloured a dark char so a filtered edge reads as burnt): GoldSrc and Xash both draw such holes (SMAK's docs/ENGINES.md).

  st_tank.bmp, st_tank_msr.bmp, st_tank_ins.bmp                       whole (neutral, MSR, Insurrection)
  st_tank_<neutral|msr|ins>_d1.bmp, ..._d2.bmp                         damaged, heavily damaged (masked)
  st_tank_burnt.bmp                                                    burnt out (masked)
  st_tank_track.bmp, st_tank_track1.bmp, st_tank_track2.bmp            the track band at phase 0, 1, 2 (512x64)
  st_tank_trackb.bmp                                                   the burnt track
  st_tank_wreck_<neutral|msr|ins>.bmp                                  the wreck's old paints (rusted through faded paint)

THE COMMANDER'S HATCH (2026-12-21; built into new\ with the tracks below, not installed yet)
------------------------------------------------------------------------------------------
  The ring is wide enough for a man in armour (24.8 inside, 30 outside, its middle at -54, 25; the dark floor just above the roof), the
  lid lies well back behind it. The MG runs round the ring: bone cmd_ring (yaw, controller 2) carries its mount and the man, bone cmd_gun
  (pitch, controller 3) under it the gun with two spade grips. The antennas stand on the rear corners of the bustle rack, out of the
  barrel's way. Vehicle space at rest: cmd_ring (-54, 25, 100), cmd_gun (-37.5, 25, 113), grips (-40.3, 28.2, 113) and (-40.3, 21.8, 113),
  muzzle (0, 25, 113.4); the commander's hip (-57.3, 25, 99), eye (-47.3, 25, 128), feet (-57, 25, 60). rig.json's crew_points
  (lib\crew.py) has it all. Free of the roof, the lid and the antennas all the way round from 10 down to 60 up; at 25 down the barrel
  touches the roof. node ..\lib\crewsheet.mjs tank <out.png> draws him at the gun.

THE TRACKS OFF (2026-12-21; built into new\, not installed yet: the owner sees new\tracks_sheet.png first)
---------------------------------------------------------------------------------------------------------
  body = 1 x left + 2 x right        0 whole (as it always was, texel for texel), 1 the left track off, 2 the right, 3 both
  A side whose track is off shows its bare road wheels, the sprocket's teeth, a run of links caught over the sprocket and hanging, a
  short one slipped over the idler (build\tracks.mjs; 384 triangles a side). They wear the band's picture as st_tank_trackoff.bmp, so
  the tread's phases do not move them; burnt, they are burnt. Every skin works with every body. Later body groups (a crew) go after
  these two: from 4 on.
  The wheels then stand 3.5 units above the ground: lean the entity 1.6 degrees to that side and 1.75 down (both off: 3.5 down).
  st_track_piece.mdl   the loose length for the ground, 148 triangles, 94 x 37 x 13, its origin on the ground; skins 0, 1 burnt.
  This is the only tracked vehicle: the truck, the APC (8x8), the artillery (6x6) and the buggy run on wheels.

The rig (st_tank.mdl)
---------------------
Bones (each one's place from its parent, at rest; none is turned at rest):
  0 root      (0, 0, 0)        on the ground; parent of the hull and the tracks
  1 hull      (0, 0, 30)       the body, rocking on its suspension in the sequences
  2 track_l   (0, 64, 16)      the left track band and its wheels (parent root: they stay on the ground when the hull rocks)
  3 track_r   (0, -64, 16)     the right
  4 turret    (-20, 0, 32)     from the hull: the turret ring's middle on the roof (world -20, 0, 62); yaw about z
  5 gun       (48, 0, 19)      from the turret: the trunnions (world 28, 0, 81); pitch about y

Bone controllers (SMAK writes them; check passes):
  0  turret, ZR + RLOOP, -180 .. 180, rest 128      SetController(0, yaw): degrees, 0 straight ahead, + to the left
  1  gun,    YR,          10 .. -20, rest 85        SetController(1, elevation): degrees, -10 (down) .. +20 (up), + up
     (the range is written from +10 to -20 because a positive turn about y takes the muzzle down; the engine's SetController
      turns the sign when end < start, so the game's code passes elevation as it is)
  2  cmd_ring, ZR + RLOOP, -180 .. 180, rest 128    SetController(2, yaw): the commander's MG, from the TURRET's heading, + to the left
  3  cmd_gun,  YR,          25 .. -60, rest 75        SetController(3, elevation): -25 .. +60, + up (the game keeps to -10 .. +60)
  The kit's pictures do not draw controllers: smak_aim.png turns the same two bone values by hand.

Attachments. The client keeps the first four of an entity (cl_entity_t.attachment[4]): the muzzle flash and the exhausts' smoke use
those. The rest are for the server's GET_ATTACHMENT. Valve's studiomdl would refuse more than 4 (studio.h MAXSTUDIOATTACHMENTS);
SMAK writes all twelve, and whether every engine hands 4..11 to the server must be checked in the game. If it does not, use the
fx list of rig.json below, which needs no attachment at all.
  0 muzzle         gun     (197, 0, 0)          the main gun's mouth
  1 exhaust_l      hull    (-166.5, 58.5, 16.8) the left exhaust pipe's mouth (world -166.5, 58.5, 46.8)
  2 exhaust_r      hull    (-166.5, -58.5, 16.8)
  3 gunner_eye     turret  (17, -24, 36.5)      the gunner's sight on the roof, turning with the turret
  4 driver_eye     hull    (100, 22, 29)        under the driver's periscopes, front left (world 100, 22, 59)
  5 driver_seat    hull    (88, 22, 0)
  6 gunner_seat    turret  (-2, -24, -14)
  7 commander_mg   cmd_gun (37.5, 0, 0.4)       the commander's gun's muzzle (the coaxial gun is in the mantlet, right of the main gun)
  8 fx_engine      hull    (-100, 0, 36.5)      smoke off the engine deck (world -100, 0, 66.5)
  9 fx_turret_ring hull    (-20, 47, 33)        sparks at the turret ring, left
 10 fx_skirt       hull    (-6, -84, 0)         sparks at the torn right skirt
 11 fx_hull_side   hull    (52, 78.5, 22)       smoke out of the left hull side

FX POINTS (source\rig.json, "fx": 13 points; smak_fx.png marks them). Each has its bone, "at" (in the model at rest), "local" (in
the bone's space), "out" (the way out of the surface, for the smoke's or sparks' direction) and "for" (smoke or sparks):
  engine, engine_l, engine_r                the engine deck's grilles                     smoke
  turret_ring_l, turret_ring_r, _back       the turret ring's edge                        sparks
  skirt_r, skirt_l                          the torn skirts                               sparks
  hull_side_l, hull_side_r                  the upper hull's sides                        smoke
  glacis                                    the glacis                                    sparks
  hatch (turret)                            out of the commander's hatch                  smoke
  bustle (turret)                           the turret's rear                             sparks
  The hull's points move with the entity's angles alone (the hull's rocking in the sequences is under a unit). The turret's turn
  with controller 0 too: turn "local" about z by the turret's yaw, then add the turret bone's place in the model (-20, 0, 62).

Sequences (the game asks for them by number):
  0 idle    31 frames at 15 fps, a loop: the engine running, the hull shivering (ACT_IDLE)
  1 fire    24 frames at 30 fps: the gun recoils 11 units and runs out; the hull rocks back and settles. No events: the code
            makes the flash and the sound at attachment 0
  2 drive   31 frames at 15 fps, a loop: the hull pitching and bobbing, each track riding up and down
Hit boxes: one on each bone but the root (hull, both tracks, turret, gun), group 0.

st_tank_wreck.mdl: the same six bones, posed as it came to rest in its one sequence (idle): down on its broken suspension and listing
to the right, the right track thrown and lying beside it, the turret knocked a little off its ring and turned 21 degrees, the
gun drooping. No antennas, no hatch lid or pintle gun, no tarp, a drum, a lamp and two skirt panels gone, the skirts torn. Skins:
0 burnt, 1 old and rusted, 2 old with faded MSR blue, 3 old with faded Insurrection red. Attachments: 0 smoke_turret (out of the
hatch), 1 smoke_engine (the engine deck), 2 fire_skirt (the torn skirt). No controllers.

Building
--------
  node ..\run.mjs tank [model] [mdl] [render] [previews] [--previews <folder>]
It takes the repository's heavy-job lock (export-map\heavy.mjs) and runs each step at below-normal priority:
  model     Blender (headless): blender\tank_build.py builds the shape and hands it to lib\vehlib.py, which unwraps it (one atlas),
            paints every skin from the surface's own position (source\st_tank.obj, .mtl, rig.json; the 32-bit paints in work\,
            not kept in git)
  mdl       build\tank.mjs (SMAK, with lib\vehicle.mjs): the 8-bit BMPs in source\, then st_tank.mdl and st_tank_wreck.mdl,
            checked for goldsrc
  render    Blender: lib\render.py draws the .obj with the BMPs (Eevee); the shots are listed in build\shots.txt
  previews  build\previews.mjs (SMAK): the game's model drawn by the kit
The design's numbers are at the top of tank_build.py (hull, turret and gun positions, the wheels, the track); the team panels and
markings in its markings(); the paints, weathering and damage in lib\vehlib.py. Blender is found by BLENDER, else
C:\Users\sdpay\AppData\Local\Programs\Blender-5.3.1. SMAK by SMAK_DIR, else the repository's SMAK submodule, else C:\GITStorage\smak.
The .obj alone also makes a one-bone prop: node <smak>\bin\smak.mjs obj source\st_tank.obj -o x.mdl --up z

For the game
------------
- New model names: the mod must precache st_tank.mdl and st_tank_wreck.mdl when the map starts (SMAK's rule 8).
- Not tried in the game yet: the controllers' signs, attachments 4..11, the tread phases, the masked holes and how the paint reads in
  the game's light.
