STRATEGY MODE PROPS -- HAVOC 9's Strategy game mode, the first simple models (apocalyptic military: worn, rusted, scorched;
olive and grey metal; hazard stripes). Our own design, drawn with SMAK (the kit in the SMAK folder) and painted by script.
Nothing is copied from any other game's art, names or designs.

  build\        the scripts that make them (see "Building" below)
  ts\models\h9\strategy\   the finished .mdl files, laid out as they go in the game (ts\models\h9\strategy\*.mdl)

The models (sizes in units, about an inch; a player is 72 tall)
==================================================================

  st_barrier.mdl     Barricade: concrete jersey barrier. 96 long, 24 wide at the foot, 40 tall. 116 triangles.
                     Skins: 0 intact, 1 damaged (cracks, chips to the base, soot, strikes), 2 wrecked (heavy scorch, holes, rust).
                     Olive top, a hazard band across the upper slope, chamfered ends, forklift slots, two lifting loops, a
                     stencilled number and an orange reflector.

  st_sandbags.mdl    Barricade: sandbag wall. 64 long, 18 deep (two bags), 40 tall (four courses of 10). 720 triangles.
                     Skins: 0 intact, 1 damaged (torn canvas shows the sand), 2 wrecked (scorched, holed). Olive and khaki sacks,
                     each bag a little different in size and sag, tied ends, dirt splashed up.

  st_hedgehog.mdl    Barricade: steel tank-trap hedgehog. 48 wide, 43 deep, 39 tall (three crossed girders of angle iron, an L
                     section, on foot plates, gussets at the hub, a hazard band near each top). 260 triangles.
                     Skins: 0 intact, 1 damaged (rust, worn olive), 2 wrecked (heavy rust, scorch).

  st_scrapwall.mdl   Barricade: scrap-metal wall panel. 96 long, 8.5 thick (the loose scrap), 72 tall. 708 triangles.
                     Posts, four corrugated sheets a little off plumb (olive, grey, rusted, one hazard-painted with a stencil),
                     braces, a sill and top rail, loose scrap plates. Three textures (sheets, frame, scrap).
                     Skins: 0 intact, 1 damaged (rust blooms), 2 wrecked (heavy rust, scorch).

  st_node.mdl        Resource node: a glowing crystalline-ore vent in the ground. 125.5 wide (a 64 radius), 42 tall at the
                     top crystal. 872 triangles. One skin.
                     Two textures: the pad's rock and the iron ring (st_node), and the crystals and the vent's core
                     (st_node_glow, FULLBRIGHT: it glows without light). The map places it; a refinery sits on top.

  st_beacon.mdl      Capture zone beacon: a radio mast with a lamp on top. 28 square at the pad, 160 tall. 756 triangles.
                     Three skins, the team's housing colour: 0 neutral grey, 1 MSR blue, 2 Insurrection red.
                     The lamp lens is FULLBRIGHT.

