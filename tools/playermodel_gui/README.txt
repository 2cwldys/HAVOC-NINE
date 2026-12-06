H9 PLAYERMODEL MAKER
====================

A window that turns a Meshy model into a finished Specialists 3.0 playermodel. Pick a .glb (or an .obj or .fbx and its picture), press MAKE,
look at the result in the built in viewer playing the game's own animations, check it, save it, install it. Nothing else to
install: the donor model, the viewer and the compiler are inside.

Made from an image generator's pictures? It can paint the picture from those pictures instead (TEXTURE FROM PICTURES below;
docs\CHARACTER_FROM_PICTURES.txt is the whole flow, with the H9 BMP Generator and both MCP servers).

It follows the seven steps of the hand made workflow: a donor skeleton, align and cut the arms off the torso, one bone per
vertex skinning, an 8 bit picture, the model file, a check over every pose, and the copy into models\player\<name>\.


RUNNING IT
----------
    setup.cmd        make .venv and install numpy and Pillow           (setup.sh on Linux)
    run.cmd          open the window                                    (run.sh)
    build.cmd        build the standalone H9PlayermodelMaker folder     (build.sh)

    py -3 h9playermodel.py --check      say what was found and exit
    py -3 h9playermodel.py --selftest   make a model from a built in test character, build it both ways, compare, exit
    py -3 h9playermodel.py --licenses   print the licenses of everything that ships with it

    h9pm make hero.glb --name hero --out D:\models --path-b    the whole job without the window (h9pm.exe in the built
                                                                folder, h9pm.py from source). CLI.txt is the manual.

The built folder needs no Python. --selftest is what build.cmd runs on the finished copy; its text goes to
h9playermodel-selftest.log beside the exe.


THE WINDOW
----------
The viewer is on the right and draws every stage, one to three panes at a time. Each pane has its own camera:
left drag turns it, right drag pans, the wheel zooms, a double click resets that pane. "Link views" makes them move together.
The Meshy input and the donor are drawn at the same height, standing level.

    Meshy input | Donor | Fitted | Skinning | Result | Donor | Result | All three

Fitted shows the model fitted onto the donor skeleton with the cut. Skinning colours each triangle by its bone, and a bone picker
shows one. Result is the finished file read back from its bytes, so what you see is what the game loads. Textured, Flat and Normals
modes, Wireframe, Skeleton, Hitboxes, a stretch map (how far each edge is pulled in the current pose) and a donor ghost are above
the viewer. Under it: Play, a list of all 171 sequences, a frame slider and a speed.

1 SOURCE   the model (a Meshy .glb, .gltf, .fbx, or an .obj with its picture), the donor (Action Gordon is built in; any other
           .mdl with the same bone layout can be picked), the name, the triangle budget and the picture size.
           MAKE THE PLAYERMODEL runs everything on a worker thread, so the window keeps moving.
2 FIT      the measured landmarks (armpit height, clavicle, hip cone, ankle) as sliders. Change what looks wrong in the
           Skinning view and press Apply; Back to measured undoes it.
3 CHECK    the fast check runs after every make: the written file read back, the donor's bones, hitboxes and animations
           byte for byte, limits, stretch over every pose against the donor's own mesh, and a hole count. "Full sweep"
           renders many poses from several sides and counts see-through pixels (Quick, Thorough, Everything).
4 SAVE     writes <name>\<name>.mdl and <name>.bmp. "Also compile with the bundled studiomdl" builds a second copy from SMD
           and QC sources and compares the two: they must agree on every vertex and on all 171 sequences. "Keep the
           sources" leaves the SMDs, the QC and the picture under <name>\src\. Install copies the model into
           <game>\models\player\<name>\ (pick the game's ts folder).


WHAT TO FEED IT
---------------
Ask Meshy for an A-POSE: arms down and a little out, standing, facing the camera, one single mesh with its base colour picture.
A T-pose is not supported (the arms would need re-posing). The mesh may have 100,000 triangles or more; it is cut down to the
budget (3,600 by default; the engine takes 2,048 vertices and 20,000 triangles per model). It is turned and scaled to the
donor's height. Textures are made 8 bit with 256 colours (optionally dithered), at most 512 by 512.

STANDING ANIMATION (optional): the donor's standing animation is whatever the donor was made with. To use another playermodel's instead,
say RepuHeavy's hands-down stance, pick that .mdl in the STANDING ANIMATION box on the SOURCE tab (or --stance on the command line). The idle
sequences are copied over bone by bone, by name; the rest of the animations stay the donor's. Whole body copies the whole pose,
Arms only keeps the donor's back and legs (a sequence that holds the weapon leans the body too, so Arms only can leave the hands
somewhere else). The model still plays them as the game would; the preview and the checks use the borrowed stance. The other
player's author's terms apply to what you borrowed (credits.txt says so). Which of these sequences the game plays standing about
depends on the weapon and the game; the tool changes the sequences, not the game's choice.

