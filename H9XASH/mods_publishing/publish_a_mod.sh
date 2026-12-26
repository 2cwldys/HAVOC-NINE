#!/usr/bin/env bash
# publish_a_mod.sh -- publish_a_mod.ps1 for Linux and macOS: from a folder with maps, models and sounds to a mod in HAVOC 9's
# Browse Content (docs/MODS_PUBLISHING.txt).
#
#   ./publish_a_mod.sh [folder]           the questions, step by step
#   ./publish_a_mod.sh --check <folder>   only look the folder through; exit 1 when something is wrong with it
#
# What was answered is kept beside the mod's folder, in <folder>.publish.txt. No passphrase or password is kept.
if [ -z "${BASH_VERSION:-}" ]; then exec bash "$0" "$@"; fi
set -u
export LC_ALL=C
HERE="$(cd -P -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

# DeltaPatcher's command line: this version and no other, by its SHA-256
DP_VERSION=0.4.0
DP_BASE="https://github.com/2cwldys/deltapatcher/releases/download/v$DP_VERSION"
TOOLS="${XDG_DATA_HOME:-$HOME/.local/share}/h9-mod-publisher"
SIGN_KEY="${XDG_CONFIG_HOME:-$HOME/.config}/deltapatcher/signing-key.pem" # the same one DeltaPatcher's app makes and uses
SSH_KEY="$HOME/.ssh/h9mods_ed25519"
SERVER_USER=h9mods SERVER_ROOT=/var/www/mods SITE=https://havoc9.org/mods/

# colours on a screen only, and not where NO_COLOR asks for none
B= M= C= G= Y= R= D= N= BAR=
if [ -t 1 ] && [ -z "${NO_COLOR:-}" ] && [ "${TERM:-dumb}" != dumb ]; then
	B=$'\e[1m' M=$'\e[95m' C=$'\e[96m' G=$'\e[92m' Y=$'\e[93m' R=$'\e[91m' D=$'\e[90m' N=$'\e[0m' BAR=$'\e[45;97m'
fi
say() { printf '%s\n' "$*"; }
hint() { printf '  %s%s%s\n' "$D" "$*" "$N"; }
good() { printf '  %s%s%s\n' "$G" "$*" "$N"; }
bad() { printf '  %s%s%s\n' "$Y" "$*" "$N"; }
head_line() { printf '\n\n%s  %s%s%s\n\n' "${1:+$BAR $1 $N}" "$M" "$(printf '%s' "$2" | tr 'a-z' 'A-Z')" "$N"; }
# one line of a list to choose from: its number, what it is, and a word on it
choice() { printf '    %s%s%s   %s%s%s   %s%s%s\n' "$C" "$1" "$N" "$B" "$2" "$N" "$D" "${3:-}" "$N"; }
wait_for() { read -r -p "  $C$1$N " _ || stop "no answer"; }
stop() { printf '\n  %sSTOPPED: %s%s\n' "$R" "$*" "$N" >&2; exit 1; }
# ask <question> <answer of last time>: into REPLY
ask() {
	local was="${2:-}"
	while :; do
		read -r -p "  $C$1${was:+ [$was]}$N: " REPLY || stop "no answer"
		REPLY="${REPLY%"${REPLY##*[![:space:]]}"}"; REPLY="${REPLY#\'}"; REPLY="${REPLY%\'}"
		[ -n "$REPLY" ] || REPLY="$was"
		[ -z "$REPLY" ] || return 0
	done
}
yes() { while :; do ask "$1 (y/n)"; case "$REPLY" in y|Y|yes) return 0;; n|N|no) return 1;; esac; done; }
lower() { tr 'A-Z' 'a-z'; }
sha() { if command -v sha256sum >/dev/null; then sha256sum -- "$1"; else shasum -a 256 -- "$1"; fi | cut -d' ' -f1; }
show() { if command -v xdg-open >/dev/null; then xdg-open "$1" >/dev/null 2>&1 & elif command -v open >/dev/null; then open "$1"; else say "Open: $1"; fi; }

