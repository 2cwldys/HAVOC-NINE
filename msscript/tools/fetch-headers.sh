# Copies Classic's headers a file asks for into src/compat until it compiles past the includes.
#   sh tools/fetch-headers.sh <source file>
CLASSIC="../../msc/game"
for i in $(seq 1 40); do
  node build.mjs check "$1" > build/chk.txt 2>&1
  h=$(grep -o "fatal error: '[^']*' file not found" build/chk.txt | head -1 | sed "s/fatal error: '\(.*\)' file not found/\1/")
  [ -z "$h" ] && break
  f=$(find $CLASSIC -ipath "*/$(basename "$h")" | grep -i "$h" | head -1)
  [ -z "$f" ] && f=$(find $CLASSIC -iname "$(basename "$h")" | head -1)
  [ -z "$f" ] && { echo "not in Classic: $h"; break; }
  case "$h" in ../*|Weapons/*|Player/*|Monsters/*|*GenericItem.h|*player.h) echo "Classic's items or player, fence it for msworld.h: $h"; break;; esac
  mkdir -p "src/compat/$(dirname "$h")"; cp "$f" "src/compat/$h"; echo "copied $f -> src/compat/$h"
done
grep -c " error: " build/chk.txt
