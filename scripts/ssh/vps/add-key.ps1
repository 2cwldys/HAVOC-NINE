# add-key.ps1 -- on the Windows VPS: lets a PC's SSH key log in as an administrator (docs\ADD_AN_SSH_KEY.txt)
#
# Run as administrator (add-key.cmd: right-click, Run as administrator). Takes the PUBLIC key line that setup-pc put on the clipboard
# (or -Line, or asks for it), makes sure the OpenSSH server is installed, running, starting with Windows and let through the firewall,
# adds the line to C:\ProgramData\ssh\administrators_authorized_keys (once; the keys there are kept), sets that file's permissions and
# prints this server's fingerprint for the first login from the PC.
#
#   add-key.cmd                              the clipboard's line
#   add-key.cmd -Line "ssh-ed25519 AAAA..."  that line

param([string]$Line)
$ErrorActionPreference = 'Stop'

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Run it as administrator (right-click add-key.cmd).' }

$sshData = 'C:\ProgramData\ssh'
$file = Join-Path $sshData 'administrators_authorized_keys'
$pattern = '^(ssh-ed25519|ssh-rsa|ecdsa-sha2-nistp\d+|sk-ssh-ed25519@openssh\.com|sk-ecdsa-sha2-nistp256@openssh\.com) [A-Za-z0-9+/]+=*( .*)?$'

# 1. the line: a PUBLIC key, one line
if (-not $Line) { try { $Line = (Get-Clipboard -Raw) } catch { $Line = '' } }
if ($Line) { $Line = $Line.Trim() }
while (-not $Line -or $Line -notmatch $pattern) {
    if ($Line -match 'PRIVATE KEY') {
        Write-Host 'That is a PRIVATE key. Do not paste it anywhere; on the PC run setup-pc.cmd -New and use the new public line.' -ForegroundColor Red
        exit 1
    }
    Write-Host 'Paste the public key line (it starts with ssh-ed25519), then Enter:'
    $Line = (Read-Host).Trim()
}
$body = ($Line -split '\s+')[1]

# 2. the OpenSSH server
$svc = Get-Service sshd -ErrorAction SilentlyContinue
if (-not $svc) {
    Write-Host 'Installing the OpenSSH server (a minute or two)...'
    Add-WindowsCapability -Online -Name 'OpenSSH.Server~~~~0.0.1.0' | Out-Null
    $svc = Get-Service sshd -ErrorAction SilentlyContinue
    if (-not $svc) { throw 'The OpenSSH server could not be installed.' }
}
Set-Service sshd -StartupType Automatic
if ($svc.Status -ne 'Running') { Start-Service sshd }

# the firewall: port 22 in
$open = Get-NetFirewallRule -Direction Inbound -Enabled True -Action Allow -ErrorAction SilentlyContinue |
    Get-NetFirewallPortFilter -ErrorAction SilentlyContinue | Where-Object { $_.Protocol -eq 'TCP' -and $_.LocalPort -eq '22' }
if (-not $open) {
    New-NetFirewallRule -Name 'OpenSSH-Server-In-TCP-havoc9' -DisplayName 'OpenSSH Server (sshd)' -Enabled True -Direction Inbound -Protocol TCP -Action Allow -LocalPort 22 | Out-Null
    Write-Host 'Opened port 22 in the Windows firewall.'
}

# sshd reads administrators_authorized_keys for administrators only while its config says so (the default)
$sshdConfig = Join-Path $sshData 'sshd_config'
if ((Test-Path -LiteralPath $sshdConfig) -and -not (Select-String -LiteralPath $sshdConfig -Pattern '^\s*AuthorizedKeysFile\s+__PROGRAMDATA__/ssh/administrators_authorized_keys' -Quiet)) {
    Write-Host 'Warning: sshd_config has no active "Match Group administrators" block naming administrators_authorized_keys; the key may be ignored.' -ForegroundColor Yellow
}

# 3. the key, once
$had = @()
if (Test-Path -LiteralPath $file) { $had = @(Get-Content -LiteralPath $file | Where-Object { $_.Trim() -ne '' }) }
if ($had | Where-Object { ($_ -split '\s+')[1] -eq $body }) {
    Write-Host 'That key is already there.' -ForegroundColor Green
} else {
    # written whole, one key per line, so a new line never glues itself to the end of the last one
    Set-Content -Encoding ascii -LiteralPath $file -Value (@($had) + $Line)
    Write-Host 'Added the key.' -ForegroundColor Green
}

# only SYSTEM and Administrators may read it, or sshd silently ignores the file
& icacls $file /inheritance:r /grant:r 'SYSTEM:F' /grant:r '*S-1-5-32-544:F' | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'icacls could not set the file''s permissions.' }

Restart-Service sshd

Write-Host ''
Write-Host "Keys that may log in as an administrator: $file" -ForegroundColor Green
$n = 0
foreach ($k in (Get-Content -LiteralPath $file)) {
    $n++
    $parts = $k -split '\s+'
    if ($parts.Count -ge 2) { Write-Host ("  line {0}: {1} ...{2}  {3}" -f $n, $parts[0], $parts[1].Substring([Math]::Max(0, $parts[1].Length - 8)), ($parts[2..($parts.Count - 1)] -join ' ')) }
}
Write-Host ''
$hostKey = Join-Path $sshData 'ssh_host_ed25519_key.pub'
if (Test-Path -LiteralPath $hostKey) {
    Write-Host 'This server''s fingerprint (the PC asks to trust it the first time: it must be this one):'
    Write-Host ('  ' + (& ssh-keygen -lf $hostKey))
}
Write-Host ''
Write-Host 'Now, on the PC: scripts\ssh\test.cmd'
Write-Host 'Still "timed out" there? Open port 22 in the hosting provider''s own firewall panel too.'