# ---- what may be in a mod: the site's own rules (h9web/modules/mods/rules.js). tools/mods_publishing/test.mjs holds the two together ----
NAMES="$(sed '/^#/d' "$HERE/gamenames.txt" 2>/dev/null | tr -d '\r' | lower)"
ours() { grep -qxF -- "$1" <<<"$NAMES"; }
# the problem with a path, or nothing
problem() {
	local path="$1" low base ext= part name parts
	if [ "${#path}" -gt 63 ]; then say "The path is longer than 63 characters (${#path})."; return; fi
	case "$path" in *[!A-Za-z0-9_.+\(\)\!\'\&,\ /-]*) say "Names may hold letters, digits, spaces and _ - . + ( ) ! ' & , only."; return;; esac
	low="$(printf '%s' "$path" | lower)"; base="${low##*/}"
	case "$base" in *.*) ext=".${base##*.}";; esac
	IFS=/ read -r -a parts <<<"$low"
	for part in "${parts[@]}"; do
		case "$part" in ' '*|*.|*' ') say "A name in it begins or ends with a space, or ends with a dot."; return;; esac
		name="${part%%.*}"; name="${name#"${name%%[! ]*}"}"; name="${name%"${name##*[! ]}"}"
		case "$name" in con|prn|aux|nul|com[1-9]|lpt[1-9]) say "Windows keeps this name for itself."; return;; esac
		case "$part" in deltapatcher|.deltapatcher|deltap~1|.deltap~1) say "DeltaPatcher keeps this name for itself."; return;; esac
	done
	case "$low" in
		mapconfigs/*.cfg) if ours "${low#mapconfigs/}"; then say "The game has a map config of this name. Give your map another name."; fi; return;;
	esac
	case "$ext" in
		.dll|.exe|.so) say "Programs are not allowed."; return;;
		.amxx|.sma) say "Server plugins are not allowed."; return;;
		.cfg|.rc) say "Config files go into mapconfigs, named after their map: mapconfigs/<map>.cfg."; return;;
		.pak|.pk3|.zip) say "Archives are not allowed: unpack it into the folder."; return;;
	esac
	[ "$low" != maps/mapcycle.txt ] || { say "A map cycle is not allowed."; return; }
	case "$low" in
		*/*) ;;
		*.wad) if ours "$base"; then say "The game has a texture file of this name. Give yours another name."; fi; return;;
		*) say "Only .wad files may lie outside a folder. Put it into maps, models, sound ..."; return;;
	esac
	case "$low" in
		maps/*) case "$ext" in .bsp|.txt) if ours "${low#maps/}"; then say "The game has a map or map text of this name. Give yours another name."; fi;; *) say "In maps/ only .bsp, .txt files are allowed.";; esac;;
		mapconfigs/*) say "In mapconfigs/ only .cfg files are allowed.";;
		models/*) [ "$ext" = .mdl ] || say "In models/ only .mdl files are allowed.";;
		sound/*) case "$ext" in .wav|.mp3|.ogg) ;; *) say "In sound/ only .wav, .mp3, .ogg files are allowed.";; esac;;
		sprites/*) [ "$ext" = .spr ] || say "In sprites/ only .spr files are allowed.";;
		materials/*|gfx/env/*|gfx/h9maps/*) case "$ext" in .tga|.png|.bmp) ;; *) say "Only .tga, .png, .bmp files are allowed there.";; esac;;
		media/*) case "$ext" in .mp3|.ogg) ;; *) say "In media/ only .mp3, .ogg files are allowed.";; esac;;
		*) say "Files go into maps, mapconfigs, models, sound, sprites, materials, gfx/env, gfx/h9maps or media only.";;
	esac
}
# the problems of a mod's folder, said; true when there are none
look_through() {
	local dir="$1" n=0 all=0 f why
	while IFS= read -r -d '' f; do
		all=$((all + 1)); why="$(problem "${f#"$dir"/}")"
		if [ -z "$why" ] && [ ! -s "$f" ]; then why="It is empty."; fi
		if [ -z "$why" ] && [ -L "$f" ]; then why="It is a link, not a file."; fi
		if [ -n "$why" ]; then n=$((n + 1)); [ "$n" -gt 40 ] || printf '  %s\n      %s\n' "${f#"$dir"/}" "$why"; fi
	done < <(find "$dir" ! -type d -print0)
	[ "$n" -le 40 ] || say "  ... and $((n - 40)) more"
	if [ "$all" = 0 ]; then say "  There is nothing in it yet."; return 1; fi
	if [ "$all" -gt 20000 ]; then say "  More than 20000 files are too many for one mod."; return 1; fi
	[ "$n" = 0 ] || return 1
	good "$all file$([ "$all" = 1 ] || echo s): everything in it is allowed."
}

if [ "${1:-}" = --check ]; then
	[ -d "${2:-}" ] || stop "say which folder: --check <folder>"
	look_through "${2%/}"; exit
fi

# what this needs and the system may lack: need <command> <Debian's package> <Fedora's> <Arch's>. Installed after a yes
need() {
	command -v "$1" >/dev/null && return 0
	local how=
	if command -v apt-get >/dev/null; then how="apt-get install -y $2"
	elif command -v dnf >/dev/null; then how="dnf install -y $3"
	elif command -v pacman >/dev/null; then how="pacman -S --noconfirm $4"; fi
	[ -n "$how" ] || stop "$1 is not installed. Install it, then start this again"
	yes "$1 is not installed. Run \"sudo $how\" now?" || stop "$1 is needed"
	if [ "$(id -u)" = 0 ]; then $how; else sudo $how; fi
	command -v "$1" >/dev/null || stop "$1 was not installed"
}

# ---- DeltaPatcher ----
get_deltapatcher() {
	local kind want got name file
	case "$(uname -s)-$(uname -m)" in
		Linux-x86_64) kind=linux-x64 want=4585d50f4b4b6d817085ca0e01001b83730fc22eb1416e97cfd56d31412d01d6;;
		Darwin-arm64) kind=macos-arm64 want=bd7912601463759407c32965c2339e2e848906e395cd2b956fb98b26539272f3;;
		*) stop "there is no DeltaPatcher for this computer ($(uname -s) $(uname -m)): https://github.com/2cwldys/deltapatcher";;
	esac
	DP="$TOOLS/$DP_VERSION/deltapatcher-cli"
	[ ! -x "$DP" ] || return 0
	need tar tar tar tar
	mkdir -p "$TOOLS/$DP_VERSION"
	name="deltapatcher-$DP_VERSION-cli-$kind.tar.gz"
	rm -f "$TOOLS/dp.part"
	# the one for Linux comes with the game; the one for macOS, or one that is missing here, is fetched
	for file in "$HERE/$name" "$HERE/../../H9XASH/mods_publishing/$name"; do
		if [ -f "$file" ] && [ "$(sha "$file")" = "$want" ]; then cp -- "$file" "$TOOLS/dp.part" || stop "it could not be copied"; break; fi
	done
	if [ ! -f "$TOOLS/dp.part" ]; then
		hint "Fetching DeltaPatcher $DP_VERSION (once) ..."
		curl -fL --proto '=https' --progress-bar -o "$TOOLS/dp.part" "$DP_BASE/$name" || stop "it could not be downloaded"
	fi
	got="$(sha "$TOOLS/dp.part")"
	if [ "$got" != "$want" ]; then rm -f "$TOOLS/dp.part"; stop "what came is not the DeltaPatcher we expect, so it was deleted. Try again later"; fi
	tar -xzf "$TOOLS/dp.part" -C "$TOOLS/$DP_VERSION" || stop "it could not be unpacked"
	rm -f "$TOOLS/dp.part"
	[ -x "$DP" ] || stop "deltapatcher-cli is not in it"
}

set_server() {
	local admin line run fp as
	need ssh openssh-client openssh-clients openssh
	hint "It needs Ubuntu or Debian, and a name that points at it, such as mods.example.net."
	ask "The server's name" "$S_HOST"; S_HOST="$(printf '%s' "$REPLY" | lower | sed 's|^https\{0,1\}://||; s|/.*$||')"
	[[ "$S_HOST" =~ ^[a-z0-9]([a-z0-9-]*[a-z0-9])?(\.[a-z0-9]([a-z0-9-]*[a-z0-9])?)+$ && ! "$S_HOST" =~ ^[0-9.]+$ ]] || stop "that is no name such as mods.example.net. A bare IP address does not work here: https needs a name"
	ask "SSH port" "${S_PORT:-22}"; S_PORT="$REPLY"
	[[ "$S_PORT" =~ ^[0-9]{1,5}$ ]] || stop "a port is a number"
	if [ ! -f "$SSH_KEY" ]; then
		mkdir -p -m 700 "$HOME/.ssh"
		# no passphrase: this key can only upload, as a user of its own; what players trust is the signing key
		echo | "$DP" ssh keygen --path "$SSH_KEY" --passphrase-stdin >/dev/null || stop "the key for the server could not be made"
	fi
	hint "A server that has no mods yet is set up for you now: web server, https and an upload user."
	if yes "Is it new for mods?"; then
		ask "The user you log in to the server with" root; admin="$REPLY"
		[[ "$admin" =~ ^[A-Za-z0-9_][A-Za-z0-9._-]*$ ]] || stop "that is no user name"
		line="$("$DP" ssh pubkey --path "$SSH_KEY" | tail -n 1)"
		run='f=$(mktemp) && echo '"$(tr -d '\r' < "$HERE/vps_setup.sh" | base64 | tr -d '\n')"' | base64 -d > $f && s= && { [ $(id -u) = 0 ] || s=sudo; } && $s bash $f '"$S_HOST $(printf '%s' "$line" | base64 | tr -d '\n')"'; r=$?; rm -f $f; exit $r'
		hint "Your server asks for its password now. Nothing shows while you type."
		hint "The first time it also shows its fingerprint: answer yes."
		ssh -t -p "$S_PORT" "$admin@$S_HOST" "$run" || stop "the server was not set up; what it said is above. You can start this again as often as you like"
	fi
	as="$S_HOST"; [ "$S_PORT" = 22 ] || as="[$S_HOST]:$S_PORT"
	fp="$(ssh-keygen -F "$as" -l 2>/dev/null | grep -o 'SHA256:[A-Za-z0-9+/=]*' | sort -u | paste -sd, -)"
	"$DP" ssh trust --host "$S_HOST" --port "$S_PORT" ${fp:+--accept "$fp"} || stop "the server's key was not trusted"
	"$DP" ssh test --host "$S_HOST" --port "$S_PORT" --user "$SERVER_USER" --key "$SSH_KEY" || stop "the upload user $SERVER_USER cannot log in there. Start this again and answer y to \"Is it new for mods?\""
}

# what is wrong with the address, or nothing. curl asks for no compression and follows no redirect here
test_address() {
	local got="$TOOLS/there.json" code blob
	code="$(curl -s --max-time 20 -o "$got" -w '%{http_code}' "${S_URL}manifest.json")" || { say "${S_URL}manifest.json does not answer (curl $?)."; return; }
	[ "$code" = 200 ] || { say "${S_URL}manifest.json answers $code."; return; }
	blob="$(grep -oE '"sha256": *"[0-9a-f]{64}"' "$got" | head -n 1 | grep -oE '[0-9a-f]{64}')"
	[ -n "$blob" ] || { say "${S_URL}manifest.json is not the release's list: a web page came instead."; return; }
	if [ "$S_WHERE" = 2 ]; then [ "$(sha "$got")" = "$(sha "$OUT/manifest.json")" ] || { say "The manifest.json there is another one than the one just made: upload it again, last of all."; return; }
	else grep -qF "\"version\": \"$S_VERSION\"" "$got" || { say "The release there is not the one just made."; return; }; fi
	code="$(curl -sI --max-time 20 -o /dev/null -w '%{http_code}' "${S_URL}blobs/$blob")"
	[ "$code" = 200 ] || say "The folder blobs is not there, or not all of it ($code)."
}

# ---- one mod, step by step ----
printf '\n  %sHAVOC 9%s   %sPUBLISH A MOD%s\n  %s============================================================%s\n' "$B" "$N" "$M" "$N" "$M" "$N"
say "  You need a havoc9.org account: you sign in on the site at the last step."
hint "Enter takes the answer in [ ].  Ctrl+C stops, and nothing is lost."

# A mod that was published from another computer: its name and version as they are at its address (T_NAME, T_VERSION, T_URL), and the
# signing key it was signed with. With another key or name the update would wait for a person
T_NAME= T_VERSION= T_URL=
other_computer() {
	local got="$TOOLS/there.json"
	head_line "" "A mod from another computer"
	say "  Bring two things from that computer:"
	choice 1 "Your mod's folder" "maps, models, sound ..."
	choice 2 "Your signing key" "~/.config/deltapatcher/signing-key.pem"
	hint 'On Windows the key is %APPDATA%\DeltaPatcher\signing-key.pem.'
	say
	if [ -f "$SIGN_KEY" ]; then
		bad "This computer has a signing key already, and it is used. If your mod was signed with"
		bad "another one, a person has to look at the update before players get it."
	else
		while :; do
			ask "The key file (type its path, or drag it in here)"
			[ -f "$REPLY" ] && [ "$(wc -c < "$REPLY")" -lt 20480 ] && grep -qE -- '-----BEGIN [A-Z ]*PRIVATE KEY-----' "$REPLY" && break
			bad "That is not a signing key. The file is called signing-key.pem."
		done
		mkdir -p "$(dirname "$SIGN_KEY")"
		(umask 077; cat -- "$REPLY" > "$SIGN_KEY") || stop "the key could not be copied"
		good "The key is on this computer now. Its passphrase is the same as before."
		hint "Delete the copy you brought it with, such as on a USB stick."
	fi
	say
	need curl curl curl curl
	mkdir -p "$TOOLS"
	hint 'The address: on havoc9.org under Mods, My mods, press "New release" beside your mod.'
	while :; do
		ask "Address of your mod"
		[[ "$REPLY" =~ ^https://[^/:?#@[:space:]]+/[^?#[:space:]]*$ ]] || { bad "It begins with https:// and has no port in it."; continue; }
		T_URL="${REPLY%manifest.json}"; T_URL="${T_URL%/}/"
		[ "$(curl -s --max-time 20 -o "$got" -w '%{http_code}' "${T_URL}manifest.json")" = 200 ] || { bad "Nothing answers there."; continue; }
		T_NAME="$(sed -n 's/^ *"name": *"\([^"\\]*\)".*/\1/p' "$got" | head -n 1)"; T_VERSION="$(sed -n 's/^ *"version": *"\([^"\\]*\)".*/\1/p' "$got" | head -n 1)"
		[ -z "$T_NAME" ] || [ -z "$T_VERSION" ] || break
		bad "There is no mod at that address."
	done
	good "Found $T_NAME $T_VERSION"
}

