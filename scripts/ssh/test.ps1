# test.ps1 -- tries the havoc9-vps shortcut that setup-pc wrote (docs\ADD_AN_SSH_KEY.txt)
#
# It must print ok without asking for a password. The first time ssh asks to trust the VPS: compare the fingerprint it shows with the one
# vps\add-key printed on the VPS, and answer yes only if they are the same.

$alias = 'havoc9-vps'
if (-not (Get-Command ssh -ErrorAction SilentlyContinue)) { Write-Host 'ssh is not on the PATH.' -ForegroundColor Red; exit 1 }

Write-Host "Trying: ssh $alias ..."
& ssh -o BatchMode=no -o ConnectTimeout=15 $alias 'echo ok'
if ($LASTEXITCODE -eq 0) {
    Write-Host ''
    Write-Host 'It works: this PC logs in to the VPS with its key.' -ForegroundColor Green
    exit 0
}

Write-Host ''
Write-Host 'It did not work. What the message means:' -ForegroundColor Red
Write-Host '  "timed out" / "Connection refused"   port 22 is closed: the hosting panel''s firewall, or sshd is not running (run add-key again)'
Write-Host '  "Permission denied (publickey)"      the VPS does not have this key yet: run setup-pc, then add-key on the VPS again'
Write-Host '  "Could not resolve hostname"          the address is wrong: setup-pc.cmd -Address <the right one>'
Write-Host '  "UNPROTECTED PRIVATE KEY FILE"        run setup-pc again (it locks the key)'
exit 1
