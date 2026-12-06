# How co-op maps are built: a study for the next strike map (2026-12-06)

The owner played adv_mars, the first strike. He found it too spacious and too linear: a line of corridors that led to big
arenas with waves. The next map stays a Mars outpost, but it should be a tighter facility, built the way the good co-op
maps of a GoldSrc co-op game are built. This note measures six of those maps. It sets out the principles we should
adopt, target numbers for The Specialists, the msscript entities the style needs, and a first route sketch in the
forge's sheet terms.

**Nothing is copied.** No geometry, names or text from the studied maps go into our work. We study them only. The
studied maps' files were copied to `C:/tmp/SV/` and read there with SMAK's tools. Nothing was written in the game's
folder.

## The maps and why

All six are official maps that ship with the game. Every one is BSP version 30, and every SMAK tool read them without
complaint.

| Map | Kind | Why |
|---|---|---|
| svencoop1 | indoor facility | The game's own first map, and the template for its co-op style: two-button doors, waves from monstermakers, a respawn point that moves forward. Small and tight. |
| svencoop2 | indoor facility with an outdoor yard | The second classic map. It is a long winding chain of rooms with side rooms, many buttons and gates, and checkpoints that move. |
| uplink | facility, then an outdoor complex | A port of a well-liked single-player chapter. Tight corridors lead into a dense four-storey compound with eight respawn groups. The closest match to "tight facility". |
| osprey | small outdoor plus indoor | A short map built around one big courtyard fight with rooms before and after it. It shows the arena done well, and how it is fed. |
| infested | outdoor hub with buildings | A courtyard hub with buildings round it, up to 13 floors stacked, and objective messages ("destroy the security system", "secure the helipad"). The outdoor reference. |
| sc_robination_revised | large facility and caverns | A hub-and-spokes map with loops, kill counters and timed survival. It is the extreme case of spawned hordes. It is also the "robot" map. |

Pictures (all in `C:/tmp/SV/`):
- `compare-scale.png`: svencoop1, uplink, robination and adv_mars from above, at one scale. **Look at this one first.**
- `plan-<map>.png`: each map from above, with its entities marked.
- `storeys-uplink.png`: uplink's storeys.
- `views-uplink.png`: eye-level views in uplink.

The raw numbers are in `C:/tmp/SV/measure-every.txt` and `analysis.txt`. The scripts that produced them are
`analyze.mjs`, `tour.mjs` and `ms.mjs` in the same folder.

## How it was measured

- **Spaces:** `smak map-measure --every` (every floor a player fits on; the walk test alone reaches only the sealed start
  room of these maps). A place's *width* is the narrowest of eight lines through it, at eye height. *Headroom* is the
  distance from the floor to the solid above. *Sight* is the longest of 16 level lines. These figures include rooftops
  and floors that players never reach, so the open maps read a little wider than they play.
- **Encounters:** read from the entity lump (`map-entities --json`). A hostile monster is a `monster_*` that is not an
  ally, a corpse or a prop. A monstermaker or squadmaker counts for its `monstercount`. An endless maker counts for its
  `m_imaxlivechildren`.
  - An *encounter* is a group of spawns within 320 units of each other, or makers that share a name and lie within
    1200 units of each other.
  - *What fires it* comes from following the target chain back through relays, multi_managers and counters to the first
    thing a player does.
- **Spacing:** straight-line distance between encounter centres. *Route length* is a greedy tour through the encounter
  centres from the start. That is a lower bound; walked routes bend, so multiply by about 1.4.
- **Layout and loops:** read from the plan pictures by eye. These are not counted by a tool.

## What the maps measure

### Size and spaces

| | svencoop1 | svencoop2 | uplink | osprey | infested | robination | **adv_mars** |
|---|---|---|---|---|---|---|---|
| footprint (units) | 4000 x 5856 | 5696 x 7360 | 7840 x 4256 | 5344 x 3712 | 6304 x 6880 | 7744 x 8096 | **10720 x 9440** |
| floor (million sq units) | 3.3 | 6.2 | 16.2 | 8.8 | 30.2 | 18.1 | **20.0** |
| floor's share of footprint | 12% | 13% | 41% | 43% | 45% | 26% | 18% |
| floors stacked, most | 4 | 3 | 4 | 4 | 13 | 5 | **2** |
| width, median | 159 | 255 | 324 | 775 | 640 | 234 | **511** |
| width, quartiles | 127-287 | 179-383 | 189-633 | 348-1324 | 319-2054 | 139-468 | **390-740** |
| floor under 176 wide (corridors) | 53% | 25% | 23% | 11% | 8% | 33% | **4%** |
| floor 176-352 wide (rooms) | 27% | 44% | 30% | 14% | 20% | 31% | **16%** |
| floor 352+ wide (halls, outdoors) | 20% | 31% | 48% | 75% | 72% | 36% | **80%** |
| headroom, corridors (median) | 128 | 128 | 192 | 176 | 132 | 160 | **352** |
| headroom, rooms (median) | 184 | 144 | 414 | 512 | 1081 | 392 | **512** |
| sight, median | 623 | 768 | 1044 | 1448 | 3000 | 727 | **2065** |
| places that see past 700 | 36% | 62% | 75% | 87% | 91% | 53% | **100%** |