# the folders of the mods published from here, the newest first
LIST="$TOOLS/mods.txt"
DIR="${1:-}"
if [ -z "$DIR" ]; then
	mods=()
	if [ -f "$LIST" ]; then
		while IFS= read -r d; do
			[ -d "$d" ] && [ -f "$d.publish.txt" ] && grep -q '^name=.' "$d.publish.txt" && [ "${#mods[@]}" -lt 20 ] && mods+=("$d")
		done < "$LIST"
	fi
	head_line "" "What do you want to do?"
	choice 1 "Publish a new mod"
	choice 2 "Update a mod I published from another computer"
	choice 3 "Hide, show or take down a mod" "on havoc9.org"
	n=4
	for d in ${mods[@]+"${mods[@]}"}; do
		choice "$n" "Update $(sed -n 's/^name=//p' "$d.publish.txt" | head -n 1)" "now $(sed -n 's/^version=//p' "$d.publish.txt" | head -n 1)"; n=$((n + 1))
	done
	say
	[ "$n" -gt 4 ] || hint "Mods you publish from this computer are listed here afterwards, to update them."
	while :; do ask "1 to $((n - 1))"; [[ "$REPLY" =~ ^[1-9][0-9]?$ ]] && [ "$REPLY" -lt "$n" ] && break; done
	if [ "$REPLY" = 3 ]; then
		head_line "" "Hide, show or take down"
		say '  "My mods" opens on havoc9.org, with all the mods of your account. Beside each:'
		choice "Hide" "nobody new can get it; who has it keeps it" "you can show it again"
		choice "Take down" "it leaves the list, and players' games delete it"
		say
		hint "Your own folder and the files on your server stay. Delete those yourself, after taking the mod down."
		show "${SITE}?v=mine"; exit 0
	fi
	if [ "$REPLY" = 2 ]; then other_computer; elif [ "$REPLY" -gt 3 ]; then DIR="${mods[$((REPLY - 4))]}"; fi
