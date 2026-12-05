#!/bin/sh
# build.sh -- makes a standalone H9WeaponModelMaker that runs on a machine with no Python.
#
# Run ./setup.sh --build first. A build made here runs on Linux only (PyInstaller does not cross-compile): a Windows copy has
# to be built on Windows with build.cmd.
#
#   ./build.sh            build into dist/
#   ./build.sh <folder>   build somewhere else
set -eu
cd "$(dirname "$0")"

VPY="$PWD/.venv/bin/python"
[ -x "$VPY" ] || {
	echo
	echo "  No .venv here. Run ./setup.sh --build first."
	exit 1
}

"$VPY" -c 'import PyInstaller' 2>/dev/null || {
	echo "  PyInstaller is missing. Installing it now..."
	"$VPY" -m pip install --quiet pyinstaller
}

[ -f model/v_mk23.mdl ] || {
	echo "  model/v_mk23.mdl is missing, so the build would have no donors. Stopping."
	exit 1
}

OUT="${1:-$PWD/dist}"
WORK="$OUT/.build"

echo "--- building into $OUT"
"$VPY" -m PyInstaller build/h9weaponmodel.spec --noconfirm --distpath "$OUT" --workpath "$WORK"

echo
echo "--- checking the built copy actually works"
"$OUT/H9WeaponModelMaker/H9WeaponModelMaker" --selftest --no-window || {
	echo
	echo "  The built copy failed its own test. Do not ship it."
	exit 1
}

"$OUT/H9WeaponModelMaker/h9wm" selftest || {
	echo "  h9wm failed its own test. Do not ship it."
	exit 1
}

echo
echo "  Built: $OUT/H9WeaponModelMaker"
echo "  That folder is the whole program. Tar it to pass it on."
