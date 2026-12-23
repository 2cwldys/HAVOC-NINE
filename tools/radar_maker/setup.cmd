@echo off
REM setup.cmd -- installs what H9 Radar Maker needs (numpy and Pillow), into a virtual environment beside this script.
REM
REM Nothing goes into your system Python and nothing needs administrator rights. Run it once, then run.cmd to start the
REM program from source or build.cmd to make the standalone dist\H9RadarMaker.
REM
REM   setup.cmd            install into .venv beside this script
REM   setup.cmd --build    install the build tool (PyInstaller) too
REM
REM Needs Python 3.10 or newer from python.org or the Microsoft Store.
setlocal
cd /d "%~dp0"

set "PY="
where py >nul 2>nul && set "PY=py -3"
if not defined PY (where python >nul 2>nul && set "PY=python")
if not defined PY (
	echo.
	echo   No Python found. Install Python 3.10 or newer from https://www.python.org/downloads/
	echo   and tick "Add python.exe to PATH" in the installer.
	echo.
	pause
	exit /b 1
)

echo --- making the virtual environment in .venv
%PY% -m venv .venv || goto :failed
set "VPY=%~dp0.venv\Scripts\python.exe"

echo --- pip
"%VPY%" -m pip install --quiet --upgrade pip || goto :failed

echo --- numpy and Pillow
"%VPY%" -m pip install --quiet -r requirements.txt || goto :failed

if /i "%~1"=="--build" (
	echo --- PyInstaller, for build.cmd
	"%VPY%" -m pip install --quiet pyinstaller || goto :failed
)

echo.
echo --- what it ended up with
"%VPY%" h9radar.py --check
echo.
echo   Done. run.cmd starts it; build.cmd makes the standalone dist\H9RadarMaker.
if not defined H9_NO_PAUSE pause
exit /b 0

:failed
echo.
echo   Something failed above. Nothing outside this folder was changed.
if not defined H9_NO_PAUSE pause
exit /b 1
