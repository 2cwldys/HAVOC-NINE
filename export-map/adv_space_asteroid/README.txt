ADV_SPACE_ASTEROID -- the mining asteroid, an adventure map in the vacuum, made with SMAK
=========================================================================================

Four landing bays and Cinder Station (air: the adventure gate, the Dock Master) on a dark, open surface with a crater;
under it a mine of three levels, each with a boss's arena and a lift back up. plan.mjs has every place and height.
The gate's room has no sign on its wall (the owner, 2026-12-15): the gate's ring and its light say what it is.

  node sources.mjs                     the rock pictures out of H9XASH's specialists.wad
  python textures.py; node wad.mjs     the textures, h9asteroid.wad (needs Pillow)
  node sky.mjs                         the sky, out/gfx/env/h9aster*.tga
  node build.mjs --compile [--draft]   out/adv_space_asteroid.map and .bsp, out/crystals.json (the places to mine) and
                                       out/air.ini (the station's air and its two airlocks: ../airlock.mjs, docs/ARP_AIR.txt)
                                       and out/transporters.ini (the way out from the Tube Queen to the gate: ../transporter.mjs,
                                       docs/ARP_TRANSPORTERS.txt). Both go to configs/arp/maps/adv_space_asteroid/, in H9XASH and in H9ApolloRP/base.
                                       And out/crystals.ini, which the build itself copies there (both folders, when they exist):
                                       the crystal and Spice places that ARP_H9Mining reads (below)
                 --crystals            draws those crystals as brushes: for pictures only, the game's are the plugin's
  node shots.mjs <set> [name ...]      pictures, out/renders/<set>
  node check-walls.mjs [file.map ...]  every sign, panel, button and console against the walls (below, SIGNS ON THE WALLS);
                                       out/adv_space_asteroid.map when no file is given. --all lists the good ones too
  node build.mjs --mw --compile        h9_mw_asteroid instead: the same surface for Mech Warrior, without the station, the pads, the
                                       mine head, the lifts, the mine or the crystals; out/h9_mw_asteroid.bsp, .res,
                                       tsm_spawns_h9_mw_asteroid.cfg and mapconfigs/h9_mw_asteroid.cfg (docs/GAME_MODES.txt, 8)
  node waypoints.mjs [deploy]          its bots' waypoints, out/h9_mw_asteroid.rcw: a grid on the ground of plan.mjs, around
                                       out/h9_mw_asteroid.obstacles.json (build.mjs --mw writes it)

THE FIGHTS (strike.mjs; msscript's strike entities, docs/MSSCRIPT.txt 7; the monsters in docs/MSSCRIPT_MONSTERS.txt). For a
  squad of 3-4; the adventure's difficulty scales the counts and health on top.
  - Surface: 24 placed monsters (Skeleton, Ant, Beak and Hunter Mutants, and two Lobber Mutants that throw rock across the open
    ground) on open ground clear of the boulders.
  - Level 1: toxic and acid kinds, 29 in 17 groups; boss Cyclopus, 11,000 health.
  - Level 2: acid and alpha kinds, Brute and Huge Mutants, a Lobber and a Crystal Lobber, 23 in 16 groups; boss Insane Cancer,
    9,000 health.
  - Level 3: alpha kinds, Ravagers and the Crystal Skeleton, Brute, Crawler and Lobber Mutants, 23 in 15 groups; the final
    boss Tube Queen, 14,000 health, and the end chest. The Crystal kinds are on levels 2 and 3.
  The groups (info_ms_spawn) come out of sight as a player comes within 1000. The boss's health is the map's (the scripts
  are unchanged; they scale it by the players). Each level's way in has a pressurised room (an airlock) with a checkpoint.
  An arena's gates close while its boss fights; the way on (a1_out, a2_out, a3_out) and the lift's buttons stay shut
  until the boss is dead (trigger_relay won_N -> multisource lift_N_power, the buttons' master). A lift's platform waits at
  the top of its shaft: a button at the bottom (in the room beside the shaft) and one in the shaft at the top call it.
  What they carry (the "carry" key): the strong surface monsters a Quartz Crystal at times, the mine's strong groups that
  level's crystals; the Crystal mutants carry their own crystal (65 in 100). Bosses: Cyclopus and Insane Cancer Spice
  1-2 at 35 in 100; the Tube Queen Spice 4-6 and a Voidstone Crystal at 50 in 100. Their chests give each player
  crystals as well (Pyrope, and Voidstone from the end chest).

THE SPICE VAULT: a small room (VAULT in strike.mjs) through a doorway off p6, the pressurised room at the foot of lift 3.
  p6 is reached only through the Tube Queen's way out (a3_out) or lift 3, and both stay shut until she is dead: 6 Spice
  nodes (crystals.ini "spice" lines) under amber lamps. plan.mjs keeps level 3's cave out of that corner for it.

CRYSTALS.INI (configs/arp/maps/adv_space_asteroid/; the build writes it, do not change it by hand): one place a line,
  "crystal <kind> <x> <y> <z> [yaw]" (kind quartz, azurite, verdite, aurite, pyrope or voidstone; x y z the floor point
  it stands on) or "spice <x> <y> <z> [yaw]"; ';' starts a comment. Kinds by level: the surface quartz and azurite,
  level 1 azurite and verdite, level 2 verdite and aurite, level 3 aurite, pyrope and voidstone. 151 crystals (quartz 34,
  azurite 34, verdite 34, aurite 30, pyrope 14, voidstone 5) and 6 Spice. ARP_H9Mining (docs/ARP_MINING.txt) reads it.

Map builds wait for one another: one compile at a time (../heavy.mjs).

SIGNS ON THE WALLS (check-walls.mjs): a sign (sign() in build.mjs, the airlocks' in ../airlock.mjs), a panel with a screen, a
  lift's button (strike.mjs liftButtons) or a transporter's console (../transporter.mjs) hangs on a wall's inner face: nothing
  solid inside it, solid behind the whole of its back, its back on one face. The check reads the built .map back with SMAK and
  says WRONG for one that crosses a brush, hangs past a wall's end or floats; a note for one that stands on what is under it, or
  whose back spans brushes of one texture on one plane (no seam shows). It reads any SMAK-built .map (the cargo ship's too).
  Fixed 2026-12-15: the airlocks' VACUUM and PRESSURISED signs were 112 long in chambers 176 long, so each ran through the end
  wall and 8 out of its far side (into the hall beside the inner door, and outside beside the outer one); each now fills the half
  of the chamber by its door, 76 x 19, 8 clear of the walls. CINDER STATION and DEEP MINE over the outer doors hung in the air 8
  before the wall over the airlock's roof; they stand on the roof now, their faces on the wall's outer face.

THE COMPILER: our own (the sdhlt submodule), with Xash3D's limits; the map is BSP2 and only H9's engine loads it.
  H9_VHLT = the folder with its sdHLCSG_x64.exe and the others. The rock's 23,000 facets make hlcsg's own array of planes
  large while it works (241,170 in the 2026-12-15 build, under the release binaries' 262,144). The submodule's array is
  2048 x 1024 (fork commit d676528), so sdhlt-more-planes.patch is not needed any more. The finished map holds 74,687
  planes of 131,072. See docs/XASH_MAPPING_LIMITATIONS.txt 5b.

THE ROCK: heights on a grid (kit.mjs, field), in steps of 32 so that facets share their planes. Boxes round it seal it.
  Great crystals have no hull of their own for a body: a plain clip box stands in their foot.

CHECKS (2026-12-15, the walls): no leak; smak map-check --engine xash PASS, as the build before with one texture fewer
  (~as_gate); check-walls.mjs: 30 fixtures, none wrong. hlbsp's 3 "ambiguous leafnode" warnings are on the rim's rock, far from
  the station; nothing there changed.

CHECKS (2026-12-15, the fights): no leak; smak map-check --engine xash (with H9XASH/valve) PASS; smak map-reach --doors open:
  all 123 entities a player goes to (every checkpoint, boss, chest, button, spawn group and placed monster) are reached on
  foot, and the Spice vault's door is on the walked floor. Its warnings are the same as the build before (12 small one-way
  hollows, the land beyond the rim, two narrow gaps among the crags).

CHECKS (2026-12-14): no leak, no brush dropped; smak map-check --engine xash PASS; smak map-reach: every door, lift and
  bay is reached from the start, and nobody gets over the rim. Left: 28 small hollows among the surface's crags that the test
  finds no way out of (at most 64 x 64), to be tried in the game at its low gravity.
