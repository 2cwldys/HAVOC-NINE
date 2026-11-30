# GoldSrc / Half-Life Asset Toolkit

A self-contained kit for **building, compiling, viewing, and running** Half-Life
(GoldSrc) assets on Linux — models (`.mdl`), textures (`.wad`), maps (`.bsp`),
and skyboxes — plus the real engine (Xash3D-FWGS) to run a map in.

Everything here is open source or procedurally generated. **No Valve/Half-Life
game data is included or required** to boot the engine and load a map.

This README is written so another agent (or you) can reproduce the whole pipeline
from scratch. Every non-obvious gotcha I hit is written down — they are the
expensive part.

---

## 0. What's in the box

```
scripts/   all the generators + run harnesses (see each section below)
bin/       prebuilt linux-x86_64 tools: SDHLT (4), bspguy, HL gamedll (hl/client_amd64.so),
           gfx/{palette.lmp,conchars} (engine base assets)
assets/    a finished example: yardhouse.{map,wad,bsp}, gfx/env/yardsky*.tga (skybox),
           sky_sphere.{mdl,qc,smd} (animated model)
renders/   proof images (bspguy renders of the map, HLAM render of the model, skybox cross)
renders/ingame/  first-person screenshots taken by the real engine (Xash3D-FWGS)
LINKS.txt  upstream source + download URLs for every tool
```

Example deliverable `yardhouse`: a sealed outdoor yard with a brick house (gabled
roof, door, glass side windows), stone path, two bushes by the door, sun lighting
(8 RAD bounces baked), and the `yardsky` procedural skybox. It **compiles clean (no
leak)** and **runs in Xash3D-FWGS**: `scripts/run_xash.sh` walks a player through
six viewpoints and saves the engine's own screenshots to `renders/ingame/`.

---

## 1. Environment (Ubuntu 24.04 x86_64)

```bash
# toolchain
apt-get install -y build-essential cmake git python3 python3-pip
pip install numpy pillow --break-system-packages        # pip needs --break-system-packages here
# headless GL (software rendering via Mesa llvmpipe) + screen capture
apt-get install -y xvfb x11-apps imagemagick libsdl2-2.0-0 mesa-utils
```

Hard-won environment facts:
- **Single core** (`nproc`=1). Builds are slow; chunk them.
- **numpy 2.x**: use `np.ptp(a)`, NOT `a.ptp()` (removed).
- **CMake/make is resumable** across an interrupted/killed build (mtime-based) —
  **waf is NOT** (it loses its task DB on SIGKILL and recompiles from scratch).
  For any chunked/timed build, prefer CMake.
- Headless GL: `Xvfb :N -screen 0 WxHx24 +extension GLX +render` then
  `export DISPLAY=:N LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe` → GL 4.x via llvmpipe.
- **X-lock gotcha**: `kill -9` of Xvfb leaves `/tmp/.X<N>-lock`, which blocks a new
  Xvfb on display `N` (your GL app then gets no display → black screen + empty log).
  Always `rm -f /tmp/.X<N>-lock /tmp/.X11-unix/X<N>` and/or use a fresh `N`.
- Avoid `pkill -f <pattern>` to clean up — it can hang the shell if it matches a
  stuck process. Kill by PID/PGID instead.

---

## 2. Models — `.mdl` (`scripts/build_noisecube.py`, `cloud_filter.py`, `verify_mdl.py`)

GoldSrc models are **MDL v10** binaries. `build_noisecube.py` writes one directly
(no studiomdl needed): a spherified-cube mesh, per-face textures, and a looping
idle animation. Run `verify_mdl.py` to sanity-check the binary layout, then view
in HLAM (section 7).

### Seamless procedural textures (the reusable trick)
Sample a **3D** domain-warped fBm value-noise at each texel's **3D position on the
mesh** (not in 2D UV space). Because the function is continuous in 3D, textures on
adjacent faces line up with **zero seams**, and tiling artifacts disappear. Inset
UVs by 1 texel to kill bilinear bleed at face edges. (`cloud_filter.py` is the
noise; the same idea is reused for the skybox in section 6.)

### MDL gotchas that cost real time
- **`base` must be ≥ 1.** A texture/model with `base = 0` triggers `SIGFPE`
  (divide-by-zero) in the renderer. Use `base = 1`.
- **Per-mesh `numnorms` must SUM to the model's total normal count.** The renderer
  walks the normal array cumulatively across meshes in `DrawPoints`, but the
  triangle-command `normindex` is a **GLOBAL** index into that array. Get this
  wrong and normals/lighting scramble across meshes.
- Idle animation = hand-encoded `mstudioanim_t` RLE; a slow rotation loops cleanly.

---

