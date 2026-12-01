#!/usr/bin/env bash
# Run yardhouse.bsp in the real Half-Life engine (Xash3D-FWGS) and take
# first-person screenshots from six viewpoints. Works headless (Xvfb) or on a
# desktop. Needs NO Valve game data: every file the engine and the open-source
# HL game DLLs require is generated here.
#
#   run_xash.sh              headless: Xvfb + screenshots -> renders/ingame/
#   run_xash.sh --play       on your desktop: loads the map, you play.
#                            F1..F6 jump to the six viewpoints, F9 = screenshot
#
# deps (Debian/Ubuntu): curl python3-pil xvfb twm xdotool x11-utils libsdl2-2.0-0
#                        libgl1-mesa-dri   (Mesa llvmpipe for software GL)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ENGINE="$ROOT/engine_stub/xash3d-fwgs-linux-amd64"
MODE="${1:-headless}"
DISP="${XASH_DISPLAY:-91}"
OUT="$ROOT/renders/ingame"

# 1) engine -----------------------------------------------------------------
if [ ! -x "$ENGINE/xash3d" ]; then
  mkdir -p "$ROOT/engine_stub"
  curl -sSL -o "$ROOT/engine_stub/xash.tar.gz" \
    https://github.com/FWGS/xash3d-fwgs/releases/download/continuous/xash3d-fwgs-linux-amd64.tar.gz
  tar xzf "$ROOT/engine_stub/xash.tar.gz" -C "$ROOT/engine_stub"
fi
cd "$ENGINE"
V=valve

# 2) gamedir -----------------------------------------------------------------
mkdir -p $V/maps $V/gfx/env $V/dlls $V/cl_dlls
cp "$ROOT/assets/yardhouse.bsp" $V/maps/
cp "$ROOT"/assets/gfx/env/yardsky*.tga $V/gfx/env/
for n in hl hl_amd64; do cp "$ROOT/bin/hl_amd64.so" $V/dlls/$n.so; done
for n in client client_amd64; do cp "$ROOT/bin/client_amd64.so" $V/cl_dlls/$n.so; done
printf 'game "Half-Life"\ngamedir "valve"\ngamedll_linux "dlls/hl.so"\nclientlib_linux "cl_dlls/client.so"\n' > $V/liblist.gam
# engine boot check needs gfx/conchars (normally inside Valve's gfx.wad)
python3 "$ROOT/scripts/gen_base_assets.py" "$PWD/$V/gfx" >/dev/null
# engine Sys_Errors without delta.lst; generated from the engine's own field tables
python3 "$ROOT/scripts/gen_delta.py" "$PWD/$V/delta.lst" >/dev/null
# client DLL needs sprites/hud.txt with "number_0", else it pops a MODAL message
# box and quits - headless, that box blocks the engine forever after
# "Serverdata packet received."
python3 "$ROOT/scripts/gen_hud_sprites.py" "$PWD/$V" >/dev/null
rm -f $V/sprites/yardhud_preview.png

# bundled libSDL2 can fail X11 symbol lookups on minimal systems; prefer the system one
SYS_SDL=$(ldconfig -p | grep -oE '/[^ ]*libSDL2-2\.0\.so\.0$' | head -1 || true)
if [ -n "$SYS_SDL" ] && [ "$(readlink libSDL2-2.0.so.0 || true)" != "$SYS_SDL" ]; then
  mkdir -p _sdl_bundled; mv libSDL2-2.0.so.0* _sdl_bundled/; ln -sf "$SYS_SDL" libSDL2-2.0.so.0
fi

# 3) viewpoints: teleport via the engine's enttools (ent_fire -> DLL KeyValue).
#    fixangle is an int in the engine but typed FIELD_FLOAT in the DLL's KeyValue
#    table, so "1" would store 0x3F800000 and never match case 1. The denormal
#    1.401298e-45 has the bit pattern 0x00000001, i.e. int 1 -> svc_setangle fires.
view() { printf 'cmd ent_fire 1 set origin "%s"\ncmd ent_fire 1 set velocity "0 0 0"\ncmd ent_fire 1 angles %s\ncmd ent_fire 1 set fixangle 1.401298e-45\n' "$2" "$3" > $V/$1.cfg; }
#     name origin (player centre; feet = z-36)  pitch yaw roll  (pitch>0 = look down)
view v1 "-400 0 36"    "0 0 0"       # spawn point, facing the house
view v2 "-60 -560 36"  "-4 56 0"     # front-left three-quarter
view v3 "-110 150 36"  "4 326 0"     # at the door: bushes, path, doorway
view v4 "440 120 40"   "6 215 0"     # interior
view v5 "880 860 36"   "-3 235 0"    # far yard corner
view v6 "-600 400 36"  "-25 336 0"   # looking up at the skybox
NAMES=(1_spawn 2_three_quarter 3_doorway 4_interior 5_far_corner 6_sky)

