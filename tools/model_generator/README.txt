H9 MODEL GENERATOR
==================

Give it the pictures an image generator made of a character (one picture with the character from several sides on a flat
backdrop, a "turnaround", or several pictures), and it makes a playermodel for The Specialists (a GoldSrc .mdl): a 3D body
carved from the figures' outlines, painted from the same pictures, on the game's own skeleton with all of its animations.

No donor model is needed. A donor .mdl is only for taking ITS skeleton and animations instead of the game's.

It works offline: numpy and Pillow do the work, the H9 BMP Generator (tools\bmp_generator, beside this folder) is imported for
cutting the figures out and for painting, and SMAK (the repository's SMAK submodule, run with Node.js) writes the .mdl. No AI
service. One optional part is downloaded, and only when you say yes in setup: TripoSR (MIT), a 3D guess of the body from the
front picture, run on the processor (TRIPOSR below). Another is the Blender body (--shape blender): MakeHuman's base human
(CC0) fitted to the pictures and bound in Blender, run in the background; setup fetches a portable Blender and the base body
only after a yes (BLENDER BODY below).

The whole flow, what to ask the image generator for, the numbers and the limits: docs\MODEL_GENERATOR.txt.


RUNNING IT
----------
    setup.cmd        make .venv and install numpy and Pillow; asks whether to add TripoSR (about 3.0 GB)  (setup.sh)
                     setup.cmd --with-triposr / --no-triposr answers without asking; --with-pose / --no-pose and
                     --with-blender / --no-blender the same for the pose model and the Blender body. --with-agent also fetches
                     the optional AI helper (AI HELPER below); it is never asked for and never fetched without that word
    build.cmd        build the standalone H9ModelGenerator folder (build.sh)
    run.cmd ...      the command line through that .venv                        (run.sh)

    py -3 h9modelgen.py                the window (also: h9modelgen.py window): 1 pictures, 2 the part outlines with a
                                       brush to correct them, 3 MAKE (the checks shown plainly), 4 the model from six sides
                                       and its walk, run, crouch walk and idle, 5 the Texture editor (the H9 Playermodel
                                       Maker's, from tools\playermodel_gui beside this folder), 6 put it in the game
    py -3 h9modelgen.py parts PICTURE ... --out DIR [--views ...]   only the part outlines, to correct before a make
    py -3 h9modelgen.py --check        say what was found (the BMP generator, Node, SMAK, the skeleton) and exit
    py -3 h9modelgen.py --selftest     draw known models from five sides, make them again, compare (exit 0 = passed);
                                       --work DIR keeps its files
    py -3 h9modelgen.py make ...       the job. CLI.txt is the manual.
    py -3 h9modelgen.py finish NAME.blend     NAME.blend, fixed by hand in Blender and saved, made into the model again. For a
                                       --shape blender make also the same pictures, --out DIR and --name NAME
    py -3 h9modelgen.py test NAME.mdl         SMAK's test of a finished model, nothing changed (exit 0 good, 3 broken)
    py -3 h9modelgen.py repair NAME.mdl       the whole repair of a made model again (--steps N, --minutes M, --agent); --undo: back
    py -3 h9modelgen.py mcp            the MCP server (stdio) for an AI client: guide, views, make, test, actions, act, undo, repair,
                                       report, areas, look_at, mend, finish, look

    py -3 h9modelgen.py make turnaround.png --out D:\models --name officer
    py -3 h9modelgen.py make turnaround.png --out D:\models --name officer --views front,front-right,right,back,back-right


WHAT IT DOES
------------
1  VIEWS     Every figure on the pictures is cut off the backdrop and its side guessed (the BMP generator's sheet code:
             front, front-left, left, back-left, back, back-right, right, front-right). The guess is a guess: say the sides
             with --views, in reading order (rows top to bottom, each left to right).
   MATTE     Each figure is then cut again in passes, on every make (THE MATTE below).
2  CARVE     The figures are scaled to one height, their feet on one line, each centred on its middle line. A grid of voxels
             (160 tall) keeps a voxel only where it falls inside every figure, seen from that figure's side (the visual hull).
             Each figure's middle line is shifted a little, by search, until the outlines agree best. Two figures from
             opposite sides (front and back) see one outline mirrored and count as one, so a cut-out mistake in one of them
             does not carve through the body. Pieces apart from the body are left out.
   SHAPING   A visual hull is right in every picture and too big where no picture looks. Three steps take that back without
             changing any picture's outline (a voxel goes only when every line of sight through it keeps one that stays):
             mirror (a voxel whose mirror across the body's middle is outside goes; a one-sided detail the pictures show
             stays), round (the corners of each cross-section go, three layers), and quarters (without a three quarter picture the
             head keeps a square corner between the front and each side, and a visor's frame or an eye lands on it twice; the
             surface goes to where both pictures show the same thing). Mirror and round were chosen on a test set of nine
             characters (docs\MODEL_GENERATOR.txt). --no-shaping turns it off. NAME_preview_shaping.png: each view's picture beside the
             model before and after.
   TRIPOSR   When it is installed (or --shape triposr): TripoSR's guess of the body from the front picture is turned
             into the carving's frame (the turn, height and place whose outlines agree best with every picture), cut to
             every view's outline, mended where a picture's outline lost a line of sight, and kept as the body. What the
             guess opens that no outline can (the space under an arm, between the legs) stays open. The carving-only model
             is made beside it for the comparison pictures (--no-compare: not). TRIPOSR below.
   BLENDER   With --shape blender the body is not carved: MakeHuman's base human is fitted to the carving and the outlines,
             bound and cut down in Blender, and steps 3, 4, 6 and 8 are its own (BLENDER BODY below).
3  SURFACE   Surface nets over the voxels, then Taubin smoothing (keeps the volume).
4  MESH      Put at player scale (feet on 0), cut down to the triangle budget (2000; mg\cut.py: edges collapsed one at a time
             by the least change of shape, never one that would weld two sheets of the surface, so a narrow gap between an arm
             and the body stays a gap; the head kept finer), laid out on a 512 x 512 picture (the head gets more texels).
5  PAINT     Every texel is painted from the pictures that see it (the BMP generator's projection: weighted by how squarely
             the surface faces each picture, blended at the seams); what no picture sees is spread from what was seen. Each
             picture's place is known from the carving, so nothing is fitted again.
6  RIG       The skeleton's model (The Specialists' models\player.mdl, or the donor) is posed in its rest pose and its
             standing animations; the mesh is scaled to it and bound in the pose most like it (outline overlap); each point
             takes the bone of the nearest point of the skeleton's own mesh (fingers go to the hand).
7  MDL       SMAK puts the mesh into the skeleton's model in place of its body (putBody), the picture in place of its
             texture (replaceTexture), empties its other submodels, names it, checks it for GoldSrc and writes it. The bones,
             hit boxes, attachments and all 171 animations stay the skeleton model's, byte for byte.
8  REPAIR    The self-repair, on every make (donor or not; --no-repair turns it off): the mesh, the rig and the texture are
             tried again in many ways and each try is kept only when its score gets better by 1% or more without making the
             others worse beyond a stated allowance. SELF-REPAIR below.
8b SWEEP     After the self-repair (with it): every animation the skeleton has is played on the made model, posed as the
             engine poses it (150 poses, the most unlike each other out of two frames of each of 118 or so sequences), and the
             bones of the seam points are chosen again over all of them, one part of the body at a time (the neck and head's
             edge, the legs, the torso, the arms): a part's change is kept only when the deformation over all the poses
             goes down and no region (head, arm, torso, leg) gets worse. The head's and the hands' points are never moved
             off their bones. Only bones change: the shape, texture and fit stay. mg\sweep.py; the log says what was kept.
             Then the tears: what walk, run, aim and crouch pull long (the poses SMAK's test looks at) gets its bones chosen
             again, point by point and by moving a whole seam one row; kept when less is torn and the deformation does not rise
             by more than that is worth.
8c POLISH    Optional (--polish MINUTES, off by default; the window's Polish box): after the sweep, a local search keeps
             mending the bones for that long. Kick a few seam points onto a neighbour's bone at random, mend greedily,
             keep it only when the deformation over the poses goes down and no region gets worse; round after round
             until the time is up or sixty rounds in a row gain nothing; checked once more on the full set at the end.
             --focus walk,run,crouch: the animations whose name has one of those words are sampled six times as densely
             and always judged, so the model is mended for the movements you care about. Numpy only: no network, no model
             download, no tokens; the seed is fixed, so the same model and time give the same result. It is a search, not a
             neural net. mg\polish.py.
8d MEND      When Blender is found (MEND below): clean rings of points cut round the elbows, knees, ankles, hips and shoulders, so
             a bent joint folds in one line instead of tearing. In several sets; the best is kept only when the model stretches less
             over all the animations with nothing else worse. --no-mend turns it off. Without Blender the step is left out.
8e REPAIR    The repair loop: what is still broken is mended place by place until nothing is, or it says what still is (REPAIR LOOP
    LOOP     below). --loop-steps 0 turns it off.
9  CHECK     The made mesh's outline against each picture, the look against the pictures (colour off, bad pixels, shape
             off; the BMP generator's), SMAK's check, and the .mdl read back with another reader (its points, posed as bound,
             against the mesh put in).

Written to the --out folder:
    NAME.mdl             the playermodel (copy it to <game>\ts\models\player\NAME\NAME.mdl to use it)
    NAME.obj, .mtl       the mesh (Y up, facing +Z), for other tools (the H9 Playermodel Maker takes it too)
    NAME.png             the texture in full colour
    NAME.bmp             the texture, 8 bit, 256 colours (the one inside the .mdl)
    NAME_preview_after.png   six views of the made model, drawn by SMAK (NAME_preview.png with --no-repair)
    NAME_preview_before.png  the same before the self-repair; NAME_preview_sides.png both, the before above the after
    NAME_preview_walk.png, _run, _crouchwalk, _idle   the animation frame by frame, before the self-repair above after it
    NAME_preview_shaping.png  for each view: the picture, the model before the shaping and after it
    NAME_check\          view_<n>_<side>.png: each picture with the made mesh's outline over it (orange)
    NAME_report.json     every number: views, shifts, overlaps, the look, the pose, SMAK's report and test, the read back
    NAME_test_poses.png  the written .mdl in SMAK's fixed poses: stand, stand from behind, walk, run, aim up, aim down, crouch
    NAME_repair.json     after "repair": what was wrong, who mended it, what is still broken
  with --shape blender, also:
    NAME.blend           the body, its armature and its weights in Blender, to fix by hand (h9modelgen finish)
    NAME_blender\        what went to Blender and came back (body.npz, bound.npz, frame.json, finish.log)
    NAME_blender\state.npz    the made model as the tool holds it, for repair, mend and finish
    NAME_blender\undo_N\      the files before each mend, the last ten; undo_1 of a make is the model before its repair loop
    NAME_broken_<area>.png    only when something is still broken: a picture of each such place, in the pose it is worst in
  with TripoSR, also:
    NAME_compare_pictures.png  for each view: the picture, the carving-only model, the TripoSR model
    NAME_compare_sides.png     the two six-view sheets, carving only above TripoSR
    NAME_preview_compare_walk.png, _run, _crouchwalk, _idle   the carving-only model above the TripoSR one
    carving_only\              the carving-only model and its own files


THE MATTE
---------
The cut-out decides everything after it: backdrop left in it is carved as body and painted on the model. It runs in passes, on
every make (window, command line and MCP server alike; there is no switch). It is the BMP generator's (core\cutout.py, shared
by both tools):
    measure   the backdrop's own colour over the picture (a gradient, a vignette) and its noise, from the pixels round the figure
    test      every pixel: could it be a piece of that backdrop? Counted in the backdrop's own noise, not in a fixed distance, so
              a dark coat on a near black backdrop stays and grey between an arm and the body goes
    remove    open backdrop, closed gaps (between an arm and the body, between the legs), thin rims, the shadow on the floor, a
              JPEG's noise round the figure, specks; figure pixels the first cut took away by mistake are put back
    hue       on a coloured backdrop, its hue lighter or darker goes as well (a glow, a shadow, a haze between the legs or behind a
              hose); cloth of a greyer or another hue stays
    again     the next pass measures closer to the figure. It stops when a pass finds nothing more or is not better, after 12
              passes at most (30 over the whole sheet, before it is split into figures); it says so when the limit ended it
The log, the report ("matte"), the window, the command line and the MCP server say for each view how many passes ran, what each
removed and whether anything is left. "BACKDROP MAY BE LEFT" means pixels of the backdrop's colour remain in spots too small to
tell from the character's own colour. A backdrop that is not plain (a photo, a scene) cannot be measured: the figure is cut once
and the line says NOT checked.

A PICTURE WITH A TRANSPARENT BACKGROUND (the best input) is cut out by its own transparency, not by its colours, but it is looked
at first (the BMP generator's core\alpha.py, and mg\views.py own_holes):
    edge        a partly or fully transparent pixel often holds black, white or the old backdrop: it takes the nearest solid colour
    leftovers   a faint haze away from the figure and loose specks are taken out
    holes       a background remover can eat a white shirt or a belt. A closed hole is filled when the picture from the other side
                shows the figure there and the hole still holds a colour. When the colour was wiped it stays out, the log says
                HOLES LEFT, and the place is painted from the other pictures. A gap both sides show stays open
    no use      a transparent frame round a picture that still has its backdrop, or a checkerboard painted into a picture: the
                ordinary cut-out does it, and the log says so
Pictures with and without transparency can be mixed. The log, the window and the command line say how each was cut out.

The finished model is checked too: the gaps the pictures show must be open on it, and no part of the texture may have the
backdrop's colour where the pictures show the character in another one. When some is found, the texture is painted again without
the pixels it came from, in up to 3 rounds, each kept only when less backdrop is left and the look is not worse.


SELF-REPAIR
-----------
Measured before and after, all in NAME_report.json ("self_repair") and the log:
    deformation   the model posed exactly as the engine poses it through key frames of the skeleton's animations (idle, walk,
                  run, crouch walk, jump, a shooting stance; 5 frames each): per triangle the stretch of its edges, the change
                  of its area, whether it flipped, the change of the angle to its neighbours (creases), and per band of the
                  body the change of its surface (bloat); one number, lower is better, with the worst bones and band
    look          against the pictures (the BMP generator's look check)
    webs          triangles that join an arm to the torso or a leg below the armpit
    joints        how far each joint of the skeleton (shoulders, elbows, wrists, hips, knees, ankles) is from the middle of the
                  mesh's limb there
    asymmetry     the torso's voxels that differ from their mirror (a piece missing on one side)
    open edges    holes in the surface (the surface is made closed, so 0); pinched edges (where the surface touches itself)
                  are told too
    limb bones with points   every limb bone must keep carrying part of the body

Tried, in this order, each kept only when it helps:
    rig       what hangs on the head (a mask's lower half, a hose) goes with the head, a hose's last bit with the chest;
              bones by distance to the bone segments (parent to child) instead of the skeleton's own mesh; the skirt rule (a
              coat below the hips that is well off the legs goes to the pelvis); bones smoothed over neighbours and each kept
              in one piece; the other attach poses whose outline is within 0.02 of the best
    mesh      the body scaled across so its arms' middles sit on the arm bones (painted from where each point was in the
              pictures, so the texture does not move); the torso made whole (mirrored, where every line of sight but one has
              it); a gap opened between each arm and the body or coat (the surface behind it closed again); the carved surface
              relaxed further; the shoulders' square corners rounded (they stand out as points when an arm moves); the limbs moved onto
              the joints; extra points along the seams between bones
    texture   each view's place searched again on the final mesh; the most square-on view weighted to win
What no picture sees is always mirrored from the other side where that was seen (--fill mirror, the default), then spread
from what was seen: never grey. The look cannot judge what no picture shows, so that is a rule, not a try.


MEND (after the sweep, in Blender)
----
In GoldSrc a point follows one bone, so a joint bends in one line, and it bends well only when the points stand in rings round the
limb there. The cut-down puts them anywhere. mg\blmend.py asks a Blender in the background to cut two rings round each joint,
one on each side of it (mg\bl\mend.py), takes other points off elsewhere so the triangle budget holds, hangs each ring on its
bone and paints the model again. Several sets of joints are tried; each is measured over the sweep's 150 poses. One is kept only when the
deformation goes down and the turned triangles, the webs, the regions of the body, the outlines and the look are not worse beyond a
stated allowance. The shape stays the pictures' own: Blender only cuts, it supplies no body.
Hand-made models of the game, measured the same way: 0.08 to 0.52. The log and NAME_report.json ("mend") say what was tried.
An arm that hangs on the chest's bones and does not move is found here too: the self-repair counts the limb bones that carry
points, and an arm is cut off the body again when that brings bones back.


REPAIR LOOP
-----------
The last step of a make, and "h9modelgen repair NAME.mdl" or the MCP tool "repair" on a model made before (mg\heal.py). SMAK tests the
written .mdl, each fault goes to who can mend it, SMAK tests again:
    SMAK      what is wrong in the file: bone controllers, hit boxes, attachments, names, the texture, winding and normals. Mended in
              the file, nothing else in it touched
    the tool  open edges, an arm stuck to the body (both closed as the playermodel program closes a cut), points without a bone,
              which bone a seam's points follow, the triangle budget
    Blender   clean rings at a joint, smoothing, spikes. Without Blender these are left out and the report says so
Every repair is one named action of one table (mg\smaktest.py ACTIONS; the MCP tool "actions" prints it). For the shape:
    measure   32 areas of the body (head, face, chest, back, each shoulder, elbow, hand, knee ...) over the sweep's poses; open
              edges; triangles joining an arm to the body; limb bones without points; triangles turned over; crumpled places; the
              outline against every picture
    pick      the worst thing over its limit
    mend      the next way for it: open edges are closed; a limb without points gets them back; an arm joined to the body is
              parted; a place that stretches gets rings at its joint, its seam points' bones chosen again, its points put on
              one bone, or is smoothed
    measure again: the step is kept only when that thing is better and nothing else is worse (the pictures included; a joint may
              pass up to half of the stretch it lost on to its neighbours, never more in all than before). Else it is undone and
              the next way is tried
    SMAK      a step that measured better is written as a trial .mdl and SMAK tests it; found worse there, it is undone as well
It ends when nothing is over the limits, when every way was tried on what is left, or at the cap: --loop-steps (40) or
--loop-minutes (3). Then it says one of
    NOTHING BROKEN     nothing was over the limits
    REPAIRED           things were broken, none is now
    STILL BROKEN, not finished     where, by how much, what was tried, with a picture of each place. The make's last line then says
                       NOT FINISHED, and make and repair end with exit code 3
The limits are the game's own: what nine in ten of 21 hand-made models stay under in that area, and a quarter more. "Repaired" means
inside those limits, not perfect: look at the pictures. The loop has no way to mend a wrong shape (an outline far off the pictures)
or paint; it says so. The model before the loop is kept: h9modelgen repair NAME.mdl --undo.


AI HELPER (optional, off)
---------
A small vision model on this PC may choose the repair loop's next action instead of the loop's own rules: --agent on make and repair, a
tick in the window, agent=true over MCP. It is not needed and not part of a normal setup.
    fetch     setup.cmd --with-agent, or h9modelgen.py --fetch-agent: says the size (about 6.2 GB), asks, downloads into model\agent;
              resumes, checks size and sha256, refuses when less than 15 GB would stay free. --remove-agent deletes what it fetched
    what      Qwen3-VL-8B-Instruct, Q4_K_M (Apache 2.0), run by llama.cpp's command-line program (MIT) with Vulkan. One start for one
              answer: no service, no port, no network, and the graphics card is free again after each answer
    is told   pictures of the model and of the worst place, SMAK's test list, the action table, what was tried
    may say   one action of the table, an area and a strength. Anything else is ignored
    decides   nothing: the measurements keep or undo its step, and it never says that a model is good. When it is missing, slow or
              gives two useless answers in a row, the rules go on alone
    proof     NOT PROVEN YET. It has not been measured on a real figure that it mends more than the rules do. Until it has been, take
              the rules (they are what runs without --agent)


MEND BY AREA (you or an AI choose the place)
------------
The MCP tools "areas", "look_at" and "mend" (mg\touch.py): list the areas, the worst first; look at one, in any animation, from any
side; change that one area; look again; undo when it is not better. The changes are done in a Blender of the tool's own, in the
background, through rust-blender-mcp when it is installed (%LOCALAPPDATA%\rust-blender-mcp\bin, or H9BLENDERMCP), else in a plain
background Blender. Blenders that are already open are never touched. Nothing goes over the network.
    smooth, spikes, push, move, holes     the surface there
    bone, one, seams, limb                which bone its points follow
    ring                                  clean rings at a joint
    blend                                 NAME.blend taken as it is now, after changes by hand
Every mend answers with the numbers and pictures before and after. The last ten can be undone.


PART OUTLINES
-------------
Every view's figure is divided into the character's parts: head, torso, the skirt of a long garment (a coat below the
waist), each arm, hand, leg and foot (a part is left out where the picture has none: no skirt on trousers). Written as
NAME_parts_<view>.png (each part a flat colour) and NAME_parts_overlay_<view>.png (the outlines over the picture).
    1  the fitted skeleton drawn into each view as capsules as thick as its own mesh, the nearest to the camera in front
       (the near arm over the torso in a side view)
    2  in the front, back and three quarter views, an arm hanging beside the body is the band one arm wide in from the
       figure's outer edge on its side
    3  each pixel near a border takes the part whose colours fit it best (snap to the picture's edges and colours)
    4  the hands in the side and three quarter views are corrected from the front's and back's (their colours, height and
       size): a hand in front of the thigh is found there, not taken for trouser
    5  small pieces are merged into the part around them; every part one or a few pieces, nothing outside the cut-out
They are then used to:
    cut the arms    each arm taken off the body from just under the shoulder down past the hand, along the line the front and
                    back pictures draw between them. An arm held in front of the body has no such line and is left alone
    build the hands a carved hand comes out split and ragged, so it is cut off at the wrist and a built one is sewn on: palm,
                    thumb and three groups of fingers, turned, curled and sized to the pictures. Where the pictures show no
                    human hand (a claw, a hook, a hand round an object) the carved shape stays, and the log says why
    paint by part   the arms, the hands and the body each only from their own pixels; pixels near a border that may be either's
                    are not used
    part the arms   (only when the cut left too many webs) per height, each arm's ellipse from its outline (across in the front view, depth in the side view),
                    the body's voxels in a shell ARM_GAP voxels round it taken out from just under the shoulder down past
                    the hand: the arm is its own piece of the surface, joined at the shoulder only. Only done where arm and
                    body are joined (webs); what stands in front of and behind a free arm that the side view does not show is
                    trimmed
    bind by part    each point follows only the bones of its own part (an arm's never the torso's, a coat's never an
                    arm's); an arm that is its own piece of the surface is bound as that piece
Corrected outlines: paint over NAME_parts_<view>.png with the part colours and make again with --parts FOLDER; views
without a file keep the automatic map. --no-parts turns the outlines off.

CHECKS
------
Every make runs a check for each fault seen so far, with a limit, and says plainly which failed (log, NAME_report.json
"checks", the command line, the MCP server):
    webs           triangles joining an arm or hand to the body below the armpit           15
    triangles      the mesh against the triangle budget                                     budget
    open edges     holes in the surface                                                     0
    feet           open edges (holes) at the feet                                           0
    flipped        share of triangles turned inside out in the key animations              4%
    creases        mean change of the angle between neighbouring triangles                  0.30
    bloat          how much the body's bands swell or shrink                                0.20
    coat on calves a long garment's points following a knee, calf or foot bone             0
    hem flare      a long garment's width at its hem against the picture's (worst view)     1.12
    background in the outline   share of a view's figure where the model covers backdrop    1%
    gaps filled    of the backdrop a picture shows between arms, body and legs, the share
                   the model covers (worst view)                                           15%
    backdrop on the texture     share of the finished texture with the backdrop on it       0.3%
    backdrop left in the cut-out   share of a figure still of the backdrop's colour         0.05%
    cut-out not checked         views whose backdrop could not be measured                  0
    hands on the legs   a hand's points in one piece with the legs or body                 10%
    slits          share of a figure where one sees through the model and the picture shows
                   none of it (worst view)                                                 0.15%
    texture used twice   share of the texture two places of the body have in common        0.05%
    worn pieces lost     of the belt, pouches, straps and badges in a picture's worst
                   patch, the share the model does not show                                50%
    paint of another part   share of the arms' paint that is the body's, or the reverse     5%
    face profile   how far the nose tip falls short of the side picture's (voxels)          2.0
    face texture   share of the head's pixels far off the pictures' colour (a doubled eye) 6%
    texture        share of texels no picture saw squarely (filled from around)            35%
    broken places  areas the repair loop left over its limits                              0

TRIPOSR
-------
Optional. TripoSR (Tripo AI and Stability AI, MIT licence, code and weights) turns one picture into a 3D density field. setup
asks before it installs it: CPU torch and four small packages into .venv, TripoSR's code (at a pinned commit), its weights and
two configs into model\triposr (1.7 GB), each file checked by its size and hash (mg\triposr_files.json). About 3.0 GB in all.
Nothing of it is in the repository or in the standalone build (that one always carves). Licences: the repository's
THIRD_PARTY_LICENSES\H9_MODEL_GENERATOR_TRIPOSR.txt.

It runs on the processor, never on the graphics card, at below-normal priority on 4 threads. transformers, huggingface_hub
and the other packages TripoSR's own code imports are not installed: mg\triposr.py stands in for them (the image encoder is
written there and reads TripoSR's own checkpoint).

TripoSR sees only the front picture, so its sides and back are guesses; the carving knows every picture's outline but cannot
open what no picture sees through. Together (mg\fuse.py): the guess is cut to every outline, so each picture's outline is
kept, and what the guess opened stays open.


BLENDER BODY
------------
Optional (--shape blender). It starts from a human instead of a hull, so it is clean where no picture looks (between the legs,
under the arms, the back of a coat's flare) and it bends like a body.

  FIT      MakeHuman's base human (its mesh, 18 measures and the gender, muscle and weight sliders, from MPFB's CC0 assets in
           model\base) is set to the carving's height and place, then its sliders are searched (coordinate descent, at half
           size) for the best outline overlap with every picture, its arms and legs turned to the pictures' pose. Then ten
           passes move the points on each view's outline toward the picture's outline: a point outside any picture's figure
           goes in (it is surely outside the body), a point inside goes out only where no picture says otherwise. The head,
           hands and feet move less. mg\basefit.py, numpy only.
  POSE     The limbs are turned about their joints onto the skeleton's bones in the pose most like the pictures (the
           carving's own pose search); each point remembers where it was in the pictures, and is painted from there.
  BLENDER  blender --background --factory-startup runs mg\bl\finish.py: the holes are filled, the skeleton is built as an
           armature, the body is bound with MakeHuman's own weights gathered onto the skeleton's bones (--weights auto:
           Blender's automatic weights), cut down to the triangle budget (symmetric), and saved as NAME.blend. Each point
           takes its strongest bone (GoldSrc: one bone a point).
  PAINT    As every make (step 5), from where each point was in the pictures. No self-repair: the body is not a hull.

  To fix it by hand: open NAME.blend in Blender (or through the Blender MCP, the repository's rust-blender-mcp submodule, from
  an AI client), change the mesh or the vertex groups (one per bone, named as the skeleton's), keep the armature, save, and
  run h9modelgen finish NAME.blend with the same pictures, --out and --name: the mesh and its weights are taken as they are,
  painted from the pictures again, and the .mdl is written again.

  NAME.blend on every other make too: the carve path's own result (the pictures' shape, after its repairs) as NAME.blend, the
  skeleton as an armature and one vertex group a bone, one point a place, for the same hand fixes. After one: h9modelgen
  finish NAME.blend, no pictures needed (where the make wrote it). Written
  whenever Blender is found (--no-blend: never); a make never fails for want of it.

  The model folder: what setup fetches (Blender in model\blender, the base body in model\base) lives in model\ beside
  h9modelgen.exe in the built program, the tool's own model\ otherwise. build.cmd / build.sh copy it into the built
  copy; h9modelgen.exe --fetch-blender and --fetch-base fill it later. One installer, one folder.

  Needs: Blender 4.2 or newer (setup --with-blender fetches the portable Blender 5.3.1 into model\blender, 430 MB, its hash
  checked; else --blender EXE, BLENDER_PATH, or an installed Blender) and the base body (setup --with-blender, or
  h9modelgen.py --fetch-base: 65 files, 9 MB, each checked by its git hash, mg\base_files.json). Nothing of either is in the
  repository or the standalone build. Licences: the repository's THIRD_PARTY_LICENSES\H9_MODEL_GENERATOR_BLENDER.txt.


WHAT TO FEED IT
---------------
FOUR VIEWS IN THE SAME POSE GIVE THE BEST RESULT: front, left, back and right of one figure that has not moved an arm or a leg between
them. An image generator easily draws each side a little differently; no program can fit one body to four different ones.

The same character, the same standing pose, from at least two lines of sight (front and back are ONE line of sight: add a
side or a three quarter view). Front, front three quarter, side, back, back three quarter is a good set: the three quarter
views carve away the most. The whole figure, no perspective (a long lens, or "orthographic"). A PNG with a transparent
background is the best thing to give it; else a flat backdrop that differs from the clothes. Arms a little away from the body and legs a little apart carve best.

    good    both sides shown when they differ (a holster, a pouch, a badge on one arm): what no picture shows is a guess
            the same belt, buttons, stripes and badges at the same heights in every picture
            empty, relaxed hands beside the hips, with backdrop between the hand and the thigh
            figures about 500 pixels tall or more; gloves in another colour than the trousers
    bad     front and back only (refused: add a side), a figure cut off at the feet, a hand in a pocket or round a weapon,
            arms crossed or in front of the body, a scene behind the figure


KNOWN LIMITS ON HARD FIGURES
----------------------------
A figure with a hose, a tank, a harness or a pack is hard. The tool makes it, but some checks can stay over their limits. It then says
NOT FINISHED, names each failed check, and ends with exit code 3; it never calls such a model good. Seen on a diver (hose, mask, tank,
harness, four pictures drawn a little differently from each other):
    collar         a hose and a mask that stand before the neck come out as one broad block, like a stiff collar, when seen from half
                   sideways: front and side pictures do not show what lies between them. A picture from half sideways would help
    tank           a tank or a pack is pulled askew when the figure walks sideways and aims
    boots          lumpy, with uneven edges
    hip            a patch in a belt buckle's or a strap's colour can stay on the hip behind the hand, which no picture shows
    small pieces   some straps, buckles and pouches are lost ("worn pieces lost")
    outline        four pictures that disagree cannot all be met: "background in the outline", "gaps filled" and "slits" can fail
What has been tried of this version: a trial of the diver from the self-repair on, with its 15 tests in SMAK (all passed) and looked at from
every side; the self-repair's own test (9 of 9); the drawing tool's self-test. The full makes and the drawn-figure self-test have not run on
it yet, so its 20 checks have no numbers here.


LIMITS
------
* A visual hull is the largest body that fits every outline: a hollow no picture sees through stays filled. Under arms that
  hang against the body, between legs that overlap in every view, the inside of a coat's flare, eye sockets, a chest between
  arms held in front of it.
* The pictures must agree: the same pose and proportions in each. An image generator's views differ a little; the shift
  search lines up the middle lines, nothing else (no scale or pose is fitted per view).
* Where the pictures disagree the paint does too: a cuff stripe steps or breaks where two pictures meet, buttons come twice, a
  badge gets a band through it. Nothing bends the pictures to fit each other.
* A side no picture shows is plain or smeared, and a stripe or belt can break off there.
* Small things beside the arms (a pouch or holster behind a hand) can be lost or blurred, and a light or dark patch can stay on
  the trousers beside a hand.
* Small gaps can stay between a hand and the thigh. The check "slits" says when they are too many.
* Transparency that cuts a piece off the figure's outline (not a closed hole) is believed.
* Clothes of exactly the backdrop's colour cannot be told from it: ask for a plain backdrop that differs. A few levels apart
  is enough on a clean picture, more on a JPEG.
* One bone a point (GoldSrc): a long coat bends with the legs; the self-repair lowers the stretch and the creases, it
  cannot make cloth.
* The model is bound in the skeleton's pose most like the pictures (rest or a standing animation): a T-pose, or a character
  holding something, binds worse.
* Not seen in a game yet.


FILES
-----
    h9modelgen.py        entry point (make, finish, repair, parts, mcp, --check, --selftest)
    mg\                  views (the figures), carve (the visual hull, surface nets, Taubin), cut (the cut-down), mesh
                         (scale, layout, paint, files), parts (the part outlines), hand (the built hands), checks, unwrap (a copy of the playermodel maker's), rig (skeleton, pose, bones), skel (the
                         skeleton's bones by name, segments, joints), deform (the deformation measure), body (the body's
                         repairs on the voxels and the mesh), repair (the self-repair), preview (before and after pictures),
                         smak and smak_build.mjs (the .mdl through SMAK), pipeline, cli, mcp, selftest, paths,
                         triposr (TripoSR on the processor, optional), fuse (its guess cut to the views), fetch (downloads
                         checked by size and hash), triposr_files.json (the list of TripoSR's files), basemesh
                         (MakeHuman's base body: mesh, targets, rig, weights), basefit (its fit to the pictures), blender
                         (Blender found, fetched and run), blbody (the Blender body, start to end), bl\finish.py (run inside
                         Blender), blmend and bl\mend.py (the rings at the joints), touch and
                         bl\touch.py (mends by area), heal (the repair loop), toolkit (rust-blender-mcp, driven by the tool),
                         smak_look.mjs (aimed pictures), base_files.json and blender_files.json (what --with-blender fetches)
    model\triposr\       TripoSR's code, weights and configs when setup installed them (not in the repository)
    model\base\, model\blender\   the base body and the portable Blender when setup fetched them (not in the repository)
    requirements.txt, requirements-triposr.txt    what setup installs (the second only after a yes)
    CLI.txt              the command line and the MCP server
