<p align="center">
  <img src="mainmenu_2.png" alt="HAVOC NINE" width="100%">
</p>

<h1 align="center">HAVOC 9</h1>

<p align="center">
  <b>A fan-based, open-sourced community extension for <i>The Specialists 3.0</i></b><br>
  Objective-based, mapped, progressive siege and team elimination, themed in the Havoc Nine universe.
</p>

<p align="center">
  <a href="https://havoc9.org/patchnotes/"><img alt="The H9XASH version that is out now" src="https://img.shields.io/badge/dynamic/regex?url=https%3A%2F%2Fhavoc9.org%2Fdownloads%2Frelease.json&amp;search=%22build%22%3A%22%28%5B%5E%22%5D%2B%29%22%28%3F%3A.%2A%22patch%22%3A%22%28%5B%5E%22%5D%2B%29%22%29%3F&amp;replace=%241%242&amp;label=H9XASH&amp;color=8a2be2&amp;style=flat-square"></a>
  <a href="https://github.com/2cwldys/HAVOC-NINE/actions/workflows/ci.yml"><img alt="Checks on the main branch" src="https://img.shields.io/github/actions/workflow/status/2cwldys/HAVOC-NINE/ci.yml?branch=main&amp;label=checks&amp;style=flat-square"></a>
  <a href="https://github.com/2cwldys/HAVOC-NINE/commits"><img alt="Last commit" src="https://img.shields.io/github/last-commit/2cwldys/HAVOC-NINE?color=ff7a00&amp;style=flat-square"></a>
  <a href="https://havoc9.org/downloads/"><img alt="Plays on Windows, Linux and in the browser" src="https://img.shields.io/badge/plays%20on-Windows%20%7C%20Linux%20%7C%20browser-8a2be2?style=flat-square"></a>
  <a href="https://havoc9.org/"><img alt="Website: havoc9.org" src="https://img.shields.io/badge/website-havoc9.org-ff7a00?style=flat-square"></a>
</p>

<p align="center">
  <img alt="Plugins: GPLv3" src="https://img.shields.io/badge/plugins-GPLv3-8a2be2?style=flat-square">
  <img alt="Mod code: Half-Life SDK license" src="https://img.shields.io/badge/mod%20code-Half--Life%20SDK%20license-ff7a00?style=flat-square">
  <img alt="Engine: Xash3D FWGS" src="https://img.shields.io/badge/engine-Xash3D%20FWGS-8a2be2?style=flat-square">
  <img alt="Game: The Specialists 3.0" src="https://img.shields.io/badge/game-The%20Specialists%203.0-ff7a00?style=flat-square">
  <img alt="Non-commercial" src="https://img.shields.io/badge/use-non--commercial-8a2be2?style=flat-square">
</p>

<p align="center">
  <a href="https://havoc9.org/patchnotes/">Patch notes</a> &middot;
  <a href="#about">About</a> &middot;
  <a href="#game-modes">Modes</a> &middot;
  <a href="#whats-in-it">Features</a> &middot;
  <a href="#accounts-player-ids-and-career-xp">Accounts</a> &middot;
  <a href="#presets-and-map-configs">Presets</a> &middot;
  <a href="#steam-sign-in-and-networkingini">Steam</a> &middot;
  <a href="#running-the-master-server">Master server</a> &middot;
  <a href="#building-from-this-repository">Build</a> &middot;
  <a href="#licensing-and-notices">License</a> &middot;
  <a href="#credits">Credits</a>
</p>

---

<!-- latest update: made by tools/readme-update.mjs -->
## Latest update: 1.75c

**Duel, and a new way to fight with the katana**

- Duel is a new mode: one-on-one katana, knife or kung fu fights, or Specialist duels with the kung fu powerup, with bots, a group room and watching. M opens its menu; by default only player duels count.
- The katana now fights in four directions in every mode: aimed cuts and stabs, quick or charged, held and perfect blocks, clashes, a feint, and a thrown blade that can be struck down. All of it costs stamina, and at zero you can lose the blade. h9_blade 0 on a server brings TS's own katana back.

<details>
<summary>Everything else in 1.75c</summary>

**Strategy**

- A teleporter kit is now a weapon: Combat Engineers spawn with two and others can get one at an Armory, which also hands out satchels and light rockets.

**Roleplay and Adventure**

- Roleplay and Adventure now have health, weapon and wheel panels in the new look, and the old panels can still be chosen.
- In Adventure, a raised blade or combat knife now guards against the melee blows of creatures and soldiers.
- In Roleplay and Adventure, a line already shown in a popup no longer repeats in the chat while the new panels are on.

**Weapons and combat**

- The combat knife and seal knife can now hold a guard in four directions with one hand, and can be thrown from that guard.
- With a blade in your hands, you now have to wait 3 seconds between jump kicks.
- In match modes, the Combat Engineer's turret and transporter pads are now weapons in hand: see where one will stand and click to place it.
- Damaged turrets, sentries and pads now smoke and spark. E on your own turret or pad in match modes opens a menu, and Strategy's torch can mend teleporter pads.
- In match modes, M now opens the packs, and the ammo pack fills only the guns you carry.