## 3. Textures — `.wad` (`scripts/map_wad_gen.py`)

Writes a **WAD3** file of miptex textures (the format `sdHLCSG -wadinclude` embeds
into a BSP). Each entry: a `miptex` header + 4 mip levels (full, ½, ¼, ⅛) + a
256-colour palette. Key points:
- The miptex **name must match** how the `.map` references it (case-insensitive).
- The sky texture must be named **lowercase `sky`**. The compilers match it
  case-insensitively, so `SKY` compiles fine, but the engine flags sky faces with a
  case-SENSITIVE `strncmp(name, "sky", 3)` (Xash `mod_bmodel.c`; GoldSrc does the
  same). With `SKY` the sky brushes are drawn as an ordinary tiled wall texture
  instead of the skybox.
- `NULL` faces are stripped by the compiler (use for hidden faces to save polys).

---

## 4. Maps — `.map` → `.bsp` (`scripts/map_gen.py` + SDHLT in `bin/`)

`map_gen.py` emits a **Valve-220** `.map` (brush solids as plane-defined faces).
The example builds a sealed outdoor area + a house from box/wedge brushes.

### Winding / `order_face()`
A brush face's plane normal is `(p0-p1) × (p2-p1)`. Order the three reference
points so the normal points **away from the brush centroid** (outward). This
matches what ZHLT/SDHLT expect; wrong winding = inside-out brushes / leaks.

### Compile pipeline (run in the map's directory)
```bash
ulimit -s unlimited                       # RAD needs a big stack
T=/path/to/bin
$T/sdHLCSG -wadinclude yardhouse yardhouse # -wadinclude embeds textures -> standalone .bsp
$T/sdHLBSP  yardhouse
$T/sdHLVIS  yardhouse
$T/sdHLRAD  yardhouse                       # bakes lighting (we use ~8 bounces)
```
Notes:
- `g++ "error:"`-looking lines while *building* SDHLT are warning context — it links fine.
- **Leak check**: after BSP, a `.prt` (portal) file and **no** `.pts` (pointfile)
  means **no leak**. A `.pts` file = leak → the world isn't sealed; the engine will
  refuse to VIS/run it properly. Seal it with overlapping shell brushes.
- `-wadinclude <wadname>` makes the BSP self-contained ("No wad files required").

---

## 5. Skybox — 6 × `.tga` (`scripts/skybox_gen.py`)

GoldSrc skyboxes are 6 textures named `<skyname>{rt,bk,lf,ft,up,dn}.tga` in
`<gamedir>/gfx/env/`, referenced by the map's worldspawn `"skyname"` key.

The orientation/seam-matching is the hard part. **Decoded from the engine itself**
(`ref/gl/gl_warp.c` in xash3d-fwgs):
- suffix → texture slot via `r_skyTexOrder = {0,2,1,3,4,5}`, slots loaded in suffix
  order `{rt,bk,lf,ft,up,dn}`. Net result: each suffix maps to an axis whose centre
  faces `rt=+X, lf=-X, bk=+Y, ft=-Y, up=+Z, dn=-Z`.
- For an image pixel `(u,v)` (v=0 at top): `s = 2u-1`, `t = 1-2v`, then apply that
  axis's `st_to_vec` row to `[s,t,1]` to get the **exact 3D view direction** the
  engine will display there. Sample your sky function at that direction.

Doing it this way makes the skybox **correct AND seamless by construction** (no
in-engine trial-and-error). `skybox_gen.py` reuses the section-2 3D-noise for the
clouds. Write TGAs as 24-bit uncompressed, **top-left origin** (descriptor `0x20`),
BGR.

---

## 6. Viewing a model — HLAM (`scripts/run_hlam.sh`)

Half-Life Asset Manager renders `.mdl` files. It's a Qt+GL app; under Xvfb +
llvmpipe it renders headlessly and you grab the window with `xwd`. Install the
`.deb` (see `LINKS.txt`) → `/usr/bin/hlam`, then `run_hlam.sh assets/sky_sphere.mdl`.

---

## 7. Viewing a map — bspguy (`scripts/run_bspguy.sh`)

newbspguy has a **headless `screenshot` subcommand** that renders a `.bsp` via an
offscreen FBO and exits:
```bash
./bspguy screenshot /abs/path/map.bsp -count 1 -w 1280 -h 720
# -> bspguy_work/<mapname>_1.tga next to the binary
```
Camera priority: `trigger_camera` → `info_player_start` → `info_player_deathmatch`
→ any entity. This is the fastest way to get visual proof a compiled map is correct
(see `renders/bspguy_hero.png`). bspguy needs its `resources/` next to the binary.

---