fi

head_line "1 of 5" "Your folder"
if [ -z "$DIR" ]; then
	say "  Type the path of your mod's folder, or drag the folder in here."
	hint "It has folders such as maps, models and sound in it."
	hint "No folder yet? Type a name for your mod, and an empty one is made for you."
	say
	ask "Folder, or a new name"; DIR="$REPLY"
fi
if [ ! -d "$DIR" ]; then
	case "$DIR" in */*) stop "there is no folder $DIR";; esac
	slug="$(printf '%s' "$DIR" | lower | tr -cs 'a-z0-9' '-' | sed 's/^-//; s/-$//')"
	[ -n "$slug" ] || stop "take a name with letters"
	DIR="$HOME/HAVOC 9 mods/$slug"
	mkdir -p "$DIR"/{maps,mapconfigs,models,sound,sprites,materials,gfx/env,media}
	good "Made $DIR"
	say "  Put your files into its folders: maps into maps, models into models, sounds into sound."
	hint "A .wad goes beside the folders."
	show "$DIR"; wait_for "Press Enter when your files are in it"
fi
DIR="$(cd -- "$DIR" && pwd)"
[ "$DIR" != / ] || stop "that is the whole computer. Make a folder for the mod"
hint "$DIR"
until look_through "$DIR"; do wait_for "Put that right, then press Enter to look again"; done

SLUG="$(basename "$DIR" | lower | tr -cs 'a-z0-9' '-' | sed 's/^-//; s/-$//')"; SLUG="${SLUG:-mod}"
SET="$DIR.publish.txt" OUT="$DIR-release"
S_NAME= S_VERSION= S_WHERE= S_HOST= S_PORT= S_URL= S_SENT=
if [ -f "$SET" ]; then
	while IFS='=' read -r k v; do case "$k" in name) S_NAME="$v";; version) S_VERSION="$v";; where) S_WHERE="$v";; host) S_HOST="$v";; port) S_PORT="$v";; url) S_URL="$v";; sent) S_SENT="$v";; esac; done < "$SET"
fi
if [ -n "$T_URL" ]; then S_NAME="$T_NAME" S_VERSION="$T_VERSION" S_URL="$T_URL" S_SENT=yes; fi
# a mod that has an address keeps it, whatever its folder is called here
if [[ "$S_URL" =~ ^https://([^/]+)/([^/]+/)*([A-Za-z0-9._-]+)/$ ]]; then SLUG="${BASH_REMATCH[3]}"; S_HOST="${S_HOST:-${BASH_REMATCH[1]}}"; fi
save() {
	printf 'name=%s\nversion=%s\nwhere=%s\nhost=%s\nport=%s\nurl=%s\nsent=%s\n' "$S_NAME" "$S_VERSION" "$S_WHERE" "$S_HOST" "$S_PORT" "$S_URL" "$S_SENT" > "$SET"
	mkdir -p "$TOOLS"
	{ printf '%s\n' "$DIR"; [ ! -f "$LIST" ] || grep -vxF -- "$DIR" "$LIST"; } > "$LIST.new"; mv "$LIST.new" "$LIST"
}

head_line "2 of 5" "Name and version"
if [ -n "$S_NAME" ]; then say "  $B$S_NAME$N   ${D}now $S_VERSION$N"
else
	hint "Players see the name. Choose it well: it stays the same for ever."
	while :; do
		ask "Name of the mod"; S_NAME="$REPLY"
		case "$S_NAME" in *[!\ -~]*|*[\"%\;^\\\$]*) ;; *) [ "${#S_NAME}" -gt 60 ] || break;; esac
		bad 'At most 60 plain letters, digits and signs, without " % ; ^ \ and $.'
	done
fi
[ -z "$S_VERSION" ] || hint "A new number for an update, or Enter to keep it for a quiet repair."
while :; do ask "Version" "${S_VERSION:-1.0}"; [[ "$REPLY" =~ ^[A-Za-z0-9._+-]{1,32}$ ]] && break; bad "Such as 1.0 or 1.2."; done
S_VERSION="$REPLY"
read -r -p "  ${C}What is new, in one line (or just Enter)$N: " NOTES || stop "no answer"

head_line "3 of 5" "Where players download it"
choice 1 "My own server (VPS)" "everything is sent there for you"
choice 2 "Ordinary web space" "you upload one folder yourself"
say
while :; do ask "1 or 2" "$S_WHERE"; case "$REPLY" in 1|2) S_WHERE="$REPLY"; break;; esac; done
need curl curl curl curl
get_deltapatcher
export DELTAPATCHER_CONFIG="$TOOLS/deltapatcher.ini" # its own settings: the app's projects are not touched
# it says nothing of a newer DeltaPatcher: this script says which one is used
if [ -f "$DELTAPATCHER_CONFIG" ]; then
	sed 's/^check_updates *=.*/check_updates = no/' "$DELTAPATCHER_CONFIG" > "$TOOLS/ini.part" && mv "$TOOLS/ini.part" "$DELTAPATCHER_CONFIG"