**Bots**

- Bots with a blade now throw it now and then, strike thrown ones down and no longer run in circles.
- Bots now fire bursts at far targets, run from grenades, reload when things are calm, seek nearby safety and go after a team-mate's killer.

**Menus and screen**

- A new installation now starts with the healthy proletarian as its player model.

**Graphics and sound**

- Two tracks by GoatBoy now play in the main menu, as match music and on the radio.
- Anyone being healed now has a cyan light and red crosses around them, in every mode but Strategy.
- You can now hear when characters are out of breath, with a sound for men, women and droids each.

**Fixes**

- The hand no longer shows through the grip of the phaser.
- The welcome window in Roleplay and Adventure now sits in the middle of the screen, in the new look, instead of down and to the right.
- The welcome page now also shows in a second copy of the game running at the same time.

**Servers and hosting**

- On Windows servers, Metamod error messages now name the plugin in two more cases, and running short of memory is reported.

**Website**

- The website now presents Duel with a clip of a fight, and link previews count twelve more modes.
- Mod authors can publish and update mods with simple menu scripts in the game's folder, even from another PC. You need a havoc9.org account; on Windows, link it to the game first (main menu, Link your Account).
- Mods can bring their own ships and other maps in folders inside the maps folder, such as maps/ships, but cannot replace the game's own ships. Before, the game refused the whole mod.

</details>

