@echo off
REM publish_a_mod.bat -- put your maps, models and sounds into HAVOC 9's Browse Content. Double-click it, or drop your
REM mod's folder on it. It asks a few questions and does the rest (publish_a_mod.ps1, README.txt).
setlocal
if "%~1"=="" (
    powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0publish_a_mod.ps1"
) else (
    powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0publish_a_mod.ps1" -Folder "%~f1"
)
echo.
pause
endlocal
