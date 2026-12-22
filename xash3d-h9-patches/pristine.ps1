# pristine.ps1 -- puts xash3d-fwgs (and its four patched submodules) back to the pinned commits
# before xash.bat applies the patch chain, so the chain always applies to the tree it was cut for.
#
# Why: a build leaves the chain applied in the working tree. Forty links of the chain are edited
# again by later links, so on an already patched tree they no longer reverse-check, and when a patch
# has been edited since that build (a fold, a fix) it neither reverse-checks nor applies: xash.bat
# stopped at it (2026-12-21, engine-h9-farcull.patch). A tree reset to the pin applies every link.
#
# Nothing is lost: when a tree is not clean, its changes are first saved under -Backup\<time>\ as
# <repo>.diff (git diff --binary, which "git apply" puts back), its new files under <repo>.new\, and
# <repo>.status.txt. Only then is the tree reset (checkout and clean; ignored files such as build
# output are left alone). A submodule not at the commit the engine records is never moved: the
# script stops and says so.
#
# xash.bat runs this unless H9_SKIP_PATCH_VERIFY=1, which builds a tree edited in place as it is.
param(
	[Parameter(Mandatory = $true)] [string]$Fwgs,
	[Parameter(Mandatory = $true)] [string]$Backup
)
$ErrorActionPreference = 'Stop'
$subs = @('3rdparty/library_suffix', '3rdparty/mainui', '3rdparty/freevgui', '3rdparty/mbedtls/mbedtls')

function Invoke-Git([string]$dir, [string[]]$gitArgs) {
	$out = & git -C $dir @gitArgs
	if ($LASTEXITCODE -ne 0) { throw "git $($gitArgs -join ' ') failed in $dir" }
	return $out
}

# The repos to check, nested ones first so the engine's own reset comes last.
$repos = @()
foreach ($s in $subs) {
	$dir = Join-Path $Fwgs $s
	if (-not (Test-Path (Join-Path $dir '.git'))) { continue }
	$want = (Invoke-Git $Fwgs @('rev-parse', "HEAD:$s")) | Select-Object -First 1
	$have = (Invoke-Git $dir @('rev-parse', 'HEAD')) | Select-Object -First 1
	if ($want -ne $have) {
		Write-Host "  [ERROR] $s is at $have, but xash3d-fwgs records $want."
		Write-Host "          The chain is cut for the recorded commit. Check it out there by hand (git -C `"$dir`" checkout $want)"
		Write-Host "          once whatever is on $have is kept elsewhere; this script never moves a commit."
		exit 1
	}
	$repos += @{ Name = (Split-Path $s -Leaf); Dir = $dir; Ignore = @() }
}
$repos += @{ Name = 'engine'; Dir = $Fwgs; Ignore = @('--ignore-submodules=all') }

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$saved = $null
foreach ($r in $repos) {
	$status = Invoke-Git $r.Dir (@('status', '--porcelain', '--untracked-files=all') + $r.Ignore)
	if (-not $status) { continue }
	if ($null -eq $saved) {
		$saved = Join-Path $Backup $stamp
		New-Item -ItemType Directory -Force $saved | Out-Null
	}
	$n = @($status).Count
	$status | Set-Content -Encoding utf8 (Join-Path $saved "$($r.Name).status.txt")
	# git writes the diff itself, so its bytes (CRLF, binary) are kept exactly.
	$diffFile = Join-Path $saved "$($r.Name).diff"
	& git -C $r.Dir diff --binary @($r.Ignore) "--output=$diffFile" HEAD
	if ($LASTEXITCODE -ne 0) { throw "git diff failed in $($r.Dir)" }
	$new = Invoke-Git $r.Dir @('ls-files', '--others', '--exclude-standard')
	foreach ($f in @($new)) {
		if (-not $f) { continue }
		$dst = Join-Path (Join-Path $saved "$($r.Name).new") $f
		New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
		Copy-Item -LiteralPath (Join-Path $r.Dir $f) $dst
	}
	Invoke-Git $r.Dir @('checkout', '-q', '--', '.') | Out-Null
	Invoke-Git $r.Dir @('clean', '-fdq') | Out-Null
	$left = Invoke-Git $r.Dir (@('status', '--porcelain', '--untracked-files=all') + $r.Ignore)
	if ($left) { Write-Host "  [ERROR] $($r.Name) is still not clean after the reset:"; $left | ForEach-Object { Write-Host "    $_" }; exit 1 }
	Write-Host "  reset     $($r.Name): $n changed or new file(s) from an earlier build, saved in $saved"
}
if ($null -eq $saved) { Write-Host "  pristine  xash3d-fwgs and its submodules are at the pinned commits" }
exit 0
