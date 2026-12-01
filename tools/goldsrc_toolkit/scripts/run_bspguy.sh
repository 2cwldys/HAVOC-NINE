#!/usr/bin/env bash
# Render a .bsp to a PNG headlessly with newbspguy's built-in screenshot command
# (renders via an offscreen FBO, then auto-exits). Great for fast visual proof of
# a compiled map without running the full engine.
#
# Usage: run_bspguy.sh [path/to/map.bsp] [out.png]
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BSP="${1:-$ROOT/assets/yardhouse.bsp}"
OUT="${2:-$ROOT/renders/bspguy_shot.png}"
DISP=93

# bspguy needs its resources/ next to the binary (fonts, shaders).
# If you built it yourself: cp -r newbspguy/resources/* <build_dir>/
WORK="$(dirname "$ROOT/bin/bspguy")"

rm -f /tmp/.X${DISP}-lock /tmp/.X11-unix/X${DISP} 2>/dev/null || true
Xvfb :${DISP} -screen 0 1280x720x24 +extension GLX +render >/tmp/xvfb.log 2>&1 &
XVF=$!; sleep 3
export DISPLAY=:${DISP} LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe

cd "$WORK"
# camera priority: trigger_camera > info_player_start > info_player_deathmatch > any entity
./bspguy screenshot "$BSP" -count 1 -w 1280 -h 720 || true
# output lands in bspguy_work/<mapname>_1.tga next to the binary:
SHOT=$(ls -t bspguy_work/*_1.tga 2>/dev/null | head -1)
[ -n "$SHOT" ] && convert "$SHOT" "$OUT" && echo "wrote $OUT"
kill -9 $XVF 2>/dev/null || true
