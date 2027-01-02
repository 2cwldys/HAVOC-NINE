<#
.SYNOPSIS
  Packs H9XASH into a clean client ZIP for players to extract and play.

.DESCRIPTION
  Copies H9XASH into a temporary folder, leaving out everything that belongs to one
  player or one server rather than to the game:
    - ids: user_id.ini, device_id.ini, userid_resolved.cfg and every other *_resolved.cfg
      h9xash.bat writes on each launch;
    - secrets: ts_advertise.cfg (the Discord bot token), h9_presence.cfg and any *.key or
      *.env (a server's h9web key), ban lists (listip.cfg, banned.cfg);
    - a player's own files: config.cfg (any folder), video.cfg, opengl.cfg, the console
      history, the server history and favorites, saves, screenshots, demos, downloads,
      mods (ts_mods), the version of the mods pages' terms agreed to (terms_seen.ini),
      the font cache, the spray cache, AMXX stats and vaults, RCBot's player-name list;
    - databases: Apollo RP's SQLite database (ts\addons\amxmodx\data\sqlite3\arp.sq3: a server's accounts,
      wallets and inventories) and any other *.sq3, *.sqlite or *.db file, with its -journal, -wal and
      -shm files. The sqlite3 folder goes in empty, so a new install makes its own database on its first
      Apollo RP map and loads that map's SQL file into it. The SQL files themselves
      (ts\addons\amxmodx\configs\arp\maps\<map>\<map>.sql: the default jobs, properties and doors)
      are game data and stay in;
    - logs, process ids, backups (*.bak*), temporary and junk files.
  A new player then starts from the stock files a fresh install would have:
    - no ts\config.cfg at all: the engine runs ts\config.stock.cfg while there is none, so a ZIP
      unpacked over an older install leaves the player's own alone;
    - networking.ini and terms_seen.ini from the overlay templates (xash3d-h9-patches\overlay);
    - tempdecal.wad from TS 3.0, when there is one.
  Every config-like file left (.cfg .ini .lst .rc .json) is then scrubbed line by line:
  a line is removed when it sets a password, key, token, secret or player id, holds a
  SteamID, or holds a public IP address. The removed values are never printed.
  Last, the whole staged tree is scanned again. A Discord token, a webhook URL or a
  private key anywhere in it stops the run before a ZIP is written.
  H9XASH itself is only read, never changed.

  One run writes two packages, each in its own ZIP, from the same scrubbed stage:
    - dist\H9XASH.zip for Windows players: every file of H9XASH except the Linux-only ones
      (h9xash.sh, h9_userid.sh, clear_mods.sh, README_LINUX.txt, *.so);
    - dist\H9XASH-linux.zip for Linux players, with one H9XASH\ folder in it. Python's zipfile
      (through the py launcher) writes it as a Unix ZIP: the .sh files and every ELF binary at
      mode 0755, the .sh files with LF line ends, which unzip and Linux archive managers give
      back.
  What the Linux ZIP holds depends on whether a native Linux build exists. A native build is a
  folder laid out like H9XASH, H9XASH-linux beside this script or the one -LinuxNative names,
  with the xash3d client in it (xash3d, libxash.so, ts\dlls\ts_i386.so, h9xash.sh ...). Then
  the ZIP is native: the game's data from H9XASH with the build's files laid over it, and no
  .exe .dll .bat .cmd .ps1, no WebView2 folder and none of H9XASH's stock Linux .so files (the
  build brings its own); the read-back refuses a Windows file in it. A build with only xashds
  (the dedicated server) also gives dist\H9XASH-linux-server.zip the same way, and the players'
  Linux ZIP stays the Wine/Proton package. With no native build the Linux ZIP is that Wine/Proton
  package: the Windows game plus h9xash.sh, h9_userid.sh, clear_mods.sh and README_LINUX.txt (from xash3d-h9-
  patches\overlay when H9XASH has none yet), run under Wine or Proton; the run warns about it.
  Without Python 3 the Wine package keeps no file modes (its players start it with "bash
  h9xash.sh") and a native package is not made. Left out of every package: a Wine prefix kept
  inside H9XASH (drive_c, dosdevices, its .reg files), the MOTD web view's webview2\data and
  webview2\runtime folders, and .gitattributes.

  H9XASH.zip and H9XASH-linux.zip are the names havoc9.org's downloads page links to: both
  go in the site's downloads folder. The run warns when that page (havoc9.org\downloads\
  index.html beside this script) does not link them or shows another build.

  Unless -NoWebFiles is given, the same staged tree is published for H9XASH-Updater too
  (tools\updater\publish_files.py, through the py launcher), into -FilesDir: manifest.json,
  the build and every file's path, size, SHA-256 and mode, and each distinct file once,
  named by its SHA-256. havoc9.org serves that folder as /files/, and the updater downloads
  only the files a player's folder lacks or has changed. The files a new player starts from
  (networking.ini, terms_seen.ini and tempdecal.wad above) go in as seeds, which the
  updater puts only where a player has none. Files neither this release nor the one before
  it names are removed. Copy the folder to the site's files/ (tools\updater\
  README_UPDATER.txt, section 3).

  The same packages are built on Linux by stage-h9xash.sh, which starts stage_h9xash.py: a
  Python 3.8 port of this script (standard library only; it runs on Windows too). It follows
  the rules above in the same order and writes the same ZIPs, report and web files; its
  options are the parameters below as --dry-run, --linux-native DIR and so on. A rule changed
  here is changed there as well: stage_h9xash_test.py builds a small fake H9XASH, runs both
  scripts on it and compares the ZIPs, the staged files, the report and the stop conditions.

  Before anything is copied this script prepares the release, with tools\release-prepare.mjs of the
  source tree (D:\Downloads\TSM, or -Tsm, or the folder H9_TSM names; docs\H9_RELEASE.txt, 5): when a
  plugin or module differs from the ones of the package staged last (dist\.release-state.json), the
  build (VERSION in ts_matchmode.sma) goes up by one, build.bat and export.bat run so the plugins carry
  it, and the official presets (the AMX Mod X plugins' hashes) are written from what H9XASH holds; with
  nothing changed the build stays. After the ZIPs are written the package's build and hashes are
  recorded. A machine with no source tree, or no node, skips it with a warning and stages what is in
  H9XASH. stage_h9xash.py does not do this step: it is for the machine that builds.

.PARAMETER Source
  The H9XASH folder to pack. Default: H9XASH beside this script.

.PARAMETER OutDir
  Where the two ZIPs and the report go. Default: dist beside this script (git ignores it).

.PARAMETER StageDir
  Where the temporary copy is built before zipping (about 1.3 GB). Default: .stage inside
  OutDir, on the output's own drive; never %TEMP%, which is usually on C:.

.PARAMETER Name
  The ZIP's file name without .zip. Default: H9XASH, the name the downloads page links;
  the Linux package is <Name>-linux.zip. The build, read from VERSION.txt beside H9XASH,
  is in the report.

.PARAMETER AllowIp
  Public IP addresses that may stay in config files (a master server, say).

.PARAMETER DryRun
  Stage and scrub, write the report, keep the staged folder, but make no ZIP and no
  Linux package. The report lists what each package leaves out.

.PARAMETER KeepStage
  Keep the staged folder after zipping, to test-play it first.

.PARAMETER Lists
  Write a LIST for each package (dist\H9XASH.zip.list.json, H9XASH-linux.zip.list.json, H9XASH-linux-server.zip.list.json) instead of a ZIP: the
  entries the ZIP would hold, each with the staged file it comes from. vps\windows\delta.py plan --list reads them and the host builds the
  ZIPs, so a release does not compress and read back three ZIPs of a gigabyte here. The staged folder is KEPT (the lists point into it);
  deploy-vps.ps1 removes it once it has what it needs. Old ZIPs of the same names are removed. Without -Lists the ZIPs are written as before.

.PARAMETER Compression
  Optimal (default) or Fastest.

.PARAMETER NoLinux
  Make the Windows ZIP only, no Linux package.

.PARAMETER LinuxNative
  The native Linux build: a folder laid out like H9XASH (see the description). Default:
  H9XASH-linux beside this script. Missing, or without xash3d, the Linux ZIP is the
  Wine/Proton package.

.PARAMETER FilesDir
  Where the web files for H9XASH-Updater go. Default: dist\files beside this script (git
  ignores it).

.PARAMETER NoWebFiles
  Publish no web files for H9XASH-Updater.

.PARAMETER NoPrepare
  Do not prepare the release first (no bump of the build, no rebuild, no preset hashes written, nothing
  recorded): stage what H9XASH holds.

.PARAMETER Tsm
  The source tree that holds tools\release-prepare.mjs. Default: the folder H9_TSM names, else
  D:\Downloads\TSM, else TSM beside the repository.

.PARAMETER VersionedName
  Name the ZIPs <Name>-<build> (H9XASH-1.61.zip, H9XASH-1.61-linux.zip) when -Name is not given. The
  default names are the ones the downloads page links.

.EXAMPLE
  .\stage-h9xash.ps1
  .\stage-h9xash.ps1 -DryRun
  .\stage-h9xash.ps1 -Source D:\Downloads\TSM\H9XASH -KeepStage
  .\stage-h9xash.ps1 -NoLinux
  .\stage-h9xash.ps1 -LinuxNative D:\build\H9XASH-linux
  .\stage-h9xash.ps1 -NoWebFiles
  .\stage-h9xash.ps1 -NoPrepare            (stage what is there: no new build number, no rebuild)
  .\stage-h9xash.ps1 -VersionedName        (H9XASH-<build>.zip)
  ./stage-h9xash.sh --dry-run        (Linux; the options are written --dry-run, --no-linux ...)
#>
[CmdletBinding()]
param(
    [string]$Source,
    [string]$OutDir,
    [string]$StageDir,
    [string]$Name,
    [string[]]$AllowIp = @(),
    [switch]$DryRun,
    [switch]$KeepStage,
    [switch]$Lists,
    [switch]$NoLinux,
    [string]$LinuxNative,
    [string]$FilesDir,
    [switch]$NoWebFiles,
    [switch]$NoPrepare,
    [string]$Tsm,
    [switch]$VersionedName,
    [ValidateSet('Optimal', 'Fastest')][string]$Compression = 'Optimal'
)

Set-StrictMode -Version 2
$ErrorActionPreference = 'Stop'

# Windows PowerShell 5.1 leaves $PSScriptRoot empty inside param defaults, so the defaults are set here.
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Source) { $Source = Join-Path $Here 'H9XASH' }
if (-not $OutDir) { $OutDir = Join-Path $Here 'dist' }
if (-not $StageDir) { $StageDir = Join-Path $OutDir '.stage' }
if (-not $FilesDir) { $FilesDir = Join-Path $OutDir 'files' }
if (-not $LinuxNative) { $LinuxNative = Join-Path $Here 'H9XASH-linux' }
# H9XASH-Updater.exe, put inside the Windows ZIP so the download already carries the thing that
# keeps the game current and fetches the HD textures. It is never staged, so it never lands in
# manifest.json: see the note where the ZIP adds it.
$UpdaterExe = Join-Path $OutDir 'H9XASH-Updater.exe'

# ---- rules ----------------------------------------------------------------------------

# Folders left out wherever they are.
$SkipDirNames = @('logs', 'save', 'screenshots', 'scrshots', 'ts_downloads', 'ts_mods', 'downloads',
    '.fontcache', 'userconfig.d', '__pycache__', '.venv', 'venv', '.git', 'node_modules')
# Folders left out at this path under H9XASH. Each is made again, empty, when $RecreateDirs lists it.
# webview2\data is the splash MOTD's embedded browser's own files; webview2\runtime a player's own WebView2 runtime.
# data\sqlite3 holds a server's databases (Apollo RP's arp.sq3: its accounts, wallets and inventories): a new install makes its own on
# its first roleplay map and loads that map's SQL file, which ships, into it.
$SkipDirPaths = @('presets\backup', 'ts\addons\amxmodx\data\vault', 'ts\addons\amxmodx\data\sqlite3', 'webview2\data', 'webview2\runtime', 'ts\materials')
$RecreateDirs = @('ts\addons\amxmodx\data\vault', 'ts\addons\amxmodx\data\sqlite3', 'ts\addons\amxmodx\logs')

# Files left out wherever they are (lower case).
$SkipNames = @(
    'console_history.txt', 'history_servers.lst', 'favorite_servers.lst', 'xashcomm.lst',
    'user_id.ini', 'device_id.ini', '.xash_id',
    'config.cfg', 'video.cfg', 'opengl.cfg', 'custom.hpk', 'voice_ban.dt', 'tempdecal.wad',
    'tsstats.dat', 'vault.ini', 'bot_playerids.ini',
    'ts_advertise.cfg', 'ts_advertise_local.cfg', 'h9_presence.cfg',
    'listip.cfg', 'banned.cfg', 'mail.env', 'accounts.json', 'networking.ini', 'terms_seen.ini',
    # DF_admins.txt holds real player ids + the admin password (it is gitignored); only DF_admins.example.txt ships.
    'df_admins.txt',
    'thumbs.db', 'desktop.ini', '.ds_store',
    # valve\cacert.pem: h9_cacerts.ps1 writes it on every launch from the PC's own certificates
    'cacert.pem')
$SkipExt = @('.log', '.pid', '.tmp', '.new', '.orig', '.rej', '.dmp', '.mdmp', '.dem', '.env', '.key', '.sav', '.h9old')
# File names matched by pattern: backups, files h9xash.bat writes per launch, stray build output, and any database file with its journal,
# write-ahead log and shared-memory files (SQLite's .sq3, .sqlite, .sqlite3 or .db).
$SkipPatterns = @('\.bak($|[._-])', '_resolved\.cfg$', '^user_id\.ini', '^device_id\.ini',
    '^h9_presence.*\.(key|cfg\.bak.*)$', 'downloadstsm', '\.(sq3|sqlite3?|db)(-journal|-wal|-shm)?$')
# A Wine prefix someone keeps inside H9XASH (its drive_c and dosdevices folders and its
# registry files), and git's attribute file: never in a package.
$SkipDirNames += @('drive_c', 'dosdevices')
# What a server writes about its own ships, prices and central characters, who went through its gate, and where its mechs stand.
$SkipDirPaths += @('ts\msscript\central')
$SkipPatterns += @('^arp_h9_myships\.txt$', '^h9_central_ships\.txt$', '^h9_market_.*\.txt$', '^arp_h9_central_last\.txt$', '^arp_h9_spot\.txt$', '^arp_h9_gate\.txt$', '^arp_h9_mech(_cd)?\.txt$')
# The first-person hands and legs the game bakes from a player model's own texture (client.dll, cl_h9_body / h9_customhands),
# cached beside the model as <model>_h9hands_<view>_<size>_<hashes>.bmp and _h9legs_: every game makes its own.
$SkipPatterns += @('_h9hands_.*\.bmp$', '_h9legs_.*\.bmp$')
# H9XASH-Updater's own folder in an install it keeps (tools\updater): its record of the
# installed files, its log, and the previous files it keeps for a rollback.
$SkipDirNames += @('.h9xash-updater')
$SkipNames += @('.gitattributes', 'system.reg', 'user.reg', 'userdef.reg', '.update-timestamp')
# H9XASH-Updater.exe sits in the game folder so a player who has the game has the updater, but it is
# kept OUT of the stage on purpose: the stage is what publish_files.py turns into manifest.json, and
# a manifest-managed updater would be told to overwrite itself while running, which Windows refuses.
# The ZIP adds it back explicitly at pack time, so the download carries it and the manifest does not.
$SkipNames += @('h9xash-updater.exe')
# updater.ini holds a player's own answers to the updater's questions ("do not offer the HD
# textures again"). It is theirs: it never ships and an update never replaces it, the way
# config.cfg does not. updater.ini.example ships instead, so a new install has something to read.
# needs_hd.ini is the same answer given to the main menu's offer (engine-h9-hdoffer.patch).
$SkipNames += @('updater.ini', 'needs_hd.ini')
# Legacy Roleplay (docs\LEGACY_ROLEPLAY.txt): the plugin list H9_RpMode.amxx writes for it (configs\plugins-arp.ini), and the
# server owner's own files beside its defaults in configs\arp-legacy (custom.cfg, custom.ini, plugins-custom.ini), which no
# update may ship or replace. The defaults (arp.cfg, arp.ini, plugins.ini) ship.
$SkipNames += @('plugins-arp.ini', 'custom.cfg', 'custom.ini', 'plugins-custom.ini')
# A server's own folders (docs\SERVER_CUSTOM.txt): its plugins and their settings. plugins-custom.ini.example ships.
$SkipDirPaths += @('ts\addons\amxmodx\configs\custom', 'ts\addons\amxmodx\plugins\custom')

# Files a new player gets from a stock source instead. Relative to H9XASH, then the candidates
# relative to the folder H9XASH sits in.
$Replacements = @(
    @{ At = 'networking.ini'; From = @('xash3d-h9-patches\overlay\networking.ini'); Fallback = 'scrub' },
    # which version of the mods pages' terms this player agreed to: a new player's is always the template's 0
    @{ At = 'terms_seen.ini'; From = @('xash3d-h9-patches\overlay\terms_seen.ini'); Fallback = 'drop' },
    @{ At = 'ts\tempdecal.wad'; From = @('reTS\game\ts\tempdecal.wad', 'ts3.0\ts\tempdecal.wad'); Fallback = 'drop' },
    # Mozilla's list as shipped: h9_cacerts.ps1 makes H9XASH's copy, with the building PC's own certificates in it, so
    # H9XASH's is never the one to ship. The final scan checks what went in (Get-CertificateStops)
    @{ At = 'ts\addons\amxmodx\data\amxx_easy_http_cacert.pem'; From = @('compts\ts\addons\amxmodx\data\amxx_easy_http_cacert.pem'); Fallback = 'drop' }
)

# Files that must reach the ZIP whenever H9XASH has them.
$Essentials = @('HAVOC 9.exe', 'xash.dll', 'menu.dll', 'ref_gl.dll', 'SDL2.dll', 'filesystem_stdio.dll',
    'h9xash.bat', 'h9_userid.ps1', 'h9_networking.ps1', 'h9_cacerts.ps1', 'h9_vcruntime.ps1', 'redist\vc14-x86\msvcp140.dll', 'redist\vc14-x86\vcruntime140.dll', 'enter_userid.cmd',
    'clear_mods.bat', 'h9_clear_mods.ps1',
    'ts\liblist.gam', 'ts\gameinfo.txt', 'ts\delta.lst', 'ts\dlls\mp.dll', 'ts\cl_dlls\client.dll',
    'ts\autoexec.cfg', 'ts\userconfig.cfg', 'ts\config.stock.cfg', 'ts\addons\metamod\plugins.ini',
    'ts\addons\amxmodx\configs\plugins.ini', 'ts\addons\amxmodx\configs\amxx.cfg')
# The game server's certificate list, and the clean one (Mozilla's, tracked) h9_cacerts.ps1 makes it from on every launch.
$CertList = 'ts\addons\amxmodx\data\amxx_easy_http_cacert.pem'
$CertClean = 'ts\addons\amxmodx\data\cacert_mozilla.pem'
# The Linux launcher, its id tool and their README (README_LINUX.txt), in H9XASH from the overlay.
$LinuxFiles = @('h9xash.sh', 'h9_userid.sh', 'clear_mods.sh', 'README_LINUX.txt')
$Essentials += $LinuxFiles

# What only Windows runs and what only Linux runs, by path under H9XASH. The Windows ZIP leaves out the
# second; a native Linux package leaves out both (the build brings its own Linux files); the Wine/Proton
# package keeps both. A DLL's .patch note goes with the DLL, a .so's with the .so.
$WindowsOnlyExt = @('.exe', '.dll', '.bat', '.cmd', '.ps1', '.pdb', '.lib', '.exp')
$WindowsOnlyDirPaths = @('webview2')
$WindowsOnlyPatterns = @('\.(exe|dll)\.patch$')
$LinuxOnlyNames = @($LinuxFiles | ForEach-Object { $_.ToLowerInvariant() })
$LinuxOnlyPatterns = @('\.so(\.\d+)*$', '\.so(\.\d+)*\.patch$')

# Config-like files are scrubbed line by line; every text file is scanned for hard secrets.
$ConfigExt = @('.cfg', '.ini', '.lst', '.rc', '.json')
$TextExt = @('.cfg', '.ini', '.lst', '.rc', '.json', '.txt', '.md', '.htm', '.html', '.xml', '.yml', '.yaml',
    '.csv', '.bat', '.cmd', '.ps1', '.py', '.sma', '.inc', '.gam', '.example', '.pem', '.url', '.js', '.res')
$TextExt += @('.sh')

# Settings whose value is a secret or a player id.
$SecretKeyExact = '^(cl_h9_userid|h9_clientid|h9_userid|h9_deviceid|device_id|_pw|password|rcon_password|sv_password|h9_presence_key|tsm_ad_token)$'
$SecretKeyPart = '(token|secret|webhook|apikey|api_key|passwd|private_key|(^|_)pass$)'
$RxCfgSetting = [regex]'^\s*(?:setinfo\s+)?"?(?<k>[A-Za-z0-9_.\-]+)"?\s+"(?<v>[^"]*)"'
$RxIniSetting = [regex]'^\s*(?<k>[A-Za-z0-9_.\-]+)\s*=\s*(?<v>.*?)\s*$'
$RxSteamId = [regex]'STEAM_\d:\d:\d+|VALVE_\d:\d:\d+|\[U:1:\d+\]|\b7656119\d{10}\b'
$RxIpv4 = [regex]'(?<![\d.])(?:\d{1,3}\.){3}\d{1,3}(?![\d.])'
# Hard stops: a Discord bot token, a Discord webhook, a private key.
$RxHard = @(
    @{ Why = 'Discord bot token'; Rx = [regex]'[MNO][A-Za-z\d_\-]{23,27}\.[A-Za-z\d_\-]{6}\.[A-Za-z\d_\-]{27,40}' },
    @{ Why = 'Discord webhook URL'; Rx = [regex]'discord(?:app)?\.com/api/webhooks/\d+/[\w\-]+' },
    @{ Why = 'private key'; Rx = [regex]'-----BEGIN [A-Z ]*PRIVATE KEY-----' }
)
# Documentation's own example address, safe to keep.
$ExampleIps = @('123.45.67.89')

# ---- helpers ---------------------------------------------------------------------------
# The Linux packages' writer, run through the py launcher: the staged H9XASH folder (less a skip list,
# plus an overlay folder when the build is native) as one H9XASH/ folder in a .zip made as a Unix one --
# folders 0755, files 0644, .sh files and ELF binaries 0755, .sh files with LF line ends, in sorted order --
# then read back and checked against those rules. unzip and Linux archive managers give the modes back.
function ConvertTo-JsonString([string]$s) {
    $s = $s.Replace('\', '\\').Replace('"', '\"')
    if ($s -cmatch '[^\x20-\x7E]') { $s = [regex]::Replace($s, '[^\x20-\x7E]', [Text.RegularExpressions.MatchEvaluator]{ param($m) '\u' + ([int][char]$m.Value).ToString('x4') }) }
    return '"' + $s + '"'
}
# a package's list for delta.py (plan --list): the entries its ZIP would hold, files with the staged file each comes from; sorted, so the same
# files give the same list (and the same tree) whatever order the disk listed them in
function Write-PackageList([string]$Path, $Rows, [int]$System) {
    $Rows.Sort([Comparison[object]]{ param($a, $b) [string]::CompareOrdinal($a.Path, $b.Path) })
    $sb = New-Object Text.StringBuilder
    [void]$sb.Append('{"format":1,"entries":[')
    $first = $true
    foreach ($r in $Rows) {
        $w = [DateTime]$r.When
        if ($w.Year -lt 1980 -or $w.Year -gt 2107) { $w = [DateTime]'1980-01-01T00:00:00' }
        $time = '[{0},{1},{2},{3},{4},{5}]' -f $w.Year, $w.Month, $w.Day, $w.Hour, $w.Minute, $w.Second
        if (-not $first) { [void]$sb.Append(',') }
        $first = $false
        if ($r.Src) { [void]$sb.Append('{"path":' + (ConvertTo-JsonString $r.Path) + ',"src":' + (ConvertTo-JsonString $r.Src) + ',"time":' + $time + ',"attr":0,"system":' + $System + ',"ct":8}') }
        else { [void]$sb.Append('{"path":' + (ConvertTo-JsonString $r.Path) + ',"time":' + $time + ',"attr":0,"system":' + $System + ',"ct":0,"dir":true}') }
    }
    [void]$sb.Append(']}')
    [IO.File]::WriteAllText($Path, $sb.ToString(), (New-Object Text.UTF8Encoding($false)))
}
$LinuxZipPy = @'
import os, shutil, stat, sys, time, zipfile

# usage: make_linux_zip.py STAGE OUT [--skip LISTFILE] [--overlay DIR] [--no-windows] [--list --lf-dir DIR]
#   STAGE      the staged H9XASH folder
#   OUT        the .zip to write (with --list: the list to write)
#   --skip     a text file of paths (relative to STAGE, with /) left out of the package
#   --overlay  a folder laid out like H9XASH whose files go in on top of the staged ones
#   --no-windows  the read-back refuses any .exe .dll .bat .cmd .ps1 in the package
#   --list     write the list of entries the ZIP would hold (JSON, each file with the staged file it comes from) and no ZIP, for delta.py plan --list;
#              the .sh files, with LF line ends, are written to --lf-dir and listed from there
args = sys.argv[1:]
stage, out = args[0], args[1]
skip_file = None
overlay = None
no_windows = False
as_list = False
lf_dir = None
i = 2
while i < len(args):
    if args[i] == '--skip':
        skip_file = args[i + 1]
        i += 2
    elif args[i] == '--overlay':
        overlay = args[i + 1]
        i += 2
    elif args[i] == '--no-windows':
        no_windows = True
        i += 1
    elif args[i] == '--list':
        as_list = True
        i += 1
    elif args[i] == '--lf-dir':
        lf_dir = args[i + 1]
        i += 2
    else:
        sys.exit('unknown argument ' + args[i])

part = out + '.part'
top = 'H9XASH'
skip = set()
if skip_file:
    with open(skip_file, encoding='utf-8') as fh:
        skip = set(line.rstrip('\r\n') for line in fh if line.strip())

files = {}
dirs = set([''])


def add_dirs(rel):
    parts = rel.split('/')[:-1]
    for n in range(1, len(parts) + 1):
        dirs.add('/'.join(parts[:n]))


def walk(base, skipping):
    for root, dnames, fnames in os.walk(base):
        dnames.sort()
        fnames.sort()
        rel_root = os.path.relpath(root, base).replace(os.sep, '/')
        if rel_root == '.':
            rel_root = ''
        if rel_root and not dnames and not fnames:
            dirs.add(rel_root)
        for f in fnames:
            rel = rel_root + '/' + f if rel_root else f
            if skipping and rel in skip:
                continue
            files[rel] = os.path.join(root, f)
            add_dirs(rel)


walk(stage, True)
staged = len(files)
over_added = 0
over_replaced = 0
if overlay:
    before = dict(files)
    walk(overlay, False)
    over_replaced = sum(1 for r, p in before.items() if files[r] != p)
    over_added = len(files) - len(before)

now = time.time()


def entry(name, mode, mtime):
    when = time.localtime(mtime)[:6]
    if when[0] < 1980:
        when = (1980, 1, 1, 0, 0, 0)
    zi = zipfile.ZipInfo(name, when)
    zi.create_system = 3
    zi.external_attr = mode << 16
    if stat.S_ISDIR(mode):
        zi.external_attr |= 0x10
    else:
        zi.compress_type = zipfile.ZIP_DEFLATED
    return zi


if as_list:
    import json
    if not lf_dir:
        sys.exit('--list needs --lf-dir')
    os.makedirs(lf_dir, exist_ok=True)
    problems = []
    windows_ext = ('.exe', '.dll', '.bat', '.cmd', '.ps1')
    items = []
    n_dirs = n_files = n_sh = n_elf = 0
    for d in sorted(dirs):
        arc = top + '/' + d + '/' if d else top + '/'
        zi = entry(arc, stat.S_IFDIR | 0o755, now)
        items.append({'path': arc, 'time': list(zi.date_time), 'attr': zi.external_attr, 'system': 3, 'ct': 0, 'dir': True})
        n_dirs += 1
    for rel in sorted(files):
        p = files[rel]
        st = os.stat(p)
        arc = top + '/' + rel
        low = rel.lower()
        with open(p, 'rb') as fh:
            head = fh.read(4)
        src = p
        if low.endswith('.sh'):
            with open(p, 'rb') as fh:
                data = fh.read().replace(b'\r\n', b'\n')
            if b'\r' in data:
                problems.append('a CR in ' + arc)
            src = os.path.join(lf_dir, '%05d.sh' % n_sh)
            with open(src, 'wb') as fh:
                fh.write(data)
            mode = stat.S_IFREG | 0o755
            n_sh += 1
        else:
            elf = head == b'\x7fELF'
            mode = stat.S_IFREG | (0o755 if elf else 0o644)
            if elf:
                n_elf += 1
        if no_windows and low.endswith(windows_ext):
            problems.append('a Windows file in a native package: ' + arc)
        zi = entry(arc, mode, st.st_mtime)
        items.append({'path': arc, 'src': src, 'time': list(zi.date_time), 'attr': zi.external_attr, 'system': 3, 'ct': 8})
        n_files += 1
    if problems:
        print('STOPPED: ' + '; '.join(problems[:10]))
        sys.exit(1)
    with open(part, 'w', encoding='ascii') as fh:
        json.dump({'format': 1, 'entries': items}, fh)
    os.replace(part, out)
    line = '%d files in %d folders, all under H9XASH/' % (n_files, n_dirs)
    if overlay:
        line += '; %d from the native build folder, %d of them over staged files' % (over_added + over_replaced, over_replaced)
    line += '; %d .sh file(s) and %d binaries at mode 0755; listed, no ZIP' % (n_sh, n_elf)
    print(line)
    sys.exit(0)

count = {'dirs': 0, 'files': 0, 'sh': 0, 'elf': 0}
with zipfile.ZipFile(part, 'w', zipfile.ZIP_DEFLATED, allowZip64=True, compresslevel=6) as zf:
    for d in sorted(dirs):
        arc = top + '/' + d + '/' if d else top + '/'
        zf.writestr(entry(arc, stat.S_IFDIR | 0o755, now), b'')
        count['dirs'] += 1
    for rel in sorted(files):
        p = files[rel]
        st = os.stat(p)
        arc = top + '/' + rel
        with open(p, 'rb') as fh:
            head = fh.read(4)
        if rel.lower().endswith('.sh'):
            with open(p, 'rb') as fh:
                data = fh.read().replace(b'\r\n', b'\n')
            zf.writestr(entry(arc, stat.S_IFREG | 0o755, st.st_mtime), data)
            count['sh'] += 1
        else:
            elf = head == b'\x7fELF'
            zi = entry(arc, stat.S_IFREG | (0o755 if elf else 0o644), st.st_mtime)
            with open(p, 'rb') as fh, zf.open(zi, 'w', force_zip64=st.st_size > 0x7fffffff) as dst:
                shutil.copyfileobj(fh, dst, 1 << 20)
            if elf:
                count['elf'] += 1
        count['files'] += 1

problems = []
windows_ext = ('.exe', '.dll', '.bat', '.cmd', '.ps1')
with zipfile.ZipFile(part) as zf:
    infos = zf.infolist()
    for zi in infos:
        if not zi.filename.startswith(top + '/'):
            problems.append('outside H9XASH/: ' + zi.filename)
        if zi.create_system != 3:
            problems.append('not a Unix entry: ' + zi.filename)
        if zi.is_dir():
            continue
        mode = (zi.external_attr >> 16) & 0o777
        low = zi.filename.lower()
        if low.endswith('.sh'):
            if mode != 0o755:
                problems.append('mode %o: %s' % (mode, zi.filename))
            if b'\r' in zf.read(zi):
                problems.append('a CR in ' + zi.filename)
        elif zi.file_size >= 4:
            with zf.open(zi) as fh:
                if fh.read(4) == b'\x7fELF' and mode != 0o755:
                    problems.append('a binary at mode %o: %s' % (mode, zi.filename))
        if no_windows and low.endswith(windows_ext):
            problems.append('a Windows file in a native package: ' + zi.filename)
    bad = zf.testzip()
    if bad:
        problems.append('bad CRC: ' + bad)
if len(infos) != count['dirs'] + count['files']:
    problems.append('%d entries read back, %d written' % (len(infos), count['dirs'] + count['files']))
if problems:
    print('STOPPED: ' + '; '.join(problems[:10]))
    os.remove(part)
    sys.exit(1)
os.replace(part, out)
line = '%d files in %d folders, all under H9XASH/' % (count['files'], count['dirs'])
if overlay:
    line += '; %d from the native build folder, %d of them over staged files' % (over_added + over_replaced, over_replaced)
line += '; %d .sh file(s) and %d binaries at mode 0755; read back and checked' % (count['sh'], count['elf'])
print(line)
'@


$Latin1 = [Text.Encoding]::GetEncoding(28591)
$Report = New-Object System.Collections.Generic.List[string]
$Warnings = New-Object System.Collections.Generic.List[string]
function Say([string]$text) { Write-Host $text; $Report.Add($text) }
function Warn([string]$text) { Write-Host "  [WARN] $text" -ForegroundColor Yellow; $Warnings.Add($text) }

function Test-PublicIp([string]$ip) {
    $p = @($ip.Split('.') | ForEach-Object { [int]$_ })
    if (@($p | Where-Object { $_ -gt 255 }).Count -gt 0) { return $false }
    if ($AllowIp -contains $ip -or $ExampleIps -contains $ip) { return $false }
    if ($p[0] -eq 0 -or $p[0] -eq 10 -or $p[0] -eq 127 -or $p[0] -ge 224) { return $false }
    if ($p[0] -eq 169 -and $p[1] -eq 254) { return $false }
    if ($p[0] -eq 172 -and $p[1] -ge 16 -and $p[1] -le 31) { return $false }
    if ($p[0] -eq 192 -and $p[1] -eq 168) { return $false }
    if ($p[0] -eq 100 -and $p[1] -ge 64 -and $p[1] -le 127) { return $false }
    # TEST-NET-1/2/3, reserved for documentation
    if (($p[0] -eq 192 -and $p[1] -eq 0 -and $p[2] -eq 2) -or ($p[0] -eq 198 -and $p[1] -eq 51 -and $p[2] -eq 100) -or
        ($p[0] -eq 203 -and $p[1] -eq 0 -and $p[2] -eq 113)) { return $false }
    return $true
}

function Get-SkipReason([string]$rel, [bool]$isDir) {
    $low = $rel.ToLowerInvariant()
    $parts = $low.Split('\')
    foreach ($d in $SkipDirPaths) { if ($low -eq $d -or $low.StartsWith($d + '\')) { return "folder $d" } }
    $dirParts = if ($isDir) { $parts } elseif ($parts.Count -gt 1) { $parts[0..($parts.Count - 2)] } else { @() }
    foreach ($part in $dirParts) { if ($SkipDirNames -contains $part) { return "folder $part" } }
    if ($isDir) { return $null }
    $leaf = $parts[-1]
    if ($SkipNames -contains $leaf) { return 'a player''s, a server''s or a secret file' }
    $ext = [IO.Path]::GetExtension($leaf)
    if ($SkipExt -contains $ext) { return "$ext file" }
    foreach ($rx in $SkipPatterns) { if ($leaf -match $rx) { return "matches $rx" } }
    return $null
}

# Whether a path under H9XASH belongs to one platform only (the rules above).
function Test-WindowsOnly([string]$rel) {
    $low = $rel.ToLowerInvariant()
    foreach ($d in $WindowsOnlyDirPaths) { if ($low -eq $d -or $low.StartsWith($d + '\')) { return $true } }
    $leaf = $low.Split('\')[-1]
    if ($WindowsOnlyExt -contains [IO.Path]::GetExtension($leaf)) { return $true }
    foreach ($rx in $WindowsOnlyPatterns) { if ($leaf -match $rx) { return $true } }
    return $false
}
function Test-LinuxOnly([string]$rel) {
    $leaf = $rel.ToLowerInvariant().Split('\')[-1]
    if ($LinuxOnlyNames -contains $leaf) { return $true }
    foreach ($rx in $LinuxOnlyPatterns) { if ($leaf -match $rx) { return $true } }
    return $false
}

function Read-Text([string]$path) { return $Latin1.GetString([IO.File]::ReadAllBytes($path)) }
function Write-Text([string]$path, [string]$text) { [IO.File]::WriteAllBytes($path, $Latin1.GetBytes($text)) }

# Removes the lines of one config-like file that hold a secret, an id, a SteamID or a public IP.
# Returns how many lines went. The report names the setting or the kind, never the value.
function Invoke-Scrub([string]$path, [string]$rel, [switch]$ResetName) {
    $text = Read-Text $path
    $lines = [regex]::Split($text, '(?<=\n)')
    $isIni = [IO.Path]::GetExtension($path).ToLowerInvariant() -ne '.cfg'
    $kept = New-Object System.Text.StringBuilder
    $removed = 0
    for ($i = 0; $i -lt $lines.Count; $i++) {
        $line = $lines[$i]
        if ($line.Length -eq 0) { continue }
        $why = $null
        $m = if ($isIni) { $RxIniSetting.Match($line) } else { $RxCfgSetting.Match($line) }
        if (-not $m.Success -and $isIni) { $m = $RxCfgSetting.Match($line) }
        if ($m.Success) {
            $k = $m.Groups['k'].Value.ToLowerInvariant()
            $v = $m.Groups['v'].Value.Trim().Trim('"')
            if ($v -ne '' -and $v -ne '0' -and ($k -match $SecretKeyExact -or $k -match $SecretKeyPart)) {
                $why = "setting $k (value of $($v.Length) characters)"
            }
        }
        if (-not $why -and $RxSteamId.IsMatch($line)) { $why = 'a SteamID' }
        # a version or build number such as 1.0.0.1 reads like an address; such lines are not IPs
        if (-not $why -and $line -notmatch '(?i)version|\bbuild\b|\bver\b') {
            foreach ($ipm in $RxIpv4.Matches($line)) {
                if (Test-PublicIp $ipm.Value) { $why = 'a public IP address'; break }
            }
        }
        if ($why) {
            $removed++
            $Report.Add("    $rel line $($i + 1): removed, $why")
            continue
        }
        if ($ResetName -and $line -match '^\s*name\s+"') {
            $nl = if ($line.EndsWith("`r`n")) { "`r`n" } elseif ($line.EndsWith("`n")) { "`n" } else { '' }
            $line = 'name "Player"' + $nl
            $Report.Add("    $rel line $($i + 1): player name reset to Player")
        }
        [void]$kept.Append($line)
    }
    $new = $kept.ToString()
    if ($new -ne $text) { Write-Text $path $new }
    return $removed
}

# ---- checks before anything is copied --------------------------------------------------

$Source = [IO.Path]::GetFullPath($Source).TrimEnd('\')
if (-not (Test-Path -LiteralPath (Join-Path $Source 'ts') -PathType Container)) {
    throw "No H9XASH at $Source (no ts folder in it). Give the folder with -Source."
}
$Root = Split-Path $Source -Parent
$OutDir = [IO.Path]::GetFullPath($OutDir)

# A clone made without Git LFS holds pointer files in place of the maps, models and archives, and
# the ZIP would ship them: tools\check-lfs.ps1 lists them with the fix (docs\BUILDING.txt).
$lfsCheck = Join-Path $Here 'tools\check-lfs.ps1'
if (-not (Test-Path -LiteralPath $lfsCheck)) { throw "No $lfsCheck beside this script: the game files cannot be checked." }
& $lfsCheck -Path $Source
if ($LASTEXITCODE -ne 0) { throw 'H9XASH holds Git LFS pointers or cut-short game files (listed above); no ZIP was written.' }

# ---- the release is prepared: the build number, the plugins' hashes (tools\release-prepare.mjs of the source tree) ------

$prepareJs = $null
$stateFile = Join-Path $OutDir '.release-state.json'
if (-not $NoPrepare) {
    foreach ($cand in @($Tsm, $env:H9_TSM, 'D:\Downloads\TSM', (Join-Path (Split-Path $Here -Parent) 'TSM'))) {
        # Combine, not Join-Path: that one throws for a drive this PC does not have
        if ($cand -and (Test-Path -LiteralPath ([IO.Path]::Combine($cand, 'tools\release-prepare.mjs')))) { $prepareJs = [IO.Path]::Combine($cand, 'tools\release-prepare.mjs'); break }
    }
    $nodeExe = Get-Command node -ErrorAction SilentlyContinue
    if (-not $prepareJs -or -not $nodeExe) {
        $prepareJs = $null
        Write-Host '  [WARN] the release is not prepared: no source tree with tools\release-prepare.mjs (-Tsm, or H9_TSM) or no node; the build number and the presets are as the last build left them' -ForegroundColor Yellow
    } else {
        Write-Host "release-prepare: $prepareJs"
        $prepArgs = @($prepareJs, '--auto', '--state', $stateFile, '--repo', $Root)
        if ($DryRun) { $prepArgs += '--dry' }
        & node @prepArgs
        if ($LASTEXITCODE -ne 0) { throw "tools\release-prepare.mjs stopped (exit $LASTEXITCODE, above); no ZIP was written. -NoPrepare stages what H9XASH holds." }
    }
}

# ---- the changelog: H9XASH\CHANGELOG.txt written from git, after the build is settled, so it ships in every package (tools\changelog.mjs) --------

if (-not $DryRun) {
    $changelogJs = Join-Path $Here 'tools\changelog.mjs'
    if ((Test-Path -LiteralPath $changelogJs) -and (Get-Command node -ErrorAction SilentlyContinue) -and (Get-Command git -ErrorAction SilentlyContinue)) {
        & node $changelogJs --out (Join-Path $Source 'CHANGELOG.txt')
        if ($LASTEXITCODE -ne 0) { Write-Host '  [WARN] the changelog was not written (tools\changelog.mjs stopped); the package carries the last one' -ForegroundColor Yellow }
    } else {
        Write-Host '  [WARN] no changelog written: needs tools\changelog.mjs, node and git in this copy; the package carries the last one' -ForegroundColor Yellow
    }
}

$build = 'local'
$versionFile = Join-Path $Root 'VERSION.txt'
if (Test-Path -LiteralPath $versionFile) {
    $vm = Select-String -LiteralPath $versionFile -Pattern '^\s*Build:\s*(\S+)' | Select-Object -First 1
    if ($vm) { $build = $vm.Matches[0].Groups[1].Value }
}
# The package is named and announced by VERSION.txt's build, the game is gated by h9_release.txt: a stale VERSION.txt (one
# checked out from git after export.bat wrote the new build) would publish the new files under the old number
$gateFile = Join-Path $Source 'ts\h9_release.txt'
if ($build -ne 'local' -and (Test-Path -LiteralPath $gateFile)) {
    $gate = ((Get-Content -LiteralPath $gateFile -TotalCount 1) -as [string]).Trim()
    if ($gate -and $gate -ne $build) { throw "VERSION.txt says build $build but $gateFile says $gate; no ZIP was written. Correct the Build line of $versionFile (export.bat writes it)." }
}
$stamp = Get-Date -Format 'yyyyMMdd-HHmm'
if (-not $Name) { $Name = if ($VersionedName) { "H9XASH-$build" } else { 'H9XASH' } }
$zipPath = Join-Path $OutDir "$Name.zip"
$linuxZip = Join-Path $OutDir "$Name-linux.zip"
$reportPath = Join-Path $OutDir "$Name.report.txt"

Say "stage-h9xash: $Source"
Say "  build $build, $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"

# The game may be running from this folder. It is never stopped here; the files it writes
# (config.cfg, logs, histories) are left out anyway.
try {
    $running = Get-Process -ErrorAction SilentlyContinue | Where-Object {
        try { $_.Path -and $_.Path.StartsWith($Source, [StringComparison]::OrdinalIgnoreCase) } catch { $false }
    }
    if ($running) { Warn "the game is running from this folder ($(($running | Select-Object -ExpandProperty ProcessName -Unique) -join ', ')); files it is writing are left out anyway" }
} catch { }

$stageBase = Join-Path ([IO.Path]::GetFullPath($StageDir)) "h9xash-stage-$stamp-$PID"
$stage = Join-Path $stageBase 'H9XASH'

$all = Get-ChildItem -LiteralPath $Source -Recurse -Force -File -ErrorAction Stop
$sourceBytes = ($all | Measure-Object -Property Length -Sum).Sum
$tempDrive = Get-PSDrive -Name ([IO.Path]::GetPathRoot($stageBase).Substring(0, 1)) -ErrorAction SilentlyContinue
if ($tempDrive -and $tempDrive.Free -lt ($sourceBytes * 1.1)) {
    throw ("Not enough free space for the stage on {0}: about {1:N0} MB needed, {2:N0} MB free." -f $tempDrive.Name, ($sourceBytes / 1MB * 1.1), ($tempDrive.Free / 1MB))
}

# ---- copy what goes in -----------------------------------------------------------------

Say ''
Say "1. copying into $stage"
$skipped = New-Object System.Collections.Generic.List[string]
$copied = 0
New-Item -ItemType Directory -Path $stage -Force | Out-Null
foreach ($dir in (Get-ChildItem -LiteralPath $Source -Recurse -Force -Directory)) {
    $rel = $dir.FullName.Substring($Source.Length + 1)
    if (-not (Get-SkipReason $rel $true)) { New-Item -ItemType Directory -Path (Join-Path $stage $rel) -Force | Out-Null }
}
foreach ($f in $all) {
    $rel = $f.FullName.Substring($Source.Length + 1)
    $why = Get-SkipReason $rel $false
    if ($why) { $skipped.Add("    $rel  ($why)"); continue }
    $dest = Join-Path $stage $rel
    $destDir = Split-Path $dest -Parent
    if (-not (Test-Path -LiteralPath $destDir)) { New-Item -ItemType Directory -Path $destDir -Force | Out-Null }
    [IO.File]::Copy($f.FullName, $dest, $true)
    $copied++
}
foreach ($d in $RecreateDirs) {
    if (Test-Path -LiteralPath (Join-Path $Source $d)) { New-Item -ItemType Directory -Path (Join-Path $stage $d) -Force | Out-Null }
}
Say "  $copied files copied, $($skipped.Count) left out:"
foreach ($s in $skipped) { $Report.Add($s) }
Write-Host "  (the list is in the report)"

# ---- stock files for a new player ------------------------------------------------------

Say ''
Say '2. stock files a new player starts from'
foreach ($r in $Replacements) {
    $dest = Join-Path $stage $r.At
    $from = $null
    foreach ($c in $r.From) {
        $p = Join-Path $Root $c
        if (Test-Path -LiteralPath $p -PathType Leaf) { $from = $p; break }
    }
    if ($from) {
        Copy-Item -LiteralPath $from -Destination $dest -Force
        Say "  $($r.At) <- $from"
        continue
    }
    $mine = Join-Path $Source $r.At
    if (-not (Test-Path -LiteralPath $mine -PathType Leaf)) { Say "  $($r.At): none in H9XASH and no stock copy, left out"; continue }
    if ($r.Fallback -eq 'scrub') {
        Copy-Item -LiteralPath $mine -Destination $dest -Force
        $n = Invoke-Scrub $dest $r.At -ResetName
        Warn "$($r.At): no stock copy found beside H9XASH, so this install's own was scrubbed instead ($n lines removed)"
    } else {
        if (Test-Path -LiteralPath $dest -PathType Leaf) { Remove-Item -LiteralPath $dest -Force }   # step 1 copied H9XASH's own, unless a skip rule names it
        Say "  $($r.At): no stock copy, left out"
    }
}

# ---- the Linux package's own files -----------------------------------------------------

$linuxOk = $false
$PyVersion = $null
if (-not $NoLinux) {
    Say ''
    Say '2b. Linux files (h9xash.sh, h9_userid.sh, clear_mods.sh, README_LINUX.txt)'
    $overlay = Join-Path $Root 'xash3d-h9-patches\overlay'
    $linuxOk = $true
    foreach ($lf in $LinuxFiles) {
        $dest = Join-Path $stage $lf
        $ov = Join-Path $overlay $lf
        if (-not (Test-Path -LiteralPath $dest -PathType Leaf)) {
            if (Test-Path -LiteralPath $ov -PathType Leaf) {
                Copy-Item -LiteralPath $ov -Destination $dest -Force
                Say "  $lf <- $ov (H9XASH has none yet; xash.bat assets puts it there)"
            } else {
                Warn "$lf is in neither H9XASH nor the overlay, so there is no Linux package"
                $linuxOk = $false
            }
        } elseif ((Test-Path -LiteralPath $ov -PathType Leaf) -and
            ((Get-FileHash -LiteralPath $dest).Hash -ne (Get-FileHash -LiteralPath $ov).Hash)) {
            Warn "$lf in H9XASH differs from the overlay's; H9XASH's goes out (xash.bat assets brings the overlay's in)"
        }
    }
    # a Windows checkout may have given the .sh files CRLF line ends; bash on Linux needs LF
    $lfFixed = 0
    foreach ($f in @(Get-ChildItem -LiteralPath $stage -Recurse -Force -File -Filter '*.sh' | Where-Object { $_.Extension -ieq '.sh' })) {
        $t = Read-Text $f.FullName
        if ($t.Contains("`r`n")) { Write-Text $f.FullName $t.Replace("`r`n", "`n"); $lfFixed++ }
    }
    Say "  .sh files given LF line ends: $lfFixed"
    if (Get-Command py -ErrorAction SilentlyContinue) {
        try {
            $v = @(& py -3 -c "import sys, zipfile, zlib; print(sys.version.split()[0])")
            if ($LASTEXITCODE -eq 0 -and $v.Count -gt 0) { $PyVersion = [string]$v[0] }
        } catch { $PyVersion = $null }
    }
    if ($linuxOk -and $PyVersion) {
        Say "  the Linux packages are written by Python $PyVersion's zipfile (Unix mode 0755 on the .sh files and the binaries)"
    } elseif ($linuxOk) {
        Say "  no Python 3 through the py launcher: the Wine package keeps no file modes (players run bash h9xash.sh), a native package is not made"
    }
}

# ---- scrub what is left ----------------------------------------------------------------

Say ''
Say '3. scrubbing config files (passwords, keys, tokens, player ids, SteamIDs, public IPs)'
$scrubbedFiles = 0
$scrubbedLines = 0
$stageFiles = Get-ChildItem -LiteralPath $stage -Recurse -Force -File
foreach ($f in $stageFiles) {
    $ext = $f.Extension.ToLowerInvariant()
    if ($ConfigExt -notcontains $ext -or $f.Length -gt 4MB) { continue }
    $rel = $f.FullName.Substring($stage.Length + 1)
    $n = Invoke-Scrub $f.FullName $rel
    if ($n -gt 0) { $scrubbedFiles++; $scrubbedLines += $n }
}
Say "  $scrubbedLines lines removed from $scrubbedFiles files (listed in the report, values never shown)"

# ---- final scan ------------------------------------------------------------------------

Say ''
Say '4. final scan'
$stops = New-Object System.Collections.Generic.List[string]
$stageFiles = Get-ChildItem -LiteralPath $stage -Recurse -Force -File
foreach ($f in $stageFiles) {
    $rel = $f.FullName.Substring($stage.Length + 1)
    $isReplacement = $false
    foreach ($r in $Replacements) { if ($rel -ieq $r.At) { $isReplacement = $true } }
    if (-not $isReplacement) {
        $why = Get-SkipReason $rel $false
        if ($why) { $stops.Add("$rel is still in the stage ($why)") }
    }
    $ext = $f.Extension.ToLowerInvariant()
    if ($TextExt -notcontains $ext -or $f.Length -gt 8MB) { continue }
    $text = Read-Text $f.FullName
    foreach ($h in $RxHard) { if ($h.Rx.IsMatch($text)) { $stops.Add("$rel holds a $($h.Why)") } }
    if ($ConfigExt -notcontains $ext) {
        # documents and scripts are reported, not edited
        if ($RxSteamId.IsMatch($text)) { Warn "$rel mentions a SteamID (documentation or script, left as is)" }
        $pub = @($RxIpv4.Matches($text) | ForEach-Object { $_.Value } | Where-Object { Test-PublicIp $_ } | Select-Object -Unique)
        if ($pub.Count -gt 0) { Warn "$rel mentions $($pub.Count) public IP address(es) (documentation or script, left as is)" }
    }
}
foreach ($e in $Essentials) {
    if ((Test-Path -LiteralPath (Join-Path $Source $e)) -and -not (Test-Path -LiteralPath (Join-Path $stage $e))) {
        $stops.Add("$e is in H9XASH but missing from the stage")
    }
}

# the certificates in a list, each once, compared by their content and not by the comments or line ends around them
function Get-Certificates([string]$path) {
    $set = New-Object 'System.Collections.Generic.HashSet[string]'
    if (Test-Path -LiteralPath $path -PathType Leaf) {
        $rx = '(?s)-----BEGIN CERTIFICATE-----(.+?)-----END CERTIFICATE-----'
        foreach ($m in [regex]::Matches([IO.File]::ReadAllText($path, $Latin1), $rx)) { [void]$set.Add(($m.Groups[1].Value -replace '\s', '')) }
    }
    return , $set
}

# The certificate list a package ships must be there and be the clean list, no more and no less: H9XASH's own copy holds the
# building PC's certificates (an antivirus program's among them), and a server without a list reaches nothing over https.
function Get-CertificateStops {
    $clean = Get-Certificates (Join-Path $stage $CertClean)
    if ($clean.Count -eq 0) { "$CertClean is missing or holds no certificate (it is in version control: git checkout brings it back)"; return }
    $places = @(@{ Dir = $stage; Shown = $CertList; Must = $true })
    if (-not $NoLinux) {
        $dir = [IO.Path]::GetFullPath($LinuxNative).TrimEnd('\')
        $places += @{ Dir = $dir; Shown = (Join-Path $dir $CertList); Must = $false }
    }
    foreach ($p in $places) {
        $file = Join-Path $p.Dir $CertList
        if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {
            if ($p.Must) { "$($p.Shown) is missing: it comes from compts\$CertList" }
            continue
        }
        $have = Get-Certificates $file
        $more = @($have | Where-Object { -not $clean.Contains($_) }).Count
        $less = @($clean | Where-Object { -not $have.Contains($_) }).Count
        if ($more -or $less) { "$($p.Shown) is not the clean list: $more certificate(s) that $CertClean does not have, $less missing" }
    }
}
foreach ($s in @(Get-CertificateStops)) { $stops.Add($s) }

function Write-Report {
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
    $lines = @($Report) + @('', 'Warnings:') + @(if ($Warnings.Count) { $Warnings | ForEach-Object { "  $_" } } else { '  none' })
    [IO.File]::WriteAllLines($reportPath, [string[]]$lines, $Latin1)
}

if ($stops.Count -gt 0) {
    Say '  STOPPED, nothing was zipped:'
    foreach ($s in $stops) { Say "    $s" }
    Write-Report
    Say "  stage kept for a look: $stage"
    Say "  report: $reportPath"
    exit 1
}
Say "  clean: no tokens, webhooks or private keys; nothing left out came back; essentials present"
Say "  certificate list: Mozilla's $((Get-Certificates (Join-Path $stage $CertClean)).Count) certificates and no others"

# ---- what goes in which package --------------------------------------------------------

Say ''
Say '4b. the two packages'
$stageRels = @($stageFiles | ForEach-Object { $_.FullName.Substring($stage.Length + 1) })
$linuxOnlyRels = @($stageRels | Where-Object { Test-LinuxOnly $_ })
$windowsOnlyRels = @($stageRels | Where-Object { Test-WindowsOnly $_ })

# A native Linux build is a folder laid out like H9XASH (xash3d, libxash.so, ts\dlls\ts_i386.so, a launcher ...).
$LinuxNative = [IO.Path]::GetFullPath($LinuxNative).TrimEnd('\')
$nativeCount = 0
$nativeClient = $false
$nativeServer = $false
if (Test-Path -LiteralPath $LinuxNative -PathType Container) {
    $nativeCount = @(Get-ChildItem -LiteralPath $LinuxNative -Recurse -Force -File).Count
    $nativeClient = Test-Path -LiteralPath (Join-Path $LinuxNative 'xash3d') -PathType Leaf
    $nativeServer = Test-Path -LiteralPath (Join-Path $LinuxNative 'xashds') -PathType Leaf
}
$serverZip = Join-Path $OutDir "$Name-linux-server.zip"
$makeServerZip = $linuxOk -and (-not $nativeClient) -and $nativeServer
$linuxKind = if ($nativeClient) { 'native' } else { 'wine' }

Say ("  Windows package {0}: {1} files, the {2} Linux-only files left out" -f "$Name.zip", ($stageRels.Count - $linuxOnlyRels.Count), $linuxOnlyRels.Count)
if ($NoLinux) {
    Say '  Linux package: none (-NoLinux)'
} elseif (-not $linuxOk) {
    Say '  Linux package: none (the Linux launcher files are missing, see 2b)'
} elseif ($nativeClient) {
    Say ("  Linux package {0}: native build from {1} ({2} files); the {3} Windows-only and {4} Linux-only files of H9XASH stay out, the build brings its own" -f "$Name-linux.zip", $LinuxNative, $nativeCount, $windowsOnlyRels.Count, $linuxOnlyRels.Count)
} else {
    if (Test-Path -LiteralPath $LinuxNative -PathType Container) {
        Warn "$LinuxNative holds no xash3d client ($nativeCount files): $Name-linux.zip is the Wine/Proton package, the Windows game with h9xash.sh"
    } else {
        Warn "no native Linux build ($LinuxNative, -LinuxNative): $Name-linux.zip is the Wine/Proton package, the Windows game with h9xash.sh (docs\LINUX_SUPPORT.txt)"
    }
    Say "  Linux package $Name-linux.zip: Wine/Proton package, the Windows game with h9xash.sh"
}
if ($makeServerZip) {
    Say ("  Linux dedicated server package {0}: native build from {1} (xashds, no client)" -f "$Name-linux-server.zip", $LinuxNative)
} elseif ((Test-Path -LiteralPath $serverZip) -and -not $DryRun) {
    Warn "an older $serverZip is in $OutDir; this run made no dedicated server package"
}
if ($nativeClient -or $makeServerZip) {
    # what a native package needs from its build folder, since H9XASH's own Linux files are left out of it
    if (-not (Get-ChildItem -LiteralPath (Join-Path $LinuxNative 'ts\dlls') -Filter '*.so' -ErrorAction SilentlyContinue)) {
        Warn "the native build has no game library in $LinuxNative\ts\dlls (ts_i386.so), so its package cannot start a match"
    }
    $launcher = if ($nativeClient) { 'h9xash.sh' } else { 'h9xash_server.sh' }
    if (-not (Test-Path -LiteralPath (Join-Path $LinuxNative $launcher) -PathType Leaf)) {
        Warn "the native build has no $launcher launcher in $LinuxNative; its package has none"
    }
    foreach ($gf in 'gameinfo.txt', 'liblist.gam') {
        if (-not (Test-Path -LiteralPath (Join-Path $LinuxNative "ts\$gf") -PathType Leaf)) {
            Warn "the native build has no ts\$gf in ${LinuxNative}: the staged one names no Linux game library for Metamod (gamedll_linux), so the game would start without Metamod and AMX Mod X"
        }
    }
}
$Report.Add('  left out of the Windows package (Linux-only):')
foreach ($r in $linuxOnlyRels) { $Report.Add("    $r") }
if ($nativeClient -or $makeServerZip) {
    $Report.Add('  left out of a native Linux package (Windows-only, and the stock Linux files the build replaces):')
    foreach ($r in ($windowsOnlyRels + $linuxOnlyRels)) { $Report.Add("    $r") }
}

# ---- zip -------------------------------------------------------------------------------

if ($DryRun) {
    Write-Report
    Say ''
    Say "Dry run: no ZIP. Stage kept: $stage"
    Say "Report: $reportPath"
    exit 0
}

New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$level = [IO.Compression.CompressionLevel]::$Compression

Say ''
if ($Lists) { Say "5. Windows package: the list $zipPath.list.json (no ZIP: the host builds it)" } else { Say "5. Windows package: $zipPath" }
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
$leaveOut = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
foreach ($r in $linuxOnlyRels) { [void]$leaveOut.Add($r) }
$winFiles = 0
if ($Lists) {
    $rows = New-Object System.Collections.Generic.List[object]
    foreach ($d in (Get-ChildItem -LiteralPath $stage -Recurse -Force -Directory)) {
        if (@(Get-ChildItem -LiteralPath $d.FullName -Force).Count -eq 0) {
            $rows.Add([pscustomobject]@{ Path = 'H9XASH/' + $d.FullName.Substring($stage.Length + 1).Replace('\', '/') + '/'; Src = ''; When = (Get-Date) })
        }
    }
    foreach ($f in $stageFiles) {
        $rel = $f.FullName.Substring($stage.Length + 1)
        if ($leaveOut.Contains($rel)) { continue }
        $rows.Add([pscustomobject]@{ Path = 'H9XASH/' + $rel.Replace('\', '/'); Src = $f.FullName; When = $f.LastWriteTime })
        $winFiles++
    }
    # the updater rides in the ZIP, never in the stage: see the note beside the other branch
    if (Test-Path -LiteralPath $UpdaterExe) {
        $ue = Get-Item -LiteralPath $UpdaterExe
        $rows.Add([pscustomobject]@{ Path = 'H9XASH/H9XASH-Updater.exe'; Src = $ue.FullName; When = $ue.LastWriteTime })
        $winFiles++
    }
    Write-PackageList ($zipPath + '.list.json') $rows 0
    Say ("  {0:N0} files listed" -f $winFiles)
} else {
$fs = [IO.File]::Open($zipPath, [IO.FileMode]::Create, [IO.FileAccess]::ReadWrite)
$za = New-Object IO.Compression.ZipArchive($fs, [IO.Compression.ZipArchiveMode]::Create, $false)
try {
    # the folders that are empty on purpose (the AMXX vault and logs) get an entry of their own
    foreach ($d in (Get-ChildItem -LiteralPath $stage -Recurse -Force -Directory)) {
        if (@(Get-ChildItem -LiteralPath $d.FullName -Force).Count -eq 0) {
            [void]$za.CreateEntry('H9XASH/' + $d.FullName.Substring($stage.Length + 1).Replace('\', '/') + '/')
        }
    }
    foreach ($f in $stageFiles) {
        $rel = $f.FullName.Substring($stage.Length + 1)
        if ($leaveOut.Contains($rel)) { continue }
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($za, $f.FullName, 'H9XASH/' + $rel.Replace('\', '/'), $level)
        $winFiles++
    }
    # H9XASH-Updater.exe rides in the ZIP so a player who downloads the game already has the thing
    # that keeps it current and fetches the HD textures (--hd). It is added HERE, at zip time, and
    # never put in the stage: the stage is what publish_files.py turns into manifest.json, and a
    # managed updater would be asked to overwrite itself while it runs, which Windows refuses. Out
    # of the manifest it is simply a file in the download. Run from inside the folder it works the
    # same (choose_install_dir takes the exe's own folder when that looks like an H9XASH).
    if (Test-Path -LiteralPath $UpdaterExe) {
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($za, (Resolve-Path -LiteralPath $UpdaterExe).Path, 'H9XASH/H9XASH-Updater.exe', $level)
        $winFiles++
        Say "  H9XASH-Updater.exe added to the ZIP (not manifest-managed)"
    } else {
        Say "  [warn] no $UpdaterExe : the ZIP ships without the updater"
    }
} finally {
    $za.Dispose()
    $fs.Dispose()
}
$zipInfo = Get-Item -LiteralPath $zipPath
$hash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash
Say ("  {0:N0} files, {1:N0} MB, SHA-256 {2}" -f $winFiles, ($zipInfo.Length / 1MB), $hash)
}

# ---- the Linux packages ----------------------------------------------------------------

if ($linuxOk) {
    $jobs = @(@{ Out = $linuxZip; Kind = $linuxKind; Label = if ($nativeClient) { 'Linux package (native)' } else { 'Linux package (Wine/Proton)' } })
    if ($makeServerZip) { $jobs += @{ Out = $serverZip; Kind = 'native'; Label = 'Linux dedicated server package (native)' } }
    $step = 6
    foreach ($job in $jobs) {
        Say ''
        Say "$step. $($job.Label): $($job.Out)"
        $step++
        $outZip = $job.Out
        if (Test-Path -LiteralPath $outZip) { Remove-Item -LiteralPath $outZip -Force }
        $outTarget = if ($Lists) { "$outZip.list.json" } else { $outZip }
        if ($Lists -and (Test-Path -LiteralPath $outTarget)) { Remove-Item -LiteralPath $outTarget -Force }
        $made = $null
        if ($job.Kind -eq 'native' -and -not $PyVersion) {
            Warn "no Python 3 through the py launcher: a native Linux package needs it for the file modes of its binaries, so $outZip was not made"
        } elseif ($PyVersion) {
            $pyScript = Join-Path $stageBase 'make_linux_zip.py'
            [IO.File]::WriteAllText($pyScript, $LinuxZipPy, [Text.Encoding]::ASCII)
            $pyArgs = @($stage, $outTarget)
            if ($Lists) { $pyArgs += @('--list', '--lf-dir', (Join-Path $stageBase ('lf' + $step))) }
            if ($job.Kind -eq 'native') {
                $skipFile = Join-Path $stageBase 'native_skip.txt'
                $skipLines = @(($windowsOnlyRels + $linuxOnlyRels) | ForEach-Object { $_.Replace('\', '/') })
                [IO.File]::WriteAllLines($skipFile, [string[]]$skipLines, (New-Object Text.UTF8Encoding($false)))
                $pyArgs += @('--skip', $skipFile, '--overlay', $LinuxNative, '--no-windows')
            }
            $pyOut = @(& py -3 -I $pyScript @pyArgs)
            $pyRc = $LASTEXITCODE
            foreach ($l in $pyOut) { Say "  $l" }
            if ($pyRc -eq 0 -and (Test-Path -LiteralPath $outTarget)) { $made = $outTarget }
            else { Warn "$outTarget was not made (Python exit $pyRc); the Windows package is done" }
        } elseif ($Lists) {
            Warn "no Python 3 through the py launcher: the list of $outZip was not made"
        } else {
            Say '  (no Python 3, so no file modes: Linux players start it with bash h9xash.sh)'
            [IO.Compression.ZipFile]::CreateFromDirectory($stage, $outZip, $level, $true)
            $made = $outZip
        }
        if ($made -and $Lists) { Say "  list: $made" }
        elseif ($made) {
            $info = Get-Item -LiteralPath $made
            Say ("  {0:N0} MB, SHA-256 {1}" -f ($info.Length / 1MB), (Get-FileHash -LiteralPath $made -Algorithm SHA256).Hash)
        }
    }
}

# ---- the web files for H9XASH-Updater -------------------------------------------------

if (-not $NoWebFiles) {
    Say ''
    $FilesDir = [IO.Path]::GetFullPath($FilesDir)
    $publisher = Join-Path $Here 'tools\updater\publish_files.py'
    $webPy = $null
    if (Get-Command py -ErrorAction SilentlyContinue) {
        try {
            $v = @(& py -3 -c "import sys; print(sys.version.split()[0])")
            if ($LASTEXITCODE -eq 0 -and $v.Count -gt 0) { $webPy = [string]$v[0] }
        } catch { $webPy = $null }
    }
    if (-not (Test-Path -LiteralPath $publisher)) {
        Warn "no $publisher, so no web files for H9XASH-Updater were published"
    } elseif (-not $webPy) {
        Warn 'no Python 3 through the py launcher, so no web files for H9XASH-Updater were published'
    } else {
        Say "7. web files for H9XASH-Updater: $FilesDir (Python $webPy)"
        $seedArgs = @()
        foreach ($r in $Replacements) {
            if (Test-Path -LiteralPath (Join-Path $stage $r.At) -PathType Leaf) { $seedArgs += @('--seed', $r.At) }
        }
        $pyOut = @(& py -3 -I $publisher $stage $FilesDir --build $build --name $Name @seedArgs)
        # The HD textures, when packaging.ini asks for them. They are an optional download of
        # about 10.5 GB and have no business in an ordinary release, so this is off unless
        # [stage] hd = 1. They go to <FilesDir>\hd as their own store with their own
        # manifest.json: a separate folder is what lets the pack live on another host, and what
        # makes removing it a deletion rather than a prune. The textures themselves are in
        # H9XASH\ts\materials, which every package deliberately skips (docs\HD_TEXTURES.txt).
        $hdOn = $false
        $iniPath = Join-Path $Here 'packaging.ini'
        if (Test-Path -LiteralPath $iniPath) {
            $sec = ''
            foreach ($line in [IO.File]::ReadAllLines($iniPath)) {
                $t = $line.Trim()
                if ($t -match '^\[(.+)\]$') { $sec = $Matches[1].Trim().ToLower(); continue }
                if ($t -match '^(hd)\s*=\s*(\S+)' -and $sec -eq 'stage') { $hdOn = ($Matches[2] -eq '1') }
            }
        }
        if ($hdOn) {
            $hdSource = Join-Path $Source 'ts\materials'
            if (-not (Test-Path -LiteralPath $hdSource)) {
                Warn 'packaging.ini asks for the HD textures, but H9XASH\ts\materials is not there'
            } else {
                $hdDir = Join-Path $FilesDir 'hd'
                # publish_files walks a staged tree, so it is given one holding only ts\materials
                $hdStage = Join-Path $OutDir '.stage-hd'
                if (Test-Path -LiteralPath $hdStage) { Remove-Item -LiteralPath $hdStage -Recurse -Force }
                New-Item -ItemType Directory -Force -Path (Join-Path $hdStage 'ts') | Out-Null
                cmd /c mklink /J "$hdStage\ts\materials" "$hdSource" | Out-Null
                Say "   the HD textures: $hdDir"
                $hdOut = @(& py -3 -I $publisher $hdStage $hdDir --build $build --name 'H9XASH-HD' --subtree 'ts/materials')
                foreach ($l in $hdOut) { Say "   $l" }
                if ($LASTEXITCODE) { Warn 'the HD textures were not published' }
                cmd /c rmdir "$hdStage\ts\materials" | Out-Null
                Remove-Item -LiteralPath $hdStage -Recurse -Force -ErrorAction SilentlyContinue
            }
        }
        $pyRc = $LASTEXITCODE
        foreach ($l in $pyOut) { Say "  $l" }
        if ($pyRc -ne 0) { Warn "the web files were not published (Python exit $pyRc); the ZIPs are done" }
        else { Say "  copy $FilesDir to the site's files/ (tools\updater\README_UPDATER.txt, section 3)" }
    }
}

# The downloads page beside this script links the two packages by name and shows the build.
$page = Join-Path $Here 'havoc9.org\downloads\index.html'
if (Test-Path -LiteralPath $page) {
    $html = Read-Text $page
    foreach ($want in @("href=`"$Name.zip`"", "href=`"$Name-linux.zip`"")) {
        if (-not $html.Contains($want)) { Warn "the downloads page ($page) has no $want" }
    }
    if (-not $html.Contains("Version $build<")) { Warn "the downloads page does not show Version $build; update its two download notes" }
}

# What this package holds is what the next one is compared with.
if ($prepareJs -and -not $DryRun) {
    & node $prepareJs --record --state $stateFile
    if ($LASTEXITCODE -ne 0) { Warn "the package's build and hashes were not recorded in $stateFile (exit $LASTEXITCODE): the next stage will bump the build again" }
}

if ($Lists) { Say "  stage kept: $stage (the lists point into it; deploy-vps.ps1 removes it when it has what it needs)" }
elseif ($KeepStage) { Say "  stage kept: $stage" }
else { Remove-Item -LiteralPath $stageBase -Recurse -Force }

Write-Report
Say "Report: $reportPath"
if ($Warnings.Count) { Write-Host "$($Warnings.Count) warning(s); see the report." -ForegroundColor Yellow }
exit 0