The indoor facility maps (svencoop1, svencoop2, robination) have a median width of 160 to 255 units. A quarter to a half
of their floor is corridor under 176 wide. Corridors are 128 to 160 high, and from half their places a player sees no
farther than about 620 to 770 units.

adv_mars is twice as wide at the median and four times as high in its corridors. Every one of its places sees past 700
units. That is the "too spacious" the owner felt, in numbers. Even the open maps (osprey, infested) have their wide floor
mostly outdoors. Their buildings are as tight as svencoop1's.

### Layout

Read from the plans:

- **svencoop1:** a short chain of tight rooms. One square loop of corridors in its east half. Hub rooms where three ways
  meet. A second respawn area that the route comes back past.
- **svencoop2:** a winding chain of rooms, with many short side rooms and dead ends that hold buttons and supplies. Few
  true loops. It feels interconnected because of its side doors and the trains between parts.
- **uplink:** a linear run of small rooms (most 256 to 512 across) into a compound where four storeys stack. The upper
  outdoor ring looks down on the compound. The route climbs through it and doubles back over itself.
- **osprey:** three or four rooms of 512 to 768 across, then one courtyard of about 1700 x 1900 for the big fight, then
  a building of small rooms. The courtyard is the one large space in the map.
- **infested:** a central courtyard hub, with every building opening onto it. Players cross the hub several times at
  different heights.
- **robination:** hub and spokes. The respawn hub sits in the middle and several loops of corridor run out and back. Its
  checkpoints keep moving out along the spokes.

The common thread is that **the route crosses or overlooks itself.** It comes back through a hub, runs over a place it
already crossed, or a door opens back to the start of a loop. Pure dead-end lines are short, at most two or three rooms.

### Encounters

| | svencoop1 | svencoop2 | uplink | osprey | infested | robination |
|---|---|---|---|---|---|---|
| hostile monsters in all | 68 | 74 | 95 | 42 | 121 | 325 |
| placed (in the map at start or named) | 19% | 35% | 58% | 62% | 16% | 1% |
| from makers | 81% | 65% | 42% | 38% | 84% | 99% |
| makers that are endless | 6 of 27 | 14 of 37 | 0 of 40 | 9 of 12 | 0 of 95 | 22 of 282 |
| encounters | 9 | 19 | 25 | 10 | 22 | 19 |
| monsters per encounter, median | 2 | 3 | 2 | 3 | 6 | 10 |
| per encounter, quartiles | 2-11 | 1-4 | 1-4 | 2-7 | 1-8 | 4-24 |
| singles / 2-4 / 5-9 / 10+ | 2/3/1/3 | 6/9/2/2 | 10/9/3/3 | 2/5/2/1 | 8/3/7/4 | 0/5/4/10 |
| nearest other encounter, median | 783 | 528 | 597 | 516 | 726 | 1029 |
| encounters per 1000 units of route (straight) | 0.76 | 1.04 | 1.04 | 1.11 | 0.82 | 0.60 |
| monsters per 1000 units of route | 5.8 | 4.0 | 4.0 | 4.7 | 4.5 | 10.2 |
| makers' delay (median s) / live at once (median) | 4 / 2 | 5 / 1 | 1 / 1 | 5 / 1 | 5 / 1 | 1 / 1 |

What these show:

- **Most fights are small.** In the good facility maps (svencoop2, uplink), half the encounters are one to four
  monsters. Only two or three per map are big set pieces of 10 to 20.
- **Fights come often.** Along the straight line there is about one encounter per 1000 units, which is one per 1300 to
  1500 units walked. The nearest other fight is typically 500 to 800 units away: the next room, or the one after.
- **Makers drip monsters.** They hold one or two monsters alive at a time and refill every 1 to 5 seconds. They rarely
  dump a whole group at once.
- **Placed and spawned monsters are mixed.** Placed monsters are a third to two thirds in the classic maps. Pure spawned
  hordes (robination) suit a survival map, not a strike.

### What fires encounters

Counted per monster (one encounter may have several sources):

| | svencoop1 | svencoop2 | uplink | infested | robination |
|---|---|---|---|---|---|
| walk-in trigger | 49 | 18 | 35 | 58 | 144 |
| button | 24 | 17 | 5 | 1 | 116 |
| door opened | 2 | 19 | - | - | - |
| breakable broken | 6 | - | 1 | 30 | 20 |
| a monster's death or a kill counter | 4 + 14 | 14 | 3 | 14 | 19 + many counter chains |
| present at map start | 6 | 14 | 36 | 11 | - |

The walk-in trigger is the workhorse. It is usually placed so that the fight comes from ahead or from the side, just as
the player passes a doorway. Next come **the player's own action**:
- pressing the button that the objective asked for brings the response wave;
- opening a door releases what was behind it;
- breaking a wall or vent wakes what is inside.

Kill counters and deaths chain fights. When this squad dies, the next comes, or a door opens.

### Objectives and gates

