# msscript

msscript is HAVOC 9's adventure mode. It is a Metamod plugin that runs Master Sword Classic's script engine and its
systems inside The Specialists: Classic's own interpreter code (GPLv3), so scripts written for Master Sword run as they
do there. TS itself is not changed. H9's client (reTS) draws the adventure's screens and HUD.

How to change or add monsters, abilities, items, dialog and quests: [docs/MSSCRIPT.txt](../docs/MSSCRIPT.txt).
Every monster and its numbers: [docs/MSSCRIPT_MONSTERS.txt](../docs/MSSCRIPT_MONSTERS.txt).

## Where it plays

The map's name decides while the cvar `msscript_mode` is `auto`, its default. A game mode may set it to `adventure`, `rp`,
`survival` or `off` before the map loads.

- **adv_ maps: the adventure.** A loot shooter in the manner of Destiny and Diablo. A player picks or makes a character
  on the character screen, and plays with guns, a recharging shield and a grenade. With `msscript_classes 1` (default 0)
  it has a class (Heavy, Recon or Engineer), with a class ability and a super. Monsters run Classic's scripts, tuned for H9's fast fights. Strikes lock arenas, send waves,
  end in a boss with a health bar and a chest of rolled gear (Worn to Singular, with perks). Kills drop health and
  special or heavy ammo. A death costs nothing: the player comes back at the last checkpoint. The map's music follows the
  fight. adv_mars is the first strike: a relay station on Mars, with a spider mech and the Excavator at the end.
- **rp_ and tsrp_ maps (Apollo RP): characters and mutants.** The character, on TS's own rules (its class and abilities
  with `msscript_classes 1`), and mutants in the dark corners (`msscript_mutants`). Apollo RP's inventory window keeps working as before.
- **Any other map: mutants only.** They turn up now and then and fight both sides. With `msscript_mutants 0`,
  `msscript_mutants_all 0` or `msscript_mode off` the plugin loads and does nothing there.

ts_matchmode leaves adv_ maps' weapon rules to the adventure.

## Layout

| Folder | What |
|---|---|
| `src/core/` | Classic's interpreter (`shared/MS` and a few server files), copied. Every change is fenced `#ifndef MSSCRIPT // msscript: <why>` ... `#else` ... `#endif` so the files still read line for line against Classic's. |
| `src/compat/` | Classic's headers the core includes, and `msworld.h`: stand-ins for Classic's monster, player and item classes, with only the members the interpreter uses. |
| `src/host/` | What the plugin and the harness share: the entity table (`host.cpp`), Classic's helpers copied by `tools/extract.mjs` (`util_classic.cpp`, `entity_classic.cpp`), the stand-ins' methods (`msworld.cpp`), and client scripts run on the server (`clientscripts.cpp`). |
| `src/character/` | The character: Classic's stats, skills and titles, H9's classes, rolled gear and shields. |
| `src/monsters/` | Classic's monster code. |
| `src/plugin/` | The Metamod glue and the adventure's systems: the character screen, spawn gate, inventory window, abilities, strikes, ammo, death rules, difficulty, music, the event log. |
| `src/harness/` | A fake engine for tests, with no game. |
| `scripts/` | Our scripts: H9's monsters, items, player and chests, and the Master Sword scripts we changed for H9 (see "Licences"). Searched first. |
| `scripts-classic/` | Master Sword Classic's own scripts, unchanged: only those ours include or name. They sit in their own folder so they can be dropped as a whole (`scripts-classic/README.txt`). |
| `models/` | The builders of the adventure's models (item models, the Mars outpost's monsters, the boss), made with SMAK. `models/monsters/robot_grunt_src/` holds the robot grunt's input model (`ORIGIN.txt`). `models/NOTICE.txt` says where each comes from. |
| `icons/` | The item pictures for the inventory window, and the script that makes them. |
| `sounds/` | The shield's and the critical hit's synthesized sounds (`make_sounds.mjs`), and `replacements/`: our synthesized stand-ins, with the same names, for the Half-Life sounds and the sprite (`xflare1.spr`) that Classic's scripts name and H9's own valve folder lacks (`make_replacements.mjs`). The package ships no file of Valve's. |
| `maps/` | The sheets and builds of adv_mars (`strike_mars/`) and the test maps, made with SMAK's forge. |
| `test/` | The language test (`lang.mjs`, its scripts in `test/scripts/`, Classic's output), the elements test, and `test/cfg/`: dedicated-server fixtures that fire a strike's entities and print its status (`test/cfg/README.txt`). |
| `tools/` | The extract, fence and package tools. |
| `paths.mjs` | Where the tools look for what is not in this folder (below). |
| `design/` | Design notes and research. |

## How it works in TS

- An edict's private data is TS's object. The interpreter's objects (a stand-in for each TS player, its own
  sprites, the monsters) are kept in its own table; `GET_PRIVATE` reads that table.
