STRATEGY MODE VEHICLES -- one folder each, on a shared library
================================================================

  tank\     st_tank.mdl, st_tank_wreck.mdl         the main battle tank and its wreck (tank\README.txt)
  apc\      st_apc.mdl, st_apc_wreck.mdl           the armoured personnel carrier, its wreck upright and rolled over (apc\README.txt)
  truck\    st_truck.mdl, st_truck_wreck.mdl       the supply truck and its burnt wreck (truck\README.txt)
  buggy\    st_buggy.mdl, st_buggy_wreck.mdl       the light buggy (its crew as bodyparts) and its wreck, upright and rolled (buggy\README.txt)
  arty\     st_arty.mdl, st_arty_wreck.mdl         the self-propelled howitzer, its legs and spade, and its wreck (arty\README.txt)
  heli\     st_heli.mdl, st_heli_wreck.mdl         the helicopter's STAND-IN for the flight spike, SMAK alone (heli\README.txt)
  lib\      the library every vehicle is built with
  run.mjs   the build: node run.mjs <vehicle> [model] [mdl] [render] [previews] [--previews <folder>]

The models go to ..\ts\models\h9\strategy\ beside the Strategy mode's props. Each is our own design: nothing is copied from any other
game's names, shapes or art.

How a vehicle is made
---------------------
1. Blender, headless (<vehicle>\blender\<vehicle>_build.py): the parts from the library's shape helpers (lib\vehlib.py: lofts,
   prisms, lathes, plates, track bands, thrown tracks), each part an object on a bone. vehlib.main() smooths them, unwraps them into
   one 512x512 atlas (Blender's smart project), and paints every skin texel by texel from where the texel is on the model: the base
   paint and camouflage, the vehicle's own markings (its markings(): team panels, numbers, badges, hazard stripes), the shared
   details (wheels, glass, lamps, scrap plates), the weather, the damage states, burnt and aged. It exports <name>.obj/.mtl and
   rig.json into <vehicle>\source and the 32-bit paints into <vehicle>\work (not kept in git: the build makes them again).
2. SMAK (<vehicle>\build\<vehicle>.mjs with lib\vehicle.mjs): the paints made 8-bit BMPs (masked where torn), the parts put on
   their bones, the vehicle's sequences and controllers, every skin family, the check for GoldSrc, the .mdl files.
3. Pictures: lib\render.py (Blender, the .obj with the BMPs) and <vehicle>\build\previews.mjs (SMAK, the .mdl as the game draws it,
   with lib\look.mjs: the damage grid, a player beside it for scale, the fx points marked). lib\crewsheet.mjs draws the crews: both sides'
   player models at the guns, three aims, from the same numbers the game uses (lib\crewpose.mjs, rig.json crew_points).

The skins, the same for every vehicle (lib\vehicle.mjs skinOf)
----------------------------------------------------------------
  skin = colour + 3 x damage (+ 10 x tread phase on a tracked vehicle)     burnt out: 9 (+ 10 x phase)
  colour 0 neutral, 1 MSR (blue), 2 Insurrection (red); damage 0 whole, 1 damaged, 2 heavily damaged; tread phase 0..2.
  As the Mech (ts_mechwarrior.sma): damage 1 under two thirds of the vehicle's health, 2 under a third; smoke and sparks at the fx
  points of rig.json under a third. A wheeled vehicle has skins 0..9 only.
  Textures: the body's atlas once for each of the ten paints (the damaged ones masked: their thin plates torn open), the track band
  (tracked only) once for each phase and once burnt, shared by every paint. A wreck model: skins 0 burnt, 1..3 aged (neutral, MSR,
  Insurrection).

rig.json (each vehicle's source\): bones (name, parent, place in the model at rest), attachments (in order: the client keeps the
first four, so the muzzle, the exhausts and anything else a client effect reads come first; the rest are the
server's alone: docs\PITFALLS.txt 1, python tools\studio_attachments_check.py), fx (smoke and spark points: bone, at, local, out, for), wreck_drops and wreck_only (the parts the wreck model leaves
off, and has alone), size, triangles, parts (each part's bone and zone).

Needs: Blender 5.3 (BLENDER, else the owner's path), Node 18+, SMAK (SMAK_DIR, else ..\..\..\SMAK, else C:\GITStorage\smak).
run.mjs takes the repository's heavy-job lock (export-map\heavy.mjs) and runs every step at below-normal priority.
