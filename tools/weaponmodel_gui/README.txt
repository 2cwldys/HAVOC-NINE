H9 WEAPON MODEL MAKER
=====================

A window that turns any weapon mesh into the three models a Specialists 3.0 weapon needs, and lets you put the weapon into the
hands by hand before it is written:

    v_<name>.mdl   the view model, the weapon in the first person arms
    p_<name>.mdl   the player model's weapon, carried by a player's hand in third person
    w_<name>.mdl   the world model, the weapon lying on the ground

Pick a mesh, pick a donor weapon, drag the weapon into the hands in the PLACE tab, press BUILD AND SAVE. What is written is exactly
where the weapon sits in the viewer. Nothing else to install: the donors, the viewer and a player model are inside.


RUNNING IT
----------
    setup.cmd        make .venv and install numpy and Pillow           (setup.sh on Linux)
    run.cmd          open the window                                    (run.sh)
    build.cmd        build the standalone H9WeaponModelMaker folder     (build.sh)

    py -3 h9weaponmodel.py --check      say what was found and exit
    py -3 h9weaponmodel.py --selftest   read every format, build a test weapon on every donor, check it, exit
    py -3 h9weaponmodel.py --licenses   print the licenses of everything that ships with it

    h9wm make rifle.fbx --name rifle --family ak47 --out D:\models        the whole job without the window (h9wm.exe in the
                                                                           built folder, h9wm.py from source). CLI.txt is the manual.

The built folder needs no Python. --selftest is what build.cmd runs on the finished copy.


WHAT IT READS
-------------
.glb  .gltf  .obj (with its .mtl)  .fbx (binary or text)  .stl  .ply  .dae  and a GoldSrc .mdl
A stock Specialists weapon (the Stock box in the WEAPON tab, or any v_/p_/w_ .mdl) loads its weapon triangles and pictures, without the arms,
so you can try it on another donor and compare.
A picture comes from the file, from beside it, or from the Picture box. An FBX with several materials is packed into one picture
(a GoldSrc model carries one picture per mesh). STL has no picture and is painted grey; a PLY with vertex colours is baked into a
picture. Meshes of 100,000 triangles and more are fine: each model is cut down to its own budget (v_ 2400, p_ 1000, w_ 1200 by
default) and to the room the engine leaves (2048 vertices a model, and a v_ model's arms use some).


THE WINDOW
----------
1 WEAPON   the mesh and picture, the name, the donor family and the player model that shows the p_ weapon (Action Gordon is built
           in). Every stock weapon is a donor: pistols, akimbo pairs, SMGs, rifles, the M60, shotguns, the knife and the katana (the
           Library box points at a folder of v_, p_ and w_ models, such as the game's ts\models; the built folder carries the stock set).
           The player pose that places the p_ weapon follows the donor: aim_onehanded, aim_twohanded, aim_akimbo, katana_idle or knife_idle.
2 PLACE    the point of the program. The viewer draws the donor's arms (v_), a player model (p_) or the plain ground (w_) with the
           donor's own weapon taken off and yours in its place. A blue ghost shows where the donor's weapon was. Left drag in the
           view does what the buttons above it say:
               Orbit   turn the camera (right drag pans, the wheel zooms, a double click resets)
               Grip    click the part of the weapon the hand should hold: it jumps so that spot sits in the donor's hand
               Move    slide the weapon across the screen
               Turn    turn it about the view's up and sideways axes
               Roll    turn it about the line of sight
               Size    scale it
           The number boxes and the nudge buttons do the same exactly. In the view the keys work too: arrows move, PageUp/PageDown
           push in and out, A D W S Q E turn, + and - size; Shift is fine, Ctrl is coarse; Ctrl + wheel sizes, Shift + wheel pushes. "Muzzle the other way" and "Upside down" fix a weapon the
           automatic fit put the wrong way round; Roll 90 turns it about its barrel; Auto fit again undoes your changes.
           The green dot is the muzzle: the flash, the tracers and the shells start there. Every model has its own placement
           (v_ in the arms, p_ in the player's hand, w_ on the ground).
           The animation bar plays the donor's sequences (for p_, the player's) with your weapon carried by the donor's weapon
           bone, so a reload or a fire can be checked. Dragging is switched off in a moving pose: go back to the placing pose.
           PIECES lists the separate parts of the mesh. A part can be put on one of the donor weapon's own bones (the magazine,
           the slide, the bolt) so it moves with the donor's animations. By default everything rides the weapon bone.
3 HANDS    pose the v_ model's arms. The bone list (and the skeleton drawn in the view) names every arm and finger bone; pick one by
           the list or by clicking its joint, then turn or move it with the sliders. "Applies to" says where the change goes:
               All animations   every frame of every animation
               This animation   every frame of the animation shown under the view
               This frame       a keyframe on the frame shown: the offset is held before the first key, blended between keys and
                                held after the last
           The layers add up, and the preview plays them, so a reload or a fire can be checked with the new hands. The pose is
           written into the animation data of the v_ file (only the animations it touches, plus the ones that share a bone channel
           that needed a wider range); the check reads the file back and compares it with the preview.
4 CHECK    BUILD AND CHECK NOW writes the models in memory, reads each file back from its bytes and checks it: the donor's bones,
           hitboxes and every animation byte for byte, the engine's limits, every bone, vertex, normal and picture reference, the arms
           intact, the weapon's size and place against the donor's.  The Result view draws the file itself.
           LOOK CHECK AND SELF-REPAIR: each build is drawn from six sides next to the weapon as it came in (every triangle, full
           colour) and compared pixel by pixel (colour off, bad pixels, shape off). With "Repair by itself" on (the default) the
           build is made again with more triangles, a bigger picture or dithering, and a change is kept only when the weapon looks
           closer to the original; the log says what was kept. "Make a small source picture bigger" lets it upscale a source picture
           smaller than the model's (the H9 Upscaler beside this tool, all on this computer, else a plain enlargement). "Show the six
           views" opens the comparison pictures.
           BY HAND: "Paint the picture" opens the paint editor (brush, eraser back to the picture as loaded, pick colour, fill,
           heal, clone, blur; on the flat picture or on the weapon in 3D). Apply makes it the weapon's picture for every model.
5 SAVE     which of v_ p_ w_ to make, the triangle budget and picture size of each, dithering and brightness, the folder, and
           install into a game folder (ts\models\<folder>).

The views: Place (yours), Donor | Yours, Result (read back from the file), All three.


HOW THE FIT WORKS
-----------------
The program finds the weapon's barrel (the long axis, with its thin end as the muzzle), its top (away from the heavy grip and
magazine) and its side, and does the same for the donor's weapon. It turns yours onto the donor's, scales it to the donor's
length and puts its middle where the donor's was. That is the starting point; your changes are on top of it. Pick the donor
nearest to your weapon: a pistol donor for a pistol, a rifle for a rifle. The size of the donor's weapon sets the size of yours.

