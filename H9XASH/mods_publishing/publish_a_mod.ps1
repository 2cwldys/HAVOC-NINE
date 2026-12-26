# publish_a_mod.ps1 -- from a folder with maps, models and sounds to a mod in HAVOC 9's Browse Content (docs\MODS_PUBLISHING.txt).
#
# Started by publish_a_mod.bat. It checks the folder, makes the signing key, makes and signs the release with DeltaPatcher's
# command line (deltapatcher-0.4.0-cli-windows-x64.exe beside this file), sends it to a server (which it can set up, with vps_setup.sh) or leaves it in a folder to upload, looks whether the internet
# can see it, and opens the page of havoc9.org where the address goes.
#
#   -Folder <path>    the mod's folder; asked when it is left out
#   -CheckOnly        only look the folder through; exit 1 when something is wrong with it
#
# What was answered is kept beside the mod's folder, in <folder>.publish.json, for the next time. No passphrase or password is kept.
# Works with the Windows PowerShell every Windows has (5.1). ASCII only.
param([string]$Folder = '', [switch]$CheckOnly)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path

# DeltaPatcher's command line comes with the game: 0.4.0 as its author published it and no other, by its SHA-256. Nothing is downloaded here: antivirus programs
# stop scripts that fetch a program and start it, and rightly so
$DpName = 'deltapatcher-0.4.0-cli-windows-x64.exe'
$DpSha = '5314ca22cf9b4beffb07c11ed35411e40864143c62cfd9ad408352a6cb72fcc8'
$Tools = Join-Path $env:LOCALAPPDATA 'H9ModPublisher'
$SignKey = Join-Path $env:APPDATA 'DeltaPatcher\signing-key.pem' # the same one DeltaPatcher's app makes and uses
$SshKey = Join-Path $env:USERPROFILE '.ssh\h9mods_ed25519'
$ServerUser = 'h9mods'
$ServerRoot = '/var/www/mods'
$Site = 'https://havoc9.org/mods/'

function Say([string]$t = '') { Write-Host $t }
function Hint([string]$t) { Write-Host "  $t" -ForegroundColor DarkGray }
function Head([string]$step, [string]$t) { Write-Host ''; Write-Host ''; if ($step) { Write-Host " $step " -NoNewline -ForegroundColor White -BackgroundColor DarkMagenta }; Write-Host "  $($t.ToUpperInvariant())" -ForegroundColor Magenta; Write-Host '' }
# One line of a list to choose from: its number, what it is, and a word on it
function Choice([string]$n, [string]$t, [string]$more = '') { Write-Host "    $n" -NoNewline -ForegroundColor Cyan; Write-Host "   $t" -NoNewline -ForegroundColor White; Write-Host "   $more" -ForegroundColor DarkGray }
function Read-Line([string]$t) { Write-Host "  $t" -NoNewline -ForegroundColor Cyan; return Read-Host ' ' }
function Good([string]$t) { Write-Host "  $t" -ForegroundColor Green }
function Bad([string]$t) { Write-Host "  $t" -ForegroundColor Yellow }
function Stop-Here([string]$t) { Write-Host ''; Write-Host "  $t" -ForegroundColor Red; exit 1 }

# A question with the answer of last time in brackets: Enter takes it
function Ask([string]$what, [string]$was = '') {
    while ($true) {
        $a = Read-Line $(if ($was) { "$what [$was]" } else { $what })
        if ($null -eq $a) { Stop-Here 'No answer: stopped.' }
        $a = $a.Trim().Trim('"')
        if (-not $a) { $a = $was }
        if ($a) { return $a }
    }
}
function Ask-Yes([string]$what) {
    while ($true) {
        $a = (Ask "$what (y/n)").ToLowerInvariant()
        if ($a -eq 'y' -or $a -eq 'yes') { return $true }
        if ($a -eq 'n' -or $a -eq 'no') { return $false }
    }
}

# ---- what may be in a mod: the site's own rules (h9web/modules/mods/rules.js). tools/mods_publishing/test.mjs holds the two together ----
$Pictures = @('.tga', '.png', '.bmp')
$Folders = @(
    @('maps/', @('.bsp', '.txt')), @('mapconfigs/', @('.cfg')), @('models/', @('.mdl')), @('sound/', @('.wav', '.mp3', '.ogg')), @('sprites/', @('.spr')),
    @('materials/', $Pictures), @('gfx/env/', $Pictures), @('gfx/h9maps/', $Pictures), @('media/', @('.mp3', '.ogg'))
)
$GameNames = @{}
$namesFile = Join-Path $Here 'gamenames.txt'
if (Test-Path -LiteralPath $namesFile) { foreach ($l in [IO.File]::ReadAllLines($namesFile)) { if ($l -and -not $l.StartsWith('#')) { $GameNames[$l.ToLowerInvariant()] = $true } } }

