H9 BMP GENERATOR
================

Its main job: give it the pictures an image generator made of a character (any pose or art style, usually on one flat background
colour, often the same character from several sides in one picture), and it cuts the character off the background (specks and the
background's halo too) and makes the character's texture sheet: an 8 bit, 256 colour .bmp a GoldSrc model can wear, a full colour
.png, and a .json saying where each view (front, side, back) sits.

Then it lays those views onto a TS playermodel and makes that model's textures: the stock TS playermodel is built in
(model\gordon.mdl, Action Gordon, the TS skeleton every TS playermodel shares; licenses\), so no model has to be given. The model
is posed like the picture, each view is fitted to its outline and the head is pinned on the head (the top, the temples, the chin).
The result is NAME_<texture>.bmp for each of its textures and NAME_bmpgen.mdl wearing them. Another model can be given instead. And an AI can drive both through its MCP server,
with the H9 Playermodel Maker's own MCP server beside it: the mesh made there, the textures from the pictures here.

From an image generator's pictures to a finished playermodel, with both tools and their MCP servers: docs\CHARACTER_FROM_PICTURES.txt.

It works offline and needs no AI service: numpy and Pillow do everything. A local matting model can help with photos (MATTING below),
but it is optional and never downloaded.


RUNNING IT
----------
    setup.cmd        make .venv and install numpy and Pillow           (setup.sh on Linux)
    run.cmd          open the window                                    (run.sh)
                     (h9bmpgen.py --advanced opens the older window with every option, in tabs)
    build.cmd        build the standalone H9BmpGenerator folder         (build.sh)

    py -3 h9bmpgen.py --check       say what was found and exit
    py -3 h9bmpgen.py --selftest    render a model with a known texture from the front and the back, make that texture again from
                                    the pictures, compare, exit (0 = passed). --no-window skips opening the window, --work DIR
                                    and --keep keep its pictures and results, --model X.mdl also tests a real model.
    py -3 h9bmpgen.py sheet ...     the main job: pictures of a character to its texture sheet. CLI.txt is the manual.
    py -3 h9bmpgen.py make ...      the stock TS playermodel's textures (or another model's) from pictures or a sheet's views.
    py -3 h9bmpgen.py look ...      a model compared with the pictures a make --state file holds (CLI.txt).
    py -3 h9bmpgen.py mcp           the MCP server (stdio) for an AI: sheet, project, look, guide.

The built folder needs no Python: H9BmpGenerator.exe is the window, h9bmpgen.exe the same program for the console.


THE SHEET (the main job)
------------------------
1  BACKGROUND  The backdrop is read from the picture's edge (a few flat colours and a smooth gradient). Every region of that colour
               touching the edge is background, and so is a large gap of it between an arm and the body.
2  FIGURES     What is left is split into figures: pieces standing apart. A small piece next to a figure (a strand of hair, a
               weapon) joins it; specks too small to be anything, and figures far smaller than the others (a stray prop), go.
3  EDGES       Each figure is cut again in passes by what the backdrop round it measures (its colour and its noise): closed gaps,
               rims, the floor's shadow, a JPEG's noise and specks go, figure pixels cut by mistake come back, until a pass finds
               nothing more (12 at most). On a coloured backdrop its hue goes last, lighter or darker: a glow, a shadow, a haze behind
               the figure (cloth of a greyer or another hue stays). The log says per figure what each pass removed and whether any backdrop is left. The
               outline is soft, and the backdrop's colour is taken back out of the edge pixels, so no halo of it stays.
4  SIDES       Each figure's side is guessed: a figure much narrower than the widest is a profile (left when the head sits
               to the picture's left of the shoulders); the heads with the most detail (a face) look at the viewer, the others
               away; in each group the widest is straight on (front, back) and a narrower one a three quarter view (front-left,
               front-right, back-left, back-right), turned the way the sheet's profile is. The figures are read row by row, left
               to right. It is a guess: say the sides yourself with --views front,front-right,right,back,back-right (in that
               reading order) when it is wrong.
