ADV_SPACE_DERELICT_1 -- the derelict ship, an adventure map in the vacuum, made with SMAK
=========================================================================================

A dead cargo hauler full of mutants, reached only by ship (configs/arp/space_maps.ini marks it shiponly: no gate and no
random trip goes there). The owner's wish (2026-12-15): dark and rusty, so players bring a flashlight or go by the blinking
emergency lamps; weaker than the asteroid, so a squad gets round it; one boss; medium size; mostly vacuum.
plan.mjs has every place and height.

  python textures.py; node wad.mjs     the textures, h9derelict.wad (needs Pillow): rusty plating, deck grating, hazard
                                       stripes, crates, the red and amber lamp faces, the room signs and the forcefield's
                                       four frames (+0dr_field ...), all drawn by the script (no licence question)
  node sky.mjs                         the sky, h9derelict: out/gfx/env/h9derelict*.tga and out/sky.png to look at. A dim red
                                       sun, a pale crescent planet below the ship to the east, and the wreck's debris drifting
                                       in a trail; drawn by the script (no licence question)
  node build.mjs                       out/adv_space_derelict_1.map, checked by SMAK's checkPlan; also out/air.ini and
                                       out/adv_space_derelict_1_subbsp.txt
                 --compile             and out/adv_space_derelict_1.bsp: BSP2, -engine xash, -threads 6, with the 2cwldys/sdhlt
                                       fork's xash kit (export-map/compilers-xash), under the heavy-job lock (../heavy.mjs)
                 --install             copies the bsp and the subbsp to H9XASH/ts/maps, the sky to H9XASH/ts/gfx/env, and air.ini and gates.ini to
                                       configs/arp/maps/adv_space_derelict_1/ in H9XASH and in H9ApolloRP/base. Refuses while
                                       the game runs.
  node shots.mjs <set> [--bright]      pictures, out/renders/<set> (--bright lifts the dark to see the shapes)
  node ../../SMAK/bin/smak.mjs map-reach out/adv_space_derelict_1.bsp
  node ../../SMAK/bin/smak.mjs map-check out/adv_space_derelict_1.bsp --engine xash --game ../../H9XASH/ts --game ../../H9XASH/valve

THE WAY THROUGH (aft to fore)
  - The hangar, deck 1: two bays (info_h9_dock, bay 1 and bay 2, class L at most, 2400 x 1056 x 706 each) side by side, wreckage
    only round their edges. No Dock Master: nobody sells fuel here. Its roof (the owner, 2026-12-15) has an opening over each pad,
    shut by a gate of two leaves that lie on the roof and slide apart, east and west, out over space on rails (bay_gate_1 and
    bay_gate_2, the docks' key gate: the game opens them for a ship and shuts them after, docs/SPACEDOCK_MEASUREMENTS.txt D). In
    each opening a failing forcefield flickers: a func_illusionary, additive, nothing to a ship or a player, so the hangar stays a
    vacuum. A hole torn in the roof by the east wall lets the red sun in.
  - Airlock A into the shelter (air): the player spawns, where a ship's transporter beams people down, and a checkpoint. In its
    east wall a sealed blast door with the adventure gate before it (the owner, 2026-12-15; out/gates.ini, plan.mjs GATE): no map
    brushes for the gate, ARP_H9Gate draws its field. It leads out (the adventures, "Return to the hive"); a gate still never
    leads here, as space_maps.ini marks the map shiponly, but those who left by it come back to it.
  - Airlock B into the spine corridor (vacuum) and off it the cargo hold, the crew quarters and, through airlock C, the med bay
    (air, a checkpoint).
  - Stairs up to deck 2: a corridor, the engine room with its reactor, and the bridge, the boss's arena, with the captain's cabin
    and the strike chest behind it.

DARK. Only a faint red sun (brightness 12, from sky.mjs's SUN) reaches in, through the torn roof and the bridge's windows. The rest is
  red and amber emergency lamps, a few to a room, that blink or flicker (light styles 9, 10 and 2) and show their lens on the
  side that faces the room. hlrad runs with -bounce 2, so the corridors stay mostly black between them.

THE DEAD CREW (the owner, 2026-12-15; plan.mjs CORPSES, build.mjs CREW and DIE). 30 bodies lie about the ship, 9 of them on the
  bridge: the Mobius private, the healthy proletarian and his female version (prole_fem), and the smashed Republic heavy and his
  female version. Each is a ts_model of that player model in one of its death sequences (31 to 38), which plays once as the map
  starts and then holds its last frame, so it stays down for good. Nothing solid: no player, monster or landing ship is stopped by
  one. None on a pad, in a doorway, by a spawn or by the chest. build.mjs stops when one of the models is missing.

AIR (out/air.ini, ../airlock.mjs, docs/ARP_AIR.txt): two rooms, the shelter and the med bay, and three locks (derelict_hangar,
  derelict_ship, derelict_medbay). Everything else is vacuum: a space suit and its air (docs/ARP_UNIFORMS.txt, 12).

THE FIGHTS (strike.mjs; msscript's strike entities, docs/MSSCRIPT.txt 7). Weaker than the asteroid on purpose: plain mutants only,
  no toxic, acid or alpha kinds.
  - The hangar: 5 placed mutants along the walls, never on a pad.
  - Six hidden groups (info_ms_spawn) in four places, out of closets as a player comes near: Ant and Crawler Mutants in the cargo
    hold, Skeletons in the quarters, Hunters and a Stealth Mutant in the engine room, Beaks in the deck 2 corridor.
  - Checkpoints in the shelter and the med bay.
  - One boss: The Captain, a Huge Mutant with 4000 health (the asteroid's have 9,000 to 14,000), on the bridge in front of the
    captain's chair. His fight starts 80 past the bridge's doorway (info_ms_boss radius: from the boss to there), and the bridge's
    gate shuts behind the players; the cabin door opens when he is dead. The strike chest is in the cabin. (A radius of 640
    reached back into the corridor and shut the gate in the players' faces: fixed 2026-12-15.)

SHIPS. ARP_H9Ships lists an adventure with bays in both lists (docs/ARP_SHIPS.txt, 4): "Ports" lands in a bay, "Adventures"
  waits over the map and beams everybody down into the shelter. havoc9.org's maps list has the map (h9web migration 44; on the live site since 2026-12-15, docs\ARP_CENTRAL.txt).

CHECKED 2026-12-15
  - checkPlan clean: 455 brushes, 98 entities. Compiled with no leak, BSP2; the origins past 4096 that the compiler warns of are
    harmless on H9's engine (the asteroid has the same). hlbsp says 20 threads although -threads 6 is given: the fork's hlbsp
    does that for the asteroid too.
  - smak map-check --engine xash: fit for xash.
  - smak map-reach on the bsp: all 40 places a player goes to (bays, doors, checkpoints, the boss, the chest) reached on foot
    from the spawns, no place without a way back. Two 56-wide gaps by the bridge consoles are too narrow for large monsters only.
  - The signs and lamps against the walls: a copy of ../adv_space_asteroid/check-walls.mjs that also knows the ~dr_ signs; 22
    fixtures, none wrong.
  - Again after the roof, the sky and the boss's reach (2026-12-15): checkPlan clean, 502 brushes, 108 entities; no leak; map-check
    fit for xash; map-reach the same, and the gates' four leaves on the roof are out of reach on foot, as they should be.
  - Not yet in the game: landing through the gates and beaming down, how dark it feels with a flashlight, the fights' strength.
