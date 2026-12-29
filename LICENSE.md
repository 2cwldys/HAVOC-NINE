# Licensing: which license covers which part of this repository

This file says which license applies to which folder, and why two of them are kept apart. It states what the
maintainers intend and how they keep the code separate. It is not legal advice.

The repository root carries no license text: neither the GPLv3 nor the Half-Life SDK license is placed there, because
neither covers the repository as a whole. This file is the root's statement of licensing. Each license text sits in the
folders it covers, and the license texts of other people's work are gathered in [THIRD_PARTY_LICENSES/](THIRD_PARTY_LICENSES/).

## The short version

| Part | License | Where the license text is |
|---|---|---|
| **The gamemode plugin code** (the game modes and everything H9 wrote around them) | **GPLv3** | `LICENSE-GPLV3.txt` in the plugin folders: `src/`, `AMXMODX/plugins/`, `H9XASH/ts/addons/amxmodx/scripting/`; and in the folders of the code that serves the plugins: `h9web/`, `p2p/`, `serverlist-bot/`, `tools/`, `agents/`; and the adventure mode's Metamod plugin, `msscript/` (see [the adventure mode](#the-adventure-mode-msscript-and-retscl_dllms) below) |
| **The mod code** (the game and client libraries of the mod) | **Half-Life SDK license**: free of charge only, and the license text goes with every distribution. **Not GPLv3.** | [reTS/LICENSE](reTS/LICENSE), and a copy beside the built libraries in `H9XASH/ts/dlls/` and `H9XASH/ts/cl_dlls/` |
| **MIT and Apache-2.0 components** (permissive licenses) | **MIT** or **Apache License 2.0**, each as its author gave it. Both may be included in a GPLv3 project (Apache 2.0 is compatible with the GPLv3, not with the GPLv2), so they sit beside the GPLv3 code without a conflict | beside each component, listed below |
| **Other people's work** | each keeps its own license | beside it, and gathered in [THIRD_PARTY_LICENSES/](THIRD_PARTY_LICENSES/) (the list is below) |

The plugin code is the AMX Mod X plugins (`ts_matchmode`, `ts_assault`, `ts_ctf`, `ts_uplink`, `ts_survival`,
`ts_mechwarrior`, `ts_rtv`, `ts_advertise`, the `h9_*` plugins, `tsrp_roambots`, ...) with their configs and presets
and H9's own additions to Apollo RP. The mod code is `reTS/` (`dlls/`, `cl_dll/`, `common/`, `pm_shared/`, ...) and what
is built from it: `H9XASH/ts/dlls/mp.dll` and `H9XASH/ts/cl_dlls/client.dll` (with their `.patch` notes and `.so` builds).

So: the GPLv3 is over the gamemode plugin code, and the Half-Life SDK license pertains to the mod code only.
The one does not reach into the other.

## Older revisions

The history of this repository is long and is not rewritten. Older revisions carried a license file at the root and a
README line that named the GPLv3 for the project as a whole. That was never the intent: it stood until the difference
between the two licenses was noticed, and the licenses were then placed in the folders where the work they cover is,
not over the whole codebase. The scope stated here is the maintainers' statement for every revision: legally the
Half-Life SDK license applies to the mod work, and the GPLv3 applies to the gamemode code, the scripts and the code and
data around them. The mod code was never anything but a work built on Valve's SDK and under its terms; nothing in the
history relicenses it. Where an older revision says otherwise, this file says what was meant.

## Why they are kept apart

The Half-Life SDK license lets you modify and distribute the SDK and a mod built on it, but only for free, and it
requires its own license text with any distribution. The GPLv3 lets anyone use, change and redistribute the work
on any terms they like (a fee included) and forbids adding restrictions of its own. Those two sets of terms cannot
be satisfied by one and the same work, so code under the one license must not be combined with code under the
other. The project therefore keeps them as two separate bodies of code.

## How the separation is kept

- The plugins are separate programs. They are AMX Mod X scripts run by AMX Mod X's own virtual machine, and they
  meet the mod only at run time, through the interfaces the game engine and AMX Mod X offer: user messages, console
  variables and commands, client commands, AMX Mod X's modules and their natives, and data files. They are not
  linked with the mod's libraries and the mod's libraries do not contain them.
