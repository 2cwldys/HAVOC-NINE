===============================================================================
PATCHED RCBOT  --  The Specialists team support + follow command
===============================================================================

Built from APGRoboCop/rcbotold at tag v1.51b13 -- the SAME version that shipped
with this install -- with additive changes:
  1. Team fix: compare pev->team instead of model strings
  2. Follow command: "rcbot follow <bot_index> <player_index>" makes bots follow
     a player using the native squad system (attacks enemies while following)
  3. TS weapon-learning crash fix: a save/load size mismatch left empty weapon-
     choice individuals in the population; a bot picking one crashed the server
     (see CHANGE 5)
  4. Waypoints and doors: 4096 waypoints a map, a visibility file that does not
     depend on that number, and TS breakable doors shot down when they stand in
     a bot's way (see CHANGE 6)
  5. Sentry turrets: the other side's .turret is an enemy, one's own never is
     (see CHANGE 7)
  6. Roaming citizens: while tsrp_roambots.sma runs a roleplay map's citizens,
     every bot walks between random waypoints, pauses now and then, fights only
     whoever hurt it (and, in an insurgency, the players), and is moved on when
     it gets nowhere; and waypoints reach +/-16384 across the map (see CHANGE 8)
  7. Player slots: every bot and client table covers 128 slots, so a server past
     32 players runs bots in every slot (see CHANGE 9)
  8. Powerups: while ts_matchmode's match mode is on, tsm_bot_powerups 0 keeps
     every bot off TS's powerups, whatever nopowerup says (see CHANGE 10)
  9. Objective play: while ts_matchmode's tsm_bot_objectives is 1 on a map that ts_assault,
     ts_uplink or ts_ctf runs, the bots go to the capture points, fetch and carry the uplink
     and the flags, escort their side's carrier and hunt the other side's (see CHANGE 11)
 10. Stock capture game: on a ctb_ or ctf_ map (TS's own briefcase game) where no match mode runs, and
     tsm_bot_stockobjectives is not 0, the bots fetch the other side's briefcase, carry it to their own
     base, bring their own back, escort the carrier, guard their base and hunt the other side's carrier,
     and know their own side from the other (see CHANGE 12)
 11. Mech weapons: a bot that carries the M60 and the Mech rocket launcher (weapon 41) alternates between
     them in a fight -- the launcher for a far target in clear sight of a rocket, or a group, the M60 for
     a near one and for an emptied launcher -- and aims and fires the launcher itself: one press, at the
     target's feet, led. Weapons 37 to 63, H9's 39 to 41 among them, have a place in the weapon tables
     (stock rcbot writes a bot's weapon 41 past the end of its table; see CHANGE 13)
 12. Teams in an insurgency: with the teams in use an insurgent roamer's enemies are every player and
     every bot that is not on its own team, and never one that is; a client with no team yet is nobody's
     (RoamIsEnemy compares team fields: tsrp_roambots puts every citizen on the Insurrection team, 2,
     while an insurgency lasts, and Apollo RP's ARP_TS puts a player on the team of his job); its
     attacker stays an enemy whatever team he is on (see CHANGE 14)
 13. Faction roamers: tsrp_roambots's bots of the Middle Sea Republic and of the Insurrection, listed with
     the teams each is hostile to and the towns it keeps to in tsrp_roambots_factions, fight those teams
     whatever the insurgency is, never their own team (not even an attacker of it), fight armed, and walk
     to goals inside their towns (tsrp_roambots_town_boxes); a bot not listed is a citizen (see CHANGE 15)
 14. Monsters: a monster of the adventure plugin (msscript) that fights players is every bot's enemy, on every
     map: a roleplay map's citizens and faction bots, a match's two sides, an adventure map's bots (see CHANGE 16)
 15. Less work in one frame: bots that died together respawn one after another, a joining bot opens one profile
     and no reputation file twice, and the faces of a map's bots are loaded with the map (see CHANGES 17 to 19)
 16. Bots that join finished, orders and the law: tsrp_roambots settles a bot's name, face and team before it joins, sets a bot
     on a player or has it walk up to him, and Apollo RP's ARP_H9Wanted says whom a faction's bots attack on sight and whom
     nobody does (see CHANGE 20)
 17. Following and hunters: a faction's bot goes with the player tsrp_roambots names, and one that is set on a player and hostile
     to no team runs to him and fights nobody else but its attackers (see CHANGE 21)
 18. The sides of a siege: a faction's bot tells the player-made factions apart, which share a team, by the side tsrp_roambots
     gives for each client, and a bot in a siege goes to the waypoints behind the gates (see CHANGE 22)
 19. Apollo RP's soldiers: a bot fights a soldier of the adventure plugin's (a guard at a town's post, a hunter) that hurt it, and a
     faction's bot the soldiers of the sides it is hostile to; built, not installed (see CHANGE 23)
 20. Lighter joins and noclip: a joining bot reads nothing from the disk (the profiles are read as the map starts, no chat brain while bot chat is off), and a player in noclip is nobody's
     enemy (see CHANGE 25)
 21. No mech models: a bot never picks one of the Mech Warrior mode's player models (mech_bm_bot, mech_ins_bot, mech_msr_bot) for
     itself, so no bot walks as a mech in deathmatch; the modes that have mechs dress them through ts_matchmode as before (see CHANGE 27)
 22. No briefcase for a bot: a bot's learned weapon choice never hands it TS's briefcase (weapon 29), which looked like a combat knife,
     walked as the briefcase and, dropped where the bot died, put the briefcase in the hands of the player who walked over it (see
     CHANGE 28)
 23. Strategy: on a Strategy map (tsm_pres_mode "strategy") the bots take, retake and hold the zones as Assault's points, leave out a zone
     their side may not take now, clear a defended zone in a group, attack the other side's command truck and barracks, shoot its
     buildings when nobody else is in sight, defend their own buildings under attack, and build their side's frames by holding the use
     key on them; the posts grow with the side for 64 to 128 players (see CHANGE 29)
 24. Commanded orders: on a Strategy map a bot the commander has ordered (st_units.amxx publishes an st_order entity for it) plays
     the order ahead of its objectives -- move, attack-move, attack a building, capture a zone, defend, hold, follow -- and is left
     out of the plan; a defended zone is cleared by a side the map's links join to it (see CHANGE 30)
 25. Vehicle seats: on a Strategy map a bot st_units.amxx seats in a vehicle (the commander's board order) rides there, and in a
     gunner's seat aims the seat's gun at the enemies it sees and fires; the command truck (reTS's h9_veh_truck) is still the truck
     the bots attack and defend, the other side's vehicles are enemies, and the Vehicle Factory and the Repair Depot are buildings of
     the plan (see CHANGE 31)
 26. AI drivers: a bot st_units.amxx puts at the wheel of a vehicle is driven by reTS's pilot (it presses nothing of driving), and
     the tank's driver lays the turret and fires while nobody sits in the gunner's seat (see CHANGE 32)
 27. Friendly vehicles: a vehicle is an enemy only of the other side's bots, standing and taking damage -- never the bot's own
     side's, nobody's or any out of a Strategy match (see CHANGE 33)
 28. Long names: a player's model name of any length is read safely (see CHANGE 55)
 29. From RCBot v1.51b14 by [APG]RoboCop: its fixes that apply here, short bursts at far targets and running from live grenades, written
     anew for H9's weapons and 128 players (see CHANGE 56)
 30. Bare hands and blades are not reloaded: a bot with nothing in its hands no longer walks about blocking (see CHANGE 57)
 31. Round a building, not at it: in Strategy a bot walks round a building or a parked vehicle in its way and never jumps at one (see CHANGE 58)
 32. min_bots -1 and max_bots -1 leave the bots to the plugin, also after a map change; max_bots -1 kicks nobody as a player joins (see CHANGE 59)
 33. Strategy: bots walk round buildings, stand to fire at the body they see, and burst by the army guns' spread (see CHANGE 63)
 34. Strategy: a bot of a player's squad stands at a place of its own about him and shoots first at whom he shoots at (see CHANGE 65)
 35. Strategy with the infantry's own movement (st_move 1): no stunts; a sprint on the way, a crouch to fire, lying down at a post (see CHANGE 66)
 36. Strategy: a vehicle that moves is not walked round as a parked one, and no bot jumps at a building on its way round it (see CHANGE 64)
 37. Strategy: bots hit the head of a neutral defender when only his head shows (see CHANGE 68)
 38. Strategy: a bot in the VTOL gunship fires its nose cannon, or its rocket pods from the pilot's seat (see CHANGE 67)

Win32, MetaMod Release, MSVC v145.

Drop over  <Half-Life>\rcbot\dlls\rcbot_mm.dll .
The stock build is kept beside it as rcbot_mm.dll.stock, so one copy reverts.


===============================================================================
CHANGE 1: TEAM FIX
===============================================================================

    CBot::IsEnemy, bot.cpp, case MOD_TS

        return std::strcmp(model1, model2) != 0;

For The Specialists, rcbot decides whether two players are on the same side by
comparing their PLAYER MODEL STRINGS. They count as teammates only if they are
wearing the identical model.

mp_teammodels takes a LIST of models per team, so more than one model on a side
is the normal case -- and every pair of teammates in different models therefore
reads as an enemy. A class system that gives each class its own model makes it
total.

No cvar, waypoint or server-plugin workaround can reach this. It is a decision
made inside the bot.

One block, inserted in IsEnemy ahead of the existing model comparison:

    if (pev->team > 0 && pEntity->v.team > 0)
        return pev->team != pEntity->v.team;

pev->team is the engine's own team field. Stock TS leaves it at 0 for everyone,
so on a stock server this is skipped and behaviour is unchanged. The
ts_matchmode plugin sets it, so here it is simply correct.

It logs its first 20 decisions to the server log:

    [RCBOT TS] team check: me=1 him=1 -> TEAMMATE

so it can be confirmed working -- or its absence confirmed -- without guessing.


===============================================================================
CHANGE 2: RESPECT nopowerup, DROP A COMPLETELY DRY WEAPON
===============================================================================

Already present in the patch and in every built rcbot_mm.dll shipped alongside this
README -- documented here now because it had never been written up.

    CBot::EnemyFound, bot.cpp, case MOD_TS
    CBot::CanPickup, bot.cpp

Bots called "usepowerup" on sighting an enemy, and treated every ts_powerup pickup
as fair game, regardless of the server's own nopowerup cvar. A server that had
turned powerups off still had its bots using and collecting them -- nothing on the
server side can stop that, because a fake client sends no client commands for a
plugin to intercept. Both paths now check CVAR_GET_FLOAT("nopowerup") first.
CHANGE 10 puts both behind one test, BotPowerupsAllowed(), which reads
ts_matchmode's tsm_bot_powerups as well.

    CBot::Think, bot.cpp

CanReload() for TS is !m_iClip && *m_iAmmo1 > 0, so a weapon with an empty clip AND
an empty reserve is OutOfAmmo() and cannot be reloaded. Stock rcbot had no answer
for that state: it kept the empty weapon selected and kept pulling the trigger,
which is why a bot would stand in place doing nothing with a dry gun raised.
Think() now drops a weapon in exactly that state (rate-limited per bot, 3 seconds),
so the game hands the bot its next weapon -- bare hands, worst case, which is still
a weapon.


===============================================================================
CHANGE 3: FOLLOW COMMAND
===============================================================================

New function: CBot::SetFollowTarget(edict_t* pTarget)
- Called by plugin or console command to make a bot follow a specific player
- Uses existing BOT_TASK_FOLLOW_LEADER task and squad system
- Bot attacks enemies while staying in formation with leader
- pTarget = nullptr clears follow target, bot returns to normal patrol

New console command: rcbot follow <bot_index> <player_index>
- bot_index: entity index of the bot (must be a fake client)
- player_index: entity index of player to follow (0 = unfollow)
- Plugin calls this via FakeClientCommand when officer types .follow/.unfollow

When following: bot stays with leader, attacks enemies in range, uses squad
formation. When unfollowing: bot leaves squad, clears follow task, returns to
normal patrol/waypoint behavior.


===============================================================================
CHANGE 4: CLOAK AWARENESS
===============================================================================

    CBot::IsEnemy, bot.cpp, case MOD_TS

        if (pEntity->v.rendercolor == Vector(40, 120, 255))
            return false;

Recon's .cloak (ts_matchmode.sma, set_cloak()) is a shimmer, not a vanish -- the
player stays drawn at very low opacity rather than going EF_NODRAW, so the generic
"can't see it" check already in IsEnemy() never catches a cloaked player, and bots
engaged them exactly as if they were standing in the open.

rendercolor is the signature: it is the one render field that plugin sets to this
exact blue only while cloaked, and to nothing else -- not shared with spectating,
warmup-hold, or any of the glow effects (medic heal, stim, engineer ammo), which
use red, white and yellow respectively and never touch rendercolor otherwise.
rendermode/renderamt were deliberately not used for this check: both are shared
with other hidden states in the same plugin and would misfire on those too.

Checked as the FIRST thing inside the FL_CLIENT block, ahead of the team
comparison just below it. Order matters: for an enemy-team cloaked player, the
team check alone would already return true before a later-placed cloak check
could ever run, so this has to come first to work in both the enemy-team and
same-team case.

While an Officer's .scan exposes a cloaked player, ts_matchmode writes his
rendercolor black instead, so for those seconds this check lets bots engage him.

Like Change 1, this is a plain pev-field read with no AMXX-module callback and no
dependency on any plugin cvar or array -- the plugin was already writing this
field for its own cosmetic purposes; this just reads it.

IsEnemy() is called from FindEnemy() (new-target acquisition) and roughly fifteen
other sites across the file, including the per-think target-revalidation inside
an active attack task -- so a bot that is mid-fight when its target cloaks drops
the attack on the very next think, the same as it would for a target that died or
disconnected. No other call site needs separate handling.


===============================================================================
CHANGE 5: TSWEAPS LEARNED-DATA CRASH (CBotGAValues::get on an empty vector)
===============================================================================

Crash: access violation, code C0000005, reported by the engine's own crash box as
"CBaseEntity::SUB_CallUseToggle" (rcbot_mm.dll) -- that symbol has nothing to do
with it. The crash box only has exported symbols to work from, and the real crash
site has none nearby; mapped against the DLL's own load base, the four frames are
actually: the bots' frame loop -> CBot::Think -> the TS weapon choice
(m_pTSWeaponSelect->get(i)) -> CBotGAValues::get indexing an EMPTY vector. Not
caused by any map or its waypoints -- it can happen on any map, some rounds into
whichever map is the second one played or later.

Root cause: a save/load size mismatch in the TS weapon-learning data.
SeedTSWeaponSelectValues saves each bot's learned weapon choice with 8 values
(header t-3-s-8), but CBotGlobals::loadLearnedData loads expecting 16
(m_TSWeaponChoices.load(bfp, 16)) -- every individual fails its header check and
comes back empty, CPopulation::load still adds the empty ones to the population
instead of dropping them, and once the population (16) is full of them, the next
bot that picks its guns from an empty individual reads index 0 of an empty vector.
Deleting rcbot/tsweaps.rld does not fix it -- the next map saves a fresh one with
8 values and the map after that loads it empty again.

Three changes, rcbot-tsweaps-crash.patch:
  - globals.cpp: loadLearnedData loads with size 8, the size they are saved with.
  - ga.cpp: CPopulation::load drops an individual that came back with no values,
    instead of adding it to the population.
  - bot.cpp: CBot::Think re-seeds a picked weapon choice that has fewer than 8
    values (covers any tsweaps.rld already on disk from before this fix, which
    still loads empty under the corrected size check).

Workaround without rebuilding: make rcbot/tsweaps.rld an empty, read-only file.
RCBot then loads nothing from it and cannot save to it, so weapon learning only
lives in memory for that server run.

Rebuilt successfully (MSBuild, 0 errors) against pinned upstream v1.51b13.
Getting there also required fixing the existing follow-command patch (CHANGE 3),
which had never actually compiled standalone. Those fixes are
rcbot-build-fixes.patch (third in the REBUILDING chain): the follow command's
prototypes in bot.h, CBotGlobals::GetBot, the CBotSquads::createSquad stub,
RemoveSimilarTask, the weapon choice re-seeded in place, returnVector()->size().


===============================================================================
CHANGE 6: WAYPOINTS AND DOORS (rcbot-waypoints-doors.patch)
===============================================================================

    MAX_WAYPOINTS, bot_const.h                  1024 -> 4096
    WaypointLoad, waypoint.cpp                  a file over MAX_WAYPOINTS is refused

h9_tsrp_hive is three cities stacked in one map, joined by teleport portals. One
waypoint set over all three needs far more than 1024 waypoints: SMAK's walker,
which makes them, cannot fit even one big city under 1024 without spacing them
1000 units apart. WaypointLoad read a file's count of records into the array
unchecked, so a longer file wrote past its end; it is refused now instead.

    CWaypointVisibilityTable::SaveToFile/ReadFromFile, waypoint.cpp

The table in memory is MAX_WAYPOINTS bits wide per row. The .rcv file held its
first num*num bits -- every row past num*num/MAX_WAYPOINTS was lost -- and any
other MAX_WAYPOINTS would misread every .rcv already on disk. The file is now
visibility/<mod>/<map>.rcv2, the table packed num x num, row by row: it does not
depend on MAX_WAYPOINTS, and an old .rcv is never read. Each map works its table
out once more on its first load. The load also cleared 4 bytes of the table
(sizeof an int) instead of all of it; it clears the table.

    CWaypointVisibilityTable::WorkOutVisibilityTable, waypoint.cpp

Pairs of waypoints farther apart than BOT_VIEW_DISTANCE (2048) are not traced:
a bot sees nothing past that, and the cities of a big map are thousands of units
apart, so most pairs cost nothing on the first load.

    the see-waypoint check in CBot::Think, CBot::FindEnemy, CBot::IsEnemy,
    EntityIsAlive -- bot.cpp; m_pBlockingDoor/m_fBlockingDoorTime, bot.h

A TS func_door with a "maxdamage" key takes damage (TS gives it DAMAGE_YES) and
shatters; in the TSRP cities most doors are named and nothing ever opens them.
rcbot walked into a door on its path waiting for it to open. Now, in TS, a door
that takes damage and that the line to the bot's next waypoint meets within
BLOCKING_DOOR_REACH (96) is remembered for BLOCKING_DOOR_MEMORY (2 s); IsEnemy
takes it as a target while it stands, and FindEnemy gives it a func_breakable's
priority (5) and falls back to it when the visibles scan lists nothing better.
The bot shoots it down and walks on. EntityIsAlive counts such a door standing
until TS shatters it (DEAD_DEAD, DAMAGE_NO): a door's damage is never in health.


===============================================================================
CHANGE 7: SENTRY TURRETS (rcbot-ts-turrets.patch)
===============================================================================

    CBot::IsEnemy, bot.cpp, case MOD_TS, the branch for what is not a player

ts_matchmode.sma's Combat Engineer stands a sentry turret with .turret: a
func_breakable the plugin makes, renamed to the classname "turret" (TS names a
kill by its inflictor's classname) and stamped with its side in pev->team, as
the plugin stamps every player.

Stock rcbot knew no turret. While it was still called func_breakable, the
breakable rule took it -- shoot one whenever any player stands within 200 units
of it, whichever side -- so a bot shot its own side's turret and passed the
other side's by. Renamed, nothing took it at all.

One block, ahead of the breakable rule:

    if (std::strcmp(szClassname, "turret") == 0)
        return pev->team > 0 && pEntity->v.team > 0 && pev->team != pEntity->v.team;

The checks at the top of IsEnemy still come first: a turret the plugin has
destroyed (DAMAGE_NO) or that is not drawn is no target. FindEnemy gives it the
default priority, 10, the same as a player, and picks the nearer of the two.


===============================================================================
CHANGE 8: ROAMING CITIZENS AND BIG-WORLD WAYPOINTS (rcbot-ts-roam.patch)
===============================================================================

    the waypoint location table, waypoint.h and waypoint.cpp

RCBot finds the waypoints near a point through a table of 256-unit buckets. Stock,
it covered -4096..+4096 on each axis, and WaypointLoad deleted any waypoint with
an x, y or z over +4096 (one under -4096 landed in a mirrored bucket by accident).
H9's big-world maps reach past that (engine-h9-bigworld): h9_tsrp_newbyzantium's
streets run to about +/-5000. The table now covers +/-WPT_LOC_REACH_XY (16384)
across the map and keeps +/-4096 up and down (WPT_LOC_REACH_Z), 128 x 128 x 32
buckets (2 MB); CWaypointLocations::bucketOf keeps every index inside it, and a
waypoint past either reach is not loaded. Inside +/-4096 the buckets are the same
ones as before, so no other map's waypoints behave differently.

    roam mode, bot.cpp (ROAMING CITIZENS, over CBot::IsRoamer) and bot.h

tsrp_roambots.sma puts citizens on a roleplay map: bots that walk the public
streets at a walk, fight only when they have to, and look like people. While it
runs them it holds the server cvar tsrp_roambots_active at 1 -- 0 at any other
time, and on every other map -- and then every bot is a roamer. Read once a
second, with:

    tsrp_roambots_speed    the walk in units a second; 120 is the TS client's walk
                           key (cl_movespeedkey 0.3 x cl_forwardspeed 400, from
                           cl_dlls\client.dll; the client sends no extra button)
    tsrp_roambots_weapons  0: no weapons are made for a roamer; 1: armed as usual
    tsrp_roambots_pause    percent chance of a pause before each walk
    tsrp_roambots_defend   1: a roamer someone hurts fights that one back
    tsrp_roambots_defend_time     seconds it goes on without being hurt again
                                  before it lets him be (30 without the cvar)
    tsrp_roambots_insurgency      1: the citizens are insurgents, set on players
    tsrp_roambots_insurgent_team  0: every player who is not a bot; a team
                                  number: only the players of that team

A cvar that does not exist reads 0, so without the plugin there are no roamers
and nothing here changes how any bot plays.

A roamer:
  - LookForNewTasks: does nothing else at all. RoamLookForNewTasks gives it, now
    and then (tsrp_roambots_pause), a BOT_TASK_WAIT_AND_FACE_VECTOR of 3 to 10
    seconds looking one way at eye height, then a BOT_TASK_FIND_PATH to
    RoamGoal(): a random waypoint 512 to 3072 units away (any distance when 64
    tries find none), never a ladder, lift, jump, crouch, teleport or other
    special waypoint, never one it failed to reach. No pickups, objectives,
    buttons or chargers. Where it may walk is the map's waypoints: a roleplay
    map's roam waypoints are laid only in its public streets and halls
    (export-map\h9_tsrp_newbyzantium\roamwaypoints.mjs).
  - IsEnemy (RoamIsEnemy) is true only for its attacker -- and, in an
    insurgency, for the players tsrp_roambots_insurgent_team names -- and
    WantToFindEnemy only while it has one of those, so a TS breakable door in
    its way is never shot (CHANGE 6 takes a door through IsEnemy).
  - Its attacker. TS sends no Damage message (reTS player.cpp, UpdateClientData),
    so RCBot's hurt event never names anyone; TS's TakeDamage leaves what hurt a
    player in pev->dmg_inflictor (reTS combat.cpp). A roamer hurt since the last
    frame (RoamThink) takes the player behind it -- the entity, or the player
    who owns a grenade or a thrown blade -- for its attacker, turns to him,
    wields its fists ("weapon_0", TS's weapon-select command for its hands)
    and fights with them, whatever it carries. It forgets him once he is
    dead (the life he comes back to did nothing to it), once he has left,
    and once he has not hurt it for tsrp_roambots_defend_time seconds; its
    own next life starts with no attacker (SpawnInit). Another bot, the
    world or itself is no attacker, so one fight starts no brawl.
    tsrp_roambots_defend 0: none.
  - Getting anywhere (RoamCheckProgress). Progress is distance, not speed: 64
    units from where it last got to. A pause, a wait, a fight or the plugin's
    hold is no lack of it. After 5 seconds without progress it gives its goal
    up (30 seconds among its failed goals) and the way it was walking; after 12
    it asks tsrp_roambots.sma to move it with the server command
    "tsrp_roambots_unstick <entity index>", again every 2 seconds until it has
    got somewhere. A move of more than 256 units in one frame (a portal, the
    plugin's placement) forgets the way it was walking. CheckStuck never kills
    a roamer for standing still.
  - The plugin's hold: with FL_FROZEN (two citizens stopped to talk) a roamer
    stands, presses nothing, and Think goes no further that frame, so its
    view stays as the plugin set it.
  - RunPlayerMove: the next frame's move is worked out from the walk, and this
    one's forward and side moves together are held to it, whatever set them (the
    unstuck code strafes at full speed); a roamer that fights runs. While alive
    it never jumps, ducks, stunts or uses, fires only while it fights and
    reloads only as an insurgent. The stuck check compares its speed with the
    walk, so walking is not taken for being stuck.
  - Buys nothing on death; is made weapons at spawn only with
    tsrp_roambots_weapons 1; and its life is kept out of the TS weapon learning
    (tsweaps.rld), which its weapons have no part in.
  - Respawns as TS respawns it ("respawn", the attack presses while dead): the
    plugin moves it after it is back on its feet, never while it is dying.


===============================================================================
CHANGE 9: PLAYER SLOTS (rcbot-ts-slots.patch)
===============================================================================

    MAX_PLAYERS, bot_const.h

Every client and bot table is sized by it (bot.h: CBotGlobals::m_Clients,
m_Bots, m_iJoiningClients), and every look-up by edict index is bounded by it
(GetBot, GetClientByIndex, ClientConnected), so a bot or player in a slot past it
is only half known to RCBot. It is 128, the slot count H9's game DLLs, Metamod and
AMX Mod X are built for.

    CBotGlobals' addbot, bot_commands.cpp

addbot tests the free bot slot against MAX_PLAYERS; upstream's literal 32 there
refuses the 33rd bot whatever the tables hold.

    the dry-weapon drop, bot.cpp (CHANGE 2)

Its per-bot clock, a table by edict index, holds MAX_PLAYERS + 1 entries.

The bot quota is the server's: "rcbot config max_bots" in rcbot\bot_config.ini.
On a server of 32 slots or fewer nothing here changes how any bot plays.


===============================================================================
CHANGE 10: POWERUPS (rcbot-ts-powerups.patch)
===============================================================================

    BotPowerupsAllowed, bot.cpp (beside the roam settings, over CBot)
    CBot::EnemyFound and CBot::CanPickup, bot.cpp, case MOD_TS

A TS bot uses powerups two ways: it walks to a ts_powerup it can see
(CanPickup), and it sends "usepowerup" on sighting an enemy (EnemyFound), which
sets off a powerup it carries. CHANGE 2 held both to the server's nopowerup. A
server that gives powerups to its players -- nopowerup 0 -- could not keep them
from its bots, and no plugin can: a fake client sends no client commands, and the
walk to a pickup is the bot's own decision.

Both now ask BotPowerupsAllowed(), read once a second:

    nopowerup <= 0, and not (tsm_enabled > 0 and tsm_bot_powerups <= 0)

tsm_bot_powerups belongs to ts_matchmode.sma (default 0, so the bots are off
powerups unless a server sets 1), and it counts only while the plugin's match
mode is on, as its other tsm_ settings do: on a map TS plays as it ships
(tsm_enabled 0) the bots take powerups as nopowerup lets them. A cvar that
does not exist holds no bot back, so without the plugin this is CHANGE 2's
nopowerup test alone.

A powerup the plugin itself grants -- the Officer's kung fu, what a mode hands
out -- is no pickup and needs no usepowerup, so nothing here touches it: the
plugin holds those back itself, and grants a bot none under tsm_bot_powerups 0.
It also refuses a bot's touch of a ts_powerup under tsm_bot_powerups 0, for a
bot that walks over one on its way somewhere else.


===============================================================================
CHANGE 11: OBJECTIVE PLAY (rcbot-ts-objectives.patch)
===============================================================================

    BOT OBJECTIVES, bot.cpp (over CBot::ObjPlay); dlls\bot_objective.h; BOT_TASK_TS_OBJECTIVE, bot_const.h

H9's mode plugins publish their objectives on their own entities (include\tsm_botobj.inc,
docs\BOT_OBJECTIVES.txt): ts_assault the rings of its capture points, ts_uplink the rings of its
zones and the uplink, ts_ctf its flags. rcbot reads them straight from the entities once a second
and gives its bots something to do with them. All of it is MOD_TS, and a cvar or a plugin that does
not exist leaves every bot as it was.

    tsm_enabled          0: nothing here
    tsm_bot_objectives   1: the bots play the objectives (plugin-owned, default 1). Absent, as with a
                         plugin that does not publish: 0
    tsm_pres_mode        "assault", "uplink" or "ctf": which mode the entities named tsm_cap belong to
    tsm_cf_pad_radius    how near its pad a flag carrier must be (72)

What is read (the plugins write it; nothing is written on a player):
    tsm_cap      team (holder), fuser1 (radius), iuser1 (number), iuser2 (state: 0 quiet, 1 being
                 taken, 2 contested, 3 not in play), iuser3 (the side taking it), fuser2 (progress),
                 fuser3 (reach above and below), vuser1 (x, y: players of side 1 and 2 inside)
    tsm_uplink   aiment (carrier), iuser2 (1 post, 2 carried, 3 dropped), fuser2 (seconds before it
                 flies home, -1 none)
    tsm_flag     team (whose), iuser1 (0 pad, 1 carried, 2 dropped), aiment (carrier), iuser2 (its
                 carrier would score now), fuser2 (seconds before it flies home), vuser1 (its pad)

The posts (dlls\bot_objective.h, namespace objplan, a pure function with its own tests in
rcbot-patch\test\test_bot_objective.cpp): per side, a carrier carries; a bot with an enemy keeps what
it has; a quarter of the side (25 percent, none for fewer than 4) is left to fight and roam as
before; the rest are given the cheapest post that asks for someone, the walk less a priority, with a
bonus for the post a bot has and at most 4 bots of a side changing post in a second (all of them
in the first plan of a round).
    Assault   TAKE a point not held (2 bots, 3 if the other side holds it, one more with an enemy
              inside; the players already in it count; none more when it is a quarter from taken
              with nobody against), RETAKE one of the side's own that the other side wears down
              (priority up to 3 as it nears lost), HOLD the quiet one nearest the front
    Uplink    FETCH the uplink at its post or dropped (2 bots a side, not when it flies home in
              under 3 s); the carrier CARRYs it to the cheapest zone the side does not hold (the
              walk, 1500 for each enemy inside, 400 while the plugin says it is denied there, kept
              unless another is 400 better); 3 ESCORT it, a person's as well; 1 CLEARs the zone it
              heads for; the other side's 3 HUNT the carrier
    Flag      FETCH the enemy flag (2), CARRY it to the side's pad, 2 ESCORT the carrier, 2 GUARD
              the side's own flag at its pad, RETURN it when dropped (1, the nearest), 3 HUNT the
              other side's carrier of it

The task. A bot with a post is given BOT_TASK_TS_OBJECTIVE (CBot::ObjLookForNewTasks, in
LookForNewTasks's TS case after the weapon pickup, ahead of the stock objective code). ObjRunTask
keeps no phase: every think it takes the plan's post for the bot and works out from where the bot
stands. It asks for a FIND_PATH to a waypoint of the objective (the ring's waypoints within 0.6 of
its radius, spread over the bots; the nearest one in sight otherwise, the last stretch walked
straight), walks straight to its mark within 160 units or at its goal waypoint, stands at the mark
(a ring, a pad: it looks around and walks to another waypoint of the ring every 8 to 14 s), follows
a carrier (an escort stays within 250, a hunter closes to 64). A fight pre-empts it (the stock
NORMAL_ATTACK goes in front) and it resumes. A bot walking one of the stock paths and given a post
leaves the path for it (ObjUpkeep, once a second). A bot that gets nowhere in 5 s walking straight,
or whose path fails, gives the objective up for 25 s. A carrier on its way looks for no fight and
follows no enemy (WantToFindEnemy, WantToFollowEnemy) until it is hurt (1.5 s) or arrives.
    Not touched: the stock TS objective code and m_TSObjectives (siege maps), CHANGE 3's squads (a
    bot of a squad plays no objective), CHANGE 8's citizens, the fight, the path finder.
    Log: "[RCBOT OBJ] objective play is on/off" and the first 60 posts.

Not covered here: TS's own capture game (the ctf_ and ctb_ maps, the briefcase). No H9 plugin runs there
(tsm_enabled 0) and nothing is published: see CHANGE 12.


===============================================================================
CHANGE 12: TS'S OWN CAPTURE GAME (rcbot-ts-briefcase.patch)
===============================================================================

    STOCK CAPTURE GAME, bot.cpp (over CBot::ObjSide); dlls\bot_briefcase.h; BotClient_TS_Flag and BotClient_TS_ScoreInfo,
    bot_client.cpp; CBotGlobals::KeyValue and MapInit, globals.cpp; ClientConnect and ClientDisconnect, dll.cpp;
    Bot::canTake and Obj::padReach, dlls\bot_objective.h

TS plays a capture game of its own on a map named ctb_ or ctf_ (ctb_deadheat): two ts_briefcase bases, one for each of two
teams, and a flag, the briefcase, that a team takes from the other's base and carries to its own. The match mode stays out of
those maps (tsm_enabled 0), so no plugin publishes anything, and the game DLL keeps a flag's state in its own private members.
What reaches a bot, and what rcbot reads:

    ts_briefcase   a base, an invisible brush: its box, and its team from the map's key ownerteam, which rcbot takes from
                   the map as it loads (CBotGlobals::KeyValue: nothing of it reaches an entity afterwards)
    ts_flag        a flag that lies loose, at its base or dropped: rendercolor is its team's glow (125 165 210, the first
                   team; 200 90 70, the second). A flag that is carried is no entity
    TSFlag         the user message: 0 a base seeded its flag, 1 it was taken, 2 it was dropped; the flag's id; its team
                   number; the carrier's edict index. A capture and a return send none of their own: the base seeds the
                   flag again, and that says 0 (BotClient_TS_Flag, on the MSG_ALL list that DelObj is on)
    ScoreInfo      the user message that gives each player's team number, to everyone (BotClient_TS_ScoreInfo): the
                   index of his team in the map's team list, plus one, which is also what ownerteam and TSFlag count

For a map of two teams the team numbers are 1 and 2, and they are the sides objplan::plan takes. Nothing stamps pev->team in this
game (the game never writes it), so a bot's side is the number ScoreInfo gave it (ObjSideOf), forgotten when its slot is
connected or disconnected (ClientConnect, ClientDisconnect) and when the map changes (MapInit).

The game is played (BriefRefresh, once a second, in front of CHANGE 11's own reading) when all of these hold:

    tsm_enabled              0, or the cvar does not exist: no match mode runs the map. Above 0 the plugins' entities are
                             read as CHANGE 11 reads them, and a ts_briefcase is left alone
    tsm_bot_stockobjectives  not 0. Default 1: ts_matchmode registers it with 1 (beside tsm_bot_powerups), rcbot reads it
                             and nothing else does, and a server without the plugin has none, which plays. 0: the bots
                             are stock rcbot again, in everything below
    tsrp_roambots_active     0: roleplay citizens walk, whatever else is on the map
    the map                  has exactly two ts_briefcase entities, one with ownerteam 1 and one with ownerteam 2. A neutral
                             base, two for a team or a third team is not played, and the server log says why once
                             ("[RCBOT BRIEF] 3 briefcase(s), owners 1 2 0: only one base for each of two teams is played")

Then every bot of the two sides has the posts of H9's flags (CHANGE 11, "Flag"), with CHANGE 11's restraint: a quarter of a
side (none of fewer than 4) is left to fight and roam, a bot with an enemy keeps what it has, a bot of a squad, a roamer or a
frozen one has none, at most 4 bots of a side change post in a second (all of them in the first plan of a map), and a post
that gets nowhere in 5 seconds is given up for 25. The posts:

    FETCH   the two nearest bots of a side walk onto the other team's flag where it lies at its base or dropped (not when it
            goes home in under 3 seconds: a dropped flag lies 20 seconds, counted from its TSFlag message)
    CARRY   the bot that has taken it walks onto the middle of its own side's base and stands there. The brush scores by
            touch, and only while the carrier's own flag lies at its base (CTSBriefcase::CaptureTouch); with it away the
            carrier waits at the base, as a person does, and the RETURN and HUNT posts below get it back
    ESCORT  two bots stay with their side's carrier, a person as well as a bot
    GUARD   two bots stand near their own flag at its base
    RETURN  the nearest bot walks onto its own flag when dropped; touching one's own dropped flag sends it home, and gives
            the returner 5 frags
    HUNT    three bots go after the carrier of their own flag

A bot is sent to take a flag only if it can: TS lets a player take one only with 20 free inventory slots
(CBasePlayer::TakeFlag), and sets his speed by the slots he has left, 210 + 120 * free / 81 cut to a whole number, so a bot
whose maxspeed is between 200 and 238 is too heavy and is never given a FETCH (brief::canTakeFlag; Bot::canTake in the
planner). It may still return its own flag, escort and guard. A bot cannot drop what it carries: a fake client sends no client
command, so a flag is let go only by dying.

A side to play for is also a side to shoot at: where the game stamps no pev->team, stock rcbot takes every player for an enemy
(it tells teammates by their model, and only on a map it knows to be teamplay), so on a ctb_ map a bot hunted its own team. While
the game is played, IsEnemy asks BriefEnemies first: two players are enemies when their team numbers differ, and the stock rule
decides where either is not known.

Files and functions:

    dlls\bot_briefcase.h   (new, no engine) the state the messages add up to (brief::Tracker: flags by team, team numbers by
                           slot, the ownerteam keys of the map), and the rules: layoutSupported, teamOfColor, padReach,
                           atBase, canTakeFlag, flagNow. Tested by rcbot-patch\test\test_bot_briefcase.cpp
    dlls\bot_objective.h   Obj::padReach (how near its pad counts as at it, 0 for tsm_cf_pad_radius's), Bot::canTake, the
                           FETCH of a flag skips a bot that cannot take it, padFor (see below)
    bot.cpp                ObjFindBases (the bases, once a map, again every 10 s while the map shows none), ObjAddBriefFlag
                           (a team's flag as a row), BriefRefresh, BriefEnemies, ObjSideOf and CBot::ObjSide (the four
                           places CHANGE 11 compared pev->team with a side), ObjItemEdict (ts_flag for a stock row)
    bot_client.cpp/.h      the TSFlag and ScoreInfo handlers (MSG_ALL, MOD_TS)
    globals.cpp, dll.cpp   the ownerteam key, the reset at MapInit, the slot forgotten at connect and disconnect

Log: "[RCBOT BRIEF] capture game: base of team 1 at x y z, of team 2 at ..." (z is the floor under the middle of the brush),
"[RCBOT OBJ] objective play is on: TS's capture game, 2 flag(s) read", and, on a map with briefcases, the first 40 messages
("[RCBOT BRIEF] TSFlag: action 1, flag 3, team 2, carrier 5" and "[RCBOT BRIEF] ScoreInfo: player 5 is on team 1"), and once a map
for a side of which half the bots are too heavy to take a flag ("[RCBOT BRIEF] side 1: 3 of 4 bots carry too much to take a flag ...").

Fixed in CHANGE 11: the carrier of a flag walked to the pad of the flag it carried, which is the pad the flag came from, the
other side's. A flag's published pad is its own (tsm_flag vuser1, ts_ctf.sma flag_publish), and the carrier of side f's flag is
of side 3 - f and scores at pad 3 - f (carried_tick). objplan::padFor takes the pad of the flag that the carrier's side owns, and
CARRY uses it for both games.

Not touched: CHANGE 11's reading of tsm_cap, tsm_uplink and tsm_flag, its task and its walk, the stock TS objective code, the
squads, the citizens, the fight. A map with no ts_briefcase, or with tsm_bot_stockobjectives 0, or running the match mode, is
exactly CHANGE 11.

Needs a waypoint file for the map: rcbot paths by waypoint (ctb_deadheat.rcw has flag-position waypoints at both bases), and
ts_matchmode.amxx's tsm_briefcase_bots, or a tsm_bots line in the map's mapconfig, to put bots on the map at all.


===============================================================================
CHANGE 13: THE MECH'S TWO WEAPONS (rcbot-ts-mech.patch)
===============================================================================

    MECH WEAPONS, bot.cpp (over CBot::MechPlay); dlls\bot_mech.h; BotClient_TS_WStatus, BotClient_TS_WeaponInfo and
    BotClient_TS_ResetHUD, bot_client.cpp; GetAimVector and PrimaryAttack, bot.cpp; MAX_WEAPONS, cdll_dll.h; CBotWeapons,
    bot_weapons.h and .cpp; BOT_DEBUG_MECH_LEVEL, bot_const.h; the "mech" level of rcbot debug, bot_commands.cpp and .h

A Mech (class 9 of ts_matchmode; every bot of Mech Warrior plays one) carries two weapons: the M60 (TS weapon 32, which a Mech
sees as a minigun) and the Mech rocket launcher (H9's weapon 41, reTS ts_mechrocket.cpp): one press of the trigger launches a
salvo of rockets (h9_mechrocket_salvo of them, 4, h9_mechrocket_stagger, 0.12 s, apart; the clip holds 4), and the launcher then
waits h9_mechrocket_rate (1.5 s) from the salvo's last rocket. Stock rcbot chooses no weapon in a TS fight. Its attack code
presses the trigger on whatever the game put in the bot's hand, which for a Mech is the M60, and it never takes the launcher out.
A bot that holds both now alternates between them, and fires the launcher itself.

What the bot knows. Only what the game's own user messages tell it, so no plugin is needed:

    WStatus     (type, owned, clip)         whenever the player starts or stops owning a weapon type
    WeaponInfo  (type, clip, reserve, ...)  when the wielded type, or its caliber's reserve, changes
    ResetHUD                                at every respawn; the weapons of the new life are announced again right after it

ClipInfo is registered by the game library and never sent, so the launcher's clip is worked out from what the bot did (a pull
takes a salvo out of it) and corrected by every WeaponInfo while the launcher is in hand. A bot is a Mech when it owns weapons 32
and 41 (mech::State, dlls\bot_mech.h). pev->fuser4, which the plugin sets on a Mech, is not used. SpawnInit and ResetHUD forget
all of it, and a new map's clock starts it again (State::fixClocks).

Changing weapon. TS wields a weapon on the client command "weapon_<type>" (TSSelectWeaponType; a type the player owns); the
usercmd weaponselect that RCBot's SwitchWeapon sends is ignored by the game library. The bot sends "weapon_32" or "weapon_41"
with FakeClientCommand, as CHANGE 8 sends "weapon_0", and waits for the WeaponInfo of that type. A command the game never answers
in 1.5 seconds was refused: the launcher is then left alone for 20 seconds, and an M60 that cannot be selected is no longer
counted as owned. The game reloads a dry clip only while that weapon is in hand, and a switch throws a reload away
(CTSGun::HolsterWeapon); that shapes the rule below.

The rule. mech::decide, ten times a second while the bot lives and is a Mech (tested by rcbot-patch\test\test_bot_mech.cpp, which
also plays the bot against a model of the game's launcher). "Pull line" is tsm_bot_mech_near (400 units), raised to 1.4 times the
blast radius when h9_mechrocket_selfdamage is 1, and lowered to 0.7 of it (not under 256) for a group: the target and another enemy
within a blast of him. "Far" is 1.35 pull lines.

    in hand       situation                                                              answer
    -----------   --------------------------------------------------------------------   ----------------------------------
    -             the bot holds only one of the two, or is a roaming citizen, or         stock play, nothing here runs
                  tsm_bot_mech_rocket 0 or h9_mechrocket 0                               (a launcher that is out goes away)
    either        a select command is in flight                                          keep
    launcher      a salvo is leaving (the gaps of the salvo, h9_mechrocket_stagger       keep
                  apiece, and 0.35 s: 0.71 s for four rockets 0.12 s apart)
    M60           target far, a player or a turret, a rocket flies the line to him,      launcher
                  and it has been so for 0.5 s; launcher loaded (or clip not known)     (after the dwell)
                  and not refused
    M60           anything else, the launcher empty, spent or refused included           keep the M60
    launcher      refused; spent (no clip, no spare rounds); target is a door            M60 at once
    launcher      target nearer than 0.75 pull lines                                     M60 at once
    launcher      emptied by a pull, target within 1500 units                            M60 at once
    launcher      empty after a pull, target beyond 1500 units, or empty because it      keep and reload, as long as a reload
                  came out to reload and the target is not inside the pull line          takes and a second more (9.2 s with the
                                                                                         shipped numbers), then M60
    launcher      loaded, target inside the pull line / no clear line / beyond 1800      M60 (after the dwell)
    launcher      loaded, target in the range and in clear sight                         keep (it is pulled, once: see below)
    launcher      no target for 1 s, loaded or spent                                     M60
    launcher      no target, empty with spare rounds                                     keep (it reloads in hand)
    M60           no target for 2 s, launcher empty with spare rounds                    launcher (to reload it)
    something     a target in sight (bare hands, any other weapon)                       M60
    else

The dwell is tsm_bot_mech_dwell (3 seconds) and up to half as much again, drawn anew at each switch, and twice as long after a
switch the situation forced (the launcher refused, spent or empty, a target at the bot's feet), so that a target at the edge of
the range does not send the bot back and forth. Two commands are never less than 0.6 seconds apart. A dead launcher with no
spare rounds is looked at again after 90 seconds, in case a resupply has filled it. The waits that follow the launcher come from
its cvars, read once a second: a salvo takes (h9_mechrocket_salvo - 1) times h9_mechrocket_stagger to leave; the game reloads a dry
launcher in hand 2 seconds after its last rocket (3 seconds after it was drawn) and the reload takes h9_mechrocket_reload; the bot
waits for that and a second more before it gives the launcher up, and counts an empty one in hand as loaded 1.5 seconds after
the reload should be over (8.2 s from the pull with the shipped numbers; the next pull tells).

With the shipped numbers (salvo 4, stagger 0.12, rate 1.5, clip 4, reload 3.0) a volley goes like this, from the pull:

    0.00 s   the pull: the first rocket leaves (the clip reads 3)
    0.12 s, 0.24 s, 0.36 s   the other three leave. A switch of weapon would end the salvo, so the rule makes none until 0.71 s
    0.71 s   the rule may choose again. The clip is empty and a target is within 1500 units: the M60 comes back, and the dwell
             (twice 3 s, and up to half again) keeps the launcher in the pack. A launcher kept in hand instead (a target too far
             for the M60) is reloaded by the game 2.36 s after the pull and is full at 5.36 s; the bot hears it by WeaponInfo
    quiet    a launcher put away empty is not reloaded by the game. The bot takes it out when no target has been in sight for 2 s:
             drawn (0.5 s), idle for 3 s, reloaded for 3 s, put away a second after WeaponInfo says it is loaded
    next pull   the launcher takes a pull again 1.5 s after the salvo's last rocket (1.86 s after the pull); with a clip of one
             salvo that is the reload, with h9_mechrocket_clip 8 it is a second salvo

Shooting (MechFire). With the launcher in hand the stock "press attack 9 times in 10" is not used, and CBot::PrimaryAttack refuses
for a Mech with the launcher in hand, so no other task can pull it: the trigger is MechFire's alone. The launcher is pulled once
when it is out for a second, loaded, past its own delay, and aimed: the line ahead of the bot, along its view, meets the target
or ends within 0.4 of the blast radius of the aim point; no wall is nearer than 96 units in front of the bot (1.4 blast radii
when h9_mechrocket_selfdamage is 1); no teammate or teammate's turret is in the line; and, when friendly fire is on (the
plugin's tsm_friendlyfire while the match mode is on, the game's mp_friendlyfire otherwise), no teammate is within a blast of
the burst. The press is one frame, never held: the salvo leaves by itself (CTSGun::MechRocketSalvoStep sends the rest, each along
the aim the bot has then), and the launcher is semi automatic, so a held button would fire nothing more. Then the launcher is left
alone until the game takes a pull again: the gaps of the salvo, then h9_mechrocket_rate from its last rocket (the game refuses a
pull while a salvo leaves, and inside the delay), plus 0.2 s. The bot looks for the rocket entity (h9_mechrocket, owned by the
shooter) in the next 0.6 seconds: a pull that launched none is counted, and two in a row leave the launcher alone for 20 seconds.

Aiming (GetAimVector, MechRocketAim). With the launcher in hand the bot aims at the target's feet when he stands on the floor and
the line to them is open, and leads him by his walk over the rocket's flight time at h9_mechrocket_speed (at most 1.5 seconds).
Its usual aim error is cut to 0.35: the blast covers the rest.

Settings, read once a second. A cvar that does not exist reads as its default, so the bots play as the defaults say until
ts_matchmode.sma registers the first three (three register_cvar lines beside tsm_bot_stockobjectives: "tsm_bot_mech_rocket" "1",
"tsm_bot_mech_dwell" "3.0", "tsm_bot_mech_near" "400"), which the console needs to set them. The h9_ ones are the game library's,
and a library that lacks the salvo ones fires one rocket a pull. The numbers the bot uses are the game's own after its clamps.
Turning tsm_bot_mech_rocket to 0 while a bot has the launcher out sends that bot back to the M60 (once; nothing else runs).

    tsm_bot_mech_rocket   1     0: a Mech bot plays its two weapons as any bot does
    tsm_bot_mech_dwell    3     seconds a Mech bot keeps the weapon it chose before it chooses the other (0.5 to 30)
    tsm_bot_mech_near     400   the pull line, in units (128 to 1500)
    h9_mechrocket         1     0: no launcher in the game library, nothing here runs
    h9_mechrocket_speed, _radius, _rate, _reload, _clip, _salvo, _stagger, _selfdamage

Debugging. "rcbot debug mech 1" on the server console (0 puts it off) logs every change of the rule's answer, every switch and
every pull, with the reason, to the server log:

    [RCBOT MECH] Mech-bot: m60 -> launcher: far target, clear line (target yes, 912 units, line clear, group 1, launcher 4/3)
    [RCBOT MECH] Mech-bot: pulls the launcher at 874 units (clip 4, spare 3, salvo 4, next pull in 2.1 s)
    [RCBOT MECH] Mech-bot: launcher -> m60: launcher empty (target yes, 861 units, line clear, group 1, launcher 0/3)

Without it the first 40 lines of a map are logged anyway. "launcher 4/3" is the clip and the spare rounds as the bot knows them,
-1 for not known. The wording after "launcher -> m60:" is the rule's reason (mech::whyName).

The weapon tables. TS 3.0 numbers its weapons 1 to 37 and H9 adds 39 (PPSh-41), 40 (laser rifle) and 41 (the launcher). Stock
rcbot's weapon tables hold MAX_WEAPONS = 37 entries, and BotClient_TS_WeaponInfo adds the weapon it is told about to the bot's
table without looking at the id. CBotWeapons::AddWeapon(41) therefore writes a CBotWeapon (32 bytes) just past the end of the
table: over the bot's m_pCurrentWeapon, its whole A* open list and the first of the path nodes that follow them in CBot, every
time a bot takes the launcher in hand or its spare rounds change. Ids 37 to 40 write over the table's ammo array. The global
table (CWeapons::AddWeapon) turns such an id down, so a Mech's launcher, a PPSh-41 and a laser rifle also have no weapon entry,
and IsMelee() reads true for them in the places that ask: no avoiding of entities, and no squad following while attacking.
MAX_WEAPONS is now 64, so ids 37 to 63 are registered like any other TS weapon (not melee, any range, no preset needed);
CBotWeapons::AddWeapon, UpdateWeapon and RemoveWeapon ignore an id past the table; TSWeapon names the three H9 weapons; and the
stunt decision, which divides the weapon id by the table size, divides by 37 as it always did. Left alone: weapon 36, which
RCBot takes for bare hands (WeaponInfo id 0 is mapped to it), so a Contender is played as kung fu.

Not touched: the stock attack code of any other weapon (a Mech with the M60 in hand is exactly the stock bot), the fight, the
path finder, CHANGE 3's squads, CHANGE 8's citizens, CHANGE 11 and 12's objectives, SwitchWeapon and the weapon-learning data.
Needs a game library with weapon 41 (reTS ts_mechrocket.cpp); the salvo cvars are optional. The tests are rcbot-patch\test\test_bot_mech.cpp
(cl /std:c++17 /EHsc /I<the rcbot dlls folder> test_bot_mech.cpp; it needs no HL SDK): the state a bot builds from the game's messages,
the rule, and the bot played against a model of the launcher as ts_gun.cpp runs it, which fails on a press the game would refuse, a click
on an empty launcher, a pull that launches nothing, and a salvo or a reload cut by a switch of weapon.


===============================================================================
CHANGE 14: ROAMING CITIZENS AND TEAMS (rcbot-ts-roam-teams.patch)
===============================================================================

    CBot::RoamIsEnemy, bot.cpp (CHANGE 8's test of an enemy)

A roamer's enemies are its attacker and, in an insurgency (tsrp_roambots_insurgency), the players
tsrp_roambots_insurgent_team names (0: every player who is not a bot). With Apollo RP's team play
(arp_teamplay 1) a roleplay map has three teams -- 1 Middle Sea Republic, 2 Insurrection, 3 Proletarians --
and every player and every bot has one in pev->team: ARP_TS puts a player on the team of his job,
tsrp_roambots puts a citizen on 3 and, while an insurgency lasts, on 2, all of them at once. After the
attacker is answered and the insurgency's settings are read, the test is:

        if (pev->team > 0)
        {
            if (pEntity->v.team <= 0 || pEntity->v.team == pev->team)
                return false;
        }
        else if (pEntity->v.flags & FL_FAKECLIENT)
            return false;

so with the teams in use an insurgent roamer's enemies are every player AND every bot that is not on its
own team, and never one that is, whatever tsrp_roambots_insurgent_team says: an insurgent citizen (team 2)
is set on the Proletarians and on the Middle Sea Republic's players and on a bot of the Republic's team (the
guards a later job adds), and leaves the Insurrection's players and the other insurgents alone. A client
no team is set on yet (pev->team 0: a player ARP has not placed) is nobody's enemy until it has one. The
cvar still narrows the hunt, in the line that ends the function as before: 0 does not, a team number
leaves only that team's players and bots. Every citizen is on team 2 from the moment an insurgency
starts (the plugin sets the team fields at once; TS's own move, a quarter-second step each, comes after),
so no insurgent is ever set on a citizen that has not moved yet. With no teams in use (arp_teamplay 0)
the roamer's team reads 0, a bot is nobody's enemy and nothing changes: only a player is an enemy, as in
CHANGE 8. The test comes after the attacker's, so a citizen that a player hurts fights him back whatever
team he is on: with friendly fire on (team play sets mp_friendlyfire 1) a Proletarian player's blow lands on
a citizen of his own team and it answers it, with its hands, as before. (A bot is never an attacker: RoamNoteAttacker
takes players only, so a guard's blow makes no attacker, and one fight starts no brawl.)

This is the insurgents' rule, and every roamer is a citizen so far. A roamer of another kind -- a guard,
on the Middle Sea Republic's team, which fights the insurgents -- must not run it: it takes its own
rule in RoamIsEnemy ahead of this one, told by its team field, and needs the insurgents' team number
for it (a cvar the plugin sets, or a constant).

Every other way a roamer picks a target goes through IsEnemy, and so through RoamIsEnemy: the scan of
what it sees, the attack task (which asks again as it runs, and drops a target that is no enemy) and the
events of a death seen (which can set a priority attack on a dead player's entity, only for the task to
drop it at once). A roamer of a team that needs another rule adds its test to RoamIsEnemy, before the
test above: it is the only test of an enemy that a roamer makes.

Not touched: the stock attack code, CHANGE 8's attacker (RoamNoteAttacker, RoamAttacker), the cvars.


===============================================================================
CHANGE 15: FACTION ROAMERS (rcbot-ts-roam-factions.patch)
===============================================================================

    RoamSettings, RoamReadFactions, RoamInTowns -- bot.cpp (CHANGE 8's settings, read once a second)
    CBot::RoamFactionHostile, RoamFactionTowns, RoamFightsArmed, RoamGoalIn -- bot.cpp, bot.h
    CBot::RoamIsEnemy, RoamNoteAttacker, RoamWantsFight, RoamGoal, RoamThink -- bot.cpp
    the roamer's buttons in RunPlayerMove and its hand-to-hand choice in the TS fight code -- bot.cpp

tsrp_roambots.sma (1.7) runs, beside its citizens, bots of Apollo RP's factions: the Middle Sea Republic's (team 1) and the
Insurrection's (team 2), armed by the plugin. CHANGE 14 had one rule for every roamer, the insurgents'; the factions' bots need
one each, and that rule changes with the sieges of Apollo RP, which only the plugin can ask about. So the plugin decides and
RCBot applies, from two cvars it sets, read with the other roam settings once a second:

    tsrp_roambots_factions     "<edict index>:<hostile>:<towns>" for each faction roamer, a space between. hostile is
                               the teams it is hostile to, bit (team - 1): 1 the Middle Sea Republic, 2 the Insurrection,
                               4 the Proletarians. towns is the towns it keeps to, bit t for the t-th box below; 0 anywhere
    tsrp_roambots_town_boxes   "x1 y1 z1 x2 y2 z2" for each town, ";" between: two corners of its box (the plugin
                               takes them from Apollo RP's siege.ini and zones.ini)

The plugin's rule (its header, HOSTILITY OF THE FACTIONS): a Republic's bot is hostile to team 2, and to team 3 too while any
town is in siege; an Insurrection's bot to team 1, and team 3 in a siege; the towns are those its faction holds.

A roamer the list names:
  - RoamIsEnemy: a client of its own team is never an enemy, its attacker included, nor one with no team yet; its attacker of
    another team is; any other client is when its team's bit is in hostile, whatever tsrp_roambots_insurgency and
    tsrp_roambots_insurgent_team say. It comes ahead of CHANGE 14's test, which the citizens keep.
  - RoamNoteAttacker: a player of its own team who hurts it (friendly fire is on in team play) does not become its attacker.
  - RoamWantsFight: it looks for a fight while hostile is not 0 (it is never 0 in the plugin's rule), or while it has an attacker.
  - RoamFightsArmed (true for it, and for a citizen in an insurgency): it fights with the weapon in its hands -- RoamThink does
    not ask for its fists, the TS fight code does not move it in to punch -- and it may reload, as an insurgent may.
  - RoamGoal: a goal inside its towns (RoamGoalIn): the 64 random tries take only waypoints inside the boxes of its bits, and
    when none is found that way every waypoint is looked through from a random start; a roamer that stands outside them
    therefore walks back. With towns 0, or no waypoint it may use inside them, any goal, as before. Nothing holds it inside:
    the path to a goal may cross another town or a portal.
A bot that is not listed is a citizen: CHANGE 8 and 14 are its rules, unchanged. Without the plugin both cvars read "", nobody
is listed, and nothing here changes how any bot plays.

Not touched: CHANGE 14's test for the citizens, the attacker's memory (RoamAttacker, defend_time), the walk, the pause, the
progress check and the unstick request, every other cvar.


===============================================================================
CHANGE 16: MONSTERS (rcbot-ts-monsters.patch)
===============================================================================

    EntityIsHostileMonster, EntityOrigin -- util.cpp, bot.h
    MonstersAbout, CBot::MonsterThink, CBot::IsEnemy, RoamWantsFight, RoamFightsArmed, SpawnInit, Think -- bot.cpp, bot.h
    the inputs of the TS weapon choice -- bot.cpp

The adventure plugin (msscript) puts monsters into a map: an adventure's own, and mutants on roleplay maps and in the other
game modes. They attack bots as they attack players. RCBot takes a monster for an enemy only in the mods it knows monsters of,
so a TS bot stood and was killed. The plugin knows which monster is hostile, so it says so and RCBot applies it:

    noise3 of the monster      "ms_hostile" while it lives and fights players. The field is the server's alone, no client gets
                               it. A shopkeeper, or a monster that is the players' friend, has no mark
    msscript_hostiles          how many are marked now; read twice a second, so that a server with none does no work

msscript_botfight 0 (the plugin's cvar) takes the marks away, and nothing here changes how any bot plays; nor does it without
the plugin, whose cvar then reads 0.

  - IsEnemy: a marked monster that lives, can be hurt and is drawn is an enemy. It comes ahead of the roamers' rules and of the
    teams, so it holds for every bot.
  - MonsterThink: a bot without an enemy that loses health to a marked monster, or to what one threw (the inflictor's owner),
    turns to it. Its eyes and IsEnemy do the rest.
  - RoamWantsFight: a roamer looks for a fight while any monster is marked.
  - RoamFightsArmed: a citizen that holds a gun uses it on a monster; one with a hand weapon or its fists fights with those.
  - EntityOrigin: a marked monster's is the middle of its box. Its own origin is at its feet, and a bot shot the floor.
  - The weapon choice divided by the enemy's maxspeed, which a monster does not have: 320 then.

Not touched: whom a bot takes for an enemy among players and turrets, the walk, every other mod.


===============================================================================
CHANGES 17 TO 19: LESS WORK IN ONE FRAME (rcbot-ts-load.patch)
===============================================================================

    CHANGE 17  Think -- bot.cpp; the profile of a new bot -- bot_commands.cpp
    CHANGE 18  RepFile, AddLoadRep, WriteToFile -- bot_rep.cpp
    CHANGE 19  CBotGlobals::LoadFaces -- globals.cpp, bot.h; the new bot's model -- bot_commands.cpp

  17. TS bots asked for their respawn all in the frame their wait ended. One respawn and what the plugins do with it
      cost the server 5 to 25 ms, so a wave was one long frame. After a respawn that worked the next bot waits 0.1 s.
      A bot that joins opens the profile it has drawn, not every profile of the list.
  18. A join read every bot's reputation file once for each player in the game. Each file is read once and kept; a
      reputation the file already has is not written.
  19. A player model that is not loaded with the map is read from the disk by every player's game, skin and all, in the
      frame somebody who wears it is first seen. Where no teams are played (mp_teamplay 0) 12 of the bots' models, drawn
      at random, are loaded at the map's start, and bots without a model of their own wear one of those. With teams the
      game or a plugin dresses the bots.


===============================================================================
CHANGE 20: BOTS THAT JOIN FINISHED, ORDERS AND THE LAW (rcbot-ts-roam-law.patch)
===============================================================================

    BotFunc_AddBot -- bot_commands.cpp
    RoamReadPairs, LawSpares, LawWants -- bot.cpp (CHANGE 8's settings, read once a second)
    CBot::RoamLivingClient, RoamTarget, RoamWalkUp, RoamSeek, RoamIsEnemy, RoamWantsFight, RoamThink, IsEnemy -- bot.cpp, bot.h

Joining. Every change of a player's name, model or team is told to every client. tsrp_roambots.sma (1.9) therefore settles what a bot is
before it asks for it, in three cvars that RCBot takes for the next bot it makes, and empties, while tsrp_roambots_active is on:

    tsrp_roambots_next_name    its name
    tsrp_roambots_next_face    its model
    tsrp_roambots_next_team    its team's name (the userinfo key "team", which TS reads when a player enters the game)

Empty, as without the plugin, RCBot names and dresses the bot itself.

Orders. Two cvars the plugin sets, "<bot>:<player>" edict indices with a space between:

    tsrp_roambots_targets      the bot fights this player, whatever team either is on, and goes to him: a shoved bot, or a patrol whose
                               order he walked away from. Off the list, he is let be
    tsrp_roambots_walkup       the bot walks up to this player and stands before him, without a fight: a patrol that takes a weapon

RoamSeek takes the waypoints to the player, and the last stretch straight when nothing is between them.

The law. Two cvars Apollo RP's ARP_H9Wanted sets, for every TS bot, roaming or not:

    arp_h9_wanted_for          "<player>:<teams>": the bots of those teams (bit 0 team 1, bit 1 team 2) attack him on sight
    arp_h9_wanted_spare        the players no bot attacks: they are in cuffs or in jail

LawSpares goes before everything, LawWants before the factions' rule (CHANGE 15) and the team test (CHANGE 1).

Not touched: the walk, the pause, the attacker's memory, the factions' hostility and towns. With the cvars empty or not there, nothing here
changes how any bot plays.


===============================================================================
CHANGE 21: FOLLOWING A PLAYER, AND HUNTERS (rcbot-ts-roam-follow.patch)
===============================================================================

    CBot::RoamLeader, RoamFollows, RoamStraightTo, RoamFollowOn, RoamHunts, RoamRuns -- bot.cpp, bot.h
    CBot::RoamLookForNewTasks, RoamSeek, RoamNoteAttacker, RoamIsEnemy, the roamers' walk -- bot.cpp

Following. A cvar tsrp_roambots.sma sets, "<bot>:<player>" edict indices with a space between:

    tsrp_roambots_follow       the bot goes with this player, and fights as it does on its own

It takes the waypoints to him, and goes straight when he is near and nothing is between them. Within 140 units of him it stands and looks
about, beyond 200 it goes on, beyond 260 it runs. A fight, a target (tsrp_roambots_targets) and an errand (tsrp_roambots_walkup) go first.

Hunters. A faction's bot that tsrp_roambots_factions makes hostile to no team and tsrp_roambots_targets sets on a player runs to him and
fights him, and whoever attacks it, a bot too. It leaves the others alone whom ARP_H9Wanted has its team attack on sight.

With tsrp_roambots_follow empty or not there, and no such bot, nothing here changes how any bot plays.


===============================================================================
CHANGE 22: THE SIDES OF A SIEGE (rcbot-ts-roam-sides.patch)
===============================================================================

    RoamSide -- bot.cpp
    CBot::RoamIsEnemy, RoamNoteAttacker, RoamGoalIn -- bot.cpp

All player-made factions of Apollo RP are on team 4, so the team field does not tell them apart. A cvar tsrp_roambots.sma sets,
"<client>:<side>" with a space between, does:

    tsrp_roambots_sides        the side of everybody on team 4: 5 to 30 a faction, 31 a side that is nobody's enemy

RoamSide gives a client's side: his team, or on team 4 his number from that cvar. A faction roamer (CHANGE 15) compares sides where it
compared teams, and the hostile bits of tsrp_roambots_factions are bit (side - 1). So two bots of one faction are friends, and two of
different factions fight when the plugin says so. Who is on team 4 and not listed yet is nobody's enemy. While the citizens fight for the
two sides of a siege the plugin lists them in tsrp_roambots_factions as well, and the rules of a faction roamer are theirs.

THE PLACES. While a siege lasts the plugin keeps the bots of both sides to the town in siege, with the towns of tsrp_roambots_factions
(CHANGE 15). To a bot in a siege it adds 256 (ROAM_SIEGE) to them: its goals may then be waypoints that "open later" too. Those stand behind
the police gates, which are shut in peace, and export-map's siegespots.mjs lays them. No other roamer is sent there. A path still leads to
one only while nothing shut is in between (bot_navigate.cpp, as before).

With tsrp_roambots_sides empty or not there, and no town bits of 256, nothing here changes how any bot plays.


===============================================================================
CHANGE 23: APOLLO RP'S SOLDIERS (rcbot-ts-soldiers.patch)
===============================================================================

    EntityIsSoldier, EntityOrigin -- util.cpp, bot.h
    SoldierFoesNow, SoldierShoots, CBot::SoldierIsEnemy, SoldierOwnSide, SoldierNoteAttacker, SoldierAttacker -- bot.cpp, bot.h
    CBot::MonsterThink, IsEnemy, RoamWantsFight, RoamFightsArmed, SpawnInit -- bot.cpp

The adventure plugin (msscript, guards.cpp) puts Apollo RP's soldiers into a roleplay map: guards at the posts of a town and hunters
sent after a wanted player. They shoot players and bots. Their race is no enemy of players, so they carry no ms_hostile mark (CHANGE 16),
and a bot stood while one shot it. A soldier is told by:

    noise1 of the monster      "ms_guard" (FL_MONSTER)
    team of the monster        its side: 1 the Middle Sea Republic, 2 the Insurrection, 3 the Proletarians, 100 and over a
                               player-made faction
    arp_h9_guard_foes          Apollo RP's cvar, "<side>:<edict index>,<edict index>;..." for each side: whom its soldiers
                               shoot; read once a second

A soldier is a bot's enemy:
  - when it hurt the bot in the last 30 seconds of this life (MonsterThink notes it, whatever msscript_hostiles is, and a bot not
    fighting yet turns to it): any bot, a citizen too, which fights no other soldier. RoamWantsFight is true for a roamer while it has one.
  - for a faction roamer (CHANGE 15), when the soldier's side 1 to 3 is among the sides the roamer is hostile to (tsrp_roambots_factions).
    A soldier of a player-made faction (100 and over), whose number among CHANGE 22's sides RCBot is not told (tsrp_roambots_sides gives
    the clients' sides, not the factions'), when arp_h9_guard_foes lists the roamer among the foes of the soldier's side.
  - never when it is of the bot's own side: a soldier of side 1 to 3 and a bot whose side (RoamSide, CHANGE 22) is the same; its blow
    makes no attacker either.
IsEnemy asks this ahead of the roamers' rules and the teams, after CHANGE 16's monsters. A soldier is fought as a monster is: aimed at the
middle of its box (EntityOrigin), which is its origin, as a player's is; a citizen with a gun in hand uses it (RoamFightsArmed).

Not touched: the ms_hostile monsters (MonsterThink still turns a bot to one only while msscript_hostiles is above 0 and the bot has no
enemy), the players, the turrets, the roamers' attackers. With no soldier on the map, nothing here changes how any bot plays.

Installed with the faction-ai branch (H9XASH's rcbot\dlls and ts\addons\rcbot\dlls), and then built again with CHANGE 24.


===============================================================================
CHANGE 24: A BOT GOES BACK FOR A DROPPED WEAPON (rcbot-ts-pickup.patch)
===============================================================================

    CBot::CanPickup -- bot.cpp

A weapon somebody let go of, or had knocked out of his hands by a disarm, lies as TS's WorldGun, taken with USE (reTS
dlls\ts_worldgun.cpp WaitTouch/Use). RCBot wanted only the map's ts_groundweapon, so a disarmed bot never went back for its gun. A
WorldGun is now a pickup while the bot holds nothing (its weaponmodel is empty: TS's holster after a disarm clears it) or holds a gun
with no round in it and none to load (OutOfAmmo). The pickup task already presses USE within 64 units (MOD_TS). Any dropped weapon in
the search counts, its own (usually the nearest) or another's; TS refuses one the bot cannot carry, and a fresh drop has a short use
cooldown. A bot with something in its hands fights with what it carries: GetBestWeaponId passes over empty weapons and reloads one whose
clip alone is empty, else its fists.

Built and installed 2026-12-09: rcbot_mm.dll MD5 ab4b65acb66203ee05d0765d87ec304d (the twenty patches).


===============================================================================
CHANGE 25: A JOINING BOT READS NOTHING FROM THE DISK, AND NOCLIP IS OUT OF PLAY (rcbot-ts-joinload.patch)
===============================================================================

    ReadBotProfile (dll.cpp), BotChatReply and SaveHALBrainForPersonality (megahal.cpp), CBot::IsEnemy (bot.cpp),
    CBotGlobals::WarmProfiles (globals.cpp), BotRepPreload (bot_rep.cpp)

Every bot that joined read its MegaHAL chat brain (botprofiles\<id>_hal.brn and the common_hal files) in the frame it joined,
and wrote it back when it left, even with bot chat off (config chatting 0, as H9's bot_config.ini ships). Measured on
h9_tsrp_hive with 12 bots: the profile and brain step took 4 to 97 ms of a bot's 8 to 125 ms join, the frame the server
and a listen server's game stood still. The brain is now read only while config chatting is on; with it off m_HAL stays
nullptr. BotChatReply answers only for a bot that has a brain, and SaveHALBrainForPersonality saves only a brain that was
read, so turning chatting on in a running game leaves the bots that joined without one silent instead of crashing, and
the bots that join after it read theirs as before.

The rest of a join's wait was the disk: the profile list (bot_profiles.ini), the bot's profile, its learned data and its
reputation file, cold, cost 10 to 40 ms each on a slow disk, up to 1.4 s at the map's first joins. CBotGlobals::WarmProfiles,
run as the map starts beside LoadFaces, reads every one of them once (profiles 1 to 256) and fills the reputation cache
AddLoadRep reads (BotRepPreload), so a bot that joins later opens only files the system holds in memory. Measured again on
h9_tsrp_hive with 12 bots: a join 7 to 87 ms, most under 25 (before: 30 to 150, with spikes to 1.4 s); the worst server frame
after the start 95 ms (before 133 to 175).

A player in noclip (MOVETYPE_NOCLIP) is nobody's enemy: IsEnemy says no before any other rule. reTS (CBasePlayer::TakeDamage)
and msscript (MSHost_OutOfPlay) treat him as out of play too: nothing hurts him and no monster or soldier targets him.


===============================================================================
CHANGE 26: XASH3D, WITHOUT CHANGING GOLDSRC (rcbot-xash.patch)
===============================================================================

    H9_IsXash, H9_WorldSpan, H9_WorldInit, H9_MeasureWaypoints and WaypointLoad (waypoint.cpp, waypoint.h),
    DispatchSpawn (dll.cpp), CBot's goal searches and m_fPrevWaypointDist (bot.cpp)

One rcbot_mm.dll serves both engines, as every H9 server binary does. It tells Xash3D by its host_ver cvar, which GoldSrc
has not (reTS's client.cpp and the TSX module tell it the same way), once, the first time it asks. On GoldSrc nothing below
changes: every reach stays the stock 4096.

On Xash a map may reach +/-32768 (engine-h9-bigworld). Upstream's limits were GoldSrc's:
  - A waypoint past +/-16384 across or +/-4096 up and down was dropped as it loaded ("origin outside map"). On Xash a
    waypoint anywhere within +/-32768 is kept; one past the buckets' reach goes into their edge bucket (bucketOf already
    held every index inside the table), so the nearest-waypoint search still finds it, a little slower there.
  - The goals (the objective, the end, a weapon, an important or a rescue waypoint) were looked for within 4096 units of
    the bot, and the progress to a waypoint was judged against 4096 as its first distance. On h9_mw_asteroid the two
    sides are about 10,000 apart, so a bot at its spawn found no goal on the other side. On Xash both use the span of the
    map's waypoints, the diagonal of the box they fill, measured as they load and never under 4096 (H9_WorldSpan). Xash
    sets the world's own bounds only after its entities spawn, too late for the waypoints, which load as worldspawn
    spawns; and the goals are waypoints, so their box is the reach that matters.

Two fixes for both engines, of upstream faults that no one would miss:
  - The waypoint file's header keeps 31 letters of the map's name, and a map with a longer name never loaded its
    waypoints (strcmp against the whole name). It is matched on those 31 letters now.
  - Autowaypointing from info_node traced to the points (0,0,-4096) and (0,0,4096), across the map wherever the node
    stood, for the floor and the ceiling. It traces straight down and up from the node now, 8192 units each way.

Not changed, and why: the waypoint and visibility files are as before (an old .rcw and .rcv2 load on both engines); the
buckets' table keeps its size (a third axis of 128 buckets would cost about 50 MB); MAX_WAYPOINTS stays 4096 (the
visibility table is 2 MiB at that, and no H9 map needs more). RCBot reads no BSP itself, so BSP2 maps need nothing.

Tested: the three programs of rcbot-patch\test (scenario, test_bot_briefcase 205 checks, test_bot_objective 80 checks,
0 failed), and the twenty-two patches applied in order give rcbot-patch\src file for file. Not yet seen in a game: bots on
h9_mw_asteroid crossing to the other side, and a waypoint below -4096.


===============================================================================
CHANGE 27: NO MECH MODELS FOR A BOT'S OWN PICK (rcbot-ts-models.patch)
===============================================================================

    CBotGlobals::LoadBotModels and CBotGlobals::H9_IsMechModel (globals.cpp, bot.h), BotFunc_AddBot's model (bot_commands.cpp)

Where no teams are played (mp_teamplay 0: deathmatch, an h9_dm_ map, a stock ts_ map) a joining bot wears a player model that RCBot
picks itself: one of the faces loaded with the map (CHANGE 19), drawn from every folder in ts\models\player that holds its own .mdl.
TS ships the Mech Warrior mode's three mech models there too (mech_bm_bot, mech_ins_bot, mech_msr_bot), so now and then a bot walked
as a mech in a plain deathmatch. The game library takes any model a player asks for in deathmatch, so nothing stopped it.

Now a folder whose name begins with mech_ (in any case) is left out of that list as it is read, so it is never a face and never a
bot's random model. A bot profile's own model (its model line) is not used when it is a mech's; that bot gets one of the faces
instead. The tsrp_roambots face (CHANGE 20) is the plugin's own pick and is used as it is (its lists hold no mech).

The modes that have mechs do not change. With teams (mp_teamplay 1, on every match mode map: Mech Warrior's h9_mw_ maps, Assault's
Mech class, Wave Survival's mutant mechs) RCBot gives a bot its team's name, not a model, and ts_matchmode puts the class model on
it, the mechs' included, as before. No cvar.

Tested: built (MetaMod Release, toolset v143); the twenty-three patches applied in order give rcbot-patch\src file for file. Not
yet seen in a game.


===============================================================================
CHANGE 28: NO BRIEFCASE IN A BOT'S WEAPON PICK (rcbot-ts-weaponpick.patch)
===============================================================================

    H9_TSBotWeapon (bot_weapons.h, new) and CBot::Think's weapon choice (bot.cpp)

A TS bot takes three weapons each life from its learned weapon choice: three values from 0 to 1 (tsweaps.rld). Stock RCBot
took each value times 35 as the weapon id itself and gave it with a ts_groundweapon of that id (UTIL_makeTSweapon), so every
id from 0 to 35 came up, 29 as often as any gun. 29 is not a gun: it is TS's briefcase (reTS TSW_FLAG, the "C4" of RCBot's
TSWeapon list), the flag of TS 3.0's capture game, and TS gives it the combat knife's models (v_knife, p_knife, w_knife) and
the briefcase's own walk (briefcase_idle). Seen in a game (2026-12-18, deathmatch on a stock ts_ map): a bot held what looked
like a combat knife and walked as the briefcase; where it died it left a "knife" (w_knife.mdl, a TSWorldGun of type 29), and
the player who walked over it got it by touch (TS picks type 29 up on touch, everything else with use), bare-handed so it went
to his hands: the weapon box said Briefcase and he walked as the briefcase. About one bot life in twelve carried one.

Now the value picks a place in H9_TSBotWeapon's table s_H9TSBotPick, which is TS's ids 0 to 35 in order, so the weapon a
learned value gave before is the weapon it gives now, except the briefcase's place (29), which gives the combat knife: the
models it wore and the slash it struck with (fire type 11 slashes as the knife does), so what the bots learned of it still
holds. A value outside 0 to 1 is held to the ends. The admin command "rcbot givetsweapon N" still gives exactly N.

tools\weapon_tables_check.py reads the table: 36 places, none the briefcase (TSW_FLAG from reTS's ts_weapon_info.h), 38 or
past TSW_COUNT, and it fails a UTIL_makeTSweapon call that makes an id of a learned value without H9_TSBotWeapon. The game
library is unchanged: a map's own ts_groundweapon of 29 (TS's) and the capture game's flag are as before.

Tested: weapon_tables_check passes on this source and fails on the source before (the three calls) and on a table that holds
29; built (MetaMod Release, toolset v143); the twenty-four patches applied in order give rcbot-patch\src file for file. Not
yet seen in a game.


===============================================================================
CHANGE 29: STRATEGY -- ZONES, BUILDINGS AND FRAMES (rcbot-ts-strategy.patch)
===============================================================================

    objplan::strategyDemands, strategyScale, roleValid, plan, MODE_STRATEGY, K_BUILDING, R_ATTACK, R_DEFEND, R_BUILD (bot_objective.h);
    STRATEGY over g_Obj, StratOn, StratBuildingHurt, StratBuildingIsEnemy, ObjFillBuildingWaypoints, ObjAddBuilding, ObjBuildingEdict,
    ObjAddRing, ObjRefresh, StratAttackTarget, CBot::ObjRunTask, CBot::IsEnemy, CBot::FindEnemy, the see-waypoint check in CBot::Think
    (bot.cpp)

Strategy (docs\STRATEGY.txt) publishes what the bots need on its own entities (docs\BOT_OBJECTIVES.txt 2.5 and 2.6): st_zones each zone
as Assault's ring, tsm_cap, with the sides that may move it now (iuser4, bit 1 side 1, bit 2 side 2) and its neutral defenders alive
inside it (fuser4); st_build every building, frame, barricade and command truck as an st_building (an MG Tower as a turret) with its
side in team, its kind in iuser1, its state in iuser2 (0 a frame, 1 finished, 2 being razed, 3 a wreck). All of it runs only while
the map is played as Strategy: tsm_enabled above 0 and tsm_pres_mode "strategy" (StratOn, read once a second). Every other mode, and
a map without the plugins, is as before: the zone fields keep their defaults there (mayTake 3, no defenders), and none of the new
rules asks anything before StratOn or MODE_STRATEGY.

THE ZONES (objective play, CHANGE 11's switch tsm_bot_objectives and the round's rings as before). tsm_pres_mode "strategy" reads the
tsm_cap rings as Assault's points (MODE_STRATEGY), with Strategy's rules in strategyDemands:
  - TAKE, RETAKE and HOLD as Assault's. A zone whose iuser4 lacks the bot's side (no link to it, or a base zone with a finished
    building of its side in it) is not taken: roleValid drops a TAKE there too.
  - A neutral zone whose defenders still live (fuser4 > 0; st_zones' iuser4 is 0 then, for both sides) is "cleared first": the
    defended zones nearest a zone the side holds (one, and one more for each step of the scale) get a CLEAR post of one more bot than
    its defenders, at least 3 (ST_CLEAR_LEAST) and at most the cap on one zone, and only while the side has that many bots free of the
    25 percent: a group or nobody. The bots stand in the ring and fight there; with the defenders dead the zone is a TAKE.
  - The neutral defenders (msscript soldiers of side 99) and the other side's soldiers are enemies on sight in Strategy, not only when
    they hurt the bot (CHANGE 23); the mutant defenders are ms_hostile monsters, enemies already (CHANGE 16).
  - THE SCALE (strategyScale): a side of n bots multiplies its counts by max(1, (n + 8) / 16): 1 up to 23 bots, 2 up to 39, 3 up to 55,
    4 for 56 to 71 (a server of 128 players, 64 a side). It multiplies what each zone asks for (TAKE 2 or 3, RETAKE 2 or 3, HOLD 1),
    the cap on one zone (4) and the bots that may change post in one plan (4). The 25 percent left free to fight and roam is kept.

THE BUILDINGS. The rows (ObjAddBuilding, read only while a ring is in play): a truck or a barracks of either side, a frame, and a finished
building whose health fell in the last 12 seconds (ST_HURT_FOR: st_build keeps no "under attack" mark on the entity, but a finished
building's health falls only by a hit, so rcbot watches it, StratBuildingHurt). Barricades are read last, so their frames never crowd
a barracks out of the 96 rows (OBJ_MAX_ROWS, 48 before). A building's waypoints are those 24 to 400 units from its box (12 kept).
  - ATTACK: the other side's command truck (3 bots), and the two of its barracks nearest a zone the side holds (2 each, a frame first:
    it takes half again of every hit). The bot walks to within 350 of the building's half width, faces it and shoots it.
  - DEFEND: a building of the side that is being hurt, at most two at once (2 bots, 3 for the truck), the truck first. The bots stay
    within 300 of it and fight what comes.
  - BUILD: a frame of the side (iuser2 0, drawn see-through): a couple of bots (ST_BUILDERS 2) on each of the frames that matter most
    (barracks, then refinery, MG Tower, the rest, barricades last), 2 frames at once and one more for each step of the scale. The bot
    walks to one of the three waypoints nearest the frame, then straight to within 44 units of its box, looks at the point of the box
    nearest its eye and holds +USE (pev->button IN_USE, held from think to think). st_build's gather_builders counts a player holding
    E with his eye's line within st_eng_range (96) of the frame as a builder, so no tool is needed: the Sapper's Torch (weapon 47) stays
    a weapon no bot uses. The post ends when the frame is finished (iuser2 1), razed or destroyed.
  - Shooting: IsEnemy takes the other side's st_building (a frame, finished or being razed; not a wreck, which st_build makes
    DAMAGE_NO) for an enemy, as CHANGE 7 takes its turret. FindEnemy shoots a building only when no player, monster or soldier is in
    sight (the nearest building), and an attacker at its post the building it was sent for when in clear sight. A barricade is an
    enemy only while it stands in the bot's way: a barricade is no brush, so the see-waypoint trace (ignore_monsters) passes through it;
    in Strategy a second trace (every 0.3 s) remembers the other side's or nobody's barricade within 96 units on the line to the next
    waypoint as CHANGE 6 remembers a breakable door, and the bot shoots it down. Bullets do a tenth to buildings (STRATEGY 5.3): the
    bots' grenades and the Mech's rockets do more.

Tested: rcbot-patch\test\test_bot_objective.cpp has 36 new checks for Strategy (116 checks, 0 failed), test_bot_briefcase 205 checks
0 failed, scenario runs; built (MetaMod Release, Win32, toolset v143, 523776 bytes); the twenty-four patches applied in order give
rcbot-patch\src file for file. Not yet seen in a game.

Not done, and for later:
  - FOG. h9_weather sends the weather to each client as its own message (kind, strength, a fog byte, flags); the client works the fog's
    reach out itself (reTS cl_dll\h9_weather_calc.h: a blend over seconds, a thicker sandstorm with F_STORMY on h9_st_ maps). For a
    bot not to see through a sandstorm rcbot would need that arithmetic, or simpler, h9_weather publishing the fog's end in units on a
    server cvar (h9_weather_sight, say: 0 for no limit), which BOT_VIEW_DISTANCE in UpdateVisibles would then be held to.
  - An "under attack" mark on the building itself (st_build's g_last_hit, say as fuser2, the time of the last hit) would replace the
    health watch. The links of a defended zone are not published (iuser4 is 0 while defenders live, whatever the links), so a
    defended zone is chosen by its nearness to the side's own; st_zones could publish the linked sides in another field.
  - The commander's orders (STRATEGY 14.4) and repair of damaged buildings with E are not played. (The orders are CHANGE 30's, and so
    are the links of a defended zone.)

===============================================================================
CHANGE 30: STRATEGY -- THE COMMANDER'S ORDERS (rcbot-ts-orders.patch)
===============================================================================

    objplan::Order, OrderKind, orderPlayable, orderFor, OrderShape, orderShape, orderMayChase, orderSeeksFight, Bot::commanded,
    Obj::links, botsInside, plan, strategyDemands (bot_objective.h); COMMANDED ORDERS over g_Cmd, CmdRefresh, CmdOf, CmdBuilding,
    CmdQuiet, CmdMayChase, ObjBot::bCmd, ObjPlanAll, ObjAddRing, StratAttackTarget, CBot::ObjPlay, CBot::ObjLookForNewTasks,
    CBot::ObjUpkeep, CBot::ObjRunTask, CBot::WantToFindEnemy, CBot::WantToFollowEnemy (bot.cpp)

Strategy's commander orders his side's AI (docs\STRATEGY.txt 14) through st_units.amxx, one order layer over msscript's soldiers and
the bots. For a bot it publishes the order on an entity of its own, one per commanded bot, as CHANGE 11's objectives are published
(docs\BOT_OBJECTIVES.txt 2.7):

    classname st_order
    iuser1    the bot's edict index
    iuser2    the order: 1 move, 2 attack-move, 3 attack, 4 capture, 5 defend, 6 hold, 7 follow (include\st_units.inc ST_ORDER_*;
              8 board, 9 unload and 10 build are M3's and never published until then, 11 release is no entity)
    iuser3    the target's edict index: the building of an attack, the player of a follow; 0 none
    iuser4    the order's serial: a new order has a new number, and the bot starts its walk again
    team      the side (the bot plays an order only of its own side, pev->team)
    origin    the point, on the floor: the mark, a zone's middle, the building's foot, where a holder stands
    fuser1    a zone's radius (capture, attack-move to a zone), 0 for a point
    fuser2    the leash: how far from the point a defender chases (st_ai_leash, 600), 0 the kind's own

rcbot reads them once a second, only while StratOn() (tsm_enabled on, tsm_pres_mode "strategy"); every other mode reads nothing.
A bot with an order plays it ahead of its own plan, whatever tsm_bot_objectives says, in a squad or not (the order takes it out of
the squad, STRATEGY 14.1), and the plan leaves it out (objplan::plan skips Bot::commanded: it is given no post, counts for nothing in
the side's free quarter and scale, and in a ring it counts as a player does). The order is a BOT_TASK_TS_OBJECTIVE like a post,
worked out each think from where the bot stands (ObjRunTask), with the walk, the paths and the fight of CHANGE 11:

    move         to the point (within 72 across the floor, 60 percent of a zone's radius); on its way it looks for no fight and
                 follows no enemy until hurt (1.5 s), as a carrier does
    attack-move  to the point or into the zone, fighting what it meets
    attack       to within its building's half width and 350 (ST_ATTACK_STANDOFF), facing it; FindEnemy takes it in clear sight
                 when nothing else is a target (StratAttackTarget gives the commanded building first)
    capture      into the zone, and stands there
    defend       to the point, and holds it: it follows an enemy it lost sight of no farther than the leash from the point
    hold         stands where the plugin says (where it stood), and follows no enemy: it fires at what is in range
    follow       within 300 of its player (STRATEGY 14.3: 150 to 300 behind), walking after him past 450
Every one fights back when hurt (a fight pre-empts the task and it resumes). An order is never given up: a bot that gets nowhere
walking straight asks for a path again instead of blocking the post. The plugin ends an order (done, released, lapsed after
st_order_timeout, the bot's death) by taking the entity away: the task sees no order, ends, and the next think plays the plan again.
A done move, attack-move or attack comes back as a hold at its point, a done capture as a defend of the zone, so a moved bot stays
moved.

THE LINKS OF A DEFENDED ZONE. st_zones publishes the sides the map's links join to a zone in the ring's vuser2 x (bit 1 side 1,
bit 2 side 2), defenders or not (commit fefbc8b8). strategyDemands now gives CLEAR posts only to a defended zone linked to the side,
the nearest the side's own first; one no link joins to the side is not cleared, since taking it would not be allowed after. Where no
ring publishes links (every vuser2 0: an st_zones before them) the nearest are cleared, as in CHANGE 29. Obj::links is 3 in every
other mode, so nothing changes there.

Log: "[RCBOT CMD] bot N (side S) takes order K (serial X) at x y z", the first 60 of a map.

Tested: rcbot-patch\test\test_bot_objective.cpp has 36 new checks for the orders and the links (152 checks, 0 failed),
test_bot_briefcase 205 checks 0 failed, the scenario runs; built (MetaMod Release, Win32, toolset v143, 528384 bytes, SHA256
62BEA191FF0044AF217C0468933EDF382DA7C242C88A1389C599D7DB588B850C) with no warning in the new code; the twenty-five patches applied in
order give rcbot-patch\src file for file, and rcbot-ts-orders.patch reverses cleanly. Not yet seen in a game.

Not done, and for later:
  - Board, unload and build (M3): the kinds are fixed (8, 9, 10) and st_units answers "not yet"; rcbot plays none of them.
  - The order queue (STRATEGY 14.3, st_order_queue): one order a bot.
  - A respawned bot reads no order of its last life only because st_units takes the entity away within half a second of the
    death; rcbot itself does not tie an order to a life.

===============================================================================
CHANGE 31: STRATEGY -- VEHICLE SEATS (rcbot-ts-vehicles.patch)
===============================================================================

    objplan::VT_*, SR_*, VTK_*, vehSeats, vehSeatRole, vehSeatFires, vehRange, vehTargetScore, vehMayFire, vehUseSecond, BK_FACTORY,
    BK_DEPOT, BK_LAST (bot_objective.h); StratIsVehicle, StratKindState, StratVehicleIsEnemy, StratBuildingIsEnemy, CmdBuilding,
    ObjAddBuilding, ObjBuildingEdict, the building scan of ObjRefresh, VehBot, VehSeatOf, CBot::VehThink, CBot::Think, CBot::FindEnemy,
    CBot::IsEnemy (bot.cpp); CBot::VehThink (bot.h)

Strategy's M3 second pass (docs\STRATEGY.txt 8.10.7, 14.3) makes st_units' BOARD and UNLOAD live. reTS's vehicles (h9_veh_tank,
h9_veh_apc, h9_veh_truck; iuser1 the type, iuser3 1 once a wreck, euser1..4 the players in seats 1..4) seat a player by hiding him,
making him not solid and noclip, holding him at the seat and becoming his owner. st_units walks a bot ordered to board to the vehicle
(published to rcbot as a move order to it, CHANGE 30) and seats it (st_vehicle_board) in the seat include\st_factory.inc's St_AiSeat
picks: a passenger's, then the gunner's, then the tank commander's gun; never the driver's in this pass.

A SEATED BOT (CBot::VehThink, while StratOn: pev->owner a vehicle, the bot EF_NODRAW) does nothing else of its think: it walks
nowhere, presses no use key (the vehicle reads use as getting out) and no jump, and keeps no enemy of its own.
  - A PASSENGER rides.
  - A GUNNER (the gunner's seat, or the tank's commander with his pintle MG) looks every 0.25 s for the best enemy it sees from its
    seat within its reach (the tank's gunner 6000, an MG 3500): the players and soldiers IsEnemy takes (a player hidden in a vehicle is
    noclip and nobody's enemy, CHANGE 25: his vehicle is), the other side's standing vehicles and its buildings and MG Towers (no
    barricade), scored by objplan::vehTargetScore (the tank's cannon before all for vehicles and buildings, an MG for infantry). It
    looks at it (pev->v_angle and pev->angles, which RunPlayerMove hands the engine as the view) and, once it has aimed at the same one
    for VEH_SETTLE (0.8 s: the turret follows the view at its own rate), holds attack, and the tank's gunner attack2 (the coaxial MG) at
    infantry. The vehicle lays the turret where it looks and fires the seat's guns.
  - Nothing drives: a bot is never given the driver's seat (driving would be waypoint following with the vehicle's own handling; a
    later pass).

THE TRUCK AND THE VEHICLES AS TARGETS. The command truck is reTS's h9_veh_truck from this pass (st_build). StratKindState reads it as a
building of kind 1 (BK_TRUCK), finished or (iuser3) a wreck, so the ATTACK and DEFEND posts of CHANGE 29 and an attack order of CHANGE
29 (CmdBuilding) go for it as before; the scan of ObjRefresh reads h9_veh_truck beside st_building. IsEnemy takes the other side's
standing vehicle for an enemy, and FindEnemy shoots it, as a building, only when nobody else is in sight (bullets do a tenth to it).
BK_LAST is 14: the Vehicle Factory (13) and the Repair Depot (14) are built, defended and attacked as the other buildings.

Every other mode sees none of it: VehThink runs only while StratOn(), and the vehicle classes exist only on Strategy's maps.

Tested: rcbot-patch\test\test_bot_objective.cpp has 24 new checks for the seats, the targets and the factory as a frame (176 checks,
0 failed); built (MetaMod Release, Win32, toolset v143, 531456 bytes, SHA256
AAD023390C13DA3917E6D5D39035F79A35FD2165EE94795C89880F603E34D40D) with no warning in the new code, under the heavy-job lock at
below-normal priority; rcbot-ts-vehicles.patch applies to the twenty-five patches' source (rcbot-patch\src before it) and reverses
cleanly from the result. Not yet seen in a game.

Not done, and for later:
  - Driving: a bot in the driver's seat (follow waypoints to an ordered point with the vehicle's handling).
  - msscript's soldiers in seats (they are not players: msscript needs an order that parks and hides the body).
  - A gunner leads no moving target and knows nothing of the turret's limits (an elevation it cannot reach just misses).

After the merge of origin/main (2026-12-18): CHANGES 29 to 31 were the strategy-mode branch's CHANGES 28 to 30, made before main's
CHANGE 28 (rcbot-ts-weaponpick.patch). They now come after it: their three patches are rebased onto the twenty-four patches'
source, the CHANGE numbers in their comments moved up by one, and nothing else in them changed. The twenty-seven applied in order
to a fresh v1.51b13 give rcbot-patch\src file for file, and the four last reverse cleanly from the result. Tested:
test_bot_objective 176 checks and test_bot_briefcase 205 checks, 0 failed; weapon_tables_check passes; built (MetaMod Release,
Win32, toolset v143, 531456 bytes, SHA256 4EE59EF67BD26DD891DBB9CFA0D6D9926940008800D2C713A54D021EB1077FFC) under the heavy-job
lock at below-normal priority. Not yet seen in a game.

===============================================================================
CHANGE 32: STRATEGY -- AI DRIVERS (rcbot-ts-drive.patch)
===============================================================================

    objplan::vehRoleNow (bot_objective.h); CBot::VehThink (bot.cpp)

Strategy's AI drivers (docs\STRATEGY.txt 8.10.10): st_units.amxx seats a bot at the wheel of a vehicle (the commander's Drive order,
14.3's 12) and reTS drives it: the pilot of mp.dll change 95 (dlls\h9_vehicle_drive.h) follows a way over the map's drive net to the
commander's point through the same step a human driver's commands take, and while it drives a bot's own commands step nothing.
So the bot at the wheel stays the seated bot of CHANGE 31 -- it walks nowhere, presses no use key and no jump -- and nothing of the
driving is in rcbot. What changes is its role: objplan::vehRoleNow(type, seat, gunner seat taken) is the seat's role NOW, and the
tank's driver with the gunner's seat empty is SR_GUNNER (8.1: the driver lays the turret and fires the main gun then; reTS's
TurretSeat gives him the turret). It then looks for, aims at and fires on the best enemy it sees exactly as a gunner does, cannon
range and all, while the pilot drives. Every other driver fires nothing.
The buggy (type 4) and the artillery piece (5) of M3's third pass are seats of the plan too (objplan::vehSeats 2 each): the
buggy's seat 2 is a gunner with an MG (VEH_MG_RANGE); the artillery's seat 2 is SR_ARTY, which aims at nothing it sees: it holds attack
while objplan::vehArtyFires says so -- the piece deployed (pev vuser2.y bit 8, not 4 deploying or 16 packing up) with a mark of the
side to fire on (vuser2.z) -- and reTS fires on the mark whenever the gun is laid and loaded, as for a human gunner.

Tested: rcbot-patch\test\test_bot_objective.cpp has 10 new checks (186 checks, 0 failed); test_bot_briefcase 205 checks, 0 failed;
built (MetaMod Release, Win32, toolset v143, 531968 bytes, SHA256 D846CC2BCE5FEAC5AE7620174984CF3112A50E6DEE4CBE5ECFC49F7BFDE68E60)
under the heavy-job lock at below-normal priority: rcbot-upstream with rcbot-patch\src laid over its dlls\. rcbot-ts-drive.patch
applies to the twenty-seven patches' source and reverses cleanly from rcbot-patch\src.

===============================================================================
CHANGE 33: FRIENDLY VEHICLES (rcbot-ts-friendly.patch)
===============================================================================

    objplan::vehIsEnemy (bot_objective.h); CBot::IsEnemy, StratVehicleIsEnemy (bot.cpp)

The owner's playtest: "My same team rcbots tend to attack my own vehicles when right up against it. Is that damage negated?"
What a bot TARGETS was already right on a Strategy match: CHANGE 31's StratVehicleIsEnemy takes only the other side's standing
vehicles (pev team its side), and CHANGE 29's StratBuildingIsEnemy only the other side's buildings and frames. The damage the owner
saw was the hull in the way: a bot pressed against its own side's vehicle fires at an enemy just past it (TS's bullets leave the eye,
the hull's corner takes them), kicks, or a grenade's splash; reTS counted every hit from no player (an msscript soldier, an AI
gunner's shell or MG) whatever its side. That is mp.dll change 97's: a vehicle's own side's fire, from whoever or whatever of the
side, does nothing to it while mp_friendlyfire is 0 (the default), and an AI gunner's shot does nothing to its side's men.
Here the rule is made one tested function, objplan::vehIsEnemy(my side, its side, wreck, takes damage), and out of a Strategy match
(StratOn) a vehicle or an st_building is nobody's enemy outright: before, one there fell through to the breakable rules below it.
Tested: rcbot-patch\test\test_bot_objective.cpp has 4 new checks (190 checks, 0 failed: own side's never, nobody's never, a bot of
no side never, a wreck or one taking no damage never); test_bot_briefcase 205 checks, 0 failed; built (MetaMod Release, Win32,
toolset v143, 531968 bytes, SHA256 61593C6E05258FAE9ED0111CE4C8E52346128614A476614891B53EB5D59A0174) under the heavy-job lock: rcbot-upstream with rcbot-patch\src laid over its dlls\.
rcbot-ts-friendly.patch applies to the twenty-eight patches' source and reverses cleanly from rcbot-patch\src.

===============================================================================
CHANGE 34: STRATEGY -- WHAT KEEPS A SIDE OUT OF A ZONE, AND THE MAST (rcbot-ts-blockers.patch)
===============================================================================

    Obj::zblock, ST_BLOCKERS_ATTACKED, strategyDemands, BK_LAST (bot_objective.h); ObjAddBuilding, StratBuildingIsEnemy (bot.cpp)

A side moves no zone while finished enemy buildings stand in it (docs\STRATEGY.txt 12.2); st_zones marks each such building's iuser4
with the sides it keeps out. A bot without an order attacks up to 3 of them, the nearest to its side's zones first, barricades too.
BK_LAST is 20 (was 14), so the Radar Mast (kind 15) is a target. Tested: test_bot_objective 193 checks, 0 failed; built (MetaMod
Release, Win32, toolset v143, 536576 bytes, SHA256 39323F7B44FA3A86984922C6CF9B8683688344B8FF3560C9767B6D4C406428A7).
Not seen in a game yet.

===============================================================================
CHANGE 35: HAZE HIDES FROM THE BOTS TOO (rcbot-ts-haze.patch)
===============================================================================

    haze:: (bot_haze.h, new); HazeSight, CBot::InHaze, CBot::FVisible, CBot::GetAimVector, the normal attack in CBot::Think (bot.cpp)

h9_ai_sight (src\h9_weather.sma, once a second) is how far a player can make out a man right now through haze, weather and view distance, in
units; 0 or no such cvar: no limit, as before. Nothing beyond it is visible to a bot: no enemy is found there, and the one it has is lost, also
where stock rcbot counts an enemy as seen while the place it last saw him is (it then goes to that place). From 60 percent of the distance on
the aim's error grows up to twice, and the first shot at a new enemy waits up to 0.6 s. On every map and in every mode. Bots look
BOT_VIEW_DISTANCE (2048) far at most, so clear air changes nothing.
On a Strategy map a ground vehicle's smoke (st_smoke; bit 32 of the h9_veh_*'s vuser2.y while it lasts) hides in the same way whatever stands
within 210 units of it or behind it (haze::throughCloud, SmokeBetween).
Tested: rcbot-patch\test\test_bot_haze.cpp 16 checks, 0 failed; built (MetaMod Release, Win32, toolset v143). Seen on
h9_st_rustwater 2026-12-22: in a storm (limit 1792) bots fired up to 1700 units and not at 1850 or 2000 (but for one shot the moment it was put there). The smoke is not seen in a game yet.

===============================================================================
CHANGE 36: UNDER ORDERS, OFF THE WAYPOINTS (rcbot-ts-offway.patch)
===============================================================================

    OffCount, OffLog, OffStepsSafe, CBot::ObjectiveTask (bot.cpp)

A path starts at a waypoint in sight within REACHABLE_RANGE of the bot. A bot with a Strategy order (st_order) that is farther from all of
them got no path and stood there, order after order. It now walks straight: to its mark when that is within 900 units, else to the nearest
waypoint (up to 3000), and to the other of the two when it gets nowhere. It looks 144 units ahead for a drop, water, slime or lava and
turns up to 105 degrees round it, or stops. Bots without an order, and every other mode, are as before.
The log counts it once a minute ("[RCBOT OFF] walks off the waypoints").
Seen in a match of two AI commanders on h9_st_rustwater, 2026-12-22, 40 bots, 41 minutes: 2390 walks begun, 2166 came to a waypoint, 205 to
the mark, 155 times a bot got nowhere and tried the other place. No drop was met there.

===============================================================================
CHANGE 37: THE CLASS'S KIT AND NO OTHER GUN (rcbot-ts-offway.patch)
===============================================================================

    rcbot_kit_only (dll.cpp); the spawn's own guns, the buying and the picking up of guns in CBot::Think (bot.cpp)

rcbot makes every bot three guns of its own choice at each spawn. While the new cvar rcbot_kit_only is 1 it makes and buys none, and a bot
picks a gun up only when it has nothing to shoot with. Default 0: as before. st_bots.amxx sets it to 1 on Strategy's maps, where the class
gives the guns, and back to 0 when the map ends.
Seen in the same match: no bot with a gun that was not its class's.

===============================================================================
CHANGE 41: NO WAYPOINT BEHIND A WALL (rcbot-ts-offwall.patch)
===============================================================================

    OffWalled, OffCount::nWalled, CBot::ObjectiveTask (bot.cpp)

A bot under orders that walks off the waypoints (CHANGE 36) took the nearest waypoint within 3000 units, also one behind a wall, and pushed
into that wall: at the wall of h9_st_rustwater's north base bots let 12 orders go in one test. A waypoint with something steep within the
first 200 units of the straight way to it is now left out; with none left the bot walks straight to its mark. The log's line says how often.
Seen on h9_st_rustwater, 2026-12-22, 40 bots on a dedicated server: in 4 minutes under test orders no bot hung at that wall; in a 10 minute
match of two AI commanders 2 of 433 walks got nowhere (three matches of 11 minutes without it: 116 of 1756; the AI plugins were older there).

===============================================================================
CHANGE 38: STRATEGY -- ROCKETS FOR MEN ON FOOT (rcbot-ts-gadgets.patch)
===============================================================================

    mech::infantry (bot_mech.h); CBot::RocketMan, RocketReady, MechThink, MechFire, FindEnemy (bot.cpp); rcbot_st_rockets (dll.cpp)

While rcbot_st_rockets is 1 a bot on foot with the rocket launcher uses it on a Strategy map against the other side's vehicles and
buildings, never against men, from 320 to 2400 units, with nobody of its side in the line. st_antiveh gives bots the launcher only then.
Default 0: not tried in a game.

===============================================================================
CHANGE 39: STRATEGY -- THE FRAG GRENADE (rcbot-ts-gadgets.patch)
===============================================================================

    frag:: (bot_frag.h, new); CBot::FragThink, FragWatch, FragCaught (bot.cpp); rcbot_st_frags (dll.cpp)

While rcbot_st_frags is 1 a bot on a Strategy map throws the M61 of its kit with the game's quick throw ("ms_ability grenade"), at two men or
more who stand or walk, or at one who has just gone behind something, 300 to 900 units off, with nobody of its side near the place. It works
out the whole flight, its own running and the hops on the floor included, and takes the throw that goes off nearest to the place, within 120
units; only where a wall stands between it and the blast or from 550 units on. Then it runs for cover.
A first version without the running and the hops was tried on h9_st_rustwater, 2026-12-22 (40 bots, 11 minutes): 31 thrown, they burst 752
units from the place on average, 6 kills, one bot killed by its own. The aim above replaces it and has not been tried in a game. Default 0.
Tested: rcbot-patch\test\test_bot_frag.cpp 1803 checks, 0 failed (the flight at most 62 units from the engine's own steps).

===============================================================================
CHANGE 40: STRATEGY -- THE ARTILLERY'S GUNNER FIRES AT A CHOSEN MARK (rcbot-ts-gadgets.patch)
===============================================================================

    vehArtyFires (bot_objective.h); the seats' part of CBot::Think (bot.cpp)

While st_designator and st_designator_bots are 1 (st_designator.amxx) a bot at the artillery's gun fires only while that plugin has chosen a mark
for it. Otherwise it fires as before, as soon as its side has any mark. Tested: test_bot_objective 195 checks, 0 failed. Not tried in a game.

===============================================================================
CHANGE 42: STRATEGY -- WAYPOINTS SOMETHING STANDS ON (rcbot-ts-gadgets.patch)
===============================================================================

    WptUnder, WptsUnder, ObjNow (bot.cpp); rcbot_st_wptfree (dll.cpp)

A building put up on a waypoint, or a vehicle parked on it, is solid, and a bot sent there walks into it for good. While rcbot_st_wptfree is 1 such
a waypoint has rcbot's flag "unreachable", looked at every 5 seconds, until the way is free again. Do not save a map's waypoints
meanwhile: the flag would go into the file. The log says how many ("[RCBOT WPT]"). Default 0: not tried in a game.

===============================================================================
CHANGE 43: STRATEGY -- THE GUNS OF THE FLYING MACHINES (rcbot-ts-air.patch)
===============================================================================

    air:: (bot_air.h, new); CBot::AirGunThink, VehThink, WptsUnder (bot.cpp); rcbot_st_air (dll.cpp)

A bot in a seat of the Helicopter (h9_veh_heli, type 6) or the Gunship (h9_veh_gunship, 8) fires that seat's gun: a door gun, the chin gun, or
as the Gunship's pilot the rocket pods. It takes only what the gun can reach from where the machine hangs (52 or 60 degrees to each side, 45
down, 20 up in the doors; the chin gun 90, 50 and 5; the pods 10, 25 and 12), what it sees itself (haze and smoke hide) and what is worth the
rounds: a door gun men, buggies and Helicopters, the chin gun armour and buildings too while more than half its load is left, the pods
vehicles, buildings and three men or more. It leads by its own machine's movement and the target's, and presses attack when the gun, whose
aim the vehicle publishes in its controllers, points there, with nobody of its side in the line and, for the pods, within 340 units of the target.
It presses no key of flying (reTS's pilot flies, as it drives) and no use key, so it leaves no seat by itself. A flying machine that stands is
a parked one for CHANGE 42. rcbot_st_air 0: bots there only ride. Default 1.
Tested: rcbot-patch\test\test_bot_air.cpp against reTS's own tables and sums, 20812 checks, 0 failed. Not tried in a game.

===============================================================================
CHANGE 44: NO BOT JOINS WHILE A MAP LOADS (rcbot-ts-mapgate.patch)
===============================================================================

    CBotMapGate (bot_mapgate.h, new); RCBot_ServerCommand (bot_commands.cpp); DispatchSpawn, ServerActivate, ServerDeactivate, StartFrame (dll.cpp)

The game's worldspawn deletes the old map's game rules, and InstallGameRules runs the engine's whole command buffer (exec game.cfg and
SERVER_EXECUTE) before it makes the new ones. An "rcbot addbot" that a plugin of the old map had queued ran right there: the game's
ClientConnect called into the deleted rules and the server crashed with a call to address 0 (a 1.74 test server, once, on changelevel;
found from the four return addresses). Now the command is kept while no map runs, up to 32 of them, and carried out one a frame after
ServerActivate. The game's own half, setting g_pGameRules to null after the delete, is not in this patch.
Tested: rcbot-patch\test\test_bot_mapgate.cpp, 110 checks, 0 failed. Not tried in a game.

===============================================================================
CHANGE 45: A BOT KEEPS ITS OWN GUN (rcbot-ts-hand.patch)
===============================================================================

    hand:: (bot_hand.h, new); CBot::HandRead, HandThink, the task BOT_TASK_DROP_WEAPON (bot.cpp); WStatus, ResetHUD, H9Reserve (bot_client.cpp)

A bot threw loaded guns away. TS's "drop" throws the gun in the hand, and the bot sent it on what it believed:
  - any weapon that left its arsenal (a thrown grenade, a foreign gun that a plugin takes off after a spawn) made it believe it held nothing, and
    that belief counted as an empty gun; until the next message it also fought with its hands while it held a rifle;
  - a message with no rounds (bare hands at a spawn) queued a "drop" that ran when the kit had already been given.
And the game sends no message for the last round fired, so a bot never learned that the gun in its hand was empty.
Now the hand is read from the game itself five times a second (UpdateClientData: the weapon, its clip, its spare rounds, loading or not), and only
that decides. Without rcbot_kit_only an empty gun is dropped as before, a loaded one never. With it nothing of the kit is thrown away: another gun
of the kit comes out, then a blade, then the hands, and the first one again when rounds were given back and no enemy is in sight (H9Reserve,
Strategy's maps). With bare hands and a gun on him (one knocked away) that gun comes out after 6 s, or 1 s with an enemy in sight. Tools, blades,
grenades and rocket launchers in the hand are let be, and a Mech. A gun knocked out of the hands by a blow is still lost: that is play.
Tested: rcbot-patch\test\test_bot_hand.cpp, 834 checks, 0 failed. Not tried in a game.

===============================================================================
CHANGE 46: STRATEGY -- GUNNERS LEAD, AND HOLD FIRE FOR THEIR OWN (rcbot-ts-gunners.patch)
===============================================================================

    ground:: (bot_ground.h, new); CBot::GroundGunThink, VehThink (bot.cpp); air::lookFor (bot_air.h); rcbot_st_gunners (dll.cpp)

A bot at the gun of a tank, APC, truck or buggy, or at the tank commander's own gun, looked at the middle of its target and held fire down 0.8 s
later: shells went behind anything that moved, its own men in the line were fired on, and it fired whether the turret had come round or not.
Now it works out where its gun has to point: a shell as far ahead as it flies and as high as it falls, with the tank's own movement in it, a
round one frame ahead. It fires when the gun, whose angles the vehicle publishes, points there (a shell only once the turret has been steady
for 0.16 s), when the first thing in the line is not of its own side nor a wall, and, with mp_friendlyfire on, no shell where it would burst
within 200 units of its own men. A target that the gun cannot be tipped to, or that haze or smoke hides, is no target. At men the tank's gunner
lays for the coaxial gun while the cannon loads. rcbot_st_gunners 0: as before. Default 1.
A designed tank with another cannon (grenades, missiles) is led as if it had the tank's own: the vehicle does not publish its gun.
Tested: rcbot-patch\test\test_bot_ground.cpp against reTS's own tables and sums, 19252 checks, 0 failed. Not tried in a game.

===============================================================================
CHANGE 47: STRATEGY -- THE GUNNER KNOWS WHAT GUN HE HAS (rcbot-ts-designs.patch)
===============================================================================

    ground::Fit, Shot, fitOf, next, leadShell (bot_ground.h); CBot::VehThink, GroundGunThink (bot.cpp)

CHANGE 46 aimed every designed vehicle as if it had the type's own guns: a grenade launcher on an APC was fired as an MG, a missile led like a
shell. mp.dll now publishes what is in a design's slots (pev weapons, reTS MountsPacked; an older one leaves 0 there: the type's own guns, as
before), and each gun is aimed as it flies: grenades 1600 units a second in a high arc, and only as far as they go (about 2200 units from a tank,
3500 from an APC); the light cannon as the cannon; rockets 2400 to 3000; a missile is aimed at the target itself and the gun kept on it until it
lands, because it flies to where the gun points. The first and the second gun can each be the one that fires shells.
Mended with it: the cannon was reckoned to load in 3 s, but h9_veh_tank_reload is 5.5: the gunner now reads it and uses the coaxial gun at men for
the whole time between. A gun without ammunition is left for the other one, and with none left he picks no target.
Under rcbot_st_gunners (1), no new cvar. Not changed: the Gunship's pods and guns (CHANGE 43) are still aimed as its own.
Tested: rcbot-patch\test\test_bot_ground.cpp against reTS's own tables, all 2916 ways to fill the slots, 36589 checks, 0 failed. Not tried in a game.

===============================================================================
CHANGE 48: STRATEGY -- THE BOTS COUNT THE SIDES (rcbot-ts-sides.patch)
===============================================================================

    objplan::g_sides, setSides, isSide, isFoe, sideBit, sideBits, foesIn, holdOf (bot_objective.h); StratOn, ObjAddRing, StratBuildingIsEnemy,
    CBot::SoldierOwnSide, CBot::IsEnemy, the hand grenades' side lists (bot.cpp)

Preparation for Strategy with three and four sides. The bots' code asked "is it 1 or 2" and took the enemy to be 3 minus one's own side. It now
asks isSide and isFoe over g_sides, which is 2: with two sides every answer is the same as before, and nothing changes in a game.
g_sides becomes 3 or 4 only in Strategy and only when the cvar st_sides_play says so. No plugin makes that cvar yet, and st_zones does not
publish sides 3 and 4 yet (the fields are in docs\BOT_OBJECTIVES.txt 2.5.1); without it the number is 2. With more than two sides a side attacks
the command truck nearest its own zones, not all of them at once; the rest follows from the same rules over all enemies.
Two sides only, as before: TS's own briefcase game (CHANGE 12), Assault, Uplink and Capture the Flag.
Tested: this header against CHANGE 47's over random two-side cases (199505 plans for 4.1 million bots, 47 million single questions): none
differs. rcbot-patch\test\test_bot_objective.cpp has cases for three and four sides, 327 checks, 0 failed. Not tried in a game.

===============================================================================
CHANGE 49: STRATEGY -- NO ROCKET NEAR ONE'S OWN PEOPLE (rcbot-ts-rocketfriends.patch)
===============================================================================

    CBot::RocketFriendsNear, CBot::MechAimedAt (bot.cpp)

A bot on foot with the rocket launcher (CHANGE 38) held his fire for a teammate in the line, but for one near the blast only with friendly fire
on, and never for the AI soldiers of his side. Now he does not fire while a player or an AI soldier of his side is alive within 1.1 times the
rocket's radius of where it would burst, friendly fire or not, as the tanks and the artillery do. He looks again at every thought and fires
when they are gone. The Mech's rockets are as before.
Compiled only: no rule test covers it and it was not tried in a game. rcbot_st_rockets is still 0 by default.

===============================================================================
CHANGE 50: STRATEGY -- ROCKETS FOR MEN ON FOOT, ON BY DEFAULT (rcbot-ts-rocketson.patch)
===============================================================================

    rcbot_st_rockets (dll.cpp)

rcbot_st_rockets (CHANGE 38 and 49) is 1 by default since 22 December 2026; 0 turns it off. Nothing else changed.
A bot has a launcher only while st_antiveh gives it one, st_rocket_light 1. Not tried in a game.

===============================================================================
CHANGE 51: STRATEGY -- SUPPRESSING FIRE AND LOW COVER (rcbot-ts-cover.patch)
===============================================================================

    cover:: (bot_cover.h, new); CBot::CoverThink, CoverMove, CoverClear (bot.cpp); rcbot_st_suppress, rcbot_st_cover (dll.cpp)

On Strategy's maps, bots on foot. Roamers, a Mech and other modes are as before.
SUPPRESSING FIRE (rcbot_st_suppress 1): the enemy a bot fought goes out of its sight, 300 to 2000 units off. From 0.3 to 4 seconds after that it
may fire bursts for 2.6 seconds at the place where it last saw him; it never knows more than that place. Only with somebody of its side within
1200 units of it or of the place, at most two of a side at one place, with nobody of its side in the line, nothing but his cover in the way, no
haze or smoke between, and with 40 rounds left at least. It walks on meanwhile; with the M60 or the MG42 it kneels and stays. Then 5 seconds' pause.
LOW COVER (rcbot_st_cover 1): something low (sandbags, a wreck, a wall to the chest) stands within 110 units of a bot, between it and the enemy it
sees, and he is farther than 350: it stays up to 7 seconds, up for 2 to fire, down for 1.1, at once when it is hit, and 2 to load. When nobody shows it goes on.
Then its order has the say for 9 seconds. It looks for no cover: it uses what it comes by.
Its aim at an enemy in sight is not changed. The AI soldiers (msscript) are not: they kneel and suppress no more than before.
Cost: five looks a second for a bot with an enemy in sight or just lost, one trace each and one more while it fires; the smoke and those near are
looked at only when all else says yes. Counted, not measured.
Tested: rcbot-patch\test\test_bot_cover.cpp, 604 checks, 0 failed (built as a library and called from python: no program is started).
Not tried in a game. 0 each: as before.

===============================================================================
CHANGE 52: STRATEGY -- LOOKING COSTS LESS (rcbot-ts-sight.patch)
===============================================================================

    sight:: (bot_sight.h, new); SightRay, CBot::FVisibleAgain, FVisible, UpdateVisibles (bot.cpp); rcbot_st_sight (dll.cpp)

At a base with 38 standing bots on h9_st_rustwater RCBot took 10 of a frame's 82 ms, 7.3 of them for 161 looks (CBot::FVisible), one or two traces
each against everything and everybody between (measured 2026-12-22). While rcbot_st_sight is 1, on Strategy's maps only:
1. A trace against the world alone goes first. Where the world is in the way before the thing's own box begins, no other obstacle can change the
answer, and the dear trace is spared. The answer is the same.
2. A bot that has not moved 8 units keeps for 3 to 5 seconds what it saw of a thing, or of a man of its own side, that has not moved either. Never of
its enemy, of anybody of another side, or of an animal or soldier that may be one: those are looked at every time, so nobody is noticed later. What is
new for that time: somebody who steps between a standing bot and a building does not hide the building.
Tested: rcbot-patch\test\test_bot_sight.cpp, 3709 checks, 0 failed (built as a library and called from python: no program is started).
Not tried in a game when it was written. 0: as before.

===============================================================================
CHANGE 53: STRATEGY -- A SIDE THAT IS OUT IS LEFT ALONE (rcbot-ts-out.patch)
===============================================================================

    objplan::g_out, setOut, isOut, roleValid, strategyDemands (bot_objective.h); StratOn (bot.cpp)

With three or four sides a side with nobody on it is out: ts_strategy does not count it for the win. The bots without an order went for its command
truck and barracks all the same when those were the nearest. Now they go for those of the sides that still have people. What of an empty side's keeps
a zone shut is still cleared, and its zones are taken as before. Who is there is counted once a second. With two sides nothing changes.
Not known here: a side out of tickets with nobody alive (st_respawn_mode tickets); the AI commander knows it (st_ai_foes).
The zone fields of 2.5.1 of docs\BOT_OBJECTIVES.txt are written by st_zones since cad976c2; CHANGE 48 reads them as they are.
Tested: rcbot-patch\test\test_bot_objective.cpp, 332 checks, 0 failed (built as a library and called from python: no program is started); bot.cpp
compiles. The rcbot_mm.dll is not built with it yet. Not tried in a game.

===============================================================================
CHANGE 54: STRATEGY -- A MAN IS A BOX FIRST (rcbot-ts-boxes.patch)
===============================================================================

    sight::SIMPLE_BOX, byBoxes (bot_sight.h); SightRay (bot.cpp)

A look at something was a trace that works out all the bones of every man whose box the line passes, 38 bots and the soldiers beside them. The engine
keeps the bones of about six men at a time, so at a full base nearly every one was worked out anew: 6.25 ms a frame in 134 looks. While
rcbot_st_sight is 1, on Strategy's maps only, the line is tried against plain boxes first (the engine's FTRACE_SIMPLEBOX). Nothing met, or the thing
itself met first: it is seen. A wall first: it is not. Only where the box of somebody else is met first is the old trace made, and its answer stands.
What can differ: an arm or a gun that sticks out of a man's own box no longer hides what is behind it.
Tested: rcbot-patch\test\test_bot_sight.cpp, 3720 checks, 0 failed (built as a library and called from python: no program is started).
Not tried in a game when it was written. rcbot_st_sight 0: as before.

===============================================================================
CHANGE 55: LONG MODEL NAMES (rcbot-ts-longnames.patch)
===============================================================================

    CBot::IsEnemy (bot.cpp); UTIL_GetTeam, UTIL_GetClass (util.cpp); BotHALGenerateReply (megahal.cpp)

A player's model name is read where the engine keeps it, as the rest of the bot code does, and no longer copied. UTIL_GetClass copied it and never
used it. A chat answer of the greatest length is cut one character earlier, as the second branch already did. Nothing else changes.
Tested: the ten rule tests of rcbot-patch\test, 0 failed, and a hidden dedicated server with ten bots and long names. Not tried with real players.

===============================================================================
CHANGE 56: FROM RCBOT v1.51b14 (rcbot-ts-b14.patch)
===============================================================================

    bot.cpp, bot.h, bot_client.cpp, bot_commands.cpp, bot_visibles.cpp, bot_weapons.h, client.cpp, dll.cpp, perceptron.cpp, waypoint.cpp;
    fight:: (bot_fight.h, new); frag::flight (bot_frag.h); rcbot_bursts, rcbot_dodge_grenades (dll.cpp)

After RCBot v1.51b14 by [APG]RoboCop (https://github.com/APGRoboCop/rcbotold/releases/tag/v1.51b14), the release after the one this chain is built on.
Its code was not merged: what fits was written into ours, for H9's weapons and for up to 128 players.

Fixes:
1. A bot that sees a team-mate killed attacks the killer; it attacked the dead team-mate.
2. The safest spot near a bot under fire (workEnemyCosts): each spot is priced by its own distance to the threat, and the height is not added twice.
   All spots got the same price, so the first was always taken.
3. The least and greatest range of a primary weapon were each other's (CWeaponPreset).
4. A bot nobody shoots at reloads an empty gun: the question asked for a gun with no rounds at all that could be reloaded, which there is not.
5. Whom a bot has greeted is kept for 128 players, not 32.
6. A weapon a client carries sets its own bit, not its number.
7. Numbers and pointers are looked at before they are used: slots, waypoints, an empty chat argument, a bot without a name, a thing in a bot's list
   of what it sees that is gone (the rest of the list is kept).
8. The nearest thing to avoid is compared with the bot's own; the distance kept was that of the last bot that looked.

Fighting, TS only:
9. BURSTS (rcbot_bursts, 1): from 768 units on an automatic is fired in short bursts and let settle. How many rounds, and how long the pause, comes from
   the kick of each of H9's guns (GUNS in bot_fight.h): a burst may add up to 6 degrees and the next begins when 2 are left. v1.51b14's own numbers
   helped little with our recoil. Worked out with the game's recoil (simulated, not played), hits a second far off, trigger held and in bursts: M4
   0.19 and 0.32, AK47 0.14 and 0.26, MP5SD 1.4 and 7.2, AUG 0.53 and 1.45. The Skorpion and the smart SMG hit more with the trigger held and are left
   so.
10. GRENADES (rcbot_dodge_grenades, 1): five times a second a bot on foot looks at one list, shared by all bots, of where the live frags will go off. It
   runs from one within 500 units that has nothing before it, behind something if one of five ways leads there, and keeps its aim. Not in a Mech or
   a vehicle, not a citizen, not under the order to hold, not from a team-mate's while friendly fire is off.
11. A bot that is hit with nobody in sight looks where the shot came from for half a second.

Tried and left out: looking at the players besides the round of all things. That round comes to every player five times a second at 100 frames a
second. With 127 bots the look cost 19 % more of a frame (8.78 ms and 7.39) and nobody was noticed sooner (1.47 s and 1.29).
Also left out: v1.51b14's weapon list and loadouts (its numbers are not H9's), its packed visibility files (CHANGE 6 has its own), its other games.

Tested: rcbot-patch\test\test_bot_fight.cpp, 591 checks, and the ten tests before it, 0 failed (built as libraries and called from python: no program
is started). Hidden dedicated servers with bots only, this DLL and the one before it, four times 9 seconds each, milliseconds of processor time a
frame at 100 frames a second (h9_st_rustwater, no match): 127 bots 10.85 and 11.04, 64 bots 3.95 and 3.85, 32 bots 2.60 and 2.82; the same within
what two runs differ. On h9_as_wasteland 127 bots 7.50 and 7.70. Live grenades set down 160 units from a bot (20 bots): when they went off 17 % of
the bots still stood open within 300 units, where the damage is full, and 65 % with rcbot_dodge_grenades 0; behind something 41 % and 21 %.
Bursts were not measured in a fight: bots hit too seldom beyond 768 units for a number. Not tried with real players.
0 each: as before.

===============================================================================
CHANGE 62: STRATEGY -- ITS OWN GUNS, AND AIM BEFORE FIRE (rcbot-ts-armyguns.patch)
===============================================================================

    hand::isArmyGun, isGun, isPistol, State::gun, look (bot_hand.h); mech::isGun, gunBeside (bot_mech.h); fight::worthRounds, reachOf, settleWithin,
    turnDivisor, lead, GUNS (bot_fight.h); CBot::FindEnemy, AimSettled, StratAims, the look at an enemy, CoverHeavyGun (bot.cpp); rcbot_st_aim (dll.cpp,
    rcbot_meta_api.cpp)

1. Weapons 54 to 63 (docs\STRATEGY.txt 10.2a) are guns. The lists of what is a gun ended at 44, so a bot with one never went back to it.
2. A bot with a kit that holds the frag for a second takes a gun out. Bots on foot had it in the hand 16 to 35 % of the time; now 0.3 %.
3. With a gun it shoots at a building or a vehicle only within 1200 units, not from as far as it sees; a loaded launcher as before.
4. How far a gun fights: shotguns 1100 units, small arms 1700, rifles and machine guns 2600, sniper's rifles as far as it sees.
5. AIM (rcbot_st_aim, 1; 0: as before). It fires once its view is on the target. Its view turns as fast in a long frame as in many short ones, and
   leads a moving man by as much as it is behind him. Measured before: half of the rounds left 1.5 to 11 degrees beside the target.
All on Strategy's maps alone but 1 (whose weapons are only there) and 2 (rcbot_kit_only).

Tested: test_bot_hand.cpp and test_bot_fight.cpp, 0 failed. Matches of bots alone on h9_st_rustwater, 283 s each: rounds whose line met a man, 4 to 7 %
before 5 and 8 to 16 % after; hits on players with a gun in the hand, 0 to 21 a match before and 6 to 65 after (single matches differ much). More than half
of the rounds still end in a building or a barricade. Not tried with real players.

===============================================================================
CHANGE 63: STRATEGY -- ROUND THE BUILDINGS, AND FIRE THAT IS MEANT (rcbot-ts-armyguns.patch, with CHANGE 62)
===============================================================================

    bot_detour.h (new); fight::steadies, Halt, opened, rounds by distance, the numbers of the aim (bot_fight.h); CBot::Detour, StratAimAt, FireLine,
    FireMove, BodyPart, AimSettled, FindEnemy, WptsUnder (bot.cpp); rcbot_st_detour, rcbot_st_aim_error, rcbot_st_halt, rcbot_st_wptfree now 1 (dll.cpp,
    rcbot_meta_api.cpp)

Where bots stood pressed against something, it was a building of the match: the waypoints are laid on the empty map, and a barracks, a refinery or a wall
stood on a way between two of them. Where their rounds went: over men who crouch behind sandbags (the box of a soldier stays that of one who stands),
from a gun that still swung because its man ran, and at refineries nobody had told them to shoot at.

1. DETOURS (rcbot_st_detour, 1): on its straight way to the next point a bot goes round the boxes of the buildings and parked vehicles within 1000 units,
   the shortest way round their corners (at most 24 boxes, four times a second); a corner the ground shuts is left out. One of its own it runs into
   it passes on his right. rcbot_st_wptfree is 1 now: no way over a waypoint something stands on. A man's boxes are listed once for all bots, every 5 s.
2. HALTS (rcbot_st_halt, 1): with a gun and a man in its sights 450 units off or more it stands for up to 2.4 seconds to fire, then goes on for 1.3;
   hit, it goes on sooner.
3. THE BODY, NOT THE BOX: it aims at the chest's bone, or the head's where only the head shows, in the pose the man is in. Its hand is off by
   rcbot_st_aim_error degrees (0.5) at first and by less the longer it sees him.
4. A trigger let go: nobody there, a dead man, a man or a vehicle beyond its gun's reach, or a line that ends in something before him. Suppressing fire
   (CHANGE 51), the launcher and a door in the way keep their own rules. A building it has no order to attack: within 500 units only, 1200 before.
5. BURSTS of the army guns (54 to 59) end when the spread is wider than 16 units at the target, or 1.6 times the first round's, and the pause is long
   enough for it to close. TS's own guns as in CHANGE 56.
6. THE WAY TO A PLACE WITH NO WAYPOINT NEAR: Rustwater has places 2700 units from the nearest one, and an attack's rally point may lie there. A bot
   under an order asked for no path at all then and ran straight at it from its base, into the wall, to and fro. It takes the path to the waypoint
   nearest the place now (ObjWaypointToward) and walks the rest; past that waypoint it is not sent back to it, unless it got nowhere. Three failed
   asks for a far place are asked again after 4 seconds.
4 also counts here: men crouch behind sandbags, and where the line to the chest is blocked it aims at the head; a round that would end more than 18 units
short of him is not fired.
All on Strategy's maps alone (6: whoever is under a commander's order, which is Strategy).

Tested: test_bot_detour.cpp (315 checks) and test_bot_fight.cpp (761), 0 failed. Nine matches of 48 bots on
h9_st_rustwater, 7 minutes each, together with the AI commander's changes of the same night (STRATEGY.txt 3.8: PACKS, LEGS); five without, four with:
    pressed against something, of the seconds they meant to walk    3.3 8.0 3.6 3.3 3.1 per cent    2.0 1.4 2.2 2.1
    rounds that hit a man, a mutant or a vehicle                   17 33 28 21 36 per cent         36 29 43 28
    rounds that ended in something before the target                10 2 11 5 8 per cent            3 2 1 2
    men of an attack at the target at once, of those who set out   16 of 113                       79 of 197
    server's processor seconds                                     86 79 82 88 74                  78 80 85 79
About half of the rounds still end in a building: most of them just passed a man crouching at a sandbag wall. Kills are too few and too uneven to
say that either side got better at them.
Not tried with real players.

===============================================================================
CHANGE 66: STRATEGY -- THE INFANTRY'S MOVEMENT (in src\ alone, no .patch of its own yet)
===============================================================================

    bot_march.h (new; every rule); CBot::MarchMove (bot.cpp), the last word before the command goes to the engine; rcbot_st_march (dll.cpp,
    rcbot_meta_api.cpp)

mp.dll's st_move 1 (docs\STRATEGY.txt 10.6) takes TS's stunts off a Strategy map and gives a sprint (IN_RUN) and lying down (+alt1). A bot presses the stunt
key for nothing else there, whatever asked for it. With rcbot_st_march 1 it sprints when it has seen no enemy and taken no hit for 2.5 seconds and runs
straight ahead, from 70 per cent of its breath down to 5; it crouches when it stands to fire (CHANGE 63) at a man from 600 units off; and it lies down
where it is posted, from 900. What gets it up again, and where it does not lie down, is in bot_march.h. With st_move 0 all of it is as before.

Tested: test_bot_march.cpp (22 checks, 0 failed).

===============================================================================
CHANGE 67: STRATEGY -- THE VTOL GUNSHIP'S GUNS (in src\ alone, no .patch of its own yet)
===============================================================================

    bot_air.h (the two rows, GUN_NOSE, leadNose, flies); bot.cpp (AirGunThink, the seat's branch, what stands in a bot's way)

CHANGE 43 knows the Helicopter and the Gunship. A bot in the VTOL gunship (mp.dll type 10) sat at a gun it did not know and never fired. The pilot's pods
are the Gunship's. The gunner's gun is a cannon: its shells fly 4500 units a second along the barrel, whatever the machine's own speed (mp.dll's
AlongSight), so the target's movement alone is led; they burst, so it fires at nothing nearer than 350 units nor with one of its own side within 170 of
the target; and they do harm to men, vehicles and buildings alike, so it fires at all three.

Tested: test_bot_air.cpp, against mp.dll's own table and sums.

===============================================================================
CHANGE 57: BARE HANDS ARE NOT RELOADED (rcbot-ts-barehands.patch)
===============================================================================

    bot.cpp, bot.h (CBot::Reload); hand::reloads (bot_hand.h)

A bot with bare hands walked about in the block of the fists, with its shout. rcbot knows bare hands as weapon 36, and in TS that number is the
Contender, a gun with a clip. So it believed it held an empty gun, wanted to reload on every way to cover, and pressed the reload key, which with bare
hands and with a blade is the block.

The reload key is now pressed only for what it loads. What is in the hand is read from the game (CHANGE 45): nothing, the grenade, the knife, the
katana, the seal knife and the held flashlight are not reloaded, and the task to reload ends at once. A hand that could not be read: as before.

Tested: rcbot-patch\test\test_bot_hand.cpp, 0 failed.

===============================================================================
CHANGE 58: ROUND A BUILDING, NOT AT IT (rcbot-ts-round.patch)
===============================================================================

    bot.cpp (StratRound, StratStuckAt; CBot::WorkMoveDirection, the stuck code); bot_round.h

In Strategy bots seemed to attack their own side's buildings: they ran at one, jumped and double-jumped at its wall, over and over. They did not take it
for an enemy (CHANGE 28). No waypoint knows of a building, so a bot walked into it, counted as stuck after a second, and what rcbot does then is jump
with the crouch key, which in TS is a dive or a kick at the wall.

A bot now looks 160 units ahead five times a second (a hull trace, as wide as it is). A building, a frame, a tower's turret or a vehicle that stands,
of whatever side, is walked round by the corners of its box, the shorter way. One no higher than 45 units over its feet (sandbags) is still jumped over,
an enemy's barricade in the way is still shot (CHANGE 29), and what the bot goes TO (a building it repairs, a vehicle it boards) is not gone round.
Stuck at one all the same (a wall beside it), it does not jump: that corner counts as shut for 8 seconds and it tries the other way round.

Tested: rcbot-patch\test\test_bot_round.cpp, 0 failed (from every side of a box to every other, from its wall too).

===============================================================================
CHANGE 59: THE PLUGIN'S BOTS ARE THE PLUGIN'S (rcbot-ts-ownfill.patch)
===============================================================================

    globals.cpp (CBotGlobals::StartFrame), dll.cpp (ClientConnect)

On a Duel map bots left the server without an end. ts_duel sets min_bots and max_bots to -1 and adds and kicks its bots itself, but with -1 and -1 rcbot
brings back who was there before a map change: it marks his slot, and while any slot carries the mark it adds a bot every five seconds. The new bot
takes the first free slot, not the marked one, so a mark on a higher slot stayed for the whole map. Each bot too many was kicked by the plugin, and the
next came. A kick time of an earlier map could mark every slot.

With -1 and -1 rcbot now adds nobody (bots_leave_and_join, off here, as before). And max_bots -1, which stands for "adds and removes nobody", now holds
as a player joins too: with min_bots 0 beside it, as in the match modes and Strategy, every join cost the match one bot, which the plugin then replaced.

===============================================================================
CHANGE 60: THE MAN IN THE HATCH (rcbot-ts-hatch.patch)
===============================================================================

    bot.cpp (StratGunnerAt, GetAimVector, the choice of the enemy)

Bots fired their rifles at the middle of an enemy tank, where a bullet does next to nothing, and never at the man who stands in its hatch or sits at an
open gun. The game library writes where his chest is to the vehicle's pev->movedir (0 0 0: nobody can be shot); it was never read. Now, with anything but
a rocket, a bot aims at him when nothing but the vehicle stands between, and with no man on foot in sight a vehicle with such a gunner comes before any
building. Rockets go for the vehicle as before.

===============================================================================
CHANGE 61: ANYBODY WHO IS NOT BEHIND STEEL (rcbot-ts-exposed.patch)
===============================================================================

    bot.cpp (GameExposedAt, StratGunnerAt, GetAimVector)

CHANGE 60 knew one man of a vehicle, the first in pev->movedir, whether he could be hit from there or not, and nobody at a tower. mp.dll (item 192) now
answers H9_ExposedAt: who can be hit from the bot's eye and where, with each seat's shield, rim and door. That is a buggy's driver, gunner and passenger,
the command truck's gunner and its open seat, the hatches of tank, APC and artillery, the doors of helicopter and gunship, and the man at an MG Tower's or
an Anti-Tank Gun's gun. The one at a gun first, then the driver, then a passenger. People behind steel are left out, and so is a mech's pilot.

How far a bot misses goes with the size of what it aims at, and that was the whole vehicle: it sprayed the tank and hit nobody. It is a man's size now.
With an mp.dll from before it, CHANGE 60 stays as it was.

===============================================================================
CHANGE 65: STRATEGY -- WITH THE LEADER OF ITS SQUAD (rcbot-ts-squad.patch)
===============================================================================

    objplan::orderHasSpot, orderHelps, ORDER_SPOT_NEAR, ORDER_SPOT_FAR (bot_objective.h); CmdHelp, CBot::ObjRunTask, CBot::FindEnemy (bot.cpp)

A follow order (CHANGE 30) let a bot stand anywhere within 300 units of its player: before his gun, or two in one doorway. The plugin (st_party.sma) now
may give each follower a place: fuser1 of its st_order entity not 0, the entity's origin that place, moved as the player goes. The bot walks to it and
stands within 48 units of it (100 before it walks again). fuser2 is the edict index of whom the player shoots at: a bot that sees him takes him before
any other enemy. Both 0: as before. The shipped DLL is without it.
Later, in src\ alone and not in the .patch: one with a place of its own goes after an enemy it lost sight of no farther than 700 from that place
(ORDER_SPOT_LEASH; a follow order had no leash, so a follower ran after anybody); in a fight it steps away from another of its squad, or the player,
nearer than 120 until there are 160 between them, still firing (bot_fight.h Apart, CBot::ApartMove, rcbot_st_apart 1); rcbot_st_follow_log writes what
one far from its player is doing. A path is given up when it no longer leads to the player, or belongs to the order before (objplan::followPathStale,
ObjUpkeep): paths were walked to their end first, so a follower passed his player at 230 units and ran on 4300 to where he had been.
A path no order of its own asked for is cut too (CBot::FollowUpkeep), and one that led it 600 farther from its place by its own steps
(objplan::Away): it walks straight then, looking for drops, and where that gets nowhere asks again. The next path may lead 1800 away, the third as far
as it likes, so it cannot drop and ask for ever round a building. rcbot_st_follow_log writes the path's own goal and each cut,
and what a bot its leader sent somewhere does on the way. With no waypoint in reach (CHANGE 36) a follower does not go back to one more than 150
farther from its place than it is: it walks straight, round buildings and drops, and goes back only where that is blocked (objplan::offWaypointHelps).
A bot lets go of a man or a soldier farther off than 1.15 times the reach of the gun in its hand (fight::beyondReach): the reach was asked only
where it looks for an enemy, not of the one it has. A rifleman stood looking at a soldier 4200 off; it probably took him as one it saw kill somebody.

===============================================================================
CHANGE 64: STRATEGY -- A VEHICLE'S SPEED, AND NO JUMP ON THE WAY ROUND (rcbot-ts-ways.patch)
===============================================================================

    bot.cpp (StratRoundThing; CBot::DetourStuck, Detour, CheckStuck); detour::corner, isShut, shut, AT, JUMPED (bot_detour.h)

1. CHANGE 58 goes round a vehicle only when it stands, and asked its velocity. That is always 0 for mp.dll's vehicles, so a moving one counted as
   parked. The speed is in pev->fuser2.
2. A bot that did not get on beside a building jumped at it although CHANGE 63 walks round: the stuck code asked CHANGE 58 alone, which knows only
   what is right ahead. In a match of 7 minutes with 48 bots 297 of those jumps were at a building or a parked vehicle. It asks for the boxes of
   CHANGE 63 as well now. At one there is no jump; and on its way round a corner that corner is shut for 8 seconds, and it goes the other way.
All on Strategy's maps alone, and 2 only while rcbot_st_detour is on.

Tested: test_bot_detour.cpp (319 checks), 0 failed. One match each of 48 bots on h9_st_rustwater, 7 minutes, before and after: 297 and 87 times
a bot did not get on beside a building or a parked vehicle; before, each was a jump, after, none (by the code; the matches differ in other changes
too). Not tried with real players.

===============================================================================
CHANGE 68: STRATEGY -- A GUARD'S HEAD IS NOT WHERE HE LOOKS FROM (rcbot-ts-guardaim.patch)
===============================================================================

    bot.cpp (BodyPart, StratAimAt)

Where only the head of a man shows, a bot aims at it (CHANGE 63). The model of the neutral defenders (models\player\soldier) has no hit groups, so its head
was not found and the place he looks from was taken: 109 units over his feet, 47 over his head. Every such round went over him. In two matches those
were 51 of 378 rounds at defenders: 2 met one, against 251 of the 327 at the chest. (They do not crouch: they stand behind their sandbags.)

The head and the chest of a model without hit groups are found by the names of its bones now. Where that fails too the aim is never over the box.

Tested: h9_st_rustwater, bots of one side set 700 to 1300 units from the defenders, every second one where only a head shows, the aim changed over
every 20 seconds in the same run, three runs: at the head 0 of 70 rounds met one before and 34 of 52 after, at the
chest 99 of 124 and 292 of 349. Counted along the view as the round left, without the gun's spread. In half of the first run the defenders were put into a
crouched pose by the test. Not tried with real players.

===============================================================================
REBUILDING
===============================================================================

    git clone https://github.com/APGRoboCop/rcbotold
    cd rcbotold
    git checkout v1.51b13
    git apply rcbot-ts-teams.patch
    git apply rcbot-tsweaps-crash.patch
    git apply rcbot-build-fixes.patch
    git apply rcbot-waypoints-doors.patch
    git apply rcbot-ts-turrets.patch
    git apply rcbot-ts-roam.patch
    git apply rcbot-ts-slots.patch
    git apply rcbot-ts-powerups.patch
    git apply rcbot-ts-objectives.patch
    git apply rcbot-ts-briefcase.patch
    git apply rcbot-ts-mech.patch
    git apply rcbot-ts-roam-teams.patch
    git apply rcbot-ts-roam-factions.patch
    git apply rcbot-ts-monsters.patch
    git apply rcbot-ts-load.patch
    git apply rcbot-ts-roam-law.patch
    git apply rcbot-ts-roam-follow.patch
    git apply rcbot-ts-roam-sides.patch
    git apply rcbot-ts-soldiers.patch
    git apply rcbot-ts-pickup.patch
    git apply rcbot-ts-joinload.patch
    git apply rcbot-xash.patch
    git apply rcbot-ts-models.patch
    git apply rcbot-ts-weaponpick.patch
    git apply rcbot-ts-strategy.patch
    git apply rcbot-ts-orders.patch
    git apply rcbot-ts-vehicles.patch
    git apply rcbot-ts-drive.patch
    git apply rcbot-ts-friendly.patch
    git apply rcbot-ts-blockers.patch
    git apply rcbot-ts-haze.patch
    git apply rcbot-ts-offway.patch
    git apply rcbot-ts-offwall.patch
    git apply rcbot-ts-gadgets.patch
    git apply rcbot-ts-air.patch
    git apply rcbot-ts-mapgate.patch
    git apply rcbot-ts-hand.patch
    git apply rcbot-ts-gunners.patch
    git apply rcbot-ts-designs.patch
    git apply rcbot-ts-sides.patch
    git apply rcbot-ts-rocketfriends.patch
    git apply rcbot-ts-rocketson.patch
    git apply rcbot-ts-cover.patch
    git apply rcbot-ts-sight.patch
    git apply rcbot-ts-out.patch
    git apply rcbot-ts-boxes.patch
    git apply rcbot-ts-longnames.patch
    git apply rcbot-ts-b14.patch
    git apply rcbot-ts-barehands.patch
    git apply rcbot-ts-round.patch
    git apply rcbot-ts-ownfill.patch
    git apply rcbot-ts-hatch.patch
    git apply rcbot-ts-exposed.patch
    git apply rcbot-ts-armyguns.patch
    git apply rcbot-ts-ways.patch
    git apply rcbot-ts-guardaim.patch
    git apply rcbot-ts-squad.patch          (CHANGE 65's first part; made before CHANGE 64)
    MSBuild dlls\HPB_bot.vcxproj /t:Rebuild /p:Configuration="MetaMod Release" /p:Platform=Win32

In this order. The fifty-five without rcbot-ts-squad.patch give, file for file, the source in src\ but for CHANGES 65 and 66
(src\ is what the shipped DLL is built from);
without the third the tree does not compile. On a clone with core.autocrlf true, apply
with --index, all but models, strategy, orders, vehicles and drive, whose lines carry CRLF:
apply those to the working tree, without --index (all fifty-five applied to the working
tree without --index give the same). The shipped rcbot_mm.dll (and rcbot_mm.dll.patch) is
the build of src\, CHANGES 65, 66 and 68 included.

The project asks for the toolset v145; with Visual Studio 2022's Build Tools add
/p:PlatformToolset=v143 (the builds of 2026-12-15, CHANGE 26, 2026-12-16, CHANGE 27, and 2026-12-18, CHANGES 28 to 31, were made that way).

Output lands at
    dlls\HPB_bot___Win32_MetaMod_Release\HPB_bot.dll
and is renamed to rcbot_mm.dll.

Worth sending upstream -- the model-string team test is broken for every TS
server, not just this one.


===============================================================================
INTEGRATION NOTE
===============================================================================

The "rcbot follow" console command must be registered in the MetaMod plugin
entry point (typically dlls/metamod.cpp or similar). Add a command handler
that parses "follow" subcommand and calls CBot::ConsoleCommandFollow().

Example registration (pseudo-code):
  REGISTER_COMMAND("rcbot", RCBot_Command);
  
  void RCBot_Command() {
    const char* cmd = CMD_ARGV(1);
    if (FStrEq(cmd, "follow")) {
      const char* args = CMD_ARGS();
      CBot::ConsoleCommandFollow(args);
    }
    // ... existing rcbot commands
  }

The ts_matchmode plugin will call this via FakeClientCommand when an officer
types .follow (to set follow target) or .unfollow (player_index = 0).