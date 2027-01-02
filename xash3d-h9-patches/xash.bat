@echo off
REM ===========================================================================
REM  xash.bat -- builds and assembles H9XASH: The Specialists 3.0 with the H9TE
REM              client, on Xash3D FWGS
REM
REM  Usage:  xash.bat            engine, then assemble
REM          xash.bat engine     build TSM\xash3d-fwgs (32-bit, MSVC) into H9XASH
REM          xash.bat assemble   lay stock TS 3.0, reTS, the H9TE client and the Xash
REM                              overlay into H9XASH, then the server side (addons,
REM                              below)
REM          xash.bat addons     only the server side: Metamod, AMXX with ts_matchmode
REM                              and RCBot from the live install. build.bat runs this
REM                              after every deploy, so H9XASH hosts what was built.
REM          xash.bat assets     only the client files: the H9TE client from export\ts
REM                              and the overlay, keeping any file newer in H9XASH.
REM                              export.bat runs this before it copies H9XASH, so
REM                              H9XASH carries the same sounds, sprites, maps and
REM                              menus as the Steam install.
REM
REM  TSM IS THE SOURCE OF TRUTH. H9XASH is generated: edit TSM\xash3d-h9-patches\overlay
REM  and the patches beside this script, never the copies in H9XASH. export.bat carries
REM  H9XASH into export\ and the git mirror. Nothing here copies Half-Life's valve\:
REM  H9XASH\valve is H9's own (valve\REPLACEMENTS.md).
REM ===========================================================================
setlocal enabledelayedexpansion
cd /d "%~dp0.."
set "TSM=%CD%"

REM ---- edit these if your installs move ----------------------------------------
set "HLROOT=D:\SteamLibrary\steamapps\common\Half-Life"
REM The SDL2 version FWGS's own Windows build pins (.github\workflows\c-cpp.yml).
set "SDLVER=2.32.10"
REM Pinned by engine\client\avi\avi_ffmpeg.h's AVI_ValidateFFmpegVersion() check
REM (libavutil 61 / libavformat 63 / libavcodec 63 / libswresample 7 / libswscale 10).
REM No 32-bit Windows build of FFmpeg 9.0.x exists prebuilt anywhere -- gyan.dev and
REM BtbN both dropped 32-bit at the 9.0 line -- so this is H9's own MSYS2 MINGW32 i686
REM build, and docs\FFMPEG_ADDITIONS.txt holds the recipe for rebuilding it.
REM Nothing here is fetched. The engine loads FFmpeg with dlopen, so xash3d-fwgs\wscript
REM sets INCLUDES_* and no LIBPATH_*, and the build wants the headers and never a
REM library: those are committed under deps\ffmpeg-9.0.2\include\. The 11 runtime DLLs
REM are committed in H9XASH\ instead, which is where the game loads them from.
set "FFMPEGVER=9.0.2"
REM ---------------------------------------------------------------------------

set "H9=%TSM%\H9XASH"
set "FWGS=%TSM%\xash3d-fwgs"
set "XASH=%TSM%\xash3d-h9-patches"
set "STAGE=%XASH%\stage"
set "SDL=%XASH%\deps\SDL2-%SDLVER%"
set "FFMPEG=%XASH%\deps\ffmpeg-%FFMPEGVER%"
set "WEB=%TSM%\webassembly-patch"

set "DO_ENGINE=1"
set "DO_ASSEMBLE=1"
set "DO_ADDONS=1"
set "DO_ASSETS=0"
if /i "%~1"=="engine" set "DO_ASSEMBLE=0"
if /i "%~1"=="engine" set "DO_ADDONS=0"
if /i "%~1"=="assemble" set "DO_ENGINE=0"
if /i "%~1"=="addons" set "DO_ENGINE=0"
if /i "%~1"=="addons" set "DO_ASSEMBLE=0"
if /i "%~1"=="assets" set "DO_ENGINE=0"
if /i "%~1"=="assets" set "DO_ASSEMBLE=0"
if /i "%~1"=="assets" set "DO_ADDONS=0"
if /i "%~1"=="assets" set "DO_ASSETS=1"

if "%DO_ENGINE%"=="1" call :engine || goto :fail
if "%DO_ASSEMBLE%"=="1" call :assemble || goto :fail
if "%DO_ADDONS%"=="1" call :addons || goto :fail
if "%DO_ASSETS%"=="1" call :assets || goto :fail
echo.
echo --- H9XASH ready: %H9% ---
goto :eof

:fail
echo.
echo [FAIL] xash.bat stopped -- see the message above.
exit /b 1


REM ===========================================================================
:engine
echo --- engine: %FWGS% ---
if not exist "%FWGS%\wscript" (
    echo [ERROR] no engine source. Get it with:
    echo         git clone --recursive https://github.com/FWGS/xash3d-fwgs "%FWGS%"
    exit /b 1
)

if not exist "%SDL%\lib\x86\SDL2.dll" (
    echo   fetching SDL2 %SDLVER%
    if not exist "%XASH%\deps" mkdir "%XASH%\deps"
    curl -sSL -o "%XASH%\deps\SDL2-devel-%SDLVER%-VC.zip" "https://github.com/libsdl-org/SDL/releases/download/release-%SDLVER%/SDL2-devel-%SDLVER%-VC.zip" || exit /b 1
    tar -xf "%XASH%\deps\SDL2-devel-%SDLVER%-VC.zip" -C "%XASH%\deps" || exit /b 1
)

REM A header check, not a library check: see the dlopen note above.
if exist "%FFMPEG%\include\libavcodec\avcodec.h" goto :ffmpeg_ready
echo [ERROR] no FFmpeg %FFMPEGVER% headers at %FFMPEG%\include
echo         The repository carries them, so a clone has them. Restore that folder,
echo         or rebuild FFmpeg with the MSYS2 MINGW32 i686 cross-toolchain and put
echo         its include\ there -- docs\FFMPEG_ADDITIONS.txt has the exact configure
echo         line, the --extra-cflags=-mstackrealign in it included.
exit /b 1

:ffmpeg_ready

