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
  node nets.mjs [deploy]       the AI's ways, from the plan: msscript's net (out/h9_st_rustwater_mutants.txt; deploy: H9XASH/ts/addons/
                               msscript/mutants/h9_st_rustwater.txt) and RCBot's waypoints (out/h9_st_rustwater.rcw; deploy: H9XASH/rcbot/
                               waypoints/ts and H9XASH/ts/addons/rcbot/waypoints/ts). BOTS AND NPCS, below
  node drivenet.mjs [deploy]    the vehicles' drive net (docs\STRATEGY.txt 8.10.10), from the plan and the ruins (landmarks.mjs):
                               out/h9_st_rustwater_drive.txt (deploy: H9XASH/ts/maps/h9_st_rustwater_drive.txt, where reTS's pilot
                               reads it) and out/h9_st_rustwater_drive.json (for pictures). Run it again, with deploy, after any change
                               to the ways, set pieces, ruins, pools or crossings; it stops if the two bases are no longer joined
  node shots.mjs [folder] [name ...]   pictures of the compiled map (SMAK's drawMap, the map's own light and sky, the props)
  node layout.mjs && python layout.py [out.png]   the plan from above, labelled (Pillow)

  SMAK: lib.mjs reads <repo>/SMAK; in a worktree without the submodule set H9_SMAK to a SMAK checkout at the same commit.

