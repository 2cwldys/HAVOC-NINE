@echo off
REM build.cmd -- makes the standalone H9WeaponModelMaker, a folder that runs on a PC with no Python.
REM
REM Run setup.cmd --build first. The result is dist\H9WeaponModelMaker, a few tens of MB: the program, numpy,
REM Pillow, and the donor models. Zip that folder to hand it to someone.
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

if not exist "model\v_mk23.mdl" (
	echo.
	echo   model\v_mk23.mdl is missing, so the build would have no donors. Stopping.
	echo.
	pause
	exit /b 1
)

set "OUT=%~dp0dist"
if not "%~1"=="" set "OUT=%~1"
set "WORK=%OUT%\.build"

echo --- building into %OUT%
"%VPY%" -m PyInstaller "build\h9weaponmodel.spec" --noconfirm --distpath "%OUT%" --workpath "%WORK%" || goto :failed

echo.
echo --- checking the built copy actually works
REM the exe has no console, so "start /wait" is what makes the exit code reach errorlevel; its text goes to the log beside it
start "" /wait "%OUT%\H9WeaponModelMaker\H9WeaponModelMaker.exe" --selftest
set "RC=%ERRORLEVEL%"
if exist "%OUT%\H9WeaponModelMaker\h9weaponmodel-selftest.log" type "%OUT%\H9WeaponModelMaker\h9weaponmodel-selftest.log"
if not "%RC%"=="0" (
	echo.
	echo   The built copy failed its own test. Do not ship it.
	pause
	exit /b 1
)
del "%OUT%\H9WeaponModelMaker\h9weaponmodel-selftest.log" 2>nul

echo --- and the command line program
"%OUT%\H9WeaponModelMaker\h9wm.exe" selftest
if errorlevel 1 (
	echo.
	echo   h9wm failed its own test. Do not ship it.
	pause
	exit /b 1
)

echo.
echo   Built: %OUT%\H9WeaponModelMaker
echo   That folder is the whole program. Zip it to pass it on.
pause
exit /b 0

:failed
echo.
echo   The build failed above.
pause
exit /b 1