- MSC's own network messages are never sent: an unknown message disconnects a TS client. The adventure's own messages
  (MSChar, MSInv, MSAbil, MSBoss, MSShield, MSLog, MSSlots) go only to a client that says it reads them (below).
- Client scripts (`clientevent new ...`) run on the server, as the client would run them. `cleffect light` becomes a
  `TE_DLIGHT`; `cleffect tempent sprite` becomes a short-lived sprite entity (`msscript_sprite`) with the same
  sprite, colour, scale, render mode, animation, velocity and gravity. Other `cleffect`s are reported once each.
- Classic's message boxes become console text. `precache` also precaches sounds (a TS client plays only those).
- Scripts load from `ts/msscript/scripts/<name>.script`, then the pack `ts/msscript/sc.dll`.
- A map places the adventure with its own entities (in `ts_fgd.fgd`): `info_ms_charselect`, `info_ms_checkpoint`,
  the strike's arenas, waves, boss and chest, and the encounters (spawns, placed monsters, objectives, holds, caches).
  reTS links them as plain points, and as signals a map's triggers can fire.

## Build and test

Commands run from this folder. `paths.mjs` says where the tools look for SMAK, Half-Life with Master Sword Classic,
the game, the map compilers and the heavy-job lock. Each value comes from the environment variable of the same name,
then `paths.local.json` (a machine's own folders, git-ignored), then the default. `node paths.mjs` prints them all.

SMAK is the repository's submodule: `git submodule update --init SMAK` once.

The scripts are read from `scripts/`, then `scripts-classic/`; a folder named in `MSSCRIPT_SCRIPT_DIRS` is searched
before both (a working copy of a script being changed, or a checkout of Classic's scripts if `scripts-classic/` is
dropped).

The plugin builds for 32-bit Windows only, for now (`src/plugin/tsgame.cpp` hooks TS's functions as the Windows ts.dll
lays them out). It needs LLVM (clang-cl, lld-link), Visual Studio's x86 C++ libraries and the Windows SDK.

```
node build.mjs harness       # build/msharness.exe
node test/lang.mjs           # Classic's language test: 70 of 72 lines as Classic, 2 wait for dodamage
node test/elements.mjs       # the damage elements
node test/hitmath.mjs        # the skill's part of a hit, critical hits and the hit log's sentences (msscript_crit test on a server)
node build.mjs plugin        # build/msscript_mm.dll
node tools/package.mjs <ts folder> --plugins-ini   # install into a game's ts/ (a test copy)
```

`tools/package.mjs` adds files only and lists every one it added in `<ts folder>/msscript/installed.txt`, so they can be
taken out again exactly. `--plugins-ini` adds the plugin to `addons/metamod/plugins.ini`.

The harness also runs a player event: `build/msharness.exe --player-event 1 h9_levelup 5 --dir scripts`.

The assets are rebuilt with their own scripts:

```
node models/build.mjs                    # the item models
node models/monsters/build.mjs           # the Mars outpost's monsters
node models/monsters/boss_mech/build.mjs # the boss
node icons/make_icons.mjs                # the inventory pictures
node sounds/make_sounds.mjs              # the shield's sounds and the crit's
node sounds/make_replacements.mjs        # the stand-ins for Half-Life's sounds and sprite
sh maps/strike_mars/build.sh <out folder>   # adv_mars, under the heavy-job lock
```

adv_mars is built by SMAK's forge (`packs/forge`, found through `SMAK_FORGE`), which is not yet committed to SMAK.
Until it is, the map ships prebuilt as a BSP and its sheet and build here are its source.

The strike fixtures in `test/cfg/` run on a dedicated server of a test copy, for example
`"HAVOC 9.exe" -dedicated -game ts -port 27015 +map adv_mars +exec g3d_relay.cfg`, and print the strike's lines.

The client side is reTS's `client.dll` (`reTS/cl_dll/ms/`); its tests are the `*_test` targets in
`reTS/cl_dll/CMakeLists.txt`. A heavy job (a build, a deploy to a test copy, a map compile, a test server) takes the
heavy-job lock first (CLAUDE.md).

## Server commands

- `msscript_levelup <player index|all> [<level>]`: the level-up effect (from AMXX: `server_cmd("msscript_levelup %d %d", id, level)`)
- `msscript_event <player index|all> <event> [params...]`: calls an event on a player's scripts
- `msscript_status`: players, client scripts, sprites
- `msscript_loot <player index|all> [tier] [item]`: drops rolled gear at the player's feet (tier 0-4 or worn..singular; design/rolled-gear.md)
- `msscript_strike`, `msscript_ammo`, `msscript_shield`, `msscript_element`, `msscript_difficulty`: the strike, the ammo
  economy, the shields, the damage elements and the difficulty. Each has a `status` and most a `test`.

`docs/COMMANDS.txt` has every command and cvar with its arguments.
`docs/IMPLANTS.txt` is the players' page on implants.

## The client's keys

H9's client tells the server what it can draw with userinfo keys; the server sends a message only to a client that set
its key, because an unknown message drops a TS client. A client without them (an older build) plays with text instead.

| Key | What the client draws |
|---|---|
| `_mschar` | the character screen (MSChar): up to eight characters as figures, Create New, Delete |
| `_msinv` | the adventure's additions to H9's inventory window (MSInv): tiers, ratings, perks, worn and wielded marks |
| `_msabil` | the ability meters (MSAbil); `cl_ms_abilitybinds` remembers that the default keys J, L and N were given once |
| `_msboss` | a strike boss's health bar (MSBoss) |
| `_msshield` | the shield bar over the health, with its sounds and flashes (MSShield) |
| `_mslog` | the event log at the bottom left (MSLog) |
| `_msobj` | the objectives panel of an adventure (MSObj); `cl_ms_objectives` sets how it shows |
| `_msslots` | keys 1 to 4 as the character's primary, special, heavy and melee slots (MSSlots) |

## Licences, in short

- msscript's code is GPLv3 (`LICENSE-GPLV3.txt`). Its interpreter, character and monster code is copied from Master
  Sword Classic's source as BerntA published it (GPLv3). That tree also carries some of Valve's Half-Life SDK files
  under their own headers.
- Master Sword's scripts come from MSRevive's MSCScripts, which has no licence yet. MSRevive has been asked for one.
  Classic's unchanged ones (`scripts-classic/`) and our edits of them (in `scripts/`) are included at the H9
  maintainers' discretion until MSRevive answers.
- The stand-ins in `sounds/replacements/` are synthesized here (GPLv3); no Half-Life file is shipped.
- The monster re-skins are of Master Sword Classic's models (MSRevive/assets, GPLv3). The robot grunt uses the TS merc
  model's skeleton and animations, whose readme asks for permission first; that is an open question.
- The client code in `reTS/cl_dll/ms/` is under the Half-Life SDK licence, as the rest of reTS, and holds no GPLv3 code.

LICENSE.md at the repository's root has the full table, and `CREDITS.md` says who made what.
