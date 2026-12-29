ST_VTOL -- HAVOC 9 Strategy mode's VTOL gunship: two tilting ducted fans, a cannon under the nose, two rocket pods; and its wreck
================================================================================================================================

Our own design (docs\STRATEGY.txt 8.11.9), no copy of any game's aircraft. Built on the gunship's script (..\gunship\blender).

  st_vtol.mdl         6,135 triangles, three 3-colour sides x three damage stages, burnt
  st_vtol_wreck.mdl   5,505 triangles. Skins 0 burnt, 1 neutral, 2 MSR, 3 Insurrection (aged paint)

Building:  set BLENDER=<blender.exe>, node build\run.mjs [model] [mdl] [previews]     (about 85 s, 4 threads)
  blender\vtol_build.py   the shape, the UVs, every paint. --shape: quick, without the light and the damage
  build\vtol.mjs          source\ and work\ to the two .mdl files in export-weapons\strategy\ts\models\h9\strategy, checked for goldsrc and xash;
                          copy them to H9XASH\ts\models\h9\strategy
  build\previews.mjs      previews\turntable.png and sheet.png

Units; x forward, y left, z up, the origin on the ground. 302 over the fans, 406 long, 124 high without the aerial.
Skins        colour + 3 x damage (colour 0 neutral, 1 MSR, 2 Insurrection; damage 0 whole, 1 damaged, 2 heavily damaged), 9 burnt
Sequences    0 idle, 1 spin (the fans turn against each other)
Controllers  0 the left fan's tilt, 1 the right's: -20..90 degrees, 0 they blow down, 90 straight back
Bones        root, hull, nacelle_l and nacelle_r (0 +-50 88), fan_l and fan_r (0 +-101 88), chin_yaw (126 0 27), chin_pitch (126 0 20.5):
             the code turns the cannon by these two names, as the gunship's
Attachments  0 muzzle_chin (166 0 20.5), 1 rocket_l, 2 rocket_r (75 +-40 42), 3 jet_l, 4 jet_r (the fans' blast), pipe_*, seat_*, eye_*, fx_*
Crew         the pilot behind and above (hip 43 0 58), the gunner in the nose (hip 87 0 45): source\rig.json "crew_points"
