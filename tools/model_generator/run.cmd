@echo off
REM run.cmd -- runs H9 Model Generator's command line from this folder, using the .venv setup.cmd made.
REM   run.cmd make turnaround.png --out D:\models --name hero
REM   run.cmd --selftest
setlocal
cd /d "%~dp0"
if not exist ".venv\Scripts\python.exe" (
	echo   No .venv here. Run setup.cmd first.
	exit /b 1
)
".venv\Scripts\python.exe" h9modelgen.py %*
exit /b %ERRORLEVEL%
