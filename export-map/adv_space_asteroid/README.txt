ADV_SPACE_ASTEROID -- the mining asteroid, an adventure map in the vacuum, made with SMAK
=========================================================================================

Four landing bays and Cinder Station (air: the adventure gate, the Dock Master) on a dark, open surface with a crater;
under it a mine of three levels, each with a boss's arena and a lift back up. plan.mjs has every place and height.

  node sources.mjs                     the rock pictures out of H9XASH's specialists.wad
  python textures.py; node wad.mjs     the textures, h9asteroid.wad (needs Pillow)
  node sky.mjs                         the sky, out/gfx/env/h9aster*.tga
  node build.mjs --compile [--draft]   out/adv_space_asteroid.map and .bsp, out/crystals.json (the places to mine) and
                                       out/air.ini (the station's air and its two airlocks: ../airlock.mjs, docs/ARP_AIR.txt)
                                       and out/transporters.ini (the way out from the Tube Queen to the gate: ../transporter.mjs,
                                       docs/ARP_TRANSPORTERS.txt). Both go to configs/arp/maps/adv_space_asteroid/, in H9XASH and in apollo-rp/base.
                 --crystals            draws those crystals as brushes: for pictures only, the game's are the plugin's
  node shots.mjs <set> [name ...]      pictures, out/renders/<set>
  node build.mjs --mw --compile        h9_mw_asteroid instead: the same surface for Mech Warrior, without the station, the pads, the
                                       mine head, the lifts, the mine or the crystals; out/h9_mw_asteroid.bsp, .res,
                                       tsm_spawns_h9_mw_asteroid.cfg and mapconfigs/h9_mw_asteroid.cfg (docs/GAME_MODES.txt, 8)
  node waypoints.mjs [deploy]          its bots' waypoints, out/h9_mw_asteroid.rcw: a grid on the ground of plan.mjs, around
                                       out/h9_mw_asteroid.obstacles.json (build.mjs --mw writes it)

Map builds wait for one another: one compile at a time (../heavy.mjs).

THE COMPILER: our own (the sdhlt submodule), with Xash3D's limits; the map is BSP2 and only H9's engine loads it.
  H9_VHLT = the folder with its sdHLCSG_x64.exe and the others. It needs sdhlt-more-planes.patch: the rock's 23,000
  facets overrun hlcsg's own array of planes while it works. The finished map holds 82,500 planes of 131,072.

THE ROCK: heights on a grid (kit.mjs, field), in steps of 32 so that facets share their planes. Boxes round it seal it.
  Great crystals have no hull of their own for a body: a plain clip box stands in their foot.

CHECKS (2026-12-14): no leak, no brush dropped; smak map-check --engine xash PASS; smak map-reach: every door, lift and
  bay is reached from the start, and nobody gets over the rim. Left: 28 small hollows among the surface's crags that the test
  finds no way out of (at most 64 x 64), to be tried in the game at its low gravity.