All patch notes: [havoc9.org/patchnotes](https://havoc9.org/patchnotes/)

<!-- /latest update -->

## About

HAVOC 9 is a community extension that adds objective-based, mapped, progressive siege and team elimination mechanics to
**The Specialists 3.0**, themed in the Havoc Nine universe. It utilizes refined reTS source by [StevenlAFL](https://github.com/goldsrc-net/the-specialists), as well as custom scripting hooks, fixing important bugs in TS 3.0 for AMX Mod X developers.

It is heavily inspired by the visionary work of the original developer, **Cosmo**, who created the original Havoc 9 universe
that it is themed in.

**The website is here too.** The source of the havoc9.org website (`havoc9.org/`, with its backend in `h9web/`) is kept in this
repository, for parity with the game and for the archive. That way the site stays in step with the game, and it can outlive the
current attempt to revive The Specialists and carry new content of its own.

The extent of the major changes still works for GoldSrc, but some maps can reach engine limitations. The project employs the
fair use of **Xash3D**.

This work was made possible by our open source contributors, and by several developers using **SMAK**, the
*Studio Model Asset Kit* by [Deoroot](https://github.com/deoroot/SMAK), together with various agents. SMAK sits in this
repository as a git submodule of its own repository.

- Credit where credit is due: [creds_attribution.txt](creds_attribution.txt). We do not claim ownership of any assets.
- Read [SECURITY.md](SECURITY.md), use at your own risk, and visit the
  [Xash3D-FWGS repository](https://github.com/FWGS/xash3d-fwgs) for its notice on third-party builds.
- Missing assets in releases? Check [docs/GIT_LFS.txt](docs/GIT_LFS.txt).

> [!IMPORTANT]
> **Normal The Specialists 3.0 is completely playable in every way.**
>
> Everything H9 adds is optional and sits behind its own setting, so a server or a player can run the game exactly as it ships:
>
> - `h9_customweapons 0` gives TS 3.0's own weapons.
> - `h9_customhands 0` gives its own hands.
> - `h9_customvgui 0` gives its own look: its menus and scoreboard, the HUD and crosshair, and the console in TS 3.0's colours.
> - `h9_blade 0` gives its own katana and knives: TS 3.0's cuts, block and throw. 1 (the default) is HAVOC 9's directional katana combat: aimed cuts, held guards, charged swings and stamina; right mouse blocks, and right mouse + middle mouse throws the blade. Knives get the same guards, one-handed. It is the server's setting.
> - `h9_newrenderer 0` (the default) gives its own renderer; 1 turns on HAVOC 9's: per-pixel light, reflections, shadows and water.
> - The H9 game modes run only on maps named for them (`h9_te_`, `h9_siege_` and so on), and a race only on a map with a `race_rules` entity. Any other map plays as TS plays it.
>
> Every setting is listed in [CVARS.md](CVARS.md).

## Game modes

The name of a map decides which game it plays; [docs/GAME_MODES.txt](docs/GAME_MODES.txt) has every setting, entity and command.

<table>
  <tr>
    <td align="center" width="25%"><img src="havoc9.org/assets/maps/h9_te_neuropolis.png" width="180" alt="Neuropolis"><br><b>Neuropolis</b><br><sub>Team Elimination, Siege, Assault, Uplink</sub></td>
    <td align="center" width="25%"><img src="havoc9.org/assets/maps/h9_te_meridian.png" width="180" alt="Meridian"><br><b>Meridian</b><br><sub>Team Elimination, Siege</sub></td>
    <td align="center" width="25%"><img src="havoc9.org/assets/maps/h9_as_drainage.png" width="180" alt="Drainage"><br><b>Drainage</b><br><sub>Assault, Capture the Flag, Mech Warrior, Uplink, Wave Survival</sub></td>
    <td align="center" width="25%"><img src="havoc9.org/assets/maps/h9_siege_lift.png" width="180" alt="The Lift"><br><b>The Lift</b><br><sub>Siege, Assault, Mech Warrior, Uplink, Wave Survival</sub></td>
  </tr>
  <tr>
    <td align="center" width="25%"><img src="havoc9.org/assets/maps/h9_tsrp_hive.png" width="180" alt="Hive City"><br><b>Hive City</b><br><sub>Roleplay: Alexandria, Paradise City and Xenon City combined</sub></td>
    <td align="center" width="25%"><img src="havoc9.org/assets/maps/h9_tsrp_newbyzantium.png" width="180" alt="New Byzantium"><br><b>New Byzantium</b><br><sub>Roleplay</sub></td>
    <td align="center" width="25%"><img src="havoc9.org/assets/maps/h9_te_wasteland.png" width="180" alt="Wasteland"><br><b>Wasteland</b><br><sub>Team Elimination, Uplink, Wave Survival, Mech Warrior, Assault, Capture the Flag</sub></td>
    <td align="center" width="25%"><img src="havoc9.org/assets/maps/h9_as_wasteland.png" width="180" alt="Wasteland, the west court"><br><b>Wasteland, the west court</b><br><sub>the ruins round a courtyard</sub></td>
  </tr>
</table>

| Mode | Map name | How it plays |
|---|---|---|
| **Team Elimination** | `h9_te_` | The match mode. Two sides, the MSR and the Insurgents, fight elimination rounds: pick a class, every class has lives, the fallen return with their side's respawn wave, and the last minute is sudden death. |
| **Siege** | `h9_siege_` | Team elimination with objectives. The attackers plant charges on the objectives in order; every fall gives lives and time back, and the last one falling wins the round. |
| **Capture the Uplink** | `h9_up_` | Both sides fight over one carried objective, the uplink, and up to nine zones. Only the carrier takes a zone; holding every zone wins. |
| **Wave Survival** | `h9_ws_` | The survivors against a wave of bots that never runs out. Each wave comes all at once after a breather; the run ends when the survivors fall. |
| **Mech Warrior** | `h9_mw_` | The match with the classes cut down to the Officer, the Combat Engineer and as many Mechs as a side likes. Every bot plays a Mech. |
| **Assault** | `h9_as_` | Both sides fight over up to 24 capture points that anyone standing in them can take. A side's lives are one pool. |
| **Capture the Flag** | `h9_ctf_` | H9's own: each side has a flag on its pad. Take the enemy's, carry it to your own pad, and it scores. |
| **Strategy** | `h9_st_` | Large-scale team war on a big wasteland, for humans, bots and AI soldiers together. Each side votes in a commander, who runs it from a top-down view in the command truck: refineries on the map's resource nodes fill the side's credits, and he spends them on buildings, defences, research and vehicles (buggies, APCs, tanks, artillery and the Mech walker). Everyone else fights as one of eight classes with a chosen kit and comes back with the side's next wave. There is no clock by default: a side wins by holding every node and zone, destroying the enemy's command truck and every enemy building. The first map is `h9_st_rustwater`. |
| **Race and Rally** | `rc_` | A map with a `race_rules` entity runs a race: a countdown, checkpoints in order, laps and places. In rally mode each player is a rally car, picked and tuned in the car menu, with chase, bonnet, TV and interior views. The kill key puts the car back at the last checkpoint. The test stage is `rc_rally01`. |
| **Duel** | `ts_duel_` | One against one in the dojo, with katanas, combat knives or bare hands, and with any of the three as specialists, who have the kung fu powerup. In the menu (M) choose "Begin a duel" and click a name on the scoreboard, watch somebody else's duel, or meet and spar with the others in the group room. Each duel is in an instance of its own on the one server, so its two fighters see and hear nobody else. Cuts and blocks have four sides, by the mouse or W, A, S and D; blocking, cutting and holding a block cost stamina, a perfect block gives some back, and with none left you lose your katana. Bots say yes to a duel ([No Duel] ones only in the group room, with E), and a duel between two players counts for their career level. The first map is `ts_duel_katanadojo`. |
| **The game as it ships** | `dm_`, `tdm_`, `ts_`, `h9_dm_`, `h9_tdm_`, `h9_ctb_`, `ctb_`, `ctf_` | The Specialists' own deathmatch, team deathmatch and Capture the Briefcase, left as TS plays them. A map with any other name plays the game as it ships too. |
| **Roleplay** | `rp_`, `tsrp_` | Includes the Apollo RP scripts, played on the roleplay maps. It plays as normal Apollo RP or with H9's additions, by cvar. |
| **Adventure** | `adv_` | Make a character and fight through a map of monsters, alone or with others: levels, skills, abilities and a recharging shield, locked arenas with waves, and a boss with a chest of rolled gear at the end. A fallen player comes back at the last checkpoint. The first strike is `adv_mars`. |
| **EntMod** | `*entmap*` | An entity building sandbox: on any map whose name holds `entmap`, the EntMod and HookMod tools come on, to move, spawn, save and reload map entities. |

## What is in it

| | |
|---|---|
| **Roleplay** | Includes the Apollo RP scripts. H9's own additions (teams by job, property tax and a town treasury, shops, jobs and ranks) each have an `arp_h9_` cvar with a stock off, so the server can play normal Apollo RP or the H9 version. [docs/ARP_H9_ADDITIONS.txt](docs/ARP_H9_ADDITIONS.txt) |
| **Adventure** | msscript, a scripting engine in the spirit of Master Sword: monsters, bosses, quests and story NPCs with dialog, rolled gear with grades, wear and perks, levels and skills. It plays the `adv_` maps and adds citizens, mutants and faction soldiers to the roleplay maps. With Apollo RP it shares one inventory and one wallet, so a character carries the same gear into the roleplay towns. [docs/MSSCRIPT.txt](docs/MSSCRIPT.txt) |
| **Strategy** | HAVOC 9's own team-war mode, in the spirit of commander-and-soldiers games: the commander's top-down view and orders to bots and AI soldiers, a credit economy from refineries, buildings that engineers raise, vehicles and research, and its own HUD, map screen, radar and team chat window. It runs on its own plugins beside the match mode and leaves the other modes as they are. Guides for players, commanders, server owners and map makers start at [docs/strategy/STRATEGY_OVERVIEW.txt](docs/strategy/STRATEGY_OVERVIEW.txt); the full rules are in [docs/STRATEGY.txt](docs/STRATEGY.txt). |
| **One character everywhere** | On servers that havoc9.org authenticates, a character with its money, items, ship and faction is kept in HAVOC 9's central database and is the same on each of them. A server that wants its own sets `arp_h9_central "0"` in `arp.cfg` and changes the map. [docs/ARP_CENTRAL.txt](docs/ARP_CENTRAL.txt) |
| **Engine** | Xash3D FWGS with the H9 patch chain (`xash3d-h9-patches/`), including the optional AMD FSR 1 upscaler. [docs/H9_UPSCALE.txt](docs/H9_UPSCALE.txt) |
| **Mod code** | `reTS/`: the game and client libraries of the mod, rebuilt from the Half-Life SDK. |
| **Bots** | A patched RCBot that plays the objectives and the roleplay maps. |
| **Join without a forwarded port** | A relay and a small helper let a friend join your game with a code. [docs/P2P_RELAY.txt](docs/P2P_RELAY.txt) |
| **Steam sign-in** | Optional, off by default, set in `networking.ini`. Support for the Steam broker by [Deoroot](https://github.com/Deoroot/Steam-Broker-Xash3D-MSR), which runs under AppID 480 (Spacewar). The broker program ships in `H9XASH/steam/`. [Details below](#steam-sign-in-and-networkingini) |
| **Master server** | The server list the Internet tab reads, with an optional Discord bot that manages it: `serverlist-bot/`. [How to run it](#running-the-master-server) |
| **Web client** | The game in a browser, built from the same source: `build-webclient.cmd`. |
| **Website** | The source of the havoc9.org site (`havoc9.org/`, with its backend in `h9web/`): pages for the server list, downloads, the browser client, the ladder, the forum and the credits. Kept here for parity with the game and for the archive, so that it can outlive the current attempt to revive The Specialists and carry new content of its own. |
| **Tools** | Map, model and release tooling in `export-map/`, `modelling/` and `tools/`. A playermodel from an image generator's pictures of a character: [docs/CHARACTER_FROM_PICTURES.txt](docs/CHARACTER_FROM_PICTURES.txt) |

## Accounts, player IDs and career XP

**A havoc9.org account.** Make one on havoc9.org, then link the game to it: choose Link your Account in the main menu (or type
`.link` in chat on an H9 server) and approve the code the game shows on `havoc9.org/link`. The game then plays as your account,
with nothing to type or paste.

**No account needed.** Without one, H9XASH makes a random player ID for your install the first time it runs, and keeps using it.
It is not a hardware fingerprint and it is not a Steam ID. It is kept in `user_id.ini`, protected for your Windows user. A server
never sees the raw ID. It sees a different value on every server (your ID joined with that server's address). Delete `user_id.ini`,
or run `h9_regenerate_userid.bat`, and the next launch makes a new one. Keep `user_id.ini` and `device_id.ini` to yourself:
together they are your account in game. An AMX Mod X plugin reads the ID with `get_user_info(id, "h9_clientid", ...)`.
[docs/CUSTOM_XASH_USERID.txt](docs/CUSTOM_XASH_USERID.txt)

**Career XP.** Every havoc9.org account has a career level, Lv 0 to 99, earned as experience from kills and matches in every game
mode. It sits beside the Elo rating from ranked play, which stays the skill figure. The level shows as a badge by your name on the
in-game scoreboard, the forum and the ladder, and `.rank` in game shows your own rank or anyone's. Only proven players count: an
account whose game has proved it to that server, or a web client player. Bots and anyone else play as ever and earn nothing.
[docs/H9_COMPETITIVE.txt](docs/H9_COMPETITIVE.txt)

The level badge changes shape every ten levels, and Lv 0 is an account with no experience yet. Some of the 100:

| Lv 0 | Lv 10 | Lv 20 | Lv 30 | Lv 50 | Lv 70 | Lv 80 | Lv 99 |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| <img src="havoc9.org/assets/levels/lv-0-48.png" width="48" alt="Lv 0"> | <img src="havoc9.org/assets/levels/lv-10-48.png" width="48" alt="Lv 10"> | <img src="havoc9.org/assets/levels/lv-20-48.png" width="48" alt="Lv 20"> | <img src="havoc9.org/assets/levels/lv-30-48.png" width="48" alt="Lv 30"> | <img src="havoc9.org/assets/levels/lv-50-48.png" width="48" alt="Lv 50"> | <img src="havoc9.org/assets/levels/lv-70-48.png" width="48" alt="Lv 70"> | <img src="havoc9.org/assets/levels/lv-80-48.png" width="48" alt="Lv 80"> | <img src="havoc9.org/assets/levels/lv-99-48.png" width="48" alt="Lv 99"> |

**Seasons.** The ladder, the Elo rating, plays in numbered seasons, and career levels carry across all of them. A havoc9.org site
admin can end a season at any time: its final standings are archived and stay readable on the ladder, a new season begins with
everyone unrated (the next rated kill or match starts an account again from 1000), and every account keeps its career level and
experience. An admin can also reset the competitive seasons completely, back to Season 1, which drops every archived season and
again keeps the levels and experience. Both copy the site's database first and are written to the audit log.

## Presets and map configs

Two things set a server up: a preset before the game starts, and a map config after each map has loaded.

**Presets.** `H9XASH/presets/` holds alternate versions of the AMX Mod X files in `ts\addons\amxmodx\configs\`, and
`h9_presets.bat` (in `H9XASH/`) swaps them in. Run it and pick one of three things:

- **Swap one file.** Pick a target such as `ts_matchmode.cfg`, then the variant to put in its place.
- **Apply a profile.** Pick a tag, and every file that has a variant under that tag is swapped in at once. The shipped tags are
  the three game-mode presets, `TeamElimination`, `Siege` and `Assault`. Each has its own `plugins.<tag>.ini` (which plugins
  run) and a cfg for each mode plugin (`ts_matchmode`, `ts_assault`, `ts_ctf`, `ts_uplink`, `ts_survival`, `ts_mechwarrior`,
  `ts_rtv`).
- **Toggle one plugin** in `plugins.ini` on or off.

A preset file is named `<file>.<tag>.<ext>` after the file it replaces: `plugins.Siege.ini` replaces `plugins.ini`. Whatever is
about to be overwritten is backed up first, into `presets\backup\<timestamp>\`. Nothing in the presets folder is read by the
game or the server on its own; only `h9_presets.ps1` reads it. [H9XASH/presets/README.txt](H9XASH/presets/README.txt) has the
rules for adding your own. One file has a second job: `h9_preset.<tag>.cfg` becomes `configs\h9_preset.cfg`, which names the
preset in the server's reports to havoc9.org, where the server's plugins are judged against that mode's list of official files
([docs/H9_PRESENCE.txt](docs/H9_PRESENCE.txt)).

**Map configs.** Once a map has loaded and its plugins are up, the engine runs `ts\mapconfigs\<mapname>.cfg`, if the map has one.
It runs after the plugins' own configs, so it can override them for that map. A map's cfg holds for that map only: the next
map's configs set things back. The shipped maps use it for settings such as `tsm_respawns` and `tsm_roundtime`. The order is the
plugins' configs in `configs\` (with a preset in place, if you used one), then the map's cfg, which wins. This is a feature of the
H9XASH engine, and `h9_autoconfig 0` turns it off without removing the files.

## Adding your own content to the mods page

Your maps, models and sounds can be on [havoc9.org/mods](https://havoc9.org/mods/), where players install them from the game's
**Browse Content**. A script does the work and asks one question at a time.

1. Link the game to your havoc9.org account: **Link your Account** in the main menu. The script does not go on without it.
2. Put your files into one folder, laid out as in the game: `maps`, `models`, `sound` and so on.
3. Double-click `H9XASH/mods_publishing/publish_a_mod.bat`, or drop the folder on it. On Linux and macOS run `publish_a_mod.sh`
   in a terminal there. The same files are in [`tools/mods_publishing/`](tools/mods_publishing/).
4. It checks the folder, makes your signing key, signs the mod and sends it to your own server, which it can set up for you
   (Ubuntu or Debian), or prepares it for ordinary web space. The files stay on your address; havoc9.org hosts none of them.
5. It opens havoc9.org with the address copied. Paste it, add a picture and a few words, and send it in. An admin looks at your
   first release.

For an update, change the files and run it again; updates go out without waiting. If an antivirus program stops the script, turn
it off for as long as this takes, or allow the folder `mods_publishing` in it, and turn it on again afterwards.

What may be in a mod, and every step by hand: [docs/MODS_PUBLISHING.txt](docs/MODS_PUBLISHING.txt), also on the
[wiki](https://github.com/2cwldys/HAVOC-NINE/wiki/MODS_PUBLISHING). Installing mods:
[docs/MODS_INSTALLING.txt](docs/MODS_INSTALLING.txt).

## Steam sign-in and networking.ini

How the game finds servers is set in one file, `networking.ini`, next to `h9xash.bat`. Edit it with any text editor and start the
game with `h9xash.bat`. Nothing in it is a secret.

**Steam is optional, and off by default.** With `steam_broker=0` under `[client]` the game uses the server lists only and needs no
Steam at all. With `1` the launcher also starts the Steam broker by
[Deoroot](https://github.com/Deoroot/Steam-Broker-Xash3D-MSR). The broker gives the game Steam sign-in tickets and lets it browse
Steam's server list; the engine side is described in
[the broker protocol](xash3d-fwgs/Documentation/extensions/steam-broker.md). The broker program (`steam_broker.exe` and
`steam_api.dll`) ships in `H9XASH/steam/`, in the folder beside `h9xash.bat`. If either file is missing the launcher says so
and carries on without it.

**It uses AppID 480, Spacewar.** The broker starts Steam under the AppID set in `[broker]` (`steam_appid=480` and
`steam_browse_appid=480`). Spacewar is the sample app of the Steamworks SDK that Valve gives to developers, so this is a use of
Steam's own developer API. It is not a copy of anyone's game, and it is not pirated. It is also a grey area, and we say so: this
project is not Spacewar, and it asks Steam's services (sign-in tickets and the server browser) to do matchmaking under that ID,
which uses Steam's bandwidth. That is why it is entirely your choice. AppID 70 (Half-Life) is the other value that makes sense, for
joining a stock Steam server, and it needs an account that owns Half-Life. See also the Steam terms under
[Licensing and notices](#licensing-and-notices) and [docs/NETWORKING.txt](docs/NETWORKING.txt), section 6.

**The master server is set in the same file.**

| Setting | Section | What it does |
|---|---|---|
| `steam_broker` | `[client]` | `0` (default): no Steam. `1`: also start the Steam broker. |
| `steam_appid`, `steam_browse_appid` | `[broker]` | The AppID the broker starts Steam with, and browses under. `480` as it ships. Read only when `steam_broker=1`. |
| `list_bot` | `[client]` | The H9 master server that the Internet tab asks, `https://havoc9.org/serverlist` as it ships. For a list on your own PC, `http://127.0.0.1:8081`. |
| `list_static` | `[client]` | Other server lists, as comma-separated base URLs. The game fetches `<base>/v1/servers/ts` from each one. |
| `heartbeat` | `[server]` | `1` (default): a dedicated server started with `h9xash_server.bat` tells the master server every two minutes that it is up. `0` for a LAN or private server. |
| `heartbeat_url` | `[server]` | The master server that heartbeat goes to. |
| `port` | `[server]` | The UDP port a server takes, 27015 by default. Open it in the firewall and the router. |

With `list_bot` and `list_static` both empty the Internet tab has nothing to ask. The LAN tab and `connect` still work.

## Running the master server

The master server is the server list that the game's Internet tab reads, plus an optional Discord bot that manages it. It is
one Python process, in `serverlist-bot/` (GPLv3). The full guide is [serverlist-bot/README.md](serverlist-bot/README.md); what we
ask of the servers on the upstream master server is in [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md). It is common-sense policy that
applies only there: modding and making things is welcome, and it is vitriol and blatant misuse that gets acted on. That includes
bots that fill every slot (they must leave one open), false servers, and adverts or websites pushed through simulated server
information.

We cannot govern what players do on a server. How a server is listed, demonstrated or advertised through the master server does
matter. Misusing it can lead to the suspension of your havoc9.org account and the blacklisting of IP addresses.

**Start it**

1. Run `serverlist-bot\install.bat`. It installs the Python packages and creates `serverlist.cfg`.
2. In `serverlist.cfg`, set `heartbeat_key` to a long random string. Set `discord_token` only if you want the Discord commands.
3. Check `serverlist.ini`. The port is 8081, not 8080: on Windows, Steam's own helper binds 8080, and the list would run but
   never receive a request.
4. Run `run.bat` and leave the window open. The list writes `serverlist.log` beside itself.
5. Open `http://127.0.0.1:8081/v1/servers/ts`. It shows a comment line, and no `ip` lines until a server gets on.

`serverlist.cfg` is a copy of [serverlist-bot/serverlist.cfg.example](serverlist-bot/serverlist.cfg.example) (`install.bat` makes it).
It holds the two secrets and nothing else, and it is git-ignored:

```ini
; serverlist.cfg -- the two secrets. Copy this file to serverlist.cfg and fill it in.
; serverlist.cfg is git-ignored and is never copied into the package.

[secrets]
; Servers send heartbeats with this key. Any long random string will do, and every server
; that sends heartbeats needs the same one. Empty means heartbeats are refused.
heartbeat_key =
; The Discord bot token, for the slash commands and the status. Empty means no Discord: the list runs alone.
; The H9_DISCORD_TOKEN environment variable or a systemd credential named discord_token is read first.
discord_token =
```

The `H9_DISCORD_TOKEN` environment variable, or a systemd credential named `discord_token`, works in place of the token line.

**Point the game at it.** The game reads `list_bot` in `networking.ini`, next to `h9xash.bat`. It ships as
`https://havoc9.org/serverlist`. For a test list on your own PC, use `http://127.0.0.1:8081` there and empty `public_url` in
`serverlist.ini`.

**Put a server on it.** A server is listed only while it answers a query and runs the `ts` game folder. It gets on in one of
three ways:

- `/addserver host:port` in Discord, by someone with the list role or Manage Server;
- a line in `servers.txt`, read when the list starts;
- a heartbeat, `POST /v1/heartbeat`. A dedicated server started with `h9xash_server.bat` sends one every two minutes. Any other
  server can send one on a timer, and a server that has the heartbeat key can name any address.

The list asks each server again every 30 seconds and takes it off after 5 minutes without an answer.

**Keep a server off it.** `blacklisted.ini` names the servers the list will not list. It is git-ignored, so
[serverlist-bot/blacklisted.ini.example](serverlist-bot/blacklisted.ini.example) is provided (`install.bat` copies it). One entry
to a line, with `;` or `#` for comments:

```ini
203.0.113.7           ; every server at that address, on any port
203.0.113.7:27016     ; that one server
203.0.113.0/24        ; every address in a range (IPv4)
fake.example.com      ; every server that host name stands for
```

The list re-reads the file whenever it changes, so an edit takes hold within 30 seconds with no restart. Every way onto the list is
held to it, including the heartbeat key, `servers.txt` and `/addserver`, and a server that is already listed is taken off. A
blacklisted heartbeat is answered 403.

**Discord.** Make an application in the Discord developer portal, add a bot, and invite it with the `bot` and
`applications.commands` scopes. Set `guild_id` in `serverlist.ini`, and `role_id` if only one role should change the list. The
commands are `/servers`, `/addserver` and `/removeserver`. The bot's status is green while a listed server answers, yellow when
the list is empty, and red when every listed server has gone quiet or the list cannot be reached.

**On a server.** The list listens on `127.0.0.1:8081`, nginx passes `/serverlist/` to it, and it runs as the `h9-serverlist`
service. [vps/linux/README-VPS.txt](vps/linux/README-VPS.txt) sets the whole machine up. A website can read the same list as JSON
from `/v1/servers/ts.json`.

## Building from this repository

**1. Git LFS.** The maps and models live in Git LFS. Install [Git LFS](https://git-lfs.com), then, in the clone:

```
git lfs install
git lfs pull
```

Without it the build scripts stop and name the files that are only pointers.

**2. SMAK.** SMAK is a git submodule. Clone with `git clone --recurse-submodules`, or in an existing clone:

```
git submodule update --init
```

**3. Engine.** A git submodule pinned to pristine upstream FWGS; H9's engine changes are the patch chain in `xash3d-h9-patches/`, applied by `xash.bat` at build time (the engine is never edited in place). Step 2 fetched the submodule; then fetch its patched nested submodules and patch-and-build:

```
git -C xash3d-fwgs submodule update --init 3rdparty/mainui 3rdparty/freevgui 3rdparty/library_suffix
xash3d-h9-patches\xash.bat engine
```

Add a change by editing the source, regenerating its `.patch`, and adding its `xash.bat` line; the Submodule Engine Build Scan CI then verifies the chain still applies.

**4. Every build and where it starts:** [docs/BUILDING.txt](docs/BUILDING.txt).

**The web client** builds from a fresh clone on Windows with one command:

```
build-webclient.cmd
```

It fetches Emscripten 6.0.12 (with its own Python, Node and Ninja) and CMake 4.3.0, about 820 MB, each file checked against a
pinned SHA-256. It then builds the engine and the reTS client for WebAssembly and lays out the game files in `webclient-build\`.
The first run takes about 10 minutes. Versions, checksums and steps: [docs/BUILDING.txt](docs/BUILDING.txt), section 9.

## Local AI tooling for contributors (optional)

`agents/` holds an optional local-AI setup for people working on this codebase. It is not part of the game, is not
needed to build, host or play it, and nothing else in the repository depends on it. What it gives you is your own
model running on your own machine, privately, beside whatever assistant you already use -- and, more usefully, a set
of tools that answer from this repository's own files instead of guessing:

```
h9_rules  xash3d-fwgs/engine/client/cl_main.c    the rules for the file you are about to edit
h9_doc    release                                 finds and reads the right one of 67 docs
h9_find   cvar h9_customweapons                   where a cvar, plugin, patch or map actually is
```

`.claude/settings.json` registers two MCP servers so they appear with no configuration: the local-model bridge, and
SMAK's own server for models, maps, wads and sprites (started `--no-run`, so it only reads, describes and draws).

**Setup:** `agents/lmstudio-mcp/install.cmd` on Windows, `install.sh` on Linux and macOS. Read
[agents/README.md](agents/README.md) first -- the installer runs `npm install` and then **offers** to download
**LM Studio** from [lmstudio.ai](https://lmstudio.ai/). LM Studio is third-party software, is not distributed with
HAVOC 9, and if you accept you are using it under its own
[application terms of service](https://lmstudio.ai/app-terms). Models you download inside it carry their own
licences, and several are not free for commercial use. Decline any of it and the rest of the project is unaffected.

Be realistic about what a small local model is worth here: it is genuinely useful on the PowerShell, Node, Python and
prose, and unreliable on AMX Mod X Pawn and the engine patch chain -- which are the two biggest bodies of code in the
repo. [agents/lmstudio-mcp/context/MEMORY.md](agents/lmstudio-mcp/context/MEMORY.md) says why, in detail.

## Running a server in Docker

The native Linux dedicated server runs in a container built from this clone. Full notes, including the
Pterodactyl egg, are in [docs/DOCKER.txt](docs/DOCKER.txt).

```sh
git clone https://github.com/2cwldys/HAVOC-NINE
cd HAVOC-NINE
git lfs pull                       # the maps and models are LFS objects
cd dockerfiles
cp server.env.example server.env   # edit it, or leave it alone
docker compose up -d --build
docker compose logs -f
```

The image takes the game from the clone, so you get the newest content without waiting for a published
package. The 32-bit Linux binaries are build output and are not in git, so they come from the published
server package instead (44 MiB) -- or from your own `H9XASH-linux/` with `H9_BINARIES=local`.

Building from a clone you already have spends no Git LFS bandwidth, because the files are already on
disk. If you would rather not clone at all -- on CI, or anywhere a 2 GB checkout is unwelcome -- build
with `H9_CONTENT=release` and everything comes from the published package instead.

Configure it with environment variables in `server.env`; anything you leave unset keeps the launcher's own
default. The map chooses the game mode (`h9_te_` Team Elimination, `h9_siege_` Siege, `h9_as_` Assault, `h9_up_` Uplink,
`h9_ws_` Wave Survival, `h9_mw_` Mech Warrior, `h9_ctf_` Capture the Flag, `h9_st_` Strategy, `rc_` Race and Rally, `ts_duel_` Duel, `rp_` and `tsrp_` Roleplay,
`adv_` Adventure), so there is no separate mode setting. [CVARS.md](CVARS.md)
is the full index of every cvar.

**The port must be UDP.** GoldSrc is UDP only, rcon included: `-p 27015:27015/udp`. Published as TCP, the
container comes up looking healthy and nothing can reach it.

**For a game panel**, `dockerfiles/pterodactyl/` holds an egg. Edit `egg-h9xash.yml` (it is commented),
run `python build-egg.py`, and import the `egg-h9xash.json` it writes. The server installs either from the
published package or from a fresh clone, and the panel exposes the settings most operators change:
hostname, map, slots, bots, round time, the H9 weapon set, the release gate, late join and class change.


## Licensing and notices

> [!IMPORTANT]
> **The gamemode plugin code** (and the server, web and tool code around it) is licensed under the **GPLv3**; the license text
> sits in those folders (`LICENSE-GPLV3.txt`).
> **The mod code** (reTS: the game and client libraries) is under the **Half-Life SDK license** ([reTS/LICENSE](reTS/LICENSE)),
> and **not** under the GPLv3.
> The two are kept apart: [LICENSE.md](LICENSE.md) says which folder is under which license, and
> [THIRD_PARTY_LICENSES/](THIRD_PARTY_LICENSES/) holds the licenses of other people's work.

- This project inherits a lot of nested GPLv2, GPLv3 and MIT licensed tools and projects.
- **Xash3D-FWGS** is a nested repository and is considered unlicensed for all intents and purposes (see
  [H9XASH/ENGINE_UNLICENSED.md](H9XASH/ENGINE_UNLICENSED.md)).
- **The Half-Life 1 SDK** licence ships with the game as `H9XASH/HalfLife1SDK-LICENSE.txt`: it requires that any
  distribution of the SDK include it, and `mp.dll` and `client.dll` are built from it.
- Using the Steam broker software, you agree to the Steam Web API Terms of Use, the Steamworks SDK Access Agreement and the
  Steam Subscriber Agreement.
- This is a fan-based passion project, made with the assistance of Claude.ai and community contributors.
- All copyrighted content belongs to its respective and trademarked owners. All Valve-related content and iconicity is the
  property of Valve Corporation.

> [!NOTE]
> **Non-commercial.** See [NON_COMMERCIAL.MD](NON_COMMERCIAL.MD). This is made explicitly for non-profit, but we cannot
> prevent others from doing otherwise.

> [!NOTE]
> **Game assets.** We replaced every proprietary Valve asset, in the full use of the Xash3D-FWGS engine. What each replacement is,
> and where it comes from, is in [H9XASH/valve/REPLACEMENTS.md](H9XASH/valve/REPLACEMENTS.md). It is still a good idea
> to hold valid ownership of Half-Life and The Specialists 3.0, and we do not support piracy or pirated software.

## Credits

Everyone who made this possible is listed in [creds_attribution.txt](creds_attribution.txt).

<p align="center">
  <img src="h9_logo_png.png" alt="" width="64"><br>
  <sub>A fan-based passion project. Not affiliated with Valve Corporation.</sub>
</p>