What is written: the donor's file with its own weapon triangles replaced. Bones, hitboxes, sequences, events and (v_) the arms are
the donor's bytes, untouched. The weapon is stored on the donor's weapon bone at the place you put it. The v_ attachments (the
muzzle and what follows it) move to the new muzzle; the flash and silencer bodies of a v_ model follow it; a donor scope is removed.
One 8 bit picture per model (v_ 512, p_ 256, w_ 256), 256 colours.


AI AND SCRIPTS
--------------
h9wm mcp starts a Model Context Protocol server on stdin and stdout (JSON-RPC, one message a line; nothing to install) that lets an AI
client such as Claude load a weapon, choose a donor, place it, pose the hands, look at pictures of the result and build it, with the same
code the window runs. CLI.txt lists the tools and how to start it. There is no tool that runs code.


WHAT IT DOES NOT DO
-------------------
* It does not make new animations. The weapon moves as the donor's weapon did: a pistol donor has a pistol's reload.
* A part that should move on its own (magazine, slide) moves only when you put it on one of the donor's bones.
* A p_ weapon is placed against one player pose; the engine carries it by the player's hand in every pose.
* A weapon with transparency or a chrome surface: the picture is plain 256 colour.
* Not yet seen in a game by the program: the independent SMAK check says "fit for goldsrc", and the file reads back identical to what
  the viewer shows, but a game run is yours to do.


LICENSES
--------
THIRD_PARTY_LICENSES.txt lists every piece and its terms; licenses\ holds the texts. The donor weapon models are The Specialists'
own and the player model is Action Gordon by Morfeo: neither may be published with this program without their authors' agreement,
so this build is for the project's own use. Pick your own donors and player in the window to get a program that carries nothing of
theirs. The mesh and picture you put in are under the terms of wherever they came from.


FILES
-----
    h9weaponmodel.py       entry point (window, --check, --selftest, --licenses)
    h9wm.py, CLI.txt       the command line and its manual
    core\                  the pipeline: importers (fbx_io, fbx_scene, meshy_io), decimate, donor, weapon, build, mdl_parts, mdl_read,
                           verify, export, job, render, texture, synth, selftest, cli; jobs and procjob (the window's jobs in their
                           own process), qa and repair (the look check and the self-repair), upscale, inpaint, bake, edits, stance
                           (shared with the playermodel tool's editors)
    ui\                    the window, the viewer, the preview, the H9 theme and banner (the same as tools\upscaler_gui); editors and
                           edit_viewer (the paint editor and its viewer, from the playermodel tool)
    model\                 the donors: v_ p_ w_ of mk23, ak47, katana; model\players\gordon.mdl
    build\                 the PyInstaller spec
