#!/bin/sh
# stop.sh -- ends what start began, and nothing else.
exec sh "$(dirname "$0")/run.sh" stop "$@"
