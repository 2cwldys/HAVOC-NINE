#!/usr/bin/env bash
# add-key.sh -- on a Linux VPS: lets a PC's SSH key log in (docs/ADD_AN_SSH_KEY.txt)
#
# Adds the PUBLIC key line that setup-pc copied to ~/.ssh/authorized_keys of the login (once; the keys there are kept), with the
# permissions sshd wants, and prints this server's fingerprint for the first login from the PC.
#
#   bash add-key.sh                     your own login; it asks for the line
#   sudo bash add-key.sh someone        that login's keys
#   bash add-key.sh "" "ssh-ed25519 AAAA..."   the line given
set -euo pipefail

user="${1:-${SUDO_USER:-$(id -un)}}"
line="${2:-}"
home="$(getent passwd "$user" | cut -d: -f6)"
[ -n "$home" ] || { echo "No such login: $user" >&2; exit 1; }

pattern='^(ssh-ed25519|ssh-rsa|ecdsa-sha2-nistp[0-9]+|sk-ssh-ed25519@openssh\.com|sk-ecdsa-sha2-nistp256@openssh\.com) [A-Za-z0-9+/]+=*( .*)?$'
while ! printf '%s' "$line" | grep -Eq "$pattern"; do
  if printf '%s' "$line" | grep -q 'PRIVATE KEY'; then
    echo "That is a PRIVATE key. Do not paste it anywhere; on the PC run setup-pc.cmd -New and use the new public line." >&2
    exit 1
  fi
  echo "Paste the public key line (it starts with ssh-ed25519), then Enter:"
  IFS= read -r line
  line="$(printf '%s' "$line" | tr -d '\r' | sed 's/^[[:space:]]*//;s/[[:space:]]*$//')"
done
body="$(printf '%s' "$line" | awk '{print $2}')"

dir="$home/.ssh"
file="$dir/authorized_keys"
mkdir -p "$dir"
touch "$file"
if awk '{print $2}' "$file" | grep -qxF "$body"; then
  echo "That key is already there."
else
  # a last line without its newline would glue the new key to it
  [ -s "$file" ] && [ -n "$(tail -c1 "$file")" ] && echo >> "$file"
  printf '%s\n' "$line" >> "$file"
  echo "Added the key for $user."
fi
chmod 700 "$dir"
chmod 600 "$file"
[ "$(id -u)" -eq 0 ] && chown -R "$user:" "$dir"

echo
for k in /etc/ssh/ssh_host_ed25519_key.pub; do
  [ -r "$k" ] && { echo "This server's fingerprint (the PC asks to trust it the first time: it must be this one):"; echo "  $(ssh-keygen -lf "$k")"; }
done
echo
echo "On the PC: setup-pc.cmd -User $user (if it is not Administrator), then scripts\\ssh\\test.cmd"
