#!/bin/sh
# start.sh -- runs the model server and the page in the background, on this computer only.
exec sh "$(dirname "$0")/run.sh" start "$@"
