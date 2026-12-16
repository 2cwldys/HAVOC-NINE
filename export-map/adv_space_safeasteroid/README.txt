ADV_SPACE_SAFEASTEROID -- Stonehaven Station, the safe asteroid: an adventure map with air everywhere, made with SMAK
=====================================================================================================================

A hollowed asteroid mining base, all inside: a hangar with four landing bays under a roof that opens, Stonehaven Station
(the adventure gate, the Dock Master, a medical bay, security, a canteen with a window on to space and the planet below,
storage, barracks) and three mines in the rock. No monsters at all, MSR guards and patrols everywhere. A player
comes by the adventure gate or by ship. plan.mjs has every place and height (the floor is z 0).

  python textures.py; node wad.mjs     the signs and the forcefield, h9safeast.wad (needs Pillow)
  node sky.mjs                         the sky, out/gfx/env/h9safe*.tga (and out/sky.png to look at)
  node build.mjs --compile [--draft]   out/adv_space_safeasteroid.map and .bsp, out/crystals.json and out/crystals.ini,
                                       out/tsrp_roamspots_adv_space_safeasteroid.cfg. The build copies crystals.ini to
                                       configs/arp/maps/adv_space_safeasteroid/ (H9XASH and H9ApolloRP/base, when they exist)
                                       and the roam spots to H9XASH/ts/addons/amxmodx/configs (as the hive's)
  node shots.mjs <folder> [name ...]   pictures (21 views) into <folder>, an absolute path
  node check-walls.mjs [file.map ...]  every sign and panel against the walls (../adv_space_asteroid/README.txt, SIGNS ON THE
                                       WALLS); out/adv_space_safeasteroid.map when no file is given

It borrows from ../adv_space_asteroid, read-only: kit.mjs (the rock: field, cave, meshed, room, boulders) and h9asteroid.wad
(its rock, deck and hazard textures); the hive's h9port.wad too. Change those there and rebuild this one as well.
Map builds wait for one another: one compile at a time (../heavy.mjs).

THE LAYOUT (north is +y)
  - The hangar, south (y -4544..-1952, x -2944..2944, 1216 high): four bays, 2 x 2 (1 and 2 north, 1 and 3 west), each a
    pad with its number and hazard rim and an info_h9_dock (size 2400 1056 706, class up to L, gate bay_gate_N). Over each
    pad a shaft goes up through the rock to the sky (z 1664). In it, at z 1488, a forcefield, and under it the roof: four
    panels (func_door, the hive starport's way: 1244 high, 7 s) that slide into the side wall when a ship comes or goes.
  - The station, north of it through the link (x -160..160): the concourse (pillars, the mines' signs) with the gate room
    (west; the ring, 8 player starts) and the Dock Master's office (east); the medical bay (west) and security (east)
    beyond them; storage / loading (the room meant for a Mineral Trader, which there is not) and the barracks either side
    of the link; the canteen north, with a window (glass func_wall and mullions) on to the cleft.
  - The cleft, behind the canteen's window (x -1024..1024, y 512..2304): open to the sky, the planet below to the north,
    a deck, a lit tower and a gun deck. Seen, not walked (glass).
  - Three mines in the rock, off the station's passages: mine 1 west, the Quartz Caves (a pit with a catwalk); mine 2 east to
    the north-east, the Azurite Seam (a pit with a catwalk); mine 3 north-west, the Deep Seam. Work lamps all along.
  The towns (siege.ini) are three: hangar (y < -1952), core (the station) and mines (the three mines).

THE FORCEFIELD: the hive's starport has none; this one is new. A func_illusionary in each shaft above the roof's panels,
  additive (rendermode 5, renderamt 150) with an animated texture (+0sa_field..+3sa_field, a blue lattice and a moving
  band). It is not solid: a ship and info_h9_dock's trace for the sky go through it, and it only shows that the air stays in.

THE AIR: not vacuum. space_maps.ini has "adv_space_safeasteroid air": the word air says a map's name starts with adv_space_
  but it has air (ApolloRP_H9Vacuum.inc, h9_vacuum_air; docs/ARP_UNIFORMS.txt 12). No suit is needed, no air.ini, no airlocks.

NO MONSTERS: the map has no strike entities, no info_ms_monster and no info_ms_spawn. msscript sends no random mutants (lurkers)
  to any adv_ map: msscript/src/host/world.cpp DecideLurkers() turns them off in MSMODE_ADVENTURE. So it takes no code,
  config or DLL change: the map only places no monsters. Keep it that way: add no info_ms_monster, info_ms_spawn or strike.

THE GUARDS: configs/arp/maps/adv_space_safeasteroid/guards.ini ("noauto" and 14 posts, all side msr: the hangar 5, storage,
  the gate room, the concourse 2, the passages 3, security, the canteen). An adventure map with a guards.ini keeps
  ARP_H9Guards running (ARP_Core, H9_AdventureStart). The patrols walk the roam spots
  (tsrp_roamspots_adv_space_safeasteroid.cfg, 242 spots; district names <town>_<n>: ARP_H9Guards reads the town out of the
  name, since ARP_SiegeDoors is paused on adventure maps) between the three towns, which MSR holds (ARP_Siege's default).

MINING (crystals.ini; the build writes it, do not change it by hand): the simple crystals and all seven ores, 140 nodes.
  50 crystals: quartz 30, azurite 20. 90 ores: coal 25, iron 20, copper 15, tin 12, silver 8, titanium 6, iridium 4.
    Mine 1, the Quartz Caves: quartz 14, azurite 3; coal 8, iron 7, copper 2, tin 2
    Mine 2, the Azurite Seam: quartz 8, azurite 11; coal 12, iron 8, copper 8, tin 6, silver 3, titanium 2, iridium 1
    Mine 3, the Deep Seam:    quartz 8, azurite 6;  coal 5, iron 5, copper 5, tin 4, silver 5, titanium 4, iridium 3
  Placed on the mines' floors (55..200 in from the walls, 110 of headroom or more, slope 0.75 or less, off the ways),
  the rarest first; 200 apart for crystals, 160 for ores. Nobody buys them here: no Mineral Trader, no Black Market, no
  scrap buyer. They are sold at the hive. The Dock Master (ports.ini, does = dock, fuel, suit, mining) sells the Mining
  Laser and its cells, and buys nothing mined.

THE NPCS (configs/arp/maps/adv_space_safeasteroid/, in both trees): ports.ini (the Dock Master), gates.ini (the gate and the
  arrival), npcs.ini (the medical officer: heals, sells First Aid Kits; the canteen: food and drink), guards.ini, siege.ini,
  crystals.ini. maps/adv_space_safeasteroid_subbsp.txt lists the cargo ship, so the map is a port (docs/ARP_SHIPS.txt).

THE SKY: its own, h9safe: stars, a band, a rose and teal nebula high in the south-east, and the planet below to the north
  (blue and ochre, clouds, ice, a lit rim). The six TGAs are in LFS (.gitattributes).

CHECKS (2026-12-15): no leak; 10,683 planes of 131,072 (no patch needed); smak map-check --engine xash PASS; check-walls.mjs:
  22 fixtures, none wrong, 3 notes; smak map-reach --doors open: every floor reached from the gate room except the 16 roof
  panels (up in the shafts) and the cleft (behind glass), as meant. Table and counter tops are for jumping. A 32-wide gap
  under mine 1's catwalk is noted.