- No Half-Life SDK source is copied into a plugin, a tool or a page, and no GPLv3 code is copied into `reTS/`. A
  number both sides need (a weapon id, a message name) is written down on each side on its own.
- A change that would need a file to be shared by both sides is raised with the maintainers first; it goes in
  neither tree until the license of that file is settled.
- The compiled plugins (`.amxx`) are GPLv3 and their source is in this repository. The compiled mod libraries
  (`mp.dll`, `client.dll`) are under the Half-Life SDK license and are free of charge only.

## The adventure mode: msscript/ and reTS/cl_dll/ms/

The adventure mode (adv_ maps: classes, rolled gear, shields, strikes) is two bodies of code kept apart in the same way
as above, plus scripts and models from Master Sword Classic. Its credits are in [msscript/CREDITS.md](msscript/CREDITS.md).

| Part | Where | License | Where the license text is |
|---|---|---|---|
| **msscript**, the Metamod plugin that runs Master Sword Classic's script engine and systems in TS | `msscript/` (`src/`, `tools/`, `test/`, `maps/`, `models/*.mjs`, `icons/`, `sounds/`) | **GPLv3**. Its interpreter, character, monster and helper code is copied from Master Sword Classic's source as published by BerntA ([BerntA/MasterSwordClassic](https://github.com/BerntA/MasterSwordClassic), GPLv3) and every change is fenced and marked; the rest is H9's own. It is built against Metamod-R's headers (GPLv3). It sits on the plugin side and is never linked into `reTS/` | `msscript/LICENSE-GPLV3.txt`; Classic's text in `THIRD_PARTY_LICENSES/MasterSwordClassic-BerntA-GPLv3.txt` |
| Half-Life SDK files inside msscript | `msscript/include/sdk/`, and the Valve-headed files Classic's tree carries (`msscript/src/compat/` headers such as `cbase.h` and `util.h`; `msscript/src/monsters/animating.cpp`, `animation.cpp`, `combat.cpp`, `soundent.cpp`) | **Half-Life SDK license**, as their Valve headers say. They came with Classic's GPLv3 tree, as Metamod-R and AMX Mod X carry the engine headers. **Open question for the maintainers**: the four `.cpp` files are more than interface headers (see "How the separation is kept") | `THIRD_PARTY_LICENSES/MasterSwordRebirth-HalfLife1SDK-LICENSE.txt` (the same SDK text), `reTS/LICENSE` |
| **Master Sword Classic's scripts, unchanged** (the bases, effects, projectiles and starting items that ours include or name) | `msscript/scripts-classic/`, a folder of their own so that it can be dropped as a whole | **No license yet.** Copied byte for byte from the scripts Classic installs, published by MSRevive as [MSCScripts](https://github.com/MSRevive/MSCScripts), which carries no license file. MSRevive has been asked for one. They are included at the H9 maintainers' discretion until MSRevive answers, and will be removed or relicensed as MSRevive decides. Without them, `MSSCRIPT_SCRIPT_DIRS` can point the tools at a checkout of Classic's scripts | none yet; `msscript/scripts-classic/README.txt`, [msscript/CREDITS.md](msscript/CREDITS.md) |
| **The adventure's scripts** (monsters, items, the player, chests) | `msscript/scripts/` | H9's own scripts are GPLv3. The Master Sword scripts edited for HAVOC 9 among them are copies of MSCScripts' and carry **the same pending question**: included at the H9 maintainers' discretion until MSRevive answers | `msscript/LICENSE-GPLV3.txt` for H9's own; [msscript/CREDITS.md](msscript/CREDITS.md) |
| **The adventure's monster models** (mutant, crawler drone, flying drone, spider mech, the boss mech) | `msscript/models/monsters/` | **GPLv3**: re-skins of Master Sword Classic's models ([MSRevive/assets](https://github.com/MSRevive/assets), GPLv3), repainted with SMAK | `msscript/models/monsters/LICENSE-MSRevive-assets-GPLv3.txt`, `THIRD_PARTY_LICENSES/MSRevive-assets-GPLv3.txt`, `msscript/models/NOTICE.txt` |
| **The robot grunt** and **the item models** (baton, machete, combat knife) | `msscript/models/monsters/robot_grunt.mjs`, its input `msscript/models/monsters/robot_grunt_src/msrdroid_bot.mdl` (our robot mesh and paint on merc's skeleton and animations, `ORIGIN.txt` beside it) and its built model; `msscript/models/built/msscript/` | Our meshes and paint (GPLv3) on The Specialists' skeletons and animations: the robot on the "merc" player model's (Morfeo and Omega), the items on TS's `v_katana`, `v_sealknife`, `p_katana`, `p_sealknife`. **Open question**: merc's readme asks that the model is not modified or used in another mod without permission, and none is on file | `msscript/models/monsters/merc.txt`, `THIRD_PARTY_LICENSES/TheSpecialists-merc-model-README.txt`, `msscript/models/NOTICE.txt` |
| **The Cyclopus and the Insane Cancer** (two bosses for adventure maps) | the built models `msscript/models/monsters/built/msscript/monsters/cyclopus.mdl` and `insanecancer.mdl`, made by `msscript/models/monsters/mwords.mjs` | Cyclopus and Insane Cancer models by Thomas von Winkler (thomasvonwinkler; signed made_by_winkler, www.specialistsmod.net.ru), provided by the owner in the pack mwords.rar. No licence text came with them. Player models of The Specialists, on TS's player animations; H9 only raised them to stand on their feet | `msscript/models/monsters/winkler.txt`, `THIRD_PARTY_LICENSES/winkler-models-NOTICE.txt` |
| msscript's own sounds and item pictures | `msscript/sounds/` (synthesized by `make_sounds.mjs`), `msscript/icons/` (rendered by `make_icons.mjs` from the items' ground models) | GPLv3 (H9's own; the pictures show the models above and Classic's GPLv3 item models) | `msscript/LICENSE-GPLV3.txt` |
| msscript's stand-ins for Half-Life's files | `msscript/sounds/replacements/` (made by `msscript/sounds/make_replacements.mjs`) | GPLv3, H9's own: synthesized from nothing under the names of the Half-Life sounds and the sprite (`xflare1.spr`) that Classic's scripts name and H9's valve folder lacks. Only each original's length, rate and looping were read, as numbers. No file of Valve's is shipped | `msscript/LICENSE-GPLV3.txt` |
| **The adventure's client code** (character screen, shield bar, weapon slots, event log, ability meters, boss bar) | `reTS/cl_dll/ms/`, and hook lines in `reTS/cl_dll/` and `reTS/dlls/subs.cpp` | **Half-Life SDK license**, as the rest of `reTS/`. H9's own code, except the character screen, which is ported from Master Sword Rebirth's client ([MSRevive/MasterSwordRebirth](https://github.com/MSRevive/MasterSwordRebirth), Half-Life SDK license). No GPLv3 code, from msscript or from BerntA's tree, is in it | `reTS/LICENSE`; `THIRD_PARTY_LICENSES/MasterSwordRebirth-HalfLife1SDK-LICENSE.txt` |
| adv_mars and the test maps' sources | `msscript/maps/` | GPLv3 (H9's own sheets and build scripts, run with SMAK's forge). The compiled map uses TS's and H9's WAD textures, which keep their makers' terms | `msscript/LICENSE-GPLV3.txt` |

The music of a strike is chosen by name from `sound/music/` (the map's `ms_music` key and the `music` keys of its arenas,
bosses and holds); the adventure adds no music file. Five tracks there (`itsadream`, `ihateher`,
`fivefingers`, `deadinsects`, `twoplustwo`) are from the 1984 movie Nineteen Eighty-Four. The others were added to H9 earlier and have no license on file; adv_mars uses
five of them (`rachels_song`, `clubbedtodeath_ii`, `supression`, `grammaton_cleric`, `equilibrium`).

## MIT and Apache 2.0: permissive licenses the GPLv3 can contain

MIT and Apache 2.0 let their code be used, changed and redistributed, in a GPLv3 project too, as long as their
copyright notices and license texts stay with them. They are kept separate from the two bodies of code above: each
component keeps its own license text beside it, and is not relicensed.

| License | Component | Where |
|---|---|---|
| MIT | **SMAK**, the map kit (git submodule of [deoroot/SMAK](https://github.com/deoroot/SMAK)) | `SMAK/` |
| MIT | **emsdk**, the Emscripten SDK scripts that install the web client's toolchain (Emscripten authors) | `emsdk/LICENSE` |
| MIT | **compts**, the Elo plugin backend (Xjiro) | `compts/LICENSE.MD` |
| MIT | **AMD FidelityFX Super Resolution 1** (the scene upscaler in the engine patch) | `H9XASH/ref_gl.FSR1-LICENSE.txt` |
| MIT | **ONNX Runtime** (Microsoft; runs the speech model) | `H9XASH/ts/h9tts/bin/LICENSE-onnxruntime-mit.txt` |
| Apache 2.0 | **Kokoro** speech model and voices (hexgrad) | `h9tts/LICENSE-kokoro-apache-2.0.txt`, `H9XASH/ts/h9tts/` |
| Apache 2.0 | **misaki**, the phoneme dictionaries and algorithm (hexgrad) | `h9tts/LICENSE-misaki-apache-2.0.txt`, `H9XASH/ts/h9tts/` |
| Apache 2.0 | **hyperframes**, HTML-to-video rendering (git submodule of [heygen-com/hyperframes](https://github.com/heygen-com/hyperframes)) | `hyperframes/LICENSE`, `THIRD_PARTY_LICENSES/hyperframes-Apache-2.0.txt` |
| MIT | **ES**, the command line for Everything (git submodule of [voidtools/ES](https://github.com/voidtools/ES)) | `ES/LICENSE`, `THIRD_PARTY_LICENSES/ES-MIT.txt` |
| MIT | **TripoSR**, code and weights (Tripo AI and Stability AI), the optional 3D guess of H9 Model Generator: NOT in the repository, fetched by `tools/model_generator/setup.cmd` / `setup.sh` only after a yes (see below) | `THIRD_PARTY_LICENSES/TripoSR-MIT.txt`, `THIRD_PARTY_LICENSES/H9_MODEL_GENERATOR_TRIPOSR.txt` |
| MIT | **DeltaPatcher**, the download, checks and signatures of Browse Content's mods, inside H9XASH-Updater (git submodule of [2cwldys/deltapatcher](https://github.com/2cwldys/deltapatcher), v0.3.1 and its file check) | `tools/deltapatcher/LICENSE`, `THIRD_PARTY_LICENSES/DeltaPatcher-MIT.txt` |
| MIT | **llama.cpp** (ggml authors), the optional local model server of the cvar helper: NOT in the repository, fetched by `tools/cvar_agent/install.cmd` / `install.sh` only after a yes, at a pinned release and SHA256 | `tools/cvar_agent/licenses/llama.cpp-LICENSE.txt`, `THIRD_PARTY_LICENSES/llama.cpp-MIT.txt` |
| Apache 2.0 | **nomic-embed-text v1.5** (Nomic AI), the cvar helper's optional model: NOT in the repository, fetched the same way | `tools/cvar_agent/licenses/Apache-2.0.txt`, `THIRD_PARTY_LICENSES/nomic-embed-text-Apache-2.0.txt` |
| Apache 2.0 | **rust-blender-mcp**, an MCP server that drives a live Blender, for fixing an H9 Model Generator body by hand (git submodule of [EL4CTEO/rust-blender-mcp](https://github.com/EL4CTEO/rust-blender-mcp), v0.5.7) | `rust-blender-mcp/LICENSE`, `THIRD_PARTY_LICENSES/rust-blender-mcp-Apache-2.0.txt` |
| CC0 1.0 | **MakeHuman's base body** (base mesh, targets, rig and weights from MPFB's assets), the start of H9 Model Generator's optional `--shape blender`: NOT in the repository, fetched by `setup.cmd` / `setup.sh --with-blender` (see below); MPFB's code (GPLv3) is not used | `THIRD_PARTY_LICENSES/MakeHuman-assets-CC0.md`, `THIRD_PARTY_LICENSES/H9_MODEL_GENERATOR_BLENDER.txt` |

Other permissive files keep their notices beside them too: **AsmJit** (zlib license, `AMXMODX/extern/asmjit/`) and
Microsoft's **WebView2** loader (`H9XASH/h9webview.WebView2-LICENSE.txt`).

**The web client** (`webclient-bin/`, and `webclient-build/` when it is built) is compiled with **Emscripten** 6.0.12. Its
JavaScript (`engine/xash.js`) carries Emscripten's runtime library code, and its WebAssembly files link the system
libraries Emscripten provides (musl libc, LLVM's libc++ and compiler-rt, and others). Emscripten is under the MIT license
and the University of Illinois/NCSA license, both permissive and both compatible with the GPLv3; its own text is
[THIRD_PARTY_LICENSES/Emscripten-LICENSE.txt](THIRD_PARTY_LICENSES/Emscripten-LICENSE.txt). The libraries it links keep
their own permissive licenses, which ship in the Emscripten release that `build-webclient.ps1` fetches (under
`emscripten\system\lib\`). None of it is relicensed.

## Third-party license texts, gathered

[THIRD_PARTY_LICENSES/](THIRD_PARTY_LICENSES/) holds a copy of each license text below. The originals stay beside the code.

| File | What it is for | License |
|---|---|---|
| `AMXModX-LICENSE-INFORMATION.txt` | AMX Mod X (AMXMODX/) | GPLv3 with the AMX Mod X module exception |
| `AMXModX-ACKNOWLEDGEMENTS.txt` | AMX Mod X (AMXMODX/) | acknowledgements of AMX Mod X's own third-party code |
| `Metamod-R-GPLv3.txt` | Metamod-R (metamod-r/) | GPLv3 |
| `HLFC-GPLv2.txt` | HLFC (HLFC/) | GPLv2 |
| `SDHLT-goldsrc-net-LICENSE.md` | SDHLT map compilers (export-map/sdhlt-goldsrc-net/) | GPL with the Valve SDK and id Software terms its text names |
| `SDHLT-v1.3.1-xash-LICENSE.md` | SDHLT map compilers, Xash build (export-map/compilers-xash/) | GPL with the Valve SDK and id Software terms its text names |
| `Stripper2-GPLv2.txt` | Stripper2, the GoldSrc entity stripper (Stripper2/) | GPLv2 (or newer) |
| `SMAK-MIT.txt` | SMAK, the map kit (git submodule of deoroot/SMAK) | MIT |
| `ES-MIT.txt` | ES, the command line for Everything (git submodule of voidtools/ES) | MIT |
| `ClamAV-GPLv2.txt` | ClamAV, the scanner of Cisco Talos (git submodule of Cisco-Talos/clamav, at `tools/clamav/`): its source for reference, a program of its own that is neither built nor shipped here | GPLv2 |
| `DeltaPatcher-MIT.txt` | DeltaPatcher, the mod downloads of H9XASH-Updater (git submodule of 2cwldys/deltapatcher, at `tools/deltapatcher/`) | MIT |
| `compts-MIT.md` | compts, the Elo plugin backend (compts/) | MIT |
| `b2executable-GPLv3.txt` | b2executable, the batch-to-exe converter (git submodule of julianollivieira/b2executable, at `bat2exe/`) | GPLv3 |
| `AMD-FSR1-MIT.txt` | AMD FidelityFX Super Resolution 1 (the scene upscaler) | MIT |
| `ONNX-Runtime-MIT.txt` | ONNX Runtime (speech) | MIT |
| `ONNX-Runtime-ThirdPartyNotices.txt` | ONNX Runtime (speech) | notices of ONNX Runtime's own third-party code |
| `Kokoro-Apache-2.0.txt` | Kokoro speech model and voices (hexgrad) | Apache License 2.0 |
| `misaki-Apache-2.0.txt` | misaki phoneme dictionaries and algorithm (hexgrad) | Apache License 2.0 |
| `h9tts-NOTICE.txt` | the speech package (h9tts/) | notice of the speech package |
| `Microsoft-WebView2-BSD.txt` | WebView2 loader (H9XASH/) | Microsoft's BSD-style license |
| `AsmJit-zlib.md` | AsmJit (AMXMODX/extern/asmjit/) | zlib |
| `PCRE-LICENCE.txt` | PCRE (AMXMODX/tools/pcre/) | PCRE's BSD-style licence |
| `AmxxEasyHttp-LICENSE.txt` | AmxxEasyHttp module (the easy_http files) | AmxxEasyHttp's own license text |
| `AMBuild-LICENSE.txt` | AMBuild (the Linux build) | AMBuild's license |
| `Emscripten-LICENSE.txt` | Emscripten, the web client's compiler and runtime (`webclient-bin/`) | MIT and University of Illinois/NCSA |
| `Emscripten-emsdk-MIT.txt` | emsdk, the Emscripten SDK scripts (`emsdk/`) | MIT |
| `TripoSR-MIT.txt` | TripoSR's code and weights, fetched by H9 Model Generator's setup on request (`tools/model_generator/model/triposr/`) | MIT |
| `llama.cpp-MIT.txt` | llama.cpp, the cvar helper's model server, fetched by its install on request (`tools/cvar_agent/runtime/`) | MIT |
| `nomic-embed-text-Apache-2.0.txt` | nomic-embed-text v1.5 (Nomic AI), the cvar helper's model, fetched by its install on request (`tools/cvar_agent/models/`) | Apache License 2.0 |
| `H9_MODEL_GENERATOR_TRIPOSR.txt` | what H9 Model Generator's optional TripoSR step fetches: TripoSR, the DINO ViT-B/16 configuration, CPU torch and the Python packages, each with its licence and source | MIT, Apache License 2.0, BSD-3-Clause; PSF-2.0 for typing_extensions; Intel's redistributable terms for the OpenMP runtime inside the torch wheel; with an NVIDIA card, NVIDIA's CUDA EULA and cuDNN licence for the libraries inside the CUDA build of torch |
| `H9_MODEL_GENERATOR_POSE.txt` | what H9 Model Generator's optional pose step fetches: Google's BlazePose model (pose_landmarker_full.task) and the LiteRT runtime that runs it; Google's MediaPipe library is not used | Apache License 2.0 |
| `H9_MODEL_GENERATOR_BLENDER.txt` | what H9 Model Generator's optional Blender body fetches and uses: the portable Blender 5.3.1, MakeHuman's base body (MPFB's assets), and the two submodules rust-blender-mcp and sculta | GPL-2.0-or-later (Blender, a program of its own), CC0 1.0 (the base body), Apache License 2.0 (rust-blender-mcp), GPLv3 (sculta) |
| `MakeHuman-assets-CC0.md` | MakeHuman's base body, fetched by H9 Model Generator's setup on request (`tools/model_generator/model/base/`) | CC0 1.0 Universal |
| `rust-blender-mcp-Apache-2.0.txt` | rust-blender-mcp, the Blender MCP server (git submodule of EL4CTEO/rust-blender-mcp, at `rust-blender-mcp/`) | Apache License 2.0 |
| `sculta-GPLv3.txt` | sculta, a code-driven hard-surface modelling engine kept for later gear and props (git submodule of wrong-nebula/sculta, at `sculta/`) | GPLv3 |
| `lmstudio-mcp-NOTICE.txt` | the local agent scripts (`agents/lmstudio-mcp/`): the npm packages their installer fetches, and LM Studio itself, which that installer offers to download from [lmstudio.ai](https://lmstudio.ai/) under its own [app terms](https://lmstudio.ai/app-terms) | MIT and Apache License 2.0 for the packages; LM Studio is not part of this repository and keeps its own terms |
| `OFL-Orbitron.txt`, `OFL-Rajdhani.txt`, `OFL-ShareTechMono.txt` | the website's three typefaces (`havoc9.org/assets/fonts/`), served from the site; and the same three in the game, the .ttf files Strategy mode's screens are drawn in (`H9XASH/ts/resource/fonts/h9ui/`, from `xash3d-h9-patches/overlay/ts/resource/fonts/h9ui/`; Orbitron Bold from The League of Moveable Type, whose licence text sits beside it) | SIL Open Font License 1.1 |
| `stb_truetype-MIT-or-PublicDomain.txt` | stb_truetype 1.26 by Sean Barrett, the TrueType rasteriser that bakes Strategy's glyph atlases (`reTS/cl_dll/third_party/stb_truetype.h`, built into client.dll) | MIT or public domain (either) |
| `Asset-PPSh-41-ATTRIBUTION.txt` | PPSh-41 weapon models (zillious) | Creative Commons, attribution |
| `Asset-LaserRifle-ATTRIBUTION.txt` | laser rifle weapon models (Jett Spaulding) | Creative Commons, attribution |
| `MasterSwordClassic-BerntA-GPLv3.txt` | Master Sword Classic's source as published by BerntA, from which msscript's code is copied (`msscript/`) | GPLv3 |
| `MSRevive-assets-GPLv3.txt` | Master Sword Classic's models, sprites and sounds (MSRevive/assets): the re-skinned monsters in `msscript/models/monsters/`, and the files `msscript/tools/package.mjs` installs | GPLv3 |
| `MasterSwordRebirth-HalfLife1SDK-LICENSE.txt` | Master Sword Rebirth's client (MSRevive/MasterSwordRebirth), from which the character screen in `reTS/cl_dll/ms/` is ported | Half-Life 1 SDK license |
| `winkler-models-NOTICE.txt` | the Cyclopus and Insane Cancer bosses (`msscript/models/monsters/`): Cyclopus and Insane Cancer models by Thomas von Winkler (thomasvonwinkler; signed made_by_winkler, www.specialistsmod.net.ru), provided by the owner | no licence text came with them; the notice says what the files say |
| `TheSpecialists-merc-model-README.txt` | The Specialists' "merc" player model (Morfeo, Omega), whose skeleton and animations the robot grunt uses (`msscript/models/monsters/`) | the model's own readme: no reuse or modification without permission (an open question, see above) |

## Everything else

- **LM Studio** is not in this repository and is not distributed with it. The local agent scripts in `agents/lmstudio-mcp/`
  are H9's own, under the GPLv3 like the rest of the tooling, and they talk to LM Studio over a local HTTP port. Their
  installer OFFERS to download LM Studio from [lmstudio.ai](https://lmstudio.ai/); if you accept, you are using LM Studio
  under its own [application terms of service](https://lmstudio.ai/app-terms), which are between you and its makers and
  are not altered or restated by anything here. The same goes for any model you download inside it: each model carries its
  own license, and some are not free for commercial use. Nothing in `agents/` is needed to build, run or play HAVOC 9 --
  say no to the download and the rest of the project is unaffected. The npm packages the installer fetches are MIT and
  Apache-2.0 and are listed in `THIRD_PARTY_LICENSES/lmstudio-mcp-NOTICE.txt`.
- **TripoSR in H9 Model Generator** (`tools/model_generator/`) is optional and not part of this repository. The tool's
  `setup.cmd` / `setup.sh` ASK before they install it (about 3.0 GB): CPU torch and a few small packages from PyTorch's
  index and PyPI into the tool's `.venv`, and TripoSR's code (at a pinned commit), weights and configs into
  `tools/model_generator/model/triposr/`, each file checked by size and hash. TripoSR (code and weights) is MIT, the DINO
  configuration Apache-2.0, the packages MIT or BSD, with two exceptions named in
  `THIRD_PARTY_LICENSES/H9_MODEL_GENERATOR_TRIPOSR.txt`: typing_extensions (PSF-2.0, permissive) and Intel's OpenMP runtime,
  which the Windows torch wheel carries under Intel's redistributable terms and which this repository does not ship. On a
  machine with an NVIDIA card setup takes torch's CUDA build, which carries NVIDIA's CUDA runtime libraries (NVIDIA CUDA
  Toolkit EULA, redistributable components), cuDNN (NVIDIA's cuDNN licence) and zlib; those are not shipped here either. Say no
  and the tool carves the body from the outlines alone; nothing else in the project needs it.
- **The pose model in H9 Model Generator** (`tools/model_generator/`) is optional and not part of this repository either.
  Setup asks before it installs Google's LiteRT runtime and the BlazePose model file (about 28 MB, Apache-2.0); it runs on
  the processor and opens no network connection. Google's MediaPipe library, which reports usage to Google, is not used.
  `THIRD_PARTY_LICENSES/H9_MODEL_GENERATOR_POSE.txt` lists both.
- **The Blender body in H9 Model Generator** (`tools/model_generator/`, `--shape blender`) is optional and not part of this
  repository. Setup asks before it fetches a portable Blender 5.3.1 (about 430 MB, the Blender Foundation's unchanged build,
  GPL-2.0-or-later) into `tools/model_generator/model/blender/` and MakeHuman's base body (about 9 MB, CC0) into
  `tools/model_generator/model/base/`, each file checked by size and hash. Blender runs as a program of its own, started in
  the background with H9's scripts (`mg/bl/`, GPLv3); nothing of it is linked into the tool or shipped with it. If Blender is
  ever shipped beside the standalone build, its GPL text and a pointer to its source must go with it. The submodules
  `rust-blender-mcp/` (Apache-2.0, an MCP server for fixing a body by hand in a live Blender) and `sculta/` (GPLv3, kept for
  later hard-surface gear) are not run by the tool. `THIRD_PARTY_LICENSES/H9_MODEL_GENERATOR_BLENDER.txt` lists all four.
- **The website's fonts** (Orbitron, Rajdhani and Share Tech Mono, `havoc9.org/assets/fonts/`) are under the SIL Open Font License 1.1. It lets
  them be bundled and redistributed with software as separate files, and that is how they are used: data served beside the site, not part of
  its GPLv3 code, and not relicensed. Their license texts sit in that folder and in THIRD_PARTY_LICENSES/.
  The game ships the same three faces the same way, as separate font files in `ts/resource/fonts/h9ui/` with their licence texts
  beside them, read by client.dll at run time.
- **Xash3D FWGS** (the engine) is a separate, nested project: see
  [H9XASH/ENGINE_UNLICENSED.md](H9XASH/ENGINE_UNLICENSED.md). The patches in `xash3d-h9-patches/` are patches to it.
- **The Half-Life 1 SDK** is what the game libraries (`ts/dlls/mp.dll`, `ts/cl_dlls/client.dll`, built from `reTS/`) come
  from. Its licence requires that "any distribution of this SDK must include this LICENSE file", so it ships with the game
  as [H9XASH/HalfLife1SDK-LICENSE.txt](H9XASH/HalfLife1SDK-LICENSE.txt) as well as sitting at `reTS/LICENSE`.
- **AMX Mod X** (`AMXMODX/`) is GPLv3 with its module exception (its license information is in the folder); **Metamod-R**
  (`metamod-r/`) is under the GPLv3 text in its `LICENSE`; **RCBot** and `rcbot-patch/` follow RCBot's own license;
  **AmxxEasyHttp** (the `easy_http` module) and **AMBuild** carry their license beside them (`easy_http_LICENSE.txt`,
  `linux/LICENSE-*.txt`).
- **Other GPL tools stay separate programs with their own terms**: **HLFC** (`HLFC/`, GPLv2) and the **SDHLT map
  compilers** (`export-map/compilers-xash/`, `export-map/sdhlt-goldsrc-net/`, GPL with the Valve SDK and id Software
  terms their `LICENSE.md` names). They are run, never linked into the plugin code. **ClamAV** (`tools/clamav/`, a git
  submodule of [Cisco-Talos/clamav](https://github.com/Cisco-Talos/clamav), GPLv2) is not even that: only its source is named
  here. H9XASH-Updater starts the ClamAV a player has installed, as a program of its own.
- **Apollo RP** (`H9ApolloRP/`, and upstream itself unchanged as the git submodule `ApolloRP/`, pinned at the commit ORIGIN.txt
  names, from which Legacy Roleplay is built) is by the Apollo RP Team. Its repository had no license file when copied, and it ships
  here with its authors' agreement ([H9ApolloRP/ORIGIN.txt](H9ApolloRP/ORIGIN.txt)). Only what H9 added to it (`H9ApolloRP/`'s
  changes and the patches of `H9ApolloRP/legacy/`) is H9's own work, under the GPLv3.
- **Master Sword Classic** (the game, its scripts, models and sounds) is MSRevive's: its source as BerntA published it and
  its assets are GPLv3, its scripts have no license yet, and Master Sword Rebirth's client is under the Half-Life SDK
  license. What the adventure mode takes from each is in the section above and in [msscript/CREDITS.md](msscript/CREDITS.md).
- **Models, sounds and pictures** keep the terms of their makers (some are Creative Commons with attribution, see
  the `*_ATTRIBUTION.txt` files). **The Specialists 3.0** and its assets belong to their makers, and everything from
  Valve to Valve. Credits are in [creds_attribution.txt](creds_attribution.txt); the non-commercial notice is
  [NON_COMMERCIAL.MD](NON_COMMERCIAL.MD).

When a folder has a license file of its own, that file wins for that folder.
