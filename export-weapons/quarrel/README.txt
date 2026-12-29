S-4 QUARREL -- the Strategy maps' own rocket launcher, in place of the Mech's in a man's hands (weapon 41)
==========================================================================================================

An original design (no real thing or other game's copied) in the look of the Warden and the Breaker, for both sides: four tubes in a tan
shell that lies on the shoulder, a dark receiver, a cassette of four red-nosed rockets from below, and a sight whose window folds up as it is
drawn. Only the look, the name and the sounds are new: damage, clip, salvo, speed and reload are weapon 41's (h9_mechrocket_*).

WHERE. On h9_st_ maps, while the server's h9_fieldgear is 1 (its default) and the three files are there: mp.dll points the weapon's row at
them for every player who is no Mech and has not the light launcher (ts_mechrocket.cpp, TSLightRocket_Turn). Every other map has the Mech's.

WHAT IS HERE
  ts/models/h9/{v,p,w}_quarrel.mdl     in the owner's hands, on another player's shoulder, on the ground
  ts/sound/h9/quarrel/fire.wav         one rocket leaving (the server plays it, at its own speed); the others are the owner's hands (events in v_)
  ts/sprites/weapons/quarrel.spr       the weapon bar's and kill feed's picture
  source/    the Python that builds and paints it, the triangles and pictures it writes, the CC0 recordings (sound/SOURCES.md)
  build/     models.mjs, anims.mjs (its six animations), make_sounds.py, ship.sh (builds, copies into the game's folders, team hands, the
             client's list of stock files; then client.dll must be built)

THE PARTS AND THE BONES (the donor is v_m60, whose sequences are v_mechrocket's by number: idle, draw, shoot, shoot2, reload, stock)
  SQ_frame -> m60     shell, receiver, grips     the sight -> cover     the cassette -> bullet7     the trigger -> trigg
  2700 triangles in v_, 1364 in p_ and w_ (parts SQL_*, whose body is set higher, so that the tube lies on the shoulder).

THE ANIMATIONS (build/anims.mjs; frames at the sequence's own rate)
  Reload 3.00 s, what h9_mechrocket_reload asks for. Idle loops in 3 s. The stock blow is never played (the launcher has none).
  Aimed (reTS common/h9_aim.h) the view model moves 3.65 left, 1.2 up and 2 ahead: the crosshair stands in the sight's window. The receiver's
  back is lined inside (lined), for the near plane reaches it on a wide screen.

TO MAKE THEM AGAIN (from the repository's root)
  blender --background --factory-startup --python export-weapons/quarrel/source/run_quarrel.py
  python export-weapons/quarrel/build/make_sounds.py export-weapons/quarrel/ts/sound      (needs pysdt, numpy and ffmpeg)
  bash export-weapons/quarrel/build/ship.sh

LICENCE. The scripts are GPL-3.0-or-later (tools/LICENSE-GPLV3.txt).
