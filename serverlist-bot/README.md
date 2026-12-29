# The H9 server list

The list the H9 Internet tab reads. The game asks it for `http://<host>:<port>/v1/servers/ts`
and gets back one `ip <address>` line for each server that is up. The line format is the
engine's own, described in `xash3d-fwgs/Documentation/protocol/http-server-list.md`.

It is one Python process: an HTTP service, and, when it has a Discord token (`serverlist.cfg`, or
the `H9_DISCORD_TOKEN` environment variable, or a systemd credential named `discord_token`), a Discord
bot with three slash commands whose status shows how many servers the list is tracking.

## What goes on the list

A server is listed only while it answers an A2S query. Every `poll_seconds` (5 by default)
the list asks each server again, and one that does not answer is off the list at that moment
(it is still asked, and is back when it answers; `expire_seconds`, 120, is when a silent one is
forgotten). A server that is shutting down says so (h9_heartbeat.ps1 sends `{"port": N, "closing": true}`
when the game ends) and is taken off at once. A server that shuts down leaves the list by itself.

A server gets on in one of three ways:

* `/addserver host:port` in Discord, by someone with the list role or Manage Server.
* A line in `servers.txt`, read when the list starts.
* A heartbeat: `POST /v1/heartbeat` with the shared key. See below.

Every way queries the address first. A server that does not answer is refused, and so is
one that runs a different game folder from `gamedir`.

## Setup

1. Run `install.bat`. It installs the Python packages and creates `serverlist.cfg`.
2. Open `serverlist.cfg` and set `heartbeat_key` to a long random string. Set `discord_token`
   only if you want the Discord commands. Leave it empty to run the list alone.
3. Check `serverlist.ini`. The port is 8081 by default -- not 8080: on Windows,
   Steam's own `steamwebhelper.exe` binds `127.0.0.1:8080` for its CEF remote-debugging
   port, and Windows routes loopback traffic to that more specific listener ahead of
   this list's `0.0.0.0:8080` wildcard bind, so the list would run and look fine while
   silently never receiving a single request from the game.
4. Run `run.bat` and leave its window open. The list writes `serverlist.log` beside itself.
5. Open `http://127.0.0.1:8081/v1/servers/ts` in a browser. It shows a comment line and no
   `ip` lines until a server gets on.

`serverlist.cfg` holds secrets and is git-ignored. Do not copy it anywhere that is shared.

The game finds the list through `networking.ini` in H9XASH, which ships with

    list_bot=https://havoc9.org/serverlist

On the VPS the list listens on 127.0.0.1:8081 and nginx passes `https://havoc9.org/serverlist/`
on to it (`havoc9.org/deploy/nginx-setup.sh`; `vps/linux/README-VPS.txt` sets the whole VPS up, the
list as the `h9-serverlist` service). The game reads `networking.ini` at each launch of
`h9xash.bat`. For a test list on this PC: `list_bot=http://127.0.0.1:8081` there, and in
`serverlist.ini` `public_url =` empty (and `host = 0.0.0.0` for players on the LAN, who use
`http://<this PC's LAN address>:8081`). `H9_SERVERLIST_HOME`, when set, names the folder that
holds `serverlist.ini`, `serverlist.cfg`, `servers.txt` and `serverlist.log` instead of this
one.

## Discord

Create an application in the Discord developer portal and name it what the bot should be
called in your server (for example "Master Server"), add a bot to it, and put the bot's token in
`serverlist.cfg`. The `H9_DISCORD_TOKEN` environment variable, or a systemd credential named
`discord_token` (`LoadCredential=` in the service), is read first when it holds something, so a
service can run without a secrets file in its folder.

Invite the bot to your server with the `bot` **and** `applications.commands` scopes. `bot` is what
puts it in the member list, where its coloured status shows; `applications.commands` is what makes
the slash commands appear. Set `guild_id` in `serverlist.ini` to the server's id, so the commands
appear at once.

* `/servers` lists the servers that answer now.
* `/addserver address` adds one. `/removeserver address` takes one off.

