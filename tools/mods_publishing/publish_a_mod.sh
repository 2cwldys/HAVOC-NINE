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
DP_VERSION=0.3.0
DP_BASE="https://github.com/2cwldys/deltapatcher/releases/download/v$DP_VERSION/deltapatcher-$DP_VERSION-cli"
TOOLS="${XDG_DATA_HOME:-$HOME/.local/share}/h9-mod-publisher"
SIGN_KEY="${XDG_CONFIG_HOME:-$HOME/.config}/deltapatcher/signing-key.pem" # the same one DeltaPatcher's app makes and uses
SSH_KEY="$HOME/.ssh/h9mods_ed25519"
SERVER_USER=h9mods SERVER_ROOT=/var/www/mods SITE=https://havoc9.org/mods/

say() { printf '%s\n' "$*"; }
head_line() { printf '\n== %s ==\n' "$*"; }
stop() { printf '\nSTOPPED: %s\n' "$*" >&2; exit 1; }
# ask <question> <answer of last time>: into REPLY
ask() {
	local was="${2:-}"
	while :; do
		read -r -p "$1${was:+ [$was]}: " REPLY || stop "no answer"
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
		mapconfigs/*/*) ;;
		mapconfigs/*.cfg) if ours "$base"; then say "The game has a map config of this name. Give your map another name."; fi; return;;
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
		maps/*/*) say "Maps and their texts lie in maps itself, not in a folder inside it.";;
		maps/*) case "$ext" in .bsp|.txt) if ours "$base"; then say "The game has a map or map text of this name. Give yours another name."; fi;; *) say "In maps/ only .bsp, .txt files are allowed.";; esac;;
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
	say "  $all files: everything in it is allowed."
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
	local kind want got
	case "$(uname -s)-$(uname -m)" in
		Linux-x86_64) kind=linux-x64 want=e74c2b61d1beb6e7189a554ed865829c25506696369f52fb0d21b73c22177c52;;
		Darwin-arm64) kind=macos-arm64 want=a5e8d6caa707b427d02ad4f0d9cfdfa391ae29f061182bd1e189df8e22efb77c;;
		*) stop "there is no DeltaPatcher for this computer ($(uname -s) $(uname -m)): https://github.com/2cwldys/deltapatcher";;
	esac
	DP="$TOOLS/$DP_VERSION/deltapatcher-cli"
	[ ! -x "$DP" ] || return 0
	need tar tar tar tar
	mkdir -p "$TOOLS/$DP_VERSION"
	say "Fetching DeltaPatcher $DP_VERSION (once) ..."
	curl -fL --proto '=https' --progress-bar -o "$TOOLS/dp.part" "$DP_BASE-$kind.tar.gz" || stop "it could not be downloaded"
	got="$(sha "$TOOLS/dp.part")"
	if [ "$got" != "$want" ]; then rm -f "$TOOLS/dp.part"; stop "what came is not the DeltaPatcher we expect, so it was deleted. Try again later"; fi
	tar -xzf "$TOOLS/dp.part" -C "$TOOLS/$DP_VERSION" || stop "it could not be unpacked"
	rm -f "$TOOLS/dp.part"
	[ -x "$DP" ] || stop "deltapatcher-cli is not in it"
}

set_server() {
	local admin line run fp as
	need ssh openssh-client openssh-clients openssh
	say "Your server needs a name that points at it, such as mods.example.net (its DNS record), and Ubuntu or Debian."
	ask "The server's name" "$S_HOST"; S_HOST="$(printf '%s' "$REPLY" | lower | sed 's|^https\{0,1\}://||; s|/.*$||')"
	[[ "$S_HOST" =~ ^[a-z0-9]([a-z0-9-]*[a-z0-9])?(\.[a-z0-9]([a-z0-9-]*[a-z0-9])?)+$ && ! "$S_HOST" =~ ^[0-9.]+$ ]] || stop "that is no name such as mods.example.net. A bare IP address does not work here: https needs a name"
	ask "SSH port" "${S_PORT:-22}"; S_PORT="$REPLY"
	[[ "$S_PORT" =~ ^[0-9]{1,5}$ ]] || stop "a port is a number"
	if [ ! -f "$SSH_KEY" ]; then
		mkdir -p -m 700 "$HOME/.ssh"
		# no passphrase: this key can only upload, as a user of its own; what players trust is the signing key
		echo | "$DP" ssh keygen --path "$SSH_KEY" --passphrase-stdin >/dev/null || stop "the key for the server could not be made"
	fi
	if yes "Is this server new for mods? Then it is set up now: web server, https, upload user"; then
		ask "The user you log in to the server with" root; admin="$REPLY"
		[[ "$admin" =~ ^[A-Za-z0-9_][A-Za-z0-9._-]*$ ]] || stop "that is no user name"
		line="$("$DP" ssh pubkey --path "$SSH_KEY" | tail -n 1)"
		run='f=$(mktemp) && echo '"$(tr -d '\r' < "$HERE/vps_setup.sh" | base64 | tr -d '\n')"' | base64 -d > $f && s= && { [ $(id -u) = 0 ] || s=sudo; } && $s bash $f '"$S_HOST $(printf '%s' "$line" | base64 | tr -d '\n')"'; r=$?; rm -f $f; exit $r'
		say "Now the server asks for your password (nothing shows while you type). The first time it also shows its fingerprint: answer yes."
		ssh -t -p "$S_PORT" "$admin@$S_HOST" "$run" || stop "the server was not set up; what it said is above. You can start this again as often as you like"
	fi
	as="$S_HOST"; [ "$S_PORT" = 22 ] || as="[$S_HOST]:$S_PORT"
	fp="$(ssh-keygen -F "$as" -l 2>/dev/null | grep -o 'SHA256:[A-Za-z0-9+/=]*' | sort -u | paste -sd, -)"
	"$DP" ssh trust --host "$S_HOST" --port "$S_PORT" ${fp:+--accept "$fp"} || stop "the server's key was not trusted"
	"$DP" ssh test --host "$S_HOST" --port "$S_PORT" --user "$SERVER_USER" --key "$SSH_KEY" || stop "the upload user $SERVER_USER cannot log in there. Start this again and answer y to \"Is this server new for mods?\""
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
say "HAVOC 9: PUBLISH A MOD"
say "From your folder to Browse Content. Enter takes what stands in [ ]. Ctrl+C stops; nothing is lost."
say "You need a havoc9.org account: the last step is on the site, where you sign in."
head_line "Step 1 of 5: your folder"
DIR="${1:-}"
if [ -z "$DIR" ]; then
	say "The path of your mod's folder: it has folders such as maps, models and sound in it."
	say "No folder yet? Type a name for your mod, and an empty one is made for you."
	ask "Folder, or a new name"; DIR="$REPLY"
fi
if [ ! -d "$DIR" ]; then
	case "$DIR" in */*) stop "there is no folder $DIR";; esac
	slug="$(printf '%s' "$DIR" | lower | tr -cs 'a-z0-9' '-' | sed 's/^-//; s/-$//')"
	[ -n "$slug" ] || stop "take a name with letters"
	DIR="$HOME/HAVOC 9 mods/$slug"
	mkdir -p "$DIR"/{maps,mapconfigs,models,sound,sprites,materials,gfx/env,media}
	say "Made $DIR"
	say "Put your files into its folders: a map into maps, models into models, sounds into sound, a .wad beside the folders."
	show "$DIR"; read -r -p "Press Enter when your files are in it " _ || stop "no answer"