# config.cfg is exec'd at startup; the engine rewrites it on exit, so recreate it.
# developer 1: this engine only echoes console output to stdout when developer
# is non-zero (the readiness check below greps that log). con_notifytime 0 keeps
# developer text off the screen; scr_drawversion 0 drops the build watermark
# that is otherwise stamped into every screenshot.
cat > $V/config.cfg <<'EOF'
developer 1
sv_cheats 1
sv_enttools_enable 1
scr_drawversion 0
con_notifytime 0
hud_draw 0
crosshair 0
bind F1 "exec v1.cfg"
bind F2 "exec v2.cfg"
bind F3 "exec v3.cfg"
bind F4 "exec v4.cfg"
bind F5 "exec v5.cfg"
bind F6 "exec v6.cfg"
bind F9 "screenshot"
map yardhouse
EOF

if [ "$MODE" = "--play" ]; then
  LD_LIBRARY_PATH="$PWD" exec ./xash3d -ref gl -windowed -width 1280 -height 720
fi

# 4) headless run --------------------------------------------------------------
# kill -9 of a previous Xvfb leaves /tmp/.X<n>-lock, which blocks a new server
# on that display (engine then gets no X: black screen, near-empty log).
rm -f /tmp/.X${DISP}-lock /tmp/.X11-unix/X${DISP}
TMP=$(mktemp -d); PIDS=()
cleanup() { for p in "${PIDS[@]}"; do kill -9 -- -"$p" 2>/dev/null || kill -9 "$p" 2>/dev/null || true; done
            rm -f /tmp/.X${DISP}-lock /tmp/.X11-unix/X${DISP}; }
trap cleanup EXIT

setsid Xvfb :$DISP -screen 0 1280x720x24 +extension GLX +render -nolisten tcp >$TMP/xvfb.log 2>&1 </dev/null &
PIDS+=($!)
for i in $(seq 1 50); do DISPLAY=:$DISP xdpyinfo >/dev/null 2>&1 && break; sleep 0.2; done
# a window manager is needed or the SDL window never gets keyboard focus
printf 'RandomPlacement\nNoGrabServer\nNoRaiseOnMove\nNoTitleFocus\n' > $TMP/.twmrc
HOME=$TMP DISPLAY=:$DISP setsid twm >$TMP/twm.log 2>&1 </dev/null &
PIDS+=($!)
sleep 1

rm -rf $V/scrshots
# no sound card -> ALSA init can hang; the dummy SDL audio driver avoids it
DISPLAY=:$DISP SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy LD_LIBRARY_PATH="$PWD" \
LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe \
  setsid stdbuf -oL -eL ./xash3d -ref gl -windowed -width 1280 -height 720 >$TMP/xash.log 2>&1 </dev/null &
PIDS+=($!)

echo "waiting for the client to enter the map..."
for i in $(seq 1 120); do grep -q "client connected" $TMP/xash.log && break; sleep 0.5; done
if ! grep -q "client connected" $TMP/xash.log; then
  echo "client never entered the map. last log lines:"; tail -15 $TMP/xash.log
  DISPLAY=:$DISP xdotool search --name "Xash (Warning|Error)" >/dev/null 2>&1 \
    && echo ">> a modal Xash Warning/Error box is open - see the log above for its cause"
  exit 1
fi
sleep 3
export DISPLAY=:$DISP
WID=$(xdotool search --name "Half-Life" | head -1)
xdotool windowfocus "$WID"; sleep 1
mkdir -p "$OUT"
for k in 1 2 3 4 5 6; do
  xdotool key F$k; sleep 3            # teleport + let the view settle
  xdotool key F9                      # engine screenshot -> valve/scrshots/*.png
  for i in $(seq 1 20); do [ "$(ls $V/scrshots 2>/dev/null | wc -l)" -ge $k ] && break; sleep 0.5; done
done
i=0
for f in $(ls $V/scrshots/*.png | sort); do
  cp "$f" "$OUT/xash_${NAMES[$i]}.png"; i=$((i+1))
done
echo "saved $i in-engine screenshots to $OUT"
