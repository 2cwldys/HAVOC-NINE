@echo off
REM build.cmd -- makes the standalone H9ModelGenerator, a folder that runs on a PC with no Python.
REM
REM Run setup.cmd first (the base is enough). The result is dist\H9ModelGenerator: h9modelgen.exe (a console program),
REM numpy, Pillow, the H9 BMP Generator's core and SMAK's code. Node.js must be installed on the PC that runs it (it writes
REM the .mdl through SMAK).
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
	echo   No .venv here. Run setup.cmd first.
	echo.
	pause
	exit /b 1
)

"%VPY%" -c "import PyInstaller" 2>nul
if errorlevel 1 (
	echo   PyInstaller is missing. Installing it now...
	"%VPY%" -m pip install --quiet --no-cache-dir pyinstaller || goto :failed
)

set "OUT=%~dp0dist"
if not "%~1"=="" set "OUT=%~1"
set "WORK=%OUT%\.build"

echo --- building into %OUT%
"%VPY%" -m PyInstaller "build\h9modelgen.spec" --noconfirm --distpath "%OUT%" --workpath "%WORK%" || goto :failed
rd /s /q "%WORK%" 2>nul

echo.
echo --- the model folder (what setup fetched) beside the program
for %%D in (blender base) do (
	if exist "%~dp0model\%%D" (
		robocopy "%~dp0model\%%D" "%OUT%\H9ModelGenerator\model\%%D" /E /NFL /NDL /NJH /NJS /NP >nul
		echo   model\%%D copied
	) else (
		echo   model\%%D not there: run setup.cmd --with-blender first, or h9modelgen.exe --fetch-blender / --fetch-base later
	)
)

echo.
echo --- checking the built copy actually works
"%OUT%\H9ModelGenerator\h9modelgen.exe" --check
set "TS=%~dp0..\..\H9XASH\ts"
if exist "%TS%\models\player.mdl" (
	"%OUT%\H9ModelGenerator\h9modelgen.exe" --selftest --game "%TS%"
) else (
	"%OUT%\H9ModelGenerator\h9modelgen.exe" --selftest
)
if errorlevel 1 (
	echo.
	echo   The built copy failed its own test. Do not ship it.
	pause
	exit /b 1
)

echo.
echo   Built: %OUT%\H9ModelGenerator
echo   That folder is the whole program. Zip it to pass it on.
pause
exit /b 0

:failed
echo.
echo   The build failed above.
pause
exit /b 1
