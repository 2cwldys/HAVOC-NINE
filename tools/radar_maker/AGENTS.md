# Understanding a big stacked map, and making its radar

For an AI agent, and for anybody else who cannot simply walk through the map. It covers any GoldSrc or Xash3D map: version 30 `.bsp`, Xash's BSP2 (worlds larger than 8192 units), and `.map` sources
with less detail. No game has to run.

A big map is rarely flat. Hive City is three cities on top of each other, and one spot on its plan can have seven floors. Whoever looks at one picture from above, or at x and y alone,
mixes them up. **Always think in x, y and z, and always say which level you mean.**

All commands start in this folder, with Python 3.10+, numpy and Pillow: `python h9radar.py ...` (or `h9radar.exe` in the built program).

## Which command answers which question

| Question | Command | What to read |
|---|---|---|
| How is this map built? | `describe <map.bsp>` | LEVELS, then WHAT LIES OVER WHAT |
| What is at this spot, and what is above and below it? | `describe <map.bsp> --at x,y,z` | the spot's level, every floor there, the five nearest places |
| How do I get from here to there? | `describe <map.bsp>` | the level of both places under PLACES, then WAYS BETWEEN THEM |
| Where is the shop, the gate, the dock? | `describe <map.bsp>` | PLACES |
| My plugin has its own list of places | `describe <map.bsp> --places my.ini` | they join PLACES |
| I want to compute with it | `describe <map.bsp> --json` | see below |
| What does a level look like? | `make <map.bsp> --floors --out <folder>` | `<map>_level0.png`, `_level1.png` ... |
| What does all of it look like from above? | `make <map.bsp> --out <folder>` | `<map>_overview.png` |
| Make the radar for the game | `make <map.bsp> --install --floors` | the check list at the end |

Start with `describe`. It takes seconds, about 20 for a map as large as the hive. A picture of every level takes about a minute and a half there. Never open a `.bsp` as text.

## The ground rules of a GoldSrc map

- +x is east, +y is north, +z is up. All pictures have north at the top.
- 40 units are about a metre. A player is 72 high and 32 wide, steps up 18, jumps 45 (about 63 crouched).
- An entity's `origin` for a player is his middle: **36 above the floor**. In the output of `describe`, level heights are floors, and places have the origin as it stands in the map or in
  the settings. `--at` takes such an origin: the floor it finds is the first one under it.
- The compiled map knows where a player can be (the hull). The tool starts at the spawn points and follows the floor: steps, drops, jumps, ladders, lifts, teleports. What it calls a floor is a place
  somebody can really get to, not just any flat face.
- Angles: 0 looks east, 90 north, 180 west, 270 south.

## What a level is

A level is a set of floors that lead into one another and **do not lie over each other**. A street with its pavements, its ramps and the shops along it is one level, however hilly. The street
under it is another. So one spot (x, y) has at most one floor on each level, and "x, y, level" names a place without doubt.

A level is not "one storey of a house", and not a height. Two levels can overlap in height: a deep street in the west and a high cellar in the east. Do not sort places by z alone. Ask `--at`.

There are at most 8 levels, because each is a picture the game loads. A map with more storeys has a few near ones share a level; the tool chooses those that hurt least.

## Reading the output: Hive City

`python h9radar.py describe ../../H9XASH/ts/maps/h9_tsrp_hive.bsp` begins like this (shortened):

```text
LEVELS (0 the lowest; heights are the floor's)
  0  about z -3630  most of it -3960..-3208, ...
  1  about z -2651  most of it -3016..-2544, ...
  2  about z -2259  most of it -2472..-1904, ...
  3  about z -1260  most of it -1464..-956, ...
  4  about z -358   most of it -803..67, ...
  5  about z 654    most of it 506..1016, ...
  6  about z 1905   most of it 1217..2279, ...
  7  about z 3159   most of it 3101..3673, ...
WHAT LIES OVER WHAT
  level 4 over 41% of level 1, about 2262 higher
WAYS BETWEEN THEM
  1 and 2: ladders at 366 260 -2836 to 366 260 -2248; ...
  3 and 5: teleports at -54 -1033 -987 to -2732 -97 590; ...
ZONES
  Alexandria: z -9000..-1488, levels 0, 1, 2
  Paradise City: z -1488..411, levels 3, 4
  Xenon City: z 411..9000, levels 5, 6, 7
```

How to think about it:

1. **Find the big parts first.** The zones name them: three cities, each two or three levels thick. Without zones, look for groups of levels that are joined by stairs and ladders, and that only
   teleports or a lift join to the rest. Those are the map's separate worlds.
2. **Then the levels inside a part.** In Paradise City, level 3 is the lower street with the docking bays, level 4 the shops above it.
3. **Then the ways.** Between the cities the hive has only teleports. The way from the docks (level 3, Paradise City) to Guns n Stuff (level 5, Xenon City) goes through the pair at
   `-54 -1033 -987`, not up a stair. Within the city stairs, lifts and ladders do.
