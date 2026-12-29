#!/bin/sh
# remove.sh -- stops the helper and takes out what install made (your settings and backups stay).
exec sh "$(dirname "$0")/run.sh" remove "$@"
