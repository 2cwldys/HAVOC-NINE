@echo off
rem Your PC's half of the developer key; its line goes on the clipboard. make-key.cmd -New makes a new key. README.txt
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0make-key.ps1" %*
pause
