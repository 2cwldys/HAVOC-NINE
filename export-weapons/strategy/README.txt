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

Building
========
  node export-weapons\strategy\build\models.mjs     all six models into ts\models\h9\strategy\
  node export-weapons\strategy\build\previews.mjs   pictures of every model and skin (front, side, three-quarter)
                                                    into the folder given by --out (default: the scratchpad's strategy_art)
Each prop has its own script too: barricades.mjs, node.mjs, beacon.mjs. The shared geometry, layout and writer are in lib.mjs;
the paints in paint.mjs.

SMAK is found by the SMAK_DIR variable, else the repository's SMAK submodule (an empty folder until
`git submodule update --init SMAK`), else C:\GITStorage\smak.

Notes for the game
==================
- A new model name must be precached by the mod when the map starts (SMAK's rule 8): st_barrier, st_sandbags, st_hedgehog,
  st_scrapwall, st_node and st_beacon each need the mod's precache. Nothing here has been run in the game yet.
- The map sets each barricade's skin (0 intact, 1 damaged, 2 wrecked) and each beacon's team skin (0 neutral, 1 MSR, 2 Insurrection).
- The node and the beacon's lamp are fullbright (texture flag 4). In this build that is the flag the kit documents; whether
  Steam's GoldSrc draws it fullbright is not known to SMAK (docs/MODELS.md): check it in the game.
- Form: SMAK's check warns that the barricades and walls are boxy (a jersey barrier and a steel wall are box-like by their
  nature). These are WARNs, not errors; the check passes.
- The Half-Life comparison that SMAK suggests was not made for these sizes: the repository's valve folder has no barrel or crate
  to measure against. The sizes above are the first guesses from the brief, measured on the built models.
