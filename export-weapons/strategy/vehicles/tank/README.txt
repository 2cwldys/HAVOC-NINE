ST_TANK -- HAVOC 9 Strategy mode's main battle tank (and its wreck)
=====================================================================

Our own design: an apocalyptic-era tank, modelled and painted by script in Blender and made into GoldSrc models with SMAK.
Nothing is copied from any other game (no C&C, Empires or PlanetSide names, shapes or art).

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

Textures (8-bit indexed BMPs, here in source\, and inside the .mdl)
-------------------------------------------------------------------
  st_tank.bmp 512x512             the body, neutral paint (worn olive and grey; grey panels; unit number 07)
  st_tank_msr.bmp 512x512         MSR: blue-grey, bright blue panels, a ring with two chevrons, number 1-24
  st_tank_ins.bmp 512x512         Insurrection: rust-brown, red panels, a ring with three claw slashes, number 2-66
  st_tank_burnt.bmp 512x512       burnt: charred black and rust, ash on the roofs, heat tint by the turret ring
  st_tank_track.bmp, _track1, _track2   512x64: the track band in three tread phases (a third of a link apart)
  st_tank_trackb.bmp 512x64       the burnt track
  st_tank_wreck_rust*.bmp 512x512 the wreck's old paints (rusted; rusted with faded MSR blue; with faded Insurrection red)

Skins of st_tank.mdl: the entity's skin = paint + 4 x tread phase
  paint 0 neutral, 1 MSR (blue), 2 Insurrection (red), 3 burnt;  tread phase 0, 1, 2  ->  skins 0..11
  (GoldSrc cannot scroll a model's texture: the vehicle code makes the tracks run by stepping the phase, about one step for every
  2.33 units the track moves (a link is 7.0 units: 89 links on a band 623 long); skins 4..11 are 0..3 with the treads moved.)
Skins of st_tank_wreck.mdl: 0 freshly burnt, 1 old and rusted, 2 old with faded MSR blue, 3 old with faded Insurrection red.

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
  The kit's pictures do not draw controllers: smak_aim.png turns the same two bone values by hand.

Attachments (the client keeps the first four for an entity, cl_entity_t.attachment[4]: muzzle flash and exhaust effects use those;
the seats and eyes are for the server's GET_ATTACHMENT. Valve's studiomdl would refuse more than 4 (studio.h MAXSTUDIOATTACHMENTS);
SMAK writes all eight, and whether every engine hands out 4..7 to the server must be checked in the game):
  0 muzzle         gun     (197, 0, 0)          the main gun's mouth
  1 exhaust_l      hull    (-166.5, 58.5, 16.8) the left exhaust pipe's mouth (world -166.5, 58.5, 46.8)
  2 exhaust_r      hull    (-166.5, -58.5, 16.8)
  3 gunner_eye     turret  (17, -24, 36.5)      the gunner's sight on the roof, turning with the turret
  4 driver_eye     hull    (100, 22, 29)        under the driver's periscopes, front left (world 100, 22, 59)
  5 driver_seat    hull    (88, 22, 0)
  6 gunner_seat    turret  (-2, -24, -14)
  7 commander_mg   turret  (8.5, 29, 45.8)      the pintle gun's muzzle (the coaxial gun is in the mantlet, right of the main gun)

Sequences (the game asks for them by number):
  0 idle    31 frames at 15 fps, a loop: the engine running, the hull shivering (ACT_IDLE)
  1 fire    24 frames at 30 fps: the gun recoils 11 units and runs out; the hull rocks back and settles. No events: the code
            makes the flash and the sound at attachment 0
  2 drive   31 frames at 15 fps, a loop: the hull pitching and bobbing, each track riding up and down
Hit boxes: one on each bone but the root (hull, both tracks, turret, gun), group 0.

st_tank_wreck.mdl: the same six bones, posed as it came to rest in its one sequence (idle): down on its broken suspension and listing
to the right, the right track thrown and lying beside it, the turret knocked a little off its ring and turned 21 degrees, the
gun drooping. No antennas, no hatch lid or pintle gun, no tarp, a drum, a lamp and two skirt panels gone. Attachments: 0
smoke_turret (out of the hatch), 1 smoke_engine (the engine deck). No controllers.

Building
--------
  node build\run.mjs [model] [mdl] [render] [previews] [--previews <folder>]
It takes the repository's heavy-job lock (export-map\heavy.mjs) and runs each step at below-normal priority:
  model     Blender (headless): blender\tank_build.py builds the shape, the UVs (smart project, one atlas) and paints every skin from
            the surface's own position (source\st_tank.obj, .mtl, rig.json; the 24-bit paints in work\, not kept in git)
  mdl       build\tank.mjs (SMAK): the 8-bit BMPs in source\, then st_tank.mdl and st_tank_wreck.mdl, checked for goldsrc
  render    Blender: blender\tank_render.py draws the .obj with the BMPs (Eevee)
  previews  build\previews.mjs (SMAK): the game's model drawn by the kit
The design's numbers are at the top of tank_build.py (hull, turret and gun positions, the wheels, the track); the paints and
markings in its SKINS table and paint_body(). Blender is found by BLENDER, else C:\Users\sdpay\AppData\Local\Programs\Blender-5.3.1.
SMAK by SMAK_DIR, else the repository's SMAK submodule, else C:\GITStorage\smak. The .obj alone also makes a one-bone prop:
  node <smak>\bin\smak.mjs obj source\st_tank.obj -o x.mdl --up z

For the game
------------
- New model names: the mod must precache st_tank.mdl and st_tank_wreck.mdl when the map starts (SMAK's rule 8).
- Not tried in the game yet: the controllers' signs, attachments 4..7, the tread phases and how the paint reads in the game's light.
