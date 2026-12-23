#!/bin/sh
# run.sh -- starts H9 Radar Maker from this folder, using the .venv setup.sh made.
#   ./run.sh                 the window
#   ./run.sh make <maps>     the command line (CLI.txt)
set -eu
cd "$(dirname "$0")"
[ -x .venv/bin/python ] || { echo "  No .venv here. Run ./setup.sh first."; exit 1; }
exec .venv/bin/python h9radar.py "$@"
