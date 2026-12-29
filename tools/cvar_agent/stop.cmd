@echo off
REM stop.cmd -- ends what start began, and nothing else.
call "%~dp0run.cmd" stop %*
set "RC=%errorlevel%"
if not defined H9_NOPAUSE pause
exit /b %RC%