## 8. Running a map in the real engine — Xash3D-FWGS (`scripts/run_xash.sh`)

This is the involved one. To run a map you need: the **engine**, a **gamedir**
(`valve/`), the **HL game DLLs** (server+client), and a handful of base files.
`run_xash.sh` automates all of it. The pieces and the gotchas:

1. **Engine**: download the prebuilt `xash3d-fwgs-linux-amd64.tar.gz` (URL in
   `LINKS.txt`). It bundles the GL renderers (`libref_gl.so` + GLES variants), SDL2,
   ffmpeg and `extras.pk3` (fonts only). Current builds no longer ship the software
   renderer, so headless runs use `-ref gl` on Mesa llvmpipe.

2. **Base assets (the gfx.wad blocker)**: at boot the engine does
   `if(!FS_FileExists("gfx/conchars")) Sys_Error("couldn't load gfx.wad")`. `conchars`
   is normally inside Valve's `gfx.wad`. **Generate your own** instead
   (`scripts/gen_base_assets.py`): a 768-byte `gfx/palette.lmp` and a 16384-byte
   (128×128) `gfx/conchars` font sheet. Engine then prints "custom quake palette
   detected" and boots. (No Valve content.)

3. **Game DLLs (64-bit!)**: build hlsdk-portable. It defaults to 32-bit; the amd64
   engine needs **`hl_amd64.so` + `client_amd64.so`** (note the `_amd64` library
   suffix). Use CMake `-D64BIT=ON` (see `scripts/build_gamedll.sh`); prebuilt copies
   are in `bin/`. Put them in `valve/dlls/` and `valve/cl_dlls/`.

4. **`delta.lst` (the network schema blocker)**: the engine `Sys_Error`s if
   `valve/delta.lst` is missing (`net_encode.c`). It's normally a retail-HL file.
   **Generate a valid one from the engine's own field tables**
   (`scripts/gen_delta.py`): for each registered struct (`clientdata_t`,
   `entity_state_t`, `usercmd_t`, `weapon_data_t`, `event_t`, `movevars_t`, …) emit
   `DEFINE_DELTA( field, FLAGS, bits, mult )`. **The DT type must match the C field
   width** — `DT_BYTE`/`DT_SHORT`/`DT_INTEGER` read 1/2/4 bytes from the struct, so
   a wrong width over-reads into the next field. Integers → raw lossless
   (`DT_INTEGER`, 32-bit); floats → `DT_SIGNED|DT_FLOAT`, 24 bits, ×16.

5. **HUD sprites (the blocker that looked like a network stall)**: the hlsdk client
   DLL (`cl_dll/hud.cpp`, `CHud::VidInit`) loads `sprites/hud.txt` and needs an entry
   named `number_0`. Without it, it calls `HUD_MessageBox("There is something wrong
   with your game data! Please, reinstall")` and then runs `quit`. That box is a
   **modal SDL dialog**: with nobody to click OK, the main thread blocks inside
   `Platform_MessageBox`, and the log freezes right after
   `ucmd->new()` / `Serverdata packet received.` It looks exactly like a stuck
   loopback handshake, but no packets are waiting: the whole engine is paused.
   **Fix**: `scripts/gen_hud_sprites.py` writes our own `sprites/hud.txt` plus a
   GoldSrc v2 sprite sheet (`yardhud.spr`) covering every name the DLL looks up
   (`number_0..9`, `bucket1..5` and `dmg_bio...` are indexed sequentially, so order
   matters). With it the handshake runs straight through:
   `sendres → spawn → CL_SignonReply: 1 → begin → CL_SignonReply: 2 → client connected`.
   *Debug tip*: if a headless engine sits at ~0% CPU, attach gdb
   (`gdb -p PID -batch -ex "thread apply all bt"`) or look for an
   `Xash Warning`/`Xash Error` window (`xdotool search --name "Xash Warning"`).

6. **SDL / audio / display gotchas**:
   - Prefer the **system** `libSDL2-2.0.so.0` (symlink it over the bundled one; the
     bundled copy failed X11 symbol lookups in a minimal container).
   - No sound card: ALSA init can hang → `SDL_AUDIODRIVER=dummy`.
   - The X-lock gotcha from section 1 applies (fresh display + clear the lock).
   - Run a window manager (plain `twm` is enough) under Xvfb, or the SDL window never
     gets keyboard focus and `xdotool key` presses are ignored. Send keys as XTEST
     events to the focused window (`xdotool windowfocus $WID; xdotool key F1`), not
     `--window` (XSendEvent), which SDL ignores.

