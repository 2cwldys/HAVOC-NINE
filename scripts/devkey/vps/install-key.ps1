# install-key.ps1 -- the site's half of the developer key, on a Windows VPS (docs\CENTRAL_DEV_KEY.txt)
#
# Run as administrator (install-key.cmd asks for it). Takes the line make-key put on your clipboard (or -Line, or asks),
# writes it to <h9web data>\modules\presence\dev-keys, restarts the havoc9-h9web service and checks its log.
# The file then holds this key alone: an older key stops working. -Keep adds it beside the ones there.
#
#   install-key.cmd                      the clipboard's line
#   install-key.cmd -Line "<the line>"   that line
#   install-key.cmd -Root D:\havoc9      another install folder (default C:\havoc9)

param([string]$Line, [string]$Root = 'C:\havoc9', [switch]$Keep)
$ErrorActionPreference = 'Stop'

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Run it as administrator.' }

# the site's data folder: config.json's dataDir, else the setup's default
$data = Join-Path $Root 'data\h9web'
$config = Join-Path $Root 'etc\config.json'
if (Test-Path -LiteralPath $config) {
    $c = Get-Content -LiteralPath $config -Raw | ConvertFrom-Json
    if ($c.dataDir) {
        $data = if ([IO.Path]::IsPathRooted($c.dataDir)) { $c.dataDir } else { Join-Path (Split-Path $config) $c.dataDir }
    }
}
if (-not (Test-Path -LiteralPath $data)) { throw "No h9web data folder at $data (is the site installed under $Root?)" }

if (-not $Line) { $Line = (Get-Clipboard -Raw) }
if (-not $Line -or $Line -notmatch '[0-9a-fA-F]{64}') {
    Write-Host 'Paste the line make-key copied, then Enter:'
    $Line = Read-Host
}
if ($Line -notmatch '([0-9a-fA-F]{64})') { throw 'That is not a key line (64 hex characters).' }
$key = $Matches[1].ToLower()
$stamp = (Get-Date).ToString('yyyy-MM-dd')

$dir = Join-Path $data 'modules\presence'
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$file = Join-Path $dir 'dev-keys'

$lines = @('# developer keys (docs\CENTRAL_DEV_KEY.txt): one 64-hex key a line')
if ($Keep -and (Test-Path -LiteralPath $file)) {
    $lines = @(Get-Content -LiteralPath $file | Where-Object { $_ -notmatch $key })
}
$lines += "$key  # $stamp"
[IO.File]::WriteAllText($file, (($lines -join "`r`n") + "`r`n"), (New-Object Text.ASCIIEncoding))
Write-Host "Wrote $file ($(@($lines | Where-Object { $_ -match '^[0-9a-f]{64}' }).Count) key(s))." -ForegroundColor Green

$svc = Get-Service -Name 'havoc9-h9web' -ErrorAction SilentlyContinue
if (-not $svc) { Write-Host 'No service havoc9-h9web here: restart h9web yourself.' -ForegroundColor Yellow; exit 0 }
$since = Get-Date
Restart-Service -Name 'havoc9-h9web' -Force
Write-Host 'Restarted havoc9-h9web; waiting for its log...'

$logs = Join-Path $Root 'logs'
for ($i = 0; $i -lt 30; $i++) {
    Start-Sleep -Seconds 1
    $hit = Get-ChildItem -LiteralPath $logs -Filter 'havoc9-h9web*.log' -ErrorAction SilentlyContinue |
        Where-Object { $_.LastWriteTime -ge $since } |
        Select-String -Pattern 'presence\.dev_keys' -ErrorAction SilentlyContinue | Select-Object -Last 1
    if ($hit) { break }
}
if ($hit) {
    Write-Host 'The site has it:' -ForegroundColor Green
    Write-Host ('  ' + $hit.Line.Trim())
    Write-Host 'Change the map in your game: central connects.'
} else {
    Write-Host "No presence.dev_keys line in $logs yet. Look at the newest havoc9-h9web log there." -ForegroundColor Yellow
}
Set-Clipboard -Value ' '
