ST_HELI -- HAVOC 9 Strategy mode's helicopter: a STAND-IN for the flight spike (M4), and its wreck
====================================================================================================

Our own shape, made by SMAK alone from boxes (build\heli.mjs): no Blender step, no painted atlas. It exists so that reTS's
h9_veh_heli (docs\STRATEGY.txt 8.11) has something of the right size to fly, in the sides' colours, with rotors that turn. The
real model comes later, on the vehicles' library like the others (..\README.txt), and should keep what is listed under "What
reTS reads" below. Nothing is copied from any other game's names, shapes or art.

  ..\..\ts\models\h9\strategy\st_heli.mdl         the helicopter (284 triangles)
  ..\..\ts\models\h9\strategy\st_heli_wreck.mdl   its burnt hull, the rotors gone (224 triangles)

  node build\heli.mjs [--previews <folder>]       writes both; the pictures are in ..\..\previews\heli

What reTS reads (dlls\h9_vehicle_calc.h MakeHeli, dlls\h9_heli_move.h Spec)
--------------------------------------------------------------------------
  Model space: x ahead, y left, z up; the origin under the skids at the middle.
  Size: the cabin and nose x -70..150, y +-38, z 14..96; the boom to x -256; the fin's top z 152; the skids at y +-42, z 0..6;
  the main rotor's disc 230 in radius at z 136 (Spec rotorRadius, rotorZ); the tail rotor at (-250, 9, 118).
  Bones: 0 root, 1 hull, 2 rotor (the hub, spins about z), 3 tailrotor (spins about y).
  Sequences: 0 idle (rotors still); 1 spin (a half turn of the main rotor in 6 frames at 60 a second; reTS plays it at
  framerate = the rotor's speed, 0 to 1, in sixteenths). SMAK warns that spin's last frame is not its first: it is a half turn on,
  which looks the same (two blades each way), so the loop has no jerk.
  Skins, as every vehicle's: colour + 3 x damage (colour 0 neutral, 1 MSR, 2 Insurrection; damage 0 whole, 1, 2), 9 burnt.
  The wreck: skin 0.
  The flight's collision is not the model: three 64-unit boxes at (0, 0, 32), (125, 0, 50), (-150, 0, 72) and four rays from the
  hub to the disc's edge (Spec probes, rotorRadius). The seats (six) and the fx points are MakeHeli's.
  SMAK's form warnings (a box with detail on it) are true and expected of a stand-in.

THE DOOR GUNS (2026-12-21; in new\, not installed yet)
-----------------------------------------------------
  Each is a machine gun with two spade grips now (it was a box 16 wide); the muzzles are where they were. The gunner crouches, his eye
  at z 73.5, so that he looks out under the door's top edge (78). At z 72 the guns sit high for that door: about 62, as on the gunship,
  would suit a man better, but the game's code has the muzzles' places. rig.json, crew_points.
