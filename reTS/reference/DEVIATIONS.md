# Deviations from TS 3.0

reTS matches the original's external interface (see CLAUDE.md). This file lists where it does not match
the original: first the additions made on purpose, then the differences the build forces. coverage.py
reports each added cvar or export as EXTRA; this file is why that is expected.

## Deliberate

Each of these leaves the original's behaviour as the default unless it says otherwise.

### mp_teammodels_force (server cvar, default 1)

TS 3.0's `CHalfLifeTeamplay::ClientUserInfoChanged` (ts_i386.so 0xd4d18) compares the client's `model`
key to the team name, and on any mismatch writes a random model from the team's `mp_teammodels` list
(`CTSGameRules::GetPlayerModel`, 0x69a08). Team names never match a model, so any userinfo change (a
name change, a rate change) re-rolls the player's model, and a plugin that sets custom models has to set
it again after each one. Every write goes out to every client.

The value is how much the server forces the model:

- `0`: off. The server never writes the `model` key: not on a userinfo change (neither TS 3.0's
  multiplayer check nor its teamplay re-roll) and not on a team change. A plugin, or the player, owns
  it; keeping players off the other team's models is then the plugin's job. For match plugins that give
  each class its own models, which `mp_teammodels` (three per team, fifteen characters each) cannot list.
- `1`: the original behaviour.
- `2`: a model from the player's own team list is kept, and the pick remembered
  (`CBasePlayer::m_iPlayerModel`). Any other model, the other teams' included, is put back to the team
  model the player already had instead of a new random one. A team change (`ChangePlayerTeam`) still
  stamps a random one from the new team's list, as the original does.

Code: `dlls/game.cpp` (the cvar), `dlls/teamplay_gamerules.cpp` (the teamplay gates and
`ChangePlayerTeam`), `dlls/multiplay_gamerules.cpp` (the multiplayer check, for `0`).
Requested by a server operator running model plugins under teamplay, 2026-10-15.

### Standing up from a duck on a floor the hulls disagree about