4. **Place things by level.** "The Snack Archive is at -362 790 -270, level 4" is useful. "At -362 790" is not: other floors lie over and under it.

A question such as "what is under the Pawn Prawn?" takes one command:

```text
python h9radar.py describe ../../H9XASH/ts/maps/h9_tsrp_hive.bsp --at -795,1900,-259
```

## Working on a stacked map

- **Putting something down** (an NPC, a spawn, an item): take x and y from a place you know, run `--at`, and use the height of the floor it names plus 36 (plus 1 to 5, so nothing sticks in the
  floor). "nobody can stand here" means a wall, the void, or a place that cannot be reached.
- **Distance:** two players 100 units apart in x and y can be 3000 apart in z. Compare all three, and the level, before you call something "near". The same goes for sounds, radars and triggers.
- **A height band is not a level.** A plugin that divides a map by z alone is right only where the parts do not overlap in height. The zones of the hive are such a case; its levels are not.
- **Several maps in one world:** a ship's inside or an instance often stands far out in the void. The tool leaves far-off parts out of the picture's square and says so ("left out a far-off part").
  `--all-parts` keeps them.

## The JSON

```text
map, title, file        extent {x, y, z}        entities {classname: how many}
levels [{level, z, z_most, z_all, x, y, floor}]        floor in million square units
over   [{level, over, share, gap}]                     share 0 to 1 of the lower level
ways   [{kind: walk|ladder|lift|teleport, name, from, to, at, ends}]      a walk has no name and no ends
places [{name, at, level, source}]                     level -1: nobody can stand there
zones                                                  boxes with a name and the levels in them
note                                                   only when something could not be told, and why
```

## Known traps

| What you see | Why | What to do |
|---|---|---|
| "no levels can be told" | a `.map` has no player hull; or no spawn point stands on a floor | compile it; check the spawn points |
| A room is missing | no way leads there: a door that only a plugin opens, a lift driven by a plugin, a room reached by a plugin's teleport | it is still in the map. Look at it with `make --roofs --zmax <height>` |
| A place is under "where nobody can stand" | its origin is in a wall, over a hole or in such a room | `--at` with nearby spots |
| Two storeys in one level's picture | more storeys than 8 levels | `--at` lists all floors there with their levels |
| "nothing in this map faces up" | the map is only sky, and its floor is a model loaded beside it | `info_h9_subbsp` is followed by itself (h9_tsrp_space is drawn from its ship). For anything else describe that `.bsp` |
| Grey or odd colours | the textures' WADs were not found | the log names them; `--wad` |
| A ladder seems to end in the air | a ladder's box begins above the lower floor and ends under the upper one | trust the two levels named, not the box's own z |

What the tool cannot know: which doors are locked, what a plugin moves, who may go where, what a texture is meant to be. Say so when an answer depends on it, and look in the game or in the
plugin's settings.

## Making the radar, and proving it

```text
python h9radar.py make ../../H9XASH/ts/maps/<map>.bsp --install --floors
```

That puts `<map>.spr`, `<map>.txt`, `<map>_l0.spr` ... and `<map>.lvl` into `gfx/overviews`. Each picture is about 1 MB at `--size 1024`; a small map is sharp enough with 512. Then check, in this order:

1. **The log:** the number of levels is plausible, "textures: n of n found", and what was left out is nothing anybody needs.
2. **Every `_level<n>.png`, with your own eyes.** Bright: that level's rooms, whole, with their doorways. Dim: what lies under. A room cut in two, or two streets drawn over each other, is a fault.
3. **A place you know:** take one from PLACES and find it in the picture of its level. The pixel is `px = size/2 + (x - cx) / edge * size/2`, `py = size/2 - (y - cy) / edge * size/2`, with `edge` and
   `centre` from the `.txt`.
4. **In the game:** `cl_h9_arp_radar_rotate 0`, `cl_showpos 1`, stand on a crossroads of each level. Take a stair: the picture changes once, a moment after you arrive.

Make all files again when the map's layout changes, and always ship them together.

## Changing the tool

| File | Job |
|---|---|
| `core/bspfile.py` | reads `.bsp` and `.map`: surfaces, textures, light, entities, the hull |
| `core/raster.py` | `reach_floors`: every floor a player gets to. `render`: the picture |
| `core/levels.py` | joins floors into levels; its first lines explain how. `encode`, `decode`: the `.lvl` file |
| `core/describe.py` | the map in words; `read_places` understands most settings files |
| `core/overview.py` | the square, the sprites, `--install` |
| `test_radar.py` | the tests, without a game: `python test_radar.py`. The class `Floors` has a small stacked map with a street, a cellar and a ladder |

- The game reads the `.lvl` in `reTS/cl_dll/h9_arpradar_calc.h` (`Levels`). Change the format in both places, and raise its version.
- After a change to `levels.py`, run the tests, then the hive, New Byzantium and the asteroid, and look at every level again: they fail in different ways (many storeys, wide roofs, a cave under a surface).
- No test starts a game or opens a window. Keep it so.
