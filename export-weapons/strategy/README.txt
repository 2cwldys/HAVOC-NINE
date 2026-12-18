STRATEGY MODE PROPS -- HAVOC 9's Strategy game mode, the first simple models (apocalyptic military: worn, rusted, scorched;
olive and grey metal; hazard stripes). Our own design, drawn with SMAK (the kit in the SMAK folder) and painted by script.
Nothing is copied from any other game's art, names or designs.

  build\        the scripts that make them (see "Building" below)
  ts\models\h9\strategy\   the finished .mdl files, laid out as they go in the game (ts\models\h9\strategy\*.mdl)

The models (sizes in units, about an inch; a player is 72 tall)
==================================================================

  st_barrier.mdl     Barricade: concrete jersey barrier. 96 long, 24 wide at the foot, 40 tall. 20 triangles.
                     Skins: 0 intact, 1 damaged (cracks, chips to the base, soot), 2 wrecked (heavy scorch, holes, rust).
                     Olive top, a hazard band across the upper slope.

  st_sandbags.mdl    Barricade: sandbag wall. 64 long, 18 deep (two bags), 40 tall (four courses of 10). 720 triangles.
                     Skins: 0 intact, 1 damaged (torn canvas shows the sand), 2 wrecked (scorched, holed). Olive and khaki sacks.

  st_hedgehog.mdl    Barricade: steel tank-trap hedgehog. 48 wide, 43 deep, 39 tall (three crossed girders on foot plates).
                     116 triangles.
                     Skins: 0 intact, 1 damaged (rust, worn olive), 2 wrecked (heavy rust, scorch).

  st_scrapwall.mdl   Barricade: scrap-metal wall panel. 96 long, 8.5 thick (the loose scrap), 72 tall. 688 triangles.
                     Posts, four corrugated sheets (olive and grey), braces, a sill and top rail, loose scrap plates.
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
