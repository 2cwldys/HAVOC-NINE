XASH BSP VIEWER -- a map in 3D in the browser, as one program
==============================================================

SMAK's map viewer (SMAK/cli/viewer, "smak map-viewer") made a program of its own. It reads what the usual BSP
viewers refuse: Xash3D's large maps and BSP2 (adv_space_asteroid, the Hive), as well as Half-Life's own maps and a
map's source (.map). It shows the map textured and lit, with its entities as their models; the mouse and the keys
walk through it. The page reloads by itself when the map is compiled again.

  xash_bspviewer.exe                        a window asks for the map
  xash_bspviewer.exe <map.bsp | map.map>    or drop the map on the program
      --game <folder>    another folder for textures and models (more than one may be given)
      --port <n>         8099 unless taken; the next free one is used
      --no-open          do not open the browser (the address is printed)

Textures and models come from the map's own game: a map in <mod>\maps uses the mod and valve beside it. A map
anywhere else uses the H9XASH found over its folder, or over the program's.

It opens in the default browser: the one Windows has for http links (newer Windows 11 keeps that choice in
UserChoiceLatest, which is read first). Edge, Chrome, Brave, Vivaldi and other Chromium browsers show it in a
window of its own, with no tabs and no address bar, and closing that window ends the program (that window keeps
a browser profile of its own in the temp folder). The program goes by the page, which asks it something every
second, and not by the browser program it started, which may end at once and leave the window to another one.
Opera and Opera GX open it in a new window of the user's own Opera (with a profile of its own they show their
welcome page instead), Firefox in a new window, others in a tab: then the program runs until its console window
is closed.

MAKING THE PROGRAM

  build.cmd       or: node tools\xash_bspviewer\build.mjs        dist\xash_bspviewer.exe, about 100 MB
  --out <file>    builds it elsewhere, while the one in dist\ is open and cannot be replaced

  Needs Node 25.5 or later and nothing else: no package is fetched. The program is Node itself with the viewer and
  the 38 files of SMAK it uses inside it (Node's single executable applications); a module hook loads them from the
  program. It is made for the system it is built on (a Linux build on Linux). dist\ and build\ are not kept in git.
  After SMAK changes, build it again. If SMAK changes how its viewer reads its page, build.mjs stops and says so.

Without making it: node tools\xash_bspviewer\xash_bspviewer.mjs <map> (the same program, from the repository).
