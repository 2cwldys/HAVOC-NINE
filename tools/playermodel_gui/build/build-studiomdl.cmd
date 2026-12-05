@echo off
REM build-studiomdl.cmd -- compiles bin\studiomdl.exe from the Valve Half-Life SDK source kept in reTS\utils\studiomdl.
REM
REM Path B of the playermodel maker runs this tool. The source is unmodified; it is only compiled with
REM Visual Studio's C++ tools (any 2019 or newer) as a 32 bit static program, so the exe needs no runtime DLLs.
REM Needs the "Desktop development with C++" workload. Run it from anywhere.
REM
REM   build-studiomdl.cmd            build into ..\bin\studiomdl.exe
setlocal
set "HERE=%~dp0"
set "RT=%HERE%..\..\..\reTS"
set "SRC=%RT%\utils\studiomdl"
set "OUT=%HERE%..\bin"

if not exist "%SRC%\studiomdl.cpp" (
	echo   %SRC%\studiomdl.cpp is missing. This script is meant to run from the git copy of the repository.
	exit /b 1
)

set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSW%" (
	echo   Visual Studio is not installed ^(vswhere.exe not found^). Install the C++ build tools.
	exit /b 1
)
set "VSDIR="
for /f "usebackq delims=" %%i in (`"%VSW%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR (
	echo   No Visual Studio with the C++ tools was found.
	exit /b 1
)

set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
call "%VSDIR%\Common7\Tools\VsDevCmd.bat" -arch=x86 -host_arch=x64 >nul || exit /b 1

if not exist "%OUT%" mkdir "%OUT%"
set "WORK=%TEMP%\h9-studiomdl-build"
if not exist "%WORK%" mkdir "%WORK%"
pushd "%WORK%"
cl /nologo /O2 /EHsc /std:c++17 /MT /w /D_CRT_SECURE_NO_WARNINGS /DWIN32 ^
	/I"%SRC%\..\common" /I"%RT%\public" /I"%RT%" /I"%SRC%" /I"%RT%\common" /I"%RT%\engine" /I"%RT%\dlls" ^
	"%SRC%\studiomdl.cpp" "%SRC%\write.cpp" "%SRC%\tristrip.cpp" "%SRC%\bmpread.cpp" ^
	"%SRC%\..\common\cmdlib.cpp" "%SRC%\..\common\mathlib.cpp" "%SRC%\..\common\scriplib.cpp" "%SRC%\..\common\lbmlib.cpp" ^
	/Fe:"%OUT%\studiomdl.exe" /link /SUBSYSTEM:CONSOLE || (popd & exit /b 1)
popd
echo   Built %OUT%\studiomdl.exe
exit /b 0
