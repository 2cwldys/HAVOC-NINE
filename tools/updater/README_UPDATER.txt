H9XASH-UPDATER

H9XASH-Updater.exe installs H9XASH, H9's client for The Specialists on Xash3D FWGS, and keeps it up
to date. It takes the place of downloading and unpacking H9XASH.zip by hand: each run asks havoc9.org
which files the current build has, compares them with your folder file by file, and downloads and
copies in only what changed. Your own files (settings, ids, saves, screenshots, sprays, logs) are
never touched.

  1. USING IT                   install, update, check, roll back
  2. WHERE H9XASH COMES FROM    havoc9.org (the default), git, or the published ZIP
  3. PUBLISHING A BUILD         stage-h9xash.ps1, dist\files, the site's files/
  4. YOUR ACCOUNT               linking the install to havoc9.org
  5. WHAT IT NEVER TOUCHES      your files
  6. SAFETY                     hashes, atomic swaps, the journal, the rollback
  7. FILES AND DISK SPACE       what it keeps where
  8. BUILDING                   dist\H9XASH-Updater.exe from tools\updater\


1. USING IT

Get H9XASH-Updater.exe from the dist folder of the HAVOC-NINE repository
(https://github.com/2cwldys/HAVOC-NINE). It runs on Windows 8.1 or later and needs nothing else
installed. Put it where H9XASH should go, D:\Games say, and run it:

  - It asks for the H9XASH folder. Enter takes H9XASH beside the exe (D:\Games\H9XASH), or the
    exe's own folder when that is already an H9XASH folder.
  - On the first run it offers to link your havoc9.org account (section 4). You can skip it.
  - It shows how many files are new, changed and removed, and asks before it changes anything.
  - Start the game with h9xash.bat in that folder, as always.

Run it again whenever you want the latest H9XASH. Close the game first: the updater will not change a
folder while HAVOC 9.exe, or any other program from that folder, is running.

Already have H9XASH from the ZIP? Put the updater beside that H9XASH folder, or in it, and run it. It
takes the folder over: files that already match are left alone, the others are replaced, and nothing
of yours is touched.

Options (H9XASH-Updater.exe --help lists them all):

  --dir <folder>     the H9XASH folder, without being asked
  --check            show what an update would change, and change nothing
  --repair           read every file of the game in full and put back what is missing, damaged or changed (not a settings file you edited: section 5); without it,
                     a file whose size and time did not change since the last update is taken as unchanged. The main
                     menu's Up to Date and Ahead of Update run it after a warning (h9_update repair)
  --rollback         undo the last update
  --status           what is installed, whether a rollback is possible, the account link
  --link             link the account now (also when it was skipped on the first run)
  --source git       the latest commit of the git repository instead, for developers (section 2)
  --source zip       the published H9XASH.zip instead, downloaded whole
  --cache <folder>   where the download cache goes (default: <folder>-updater-cache beside it)
  --yes              ask nothing, for scripts (the account step is skipped unless --link is given)
  --hd               also install the optional HD textures, or update them (section 9)
  --no-hd            do not ask about the HD textures and do not update them
  --hd-remove        take the HD textures back out again
  --hd-only          the HD textures alone, not the game (the game menu's Update Game: HD textures)
  --silent           no window, no output, no question (as --yes): what it does is in .h9xash-updater\updater.log, and
                     the exit code says whether it worked
  --wait-pid <pid>   first wait until that process has ended (the game that started the update), 120 s at most;
                     then, for at most 5 minutes more, until no program runs from the folder (a game slow to
                     close, a second copy, a server started from it), saying which it waits for
  --launch           start the game from the folder when it is over, whether the update worked or not; never a
                     second copy of a game that still runs. After a stop the reason stays on screen 15 s first.
                     The game menu's Update Game button runs updater\h9xash-update.exe (else H9XASH-Updater.exe):
                     --dir <folder> --yes --no-pause --skip-link --wait-pid <the game> --launch, and --no-hd,
                     --hd-only or --hd for the game, HD or both.
  --check-json FILE  for the game's main menu: compare the folder with the published build and write the counts to FILE
                     (format, ok, build, published, installed_build, installed_published, new, changed, removed, edited,
                     bytes, checked, unfinished, error; every value a string), changing nothing else. It asks nothing,
                     takes no lock, writes no log and runs while the game does. The game starts it hidden after each read
                     of release.json (--dir <folder> --check-json .h9xash-updater\check.json) and shows the result: the
                     patch's size beside Update Game, Repair Game when the build is current but files differ, or an
                     update that did not finish. An older updater that does not know the option fails, and the menu
                     goes by the build alone.
                     Not counted: what the game writes again by itself (ts\user.scr, ts\settings.scr, AMX Mod X's
                     cmdaccess.ini, RCBot's .rld), unless the release changed it since the last install; and in a source
                     checkout the files the release writes its own way (CHANGELOG.txt, bot_users.ini, users.ini).
                     Hidden, this and --mods: a console window of their own is hidden at once, a console the command was
                     typed in stays. updater.ini, [window] game_checks = 1, shows them (Windows; updater.ini.example).
  --prepare FILE     for the game's update screen: while the game runs, compare and download what the update needs into the
                     cache, and change no file of the game. FILE says how far it is, five times a second at most, every
                     value a string: step (compare, download, ready, none, failed), what (game, hd), done and total in
                     bytes, file and files, error. Hidden like --check-json. Exit code 0: the update that follows
                     (--silent --wait-pid <the game> --launch) finds everything in the cache and only swaps the files.
                     With --silent and --launch, .h9xash-updater\result.json says what came of it (ok, error), which
                     the menu shows when the game is back
  --mods check|install  for the game's Browse Content, started hidden by it with --dir <folder> --mod <number>
                     --mod-version <number> (and --mods-in-use, --game-pid): checks the release havoc9.org described in
                     ts_mods\.job\package.json (the approval of the mod, its author's signature, the names and kinds of its
                     files), and with "install" fetches it from its author's host, looks into the files (DeltaPatcher's file check,
                     and ClamAV where the PC has it) and puts it in ts_mods\<mod>\<release>.
                     --mods removed checks who signed the list of mods taken down (ts_mods\.job\removed.txt).
                     How it goes is in ts_mods\.job\state.txt. It asks nothing, the game has asked before, and it writes
                     nothing outside ts_mods. The download and the signatures are DeltaPatcher's, tools\deltapatcher; an exe
                     built without that submodule says so and does everything else.
  --hd-url <url>     where the HD textures are published (default: hd/ under --web-url)


2. WHERE H9XASH COMES FROM

web (the default). The build published on havoc9.org, at https://havoc9.org/files/ (section 3):
manifest.json lists every file of the build with its size and SHA-256, and each file is stored once
under its SHA-256. The updater fetches the manifest (only when it has changed: ETag), compares it
with your folder, and downloads only the files that are new or different, each one checked against
its SHA-256 before it goes in. A download cut short goes on from where it stopped at the next run.
No Git, no Git LFS and no GitHub are involved, so players cost the repository nothing.

git (--source git, for developers). The updater keeps its own copy of the repository's H9XASH folder
in the download cache: a shallow, sparse, partial clone of https://github.com/2cwldys/HAVOC-NINE.git
(branch main) that fetches only H9XASH\ and three small files from the repository's root
(VERSION.txt, stage-h9xash.ps1 and the stock networking.ini). Git LFS brings the maps, models and
archives as the files are checked out. The first run downloads about 530 MB of git data and 690 MB
from Git LFS; later runs fetch only what changed. Git LFS bandwidth is metered on GitHub (10 GiB a
month on a free account, billed to the repository's owner), which is why players use the web source.
It needs Git for Windows, which includes Git LFS: https://git-scm.com/download/win (Git LFS alone:
https://git-lfs.com). The cache checks out with Windows line ends (core.autocrlf true) and the LFS
filter set in its own git settings, so the developer's own git settings change nothing.

zip (--source zip). The published H9XASH.zip from https://havoc9.org/downloads/H9XASH.zip. It is
downloaded again, whole, only when the site's copy has changed (ETag and Last-Modified), unpacked in
the cache with every file's CRC checked, and then applied exactly as the other sources are.


3. PUBLISHING A BUILD

stage-h9xash.ps1 (the repository's root) publishes the web files every time it makes the ZIPs, from
the very tree it zips, so the web build is the ZIP's: the same files left out, the same configs
scrubbed. Into dist\files (-FilesDir to change it, -NoWebFiles to skip it) tools\updater\
publish_files.py writes:

  manifest.json           the build (VERSION.txt), and every file's path, size, SHA-256 and mode
  manifest.previous.json  the build before it (kept with the files, never served)
  <sha256>                each distinct file once, named by its SHA-256
  .htaccess               the rule below, for an Apache host

The files a new player starts from (networking.ini, terms_seen.ini and
tempdecal.wad) go in as seeds: the updater puts one only where the folder has none. A new file is written under a temporary
name and checked before it is renamed; every file is in place before the manifest that names it,
and files that neither this build nor the one before it names are removed after it, so a player in
the middle of an update can always finish it. The first publish copies about 1.2 GB; later ones only
the files that changed.

Then copy dist\files to the site's files/ folder, the files first and the manifest last:

  Linux VPS:    rsync -a --delay-updates --delete-after dist/files/ root@<host>:/var/www/havoc9.org/files/
  Windows VPS:  robocopy dist\files <ROOT>\site\files /E /XF manifest.json
                robocopy dist\files <ROOT>\site\files /MIR

vps\linux\setup.sh and vps\windows\setup.ps1 keep files/ when they put a new copy of the site in.

The folder is hidden from everyone but the updater. havoc9.org/deploy/nginx-setup.sh (the Linux
VPS), vps\windows\Caddyfile.template (the Windows VPS) and the .htaccess (an Apache host) all answer
404 to any request under /files/ that lacks the updater's X-H9-Updater: 1 header and its
H9XASH-Updater/ User-Agent, and to any name there but a SHA-256 or manifest.json; none lists the
folder. The manifest is sent with Cache-Control no-cache, the files with a year's immutable caching.
THIS HIDES THE FOLDER FROM BROWSERS AND SEARCH ENGINES; IT IS NOT SECURITY. Anyone can send those two
headers, and the files are the public game anyway: nothing secret may ever go in.


4. YOUR ACCOUNT

Linking tells H9's servers that this install is you, without a player id ever being typed, pasted or
shown. It is the same link the game's menu makes ("Link your Account", or h9_link in the console):

  1. the updater asks havoc9.org for a code and opens havoc9.org/link/ in your browser;
  2. you sign in there, check that the page shows the same code, and press LINK;
  3. the updater, which asks the site every few seconds, gets the link and stores it.

It is stored in user_id.ini as a protected= line: the player id and the link, encrypted with Windows
DPAPI for your Windows user on this PC. Only that user on this PC can open it; a copy of the file on
another PC, or under another Windows user, opens nothing. Each Windows user on the PC can link their
own account in the same install (four at most). device_id.ini, the install's device id, is made first
when the game has not made it yet, in the game's own format.

A link belongs to the site that made it, kept in the record as site= the way the game keeps it:
https://havoc9.org, or for a test a local h9web given with --link-site (http://127.0.0.1:<port> or
http://localhost:<port>, the sites the game's cl_h9_site takes). The game asks only that site
whether the link still stands, and only that site's answer can end it.

The account step comes once, on the first run, and you can skip it (N, or Ctrl+C while it waits).
Link later from the game menu, or with H9XASH-Updater.exe --link. Unlinking is done in the game (the
menu's "Unlink account", or h9_unlink) or on havoc9.org (ACCOUNT, LINKED GAMES).


5. WHAT IT NEVER TOUCHES

Everything stage-h9xash.ps1 leaves out of the client ZIP belongs to one player or one server, and the
updater never installs, replaces, removes or rolls it back, whatever a manifest or the repository
lists:

  - ids: user_id.ini, device_id.ini, .xash_id, every *_resolved.cfg;
  - settings: config.cfg (in any folder), video.cfg, opengl.cfg, networking.ini, terms_seen.ini;
  - your own files: the console history, the server history and favorites, saves, screenshots,
    demos, downloads (ts_downloads), your mods (ts_mods), the font cache, your spray (ts\tempdecal.wad), the spray cache
    (custom.hpk), voice_ban.dt;
  - a server's: ts_advertise.cfg, h9_presence.cfg, Legacy Roleplay's plugin list (configs\plugins-arp.ini)
    and its owner's own custom.cfg, custom.ini and plugins-custom.ini (configs\arp-legacy, docs\LEGACY_ROLEPLAY.txt),
    any *.key or *.env, ban lists, AMXX stats and
    vaults, RCBot's player-name list, its databases (ts\addons\amxmodx\data\sqlite3, Apollo RP's arp.sq3, and any
    .sq3, .sqlite or .db file: a new install makes its own and loads each map's shipped SQL file into it);
  - logs, process ids, backups (*.bak*), temporary and junk files, a Wine prefix kept in the folder.

With --source git, the release's own stage-h9xash.ps1 is read at every update too, and any rule it
adds joins these. publish_files.py refuses to publish a stage that holds any of them.

A SERVER'S SETTINGS (docs\SERVER_CUSTOM.txt). A settings file that somebody edited stays as it is, with --repair too, and none is
removed: the .cfg and .ini files in ts\addons\amxmodx\configs, server.cfg and its like, RCBot's .ini, h9xash_server.bat. The lists
of what a server loads (plugins.ini, modules.ini, Metamod's plugins.ini) are always the release's; what the host added to one or
switched off in it is carried over, for plugins.ini into plugins-custom.ini, which AMX Mod X reads after it and no update touches.
A copy of the list as it was stays in .h9xash-updater\your-configs. configs\custom and plugins\custom are the server's own folders.
The manifest's "known" holds the hashes of every version of these files H9 shipped, by which an edited one is told from an old one.

Files you add yourself, a picture in ts\logos say, are never removed: the updater removes only files
an earlier update installed that the new release no longer has, and keeps even those when you have
changed them since. A new install gets the seeds (section 3) only where the folder has none.


6. SAFETY

  - Every download is checked against its SHA-256 before it is kept; every new or changed file is
    then copied into .h9xash-updater\stage and checked again. Nothing in the game folder changes
    until every copy matches.
  - Each file then goes in by an atomic rename, so a file is always either the old one or the new one.
    The old one is kept in .h9xash-updater\rollback\files (as a hard link, so it costs no space).
  - A journal (rollback\journal.jsonl) records every step before it is taken. An update that fails
    part way, a file held open by another program say, puts every file back at once; one that was
    cut off (the window closed, the PC went off) is undone at the start of the next run.
  - It refuses while a program from the folder is running, while another updater works on it, when
    the release holds Git LFS pointer files instead of game files, and when a manifest names a path
    outside the folder.
  - It refuses a folder inside a git checkout or a TS Match Mode source folder: it keeps players'
    copies, never a source tree.
  - Every run is logged in .h9xash-updater\updater.log.
  - ITS OWN FILE. H9XASH-Updater.exe at the top of the folder is never part of an update: stage-h9xash.ps1
    leaves it out by name, so an updater never meets its own running file; it comes with the ZIP. Every
    update keeps a second copy current, updater\h9xash-update.exe, and the game menu's Update Game button
    runs that one, so the button always has the options it passes. When that copy updates itself, Windows
    may refuse to overwrite a running program: it is then renamed aside to h9xash-update.exe.h9old and
    the new one put in its place, and the next run deletes the .h9old. test_selfupdate.py tests it with
    the built exe: py -3 test_selfupdate.py --work D:\temp\updater-work --exe ..\..\dist\H9XASH-Updater.exe

H9XASH-Updater.exe --rollback undoes the last update (one update back: an update replaces the
previous rollback). It uses the copies kept in the folder, not the site. The next update installs
the newer files again.


7. FILES AND DISK SPACE

In the H9XASH folder, .h9xash-updater\ holds installed.json (the files the updater installed, with
size, time and SHA-256), updater.log, the rollback, your-configs (section 5), and link-asked (the first-run question was asked).
stage-h9xash.ps1 leaves the folder out of packages.

Beside it, <folder>-updater-cache\ (H9XASH-updater-cache) holds what each source needs. web: the last
manifest, and while an update runs the files it downloads, deleted once they are installed. git: the
git copy, about 1.6 GB (its checkout and git's own packed copy; git-lfs's copies are deleted after
each update). zip: the unpacked ZIP, about 1.3 GB. Delete the cache any time: the next run downloads
again. H9XASH itself takes about 1.3 GB, and an update needs room for the files it changes, twice
(the download and the stage).

The one-file exe unpacks itself (about 20 MB) into the Windows temporary folder while it runs and
removes that when it ends.


8. BUILDING

  tools\updater\build.cmd [-WorkDir <folder>] [-Python <python.exe>] [-UseInstalled]

makes dist\H9XASH-Updater.exe: Python 3.12 in a venv with exactly the packages pinned in
requirements-build.txt, PyInstaller one-file, no UPX, PYTHONHASHSEED=0 and a fixed build time, so the
same sources give the same exe (two builds, same SHA-256). The venv, PyInstaller's work files, pip's
cache and every temporary file go in -WorkDir (default tools\updater\.build, which git ignores). The
build ends by running the exe once and printing its SHA-256.

  py -3 tools\updater\test_updater.py --work <scratch folder> [--exe dist\H9XASH-Updater.exe]

tests it end to end in <scratch folder>\updater-test, with no network: a local git origin, an install
over a player's folder, an update after a change, a check-only run, the refusal while a program runs
from the folder, a failed update that undoes itself, recovery from an unfinished one, the rollback,
the LFS pointer guard, the ZIP source over a local web server, the web source (publish_files.py's
output behind a stand-in for the site's files/ with the same hiding rule: an install, a 304, a delta,
pruning, a resumed and a damaged download, a rollback, a missing file, a manifest with a bad path),
and the account step against a stand-in for havoc9.org.

Sources: h9xash_updater.py (everything but the account), h9link.py (the account step, after
h9web\lib\link.js and the engine's store), publish_files.py (the web files), test_updater.py,
build.ps1 and build.cmd. git tracks only two files in dist\: H9XASH-Updater.exe and .keep.


9. THE HD TEXTURES (OPTIONAL)

Every texture in the game, upscaled by an AI model and installed into ts\materials. The engine
reads those in place of the textures inside the maps and the models. Nothing of the game's own
art is changed or removed, so turning them off, or deleting them, goes straight back to what was
always there. The game plays exactly the same either way; it only looks sharper.

    H9XASH-Updater.exe --hd          install them, or bring them up to date
    H9XASH-Updater.exe --no-hd       skip them, and do not be asked
    H9XASH-Updater.exe --hd-remove   take them out again

The game's main menu offers them too, when they are not installed and the game is linked: Yes,
No, or Don't show again (needs_hd.ini beside the game; docs/HD_TEXTURES.txt).

On a first run the updater asks once. Say no and nothing is downloaded. Once they are installed
every later run keeps them up to date on its own, without --hd, the same as any other file.

They need a linked havoc9.org account. If this install is not linked yet, the updater offers the
same link it offers for the game: it opens the site in your browser, shows you a short code to
approve, and waits. No password is typed into the updater.

THE DOWNLOAD. About 10.5 GB the first time, and it is the same delta download as everything else
here: each texture is stored once under its own SHA-256, so a texture used by fifty maps is
fetched once, every file is checked against its hash before it is used, and a download cut short
goes on from where it stopped. After the first install, an update that changes fifty textures
downloads fifty files. You will see:

    [#########-------------]  42%  2174 of 6185 files, 4.4 GB of 10.5 GB

ROOM ON THE DISK. A first install wants about 40 GB free while it runs: the download cache, the
staged copy, and the installed textures themselves (about 19.7 GB, because many of the 9,765
files are the same texture under different names). The cache is emptied when it finishes. The
updater checks for the space first and stops before downloading anything if there is not enough.

TURNING THEM ON IN THE GAME. Installing them is not the same as using them:

    host_allow_materials 1      then reload the map, or restart the game
    host_allow_materials 0      back to the game's own textures

That setting is latched, which means it only takes effect on the next map load. It is also saved
in your config, so it stays as you left it.