7. **Loading the map**: put `map yardhouse` at the end of `valve/config.cfg` (exec'd
   at startup; in my runs a `+map` command-line arg did not load the map). The engine
   rewrites `config.cfg` on a clean exit, so the script recreates it every run.
   - `developer 1` is needed for a log: this engine only echoes console output to
     stdout when `developer` is non-zero. Pair it with `con_notifytime 0` so the
     developer text doesn't appear on screen.

8. **Screenshots and viewpoints**:
   - `screenshot` writes `valve/scrshots/<map>_shotNNNN.png` (exact framebuffer).
     `scr_drawversion 0` removes the build watermark the engine otherwise stamps
     into every screenshot; `hud_draw 0` + `crosshair 0` give a clean view.
   - There is no `setpos`. Teleport with the engine's entity tools
     (`sv_enttools_enable 1`): `cmd ent_fire 1 set origin "x y z"` goes through the
     game DLL's KeyValue (entity 1 = the player; origin is the hull centre, feet
     = z-36).
   - Forcing the view angle: `cmd ent_fire 1 angles P Y R`, then set `fixangle`.
     Catch: `fixangle` is an **int** in the engine, but the DLL's KeyValue table
     types it `FIELD_FLOAT`, so `set fixangle 1` stores the float bits 0x3F800000
     and the engine's `switch(fixangle) case 1` never fires. Pass the denormal
     **`1.401298e-45`** instead: its bit pattern is 0x00000001, i.e. int 1, so
     `svc_setangle` is sent. (Pitch > 0 looks down.)
   - `run_xash.sh` binds F1–F6 to six such view scripts and F9 to `screenshot`, then
     presses them with xdotool. `run_xash.sh --play` opens the map on a desktop
     with the same binds.
   - Process hygiene: start Xvfb/engine with `setsid` and kill the **process group**.
     In an interactive shell with job control, `setsid` forks, so `$!` is a dead
     PID and the real Xvfb survives as an orphan holding the display (its abstract
     socket `@/tmp/.X11-unix/X<N>` outlives the lock file). Check with
     `pgrep -a Xvfb`.

---

## 9. Quick start

```bash
# regenerate the example from source
python3 scripts/map_wad_gen.py map    # -> map/yardhouse.wad
python3 scripts/map_gen.py map        # -> map/yardhouse.map
python3 scripts/skybox_gen.py         # -> gfx/env/yardsky*.tga
# compile in map/ (see section 4)     # -> map/yardhouse.bsp  (copy to assets/)
python3 scripts/build_noisecube.py    # -> sky_sphere.mdl

# view / run
bash scripts/run_bspguy.sh            # render the map  -> renders/
bash scripts/run_hlam.sh              # view the model
bash scripts/build_gamedll.sh         # build HL DLLs (or use bin/)
bash scripts/run_xash.sh              # headless: 6 in-engine screenshots -> renders/ingame/
bash scripts/run_xash.sh --play       # desktop: play the map (F1-F6 viewpoints, F9 screenshot)
```

## 10. Gotcha cheat-sheet
| Symptom | Cause / fix |
|---|---|
| `SIGFPE` loading a model | texture/model `base = 0` → use `base ≥ 1` |
| scrambled model lighting | per-mesh `numnorms` must SUM to total; `normindex` is global |
| compile leaves a `.pts` | leak — world not sealed; add overlapping shell brushes |
| inside-out brushes | face winding; normal must point away from centroid |
| skybox seams / wrong faces | use engine `st_to_vec` mapping (section 5) |
| `couldn't load gfx.wad` | generate `gfx/palette.lmp` + `gfx/conchars` (gen_base_assets.py) |
| `couldn't load file delta.lst` | generate it from engine field tables (gen_delta.py) |
| engine can't find gamedll | needs 64-bit `hl_amd64.so`/`client_amd64.so` (`-D64BIT=ON`) |
| log stops at `Serverdata packet received.`, ~0% CPU | client DLL's modal "something wrong with your game data" box; generate `sprites/hud.txt` (gen_hud_sprites.py) |
| sky drawn as a striped/tiled wall texture | sky texture named `SKY`; engine needs lowercase `sky` |
| engine log empty but it's running | `developer 0`; set `developer 1` (+ `con_notifytime 0`) |
| build watermark in screenshots | `scr_drawversion 0` |
| `ent_fire 1 set fixangle 1` does nothing | int field typed FIELD_FLOAT; use `1.401298e-45` |
| xdotool keys ignored under Xvfb | no window manager → no focus; run `twm`, send XTEST keys |
| black screen + empty log | stale `/tmp/.X<N>-lock` or an orphan Xvfb on that display; clear it / use a fresh display |
| `+map` ignored, boots to menu | put `map <name>` in `valve/config.cfg` instead |
| chunked build restarts | you used waf; use CMake/make (resumable) |
