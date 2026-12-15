@echo off
rem This PC's SSH key for the VPS, in the repo's keys folder, and the havoc9-vps shortcut. README.txt
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup-pc.ps1" %*
pause
