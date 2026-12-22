ST_GUNSHIP -- HAVOC 9 Strategy mode's gunship: a chin gun, a machine gun in each door, a rocket pod on each side; and its wreck
================================================================================================================================

Our own design (C:\GITStorage\strategy-resume\GUNSHIP_AA_DESIGN.md), nothing copied from another game. The owner approved the model
for the game on 2026-12-21; it is installed together with its code, until then the .mdl files stay in this folder.

  st_gunship.mdl         6,427 triangles, three 3-colour sides x three damage stages, burnt
  st_gunship_wreck.mdl   5,539 triangles: two blades broken off short, one lying on the ground, the glass, a main wheel, the right
                         door and tail plate gone. Skins 0 burnt, 1 neutral, 2 MSR, 3 Insurrection (aged paint)

Building:  node build\run.mjs [model] [mdl] [previews]     (about 70 s, 4 threads; H9_HEAVY_LOCK picks the lock;
             it does not start beside a measurement)
  blender\gunship_build.py   the shape, the UVs, every paint. --shape: quick, without the light and the damage (--all: with the damage)
  build\gunship.mjs          source\ and work\ to the two .mdl files, checked for goldsrc and xash
  build\previews.mjs         previews\sheet.png
Paints are data: a side is one line in lib\vehlib.py (LOOKS) and one number in gunship_build.py (NUMBERS).

Units; x forward, y left, z up, the origin on the ground under the rotor. Fuselage 78 wide, 151 high to the rotor, -283..168 long;
the rotor turns through 230. Doors on both sides x -30..46, z 25 (the floor)..80: people inside sit or crouch.

Skins        colour + 3 x damage (colour 0 neutral, 1 MSR, 2 Insurrection; damage 0 whole, 1 damaged, 2 heavily damaged, only
             here the fin and tail plane are torn), 9 burnt
Sequences    0 idle, 1 spin (both rotors)
Controllers  0 left door gun yaw -65..65, 1 its pitch -50..30 (+ up), 2 right door gun yaw, 3 its pitch. GoldSrc has four, so all
             are used
Chin gun     The front gunner's: the code turns the two bones itself, chin_yaw about z (+ to the left) and chin_pitch about y (+ y is
             the barrel DOWN, as in the engine's angles). Clear of the hull, the sensor and the nose wheels, checked on the mesh every
             15 degrees of yaw and 5 of pitch: yaw -90..90, from 50 down to 5 up. Higher or farther round, the barrels
             go into the nose. Pointing down, the back of the gun goes up into its mount under the belly; it does not show outside
             or in the cockpit. The muzzle is 40 in front of chin_pitch (attachment 0)
Bones        root, hull, rotor (0 0 136), tailrotor (-250 9 118), chin_yaw (120 0 29), chin_pitch (120 0 20.5), door_l_yaw and
             door_l_pitch (16 26.5 54), door_r_yaw and door_r_pitch (16 -26.5 54): gun, seat and gunner turn together. Free to 60
             degrees of yaw either way and 45 down
Attachments  0 muzzle_chin (160 0 20.5), 1 muzzle_door_l, 2 muzzle_door_r (16 +-71.7 57.4), 3 rocket_l, 4 rocket_r (110 +-55 30),
             5 pipe_l, 6 pipe_r (the exhausts), then seat_* and eye_* of pilot, gunner, door_l, door_r, passenger_l, passenger_r, then
             fx_*. The client keeps the first four; the rest are for the server.
Crew         source\rig.json "crew_points": the door guns' grips, the sticks, each seat's hip, eye and foot (the form: lib\crew.py)
