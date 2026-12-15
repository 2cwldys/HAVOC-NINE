# make-key.ps1 -- your PC's half of the developer key (docs\CENTRAL_DEV_KEY.txt)
#
# Makes H9XASH\ts\addons\amxmodx\data\h9_presence_dev.key (or keeps the one there) and puts the site's line on the
# clipboard, for install-key on the VPS. The key is never printed: never paste it into a chat, an issue or a commit.
#
#   make-key.cmd            keep the key you have (make one if there is none), copy its line
#   make-key.cmd -New       make a new key (the old one stops working once the VPS has the new one)

param([switch]$New)
$ErrorActionPreference = 'Stop'

$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$data = Join-Path $repo 'H9XASH\ts\addons\amxmodx\data'
$tool = Join-Path $repo 'h9web\modules\presence\bin\dev-key.js'
$file = Join-Path $data 'h9_presence_dev.key'

if (-not (Get-Command node -ErrorAction SilentlyContinue)) { throw 'Node.js is not on the PATH.' }
if (-not (Test-Path -LiteralPath $data)) { throw "No game data folder: $data" }

if ($New -or -not (Test-Path -LiteralPath $file)) {
    $out = & node $tool new $data --force
} else {
    $out = & node $tool show $data
}
if ($LASTEXITCODE -ne 0) { throw 'dev-key.js failed.' }

$line = @($out | Where-Object { $_ -match '^[0-9a-f]{64}\s+#' })[-1]
if (-not $line) { throw 'dev-key.js printed no key line.' }
Set-Clipboard -Value $line

Write-Host ''
Write-Host "Your PC's half: $file" -ForegroundColor Green
Write-Host 'The site''s line is on the clipboard (not shown here).' -ForegroundColor Green
Write-Host ''
Write-Host 'Now, on the VPS:'
Write-Host '  Windows: right-click scripts\devkey\vps\install-key.cmd, Run as administrator (it reads the clipboard)'
Write-Host '  Linux:   sudo bash scripts/devkey/vps/install-key.sh   (and paste the line when it asks)'
Write-Host 'Then change the map in your game.'
