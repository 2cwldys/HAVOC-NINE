CENTRAL_DEBUG
=============

A window for HAVOC 9's central ARP database. It finds what is wrong in it and repairs it; it changes characters,
factions, ships, admins, server blocks and settings; it reads the log, puts a character back to how it was, and hands a
problem to a CLI agent. The database is h9web's (h9web\modules\presence\arp.js; its header comment is the design).
central_cli.py does the reading, the lists of maps and the faction bars on the command line: THE COMMAND LINE below.

    central_debug.bat                        open the window (Python 3 from python.org; nothing else to install)
    central_debug.bat --local FILE           start with that database file picked
    central_debug.bat --remote URL --user N  start with that site and username filled in (the password is typed)
    py -3 central_debug.py --check           say what was found (Python, Tk, claude on PATH) and exit


CONNECTING
----------
The window asks first, one of two ways:

  LOCAL FILE  an h9web database file, opened directly. A local test site's is %LOCALAPPDATA%\h9web-local\data\h9web.db
              (or the "dataDir" of a config.json by hand); on the Windows VPS C:\havoc9\data\h9web\h9web.db; on Linux
              /var/lib/h9web/h9web.db.
              * Before every write the database is copied whole into the backups folder beside it, as
                central_debug-<yyyyMMdd-HHmmss>.db (UTC). Undoing an edit is restoring that copy.
              * While the h9web service has the file open, every write asks first and the answer defaults to No.
                SQLite is safe with two writers, but the normal way to edit a live site is REMOTE.
              * Edits are logged as the site's are: arp_log "admin_edit" with by "(central_debug <Windows user>)",
                and an audit_log row with that name.

  REMOTE      a running h9web (https://havoc9.org, or http://127.0.0.1:<port> for a test site on this machine), signed
              in as an H9 site admin (role admin). The password is sent once to sign in and never kept; the session
              cookie lives in memory only, and closing the window signs it out. Plain http is refused for any other
              host. Every request carries the site's own Origin, as the site's pages do (h9web's CSRF check).

%APPDATA%\central_debug.json remembers the last file, site and username (never a password).


THE WINDOW
----------
The row of names on top (and the View menu) switches between the pages; File has Connect, Ask an agent, the bundles
folder and the h9web log file.

  Check and repair  goes through the whole database and lists what is wrong: damaged data, containers missing or twice,
                    items that can't be, holds that never ended, ships without an owner, a port or a valid deed, trips
                    that never ended, factions without a leader or with members of nothing, money owed to nobody,
                    servers near their caps. Each line says what its repair does. Repair this does one; Repair all of
                    this kind does every line like it; both ask first. "by hand" means there is no repair by itself:
                    Open what it is about goes to the page. A ship that a server has now is never changed.
  Characters        Left: search by account or character name (empty: the 200 changed last); red rows are held by a
                    server now. Right: the character, his lease, money, bank, data (a JSON editor that says at once
                    whether the text is a valid object and how big), his containers with their items, and his last
                    100 log rows (double-click one for all of it).
                    Items: pick a container (or an item in it), type the item and the count, Set count; Remove item
                    takes it out. These wait, marked orange, until Save. Save sends money/bank/data first, then each
                    item, each with the rev it read. F5 reloads, Ctrl+S saves.
                    Force release ends the lease. Delete asks for the name typed exactly, and never while held.
                    Pay: an amount that comes into the bank account when the character is loaded next, so a running
                    game loses nothing.
                    As it was before the picked log line: shows money and items then and now, and puts them back. Deeds,
                    data, adventure and faction stay as they are. What was given to somebody else since then stays
                    there too, and would exist twice.
  Factions          the factions players made: name, bank, hidden on plaques, ranks with their pay and rights (these
                    wait for Save); members in, out and up or down, and who leads (at once). New faction makes one for
                    a character. End faction asks for its name typed; the bank goes to the leader when that character
                    is loaded next. The Middle Sea Republic and the Insurgency are part of the game and not in here.
                    Republic and Insurgency... says what those two are to the faction: declare war, offer or
                    answer friendship and peace (at once).
  Ships             every ship: name, fuel, price, owner, transponder, impound, crew with their rights, the cargo cell by
                    cell. All of it waits for Save. A ship that a server has now cannot be changed: Call it in has that
                    server stash it once nobody is aboard and let it go. End the hold is for a server that is gone or
                    stuck; what it had not saved is lost. New deed makes the old deeds void and puts a new one into the
                    owner's inventory. Remove ship asks for its name typed; its cargo goes with it.
                    Factions and ships are changed in REMOTE only; a LOCAL FILE shows them.
  Who gained        the characters that gained the most money and items in the last hours, after the log: where a cheat
                    or a fault that makes money shows. Money from another player counts as well.
  Central admins    accounts with ARP admin rights on every central server, and their flags (a to z, or *). Permanent
                    death spares their characters, and those of H9's site admins. The site's admin page has the same
                    list.
  Servers           each server's money and items created in the last hour against the caps (orange past 80%), and
                    the block switch with a reason (a blocked server's calls answer 403 blocked). Clear its last hour
                    counts what it made as nothing, so saves refused for a cap are taken again.
  Central maps      the two lists of maps on which central characters, ships and factions can be used, roleplay and
                    adventure, with the servers that play each now. Under them the maps that are being played and are
                    on neither list. Pick one or type a name, then Add / change: at once, no restart. The boxes take a
                    note and checksums; "From a file..." reads the checksum of a .bsp, and then only that file of the
                    map is let in. Remove asks for the name typed; who is in play there is still saved.
                    docs\ARP_CENTRAL.txt, "The central maps", says what a server does on a map that is not listed.
  Faction bars      accounts that may not serve the Republic or the Insurrection, with any character, on any central
                    server. Type the account, or Find... it by a character's name; pick the side or both; a reason,
                    which the player is told; until when (12h, 7d, or a date in UTC; empty is for good). Bar / change
                    counts within a minute, and a member leaves the faction. Grey rows are over. Remove asks for the
                    account's name typed. docs\ARP_CENTRAL.txt, "Faction bars".
  Log               arp_log filtered by account, action, character id and time (15m, 24h, 7d, a date, unix seconds).
                    Open the character; bring a deleted character back with what it had (only deletions logged since
                    the log keeps a deleted character's items); save the lines as a JSON file.
  The dead          permanent death: the switch (off unless you turn it on), and every character it has deleted, with
                    what it still had. Bring back undoes one death.
  All tables        every arp_ table as it is stored, with a filter by column (* for any text). Rows of money owed,
                    guests, boarding, trips, ports and invites can be removed here; all else is changed on its own page.
  Central settings  arp-settings.json on the service: slots, lease and renew times, money/item/data limits, log days,
                    the hourly caps, mapList (1: the lists of maps count; 0: central is open on every map), piecepayCap (the most a
                    character earns by work in a payday's time on every central server together; sent to the servers as
                    arp_h9_piecepay_cap, default 2500, 0: no limit). A box left empty uses the fallback. In force within a second, no restart. The
                    window's own checks (money limit, data size) follow what is in force.

A LOCAL FILE shows every page but Check and repair and Who gained, and changes characters, admins, servers, maps,
faction bars and settings only. Repairs, Pay, going back and bringing back are done by the running service: REMOTE.


LIVE EDITS: THE RULES
---------------------
  * A server holds a character while he plays (the lease, shown red with its seconds left). That server saves him
    every few minutes with the rev it read. Every admin edit bumps the character's rev (an item edit also the
    container's), so the holding server's next save is refused with 409 conflict and never writes its old copy over
    the edit.
  * That server then loads the character again as you left it, and tells the player. What he did since its last save
    is lost. To lose nothing, edit while he is offline.
  * Force release: the holding server can no longer save him (409 not_leased), and the player is back at the character
    screen.
  * A faction is in no server's hands: a change counts at once, and the servers hear of it with their next renewal.
  * An edit names the rev it read: if anything saved him since (the game, another admin), the edit is refused with
    "Changed since you read it". Reload and do it again.
  * Every change is in arp_log (action admin_edit: who, what, before, after) and in the audit log
    (arp.character.edit/items/release/delete, arp.admin.set/remove, arp.server.block/unblock, arp.settings.set,
    arp.map.add/change/remove, arp.bar.add/change/remove).
  * Settings edited as a LOCAL FILE are copied first to backups\arp-settings-<time>.json; the service writes
    "arp.settings_loaded" in its log when it takes them, or "arp.settings_rejected" with why (it keeps the last good
    ones). In LOCAL FILE mode the fallback column shows the defaults only: a moduleSettings.presence.arp in the
    service's config.json is not read here (REMOTE shows the real one).


ASK AN AGENT
------------
"Ask an agent" (the Characters page, or File) asks for a sentence about what is wrong, then writes a bundle folder:

    README.txt           what the admin said, the connection (never a password or cookie), how the database works,
                         where the code is
    character.json/.txt  the selected character with his containers, items, lease state and last 100 log rows
    log.json/.txt        the newest 300 arp_log rows
    settings.json, servers.json, admins.json
    h9web-log-tail.txt   LOCAL FILE: the end of the h9web log (a *h9web*.log near the database, such as
                         C:\havoc9\logs on the VPS; or journalctl -u h9web on Linux; File > h9web log file names one)
    PROMPT.txt, run-agent.cmd, run-agent.sh

and opens a new console there running the Claude Code CLI (claude) with a short prompt that points at README.txt and
asks it to help debug without changing anything. If claude is not on PATH it says so and opens the folder instead.
central_debug sends nothing anywhere itself; what the agent does is up to you in that console.
Bundles go to D:\temp\central_debug\bundles when D:\temp exists, else %LOCALAPPDATA%\central_debug\bundles
(CENTRAL_DEBUG_BUNDLES names another folder).


THE COMMAND LINE
----------------
central_cli.py, for scripts and for CLI agents. It uses central_debug.py's own code, so it needs the same Python with Tk,
but it opens no window.

    py -3 central_cli.py login                         sign in to https://havoc9.org: the username and password are typed
    py -3 central_cli.py whoami                        who is signed in, and how long still
    py -3 central_cli.py maps                          the two lists, and the maps played that are on neither
    py -3 central_cli.py maps add adv_mymap            says what it would do
    py -3 central_cli.py maps add adv_mymap --yes      does it
    py -3 central_cli.py maps add adv_mymap --file D:\maps\adv_mymap.bsp --yes    only that file of the map
    py -3 central_cli.py maps remove adv_mymap --yes   takes it off
    py -3 central_cli.py bars                          who is barred from the Republic or the Insurrection
    py -3 central_cli.py bars add NAME republic --reason "Sold the keys" --until 7d --yes    bars an account
    py -3 central_cli.py bars remove NAME republic --yes
    py -3 central_cli.py servers                       what each server made in the last hour, and whether it is blocked
    py -3 central_cli.py characters [text]             and: character ID, factions [text], faction ID, ships [text], ship ID
    py -3 central_cli.py log --action admin_edit --since 24h
    py -3 central_cli.py check                         what Check and repair finds; it repairs nothing
    py -3 central_cli.py admins    and    settings
    py -3 central_cli.py logout                        ends the session on the site and removes it here

maps add has more: --note "text", --sum SHA256, --keep-sums (the new checksum beside the old ones, while an update of the
map goes out), --any-file (no checksum any more). "maps add" on a map that is listed changes its entry.

bars: NAME is the havoc9.org account ("characters TEXT" finds it by a character's name). The side is republic, insurrection
or both. --until takes 12h, 7d or a date (UTC); a new bar without it is for good. A new bar needs --reason, and the player
reads it. "bars add" on an account that is barred changes its bar: what is not given stays, and --for-good takes the end away.

  --json         prints JSON, for a script
  --remote URL   another site, such as a test site on this PC: http://127.0.0.1:<port>
  --local FILE   a database file in place of a site; needs no sign-in
  --user NAME    the username; the password is always typed

Only add and remove, of maps and of bars, change anything. They print first what they will change, and do it only with --yes.

Exit status: 0 done. 1 refused, or it failed. 2 wrong arguments. 3 nothing changed, because --yes was missing. 4 not signed in.

SIGNING IN. A person does it, with central_debug's own sign-in: an H9 site admin's username and password, typed. No password
is taken from an argument, a variable or a file, and none is kept. What is kept is the session, in
%LOCALAPPDATA%\central_debug\session.bin, encrypted for this Windows user, for 8 hours (login --hours 1 to 72). While it is
there, every program of this Windows user can do with central_cli what that admin can. Use logout when the work is done.

FOR AN AGENT. You cannot sign in, and must not ask for the password.
  1. Run  py -3 tools\central_debug\central_cli.py whoami . Status 4: ask the person to run "login" in a console of their own.
  2. Read with --json. Reading changes nothing.
  3. To add or remove a map or a bar, run the command without --yes and show the person what it printed. Run it with --yes only when
     they have asked for that change.
  4. Run "maps" or "bars" again and say what it shows now.
Characters, factions and ships are changed in the window, by a person.


THE SITE ROUTES IT USES (all H9 site admin, CSRF-checked, audited)
----------------------
    GET    /api/presence/arp/admin/characters?q=<text>
    GET    /api/presence/arp/admin/characters/:id
    PUT    /api/presence/arp/admin/characters/:id          { rev, money?, bank?, data? }
    PUT    /api/presence/arp/admin/containers/:id/items    { rev, item, num }   num 0 takes it out
    POST   /api/presence/arp/admin/characters/:id/release
    DELETE /api/presence/arp/admin/characters/:id          { name }
    GET    /api/presence/arp/admin/factions?q=<text>, POST (a new one); GET, PUT /api/presence/arp/admin/factions/:id
    POST   /api/presence/arp/admin/factions/:id/rename, /end;  PUT, DELETE .../factions/:id/members/:member
    GET    /api/presence/arp/admin/ships?q=<text>, POST (a new one); GET, PUT /api/presence/arp/admin/ships/:id
    POST   /api/presence/arp/admin/ships/:id/call, /release, /deed, /end
    GET    /api/presence/arp/admins, PUT/DELETE /api/presence/arp/admins/:username
    GET    /api/presence/arp/servers, PUT /api/presence/arp/servers/:server
    GET    /api/presence/arp/maps, PUT /api/presence/arp/maps/:map   { sums?, note? }, DELETE .../maps/:map   { map }
    GET    /api/presence/arp/bars, PUT /api/presence/arp/bars/:username/:side   { reason?, until? }, DELETE (the same)   { username }
    GET    /api/presence/arp/log?account=&action=&character=&since=&until=&limit=
    GET    /api/presence/arp/settings, PUT /api/presence/arp/settings   { settings }
    GET    /api/presence/arp/admin/graves?q=<text>, POST /api/presence/arp/admin/graves/:id/restore
    GET    /api/presence/arp/admin/check, POST /api/presence/arp/admin/check/fix   { kind, key }
    GET    /api/presence/arp/admin/gains?hours=
    GET    /api/presence/arp/admin/tables, GET .../tables/:table?column=&value=&offset=, DELETE .../tables/:table/:row
    GET    /api/presence/arp/admin/characters/:id/past?log=, POST .../characters/:id/past   { log, rev }
    POST   /api/presence/arp/admin/log/:id/back, POST /api/presence/arp/admin/owed   { member, amount, why }
    DELETE /api/presence/arp/admin/flow/:server
Tests: h9web\test\arp.test.js, arpadmin.test.js, arpdeaths.test.js, arpcheck.test.js, arpmaps.test.js, arpbars.test.js.
