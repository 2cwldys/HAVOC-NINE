H9_ST_RUSTWATER -- Rustwater, the first Strategy battlefield (TERRAIN STAGE), made with SMAK
==========================================================================================

THE NAME (the owner's, 2026-12-17). Rustwater: the river the Havoc Nine foundries canalised to cool their furnaces and then filled with
their rust-red runoff. It runs dry now in its concrete channel across a valley of ash, slag and dead plant between two walls of rock,
with a red trickle and stained puddles in its bed. The Middle Sea Republic holds Firebase Halcyon on its plateau at the south end; the
Insurrection holds Camp Rustgate on the plateau at the north end. The war is for the black seep under the ash (twelve wellheads where a
refinery can still draw crude) and for the ruins round Furnace Nine, the old foundry astride the channel's middle ford. No name or
layout is taken from C&C, Empires or PlanetSide. (First proposed as Slag Vale, h9_st_slagvale.)

THE STAGE. This folder holds the plan (every place and height, as data), the ground and what it wears, its textures and sky, the ruins
(landmarks.mjs), the wrecks and the set pieces, the lights, the mode's entities, the checks, the AI's nets and the pictures. The spawn file
and the mode's entities for the forward spots are still the production build's (LEFT FOR THE PRODUCTION BUILD, below). docs/STRATEGY.txt
section 20 is the brief it is held to; THE ART PASS (below) is what the map looks like.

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
                               to the ways, set pieces, ruins, pools or crossings; it stops if the four bases are no longer joined
  node shots.mjs [folder] [name ...]   pictures of the compiled map (SMAK's drawMap, the map's own light and sky, the props), the haze or a
                               sandstorm's dust laid over each by distance as the game's fog is
  node zones.mjs [letters] [--px 6]    each zone from above before any compile: the ground as worn, the ways, pads, landing squares,
                               forward spots, nests, set pieces and the ruins' parts (on the ground red, over it orange): out/zones
  node layout.mjs && python layout.py [out.png]   the plan from above, labelled (Pillow)
  node ../st_overview.mjs h9_st_rustwater 2048 && python ../../tools/strategy/overview_sprite.py .   the M map's and radar's overview

  SMAK: lib.mjs reads <repo>/SMAK; in a worktree without the submodule set H9_SMAK to a SMAK checkout at the same commit.

THE SIZE (the owner, 2026-12-17: bigger twice over; 22,528 across at first, then 40,960)
  The square is 61,440 across (+-30,720), inside bigworld's +-32,768 with 2,048 to spare. The valley floor is about 49,000 across, then
  the rim's walls rise from ~24,600 out (a rounded square made ragged by noise) to a level table at z 3,328 behind the crest. Players are
  walled in at +-27,904 (clip). The sky is at z 10,240; nothing built may stand above z 4,608 (AIR_FLOOR): ~6,000 of clear air over the
  highest crest, ~10,000 over the floor.
  DRAW DISTANCE. MaxRange 65,536. In H9 the worldspawn's MaxRange sets sv_zmax (reTS dlls/world.cpp); the engine takes up to 2^24
  (16,777,216: sv_main.c clamps it, and its delta field is 24 bits, net_encode.c); ref_gl's far clip is zmax x 1.73 (gl_rmain.c
  R_GetFarClip) with the near plane at 4, so 65,536 puts the far clip (~113,000) past the whole map's diagonal (~87,000): nothing is cut
  off, and the depth buffer's precision is set by the near plane, not by this. The haze (ts_fog) runs from 10,000 to 45,000: 20 in 100
  at 17,000, 50 at 27,500, 80 at 38,000, all of it from 45,000 (the far base's yard, 43,300 off, just reads; 60,000 before the
  performance pass of 2026-12-19, whose engine change stops drawing past the fog's opaque end). The weather's own sky haze is drawn at 1.7 x zmax, behind everything.
  Every PLACE of the first plan is SCALE (2.73) times as far from the middle; what has a size of its own keeps it (the ways' widths, the
  ramps, the plateaus, the channel, the nodes' pads, the fords' and gullies' banks), and what stands beside a zone keeps its offset from
  the zone's middle. Zones grew to r 1,408 (field) and 1,920 (Furnace Nine).
  Distances: base to base 43,300 in a line; the Foundry Road 44,000, the haul roads 60,400 each. A vehicle at ~700 units a second crosses
  in 60-90 s, a helicopter faster; a soldier on foot (~250) needs about three minutes, so forward spawns carry the infantry war (GETTING
  THERE, below). The first two bases' nearest zone (D/F) is 10,800 from the truck, the middle 21,700. The third and fourth: below.
  The map is POINT-SYMMETRIC: turned half round about (0, 0) everything lands on its partner, and the ground's own rolls are the mean of
  the two, so neither side has the better ground (check.mjs: the ground and its half-turn differ by 0).

THE LAYOUT (plan.mjs; out/layout.png from above)
  Bases (info_st_base). Firebase Halcyon (MSR, team 1) and Camp Rustgate (Insurrection, team 2): a plateau each, 3,584 x 3,072, 576 over
  the floor, with a cliff all round and three ramps (704-768 wide, 14-21 degrees): one to the middle road and one to each flank road.
  The HQ truck's spot, the free barracks' spot, 64 first spawns on the yard (8 x 8, 128 apart) and the home node are on the plateau.
  The bases are 43,300 apart.
  THE THIRD AND THE FOURTH BASE (the owner, 2026-12-22: "add the 3rd and 4th base", "make sure the 4 bases are spaced out enough").
  Ashgate Post (team 3) west of the West Haul Road, north of Cooling Towers, facing east, and Emberline Post (team 4), its partner: the
  same plateau with the same places on it (truck, barracks, helipad, yard, home node, wall, masts) turned a quarter, three ramps, and a
  way from each ramp's foot to the haul road (plan.mjs WEST_AT, westRamps, westGates; a way's `join` ends it on the haul road at that
  road's own height). The names are the places'; who plays the sides is the server's, and no faction is named on the map.
    base to base, straight / along the drive net:  1-4 and 2-3 28,321 / 30,200-30,600; 1-3 and 2-4 37,317 / 40,000-40,300;
    3-4 49,459 / 53,100; 1-2 44,081 / 45,800. check.mjs holds every pair to 28,000 or more, and the truck's build reach at home (4,000)
    out of every field zone. The longest gun (artillery, 10,000) reaches none of the others.
    The first field zone (C, G) is 5,900 away and the first field node 5,300: half as far as the first two bases' (11,200 and 10,900).
    The nearest neighbours (1-4 and 2-3) do not see one another: a hill each stands between them, the Rustgate Spur and the Halcyon Spur
    (plan.mjs RIDGES spur_n, spur_s; 950 high, half 1,300, the owner's yes of 2026-12-22), off the north end of the Rustgate Spine and its
    partner. Each keeps 1,116 or more from every way's edge (the haul road; the next is 6,300 off) and 2,700 from every pool, 5,500 from
    every forward spot and 9,400 from every zone, so a vehicle goes round both ends. The other pairs see one another over the ground, as
    the first two always did, from 37,000 and more; the haze hides most of that.
  With two sides playing, ts_strategy leaves zones J and K, nodes 11 and 12 and their links out of the match, and the match is the one it
  was: every zone, node, way, ruin and set piece stands as before, and the ground under them (the haul roads' surface moves by 27 at most
  where the new ways join). The plateaus are then ground like any other.
  Zones (info_st_zone): 11. J Ashgate Post and K Emberline Post are the third and the fourth side's (r 2,304). A and I are the bases' (r 2,048, start held by their side). B The Slag Heaps, C Cooling Towers, D Pumpworks,
  E Furnace Nine (the middle, r 1,920, astride the middle ford), F Railhead, G Relay Mast, H The Tailings (r 1,408 each). Partners A-I,
  B-H, C-G, D-F, J-K. Links (a zone is taken only from a linked one): A-D A-G I-F I-C D-B D-E D-H F-H F-E F-B B-C H-G C-D G-F B-E H-E; J-C J-B K-G K-H.
  The flanks C and G link to their own base and to the middle field (C to B and D, G to H and F: the owner, 2026-12-17), so both
  sides contest them from the start. Three clear lanes base to base: west A D C I, middle A D E F I, east A G F I, and more across
  (74 routes in all, none of them over J or K). Each zone's height window is worked out from its ground (192 to 320).
  Nodes (info_st_node): 12, each inside its zone on a level pad (r 352), clear of the ways. 1 Halcyon Wellhead and 10 Rustgate
  Wellhead are the home nodes (on the plateaus); 5 and 6, Furnace Vent South and North, are the richest (x1.5); 2 Slag Seep and 9
  Tailings Seep x1.25; the rest x1. Each half's total is 5.75. Partners n and 11-n.
  11 Ashgate Wellhead and 12 Emberline Wellhead (x1) are the third and the fourth side's home nodes.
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
  Ground: four ridges (the Halcyon and Rustgate Spines and their partners) that split the lanes, the two spurs beside them, six toxic pools (basins; their liquid is
  production), slag and tailings mounds at B and H, cracked mud and rust in the bed, and the craters of the last battle in eight
  CRATER FIELDS, each with its reason (the barrage short of Furnace Ford, the counter-battery fire on Pumpworks, the strikes that missed
  the rail bridges, the old front along the banks): 26 craters, ash in them. No ash or rubble is scattered anywhere else.
  The ground's grid (plan.mjs GRID, detailAt; kit.mjs adaptive): 2,048 cells on open ground, 512 under the ways and their shoulders, the
  zones, ridges, pads and craters, 256 at the channel's banks and fords, the ramps, the plateaus' edges, the pools and the mounds; a fine
  cell's corner on a coarse cell's edge lies on that edge, so nothing cracks.
  Landmarks (plan.mjs LANDMARKS says where and how big; landmarks.mjs builds them: THE ART PASS): Furnace Nine's stacks, blast halls
  and ladle gantries; the Cooling Towers; the Relay Mast and its blockhouse; the Pumpworks pump house, tanks and pipe bridges; the
  Railhead's yard, tipple, signal tower and locomotive; the Slag Heaps' crusher house, conveyor and ladle car; the Tailings' thickener.
  A part asked for at a place stands at the nearest free one (freeSpot); the landing places keep clear of every ruin's part, theirs
  and their partner's (landings()).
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
    haul_ambush          a supply run ambushed where the West Haul Road climbs out of the south-west: two burnt trucks on alternate
                         shoulders, the escort buggy flung off the road (partner on the East Haul Road)
    channel_wreck        a truck blown off the West Rail Bridge, nose down in the channel's bed under its east side; 353 of the bed
                         stays open past it (check.mjs: 260 at least). The one wreck in the bed, on purpose (item key bed)
    battery_pumpworks    the MSR's two self-propelled guns behind Pumpworks, burnt out at the rims of the counter-battery craters
  WHAT THEY ARE MADE OF. The props of export-weapons/strategy (plan.mjs PROPS): the wrecks (st_tank_wreck, st_apc_wreck, st_truck_wreck,
  st_arty_wreck, st_buggy_wreck: skin 0 burnt, 1 aged, 2 the MSR's faded blue, 3 the Insurrection's red; a hull on its side is rolled 90
  and lifted half its width), st_pipe, st_pipe_broken, st_girder, st_girder_twisted, st_slab_a, st_slab_b, st_orecar, st_towershell,
  st_stackcrown: 75 of them, each an st_prop (st_build.sma stands it at map load: not solid, not shot; it skips one whose model is not
  installed) with a clip box of its size over it (world clip brushes: they cut no visible leaves). The barricades (plan.mjs BARRICADES: st_barrier, st_hedgehog, st_sandbags,
  st_scrapwall): 124 st_barricade entities (kind, team 0), which st_build.sma stands again each match as destructible barricades of
  nobody's (plan.mjs MAP_BARRICADES_MOST 128). Every node pad has st_node.mdl (st_prop). The stack's fallen shaft is brushes (firebrick
  in two lengths broken apart, iron bands: build.mjs).

THE ART PASS (2026-12-18: the owner, "make it the best it can be"; textures.mjs, plan.mjs surface, landmarks.mjs, build.mjs, sky.mjs)
  Every texture on the map is the map's own (textures.mjs: drawn from noise, nothing licensed, nothing from another game); the compile
  reads no other wad but the compiler's tools (lib.mjs WADS).
  THE GROUND, by region (plan.mjs surface; out/textures.png): the valley's open ground in plains of dust, rust sand and gravel with
  cracked mud in its hollows (point-symmetric fields), scree at the rim's foot; wet silt then mud along the river behind the walls and on
  the fords' banks; ash in the craters, scorch round them and round the burnt hulls; oil soaked into the dust round every wellhead;
  gravel thrown onto the ways' shoulders; each field zone's yard its own (cinders at the Slag Heaps and Furnace Nine, damp mud at the
  Cooling Towers, oily mud at Pumpworks, gravel at Relay Mast, silt at the Tailings, ballast along the Railhead's line). Where two
  regions meet a half-and-half picture lies between them (dustsand, dustgrav, dustmud, mudsilt, scorchdust, oildust, cinderdust,
  sandgrav: two pictures in blotches), so no edge is a hard line. The valley's open cells went from 2,048 to 1,024 (GRID.valley) for
  finer regions and rolls (1,080 more brushes).
  THE RUINS (landmarks.mjs; each part a convex brush in func_detail; out/zones pictures them from above):
    Furnace Nine     two firebrick stacks in three tapering lifts with iron bands, their heads broken (embers in them); two roofless
                     blast halls (brick to the sills, concrete over, window bays, doors west and south, a corner blown out, one roof
                     truss fallen in), each round its furnace's stump with the tap trough still glowing (st_glow: a texture light);
                     a ladle gantry each side of the Foundry Road over the ford (lattice towers, a through truss, the trolley and a
                     ladle with its last pour glowing)
    Cooling Towers   two hyperbolic shells 960 and 1,140 high on raking legs (walk in under them); the nearer burst open on its
                     south side where its shell's pieces lie, its rim ragged
    Relay Mast       a triangular lattice mast broken at 780, one head leg bent towards where its top fell, a platform with a dish
                     hanging, three guys (one snapped and slack) to their anchors; the blockhouse south-east of it with its west wall
                     blown out (the fallen_mast slabs lie there now), a red aviation lamp still blinking
    Pumpworks        the brick pump house (gable ends, the north roof slope gone to its purlins, two pumps inside), a banded tank
                     and a torn one, pipe bridges from the house over the Foundry Road (225 clear) and between the tanks
    Railhead         two tracks through the yard on one ballast formation (sleepers on top, shoulders sloping into the ground at
                     29 degrees, so a man, a bot or a wheel goes up and over it anywhere; a ramp down the line at each end; the rails
                     noclip, 8 high: a foot steps through them), the ore tipple over both
                     (640 high, the yard's mark from across the valley) and its belt down to the ore pile, the signal tower with its
                     red lamp, a locomotive off its bogies on the far track
    The Slag Heaps   the crusher house of corrugated sheet, its conveyor gallery up over the south heap on trestles (one roof bay
                     torn off), a slag ladle car tipped on its frame with the spill still glowing
    The Tailings     the thickener: its ring wall and launder, the middle pier and drive, the rake bridge, the rake arm sunk in the
                     silt; the pipeline in from the east on trestles
    the bases        a 64-high block wall along each plateau's edge (hazard bands; the ramps' heads open), gate posts with lamps
                     either side of each ramp's head, a floodlight mast at each corner aimed in over the yard
    the rail bridges a through truss over each deck, standing on its rails, the portals 380 over the road
  check.mjs holds the ruins off every way (but overhead, 200 clear at least), node pad, the bed, landing square, forward spot, spawn
  yard, truck, barracks and helipad; nets.mjs and the AI's drivenet.mjs block on their footprints (blockedAt).
  THE WRECKS stand as their models now (THE SET PIECES): the column short of Furnace Ford, the assault at Cinderford, the bridge
  guard, the ambush on the haul road, the truck in the channel under the West Rail Bridge, the burnt battery behind Pumpworks.
  THE TOXIC POOLS hold their liquid: a disc of !st_toxic (water: a body wades in it) over each basin's floor, a faint green light over it.
  The two by the Spines (pool_n, pool_s) lie on a slope: where the ground falls away a bank holds them (plan.mjs `bank`: its crest 28 over the
  liquid, running out at 18 degrees), so no pool stands over the ground.
  THE LIGHT. The sun (sky.mjs SUN): a warm rust key (255 182 124, 175: 235 until the owner asked the hot spots down, 2026-12-19) low in the west-south-west, 34 degrees up, so the ruins
  throw long shadows across the valley; a cool sky fill (_diffuse_light 118 132 160, 110) so the shade reads blue-grey through the haze and
  the sandstorms' dust, never black. The lights: the furnaces' glow and the ladles' (st_glow texture lights and candle-flicker lamps),
  ember-lit stack heads, every other burnt hull still smouldering (flicker), a warm glow over every wellhead, the bases' floodlights
  (spots aimed over the yards) and gate lamps, lamps at the pump house, crusher house, tipple, gantries and blockhouse, red lamps on the
  relay mast (strobe) and the signal tower, the pools' green. hlrad's -gamma 0.5 (its 0.55 lifts the shade a step less) and -minlight 26: no face (the channel's bed between its walls, the
  shade under a tank) goes black. shots.mjs lays the haze and a match sandstorm over its pictures to check
  that nothing goes too dark in the dust (it prints each picture's mean through the air).

GETTING THERE (plan.mjs FORWARD, landings(), BASES helipad)
  - Forward spawn spots (the mode's respawn radios and APCs): four a side, for each of the four sides, off the way at a junction where a vehicle drives up: the West
    Haul Road's meeting with the south link (Cooling Towers and Cinderford West within 9,000 of it), behind Pumpworks on the Foundry Road
    (the first stop out of the base), the Foundry Road's meeting with the middle link (Furnace Nine 6,800 away), and the East Haul Road's
    bend (Relay Mast and The Tailings within 9,000). Each is the other side's turned half round.
  - Landing places: in every field zone the flattest open 512 square clear of the ways, pads, channel and set pieces (two at Furnace
    Nine, one on each bank); rises of 11 to 55 over the square.
  - A helipad on each plateau: a 512 square at the east back corner, clear of the yard, the truck, the barracks and the home node.
  None of these is an entity yet: the mode decides how a radio, an APC or a helicopter uses them (docs/STRATEGY.txt 11, M3, M4).

SPAWNS. ts_matchmode places a side at its tier-0 points of tsm_spawns_h9_st_rustwater.cfg (build.mjs writes it to out/ from plan.mjs
  spawnSpots: 64 a side on its yard, 128 apart, facing the enemy; installed to H9XASH/ts/addons/amxmodx/configs) at the countdown and,
  with st_base_respawn 1, until the match starts; a standing barracks takes the respawns after that (ts_strategy.sma, docs/STRATEGY.txt
  11). The third and the fourth side's 64 points each are lines 3 and 4 of the same file, not used while two sides play,
  and the map has no spawn entities of theirs. Without the file ts_matchmode would split the map's own spawns between two anchors by a guess (which base is whose by chance).
  The map's own info_player_* (TS puts a joining player on one before the mode moves him) stand between the file's points, 90 from the
  nearest, since ts_matchmode prunes a file point within tsm_spawn_prune_dist (64) of one of the map's.

BOTS AND NPCS ON A MAP THIS SIZE (nets.mjs writes both from the plan: the map is too big for ../darkspots.mjs's walk at 16 units)
  - msscript (lurkers.cpp: a Strategy map's net holds 16,384 points, found through a 384 grid, no length limit on a link; commit
    2dd5a21d): a lattice of 512 over all the ground a body stands on (the farthest place from a point is 362), each point joined to its
    eight neighbours where the walk is good (no wall of the channel crossed but at the fords and gullies; the bridges' decks have points
    of their own), places a wreck or a wall took filled in: 9,883 points, 36,370 links. Every place on the ways, in the zones and by the
    nodes is within 384 of a point (but four on the rim's rock behind the new bases, where nobody gets); along the ways a point every 512. 266 of the points are the mutants' spots ("spot"): on a Strategy
    map the roaming mutants spawn only there (the mode engineer, fb4742c4), so they are only on hidden ground (the channel's bed, the
    craters, round the nests and the pools), none in a zone or within its margin (1,500 a field zone, 3,000 a base zone: plan.mjs
    ZONE_MARGIN), none within 500 of a way. Deployed to H9XASH/ts/addons/msscript/mutants/h9_st_rustwater.txt.
    ../darkspots.mjs now allows 16,384 points on an h9_st_ map (4,096 elsewhere), should anyone walk one.
  - RCBot holds 4,096 waypoints (the patched bot; SMAK's writer stops at the stock 1,024, so nets.mjs writes the file itself, as
    ../h9_tsrp_hive does). They follow the ways (every 384 along each middle), the channel's bed, a lattice of 448 in every zone and 512
    on the plateaus, the nodes, the forward spots, the landing places, beside every set piece, and the bridges' decks; joined where a
    player walks and the bot sees, and what every side's spawns reach kept: 1,526 waypoints, 2,746 paths. Deployed to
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
  WHAT THIS MAP SETS: worldspawn h9_weather "sandstorm" (sandstorms only, no rain or snow), and a ts_fog from 10,000 to 45,000 in dust
  colour (plan.mjs HAZE: 20 in 100 at 17,000, 50 at 27,500, 80 at 38,000), so the far rim is always haze. The renders do not show fog (SMAK draws none).
  WHAT WAS MISSING, AND WHERE IT WAS DONE:
  1. The haze is fair: on a Strategy map gl_fog cannot switch the map's ts_fog off (client.dll item 173, h9_strategy_calc.h MapFogOn).
  2. A match's sandstorm is a real one on an h9_st_ map: h9_weather sets the message flag F_STORMY, under which the client's fog runs
     from 200 to ~2,000 at the storm's height (a player is lost at about 1,700) and the sand flies in full (client.dll item 173,
     h9_weather_calc.h STORMY_FOG_SPAN). It rolls in and passes over h9_weather_stormramp seconds (25: h9_weather.sma, 2026-12-19).
  3. Storms come whatever the season: ts_strategy's timer (st_sandstorm_first 3, then every st_sandstorm_every for st_sandstorm_for
     minutes; the mapconfig: every 15 for 4). Before 2026-12-19 the first came only after st_sandstorm_every (15 minutes on this map):
     a shorter game never saw one, which is what the owner's playtest found.
     And acid rain now and then (the owner, 2026-12-21): the mapconfig's st_acidrain_every 35 and st_acidrain_for 3 have ts_strategy
     set it for three minutes every 35, never during a sandstorm or in the minute before one; it burns whoever stands under the open
     sky (h9_weather_acid_damage). The worldspawn's words stay "sandstorm": the season brings no rain here (the word "rain" would let
     the season's rain in, often in winter, and with h9_weather_acid that would all be acid), so acid rain comes only by the timer.
  4. The commander's top-down view thins the haze (item 1's MapFogOn).
  STILL OPEN: the bots see through fog and sand (they trace, they do not render). A cvar the weather publishes (h9_weather_sight) and
  RCBot's and msscript's sight held to it are planned (the AI engineer's), with st_radar's spotting held to it too.

COUNTS AND BUDGET (the compile with four bases, the two spurs and the banks of the two pools, 2026-12-22, out/counts.json)
  Compiled with our sdhlt (-engine xash, BSP2), full light (-bounce 2, -minlight 26, -gamma 0.5): hlcsg 21 s, hlbsp 47 s, hlvis 1 s,
  hlrad ~4.6 min. No leak, no brush dropped. hlbsp warns of 83 "ambiguous leafnode" spots (507 at the art pass, nearly all the
  Railhead's thin rails, now noclip, and its two tracks' beds overlapping, now one formation); most are still at the Railhead, where the
  formation's lengths meet the ground's cells (detail brushes overlapping), the rest over the other ruins; a close render shows no face missing.

                      used     cap                        headroom
  brushes, all        21,534   26,000 (STRATEGY.txt 20.1)   4,466 (32,768 is hlcsg's hard cap: 11,234)
    ground            19,260     (11,022 cells: 336 of 2,048, 938 of 1,024, 3,780 of 512, 5,968 of 256; 2,784 level, 16,476 triangles)
    the ruins          1,973     (landmarks.mjs, and the rail bridges' decks; func_detail: 1,721, and the rails 252 in their own, noclip)
    channel              202     (200 wall pieces, 2 headwalls)
    set pieces             8     (the stack's fallen shaft)
    clip boxes            75     (over the props, in world)
    pools' liquid          6
    world (sky, clip)     10
  planes              53,173   131,072                    60%
  leaves              16,607    32,760 (vis) / 131,072     49% / 87%
  faces               53,520   262,144                    80%
  nodes               30,327   262,144                    88%
  clipnodes          104,459   524,288                    80%  (over GoldSrc's 32,767: BSP2 only)
  marksurfaces        68,376   524,288                    87%
  vertexes            64,517   524,288                    88%
  edges / surfedges  119,950 / 237,529                    53% / 53%
  texinfos             1,962    32,767                    94%
  lightmap pages         199       256                    22%  (196 before the new bases; the compiler's count, pages of 128 x 128; Xash's BSP2 pages are
                                                               1,024 x 1,024: docs/XASH_MAPPING_LIMITATIONS.txt 2): the next to watch
  brush models             1       400 (STRATEGY.txt)     399
  entities               611       800 at run time        the 257 info_player_*; 75 props and 10 node props (st_prop), 124 barricades,
                                                          81 lights (remove themselves at spawn), 6 nests, the mode's 21 and the rest

LEFT FOR THE PRODUCTION BUILD
  - Any more debris is a designed set piece (a SETPIECES entry with its `why`), never a scatter; any more ruin goes in landmarks.mjs
    and passes check.mjs. Keep the landing places and the ways open.
  - The channel: its wall tops step from piece to piece and overlap a little on the bends (a block-out's finish); production can slope
    the tops, add the culverts' mouths at the headwalls, and a thin rust-red trickle (func_water) if wanted. No steps or ladders elsewhere.
  - The toxic pools' hurt (the liquid is in): the mode's, by the pools' discs (plan.mjs POOLS), not a map trigger.
  - func_st_nobuild over the ways, the ramps, the spawn yards and the cliff edges.
  - The nests' meaning for the mode (info_ms_hold stands now); the net and the waypoints are made (nets.mjs): run it again after any
    change to the plan, and check the bots in a game (RCBot's visibility table is worked out on the map's first load).
  - Entities for the forward spots, landing places and helipads, once the mode says what it wants (GETTING THERE).
  - Precache: the mod must precache every st_*.mdl the map stands (export-weapons/strategy/README.txt, Notes for the game).
  - The .res list (the sky, the wad is built in), the mapconfig. (The overview for the M map: st_overview.mjs and overview_sprite.py.)
