# Rolled gear (task K): design

Written 2026-12-05 from a research pass; implemented the same day (task K: the section "As built" at the end says what
was built and every choice made where this design left one). Paths are under `h9/msscript/src` unless stated;
reTS = HAVOC-NINE-main/reTS (read-only). Line numbers are as of that date.

## Storage: one 32-bit roll per cell
- Today a cell is `invcell_t { msstring Kind; int Count; }` (compat/msworld.h:282). No per-copy field.
- Classic's item save (sv_character.cpp ReadItem1 554-627, WriteItem) writes `Quality`/`MaxQuality` (two shorts) after
  the id when the item has `ITEM_PERISHABLE` (1<<8) or `ITEM_DRINKABLE`. `Restore` (inventory.cpp) ignores them.
- So: `unsigned Roll` in `invcell_t` (0 = plain, every old save unchanged). A rolled cell is saved with ITEM_PERISHABLE and
  `Quality = Roll & 0xFFFF`, `MaxQuality = Roll >> 16`; loaded back the same way.
- Check before building: does Classic do anything with PERISHABLE items (decay, quality display) if such a save is ever
  loaded by Classic itself? Untested.
- Roll layout (LSB first): tier 0-2 (0 Worn, 1 Sound, 2 Fine, 3 Prized, 4 Singular), format version 3-4 (1..3, never 0),
  perk A 5-9, perk B 10-14, three stat rolls 15-26 (4 bits each, percentiles), rating offset 27-31 (inside the tier's band).
  Percentiles and ids, not final numbers: rebalancing re-values old items.
- What a kind may roll comes from its script: `const ROLL_STATS damage,range,mag`, `const ROLL_PERKS ...`,
  `const ROLL_EXOTIC <perk>` (Singular's fixed perk), `const ROLL_BASE <rating floor>`.

## Rolled cells never stack
- MSInv_Give(..., roll): a rolled copy takes an empty cell, Count 1; plain items stack only into Roll 0 cells.
- MSInv_Move: combine only when both Rolls are 0 and Stack > 1, else swap. (Existing flaw: two same-kind Stack-1 cells
  give "That stack is full" instead of swapping.)
- MSInv_Tidy merges by Kind and re-finds wielded/worn by Kind: rewrite to keep rolled cells individual and remap
  m_WieldedCell/m_WornCell by old index -> new index.
- Empty()/MSInv_TakeCell clear Roll. pickups.cpp: `pickup_t.Roll`, NewPickup, Take, MSPickups_Drop; map keys
  `msscript_roll <value>` / `msscript_rolled <tier>`.
- equip.cpp compares kinds by pointer (`pHeld != pKind`, SwapClip): must compare cells.

## What a roll can change
| Stat | Verdict | How |
|---|---|---|
| Damage | now | multiply in Hook_TraceAttack (tsgame.cpp), monsters only |
| Headshot bonus | now | ptr->iHitgroup; check our monsters' hitboxes report a head |
| Range falloff | now | attacker to ptr->vecEndPos |
| Armour protection, per-type resistance | now | MSEquip_Protection, MSHost_PlayerTakeDamage's bitsDamageType |
| Health regen | now | timer in MSEquip_Think |
| Max health | to test | pev->max_health; TS's HUD above 100 unchecked |
| Move speed | hacky | SetPlayerSpeed re-asserted; TS resets it on slot changes |
| Magazine size | hacky | top up the clip after a reload with SetWeaponClip; HUD/prediction may mismatch |
| Fire rate, reload, spread, recoil/kick | needs reTS | a writable weapon-row export (RETS_INTERFACE_VERSION bump, and AMXX's copy) swapped in pre/post think; the client predicts from its own table, so rate and reload would mispredict |
| Attachments | out of scope | |

## Perks (feasible with our hooks)
Rolling Reload (clip refill on kill, from carried ammo), Second Wind (heal 10% on kill), Finisher (+25% under 30% hp),
Opening Shot (first hit after 3 s x1.8), Rhythm (+3% per consecutive hit up to 5), Bloodrush (+20% for 4 s after a kill),
Bane (+20% against a Classic race), Scavenger (rounds on kill), Volatile Rounds (40% splash on kill, 128 units),
Last Stand (armour: -30% damage under 25% hp, once per 60 s), Bulwark (armour: -10% slash/blunt), Fortune (+50% corpse gold).
One `MSRoll_OnKill(player, monster, cell)` called from both the TraceAttack and TakeDamage hooks.

## The inventory window
- No colour field (docs/ARP_INVENTORY.txt s5). Name `<Tier> <Base>` (32 chars, " (equipped)" takes 11);
  stats and perks in the 120-char DESC.
- Kinds are numbered globally (Known[1024]); the client keeps at most 192 kinds and SetKind replaces a known id's name
  (reTS cl_dll/h9_arpinv_model.h:318-336). So a rolled cell gets a number of its own per cell: 900+cell, 932+cell
  equipped; resend its CATALOG when (kind, roll, equipped) changes; `info <n>` resolves through the cell.
- Pictures are matched by exact name: tier names need lines in H9's sprites/h9_arpicons.txt (ask H9) or show a monogram.

## Power level
Item rating = tier band start + offset (Worn 20-60, Sound 50-100, Fine 90-150, Prized 140-210, Singular 200-260).
Five slots (sidearm, primary, special, energy/heavy, armour): best rating carried per slot, floor 2 x level.
Power = mean of the slots. Drops roll near Power. Damage/protection scale by e.g. 0.7 + 0.6 x rating / 260.
Shown on the stats sheet next to Level (statsheet.cpp's C_LEVEL label), and in pickup text ("the Prized AK47 (187)").

## Steps
1. Roll in the cell, save round-trip, harness reload test (old saves must load).
2. Roll module (character/roll.cpp): tiers, stats, perks, rating, decode, ROLL_* parsing.
3. Stack/move/tidy/split/drop/pickup rules, including the Stack-1 swap fix.
4. Window: per-cell numbers, tier names, DESC.
5. Stat effects: damage, falloff, headshot, protection, resistances, regen.
6. Perks, a few at a time.
7. Loot roller: tier weights, rating near Power; chests and monster drops.
8. Power on the stats sheet.
9. Later, optional: reTS row export for rate/reload/spread; tier picture lines.

## Risks
Prediction mismatch for any server-only change to rate/spread/reload/magazine; only our monsters see the damage roll;
hitgroup and race checks untested; max health over 100 and speed vs TS resets; the 192-kind client table; balance numbers
are placeholders.

## How tiers look (proposed 2026-12-05, owner asked for a glow by quality)
Colours: Worn grey, Sound green, Fine blue, Prized purple, Singular gold.
- On the ground: the pickup entity gets kRenderFxGlowShell in the tier colour (Fine and up; renderamt = shell
  thickness, bigger for higher tiers), plus a coloured TE_DLIGHT pulse; Prized and Singular add a short vertical beam
  (TE_BEAMPOINTS, re-sent every ~1 s) so they read from across a room. A chest or body holding one glows faintly too.
- Taking it: the pickup line as a coloured HUD message (hudtextparms colour), and a sound per tier.
- In hand: TS draws the third-person weapon on the player (no entity of its own) and the first-person view model is
  the client's, so a held-weapon glow needs a check (whether the client copies the player's renderfx to the view model)
  or a client patch from H9. A whole-body shell for Singular is possible server-side but colours the player.
- In menus: the stats sheet can colour text (H9V_SET_COLOUR); the inventory window has no colour field: the tier word
  in the name until H9 adds a colour byte (the CATALOG's spare byte after the stack is 0 today).

## As built (task K, 2026-12-05)
The numbers are in one place, the top of `src/character/rolls.cpp`: the tier table (name, colour, rating band, loot
weight, perks, stat bonus, regen, ground shell, light, beam, sound, armour look), the power shift, the aim spread, the
rating scale, the drop chance and the drop table. A roll keeps ids and percentiles, so any change there re-values old items.

What was built:
- `invcell_t::Roll` (compat/msworld.h). Saved as the design says: a rolled cell is written with ITEM_PERISHABLE (never
  with ITEM_GROUPABLE) and Quality/MaxQuality = the roll's low/high halves; MSInv_FromSave reads it back only when the
  bit is there and the roll decodes (tier 0..4, version 1..3), so old saves and Classic's characters load plain.
  Classic itself, loading such a save, would spawn our gun_* scripts (which it does not have) or a Classic item with a
  quality: untested, and not a case we ship.
- Rolled cells never stack: MSInv_GiveRolled gives one its own cell; MSInv_Give stacks only into plain cells; Move
  combines only plain stacks of a kind that stacks (two Stack-1 cells now swap: the old "That stack is full" flaw is
  fixed); Split never makes a rolled cell; Tidy keeps every rolled cell on its own and moves what is held or worn with it
  by its old cell; TakeCell and Empty clear the roll; a drop keeps the roll on the ground and a pickup gives it back.
- The window: a rolled cell is its own catalog entry, number 960 + cell (992 + cell equipped; plain kinds stay below
  960), named "<Tier> <Name>" (" (equipped)" after it), its DESC the tier, rating, stats and perks. Its CATALOG entry is
  sent again with every SLOTS (another copy may be in that cell now). `info <n>` and the text list name it too.
- Effects (equip.cpp): damage x the rating's scale x (1 + damage stat), on guns' bullets and melee items' blows, then the
  perks; armour protection x the scale x (1 + protection stat), capped at 90%; regen from armour; the kill perks from
  pickups.cpp's MonsterDied (MSEquip_OnKill).
- Loot: a monster a player kills has a rolled piece on 12% of kills, from the drop table, near the killer's power; a strike
  boss's pieces the same. They go into the killed monster's body (pickups.cpp DropRolled, chests.cpp MSBodies_AddRolled), to
  be searched for, and only when the body cannot hold them onto the ground as before. A store entry (stores.h msstoreitem_t)
  has a Roll and a State: a rolled copy is an entry of its own (MSStore_AddRolled, never added to another), the search window
  gives it as it is (GiveFromChest), and a body that goes before its time leaves it on the ground as it is
  (MSPickups_PlaceRolled). In Apollo RP's window (arp_h9_gear) the cell shows its grade, perks and condition (its key has the
  roll and the state); in msscript's own window the plain kind's name until it is taken.
- Boss loot (msscript_boss_loot, 1): instanced. A strike boss's pieces (BossDrops: the final boss's one for each player, the
  mini-boss's for its killer) carry their player's userid as an Owner (store entry and pickup_t): another player sees the cell
  empty, is refused it ("That is another player's") and does not pick it up off the ground; once the owner is not on the
  server it is anyone's (MSLoot_MayTake). 0: shared, anyone takes any. A kill's rolled piece off an adv_ map has no owner. A chest's plain weapon or armour is
  rolled as it is taken (each copy on its own, near the taker's power), as before.
- Sale: a salesman of Apollo RP who buys a weapon buys the gear it became for that weapon's price times its worth
  (salecalc.h, asked by ARP_NPCs as msscript_gear_worth): the rating's factor, 1 + (rating - 80) / 160 held between 0.6 and
  2.2, times the condition's, 1 as new to a fifth broken; then his own price as for anything.
- On the ground (pickups.cpp): the glow shell from Sound up, a dynamic light from Fine up and a 120-unit beam for Prized
  and Singular, the last two re-sent each second; taking one shows "You pick up the Fine AK47 (112)" as a HUD message in
  the tier's colour, the description in the console, and plays the tier's sound.
- Map keys: `msscript_roll <number>` (that exact roll each time) and `msscript_rolled <tier>` (0..4 or the tier's name:
  a new roll of that tier, rated in the middle of its band, each time the spot fills).
- `msscript_loot <player|all> [<tier>] [<item>]`: a rolled copy falls in front of the player, to look at the tiers.
- Harness: `--give-rolled <item> <tier>`, `--tidy`, and each rolled cell's roll and description in its inventory lines.

Choices made where the design left one (the owner may change any of them):
1. Plain items are rated 80 (MSROLL_PLAIN_RATING) and keep their script's numbers (scale x1); the scale is
   1 + (rating - 80) / 360: Worn 20-60 is x0.83-0.94 (below the starting kit), Sound about x1, Fine x1.03-1.19, Prized
   x1.17-1.36, Singular x1.33-1.5. The design's 0.7 + 0.6 x rating / 260 would have made every Worn drop and the
   starting kit weaker than today.
2. Which kinds roll: a weapon or armour that does not stack, unless its script says `const ROLL_STATS none`. Defaults
   when a script names nothing: weapons roll `damage`, armour `protection,regen`; weapon perks are all the weapon ones
   (Rolling Reload only on guns, Scavenger only on fed guns), armour perks Second Wind, Last Stand, Bulwark, Fortune.
3. Stats implemented: damage, protection, regen (health a second, 4 s after a monster's last blow). Headshot, falloff,
   max health, speed and magazine wait (see the table above). A stat roll's bonus is the tier's StatBonus (3, 6, 10, 15,
   20%) x (percentile + 1) / 16; regen the tier's RegenMax (0.5 to 3 health a second) the same way.
4. Perks per tier: Worn 0, Sound 1, Fine 1, Prized 2, Singular 2 (its first the script's ROLL_EXOTIC when it names one:
   our guns name one each: AK47 Rhythm, Beretta Opening Shot, M3 Volatile Rounds, Laser Rifle Rolling Reload, M60
   Bloodrush). Perks built: Rolling Reload, Second Wind, Opening Shot (x1.8), Rhythm (+3% a hit within 1.5 s, to 5),
   Bloodrush (+20% for 4 s), Scavenger (a quarter clip of rounds), Volatile Rounds (40% of the killing hit within 128
   units, no chain), Last Stand (x0.7 for 6 s under 25% health, once a minute), Bulwark (x0.9 on every blow: the
   protection hook has no damage type, so not slash/blunt only), Fortune (+50% of the body's gold). Finisher and Bane
   need the target in MSEquip_HitDamage (tsgame.cpp passes none): not built. A shotgun's pellets in the same moment
   count as one shot for the perks.
5. Tier weights 40/32/18/8/2, shifted by the power: Worn x(1 - P/150), Fine x(1 + P/150), Prized x(1 + 2P/150),
   Singular x(1 + 3P/150). The rating aims at the power -10..+15, clamped into the tier's band (near an edge when the aim
   is outside it). ROLL_BASE is a floor on the rating.
6. Power level: the five slots are the equip slots (primary, special, heavy, melee) and armour, each the best rating
   carried (equipped or not); an empty slot 2 x level. Shown in the pickup line and used by drops; NOT on the stats sheet
   yet (statsheet.cpp's C_LEVEL line is not task K's: a one-line change, `MSRoll_Power(pPlayer)` after the level).
7. Colours (r g b): Worn 160 160 160, Sound 60 220 60, Fine 60 120 255, Prized 170 60 230, Singular 255 200 40.
   Ground: Worn nothing; Sound shell 4; Fine shell 8 and light 100 units; Prized shell 12, light 140, beam width 3;
   Singular shell 18, light 180, beam width 6.
8. Sounds: Worn items/9mmclip1.wav (today's pickup), Sound items/gunpickup2.wav, Fine items/suitchargeok1.wav (Half-Life's,
   in H9's valve), Prized magic/energy1.wav, Singular magic/temple.wav (Classic's, GPLv3, added by package.mjs). Not
   listened to: the owner should.
9. Armour looks (classes.cpp), for rolled armour whose script names no ARMOR_LOOK: Worn dust or mud (by a roll bit, so a
   copy keeps its look), Sound soot, Fine the class's plain armoured model, Prized xcc, Singular tengu; a class with no
   model for a look shows its armoured model (the Recon has neither xcc nor tengu).
10. Held weapons do not glow (the design's open question stands); chests and bodies holding a rolled item do not glow
   (a chest's items are rolled only when taken).
