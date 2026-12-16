# setup-pc.ps1 -- this PC's SSH key for the VPS (docs\ADD_AN_SSH_KEY.txt)
#
# Makes keys\havoc9_vps and keys\havoc9_vps.pub in the repo (git ignores keys\), or keeps the pair there, and locks the private file to
# you. Writes the havoc9-vps shortcut into %USERPROFILE%\.ssh\config (the address you type goes there, never into the repo) and puts the
# PUBLIC key's line on the clipboard for vps\add-key on the VPS. The private key is never printed or copied.
#
#   setup-pc.cmd                         keep the key you have (make one if there is none), ask for the address if none is set
#   setup-pc.cmd -Address 1.2.3.4        that address
#   setup-pc.cmd -New                    make a new key (the old one keeps working on the VPS until its line is taken out)
#   setup-pc.cmd -User someone           another login than Administrator

param([string]$Address, [string]$User = 'Administrator', [switch]$New)
$ErrorActionPreference = 'Stop'

$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$keys = Join-Path $repo 'keys'
$key = Join-Path $keys 'havoc9_vps'
$pub = "$key.pub"
$sshDir = Join-Path $env:USERPROFILE '.ssh'
$config = Join-Path $sshDir 'config'
$alias = 'havoc9-vps'

if (-not (Get-Command ssh-keygen -ErrorAction SilentlyContinue)) {
    throw 'ssh-keygen is not on the PATH. Windows Settings > System > Optional features > add "OpenSSH Client".'
}

# keys\ must be ignored by git before a private key goes into it
& git -C $repo check-ignore -q 'keys/havoc9_vps' 2>$null
if ($LASTEXITCODE -ne 0) { throw 'git does not ignore keys\ in this repo: stopping before a private key goes there.' }

New-Item -ItemType Directory -Force -Path $keys | Out-Null

# 1. the key pair
if ($New -and (Test-Path -LiteralPath $key)) {
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    Move-Item -LiteralPath $key "$key.old-$stamp"
    if (Test-Path -LiteralPath $pub) { Move-Item -LiteralPath $pub "$pub.old-$stamp" }
    Write-Host "The old pair is kept as keys\havoc9_vps.old-$stamp (delete it once the VPS has the new one)."
}
if (-not (Test-Path -LiteralPath $key)) {
    $comment = "havoc9-deploy $env:COMPUTERNAME"
    # an empty passphrase: Windows PowerShell 5.1 drops a bare "" argument, so it is passed as '""'
    $empty = if ($PSVersionTable.PSVersion.Major -ge 7) { '' } else { '""' }
    & ssh-keygen -q -t ed25519 -N $empty -C $comment -f $key
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $key)) { throw 'ssh-keygen failed.' }
    Write-Host 'Made a new key pair in keys\.' -ForegroundColor Green
} else {
    Write-Host 'Keeping the key pair already in keys\.'
}
if (-not (Test-Path -LiteralPath $pub)) {
    (& ssh-keygen -y -f $key) | Set-Content -Encoding ascii -LiteralPath $pub
}

# OpenSSH refuses a private key that others can read: you, SYSTEM and Administrators only
& icacls $key /inheritance:r /grant:r "$($env:USERDOMAIN)\$($env:USERNAME):F" /grant:r 'SYSTEM:F' /grant:r 'Administrators:F' | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'icacls could not lock the private key.' }

# 2. the shortcut in %USERPROFILE%\.ssh\config: the havoc9-vps block is written anew, everything else is kept
New-Item -ItemType Directory -Force -Path $sshDir | Out-Null
$lines = @()
if (Test-Path -LiteralPath $config) { $lines = @(Get-Content -LiteralPath $config) }

$old = ''
$keep = New-Object System.Collections.Generic.List[string]
$inside = $false
foreach ($l in $lines) {
    if ($l -match '^\s*Host\s+(.+)$') { $inside = ($Matches[1].Trim() -split '\s+') -contains $alias }
    elseif ($l -match '^\s*Match\s') { $inside = $false }
    if ($inside) {
        if ($l -match '^\s*HostName\s+(\S+)') { $old = $Matches[1] }
        continue
    }
    $keep.Add($l)
}
if ($old -eq 'PUT-THE-VPS-ADDRESS-HERE') { $old = '' }
if (-not $Address) { $Address = $old }
while (-not $Address) {
    $Address = (Read-Host 'The VPS address (its IP or host name)').Trim()
}
while ($keep.Count -gt 0 -and $keep[$keep.Count - 1].Trim() -eq '') { $keep.RemoveAt($keep.Count - 1) }
if ($keep.Count -gt 0) { $keep.Add('') }
$keyPath = $key -replace '\\', '/'
$keep.Add("Host $alias")
$keep.Add("    HostName $Address")
$keep.Add("    User $User")
$keep.Add("    IdentityFile $keyPath")
$keep.Add('    IdentitiesOnly yes')
Set-Content -Encoding ascii -LiteralPath $config -Value $keep

# 3. the public line on the clipboard
$line = (Get-Content -LiteralPath $pub -TotalCount 1).Trim()
if ($line -notmatch '^ssh-ed25519 ') { throw "keys\havoc9_vps.pub does not look like a public key." }
Set-Clipboard -Value $line
$print = (& ssh-keygen -lf $pub)

Write-Host ''
Write-Host "Key:      $key (private, stays on this PC)" -ForegroundColor Green
Write-Host "Shortcut: $alias in $config" -ForegroundColor Green
Write-Host "Its fingerprint: $print"
Write-Host 'The PUBLIC key line is on the clipboard.' -ForegroundColor Green
Write-Host ''
Write-Host 'Now, on the VPS (Remote Desktop: the clipboard comes along):'
Write-Host '  Windows: right-click scripts\ssh\vps\add-key.cmd, Run as administrator'
Write-Host '           (no repo there? copy the scripts\ssh\vps folder over first)'
Write-Host '  Linux:   bash scripts/ssh/vps/add-key.sh   (and paste the line when it asks)'
Write-Host 'Then, back here: scripts\ssh\test.cmd'
