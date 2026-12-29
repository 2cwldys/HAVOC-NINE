<#
.SYNOPSIS
  Brings the game server's own folder (C:\havoc9\H9XASH) up to the build the site publishes, changing only what differs.

.DESCRIPTION
  The folder is a normal H9XASH install; H9XASH-Updater.exe (the same program players run) updates it from the manifest at
  https://havoc9.org/files/: it downloads the files that are new or changed, checks each SHA-256, swaps them in with a rollback
  copy, and leaves the server's own files alone (configs, keys, ids, logs, data). The exe is the one the site hands out
  (C:\havoc9\site\downloads\H9XASH-Updater.exe), so a release that deploys the site has already put the newest one there.

    powershell -ExecutionPolicy Bypass -File C:\havoc9\update-game.ps1            say what an update would change, change nothing
    powershell -ExecutionPolicy Bypass -File C:\havoc9\update-game.ps1 -Apply     update; the game server must be stopped first
    powershell -ExecutionPolicy Bypass -File C:\havoc9\update-game.ps1 -Rollback  put the files of the last update back

  -Apply refuses while a process runs from the folder (a running server holds its DLLs open, so files could not be replaced); stop
  the server first (or add -StopServer to end it), then start it again with h9xash_server.bat. Nothing here touches the site.

  The server's name is the +hostname on h9xash_server.bat's launch line, and the release ships that file with its own name. -Apply
  reads the name before the update and puts it back after, so an update never renames the server. The same goes for the map on the
  launch line (+map): the one the server starts on stays.

  The official server never lets anybody play on characters of its own when havoc9.org does not answer: arp_h9_central_local in
  configs\arp\arp.cfg is 0 here, where the release has 1 for games at home. -Apply keeps the value there was, and writes 0 where
  there was none.
#>
param(
    [switch]$Apply,
    [switch]$Rollback,
    [switch]$StopServer,
    [string]$Root = 'C:\havoc9',
    [string]$Dir = ''
)

$ErrorActionPreference = 'Stop'
trap { Write-Host "[FAIL] $($_.Exception.Message)" -ForegroundColor Red; exit 1 }
if (-not $Dir) { $Dir = Join-Path $Root 'H9XASH' }
$exe = Join-Path $Root 'site\downloads\H9XASH-Updater.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "no $exe (the site's updater download); deploy the site first" }
if (-not (Test-Path -LiteralPath $Dir)) { throw "no game folder $Dir" }

$running = @(Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($Dir, [StringComparison]::OrdinalIgnoreCase) })
if (($Apply -or $Rollback) -and $running.Count) {
    if (-not $StopServer) {
        $names = ($running | ForEach-Object { "$($_.ProcessName) ($($_.Id))" }) -join ', '
        throw "the game server is running from $Dir ($names): stop it first, or add -StopServer"
    }
    Write-Host "== stopping $($running.Count) process(es) running from $Dir"
    $running | Stop-Process -Force
    Start-Sleep -Seconds 2
}

$updaterArgs = @('--dir', $Dir, '--yes', '--skip-link', '--no-pause')
if ($Rollback) { $updaterArgs += '--rollback' }
elseif (-not $Apply) { $updaterArgs += '--check' }

# the launch line's +hostname "..." is this server's name; read as Latin-1 so every byte of the .bat round-trips unchanged
$bat = Join-Path $Dir 'h9xash_server.bat'
$latin1 = [Text.Encoding]::GetEncoding(28591)
$nameRe = '\+hostname\s+"([^"]*)"'
$keepName = $null
$mapRe = '(-dedicated[^\r\n]*?\+map\s+)([^\s"]+)'
$keepMap = $null
if ($Apply -and -not $Rollback -and (Test-Path -LiteralPath $bat)) {
    $before = $latin1.GetString([IO.File]::ReadAllBytes($bat))
    $m = [regex]::Match($before, $nameRe)
    if ($m.Success) { $keepName = $m.Groups[1].Value }
    $m = [regex]::Match($before, $mapRe)
    if ($m.Success) { $keepMap = $m.Groups[2].Value }
}

# arp.cfg's arp_h9_central_local
$arpCfg = Join-Path $Dir 'ts\addons\amxmodx\configs\arp\arp.cfg'
$localRe = '(?m)^([ \t]*arp_h9_central_local[ \t]+")([^"\r\n]*)(")'
$keepLocal = '0'
if ($Apply -and -not $Rollback -and (Test-Path -LiteralPath $arpCfg)) {
    $m = [regex]::Match($latin1.GetString([IO.File]::ReadAllBytes($arpCfg)), $localRe)
    if ($m.Success) { $keepLocal = $m.Groups[2].Value }
}

Write-Host "== H9XASH-Updater $($updaterArgs -join ' ')"
& $exe @updaterArgs
if ($LASTEXITCODE) { throw "the updater said no (exit $LASTEXITCODE); nothing was left half-done: --rollback puts the last files back" }
if ($null -ne $keepName -and (Test-Path -LiteralPath $bat)) {
    $text = $latin1.GetString([IO.File]::ReadAllBytes($bat))
    $m = [regex]::Match($text, $nameRe)
    if ($m.Success -and $m.Groups[1].Value -ne $keepName) {
        $text = $text.Substring(0, $m.Groups[1].Index) + $keepName + $text.Substring($m.Groups[1].Index + $m.Groups[1].Length)
        [IO.File]::WriteAllBytes($bat, $latin1.GetBytes($text))
        Write-Host "== kept this server's name: +hostname `"$keepName`" (the release's h9xash_server.bat says `"$($m.Groups[1].Value)`")"
    }
}
if ($null -ne $keepMap -and (Test-Path -LiteralPath $bat)) {
    $text = $latin1.GetString([IO.File]::ReadAllBytes($bat))
    $m = [regex]::Match($text, $mapRe)
    if ($m.Success -and $m.Groups[2].Value -ne $keepMap) {
        $text = $text.Substring(0, $m.Groups[2].Index) + $keepMap + $text.Substring($m.Groups[2].Index + $m.Groups[2].Length)
        [IO.File]::WriteAllBytes($bat, $latin1.GetBytes($text))
        Write-Host "== kept this server's map: +map $keepMap (the release's h9xash_server.bat says $($m.Groups[2].Value))"
    }
}
if ($Apply -and -not $Rollback -and (Test-Path -LiteralPath $arpCfg)) {
    $text = $latin1.GetString([IO.File]::ReadAllBytes($arpCfg))
    $m = [regex]::Match($text, $localRe)
    if (-not $m.Success) { $text = $text.TrimEnd() + "`r`narp_h9_central_local `"$keepLocal`"`r`n" }
    elseif ($m.Groups[2].Value -ne $keepLocal) { $text = $text.Substring(0, $m.Groups[2].Index) + $keepLocal + $text.Substring($m.Groups[2].Index + $m.Groups[2].Length) }
    if (-not $m.Success -or $m.Groups[2].Value -ne $keepLocal) {
        [IO.File]::WriteAllBytes($arpCfg, $latin1.GetBytes($text))
        Write-Host "== arp_h9_central_local is $keepLocal on this server"
    }
}
if ($Apply) { Write-Host "== updated. Start the server with $Dir\h9xash_server.bat (it sets up the Visual C++ runtime on a PC that lacks it)." }
elseif (-not $Rollback) { Write-Host '== check only: nothing changed. Add -Apply to update.' }
