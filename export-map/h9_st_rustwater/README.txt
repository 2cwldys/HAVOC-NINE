H9_ST_RUSTWATER -- Rustwater, the first Strategy battlefield (TERRAIN STAGE), made with SMAK
==========================================================================================

THE NAME (the owner's, 2026-12-17). Rustwater: the river the Havoc Nine foundries canalised to cool their furnaces and then filled with
their rust-red runoff. It runs dry now in its concrete channel across a valley of ash, slag and dead plant between two walls of rock,
with a red trickle and stained puddles in its bed. The Middle Sea Republic holds Firebase Halcyon on its plateau at the south end; the
Insurrection holds Camp Rustgate on the plateau at the north end. The war is for the black seep under the ash (ten wellheads where a
refinery can still draw crude) and for the ruins round Furnace Nine, the old foundry astride the channel's middle ford. No name or
layout is taken from C&C, Empires or PlanetSide. (First proposed as Slag Vale, h9_st_slagvale.)

THE STAGE. This folder holds the plan (every place and height, as data), the ground, its textures and sky, a block-out of the tall
landmarks (their size and place, not their look), the mode's entities, the checks and the pictures. The props, the lights, the spawn
file, the bots' waypoints and the mutants' nets are the production build's (LEFT FOR THE PRODUCTION BUILD, below). docs/STRATEGY.txt
section 20 is the brief it is held to.

  node textures.mjs            the map's own textures (drawn from noise, nothing to license): out/h9rustwater.wad, out/textures.png
  node sky.mjs                 the sky (SMAK's makeSky): out/gfx/env/h9rust*.tga
  node check.mjs               the plan alone, no SMAK: the ways' grades, the river's crossings, spawns, nodes in their zones, the zones'
                               links, the design's counts and distances, and that the map is the same for both sides. Exit 1 on a fault
  node build.mjs [--bare] [--compile [--draft]]
                               out/h9_st_rustwater.map, then the .bsp (BSP2: Xash only) and out/counts.json (the brushes, and every
                               compiler limit used). --bare leaves the block-out out. The compile takes ../heavy.mjs's lock and runs
                               below normal priority; it takes about half a minute
  node shots.mjs [folder] [name ...]   pictures of the compiled map (SMAK's drawMap, the map's own light and sky)
  node layout.mjs && python layout.py [out.png]   the plan from above, labelled (Pillow)

  SMAK: lib.mjs reads <repo>/SMAK; in a worktree without the submodule set H9_SMAK to a SMAK checkout at the same commit.

THE SIZE
  The square is 22,528 across (+-11,264), inside bigworld's +-32,768. The valley floor is about 18,000 across, then the rim's walls rise
  from ~9,000 out (a rounded square made ragged by noise) to a level table at z 2,304 behind the crest. Players are walled in at +-10,240
  (clip). The sky is at z 6,144; nothing built may stand above z 3,200 (AIR_FLOOR), so helicopters have ~3,000 of clear air over the
  highest crest and ~6,000 over the floor. MaxRange 24,576 (the valley's diagonal is ~25,700; the far rim goes into the haze).
  The map is POINT-SYMMETRIC: turned half round about (0, 0) everything lands on its partner, and the ground's own rolls are the mean of
  the two, so neither side has the better ground (check.mjs: the ground and its half-turn differ by 0).

THE LAYOUT (plan.mjs; out/layout.png from above)
  Bases (info_st_base). Firebase Halcyon (MSR, team 1) and Camp Rustgate (Insurrection, team 2): a plateau each, 3,584 x 3,072, 576 over
  the floor, with a cliff all round and three ramps (704-768 wide, 14-21 degrees): one to the middle road and one to each flank road.
  The HQ truck's spot, the free barracks' spot, 64 first spawns on the yard (8 x 8, 128 apart) and the home node are on the plateau.
  The bases are 15,400 apart.
  Zones (info_st_zone): 9. A and I are the bases' (r 2,048, start held by their side). B The Slag Heaps, C Cooling Towers, D Pumpworks,
  E Furnace Nine (the middle, r 1,216, astride the middle ford), F Railhead, G Relay Mast, H The Tailings (r 896 each). Partners A-I,
  B-H, C-G, D-F. Links (a zone is taken only from a linked one): A-D A-G I-F I-C D-B D-E D-H F-H F-E F-B B-C H-G C-D G-F B-E H-E.
  The flanks C and G link to their own base and to the middle field (C to B and D, G to H and F: the owner, 2026-12-17), so both
  sides contest them from the start. Three clear lanes base to base: west A D C I, middle A D E F I, east A G F I, and more across
  (74 routes in all). Each zone's height window is worked out from its ground (192 to 320).
  Nodes (info_st_node): 10, each inside its zone on a level pad (r 352), clear of the ways. 1 Halcyon Wellhead and 10 Rustgate
  Wellhead are the home nodes (on the plateaus); 5 and 6, Furnace Vent South and North, are the richest (x1.5); 2 Slag Seep and 9
  Tailings Seep x1.25; the rest x1. Each half's total is 5.75. Partners n and 11-n.
  The Rustwater: a dry river crossing the valley west to east in a CONCRETE CHANNEL, its bed ~350 deep and 544 wide between the walls,
  with the runoff's rust-red puddles (st_rust) on its cracked mud. The walls (160 thick, set 48 into the bed's edge so they hide the
  ground grid's smear, 96 over the highest bank behind them; plan.mjs CHANNEL, channelWalls) run from x -8,704 to 8,704, where a
  headwall closes the channel at the old culverts. They are open only at the crossings, so nobody, on foot or not, gets in or out
  elsewhere: tanks and soldiers at the three fords (banks under 24 degrees, the bed shallower: Furnace Ford, Cinderford West and
  East), soldiers alone at the four gullies (banks a soldier walks, a tank does not), and over the two rail bridges (decks at bank
  level, rails as high as the parapet, the walls under them stopped at the deck). The bed itself is a sunken way along the map.
  check.mjs proves it: every stretch where the bank could be climbed is either walled or a planned crossing.
  Ways: the Foundry Road (base to base through the middle ford, 704 wide), the West and East Haul Roads round the flanks over the
  bridges (704), and six links (512-576). They are graded: level across, straight in height between their points, so they cut passes
  through the ridges. All are under 24 degrees (check.mjs prints each; docs/STRATEGY.txt asks 30 at most).
  Ground: four ridges (the Halcyon and Rustgate Spines and their partners) that split the lanes, 26 shell craters (six big), six toxic
  pools (basins; their liquid is production), slag and tailings mounds at B and H, scorched ash patches, cracked mud and rust in the bed.
  Landmarks (block-out now): Furnace Nine's two stacks (1,500 high) and blast halls, and a gantry over the ford; two cooling towers at
  C; the relay mast and blockhouse at G; the pump house and tanks at D; the signal tower and ore cars at F; the ore conveyor over the
  Slag Heaps; the settling tank at the Tailings. A part asked for at a place stands at the nearest free one (freeSpot).
  Mutant nests: six places (NESTS), by the pools and the far flanks, none in a base zone.

THE AIR: HAZE AND SANDSTORMS (what H9 has, what the map sets, what is missing)
  WHAT H9 HAS ALREADY (docs/WEATHER.txt; h9_weather.sma and include/h9_weather_calc.inc; reTS/cl_dll/h9_weather*; engine-h9-weather.patch
  and engine-h9-fogplayers.patch for ref_gl):
  - SANDSTORM is one of the weather's eleven kinds, complete: sand streaking with the wind and drifting over the ground, the sky and fog in
    its colour, sand on the lens and on bodies, the wind's hiss, muffled under a roof. A map turns it on with the word "sandstorm" in its
    worldspawn key h9_weather (or a line in configs/h9_weather_maps.ini). Wx_Sand then brings storms by itself: a front may pass in each
    two hours while the wind is strong, lasting 16 to 60 minutes and coming and going within 80 seconds; between storms the sky is clear,
    "hazy with sand" (fog 0.22 at most) while the wind blows. The host can force one: h9_weather_set sandstorm <minutes>; a map entity
    can too: mstrig_weather (weather sandstorm). weatherchange_sandstorm fires when one begins.
  - THE MAP'S OWN FOG is TS's ts_fog entity (keys near, far, color "r g b" 0 to 1), parsed by client.dll from the entity lump and joined
    with the weather's fog (ts_emitter.cpp TS_ApplyFog -> h9_weather.cpp H9Weather_Fog, which adds the two fogs' densities).
  WHAT THIS MAP SETS: worldspawn h9_weather "sandstorm" (sandstorms only, no rain or snow), and a ts_fog from 4,000 to 26,000 in dust
  colour (plan.mjs HAZE), so the far rim always fades before MaxRange (24,576). The renders do not show fog (SMAK draws none).
  WHAT IS MISSING, for an engineer (none of it blocks the map):
  1. The haze is not fair. ts_fog is drawn only while the player's gl_fog is not 0 (client.dll registers gl_fog with default 0; H9's
     config.stock.cfg sets 1). A player who sets gl_fog 0 sees through the haze; in a ranked mode that is an advantage. The weather's own
     fog is the same for everyone. Fix, client.dll only: in TS_ApplyFog (reTS/cl_dll/ts_emitter.cpp) take the map's ts_fog whatever
     gl_fog says when the weather's message carries F_MATCH (or on h9_st_ maps), as the weather's fog already is; or give the weather
     plugin a per-map "haze floor" (a worldspawn key h9_haze "near far r g b", sent in its message) that WeatherFog joins with Both().
  2. Sandstorms in a match are thin by design. In the match modes (every map but roleplay and adv_, so h9_st_ too) WeatherFog's match
     branch (h9_weather_calc.h: MATCH_FOG_START 200, MATCH_FOG_SPAN 6,000) puts a full sandstorm's fog end at ~6,200-7,900 units, and
     only 45 in 100 of the sand flies (h9_weather_sand_calc.h MATCH_SAND, MATCH_THIN). On a 22,000-unit map that cuts the far view but
     not the fight. h9_weather_matchfog does not help much: a sandstorm's fog is already near 1.0 (WX_FOGOF 100, times 0.6 + 0.4 x its
     strength), the message carries it as a byte (255 at most) and WeatherFog clamps the amount to 1, so the cvar only lifts the weak
     edges of a storm to full (end ~6,200 at best). For the storm the owner asks for (view cut to ~1,500-2,500 while it blows): a Strategy exception, e.g. a message flag F_STORMY that the
     plugin sets on h9_st_ maps, under which WeatherFog uses a sandstorm span of ~1,800 instead of 6,000 and Most/Thin give the sand in
     full. client.dll (h9_weather_calc.h, h9_weather_sand_calc.h) and h9_weather.sma; no ref_gl change.
  3. Storms come by the server's season and region (Wx_Sand: warmer, drier months; in winter they are rare). For storms that come and
     go within a match whatever the date: a per-map rhythm (a cvar or worldspawn key, e.g. h9_weather_sand_every 25 and _for 6, minutes)
     in Wx_Sand; or the mode drives it: ts_strategy.sma runs "h9_weather_set sandstorm <m>" on a timer (st_sandstorm_every, st_sandstorm_for)
     and "h9_weather_set auto" after. The second needs no weather change.
  4. Fairness beyond the fog: RCBot sees through fog and sand (it traces, it does not render), so in a storm bots outsee people; the bots'
     view distance should shrink with the fog end the weather sends (rcbot-patch: a cap from a cvar the weather plugin sets).
  5. The commander's top-down view (M2) looks down from thousands of units up: the fog would hide the whole map. TS_ApplyFog should skip
     the haze, or measure it from the ground under the camera, while the commander's camera is on.