function Get-Problem([string]$path) {
    if ($path.Length -gt 63) { return "The path is longer than 63 characters ($($path.Length))." }
    if ($path -notmatch "^[A-Za-z0-9_\-.+()!'&, /]+\z") { return "Names may hold letters, digits, spaces and _ - . + ( ) ! ' & , only." }
    foreach ($part in $path.Split('/')) {
        if ($part -match '^ |[. ]\z') { return 'A name in it begins or ends with a space, or ends with a dot.' }
        if ($part.Split('.')[0].Trim() -match '^(con|prn|aux|nul|com[1-9]|lpt[1-9])\z') { return 'Windows keeps this name for itself.' }
        if ($part -match '^\.?deltap(atcher|~1)\z') { return 'DeltaPatcher keeps this name for itself.' }
    }
    $low = $path.ToLowerInvariant()
    $base = $low.Substring($low.LastIndexOf('/') + 1)
    $dot = $base.LastIndexOf('.')
    $ext = if ($dot -ge 0) { $base.Substring($dot) } else { '' }
    $ours = $GameNames.ContainsKey(($low -replace '^(maps|mapconfigs)/', '')) -and ($low -match '^(maps|mapconfigs)/' -or $ext -eq '.wad')
    if ($low -match '^mapconfigs/.+\.cfg\z') { return $(if ($ours) { 'The game has a map config of this name. Give your map another name.' } else { '' }) }
    if ($ext -in '.dll', '.exe', '.so') { return 'Programs are not allowed.' }
    if ($ext -in '.amxx', '.sma') { return 'Server plugins are not allowed.' }
    if ($ext -in '.cfg', '.rc') { return 'Config files go into mapconfigs, named after their map: mapconfigs/<map>.cfg.' }
    if ($ext -in '.pak', '.pk3', '.zip') { return 'Archives are not allowed: unpack it into the folder.' }
    if ($low -eq 'maps/mapcycle.txt') { return 'A map cycle is not allowed.' }
    if (-not $low.Contains('/')) {
        if ($ext -ne '.wad') { return 'Only .wad files may lie outside a folder. Put it into maps, models, sound ...' }
        return $(if ($ours) { 'The game has a texture file of this name. Give yours another name.' } else { '' })
    }
    foreach ($f in $Folders) {
        if ($low.StartsWith($f[0])) {
            if ($f[1] -notcontains $ext) { return "In $($f[0]) only $($f[1] -join ', ') files are allowed." }
            return $(if ($ours) { 'The game has a map or map text of this name. Give yours another name.' } else { '' })
        }
    }
    return 'Files go into maps, mapconfigs, models, sound, sprites, materials, gfx/env, gfx/h9maps or media only.'
}