The bot's status follows the list, checked every 15 seconds:

* green, "tracking 3 servers": at least one server on the list answers;
* yellow, "no servers to track": the list is empty;
* red, "2 servers unreachable": servers are on the list, but none has answered in the last
  two polls. A server that stays silent is taken off after `expire_seconds`, and the status
  then turns yellow;
* red, "server list unreachable": `public_url` is set in `serverlist.ini` and the list cannot
  be fetched there;
* grey: the bot is not running. Discord shows that by itself.

Who may change the list: members with `role_id` (set in `serverlist.ini`), or, when that is
empty, anyone with Manage Server.

## The build in the bio

The bot's About Me (its Discord profile) names the H9XASH build the site hands out: "Serving H9XASH 1.64". Only the About Me names it; the status line never does. The build
comes from a file: `build_file` in `serverlist.ini` (on havoc9.org's Windows host `C:\havoc9\site\downloads\.build`, written by every delivery of `deploy-vps.ps1`). The bot
looks at it every 15 seconds, and when the number changed it sets the bio and logs one line, "Discord: About Me now names H9XASH 1.64"; when Discord refuses, it logs why
("About Me not changed") and tries again at the next look. So a version increase reaches the bio by itself: raise the build, deploy, and the line is in the bot's log a few seconds
after the delivery. No restart and nothing to edit. `verify-release.ps1`, the last step of a deploy, waits up to two minutes for that line and prints PASS or FAIL for it.
An empty `build_file` leaves the bio alone (a local test).

A patch with a letter (1.75b) counts too: the letter is in `release.json` beside that file, which the same delivery writes. The bio then says 1.75b, and the patch is
announced as a new version is. Going back to the plain build is not announced.

## Announcing a release

Set `release_channel` in `serverlist.ini` to a channel id and the bot posts one embed there when that same build number changes: "HAVOC 9 1.68", the download link, and how many servers
are live at that moment. It rides the signal the bio already follows, which is the point. `downloads/.build` is written when the site is actually handing the build out, so the
announcement cannot run ahead of the release: a delivery that uploads and is then refused by the host never writes it, and so announces nothing. Anything driven from the sending
end would announce a release the moment it was sent, whether or not it ever arrived.

The build it last announced is kept in `announced_build` beside `serverlist.ini`, because restarting the service must not post the same release again. The first run with no such file
records what is being served and says nothing: announcing a release that happened before any of this existed would be wrong. Delete that file to have the current build announced once.
The file is written only after Discord accepts the message, so an outage retries at the next look rather than losing the post.

The embed is H9 orange. A Discord embed carries exactly one colour, so `release_image` is the only place the purple can go; an empty or unreachable URL simply leaves the image out.
An empty `release_channel` means no announcement, and the bio still follows the build as before.

Set `release_role` to a role id and the announcement pings that role. Everything else the bot posts carries no mentions at all, so nothing it repeats (a server name, a player
name) can ping anybody; the release post alone carries its own permission, for that one role. An empty `release_role` means no ping.

It carries nothing but the build number, static text and a count: no addresses, no server names, no player names. The build is the string `build_file` held, and only after it matched
`[0-9][A-Za-z0-9._-]{0,31}` -- the bot refuses anything else as "not a build number" and leaves both the bio and the announcement alone.

## The ClamAV badge

When the ClamAV run on GitHub (`.github/workflows/clamav.yml`) for the build's commit is done, the bot edits that same post and adds a shields.io badge under the text: green "ClamAV passed" or
red "ClamAV failed", and "See the malware scan" under the link to the notes opens the page of that run. Nobody is pinged a second time.

The commit comes with the delivery: `deploy-vps.ps1` sends it with the updater's files, and the host writes it to `downloads/.commit` ("1.75b" and the commit) just before `.build`. The bot asks GitHub
about it every two minutes in the first hour and every ten minutes after that, for a day. The repository is public, so this needs no key. The run of a push to `main` counts and so does a pull request's; the
newest of each, and a failed one outweighs one that passed. A failed run that is started again and passes turns the badge green.

There is no badge while the run is not done, and none at all when the commit was not pushed within that day, or was pushed underneath a newer one: GitHub runs the check for the last commit of a push only.
The run looks at the files that push or pull request changed, not at the finished packages. "failed" is a refused file, or a run that could not do its work.

The post that waits is kept in `announced_scan.json` beside `serverlist.ini`, as a delivery restarts the bot. `scan_repo` in `serverlist.ini` names the repository; empty means no badge. Where
`release_image` is set, that picture keeps its place and the badge is shown small beside the text.

## Announcing a release by hand

`announce-release.cmd`, beside the bot, sends the same announcement on demand: for a release the bot did not post, because it was down or the setting came after the release. It
reads the same `serverlist.ini`, takes the token from `serverlist.cfg`, pings the same role, and records the build in `announced_build` afterwards so the bot does not post it a
second time.

    announce-release.cmd                 announce the build the site serves now
    announce-release.cmd --dry-run       show the message, send nothing
    announce-release.cmd --build 1.67    announce a particular build
    announce-release.cmd --force         send even if that build was announced already

Set `H9_SERVERLIST_HOME` when the bot's data is somewhere other than `C:\havoc9\data\serverlist`.

## Heartbeats

A heartbeat adds a server. The list then keeps it the same way as any other, by querying it.
The body is JSON, in one of two kinds:

* Without a key, the server announces itself: the list takes the address the heartbeat comes
  from (behind nginx, the X-Real-IP it names) with the port in the body. This is what a
  dedicated server started with `h9xash_server.bat` sends every 15 seconds (`h9_heartbeat.ps1`
  beside it; `heartbeat=0` under `[server]` in its `networking.ini` turns that off). Any other
  server can do the same on a timer, for example from cron:

      curl -X POST https://havoc9.org/serverlist/v1/heartbeat -H "Content-Type: application/json" -d "{\"port\":27015}"

  `open_heartbeats = 0` in `serverlist.ini` refuses these. They are held to limits, so that one machine cannot fill
  the list with servers it makes up: `heartbeats_per_minute` for an address (60; more is answered 429 with a
  Retry-After), `max_per_address` servers from one address (8) and `max_open_servers` in all (100). A server that is
  already on the list is always refreshed. More servers on one address than that need the heartbeat key, which is not
  held to any of them. At most four of these heartbeats are queried at once; the rest are answered 422 and send
  again 15 seconds later.

  Who a request "comes from" is decided by `proxy_header` in the `[http]` section of `serverlist.ini`: `x-real-ip` (the default:
  nginx sets it in every location and the list believes it only from this machine), `cf-connecting-ip` (behind a Cloudflare
  Tunnel, where cloudflared forwards a visitor's own X-Real-IP untouched and only CF-Connecting-IP can be believed), or `none` (the
  connection's own address). Anything that is not exactly one valid address is ignored.
* With `heartbeat_key` from `serverlist.cfg`, any address:

      curl -X POST https://havoc9.org/serverlist/v1/heartbeat -H "Content-Type: application/json" -d "{\"key\":\"<heartbeat_key>\",\"address\":\"<server public address>:27015\"}"

A server that `servers.txt` names by a host name (`havoc9.org:27015`) and that heartbeats from
that name's address is the same entry, not a second one.

Answers: 200 when the server answered its query, 401 for a wrong key (or no key while
`open_heartbeats` is 0), 403 for a keyless heartbeat that names another address or for an address
that `blacklisted.ini` names (below; the `error` says which), 400 for a bad
address or port or a body that is not JSON, 422 when no server answered at that address
(its UDP port is shut, say), the server runs another game folder, or a limit above is reached (the
answer's `error` says which), and 429 for a keyless heartbeat past `heartbeats_per_minute` or an
address that has sent too many wrong keys.

## Keeping a server off the list

`blacklisted.ini` names the servers the list will not list. `install.bat` makes it from
`blacklisted.ini.example`, and it blacklists nothing until you add a line. It is git-ignored, because it names other
people's servers. One entry to a line, and a `;` or `#` starts a comment, so a note can follow an entry:

    203.0.113.7           every server at that address, on any port
    203.0.113.7:27016     that one server
    203.0.113.0/24        every address in a range (IPv4)
    fake.example.com      every server that host name stands for (host:port for just one of them)

The list reads the file when it starts and again whenever it changes, so an edit takes hold within `poll_seconds`
with no restart. A line it cannot read is skipped and written to the log, and the rest still count.

Every way onto the list is held to it, the heartbeat key, `servers.txt` and `/addserver` included, so a moderator
cannot list a blacklisted server by mistake. A heartbeat from a blacklisted address is answered 403, and a server that is
on the list when an entry names it is taken off at the next poll. A host name that stands for a blacklisted address is
refused too. Take the line out and the server may list again. A refusal is written to the log once in ten minutes for
each address. Like the other data files, the file sits in `H9_SERVERLIST_HOME` when that is set.

## For a website: the JSON list

`GET /v1/servers/<gamedir>.json` is the same live list as the plain-text one, as actual
fields instead of a `#` comment a page would otherwise have to parse:

    {
      "gamedir": "ts",
      "generated": "2026-10-24T20:55:13Z",
      "servers": [
        {
          "address": "203.0.113.10:27015",
          "kind": "ip",
          "name": "HAVOC 9 -- Main",
          "map": "h9_te_neuropolis",
          "mode": "Siege 2/5",
          "players": 7,
          "max": 16,
          "bots": 3,
          "ping_ms": 12.3
        }
      ]
    }

* **mode** comes straight from the server's own game-description answer -- in this mod,
  `ts_matchmode.sma`'s `fw_gamedesc`, which already switches between `"Match Mode"` and
  `"Siege"` (or `"Siege n/m"` once an objective round is live) on its own, once a second,
  and names a claimed mode while one runs: `"Capture the Uplink"`, `"Wave Survival"`,
  `"Mech Warrior"` (each mode plugin's `tsm_gamedesc_*` cvar).
  Nothing new to run on the plugin side; this list was already receiving it on every query
  it makes and just wasn't reading it back.
* **ping_ms** is this bot's own round-trip time to the server, not a given website
  visitor's. Treat it as a rough "how far is this server from the list" figure, the same
  caveat any server browser's ping column carries.
* **map**, read as-is, is also the thumbnail lookup key `cl_presence.c` already uses for
  Discord Rich Presence (`h9_te_neuropolis` is sent straight through as the Discord
  `large_image` asset name) -- reuse that convention for a map thumbnail on a website too:
  look up an image named after this value, and fall back to one generic image for any map
  that doesn't have one yet. No thumbnail images exist anywhere in this project yet (this
  repo has no `maps/` or `screenshots/` art folder) -- generating or commissioning a set,
  one per shipped map, named to match, is separate follow-up work, not something this list
  can hand over on its own.

A page points at this the same way it would the plain-text list -- one URL, polled on a
timer (`setInterval`) or refreshed on load, e.g.:

    fetch("http://<list address>:8081/v1/servers/ts.json")
      .then(r => r.json())
      .then(data => {
        for (const s of data.servers) {
          // s.name, s.map, s.mode, s.players + "/" + s.max, s.ping_ms + " ms", s.address
        }
      });

## Limits

* IPv4 addresses and host names only. IPv6 is refused.
* Both kinds of server. A GoldSrc server (stock hlds, REHLDS) is listed as a `gs` line, a
  Xash one as `ip`, matching what the client already reads. Whether an Xash player can
  actually join a GoldSrc server once it is listed is a separate question -- see
  NETWORKING.txt section 6A, the Steam auth broker.
* The engine's HTTPS needs a `cacert.pem`. H9XASH already carries one, in
  `valve\extras.pk3` (xash-extras' own bundle). `https://` has not been tested
  against a real list yet; plain `http://` is what every setup here has used.
