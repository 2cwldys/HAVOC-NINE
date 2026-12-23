@echo off
REM ---------------------------------------------------------------------------
REM  clear_mods.bat -- the game does not open any more, and a mod may be why?
REM
REM  Run from this folder (H9XASH\), with the game closed. It lists your mods and
REM  turns them all off, or deletes them; those you put in by hand only when you say
REM  so. It touches ts_mods\ and nothing else (h9_clear_mods.ps1). When the game does
REM  open, Browse Content, Installed does the same.
REM ---------------------------------------------------------------------------
setlocal
cd /d "%~dp0"

powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0h9_clear_mods.ps1"

echo.
pause
endlocal
