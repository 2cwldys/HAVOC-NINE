# h9_tsrp_hive — Paradise City + Alexandria + Xenon City in one map

Three decompiled city maps merged into one `.map` and joined by travel zones. Built with SMAK 0.25's
map model; the kit itself is only read.

- `out/h9_tsrp_hive.map` — the merged map, 16.09 MB, 19,736 world brushes, 1,880 entities.
- `out/h9_tsrp_hive.bsp` — the compiled map (BSP2, Xash limits).
- `out/tsm_spawns_h9_tsrp_hive.cfg` — 64 spawns for `ts_matchmode`: 32 per team, each team in its home city
  (team 1 Paradise City, team 2 Xenon City).
- `merge.mjs` — builds the map from the three sources, repairs the decompiler's geometry, adds the travel
  zones and the texture lights.
- `spawns.mjs` — proves and writes the spawn config against the merged map.
- `portals.mjs` — draws the three animated travel-zone sprites and copies them into `H9XASH\ts\sprites`.
- `afkroom.mjs` — the AFK room, sealed on its own east of Xenon City, added as merge.mjs's last step (below).
- `texlights.mjs` — finds the textures that light each city in its original `.bsp`, into `texlights.json`.
- `calibrate.mjs` — measures the merged compile's light round each texture light that starts from a guess,
  against the city's original, for `texlights.mjs`'s `SCALES`.
- `waypoints.mjs` — RCBot's waypoints for the three cities and the six portals, into `out/h9_tsrp_hive.rcw`
  (more than stock RCBot's 1024: the map needs the patched RCBot).
- `..\roamspots.mjs h9_tsrp_hive` — where the roaming citizens appear (`tsrp_roamspots_h9_tsrp_hive.cfg`, read by
  `tsrp_roambots.sma`): waypoints on open floor, out of the player spawn rooms, named by town. Without it citizens
  use the map's player spawn entities and crowd the small Xenon room. It reads this folder's waypoints and map, and the
  map's `siege.ini` and `zones.ini`; run it after `waypoints.mjs`, and with `deploy` to copy the cfg. It works the same for any new map.

## The stack

None of the three cities leaves room beside another, so they are stacked on the z axis and reached by
teleport. The default layout cuts Alexandria's dead 2.4 km rock slab off at z = -1600 (its own coordinates)
and adds a `NULL` cap, which puts all three cities inside the engine's ±4096 box:

| city | z range (merged) | shift |
|---|---|---|
| Xenon City | 411 .. 4040 | +955 |
| Paradise City | -1488 .. 411 | +2077 |
| Alexandria | -4040 .. -1488 | -2440 (slab cut at -1600) |

World extents: `-3977 -4036 -4040` to `3792 4040 4040` (7769 × 8076 × 8080).

`node merge.mjs --no-cut` keeps the cities whole (10,592 units tall, Alexandria's bunker and slab
included). That layout needs the raised-limit compiler **and** an engine that writes coordinates wider than
16 bits; the default cut layout runs in an ordinary ±4096 engine.

## The travel zones

Three two-way links, one between each pair of cities. Each end is a travel zone: a 48 × 48 × 64
`trigger_teleport` on the floor with an animated portal turning over it, in the colour of the city it leads
to (Paradise amber, Alexandria blue, Xenon teal). Walking in lands you 80 units in front of the other city's
zone back, facing away from it, so arriving never sends you straight back out.

| link | zone (x y floor) | yaw | zone (x y floor) | yaw |
|---|---|---|---|---|
| Paradise ↔ Alexandria | `pc` 1653 2676 -564 | 28 | `al` -922 -3187 -2360 | 90 |
| Paradise ↔ Xenon | `pc` -54 -1033 -1036 | 91 | `xe` -2812 -98 554 | 1 |
| Xenon ↔ Alexandria | `xe` 506 -1093 979 | 180 | `al` -765 1526 -2824 | 91 |

Entity names are `hive_<city>_pad_<to>` (the trigger), `hive_<city>_portal_<to>` (the sprite) and
`hive_<city>_arrive_<from>` (the `info_teleport_destination`). `merge.mjs` proves every zone and arrival
against the city's space model (floor, headroom, dry, no brush entity in the way, a clear line between them)
and stops the build on any that fails.

The portals are the map's own: `portals.mjs` draws `sprites/h9_portal_<city>.spr` (64 × 64, 24 frames,
additive, one loop every two seconds). A named `env_sprite` starts switched off unless spawnflag 1 is set,
so every portal sets it.

