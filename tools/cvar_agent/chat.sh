#!/bin/sh
# chat.sh -- talk to the helper in this window.
exec sh "$(dirname "$0")/run.sh" chat "$@"
