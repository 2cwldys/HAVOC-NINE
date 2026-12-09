#!/bin/sh
# h9dialog.sh -- H9 Dialog Maker on the console (CLI.txt). Needs Python 3.10 or newer, no packages.
exec python3 "$(dirname "$0")/h9dialog.py" "$@"
