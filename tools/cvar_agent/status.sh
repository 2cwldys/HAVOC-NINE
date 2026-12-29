#!/bin/sh
# status.sh -- says what is installed, what runs and what is read.
exec sh "$(dirname "$0")/run.sh" status "$@"
