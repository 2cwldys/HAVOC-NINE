# Build EntMod + HookMod as 32-bit Linux Metamod plugins (.so) ON WINDOWS, with Zig's C++ compiler, for a machine
# without WSL. build-linux.sh (g++ -m32 on Linux) does the same on Linux. Run in PowerShell:
#     powershell -ExecutionPolicy Bypass -File EntMod4\src\build-linux-cross.ps1 -Zig <folder>\zig.exe
# Zig without an installation:  python -m pip install --target C:\zig ziglang==0.13.0   -> C:\zig\ziglang\zig.exe
# Output: EntMod4\dist\{EntMod_i386.so, HookMod_i386.so}; glibc 2.17 or newer, the C++ library inside the file.
param([Parameter(Mandatory = $true)][string]$Zig)

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$dist = Join-Path $here "..\dist"
$flags = '-target x86-linux-gnu.2.17 -O2 -fPIC -fno-sanitize=undefined -fno-stack-protector -mstackrealign -Dlinux -D__linux__ -D__USE_GNU -std=gnu++11 -Wno-write-strings -w -shared -s'.Split(' ')
$inc = @('-I.') + ('common', 'dlls', 'engine', 'game_shared', 'pm_shared', 'public' | ForEach-Object { "-Iinclude/hlsdk/$_" }) + '-Iinclude/metamod'
foreach ($p in 'EntMod4', 'HookMod') {
	$out = if ($p -eq 'EntMod4') { 'EntMod_i386.so' } else { 'HookMod_i386.so' }
	Push-Location (Join-Path $here $p)
	$src = @(Get-ChildItem *.cpp | Where-Object Name -ne 'h9_hooks_null.cpp' | ForEach-Object Name)
	if ($p -eq 'EntMod4') { $src += @(Get-ChildItem ..\h9\*.cpp | ForEach-Object { "../h9/$($_.Name)" }); $inc2 = $inc + '-I../h9' } else { $inc2 = $inc }
	& $Zig c++ @flags @inc2 @src -ldl -o (Join-Path $dist $out)
	$code = $LASTEXITCODE
	Pop-Location
	if ($code -ne 0) { throw "zig failed for $p (exit $code)." }
}
Get-ChildItem (Join-Path $dist "*.so") | Format-Table Name, Length, LastWriteTime -AutoSize
