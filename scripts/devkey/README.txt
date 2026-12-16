DEVELOPER KEY -- central on your own build, in two steps
=========================================================

havoc9.org gives central (Apollo RP's characters, ships, factions) only to a server on the official preset. Your own
game runs a build in progress, so it needs the developer key: one half on your PC, one on the VPS. docs\CENTRAL_DEV_KEY.txt
has how it works. Never paste the key into a chat, an issue or a commit.

1. ON YOUR PC
   Double-click scripts\devkey\make-key.cmd.
   It makes H9XASH\ts\addons\amxmodx\data\h9_presence_dev.key (or keeps the one there) and copies the site's line to the
   clipboard without showing it. "make-key.cmd -New" makes a new key: do that if the old one was ever shown to anyone.

2. ON THE VPS
   Everything for the VPS is in scripts\devkey\vps\: copy that folder over (or have the repo there).
   Windows: right-click vps\install-key.cmd, Run as administrator. It reads
            the clipboard (Remote Desktop carries it over), so step 1 must be the last thing you copied. Without that:
            vps\install-key.cmd -Line "<the line>", or it asks.
   Linux:   sudo bash vps/install-key.sh, and paste the line when it asks.
   It writes <h9web data>\modules\presence\dev-keys (C:\havoc9\data\h9web on Windows, /var/lib/h9web on Linux, or the
   dataDir of the site's config.json), restarts h9web and shows its "presence.dev_keys" log line. The file then holds this
   key alone, so an older key stops working; --keep (Linux) or -Keep (Windows) adds it beside the others.

3. IN THE GAME
   Change the map. Central connects on any build.

TAKING IT BACK: delete the line in dev-keys on the VPS, restart h9web, and delete h9_presence_dev.key on the PC.