fi
DIR="$(cd -- "$DIR" && pwd)"
[ "$DIR" != / ] || stop "that is the whole computer. Make a folder for the mod"
until look_through "$DIR"; do read -r -p "Put that right, then press Enter to look again " _ || stop "no answer"; done

SLUG="$(basename "$DIR" | lower | tr -cs 'a-z0-9' '-' | sed 's/^-//; s/-$//')"; SLUG="${SLUG:-mod}"
SET="$DIR.publish.txt" OUT="$DIR-release"
S_NAME= S_VERSION= S_WHERE= S_HOST= S_PORT= S_URL= S_SENT=
if [ -f "$SET" ]; then
	while IFS='=' read -r k v; do case "$k" in name) S_NAME="$v";; version) S_VERSION="$v";; where) S_WHERE="$v";; host) S_HOST="$v";; port) S_PORT="$v";; url) S_URL="$v";; sent) S_SENT="$v";; esac; done < "$SET"
fi
save() { printf 'name=%s\nversion=%s\nwhere=%s\nhost=%s\nport=%s\nurl=%s\nsent=%s\n' "$S_NAME" "$S_VERSION" "$S_WHERE" "$S_HOST" "$S_PORT" "$S_URL" "$S_SENT" > "$SET"; }

head_line "Step 2 of 5: name and version"
if [ -n "$S_NAME" ]; then say "This mod is $S_NAME. The name stays, or players could not update it."
else
	while :; do
		ask "Name of the mod, as players see it (it stays the same for ever)"; S_NAME="$REPLY"
		case "$S_NAME" in *[!\ -~]*|*[\"%\;^\\\$]*) ;; *) [ "${#S_NAME}" -gt 60 ] || break;; esac
		say '  At most 60 plain letters, digits and signs, without " % ; ^ \ and $.'
	done
fi
[ -z "$S_VERSION" ] || say "The last version was $S_VERSION. Enter keeps the number, for a quiet repair."
while :; do ask "Version" "${S_VERSION:-1.0}"; [[ "$REPLY" =~ ^[A-Za-z0-9._+-]{1,32}$ ]] && break; say "  Such as 1.0 or 1.2."; done
S_VERSION="$REPLY"
read -r -p "What is new, for players (one line; Enter for nothing): " NOTES || stop "no answer"

head_line "Step 3 of 5: where players download it"
say "  1  My own server (a VPS). Everything is sent there for you, and it can be set up for you too"
say "  2  Ordinary web space with https. You upload one folder yourself, with your host's file manager or FTP"
while :; do ask "1 or 2" "$S_WHERE"; case "$REPLY" in 1|2) S_WHERE="$REPLY"; break;; esac; done
need curl curl curl curl
get_deltapatcher
export DELTAPATCHER_CONFIG="$TOOLS/deltapatcher.ini" # its own settings: the app's projects are not touched
if [ "$S_WHERE" = 1 ]; then
	if [ -n "$S_HOST" ] && [ -n "$S_URL" ] && yes "Send it to $S_HOST as before?"; then :; else set_server; fi
	S_URL="https://$S_HOST/$SLUG/"
fi
save

head_line "Step 4 of 5: sign it and send it"
if [ ! -f "$SIGN_KEY" ]; then
	say "You need a signing key, once for all your mods. It proves that a release comes from you. Choose a passphrase of 10 letters or more."
	"$DP" sign keygen --path "$SIGN_KEY" || stop "no key was made"
	say "KEEP A COPY of $SIGN_KEY somewhere safe, and remember its passphrase."
	say "Without the two you cannot update your mods. Give them to nobody: we never ask for them."
fi
say "Type the passphrase of your signing key when it asks (nothing shows while you type)."
WITH=(--name "$S_NAME" --version "$S_VERSION" --notes "$NOTES" --sign "$SIGN_KEY")
if [ "$S_WHERE" = 1 ]; then
	"$DP" release "$DIR" "${WITH[@]}" --to sftp --host "$S_HOST" --port "$S_PORT" --user "$SERVER_USER" --key "$SSH_KEY" --remote-root "$SERVER_ROOT/$SLUG"
else "$DP" publish "$DIR" "$OUT" "${WITH[@]}"; fi || stop "it was not released; the reason is above. Start this again: your answers are kept"
save
if [ "$S_WHERE" = 2 ]; then
	say "Your release: $OUT"
	say "On your web space make a folder $SLUG, and upload what is IN the release folder into it: blobs and sigs first, manifest.json LAST."
	say "Never your maps and models themselves: they are in blobs already."
	show "$OUT"; read -r -p "Press Enter when all of it is uploaded " _ || stop "no answer"
	while :; do
		ask "The folder's address, such as https://example.net/$SLUG/" "$S_URL"
		if [[ "$REPLY" =~ ^https://[^/:?#@[:space:]]+/[^?#[:space:]]*$ ]]; then S_URL="${REPLY%manifest.json}"; S_URL="${S_URL%/}/"; break; fi
		say "  It begins with https:// and has no port in it."
	done
	save
fi

head_line "Step 5 of 5: havoc9.org"
while why="$(test_address)"; [ -n "$why" ]; do
	say "  $why"
	[ "$S_WHERE" = 2 ] || say "  A new server needs a minute for its https certificate. Its name must point at it (DNS), and ports 80 and 443 must be open."
	yes "Look again?" || stop "start this again when ${S_URL}manifest.json opens in a browser"
done
say "The internet can see your release. Its address:  $S_URL"
if [ -n "$S_SENT" ]; then
	say 'The page that opens now is My mods. Open your mod, press "New release", "Look at it", then "Send it out". Players get it at once.'
	say 'Is it not there? Then it was never sent in: use "Add a mod" on that page, with the address above.'
	show "${SITE}?v=mine"
else
	say 'The page that opens now is "Add a mod" (sign in first). Paste the address, press "Look at it", fill in the rest and press "Send in".'
	say "A person looks at your first release. Later ones go out without waiting."
	S_SENT=yes; show "${SITE}?v=add"
fi
save
say "For an update: change the files in your folder and start this again. Everything else is remembered."
