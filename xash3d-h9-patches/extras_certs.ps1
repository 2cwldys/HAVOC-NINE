# extras_certs.ps1 -- puts H9's list of certificates (ts\addons\amxmodx\data\cacert_mozilla.pem, Mozilla's by way of curl.se)
# into the extras.pk3 that was just built, before xash.bat copies it into H9XASH.
#
# Why: the engine's xash-extras submodule has an older cacert.pem. The one that ships was put into H9XASH\valve\extras.pk3 by
# hand on 2026-11-15, and every full build since would have brought the old list back (seen 2027-01-01).
param(
	[Parameter(Mandatory = $true)] [string]$Pk3,
	[Parameter(Mandatory = $true)] [string]$Certs
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$new = [IO.File]::ReadAllBytes($Certs)
if ([Text.Encoding]::ASCII.GetString($new) -notmatch '-----BEGIN CERTIFICATE-----') { throw "$Certs holds no certificate" }
$zip = [IO.Compression.ZipFile]::Open($Pk3, 'Update')
try {
	$old = $zip.GetEntry('cacert.pem')
	if ($null -eq $old) { throw "$Pk3 has no cacert.pem" }
	$old.Delete()
	$entry = $zip.CreateEntry('cacert.pem', 'Optimal')
	$entry.LastWriteTime = [DateTimeOffset](Get-Item -LiteralPath $Certs).LastWriteTime
	$out = $entry.Open()
	try { $out.Write($new, 0, $new.Length) } finally { $out.Dispose() }
} finally { $zip.Dispose() }
Write-Host "  extras.pk3: cacert.pem is $([IO.Path]::GetFileName($Certs)), $($new.Length) bytes"
