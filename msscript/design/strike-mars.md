# The first strike: a Mars outpost (draft, 2026-12-06)

The owner's choices: set on Mars, a strike in the manner of the genre (a route through a few fights to a boss, a loot
chest at the end), the boss a mech, enemies re-skinned from existing models, the map made in the forge ported into SMAK.
Names here are working names: ours, never another game's.

## The place and the story

A Middle Sea Republic mining and research outpost in a Martian canyon has gone silent. Its security robots have turned on
the staff, the deep shafts have given up something that changed the miners, and a heavy work mech has been armed. The
players land, fight down through the outpost, and stop the mech in the excavation pit.

Look: red rock and dust outside, a pale sky; inside, industrial grey and yellow hazard paint, sodium lights, pipes,
pressure doors, hangars, a processing plant, rough tunnels, and the pit (open to the sky, ringed with gantries).
Textures from H9's and TS's WADs first; new ones only for what Mars needs (rock, dust), baked pixel paint.

## The route (about 15 to 20 minutes)

| # | Zone | What happens | Checkpoint |
|---|---|---|---|
| 1 | Landing pad and canyon | Arrival, a few robot grunts and drones on the way to the outpost gate | at the pad |
| 2 | Hangar (first arena) | The gate closes behind; two waves (grunts, crawler drones); the far door opens when cleared | at the gate |
| 3 | Corridors and mining tunnels | Patrols, mutants in the tunnels, a spider mech as a mini-boss in a cave | after the hangar |
| 4 | Processing plant (second arena) | Waves from three sides around the central machine; flying drones | after the tunnels |
| 5 | The pit (boss arena) | The mech, in phases; cover, gantries, a ring to circle | at the pit's edge |
| 6 | After the boss | The loot chest appears in the middle of the pit | |

## Enemies (re-skins of existing models; Classic's scripts adjusted for H9's fast combat)

| Classic monster | Becomes | Role |
|---|---|---|
| skeleton | robot grunt (security robot) | the common enemy, shoots |
| zombie | mutant (TS's XCCPmutant line) | slow, tough, melee |
| giant rat | crawler drone | small, fast, in groups |
| bat | flying drone | flies, harasses |
| spider | spider mech | mini-boss of the tunnels, spits (E1's projectile) |
| (new) | heavy work mech | the boss: phases of guns, then rockets, then drones called in |

## Systems the strike needs

Arenas that lock until a wave is cleared, waves spawned by the map, a boss health bar on the HUD, the end chest appearing
when the boss dies (better tier odds than a normal drop), a "strike complete" message and reward, checkpoints (done: F).

## Limits to measure first

GoldSrc's map size (normally a cube of 8192 units; check what H9's Xash allows) and its entity, face and clip limits. The
route winds back on itself to fit; if it cannot, two maps with a transition.
