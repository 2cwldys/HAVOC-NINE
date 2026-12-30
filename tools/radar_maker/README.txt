H9 RADAR MAKER
==============

THE PROGRAM:  tools\radar_maker\dist\H9RadarMaker\H9RadarMaker.exe

  Drag a .bsp (or a .map, or several) onto H9RadarMaker.exe in Explorer, or open it and drop the maps on its window, or press
  Add maps... and browse. It draws each map, shows the picture, and has two buttons: Save next to map (writes <map>.spr,
  <map>.txt and <map>_overview.png beside the map) and Install into game (puts the .spr and .txt in the game's gfx\overviews).
  Nothing to install: the folder dist\H9RadarMaker is the whole program (zip it to hand it on).

  No dist folder yet? It is built, not kept in git: run setup.cmd --build once, then build.cmd (section 8).

On a Strategy map (h9_st_*) the game draws a picture of the map under the radar at the top right, under the commander's minimap and
in the Strategy window's MAP tab; on a roleplay or adventure map it lies under the radar at the top left (docs\ARP_RADAR.txt), by
floor when the map has a picture for each level (section 3). That picture is two small files per map, and a few more with levels. This program makes them from the compiled map (.bsp) or
its source (.map), in a few seconds. It needs no Python, no Node and no network; from source it needs Python 3.10+ with numpy and
Pillow (setup.cmd installs them into .venv here).

  H9RadarMaker.exe       the window (drop maps on it)
  h9radar.exe            the same program on the command line: h9radar make <maps> [options]   (CLI.txt)
  h9radar.exe describe   tells in words how a map is built: its levels, what lies over what, the ways between, the places on it
  AGENTS.md              for an AI agent (and anybody else) who has to understand a huge map stacked on itself, or make its radar
  run.cmd / run.sh       the window from source (after setup.cmd / setup.sh)
  test_radar.py          the tests, no game needed: .venv\Scripts\python test_radar.py


1. THE FILES
------------

  ts\gfx\overviews\<map>.spr   the picture: a sprite of one 8-bit frame (256 colours), north up, square
  ts\gfx\overviews\<map>.txt   where the picture lies in the world, two lines:
                                 edge <units>        half the square's side
                                 centre <x> <y>      the square's middle (left out when it is 0 0)

With a picture per level (--floors) also:

  ts\gfx\overviews\<map>_l0.spr, <map>_l1.spr ...   one picture for each level, 0 the lowest, at most 8, the same square
  ts\gfx\overviews\<map>.lvl                        which level a spot belongs to (core\levels.py says how it is written)

<map> is the map's file name without .bsp (h9_st_rustwater). A map without the two files plays the same with a plain dark radar.
The client reads them once a map; the game shows them on h9_st_ maps, and those of a roleplay or adventure map on its own radar. <map>_overview.png is the same picture in full colour, to look
at; it is not shipped.


2. MAKING THEM, STEP BY STEP
----------------------------

  1. Compile the map as usual (or keep its .map at hand: a .map works too, without baked light or interiors).
  2. Drag the .bsp onto H9RadarMaker.exe. The window opens with the map drawn (a few seconds; the log at the bottom says what it
     found: textures, the square, the storeys players reach).
  3. Look at the picture: bases, roads and buildings where they should be, north up. Change the options and press Make overview
     to draw it again.
  4. Save next to map, then Install into game. Install finds the game by itself (the mod folder the map is in, or the H9XASH\ts the
     program sits under); Game folder... picks another. It asks before replacing a map's overview that is already there.
  5. Check it in the game (section 4), then ship it (section 5).

Several maps: drop them all, then Make and save all. From the command line (CLI.txt):

  h9radar make H9XASH\ts\maps\h9_st_mymap.bsp --install
  h9radar make mymap.bsp --style tactical --size 2048 --out C:\temp\radar
  h9radar make mymap.bsp --floors          and one picture per level (section 3)
  h9radar describe mymap.bsp               the map in words
  h9radar make mymap.bsp --roofs           the roofs, as from the sky


3. WHAT IT DRAWS, AND THE OPTIONS
---------------------------------

It reads GoldSrc version 30 maps and Xash3D's BSP2 (big worlds too), and .map sources in the Valve 220 and the standard format. For
every point it draws a surface that faces up: sky, clip, trigger, null, nodraw, origin, hint and skip faces are left out, and so are
trigger_* and other volume entities and invisible brush entities; walls, doors, func_wall, func_illusionary and the like are drawn.
Textures come from the map itself, then from the WADs its worldspawn names (looked for beside the map, in its mod folder, valve
beside it and the game the program sits in), then from every other WAD there; a texture still missing is coloured by its name (grass
green, sand tan, road dark grey ...). The map's baked light shades it, the relief is lit from the north-west with the sun's shadows,
faint contour lines follow the height, the foot of every wall and the edge between two textures are drawn so roads and buildings read,
and water (! and * textures, func_water) is drawn as water, deeper darker. A dark map is brightened so it reads.

INSIDE THE BUILDINGS (Interiors, the default for a .bsp). The program works out where players can stand: every floor, tried with the
player's own hull from the compiled map (headroom, walls, clip brushes), then followed from the spawn points step by step (stairs,
drops, a jump up onto a crate). At each point it draws the highest floor players reach under a roof, so a warehouse shows its floor,
crates and doorways, and a roof players can walk on gives way to the rooms under it. Walls cut through are dark lines, so rooms read;
a roof is a light veil of its colour with its edge drawn, so you still see where the buildings are. Open ground looks as from the sky.
A wall standing in the open keeps its top. A .map has no player hull, so its overview shows the roofs.

  A picture per level (--floors) writes a sprite <map>_l0.spr and the same in full colour, <map>_level0.png, for the lowest level, _l1
  for the one above, and so on, and <map>.lvl. A level is not a count of storeys at each spot: floors that lead into one another
  belong together (a street with its pavements, ramps and the rooms off it), and what lies over them is another level. So a street and
  the street under it are two levels, and a ramp does not cut a room in two. At most 8; a map with more storeys has near ones share a
  level. In a level's picture its own rooms are bright and what lies under it is dim. "Sprite shows" (--level n) puts level n in the
  one picture instead of the cutaway. Roofs (--roofs) draws the map from the sky.

