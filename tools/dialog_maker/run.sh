#!/bin/sh
# run.sh -- opens H9 Dialog Maker's window. Needs Python 3.10 or newer with tkinter, no packages. run.sh STORY opens that story.
exec python3 "$(dirname "$0")/h9dialog.py" window "$@"
