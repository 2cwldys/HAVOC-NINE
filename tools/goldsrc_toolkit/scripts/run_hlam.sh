#!/usr/bin/env bash
# View / screenshot a GoldSrc .mdl headlessly with Half-Life Asset Manager (HLAM).
# HLAM is a GL app; under Xvfb + Mesa llvmpipe it renders fine and you can grab the
# window with xwd. (For scripted shots, HLAM's GUI is driven via Qt; the simplest
# proof is to open it and xwd-capture, as below.)
#
# Install (Debian/Ubuntu):
#   wget <halflifeassetmanager_3.0.0_amd64.deb>   # see ../LINKS.txt
#   apt-get install -y ./halflifeassetmanager_3.0.0_amd64.deb   # -> /usr/bin/hlam
#
# Usage: run_hlam.sh [path/to/model.mdl] [out.png]
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MDL="${1:-$ROOT/assets/sky_sphere.mdl}"
OUT="${2:-$ROOT/renders/hlam_shot.png}"
DISP=95

rm -f /tmp/.X${DISP}-lock /tmp/.X11-unix/X${DISP} 2>/dev/null || true
Xvfb :${DISP} -screen 0 1280x720x24 +extension GLX +render >/tmp/xvfb.log 2>&1 &
XVF=$!; sleep 3
export DISPLAY=:${DISP} QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe

setsid hlam "$MDL" >/tmp/hlam.log 2>&1 </dev/null &
HP=$!; sleep 8
xwd -root -silent -display :${DISP} -out /tmp/hlam.xwd 2>/dev/null \
  && convert /tmp/hlam.xwd "$OUT" 2>/dev/null && echo "wrote $OUT"
kill -9 -- -$HP 2>/dev/null || true; kill -9 $XVF 2>/dev/null || true
