HAVOC 9 RADAR MAKER -- a map's overview for the Strategy radar, from the map itself
==================================================================================

On a Strategy map (h9_st_*) the game draws a picture of the map under the radar at the top right, under
the commander's minimap and in the Strategy window's MAP tab. That picture is two small files per map.
This tool makes them from the compiled map (.bsp) or its source (.map), in a second or two.

  radar.bat            drop maps on it (one or more .bsp or .map files)
  h9radar.mjs          the tool itself: node h9radar.mjs <map> [options]
  h9radar.test.mjs     its test, no game needed: node --test tools\radar\h9radar.test.mjs

It needs Node.js 18 or later (https://nodejs.org) and nothing else: no packages, no network.


1. THE FILES
------------

  ts\gfx\overviews\<map>.spr   the picture: a sprite of one 8-bit frame (256 colours), north up, square
  ts\gfx\overviews\<map>.txt   where the picture lies in the world, two lines:
                                 edge <units>        half the square's side
                                 centre <x> <y>      the square's middle (left out when it is 0 0)

<map> is the map's file name without .bsp (h9_st_rustwater). A map without the two files plays the same
with a plain dark radar. The client reads them once a map; the game shows them on h9_st_ maps.

The tool also writes <map>_overview.png, the same picture in full colour, to look at. It is not shipped.


2. MAKING THEM, STEP BY STEP
----------------------------

  1. Compile the map as usual (or keep its .map at hand: a .map works too, without baked light).
  2. Drop the .bsp on tools\radar\radar.bat. A window shows what it found and where it wrote:
     <map>.spr, <map>.txt and <map>_overview.png, beside the .bsp.
  3. Open <map>_overview.png and look: the bases, roads and buildings where they should be, north up.
  4. Put the .spr and .txt in ts\gfx\overviews\. From the command line --install does it:

       node tools\radar\h9radar.mjs H9XASH\ts\maps\h9_st_mymap.bsp --install

     (--install puts them in the mod folder the map is in, <mod>\gfx\overviews, or with --game <folder>
     in that one; a map elsewhere goes into this repository's H9XASH\ts.)
  5. Check it in the game (section 4), then ship it (section 5).

More examples:

  node tools\radar\h9radar.mjs mymap.bsp                         beside the map, 1024 pixels, "terrain"
  node tools\radar\h9radar.mjs mymap.bsp --style tactical        flat colours, hard outlines, height bands
  node tools\radar\h9radar.mjs mymap.map --wad C:\mywads         a .map, with textures from those WADs
  node tools\radar\h9radar.mjs mymap.bsp --size 2048 --out C:\temp\radar
  node tools\radar\h9radar.mjs mymap.bsp --zmax 400              under the roofs: only what is below z 400
  radar.bat ts_metro.bsp ts_bikini.bsp                           several at once


3. WHAT IT DOES, AND THE OPTIONS
--------------------------------

It reads GoldSrc version 30 maps and Xash3D's BSP2 (big worlds too), and .map sources in the Valve 220
and the standard format. It draws, for every point, the highest surface that faces up: sky, clip, trigger,
null, nodraw, origin, hint and skip faces are left out, and so are trigger_* and other volume entities and
invisible brush entities; walls, doors, func_wall, func_illusionary and the like are drawn. Textures come
from the map itself, then from the WADs its worldspawn names (looked for beside the map, in its mod folder,
valve beside it and this repository's H9XASH), then from every other WAD there; a texture still missing is
coloured by its name (grass green, sand tan, road dark grey ...). The map's baked light shades it, the
relief is lit from the north-west with the sun's shadows, faint contour lines follow the height, the foot
of every wall is darkened so buildings read, and water (! and * textures, func_water) is drawn as water,
deeper darker. A dark map is brightened so it reads.

The square: the tool finds where players can go (from the spawn points, through the player hull: walls,
clip brushes and the map's edge stop it) and leaves out the scenery beyond, small far-off parts (spectator
boxes, test rooms) and the void; it centres the square on what is left and adds a margin into which the
sprite's edge fades. It prints what it kept and left out.

  --out <folder>          write there instead of beside the map
  --install               also copy the .spr and .txt into <game>\gfx\overviews
  --game <folder>         the mod folder for --install (and more WADs)
  --size <pixels>         256, 512, 1024 (default) or 2048. 1024 is about 1 MB.
  --style terrain|tactical
  --edge <units>          half the square's side, fixed
  --centre <x>,<y>        the square's middle, fixed; --centre origin keeps it at 0,0 (section 6)
  --margin <units>        room round the map instead of the default
  --zmax <z>, --zmin <z>  leave out surfaces above / below that height (a floor of a building)
  --all-parts             keep everything: the scenery, far-off rooms
  --no-light              ignore the baked light
  --no-shadows            no sun shadows
  --wad <file|folder>     more WADs (may be given more than once)
  --name <name>           the files' name, when it is not the map's file name


4. CHECKING IT IN THE GAME
--------------------------

  1. Start the map (h9_st_ name) with the files in ts\gfx\overviews.
  2. Turn the radar north-up so it is easy to compare: cl_h9_st_radar_rotate 0.
  3. Stand somewhere you know: a base's corner, a crossroads, a bridge. Your arrow in the middle of the
     radar must sit on that place in the picture. Walk along a road: the picture moves with you.
  4. Open the Strategy window's MAP tab: the whole map, your arrow where you are.
  If it is off, see section 7.


5. WHAT TO SHIP
---------------

  * HAVOC 9's own maps: commit H9XASH\ts\gfx\overviews\<map>.spr and <map>.txt with the map. The release
    ZIP and the updater take every file of H9XASH, so nothing else lists them.
  * A server running a map players may not have: add both to the map's <map>.res beside the .bsp, so
    the server sends them with the map:
        gfx/overviews/<map>.spr
        gfx/overviews/<map>.txt
  * Make them again whenever the map's layout changes, and ship the new pair together.


6. MAPS NOT ROUND THE WORLD'S ORIGIN
------------------------------------

A map is rarely centred on 0,0. The tool squares the picture round the map's own middle and writes a
"centre" line, so a small map off to one side still fills the radar. client.dll reads that line since
item 230 (December 2026). An older client ignores it and would draw the picture shifted: for one, make
the files with --centre origin (the square round 0,0, as large as the farthest point needs: the map then
fills less of it). A .txt without a centre line (h9_st_rustwater's) means 0,0, as it always did.


7. TROUBLESHOOTING
------------------

  The radar is blank (plain dark)
    - The map's name must begin with h9_st_: the overview is drawn on Strategy maps only.
    - Both files must be in ts\gfx\overviews and named exactly as the map (h9_st_mymap.spr, .txt).
    - The .txt must have "edge" from 256 to 131072. Open it and look.
    - On a server: are both in the map's .res, and does the server have them where the .res says?
  The picture is misaligned
    - Shifted: an older client and a "centre" line (section 6): use --centre origin.
    - Off by a scale: the .txt and the .spr are from different runs. Ship them as a pair.
    - Out of date: the map was moved or rebuilt. Make them again from the new .bsp.
  Too dark, too bright, too busy
    - --style tactical draws flat colours and hard outlines; --no-light drops the baked light.
  Only roofs show, not the floors under them
    - --zmax <height> leaves out everything above that height: a floor at a time.
  Grey or odd colours
    - The WADs were not found: the window says which. Give them with --wad <file or folder>, or compile
      the map with its textures inside (-wadinclude).
  The square is too large (sky shell, scenery) or cuts something off
    - --all-parts keeps everything; --edge and --centre set the square by hand.

Old pipeline: export-map\st_overview.mjs and tools\strategy\overview_sprite.py made h9_st_rustwater's from
its plan.mjs; this tool needs only the map. docs\STRATEGY.txt 15.9 is the overview in the client.
