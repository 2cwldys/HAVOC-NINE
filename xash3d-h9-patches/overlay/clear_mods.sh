#!/usr/bin/env bash
# clear_mods.sh -- turn off or delete your mods without the game, for a game that no longer opens.
# The Linux side of clear_mods.bat. It touches ts_mods/ beside it and nothing else, and follows no link.
#
#   ts_mods/mods.lst         which mods are on; "turn all off" makes every "on" an "off"
#   ts_mods/<number>/        a mod from havoc9.org
#   ts_mods/local/<name>/    a mod put in by hand: deleted only after a question of its own
#
#   ./clear_mods.sh                    lists them and asks
#   ./clear_mods.sh off                turns all off, asks nothing
#   ./clear_mods.sh delete [local]     deletes those from havoc9.org, with "local" the others too, asks nothing
#
# Source: xash3d-h9-patches/overlay/clear_mods.sh -- edit it there, not in H9XASH.

# Run by sh or dash: start again under bash.
if [ -z "${BASH_VERSION:-}" ]; then exec bash "$0" "$@"; fi
export LC_ALL=C
shopt -s nullglob dotglob

cd -P -- "$(dirname -- "${BASH_SOURCE[0]}")" || exit 1
MODS=ts_mods
FAILED=0

say() { printf '%s\n' "$1"; }
# what is at the path itself is not a link, and a folder
folder() { [ -d "$1" ] && [ ! -L "$1" ]; }
size() { du -sh -- "$1" 2>/dev/null | cut -f1; }
plain() { printf '%s' "$1" | tr -c '\40-\176' '?'; }

# A new file in the old one's place: were it a link, what it leads to is not written.
write_list() {
	rm -f -- "$MODS/mods.lst"
	if [ -n "$1" ]; then printf '%s\n' "$1" > "$MODS/mods.lst"; fi
}
read_list() { if [ -f "$MODS/mods.lst" ] && [ ! -L "$MODS/mods.lst" ]; then tr -d '\r' < "$MODS/mods.lst" | sed '/^$/d'; fi; }

all_off() {
	write_list "$(read_list | sed 's/^on /off /')"
	rm -f -- "$MODS/starting.txt"
}

SITE=() HAND=()
find_mods() {
	local e
	for e in "$MODS"/*; do
		if [[ "${e##*/}" =~ ^[1-9][0-9]{0,9}$ ]] && { [ -L "$e" ] || [ -d "$e" ]; }; then SITE+=("$e"); fi
	done
	if folder "$MODS/local"; then
		for e in "$MODS/local"/*; do if [ -L "$e" ] || [ -d "$e" ]; then HAND+=("$e"); fi; done
	fi
}

show() {
	local key="${1#"$MODS"/}" name state=off
	name="${1##*/}"
	if read_list | grep -qxF -- "on $key"; then state=on; fi
	if [ "$2" = 'from havoc9.org' ] && folder "$1" && [ -f "$1/record.txt" ] && [ ! -L "$1/record.txt" ]; then
		local title; title="$(sed -n 's/^name //p' "$1/record.txt" | head -n 1 | tr -d '\r')"
		if [ -n "$title" ]; then name="$title"; fi
	fi
	printf '  %-3s  %6s  %s  (%s)\n' "$state" "$(size "$1")" "$(plain "$name")" "$2"
}

# rm takes a link away and leaves what it leads to; it stays on the disk the folder is on.
delete_mods() {
	local e key gone=0
	all_off   # first: a mod that cannot be deleted whole is not loaded either
	for e in "$@"; do
		if folder "$e"; then chmod -R u+rwX -- "$e" 2>/dev/null; fi
		rm -rf --one-file-system -- "$e"
		if [ -e "$e" ] || [ -L "$e" ]; then FAILED=1; continue; fi
		gone=$((gone + 1)); key="${e#"$MODS"/}"
		write_list "$(read_list | grep -vxF -e "off $key" -e "gone $key")"
	done
	say "  $gone of $# deleted."
}

say ''
say 'HAVOC 9: your mods, without the game'
say ''
if [ -L "$MODS" ]; then say 'ts_mods is a link to another place. It is left alone: look at it yourself.'; exit 1; fi
if [ ! -d "$MODS" ]; then say 'You have no mods. There is nothing to clear.'; exit 0; fi
if [ -L "$MODS/local" ]; then say 'ts_mods/local is a link to another place. It is left alone.'; say ''; fi
find_mods
if [ $((${#SITE[@]} + ${#HAND[@]})) -eq 0 ]; then say 'You have no mods. There is nothing to clear.'; exit 0; fi
for e in "${SITE[@]}"; do show "$e" 'from havoc9.org'; done
for e in "${HAND[@]}"; do show "$e" 'put in by hand'; done
say ''

DO="${1:-}"; ASK=0
if [ -z "$DO" ]; then
	ASK=1
	say 'Close the game first.'
	say '  1  Turn all mods off. Nothing is deleted; you can turn them on again in the game.'
	say '  2  Delete mods.'
	say '  Anything else: change nothing.'
	read -r -p 'Your choice: ' answer
	case "$answer" in 1) DO=off ;; 2) DO=delete ;; esac
fi

case "$DO" in
off)
	all_off
	say 'All mods are off. Start the game as always.' ;;
delete)
	WHICH=()
	if [ ${#SITE[@]} -gt 0 ]; then
		answer=y
		if [ $ASK = 1 ]; then read -r -p "Delete the ${#SITE[@]} from havoc9.org? No copy is kept. y or n: " answer; fi
		if [ "$answer" = y ] || [ "$answer" = Y ]; then
			WHICH+=("${SITE[@]}")
			rm -rf --one-file-system -- "$MODS/.job"   # downloads that were not finished
		fi
	fi
	if [ ${#HAND[@]} -gt 0 ]; then
		answer=n
		if [ "${2:-}" = local ]; then answer=y; fi
		if [ $ASK = 1 ]; then read -r -p "Delete the ${#HAND[@]} you put in by hand too? No copy is kept. y or n: " answer; fi
		if [ "$answer" = y ] || [ "$answer" = Y ]; then WHICH+=("${HAND[@]}"); fi
	fi
	if [ ${#WHICH[@]} -gt 0 ]; then delete_mods "${WHICH[@]}"; else say 'Nothing was deleted.'; fi ;;
*) say 'Nothing was changed.' ;;
esac

if [ $FAILED = 1 ]; then say 'Some files could not be deleted. The mods are off all the same.'; exit 1; fi
exit 0