COUNTS AND BUDGET (the compile of 2026-12-17 with the channel, out/counts.json)
  Compiled with our sdhlt (-engine xash, BSP2), full light (-bounce 2): hlcsg 4 s, hlbsp 8 s, hlvis 0 s, hlrad 21 s. No leak, no brush
  dropped; smak map-check --engine xash: PASS (fit for xash). hlbsp warns of 3 "ambiguous leafnode" spots in the closed gorge behind the
  west headwall (x ~-8,900), where nobody goes: it may drop a face there. The .bsp is about 5 MB (not committed: out/ is built).

                      used     cap                        headroom
  brushes, all        12,174   26,000 (STRATEGY.txt 20.1)   13,826 for production (32,768 is hlcsg's hard cap: 20,594)
    ground            12,029     (537 level boxes over 1,998 of 7,744 cells, and 11,492 triangles)
    channel               66     (64 wall pieces, 2 headwalls)
    block-out             69     (production replaces it)
    world (sky, clip)     10
  planes              25,186   131,072                    81%
  leaves               6,285    32,760 (vis) / 131,072     81% / 95%
  faces               15,046   262,144                    94%
  nodes               12,390   262,144                    95%
  clipnodes           43,021   524,288                    92%  (over GoldSrc's 32,767: BSP2 only)
  marksurfaces        18,769   524,288                    96%
  vertexes            13,464   524,288                    97%
  edges / surfedges   28,572 / 56,884                     97%
  texinfos             1,110    32,767                    97%
  lightmap pages          39       256                    85%
  brush models             1       400 (STRATEGY.txt)     399
  entities               283       800 at run time        the 256 info_player_* go with the spawn file (leaving 27)

  The ground is the budget's main cost, and its slopes are: a level cell is one brush shared with its level neighbours, a sloped one
  two. The grid is 256 (a triangle's ground at whole steps of 32, so facets share planes). Behind the crest the rim is a level table,
  which saved ~1,300 brushes. A coarser grid (384) would halve the ground but smear the river's banks and the ramps' cuts.
  Lighting is cheap because the ground wears its textures at scale 4 (a luxel is 64 units of ground).

LEFT FOR THE PRODUCTION BUILD
  - Props and ruins: Furnace Nine's halls, stacks and gantry, the cooling towers, the mast, the pump house, the rail yard, the conveyor,
    the bridges' real decks and rails; wrecks along the ways (tanks, a convoy, a fallen aircraft), rubble, barricades of the old war,
    fences, pipe runs; the wellheads' rigs. Keep every zone's 512 x 512 of open ground for a helicopter, and the ways open.
    Studio models where they repeat (wrecks, tanks, rigs): they cost no brushes. Budget: ~13,800 brushes.
  - The channel: its wall tops step from piece to piece and overlap a little on the bends (a block-out's finish); production can slope
    the tops, add the culverts' mouths at the headwalls, and a thin rust-red trickle (func_water) if wanted. No steps or ladders elsewhere.
  - The toxic pools' liquid (func_water wearing !st_toxic, in the wad already, with a hurt trigger) and their glow.
  - Lights: the sun is set (sky.mjs SUN); fires in the wrecks, lamps on the bases, the furnaces' glow; light styles under 64.
  - Spawns: tsm_spawns_h9_st_rustwater.cfg (tier 0: the 64 a side of spawnSpots), and the info_player_* the map has now go.
  - func_st_nobuild over the ways, the ramps, the spawn yards and the cliff edges.
  - info_ms_hold for the nests (msscript's keys), the lurk net and points no more than 4,000 apart.
  - RCBot waypoints: a grid on the plan's ground, as ../adv_space_asteroid/waypoints.mjs does for h9_mw_asteroid (at most 4,096 on
    Xash); then ../darkspots.mjs once the light is in. A batch helper for these runs is a lighter job (sonnet), not this one.
  - The .res list (the sky, the wad is built in), the mapconfig, the overview picture for the M map.
  - Thicker storms in the match mode need the client change in THE AIR, 2 (the mapconfig's h9_weather_matchfog cannot do it).
