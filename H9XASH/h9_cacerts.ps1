# h9_cacerts.ps1 -- gives the game's two certificate lists the certificates this PC trusts.
#
# The game checks havoc9.org's certificate against lists of its own, not against Windows':
#   ts\addons\amxmodx\data\amxx_easy_http_cacert.pem   the game server's web module (h9_presence, ts_advertise)
#   valve\cacert.pem                                   the engine (the server browser's green or red chain, the
#                                                      link, pictures): a loose file here is read before the
#                                                      cacert.pem inside valve\extras.pk3
#   valve\cacert-extra.pem                             tracked intermediates a server leaves out of its handshake,
#                                                      added to both lists (mbedTLS does not fetch a missing one)
#   ts\addons\amxmodx\data\cacert_mozilla.pem        tracked and only read here: Mozilla's list (curl.se), what both start as
# The two lists are made here, on this PC, and are not in version control: a file with one PC's own certificates in it
# must not reach anybody else's. A list that is not there yet is made. An antivirus that scans HTTPS (Avast, AVG, Kaspersky, ESET, Bitdefender
# and others) puts its own certificate in front of every site, and only Windows knows it: without this step the
# game cannot reach havoc9.org on such a PC. h9xash.bat and h9xash_server.bat run it on every launch, so each list
# is Mozilla's plus the certificates in Windows' trusted root stores right now. This is the trust a browser on this
# PC gives.
#
# A LIST IS NEVER SHORTENED. Every certificate a list already holds stays in it, whether or not this PC still trusts
# it; this PC's roots and the intermediates in cacert-extra.pem are only ever added. A missing root is a TLS handshake
# that used to work and now blocks -- which presents as the game freezing during plugin init with nothing in the
# console.
#
# Without cacert_mozilla.pem (or with one that holds no certificate) nothing is written: the lists stay as they are, and
# this says so. If anything else fails, a list that is there stays as it is, one that is missing becomes Mozilla's alone,
# and the game starts anyway.

