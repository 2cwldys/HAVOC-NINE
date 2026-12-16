#!/usr/bin/env bash
# install-key.sh -- the site's half of the developer key, on a Linux VPS (docs/CENTRAL_DEV_KEY.txt)
#
#   sudo bash install-key.sh                 asks for the line make-key copied (paste it; it is not shown)
#   sudo bash install-key.sh --keep          adds it beside the keys there; without it the file holds this key alone
#
# Writes <h9web data>/modules/presence/dev-keys (dataDir of /etc/h9web/config.json, else /var/lib/h9web), owned by h9web,
# mode 600, restarts h9web and checks its log.
set -euo pipefail

keep=0
[ "${1:-}" = "--keep" ] && keep=1
[ "$(id -u)" = 0 ] || { echo "run it with sudo" >&2; exit 1; }

data=/var/lib/h9web
cfg=/etc/h9web/config.json
if [ -f "$cfg" ]; then
  d=$(sed -n 's/.*"dataDir"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$cfg" | head -n1)
  case "$d" in /*) data=$d ;; "") ;; *) data=$(cd "$(dirname "$cfg")" && cd "$d" && pwd) ;; esac
fi
[ -d "$data" ] || { echo "no h9web data folder at $data" >&2; exit 1; }

read -r -s -p "Paste the line make-key copied, then Enter: " line; echo
key=$(printf '%s' "$line" | grep -oE '[0-9a-fA-F]{64}' | head -n1 | tr 'A-F' 'a-f' || true)
[ -n "$key" ] || { echo "that is not a key line (64 hex characters)" >&2; exit 1; }

dir="$data/modules/presence"
file="$dir/dev-keys"
mkdir -p "$dir"
tmp=$(mktemp)
echo "# developer keys (docs/CENTRAL_DEV_KEY.txt): one 64-hex key a line" > "$tmp"
if [ "$keep" = 1 ] && [ -f "$file" ]; then grep -v -e "$key" -e '^# developer keys' "$file" >> "$tmp" || true; fi
echo "$key  # $(date +%F)" >> "$tmp"
install -m 600 -o h9web -g h9web "$tmp" "$file" 2>/dev/null || install -m 600 "$tmp" "$file"
rm -f "$tmp"
echo "wrote $file ($(grep -cE '^[0-9a-f]{64}' "$file") key(s))"

since=$(date '+%Y-%m-%d %H:%M:%S')
systemctl restart h9web
echo "restarted h9web; waiting for its log..."
for _ in $(seq 1 30); do
  sleep 1
  hit=$(journalctl -u h9web --since "$since" --no-pager 2>/dev/null | grep 'presence.dev_keys' | tail -n1 || true)
  [ -n "$hit" ] && break
done
if [ -n "$hit" ]; then echo "the site has it:"; echo "  $hit"; echo "change the map in your game: central connects."
else echo "no presence.dev_keys line yet: journalctl -u h9web -n 50"; fi
