@echo off
REM status.cmd -- says what is installed, what runs and what is read.
call "%~dp0run.cmd" status %*
set "RC=%errorlevel%"
if not defined H9_NOPAUSE pause
exit /b %RC%
