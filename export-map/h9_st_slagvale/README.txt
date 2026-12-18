H9_ST_SLAGVALE -- Slag Vale, the first Strategy battlefield (TERRAIN STAGE), made with SMAK
==========================================================================================

THE NAME (proposed; the owner decides). Slag Vale: the valley the Havoc Nine foundries drained and burned. Twenty kilometres of ash, slag
and dead plant between two walls of rock, cut across by the dry bed of the river that once cooled the furnaces. The Middle Sea Republic
holds Firebase Halcyon on its plateau at the south end; the Insurrection holds Camp Rustgate on the plateau at the north end. The war is
for the black seep under the ash (ten wellheads where a refinery can still draw crude) and for the ruins round Furnace Nine, the old
foundry astride the river's middle ford. No name or layout is taken from C&C, Empires or PlanetSide.
  Other names if it does not suit: h9_st_ashmere, h9_st_rustwater, h9_st_ninthfurnace. A rename is the folder, NAME in lib.mjs and plan.mjs.

THE STAGE. This folder holds the plan (every place and height, as data), the ground, its textures and sky, a block-out of the tall
landmarks (their size and place, not their look), the mode's entities, the checks and the pictures. The props, the lights, the spawn
file, the bots' waypoints and the mutants' nets are the production build's (LEFT FOR THE PRODUCTION BUILD, below). docs/STRATEGY.txt
section 20 is the brief it is held to.

  node textures.mjs            the map's own textures (drawn from noise, nothing to license): out/h9slagvale.wad, out/textures.png
  node sky.mjs                 the sky (SMAK's makeSky): out/gfx/env/h9slag*.tga
  node check.mjs               the plan alone, no SMAK: the ways' grades, the river's crossings, spawns, nodes in their zones, the zones'
                               links, the design's counts and distances, and that the map is the same for both sides. Exit 1 on a fault
  node build.mjs [--bare] [--compile [--draft]]
                               out/h9_st_slagvale.map, then the .bsp (BSP2: Xash only) and out/counts.json (the brushes, and every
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
  B-H, C-G, D-F. Links (a zone is taken only from a linked one): A-D A-G I-F I-C D-B D-E D-H F-H F-E F-B B-C H-G B-E H-E. Three routes
  base to base in four steps (west A D B C I, middle A D E F I, east A G H F I) and more across. Each zone's height window is worked
  out from its ground (192 to 320).
  Nodes (info_st_node): 10, each inside its zone on a level pad (r 352), clear of the ways. 1 Halcyon Wellhead and 10 Rustgate
  Wellhead are the home nodes (on the plateaus); 5 and 6, Furnace Vent South and North, are the richest (x1.5); 2 Slag Seep and 9
  Tailings Seep x1.25; the rest x1. Each half's total is 5.75. Partners n and 11-n.
  The river: a dry bed 640 wide and ~350 deep crossing the valley west to east. Crossed by tanks only at three fords (the banks graded
  under 24 degrees, the bed shallower: Furnace Ford in the middle, Cinderford West and East) and two rail bridges (decks at bank level,
  West and East Rail Bridge); soldiers climb out at four gullies and in places along it. The bed itself is a sunken way along the map.
  Ways: the Foundry Road (base to base through the middle ford, 704 wide), the West and East Haul Roads round the flanks over the
  bridges (704), and six links (512-576). They are graded: level across, straight in height between their points, so they cut passes
  through the ridges. All are under 24 degrees (check.mjs prints each; docs/STRATEGY.txt asks 30 at most).
  Ground: four ridges (the Halcyon and Rustgate Spines and their partners) that split the lanes, 26 shell craters (six big), six toxic
  pools (basins; their liquid is production), slag and tailings mounds at B and H, scorched ash patches, cracked mud in the bed.
  Landmarks (block-out now): Furnace Nine's two stacks (1,500 high) and blast halls, and a gantry over the ford; two cooling towers at
  C; the relay mast and blockhouse at G; the pump house and tanks at D; the signal tower and ore cars at F; the ore conveyor over the
  Slag Heaps; the settling tank at the Tailings. A part asked for at a place stands at the nearest free one (freeSpot).
  Mutant nests: six places (NESTS), by the pools and the far flanks, none in a base zone.

COUNTS AND BUDGET (the compile of 2026-12-17, out/counts.json)
  Compiled with our sdhlt (-engine xash, BSP2), full light (-bounce 2): hlcsg 4 s, hlbsp 8 s, hlvis 0 s, hlrad 18 s. No leak, no brush
  dropped; smak map-check --engine xash: PASS (fit for xash). The .bsp is 5.0 MB (not committed: out/ is built).

                      used     cap                        headroom
  brushes, all        12,105   26,000 (STRATEGY.txt 20.1)   13,895 for production (32,768 is hlcsg's hard cap: 20,663)
    ground            12,026     (534 level boxes over 1,998 of 7,744 cells, and 11,492 triangles)
    block-out             69     (production replaces it)
    world (sky, clip)     10
  planes              24,388   131,072                    81%
  leaves               5,929    32,760 (vis) / 131,072     82% / 95%
  faces               13,739   262,144                    95%
  nodes               11,731   262,144                    96%
  clipnodes           40,994   524,288                    92%  (over GoldSrc's 32,767: BSP2 only)
  marksurfaces        17,076   524,288                    97%
  vertexes            11,588   524,288                    98%
  edges / surfedges   25,378 / 50,509                     98%
  texinfos             1,025    32,767                    97%
  lightmap pages          32       256                    88%
  brush models             1       400 (STRATEGY.txt)     399
  entities               280       800 at run time        the 256 info_player_* go with the spawn file (leaving 24)

  The ground is the budget's main cost, and its slopes are: a level cell is one brush shared with its level neighbours, a sloped one
  two. The grid is 256 (a triangle's ground at whole steps of 32, so facets share planes). Behind the crest the rim is a level table,
  which saved ~1,300 brushes. A coarser grid (384) would halve the ground but smear the river's banks and the ramps' cuts.
  Lighting is cheap because the ground wears its textures at scale 4 (a luxel is 64 units of ground).

LEFT FOR THE PRODUCTION BUILD
  - Props and ruins: Furnace Nine's halls, stacks and gantry, the cooling towers, the mast, the pump house, the rail yard, the conveyor,
    the bridges' real decks and rails; wrecks along the ways (tanks, a convoy, a fallen aircraft), rubble, barricades of the old war,
    fences, pipe runs; the wellheads' rigs. Keep every zone's 512 x 512 of open ground for a helicopter, and the ways open.
    Studio models where they repeat (wrecks, tanks, rigs): they cost no brushes. Budget: ~13,900 brushes.
  - The toxic pools' liquid (func_water wearing !st_toxic, in the wad already, with a hurt trigger) and their glow.
  - Lights: the sun is set (sky.mjs SUN); fires in the wrecks, lamps on the bases, the furnaces' glow; light styles under 64.
  - Spawns: tsm_spawns_h9_st_slagvale.cfg (tier 0: the 64 a side of spawnSpots), and the info_player_* the map has now go.
  - func_st_nobuild over the ways, the ramps, the spawn yards and the cliff edges.
  - info_ms_hold for the nests (msscript's keys), the lurk net and points no more than 4,000 apart.
  - RCBot waypoints: a grid on the plan's ground, as ../adv_space_asteroid/waypoints.mjs does for h9_mw_asteroid (at most 4,096 on
    Xash); then ../darkspots.mjs once the light is in. A batch helper for these runs is a lighter job (sonnet), not this one.
  - The .res list (the sky, the wad is built in), the mapconfig, the overview picture for the M map.
  - Fog or a dust haze (docs/WEATHER.txt: sandstorm on) to soften the far rim.
