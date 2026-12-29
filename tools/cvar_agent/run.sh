#!/bin/sh
# run.sh -- runs the cvar helper with Python 3.9 or newer, e.g.: sh run.sh search fall damage
here=$(cd "$(dirname "$0")" && pwd)
for py in python3 python; do
	if "$py" -c 'import sys; sys.exit(sys.version_info < (3, 9))' >/dev/null 2>&1; then
		exec "$py" -B "$here/cvar_agent.py" "$@"
	fi
done
echo "  No Python 3.9 or newer found." >&2
exit 1