THE SQUARE. The program finds where players can go and leaves out the scenery beyond, small far-off parts (spectator boxes, test
rooms) and the void; it centres the square on what is left and adds a margin into which the sprite's edge fades.

  Size                256, 512, 1024 (default, about 1 MB) or 2048
  View                Interiors (the cutaway) or Roofs                        --interiors / --roofs
  Style               Terrain (textures, light, relief, shadows) or Tactical (flat colours, hard outlines, height bands)
  Sprite shows        the cutaway, or one level                               --level <n>
  A picture per level                                                         --floors
  Edge                half the square's side in units; blank: the map's        --edge <units>
  Centre              the square's middle, x,y; origin: 0,0 (section 6)        --centre <x,y | origin>
  Baked light, Shadows, Keep far-off parts                                    --no-light, --no-shadows, --all-parts
  (command line only) --margin, --zmax/--zmin (leave out what is above/below a height), --wad <file|folder>, --name, --out, --game


4. CHECKING IT IN THE GAME
--------------------------

  1. Start the map (h9_st_ name) with the files in ts\gfx\overviews.
  2. Turn the radar north-up so it is easy to compare: cl_h9_st_radar_rotate 0.
  3. Stand somewhere you know: a base's corner, a crossroads, a bridge. Your arrow in the middle of the radar must sit on that place
     in the picture. Walk along a road: the picture moves with you.
  4. Open the Strategy window's MAP tab: the whole map, your arrow where you are.
  If it is off, see section 7.


5. WHAT TO SHIP
---------------

  * HAVOC 9's own maps: commit H9XASH\ts\gfx\overviews\<map>.spr and <map>.txt with the map. The release ZIP and the updater take
    every file of H9XASH, so nothing else lists them.
    With levels: <map>.lvl and every <map>_l<n>.spr as well (--install copies all of them, and takes away those of a level that is
    gone).
  * A server running a map players may not have: add all of them to the map's <map>.res beside the .bsp, so the server sends them with the
    map:
        gfx/overviews/<map>.spr
        gfx/overviews/<map>.txt
  * Make them again whenever the map's layout changes, and ship the new pair together.