function Get-ModFiles([string]$dir) {
    $root = (Get-Item -LiteralPath $dir -Force).FullName.TrimEnd('\')
    foreach ($f in (Get-ChildItem -LiteralPath $root -Recurse -Force -File)) {
        New-Object PSObject -Property @{ Rel = $f.FullName.Substring($root.Length + 1).Replace('\', '/'); Size = $f.Length }
    }
}

# The problems of a mod's folder, said on the screen; how many
function Test-Mod([string]$dir) {
    $files = @(Get-ModFiles $dir)
    if (-not $files.Count) { Bad 'There is nothing in it yet.'; return 1 }
    $n = 0
    foreach ($f in $files) {
        $why = Get-Problem $f.Rel
        if (-not $why -and -not $f.Size) { $why = 'It is empty.' }
        if ($why) { $n++; if ($n -le 40) { Bad "$($f.Rel)"; Say "      $why" } }
    }
    if ($n -gt 40) { Say "  ... and $($n - 40) more" }
    if ($files.Count -gt 20000) { $n++; Bad 'More than 20000 files are too many for one mod.' }
    if (-not $n) { Good ("{0} file{2}, {1:N1} MB: everything in it is allowed." -f $files.Count, (($files | Measure-Object Size -Sum).Sum / 1MB), $(if ($files.Count -ne 1) { "s" })) }
    return $n
}

if ($CheckOnly) {
    if (-not $Folder -or -not (Test-Path -LiteralPath $Folder -PathType Container)) { Stop-Here 'Say which folder: -Folder <path>' }
    if (Test-Mod $Folder) { exit 1 }
    exit 0
}

# ---- who it is ----------------------------------------------------------------------------------------------------------------------------
# Publishing is for people with a havoc9.org account. The game that this folder belongs to is linked to it (main menu, Link your Account), and
# keeps the link in user_id.ini, sealed by Windows for this user (engine\client\cl_h9link.c, tools\updater\h9link.py). Here it is read, shown to
# the site the link belongs to and to nobody else, and kept nowhere. Returns the account's name, or '' with the reason said
function Get-Account {
    $ini = foreach ($d in '..', '..\..\H9XASH') { $f = Join-Path (Join-Path $Here $d) 'user_id.ini'; if (Test-Path -LiteralPath $f) { $f; break } }
    if (-not $ini) { Bad 'No game is beside this folder, or it was never started.'; return '' }
    Add-Type -AssemblyName System.Security
    foreach ($line in [IO.File]::ReadAllLines($ini)) {
        if ($line -notmatch '^\s*protected\s*=\s*((?:[0-9a-fA-F]{2})+)\s*$') { continue }
        $hex = $Matches[1]
        $blob = New-Object byte[] ($hex.Length / 2)
        for ($i = 0; $i -lt $blob.Length; $i++) { $blob[$i] = [Convert]::ToByte($hex.Substring($i * 2, 2), 16) }
        try { $raw = [Security.Cryptography.ProtectedData]::Unprotect($blob, [Text.Encoding]::ASCII.GetBytes('h9xash user_id.ini v1'), 'CurrentUser') } catch { continue } # another user's
        $rec = @{}
        foreach ($l in [Text.Encoding]::ASCII.GetString($raw).Split("`n")) { $k, $v = $l.Split('=', 2); if ($v) { $rec[$k.Trim()] = $v.Trim() } }
        if ($rec.h9id -ne '1' -or -not $rec.id -or $rec.linked -ne $rec.id -or $rec.token -notmatch '^[A-Za-z0-9_-]{43}$' -or $rec.account -notmatch '^[A-Za-z0-9._-]{3,20}$') { continue }
        $at = if ($rec.site) { $rec.site } else { 'https://havoc9.org' }
        if ($at -ne 'https://havoc9.org' -and $at -notmatch '^http://(127\.0\.0\.1|localhost):\d{1,5}$') { continue }
        try {
            [void](Invoke-WebRequest -UseBasicParsing -Method Post -Uri "$at/api/mods/ticket" -Headers @{ Authorization = "Bearer $($rec.token)" } -ContentType 'application/json' -Body '{}' -MaximumRedirection 0 -TimeoutSec 20)
            return $rec.account
        }
        catch {
            $code = if ($_.Exception.Response) { [int]$_.Exception.Response.StatusCode } else { 0 }
            if ($code -eq 401) { Bad 'havoc9.org does not know this link any more.' }
            elseif ($code -eq 403) { Bad "The account $($rec.account) is suspended."; exit 1 }
            elseif ($code -eq 0) { Bad "havoc9.org cannot be reached: $($_.Exception.Message)" }
            else { Bad "havoc9.org answers $code. The mods page may be closed for a moment: try again later." }
            return ''
        }
    }
    Bad 'This game is not linked to a havoc9.org account.'
    return ''
}

# ---- DeltaPatcher -----------------------------------------------------------------------------------------------------------------------
function Get-Sha([string]$file) { return (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant() }

function Get-DeltaPatcher {
    foreach ($exe in (Join-Path $Here $DpName), (Join-Path $Here "..\..\H9XASH\mods_publishing\$DpName")) {
        if ((Test-Path -LiteralPath $exe) -and (Get-Sha $exe) -eq $DpSha) { return (Resolve-Path -LiteralPath $exe).Path }
    }
    Stop-Here ("$DpName is not beside this script, or it is not the one that belongs here. Your antivirus may have put it away:`n" +
        "turn it off for as long as this takes, or allow this folder in it, and on again afterwards.`n" +
        'The game brings it back: Repair Game in the main menu, or H9XASH-Updater.exe.')
}

# What the way to a server needs and Windows may lack: its own OpenSSH client. Installed after a yes; Windows asks for the administrator
function Get-Ssh {
    $env:PATH = "$env:SystemRoot\System32\OpenSSH;$env:PATH" # Windows' own first: Git brings an ssh and sftp of another kind
    if ((Get-Command ssh -ErrorAction SilentlyContinue) -and (Get-Command ssh-keygen -ErrorAction SilentlyContinue)) { return }
    Say 'Windows'' own OpenSSH client is not installed. It is needed to reach your server.'
    if (-not (Ask-Yes 'Install it now? Windows asks for permission')) { Stop-Here 'Without it: Settings, Apps, Optional features, add "OpenSSH Client", then start this again.' }
    try { Start-Process powershell.exe -Verb RunAs -Wait -ArgumentList '-NoProfile -Command "Add-WindowsCapability -Online -Name OpenSSH.Client~~~~0.0.1.0"' } catch { Bad $_.Exception.Message }
    if (-not (Get-Command ssh -ErrorAction SilentlyContinue)) { Stop-Here 'It was not installed. Settings, Apps, Optional features, add "OpenSSH Client", then start this again.' }
    Good 'OpenSSH is installed.'
}

# Runs it in this window, so that it asks for the passphrase itself. Its output is not caught, so whether it went well is in $DpOk
function Invoke-Dp([string[]]$words) {
    & $script:Dp @words
    $script:DpOk = $LASTEXITCODE -eq 0
}

# ---- the server ------------------------------------------------------------------------------------------------------------------------
function Test-Address([string]$url, [string]$manifestFile = '') {
    try { $r = Invoke-WebRequest -UseBasicParsing -Uri ($url + 'manifest.json') -MaximumRedirection 0 -TimeoutSec 20 }
    catch { return "$($url)manifest.json does not answer as it should: $($_.Exception.Message)" }
    if ($r.StatusCode -ne 200) { return "$($url)manifest.json answers $($r.StatusCode)." }
    $r.RawContentStream.Position = 0
    $bytes = New-Object byte[] $r.RawContentStream.Length
    [void]$r.RawContentStream.Read($bytes, 0, $bytes.Length)
    try { $m = [Text.Encoding]::UTF8.GetString($bytes) | ConvertFrom-Json } catch { return "$($url)manifest.json is not the release's list: a web page came instead." }
    if ($manifestFile) {
        $sha = [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($bytes)).Replace('-', '').ToLowerInvariant()
        if ($sha -ne (Get-Sha $manifestFile)) { return 'The manifest.json there is another one than the one just made: upload it again, last of all.' }
    }
    elseif ($m.name -ne $script:Set.name -or $m.version -ne $script:Set.version) { return "The release there is $($m.name) $($m.version), not the one just made." }
    try { $b = Invoke-WebRequest -UseBasicParsing -Uri ($url + 'blobs/' + $m.files[0].sha256) -Method Head -MaximumRedirection 0 -TimeoutSec 20 } catch { return "The folder blobs is not there, or not all of it: $($_.Exception.Message)" }
    return ''
}

# The keys of the server that Windows' own ssh trusts, as lines for DeltaPatcher's list
function Get-Trusted([string]$name, [string]$port) {
    $ErrorActionPreference = 'Continue' # or 5.1 stops at what ssh-keygen says on its error output
    $as = if ($port -eq '22') { $name } else { "[$name]:$port" }
    foreach ($l in (& ssh-keygen -F $as 2>$null)) { if ($l -match '^[^#\s]+ ((ssh|ecdsa)-[a-z0-9-]+ [A-Za-z0-9+/=]+)') { "$as $($Matches[1])" } }
}

function Set-Server {
    Hint 'It needs Ubuntu or Debian, and a name that points at it, such as mods.example.net.'
    $set = $script:Set
    $set.host = (Ask 'The server''s name' $set.host).ToLowerInvariant() -replace '^https?://', '' -replace '/.*$', ''
    if ($set.host -notmatch '^[a-z0-9]([a-z0-9-]*[a-z0-9])?(\.[a-z0-9]([a-z0-9-]*[a-z0-9])?)+$' -or $set.host -match '^[0-9.]+$') { Stop-Here 'That is no name such as mods.example.net. A bare IP address does not work here: https needs a name.' }
    $set.port = Ask 'SSH port' $(if ($set.port) { $set.port } else { '22' })
    if ($set.port -notmatch '^\d{1,5}$') { Stop-Here 'A port is a number.' }
    if (-not (Test-Path -LiteralPath $SshKey)) {
        New-Item -ItemType Directory -Force -Path (Split-Path $SshKey) | Out-Null
        # no passphrase: Windows' ssh-agent is off as it comes. This key can only upload, as a user of its own; what players trust is the signing key
        '' | & $script:Dp ssh keygen --path $SshKey --passphrase-stdin | Out-Null
        if ($LASTEXITCODE) { Stop-Here 'The key for the server could not be made.' }
    }
    Say ''
    Hint 'A server that has no mods yet is set up for you now: web server, https and an upload user.'
    if (Ask-Yes 'Is it new for mods?') {
        $admin = Ask 'The user you log in to the server with' 'root'
        if ($admin -notmatch '^[A-Za-z0-9_][A-Za-z0-9._-]*$') { Stop-Here 'That is no user name.' }
        $line = (& $script:Dp ssh pubkey --path $SshKey | Select-Object -Last 1).Trim()
        $text = [IO.File]::ReadAllText((Join-Path $Here 'vps_setup.sh')).Replace("`r`n", "`n")
        $b64 = { param($t) [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($t)) }
        $run = 'f=$(mktemp) && echo ' + (& $b64 $text) + ' | base64 -d > $f && s= && { [ $(id -u) = 0 ] || s=sudo; } && $s bash $f ' + $set.host + ' ' + (& $b64 $line) + '; r=$?; rm -f $f; exit $r'
        Say ''
        Hint 'Your server asks for its password now. Nothing shows while you type.'
        Hint 'The first time it also shows its fingerprint: answer yes.'
        Say ''
        & ssh -t -p $set.port "$admin@$($set.host)" $run
        if ($LASTEXITCODE) { Stop-Here 'The server was not set up; what it said is above. You can start this again as often as you like.' }
    }
    # The key said yes to is handed on. DeltaPatcher would ask for it with ssh-keyscan, and the one of Windows (9.5) cannot talk to Ubuntu 22.04 and newer
    $keys = @(Get-Trusted $set.host $set.port)
    if (-not $keys.Count) {
        Say 'Windows asks whether you know this server: compare the fingerprint with the one your host shows, and answer yes.'
        & ssh -n -p $set.port -i $SshKey "$ServerUser@$($set.host)" exit
        $keys = @(Get-Trusted $set.host $set.port)
        if (-not $keys.Count) { Stop-Here 'The server''s key was not trusted.' }
    }
    $list = Join-Path $env:APPDATA 'DeltaPatcher\known_hosts'
    New-Item -ItemType Directory -Force -Path (Split-Path $list) | Out-Null
    $had = if (Test-Path -LiteralPath $list) { [IO.File]::ReadAllLines($list) } else { @() }
    foreach ($l in $keys) { if ($had -notcontains $l) { [IO.File]::AppendAllText($list, "$l`n") } }
    Invoke-Dp @('ssh', 'test', '--host', $set.host, '--port', $set.port, '--user', $ServerUser, '--key', $SshKey)
    if (-not $DpOk) {
        Stop-Here "The upload user $ServerUser cannot log in there. Start this again and answer y to `"Is it new for mods?`"."
    }
}

# ---- one mod, step by step -----------------------------------------------------------------------------------------------------------
Write-Host ''
Write-Host '  HAVOC 9' -NoNewline -ForegroundColor White; Write-Host '   PUBLISH A MOD' -ForegroundColor Magenta
Write-Host "  $('=' * 60)" -ForegroundColor DarkMagenta
while (-not ($Account = Get-Account)) {
    Say ''
    Say '  Link the game to your havoc9.org account first:'
    Choice '1' 'Start the game and choose "Link your Account" in the main menu'
    Choice '2' 'Sign in on the page that opens, and press LINK'
    Choice '3' 'Close the game and come back here'
    Say ''
    [void](Read-Line 'Press Enter to look again')
}
Good "Signed in as $Account"
Hint 'Enter takes the answer in [ ].  Ctrl+C stops, and nothing is lost.'
Say ''
Bad 'ANTIVIRUS: if yours stops this script or removes a file, turn it off for'
Bad 'as long as this takes, and on again afterwards. More in README.txt.'

# The folders of the mods published from here, the newest first, each with what was answered for it
$ListFile = Join-Path $Tools 'mods.txt'
function Get-Published {
    if (-not (Test-Path -LiteralPath $ListFile)) { return }
    foreach ($d in [IO.File]::ReadAllLines($ListFile)) {
        if (-not $d -or -not (Test-Path -LiteralPath $d -PathType Container) -or -not (Test-Path -LiteralPath "$d.publish.json")) { continue }
        try { $was = [IO.File]::ReadAllText("$d.publish.json") | ConvertFrom-Json } catch { continue }
        if ($was.name) { New-Object PSObject -Property @{ Dir = $d; Name = $was.name; Version = $was.version } }
    }
}

# A mod that was published from another PC: its name and version as they are at its address, and the signing key it was signed with.
# With another key or name the update would wait for a person, and with another address it would not be found
function Get-Other {
    Head '' 'A mod from another PC'
    Say '  Bring two things from that PC:'
    Choice '1' 'Your mod''s folder' 'maps, models, sound ...'
    Choice '2' 'Your signing key' '%APPDATA%\DeltaPatcher\signing-key.pem'
    Hint 'On Linux and macOS the key is ~/.config/deltapatcher/signing-key.pem.'
    Say ''
    if (Test-Path -LiteralPath $SignKey) {
        Bad 'This PC has a signing key already, and it is used. If your mod was signed with'
        Bad 'another one, a person has to look at the update before players get it.'
    }
    else {
        while ($true) {
            $k = Ask 'Drag the key file in here'
            if ((Test-Path -LiteralPath $k -PathType Leaf) -and (Get-Item -LiteralPath $k).Length -lt 20KB -and [IO.File]::ReadAllText($k) -match '-----BEGIN [A-Z ]*PRIVATE KEY-----') { break }
            Bad 'That is not a signing key. The file is called signing-key.pem.'
        }
        New-Item -ItemType Directory -Force -Path (Split-Path $SignKey) | Out-Null
        Copy-Item -LiteralPath $k -Destination $SignKey
        Good 'The key is on this PC now. Its passphrase is the same as before.'
        Hint 'Delete the copy you brought it with, such as on a USB stick.'
    }
    Say ''
    Hint 'The address: on havoc9.org under Mods, My mods, press "New release" beside your mod.'
    while ($true) {
        $u = Ask 'Address of your mod'
        if ($u -notmatch '^https://[^/\s:?#@]+/([^\s?#]*)$') { Bad 'It begins with https:// and has no port in it.'; continue }
        $u = ($u -replace 'manifest\.json$', '').TrimEnd('/') + '/'
        try { $m = Invoke-RestMethod -UseBasicParsing -Uri ($u + 'manifest.json') -MaximumRedirection 0 -TimeoutSec 20 } catch { Bad "Nothing answers there: $($_.Exception.Message)"; continue }
        if ($m -is [string]) { try { $m = $m | ConvertFrom-Json } catch { $m = $null } } # a host that does not say it is JSON
        if ($m.name -and $m.version -and $m.files) { break }
        Bad 'There is no mod at that address.'
    }
    Good "Found $($m.name) $($m.version)"
    return @{ name = [string]$m.name; version = [string]$m.version; url = $u }
}
$There = $null
if (-not $Folder) {
    $mods = @(Get-Published | Select-Object -First 20)
    Head '' 'What do you want to do?'
    Choice '1' 'Publish a new mod'
    Choice '2' 'Update a mod I published from another PC'
    Choice '3' 'Hide, show or take down a mod' 'on havoc9.org'
    for ($i = 0; $i -lt $mods.Count; $i++) { Choice ([string]($i + 4)) "Update $($mods[$i].Name)" "now $($mods[$i].Version)" }
    Say ''
    if (-not $mods.Count) { Hint 'Mods you publish from this PC are listed here afterwards, to update them.' }
    while ($true) {
        $n = Ask "1 to $($mods.Count + 3)"
        if ($n -match '^\d{1,2}$' -and [int]$n -ge 1 -and [int]$n -le $mods.Count + 3) { break }
    }
    if ([int]$n -eq 2) { $There = Get-Other }
    if ([int]$n -eq 3) {
        Head '' 'Hide, show or take down'
        Say '  "My mods" opens on havoc9.org, with all the mods of your account. Beside each:'
        Choice 'Hide' 'nobody new can get it; who has it keeps it' 'you can show it again'
        Choice 'Take down' 'it leaves the list, and players'' games delete it'
        Say ''
        Hint 'Your own folder and the files on your server stay. Delete those yourself, after taking the mod down.'
        Start-Process ($Site + '?v=mine')
        exit 0
    }
    if ([int]$n -gt 3) { $Folder = $mods[[int]$n - 4].Dir }
}

Head '1 of 5' 'Your folder'
if (-not $Folder) {
    Say '  Drag your mod''s folder into this window and press Enter.'
    Hint 'It has folders such as maps, models and sound in it.'
    Hint 'No folder yet? Type a name for your mod, and an empty one is made for you.'
    Say ''
    $Folder = Ask 'Folder, or a new name'
}
if (-not (Test-Path -LiteralPath $Folder -PathType Container)) {
    if ($Folder -match '[\\/:]') { Stop-Here "There is no folder $Folder" }
    $slug = ($Folder.ToLowerInvariant() -replace '[^a-z0-9]+', '-').Trim('-')
    if (-not $slug) { Stop-Here 'Take a name with letters.' }
    $Folder = Join-Path (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'HAVOC 9 mods') $slug
    foreach ($d in 'maps', 'mapconfigs', 'models', 'sound', 'sprites', 'materials', 'gfx\env', 'media') { New-Item -ItemType Directory -Force -Path (Join-Path $Folder $d) | Out-Null }
    Good "Made $Folder"
    Say '  Put your files into its folders: maps into maps, models into models, sounds into sound.'
    Hint 'A .wad goes beside the folders.'
    Start-Process explorer.exe -ArgumentList "`"$Folder`""
    [void](Read-Line 'Press Enter when your files are in it')
}
$Folder = (Get-Item -LiteralPath $Folder).FullName.TrimEnd('\')
if ($Folder -match '^[A-Za-z]:$') { Stop-Here 'That is a whole drive. Make a folder for the mod.' }
Hint $Folder
while (Test-Mod $Folder) { Say ''; [void](Read-Line 'Put that right, then press Enter to look again') }

$slug = ((Split-Path $Folder -Leaf).ToLowerInvariant() -replace '[^a-z0-9]+', '-').Trim('-')
if (-not $slug) { $slug = 'mod' }
$SetFile = "$Folder.publish.json"
$Out = "$Folder-release"
$Set = @{ name = ''; version = ''; where = ''; host = ''; port = ''; url = ''; sent = $false }
if (Test-Path -LiteralPath $SetFile) {
    $was = [IO.File]::ReadAllText($SetFile) | ConvertFrom-Json
    foreach ($k in @($Set.Keys)) { if ($null -ne $was.$k) { $Set[$k] = $was.$k } }
}
if ($There) { $Set.name = $There.name; $Set.version = $There.version; $Set.url = $There.url; $Set.sent = $true }
# a mod that has an address keeps it, whatever its folder is called on this PC
if ($Set.url -match '^https://([^/]+)/(?:[^/]+/)*([A-Za-z0-9._-]+)/$') { $slug = $Matches[2]; if (-not $Set.host) { $Set.host = $Matches[1] } }
function Save-Set {
    [IO.File]::WriteAllText($SetFile, ($script:Set | ConvertTo-Json), (New-Object Text.UTF8Encoding($false)))
    $others = if (Test-Path -LiteralPath $ListFile) { [IO.File]::ReadAllLines($ListFile) | Where-Object { $_ -and $_ -ne $Folder } }
    [IO.File]::WriteAllLines($ListFile, [string[]](@($Folder) + @($others | Where-Object { $_ })))
}

Head '2 of 5' 'Name and version'
if ($Set.name) { Write-Host "  $($Set.name)" -NoNewline -ForegroundColor White; Write-Host "   now $($Set.version)" -ForegroundColor DarkGray }
else {
    Hint 'Players see the name. Choose it well: it stays the same for ever.'
    while ($true) {
        $Set.name = Ask 'Name of the mod'
        if ($Set.name.Length -le 60 -and $Set.name -match '^[ -~]+$' -and $Set.name -notmatch '["%;^\\$]') { break }
        Bad 'At most 60 plain letters, digits and signs, without " % ; ^ \ and $.'
    }
}
if ($Set.version) { Hint 'A new number for an update, or Enter to keep it for a quiet repair.' }
while ($true) {
    $v = Ask 'Version' $(if ($Set.version) { $Set.version } else { '1.0' })
    if ($v -match '^[A-Za-z0-9._+-]{1,32}$') { $Set.version = $v; break }
    Bad 'Such as 1.0 or 1.2.'
}
$notes = Read-Line 'What is new, in one line (or just Enter)'

Head '3 of 5' 'Where players download it'
Choice '1' 'My own server (VPS)' 'everything is sent there for you'
Choice '2' 'Ordinary web space' 'you upload one folder yourself'
Say ''
while ($true) { $Set.where = Ask '1 or 2' $Set.where; if ($Set.where -in '1', '2') { break }; $Set.where = '' }
$Dp = Get-DeltaPatcher
New-Item -ItemType Directory -Force -Path $Tools | Out-Null
$env:DELTAPATCHER_CONFIG = Join-Path $Tools 'deltapatcher.ini' # its own settings: the app's projects are not touched
# it says nothing of a newer DeltaPatcher: the game brings that one, and another one here would not be taken
$ini = if (Test-Path -LiteralPath $env:DELTAPATCHER_CONFIG) { [IO.File]::ReadAllText($env:DELTAPATCHER_CONFIG) } else { "[window]`r`ncheck_updates = no`r`n" }
[IO.File]::WriteAllText($env:DELTAPATCHER_CONFIG, ($ini -replace '(?m)^check_updates[ ]*=[^\r\n]*', 'check_updates = no'))
if ($Set.where -eq '1') {
    Get-Ssh
    if ($Set.host -and $Set.port -and $Set.url -and (Ask-Yes "Send it to $($Set.host) as before?")) { }
    else {
        if ($There) { Hint 'This PC has no login for your server yet. Answer y at "new for mods": it adds one, and changes nothing else there.' }
        Set-Server
    }
    $u = "https://$($Set.host)/$slug/"
    if ($Set.sent -and $Set.url -and $Set.url -ne $u) { Bad "Your mod gets another address: $u"; Bad 'Change it on havoc9.org too: My mods, Edit, before "New release".' }
    $Set.url = $u
}
Save-Set

Head '4 of 5' $(if ($Set.where -eq '1') { 'Sign it and send it' } else { 'Sign it' })
if (-not (Test-Path -LiteralPath $SignKey)) {
    Say '  First your signing key, once for all your mods. It proves that a release comes from you.'
    Hint 'Choose a passphrase of 10 letters or more. Nothing shows while you type.'
    Say ''
    Invoke-Dp @('sign', 'keygen', '--path', $SignKey)
    if (-not $DpOk) { Stop-Here 'No key was made.' }
    Say ''
    Bad 'KEEP A COPY of this file, and remember its passphrase:'
    Write-Host "  $SignKey" -ForegroundColor White
    Bad 'Without them you cannot update your mods. Give them to nobody: we never ask.'
    Say ''
}
Hint 'Type the passphrase of your signing key when it asks. Nothing shows while you type.'
Say ''
$notesFile = Join-Path $Tools 'notes.txt'
[IO.File]::WriteAllText($notesFile, [string]$notes, (New-Object Text.UTF8Encoding($false)))
$common = @('--name', $Set.name, '--version', $Set.version, '--notes-file', $notesFile, '--sign', $SignKey)
if ($Set.where -eq '1') {
    Invoke-Dp (@('release', $Folder) + $common + @('--to', 'sftp', '--host', $Set.host, '--port', $Set.port, '--user', $ServerUser, '--key', $SshKey, '--remote-root', "$ServerRoot/$slug"))
}
else { Invoke-Dp (@('publish', $Folder, $Out) + $common) }
Remove-Item -LiteralPath $notesFile -Force -ErrorAction SilentlyContinue
if (-not $DpOk) { Stop-Here 'It was not released; the reason is above. Start this again: your answers are kept.' }
Save-Set
Say ''
Good $(if ($Set.where -eq '1') { 'Signed and sent.' } else { 'Signed.' })

if ($Set.where -eq '2') {
    Say ''
    Say '  Now upload it. The folder that opens holds your release:'
    Choice '1' $(if ($Set.sent) { "Open the folder $slug on your web space" } else { "Make a folder $slug on your web space" })
    Choice '2' 'Upload blobs and sigs into it first'
    Choice '3' 'Upload manifest.json last'
    Hint 'Not your maps and models themselves: they are in blobs already.'
    Say ''
    Start-Process explorer.exe -ArgumentList "`"$Out`""
    [void](Read-Line 'Press Enter when all of it is uploaded')
    Hint "Its address looks like https://example.net/$slug/"
    while ($true) {
        $u = Ask 'Address of that folder' $Set.url
        if ($u -match '^https://[^/\s:?#@]+/([^\s?#]*)$') { $Set.url = ($u -replace 'manifest\.json$', '').TrimEnd('/') + '/'; break }
        Bad 'It begins with https:// and has no port in it.'
    }
    Save-Set
}

Head '5 of 5' 'Show it on havoc9.org'
while ($true) {
    $why = Test-Address $Set.url $(if ($Set.where -eq '2') { Join-Path $Out 'manifest.json' } else { '' })
    if (-not $why) { break }
    Bad $why
    if ($Set.where -eq '1') { Hint 'A new server needs a minute for its https certificate. Its name must point at it (DNS), and ports 80 and 443 must be open.' }
    if (-not (Ask-Yes 'Look again?')) { Stop-Here "Start this again when $($Set.url)manifest.json opens in a browser." }
}
Good 'Your release is online.'
try { Set-Clipboard -Value $Set.url; Good "Address copied: $($Set.url)" } catch { Good "Its address: $($Set.url)" }
Say ''
if ($Set.sent) {
    Say '  On the page that opens:'
    Choice '1' 'Open your mod and press "New release"'
    Choice '2' 'Press "Look at it"'
    Choice '3' 'Press "Send it out"' 'players get it at once'
    Say ''
    Hint 'Is your mod not there? Then it was never sent in: use "Add a mod" on that page.'
    Start-Process ($Site + '?v=mine')
}
else {
    Say '  On the page that opens:'
    Choice '1' 'Sign in, if it asks'
    Choice '2' 'Paste the address and press "Look at it"'
    Choice '3' 'Add a picture and a few words, and press "Send in"'
    Say ''
    Hint 'A person looks at your first release. Updates go out without waiting.'
    $Set.sent = $true
    Start-Process ($Site + '?v=add')
}
Save-Set
Say ''
Good 'Done. For an update, change your files and start this again: your mod is in the list.'
exit 0
