@echo off
REM start.cmd -- runs the model server and the page in the background, on this computer only.
call "%~dp0run.cmd" start %*
set "RC=%errorlevel%"
if not defined H9_NOPAUSE pause
exit /b %RC%
