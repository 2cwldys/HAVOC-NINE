# get-llvm.ps1 -- the LLVM that msscript's build needs (clang-cl), fetched and unpacked once.
#
#   pwsh -NoProfile -File tools\get-llvm.ps1 [-Version 23.1.7] [-Dest <folder>] [-Full]
#
# msscript\build.mjs runs this by itself when it finds no LLVM (LLVM_BIN, C:\Program Files\LLVM\bin, then the folders below), so a
# fresh machine needs nothing done by hand. It downloads LLVM's own release for 64-bit Windows from GitHub
# (llvm/llvm-project, clang+llvm-<version>-x86_64-pc-windows-msvc.tar.xz, about 270 MB once) and keeps only what the build uses:
# bin\clang.exe with clang-cl.exe beside it (a copy, as LLVM's installer makes it) and lib\clang\<major>\include. No lld-link.exe:
# without it the build links with Visual Studio's link.exe, as it always has here. -Full keeps the whole release instead (and its
# lld-link.exe, which the build then uses).
#
# Where: -Dest, else D:\temp\llvm when that drive has a temp folder (this machine's C: is nearly full), else
# %LOCALAPPDATA%\h9-llvm. The release goes into <Dest>\<major>; the build looks in <Dest>\*\bin. The download is checked against
# the SHA-256 GitHub lists for the asset, and is removed once unpacked. Nothing is installed system-wide and nothing in the
# registry or PATH changes.
param([string]$Version = '23.1.7', [string]$Dest = '', [switch]$Full)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

if (-not $Dest) {
  $Dest = if (Test-Path 'D:\temp') { 'D:\temp\llvm' } else { Join-Path $env:LOCALAPPDATA 'h9-llvm' }
}
$major = $Version.Split('.')[0]
$root = Join-Path $Dest $major
$bin = Join-Path $root 'bin'
if (Test-Path (Join-Path $bin 'clang-cl.exe')) {
  Write-Output "LLVM $major is already in $root"
  exit 0
}

$asset = "clang+llvm-$Version-x86_64-pc-windows-msvc.tar.xz"
$api = "https://api.github.com/repos/llvm/llvm-project/releases/tags/llvmorg-$Version"
$headers = @{ 'User-Agent' = 'h9-get-llvm'; 'Accept' = 'application/vnd.github+json' }
Write-Output "Looking up LLVM $Version on GitHub"
$rel = Invoke-RestMethod -Uri $api -Headers $headers
$a = $rel.assets | Where-Object { $_.name -eq $asset } | Select-Object -First 1
if (-not $a) { throw "LLVM $Version has no asset $asset" }

$dl = Join-Path $Dest 'dl'
New-Item -ItemType Directory -Force -Path $dl | Out-Null
$file = Join-Path $dl $asset
Write-Output ("Downloading {0} ({1:N0} MB)" -f $asset, ($a.size / 1MB))
Invoke-WebRequest -Uri $a.browser_download_url -OutFile $file -Headers @{ 'User-Agent' = 'h9-get-llvm' }

if ($a.PSObject.Properties.Name -contains 'digest' -and $a.digest -match '^sha256:([0-9a-f]{64})$') {
  $want = $Matches[1]
  $have = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLower()
  if ($have -ne $want) { Remove-Item -LiteralPath $file -Force; throw "the download's SHA-256 is $have, GitHub lists $want" }
  Write-Output 'SHA-256 matches GitHub''s'
} else {
  Write-Output 'GitHub lists no SHA-256 for this asset: not checked'
}

$top = "clang+llvm-$Version-x86_64-pc-windows-msvc"
$unpack = Join-Path $dl 'unpack'
if (Test-Path $unpack) { Remove-Item -LiteralPath $unpack -Recurse -Force }
New-Item -ItemType Directory -Force -Path $unpack | Out-Null
# Windows' own tar (bsdtar) reads .tar.xz
$tar = Join-Path $env:SystemRoot 'System32\tar.exe'
if (-not (Test-Path $tar)) { $tar = 'tar' }
if ($Full) {
  & $tar -xf $file -C $unpack
} else {
  & $tar -xf $file -C $unpack "$top/bin/clang.exe" "$top/lib/clang"
}
if ($LASTEXITCODE) { throw "tar could not unpack $asset" }

New-Item -ItemType Directory -Force -Path $root | Out-Null
Get-ChildItem -LiteralPath (Join-Path $unpack $top) | ForEach-Object { Move-Item -LiteralPath $_.FullName -Destination $root -Force }
if (-not (Test-Path (Join-Path $bin 'clang-cl.exe'))) { Copy-Item -LiteralPath (Join-Path $bin 'clang.exe') -Destination (Join-Path $bin 'clang-cl.exe') -Force }
Remove-Item -LiteralPath $unpack -Recurse -Force
Remove-Item -LiteralPath $file -Force

if (-not (Test-Path (Join-Path $bin 'clang-cl.exe'))) { throw "clang-cl.exe is not in $bin after unpacking" }
Write-Output "LLVM $Version is in $root"
