#!/bin/bash
# The relay sheet's build under the heavy-job lock (G3c's, moved here by G3d): waits while another job holds the lock,
# never takes it over, removes only its own.
#   msscript/maps/strike_mars/build.sh <out folder> [who]     -> <out folder>/adv_mars.map, .bsp; <out folder>/compile.log
# VHLT_DIR and the lock (H9_HEAVY_LOCK, the repository's heavy-job lock) come from msscript/paths.mjs (the environment,
# then msscript/paths.local.json); LOCK overrides the lock.
HERE="$(cd "$(dirname "$0")" && pwd)"; OUT="${1:?out folder}"; WHO="${2:-relay-build}"
LOCK="${LOCK:-$(node "$HERE/../../paths.mjs" H9_HEAVY_LOCK)}"
mkdir -p "$OUT"
for i in $(seq 1 120); do
  if ( set -o noclobber; echo "$WHO relay build $(date)" > "$LOCK" ) 2>/dev/null; then
    node "$HERE/build.mjs" "$OUT/adv_mars.map" > "$OUT/compile.log" 2>&1
    rc=$?; echo "build exit $rc"
    if head -c ${#WHO} "$LOCK" | grep -qF "$WHO"; then rm "$LOCK"; fi
    exit $rc
  fi
  sleep 30
done
echo "lock never free"; exit 3