REM The four webassembly patches, then H9's own. Only where there is a .git to test
REM against; a patch that is already in place (it reverses cleanly) is skipped.
REM Before adding, editing, splitting, or removing any patch below, read AND
REM update patches\PATCH_CHANGELOG.md -- a stale patch here does not error
REM until the next full rebuild, with no clue which one broke it.
REM First the tree goes back to the pinned commits (pristine.ps1), so the chain applies to the tree
REM it was cut for, an edited patch included; an earlier build's changes are saved under
REM stage\worktree-backup\ before the reset. H9_SKIP_PATCH_VERIFY=1 builds the tree as it stands.
if exist "%FWGS%\.git" (
    if not defined H9_SKIP_PATCH_VERIFY powershell -NoProfile -ExecutionPolicy Bypass -File "%XASH%\pristine.ps1" -Fwgs "%FWGS%" -Backup "%STAGE%\worktree-backup" || exit /b 1
    call :patch "%FWGS%\3rdparty\library_suffix" "%WEB%\engine-library_suffix.patch" || exit /b 1
    call :patch "%FWGS%" "%WEB%\engine.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%WEB%\engine-mainui.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\freevgui" "%WEB%\freevgui.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\freevgui" "%XASH%\patches\freevgui-h9-scheme.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\freevgui" "%XASH%\patches\freevgui-h9-fonts.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-cloak.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-cmdbuf.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-chatmouse.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-suddendeath.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-xray.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-sprguard.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-spraypicker.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-spraycmd.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-gamestartup.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-sprayui.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-hover.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-userid.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-presence.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-autoconfig.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-deltabits.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-concolor.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-consolemusic.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-chatinput.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-bigworld.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-websound.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-cvarresync.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-webmenu.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-phsbudget.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-motd.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-travel.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-slots128.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-slots128.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-idproof.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-avatars.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-shellwhite.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-consoleoverlay.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-webquit.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-typing.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-brushshell.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-serverfog.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-listen.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-reliableburst.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-link.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-userinfo.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-serverinfo.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-joinscreen.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-link.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-default64.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-browser.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-joinscreen.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-menubgvideo.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-largeaddress.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-deltacounter.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-overflowlog.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-vguitype.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-serverauth.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-webwarm.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-intro.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-glowfix.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-framesize.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-upscale.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-png.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-userinfo-client.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-menubgvideo.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-radio.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-hdsky.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-newrenderer.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-maptitles.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-subbsp.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-ships.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-ships.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-cursor.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-cursor.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-shiplight.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-modellight.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-mainmenu.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-windows.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-weather.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-update.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-update.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-medal.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-links.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-follow.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-menuversion.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-shippass.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-subbspkeep.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-logout.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-bodysand.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-gamemusic.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-seams.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-sharedtex.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-gamename.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-fogplayers.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-flashlight.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-bloodpools.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-glowshellguard.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-nrshadegrid.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-nullmodel.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-farcull.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-printhook.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-viewdist.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-consolemenu.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-webupdate.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-tlsverify.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mbedtls\mbedtls" "%XASH%\patches\mbedtls-h9-emptyaki.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-tlsreason.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-banid.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-outs.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-webmotd.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-menupreview.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-goggles.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-nrbatch.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-worldbatch.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-nrorder.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-nrpick.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-corners.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-worldflat.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-studiocache.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-menuhelm.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-mods.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-mods.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-modcfg.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-smokeall.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-modfiles.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-webidproof.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-modfiles.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-manylights.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-hudshade.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-letter.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-winicon.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-modfolders.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-texlimit.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-nrsheet.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-worldlist.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-hudfills.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-nrslots.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-menurepair.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-menurepair.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-hiddencheck.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-shadowhold.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-updatewait.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-stockcfg.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-httpchunks.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-modretry.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-modretry.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-hdoffer.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-hdoffer.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-alwayswalk.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-updatenow.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-updatenow.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-checklast.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-motdclock.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-hdbox.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-weatherfar.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-nrauto.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-nrauto.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-samepatch.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-capture.patch" || exit /b 1
    call :patch "%FWGS%" "%XASH%\patches\engine-h9-updatescreen.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-updatescreen.patch" || exit /b 1
    call :patch "%FWGS%\3rdparty\mainui" "%XASH%\patches\mainui-h9-logoingame.patch" || exit /b 1
)

