@echo off
REM run.cmd -- runs the cvar helper with Python 3.9 or newer, e.g.: run.cmd search fall damage
setlocal
set "PY="
where py >nul 2>nul && set "PY=py -3"
if not defined PY (where python >nul 2>nul && set "PY=python")
if not defined PY (
	echo   No Python found. Install Python 3.9 or newer from https://www.python.org/downloads/
	exit /b 1
)
%PY% -B "%~dp0cvar_agent.py" %*
exit /b %errorlevel%
