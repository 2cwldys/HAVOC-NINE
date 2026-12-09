@echo off
REM central_debug.bat -- opens central_debug, the window for HAVOC 9's central ARP database (README.txt).
REM Arguments go through: central_debug.bat --local C:\havoc9\data\h9web\h9web.db   or   --remote https://havoc9.org --user NAME
setlocal
cd /d "%~dp0"
where pyw >nul 2>nul
if not errorlevel 1 (
	start "" pyw -3 "%~dp0central_debug.py" %*
	exit /b 0
)
where pythonw >nul 2>nul
if not errorlevel 1 (
	start "" pythonw "%~dp0central_debug.py" %*
	exit /b 0
)
echo   Python 3 was not found (pyw or pythonw on PATH). Install it from python.org: it comes with Tk.
pause
exit /b 1
