@echo off
REM build.cmd -- makes the standalone H9 Radar Maker, a folder that runs on a PC with no Python.
REM
REM Run setup.cmd --build first. The result is dist\H9RadarMaker: H9RadarMaker.exe (the window: drop maps on it) and h9radar.exe
REM (the command line, a console program), numpy and Pillow. Zip that folder to hand it to someone.
REM
REM   build.cmd              build into dist\
REM   build.cmd <folder>     build somewhere else (D:\temp say, to keep it off a full C:)
REM
REM Onedir on purpose, as the other tools: it starts at once and leaves nothing in a temp folder.
setlocal
cd /d "%~dp0"

set "VPY=%~dp0.venv\Scripts\python.exe"
if not exist "%VPY%" (
	echo.
	echo   No .venv here. Run setup.cmd --build first.
	echo.
	if not defined H9_NO_PAUSE pause
	exit /b 1
)

"%VPY%" -c "import PyInstaller" 2>nul
if errorlevel 1 (
	echo   PyInstaller is missing. Installing it now...
	"%VPY%" -m pip install --quiet pyinstaller || goto :failed
)

echo --- the tests first
"%VPY%" test_radar.py || goto :failed

set "OUT=%~dp0dist"
if not "%~1"=="" set "OUT=%~1"
set "WORK=%OUT%\.build"

echo --- building into %OUT%
"%VPY%" -m PyInstaller "build\h9radar.spec" --noconfirm --distpath "%OUT%" --workpath "%WORK%" || goto :failed

echo.
echo --- checking the built copy actually works
"%OUT%\H9RadarMaker\h9radar.exe" --selftest
if errorlevel 1 (
	echo.
	echo   The built copy failed its own test. Do not ship it.
	if not defined H9_NO_PAUSE pause
	exit /b 1
)

echo.
echo   Built: %OUT%\H9RadarMaker
echo   Drop a .bsp or .map on H9RadarMaker.exe there. That folder is the whole program: zip it to pass it on.
if not defined H9_NO_PAUSE pause
exit /b 0

:failed
echo.
echo   The build failed above.
if not defined H9_NO_PAUSE pause
exit /b 1