6. MAPS NOT ROUND THE WORLD'S ORIGIN
------------------------------------

A map is rarely centred on 0,0. The program squares the picture round the map's own middle and writes a "centre" line, so a small map
off to one side still fills the radar. client.dll reads that line since item 230 (December 2026). An older client ignores it and would
draw the picture shifted: for one, make the files with Centre origin (the square round 0,0, as large as the farthest point needs: the
map then fills less of it). A .txt without a centre line (h9_st_rustwater's) means 0,0, as it always did.


7. TROUBLESHOOTING
------------------

  The radar is blank (plain dark)
    - The overview is drawn on Strategy maps (h9_st_) and on roleplay and adventure maps with arp_h9_radar 1; in no other mode.
    - Both files must be in ts\gfx\overviews and named exactly as the map (h9_st_mymap.spr, .txt).
    - The .txt must have "edge" from 256 to 131072. Open it and look.
    - On a server: are both in the map's .res, and does the server have them where the .res says?
  The picture is misaligned
    - Shifted: an older client and a "centre" line (section 6): use Centre origin.
    - Off by a scale: the .txt and the .spr are from different runs. Ship them as a pair.
    - Out of date: the map was moved or rebuilt. Make them again from the new .bsp.
  Too dark, too bright, too busy
    - Style Tactical draws flat colours and hard outlines; untick Baked light.
  The radar shows the wrong floor, or two floors in one picture
    - h9radar describe <map> --at x,y,z says which level the tool gives a spot (cl_showpos 1 shows where you stand). A map with more
      storeys than 32 levels has near ones share one. AGENTS.md, "Known traps".
    - <map>.lvl and the _l<n>.spr are from different runs. Ship them together.
  Only roofs show, not the floors under them
    - Interiors needs the compiled map (.bsp) and a spawn point: the log says "interiors: ...". A building players cannot get into
      stays a roof. "Sprite shows" picks a storey; --zmax <height> leaves out everything above a height.
  A building's inside shows where you wanted its roof
    - View Roofs.
  Grey or odd colours
    - The WADs were not found: the log says which. Give them with --wad <file or folder>, put them beside the map, or compile the map
      with its textures inside (-wadinclude).
  The square is too large (sky shell, scenery) or cuts something off
    - Keep far-off parts keeps everything; Edge and Centre set the square by hand.
  Dropping maps on the window does nothing
    - Windows will not pass a drop from a program run as administrator to one that is not (or the other way): drop them on the exe,
      or use Add maps.


8. BUILDING THE PROGRAM
-----------------------

    setup.cmd --build    make .venv here, with numpy, Pillow and PyInstaller            (setup.sh --build on Linux)
    build.cmd            the tests, then dist\H9RadarMaker (about 75 MB), then its --selftest   (build.sh)
    run.cmd              the window from source, without building                       (run.sh)

  dist\ and .venv\ are not kept in git. build.cmd <folder> builds elsewhere. The build is made for the system it is built on.
  h9radar --selftest makes two small compiled maps and a .map, draws them and checks the picture lands where the client's transform
  puts it; build.cmd runs it on the built copy and stops if it fails.

TESTING THE WINDOW without a hand on the mouse: H9RADAR_SCRIPT names a file of steps (ui\script.py), e.g.

    set H9RADAR_SCRIPT=steps.txt
    dist\H9RadarMaker\H9RadarMaker.exe C:\game\ts\maps\ts_metro.bsp

  with steps.txt holding lines such as: wait / shot 1.png / save / install C:\scratch\game / shot 2.png / quit.

How it works: core\bspfile.py reads the files, core\raster.py draws (the reach of the player hull, the storeys, the picture),
core\levels.py joins the floors into levels, core\describe.py puts a map into words, core\overview.py writes the sprites and the .txt, ui\ is the window (the look of the other H9 tools). The client's side:
docs\STRATEGY.txt 15.9 (client.dll items 186 and 230) and docs\ARP_RADAR.txt (item 398). The old pipeline for h9_st_rustwater (export-map\st_overview.mjs and
tools\strategy\overview_sprite.py) made its overview from its plan.mjs; this program needs only the map.
