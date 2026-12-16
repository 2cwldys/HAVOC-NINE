MINING LASER (weapon 45) -- its design and models, made with SMAK on the M60's
==============================================================================

Our own design (the owner, 2026-12-14): a worn, riveted industrial cutter in gunmetal and red. Armoured boxes with red
lamps on its sides, a ribbed hose to a short stock, a hooked lever on the top cover, a power cell where the M60's belt was,
a drum with a glowing red grid window, and a long finned barrel with a pointed emitter. It is a tool for mining: it does
barely any damage to people or monsters and mines every kind of crystal (docs\ARP_SPACE_ADVENTURE_PLAN.txt, section 2).

The M60 is the donor: its hands, bones, animations and the way its v_ and p_ are held stay; our gun goes onto its bones as
the Smart SMG's went onto the MP7's (export-weapons/smartpistol/build/smartgun.mjs, its README).

  build/design.mjs    draws the gun with SMAK's solids and paints its textures; writes source/v_gun.json, p_gun.json,
                      mininglaser.png (512 x 512), mininglaser_glow.png (128 x 128, fullbright) and source/design.png
  build/models.mjs    builds v_, p_ and w_mininglaser.mdl from those onto the M60's models
  previews/           pictures of the built models (the first-person idle, its animations, the p_ side, the w_ sheet)

HOW TO MAKE THEM AGAIN
  node export-weapons/mininglaser/build/design.mjs
  node export-weapons/mininglaser/build/models.mjs     (reads H9XASH/ts/models/{v,p,w}_m60.mdl; writes ts/models/h9)
