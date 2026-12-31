# msscript: credits

The adventure mode stands on other people's work. This is who made what it uses, and under which terms. LICENSE.md at
the repository's root has the same in its table ("The adventure mode"), and the H9-wide credits are in
`creds_attribution.txt`.

## Master Sword Classic

- **Master Sword**, the Half-Life mod, by the Master Sword team, and **Master Sword Classic**, kept alive by
  **MSRevive** ([github.com/MSRevive](https://github.com/MSRevive)). The script language, the monsters, the items, the
  stats and the skills that msscript runs are theirs.
- **Master Sword Classic's source**, as published by **BerntA**
  ([BerntA/MasterSwordClassic](https://github.com/BerntA/MasterSwordClassic), GPLv3). msscript's interpreter
  (`src/core/`), its character code (`src/character/*_classic.cpp`, `mscharacter.cpp`, `sv_character.cpp`), its monster
  code (`src/monsters/`) and the helpers in `src/host/` are copied from it; every change is fenced and marked
  `// msscript:`. Its license text: `../THIRD_PARTY_LICENSES/MasterSwordClassic-BerntA-GPLv3.txt`. That tree also carries
  Valve's Half-Life SDK files with their own headers (see LICENSE.md).
- **Master Sword Rebirth's client** (MSRevive, [MSRevive/MasterSwordRebirth](https://github.com/MSRevive/MasterSwordRebirth),
  Half-Life SDK license). The character screen in `reTS/cl_dll/ms/ms_charsel*` is ported from its
  `vgui_choosecharacter.cpp`. Its license text: `../THIRD_PARTY_LICENSES/MasterSwordRebirth-HalfLife1SDK-LICENSE.txt`.
- **Master Sword Classic's models, sprites and sounds** (MSRevive, [MSRevive/assets](https://github.com/MSRevive/assets),
  GPLv3). Five of the adventure's monsters, the hive's seventeen further mutants and the Tube Queen Mutant are re-skins of
  its models (`models/NOTICE.txt`), and `tools/package.mjs`
  installs the files the scripts ask for from a Master Sword Classic install. Its license text:
  `../THIRD_PARTY_LICENSES/MSRevive-assets-GPLv3.txt`.
- **The weather's names for maps**: the entity `mstrig_weather`, the worldspawn key `weather`, the `weather/` helpers, the
  fog names and the target `weatherchange_<name>` are Master Sword Classic's, so that a map made for it works. The weather
  itself (`h9_weather.sma`, `reTS/cl_dll/h9_weather*`) is H9's own code; none of Classic's code, scripts, sprites or sounds
  is in it.

## Master Sword's scripts: license pending

The monster, item and player scripts the adventure runs are Master Sword Classic's scripts
([MSRevive/MSCScripts](https://github.com/MSRevive/MSCScripts)), edited for HAVOC 9's faster fights and its classes, plus
scripts of H9's own written in the same language (the level-up, the strike's boss, the class guns, the chests). Ours and
our edits are in `scripts/`; Classic's unchanged originals that ours include are in `scripts-classic/`, a folder of their
own so that they can be dropped as a whole (`scripts-classic/README.txt`).

MSCScripts has no license file. MSRevive has been asked to add one. Until they answer, the scripts are included at the
H9 maintainers' discretion, credited to MSRevive and the Master Sword team, and they will be removed or relicensed as
MSRevive decides. H9 claims no rights over them.

### The mutants

The twelve mutants (stealth, crawler, leaper, shambler, burner, revenant, brute and ravager, with their variants) are
monsters of Master Sword Classic: their scripts are the Classic team's work, **Thothie** and **greatguys1** among them,
renamed and rebalanced for HAVOC 9. Which of Classic's scripts each one comes from is listed in
`scripts-classic/README.txt`. Their models are MSRevive's (MSRevive/assets, GPLv3).

The hive's further mutants (the Ant, Soldier Ant, Beak, Chumtoad, Demonwing, Big, Huge and Fire Demonwing, Hunter, Horror,
Ravenous, Ember and Pale Ravenous, Skeleton, Great Shambler, Tube and Huge Mutants, each with its toxic, acid and alpha
kinds) and the Tube Queen Mutant, a boss for adventure maps, are Master Sword Classic's monsters too: their scripts are the
Classic team's work (greatguys1's chumtoad among them), renamed and rebalanced for HAVOC 9 as the twelve were
(`scripts-classic/README.txt`). Their models are by the Master Sword team and the Master Sword Classic team, released by
MSRevive (MSRevive/assets, GPLv3), every picture painted again by H9 for the Mars hive (`models/NOTICE.txt`).

The Heavy Mutants and the Heavy Mutant Grunt are H9's own: models, animations, paint and scripts (`../export-weapons/strategy/mutants/blender/`,
gun*.py, and `models/monsters/heavy_mutant.mjs`). Their scripts stand on Classic's monster base (`scripts-classic/`). Their voices are
recordings (CC0) of **Tim Rochow** (Orc Commander and Demon Lord), with cries by **EmoPreben**, **thebardofblasphemy** and **Darsycho**; the
swearing lines are a synthetic voice (Kokoro, Apache 2.0). Their other sounds are recordings (CC0) by Ben Jaszczak, Brian Nelson, Kevin Heras,
Matthew Nanney, rubberduck, qubodup, artisticdude, Kenney, HaelDB, bart, BMacZero and mikeask. Every file and its page:
`../tools/minigun-mutant-sources/ORIGIN.txt`.