THE SIZE (the owner, 2026-12-17: bigger twice over; 22,528 across at first, then 40,960)
  The square is 61,440 across (+-30,720), inside bigworld's +-32,768 with 2,048 to spare. The valley floor is about 49,000 across, then
  the rim's walls rise from ~24,600 out (a rounded square made ragged by noise) to a level table at z 3,328 behind the crest. Players are
  walled in at +-27,904 (clip). The sky is at z 10,240; nothing built may stand above z 4,608 (AIR_FLOOR): ~6,000 of clear air over the
  highest crest, ~10,000 over the floor.
  DRAW DISTANCE. MaxRange 65,536. In H9 the worldspawn's MaxRange sets sv_zmax (reTS dlls/world.cpp); the engine takes up to 2^24
  (16,777,216: sv_main.c clamps it, and its delta field is 24 bits, net_encode.c); ref_gl's far clip is zmax x 1.73 (gl_rmain.c
  R_GetFarClip) with the near plane at 4, so 65,536 puts the far clip (~113,000) past the whole map's diagonal (~87,000): nothing is cut
  off, and the depth buffer's precision is set by the near plane, not by this. The haze (ts_fog) runs from 10,000 to 60,000: 20 in 100
  at 20,000, 50 at 35,000, 80 at 50,000. The weather's own sky haze is drawn at 1.7 x zmax, behind everything.
  Every PLACE of the first plan is SCALE (2.73) times as far from the middle; what has a size of its own keeps it (the ways' widths, the
  ramps, the plateaus, the channel, the nodes' pads, the fords' and gullies' banks), and what stands beside a zone keeps its offset from
  the zone's middle. Zones grew to r 1,408 (field) and 1,920 (Furnace Nine).
  Distances: base to base 43,300 in a line; the Foundry Road 44,000, the haul roads 60,400 each. A vehicle at ~700 units a second crosses
  in 60-90 s, a helicopter faster; a soldier on foot (~250) needs about three minutes, so forward spawns carry the infantry war (GETTING
  THERE, below). Each base's nearest zone (D/F) is 10,800 from its truck, the middle 21,700.
  The map is POINT-SYMMETRIC: turned half round about (0, 0) everything lands on its partner, and the ground's own rolls are the mean of
  the two, so neither side has the better ground (check.mjs: the ground and its half-turn differ by 0).

THE LAYOUT (plan.mjs; out/layout.png from above)
  Bases (info_st_base). Firebase Halcyon (MSR, team 1) and Camp Rustgate (Insurrection, team 2): a plateau each, 3,584 x 3,072, 576 over
  the floor, with a cliff all round and three ramps (704-768 wide, 14-21 degrees): one to the middle road and one to each flank road.
  The HQ truck's spot, the free barracks' spot, 64 first spawns on the yard (8 x 8, 128 apart) and the home node are on the plateau.
  The bases are 43,300 apart.
  Zones (info_st_zone): 9. A and I are the bases' (r 2,048, start held by their side). B The Slag Heaps, C Cooling Towers, D Pumpworks,
  E Furnace Nine (the middle, r 1,920, astride the middle ford), F Railhead, G Relay Mast, H The Tailings (r 1,408 each). Partners A-I,
  B-H, C-G, D-F. Links (a zone is taken only from a linked one): A-D A-G I-F I-C D-B D-E D-H F-H F-E F-B B-C H-G C-D G-F B-E H-E.
  The flanks C and G link to their own base and to the middle field (C to B and D, G to H and F: the owner, 2026-12-17), so both
  sides contest them from the start. Three clear lanes base to base: west A D C I, middle A D E F I, east A G F I, and more across
  (74 routes in all). Each zone's height window is worked out from its ground (192 to 320).
  Nodes (info_st_node): 10, each inside its zone on a level pad (r 352), clear of the ways. 1 Halcyon Wellhead and 10 Rustgate
  Wellhead are the home nodes (on the plateaus); 5 and 6, Furnace Vent South and North, are the richest (x1.5); 2 Slag Seep and 9
  Tailings Seep x1.25; the rest x1. Each half's total is 5.75. Partners n and 11-n.
  The Rustwater: a dry river crossing the valley west to east in a CONCRETE CHANNEL, its bed ~350 deep and 544 wide between the walls,
  with the runoff's rust-red puddles (st_rust) on its cracked mud. The walls (160 thick, set 48 into the bed's edge so they hide the
  ground grid's smear, 96 over the highest bank behind them; plan.mjs CHANNEL, channelWalls) run from x -23,808 to 23,808, where a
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
  The ground's grid (plan.mjs GRID, detailAt; kit.mjs adaptive): 2,048 cells on open ground, 512 under the ways and their shoulders, the
  zones, ridges, pads and craters, 256 at the channel's banks and fords, the ramps, the plateaus' edges, the pools and the mounds; a fine
  cell's corner on a coarse cell's edge lies on that edge, so nothing cracks.
  Landmarks (block-out now): Furnace Nine's two stacks (1,500 high) and blast halls, and a gantry over the ford; two cooling towers at
  C; the relay mast and blockhouse at G; the pump house and tanks at D; the signal tower and ore cars at F; the ore conveyor over the
  Slag Heaps; the settling tank at the Tailings. A part asked for at a place stands at the nearest free one (freeSpot).
  Mutant nests (info_ms_hold, r 640): six, one between each pair of linked field zones on a flank (B-C, C-D, D-H and their partners
  H-G, G-F, F-B), as far from the ways as the ground between allows (2,560-3,040 from the nearest), out of every zone and its margin.
  strike.cpp reads an info_ms_hold as a timed defence only when something fires it (nothing here does): the mode gives them their
  nest meaning (docs/STRATEGY.txt 20.2).

THE SET PIECES (plan.mjs SETPIECES; the owner, 2026-12-17: no random debris)
  All the debris on the map is the last battle's, each piece designed with a purpose and turned half round for the other side (a zone's
  own wreckage dressed for it). 26 pieces, 189 items. check.mjs proves that none sits on a node's pad or in the channel's bed, and that
  every way keeps a lane at least 260 wide past them (the narrowest is 277).
    convoy_ford          a supply column caught on the Foundry Road short of Furnace Ford: 2 tank wrecks, an APC and 2 trucks staggered on
                         both shoulders, a lane open
    cinderford_assault   an assault that died at Cinderford West: a tank wreck nosed down the bank, an APC on its side, a burnt truck
    bridge_guard         two tank wrecks dug in by the West Rail Bridge's south end, the road between them open
    checkpoint_pumpworks the MSR's checkpoint on the Foundry Road into Pumpworks: two rows of 4 jersey barriers from alternate shoulders
    traps_coolers        10 tank traps along the West Haul Road's outer shoulder past Cooling Towers
    fallen_stack         Furnace Nine's west stack's shaft fallen north-west, its broken crown at the end, slabs at its foot
    hall_slabs           the south-west blast hall's wall leaning out in three slabs
    tower_shell          the burst cooling tower's shell in four pieces round its foot, one fallen (partner at Relay Mast: fallen_mast,
                         three lattice girders end to end, the blockhouse's wall in slabs)
    pipe_rack            the Pumpworks pipe rack down: three pipe runs in a fan west of the pump house (partner at Railhead:
                         derailed_cars, three strings of tipped ore cars)
    cover_B, C, D, E     fighting positions in every zone: sandbag lines with a scrap-wall end, facing the zone's approaches
  WHAT THEY ARE MADE OF. The props of export-weapons/strategy (plan.mjs PROPS): st_tank_wreck, st_pipe, st_pipe_broken, st_girder,
  st_girder_twisted, st_slab_a, st_slab_b, st_orecar, st_towershell, st_stackcrown: 53 of them, each an env_sprite (a static model:
  not solid, not shot; given a roll of 0.01, since env_sprite copies a yaw with no roll into its roll) with a clip box of its size over
  it (world clip brushes: they cut no visible leaves). The barricades (plan.mjs BARRICADES: st_barrier, st_hedgehog, st_sandbags,
  st_scrapwall): 124 st_barricade entities (kind, team 0), which st_build.sma stands again each match as destructible barricades of
  nobody's; st_build holds 128 of a map's (SB_MAPBAR), so this map nearly fills it (raise it for bigger maps). Every node pad has
  st_node.mdl (env_sprite). Still brushes: the APC and the truck (no model yet, 18 brushes) and the stack's fallen shaft.
  A dedicated static-prop entity from the mode (not solid, its own clip, no sprite habits) would be cleaner than env_sprite.