$ErrorActionPreference = 'Stop'
$Marker = '# ---- H9: the certificates this PC trusts (h9_cacerts.ps1, on every launch) ----'
$certRx = '-----BEGIN CERTIFICATE-----([\s\S]+?)-----END CERTIFICATE-----'
$ascii = New-Object System.Text.ASCIIEncoding
$root = $PSScriptRoot
$data = Join-Path $root 'ts\addons\amxmodx\data'
$mozilla = Join-Path $data 'cacert_mozilla.pem'
$amxx = Join-Path $data 'amxx_easy_http_cacert.pem'
$engine = Join-Path $root 'valve\cacert.pem'
if (-not (Test-Path -LiteralPath $data)) { exit 0 }
$base = ''
try {
    if (-not (Test-Path -LiteralPath $mozilla)) { throw 'ts\addons\amxmodx\data\cacert_mozilla.pem is missing' }
    $base = [IO.File]::ReadAllText($mozilla) -replace "`r", ''
    if (-not [regex]::IsMatch($base, $certRx)) { $base = ''; throw 'ts\addons\amxmodx\data\cacert_mozilla.pem holds no certificate' }
    # as it is written below (the names in the comments can hold other letters), or it would look changed on every launch
    $base = $ascii.GetString($ascii.GetBytes($base.TrimEnd() + "`n"))

    # Windows' trusted roots (the machine's and this user's), each once, in force today, and not on Windows' own
    # list of distrusted certificates
    $now = Get-Date
    $bad = @{}
    foreach ($s in 'Cert:\LocalMachine\Disallowed', 'Cert:\CurrentUser\Disallowed') {
        foreach ($c in @(Get-ChildItem -LiteralPath $s -ErrorAction SilentlyContinue)) { $bad[$c.Thumbprint] = $true }
    }
    $seen = @{}
    $pem = New-Object System.Text.StringBuilder
    [void]$pem.Append("`n$Marker`n")
    foreach ($s in 'Cert:\LocalMachine\Root', 'Cert:\CurrentUser\Root') {
        foreach ($c in @(Get-ChildItem -LiteralPath $s -ErrorAction SilentlyContinue)) {
            if ($seen.ContainsKey($c.Thumbprint) -or $bad.ContainsKey($c.Thumbprint)) { continue }
            if ($c.NotAfter -lt $now -or $c.NotBefore -gt $now) { continue }
            $seen[$c.Thumbprint] = $true
            $b64 = [Convert]::ToBase64String($c.RawData)
            [void]$pem.Append("-----BEGIN CERTIFICATE-----`n")
            for ($i = 0; $i -lt $b64.Length; $i += 64) { [void]$pem.Append($b64.Substring($i, [Math]::Min(64, $b64.Length - $i)) + "`n") }
            [void]$pem.Append("-----END CERTIFICATE-----`n")
        }
    }

    # Intermediates a server leaves out of its handshake. A browser fetches a missing one itself (AIA chasing);
    # the engine's mbedTLS does not, so a site that sends only its own certificate is refused unless its issuer is
    # in the list. valve\cacert-extra.pem is tracked and shipped, and each certificate in it goes into both lists.
    $extras = @()
    $extraFile = Join-Path $root 'valve\cacert-extra.pem'
    if (Test-Path -LiteralPath $extraFile) {
        $found = [regex]::Matches([IO.File]::ReadAllText($extraFile), '-----BEGIN CERTIFICATE-----[\s\S]+?-----END CERTIFICATE-----')
        foreach ($m in $found) { $extras += (($m.Value -replace "`r", '').Trim() + "`n") }
    }
    foreach ($e in $extras) { [void]$pem.Append($e) }
    $full = $base + $pem.ToString()

    # written only when it changed, through a temporary file, so a game that is starting never reads half a list
    $inFull = @{}
    foreach ($m in [regex]::Matches($full, $certRx)) { $inFull[($m.Groups[1].Value -replace '\s', '')] = $true }
    foreach ($out in $amxx, $engine) {
        if (-not (Test-Path -LiteralPath (Split-Path -Parent $out))) { continue }
        $write = $full
        if (Test-Path -LiteralPath $out) {
            $have = [IO.File]::ReadAllText($out)
            if ($have -ceq $full) { continue }
            # Never shorten a list. What this PC trusts today is not the authority on what the game needs: the
            # symptom of a dropped root is a blocked handshake that looks like a freeze rather than a certificate
            # error. Each certificate the file holds
            # that the new list lacks is carried over at its end, once.
            $keep = New-Object System.Text.StringBuilder
            $kept = @{}
            foreach ($m in [regex]::Matches($have, $certRx)) {
                $key = $m.Groups[1].Value -replace '\s', ''
                if ($inFull.ContainsKey($key) -or $kept.ContainsKey($key)) { continue }
                $kept[$key] = $true
                [void]$keep.Append((($m.Value -replace "`r", '').Trim()) + "`n")
            }
            $write = $full + $keep.ToString()
            if ($have -ceq $write) { continue }
        }
        $tmp = "$out.h9new"
        [IO.File]::WriteAllText($tmp, $write, $ascii)
        Move-Item -LiteralPath $tmp -Destination $out -Force
    }
} catch {
    Write-Host "[h9_cacerts] the certificate lists were left as they are: $($_.Exception.Message)"
    if ($base) {
        foreach ($out in $amxx, $engine) {
            if ((Test-Path -LiteralPath $out) -or -not (Test-Path -LiteralPath (Split-Path -Parent $out))) { continue }
            try { [IO.File]::WriteAllText($out, $base, $ascii); Write-Host "[h9_cacerts] $out was missing: it is Mozilla's list alone for now" } catch { Write-Host "[h9_cacerts] $out could not be written: $($_.Exception.Message)" }
        }
    }
}
exit 0
