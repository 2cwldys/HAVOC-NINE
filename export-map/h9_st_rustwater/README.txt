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

THE SIZE (the owner, 2026-12-17: "too small"; the first plan was 22,528 across)
  The square is 40,960 across (+-20,480), well inside bigworld's +-32,768. The valley floor is about 33,000 across, then the rim's walls
  rise from ~16,400 out (a rounded square made ragged by noise) to a level table at z 2,816 behind the crest. Players are walled in at
  +-18,560 (clip). The sky is at z 8,192; nothing built may stand above z 4,096 (AIR_FLOOR), so helicopters have ~4,800 of clear air over
  the highest crest and ~8,000 over the floor. MaxRange 32,768 (the valley's diagonal is ~46,000; the haze takes the far rim).
  Every PLACE of the first plan is SCALE (1.82) times as far from the middle; what has a size of its own keeps it (the ways' widths, the
  ramps, the plateaus, the channel, the nodes' pads, the fords' and gullies' banks), and what stands beside a zone keeps its offset from
  the zone's middle, so it keeps its room from the ways that meet there. Zones grew to r 1,152 (field) and 1,536 (Furnace Nine).
  Distances: base to base 28,600 in a line; the Foundry Road 27,300 base to base, the haul roads 37,900 each. A vehicle at ~700 units a
  second crosses in 40-55 s, a helicopter faster; a soldier on foot (~250) needs about two minutes base to base, so forward spawns
  (barracks, radios, APCs) carry the infantry war. Each base's nearest zone (D/F) is 7,060 from its truck, the middle 14,300.
  The map is POINT-SYMMETRIC: turned half round about (0, 0) everything lands on its partner, and the ground's own rolls are the mean of
  the two, so neither side has the better ground (check.mjs: the ground and its half-turn differ by 0).

THE LAYOUT (plan.mjs; out/layout.png from above)
  Bases (info_st_base). Firebase Halcyon (MSR, team 1) and Camp Rustgate (Insurrection, team 2): a plateau each, 3,584 x 3,072, 576 over
  the floor, with a cliff all round and three ramps (704-768 wide, 14-21 degrees): one to the middle road and one to each flank road.
  The HQ truck's spot, the free barracks' spot, 64 first spawns on the yard (8 x 8, 128 apart) and the home node are on the plateau.
  The bases are 28,600 apart.
  Zones (info_st_zone): 9. A and I are the bases' (r 2,048, start held by their side). B The Slag Heaps, C Cooling Towers, D Pumpworks,
  E Furnace Nine (the middle, r 1,536, astride the middle ford), F Railhead, G Relay Mast, H The Tailings (r 1,152 each). Partners A-I,
  B-H, C-G, D-F. Links (a zone is taken only from a linked one): A-D A-G I-F I-C D-B D-E D-H F-H F-E F-B B-C H-G C-D G-F B-E H-E.
  The flanks C and G link to their own base and to the middle field (C to B and D, G to H and F: the owner, 2026-12-17), so both
  sides contest them from the start. Three clear lanes base to base: west A D C I, middle A D E F I, east A G F I, and more across
  (74 routes in all). Each zone's height window is worked out from its ground (192 to 320).
  Nodes (info_st_node): 10, each inside its zone on a level pad (r 352), clear of the ways. 1 Halcyon Wellhead and 10 Rustgate
  Wellhead are the home nodes (on the plateaus); 5 and 6, Furnace Vent South and North, are the richest (x1.5); 2 Slag Seep and 9
  Tailings Seep x1.25; the rest x1. Each half's total is 5.75. Partners n and 11-n.
  The Rustwater: a dry river crossing the valley west to east in a CONCRETE CHANNEL, its bed ~350 deep and 544 wide between the walls,
  with the runoff's rust-red puddles (st_rust) on its cracked mud. The walls (160 thick, set 48 into the bed's edge so they hide the
  ground grid's smear, 96 over the highest bank behind them; plan.mjs CHANNEL, channelWalls) run from x -15,744 to 15,744, where a
  headwall closes the channel at the old culverts. They are open only at the crossings, so nobody, on foot or not, gets in or out
  elsewhere: tanks and soldiers at the three fords (banks under 24 degrees, the bed shallower: Furnace Ford, Cinderford West and
  East), soldiers alone at the four gullies (banks a soldier walks, a tank does not), and over the two rail bridges (decks at bank
  level, rails as high as the parapet, the walls under them stopped at the deck). The bed itself is a sunken way along the map.
  check.mjs proves it: every stretch where the bank could be climbed is either walled or a planned crossing.
  Ways: the Foundry Road (base to base through the middle ford, 704 wide), the West and East Haul Roads round the flanks over the
  bridges (704), and six links (512-576). They are graded: level across, straight in height between their points, so they cut passes
  through the ridges. All are under 24 degrees (check.mjs prints each; docs/STRATEGY.txt asks 30 at most).
  Ground: four ridges (the Halcyon and Rustgate Spines and their partners) that split the lanes, six toxic pools (basins; their liquid is
  production), slag and tailings mounds at B and H, cracked mud and rust in the bed, and the craters of the last battle in eight
  CRATER FIELDS, each with its reason (the barrage short of Furnace Ford, the counter-battery fire on Pumpworks, the strikes that missed
  the rail bridges, the old front along the banks): 26 craters, ash in them. No ash or rubble is scattered anywhere else.
  The ground's grid (plan.mjs GRID, detailAt; kit.mjs adaptive): 1,024 cells on open ground, 512 under the ways, zones, ridges and pads,
  256 at the channel's banks and fords, the ramps, the plateaus' edges, the pools, the craters and the mounds; a fine cell's corner on a
  coarse cell's edge lies on that edge, so nothing cracks.
  Landmarks (block-out now): Furnace Nine's two stacks (1,500 high) and blast halls, and a gantry over the ford; two cooling towers at
  C; the relay mast and blockhouse at G; the pump house and tanks at D; the signal tower and ore cars at F; the ore conveyor over the
  Slag Heaps; the settling tank at the Tailings. A part asked for at a place stands at the nearest free one (freeSpot).
  Mutant nests: six places (NESTS), by the pools and the far flanks, none in a base zone.

THE SET PIECES (plan.mjs SETPIECES; the owner, 2026-12-17: no random debris)
  All the debris on the map is the last battle's, each piece designed with a purpose and turned half round for the other side (a zone's
  own wreckage dressed for it). 26 pieces, 190 items. check.mjs proves that none sits on a node's pad or in the channel's bed, and that
  every way keeps a lane at least 260 wide past them (the narrowest is 302).
    convoy_ford          a supply column caught on the Foundry Road short of Furnace Ford: 5 hulks staggered on both shoulders, a lane open
    cinderford_assault   an assault that died at Cinderford West: a tank nosed down the bank, an APC on its side, a burnt truck
    bridge_guard         two tanks dug in by the West Rail Bridge's south end, the road between them open
    checkpoint_pumpworks the MSR's checkpoint on the Foundry Road into Pumpworks: two rows of 4 jersey barriers from alternate shoulders
    traps_coolers        12 tank traps along the West Haul Road's outer shoulder past Cooling Towers
    fallen_stack         Furnace Nine's west stack's crown, fallen north-west: a 1,100-long cover line
    hall_slabs           the south-west blast hall's wall leaning out in three slabs
    tower_shell          the burst cooling tower's shell in three pieces round its foot (partner at Relay Mast: fallen_mast, the mast's
                         top section and the blockhouse's wall)
    pipe_rack            the Pumpworks pipe rack down in a fan west of the pump house (partner at Railhead: derailed_cars, three ore cars)
    cover_B, C, D, E     fighting positions in every zone: sandbag lines with a scrap-wall end, facing the zone's approaches
  Each is on the layout (out/layout.png) with its name; its purpose is its plan entry's `why`.
  How they are made now: the barriers, tank traps, sandbags and scrap walls are the strategy props (export-weapons/strategy:
  st_barrier, st_hedgehog, st_sandbags, st_scrapwall) placed as static models (cycler_sprite; production should use a static-prop entity
  of the mode's, or the mode's own barricade entity, so they are not shootable cyclers), and every node has st_node.mdl. The vehicle hulks,
  ore cars, pipes, the fallen stack and the slabs are brush blockouts for now (66 brushes).

ART FOR THE SET PIECES (for the art agents; models replace the brush blockouts, so they cost no brushes)
  - wrecked main battle tank (hull, turret turned, barrel down; burnt and rusted), ~320 x 176 x 128, 2-3 skins
  - wrecked APC (one upright, one on its side: the same model rolled), ~300 x 150 x 100
  - burnt supply truck (cab and flatbed, a few crates fallen), ~360 x 120 x 120
  - tipped ore car (rail hopper, H9 rust and hazard stripes), ~300 x 132 x 120
  - pipe sections (straight, 64-104 across, flanged ends; one bent), lengths 400-900
  - girder / lattice section (the relay mast's fallen top), ~900 x 130 x 130
  - concrete slab pieces (the hall's wall, rebar showing), ~200-420 long, and curved cooling-tower shell pieces
  - fallen stack crown (a ring-reinforced chimney section), ~1,100 x 240
  - the props already made serve as they are: st_barrier, st_hedgehog, st_sandbags, st_scrapwall, st_node (and st_beacon for the zones)

BOTS AND NPCS ON A MAP THIS SIZE
  - RCBot: a waypoint file holds 4,096 at most on Xash. A grid over the valley (~1.1 billion square units) at the 4,096 cap would be one
    waypoint in ~530 units: too coarse to walk ruins by, and the visibility table grows with the square of the count. The waypoints must
    follow the ways, the channel and the zones instead (a line every ~300 along ~150,000 units of ways is ~500; each zone's ground ~150;
    the plateaus ~150 each): ~2,500 in all, inside the cap. RCBot finds goals across the whole span on Xash (rcbot-patch CHANGE 26).
  - msscript AI: routes longer than 4,500 units fail. Here the nearest zone is 7,060 from a base and zones are 6,000-9,000 apart, so no
    order from one zone to the next works as things are. The lurk net's points no more than 4,000 apart (docs/STRATEGY.txt 20.3) along
    every way give soldiers and mutants hops they can take; raising the route limit (M5 in the plan) moves from "later" to needed for
    squads to fight here. Mutant nests are by the pools, each within 4,000 of a way.
  - Helicopters (M4) and vehicles (M3) are what the size is for; the AIR_FLOOR and the sky leave the room.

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
  WHAT THIS MAP SETS: worldspawn h9_weather "sandstorm" (sandstorms only, no rain or snow), and a ts_fog from 7,000 to 36,000 in dust
  colour (plan.mjs HAZE: 31 in 100 at 16,000, 59 at 24,000, 88 at MaxRange 32,768), so the far rim always fades. The renders do not show fog (SMAK draws none).
  WHAT IS MISSING, for an engineer (none of it blocks the map):
  1. The haze is not fair. ts_fog is drawn only while the player's gl_fog is not 0 (client.dll registers gl_fog with default 0; H9's
     config.stock.cfg sets 1). A player who sets gl_fog 0 sees through the haze; in a ranked mode that is an advantage. The weather's own
     fog is the same for everyone. Fix, client.dll only: in TS_ApplyFog (reTS/cl_dll/ts_emitter.cpp) take the map's ts_fog whatever
     gl_fog says when the weather's message carries F_MATCH (or on h9_st_ maps), as the weather's fog already is; or give the weather
     plugin a per-map "haze floor" (a worldspawn key h9_haze "near far r g b", sent in its message) that WeatherFog joins with Both().
  2. Sandstorms in a match are thin by design. In the match modes (every map but roleplay and adv_, so h9_st_ too) WeatherFog's match
     branch (h9_weather_calc.h: MATCH_FOG_START 200, MATCH_FOG_SPAN 6,000) puts a full sandstorm's fog end at ~6,200-7,900 units, and
     only 45 in 100 of the sand flies (h9_weather_sand_calc.h MATCH_SAND, MATCH_THIN). On a 41,000-unit map that cuts the far view but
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

COUNTS AND BUDGET (the compile of 2026-12-17 at 40,960 across, out/counts.json)
  Compiled with our sdhlt (-engine xash, BSP2), full light (-bounce 2): hlcsg 5 s, hlbsp 15 s, hlvis 0 s, hlrad 50 s. No leak, no brush
  dropped; smak map-check --engine xash with the strategy props' folder: PASS (without it, it says the five st_*.mdl are not installed in
  H9XASH yet). hlbsp warns of 6 "ambiguous leafnode" spots in the closed gorge behind the west headwall (x ~-16,000), where nobody goes.

                      used     cap                        headroom
  brushes, all        12,971   26,000 (STRATEGY.txt 20.1)   13,029 for production (32,768 is hlcsg's hard cap: 19,797)
    ground            12,732     (7,234 cells: 842 of 1,024, 1,912 of 512, 4,480 of 256; 1,736 level boxes, 10,996 triangles)
    channel              114     (112 wall pieces, 2 headwalls)
    set pieces            66     (hulks, pipes, slabs, the fallen stack: art to replace)
    block-out             49     (the landmarks: production replaces them)
    world (sky, clip)     10
  planes              24,838   131,072                    81%
  leaves               6,467    32,760 (vis) / 131,072     80% / 95%
  faces               19,896   262,144                    92%
  nodes               12,556   262,144                    95%
  clipnodes           44,964   524,288                    91%  (over GoldSrc's 32,767: BSP2 only)
  marksurfaces        24,532   524,288                    95%
  vertexes            21,221   524,288                    96%
  edges / surfedges   41,169 / 82,005                     96%
  texinfos               982    32,767                    97%
  lightmap pages          89       256                    65%
  brush models             1       400 (STRATEGY.txt)     399
  entities               444       800 at run time        the 256 info_player_* go with the spawn file; 138 are the set pieces' and
                                                          nodes' props, which a static-prop entity could fold into fewer

  Four times the ground for the same brushes as the first plan: the adaptive grid puts 256 cells only where the shape needs them.
  Lighting is cheap because the ground wears its textures at scale 4 (a luxel is 64 units of ground).

LEFT FOR THE PRODUCTION BUILD
  - Props and ruins: Furnace Nine's halls, stacks and gantry, the cooling towers, the mast, the pump house, the rail yard, the conveyor,
    the bridges' real decks and rails; the set pieces' models (ART FOR THE SET PIECES). Keep every zone's 512 x 512 of open ground for a helicopter, and the ways open.
    Studio models where they repeat (wrecks, tanks, rigs): they cost no brushes. Budget: ~13,000 brushes. Any more debris is a
    designed set piece (a SETPIECES entry with its `why`), never a scatter.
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