Skins and bodygroups: the barricades change by SKIN (a skin family; the entity's skin number picks it, 0 to 2). The
damaged and wrecked skins are the same triangles painted worn, not different geometry, so the game shows them by skin only.
Bodygroups were not used: a barricade is one body. (SMAK supports bodies; a broken-off part would be a second body.)

The set pieces (the Rustwater map's ART FOR THE SET PIECES: props that replace brush blockouts)
==============================================================================================
Made by setpieces\ (its own scripts; the same SMAK, the same writer and layout as build\). Each has two skins: 0 intact (soot,
rust runs), 1 damaged (cracks, chips to the bare metal or aggregate, scorch, a hole). Sizes in units, measured on the built models.

  st_pipe.mdl          Industrial pipe, lying on the ground, along x. 256 long, 77 across (the body 64, the flanges 77).
                       228 triangles. Flanged at -x, a flange in the middle, the +x end broken (its last rings cut to an uneven
                       break, the bore open). Skins: 0 intact, 1 damaged. Rust-red, iron on the ends and flanges.

  st_pipe_broken.mdl   The bent, broken pipe: the same section on a bend of about 40 degrees in plan. 211 long, 122 wide, 77 tall.
                       184 triangles. Flanged at its start, broken at the bend's far end. Skins: 0 intact, 1 damaged.

  st_girder.mdl        Lattice girder (a relay mast's fallen top): two side frames of angle iron, top and bottom chords, a vertical
                       every 32, zig-zag diagonals, plan ties. 388 long, 28 wide, 46 deep. 1,220 triangles. Skins: 0 intact (iron,
                       a rust bloom or two), 1 damaged (rust, chips to the iron, a hole). The boxiness is WARN-level (a truss).

  st_girder_twisted.mdl The same truss with a quarter turn (90 degrees) from one end to the other. 388 long, 51 by 51. 1,220
                       triangles. Skins as st_girder.

  st_slab_a.mdl        Concrete slab, 256 by 128 by 24, lying flat. The slab is 232 long and its +x end broke: seven rebar bars run
                       out of the break for 24 units (the outer two bent up). 244 triangles. Skins: 0 intact, 1 damaged. Rebar
                       is its own texture (st_slab_a_rebar).

  st_slab_b.mdl        L-shaped concrete slab, 256 by 128 by 24: one corner broke off, leaving a notch. Rebar out of both broken
                       faces (three into the notch's corner, four along its edge). 264 triangles. Skins: 0 intact, 1 damaged.

  st_orecar.mdl        Tipped mine cart on its side (75 degrees about its low outer edge): a tapered hopper 96 long on two rails,
                       four wheels on two axles, and the ore it spilled (14 faceted stones) on the ground beside its open side.
                       96 long, 104 wide (with the ore), 60 tall. 820 triangles. Three textures (body, iron, ore), each in two
                       skins. The rust-red body; the hazard stripes of the H9 rust cart are not on it (the paint cannot place
                       stripes once the cart is turned: a second texture on a separate part would do it).

  st_towershell.mdl    Curved shell fragment of a cooling tower: an arc of 80 degrees on a radius of 120, a wall 12 thick, 256 tall at
                       its highest point, the top broken to an uneven edge, two reinforcing bands on its face. 46 by 165 by 256.
                       170 triangles. Concrete with soot runs. Skins: 0 intact, 1 damaged. A cylinder, not a hyperboloid: SMAK's
                       sweep takes a path in one plane, so the tower's waist (the narrowing) is not in it.

  st_stackcrown.mdl    The top ring of a broken chimney stack, 192 across (a 12-thick wall, 24 tall, a band at its foot and one at
                       its middle), lying on its side (tipped 75 degrees, resting on its rim), its rim broken unevenly. 196 by 73 by
                       194. 576 triangles. Concrete (st_stackcrown) and rust-banded iron (st_stackcrown_band). Skins: 0, 1.

Set pieces: a player is 72 tall; the pipe's flange (77 across) is about one player's height. Each set piece is one body and one
model: the map places it with a clip box over it (as for the barricades). Gaps in SMAK: none blocked the build (its sweep carries
the pipe's bend and the rings' broken rims; the flanges and ore are its solids).

Building
========
  node export-weapons\strategy\build\models.mjs     all six models into ts\models\h9\strategy\
  node export-weapons\strategy\setpieces\models.mjs  the nine set pieces into ts\models\h9\strategy\ (see its header)
  node export-weapons\strategy\setpieces\previews.mjs  their pictures (default: the scratchpad's strategy_setpieces)
  node export-weapons\strategy\build\previews.mjs   pictures of every model and skin (front, side, three-quarter)
                                                    into the folder given by --out (default: the scratchpad's strategy_art)
Each prop has its own script too: barricades.mjs, node.mjs, beacon.mjs. The shared geometry, layout and writer are in lib.mjs;
the paints in paint.mjs.

SMAK is found by the SMAK_DIR variable, else the repository's SMAK submodule (an empty folder until
`git submodule update --init SMAK`), else C:\GITStorage\smak.

Notes for the game
==================
- A new model name must be precached by the mod when the map starts (SMAK's rule 8): st_barrier, st_sandbags, st_hedgehog,
  st_scrapwall, st_node and st_beacon each need the mod's precache, and so do the nine set pieces (st_pipe, st_pipe_broken,
  st_girder, st_girder_twisted, st_slab_a, st_slab_b, st_orecar, st_towershell, st_stackcrown). Nothing here has been run in the game yet.
- The map sets each barricade's skin (0 intact, 1 damaged, 2 wrecked) and each beacon's team skin (0 neutral, 1 MSR, 2 Insurrection).
- The node and the beacon's lamp are fullbright (texture flag 4). In this build that is the flag the kit documents; whether
  Steam's GoldSrc draws it fullbright is not known to SMAK (docs/MODELS.md): check it in the game.
- Form: SMAK's check warns that the barricades and walls are boxy (a jersey barrier and a steel wall are box-like by their
  nature). These are WARNs, not errors; the check passes.
- The Half-Life comparison that SMAK suggests was not made for these sizes: the repository's valve folder has no barrel or crate
  to measure against. The sizes above are the first guesses from the brief, measured on the built models.

The buildings (HAVOC 9 Strategy: st_build's models, export-weapons\strategy\buildings\)
=====================================================================================
Made by buildings\ (lib.mjs, one script per building, models.mjs writes them, previews.mjs draws them). They go to
ts\models\h9\strategy\ and are copied into H9XASH\ts\models\h9\strategy\, where st_build finds them and stops using its placeholders.
  st_barracks.mdl   384 long, 256 wide, 160 tall (with the flag). Bunkhouse of ribbed steel on a plinth under an arched roof (a
                    barrel vault), a sandbagged entrance porch at -x, blast walls along the sides, propped window shutters (some
                    windows lit), a side door, roof cowls and a stove pipe, a generator at +x, the team flag. 3044 triangles.
  st_refinery.mdl   126 square, 96 tall. A deck round an octagonal well over the node (the vent shows through), an extraction
                    hood in the side's colour on four splayed legs with its stack and a glowing collar, two tanks with ladders
                    and team bands, a pump skid, flanged pipe runs, a rail, lit corner lamps. 2192 triangles.
  st_armory.mdl     128 long, 92 wide, 90 tall. Up-armoured container open at -x: sloped armour plates on its sides, a
                    chamfered roof, a hazard door frame and a sign board, the lit inside with a rifle rack and crates. 714 triangles.
  st_tower.mdl      64 by 60 with its sandbags, 78 tall. MG Tower: a sandbag ring, splayed legs braced in X, a ladder, a platform
                    with a sloped armour skirt and rail, the gun (jacket, muzzle, ammo box) behind an angled shield in the side's
                    colour. The gun does not turn in the model. 1812 triangles.
  st_lab.mdl        152 long, 122 wide, 150 tall. Research Lab: panelled module on a plinth, a raked band of lit glazing, a
                    roof edged in the side's colour, an airlock porch, lit windows, cooling units, gas bottles, a dish on a
                    pedestal, a lattice mast to 150 with a beacon. 1416 triangles.
  st_factory.mdl    The Vehicle Factory (docs\STRATEGY.txt 5.1, 8.10.9). A hall 300 x 224 under a sawtooth roof (three north-
                    light teeth), a steel roll-up shutter raised over a 200 x 144 opening onto the lit hall, a steel portal,
                    hazard jamb guards, bollards and amber lamps; a lit two-storey control room (-y front) and a plant room with
                    two stacks (+y back); H-section columns on sloped feet; an apron out to x 330 under the roll-out point
                    (ST_FACTORY_PAD 320); a crane runway cantilevered over it on tie rods with a bridge, hoist and hook. 486 x
                    292 x 252 overall. 2702 triangles.
  st_depot.mdl      The Repair and Refit Depot. A service yard (128 x 224): fuel island under a canopy (pumps in the side's
                    colour, lit read-outs), two horizontal fuel tanks, a parts store, hose reels, a light mast with a lit lamp bar,
                    a rail; a yellow knuckle-boom crane reaching out over the bay. The bay: a flat apron in front with the parking
                    box (the side's colour, hazard corners, chevrons, a stencil) centred on ST_DEPOT_PAD (240), sized for the tank
                    (316 x 196 inside: its hull 301 x 171; the gun reaches over the apron's end). 494 x 244 x 175 overall. 1944 triangles.
  st_supplydepot.mdl The Supply Depot. A loading dock (192 x 192, 24 high) with a ramp, an open-sided hall over its back half (122 to the
                    ridge), a rack, pallets, a forklift, a floodlight mast (171). The supply lorry (st_supply) stands ALONGSIDE it in a flat
                    lane in front: x 96..262, y -208..208, its middle at x 179. Bodypart 1 "stock": 0 empty, 1 a third, 2 two thirds, 3 full
                    (the lorry's own goods, buildings/goods.mjs). 360 x 416 overall. 2000 to 3160 triangles. Nine skin families.
  st_supplycrate.mdl What a destroyed supply lorry leaves (node buildings/supplycrate.mjs <file.mdl>; not in models.mjs). A heap of the lorry's
                    goods, scorched, on a pallet in a patch of ash that goes 14 under the ground (no gap on a slope up to about 27
                    degrees). Bodypart 1 "heap": 0 small, 1 medium, 2 large. About 50 across, 30 to 39 high. 290 to 396 triangles. One skin.
  st_radar.mdl      Radar Mast. 105 x 90, 224 tall. Plinth, an equipment shelter (clad steel, air unit, whip, door, side-coloured eave band and
                    badge) and two cabinets beside the foot, a tapering lattice mast (four legs, rungs, X bracing, aviation orange bands)
                    whose AXIS IS THE MODEL ORIGIN, ladder on -x, a platform near the top, a cable run, two fullbright lamps on arms and a
                    turntable flange whose top is z 224. 2800 triangles. Nine skin families.
  st_radar_dish.mdl The rotating antenna (a separate model; the plugin spins it about z). Origin = its rotation axis at its mounting
                    flange (z 0 = the mast's z 224). A curved slotted-bar reflector (concave to +x, middle 4 behind the axis) on a truss
                    backing, a feed horn on four struts, side-coloured edge strips. 46 x 101 (inside radius 52 about the axis), 47.5
                    tall. 1396 triangles. Nine skin families (the mast's skin number).
  st_helipad.mdl    Helipad. Deck 480 x 480, top at z 4; steel plate, touchdown circle and H (pale), side-coloured band and corner marks,
                    hazard edges, 32 fullbright edge lamps, tie-down rings. Props only in the corners (all outside radius 250): windsock
                    (110 tall) +x+y, lit fuel bowser -x+y, crates +x-y, fire point -x-y. 2076 triangles. Nine skin families.
  st_supplydepot.mdl Supply Depot (buildings/supplydepot.mjs, goods.mjs). Box 192 x 192, eaves about 100, mast 171; a lorry lane in
                    front (x 96..262, y -208..208). Bodypart 1: the goods, 4 models (empty, a third, two thirds, full). Nine skins.
  st_rtower.mdl     Rocket Tower. 68 x 68, 96 tall. Sandbag ring, armoured octagonal pedestal braced to a foot plate, turntable, launcher pod
                    facing +x (2 x 2 tubes, dark mouths at x 30, z 70 and 84), seeker block on top, side-coloured armour plates and badge.
                    1676 triangles. Nine skin families.
  st_aatower.mdl    Anti-Air Tower (buildings/aatower/, not installed yet: the owner sees it first). 68 x 68, 108 tall. Sandbags, outriggers, armoured
                    column, a head that turns (controller 0, yaw) with a tracking radar, two boxes of four missiles that tilt (controller 1, elevation
                    -5..75), a search radar that the idle animation turns. Attachments 0 muzzle_l, 1 muzzle_r, 2 tracker, 3 backblast; sequences 0 idle,
                    1 fire, 2 off. Skins as every building: 3 x side + stage.
  st_atgun.mdl      Anti-Tank Gun (buildings/atgun/: node buildings\atgun\models.mjs, then previews.mjs). A gun on a turning mount behind a shield with
                    a slit; where its gunner stands, its pin and muzzle are in atgun/rig.json. FIFTEEN skins, 3 x side + stage: 0 nobody's, 1 blue,
                    2 red, 3 yellow, 4 green; stage 0 whole, 1 damaged, 2 badly damaged.
FORTIFICATIONS (build\fortify.mjs, node buildings\models.mjs writes them too): barricades with THREE skins, stage only (0 intact, 1 damaged,
2 wrecked), like build\barricades.mjs.
  st_razorwire.mdl  125.5 x 29 x 40 (x -62.8..62.8). Two concertina coils (radius 13 and 6.5 along x) on three X-section pickets, barbs.
                    3204 triangles.
  st_gate.mdl       128 x 16 x 88. Two steel posts (hazard band, to 88), two framed corrugated leaves 57 wide, z 4..80, a brace, latch, GATE
                    stencil. 688 triangles.
  st_gate_open.mdl  The same posts, both leaves swung 90 degrees about their hinges toward +y (128 x 64.7 x 88). 688 triangles.
  st_platform.mdl   Watch Platform. 128 x 128, 136 tall (rim). Four posts braced in X, plank deck (top z 96), plate rim 40 above it with a
                    40 wide gap on -x, a ladder on the -x face at y 0 (ground to the deck, grab rails to 112). 992 triangles.
  st_charge.mdl     16 long, 12 wide, 9 tall. Demolition block charge with a fullbright red lamp. NOT loaded by st_build (see below).
Each building model is 3 to 5 MB: nine skin families of 256-square textures (a few smaller ones, and the lit glass and lamps
one picture for every family). The buildings and barricades use build\lib.mjs's packed layout: each texture laid out on its own
triangles, one zone for each way a face looks (+x, -x, +y, -y, +z, -z), packed at the finest texel that fits, so small parts
are painted finely and a wall's front is painted apart from its back.

THE SKINS. Each building has nine skin families: skin = 3 * team + stage.
  team   0 neutral grey, 1 MSR blue, 2 Insurrection red (the side number: 1 MSR, 2 Insurrection; as st_beacon)
  stage  0 intact, 1 damaged (cracks, chips, soot), 2 heavily damaged (heavy scorch, holes, rust)
  So neutral is 0, 1, 2; MSR 3, 4, 5; Insurrection 6, 7, 8. The charge has one family (0).
  st_build (build_skin) shows 3 * side + stage on the seven base buildings when their art model is loaded (St_StageSkin: stage
  0 at 75% health and up, 1 from 75 down to 25%, 2 under 25% and the wreck); a neutral building keeps side 0.

NOT MADE, AND WHY
  - A frame model: st_build draws an unfinished building with the SAME model, see-through and tinted in its side's colour
    (look()), so there is no st_frame.mdl to make.
  - The demolition charge is not loaded: st_build's SB_DEMO_MDL is models/ammopack.mdl. To use st_charge.mdl, point that define
    at models/h9/strategy/st_charge.mdl (it is precached only if st_build precaches it).
  - The blinking light: a model cannot blink. The lamp is fullbright; the plugin should flash it (a renderamt or a second skin).

SIZES AGAINST st_build's collision boxes (g_khx, g_khy, g_khz in st_build.sma: half x, half y, height):
  barracks 192 128 160, refinery 63 63 96, armory 64 46 90, tower 32 30 78, lab 76 61 150 (the models' own sizes).
  factory  160 144 176: the hall with its control room and plant room, to the eaves. The apron (2.5 high, driven on) and the
           crane runway (186 up) stand outside the box on purpose; so do the roof's teeth, vents and stacks above 176.
  depot    64 112 100: the service yard. The bay in front (flat, driven on: the vehicles park on it) and the crane's jib
           (overhead) stand outside the box on purpose.
  radar    48 40 224 (the mast 105 x 90 x 224 incl. shelter; the dish adds nothing to the box: it turns above z 224).
  helipad  240 240 4 (the deck; the windsock to 110 and the corner props stand above/outside the 4 high box on purpose).
  rtower   32 32 96 (the model 68 x 68: the sandbag ring and tube mouths stand slightly outside).
  razorwire 64 16 40 (coil barbs to y +-14.7); gate 64 8 80 (posts to 88 and 16 deep stand outside); platform 64 64 96 (rim to 136).

Building (run from the repository root)
  node export-weapons\strategy\buildings\models.mjs     the buildings into ts\models\h9\strategy\
  node export-weapons\strategy\buildings\previews.mjs   the pictures (heavy-job lock): per building a sheet of all nine skins,
                                                        a scene with a TS player (merc.mdl) and, for the factory and depot,
                                                        the tank in its doorway or on its bay, in each side's colours, and
                                                        four other views (--only st_factory,...; default --out: the
                                                        scratchpad's strategy_buildings). Copies of the scenes are kept
                                                        in buildings\previews\.

