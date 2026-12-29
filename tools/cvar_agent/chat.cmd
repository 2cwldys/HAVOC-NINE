@echo off
REM chat.cmd -- talk to the helper in this window.
call "%~dp0run.cmd" chat %*
exit /b %errorlevel%
