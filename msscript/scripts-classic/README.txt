Master Sword Classic's own scripts, unchanged: only the 56 that msscript's scripts include or name (their bases,
effects, projectiles and the items of the starting stock). msscript/scripts (ours) is searched first, so a script
changed for HAVOC 9 lives there and the original stays here.

Where they come from: the scripts Master Sword Classic installs in its msc/sc.dll, unpacked by the owner's msr-web
tools (tools/scdll.py) and copied here byte for byte on 2026-12-06. Classic's scripts are published as
MSRevive/MSCScripts. They are not ours.

Licence: MSRevive/MSCScripts carries no licence yet. They are in this repository by the owner's decision, with that
stated in LICENSE.md, until MSRevive adds one; if they must go, delete this folder and point MSSCRIPT_SCRIPT_DIRS
(msscript/paths.mjs) at a checkout of Classic's scripts instead: the package, the harness and the tests read them
from there just the same.

The scripts of the mutants

From MSRevive/MSCScripts, commit a1dbaff3 (the Classic team, Thothie and greatguys1 among them), as are
the unchanged effects in this folder that only the mutants use. Ours in msscript/scripts, and the one of Classic's each was changed from:

  effects/sfx_acid_splash               effects/sfx_acid_splash
  effects/sfx_fire_burst                effects/sfx_fire_burst
  effects/sfx_flames                    effects/sfx_flames
  effects/sfx_follow_glow_cl            effects/sfx_follow_glow_cl
  effects/sfx_lightning_shield          effects/sfx_lightning_shield
  effects/sfx_poison_burst              effects/sfx_poison_burst
  effects/sfx_stun_burst                effects/sfx_stun_burst
  items/proj_acid_bomb                  items/proj_acid_bomb
  items/proj_arrow_phx_cl               items/proj_arrow_phx_cl
  items/proj_fire_ball                  items/proj_fire_ball
  items/proj_fire_bomb                  items/proj_fire_bomb
  items/proj_fire_dart_cl               items/proj_fire_dart_cl
  items/proj_glob                       items/proj_glob
  items/proj_slime_jet_cl               items/proj_slime_jet_cl
  items/proj_spore                      items/proj_spore
  monsters/base_lightning_shield        monsters/base_lightning_shield
  monsters/brute_mutant                 monsters/abomination_bone
  monsters/brute_mutant_cl              monsters/abomination_cl
  monsters/brute_mutant_toxic           monsters/abomination_venom
  monsters/burner_mutant                monsters/fire_reaver_mini
  monsters/crawler_mutant               monsters/k_larva
  monsters/crawler_mutant_toxic         monsters/k_larva_black
  monsters/crawler_mutant_toxic_cl      monsters/k_larva_black_cl
  monsters/leaper_mutant                monsters/skullcrab
  monsters/ravager_mutant_acid          monsters/swamp_reaver
  monsters/ravager_mutant_alpha         phlames/corrupted_reaver
  monsters/ravagers_cl                  monsters/reavers_cl
  monsters/revenant_mutant              minibosses/flesheater
  monsters/shambler_mutant              monsters/lumbering_dead
  monsters/stealth_mutant               monsters/k_childre
  monsters/stealth_mutant_toxic         monsters/k_childre_black
  monsters/summon/acid_ball_guided      monsters/summon/acid_ball_guided
  monsters/summon/fire_ball_guided      monsters/summon/fire_ball_guided
  monsters/summon/flame_burst_cl        monsters/summon/flame_burst_cl
  monsters/summon/npc_poison_cloud2     monsters/summon/npc_poison_cloud2
  monsters/summon/npc_poison_cloud2_cl  monsters/summon/npc_poison_cloud2_cl
  monsters/summon/poison_burst          monsters/summon/poison_burst
  monsters/summon/poison_burst_cl       monsters/summon/poison_burst_cl

The hive's further monsters

From the same commit of MSRevive/MSCScripts (a1dbaff3). Ours in msscript/scripts, and the one of Classic's each was changed
from. Each of the seventeen has three kinds besides (<name>_toxic, _acid, _alpha), short scripts of ours that include it and
one of monsters/mutant_variant_toxic, _acid or _alpha (ours, made after the Toxic Crawler, Acid Ravager and Alpha Ravager
Mutants).

  monsters/ant_mutant                   monsters/ant_red_warrior
  monsters/soldier_ant_mutant           monsters/ant_fire_warrior
  monsters/beak_mutant                  monsters/trencherbeak
  monsters/chumtoad_mutant              monsters/chumtoad
  monsters/demonwing_mutant             monsters/demonwing_venom (and demonwing_ice's size)
  monsters/big_demonwing_mutant         monsters/demonwing_venom
  monsters/huge_demonwing_mutant        monsters/demonwing_venom (phlames/phlame_bird's model)
  monsters/fire_demonwing_mutant        monsters/demonwing_venom (phlames/phlame_bird's fire)
  monsters/hunter_mutant                monsters/gloam1
  monsters/horror_mutant                monsters/horror_lightning2 with monsters/horror_fire2_ecaves
  monsters/ravenous_mutant              monsters/skeleton_ravager
  monsters/ember_ravenous_mutant        monsters/skeleton_ravager_fire
  monsters/pale_ravenous_mutant         monsters/skeleton_ravager_venom
  monsters/skeleton_mutant              (ours, on Classic's monsters/skeleton_base, as the Robot Grunt is)
  monsters/great_shambler_mutant        monsters/shambler2
  monsters/tube_mutant                  monsters/swamp_tube
  monsters/huge_mutant                  monsters/zombie_huge
  monsters/boss_tubequeen               hunderswamp/tubequeen (on the Cyclopus's boss pattern; it throws the Tube Mutants)

The Lobber Mutant

From the same commit (a1dbaff3), by Thothie. Ours in msscript/scripts, and the one of Classic's each was changed from. Its Crystal
kind (monsters/lobber_mutant_crystal) is a short script of ours that includes it and monsters/mutant_variant_crystal, and throws
items/proj_crystal_chunk (ours, after Classic's rock). It includes Classic's monsters/base_monster, already in this folder.

  monsters/lobber_mutant                monsters/troll_lobber
  items/proj_lobber_rock                items/proj_troll_rock
  items/proj_crystal_chunk              items/proj_troll_rock (the crystal piece, its explosion and splinters ours)

Classic's own scripts they include, copied unchanged from a1dbaff3 into this folder: monsters/base_damage_stack,
monsters/base_flyer_grav, monsters/base_jumper, monsters/base_monster_explode, monsters/base_pain, monsters/base_propelled,
monsters/ant_fire_cl, monsters/swamp_tube_cl, effects/sfx_gib_burst and effects/sfx_sprite.