5  SHEET       The views are scaled to one height, stand on one line, in the order of their angle (front, front-left, left,
               back-left, back, back-right, right, front-right), in one row or more: SIZE wide (64 to 1024; 512 is the most a
               GoldSrc model takes) and as tall as the rows, a multiple of 8. The empty part is filled with the nearest figure
               colours, so a smaller mip level never pulls in a hard edge; --masked keeps it transparent instead (palette index
               255, a { texture).
6  SAVE        NAME_sheet.bmp, NAME_sheet.png (with transparency), NAME_sheet.json and NAME_check\figure_<n>_<side>.png.

PAINTING A MODEL (with pictures or a sheet)
-------------------------------------------
The steps below. A sheet's views are pictures of known sides: make --model X.mdl --sheet NAME_sheet.json. A picture from an image
generator stands in its own pose, so the model is posed to meet it first: the rest pose and the first frame of the standing animations
are each fitted to the first picture's outline and the closest is used (--pose match, the default).

1  MATTE     Which pixels are the character. The picture's own alpha when it has one (core/alpha.py: edge pixels take the nearest
             solid colour, a haze and specks go, a transparent frame round a picture is no cut-out); else the local model (MATTING); else the
             built in method: the backdrop colours are read from the picture's edge (plus a smooth gradient), everything close to
             them and joined to the edge is background, the largest remaining region is the character, its small holes are filled
             (big holes of clear backdrop colour, like the gap between an arm and the body, stay open), and the edge gets a soft
             alpha. On a plain backdrop it is then cut again in passes, as a sheet's figures are (core/cutout.py). In the window the Keep and Remove brushes fix what it got wrong.
2  FIT       The model is drawn from the picture's side (orthographic) and its outline is laid over the matte: scale, offset and a
             small roll (up to 12 degrees) are searched coarse to fine for the biggest overlap. Then a smooth bend (a thin plate
             spline through matched points of the two outlines) lines up limbs when the proportions differ a little. Landmark
             pairs (a point on the picture, the same point on the model) pull the bend hard.
   REPAIR    On the command line and through the MCP server (not in the window), the fits are then self-repaired: the score is,
             per picture, (1 - the outline overlap) + 2 x (1 - the overlap in the head band, the top 16% of the figure), lower is
             better; the next best poses of the pose match, the bend off, and head landmarks (the top of the head, the chin and
             the head's edges at the temples, found on both outlines and paired, as heads differ most) are tried in turn, each
             kept only when the score falls by 1% or more (core/repair.py). The textures are made once, from what was kept.
             --no-repair turns it off.
3  PROJECT   Every texel of the texture is a point on the model (texels shared by mirrored UVs are several points). A point counts
             for a picture when nothing is in front of it from that side and its normal faces the camera (cos above 0.15); its
             colour is read where the fit puts it, with the weight cos squared times the matte. All pictures blend by weight.
4  UNSEEN    Texels no picture sees: own (the model's own texture there, its colours shifted toward the projected colours nearby;
             the default when the model has a picture of its own, so every .mdl), surface (the seen colours spread over the model,
             nearest by distance in 3D, blended; the default otherwise) or mirror (the other side, x to -x, where that was seen;
             the rest as the default). The window and the command line report the share of texels seen, mirrored and filled.
5  LIGHT     On by default: the light baked into a picture is evened out (inside each colour region the brightness is divided by
             its own heavy blur, gently: 0.65x to 1.55x), because the game lights the model itself.
6  PAD       The UV islands are grown outward a few texels so the game's filtering never reaches a background colour. Past that a
             mesh's texture is filled smoothly; an .mdl keeps its own texels there (other body variants may use them).
7  SAVE      NAME_<texture>.bmp (8 bit, 256 colours; a masked texture keeps its see-through texels on index 255),
             NAME_<texture>.png (full colour), and for an .mdl a copy NAME_bmpgen.mdl with the new textures in their slots (same
             width and height, the palette replaced) to look at in a model viewer. Check pictures go to NAME_check\. The input
             files are never written over.
8  LOOK      The textured model (its 8 bit textures as written) is drawn at each picture's fit and compared with the picture
             inside its matte: colour off, the share of bad pixels and shape off, for the head band and the body (core/look.py);
             the log's last lines. h9bmpgen look does the same for any later version of the model from a make --state file.


THE WINDOW
----------
1 MODEL      Pick the model. An .mdl: every texture is listed with its size and triangle count; double-click one to skip it (chrome
             textures are skipped: the game makes their UVs). Pose: auto takes the rest pose or the first sequence's frame 0,
             whichever stands straighter, or pick a sequence. The viewer shows him from the front; if his face is not toward you,
             set Faces and load again. A mesh: the texture size (default 512) and, optionally, its own picture.
2 PICTURES   Add pictures, set each one's side (front, back, left, right or an angle). The picture is shown with the background
             tinted purple; paint with Keep or Remove to fix the matte (wheel zooms, right drag pans).
3 FIT        Auto fit (one picture or all). Left: the picture with the fitted model's outline in orange (and the model half see-
             through with "ghost"); right: the model from the same side. The nudge sliders move scale, place and roll; Bend
             again fits the bend anew from there. Landmark pairs: tick "Pick pairs", click a point on the picture, then the same
             point on the model; then Bend again.
