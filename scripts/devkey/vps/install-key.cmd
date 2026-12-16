@echo off
rem The site's half of the developer key, on a Windows VPS: right-click, Run as administrator. README.txt
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install-key.ps1" %*
pause
