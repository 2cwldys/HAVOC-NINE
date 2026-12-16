@echo off
REM build.cmd -- makes dist\xash_bspviewer.exe (README.txt). Needs Node 25.5 or later.
setlocal
cd /d "%~dp0"
node build.mjs
if errorlevel 1 (
	echo.
	echo   The build failed: see above.
)
pause