else printf '[window]\ncheck_updates = no\n' > "$DELTAPATCHER_CONFIG"; fi
if [ "$S_WHERE" = 1 ]; then
	if [ -n "$S_HOST" ] && [ -n "$S_PORT" ] && [ -n "$S_URL" ] && yes "Send it to $S_HOST as before?"; then :; else
		[ -z "$T_URL" ] || hint 'This computer has no login for your server yet. Answer y at "new for mods": it adds one, and changes nothing else there.'
		set_server
	fi
	new="https://$S_HOST/$SLUG/"
	if [ -n "$S_SENT" ] && [ -n "$S_URL" ] && [ "$S_URL" != "$new" ]; then bad "Your mod gets another address: $new"; bad 'Change it on havoc9.org too: My mods, Edit, before "New release".'; fi
	S_URL="$new"
fi
save

if [ "$S_WHERE" = 1 ]; then head_line "4 of 5" "Sign it and send it"; else head_line "4 of 5" "Sign it"; fi
if [ ! -f "$SIGN_KEY" ]; then
	say "  First your signing key, once for all your mods. It proves that a release comes from you."
	hint "Choose a passphrase of 10 letters or more. Nothing shows while you type."
	say
	"$DP" sign keygen --path "$SIGN_KEY" || stop "no key was made"
	say
	bad "KEEP A COPY of this file, and remember its passphrase:"
	say "  $B$SIGN_KEY$N"
	bad "Without them you cannot update your mods. Give them to nobody: we never ask."
	say
