@echo off
rem Tries the havoc9-vps shortcut: it must print ok without asking for a password. README.txt
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0test.ps1" %*
pause
