@echo off
REM h9dialog.cmd -- H9 Dialog Maker on the console (CLI.txt). Needs Python 3.10 or newer, no packages.
setlocal
set "PY=python"
where py >nul 2>nul && set "PY=py -3"
%PY% "%~dp0h9dialog.py" %*