ART FOR THE SET PIECES (what is still a brush block-out)
  - wrecked APC (one upright, one on its side: the same model rolled), ~300 x 150 x 100
  - burnt supply truck (cab and flatbed, a few crates fallen), ~360 x 120 x 120
  - a fallen stack shaft section (a ring-reinforced chimney, ~1,000 x 240), to go with st_stackcrown

GETTING THERE (plan.mjs FORWARD, landings(), BASES helipad)
  - Forward spawn spots (the mode's respawn radios and APCs): four a side, off the way at a junction where a vehicle drives up: the West
    Haul Road's meeting with the south link (Cooling Towers and Cinderford West within 9,000 of it), behind Pumpworks on the Foundry Road
    (the first stop out of the base), the Foundry Road's meeting with the middle link (Furnace Nine 6,800 away), and the East Haul Road's
    bend (Relay Mast and The Tailings within 9,000). Each is the other side's turned half round.
  - Landing places: in every field zone the flattest open 512 square clear of the ways, pads, channel and set pieces (two at Furnace
    Nine, one on each bank); rises of 11 to 55 over the square.
  - A helipad on each plateau: a 512 square at the east back corner, clear of the yard, the truck, the barracks and the home node.
  None of these is an entity yet: the mode decides how a radio, an APC or a helicopter uses them (docs/STRATEGY.txt 11, M3, M4).

BOTS AND NPCS ON A MAP THIS SIZE (nets.mjs writes both from the plan: the map is too big for ../darkspots.mjs's walk at 16 units)
  - msscript (lurkers.cpp: a Strategy map's net holds 16,384 points, found through a 384 grid, no length limit on a link; commit
    2dd5a21d): a lattice of 512 over all the ground a body stands on (the farthest place from a point is 362), each point joined to its
    eight neighbours where the walk is good (no wall of the channel crossed but at the fords and gullies; the bridges' decks have points
    of their own), places a wreck or a wall took filled in: 9,990 points, 37,261 links. Every place on the ways, in the zones and by the
    nodes is within 369 of a point; along the ways a point every 512. 266 of the points are the mutants' spots ("spot"): on a Strategy
    map the roaming mutants spawn only there (the mode engineer, fb4742c4), so they are only on hidden ground (the channel's bed, the
    craters, round the nests and the pools), none in a zone or within its margin (1,500 a field zone, 3,000 a base zone: plan.mjs
    ZONE_MARGIN), none within 500 of a way. Deployed to H9XASH/ts/addons/msscript/mutants/h9_st_rustwater.txt.
    ../darkspots.mjs now allows 16,384 points on an h9_st_ map (4,096 elsewhere), should anyone walk one.
  - RCBot holds 4,096 waypoints (the patched bot; SMAK's writer stops at the stock 1,024, so nets.mjs writes the file itself, as
    ../h9_tsrp_hive does). They follow the ways (every 384 along each middle), the channel's bed, a lattice of 448 in every zone and 512
    on the plateaus, the nodes, the forward spots, the landing places, beside every set piece, and the bridges' decks; joined where a
    player walks and the bot sees, and what both sides' spawns reach kept: 1,257 waypoints, 2,343 paths. Deployed to
    H9XASH/rcbot/waypoints/ts and H9XASH/ts/addons/rcbot/waypoints/ts.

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
  WHAT THIS MAP SETS: worldspawn h9_weather "sandstorm" (sandstorms only, no rain or snow), and a ts_fog from 10,000 to 60,000 in dust
  colour (plan.mjs HAZE: 20 in 100 at 20,000, 50 at 35,000, 80 at 50,000), so the far rim always fades. The renders do not show fog (SMAK draws none).
  WHAT IS MISSING, for an engineer (none of it blocks the map):
  1. The haze is not fair. ts_fog is drawn only while the player's gl_fog is not 0 (client.dll registers gl_fog with default 0; H9's
     config.stock.cfg sets 1). A player who sets gl_fog 0 sees through the haze; in a ranked mode that is an advantage. The weather's own
     fog is the same for everyone. Fix, client.dll only: in TS_ApplyFog (reTS/cl_dll/ts_emitter.cpp) take the map's ts_fog whatever
     gl_fog says when the weather's message carries F_MATCH (or on h9_st_ maps), as the weather's fog already is; or give the weather
     plugin a per-map "haze floor" (a worldspawn key h9_haze "near far r g b", sent in its message) that WeatherFog joins with Both().
  2. Sandstorms in a match are thin by design. In the match modes (every map but roleplay and adv_, so h9_st_ too) WeatherFog's match
     branch (h9_weather_calc.h: MATCH_FOG_START 200, MATCH_FOG_SPAN 6,000) puts a full sandstorm's fog end at ~6,200-7,900 units, and
     only 45 in 100 of the sand flies (h9_weather_sand_calc.h MATCH_SAND, MATCH_THIN). On a 61,000-unit map that cuts the far view but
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

COUNTS AND BUDGET (the compile of 2026-12-17 at 61,440 across, out/counts.json)
  Compiled with our sdhlt (-engine xash, BSP2), full light (-bounce 2): hlcsg 9 s, hlbsp 25 s, hlvis 0 s, hlrad ~2 min. No leak, no brush
  dropped; smak map-check --engine xash with the strategy props' folder: PASS (without it, it says the st_*.mdl are not installed in
  H9XASH yet). hlbsp warns of 3 "ambiguous leafnode" spots in the closed gorge behind the west headwall, where nobody goes.

                      used     cap                        headroom
  brushes, all        16,205   26,000 (STRATEGY.txt 20.1)   9,795 for production (32,768 is hlcsg's hard cap: 16,563)
    ground            15,876     (9,036 cells: 530 of 2,048, 328 of 1,024, 3,418 of 512, 4,760 of 256; 2,196 level, 13,680 triangles)
    channel              202     (200 wall pieces, 2 headwalls)
    set pieces            18     (the APCs and trucks, the stack's shaft: art to replace)
    clip boxes            53     (over the props, in world)
    block-out             46     (the landmarks: production replaces them)
    world (sky, clip)     10
  planes              32,059   131,072                    76%
  leaves               7,795    32,760 (vis) / 131,072     76% / 94%
  faces               28,023   262,144                    89%
  nodes               15,424   262,144                    94%
  clipnodes           58,207   524,288                    89%  (over GoldSrc's 32,767: BSP2 only)
  marksurfaces        34,407   524,288                    93%
  vertexes            30,966   524,288                    94%
  edges / surfedges   59,035 / 117,658                    94%
  texinfos               955    32,767                    97%
  lightmap pages         159       256                    38%  (the next to watch: the ground at scale 4 is 64 units a luxel)
  brush models             1       400 (STRATEGY.txt)     399
  entities               477       800 at run time        the 256 info_player_* go with the spawn file; 53 props, 124 barricades,
                                                          10 node props, 6 nests, 21 of the mode's

  Nine times the first plan's ground for 30 percent more brushes: the adaptive grid puts 256 cells only where the shape needs them.

LEFT FOR THE PRODUCTION BUILD
  - Props and ruins: Furnace Nine's halls, stacks and gantry, the cooling towers, the mast, the pump house, the rail yard, the conveyor,
    the bridges' real decks and rails; the set pieces' last models (ART FOR THE SET PIECES). Keep the landing places and the ways open.
    Studio models where they repeat: they cost no brushes. Budget: ~9,800 brushes. Any more debris is a
    designed set piece (a SETPIECES entry with its `why`), never a scatter.
  - The channel: its wall tops step from piece to piece and overlap a little on the bends (a block-out's finish); production can slope
    the tops, add the culverts' mouths at the headwalls, and a thin rust-red trickle (func_water) if wanted. No steps or ladders elsewhere.
  - The toxic pools' liquid (func_water wearing !st_toxic, in the wad already, with a hurt trigger) and their glow.
  - Lights: the sun is set (sky.mjs SUN); fires in the wrecks, lamps on the bases, the furnaces' glow; light styles under 64.
  - Spawns: tsm_spawns_h9_st_rustwater.cfg (tier 0: the 64 a side of spawnSpots), and the info_player_* the map has now go.
  - func_st_nobuild over the ways, the ramps, the spawn yards and the cliff edges.
  - The nests' meaning for the mode (info_ms_hold stands now); the net and the waypoints are made (nets.mjs): run it again after any
    change to the plan, and check the bots in a game (RCBot's visibility table is worked out on the map's first load).
  - Entities for the forward spots, landing places and helipads, once the mode says what it wants (GETTING THERE).
  - Precache: the mod must precache every st_*.mdl the map stands (export-weapons/strategy/README.txt, Notes for the game).
  - The .res list (the sky, the wad is built in), the mapconfig, the overview picture for the M map.
  - Thicker storms in the match mode need the client change in THE AIR, 2 (the mapconfig's h9_weather_matchfog cannot do it).