REM Configured once; waf reconfigures by itself when a wscript changes.
REM --msvc_prerelease lets waf find a preview Visual Studio (this machine has only
REM VS 2026 Insiders); it changes nothing when a release one is installed.
REM
REM The config is ALSO redone whenever the cache still points at an SDL folder that
REM is not the one above: the patches folder moved twice (TSM\xash ->
REM TSM\xash3d-h9-patches) and a stale path made the link die with LNK1104
REM "cannot open file 'SDL2.lib'" on every build after the move.
pushd "%FWGS%"
set "RECONF="
if not exist "build\c4che\_cache.py" set "RECONF=1"
if exist "build\c4che\_cache.py" findstr /C:"%SDL%" "build\c4che\engine_cache.py" >nul 2>&1 || set "RECONF=1"
if exist "build\c4che\_cache.py" findstr /C:"%FFMPEG%" "build\c4che\engine_cache.py" >nul 2>&1 || set "RECONF=1"
if defined RECONF (
    call "%FWGS%\waf.bat" configure -s "%SDL%" -T release --msvc_prerelease --enable-ffmpeg --enable-ffmpeg-dlopen --ffmpeg-dir="%FFMPEG%" || (popd & exit /b 1)
)
REM waf does not look into game.rc for the icon, so a new havoc9.ico alone built no new launcher (2027-01-01: one
REM with the icon of 2026-12-18 went into H9XASH). The icon's checksum in game.rc makes it a change waf sees.
set "ICOSUM="
for /f "skip=1 delims=" %%h in ('certutil -hashfile "game_launch\havoc9.ico" SHA256') do if not defined ICOSUM set "ICOSUM=%%h"
if not defined ICOSUM (echo [ERROR] no checksum of game_launch\havoc9.ico & popd & exit /b 1)
findstr /c:"%ICOSUM%" "game_launch\game.rc" >nul || (echo // havoc9.ico %ICOSUM%>>"game_launch\game.rc")
call "%FWGS%\waf.bat" build -j4 || (popd & exit /b 1)
if exist "%STAGE%" rmdir /s /q "%STAGE%"
call "%FWGS%\waf.bat" install -j4 --destdir="%STAGE%" || (popd & exit /b 1)
popd

if not exist "%H9%\valve" mkdir "%H9%\valve"

REM The launcher, renamed on the way in: the engine still builds xash3d.exe (game_launch's
REM own target name, left alone so the source stays close to upstream), and this is the one
REM place that turns it into H9's own name. A stale copy under the old name is removed, so a
REM rename can never leave both sitting in H9XASH at once.
if exist "%H9%\xash3d.exe" del /q "%H9%\xash3d.exe"
copy /y "%STAGE%\xash3d.exe" "%H9%\HAVOC 9.exe" >nul || exit /b 1

for %%f in (xash.dll ref_gl.dll menu.dll filesystem_stdio.dll vgui.dll) do (
    copy /y "%STAGE%\%%f" "%H9%\" >nul || exit /b 1
)
if exist "%STAGE%\ref_soft.dll" copy /y "%STAGE%\ref_soft.dll" "%H9%\" >nul
copy /y "%SDL%\lib\x86\SDL2.dll" "%H9%\" >nul || exit /b 1
REM The 5 FFmpeg libraries themselves, plus the MinGW runtime DLLs they were built
REM against and load at runtime via their own import tables (checked with objdump -p):
REM libgcc_s_dw2-1 (all five), libwinpthread-1 (avutil), libbz2-1/libiconv-2/zlib1
REM (avformat), liblzma-5 (avcodec). None of these are Windows system DLLs, so without
REM them LoadLibrary on avutil-61.dll fails, AVI_Initailize() fails silently, and the
REM whole AVI subsystem -- this feature AND the existing logo.avi banner -- goes dark
REM with no error at all.
REM
REM All 11 are committed in H9XASH: dlopen makes them runtime files, not build inputs,
REM and :assemble layers over H9XASH rather than wiping it, so they survive.
REM deps\ffmpeg-%FFMPEGVER%\lib\ exists only where someone has rebuilt FFmpeg; when it
REM does it wins, so a new build still reaches the game the same way it always did.
set "FFMPEGDLLS=avutil-61.dll avformat-63.dll avcodec-63.dll swresample-7.dll swscale-10.dll libgcc_s_dw2-1.dll libwinpthread-1.dll libbz2-1.dll libiconv-2.dll liblzma-5.dll zlib1.dll"
if not exist "%FFMPEG%\lib\avutil-61.dll" goto :ffmpeg_dlls_committed
for %%f in (%FFMPEGDLLS%) do (
    copy /y "%FFMPEG%\lib\%%f" "%H9%\" >nul || exit /b 1
)
goto :ffmpeg_dlls_done

:ffmpeg_dlls_committed
set "FFMPEGMISS="
for %%f in (%FFMPEGDLLS%) do if not exist "%H9%\%%f" set "FFMPEGMISS=%%f"
if defined FFMPEGMISS (
    echo [ERROR] !FFMPEGMISS! is in neither %FFMPEG%\lib nor %H9%
    echo         It is one of the 11 FFmpeg runtime DLLs the repository carries in
    echo         H9XASH. Restore them there, or rebuild FFmpeg per
    echo         docs\FFMPEG_ADDITIONS.txt and put its lib\ beside the headers.
    exit /b 1
)

:ffmpeg_dlls_done
REM The engine's own list of certificates is older than the one H9 ships: ours goes in first.
powershell -NoProfile -ExecutionPolicy Bypass -File "%XASH%\extras_certs.ps1" -Pk3 "%STAGE%\valve\extras.pk3" -Certs "%H9%\ts\addons\amxmodx\data\cacert_mozilla.pem" || exit /b 1
copy /y "%STAGE%\valve\extras.pk3" "%H9%\valve\" >nul || exit /b 1
REM h9webview.dll: the splash MOTD's web page shown inside the game, hosted by Microsoft Edge
REM WebView2 (webview\, docs\H9_MOTD.txt). Its own small build beside the engine's, with the
REM WebView2 SDK's loader linked in; its .patch carries its whole source, and the SDK's licence
REM goes beside it. Without it the engine shows a page's picture or text and OPEN PAGE instead.
call "%XASH%\webview\build_webview.bat" "%STAGE%\webview" || exit /b 1
for %%f in (h9webview.dll h9webview.dll.patch h9webview.WebView2-LICENSE.txt) do (
    copy /y "%STAGE%\webview\%%f" "%H9%\" >nul || exit /b 1
)

set "HEAD=unknown"
set "BASE=unknown"
for /f %%c in ('git -C "%FWGS%" rev-parse --short HEAD 2^>nul') do set "HEAD=%%c"
REM PIN: the engine commit this repo pins (the superproject's xash3d-fwgs gitlink), which the chain
REM applies to. Each DLL's .patch is diffed against it, not origin/master: a fetch moves origin/master
REM (2026-12-21 it stood at f31b8c3b), and a diff against it carried upstream's later changes reversed.
set "PIN=origin/master"
for /f %%c in ('git -C "%TSM%" rev-parse HEAD:xash3d-fwgs 2^>nul') do set "PIN=%%c"
for /f %%c in ('git -C "%FWGS%" rev-parse --short %PIN% 2^>nul') do set "BASE=%%c"
> "%H9%\ENGINE.txt.new" (
    echo Xash3D FWGS, 32-bit Windows, built by TSM\xash3d-h9-patches\xash.bat
    echo.
    echo Source:   https://github.com/FWGS/xash3d-fwgs  ^(GPL-3.0^)
    echo Upstream: master !BASE!
    echo Built:    branch h9 at !HEAD!, %DATE% %TIME%
    echo Patches:  webassembly-patch\*.patch, then from xash3d-h9-patches\patches:
    echo           freevgui-h9-scheme.patch, freevgui-h9-fonts.patch,
    echo           engine-h9-cloak.patch, engine-h9-cmdbuf.patch,
    echo           engine-h9-chatmouse.patch, engine-h9-suddendeath.patch, engine-h9-xray.patch,
    echo           engine-h9-sprguard.patch, engine-h9-spraypicker.patch, engine-h9-spraycmd.patch,
    echo           mainui-h9-gamestartup.patch, mainui-h9-sprayui.patch, mainui-h9-hover.patch,
    echo           engine-h9-userid.patch, engine-h9-presence.patch,
    echo           engine-h9-autoconfig.patch, engine-h9-deltabits.patch,
    echo           engine-h9-concolor.patch, engine-h9-consolemusic.patch,
    echo           engine-h9-chatinput.patch, engine-h9-bigworld.patch,
    echo           engine-h9-websound.patch, engine-h9-cvarresync.patch,
    echo           engine-h9-webmenu.patch, engine-h9-phsbudget.patch,
    echo           engine-h9-motd.patch, engine-h9-travel.patch,
    echo           engine-h9-slots128.patch, mainui-h9-slots128.patch,
    echo           engine-h9-idproof.patch, engine-h9-avatars.patch,
    echo           engine-h9-shellwhite.patch, engine-h9-consoleoverlay.patch,
    echo           engine-h9-webquit.patch, engine-h9-typing.patch,
    echo           engine-h9-brushshell.patch, engine-h9-serverfog.patch,
    echo           engine-h9-listen.patch, engine-h9-reliableburst.patch,
    echo           engine-h9-link.patch, engine-h9-userinfo.patch,
    echo           engine-h9-serverinfo.patch, mainui-h9-link.patch,
    echo           mainui-h9-default64.patch, mainui-h9-browser.patch,
    echo           engine-h9-largeaddress.patch, engine-h9-deltacounter.patch,
    echo           engine-h9-overflowlog.patch, engine-h9-vguitype.patch
    echo           engine-h9-serverauth.patch, engine-h9-webwarm.patch,
    echo           engine-h9-intro.patch, engine-h9-glowfix.patch,
    echo           engine-h9-framesize.patch, engine-h9-upscale.patch
    echo           engine-h9-gamemusic.patch, engine-h9-seams.patch
    echo           engine-h9-sharedtex.patch, engine-h9-gamename.patch
    echo           engine-h9-fogplayers.patch, engine-h9-flashlight.patch
    echo           engine-h9-bloodpools.patch, engine-h9-tlsverify.patch,
    echo           mainui-h9-tlsreason.patch, mbedtls-h9-emptyaki.patch,
    echo           engine-h9-banid.patch, engine-h9-outs.patch, engine-h9-webmotd.patch
    echo           engine-h9-nrbatch.patch, engine-h9-worldbatch.patch,
    echo           engine-h9-nrorder.patch, engine-h9-nrpick.patch,
    echo           engine-h9-corners.patch, engine-h9-worldflat.patch, engine-h9-studiocache.patch,
    echo           and mainui-h9-menuhelm.patch
    echo           mainui-h9-menuhelm.patch, engine-h9-mods.patch
    echo           mainui-h9-mods.patch, engine-h9-modcfg.patch
    echo           mainui-h9-smokeall.patch, engine-h9-modfiles.patch
    echo           mainui-h9-modfiles.patch, engine-h9-manylights.patch
    echo           engine-h9-hudshade.patch, mainui-h9-letter.patch
    echo           engine-h9-winicon.patch, engine-h9-modfolders.patch
    echo           engine-h9-texlimit.patch, engine-h9-nrsheet.patch, engine-h9-worldlist.patch
    echo           engine-h9-hudfills.patch, engine-h9-nrslots.patch
    echo           engine-h9-menurepair.patch, mainui-h9-menurepair.patch, engine-h9-hiddencheck.patch
    echo           engine-h9-shadowhold.patch, engine-h9-updatewait.patch
    echo           engine-h9-stockcfg.patch, engine-h9-httpchunks.patch
    echo           engine-h9-modretry.patch, mainui-h9-modretry.patch
    echo           engine-h9-hdoffer.patch, mainui-h9-hdoffer.patch
    echo           mainui-h9-alwayswalk.patch, engine-h9-updatenow.patch
    echo           mainui-h9-updatenow.patch, engine-h9-checklast.patch
    echo           engine-h9-motdclock.patch, mainui-h9-hdbox.patch
    echo           engine-h9-weatherfar.patch, engine-h9-nrauto.patch
    echo           mainui-h9-nrauto.patch, engine-h9-samepatch.patch
    echo           engine-h9-capture.patch, engine-h9-updatescreen.patch
    echo           mainui-h9-updatescreen.patch and mainui-h9-logoingame.patch
    echo h9webview.dll: built from xash3d-h9-patches\webview with the Microsoft Edge WebView2
    echo           SDK ^(h9webview.dll.patch says which, and holds its whole source^)
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%XASH%\dllmerge.ps1" "%H9%\ENGINE.txt" "%H9%\ENGINE.txt.new" || exit /b 1

REM Each DLL built from patched source carries ^<dll^>.patch beside it: what it is, then
REM the diff against upstream FWGS it was built with, paths from the xash3d-fwgs root so
REM "git apply" replays it on a fresh clone. Written from git on every build, so it always
REM matches the binary next to it.
REM cmd skips a line of more than 8191 characters without a word, so new patches are named in MORE, which :dllpatch reads
set "MORE=engine-h9-png, -radio, -hdsky, -maptitles, -subbsp, -ships, -cursor, -update, -follow, -gamemusic, -sharedtex and -gamename.patch (PATCH_CHANGELOG.md); engine-h9-reliableburst.patch (a player's userinfo update goes into the server's shared reliable buffer only whole, and waits for a later frame when it does not fit: dozens of players renamed or moved at once, as a plugin does with 63 bots, left an update cut off at the end of that buffer, which every client read as an unreadable message and fell over; a dropped player's update spills into each client's own reliable stream when the shared one is full, and an overflow from any other writer drops that frame's shared messages and resends everyone's userinfo instead of sending them cut off), engine-h9-userinfo.patch and engine-h9-userinfo-client.patch (a player's userinfo holds 1024 bytes on the server and the client, so the game's team key fits; the connect packet and what other players get stay at 255), engine-h9-serverinfo.patch (bots and the auth flag in a server's info reply, a GoldSrc server's bots apart from its players), engine-h9-joinscreen.patch (join screen), engine-h9-link.patch (this game's id kept DPAPI-protected in user_id.ini and read by the engine; h9_link and h9_unlink link it to a havoc9.org account, a link checked with its own site; see docs\CUSTOM_XASH_USERID.txt), engine-h9-deltacounter.patch (no delta-wrap reconnect), engine-h9-overflowlog.patch (limit messages also in logs\h9_overflow.log), engine-h9-framesize.patch (a frame up to 48 KB, not 16), engine-h9-vguitype.patch, engine-h9-serverauth.patch, engine-h9-webwarm.patch, engine-h9-intro.patch (ts_intro), engine-h9-printhook.patch (a client.dll that hooks H9Print gets each line the server prints to its console, svc_print, as well: Strategy shows the server console's say as a notice), engine-h9-tlsverify.patch (no https without the list of trusted certificates, and why a certificate was refused in plain words), mbedtls-h9-emptyaki.patch (mbedTLS takes a root whose authority key identifier is empty, as Avast's is), engine-h9-banid.patch (a ban by id holds); engine-h9-outs.patch (the server's plugins read who was kicked or banned from _h9sv_outs; banid takes the id a plugin has, a #userid, and a player who left a moment ago, so amx_ban and the ban menu hold), engine-h9-webmotd.patch (browser build: no splash picture from a friend's own game), engine-h9-mods.patch (mods in folders of their own, ts_mods, loaded over ts without a DLL or a config in them; h9_mod, -nomods), engine-h9-menurepair.patch (h9_update repair: every game file read in full and the published one put back), engine-h9-hiddencheck.patch (the updater the game starts by itself is hidden, unless updater.ini says otherwise), engine-h9-updatewait.patch (Checking for updates until the files are compared), engine-h9-stockcfg.patch (without a config.cfg the game starts from ts\config.stock.cfg), h9_chatmax in engine-h9-chatinput.patch (the say: line takes no more than is sent), engine-h9-samepatch.patch (h9_require_release 3: the letter and the shadow patch must match too), engine-h9-capture.patch (cl_h9_capture: recording programs see a game that fills the screen), engine-h9-updatescreen.patch (an update downloads on a screen of the game, the updater hidden)"
call :dllpatch xash.dll "engine common" "3rdparty/library_suffix" "The engine. The webassembly patch's engine part (emscripten code, compiled out on Windows), engine-h9-cloak.patch (a server-side cloak on your own model), engine-h9-cmdbuf.patch (a command buffer that holds H9's configs), engine-h9-chatmouse.patch (mouse-look while typing in chat), engine-h9-suddendeath.patch (sudden-death fog read from the h9_fog_* server cvars into movevars; the four cvars exist from engine start, so config.cfg keeps them), engine-h9-spraypicker.patch (the spray picker is honored again: the bitmap picked from ts\logos is remapped into the player's own tempdecal.wad and sent under every protocol, an uploaded tempdecal.wad spraying unchanged when there is no pick), engine-h9-spraycmd.patch (the spray command: spray lists every picture on the ts\logos shelf, spray name equips one of them, spray off takes the pick off so an uploaded tempdecal sprays), engine-h9-sprguard.patch (the client's sprite query family answers 0 on a bad or unloaded HSPRITE instead of crashing), engine-h9-userid.patch (cl_h9_userid: a plain, regenerable client id salted per destination server and sent as the userinfo key h9_clientid, see docs/CUSTOM_XASH_USERID.txt), engine-h9-presence.patch (Discord Rich Presence via cl_presence.c, with the party size; see docs/RICH_PRESENCE.txt), engine-h9-autoconfig.patch (h9_autoconfig: the cfg in mapconfigs/ named after the map is exec'd after ServerActivate, so it runs after the plugins' own cvars and configs and overrides them), engine-h9-deltabits.patch (delta.lst model-index fields widened to 12 bits and entity-index fields to 13, so maps with more than 1023 models or 2047 edicts stop drawing everything past the limit as one model), engine-h9-concolor.patch (the client's console strings, the chat among them, in con_color when it sets no colour of its own, as on GoldSrc), engine-h9-consolemusic.patch (menu music plays on under the console), engine-h9-chatinput.patch (the say: line under the chat lines rather than at the top of the screen, for games that do not place it themselves), engine-h9-bigworld.patch (big-world coordinates, whole units to +/-32768, for a map whose world reaches past +/-4096; with ts\delta.lst's widened origin fields, maps larger than the stock box), engine-h9-websound.patch (the browser build only: the sound mixer skips the time a long frame already played instead of painting into it, and mixes at least 0.2 s ahead whatever _snd_mixahead says), engine-h9-cvarresync.patch (setting a cvar to the string it already holds reads its value from that string again, as GoldSrc does, so the cam_ideal* and cam_snapto values the client writes directly can be set back), engine-h9-webmenu.patch (the browser build only: the main menu's background video decoded by the page and drawn by the engine, and quit and minimize handed to the page; this Windows build compiles as before), engine-h9-phsbudget.patch (no PHS for a world whose PHS would take more than 192 MB, or more than 8 GB of merging rows, as a large open map or a draft vis makes it, so a map of tens of thousands of leaves loads on a multiplayer server, its sounds reaching every player; below that the PHS is allocated once instead of once per row), engine-h9-motd.patch (the splash MOTD: a server's picture or web page shown at join in place of the text MOTD, from the H9Motd message h9_motd.sma sends; the picture fetched over https and drawn by the engine, a web page shown inside the panel through h9webview.dll (Microsoft Edge WebView2, a private session locked down to https pages), and when the page cannot be shown its picture or text with an OPEN PAGE button that opens the system browser only on a click; cl_h9_motd 0 turns it off, cl_h9_motd_wine lets Wine and Proton show pages; see docs\H9_MOTD.txt), engine-h9-travel.patch (h9_travel <a.b.c.d:port> [name]: a server's offer to send the player to another server, which the engine shows as its own YES/NO prompt and only the player can accept, the connect then run from the engine's own command buffer; IPv4 only, no private address unless the current server is on a LAN, one offer at a time, a cooldown and a per-server limit; the userinfo key _h9travel tells servers it is there; cl_h9_travel 0 ignores offers; see docs\H9_COMMUNITIES.txt section 9), engine-h9-slots128.patch (built for 128 player slots: MAX_CLIENTS 128, maxplayers up to 128; a server of 32 slots or fewer sends exactly what it did, and one of more sends the slot in two H9 messages, svc_h9updateuserinfo and svc_h9pings, widens delta.lst's player-slot fields, keeps a smaller packet entity ring, and refuses a client without NET_EXT_H9_SLOTS128 with a message naming havoc9.org/downloads; the voice listeners are a bit array over every slot; see docs\PLAYER_LIMIT_128.txt), engine-h9-idproof.patch (the presence ID proof's client half: a per-install device id in device_id.ini, the userinfo key _h9idv, and h9_idchallenge answered with an HMAC-SHA256 keyed with cl_h9_userid, so a server can tell a copied h9_clientid from the real player; see docs\H9_PRESENCE.txt section 8), engine-h9-avatars.patch (players' havoc9.org pictures on the scoreboard: the H9Avatar message names a slot's account and picture version, the engine fetches https://havoc9.org/api/presence/avatar/ACCOUNT/VERSION.png itself, at most 32 KB and 64 x 64, caches it per site and hands the pixels to client.dll's HUD_H9Avatar; cl_h9_avatars 0 turns it off; h9_profile SLOT opens a linked player's profile; see docs\PLAYER_LIMIT_128.txt 11.7), engine-h9-consoleoverlay.patch (the console's notify lines are not drawn over the game; con_shownotify 1 brings them back, the console history is unchanged), engine-h9-webquit.patch (the browser build only: once the host has shut down, a command the page still sends runs nothing, where it freed memory a second time), engine-h9-typing.patch (the client command h9_typing 1 when the chat line opens, again every 2 seconds while it stays open, and h9_typing 0 when it closes in any way, to a server that registered the H9Typing user message, so it can show who is typing: ts_floatchat.sma's bubble), engine-h9-listen.patch (a listen server's own player in presence: h9_idlisten A.B.C.D:PORT [NONCE], from the game's own listen server over loopback and from nowhere else, salts h9_clientid with the address that server reports as, as a player joining from elsewhere has it, and answers the ID proof for that address; the userinfo key _h9idl tells the server it is there; see docs\H9_PRESENCE.txt section 8a), and a new CIN_MENUBG video slot plus extended menu API v2 (the main menu's video background, cvar-gated)." MORE || exit /b 1
REM ref_gl.dll's second line is longer than cmd allows once :dllpatch has expanded it (three times over): it goes through MORE like xash.dll's
set "MORE=engine-h9-png.patch: a materials replacement may be a .png as well as a .tga, and a .png is preferred when both are there -- the same pixels in 41 percent of the bytes. engine-h9-newrenderer.patch: HAVOC 9's own renderer behind h9_newrenderer (0 is the old renderer; engine-h9-nrauto.patch turns it on by itself on a PC that suits it): per-pixel light, reflections on every surface, shadows, interactive water, the mcs1v post look and indirect light, each with an h9_nr_* switch; not for the web client. engine-h9-shiplight.patch: with the new renderer, the map's light on a ship's outside, changing as it moves, and its shade on the ground (h9_nr_ships); a map's data for the new renderer is made while the map loads. engine-h9-modellight.patch: the new renderer lights a model vertex by vertex, as the old one does. engine-h9-weather.patch: the weather's fog with any gl_fog, and with h9_newrenderer 1 the snow and water that lie on the ground (h9_nr_ground). engine-h9-fogplayers.patch: a player or a creature does not vanish in a linear fog at the distance where it is all of its colour, but fades out beyond it; a see-through sprite leaves no depth, so a map's standing haze does not cut away a glowing or half clear player behind it. engine-h9-flashlight.patch: with the new renderer, flashlights light a cone from the lens with soft edges and an inverse-square falloff, the nearest cast shadows (one perspective map each in the shadow atlas, the holder's own model left out) and show as a beam in the air (h9_nr_flashlights, h9_nr_flashlight_shadows, h9_nr_flashlight_beam, h9_nr_flashlight_glare, h9_nr_flashlight_others), and another player's lens turned on you glares; client.dll hands the cones in through the DLL's exports H9_SpotLightsBegin, H9_AddSpotLight and H9_SpotGlare, and draws its old dot of light while they answer 0. engine-h9-bloodpools.patch: with the new renderer and h9_nr_water, blood pools are liquid (depth, a meniscus, ripples, the probes' and the scene's reflections, all fading as they dry; snow, sand, rain puddles and acid rain change them) and fresh prints shine wet (h9_nr_bloodpools), and blood shows on models where they were hit or splashed, on boots and on the first-person hands (h9_nr_bloodmodels), in the new file gl_nrblood.c; client.dll hands them in through H9_BloodPoolsBegin, H9_AddBloodPool, H9_AddBloodWet, H9_BloodPoolsDraw, H9_BloodRipple and H9_BloodModel, and draws its flat pools while they answer 0. engine-h9-glowshellguard.patch: a glow shell (kRenderFxGlowShell, Spice's glow among them) on a model whose meshes claim more normals than their submodel has, as the lens of the damaged RepuHeavy and RepuTengu variants does, no longer writes chrome over the renderer's normal table nor reads far outside it: the lighting loop stops at the submodel's own normals, a chrome mesh cut short takes its chrome from the normals its triangles use, and a bone or table index outside the tables is held inside them (the access violation in R_StudioBuildArrayChromeMesh). engine-h9-nrshadegrid.patch: with h9_newrenderer 1 no faint lines down the screen: the automatic shading resolution (h9_nr_shade_scale 0) is the screen divided by a whole number, its targets follow the screen's size rounded up, the upsample maps every pixel onto the shading grid exactly and puts the light back with a cubic B-spline (the plain tent where a texel is exactly 2 x 2 pixels), the occlusion reads the depth at texel centres, and the half- and quarter-size targets round up for an odd width. engine-h9-texlimit.patch: room for 32768 textures instead of 8192, and a map with many faces gets large lightmap pages by itself."
call :dllpatch ref_gl.dll "ref/gl" "" "The OpenGL renderer. The webassembly patch's renderer part: MSR's bloom and scene MSAA (r_bloom, r_scene_msaa) and gl2_shim fixes, plus engine-h9-suddendeath.patch (movevars fog on a plain game), engine-h9-xray.patch (renderfx 64: sudden death's glow shells, drawn through walls) and engine-h9-shellwhite.patch (a glow shell drawn in white, so in its rendercolor alone, when sprites/shellchrome.spr is not loaded, instead of in the model's last skin), engine-h9-brushshell.patch (kRenderFxGlowShell drawn on a brush entity too, its faces again pushed out, additive, in its rendercolor: ts_matchmode's siege objectives) and engine-h9-serverfog.patch (the server's movevars fog, sudden death's bog, drawn whatever gl_fog says: The Specialists' client.dll registers its own gl_fog with a default of 0, which the engine gives the existing cvar) and engine-h9-glowfix.patch (R_Set2DMode binds GL_MODULATE before the bloom compose: a studio draw leaves GL_REPLACE bound, which dropped the blur taps' weights and blew a glowing mesh out to a white square) and engine-h9-upscale.patch (h9_upscale: the scene target's blit into the screen target drawn by AMD FidelityFX Super Resolution 1.0, EASU then RCAS, as GLSL 1.10 shaders through the ARB shader objects, in the new file gl_upscale.c under AMD's MIT licence, which ships beside this DLL as ref_gl.FSR1-LICENSE.txt; with h9_upscale 0 the plain blit is untouched; the OpenGL ES and WebGL renderers compile it to a stub; see docs\H9_UPSCALE.txt) and engine-h9-nullmodel.patch (an entity whose model is gone by the time the draw list is drawn is left out of the frame, named in the console with developer 1, instead of ending the game with the Host_Error assert failed at gl_rmain.c). Its player model table follows MAX_CLIENTS, 128 since engine-h9-slots128.patch (common\xash3d_types.h): ship it with the xash.dll of the same build." MORE || exit /b 1
call :dllpatch filesystem_stdio.dll "filesystem" "" "The filesystem. The webassembly patch's one change here is emscripten-only." "" || exit /b 1
call :dllpatch menu.dll "" "3rdparty/mainui" "The main menu, mainui. engine-mainui.patch (webassembly), mainui-h9-gamestartup.patch (a track a config started keeps playing), mainui-h9-sprayui.patch (the Customize screen's logo picker: resyncs with console-side `spray` changes instead of going stale after the first visit each session, saves a colored pick back to the shelf file itself instead of a now-unread `remapped.*`, and adds a `none` row for keeping a hand-dropped tempdecal.wad as-is), mainui-h9-hover.patch (a sound, launch_move1.wav, when the pointer or the arrow keys move onto another item), mainui-h9-slots128.patch (Create Game takes up to 128 players, the engine's MAX_CLIENTS), mainui-h9-link.patch (Link your Account and Unlink your Account in the main menu, below Change Game, with the scoreboard's chain beside it, green and whole when linked, red and broken when not, its dialogs naming the site the engine talks to; not in the browser build), mainui-h9-default64.patch (Create Game's Max players starts at 64), mainui-h9-browser.patch (the server browser shows people and bots apart, 1/64 (+63 bots), counts a server with bots on it as not empty and its bots against its slots, marks a server for havoc9.org accounts only with an account icon, gfx/shell/h9_account, and draws a chain column: green when havoc9.org vouches for the server, red when it does not, from the engine's _h9srv cvar), mainui-h9-joinscreen.patch (the join screen: the connection progress over the menu's background, with the stage, the bars, CANCEL and why a join ended; no background map while a join is on its way), and ui_background_video: a looping video background layered in ahead of the WON/Steam/color background, on by default, falling back to it cleanly if disabled, the asset is missing, or FFmpeg isn't available. ui_background_video_file names the file (h9xash.bat picks one at random from ts\menu_bg_videos.txt, same as it already does for menu music)." "mainui-h9-ships.patch (Board your ship in the server browser: the ships of the linked account, and starting a game for one in open space), mainui-h9-cursor.patch (a hand over what can be clicked, with h9_cursor 1), mainui-h9-mainmenu.patch (Resume game and Disconnect go when the game ends with the menu open), mainui-h9-windows.patch (Options: Reset windows), mainui-h9-update.patch (Update Game beside Link your Account, for a linked game; the build and the H9 helmet in the corner), mainui-h9-medal.patch (the server browser's ranked medal in place of [UNRANKED] in the name), mainui-h9-links.patch (GitHub, Discord and website buttons beside minimize and close, from ts\h9_links.ini, each asking first), mainui-h9-tlsreason.patch (the update line says why, when the site's certificate was refused), mainui-h9-menuhelm.patch (the website's helmet, whose eyes follow the mouse, HAVOC 9 beside it and smoke the mouse stirs, in the main menu; ui_menu_logo and ui_menu_smoke, both in Video options; ui_menu_smoke_strength), mainui-h9-mods.patch (Browse Content in place of Change game: Browse, the mods installed in ts_mods, and Full conversions, which is all of Change game), mainui-h9-menurepair.patch (Up to Date and Ahead of Update can be repaired, after a warning with YES and NO; shorter hints), mainui-h9-updatescreen.patch (the update on a screen of the game: what it downloads, file by file, the time left, CANCEL), mainui-h9-logoingame.patch (the helmet and the name also in the menu over a running game, without the smoke)" || exit /b 1
call :dllpatch vgui.dll "" "3rdparty/freevgui" "The VGUI1 library, FWGS's open freevgui. freevgui.patch (webassembly), freevgui-h9-scheme.patch: H9's purple scheme, and freevgui-h9-fonts.patch: the fonts in ts\resource\fonts registered for the game alone, and fonts.txt there mapping the faces the game asks for onto them (see docs\CUSTOM_FONT.txt)." "Those six colours are all that H9's patched GoldSrc vgui.dll changes (18 bytes, see Half-Life\vgui.dll.patch); the textschemes, HUD and menu colours live in ts\, not here." || exit /b 1
call :dllpatch "HAVOC 9.exe" "game_launch" "" "The launcher, game_launch's own xash3d.exe target, copied in under H9's name by this script rather than renamed at the source. Its icon comes from game_launch\havoc9.ico (game.rc), the same picture as ts\game.ico. engine-h9-largeaddress.patch links it /LARGEADDRESSAWARE (game_launch\wscript): on 64-bit Windows the process, the game or a dedicated server, has 4 GB of address space instead of 2; the DLLs it loads need nothing." "" || exit /b 1

echo   engine !HEAD! installed into %H9%
exit /b 0

:dllpatch
REM %1 = the DLL, %2 = its paths in xash3d-fwgs or "", %3 = its submodule or "",
REM %4 = what it is and which patches went into it, %5 = one more line, MORE for the variable, or "".
REM The diff is taken from the working tree, not from HEAD, so the patch holds what the DLL was
REM built from, committed or not. Staging goes through a temporary index, so the real index of
REM xash3d-fwgs is never touched. Each build adds a block to the patch history: when it was made,
REM the working tree status and the commits on h9 that touch these paths, all read from git.
REM dllmerge.ps1 folds the new file into the one beside the DLL, so nothing already in it is removed.
set "FINAL=%H9%\%~1.patch"
set "OUTP=%FINAL%.new"
> "%OUTP%" echo H9XASH %~1 -- built from patched source by TSM\xash3d-h9-patches\xash.bat
>> "%OUTP%" echo.
REM through a variable: the text has < and > in it
set "WHAT=%~4"
>> "%OUTP%" echo !WHAT!
if "%~5"=="MORE" >> "%OUTP%" echo !MORE!
if not "%~5"=="" if not "%~5"=="MORE" >> "%OUTP%" echo %~5
>> "%OUTP%" echo.
>> "%OUTP%" echo Below is the whole source change, paths from the xash3d-fwgs root; "git apply" replays it on a clone.
>> "%OUTP%" echo.
>> "%OUTP%" echo The notes above were written by an earlier build and are kept as they were. The history below is the record
>> "%OUTP%" echo of each build, read from git when that build was made. The newest block describes the diff at the end.
>> "%OUTP%" echo.
>> "%OUTP%" echo == Patch history ==
>> "%OUTP%" echo Generated %DATE% %TIME%, from branch h9 at !HEAD!, upstream FWGS master !BASE!:
>> "%OUTP%" echo Working tree status for these paths (anything listed is not committed, and is in the diff):
if not "%~2"=="" git -C "%FWGS%" status --short -- %~2 >> "%OUTP%"
if not "%~3"=="" git -C "%FWGS%\%~3" status --short >> "%OUTP%"
>> "%OUTP%" echo Commits on h9 since upstream that touch these paths, oldest first:
if not "%~2"=="" git -C "%FWGS%" log --reverse --format="%%h %%ad %%s" --date=short %PIN%..HEAD -- %~2 >> "%OUTP%"
set "SUBBASE="
if not "%~3"=="" for /f %%c in ('git -C "%FWGS%" rev-parse %PIN%:%~3 2^>nul') do set "SUBBASE=%%c"
if defined SUBBASE >> "%OUTP%" echo In %~3, since its upstream commit %SUBBASE%:
if defined SUBBASE git -C "%FWGS%\%~3" log --reverse --format="%%h %%ad %%s" --date=short %SUBBASE%..HEAD >> "%OUTP%"
>> "%OUTP%" echo.
if not "%~2"=="" call :workdiff %~2 >> "%OUTP%"
if defined SUBBASE call :workdiffsub "%~3" !SUBBASE! >> "%OUTP%"
REM xash.dll has a second patched submodule, mbedTLS
if /i "%~1"=="xash.dll" for /f %%c in ('git -C "%FWGS%" rev-parse %PIN%:3rdparty/mbedtls/mbedtls 2^>nul') do call :workdiffsub "3rdparty/mbedtls/mbedtls" %%c >> "%OUTP%"
powershell -NoProfile -ExecutionPolicy Bypass -File "%XASH%\dllmerge.ps1" "%FINAL%" "%OUTP%" || exit /b 1
exit /b 0

:workdiff
REM Diffs the paths given in the call against PIN, the pinned engine commit. The working tree is staged into
REM a temporary index first, so files not yet committed, new ones included, are in the diff;
REM backups (*.bak_*) beside the sources are left out.
set "TMPIDX=%TEMP%\h9idx-%RANDOM%%RANDOM%.idx"
set "GIT_INDEX_FILE=%TMPIDX%"
git -C "%FWGS%" read-tree HEAD && git -C "%FWGS%" add -A -- %* ":(exclude,glob)**/*.bak_*" && git -C "%FWGS%" diff --cached %PIN% -- %*
set "GIT_INDEX_FILE="
del "%TMPIDX%" 2>nul
exit /b 0

:workdiffsub
REM The same for a submodule, against the commit the pinned engine commit (PIN) records for it.
set "TMPIDX=%TEMP%\h9idx-%RANDOM%%RANDOM%.idx"
set "GIT_INDEX_FILE=%TMPIDX%"
git -C "%FWGS%\%~1" read-tree HEAD && git -C "%FWGS%\%~1" add -A -- . ":(exclude,glob)**/*.bak_*" && git -C "%FWGS%\%~1" diff --cached --src-prefix=a/%~1/ --dst-prefix=b/%~1/ %2
set "GIT_INDEX_FILE="
del "%TMPIDX%" 2>nul
exit /b 0

:patch
REM %1 = the repository, %2 = the patch.
REM H9_SKIP_PATCH_VERIFY=1: the tree is already patched and some patch overlaps lines an earlier one added (so neither check below can pass):
REM nothing is checked or applied. A fresh clone needs it unset. See patches\PATCH_CHANGELOG.md, 2026-11-16.
if defined H9_SKIP_PATCH_VERIFY (echo   skipped   %~nx2 ^(H9_SKIP_PATCH_VERIFY^)& exit /b 0)
git -C %1 apply --reverse --check %2 >nul 2>&1 && (echo   in place  %~nx2& exit /b 0)
REM Plain apply first: when the region's text already sits in the tree exactly as
REM the patch's pre-image (a patch updated here by hand before its commit), the
REM blob-level --3way pre-image check can never match. --3way stays as the
REM fallback for a checkout drifted from the base the patch was written against.
git -C %1 apply %2 >nul 2>&1 || git -C %1 apply --3way %2 >nul 2>&1 || (echo [ERROR] %~nx2 does not apply to %~1 -- resolve it by hand& exit /b 1)
echo   applied   %~nx2
exit /b 0


REM ===========================================================================
:commands
REM ts\commands.cfg is the game copy of COMMANDS.txt, so "exec commands" prints the
REM command reference. It is rebuilt from COMMANDS.txt on every assemble and assets run.
echo --- commands.cfg from COMMANDS.txt ---
powershell -NoProfile -ExecutionPolicy Bypass -File "%TSM%\make_commands_cfg.ps1"
if errorlevel 1 exit /b 1
exit /b 0

:confonts
REM The console and chat font: ts\font0/1/2_cp1252.fnt, drawn by tools\make_con_fonts.py from
REM the "console" line of the overlay's ts\resource\fonts\fonts.txt (docs\CUSTOM_FONT.txt). Rebuilt
REM on every assemble and assets run, so editing that line and exporting is all a font change
REM takes. Without Python and Pillow the fonts already in the overlay stay as they are.
echo --- console fonts from ts\resource\fonts\fonts.txt ---
if not exist "%TSM%\tools\make_con_fonts.py" (
    echo   [WARN] no tools\make_con_fonts.py here: the console fonts stay as they are
    exit /b 0
)
where py >nul 2>nul
if errorlevel 1 (
    echo   [WARN] no py launcher: the console fonts stay as they are
    exit /b 0
)
py -3 "%TSM%\tools\make_con_fonts.py"
if errorlevel 1 exit /b 1
exit /b 0

:assemble
echo --- assemble: %H9% ---
if not exist "%TSM%\ts3.0\ts\liblist.gam" (
    echo [ERROR] no stock TS 3.0 at %TSM%\ts3.0\ts -- install ts-3-final.exe there
    exit /b 1
)

REM reTS: drops mp.dll/client.dll into reTS\binaries\ts\. Build from source here: the source
REM tree carries the local ts_matchmode patches (the melee disarm), and dlls/rets_api.cpp now
REM answers interface 5 as well as 6, so the shipped reTSX module works with it. The standalone
REM script still defaults to release_binaries; see build-win32-dropin.ps1.
set "RETS_REBUILD=1"
powershell -NoProfile -ExecutionPolicy Bypass -File "%TSM%\reTS\scripts\build-win32-dropin.ps1"
if errorlevel 1 exit /b 1

if not exist "%TSM%\reTS\binaries\ts" (
    echo [ERROR] no reTS at %TSM%\reTS\binaries
    exit /b 1
)
if not exist "%TSM%\export\ts\maps" (
    echo [ERROR] no H9TE client at %TSM%\export\ts -- run build.bat first
    exit /b 1
)

REM Robocopy codes 0-7 are success, 8 and up are failure.

REM 1. Stock TS 3.0 -- only files H9XASH does not have yet. The base never changes,
REM    and this way a re-run neither undoes the layers above it nor resets the
REM    config.cfg Xash keeps your settings in. liblist.gam keeps its 2007 date,
REM    which keeps Xash from regenerating gameinfo.txt over the overlay's.
robocopy "%TSM%\ts3.0\ts" "%H9%\ts" /E /XC /XN /XO /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 exit /b 1
echo   1 stock TS 3.0

REM 2. reTS: client.dll, mp.dll, delta.lst. addons\ is Metamod/AMXX, server-side.
robocopy "%TSM%\reTS\binaries\ts" "%H9%\ts" /E /XD addons /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 exit /b 1
echo   2 reTS

REM 3. The H9TE client. cl_dlls\ is left out on purpose: its client.dll carries the
REM    Steam-only binary cloak patch, and on Xash the engine does that job
REM    (engine-h9-cloak.patch) -- so reTS's own client.dll from layer 2 stays.
REM    mp.dll is left out too: export\ts\dlls holds the GoldSrc package's server DLL,
REM    which can be an older pair (export.bat takes reTS\binaries\goldsrc\ while it
REM    exists, docs\PLAYER_LIMIT_128.txt), so reTS's own mp.dll from layer 2 stays.
REM    game.cfg, server.cfg and listenserver.cfg are left out as well: export\ts holds the
REM    GoldSrc package's, whose mp_teamlist names its teams "msr;insurgents;spectator",
REM    and H9XASH names them in full. Its own three are the overlay's (layer 4), and only there.
robocopy "%TSM%\export\ts" "%H9%\ts" /E /XD addons cl_dlls /XF mp.dll mp.dll.patch game.cfg server.cfg listenserver.cfg /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 exit /b 1
echo   3 H9TE client

REM 4. The Xash overlay.
call :commands || exit /b 1
call :confonts || exit /b 1
robocopy "%XASH%\overlay" "%H9%" /E /XF networking.ini terms_seen.ini /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 exit /b 1
REM networking.ini and terms_seen.ini are the player's files once they exist: a fresh install gets the template,
REM and a rebuild keeps whatever was edited there.
if not exist "%H9%\networking.ini" copy /y "%XASH%\overlay\networking.ini" "%H9%\" >nul
if not exist "%H9%\terms_seen.ini" copy /y "%XASH%\overlay\terms_seen.ini" "%H9%\" >nul
echo   4 Xash overlay
exit /b 0


REM ===========================================================================
:assets
REM Layers 3 and 4 again, on every export: new and changed sounds, sprites, maps,
REM resource and textschemes reach H9XASH as they reach the Steam install. /XO keeps
REM any file that is NEWER in H9XASH -- edits made there, and what the game writes as
REM it runs -- so only what TSM changed since goes in.
echo --- assets: %H9% ---
if not exist "%TSM%\export\ts\maps" (
    echo [ERROR] no H9TE client at %TSM%\export\ts -- run build.bat first
    exit /b 1
)
REM As in layer 3 above, the GoldSrc game.cfg, server.cfg and listenserver.cfg stay out: H9XASH's
REM three come from the overlay alone, so a newer Steam copy can never reach H9XASH.
robocopy "%TSM%\export\ts" "%H9%\ts" /E /XO /XD addons cl_dlls /XF mp.dll mp.dll.patch game.cfg server.cfg listenserver.cfg /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 exit /b 1
echo   3 H9TE client
call :commands || exit /b 1
call :confonts || exit /b 1
robocopy "%XASH%\overlay" "%H9%" /E /XO /XF networking.ini terms_seen.ini /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 exit /b 1
if not exist "%H9%\networking.ini" copy /y "%XASH%\overlay\networking.ini" "%H9%\" >nul
if not exist "%H9%\terms_seen.ini" copy /y "%XASH%\overlay\terms_seen.ini" "%H9%\" >nul
echo   4 Xash overlay
exit /b 0

REM ===========================================================================
:addons
REM 6. Hosting H9 matches: Metamod, AMXX with H9's plugins and configs, and RCBot,
REM    copied from the live install -- where build.bat deploys ts_matchmode -- so
REM    H9XASH runs it exactly as the Steam TS install does. Its logs\ stay behind,
REM    and so does rcbot's bot_playerids.ini, which is the live server's own state.
REM
REM    ts_advertise.cfg is not copied: the live one holds the Discord bot token, and a
REM    local test server would post its matches to Discord. H9XASH gets TSM's empty
REM    template, once -- the plugin loads and stays unconfigured until a token is put in
REM    H9XASH's own copy, which is never overwritten. h9_presence.cfg likewise: the live
REM    one holds that server's h9web presence key, and a local server reporting with it
REM    would report its players as the live server's. H9XASH gets h9_presence.cfg.example
REM    as its h9_presence.cfg, once, and never over its own. data\h9_presence.key stays
REM    behind for the same reason: it is the live server's enrolled key, and an H9XASH
REM    dedicated server enrolls with its own. h9_p2p.cfg and the h9_p2p_ files the plugin and
REM    the helper write into data\ stay behind too: they are one machine's own settings and state.
REM    Metamod's plugins.ini stays behind as well: H9XASH's own lists EntMod and HookMod, which only H9XASH carries,
REM    and the Steam install's older file would take them out of every build and every official preset.
if not exist "%HLROOT%\ts\addons\metamod\dlls\metamod.dll" (
    echo   [WARN] no Metamod at %HLROOT%\ts\addons -- H9XASH cannot host H9 matches,
    echo          and its gameinfo.txt loads Metamod: point gamedll at dlls/mp.dll
    exit /b 0
)
robocopy "%HLROOT%\ts\addons" "%H9%\ts\addons" /E /XD logs /XF "%HLROOT%\ts\addons\metamod\plugins.ini" ts_advertise.cfg h9_presence.cfg h9_presence.key h9_p2p.cfg h9_p2p_state.txt h9_p2p_cmd.txt h9_p2p_out.txt h9_p2p_helper.pid /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 exit /b 1
if not exist "%H9%\ts\addons\amxmodx\configs\ts_advertise.cfg" copy /y "%TSM%\ts_advertise.cfg" "%H9%\ts\addons\amxmodx\configs\" >nul
if exist "%TSM%\h9_presence.cfg.example" if not exist "%H9%\ts\addons\amxmodx\configs\h9_presence.cfg" copy /y "%TSM%\h9_presence.cfg.example" "%H9%\ts\addons\amxmodx\configs\h9_presence.cfg" >nul
robocopy "%HLROOT%\rcbot" "%H9%\rcbot" /E /XF bot_playerids.ini /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 exit /b 1
echo   6 Metamod, AMXX ^(ts_matchmode^) and RCBot from %HLROOT%
exit /b 0