| | svencoop1 | svencoop2 | uplink | osprey | infested | robination |
|---|---|---|---|---|---|---|
| buttons | 19 | 21 | 31 | 14 | 19 | 13 |
| named doors (opened by events) | 32 | 78 | 52 | 12 | 18 | 29 |
| multisource (AND gates) | 8 | 12 | 17 | 0 | 0 | 3 |
| counters | 6 | 16 | 1 | 0 | 5 | 20 |
| breakables, named or firing something | 23 | 14 | 47 | 3 | 10 | 39 |
| on-screen objective texts | 9 | 18 | 6 | 3 | 8 | 94 |
| func_tank (mounted guns) | 2 | 1 | 7 | 0 | 0 | 0 |

How players are pulled forward:

- **Two-key doors.** A multisource opens a door only when two buttons have been pressed. In svencoop1 the first door
  needs two buttons, and so does a later section; svencoop2 has a two-button start. This splits the team or makes two
  players act together.
- **Locks until a fight is won.** A master keeps a button or a door dead until a relay, a counter or a death frees it.
  You cannot rush past the fight.
- **The objective's own action brings the fight.** A button that opens the way also fires the makers next to it.
- **Breakables as gates and shortcuts.** Grates, vents and glass are often wired to fire something when broken.
- **Short objective lines:** "destroy the security system", "secure the helipad", "kill the snipers on the roof",
  "get in the truck". Timed defence appears as a countdown of messages in robination. Of the six maps, only that one
  uses it as the spine of the map.
- **Mounted guns** (func_tank) are a reward and a defence spot in uplink.

### Checkpoints and respawn

The classic maps hold the starts in groups that switch on as the route advances (spawnflag 2, start off; the next group
is enabled by a trigger). The respawn point moves forward with the team.

| | groups of spawns | shape |
|---|---|---|
| svencoop1 | 2 | the second group enabled half-way |
| svencoop2 | 2 | -- |
| uplink | 8 | about one group per 3 encounters; plus 2 point_checkpoint |
| infested | 6 | plus 3 point_checkpoint |
| robination | 6 | -- |

Each group stands **just past a fight**, never inside one. It sits in a small safe room or behind a door, and it faces
the way on. A dead player is back in the action in 10 to 20 seconds of running.

### Supplies

| | svencoop1 | svencoop2 | uplink | osprey | infested | robination |
|---|---|---|---|---|---|---|
| supply items and chargers | 41 | 22 | 34 | 53 | 54 | 197 |
| per encounter | 6.8 | 2.4 | 2.4 | 26.5 | 6.0 | 16.4 |
| health items and chargers per encounter | 1.7 | 0.4 | 1.1 | 6.0 | 1.4 | 2.0 |
| median distance to the nearest hostile spawn | 330 | 211 | 259 | 1232 | 220 | 229 |
| within 512 of a spawn | 66% | 84% | 89% | 45% | 88% | 85% |

Supplies sit **at the fights**, mostly within 200 to 300 units of where the monsters come. They lie in the room's edge or
side room, usually just before the fight (to arm up) or in it (to fight for). Chargers (wall health and armour) sit at
checkpoints and hubs: 3 to 6 per map. Osprey is the exception: its fight is in the open courtyard and its supplies are
in the rooms round it, about 1200 away. In our mode the monsters' own drops and the wave-clear ammo (ammo.cpp) already
put supplies at the fight. A cache only needs to add what the drops cannot: health before a boss, and a reward for a
side room.

### Sightlines and cover

