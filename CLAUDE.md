# TS Match Mode / H9XASH -- instructions for working in this repo

TSM (`<TSM>`; `<TSM>`, `<repo>`, `<Half-Life>` and `<temp>` stand for the maintainer's local folders) is the source of truth for the TS Match Mode /
H9XASH project. `<repo>` is a git mirror --
never edit it directly. `<Half-Life>` is the
live install.

## Before touching the engine: check the patch chain first

`xash3d-fwgs` is a git **submodule** pinned to pristine upstream FWGS (origin
`https://github.com/FWGS/xash3d-fwgs`, base commit `e8d773ea`; `.gitmodules`
carries `ignore = dirty`). It is **not** vendored -- it is upstream's own code,
not licensed by this project (its terms are the upstream repository's), and H9
keeps no engine commits of its own in it. Every H9 engine
change is a `.patch` file in `xash3d-h9-patches\patches\` instead, and
`xash3d-h9-patches\xash.bat`'s `:engine` routine replays them in order against
whichever `xash3d-fwgs` sits beside it (the `webassembly-patch\` parts first,
for the browser build); applied to the pristine submodule they reproduce the
H9 engine source byte-for-byte. On a fresh clone the submodule -- and its
three patched nested submodules -- must be initialised before `xash.bat` can
apply them (`docs\BUILDING.txt` has the exact steps and build deps). Because
the patch set is the whole engine diff, `xash.bat` re-verifies **every** patch
on **every** build, not just the one you're adding -- a patch that silently
went stale against someone else's change does not error until the *next* full
rebuild, which then fails for whoever runs it with no indication which of 60+
patches is the problem. This happened for real on 2026-10-23
(`engine-h9-spraypicker.patch` had gone stale against an unrelated change) --
see `xash3d-h9-patches\patches\PATCH_CHANGELOG.md` for the full account.

So, before hand-editing anything under `xash3d-fwgs`, or adding new engine
work of your own:

1. **Read `xash3d-h9-patches\patches\PATCH_CHANGELOG.md` first.** It lists
   every tracked patch, what each one touches, and any apply-order
   dependencies between them (several patches must apply in a specific
   sequence because a later one's hunks are numbered against an earlier
   one's result).
2. Check whether the region you're about to touch is already covered by an
   existing patch before hand-editing it directly -- a hand-edit that isn't
   folded back into the matching `.patch` file breaks the *next* person's
   build, not yours.
3. If you add, edit, regenerate, split, merge, or remove a `.patch` file,
   **add a dated entry to `PATCH_CHANGELOG.md` in the same turn.** Not
   optional -- that file exists specifically so the next agent or session
   doesn't have to rediscover this from scratch.
4. Verify a patch both ways before trusting it: forward (`git apply
   --check`) against a clean/prior state, and reverse (`git apply --reverse
   --check`) against the state it's supposed to already be applied to. Don't
   trust hand-derived line-number arithmetic across multiple hunks/patches --
   it's easy to get wrong; reconstruct the real file state (a scratch copy,
   or a real `git apply --check`) and read it instead.
5. There is now only **one** place an H9 engine change can live: a tracked
   `.patch` file in `xash3d-h9-patches\patches\`. The submodule is pristine
   upstream, so the old second kind -- an H9 commit on an `h9` branch of a
   vendored `xash3d-fwgs`, never re-verified by `xash.bat` -- is gone: do not
   go looking for one, and never commit engine changes into the submodule. As
   a backstop the CI workflow **Submodule Engine Build Scan**
   (`.github\workflows\submodule-engine-build-scan.yml` +
   `tools\submodule-engine-build-scan.sh`) applies every patch `xash.bat`
   lists to a fresh pristine submodule on each push touching the patches,
   `xash.bat` or `webassembly-patch\`, and fails on any reject, so a forgotten
   or stale patch is caught before it breaks a fresh-clone build. It reads the
   list straight from `xash.bat` (adding a patch never edits the CI) and does
   not replace keeping `PATCH_CHANGELOG.md` current (points 1-3). It is a
   different check from `patch-notes.yml`, which guards the shipped binaries'
   `<binary>.patch` notes, not the engine source patches.

6. **`tools\h9chain` names the stale patch and rebuilds it.** Point 4 by
   hand is the job that cost hours on both dates above; this does it
   mechanically. `tools\chain.cmd doctor` replays the chain `xash.bat`
   lists against the pinned pristine submodule and prints a verdict per
   link in BOTH directions, so a patch that went stale is named instead of
   hidden behind a failing full rebuild -- which is the part a development
   clone cannot tell you, because there the change is already present and
   every link reads "in place". It then prints the exact `regen <N>` that
   rebuilds that one patch, and proves the repair by replaying the chain
   and comparing the four final tree ids. To CHANGE what a patch does
   rather than refresh it, `tree <N> --post --worktree DIR` materializes
   its result as ordinary files and `regen <N> --from DIR` turns your edit
   back into a correctly anchored patch, which removes the line-number
   arithmetic point 4 warns about. `plan <candidate>` pre-flights a patch
   that is not wired yet and is the check that catches wiring one change
   as two links. Nothing is compiled; `adopt`, the only command that
   replaces a `.patch` file, ships disabled and prints the changelog entry
   to paste rather than writing it. Measured on this chain: 15 s to name a
   broken link, about 100 s for the whole find-repair-prove loop. `--json`
   on every command, stable exit codes, `chain explain <code>`. It does
   NOT replace the Submodule Engine Build Scan in point 5, which stays the
   CI gate, and it does not excuse point 3's changelog entry.
   `docs\PATCH_CHAIN_HARNESS.txt` is the account;
   `tools\h9chain\README.txt` is the command reference, and
   `docs\ADD_AN_ENGINE_CHANGE.txt` is the same job done by hand with
   nothing but git, for a contributor who wants no tooling at all.

## Parity comes last, once

The web client and the Linux build are heavy builds (the web sync compiles the engine and the client library for about 4 minutes and
tests the result in a headless browser; the Linux sync runs several steps in WSL2 and packs three ZIPs), and the credits they cost are
spent once a batch, not once a feature. The owner's order, 2026-11-10: "the parity is done after all features are implemented". A batch of
features is finished in this order:

1. Write every feature of the batch, in the owner's order: the plugin and client source, the docs, `COMMANDS.txt` and the configs.
   `build.bat` builds and exports the plugins for the game, and the Windows `client.dll` is deployed with the game closed. Neither
   touches the web client, `H9XASH-linux\` or the ZIPs.
2. Check each feature on the Windows game as far as it can be checked without the owner's game (tests, headless servers, renders).
3. Then, once, after the last feature: `node tools\webclient-sync.mjs`, then `build-linux.cmd -Stage`, which stages the three ZIPs.
   `docs\H9_RELEASE.txt`, 2, has the same order for a release. Shipping it to the site is `.\deploy-vps.ps1`, which
   sends the build's official plugin list with it (the bullet on releases below): the list is never a separate chore.
   `docs\SHIP_A_VERSION.txt` is the whole run in order (lock rule, commands, the site checks, pitfalls, recovery): read it before shipping.
4. Report the batch with its parity state. While features are still being written, say plainly that the web client, `H9XASH-linux\`
   and the ZIPs are behind on purpose and what they will pick up, and never call a ZIP current before step 3.

The two sections below say what the last step must cover, and a batch is not done before it has run. A single change with no batch
behind it (an engine fix, say) is a batch of one and ends with the syncs, as the sections say.

## The web client moves with the engine

The browser build (`webclient-bin`, `webclient-build\stage`, the page in `havoc9.org\webclient`) is made from the same
patched `xash3d-fwgs` tree and the same patch chain as the native game, plus `webassembly-patch\` (the browser port).
Both patch sets, the builds and the page are in git. A change that reaches the native game must reach the web client in the
same piece of work, or the web client silently falls behind: the server browser's chain and the scoreboard's pictures were
native-only for days before anyone saw it.

1. **Finish every batch of engine, client-library or page changes with `node tools\webclient-sync.mjs`, once, at the end of the batch
   ("Parity comes last, once", above).** It covers `xash3d-fwgs`,
   `xash3d-h9-patches\patches`, `webassembly-patch`, `reTS`, `build-webclient.ps1`, `tools\make_webclient_*` and
   `havoc9.org\webclient`. When the engine or the client library changed it builds them (about 4 minutes, below-normal priority);
   otherwise it takes seconds. It lays out the stage, copies `webclient-bin`, the stage, the web tools and the page into the
   git mirror, publishes the page files to this PC's local site, runs a headless-browser smoke test, and records what it built
   from in `webclient-bin\INPUTS.json`. "The web client matches the engine" (exit 0) is the bar for done, not "the engine built".
   `--check` builds nothing and says what is out of date; `--watch` keeps syncing while you work; `--force` builds anyway;
   `--stage` lays the stage out again after game files changed.
2. It is a heavy job and takes `<temp>\HEAVY-JOB.lock` itself. When you already hold the lock for the engine build, pass
   `--lock-held`; to wait for another holder instead of giving up, `--wait <minutes>`. Never take the lock over.
3. **Native-only code needs its web counterpart in the same turn.** A patch that compiles code out of the browser build
   (`#if !XASH_EMSCRIPTEN`) needs either a page half (an object handed over as `Module.<name>` in `engineConfig` in
   `havoc9.org\webclient\client.js`, called from the engine through `EM_JS`; or a feed the page sets, as `chainFeed` does for the
   server browser) or the reason none is needed, as an entry in `xash3d-h9-patches\WEB_PARITY.json` (`bridged`, `page-fed`, or
   `native-only` with its reason; the markers it lists must be in `client.js`). The pipeline stops (exit 3) at a patch with such
   code and no entry, at an engine call into a `Module.*` object the page does not hand over, and at an entry whose marker is gone.
4. A page file changed under `havoc9.org\webclient` is not seen by a running local site until it is published (the local site
   copies the page once at its start); the pipeline does that, so run it after a `client.js` edit as well.
5. Report both builds when you report an engine change: the native `xash.dll` and the web `xash.wasm` (the pipeline prints
   the second). If the smoke test fails, the work is not done; say so with its output.
6. `webclient-bin\INPUTS.json` is the pipeline's record, never written by hand. The pipeline never commits.

## The Linux build moves with the web client

The native Linux i386 server (`linux\`, `build-linux.cmd`, the WSL2 distro `h9build`; `docs\LINUX_SUPPORT.txt`) is built from the
same patched `xash3d-fwgs` tree and patch chain, the same `reTS` and `rcbot-patch` sources, the AMX Mod X modules and the
`H9XASH` folder as the Windows game and the web client, and its ZIPs pack whatever `H9XASH` holds at that moment. So the Linux
build is synced in tandem with the web client: every piece of work that ends with `node tools\webclient-sync.mjs` ends with the
Linux sync as well, or `H9XASH-linux\` and the Linux ZIPs silently fall behind the way the web client once did.

1. **After the web sync, run `build-linux.cmd -Stage`.** Its steps are `rets metamod engine amxx rcbot assemble`
   (`-Steps` picks some, `-Skip` leaves some out). A change to `xash3d-fwgs`, `xash3d-h9-patches\patches`, `reTS`'s game library,
   `rcbot-patch`, an AMX Mod X module or `linux\` needs the step that builds it plus `assemble` (`-Steps engine,assemble`). A change
   to `H9XASH` content only (a plugin, config, preset, model, sound, map, or the Windows client library) needs
   `-Steps assemble -Stage`, which lays `H9XASH-linux\` out again and packs the ZIPs. When unsure, run every step.
2. It is a heavy job like the web sync: it takes `<temp>\HEAVY-JOB.lock` itself and refuses while the lock exists. Run the two
   one after the other, never together, and never take the lock over.
3. Client-only code (`cl_dll`, the in-game panels, the Windows SAPI voices, WebView2, Discord presence) is not built for Linux,
   because there is no native Linux client: the Wine package carries the Windows client and the web client runs the page.
   When a feature is client-only, say in `docs\LINUX_SUPPORT.txt` what a Linux player gets.
4. "Done" is `build-linux.cmd` exiting 0, `H9XASH-linux\BUILDINFO.txt` listing the hashes of what was built, and the three
   ZIPs in `dist\` staged again (`H9XASH.zip`, `H9XASH-linux.zip`, `H9XASH-linux-server.zip`). A server-side change is also
   started once in the distro (the unpacked server ZIP with `H9XASH-linux` laid over it, `h9xash_server.sh -port 27099`, rcon
   over UDP: the engine, Metamod, AMX Mod X, RCBot and the plugins must load) before it is called working. Say what was and was
   not run.
5. Report the Linux build next to the two web builds when you report an engine change: the libraries built and their glibc
   floor (`BUILDINFO.txt`), or "Linux: assemble only". The build never commits.
6. `node tools\linux-sync.mjs` says whether `H9XASH-linux\` is in step with `H9XASH` and with the sources its libraries were built
   from (it also checks the derived `gameinfo.txt`, `liblist.gam` and Metamod `plugins.ini`, the Linux counterpart of every module the
   configuration loads, and the staged ZIPs); `docs\LINUX_BUILD_LAYOUT.txt` is the map of the folder and the ZIPs. Run it before
   calling the Linux build current. `H9XASH-linux\` is the build's output, never edited by hand, and not a second copy of the
   game's content. State what each ZIP holds when you report staging: `H9XASH-linux.zip` is the Wine/Proton package until a native
   client build puts `xash3d` in `H9XASH-linux\`.

## Assault maps: placing the respawn sets

An Assault map (`h9_as_<name>`, `ts_assault.amxx`) has a spawn set for each
capture point: the points of tier N in `configs\tsm_spawns_<map>.cfg` belong to
capture point N. Do not place them by guesswork or by hand coordinates: read
`docs\ai_context\ASSAULT_SPAWNS.txt`, then run `node
tools/assault-spawns/cli.mjs <map> --plan <folder>` (it reads the BSP's own
collision, applies the placement rules, writes the sets between two marker
comments and draws a plan PNG to look at). `node --test
tools/assault-spawns/assault-spawns.test.mjs` runs its tests. The library is
called from a map generator with `generateForMap()` (same guide, section 7).

## Ships: the largest size, also with SMAK

Before any work on a spaceship, its pad, its hangar or a map it flies in, read `docs\SPACEDOCK_MEASUREMENTS.txt`.

- No ship is larger than 2,400 long (x), 1,056 wide (y) and 706 high (z), in map units. This is the owner's limit. It is
  raised only on his word, never to make a design fit: make the design smaller.
- It holds for the whole ship as it lands, doors and ramps shut: hull, wings, engines, antennas and every brush entity.
  Leave it out of no sketch: the first SMAK plan (`smak sketch`, `carve`, `writeMap`) already keeps inside it.
- SMAK does not know this limit. Its checks (`checkPlan`, `check`, `map-check`) pass a ship of any size.
- After each compile run `node export-map\shipsize.mjs <ship.bsp>`. FAIL means the ship is not used, installed or shown as
  finished. A build script calls `checkShip()` from that file and stops by itself. Without a name it checks every ship in
  `H9XASH\ts\maps\ships`.
- A pad or hangar for every ship is at least that large (`info_h9_dock`, size "2400 1056 706").
- When SMAK work on a ship is given to another agent, these numbers and the check go into its task.

## Client testing: always with r_speeds

Every test session that runs a game client (a capture client, a listen server, a scripted run) starts the client with
`+r_speeds 1` (and `+cl_showfps 1`), so wpoly, epoly and fps are on screen and in the log. This is the owner's rule.

- Report the numbers with the result: fps, wpoly, epoly, models, for each view checked, under `h9_newrenderer 0` and `1`.
- On a big map (h9_st_rustwater and the like) always include the worst view: from the MSR spawn looking north across the
  valley. That is where the new renderer's epoly climbs toward half a million and the frames drop.
- A change that touches drawing, models, maps or view distance shows the before and after numbers from the same views.
- Close the client and its server when the run ends, even when it fails (a hard timeout in the harness).

## General project rules

- Test everything where able, and prefer a test that can fail over a claim that
  it works. Where a suite exists, run it and quote the count: h9web is
  `cd h9web && node --test --test-timeout=30000 "test/*.test.js"` (504 tests,
  about 23 s). A plugin is proved by `amxxpc.exe` from
  `H9XASH\ts\addons\amxmodx\scripting` -- NOT `compts`, which is AMX Mod X 1.8.1
  with `MAX_PLAYERS 32` and misleads in both directions. A PowerShell script by
  `[System.Management.Automation.Language.Parser]::ParseFile`. Where nothing
  covers it, write the smallest test that would have caught the mistake, or lift
  the function out and exercise it with stubs -- failure paths especially, since
  those are the ones nobody runs until they matter.
  On 2026-11-19 this caught, in one afternoon: a maintenance gate that blocked
  the very endpoint the web server asks about (so closing the site would have
  broken it instead of closing it), an `app.js` crash from treating a mount map
  as a folder path, and a doubled index whose `size` quietly stopped meaning what
  its callers thought. None were hypothetical; none would have been found by
  rereading the diff.
- Never `git commit` anywhere in this project (including inside the
  `xash3d-fwgs` submodule or a bump of its pinned commit) without the user's
  separate, explicit permission for that specific commit. An approved plan is
  not that permission.
- No backup copies of text files (source, scripts, docs, configs): git is the
  backup. Only a binary being replaced (a DLL, EXE, AMXX or the like) may keep
  one beside it: `<file>.bak_<short description>`.
- One heavy job at a time on this machine: engine, AMX Mod X, RCBot and reTS
  builds, build.bat, export.bat, map compiles and test servers. Only one agent
  holds the build lock, `<temp>\HEAVY-JOB.lock`, unless told otherwise. Create
  it atomically (fail if it exists) in the same step that starts the job, write
  who, what and when in it, and delete it when done. If it exists, wait and
  check again every few minutes; never start a heavy job while another holds
  it, and never take it over. Maps compile at `-threads 6` (the user's rule after a thermal
  shutdown at an honoured `-threads 8` on 2026-11-02).
- Every new agent working with this codebase asks where its temporary files
  (work folders, builds, caches, downloads, test copies) will be stored
  before it proceeds. Never assume %TEMP% or C:; drive space differs per
  machine and C: may be a small SSD.
- Licenses: LICENSE.md at the root says which license covers which folder (the GPLv3 over the gamemode plugin code and the code
  around it, the Half-Life SDK license over the mod code in reTS/ and its built libraries only; MIT and Apache 2.0 parts beside
  them), and THIRD_PARTY_LICENSES/ holds a copy of each third-party license text. Whenever anything comes in from another project
  (code, a library, a tool, a model, a sound, a data file, a patch to its source):
  1. Find its license first, before the file goes in. No license file or header means no permission: stop and ask the owner.
  2. It may join the plugin side (plugins, h9web, p2p, tools, docs, ...) only if the license is compatible with the GPLv3: MIT,
     BSD, zlib, Apache 2.0 and the GPLv3 itself are. GPLv2-only, non-commercial, no-redistribution, "attribution and no
     modification" and unlicensed material are not: stop and ask the owner rather than adding it.
  3. Never put GPLv3 code, or anything whose license is not free-of-charge-compatible with the Half-Life SDK license, into
     reTS/ (the mod code), and never copy Half-Life SDK code out of reTS/ into the plugin side: the two stay separate.
  4. When it is compatible and goes in, in the same piece of work: its license text sits beside it, a copy goes into
     THIRD_PARTY_LICENSES/, and LICENSE.md gets its row (what it is, where it lives, which license). A removed component loses
     its row. A part of the repository that is another project's own repository is a git submodule, as SMAK and the pristine-upstream `xash3d-fwgs` engine are.
  5. If the license does not fit, say so in plain words to the owner and do not add the file.
- Every cvar added for any reason, on the engine side (a patch's `Cvar_Get` or `CVAR_DEFINE`), the module side (reTS) or the
  plugin side (an AMX Mod X `register_cvar`), is listed in `CVARS.md` in the same piece of work, in parity with
  `docs\COMMANDS.txt` and the shipped config that sets it: its row in COMMANDS.txt, its line and its comment in the config
  (`ts_matchmode.cfg`, `ts_assault.cfg`, `arp.cfg` and the others), and its row in CVARS.md all carry the same default and the same
  meaning. `CVARS.md` is written by `python tools\gen_cvar_index.py` from the sources, the config comments and the COMMANDS.txt
  rows, so write the cvar's COMMANDS.txt row and config comment first and then run the tool; a cvar left undocumented shows as
  "(no description yet)", and `--check` exits 1 when CVARS.md is out of date. A removed or renamed cvar leaves all three. A cvar the
  tool cannot see (a registration in a form it does not read) is taught to the tool, never added to CVARS.md by hand.
- A third-party file (a binary, an include, a data file) ships with its license beside it,
  in every folder that holds a copy: `easy_http_LICENSE.txt` next to AmxxEasyHttp's module,
  CA bundle and include (compts, H9XASH, the Steam install, the git copy), and
  `linux\LICENSE-AMXXEASYHTTP.txt` and `linux\LICENSE-AMBUILD.txt` for the Linux build's own.
  A new third-party file brings its license text with it. A third-party binary carries no
  `.patch` note (`tools\patch-notes-map.json`, binariesWithoutNotes); a rebuilt or changed one does.
- The Linux server build is `build-linux.cmd` (the WSL2 distro `h9build`; it is a heavy job and
  takes the lock); `H9XASH-linux\` is its git-ignored output and `stage-h9xash` packs it. It runs in
  tandem with the web sync (the section above says when and how).
  Pinned downloads (easy_http) are checked against the SHA-256 in `linux\build-linux.sh`.
- Two pitfalls, each with a check (`docs\PITFALLS.txt`): a model the client draws uses attachments 0 to 3 only (the client
  has four slots; more are the server's alone), `python tools\studio_attachments_check.py`; and a plugin's own user message is
  begun with `engfunc(EngFunc_MessageBegin, ...)`, never `message_begin` (Metamod-R knows only the game DLL's messages, so AMX
  Mod X refuses it, and `get_user_msgid` of such a name answers 0), `python tools\amxx_msgbegin_check.py`. A crash report names
  the module where the process ended, not always what ended it: read the dump in `%LOCALAPPDATA%\CrashDumps`.
- A plugin, module or preset-list change ships with its hash: `build.bat` rewrites
  `H9XASH\presets\official-preset.json` (`tools\preset-check.mjs --write`); commit it with
  the `.amxx` files (the workflow `preset-hash.yml` fails otherwise). The site's official plugin
  list goes with the release, never by hand and never left for later: see the next bullet
  (`docs\H9_PRESENCE.txt` 4d). The build's version is `VERSION` in
  `ts_matchmode.sma` (what the plugin registers, so what the site lists): bump it with the update.
  `stage-h9xash.ps1` does the bump and the hashes itself when it packs the ZIPs
  (`tools\release-prepare.mjs`, `docs\H9_RELEASE.txt` 5): a changed plugin or module since the last
  staged package raises the build by one, runs `build.bat` and `export.bat` under the heavy-job
  lock and writes the presets; `-NoPrepare` skips it, `-DryRun` only says what it would do. The
  join gate's release (`h9_release.txt`) IS the build (the same versioning, `1.64`, not a date since 1.64): it writes it with every bump, and
  `tools\release-check.mjs` fails when it is not the build (`node tools\release-prepare.mjs --release` makes it so). A new build is therefore a new gate: players on
  an older build are refused until they update. Never edit `h9_release.txt` by hand (`docs\H9_RELEASE.txt`, 2).
- `.\ship.ps1` runs a whole release in order (engine, plugins and the build number with the join gate's release, linux, export, web client, deploy, a check of the host's game
  server), each step gated by `[ship]` in `packaging.ini`; `-WhatIf` shows the plan, `-From <step>` continues after a failure, `-UpdateServer` also updates the host's game
  folder (stopped server). It commits and pushes nothing. `docs\SHIP_A_VERSION.txt` is what to read when a step stops.
- `.\ship-status.ps1` says where a running release is, so no agent has to guess: the active step, how long it has been quiet, the heavy lock's holder, what the
  step is building, and the tail of that step's log. It reads only and is safe to run at any moment, from a subagent too. `-Json` is the machine form (`state`,
  `activeStep`, `quietForMin`, `lockHeld`, `busyProcesses`, `vctipHolding`, `failure`, `steps`, `tail`), `-Tail <n>` shows more of the active log, `-Dir <folder>`
  an older run, `-StaleMinutes <n>` how long quiet counts as stalled. STATE (running, stalled?, failed, done) comes from the heavy lock and the log's freshness,
  never from finding the `ship.ps1` process: a runner can start it under a command line that does not name it, and an earlier version that looked for the process
  reported "done" in the middle of a run. A `stalled?` with `vctipHolding` is the MSVC trap -- `Stop-Process -Name vctip -Force` frees the build pipe.
  `ship.ps1` writes each step to `<temp>\ship-<time>\<step>.log` and flushes it line by line, so a ten-minute step can be watched while it runs.
- `.\deploy-vps.ps1` ends with `.\verify-release.ps1`: the new build must be in the updater's manifest, the host's build file, THE SERVER LIST BOT'S ABOUT ME (the bot follows
  the build file, so a version increase updates it; nothing is done by hand), the versioned downloads, the join gate and the host's game folder (WARN until
  `update-game.ps1 -Apply` has run there). Read its PASS/WARN/FAIL lines in the report; a FAIL makes the deploy exit 1.
- A release goes to havoc9.org with `.\deploy-vps.ps1` (`packaging.ini` says what it does): it stages the
  client packages as LISTS (no ZIP is built on this PC; the version bump and the presets come with the stage), packs the Windows host package (the host installs it; it is NEVER in the downloads' file index), and delivers over
  SSH only what changed (`vps\windows\delta.py`: the client ZIPs and the web client are built on the host, which keeps the compressed form of every file it has zipped
  from recipes), the updater's files, and THE BUILD'S OFFICIAL PLUGIN LIST. That list (`tools\preset_bundle.py`:
  every game mode, the Windows and the Linux build, plus the plugins of the default `plugins.ini` on the
  shared list) is built and sent with every release and imported by the host's `receive-deploy.ps1`
  (`preset-seed.js --import-bundle`, adds only). A rebuilt plugin has a new hash, so a release without its
  list leaves its own servers "not authenticated" on the site: whenever the version goes up and the ZIPs are
  staged, the list goes to the site in the same delivery. `[deploy] preset = 1` stays on; a delivery that
  ends in `[FAIL] the plugin list was not imported` is not done. If a release is ever delivered in pieces
  by hand, the list is one of the pieces: `python tools\preset_bundle.py --h9xash H9XASH --linux
  H9XASH-linux --out F`, then on the host `node h9web\modules\presence\bin\preset-seed.js --import-bundle F
  --config C:\havoc9\etc\config.json`. Check it: the site's servers page shows a server of this build as
  `ok`, "the official preset".
- `ts_matchmode.sma` changes build+deploy via `build.bat`; confirm `Deployed:
  N Failed: 0`. Engine changes build via `xash3d-h9-patches\xash.bat` (full
  rebuild, applies/verifies the whole patch chain above), then `export.bat`
  to propagate into `H9XASH\`, then `node tools\webclient-sync.mjs` so the web
  client follows, then `build-linux.cmd -Stage` so the Linux build follows (the
  two sections above).
- No Unicode / non-ASCII in `.dm`-adjacent... n/a for this project, but: no
  em dashes or other non-ASCII punctuation in source files the toolchain is
  touchy about -- use `--` instead, consistent with the style already in
  this codebase's own comments.
- A full server/client restart is generally required to pick up engine or
  plugin rebuilds -- don't assume a running instance hot-reloads either one.