TS 3.0's `PM_UnDuck` tests the standing hull exactly 18 units above the ducked origin and stays ducked when that
spot is solid. On a map whose standing and ducking clip hulls put a floor a few hundredths of a unit apart (seen
on h9_tsrp_hive's Alexandria detention level: 18.034 instead of 18), a player who comes to rest ducked there, as
a stunt leaves him, could never stand until a jump lifted him. reTS, on the ground only, then tries up to 1 unit
higher in 1/32 steps and stands at the first free height. A really low ceiling still keeps him ducked.

Code: `pm_shared/pm_shared.cpp` (`PM_UnDuck`), so both the server and the client's prediction. 2026-12-03.

### mp_teamchange_spectate (server cvar, default 1)

TS 3.0's `ChangePlayerTeam` sends a player whose team changes without a kill (a `jointeam`, a rebalance)
to spectate behind a forced 5-second respawn gate (the region of 0xe4b3c), so a living player who changes
team loses his life, his weapons and his place. `1` is that behaviour. `0` leaves him in play: his team
name, the `team` key, the scoreboard and the TeamInfo and TeamNames messages change as before, and
`mp_teammodels_force` decides the model as before, but he is not put in spectate. Read at each team
change, so a plugin can set it to `0` around one `jointeam` it runs for a living player and back again.

Code: `dlls/game.cpp` (the cvar), `dlls/teamplay_gamerules.cpp` (`ChangePlayerTeam`). Asked for by H9's
roleplay maps (2026-12-01), where a player's team follows his job and a recruit is to keep playing.

### The flashlight key: impulse 100 and mp_flashlight (server cvar, default 0)

TS 3.0's `ImpulseCommands` (0xcb780) has no case 100 and registers no `mp_flashlight`: the F key does
nothing, and a gun's flashlight attachment is switched only by `useitems`. reTS adds both, and this one
changes the default: impulse 100 toggles the held gun's flashlight attachment (its active bit 4 alone, the
laser left as it is, with `useitems`' click) when the gun has one equipped; else, while `mp_flashlight`
is not `0`, it toggles a hand light, `EF_DIMLIGHT` on the player, with the same click. Nothing when dead or
in a rally car (rally mode reads 100 for its headlights first). Death takes the hand light off. `0`, the
default, keeps the key to a gun's flashlight attachment (bought in the buy menu); H9's `game.cfg` sets `0`
at every map and roleplay's config `0` too; a server owner may set `1` to give everyone a hand light.

Code: `dlls/game.cpp` (the cvar), `dlls/player.cpp` (`ImpulseCommands`, `Killed`), `dlls/ts_gun.cpp`
(`CTSGun::ToggleFlashlight`). With H9's new renderer the client draws both lights as cones. 2026-12-16.

### PPSh-41 (weapon 39) and caliber 14

The roster has one weapon TS 3.0 does not: `TSW_PPSH41` (39), a submachine gun with a 71-round drum
(`dlls/ts_weapon_info.cpp`, after the original's rows). TS 3.0's ids are 0 to 37. Id 38 is left empty
(`TSW_UNUSED`: an empty row, no weapon) because AMX Mod X's TSX keeps its thrown knife's stats at 38 ("not a
game id"), so no game weapon has that number; `TSW_COUNT` is 41 since the laser rifle (below). The PPSh-41's row is the AK47's taken whole, so
its animation blocks, hold stance and events are the AK47's (its `models/h9/{v,p,w}_ppsh41.mdl` are TS's AK47
models with the gun's meshes swapped), then its own name, models, sound (`h9/ppsh41/fire.wav`), shell, clip,
fire type 9 (SMG), rate, caliber, price and Sparta values (26.35 damage, 85% of the UMP's). The ammo table
gains caliber 14, 7.62 x 25mm (71 rounds a buy, 213 carried). The client has the matching buy-menu row (SMGs),
weapon-bar cell and icon, and fire sound. H9 packages ship the models, sound and icon; a server precaches the
weapon's files with every other weapon's, so it needs them. The server registers a read-only `h9_ppsh41` cvar
(1) (`dlls/game.cpp`): a plugin that finds it knows this game library has the weapon (ts_matchmode gives the
UMP in its place where it does not).

What it breaks, against the original and plugins built for it:

- The original client has no id 39: it has no buy-menu or weapon-bar row for the PPSh-41, and reads an id
  past its table as slot 0. A player on one only gets the PPSh-41 from a plugin or the ground, and CustomWP
  (`SendWeaponParams`) never broadcasts it (it stops at 37). `customweapons` lines for 39 load and save, and
  act on the server.
- `CTSGun::m_items` has two more elements (38 is empty), so the members after it move. reTSX does not read
  them by offset (`ReTS_GetInterface` takes the weapon id, which is range-checked against the weapon count).
- A plugin or module that sizes a table by TS 3.0's 38 weapons must know 39. H9's TSX does: weapon 39 is the
  PPSh-41, the thrown knife stays 38, and kung fu's own stats slot moved from 39 to 40 (AMX Mod X's
  `modules/ts/tsx`, `tsconst.inc`'s TSW_PPSH41).
- The PPSh-41 is not in the random SMG pickup (`weapon_rpg` on a stock map), so none reaches an original
  client that way.

### Laser rifle (weapon 40) and caliber 15 (plasma cells)

A second weapon TS 3.0 does not have: `TSW_LASERRIFLE` (40), an energy weapon (`dlls/ts_weapon_info.cpp`, after the
PPSh-41; `TSW_COUNT` is 41). Its row is the M4A1's taken whole, so its animation blocks, the gunbash (coldcock:
35 damage, anim block entry 15) and its draw, shot and reload sequences are the M4A1's (`models/h9/{v,p,w}_laserrifle.mdl`
are TS's M4A1 models with the gun's meshes swapped), then its own name, models, sound (`h9/laserrifle/fire.wav`),
no shell, a 35-cell clip, 800 rounds a minute, fire modes 7 (full auto, single and burst), caliber 15, price 5200,
weight 40, a built-in scope (right click zooms to 32, then 8, as the Barrett; the scope overlay is blue) and Sparta
values (35 damage, a little over the M4A1's 33). The ammo table gains caliber 15, "Plasma Cell" (35 cells a buy, 140
carried, a pierce decay of 0: a bolt stops at the first thing it meets, and flies at 700 x 40 units a second in
slow motion). The server registers a read-only `h9_laserrifle` cvar (1): ts_matchmode gives the M4A1 in its
place where it does not, and its Officer class carries the laser rifle (`tsm_class7`).

It is an energy weapon, and the client draws none of a bullet's presentation for it (`cl_dll/ev_ts.cpp`,
`cl_dll/ts_bullets.cpp`; only a shot of caliber 15 is affected, no other weapon's): no brass, no gun smoke, no pellet
sprite or white streak in slow motion, no bullet hole or ricochet. A shot draws a green bolt that runs from the muzzle
to where it lands with a trail that holds at full brightness for a moment behind the head and then fades, the head
resting at the end for a moment, at every time scale (`TSPlasma_Bolt`; a round of the client bullet simulation is drawn
the same way as it flies, stepped every frame, with a piece of trail each frame and the last piece laid to the impact),
every ribbon, head and flash kept between a least and a most number of pixels across at its own distance from the eye
(a bolt a few thousand units out is under a pixel wide in units, and a hand across next to the muzzle; the engine draws
an additive triangle with GL fog off, so a map's fog does not thin it), a green flash at the muzzle with a faint green light (a dynamic light,
for every shooter, so that it shows in the dark), a scorch decal (`{smscorch1..3`), a green flash and light and its own
hit sound (`h9/laserrifle/hit1..3.wav`) where it lands, on a wall and on a player alike, and an energy cell sound
over the reload (`h9/laserrifle/reload.wav`, `EV_TSReload`). Sprites: `sprites/laserrifle_{muzzle,trail,bolt,hit}.spr`
and the weapon's picture `sprites/weapons/laserrifle.spr`, drawn by `laserrifle/build/make_sprites.py`. The scope overlay
(`cl_dll/ts_scope.cpp`) tints the view blue and frames it in one flat blue: `sprites/laserscope.spr` is the stock
`quarterscope.spr` with its last palette entry recoloured (`laserrifle/build/make_scope.py`), and the side bars are
drawn from the same sprite's solid corner, so the bars and the mask match exactly.

What it breaks, against the original and plugins built for it:

- The original client has no id 40 (see the PPSh-41): no buy-menu or weapon-bar row, and `CustomWP` never broadcasts
  it. Its caliber 15 is a row the original's ammo table has but leaves empty.
- `CTSGun::m_items` has one more element. A plugin or module that sizes a table by the weapon count must know 40:
  H9's TSX does (weapon 40 is the laser rifle, kung fu's own stats slot moved from 40 to 41; `modules/ts/tsx`,
  `tsconst.inc`'s TSW_LASERRIFLE). The first custom weapon id in TSX is 42 now (it was 41).
- The weapon models are adapted from a CC BY 4.0 Sketchfab model (`laserrifle_ATTRIBUTION.txt`).

### Mech rocket launcher (weapon 41)

A third weapon TS 3.0 does not have: `TSW_MECHROCKET` (41; `TSW_COUNT` is 42), a shoulder-fired rocket launcher for the
Mech class. It is weapon 41 of the one `weapon_tsgun`, as every TS weapon is (there is no `weapon_h9_mechrocket` entity).
Its row (`dlls/ts_weapon_info.cpp`, after the laser rifle) is the M4A1's taken whole, so its animation blocks (idle 0,
reload 1, draw 2, shots 3 and 4, the last-round shot 4) and its draw, shot and reload sequences are the M4A1's;
`models/h9/{v,p,w}_mechrocket.mdl` keep that layout. A server that does not find all three files on disk gives the row
the M4A1's models (`TSMechRocketResolveAssets`, run at the head of both weapon precache lists). The row's own values: the
name "Mech Rocket", no fire sound, no shell, a four-rocket clip (one salvo), 1.5 s from a salvo to the next pull, 3.0 s to
reload (the length of the viewmodel's reload sequence), a salvo of four rockets 0.12 s apart (`iSalvo`, `flStagger`: two
fields at the end of `s_weapon_info`, 0 in every other row), fire modes 6 (burst, the volley and the default, and semi, one rocket a
pull: `TSDefaultFireMode` prefers burst; the generic burst machine, which queues rounds in `m_burstOrPhase`, is skipped for this weapon, and
the client's ammo box shows Volley and Single), fire type 0 (in no weapon restriction category), caliber 8 (the Barrett's 50BMG: all sixteen
calibers are taken, and caliber 13, the M60E3's belt, would make the Mech's M60 reserve the launcher's too; the client's ammo box names the
reserve "Missile" for this weapon), weight 10 (it fits beside the M60E3's 70), price 0 and no
buy menu row, no scope, attachment, right-click stance or gunbash, and the combat feel 6.0 view kick, no spread.

A pull (`CTSGun::MechRocketFire`) launches a salvo: `iSalvo` rockets (what a partial clip holds, if that is fewer),
`flStagger` seconds apart. Every rocket (`MechRocketShot`) spends a round, plays the ordinary fire event (the viewmodel
animation, a large muzzle flash `sprites/h9_rocket_flash.spr` and the gun smoke; `EV_TSFire` draws no brass and fires no
bullet for this weapon) and, on the server, launches `CMechRocket` (`dlls/ts_mechrocket.cpp`) from the eye along the aim
with the launch sound `weapons/rocketfire1.wav` at the player's pitch. The first rocket of a pull goes along the aim, the
others stray up to `h9_mechrocket_spread` degrees from the aim they find when they leave, and sound on `CHAN_AUTO` (the sound
is 0.43 s long; on `CHAN_WEAPON` each would cut the one before it). The rockets after the first are `WeaponIdle`'s
(`MechRocketSalvoStep`): the number still to leave is `m_burstOrPhase`, the slot the burst uses, which the prediction
already carries (clientdata `vuser2.x`), so the client predicts the whole salvo; the next rocket leaves when the primary
timer, set to the stagger, has run out. The salvo asks nothing more of the trigger, ends if the player holsters, dies, runs
out of rounds or goes under water, and `Reload` refuses while it is up. The aim kick (`TS_AddViewRecoil`, `VKickback`) comes
once, after the last rocket, so that the rockets leave along the aim the pull found. The rocket flies straight (MOVETYPE_FLY) at `h9_mechrocket_speed` with a
`TE_BEAMFOLLOW` smoke trail (`sprites/h9_rocket_smoke.spr`) and goes off on the first thing it touches or after 10 s: a
`TSExplosion` of `h9_mechrocket_damage` at the middle, full out to a quarter of `h9_mechrocket_radius` and nothing past the
radius, the explosion sprite (`sprites/h9_rocket_boom.spr`) and TS's own explosion effect and sound. A rocket that reaches
the sky is removed without a blast. The player who fired it is not hurt by it, or pushed, unless `h9_mechrocket_selfdamage`
is 1. TS gives a living player no knockback from a hit (`CBaseMonster::TakeDamage`), so after the blast `MechRocketPush` raises
the velocity of every living player in the radius that the game rules say the thrower may hurt (`FPlayerCanTakeDamage`: friendly
fire off spares a teammate), with a clear line to the blast and on `MOVETYPE_WALK`: `h9_mechrocket_push` units a second along
the ground away from the middle (the way the rocket flew for a player right on it) and `h9_mechrocket_lift` up, both with the
damage's falloff, held to 1000 units a second; a player the blast kills gets TS's own death launch instead. The
kill feed names it "Mech Rocket". A file the art needs that is not on disk is replaced by a stock one (the smoke by
`sprites/steam1.spr`, the explosion by `sprites/zerogxplode.spr`, the rocket by `models/rpgrocket.mdl` and then
`models/shrapnel.mdl`, the flash by the ordinary muzzle sprite, the launch sound by silence); nothing that is not on disk is
precached. The weapon is deleted, not dropped, when its owner dies, drops it or is disarmed (`h9_mechrocket_nodrop`, 1).

The cvars (`dlls/game.cpp`): `h9_mechrocket` (1, read-only in effect: a plugin tells a library with the weapon from one
without), `h9_mechrocket_damage` (200), `_radius` (260), `_speed` (1100), `_rate` (1.5, from a salvo's last rocket to the
next pull), `_clip` (4), `_salvo` (4), `_stagger` (0.12), `_spread` (2.5 degrees), `_reload` (3.0), `_nodrop` (1),
`_selfdamage` (0), `_push` (400) and `_lift` (250). The clip, rate, reload, salvo and stagger are copied into the weapon table
every rules think (`TSMechRocketSyncCvars`, through `TS_ApplyMechRocketSetting`, which clamps them) and, when one
changes, sent to every client as `SrvSett` ids 5 to 9 (clip, rate in ms, reload in ms, salvo, stagger in ms; to a joiner
by `InitHUD`), because the client's prediction reads its own copy of the table: its reload fills the clip to `iClip`, its
salvo counts down `iSalvo` rockets at `flStagger`. The client keeps what it heard and puts it in the row again whenever it
builds the table (`compile_weapons_info`, the first prediction of every map). The server's clip, timers and reserve still
overwrite the prediction every frame.

What it breaks, against the original and plugins built for it: the original client has no id 41 (see the PPSh-41) and
drops the `SrvSett` ids above 3 (harmless); `s_weapon_info` has two more fields; `CTSGun::m_items` has one more element; a plugin or module that sizes a table by the weapon count must know 41 (H9's TSX
knows it since the MG42 below: kung fu's own stats slot is 43).

### Red laser MG42 (weapon 42), its mount, and caliber 16 (red energy cells)

A fourth weapon TS 3.0 does not have: `TSW_MG42` (42), an energy machine gun that is steady only mounted (`dlls/ts_weapon_info.cpp`,
after the Mech launcher; `TSW_COUNT` is 43). Its row is the M60E3's taken whole, so its normal animation block, gunbash
(50), draw and fire sequences, rate (0.109 s), 100-round belt, slot cost (70), price (8000) and reload time (3.0 s)
are the M60's (its reload sequences, 4 and 10, keep the M60's number and length but are the MG42's own: the drum off, the
feed cover up, a red energy cell seated, the cover shut, a drum on; the slot cost of 70 is what slows the player carrying either, by the game's free-slot speed, `GetSpeedBySlots`;
`models/h9/{v,p,w}_mg42.mdl` are the owner's MG42 on TS's M60 models, `mg42/` in the TSM folder makes
them); then its own name "Red Laser MG42", models, the p_ model with the bipod down while mounted
(`pszPlayerModelMounted`, a new field: `models/h9/p_mg42_mounted.mdl`), sound (`h9/mg42/fire.wav`), no shell, caliber
16 and the M60's Sparta values with a quarter more damage, 41.25. The ammo table grows to 17: caliber 16, "Red Energy
Cell", bought and carried as the M60's 5.56 (30 a buy, 120 carried), a pierce decay of 0 and the plasma's speed. The
server registers a read-only `h9_mg42` cvar (1).

The mount is the weapon's hold stance (`m_bHoldPosition`), its sequences the bipod's: right click deploys it
(`v_mg42.mdl` 6 "deploy") when the player lies down (the slide a dive lands in, landed and still) or rests the gun on
cover (open 32 units in front of the eyes, a top 10 to 36 units under them 26 units out that is not his own floor),
else a centre hint; right click again, a movement key or jump folds it (7 "undeploy"), and the server folds it itself
when he gets up or the cover is gone (`CTSGun::MG42CanMount`, `MG42Mount`, `MG42Frame` in `dlls/ts_gun.cpp`, the frame
from `ItemPostFrame`). Mounted, idle, fire and reload are 8, 9 and 10, a gunbash (+alt2) folds the bipod and then bashes as
the M60 does (50, its stock strike), the spread and view kick are
a tenth, `pm_shared` zeroes his move, and the client keeps the view within 45 degrees of the yaw it was mounted at
(`input.cpp`, `TS_MG42ClampYaw`; the server folds a view turned past 55). Unmounted it fires too, but a player's shot has
5 times the M60's spread and 2.5 times its view kick (`MG42_UNMOUNTED_SPREAD`, `MG42_UNMOUNTED_KICK`, in the code the server
and the client's prediction share); a bot (FL_FAKECLIENT) fires it unmounted with the M60's own. Deploy and undeploy hold both triggers for 0.67 s, swap the p_
model and send the reload event with phase 20 or 21, which plays the unfold or fold sound to every other player (the
shooter hears the view model's own sequence event). The server's verdict rides the living player's `iuser3`
(`MG42_IU3_CANMOUNT` 8, `MG42_IU3_MOUNTED` 16): `UpdateClientData` sends `cd->iuser3`, the prediction reads it into its
player, the predicted stance and bits go on from command to command in `to->client`, and `PM_Duck`'s iuser3 test ignores
the two bits.

It is an energy weapon: the client draws the laser rifle's plasma for a round of caliber 16 in red
(`cl_dll/ts_bullets.cpp`: a style for each energy caliber, its tint, lights and sprites `sprites/mg42_{muzzle,trail,bolt,hit}.spr`;
hit sounds `h9/mg42/hit1..3.wav`), no brass and no smoke. In the buy menu it is in Special Purpose beside the M60
(`sprites/weapons/mg42.spr`), on the weapon bar in column 4, row 14. ts_matchmode's Heavy carries it (`tsm_class4`), with
the M60 where it is not in play.

What it breaks, against the original and plugins built for it: the original client has no id 42; `s_weapon_info` has
another field and `CTSGun::m_items` one more element; the ammo arrays (`CTSGun::m_ammoReserve`,
`CBasePlayer::m_armamentAmmo`, the packs' and the ground ammo's) have 17 calibers. H9's TSX knows 41 and 42 (kung fu's own
stats slot is 43, the custom weapons 44 to 48, `tsconst.inc`'s TSMAX_WEAPONS 49): rank data kept by slot for kung fu and
the custom weapons moves with it.

### The smart pistol (weapon 43) and the smart SMG (weapon 44)

Two more weapons TS 3.0 does not have: `TSW_SMARTPISTOL` (43) and `TSW_SMARTSMG` (44) (`dlls/ts_weapon_info.cpp`, after the
MG42; `TSW_COUNT` is 45; `msscript/design/smartweapons.md`). Each row is its donor's taken whole, the Glock-18's and the
MP7-PDW's: models (`models/h9/{v,p,w}_smartpistol.mdl` and `_smartsmg.mdl` are, for now, copies of the donors' own models
under the new names), animation blocks, draw and fire sequences, shell, clip (17, 40), rate, fire modes, caliber (1, 9 mm;
7, 5.7 mm), slot cost, fire sound and Sparta values; their own: the names "Smart Pistol" and "Smart SMG", no attachment (no
silenced p_ model, no `-sil` sound), no akimbo pair, the prices 1800 and 4200. `TS_IsSmartWeapon(t)` in
`dlls/ts_weapon_info.h` names them for the Smart Link's shot bend (a shot that would miss goes to a locked monster). The
server registers read-only `h9_smartpistol` and `h9_smartsmg` cvars (1); both are behind `h9_customweapons` like the other
weapons H9 adds.

They are bought nowhere in the game itself: the client's buy menu has no row for them (`cl_dll/ts_buymenu.cpp` `s_roster`
and `s_weapons` leave them out) and `CBasePlayer::BuyWeapon` refuses them (`dlls/ts_buy.cpp`), so a typed `tkw 43_0`
queues nothing. Apollo RP's dealers sell them as items ("Smart Pistol", "Smart SMG"), an adventure drops them as gear
(`gun_smartpistol`, `gun_smartsmg`), and ts_matchmode's classes refuse their ids. On the weapon bar they are in columns 2
and 3, rows 10 and 8, with `sprites/weapons/smartpistol.spr` and `smartsmg.spr` (the donors' pictures under the new names
for now).

What it breaks, against the original and plugins built for it: the original client has no id 43 or 44; `CTSGun::m_items`
has two more elements. H9's TSX knows 43 and 44 (kung fu's own stats slot is 45, the custom weapons 46 to 50,
`tsconst.inc`'s TSMAX_WEAPONS 51): rank data kept by slot for kung fu and the custom weapons moves with it again.

### The smart guns' bent shots (server and client)

A shot of the smart pistol or the smart SMG (`TS_IsSmartWeapon`) whose player has Smart Link locks (rets_api v12
`SetSmartLocks`, set by msscript's implant: at most 3 monsters, never a player) and that would miss (it lands nowhere, or on
something that takes no damage) is bent in `CBasePlayer::ShootBulletsPlayer` (`dlls/TS_combat.cpp`, `H9Smart_Bend` in
`dlls/h9_smartlink.cpp`) to the live lock whose middle is nearest its line, at most 60 degrees off: aimed at the middle of
the lock's box and traced again, it lands on the lock for the lock's share of the damage (60% when msscript gives none, at
most all of it), and the pierce goes on from there; blocked by the world or anything else it stays the miss it was. A slow
round (realbullet, slow motion) that would miss homes on the lock instead (`dlls/ts_bullet.cpp`, 0.5 degrees of turn for each
unit it flies), with the same share. The rule is `dlls/h9_smartlink_calc.h`, shared with the client and tested by
`dlls/tests/smartlink_test.cpp`. Locks go when the player dies, leaves, or his slot is taken.

The server tells the clients in the PVS with a new user message `TSSmart`, registered after every other (byte shooter, byte
flags: 1 a slow round, short target, coord x3 start, coord x3 where it lands or the target's middle, short x3 the first
direction x 32000). The client draws a curved tracer (a pale blue streak of the plasma ribbon code, `TSSmart_Curve` in
`cl_dll/ts_bullets.cpp`) and turns its own copy of a slow round the same way. The shooter's own fire core (`cl_dll/ev_ts.cpp`)
bends its predicted shot by the same rule with the locks msscript sends it (`cl_dll/h9_smartlink_client.h`), draws the curve at
once and lays no impact on the wall it missed; the server's message is then not drawn for him again. Other players' clients
still lay the straight shot's impact on the wall (they do not know the locks), with the curve over it.

What it breaks: nothing of the original, which has no smart weapon. `TSSmart` is a message the original client does not
know; H9's mp.dll and client.dll ship together behind the join gate, so no original client is sent it.

### The mining laser (weapon 45) and caliber 17 (mining cells)

Another weapon TS 3.0 does not have: `TSW_MININGLASER` (45), a tool that breaks the crystals of the mining maps
(`dlls/ts_weapon_info.cpp`, after the smart SMG; `TSW_COUNT` is 46; `docs/ARP_MINING.txt`). Its row is the M60E3's taken
whole (animation block, draw and fire sequences, slot cost 70, reload), so it is held as the M60 is; its own: the name
"Mining Laser", `models/h9/{v,p,w}_mininglaser.mdl` (`export-weapons/mininglaser/`), the red laser MG42's fire sound, no
shell, a clip of 100, a shot each 0.1 s, the price 15000 (the Dock Master's, as no buy menu has it), no attachment, no
akimbo pair, and Sparta values of 3 a shot with very little spread and kick: it barely hurts a player or a monster. The
ammo table grows to 18: caliber 17, "Mining Cell", 100 rounds a buy for 250, 400 carried (200 and 100 in the
carry tables' other two modes), no pierce decay and a bolt speed of 900. It is an energy
weapon (`TS_IsEnergyWeapon`, `TS_IsEnergyCaliber`): the client draws caliber 17 in the red laser MG42's style
(`cl_dll/ts_bullets.cpp`). The server registers a read-only `h9_mininglaser` cvar (1), and it is behind
`h9_customweapons` (ts_matchmode's stand-in is the M60).

It is bought nowhere in the game itself: `TS_IsNotForSale(t)` (`dlls/ts_weapon_info.h`: the smart guns and the mining
laser) makes `CBasePlayer::BuyWeapon` refuse it, and the client's buy menu leaves it out of `s_roster` and `s_weapons`.
Apollo RP's Dock Master of a spaceport with `mining` in its `does` line sells it and its Mining Cells (`ARP_H9Ships.sma`),
and the Crafting Bench makes it. On the weapon bar it is in column 4, row 15, with `sprites/weapons/mininglaser.spr`.

What it breaks, against the original and plugins built for it: the original client has no id 45; `CTSGun::m_items` has
one more element and the ammo arrays 18 calibers. H9's TSX knows 45 (kung fu's own stats slot is 46, the custom weapons 47
to 51, `tsconst.inc`'s TSMAX_WEAPONS 52): rank data kept by slot for kung fu and the custom weapons moves with it again.

### The held flashlight (weapon 46)

Another weapon TS 3.0 does not have: `TSW_FLASHLIGHT` (46), a flashlight held in the right hand, Apollo RP's Flashlight
item (`dlls/ts_weapon_info.cpp`, after the mining laser; `TSW_COUNT` is 47; `export-weapons/flashlight/`). Its row is the
Glock-18's with its own: the name "Flashlight", `models/h9/{v,p,w}_flashlight.mdl`, no rounds, no fire sound, no shell,
slot cost 5, price 50, no akimbo pair, the flashlight attachment supported and built in (bit 4, so it carries the gun
flashlight's light and cone), and a blow of 10. The primary attack is its swing (`CTSGun::ColdCock`, the v_ model's two
swing sequences at random on the client), the secondary switches its light (`ToggleFlashlight`, its toggle sequence), and
the flashlight key (impulse 100) switches it as a gun's attachment. No reload. The server registers a read-only
`h9_flashlight` cvar (1), and it is behind `h9_customweapons`.

It is bought nowhere in the game itself (`TS_IsNotForSale`), and is in no match mode class. Apollo RP's Flashlight item
gives it, held by its item as a gun is (`ARP_Items`, `ARP_TS`, `ARP_H9Guns`). On the weapon bar it is in column 1 (melee),
row 7, with `sprites/weapons/flashlight.spr`. Another player sees it in the right fist held up beside the head: client.dll
poses the player model's right arm for it (`cl_dll/h9_flashlightpose.cpp`), as the original has no player-model pose for it.

What it breaks, against the original and plugins built for it: the original client has no id 46; `CTSGun::m_items` has
one more element. H9's TSX knows 46 (kung fu's own stats slot is 47, the custom weapons 48 to 52, `tsconst.inc`'s
TSMAX_WEAPONS 53): rank data kept by slot for kung fu and the custom weapons moves with it again.

### Strategy's two tools, the Sapper's Torch and the construction kit (weapons 47 and 48)

Two more weapons TS 3.0 does not have, Strategy's held tools (`docs/STRATEGY.txt` 5.2; `export-weapons/sapperstorch/`,
`export-weapons/buildkit/`): `TSW_SAPPERSTORCH` (47), the build tool every player carries, and `TSW_BUILDKIT` (48), the
construction kit of the commander and the Combat Engineers (`dlls/ts_weapon_info.cpp`, after the flashlight; `TSW_COUNT` is
49). Their rows are the UMP's and the MP5K's, whole (the donors' hands, draw, idle, bash and "twohanded" grip; our tools on
their bones), with their own names and models (`models/h9/{v,p,w}_sapperstorch.mdl`, `{v,p,w}_buildkit.mdl`), no rounds, no
sound, no shell, no attachment, no zoom, no hold stance, no price and no slot cost. Neither fires (`CTSGun::StrategyToolUse`):
the torch held plays `events/h9_stwork.sc` every 0.2 seconds with the entity a 96-unit trace along the look touched, the kit
once a press. The client draws the torch's flame and sparks and the kit's light from that event; the plugin `st_tools`
reads the same event (fakemeta's PlaybackEvent hook) and hands it to `st_build` (`st_build_work`, `st_build_menu`), so the
SDK code and the GPL plugins meet through a message only. The torch's right click is the bash with it (15), the kit's
nothing; neither reloads. They are never let go of: not dropped, thrown or disarmed; a dead player's are gone.

They exist on a Strategy map alone (a map named `h9_st_`, `TS_StrategyToolsHere`): only there are their models, sounds and
event precached, only there does the arsenal take them (`CTSGun::TakeWeapon`), and a `ts_groundweapon` of one removes itself
anywhere else, so no other mode changes. Not bought anywhere (`TS_IsNotForSale`); `st_loadout` gives them (`st_tool_weapon`,
`st_kit_weapon`). Weapon bar column 1 (melee), rows 8 and 9. The server registers read-only `h9_sapperstorch` and
`h9_buildkit` (1); both are behind `h9_customweapons`.

What it breaks, against the original and plugins built for it: the original client has no ids 47 and 48; `CTSGun::m_items`
has two more elements. H9's TSX knows them (kung fu's own stats slot is 49, the custom weapons 50 to 54, `tsconst.inc`'s
TSMAX_WEAPONS 55): rank data kept by slot for kung fu and the custom weapons moves with it again.

### Strategy's medpack (weapon 49)

A third Strategy tool (`docs/STRATEGY.txt` 10.3; `export-weapons/medpack/`): `TSW_MEDPACK` (49), the Medic's medpack
(`TSW_COUNT` is 50). Its row is the Glock-18's, whole (its hands, draw and idle and the "onehanded" grip; our medkit on its bones),
with its own name and models (`models/h9/{v,p,w}_medpack.mdl`) and, as the other two tools, no rounds, sound, shell, attachment,
zoom, hold stance, price, slot cost or bash. It is in `TS_IsStrategyTool`, so everything the section above says of the torch and
the kit holds for it: made on an `h9_st_` map alone, never sold, dropped, thrown or disarmed. It fires nothing and heals nobody by
itself (`CTSGun::MedpackUse`): each press of the left button plays `events/h9_stwork.sc` with iparam2 3 (`TS_STWORK_MEDPACK`) and
the player its trace touches within 96 units (a line along the look, then a head-sized hull, so a patient need not be aimed at
exactly), the right button the same with the holder himself and bparam2 1. Every rule of a heal is the GPL plugin `st_medic`'s,
which reads that event and plays the same event back with iparam2 4 to 7 (start, done, stop, denied); the client draws those
(`cl_dll/h9_medpack_fx.cpp`: the beam and motes, the chime, the patient's green flash, the number, the bar). Four sounds,
`h9/medpack/{open,channel,done,denied}.wav`, are precached with the event, on a Strategy map alone. Weapon bar column 1, row 10.
The server registers read-only `h9_medpack` (1), behind `h9_customweapons`.

What it breaks, against the original and plugins built for it: the original client has no id 49; `CTSGun::m_items` has one more
element. H9's TSX knows it (kung fu's own stats slot is 50, the custom weapons 51 to 55, `tsconst.inc`'s TSMAX_WEAPONS 56).

### A marked Mech lets go of no weapon (server)

ts_matchmode sets `pev->fuser4` to 1 on a player of its Mech class each time it hands the kit over (match mode on); a library without the plugin never sees
the mark, and a player without it is TS's own. `CBasePlayer::DropWeapon` (`dlls/ts_gun.cpp`), the one entry for the drop key, `drop_<n>`, a melee disarm
and the death scatter, returns at its head for a marked player: with the server cvar `tsm_loadoutrework` on for every drop (and `PickUpWeapon` takes
no dropped weapon for him), and with `tsm_mech_nodrop` on (1 by default, a cvar of the plugin) for the disarm (type -2) and for every weapon (types 1 to
41), so that a melee hit does nothing to him and his death throws none of his weapons. The CTF briefcase (`drop_0`) and the flag dropped bare-handed are
no weapons and still go. The plugin refuses the drop key and the weapon bar's drop for his M60 and launcher on its own too.

### h9_customweapons (the PPSh-41, the laser rifle, the Mech launcher and the MG42, on or off)

A server cvar TS 3.0 does not have, `h9_customweapons` (`dlls/game.cpp`, FCVAR_SERVER, default 1). 1 plays the weapons H9
adds to TS 3.0's roster (id 39 on: today the PPSh-41 and the laser rifle; `TS_IsCustomWeapon` is the id range, so a
weapon added later is behind the cvar at once); 0 is TS 3.0's own roster. EVERY weapon H9 adds is gated by this cvar:
a new one needs its stand-in gun in ts_matchmode's `custom_standin` and its presence test in `custom_present`, and
nothing else of the gate. The gate:

- the server refuses to pick either up, by the buy, a world gun or a give (`CBasePlayer::PickUpWeapon`);
- the client's buy menu leaves them out (`CHudTSBuyMenu::Restricted`). The server tells it with `SrvSett` id 4 (0 or 1),
  to everyone when the cvar changes and to a joiner with the other settings (`CTSGameRules::Think`, `InitHUD`). The
  client takes 0 until the server says 1, so a server that never sends it (an original TS 3.0) shows neither;
- ts_matchmode gives its classes the UMP and the M4A1 in their place, as it does where the game library has neither
  (`lo_wpn`). It is read when a loadout is given, so a change reaches the loadouts at the next arming.

What it breaks, against the original and plugins built for it: the original client reads `SrvSett` ids 0 to 3 only and
drops an id above 3, which is harmless; a weapon already carried when the cvar is turned off stays carried until it is
lost.


### h9_rally (rally mode: the player is the car)

A server cvar TS 3.0 does not have, `h9_rally` (`dlls/h9_rally_srv.cpp`, FCVAR_SERVER, default 0). 1, 2 or 3 puts every player in
rally mode as car class 1 (rally), 2 (sprint) or 3 (heavy); 0 is TS 3.0's own movement. The mode is the physinfo key `rally`
(the class, 0 or absent off), which reaches the client in the client data's physinfo string, the way `mj` does. In the mode
`PM_PlayerMove` calls `H9RallyMove` (`pm_shared/h9_rally.cpp`) instead of the walking code, on the server and in the client's
prediction: the point hull, the heading the command's view yaw, the handling in `pm_shared/h9_rally.h` (its tuning table is
the top of that file; the numbers are HL Rally's own, measured from its rally.cfg, carinfo.txt and source). It keeps no state of its own: no static and no iuser/fuser/vuser field, only the origin, velocity and
view angles pmove already carries. The client turns its view yaw with the side keys (`cl_dll/input.cpp`). The method follows
HL Rally's; the code is ours. Weapons are removed while the mode is on.

### TS's top notices beneath the H9 VGUI stack (client)

TS 3.0 draws its top-row notices ("<name> is The Specialist", the killing sprees) from 32 px down, 16 px
lower for each live one. On a server whose match mode draws a VGUI stack at the top of the screen (the match
bar and banners, `docs/H9_VGUI.txt`), H9's client draws those notices beneath the stack instead: each is moved
down by how far the stack's bottom edge is below 32 px (`H9Vgui_StackBottom()` in `cl_dll/h9_vgui.cpp`; the draw
is `CHudTSMessage::Draw` in `cl_dll/ts_message.cpp`). With no stack on screen, as on every server that sends
none, they are where TS puts them. The stack itself starts 1.5% of the screen height down (16 px at 1080;
`cl_h9_vgui_top` sets it in pixels), where the original left its top band to these notices.

### H9 notices come up (client)

A server panel's notice (a banner, flash or bar in place of a hudmessage, `docs/H9_VGUI.txt`) comes up over
0.35 s when it appears, and fades out when it ends. A notice that replaces one still showing keeps the first
one's rise, so a bar sent every tick does not come up again each time; a status shows at once (`NoticeDrawAlpha` in
`cl_dll/h9_vgui.cpp`). The original has no such panels: a hudmessage appears at full strength.

