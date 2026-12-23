@echo off
REM setup.cmd -- installs what H9 Model Generator needs, into a virtual environment beside this script.
REM
REM Nothing goes into your system Python and nothing needs administrator rights. Run it once, then
REM run.cmd make ... (or h9modelgen.py through .venv\Scripts\python.exe).
REM
REM Needs Python 3.10 or newer from python.org or the Microsoft Store, the H9 BMP Generator in
REM ..\bmp_generator, and for the .mdl Node.js and SMAK (the repository's SMAK submodule).
REM
REM   setup.cmd                    asks whether to install TripoSR too (optional, about 3.0 GB, CPU only)
REM   setup.cmd --with-triposr     installs it without asking
REM   setup.cmd --no-triposr       leaves it out without asking
REM
REM With TripoSR, torch is the CUDA build (it runs on the graphics card, capped at half of its memory) when an NVIDIA card is
REM found (nvidia-smi answers), else the CPU build. H9_TORCH=cpu takes the CPU build anyway.
REM
REM   setup.cmd --with-pose        also installs the pose model without asking (--no-pose: leaves it out); it finds the
REM                                person's joints in the pictures for the part outlines (optional, about 28 MB)
REM
REM   setup.cmd --with-blender     also fetches, without asking, what --shape blender needs (--no-blender: leaves it out):
REM                                a portable Blender 5.3.1 into model\blender (about 430 MB to download) and MakeHuman's
REM                                base body into model\base (about 9 MB); both pinned and hash checked
REM
REM   setup.cmd --with-agent       also fetches the optional AI helper (about 6.2 GB into model\agent): a small vision model that
REM                                chooses the repair loop's next step when a make or repair is run with --agent. Never asked for
REM                                and never fetched without this word; h9modelgen.py --remove-agent takes it away again
REM
REM H9_SETUP_TEMP=FOLDER puts pip's temporary files there instead of %%TEMP%%.
setlocal
cd /d "%~dp0"

if defined H9_SETUP_TEMP (
	if not exist "%H9_SETUP_TEMP%" mkdir "%H9_SETUP_TEMP%"
	set "TEMP=%H9_SETUP_TEMP%"
	set "TMP=%H9_SETUP_TEMP%"
)

set "TSR="
set "POSE="
set "BLEND="
set "AGENT="
for %%A in (%*) do (
	if /i "%%~A"=="--with-agent" set "AGENT=yes"
	if /i "%%~A"=="--with-blender" set "BLEND=yes"
	if /i "%%~A"=="--no-blender" set "BLEND=no"
	if /i "%%~A"=="--with-triposr" set "TSR=yes"
	if /i "%%~A"=="--no-triposr" set "TSR=no"
	if /i "%%~A"=="--with-pose" set "POSE=yes"
	if /i "%%~A"=="--no-pose" set "POSE=no"
)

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

set "TORCH_KIND=cpu"
set "TORCH_SIZE=about 3.0 GB on disk"
if /i not "%H9_TORCH%"=="cpu" (
	where nvidia-smi >nul 2>nul && set "TORCH_KIND=cu124"
)
if "%TORCH_KIND%"=="cu124" set "TORCH_SIZE=about 6.1 GB on disk (an NVIDIA card was found: the CUDA build of torch, 2.5 GB to download, 4.4 GB installed)"

if defined TSR goto :tsr_decided
echo.
echo   TripoSR (optional) makes a 3D guess of the body from the front picture; the carving then cuts it to
echo   every view's outline. It runs at low priority, on the graphics card when one is found (at most half of its memory).
echo   It needs %TORCH_SIZE%: torch and a few small packages into .venv, and
echo   TripoSR's code, weights and configs into model\triposr (1.7 GB). MIT licence; the packages' licences
echo   are listed in the repository's THIRD_PARTY_LICENSES\H9_MODEL_GENERATOR_TRIPOSR.txt.
echo   Without it the tool carves the body from the outlines alone.
echo.
set "ANS="
set /p "ANS=  Install TripoSR now? [y/N] "
set "TSR=no"
if /i "%ANS%"=="y" set "TSR=yes"
if /i "%ANS%"=="yes" set "TSR=yes"

:tsr_decided
if /i not "%TSR%"=="yes" goto :pose

echo --- TripoSR: torch (%TORCH_KIND% build) from PyTorch's index
"%VPY%" -m pip install --no-cache-dir torch==2.5.1+%TORCH_KIND% --index-url https://download.pytorch.org/whl/%TORCH_KIND% || goto :failed

echo --- TripoSR: its other packages
"%VPY%" -m pip install --no-cache-dir -r requirements-triposr.txt || goto :failed

echo --- TripoSR: its code, weights and configs into model\triposr (resumes if stopped)
"%VPY%" h9modelgen.py --fetch-triposr || goto :failed

:pose
if defined POSE goto :pose_decided
echo.
echo   The pose model (optional) finds the person's joints in each picture (shoulders, elbows, wrists, hands, hips,
echo   knees, ankles), so the arms and hands are outlined where the picture has them. About 28 MB: Google's LiteRT
echo   runtime (ai-edge-litert, installed alone with flatbuffers) and the BlazePose model file into model\pose.
echo   Apache-2.0, all of it; it runs on the processor and sends nothing anywhere. Without it the outlines come from
echo   the fitted skeleton and the picture's colours.
echo.
set "ANS="
set /p "ANS=  Install the pose model now? [y/N] "
set "POSE=no"
if /i "%ANS%"=="y" set "POSE=yes"
if /i "%ANS%"=="yes" set "POSE=yes"

