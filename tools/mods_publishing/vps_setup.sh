#!/usr/bin/env bash
# vps_setup.sh -- makes an Ubuntu or Debian server ready for your HAVOC 9 mods (docs/MODS_PUBLISHING.txt).
# publish_a_mod runs it for you over ssh. By hand, on the server:
#
#   sudo bash vps_setup.sh mods.example.net [the upload key's line, in base64]
#
# It makes the folder /var/www/mods and a user h9mods, who can only upload, and has the web server Caddy show the folder at
# https://<name>/ with a certificate of its own. It may run again at any time. A web server that is there already is left alone.
set -euo pipefail

NAME="${1:-}" KEY64="${2:-}"
MODS=/var/www/mods USER_NAME=h9mods CADDY=/etc/caddy/Caddyfile
say() { printf '%s\n' "$*"; }
fail() { printf 'STOPPED: %s\n' "$*" >&2; exit 1; }

[ "$(id -u)" = 0 ] || fail "run it as root: sudo bash vps_setup.sh $NAME"
[[ "$NAME" =~ ^[a-z0-9]([a-z0-9.-]*[a-z0-9])?\.[a-z0-9-]*[a-z][a-z0-9-]*$ ]] || fail "give the server's name, such as mods.example.net"
command -v apt-get >/dev/null || fail "this is for Ubuntu and Debian. For others: docs/MODS_PUBLISHING.txt, 4"

say "1. the folder and the upload user"
if ! id "$USER_NAME" >/dev/null 2>&1; then useradd --create-home --shell /bin/sh "$USER_NAME"; fi
mkdir -p "$MODS"
chown "$USER_NAME:$USER_NAME" "$MODS"
chmod 755 "$MODS"
if [ -n "$KEY64" ]; then
	line="$(printf '%s' "$KEY64" | base64 -d)"
	[[ "$line" =~ ^restrict,command=\"internal-sftp\"\ ssh-ed25519\ [A-Za-z0-9+/=]+(\ [^[:cntrl:]]*)?$ ]] || fail "the upload key is not one publish_a_mod made"
	home="$(getent passwd "$USER_NAME" | cut -d: -f6)"
	install -d -m 700 -o "$USER_NAME" -g "$USER_NAME" "$home/.ssh"
	touch "$home/.ssh/authorized_keys"
	grep -qxF -- "$line" "$home/.ssh/authorized_keys" || printf '%s\n' "$line" >> "$home/.ssh/authorized_keys"
	chown "$USER_NAME:$USER_NAME" "$home/.ssh/authorized_keys"
	chmod 600 "$home/.ssh/authorized_keys"
fi

say "2. the web server"
other="$(ss -Hltnp 'sport = :80 or sport = :443' 2>/dev/null | grep -o '"[^"]*"' | tr -d '"' | sort -u | grep -v '^caddy$' || true)"
if [ -n "$other" ]; then
	say "   This server has a web server already ($(printf '%s' "$other" | tr '\n' ' ')): it was left as it is."
	say "   Let it show the folder $MODS at https://$NAME/ and do not let it compress these files."
	say "   Lines for nginx and Apache: https://github.com/2cwldys/deltapatcher/wiki/Setting-up-a-VPS"
else
	if ! command -v caddy >/dev/null; then
		export DEBIAN_FRONTEND=noninteractive
		apt-get update -qq || true
		if ! apt-cache show caddy >/dev/null 2>&1; then
			# older ones (Ubuntu 22.04, Debian 11) do not have it: Caddy's own packages, as https://caddyserver.com/docs/install says
			apt-get install -y -qq curl gnupg ca-certificates >/dev/null
			from=https://dl.cloudsmith.io/public/caddy/stable
			curl -fsSL "$from/gpg.key" | gpg --batch --yes --dearmor -o /usr/share/keyrings/caddy-stable-archive-keyring.gpg || fail "Caddy's packages could not be reached: $from"
			curl -fsSL "$from/debian.deb.txt" -o /etc/apt/sources.list.d/caddy-stable.list || fail "Caddy's packages could not be reached: $from"
			chmod 644 /usr/share/keyrings/caddy-stable-archive-keyring.gpg /etc/apt/sources.list.d/caddy-stable.list
			apt-get update -qq || true
		fi
		apt-get install -y -qq caddy >/dev/null || fail "Caddy could not be installed. https://caddyserver.com/docs/install tells how; then run this again"
	fi
	mkdir -p /etc/caddy
	touch "$CADDY"
	if grep -qF "$NAME {" "$CADDY"; then
		say "   Caddy knows $NAME already."
	else
		cp -p "$CADDY" "$CADDY.before-h9mods"
		printf '\n# HAVOC 9 mods\n%s {\n\troot * %s\n\tfile_server\n}\n' "$NAME" "$MODS" >> "$CADDY"
		if ! said="$(caddy validate --adapter caddyfile --config "$CADDY" 2>&1)"; then
			cp -p "$CADDY.before-h9mods" "$CADDY"
			printf '%s\n' "$said" | tail -n 3
			fail "Caddy does not accept its settings, so they were put back"
		fi
	fi
	systemctl enable caddy >/dev/null 2>&1 || true
	systemctl reload-or-restart caddy || fail "Caddy does not start: journalctl -u caddy"
fi

say "3. the firewall"
if command -v ufw >/dev/null && ufw status 2>/dev/null | grep -q '^Status: active'; then
	ufw allow 80,443/tcp >/dev/null
	say "   Ports 80 and 443 are open in ufw."
else
	say "   No ufw here. If your host has a firewall page, open ports 80 and 443 on it."
fi
getent ahosts "$NAME" >/dev/null || say "   NOTE: $NAME points nowhere yet. Make its DNS record, with this server's address."
say "DONE. Mods go to $MODS/<mod>/ and are at https://$NAME/<mod>/"
