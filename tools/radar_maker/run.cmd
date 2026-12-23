@echo off
REM run.cmd -- starts H9 Radar Maker from this folder, using the .venv setup.cmd made.
REM   run.cmd                    the window
REM   run.cmd <maps>             the window, with those maps loaded (drop maps on run.cmd)
setlocal
cd /d "%~dp0"
if not exist ".venv\Scripts\python.exe" (
	echo   No .venv here. Run setup.cmd first.
	pause
	exit /b 1
)
start "" ".venv\Scripts\pythonw.exe" h9radar.py %*
