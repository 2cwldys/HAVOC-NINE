ST_SUPPLY -- HAVOC 9 Strategy mode's supply truck, and its burnt wreck
=======================================================================

Our own design, on the vehicles' library (..\README.txt): a huge old eight-wheeled heavy lorry, cab over the engine. No maker's
name or badge. It carries supplies to the outposts; what lies on its bed shows how much is left. It is not the Command Truck
(..\truck): no ring, no gun, no armour plates, a tarpaulin and a net over the load.

  new\st_supply.mdl         the truck                    NOT INSTALLED YET (for models\h9\strategy)
  new\st_supply_wreck.mdl   the burnt wreck, its crates on the ground

Sizes (units; a player is 72 tall)
----------------------------------
  length 390 (x -191..198.5), width 133, height 156. Wheels: radius 24, y +-51, axles at x 142, 80 (both steer), -84, -146.
  triangles: 6,090 with every load together.

Bodyparts:  0 "body" (one submodel)   1 "load" (four): 0 empty, 1 up to a third, 2 up to two thirds, 3 above that
            so pev->body is the number of the load itself. The collision is the same for all four.
Skins:      skin = colour + 3 x damage, burnt 9
            colour 0 neutral, 1 MSR blue, 2 Insurgent red; damage 0 whole, 1 damaged (dents, burnt paint, first holes), 2 heavily
            damaged (torn canvas and boards, the third right wheel's tyre in shreds: masked textures)
            The load's picture is the same in every colour, and burnt in 9.
Bones:      0 root   1 hull (0, 0, 50)   2..5 wheel_l1..l4   6..9 wheel_r1..r4 on the root, each at its wheel's middle
Bone controllers, as on the command truck:
            2 the left front wheels, 3 the right ones: -30 .. 30, both set to the same value, + to the left. The second axle hangs
            on the same two and turns 0.6 as far.
Sequences:  0 idle    31 frames, 15 fps, loop
            1 drive   31 frames, 15 fps, loop: every wheel one turn; pev->framerate = speed / 77

Attachments (the client keeps the first four; the exhaust's smoke comes from number 1)
  0 fx_engine (80, -20, 90) smoke   1 exhaust (90, -51, 158)   2 light_l (193, 43.5, 71)   3 light_r (193, -43.5, 71)
  4 driver_eye (152, 28, 119)   5 driver_seat (146, 28, 88)   6 passenger_1 (146, -28, 88)   7 fx_cab (150, 61, 78)
  8 fx_wheel (-84, -62, 26: the tyre that bursts)   9 fx_fire (84, 0, 92) at damage 2   10 fx_bed (-70, 0, 96)
source\rig.json: "fx" more smoke and spark points; "crew_points" the wheel (167, 28, 103) and the two seats (hips at 144, +-28, 90)
for the faction player models, as lib\crewpose.mjs takes them.

st_supply_wreck.mdl: one sequence. Skins 0 burnt, 1 old and rusted, 2 old with faded blue, 3 with faded red. Attachments
0 smoke_cab, 1 smoke_engine, 2 fire_bed.

Building:  node ..\run.mjs supply model mdl   (VEH_OUT = another folder for the .mdl files). Blender: blender\supply_build.py; SMAK:
           build\supply.mjs. Untried in the game.