## The starport

Behind the blast door upstairs of Uncle Pikky's in Paradise City: a hall with two pads for the largest ships, a terrace with the
Dock Master's desk, a walk, a gallery, a round stair and two lifts. It stands in the empty rock inside Paradise's shell, so the
cities stay as they are; only three sloped trims in the hall's west wall reach 9 units past them, to x -3977. `merge.mjs` adds it as its last step:

| file | what it does |
|---|---|
| `starport.mjs` | the rooms: `starport()` returns their brushes, entities and texture lights, in the merged map's coordinates |
| `starport_fit.mjs` | `addStarport(map)`: takes the painted door out, checks that nothing of the cities stands in the rooms, adds them |
| `starport_tex.py`, `starport_wad.mjs` | draw its textures and write `wads/h9port.wad` (H9's own, nothing to license) |

- The pads are `info_h9_dock` entities (bay 1 at -2712 2057 -1464, bay 2 at -2712 3206 -1464, size 2400 1056 706, class L):
  `docs\SPACEDOCK_MEASUREMENTS.txt`. The ships the map takes are in `ts\maps\h9_tsrp_hive_subbsp.txt`.
- Over each pad a sky gate, four `func_door` panels named `bay_gate_1` and `bay_gate_2`, slides into the west wall for a ship (the
  dock's key `gate`).
- The blast door is `port_door`, two `func_door` halves that a trigger opens. `h9_tsrp_hive.sql` makes it the state property
  `h9_pc_starport_gate`, so that everybody walks through.
- The Dock Master and the Ship Salesman stand in `configs\arp\maps\h9_tsrp_hive\ports.ini`.
- `starport_fit.mjs` also puts faces of two places in Xenon and Alexandria that miss one another by a hair onto one plane
  (`PLACES`): with the starport in the map hlbsp cuts the world in another order, and drops faces at such hairs.

## The adventure gate's door

ARP_H9Gate's adventure gate (configs\arp\maps\h9_tsrp_hive\gates.ini, 92.96 167.56 -2243.97) stands at the west end of a sewer tunnel in
Alexandria. `gatedoor.mjs` (`addGateDoor(map)`, the step after the starport in `merge.mjs`) puts a blast door on the tunnel's end wall
(x 48, y 120 to 232, floor -2280, ceiling -2176): two leaves wearing the starport's door picture (CYBERDOOR, fitted whole over both, as on
`port_door`) in a frame of the tunnel's own wall (dwall2b, lined up with the wall round it). Five world brushes, 8 to 12 units out from the wall: solid, nothing opens
them or names them. The step stops the build if the wall is not where it was measured or anything stands where the door goes.

## The podium in Ed's Steakhouse

The decompile of Alexandria has the sloped plate of the podium by the entrance (-965 773 to -946 805) and no stand, so it floated. `alexandriaPodium(map)` in
`merge.mjs` puts a stand under it (dtanwall3, floor to plate). The map of 2026-12-23 was made without the merge, because the cities' sources and wads were
not on that PC: the same brush was put into the finished `h9_tsrp_hive.map` and that was compiled, with the textures read back from the shipped bsp. Nothing
else in the map's sources changed. The step in `merge.mjs` was checked for its shape only; the merge itself has not run with it.

## The AFK room

ARP_H9Afk's AFK room (`docs\ARP_AFK.txt`, `configs\arp\maps\h9_tsrp_hive\afk.ini`): a sealed waiting room where a player who types /afk waits, safe, and a pad
that brings him back to the adventure gate. `afkroom.mjs` (`addAfkRoom(map)`, merge.mjs's last step, after the gate's door) builds it in the empty space of Xenon
City's shelf, east of the city's sealed box (which ends at x 1822): more than 1000 units from any place of the three cities, inside the world's box as it was.

- Its spaces fit in the box x 2880..3392, y -3392..-3008, z 2304..2520, wrapped in 16 units of its own rock (`carve`), so it is sealed by itself: no door, no
  teleport, no waypoint and no `info_teleport_destination`, so nothing in the cities sees, hears or shoots into it, and nothing that floods the map's floor from its
  spawns and teleports (darkspots, roamspots, trashspots, homespots, siegespots, waypoints) reaches it. `AFK_ROOM` and `inAfkRoom()` are exported for such scripts.
- The box is 512 x 384 x 216: no two points of it are 700 units apart, the nearest an msscript hunter may be put round the player it hunts.
- It copies the cities' own rooms (`node afkroom.mjs refs` draws them into `afk_previews/ref-*.png`): Xenon's undercity, where fire barrels burn in grated
  tunnels (`e6basegrate` 1.5, `conc_lnd_crete` 2.5, `cds_metalw3b` 2, `e6bmetal`, the rusty `generic034`), and a Paradise flat for the lounge
  (`cds_woodwall` 1.5, `WOODFLOOR02_256`, `rub-cover2`, `HOWOOD1`, `Pared5d`).
- The hall: a barrel-vaulted tunnel (a half circle of 16 pieces, SMAK's `arch`) with three dark ribs on round columns (24 sides), rounded corners, round pipes
  along the walls, two arched niches with junk, a dim warm lamp (`au_lampshade`, 255 214 160) hung from the vault over the middle, where the floor is
  left open, a mattress, a table with three stools, debris, two dirty lamps on the north wall (`green_orange`; the eastern one's light flickers, style 10) and
  "AFK" painted (`cd_white`) on a dark plate on the west wall. Through an arched doorway in its north wall, the lounge: lower and flat-ceilinged, a leather
  couch (`models/h9/couch_leather-black.mdl`), an armchair, a coffee table on a small rug (`sinrug`), a hanging lamp (`au_lampshade`), shelves of junk, a
  round duct and a fan (`mtl22vent`). The light is in pools, in the hive's own colours.
- A model is only a point to the game, so players walk through a ts_model (as through every couch of the cities, which no propclip.ini line covers).
  The lounge couch has CLIP brushes in its shape (back 54 high, seat 24, arms 41, measured from the model's vertices): players, standing or crouching, stop
  at it and can sit or stand on it (upright only at the seat's front edge, under the duct); bullets and light pass, as through the model.
- At the hall's east end an arched alcove holds the way back: a pad (`h9p_pad`, 80 x 80, its middle 3340 -3264) inside a hazard-striped arch under the
  Alexandria portal (`sprites/h9_portal_al.spr`, the colour of the city the gate is in), its blue light on the alcove, and "GATE" glowing a little (`~LIGHT3B`)
  over it. The plugin takes a player in and out: walking onto the pad, or E on it, goes back.
- The build stops if anything of the cities stands within 64 units of its rock, or a brush of the room reaches out of it. merge.mjs counts the room as a sealed
  box, so its lights are no leak.
- Pictures: `node afkroom.mjs views` draws `afk_previews/afk-*.png` from the compiled map (its own light, the portal's sprite, the models), as `views.mjs`
  draws the city; `node afkroom.mjs refs` the cities' rooms it copies.

## Bots

`node waypoints.mjs` lays RCBot's waypoints over the three cities as one set (SMAK's `waypointsOf`, on the
merged brush source) and joins the six travel zones into it: a waypoint in the middle of each zone, flagged
TELEPORT, whose one path goes to the waypoint at its partner's arrival point; no other waypoint or path
touches a zone. RCBot's A* charges nothing for a path out of a TELEPORT waypoint, so a bot bound for another
city walks into a portal and goes on from where it lands.

- Doors and breakables are as they stand in the game: a door that nothing in the map ever opens is a wall to
  the walk (209 door names), and so is every `func_breakable`; a door a button or trigger opens is walked
  through.
- Lifts and trains are not ridden (RCBot cannot ride a `func_train`), so a bot does not reach every floor:
  Xenon's floors above and below its spawn floor, and Alexandria's two halves (Midgar and Golgotha), hang on
  them. Paradise's bots leave home by both of its portals and reach all of Paradise, Alexandria's south half
  and Xenon's lower level; Xenon's bots leave by their portal to Alexandria and reach its north half.
  Wherever a portal puts a bot, another portal is within walking reach.
- Paradise's way down to its portal to Xenon is a jump over the railing at the end of a tunnel, 233 down;
  the walk takes it and SMAK's paths do not, so the script joins it along the walk's own route (a JUMP
  waypoint, and one where it lands).
- 1,917 waypoints at a spacing of 160: more than stock RCBot's 1024 (which reads a longer file past the end
  of its array), so the map needs the patched RCBot (`rcbot-patch`, CHANGE 6: 4096 a map).

`node waypoints.mjs deploy` copies the `.rcw` into `<Half-Life>\rcbot\waypoints\ts\` and
`H9XASH\rcbot\waypoints\ts\`. RCBot works the visibility table out on the map's first load
(`rcbot\visibility\ts\h9_tsrp_hive.rcv2`).

## Compiling

The map is far past BSP29's limits (119,750 vertices and 82,810 faces; BSP29 allows 65,535 vertices) and SDHLT v1.2.0 has no
BSP2 switch: its hlbsp stops at `Exceeded MAX_MAP_VERTS`. Xash's own limits accommodate it (524,288 verts,
262,144 faces, 131,072 planes, 524,288 clipnodes), so it is compiled in SDHLT's Xash mode, which writes BSP2:

```
node merge.mjs                 # rewrite out/h9_tsrp_hive.map
node spawns.mjs                # rewrite out/tsm_spawns_h9_tsrp_hive.cfg from it
node merge.mjs --compile --compilers "D:/Downloads/TSM/export-map/sdhlt-goldsrc-net/tools" --xash
```

`--compile` is the draft: fast vis, full bounced rad. `--full` adds full vis (hours on this map); `--bsp` is
hlcsg + hlbsp only (geometry and the final leak check). `--xash` gives every tool `-engine xash`: vis and rad
refuse the BSP2 hlbsp wrote without it. The `--compilers` folder is searched for `hlcsg.exe`, `hlbsp.exe`,
`hlvis.exe`, `hlrad.exe` (or the `_x64` / `sdHL*` names SMAK recognises); `HIVE_COMPILERS` or `VHLT_DIR`
does the same without the flag. Use `sdhlt-goldsrc-net\tools`: the hlvis in
`compilers-xash\sdhlt-v1.3.1-xash` dies on this map with a stack buffer overrun.

**Temp space:** the compilers write the 25 MB intermediate BSP and four 30 MB hull files under `%TEMP%`.
With 4.9 MB free on C: hlcsg ended in `Error: File write failure`; point `TEMP`/`TMP` at a drive with room
(D:, for example) before compiling.

## What was repaired in the decompiled sources

- 8 Alexandria brushes with one `!seawater` face among solids → contents settled.
- 24 brush entities carrying both an `origin` key and an ORIGIN brush → redundant key stripped.
- 9 sub-unit sliver brushes, 7 no-volume brushes, 3 open brushes whose polygons ran to ±1048576 → pruned.
- 10 brushes with near-duplicate planes → duplicate face removed.
- 29 empty Alexandria brush entities dropped.
- Alexandria's six func_ladder volumes (clip volumes with no faces in the compiled original, so the decompile left empty entities and no ladder of the city could be climbed, though the
  picture of each stands) put back as func_ladder boxes read from the compiled original's models (bsp_ent.mjs on alexandria_msr_b4v3.bsp: ALEXANDRIA_LADDERS in merge.mjs).
- All face plane points re-pointed within 32 units of their brush (same plane, winding and texture axes),
  so hlcsg's bounds stay sane.
- Per-city name prefixes `pc_` / `al_` / `xe_` on `targetname`, `target`, `master`, `killtarget`,
  `LaserTarget` and `multi_manager` keys, a name a `multi_manager` fires more than once (`oven_hurt#1`)
  keeping its `#1`, on a `path_corner`'s or `path_track`'s `message`, the name it fires as a train passes, and
  on a door's `netname`, the name it fires as it closes.
- Alexandria's lab gate (`midgar.lab.gate.one`) opens from the console panel beside it, `labentbutton`: a
  `func_door` that does not move and fires the gate each time it toggles. The source left it with a name and
  no Use flag, so nothing reached it; it gets the flag (256) beside its toggle (32). So do the two doors of
  the blue car east of the portal to Paradise (`clabshores`, `shoresclab`), which nothing opened either, and
  which slid sideways into its walls (as in the original compile): they sink straight into the floor instead
  (angles 90 0 0, lip -2), as a lift's doors do.
- That blue car is made a lift to the meeting room 456 units over it, which had no way in. A shaft is cut
  through the rock over the car's south part (five box brushes; any other shape stops the build) up into the
  room's south wall. In it, `lift` (a `func_door`, toggled) carries the car's floor up 454 to the room's floor
  and back. Three buttons send it: one in the car, over the strip of its floor that stays put, one at the top
  of the shaft, one in the room beside it. A `func_wall_toggle` gate, `lift_gate`, closes the shaft's top
  whenever the floor is not up there: each button shuts it, then sends the floor half a second later, and the
  floor opens it as it arrives at the top. A light hangs in the shaft.
- Xenon's four underground blast doors (`ug_pub_1`, `ug_pub_2`, `ug_com_1`, `ug_com_2`: 216 x 177 doors that rise 171 into the lintel at speed 50, closing again after a
  4-second wait) were named, took no touch, carried no Use flag and were fired by nothing, so no player could open one. They get the Use flag (256); their travel and their
  wait stay. Each is checked against its box in the city's own coordinates, so a changed source stops the build. The dead-end plug at the east end of the corridor beside them
  (a 572-deep world brush wearing the same `cyberdoor` texture, with solid rock behind it for 960 units) is decoration and stays world geometry.
- Alexandria's clandestine armory is shut by a vent grille in an alley wall, `clandesarmory`: a func_door of 8 x 40 x 48 (texture `{gratestep3`) that carries the Specialists'
  door-breaking keys (maxdamage 50, doormaterial 2) and a master, `allms`, which a puzzle of switches turns on. Apollo RP makes every func_door unbreakable (`arp_goddoors 1` in
  arp.cfg sets takedamage 0 on every func_door and func_door_rotating), so as a door the grille could never be shot; a func_breakable stays breakable (`arp_godwindows 0`). It is made a
  func_breakable of metal with 50 health, so a shot or a blow breaks it as it breaks every other vent of the city; the puzzle's manager (`whenallmm`) still fires it by name, which breaks it too, and the siren it fires as it
  opens sounds as it breaks. Checked against its box in the city's own coordinates. A dumpster (a func_pushable) stands in the alley's corner in front of the hole.
- The worldspawn carries `message`, the map's title (`Hive City -- Roleplay`), as the deployed map has it.
- Alexandria's four jail cages (`cell1` to `cell4`) were cut from 320 to 192 tall by the decompiles, so their
  lip of 192 left them no travel; a lip of 64 gives them their 128 again, up to the ceiling.
- Alexandria's lab dial (the `momentary_rot_button` that slides `lab_radio_bed` into the scanner) is a NULL
  volume the b4v3 decompile left without a brush. Its brush comes from the b5 decompile, with an ORIGIN brush
  at its middle so it turns where it stands.
- One sky (`blue`) and one sun (Alexandria's `light_environment`); the other two suns were dropped.
- Alexandria's own map-authored `ts_groundweapon` pickups (5) dropped entirely: they sit 40-88 units above
  the nearest floor in the raw decompile itself, not something this merge introduces.
- `func_illusionary` fence/grate meshes (24 across Alexandria and Xenon) reclassified to `func_wall`:
  `func_illusionary` is non-solid by engine design regardless of texture, so these rendered correctly but
  had no collision at all in the decompiled source.
- Alexandria's 3 tube "jump assist" `trigger_push` entities, orphaned brushless in the b4v3 decompile,
  regeometered from a newer decompile (`alexandria_msr_b5.bsp`) of the same map: confirmed byte-identical
  coordinate frame between the two (no transform needed) via two independent landmarks, so the real brush
  geometry is grafted in verbatim. A 4th orphan (`spawn.push`) was left alone: its geometry sits entirely
  below the z=-1600 cut, inside the bunker this layout already removes.
- Xenon: a leaning wall the decompiler wrote on off-grid planes, with see-through cracks, is snapped back
  onto the original map's two whole-unit planes (27 faces across 24 brushes), and two tapering sliver brushes
  in front of a `cyberwall1` wall are dropped so the wall itself shows. Each repair first checks the brushes
  it expects and stops the build if they differ.
- Alexandria: the hall's ramp under the Golgotha apartments runs on two slopes the original compile has as
  whole-number planes (12y + 35z = 23488 and 24888, in the city's own coordinates); the decompile wrote them a
  hair off (0.008 and 0.024). That left a hole in the standing player's hull under the apartment floor along
  its south wall, inside the door (x 80..300, y 1008..1036, floor -1992 in the hive): a player fell 160 units
  through drawn floor. The 25 faces on those slopes are put back on them through whole-number points.
- hlrad runs with real bounce lighting (no `-fast`) while hlvis stays fast: large areas were pitch black
  under the original all-fast draft compile. hlvis's `-fast` and hlrad's `-fast` are independent flags on
  the same tools; passing `args.hlvis` only keeps the auto-added `-fast` off hlrad's own argv.
- Texture lights: each city was compiled with a texture-light list (a `lights.rad`) that did not ship with
  it, so the textures it lit (Alexandria's spotlights, grates and signs, Xenon's shop signs) would light
  nothing here. The merged map carries one `info_texlights`: the cities' own keys, plus the emitters
  `texlights.mjs` finds in each city's original compile of the very source merged here (textures whose
  faces are lit at full brightness all over), at the kit's calibrated value where it has one and otherwise
  at a starting value for its kind, scaled by what `calibrate.mjs` measured. 90 in all, 8 of them the starport's; a texture no face
  wears is left out. The originals are `alexandria_msr_b4v3.bsp` (Steam `ts_downloads`),
  `paradisecity_revival_final.bsp` and `xenoncity_true_b3v2.bsp` (the Specialists Archive's
  map-resources); a later release of a city is lit differently and is no measure of this one.
- Texture substitutes: `MARB052` → `CDS_TILEFWHITE`, `PO_HTLCARPET` → `GREENCARPET`.
- Every city is enclosed in an invisible 4-unit `NULL` shell just inside its own bounds. The decompiled
  Alexandria shell leaks to the void on its own; with the shells, every point entity is inside a sealed box.
  The shell stays thin because hlcsg lets the later brush win: a thicker one buries the real faces at a
  city's edge and opens see-through walls. The build stops if any drawn face lies inside a shell.

`checkPlan` still reports 476 brushes with a zero-area face (decompiler leftovers). They are kept on
purpose: those face planes bound their brushes, and hlcsg accepts them.

## Assets

The cities' props, sprites and sounds are their own, not TS 3.0's. The 47 models and 49 sounds H9XASH
lacked were copied into `H9XASH\ts` from the Steam TS install (`ts`, `ts_downloads`) and from
github.com/The-Specialists-Archive/map-resources; `ambience/jd_guitar.wav` is in neither and stays silent.
They are third-party map assets. The 27 Half-Life sounds the cities' doors, buttons, trains and sparks pick
by number (`common/null.wav`, `doors/doormove4.wav` and the rest) are H9's own, made with SMAK, in
`H9XASH\valve` (`valve\REPLACEMENTS.md`); the tree, `models/h9/pi_treeb.mdl`, is H9's own too.

## Deploying

```
copy out\h9_tsrp_hive.bsp            D:\Downloads\TSM\H9XASH\ts\maps\
copy out\h9_tsrp_hive.map            D:\Downloads\TSM\H9XASH\ts\maps\
copy out\tsm_spawns_h9_tsrp_hive.cfg D:\Downloads\TSM\H9XASH\ts\addons\amxmodx\configs\
```

`node portals.mjs` writes the portal sprites into `H9XASH\ts\sprites` itself, and `node waypoints.mjs deploy`
the bots' waypoints into the bot folders.
`H9XASH\ts\mapconfigs\h9_tsrp_hive.cfg` sets `tsm_no_weapons 1`; with `h9_autoconfig 1` the engine runs it
once the map's plugins are up. `D:\Downloads\TSM\export.bat` then copies H9XASH to the git working copy.
The merged map does not replace any existing map file.
