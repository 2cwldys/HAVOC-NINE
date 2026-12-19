@echo off
rem HAVOC 9 radar maker: drop one or more maps (.bsp or .map) on this file, or run
rem   radar.bat <map.bsp ^| map.map> [options]          (radar.bat --help lists the options)
rem It writes <map>.spr, <map>.txt and <map>_overview.png beside each map. README.txt says the rest.
setlocal
where node >nul 2>nul
if errorlevel 1 (
  echo The radar maker needs Node.js 18 or later ^(https://nodejs.org^), and nothing else.
  pause
  exit /b 1
)
node "%~dp0h9radar.mjs" %*
set RC=%ERRORLEVEL%
rem dropped on, or opened from Explorer: keep the window open to read the result
echo %CMDCMDLINE% | find /i "%~nx0" >nul && pause
exit /b %RC%
