#!/bin/sh
# install.sh -- downloads the model server and the model into this folder, after asking.
exec sh "$(dirname "$0")/run.sh" install "$@"