The Rust Hound, the Gatecrusher and the Sand Reaper Mutants, each with its toxic, acid and alpha kinds, are H9's own: models,
animations, paint and scripts (`../export-weapons/strategy/mutants/`, `models/NOTICE.txt`). Their scripts stand on Classic's
monster base (`scripts-classic/`), and their voices are Master Sword Classic's sounds (MSRevive/assets, GPLv3).

The Lobber Mutant, the hive's rock thrower, and its Crystal kind for the asteroid's mine are Master Sword Classic's Troll Lobber
(`monsters/troll_lobber.script` and its rock, `items/proj_troll_rock.script`, by **Thothie**), renamed and rebalanced for HAVOC 9
(`scripts-classic/README.txt`). Its model is Classic's troll (`models/monsters/troll.mdl`, MSRevive/assets, GPLv3), painted again
by H9 (`models/NOTICE.txt`), and its sounds are Classic's troll's (`sound/monsters/troll/`, MSRevive/assets, GPLv3). The Crystal
Lobber's thrown crystal and its splinters are Apollo RP's mined crystal piece (`models/h9/w_crystal.mdl`, H9's own); its model
(`models/monsters/lobber_mutant_crystal.mjs`) is the same troll, painted again, with H9's own crystals (`modelling/make-crystals.mjs`)
in its hands and growing from it.

## The Specialists

- **The Specialists 3.0** by Filippo "Morfeo" De Luca, Lorenzo "John_Matrix" Pasini and the TS team. The adventure runs
  in their game, and uses their sounds (the robot grunt's gunfire, among others) by name, without copying them.
- **Five tracks from the 1984 movie Nineteen Eighty-Four** in `sound/music/` (`itsadream`, `ihateher`, `fivefingers`,
  `deadinsects`, `twoplustwo`), played by name, without copying them.
- **The "merc" player model** by **Morfeo** (model) and **Omega** (skin mapping and skin). The robot grunt
  (`models/monsters/robot_grunt.mjs`, its input model in `models/monsters/robot_grunt_src/`) is our own mesh and paint on merc's skeleton, with animations made from merc's.
  Its readme (`models/monsters/merc.txt`) says: "Don't reproduce or modify the model without permission, don't use it in
  a total conversion/mod without permission, and don't use it for anything other than playing Half Life and having fun."
  No such permission is on file. This is an open question for the H9 maintainers.
- Cyclopus and Insane Cancer models by Thomas von Winkler (thomasvonwinkler; signed made_by_winkler, www.specialistsmod.net.ru), provided by the owner (`models/monsters/winkler.txt`). They keep TS's player animations.
- The item models' first-person arms and animations are TS's `v_katana` and `v_sealknife`, and their third-person rigs TS's
  `p_katana` and `p_sealknife`; only the weapons' meshes and pictures are ours. The same open question applies.

## Music

A strike plays tracks from `sound/music/` by name; the adventure adds no music file. adv_mars uses `rachels_song`,
`clubbedtodeath_ii`, `supression`, `grammaton_cleric` and `equilibrium`. These were added to H9 before the adventure
mode and have no license on file in the repository. A map maker can point `ms_music` and the `music` keys at any
other track.

## Tools and engine

- **SMAK**, the Studio Maker Asset Kit (deoroot and stevenlafl, MIT; the `SMAK` submodule). The monster and item models,
  the item pictures and adv_mars (through SMAK's forge) are built with it.
- **Metamod-R** (GPLv3): msscript is a Metamod plugin, built against its headers (`include/metamod/`).
- **The Half-Life SDK** (Valve): the engine headers in `include/sdk/`.
- **VHLT/SDHLT** map compilers compile adv_mars.
- **Xash3D FWGS** runs it all. The crash on quit that the adventure exposed was fixed in H9's own engine patch
  (`xash3d-h9-patches`).

## Study only

Sven Co-op's maps were studied for their layout and pacing (`design/coop-maps-study.md`). Nothing from Sven Co-op or
from Half-Life's campaign was copied into this folder.

## H9's own

Everything else in `msscript/` and `reTS/cl_dll/ms/` is H9's work: the adventure's plugin code, its classes, rolled
gear, shields, abilities, strikes, ammo and death rules, its maps' sheets, its synthesized shield sounds
(`sounds/make_sounds.mjs`) and its synthesized stand-ins for Half-Life's sounds and sprite (`sounds/make_replacements.mjs`), its item pictures (`icons/`) and the client's HUD.
