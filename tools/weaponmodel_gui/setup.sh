#!/bin/sh
# setup.sh -- installs what H9 Weapon Model Maker needs, into a virtual environment beside this script.
#
# Nothing goes into the system Python and nothing needs root. Run it once, then ./run.sh to start the program.
#
#   ./setup.sh           install into .venv beside this script
#   ./setup.sh --build   install the build tool (PyInstaller) too
#
# Needs Python 3.10 or newer, and python3-venv and python3-tk from your package manager:
#   Debian/Ubuntu   sudo apt install python3-venv python3-tk
#   Fedora          sudo dnf install python3-tkinter
#   Arch            sudo pacman -S tk
#
set -eu
cd "$(dirname "$0")"

PY=python3
command -v "$PY" >/dev/null 2>&1 || {
	echo "No python3 found. Install Python 3.10 or newer."
	exit 1
}

echo "--- making the virtual environment in .venv"
"$PY" -m venv .venv || {
	echo
	echo "  venv failed. On Debian or Ubuntu: sudo apt install python3-venv"
	exit 1
}
VPY="$PWD/.venv/bin/python"

echo "--- pip"
"$VPY" -m pip install --quiet --upgrade pip

echo "--- numpy and Pillow"
"$VPY" -m pip install --quiet -r requirements.txt

if [ "${1:-}" = "--build" ]; then
	echo "--- PyInstaller, for build.sh"
	"$VPY" -m pip install --quiet pyinstaller
fi

echo
echo "--- what it ended up with"
"$VPY" h9weaponmodel.py --check
echo
echo "  Done. ./run.sh starts it."
