FIELD GEAR -- the Strategy maps' own frag, sword and knife, in place of TS's M61, katana and combat knife (weapons 24, 34, 25)
==============================================================================================================================

Original designs (no real thing or other game's copied), in the blocky look of the ten army guns; both sides carry the same ones, as they
do the Warden and the Breaker. Only the look, the names (Frag Grenade, Field Saber,
Trench Knife) and the frag's sounds change: damage, reach and fuse are TS's.

WHERE. On h9_st_ maps, while the server's h9_fieldgear is 1 (its default) and a thing's three files are there: mp.dll points the weapon's
row at them as the map starts (H9FieldGear_ResolveAssets, h9_sentrykit.cpp) and back at TS's on any other map. The thrown frag and blades,
the zone soldiers' knife (msscript guards.cpp) and the hand sets (ts_matchmode g_hand_files) follow the same cvar.

WHAT IS HERE
  ts/models/h9/{v,p,w}_{frag,saber,trenchknife}.mdl     in the owner's hands, another player's, on the floor and in flight
  ts/sound/h9/frag/{pin,lever}.wav     the owner's hands (events in v_frag)     bounce1..3.wav     on the ground, for everyone
  ts/sprites/weapons/{frag,saber,trenchknife}.spr     the weapon bar's and kill feed's pictures, from the p_ models:
             node export-weapons/smartpistol/build/hudsprite.mjs <p_model> <out.spr> [preview.png] [level]   (level: the two blades)
  source/    run_fieldgear.py (Blender: shapes and paint), the triangles and pictures it writes, the CC0 recordings (sound/SOURCES.md)
  build/     models.mjs, make_sounds.py, ship.sh (builds, copies into the game's folders, team hands, the client's list of stock files)
The arms, bones and animations of the v_ files are the donors', so the sword fight's own poses (h9_blade_pose.h) work on the sabre. The two
blades keep the donors' second body, the bloody one.

TRIANGLES (v_ / p_ and w_)     frag 1026 / 594     saber 1374 / 454     trenchknife 764 / 200

TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/fieldgear/source/run_fieldgear.py
  python export-weapons/fieldgear/build/make_sounds.py export-weapons/fieldgear/ts/sound      (needs pysdt, numpy and ffmpeg)
  bash export-weapons/fieldgear/build/ship.sh       then client.dll must be built, for its list of stock files

LICENCE. The scripts are GPL-3.0-or-later (tools/LICENSE-GPLV3.txt).