The facility maps see 600 to 800 units at the median. Fight rooms are broken by machinery, pillars, crates, half-walls
and second levels. Even the big rooms of uplink and svencoop1 are cut into lanes 128 to 384 wide by pillars and
partitions (see `plan-svencoop1.png`, the patterned rooms in the south and centre). Monsters come in from more than one
door, often one at floor level and one from above. The single big open space (osprey's courtyard) is the exception that
makes the set piece. It has cover blocks and buildings round it, and its monsters come from many sides, at many heights,
and in turns.

### Secrets

These maps have few secrets. svencoop1 and svencoop2 have one each: a hidden spot with a "secret area" message, reached
by a teleport or a breakable. The others have none. A secret here is a bonus room with supplies, behind a breakable or a
crawl. It is never a requirement.

### Lighting and landmarks

The maps lead by light more than by signs:
- the way on is the lit doorway (glow sprites and spot lights at doors: uplink has 85 lights, 78 spots and 48 glows);
- dark side rooms read as "optional";
- each area has its own colour (in `views-uplink.png`, the blue-grey corridors, the green-lit outdoor compound and the
  red tower light).

Landmarks are big, unique pieces seen from more than one place: a tower or a dish, a central machine, a courtyard that
the route crosses again and again. Infested's courtyard is crossed three times at different heights. That is the
strongest wayfinding in the set.

## Principles we should adopt

1. **Tight by default, open by exception.** Most of the floor is corridor and room, under 352 wide. There are one or
   two big spaces in the whole map, and each is a set piece.
2. **The route folds over itself.** It runs round a core, returns to a hub, overlooks a room it crossed (gantries,
   windows, grates), and opens shortcuts back toward the last checkpoint once a fight is won. Dead ends are short and pay
   off (a cache, a secret, a button).
3. **Many small fights, few big ones.**
   - Most encounters are 2 to 5 monsters, one room apart.
   - About every third encounter is larger (6 to 10).
   - A map has two set pieces (an arena or a defence) and its bosses.
4. **Fights come from where the player is not looking, but never pop in sight.** Spawn through doors, vents and over
   ledges, at the side or behind as players pass. Mix placed monsters (on guard, waking on sight) with spawned ones
   fired by triggers. SMAK's `map-spawns` SEEN check is the rule: a monster never appears in plain view.
5. **The objective's action is the trigger.** The button that opens the way brings the response; breaking the vent
   releases the crawlers; opening the door wakes the room.
6. **Co-op gates.** Two switches in two places opens the door. A lock holds until the fight is won. A timed hold makes
   players cover each other.
7. **Checkpoints move forward with the team.** Put one just past each set piece and about every 3 encounters, in a safe
   spot, facing the way on.
8. **Supplies at the fight, health before the boss.** Put the cache in the side room by the fight, or at the
   checkpoint.
9. **Light leads.** The way on is the lit door. Each zone has its own colour. Give the map one landmark seen from
   several places.

## What to avoid

- adv_mars's shape: one corridor into one huge room, then the same again. That means 80% of the floor wider than 352,
  rooms 512 high, and 100% of places seeing past 700. With TS's guns a long sightline is a shooting gallery: the robots
  die before they arrive.
- Arenas as the only kind of fight. Locking doors on every fight makes the map a sequence of waiting rooms.
- Endless makers without a stop. Robination's hordes are survival, not a strike.
- Monsters that pop in sight, and spawns on top of a checkpoint.
- Dead-end branches longer than two rooms with nothing in them.
- Supplies far from the fights (more than about 1000 units), except a deliberate cache.
- A respawn that puts the player behind a cleared arena's re-locked door, or a long empty run back.

## Target numbers for our map (TS units)

TS players run at sv_maxspeed 330, against the studied game's 270 (1.22 times as fast). They dive and jump, and every
weapon is a hitscan gun. So: corridors a little wider for dives and two abreast, rooms a little larger, sightlines kept
short so robots reach the players, and more encounters per minute.

| Measure | Studied facilities | **Target** |
|---|---|---|
| footprint | 4000-7800 a side | **3500 x 4500**, 2 to 3 storeys (it fits easily inside +/-8000) |
| walked floor | 3-6 M sq units (svencoop1, svencoop2) | **4-6 M** (adv_mars was 20 M) |
| corridor width | 96-160 | **128** (112 to 160; never under 96, the forge's own minimum is 64) |
| corridor height | 128-160 | **144** (128 to 176) |
| room size | 256-512 a side | **320-640** a side, **192-256** high |
| set-piece room | 768-1900 | **768-1024** a side, **320-384** high, broken by cover into lanes of 128-384 |
| boss space | -- | **1280 x 1536**, **512** high (below) |
| width, median, as map-measure reads it | 160-255 | **200-260** |
| floor under 176 / 176-352 / 352+ | 25-53% / 27-44% / 20-36% | **35% / 35% / 30%** |
| sight, median | 620-770 | **600-800**; nine tenths under 1400 |
| encounters | 0.6-1.1 per 1000 straight units | **1 per 800-1000 walked units** |
| monsters per encounter | median 2-3, quartiles 1-4 | **median 3-4**, quartiles 2-6 (for 2 to 4 players) |
| big encounters (6+) | 2 or 3 per map | **every third encounter**, plus 2 set pieces |
| encounters per minute | about 0.5-1 (estimated: 9 to 25 per map of 20 to 40 minutes) | **1.5-2** (about 22 to 28 encounters in a 15 to 18 minute strike) |
| spawned share | 40-80% | **50-60% spawned**, the rest placed |
| checkpoints | one group per 3 encounters | **one per 3 encounters**, plus one just before each boss |
| health or supply caches | 1-2 per encounter (items) | drops do most; **a cache every 3 to 4 encounters**, one before each boss |
| secrets | 0-1 | **1-2** (a vent or breakable side room) |

## The msscript entities this style needs

### What the current strike.cpp covers

- **Arena** (`func_ms_arena`, `info_ms_arena`): locks when a living player enters, runs waves, opens its exits and fires
  its `target` when cleared. Starting only when someone enters is right for a set piece.
- **Wave spot** (`info_ms_wave`): a monster script, count (at most 16), spread, delay and facing, but only as part of an
  arena's wave.
- **Boss** (`info_ms_boss`): starts on entry, shows a health bar, has doors and exits, a final flag, and a target fired
  on death.
- **End chest** (`info_ms_strike_chest`).
- **`Fire()`** already uses any game entity by targetname. So msscript can open a game door or start a game
  multi_manager when an arena is cleared or a boss dies (msscript to game works).
- **Placed monsters** already exist in pickups.cpp: any entity with `msscript_monster <script>` (optionally
  `msscript_respawn`) gets a monster that stands there from the map's start and wakes by its script's own AI. The
  monster-died hook (`g_pfnMSMonsterDied`) is there for kill counts.
- **Checkpoints** (`info_ms_checkpoint`, death.cpp): reached by radius. The player respawns there facing its angles.
- **Supplies:** kills drop ammo and health (ammo.cpp, difficulty.cpp), and a cleared wave gives ammo
  (`MSAmmo_WaveCleared`).

### What is missing

- **Nothing can start a spawn except a player entering an arena.** There is no trigger-fired spawn, no button or door or
  breakable as a trigger, and no chain from one fight to the next.
- **Game to msscript is one-way.** The strike's classes are plain `CPointEntity` points in reTS (`subs.cpp`). A game
  trigger or button that targets them does nothing, and the plugin cannot see a game entity being used.
- **No dormant placed monster.** One that is not there, or is asleep, until fired.
- **No objective message** fired by a name. No AND gate, no counter, no timed hold.
- **No supply cache** that a player opens.

### Proposal

#### Bridge (needed first): `info_ms_*` that a game entity can fire

- **Preferred:** in reTS `subs.cpp`, link the strike classes to a small `CMSSignal : CPointEntity` whose `Use` adds one to
  `pev->iuser4` and stores `gpGlobals->time` in `pev->fuser4`.
  - The plugin finds each of its entities' edicts by targetname once the map is up (as it finds doors) and polls those
    two fields in `MSStrike_Think`.
  - Then any trigger_once, trigger_multiple, func_button, func_breakable (`target`), func_door (`target`) or
    multi_manager of TS can fire an msscript entity in the usual way.
- **Fallback with no reTS change:** a `watch` key that names a game entity for the plugin to poll:
  - a trigger_once or breakable counts as fired when its edict is freed or turns `SOLID_NOT`;
  - a button or door counts as fired when it has moved from where it started (the plugin already reads doors this way).
  - It works, but it is slower to write maps with.
- **Inside msscript:** `Fire(name)` also signals msscript's own entities with that targetname. An arena's `target` or a
  boss's `target` can then start a spawn, an objective or a checkpoint.

#### Every new entity shares these keys

- `targetname`;
- `when`: one of `enter` (a living player within `radius` and `height`: the plugin's own zone test, no game trigger
  needed), `fired` (by name, from the game or from msscript), `start` (at the strike's start), or `seen` (a player has a
  clear line to the spot);
- `target`: fired when the entity is done.

#### `info_ms_spawn`: a trigger-fired encounter (the workhorse)

Keys:

| Key | Meaning |
|---|---|
| `monster`, `count`, `spread`, `delay`, `angles` | as an `info_ms_wave` |
| `when`, `radius`, `height` | as above |
| `maxlive` | at most this many of its monsters alive at once. It refills, as a maker holds 1 or 2 alive. |
| `interval` | seconds between refills (default 2) |
| `total` | how many in all before it stops (default `count`). It "repeats until N killed". |
| `until` | a name that stops it early: a timed hold's end, an objective done |
| `hidden` | 1 (the default): a monster comes only where no living player has a clear line to its spot. The plugin traces from each player's eyes and waits or tries the next spot. This is `map-spawns` SEEN made into a rule of the game. |
| `target` | fired when `total` are dead (a kill counter) |

Rules:
- A wipe does **not** bring back what was killed, the way the studied game's makers work: progress is kept.
- A strike reset (`ST_EMPTY_RESET`) refills everything.

#### `info_ms_monster`: a placed monster

Today's `msscript_monster` keys, plus:
- `wake`: `sight` (the default, today's behaviour), or `fired` (not there until fired, or there but holding still: the
  ambush behind a door);
- `when`, `targetname`;
- `target`: fired on its death (chains, "kill the snipers").

The strike should own these monsters so that a strike reset brings them back. It should also spawn them only when a
player comes within about 1500 units, to spare the AI's cost on a map of 60 or more monsters.

#### `info_ms_objective`: an objective line and an AND gate

Keys:

| Key | Meaning |
|---|---|
| `message` | the line shown when it starts, centre print to all members (`Say`) |
| `when` | when it starts |
| `need` | how many fires before it completes (default 1). 2 is the two-switch door. |
| `done` | the line shown when it completes |
| `target` | fired when it completes (a game door, a spawn, the next objective) |
| `step` | its number, for a later HUD list |

#### `info_ms_hold`: a timed defence

Keys:

| Key | Meaning |
|---|---|
| zone | `radius` and `height`, or a brush `func_ms_hold` |
| `seconds` | how long to hold |
| `when` | usually `fired`, by the console's button |
| `doors` | closed during the hold |
| `message` | the countdown at 30, 10 and 5 seconds |
| `target` | fired at the end |

Rules:
- Its spawns are `info_ms_spawn` entities with `when fired` and `until` set to this hold's name.
- If no living player stays inside for `ST_WIPE_GRACE` seconds, it fails and resets to idle, as an arena does.

#### `info_ms_cache`: a supply cache

Keys:

| Key | Meaning |
|---|---|
| `when` | `start` (the default), or `fired` (opens after a fight) |
| `ammo` | `1` (each player's guns topped up, through ammo.cpp's per-class shares) |
| `health` | an amount, or an item script such as `health_apple` |
| `uses` | `player` (once per player, the default) or a number |

It is opened with USE, as the end chest is, and uses the same chest model or a crate.

#### Changes to existing entities

- **`info_ms_checkpoint`:** add `when fired`, so a checkpoint switches on when an arena is cleared and not before. This
  stops players skipping ahead to it.
- **Arenas and bosses:** add `when` (`enter`, the default, or `fired`), so a button can start a lockdown.

### What must change in strike.cpp (not edited here)

1. **`ReadMap`:** read the new classes and keys: `when`, `watch`, `maxlive`, `interval`, `total`, `until`, `hidden`,
   `need`, `seconds`, `wake`, `ammo`, `uses`. Keep them in new tables beside `s_Spots` and `s_Arenas`.
2. **A name bus:**
   - `Signal(name)` steps every msscript entity of that name.
   - `Fire()` calls `Signal()` as well as using game entities.
   - `MSStrike_Think` polls the bridge (`iuser4` counts, or the watched edicts) and calls `Signal()` for any change.
3. **Live monsters:** each entry in `s_Live` carries its owner (a spawn's index or an arena's), so that `maxlive`,
   `total` and kill targets can be counted. The monster-died hook steps the owner's kill count. `ST_LIVE` (128) is enough
   for 4 to 6 live at a time per encounter.
4. **A spawn's think:**
   - when `when` is met, run;
   - while alive is under `maxlive` and the refill time has come, spawn one at a spot no player sees (`UTIL_TraceLine` from
     each member's eyes, as `SpawnAt` already traces walls);
   - stop at `total` or `until`;
   - fire `target` when all are dead.
5. **Placed monsters:** move the ownership of `msscript_monster` from pickups.cpp into the strike, or have the strike
   register them, so that `ResetAll` brings them back and `wake fired` can hold them. Add the lazy spawn by distance.
6. **Holds and objectives:** a small state machine each (idle, running, done or failed), reusing `AnyoneIn`, `Say`,
   `DoorsThink` and `ArenaReset`'s pattern.
7. **Caches:** reuse the chest's USE detection (`s_UseWasDown`, `ST_CHEST_REACH`). Give the ammo through a new
   `MSAmmo_Topup(player)` in ammo.cpp.
8. **`ResetAll`:** reset spawns, holds, objectives, caches and owned placed monsters.
9. **Limits:**
   - `ST_WAVESPOTS` 128 is fine;
   - add `ST_SPAWNS` about 96, `ST_OBJECTIVES` 32 and `ST_HOLDS` 4;
   - `ST_DOORS` 32 may be tight with many gates: make it 64.
10. **reTS** (for the preferred bridge): link `info_ms_spawn`, `info_ms_monster`, `info_ms_objective`, `info_ms_hold`,
    `info_ms_cache`, the existing `info_ms_arena`, `info_ms_boss` and `info_ms_checkpoint` to `CMSSignal`. Add them to
    `ts_fgd.fgd`.

## A first route sketch: the Mars facility (working name "relay station")

A pressurised research and relay station built into a crater wall. It is three levels: dock and ring (level 0, z 0),
the lower works (level -1, z -224) and the upper gantries (level +1, z +256). Every zone is lit in its own colour. The
landmark is the **core**: a tall machine shaft in the middle that the route sees from all three levels. Footprint about
3500 x 4500.

### Zones

| # | Zone | Size (TS units) | Light | Role |
|---|---|---|---|---|
| Z1 | Dock and airlock | dock 640 x 448 x 256; airlock corridor 128 wide, 320 long | cold white | start, CP0, first small fight |
| Z2 | Security ring | a square ring corridor 128 wide x 144 high round the core, about 1280 a side. Side rooms: barracks 384 x 384, armoury 320 x 256, med bay 320 x 320, two breaker rooms 256 x 256 at opposite corners | sodium | the first loop: two ways round, the two-switch objective |
| Z3 | Core hall | 896 x 896, 384 high; a catwalk ring at +192 round the core shaft (shaft 256 x 256) | alarm red when it locks | set piece 1 (arena); opens the lift down and a shortcut back into the ring |
| Z4 | Lower works | two parallel service tunnels 112-128 wide x 128-144 high, 1600 long, three cross-passages; a pump room 512 x 384; a flooded sump side room | dim amber, dark side rooms | the second loop; mutants and crawlers; a vent secret |
| Z5 | Lab and cistern | lab 640 x 512 x 224 with glass partitions and benches; cistern 896 x 768 x 320 with 6 pillars of 128 | cold blue-green | mini-boss (spider mech) in the cistern; CP2 before it |
| Z6 | Upper gantries and control | gantry walk at +256 over the lab (grated floor: the players see the lab they crossed); control room 512 x 384 x 192 overlooking the pit | sodium, then white | the vertical loop; set piece 2 (timed hold) |
| Z7 | The pit | 1280 x 1536, 512 high, open to the sky through a broken dome | pale Martian daylight and red rock | Excavator boss, end chest |

### Main path and loops

```
Z1 dock -> airlock -> Z2 ring (either way round) -> both breaker rooms -> Z3 core (arena) -> lift down
-> Z4 tunnels (either tunnel) -> pump room -> Z5 lab -> cistern (mini-boss) -> stair up
-> Z6 gantries over the lab -> control room (hold) -> Z7 pit (boss) -> chest
```

Loops in the sheet's `loops` terms:
- **L1:** the ring: `ring_n, ring_e, ring_s, ring_w, ring_n`.
- **L2:** the lower tunnels: `tunnel_a, cross_2, tunnel_b, cross_1, tunnel_a`.
- **L3, the vertical loop:** `lab, cistern, stair_up, gantry, lab`. The gantry has a drop-down ladder back into the lab.
- **Shortcuts** (`shortcut`): the core's east door into the ring (opens when A1 is cleared); the gantry's ladder down to
  the lab (from CP3 back to CP2's area); the pit's side door to the lower tunnels (from CP4, one way, opens when the
  boss dies, for stragglers).

### Encounters and what fires each

R = robot grunt (`monsters/skeleton`), M = mutant (`monsters/zombie`), C = crawler drone (`monsters/giantrat`),
F = flying drone (`monsters/bat`). P means placed; S means spawned (`info_ms_spawn`).

| # | Where | Monsters | P/S | Fired by |
|---|---|---|---|---|
| E1 | airlock, far end | 3 C | P | sight |
| E2 | ring north | 2 R on guard | P | sight |
| E3 | ring east | 3 C from a wall vent, behind the players | S, `maxlive 3` | `enter` at the ring's corner |
| E4 | barracks (side room) | 3 R, asleep | P, `wake fired` | its door opened (bridge, from the func_door's `target`) |
| E5a | breaker room west | 3 R through the far door | S | breaker button W pressed |
| E5b | breaker room east | 2 R + 2 C | S | breaker button E pressed |
| E6 | ring south, on the way back | 4 C | S, `hidden` | objective O1 complete (both breakers) |
| A1 | core hall (set piece 1) | wave 1: 3 R + 3 C; wave 2: 4 F from the shaft + 2 R on the catwalk; wave 3: 2 M + 3 R | arena | `enter` (today's arena) |
| E7 | lift foot | 2 M | P | sight |
| E8 | tunnel A | 4 C in two bursts | S, `maxlive 2`, `total 4` | `enter` |
| E9 | tunnel B | 3 M asleep in alcoves | P, `wake fired` | `enter` mid-tunnel (either way round, the loop meets them) |
| E10 | cross-passage 2 | 2 R | P | sight |
| E11 | pump room | 3 R + 3 C from two doors | S | the pump-room door's button (opens the way on) |
| E12 | sump (side room, optional) | 4 M | P | sight; cache behind them |
| E13 | lab | 2 R + 2 F | S, `hidden` | `enter` at the lab's door |
| E14 | lab, the glass breaks | 4 C | S | a breakable partition (the bridge) when shot, or `enter` |
| B1 | cistern (mini-boss) | spider mech, plus 3 C at half health (the script calls them) | boss, `final 0` | `enter` (today's boss) |
| E15 | stair up | 2 R | P | sight |
| E16 | gantry over the lab | 3 F + 2 R on the far gantry | S | `enter` at the gantry's start |
| H1 | control room (set piece 2) | 60 s hold. R from two doors, `maxlive 4`, every 3 s; C `maxlive 3` from a vent; F 2 at 30 s | hold, with spawns `until hold_ctrl` | the console button (objective O3) |
| E17 | pit edge | 3 R | P | sight |
| B2 | the pit | the Excavator, phase 3 calls 3 F (its script) | boss, `final 1` | `enter` |

That is 18 encounters (E5a and E5b counted apart), 2 set pieces and 2 bosses: 22 fights in a 15 to 18 minute strike,
about 1.2 to 1.5 a minute. If the first playtest reads slow, add 3 to 5 small spawned encounters in the ring and the
tunnels.

The 18 encounters hold 61 monsters: 24 placed and 37 spawned (61% spawned). The arena adds 17 and the hold about 20, so
the strike has about 100 monsters besides its bosses.

### Objectives

- **O1**, "Restore power to the core: throw both breakers" (`info_ms_objective`, `need 2`).
  - Fired: when the players enter the ring.
  - Completes: opens the core's door (a game func_door) and fires E6.
  - The two breakers are on opposite sides of the ring, so the team splits or walks the loop.
- **O2**, "Get down to the lower works" (fired by A1's `target`). It opens the lift and the shortcut.
- **O3**, "Open the pit gate: hold the control room" (fired by B1's `target`; the button starts H1). H1's `target` opens
  the pit gate and switches CP4 on.
- **O4**, "Stop the Excavator" (fired by `enter` at the pit's edge).

### Checkpoints

Every checkpoint needs a heading once the forge can write one.

| | Where | When |
|---|---|---|
| CP0 | the dock | start |
| CP1 | the ring, at the core's east door | `when fired` by A1 cleared |
| CP2 | the lab's south door, before the cistern | `enter` |
| CP3 | the gantry top | `when fired` by B1 dead |
| CP4 | the pit's edge, behind the gate | `when fired` by H1 done |

### The mini-boss space: the cistern

- 896 x 768, 320 high, six pillars of 128 square.
- The spider mech's body is not specified here. The bosses' doorways must pass it; `goldsrc.bodies` checks that.
- Two exits: the way on (opened when it dies) and back to the lab.

### The final space: the pit

The Excavator is about 72 wide and 200 tall, and charges.

- **Floor:** 1280 x 1536.
  - The boss stands at the north third.
  - The players come in at the south through a 160 wide gate.
- **Height:** 512 at the least. The boss is 200 tall plus room over it for flying drones. The broken dome is open to the
  sky above 448.
- **Charge lanes:** at least 768 long, so a charge is seen coming and side-stepped. The lanes run between four heavy
  machine blocks, 192 x 192 x 160 each, set at about a third and two thirds of the width. A charge into a block stops the
  boss: that is the cover and the counterplay.
- **Ring gantry:** at +192 along the east and west walls, 128 wide.
  - Two stairs of riser 16; the parapet is wanted, since the drop is over 36.
  - The gantry lets players shoot down and escape a charge. The boss cannot climb it. Drones contest it.
- **Doors:** every way the boss can reach is at least 96 wide and 224 high. The forge's `door_size` holds the boss body
  `[72, 200]` to this through `goldsrc.bodies`.
- **Supplies:** two side alcoves on the south wall (cache C3: health and ammo), out of the charge lanes.
- **Sight:** 1500 across. Cut by the blocks, it is well under adv_mars's open pit.
- **End chest:** at the centre, where the boss falls (`goldsrc.bosses[].chest`).
- **After the boss:** the pit's side door opens back to the lower tunnels (the exit and stragglers' route).

### Caches and secrets

| | Where | What |
|---|---|---|
| C1 | armoury, ring | ammo; `start` |
| C2 | sump, behind E12 | health and ammo; the risky side room |
| C3 | pit alcoves | `when fired` by H1 done |
| Secret | a crawl vent (48 high) from tunnel A's dead end to a hidden store over the pump room | a better roll, through an `info_ms_cache` or chest. Its grate is a breakable. |

## What the forge's sheet format lacks for this style

Known gaps, confirmed:

- **Checkpoints export with angles 0 0 0.** `goldsrc.checkpoints` has no `heading`; figures, waves and bosses do. A
  checkpoint must face the way on.
- **Light moods have no per-room energy.** A room's `mood` colours its lights, but brightness is the sheet's. We need
  dark side rooms and lit ways on.
- **`light.fill` hangs fixtures at catwalk height** in tall rooms. They need a `y` or a "ceiling only" rule.

New gaps this study adds:

1. **No triggers or wiring.** There is no trigger volume, no named event, no "what fires what". The sheet cannot say
   that entering a spot, opening a door or breaking a wall fires a spawn. It needs a `goldsrc.triggers[]`: `room`,
   `box` or `x`/`z`/`radius`, `name`, `target`, `once`.
2. **No buttons or consoles as entities.** The kit's `console` prop is only a brush. It needs `goldsrc.buttons[]`:
   `room`, `side`, `at`, `name`, `target`, `locked_by` (a master). Each is written as a func_button on the console's
   face.
3. **No keycard or locked-door logic.** Gates open only through arenas' doors and exits or a boss. There is no
   "opens when X", no AND of two buttons, no counter. A gate needs `opened_by` (a name) and `need` (how many).
4. **Encounters other than arenas, waves and bosses.** `fight` and `fights.enemies` place monsters at the start
   (`info_target` with `msscript_monster`), with no `wake`, no `when`, no `total` or `maxlive`, and no `hidden` spawn
   spots. The sheet needs `goldsrc.spawns[]` and a `wake` key on placed fights, to match the proposed entities.
5. **No objectives, holds or caches** (`goldsrc.objectives[]`, `holds[]`, `caches[]`), and no `when` for checkpoints.
6. **Vertical loops and overlooks are awkward.**
   - Rooms stack by `y0`, but a room over another, seen through a grated floor, has no shape.
   - A catwalk is a prop on one wall: there is no ring gantry, no gantry room crossing a room below, and no floor of
     `grating` that sees through.
   - `loops` and `shortcut` are checked on the plan's graph, but a ladder or a drop as a one-way link is not a door
     type the loop check knows (only `trapdoor`).
7. **Breakables:** the door types `broken` and `collapsed` are fixed. There is no breakable wall, vent grate or glass
   partition (func_breakable with a `target`), and no crawl vent.
8. **Lifts:** no lift or elevator (func_plat or func_door moving down) between levels. The core's lift needs one.
9. **Wayfinding:**
   - no glow sprite or spot light at a door ("the lit way on");
   - no per-zone colour beyond `mood`;
   - no landmark pieces (a tall machine shaft through three levels is a `tank`, one room high).
10. **Measures to target:** the forge checks minimums (door 48, corridor 64, headroom 80), not a style. A `style` block
    should warn against the targets above. These are a median width of 200 to 260, at least 30% corridor, sight under
    800 at the median, and no more than two rooms wider than 768. `smak map-measure` already gives every one of these on
    the compiled map, so the forge's compare could call it.
11. **Boss space shape:** no check that a charge lane is at least 768 long and that cover blocks are tall enough to stop a
    charge. Today `door_size` holds only the doors to `goldsrc.bodies`.