What it cannot do: change the pose of the model, add fingers that are not there (hands follow the hand bone as one piece), or
make a model that will not stretch at all. With one bone per vertex a triangle that joins two bones is pulled when they move;
the CHECK tab shows the worst edge and the 99th percentile next to the donor's own numbers. A kick or a roll will show some.


THE TWO BUILDS
--------------
Path A writes the .mdl straight from the donor file: the new mesh, vertices, normals and picture replace the donor's, and every
byte of its bones, hitboxes, sequences and animations is left alone.

Path B writes the model out as sources (SMD for the mesh, one SMD per sequence and blend, a QC with the hitboxes, attachments,
bone controllers and sequence settings) and compiles them with studiomdl, the Valve SDK tool built from reTS\utils\studiomdl.
studiomdl drops bones no vertex uses, so the compiled file has fewer bones (22 instead of 34 on the test model), and it keeps a
bone only used by an attachment or controller by giving it a point sized triangle. It also crops the picture to the used part.
The comparison on the SAVE tab shows the two builds agree to 0.02 units on vertices and 0.02 on every bone in every frame.
Use either; A is the exact one, B is the one any modelling tool can open and edit.


TEXTURE FROM PICTURES
---------------------
When the mesh was made from an image generator's pictures of the character, the playermodel's picture can be painted from those
pictures instead of baked from the mesh's own (which an image-to-3D service makes blurrier): give make a sheet made by the H9 BMP
Generator (h9bmpgen sheet) or the pictures by side,

    h9pm make hero.glb --name hero --out D:\models --sheet D:\work\hero_sheet.json
    h9pm make hero.glb --name hero --out D:\models --front front.png --back back.png

or, through the MCP server, call texture_from_pictures after make. The model is made as usual; then the H9 BMP Generator
(tools\bmp_generator, run as its own program without a window; H9BMPGEN names it when it is elsewhere) poses the made model like
the first picture, fits it to every picture (with its own self-repair of the fit: the next best poses, the bend, head landmarks)
and paints the picture; the model is written again with it. The look check then compares the made model with the PICTURES (drawn
at each picture's fit, compared inside the picture's cut-out: colour off, bad %, shape off, for the head and the body), and the
self-repair tries more picture for the faces that look wrong and a bigger share for the head, painting again from the kept fits,
each kept only when the score falls by 1% or more; a picture painted by hand is never painted over. What no picture sees keeps the
mesh's own picture. Without a sheet or pictures nothing of this runs. Not seen in a game yet.


AI AND SCRIPTS
--------------
h9pm mcp starts a Model Context Protocol server on stdin and stdout (JSON-RPC, one message a line; nothing to install) that lets an AI
client such as Claude load a Meshy model, choose a donor and stance, make the playermodel, tune the fit, look at pictures (the donor
beside the result, the skinning, a stretch map, four views of one pose) and save it, with the code the window runs. CLI.txt lists the
tools and how to start it. There is no tool that runs code; it writes only to the folder it is started with.


LICENSES
--------
THIRD_PARTY_LICENSES.txt lists every piece and its terms; licenses\ holds the texts. Two things matter:

  * studiomdl is under Valve's Half-Life SDK license: this program may only be given away free, and must carry that license.
  * The donor, Action Gordon by Morfeo, comes with a readme that says not to reproduce or modify the model without permission.
    The program contains a copy and writes models built on it. Until Morfeo has agreed, do not publish this build. Pick your
    own donor in the SOURCE tab, or remove model\gordon.mdl, to get a program that carries nothing of his.

The mesh and picture you put in are under the terms of wherever they came from (for Meshy, your plan's).


FILES
-----
    h9playermodel.py       entry point (window, --check, --selftest, --licenses)
    h9pm.py, CLI.txt       the command line and its manual
    core\                  the pipeline: meshy_io, fbx_io, fbx_scene, decimate, align, skin, texture, mdl_read, mdl_write, verify, export, export_smd, render;
                           pictures (texture from pictures, through the H9 BMP Generator)
    ui\                    the window, the viewer, the H9 theme and banner (the same as tools\upscaler_gui)
    model\gordon.mdl       the donor
    bin\studiomdl.exe      the Valve SDK compiler (build\build-studiomdl.cmd rebuilds it)
    build\                 the PyInstaller spec and the studiomdl build script
