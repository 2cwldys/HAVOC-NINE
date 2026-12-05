@echo off
REM build.cmd -- makes the standalone H9PlayermodelMaker, a folder that runs on a PC with no Python.
REM
REM Run setup.cmd --build first. The result is dist\H9PlayermodelMaker, a few tens of MB: the program, numpy,
REM Pillow, the donor model and studiomdl. Zip that folder to hand it to someone.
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

if not exist "model\gordon.mdl" (
	echo.
	echo   model\gordon.mdl is missing, so the build would have no donor. Stopping.
	echo.
	pause
	exit /b 1
)
if not exist "bin\studiomdl.exe" (
	echo   bin\studiomdl.exe is missing: the built copy would only have the direct build.
	echo   build\build-studiomdl.cmd makes it from the Valve SDK source in reTS.
)

set "OUT=%~dp0dist"
if not "%~1"=="" set "OUT=%~1"
set "WORK=%OUT%\.build"

echo --- building into %OUT%
"%VPY%" -m PyInstaller "build\h9playermodel.spec" --noconfirm --distpath "%OUT%" --workpath "%WORK%" || goto :failed

echo.
echo --- checking the built copy actually works
REM the exe has no console, so "start /wait" is what makes the exit code reach errorlevel; its text goes to the log beside it
start "" /wait "%OUT%\H9PlayermodelMaker\H9PlayermodelMaker.exe" --selftest
set "RC=%ERRORLEVEL%"
if exist "%OUT%\H9PlayermodelMaker\h9playermodel-selftest.log" type "%OUT%\H9PlayermodelMaker\h9playermodel-selftest.log"
if not "%RC%"=="0" (
	echo.
	echo   The built copy failed its own test. Do not ship it.
	pause
	exit /b 1
)
del "%OUT%\H9PlayermodelMaker\h9playermodel-selftest.log" 2>nul

echo --- and the command line program
"%OUT%\H9PlayermodelMaker\h9pm.exe" selftest
if errorlevel 1 (
	echo.
	echo   h9pm failed its own test. Do not ship it.
	pause
	exit /b 1
)

echo.
echo   Built: %OUT%\H9PlayermodelMaker
echo   That folder is the whole program. Zip it to pass it on.
pause
exit /b 0

:failed
echo.
echo   The build failed above.
pause
exit /b 1
