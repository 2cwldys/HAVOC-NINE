# Music and damage elements on adventure maps (RS research, 2026-12-06)

## Music: why adv_ maps are silent

- H9's only in-match music is ts_matchmode.sma's ambient queue: `music_wanted_here()` (src/ts_matchmode.sma:29890) allows
  match mode or rp_ maps; on adv_ maps match mode turns off (:7389) and adv_ is not a roleplay name (:5210). h9_radio's
  rotation asks the same function (src/h9_radio.sma:541).
- msscript has none: Classic's `playmp3` compiled out (msscript/src/core/scriptcmds.cpp:4354-4356), NETMSG_MUSIC never
  registered (host/host.cpp:15), worldspawn `map_music_*` keys parsed but unread (core/global.cpp:47-50), msarea_music
  and friends not ported.
- Ways that work for co-op on every H9 client: the Xash client command `mp3 play|loop|stop <file>` sent from the
  server (ts_matchmode already does `client_cmd(id, "mp3 play sound/music/%s")`, :30166). One stream, hard cut, no
  crossfade. trigger_cdaudio and worldspawn `sounds` reach only player 1; ambient_generic is a 3D wav (too big).
- Players' opt-out: userinfo `tsm_music` "0" (ts_matchmode :29736, :29827).

## Music: owner's decision

Strike-driven (option A), any track H9 ships (ts/sound/music). Hooks in strike.cpp (lines as of RS): ArenaStart :1351
combat track; arena clear :1424 successful.wav then exploring after ~4 s; BossStart :1735 boss track (bigwarning.wav
:1760 covers the cut); ArenaReset/BossReset :1328/:1718 back to exploring; Complete :1690 stop. Keys from the sheet:
`music` on arenas, bosses and the hold, a map default for exploring. Skip bots and tsm_music 0.

Track picks by length and name only (owner may swap by ear): exploring rachels_song (288 s) or vangelis (619 s); arena
clubbedtodeath_ii (370 s) or supression (148 s); spider mech grammaton_cleric (78 s); Excavator equilibrium (282 s).
Avoid equilibrium_suite (1105 s, quiet) and the loud TS tracks. The H9-added tracks are 5-20 dB quieter than TS's own.
Licence: the H9-added tracks (likely film scores) have no licence on file; the owner accepted using them since H9
already ships them.

## Damage elements: owner's decision

Elements only (no elemental shields). Ballistic = pierce, Shock = lightning, Thermal = fire, Cryo = cold held back.
Laser Rifle, M82, Shock Baton: Shock. Mech Rocket: Thermal. Machete: slash. Other guns and the knife: Ballistic.
Robots and drones weak to shock (1.5), spider 1.25; mutant weak to thermal (1.5). Holy and other fantasy leftovers
removed from the tables. Hit log shows lightning as "shock", fire as "thermal". Implemented by EL.
