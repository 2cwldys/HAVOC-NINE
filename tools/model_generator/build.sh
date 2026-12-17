#!/bin/sh
# build.sh -- makes a standalone H9ModelGenerator that runs on a machine with no Python.
#
# Run ./setup.sh first (the base is enough). A build made here runs on Linux only (PyInstaller does not cross-compile): a
# Windows copy has to be built on Windows with build.cmd. Node.js must be installed where it runs.
#
#   ./build.sh            build into dist/
#   ./build.sh <folder>   build somewhere else
set -eu
cd "$(dirname "$0")"

VPY="$PWD/.venv/bin/python"
[ -x "$VPY" ] || {
	echo
	echo "  No .venv here. Run ./setup.sh first."
	exit 1
}

"$VPY" -c 'import PyInstaller' 2>/dev/null || {
	echo "  PyInstaller is missing. Installing it now..."
	"$VPY" -m pip install --quiet --no-cache-dir pyinstaller
}

OUT="${1:-$PWD/dist}"
WORK="$OUT/.build"

echo "--- building into $OUT"
"$VPY" -m PyInstaller build/h9modelgen.spec --noconfirm --distpath "$OUT" --workpath "$WORK"
rm -rf "$WORK"

echo
echo "--- the model folder (what setup fetched) beside the program"
for D in blender base; do
	if [ -d "model/$D" ]; then
		mkdir -p "$OUT/H9ModelGenerator/model" && cp -R "model/$D" "$OUT/H9ModelGenerator/model/$D" && echo "  model/$D copied"
	else
		echo "  model/$D not there: run setup.sh --with-blender first, or h9modelgen --fetch-blender / --fetch-base later"
	fi
done

echo
echo "--- checking the built copy actually works"
"$OUT/H9ModelGenerator/h9modelgen" --check
TS="$PWD/../../H9XASH/ts"
if [ -f "$TS/models/player.mdl" ]; then
	"$OUT/H9ModelGenerator/h9modelgen" --selftest --game "$TS" || { echo "  The built copy failed its own test."; exit 1; }
else
	"$OUT/H9ModelGenerator/h9modelgen" --selftest || { echo "  The built copy failed its own test."; exit 1; }
fi

echo
echo "  Built: $OUT/H9ModelGenerator"
echo "  That folder is the whole program. Tar it to pass it on."
