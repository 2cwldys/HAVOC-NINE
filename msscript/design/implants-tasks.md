# Implants: tasks for agents

Design: `msscript/design/implants.md`. Work happens on the branch `implants` (made from upstream main, 2026-12-13), and
the end goal is one pull request to upstream main, or a few smaller ones if a wave is worth merging on its own.

## Rules every agent follows

The rules in `fork-tasks.md` ("Rules every agent follows") still hold: read the fork's `CLAUDE.md`; never commit or
push; only the files your task owns; temporary files in `C:\tmp\<task id>\`; the heavy-job lock
`C:\tmp\HEAVY-JOB.lock` for builds, deploys and servers; never launch the game client; reTS stays free of GPLv3 code;
no non-ASCII in sources; C strings with `\n` written with Edit or Write only; a new cvar or command gets its
`docs/COMMANDS.txt` row; tests in `C:\Juegos\H9XASH` (the owner updated it to the latest client); report as text.

Added for this work:

- Player-facing text follows the house style: no "it's not X, but Y" and no colon fragments. Messages go to the event
  log, not the centre of the screen.
- `H9ApolloRP/` is the maintainers' Apollo RP. A change there is kept small and listed in the report, so the owner can
  ask the maintainers first.
- A new HUD part or window gets a `*_calc.h` with its layout and rules and a `*_test.cpp`, as the adventure's HUD parts
  have (`reTS/cl_dll/ms/`).

## Models

Measured on SMAK work (2026-10-25): Sonnet does checked, well-specified work well; Opus is for design judgement, work
across several systems, and judging pictures. Haiku cost more there and missed things, so it isn't used.

## Wave 0: main session, before any agent

| # | What |
|---|---|
| S1 (done) | Branch `implants` from upstream main (22f36bcd). Brainstorm in `implants.md`. |
| S2 (done 2026-12-13: any implant is fine, so the brainstorm's slice; keys MOUSE4 and MOUSE5 until said otherwise) | The owner and the maintainers pick the first slice's implants, the two active keys and the install rules (Hive only, or field doctors too). |
| S3 (done 2026-12-13: client.dll, mp.dll, msscript plugin and harness build; adv_mars loads on a dedicated server) | The toolchain on the new main: reTS (client.dll, mp.dll) and msscript build, and the test copy runs them. 506 upstream commits came in since the adventure's merge. |
| S4 (done 2026-12-13: implants.md section 8) | **The protocol, written before IM1 and IM2 start** so they can run in parallel: the "installed" state bit in the item key (`inventory.h`, a free bit above the wear bits), the implant fields of an item kind, the new MSInv ops (slots, capacity, neural load) and the `_msimp`-style userinfo key that says a client reads them. Goes into `implants.md`. |

## Wave 1: the first slice, in parallel

| # | Task | Model | Owns | Needs |
|---|---|---|---|---|
| IM1 | **Implant core (server).** An implant item kind (slot, capacity cost, active or passive, rolled like gear); the installed state; capacity by level; the neural load (gain, drain, overload: stun, damage past the shield, actives locked); the commands `ms_implant use 1/2` and `ms_implant install/remove <cell>` (refused unless a doctor allows it); the MSInv ops from S4; the selftest; COMMANDS rows. Actives off on roleplay maps. | Opus | `msscript/src/character/implants.*` (new), `msscript/src/plugin/implants.cpp` (new), the hook lines in `plugin.cpp`, the state bit in `inventory.h`, `msscript/scripts/items/implant_*.script` (new) | S3, S4 |
| IM2 | **Panels on the client.** The body-slot column in H9's inventory window (seven slots, drag to install while a doctor's window is open, capacity at the bottom); two implant meters to the right of the ability meters, with their keys; the neural load arc above them, red near the top, flashing in overload. Unit tests for each. | Opus | `reTS/cl_dll/h9_arpinv*` (the column), `reTS/cl_dll/ms/implanthud*` (new), the hook lines in `hud.cpp`, `cl_dll/CMakeLists.txt` | S3, S4 |
| IM3 | **The Sandevistan (server).** Its own slow flow: the user stays at 1, monsters, their projectiles and enemy players in sight go to the implant's rate, teammates never. Uses reTS's slow-motion API (`rets_api.h` already has the setters) and `host/slowmo.cpp`. Monsters' script timers follow their rate, so attacks keep pace with the slowed animation. Duration and rate by tier. | Opus | `msscript/src/plugin/sandevistan.cpp` (new), `msscript/src/host/slowmo.cpp`, the timer code in `msscript/src/core/` | S3 (IM1 for the item; can start on a test command) |
| IM4 | **The Sandevistan's look and sound (client).** A green tint and the world's sounds pitched down for the user (try `SetClientSlowAmt` first: it may give TS's slow-motion pitch without client changes); afterimages, fading copies of the user's model along their path, for everyone; a trail at the screen's edges for the user. | Opus | `reTS/cl_dll/h9_implantfx*` (new), the message it reads | IM3's message |
| IM5 | **The scanner and subdermal plating.** Scanner: tap to mark enemies in sight for 10 s, an outline through walls (glow shells, as the Recon's burst), a small crit bonus, and the scan card next to the crosshair (from the monster plaque). Plating: more shield, a little slower. | Sonnet | `msscript/src/plugin/implants_basic.cpp` (new), the scan card in `reTS/cl_dll/ms/scancard*` (new) | IM1 |
| IM6 | **Items and icons.** The first slice's implant item scripts (names, descriptions, slots, costs, tiers) and their inventory pictures, through `msscript/icons/make_icons.mjs`; one placeholder world model for all of them until the Blender ones exist. | Sonnet | `msscript/scripts/items/implant_*.script` (with IM1), `msscript/icons/*` | S4 |

## Wave 2: installing, and the second set

| # | Task | Model | Owns | Needs |
|---|---|---|---|---|
| IN1 | **The Cloning Officer installs.** An "Implants" entry in his menu in the Hive (Apollo RP, Pawn) that opens the inventory window in install mode through msscript; prices from a cvar. Small and listed for the maintainers. | Sonnet | `H9ApolloRP/.../ARP_NPCs.sma` (the entry), `H9ApolloRP/.../ApolloRP_H9Gear.inc` (the call), the matching command in `implants.cpp` | IM1, IM2 |
| IN2 | **Field doctors on adventures.** A new entity `info_ms_doctor` (FGD), an NPC that installs and swaps mid-strike; placed in adv_mars at a supply cache. | Sonnet | `msscript/src/plugin/doctor.cpp` (new), the FGDs, adv_mars's sheet | IM1 |
| IN3 | **Kerenzikov and the reflex tuner.** The Sandevistan's slow flow, triggered by a TS dive or stunt, or by low health, for 1 to 2 s. | Sonnet | `msscript/src/plugin/sandevistan.cpp` (after IM3) | IM3 |
| IN4 | **Keys and docs.** The two active keys in the Controls menu under ADVENTURE, given once where free (as the ability keys are); COMMANDS rows; a player's page on implants. | Sonnet | `kb_act.lst`, `docs/COMMANDS.txt`, `docs/IMPLANTS.txt` (new) | IM1, S2 |
| IN5 | **Left-hand gestures.** Short first-person left-arm poses for using an implant (temple, palm out, fist, chest), on the quick throw's arm (`h9_quickthrow`), and the same in third person (`h9_gestures`). Judged on captures. | Opus | `reTS/cl_dll/h9_implantpose*` (new), the hook lines in `h9_ctxanim.cpp` | IM1 |

## Wave 3: after play-testing the first two

| # | Task | Needs |
|---|---|---|
| H1 | **Hacking deck** (overheat, short circuit, reboot optics, friendly fire) once strikes have enough machines. | A decision on mutants (bio-hacks or not) |
| H2 | **Arm implants**: mantis blades first, then gorilla arms, the arm launcher, the monowire. | The owner's Blender models (below) |
| H3 | **Chrome in the city**: remarks, the plaque's mark, the cloning price by capacity, rejection. | The maintainers' OK, since most of it is Apollo RP |
| H4 | **Thermal sight, legs, circulatory, the rest** of the brainstorm that survives. | Play-testing |

## The owner, in Blender

Not needed for waves 1 and 2, which run on a placeholder. In order of use:

| # | Asset | Needed by |
|---|---|---|
| A1 | Small world models for implants (a chip, an eye, a spine piece, an arm part); one model with skins is fine | IM6's placeholder replaced |
| A2 | Mantis blades: first-person model on the seal knife's rig with draw, idle, slash and leap; third-person model | H2 |
| A3 | A ripperdoc chair and clinic props for the Midgar Lab and the field doctors | IN1, IN2 |
| A4 | Gorilla arms, the arm launcher, the monowire | H2, if they survive testing |

Agents can do the export side (SMAK's studio pipeline, the TS scale and rigs, judging captures) once a model exists.
