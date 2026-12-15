@echo off
rem On the Windows VPS: right-click, Run as administrator. Lets the key that setup-pc copied log in. README.txt
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0add-key.ps1" %*
pause