:pose_decided
if /i not "%POSE%"=="yes" goto :blender
echo --- pose model: the LiteRT runtime alone, and flatbuffers
"%VPY%" -m pip install --no-cache-dir --no-deps ai-edge-litert==2.4.1 flatbuffers==25.12.19 || goto :failed
echo --- pose model: the BlazePose model file into model\pose
"%VPY%" h9modelgen.py --fetch-pose || goto :failed

:blender
if defined BLEND goto :blender_decided
echo.
echo   Blender (recommended): every make also writes NAME.blend, the model with its skeleton, for fixing by hand in Blender
echo   (or through the Blender MCP), and --shape blender builds the body in it. It runs in the background. It needs a
echo   portable Blender 5.3.1 in model\blender (about 430 MB to download; GPL, a program of its own; a Blender you have
echo   installed is used instead when there is one) and MakeHuman's base body in model\base (about 9 MB, CC0, for --shape
echo   blender). Without them the model is still made: no NAME.blend. The built program (build.cmd) takes the same model\
echo   folder along.
echo.
set "ANS="
set /p "ANS=  Fetch them now? [Y/n] "
set "BLEND=yes"
if /i "%ANS%"=="n" set "BLEND=no"
if /i "%ANS%"=="no" set "BLEND=no"

:blender_decided
if /i not "%BLEND%"=="yes" goto :agent
echo --- Blender body: MakeHuman's base body into model\base
"%VPY%" h9modelgen.py --fetch-base || goto :failed
echo --- Blender body: a portable Blender into model\blender (resumes if stopped)
"%VPY%" h9modelgen.py --fetch-blender || goto :failed

:agent
if /i not "%AGENT%"=="yes" goto :report
echo --- the AI helper into model\agent (says the size and asks; resumes if stopped)
"%VPY%" h9modelgen.py --fetch-agent || echo   The helper was not fetched; everything else works without it.

:report
echo.
echo --- what it ended up with
"%VPY%" h9modelgen.py --check
echo.
echo   Done. run.cmd make PICTURE --out FOLDER makes a model; CLI.txt is the manual.
pause
exit /b 0

:failed
echo.
echo   Something failed above. Nothing outside this folder was changed; run setup.cmd again to go on.
pause
exit /b 1
