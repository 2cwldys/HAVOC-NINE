@echo off
REM build.cmd -- makes the standalone H9BmpGenerator, a folder that runs on a PC with no Python.
REM
REM Run setup.cmd --build first. The result is dist\H9BmpGenerator: H9BmpGenerator.exe (the window) and h9bmpgen.exe (the
REM command line, a console program), numpy and Pillow. Zip that folder to hand it to someone.
REM
REM   build.cmd              build into dist\
REM   build.cmd <folder>     build somewhere else (D:\temp say, to keep it off a full C:)
REM
REM Onedir on purpose: it starts at once and leaves nothing in a temp folder.
setlocal
cd /d "%~dp0"

set "VPY=%~dp0.venv\Scripts\python.exe"
if not exist "%VPY%" (
	echo.
	echo   No .venv here. Run setup.cmd --build first.
	echo.
	pause
	exit /b 1
)

"%VPY%" -c "import PyInstaller" 2>nul
if errorlevel 1 (
	echo   PyInstaller is missing. Installing it now...
	"%VPY%" -m pip install --quiet pyinstaller || goto :failed
)

set "OUT=%~dp0dist"
if not "%~1"=="" set "OUT=%~1"
set "WORK=%OUT%\.build"

echo --- building into %OUT%
"%VPY%" -m PyInstaller "build\h9bmpgen.spec" --noconfirm --distpath "%OUT%" --workpath "%WORK%" || goto :failed

echo.
echo --- checking the built copy actually works
"%OUT%\H9BmpGenerator\h9bmpgen.exe" --selftest
if errorlevel 1 (
	echo.
	echo   The built copy failed its own test. Do not ship it.
	pause
	exit /b 1
)

echo.
echo   Built: %OUT%\H9BmpGenerator
echo   That folder is the whole program. Zip it to pass it on.
pause
exit /b 0

:failed
echo.
echo   The build failed above.
pause
exit /b 1