4 TEXTURE    What to do with unseen texels, the light evening, GENERATE. The viewer shows the textured model turned to the chosen
             picture's side next to that picture; "Flat texture" shows the texture itself, optionally coloured by where each texel
             came from.
5 SAVE       Folder, name, the .mdl copy, check pictures, dither, SAVE.

Loading, matting, fitting, generating and saving run in a separate process, so the window never freezes; Stop ends the job.


WHAT TO FEED IT
---------------
Pictures of the whole character standing in about the model's pose, from the front and the back at least (sides help the flanks),
on a plain or softly graded backdrop, without a strong perspective (the fit is orthographic: a long lens or a render is best). A
picture cut off at the bottom still fits, from its width and top. The model should stand upright; for an .mdl pick the pose that
matches the pictures best (arms down against an A-pose is the usual mismatch, and the bend cannot fix a whole arm in another place).


MATTING
-------
Put a matting model in model\ (beside the program; make the folder) as a .onnx file and install onnxruntime (pip install
onnxruntime, or onnxruntime-directml on Windows for any DX12 card). Then pictures without an alpha channel are cut out by it. It
gets one 1x3xHxW float32 RGB tensor (values 0..1, minus mean, over std per channel; ImageNet's mean and std by default, as U2-Net
and IS-Net style models expect) and its first output is read as 1x1xHxW and scaled to 0..1 by its lowest and highest value. A
fixed input size is read from the model; a free one is 320. model\<same name>.json can set {"size": 1024, "mean": [0.5, 0.5, 0.5],
"std": [1, 1, 1]}. The first .onnx file by name is used. Without onnxruntime or without a file, the log says so and the built in
method is used. Nothing is ever downloaded.


LIMITS
------
* The fit is a similarity plus a smooth bend: it cannot move a limb that is posed differently (raise the model's arms by picking
  another pose instead), and a picture with strong perspective fits only roughly.
* What no picture sees is a guess (own, surface or mirror); the seen_ check picture shows where.
* Light evening removes slow changes of light, not hard cast shadows or reflections.
* The built in matting wants a backdrop that differs from the character; on a busy photo use the brushes or a matting model.
* An .mdl texture named DM_Base* or Remap* is recoloured by the game through palette entries 160-223; the new palette does not keep
  that layout (the log says so).
* Sizes: a mesh's texture is 16 to 1024 square; an .mdl's keep their own sizes.


FILES
-----
    h9bmpgen.py      entry point (window, make, --check, --selftest)
    core\            model (loading, pose, facing), matte, cutout (the matte's passes), fit, repair (the fit's self-repair), light, project, fill, generate,
                     look (the look against the pictures), output, cli, jobs, selftest, testmodel; copied from tools\playermodel_gui: mdl_read, meshy_io, fbx_io, fbx_scene, render, texture,
                     procjob, decimate, synth
    ui\              the window (app, imagepanel) and, from tools\playermodel_gui, the viewer, the H9 theme, banner, scroll frame
    build\           the PyInstaller spec
    model\           an optional matting model (see MATTING)