### The colour of the H9 panels (client)

An H9 addition with no counterpart in TS 3.0. The H9 panels (the menus, banners and notices, the match bar, Apollo RP's HUD, the chat
bubbles and the inventory window) are purple, and `cl_h9_vgui_r`, `cl_h9_vgui_g` and `cl_h9_vgui_b` (0 to 255, saved; `cl_h9_vgui_color`
sets the three) give them another colour: the colour of the highlight band, 138 66 196 as shipped, which changes nothing. Every colour of
H9's drawing that is one of its purples (a hue of 248 to 284 degrees, not a grey) takes the hue of the player's colour and a saturation scaled
to it, at its own lightness (`cl_dll/h9_theme_math.h`, tested by `cl_dll/tests/test_theme.cpp`); the panel art is made again in the colour
(`H9ArtBitmap`, no more than twelve times a game, since VGUI1 frees no texture). A warning's red, a need's bar, a team's colour and the
pictures of items are not moved, and neither are TS's own menus, whose colours are the text scheme files'.

### TS 3.0's own colours: h9_customvgui (client)

An H9 addition. `h9_customvgui` (saved, 1 as shipped) is H9's purple; 0 gives what TS 3.0 shows: its own menus and scoreboard in the
colours of Half-Life's text scheme files, which TS 3.0 uses (`cl_dll/vgui_SchemeManager.cpp` puts back the three colours H9's files carry in
their place), and in Arial (asked for as Helvetica on Windows, past H9's `fonts.txt`); VGUI's own grey for the one scheme colour the
viewport leaves to VGUI; H9's panels in TS 3.0's HUD grey-blue with white text; and the HUD with its crosshair in TS 3.0's 125 150 165, and the console in
Xash's own colour, where they are H9's purple (`cl_dll/h9_customvgui.h`, the values in `cl_dll/h9_customvgui_rules.h`, tested by
`cl_dll/tests/test_customvgui.cpp`). The menus and the scoreboard change at the next start of the game, the rest at once.

### H9 panels a quarter smaller, a side's reinforcements, and marks through the walls (client)

All three are H9 additions with no counterpart in TS 3.0, and all three act only for a server that sends the H9
user messages (`docs/H9_VGUI.txt`):

* The H9 panels (the match mode's menus, banners, notices and the match bar) are built three quarters of the
  size they were: `H9_MENU_SCALE` 0.68 -> 0.51 and `H9_BANNER_SCALE` 0.60 -> 0.45 in `cl_dll/vgui_H9Panel.cpp`,
  with `cl_h9_vgui_scale` on top as before, and their text is drawn from three ladders of four font schemes
  ("H9 Text 1-4", "H9 Detail 1-4", "H9 Flash 1-4") added to the text scheme files (TS's own schemes are left
  as they were; a scheme file without the ladders gives the stock schemes at the same steps).
* `H9Pool` (user message, byte side, short left, short start): a mode that keeps ONE pool of lives for a side
  (the assault mode, which calls its lives REINFORCEMENTS) sends each side's pool, and the scoreboard's team rows
  show it in the lives column as `left/start`, the column titled REINFORCEMENTS (or REINFORCE, or REINF, the longest
  that costs the names no more than 40% of their width, `PlaceCells` in `cl_dll/vgui_ScorePanel.cpp`); the players' own cells are blank because the server sends every player's `H9Lives` as 0 then.
* The `H9Vgui` op MARK (22, protocol 3; `cl_dll/h9_vgui.cpp`): a point of the world a mode wants every player to
  know of is drawn on the screen where it lands, through walls, as a badge in its owner's colour with a bar
  while it is being taken, pinned to the screen's edge while out of view, and as a row of the same badges
  under the top notices (`cl_h9_marks`, `cl_h9_marks_strip`, both 1, saved). The userinfo `_h9vgui` now says 3.
  The original has nothing like it: a TS server shows objectives with the `Objective` message (a compass icon and a
  label at a fixed colour, only on teamplay game modes above 1), which a plugin can still send to a game that
  does not draw marks.

### The ammo box after a HUD reset (server)

TS 3.0's `CTSGun::UpdateClientData` (ts_i386.so 0x758c8) sends `WeaponInfo` when the weapon type (gun+0x97a)
or the caliber's reserve (gun+0x9b4) differs from the last one sent, and a gun that holds kung fu sends it on
a type change alone. The original client puts its ammo box on kung fu at `ResetHUD` and at `VidInit`
(client.dll 0x1004cd7e, 0x1004cc55), so a life that starts on kung fu needs no message. reTS's client kept the
last gun's text through both, so the box stayed on the last gun's name, ammo type and fire mode. The client
now resets as the original does (`cl_dll/ts_ammo.cpp`).

Two things go beyond the original's server. `CBasePlayer::UpdateClientData` clears a held gun's `WeaponInfo`
and `WStatus` caches where it sends `ResetHUD`, so a gun that is still out (a `fullupdate`, a plugin
`spawn()` of a living player) tells the client again what it holds; the original leaves the box on kung fu
until the type changes. And `TSSelectWeaponType` (the `weapon_<N>` command) clears the `WeaponInfo` cache
after a pick, so choosing the weapon already held, kung fu included, sends `WeaponInfo` again. With
`cl_thirdpersonswitch` 1 that resend turns third person on when the weapon is kung fu.

Code: `dlls/player.cpp`, `dlls/ts_gun.cpp`, `cl_dll/ts_ammo.cpp`.

### Roleplay and adventure maps: crowded spawns and team kills (server)

On a map whose name begins with `adv_`, `rp_` or `tsrp_`, or has `_rp_` or `_tsrp_` in it (`H9_StoryMap`), two rules
of TS 3.0 do not hold. Every other map keeps both.

- Where even the best spawn point has a player within 128 units, TS 3.0 kills whoever stands there (300 damage by the
  world). Here nobody is hurt: if the spawn point itself is taken, the player who spawns is put on the nearest free
  floor around it that can be walked to, up to 200 units away (`H9_PlaceBeside`).
- Three team kills, each within 30 seconds of the one before, kick the killer, or ban him for `banfortk` minutes. Here
  they do neither: a side is a job or a party, and killing one's own is part of the play.

Code: `dlls/multiplay_gamerules.cpp`, `dlls/TS_gamerules.cpp`. 2026-12-08.

### A teleport makes room for whoever arrives (server, every map)

TS 3.0's `trigger_teleport` puts a player on its destination whoever stands there, and the two are stuck in each
other. reTS puts the one who arrives beside the other: up to 160 units ahead or to the sides, never behind, with no
wall between and a floor under him. With no room he stays in the trigger and arrives once there is some. A free
destination, one that the map itself blocks, and a toucher that is not solid are as in the original. There is no cvar
for it.

Code: `dlls/triggers.cpp` (`TeleportRoom`, `TeleportTouch`). 2026-12-08.

### The bodies of dead players (server and client)

- TS 3.0 fades a body out and removes it after the lifetime it was made with. reTS keeps a `deadcorpse` whose
  `pev->fuser1` is above 0 until that game time, fading over the last ten seconds. Only a plugin sets it (Apollo RP,
  for a body that can be searched); at 0 the body lasts as long as the original's. Code: `dlls/ts_deadcorpse.cpp`
  (`WaitThink`).
- The original client draws a body as the player whose number it carries, as he looks now, so it changes with his
  model and colours. reTS's client keeps the model and the colours he had when the body was first seen, on every
  server. Code: `cl_dll/StudioModelRenderer.cpp` (`H9BodyLook`).

2026-12-08.

### Locked moves of the bare hands (server and client)

TS 3.0 gives every player every close-combat move. reTS reads the player's physinfo key `h9mv`, a sum of the moves he
has not learned: 1 the uppercut, 2 the spin kick, 4 the back kick, 8 the air kicks, 16 the flying side kick. A locked
move becomes the best one of its kind he has and takes as long as the one it stands for. msscript writes the key on
adventure maps, from the character's Martial Arts level. Without the key, or at 0, every move is there. The client's
prediction reads the same key.

Code: `common/h9_martial.h`, `dlls/ts_gun.cpp` (`CCombatAttack`), `dlls/ts_stunt.cpp` (`CloseAttack`),
`cl_dll/h9_martial.cpp`. 2026-12-08.

### Factions on the fourth team (server and client)

In TS 3.0 two players with the same team name are teammates. On the fourth team of `mp_teamlist` reTS asks for the
same player-made faction too (`PlayerRelationship`), so friendly fire, team chat and voice tell the factions apart
there; the scoreboard, the name at the crosshair and the team dots follow. Who is in which faction comes from the
server command `h9_faction` alone (Apollo RP's ARP_H9Factions). Where nobody gives it, everybody is in none and the
fourth team is one team, as in the original.

Code: `dlls/h9_factions.cpp`, `dlls/teamplay_gamerules.cpp`, `cl_dll/vgui_ScorePanel.cpp` (`H9Factions_SameTeam`).
2026-12-08.

### Joining a team game puts nobody on "Spectator" (team death match, Capture the Briefcase)

A joiner who had not picked a side yet was kept on a team named Spectator, and the scoreboard went on showing him there after he had spawned with
a side. Now he is on no side until he has one, and only a player who asks to watch is a watcher; the server says who watches (`TSWatchTeam`), so the
scoreboard lists watchers apart from players. Code: `dlls/teamplay_gamerules.cpp`, `dlls/client.cpp`, `dlls/player.cpp`,
`cl_dll/vgui_ScorePanel.cpp`. 2026-12-23.

### The entity mover (weapon 52)

EntMod's phaser is a weapon of the game: it is held, kept, switched to and from, and never sold, dropped or picked up. The server command
`h9_entmover <slot> <1|0>` gives and takes it; `h9_entmover_answer` says what came of it. EntMod calls it after its own check of who may. TSX counts
weapons up to 52, so its slots for custom weapons begin one later. Code: `dlls/h9_entmover.cpp`, `dlls/ts_weapon_info.cpp`. 2026-12-23.

### The teleporter kit (weapon 53)

Strategy's transporter pad, held in the hands before it is laid, as the sentry kit (50) is: it neither shoots nor strikes, is never dropped, sold
or picked up, and its count is how many are carried. The server command `h9_teleporter_set <slot> <count> [select|place]` gives and takes it; the
cvar `h9_teleporter` is 1 when its models are on the server. Who has how many is the plugin's (`st_tpad.sma`). TSX counts weapons up to 53, so its
slots for custom weapons begin one later. Code: `dlls/h9_sentrykit.cpp`, `dlls/ts_weapon_info.cpp`. 2026-12-24.

### The katana's aimed cuts and held guard: h9_blade (server cvar, default 1; server and client)

The attack key raises the katana and letting go of it cuts, from the left, the right, above, or as a thrust; a quick cut does 0.3 times TS's
damage, a held one up to 1.6 times. The right mouse button and the reload key hold a guard that stops only what comes from its side; the throw
is guard and middle mouse. Two cuts at the same moment clash and hurt nobody. Cuts, guards and blocks take from TS's melee bar, and with none
left the next blow takes the katana away. The rule is `common/h9_blade.h`, the server's half `dlls/h9_blade.cpp`, called from `ts_gun.cpp`.
The backward sweep, the crouched and stunt slashes, the quick airborne one from above, punches, kicks and the disarm are TS's; the other cuts in a jump keep the jump and move the arms alone. `h9_blade 0` is TS's own katana and knives.
The combat knife and the seal knife hold the same guard with one hand, and are thrown by guard and middle mouse; their stabs are TS's, key held or
not. A knife's guard on the right side leaves a katana's blow the difference of the two blades' damage and parries nothing. It holds in every mode; in Adventure msscript
asks for it by name (`H9Blade_On`, `H9Blade_Weight`, `H9Blade_Leaves`). `cl_dll/tests/blade_test.cpp` checks the rule.

### The breathing when out of stamina (client)

TS plays `player/breathe2.wav`, one woman's voice, for everybody. Here a woman keeps it, and a man and a droid each have their own, `sound/h9/breath/`, picked by
the name of the player's model (`cl_dll/ts_ammo.cpp`, OwnBreath); `modelling/make-breath-sounds.py` makes them. Without the files TS's plays. 2026-12-24.

### The light about whoever is healed: h9_healfx (server cvar, default 1; server and client)

TS shows nothing when a player gains health. `dlls/h9_heal.cpp` sends `H9Heal` to the H9 clients that can see him, `cl_dll/h9_healfx.cpp` draws
it. Not on Strategy maps. `h9_healfx 0` is TS's way. 2026-12-24. An NPC of msscript's has it when a player heals it: the plugin that does it says
`h9_heal_npc <entity>` (2026-12-27).

### Instances (server and client)

Players of different instances (`pev->groupinfo`, set by a plugin; `dlls/h9_instance.cpp`) neither see, touch, hear nor slow each other. Only
the Duel mode (`src/ts_duel.sma`) sets it. Where nobody does, everything is as before.

### Enter while spectating (client)

In TS 3.0's client Enter opens the team menu for a spectator. On a roleplay map, and where msscript runs an adventure
(the message `H9Adv`), it does not: nobody picks a team there. Code: `cl_dll/vgui_TeamFortressViewport.cpp`,
`cl_dll/ms/objpanel.cpp` (`MSObjPanel_CharacterMap`). 2026-12-08.

### ReTS_GetInterface (server export)

A versioned struct of get/set functions for the player fields AMX Mod X's TS module touches (cash, slow
motion, kevlar, free slots and the rest), so it does not depend on member offsets. reTSX, the TS module in
goldsrc-net's AMX Mod X fork, uses it whenever the game library exports it. Not in the original; it exists
because of the layout differences below. Detail: CLAUDE.md §4a, `dlls/rets_api.h`.

The current struct is version 12. Every version since 5 only appended: v6 `PowerUpTouch`, v7 `GetActiveWeapon`,
v8 `KnockWeapon`, v9 the weapon states, v10 `BindWeapons`, `Spectate` and `SetHitScale`, v11 `BindWeaponsFor`, v12
`SetSmartLocks` (the smart guns' locks, below). The shipped `tsx_amxx.dll` requests version 9, msscript 12 (then 10, 9, 8
and 6 on an older library), and an older module may request 5 to 8, so `ReTS_GetInterface` answers 5 to 11 too, with a copy of
the table whose `version` field reads what was asked for. Such a caller never reads the slots appended after its
version, so the prefix is safe. Builds that raise the version again must keep appending, not inserting, or the older
versions have to be dropped together with the module.

### g_pGameRules exported on Windows (server export)

AMX Mod X's fakemeta finds the game rules object for its get/set_gamerules_* natives by the name
`@g_pGameRules` on Linux, and on Windows by a byte signature of Counter-Strike's `CWorld::Precache`,
which matches neither TS 3.0's VC6 build nor reTS's. reTS's `mp.dll` exports `g_pGameRules` by name
(`dlls/gamerules.cpp`, a linker export per arch, since the decorated name differs), and the AMX Mod X
fork's tsx-ts3 gamedata (`common.games/globalvars-rets.txt`, selected by `ReTS_GetInterface`) looks it up
that way on Windows. TS 3.0's `mp.dll` exports no such name; the public fork finds it there by a signature
of TS 3.0's own code (`common.games/globalvars-ts.txt`).

On Linux this is no deviation: TS 3.0's `ts_i386.so` exports every symbol, `g_pGameRules` included;
reTS builds with hidden visibility, so in the stripped Linux libraries the packages ship it could not be
found (AMX Mod X also reads an unstripped library's full symbol table, which is why dev builds worked).
`dlls/gamerules.h` gives `g_pGameRules` default visibility to export it the same way.

## Forced by the build

None of these were chosen. They follow from building TS's code with a modern compiler on Half-Life
Updated, and they break anything that reaches into the game library by address instead of by name.

### Member offsets

reTS's objects do not have TS 3.0's memory layout, so a field is not at the offset the original has it at:

- gcc 2.96, which built TS 3.0, put the vtable pointer at `+0x60` in each object; every modern compiler
  puts it at `+0`, which moves every field before it.
- Half-Life Updated's base classes have members the 2007 SDK did not.
- On amd64 and arm64 pointers are 8 bytes, which moves every field after the first pointer.

Offsets are moved toward the original's where feasible, and recovered offsets stay in the code as
comments, but an exact match is not reachable. `scripts/coverage/offsets.py` maps original offsets to
reTS's, per architecture.

What it breaks: an AMX Mod X plugin or module that reads or writes TS 3.0 offsets directly
(`get_pdata`/`set_pdata`, stock TSX) reads the wrong fields on reTS. reTSX avoids this through
`ReTS_GetInterface`; a plugin that pokes offsets itself has no fix short of the layout matching.

### Vtable slots

reTS keeps the original's virtuals in the original's order, plus a few that every Half-Life Updated mod
has (listed in CLAUDE.md: the virtual destructor, `MyTogglePointer`, the HL25 sentence virtuals on
`CBaseToggle`, the client-prediction virtuals on `CBasePlayerItem`, `DoRetireWeapon`). Those shift the
slot numbers after them, so Ham Sandwich's stock TS gamedata hooks the wrong functions. reTS has its own,
`gamedata/common.games/virtual.games/ts/offsets-rets.txt` in the AMX Mod X fork, written by
`scripts/coverage/hamdata.py` and selected by the `ReTS_GetInterface` export.

### State kept differently

A few values are the same as the original's to a plugin calling the game, but are not stored the way the
original stores them, so even a matched offset would not hold them:

- Free slots: reTS derives the count from what the player carries; setting it stores the difference in
  `CBasePlayer::m_iFreeSlotsAdjust`. Like the original's counter it is not clamped, so with more slots
  set a player can carry over 81 slots' worth (an M60, a grenade and a pistol, 87).
- Slow motion: the original keeps a registry of slowed players in the game rules; reTS re-applies slow
  motion each frame and keeps no such array (`CTSGameRules::TogglePlayerFromSlow`).
