#!/bin/sh
# build.sh -- makes a standalone H9 Radar Maker that runs on a machine with no Python.
#
# Run ./setup.sh --build first. The result is dist/H9RadarMaker, a folder holding H9RadarMaker (the window) and h9radar (the
# command line). Tar that folder to hand it on.
#
#   ./build.sh            build into dist/
#   ./build.sh <folder>   build somewhere else
#
# A build made here runs on Linux only. PyInstaller does not cross-compile: a Windows copy has to be built on Windows with build.cmd.
set -eu
cd "$(dirname "$0")"

VPY="$PWD/.venv/bin/python"
[ -x "$VPY" ] || { echo; echo "  No .venv here. Run ./setup.sh --build first."; exit 1; }
"$VPY" -c 'import PyInstaller' 2>/dev/null || { echo "  PyInstaller is missing. Installing it now..."; "$VPY" -m pip install --quiet pyinstaller; }

echo "--- the tests first"
"$VPY" test_radar.py

OUT="${1:-$PWD/dist}"
WORK="$OUT/.build"
echo "--- building into $OUT"
"$VPY" -m PyInstaller build/h9radar.spec --noconfirm --distpath "$OUT" --workpath "$WORK"

echo
echo "--- checking the built copy actually works"
"$OUT/H9RadarMaker/h9radar" --selftest || { echo; echo "  The built copy failed its own test. Do not ship it."; exit 1; }
echo
echo "  Built: $OUT/H9RadarMaker"
echo "  That folder is the whole program. Tar it to pass it on."