fi
hint "Type the passphrase of your signing key when it asks. Nothing shows while you type."
say
WITH=(--name "$S_NAME" --version "$S_VERSION" --notes "$NOTES" --sign "$SIGN_KEY")
if [ "$S_WHERE" = 1 ]; then
	"$DP" release "$DIR" "${WITH[@]}" --to sftp --host "$S_HOST" --port "$S_PORT" --user "$SERVER_USER" --key "$SSH_KEY" --remote-root "$SERVER_ROOT/$SLUG"
else "$DP" publish "$DIR" "$OUT" "${WITH[@]}"; fi || stop "it was not released; the reason is above. Start this again: your answers are kept"
save
say
if [ "$S_WHERE" = 1 ]; then good "Signed and sent."
else
	good "Signed."
	say
	say "  Now upload it. This folder holds your release: $B$OUT$N"
	if [ -n "$S_SENT" ]; then choice 1 "Open the folder $SLUG on your web space"; else choice 1 "Make a folder $SLUG on your web space"; fi
	choice 2 "Upload blobs and sigs into it first"
	choice 3 "Upload manifest.json last"
	hint "Not your maps and models themselves: they are in blobs already."
	say
	show "$OUT"; wait_for "Press Enter when all of it is uploaded"
	hint "Its address looks like https://example.net/$SLUG/"
	while :; do
		ask "Address of that folder" "$S_URL"
		if [[ "$REPLY" =~ ^https://[^/:?#@[:space:]]+/[^?#[:space:]]*$ ]]; then S_URL="${REPLY%manifest.json}"; S_URL="${S_URL%/}/"; break; fi
		bad "It begins with https:// and has no port in it."
	done
	save
fi

head_line "5 of 5" "Show it on havoc9.org"
while why="$(test_address)"; [ -n "$why" ]; do
	bad "$why"
	[ "$S_WHERE" = 2 ] || hint "A new server needs a minute for its https certificate. Its name must point at it (DNS), and ports 80 and 443 must be open."
	yes "Look again?" || stop "start this again when ${S_URL}manifest.json opens in a browser"
done
good "Your release is online. Its address, to copy:"
say "  $B$S_URL$N"
say
say "  On the page that opens:"
if [ -n "$S_SENT" ]; then
	choice 1 'Open your mod and press "New release"'
	choice 2 'Press "Look at it"'
	choice 3 'Press "Send it out"' "players get it at once"
	say
	hint 'Is your mod not there? Then it was never sent in: use "Add a mod" on that page.'
	show "${SITE}?v=mine"
else
	choice 1 "Sign in, if it asks"
	choice 2 'Paste the address and press "Look at it"'
	choice 3 'Add a picture and a few words, and press "Send in"'
	say
	hint "A person looks at your first release. Updates go out without waiting."
	S_SENT=yes; show "${SITE}?v=add"
fi
save
say
good "Done. For an update, change your files and start this again: your mod is in the list."
