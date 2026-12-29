@echo off
REM remove.cmd -- stops the helper and takes out what install made (your settings and backups stay).
call "%~dp0run.cmd" remove %*
set "RC=%errorlevel%"
if not defined H9_NOPAUSE pause
exit /b %RC%
