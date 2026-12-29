@echo off
REM install.cmd -- downloads the model server and the model into this folder, after asking.
call "%~dp0run.cmd" install %*
set "RC=%errorlevel%"
if not defined H9_NOPAUSE pause
exit /b %RC%
