#!/bin/sh
# run.sh -- runs H9 Model Generator's command line from this folder, using the .venv setup.sh made.
#   ./run.sh make turnaround.png --out models --name hero
#   ./run.sh --selftest
set -eu
cd "$(dirname "$0")"
[ -x .venv/bin/python ] || { echo "  No .venv here. Run ./setup.sh first."; exit 1; }
exec .venv/bin/python h9modelgen.py "$@"
