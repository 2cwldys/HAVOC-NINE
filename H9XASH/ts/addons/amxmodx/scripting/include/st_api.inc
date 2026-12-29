// st_api.inc -- the STRATEGY mode's API (ts_strategy.amxx) for the plugins built on it: st_build (buildings, refineries,
// barricades, the command truck, the zones), st_loadout (the kits, the spawn screen) and st_units (the AI as units), and anything
// that wants the match's phase, the commanders or a side's pools.
//
// ts_strategy is the core of the mode: it claims h9_st_ maps from ts_matchmode (tsm_api.inc), runs the phases (lobby, the
// commander vote, the countdown, play, the end), keeps each side's credit pool and tickets, runs the mutiny vote, decides where a
// side may respawn and checks the win every second. It owns no object of the map itself: the zones, the resource nodes, the
// buildings, the command trucks and the spawn points are made by the plugins above, which REGISTER them here and REPORT what
// happens to them (taken, built, destroyed). The win check and the income read only what was reported.
//
// A plugin built on this file should load where ts_strategy is missing: give it a native filter (set_native_filter) that lets
// every st_* native go unbound and stay inert, as the mode plugins do for tsm_*. Every native answers 0 / does nothing while
// the map is not a Strategy map (st_phase() == ST_PHASE_OFF).
//
// docs\STRATEGY.txt is the mode's rules sheet (the section numbers below are its); docs\GAME_MODES.txt has the mode among the
// others. Every number the core uses is a cvar (configs\ts_strategy.cfg).

#if defined _st_api_included
	#endinput
#endif
#define _st_api_included

/* ---- the phases, as st_phase() returns them (STRATEGY.txt 2) ------------------------------ */

#define ST_PHASE_OFF        0   // not a Strategy map, or the mode is off (st_enabled 0)
#define ST_PHASE_LOBBY      1   // ts_matchmode's warmup: the teams fill, players volunteer (.volunteer); nothing is built or spent
#define ST_PHASE_VOTE       2   // a match began: each side votes its commander (2.2)
#define ST_PHASE_COUNTDOWN  3   // both sides decided: st_countdown seconds; the pools are set as it starts
#define ST_PHASE_PLAY       4   // live: income comes in, the win is checked every second
#define ST_PHASE_END        5   // the match is decided, until ts_matchmode goes back to warmup

/* ---- the goals (st_match_won's reasons), the respawn modes, the spawn point kinds, the mutiny answers ---- */

#include <st_rules>   // ST_WIN_*, ST_RESPAWN_*, ST_SPAWN_BARRACKS / _RADIO / _APC, ST_MUTINY_*

/* ---- sizes -------------------------------------------------------------------------------- */

#define ST_MAX_ZONES        32
#define ST_MAX_NODES        32
#define ST_MAX_BUILDINGS    256
#define ST_MAX_SPAWNS       64

/* ---- the notices (STRATEGY.txt 15.10): popups under the radar on an H9 game, the old line on any other ------------------ */

// What a notice is about: its icon, and part of what makes two notices the same one (client.dll h9_stnote_calc.h K_*).
#define ST_NK_INFO          0
#define ST_NK_VEHICLE       1   // a vehicle lost, killed, rolled out
#define ST_NK_BUILDING      2   // a building finished, lost, razed
#define ST_NK_ATTACK        3   // something of ours under attack
#define ST_NK_ZONE          4   // a zone being taken, lost, captured
#define ST_NK_NODE          5   // a resource node, a refinery
#define ST_NK_CREDITS       6   // income, refunds, the pool low
#define ST_NK_RESEARCH      7
#define ST_NK_FACTORY       8   // the vehicle factory's queue
#define ST_NK_SQUAD         9
#define ST_NK_COMMAND       10  // the commander chosen, resigned, the chair
#define ST_NK_VOTE          11  // a vote, a mutiny
#define ST_NK_LANCE         12  // the Orbital Lance
#define ST_NK_MEDIC         13
#define ST_NK_RESPAWN       14  // respawns cut or back, where one respawns
#define ST_NK_MATCH         15  // the match on, won, lost
#define ST_NK_TRUCK         16  // the command truck
#define ST_NK_DENIED        17  // a refusal
#define ST_NK_KIT           18  // the loadout, the armory
#define ST_NK_REQUEST       19  // a vehicle request
#define ST_NK_DEMOLITION    20

// Its priority (one of) and its flags (any of).
#define ST_NL_INFO          0   // 5 s, a soft chime
#define ST_NL_WARN          1   // 7 s, amber, a double beep
#define ST_NL_ALERT         2   // 9 s, red, the frame flashes; never held back
#define ST_NF_GOOD          4   // good news for whoever reads it: a green title, a brighter chime
#define ST_NF_PERSONAL      8   // the player's own (a refusal, his kit): short, never held back by the side's rate
#define ST_NF_CENTRE        16  // a game without the popups gets it in the centre of the screen, not in the chat
#define ST_NF_BARE          32  // ... in the chat without "[STRATEGY] " before it

// Whom: a player's id, a side's humans, or everyone.
#define ST_TO_ALL           0
#define ST_TO_SIDE(%1)      (1000 + (%1))

// The live bars' slots (st_notify_progress).
#define ST_LIVE_BUILD       0   // a frame built up
#define ST_LIVE_ZONE        1   // a zone being taken
#define ST_LIVE_PLACE       2   // where a building would stand
#define ST_LIVE_STRIKE      3   // the Orbital Lance's warning

// ts_strategy itself defines ST_CORE before including this file, so it takes only the constants.
#if !defined ST_CORE

/* ---- natives: the notices (STRATEGY.txt 15.10) ------------------------------------------------------------------------ */

/** Tells `to` (a player's id, ST_TO_SIDE(1) / ST_TO_SIDE(2) for a side's humans, ST_TO_ALL) a notice: on a game whose userinfo
 * says _h9stn 1 the popup (kind's icon ST_NK_*, the title, the formatted detail, side's colour, the priority and flags ST_NL_* |
 * ST_NF_*); on any other the old line, "[STRATEGY] <detail>" in the chat (ST_NF_BARE: the detail alone; ST_NF_CENTRE: in the
 * centre). side is the side the news is about (0 none, 1, 2). plural is the detail when the popup counts the same news more than
 * once, "#" for the count ("# of our vehicles destroyed"); "" keeps the latest detail. Bots get nothing. Returns how many players
 * got the popup. */
native st_notify(to, kind, flags, side, const title[], const plural[], const fmt[], any:...);

/** A live bar under the crosshair of one player, in a slot (ST_LIVE_*): an icon, the line, and a bar of permille (0-1000; -1
 * none), held `hold` seconds unless said again; an empty line ends it. flags: ST_NL_* | ST_NF_GOOD. True when his game shows it;
 * false for a game without the popups: the plugin keeps its own HUD text for him. */
native bool:st_notify_progress(id, slot, kind, flags, permille, Float:hold, const fmt[], any:...);

/** Whether this player's game shows the notices (a human whose userinfo says _h9stn 1). */
native bool:st_notify_has(id);


/* ---- natives: the one "is Strategy" check -------------------------------------------------- */

/**
 * Whether this map plays Strategy: ts_strategy claimed it (a map named h9_st_, or one whose mapconfig sets st_enabled 2, with
 * the match mode on). THE OWNER'S RULE: everything made for Strategy appears only in Strategy mode. Every st_* plugin asks this
 * before it does anything (a command, a menu, a hook, an entity, a message, a block of the buy menu) and, when it is false,
 * passes every command and chat line on (PLUGIN_CONTINUE) and leaves the map as the other modes have it. With ts_strategy
 * missing the native is unbound: a plugin's native filter makes it answer 0. docs\STRATEGY.txt lists what is gated and how.
 */
native bool:st_active();

/* ---- natives: the match -------------------------------------------------------------------- */

/** The match's phase: one of ST_PHASE_*. Buildings, frames and trucks take damage only in ST_PHASE_PLAY (2.1). */
native st_phase();

/** Ends the match now: 1 or 2 wins it, 0 draws it (st_match_won is sent with reasons; an admin's amx_st_end). 1 when it ended. */
native st_end(winner, reasons = 0);

/** Seconds the match has been in play (ST_PHASE_PLAY); 0 before. */
native st_play_seconds();

/** A player's side in the match: 1 or 2; 0 for none (a spectator), and on a map that is not Strategy's. For ranking. */
native st_side(id);

/** The seconds a player has played this match on a side (counted in ST_PHASE_PLAY, kept while he is connected). For ranking. */
native st_play_time(id);

/** Whether a player is a bot (bots never vote, never command and never move a rating). */
native bool:st_is_bot(id);

/* ---- natives: the commanders (STRATEGY.txt 3) ---------------------------------------------- */

/** The commander of side 1 or 2: a player id; 0 for an empty chair (in a vote, after a mutiny, nobody chosen). */
native st_commander(side);

/**
 * Whether this player commands his side now. The check every commander-only action makes: placing and razing buildings,
 * research, purchases, the Lance. While a side's chair is empty nobody passes it, so its pool is frozen (3.7).
 */
native bool:st_is_commander(id);

/**
 * Makes a player his side's commander (an admin's amx_st_commander, a test; 0 empties the chair). Ends that side's vote if one
 * runs. st_commander_changed is sent. 1 when it was set; 0 for a player who is not a human on that side.
 */
native st_commander_set(side, id);

/** Whether anybody commands a side: a human, or the AI commander (3.8). The pool is frozen only while nobody does. */
native bool:st_commander_present(side);

/** What to call a side's commander: the player's name, "AI Commander", or "" for an empty chair. 1 when somebody commands. */
native st_commander_name(side, name[], len);

/** Whether the AI commander (3.8) holds a side's chair. st_commander(side) is 0 then: the AI is no player. */
native bool:st_ai_commander(side);

/** Puts the AI into a side's chair or out of it (an admin, a test), from the vote to the end of play. 1 when it is done. */
native st_ai_commander_set(side, bool:on);

/** st_pool_spend for the AI's side: in play, the AI in the chair, st_respawn_reserve kept. 1 when the credits were taken. */
native st_ai_spend(side, amount);

/** Candidate index (0 and up) of a side's open vote: id the player id, 0 for the AI commander; votes so far. 0 past the last one. */
native st_vote_candidate(side, index, &id, name[], len, &votes);

/* ---- natives: the forced respawn wave (st_forcewave.amxx, STRATEGY.txt 11.3b) ------------- */

/** Calls the side's forced wave, paid from its pool, if it may be called now (cvar, play, barracks, cooldown, enough waiting,
 * credits above the reserve): the AI commander's way; a person types .forcewave. @return how many came back, 0 refused. */
native st_force_wave(side);

/** The wave's price, the seconds of cooldown left and how many wait. @return 1 when st_force_wave would be taken now. */
native st_force_wave_state(side, &price, &left, &waiting);

/** ts_strategy, for st_forcewave: the side's dead about to be brought back cost nothing as they are armed. */
native st_wave_forced(side);

/* ---- natives: the credit pool and the tickets (STRATEGY.txt 4.3, 4.4) ------------------------ */

/** The credits side 1 or 2 has. */
native st_pool_get(side);

/**
 * Adds credits to a side's pool (a delivery, a refund, a kill bounty; a negative amount takes away, never below 0 nor above
 * st_credit_cap). Anyone may add: only spending is the commander's. st_pool_changed is sent. Returns the pool now.
 */
native st_pool_add(side, amount);

/**
 * Spends credits for a player: taken from his side's pool only in play, when he is its commander (st_is_commander) and the
 * pool keeps at least st_respawn_reserve after it (those last credits are the respawns', 4.3). Refuses anyone else, and
 * everyone while the chair is empty; the pool stays as it was then. st_pool_changed is sent. A respawn's charge is the core's
 * own and is not made through this. @return 1 when the credits were taken, 0 when refused.
 */
native st_pool_spend(id, amount);

/** A side's tickets: its reinforcement pool in the tickets mode (ts_matchmode's TSM_MODE_LIFE_POOL, tsm_pool_get); 0 in the others. */
native st_tickets_get(side);

/** Adds tickets to a side in the tickets mode (a purchase, a capture; negative takes away), never above st_tickets_cap. Returns the tickets now. */
native st_tickets_add(side, amount);

/**
 * What a respawn costs (st_respawn_mode, read as the map was claimed): ST_RESPAWN_CREDITS (the default: cost credits from
 * the side's pool), ST_RESPAWN_TICKETS (the class's tickets) or ST_RESPAWN_FREE. cost is set to the credits a respawn takes now.
 */
native st_respawn_mode(&cost = 0);

/* ---- natives: the tickets rules (STRATEGY.txt 13.0, st_win_mode 1) ----------------------------- */

/** The rules this match is won by, read as its countdown starts: ST_RULES_SCORE (match tickets, the base, the time limit) or ST_RULES_TOTAL. */
native st_win_rules();

/** The match tickets a side has left (0 under the other rules, before the countdown). start is set to what each side began with. */
native st_score(side, &start = 0);

/** The match tickets a minute a side loses now for holding fewer zones; 0 none. */
native st_score_bleed(side);

/** The seconds left of st_match_time; -1 with no time limit or under the other rules. */
native st_score_left();

/** A side's finished barracks that stand: with none, and no command truck (st_truck_alive), its base is destroyed. */
native st_base_barracks(side);

/** How near a side's base is to that end: 0 not near, 1 its truck is gone and only barracks keep it alive, 2 the last barracks fell and only the truck does. */
native st_base_edge(side);

/** The key zone of a match by tickets (st_key_zone, 13.0), which counts st_key_zone_weight times for the bleeding; 0 none. */
native st_key_zone();

/* ---- natives: the map's objects (zones, resource nodes) ------------------------------------ */

/*
 * The map's zones, nodes and bases are read by ts_strategy itself as it claims the map (info_st_zone, info_st_node,
 * info_st_base, and configs/strategy/<map>.ini over them, STRATEGY.txt 20.2), so they are registered before any plugin's
 * plugin_cfg ends and before ST_PHASE_LOBBY. Handles run 1 to st_zone_count() / st_node_count().
 */

/** A capture zone of a plugin's own (the map's are read by the core), centre and radius. Returns its handle; 0 when full. */
native st_zone_register(const Float:origin[3], Float:radius);

/** The zone with that letter ("A"), or 0. */
native st_zone_find(const letter[]);

/**
 * A zone's name, centre, radius, height window, base (0, or the side whose base zone it is) and start (its holder at the
 * countdown). Returns its letter as a character ('A'; '?' for a plugin's zone), 0 for no such zone.
 */
native st_zone_info(zone, name[], len, Float:origin[3], &Float:radius, &Float:height, &base, &start);

/** The zones linked to a zone (both ways), as bits: bit (z - 1) for zone z (St_ZoneBit). */
native st_zone_links(zone);

/**
 * Whether a side may take a zone now (12.2): it holds a zone linked to it, and the zone is not a neutral one whose defenders still
 * live inside it. The capture plugin asks before it counts a capture, and applies st_zone_links itself.
 */
native bool:st_zone_can_take(zone, side);

/**
 * The neutral defenders alive inside a zone now (counted each second; msscript's soldiers of side 99): what the radar and the
 * markers show as "defended". 0 for a zone a team holds, a base zone, and with st_neutral_defenders 0.
 */
native st_zone_defenders(zone);

/**
 * Who holds a zone now (0 nobody, 1 or 2), and who is taking it (taker: 0 nobody, 1 or 2). The zone's plugin reports every
 * change. A refinery pays only while its zone is its side's or neutral and no enemy is taking it (4.2).
 */
native st_zone_report(zone, owner, taker = 0, progress = -1);

/** The side taking a zone now (0 none, 1 or 2), as st_zones reported it. */
native st_zone_taker(zone);

/** How far the taker is, 0 to 100 (st_zones passes it to st_zone_report as it goes); -1 when nobody is taking it, or not told. */
native st_zone_progress(zone);

/** Whether men of a side may come back at a zone now (St_ZoneSpawn: its own, held for a while, nobody taking it, no enemy near). Always 0 with
 * st_zone_spawns 0. Who comes back there is another matter: bots where their AI commander sends them (st_ai_zone), people where they picked it. */
native st_zone_opens(zone, side);

/** For people's picks (st_zone_spawns_people): ST_ZSW_OPEN, or why nobody comes back at a zone now (st_rules.inc). ST_ZSW_NOT with either cvar 0. */
native st_zone_spawn_why(zone, side);

/**
 * st_zones: how many enemy buildings standing in a zone keep a side from moving it now (12.2, st_zone_buildings), and the nth of them
 * (from 0; ent 0 past the last). 0 where st_zones is not loaded.
 */
native st_zone_barring(zone, side, nth = 0, &ent = 0);

/** Who holds a zone (0, 1 or 2); -1 for no such zone. */
native st_zone_owner(zone);

/** How many zones there are. */
native st_zone_count();

/**
 * A resource node (info_st_node, or configs\strategy\<map>.ini): its place, its richness (0.5 to 2.0) and the zone it lies in
 * (a handle of st_zone_register; 0 none). Returns its handle, 1 and up; 0 when the table is full.
 */
native st_node_register(const Float:origin[3], Float:richness = 1.0, zone = 0);

/** A node's place, richness, zone handle (0 none), home (0 a field node, else the side's home node) and name. 1 when there is one. */
native st_node_info(node, Float:origin[3], &Float:richness, &zone, &home, name[], len);

/**
 * A side's base (info_st_base): the truck's start spot, its facing, the free start barracks' "x y z yaw" and the build radius
 * (0: st_build_radius_truck). 0 when the map has none for that side, 1 when it has one without a barracks spot (the barracks
 * goes 600 in front of the truck), 2 with one.
 */
native st_base_info(side, Float:origin[3], &Float:yaw, Float:barracks[4], &Float:radius);

/** Whose FINISHED refinery stands on a node now: 0 none (a free node, or a frame), 1 or 2. Reported as it finishes and as it falls. */
native st_node_report(node, owner, frame = 0);

/**
 * A node's state for the radar and the markers: 0 free or a finished refinery that pays, 1 a refinery frame being built (st_build
 * reports it: st_node_report(node, 0, side)), 2 a finished refinery cut off (its zone held or being taken by the enemy, 4.2).
 * -1 for no such node.
 */
native st_node_state(node);

/** Whose refinery stands on a node (0, 1 or 2); -1 for no such node. */
native st_node_owner(node);

/** How many nodes there are. */
native st_node_count();

/** The free node (no refinery) nearest origin within radius, for placing a refinery: its handle, or 0 when there is none. */
native st_node_free_near(const Float:origin[3], Float:radius);

/* ---- natives: buildings and the command truck ------------------------------------------------ */

/**
 * A building a side put up (a finished building or a frame; not a barricade, the truck, a radio or a turret: 13.1): ent its
 * entity, kind the builder's own number (ts_strategy does not read it), cost what it cost (the time limit's last tie-break:
 * the value standing). It counts for ST_WIN_BUILDINGS from here. Returns its handle, 1 and up; 0 when full.
 */
native st_building_register(side, ent, kind, cost = 0);

/** A building stands (alive true) or is destroyed or razed (false). It stays in the table, so the other side's win counts it. */
native st_building_report(building, bool:alive);

/** How many of a side's buildings stand. */
native st_building_count(side);

/** A side's command truck is on the map (ent its entity). It counts for ST_WIN_TRUCK from here, standing. */
native st_truck_register(side, ent, bool:deployed = true);

/** A side's truck stands (alive) or is destroyed, and whether it is deployed (only a deployed truck pays st_truck_income). */
native st_truck_report(side, bool:alive, bool:deployed = true);

/** Whether a side's truck stands: 1 standing, 0 destroyed or never placed. */
native st_truck_alive(side);

/** A side's command truck entity (st_truck_register); 0 for none. */
native st_truck_ent(side);

/** The highest building handle this match (st_building_info's handles run 1 to it); 0 for none. */
native st_building_max();

/* ---- natives: the commander's marks (STRATEGY.txt 3.2, 15.5; M2) --------------------------------------------------- */
// ST_MARK_SLOTS (8) marks a side, kinds ST_MARK_* (st_rules.inc): attack, move, defend, rally (and ST_MARK_ORDER, kept for a player's
// own order). The commander puts them down from his top-down view (st_command.amxx: st_cmd_mark) or at his aim; the side sees them as
// dots on the world and the radar (st_radar). They are the hook for the AI's orders: st_mark_placed. A new match clears them; a mark
// lapses st_mark_life seconds after it was put down (0: never).

/** A side's mark in slot 0 to 7: its kind (ST_MARK_*; 0 an empty slot) and its place on the floor. */
native st_mark_info(side, slot, Float:origin[3]);

/**
 * Puts down a mark of a side: kind ST_MARK_ATTACK .. ST_MARK_RALLY at origin (used as given: the caller puts it on the floor). slot -1:
 * the slot St_MarkSlot picks (a mark of the same kind within st_mark_merge moves there, else the first empty slot, else the oldest);
 * 0 to 7: that slot. by: the player who put it (0 the plugin). Only while the map plays Strategy and a match is on (vote to play).
 * st_mark_placed is sent. @return the slot, -1 when refused.
 */
native st_mark_set(side, kind, const Float:origin[3], slot = -1, by = 0);

/** Takes away a side's mark in a slot (-1: every mark of the side). st_mark_removed is sent for each. @return how many went. */
native st_mark_clear(side, slot = -1);

/* ---- natives: spawn points and respawning (STRATEGY.txt 11) ----------------------------------- */

/**
 * A spawn point of a side: a barracks, a respawn radio or an APC (ST_SPAWN_*), where a player is put: origin (where a player
 * stands) and yaw. ent its entity, or 0. It starts not ready: st_spawn_report(h, true) once it is finished / deployed.
 * Returns its handle, 1 and up; 0 when the table is full.
 */
native st_spawn_add(side, kind, const Float:origin[3], Float:yaw = 0.0, ent = 0);

/** Takes a spawn point away (destroyed, packed up). Anyone who chose it goes back to the automatic choice. */
native st_spawn_remove(spawn);

/** A spawn point is ready (finished, deployed) or not (a frame, packed up, out of charges). */
native st_spawn_report(spawn, bool:ready);

/** A side's spawn points that a player could respawn at now, into out (at most max). Returns how many. */
native st_spawn_list(side, out[], max);

/** A spawn point's side, kind, ready state and place. 1 when there is such a point. A held zone people may pick has one too: handle ST_SPAWN_ZONES +
 * the zone's, kind ST_SPAWN_ZONE, ready while it is open. st_spawn_list does not name them: no side respawns for its zones alone. */
native st_spawn_info(spawn, &side, &kind, &bool:ready, Float:origin[3]);

/** Whether a side can respawn now: it has a ready barracks and, in the credits mode, the credits for one (or, with st_base_respawn 1, the match is not yet in play). */
native bool:st_can_respawn(side);

/** ts_strategy, for st_supply: a barracks' supplies (-1 no limit, 0 closed for spawning there) and whether its respawns cost no
 * credits. Each respawn there is told with the forward st_supply_spent(spawn). */
native st_spawn_supply(spawn, amount, bool:nocredit);
/** st_vfx: one round drawn as the vehicles' machine guns are (the Mech's bullet and ribbon), with its muzzle flash if asked. 0: not
 * drawn here, send your own tracer. */
native st_vfx_tracer(const Float:from[3], const Float:to[3], bool:flash);
/** st_supply: a side's home stock and its cap, its supply truck and the truck's cargo. 0 while the system is off. */
native st_supply_info(side, &home, &home_cap, &cargo, &truck);
/** st_supply: a barracks' stock and cap (a home barracks: the home stock). 0 while the system is off or spawn is no barracks. */
native st_supply_barracks(spawn, &amount, &cap);

/** The spawn point a player chose: its handle, or 0 for the automatic choice (the side's first ready barracks). */
native st_spawn_choice(id);

/** Chooses a player's spawn point (0: automatic): the spawn screen's pick. 1 when it is a usable point of his side, or 0. */
native st_spawn_choose(id, spawn);

/* ---- M3: the vehicles ------------------------------------------------------------------------ */

// The commander buys vehicles and approves the players' requests for one (.request <design>; STRATEGY.txt 8). The vehicles themselves
// are st_vehicles' (the ST_VEHICLES block at the end of this file: spawn, the table, seats, repair); the factory's queues, the requests,
// the designs and refits are st_factory's (the ST_FACTORY block). Purchases go through st_pool_spend(commander, cost), so the
// commander-only and empty-chair rules hold for them with nothing added here. The APC is already a spawn point kind (ST_SPAWN_APC:
// st_vehicle_deploy is its pose).

/* ---- forwards ------------------------------------------------------------------------------- */

/** The match has gone live (ST_PHASE_PLAY): the start ranking counts from. Its end is st_match_won, then ts_matchmode's tsm_match_complete. */
forward st_match_start();

/** The phase changed from old to now (ST_PHASE_*). A new match (ST_PHASE_VOTE) has cleared the buildings, trucks and spawn points: register them again. */
forward st_phase_changed(old, now);

/** Side 1's or 2's commander changed: now the new one (0: an empty chair), old the one before (0: none). By a vote, .command, .resign, a mutiny, a leave or an admin. */
forward st_commander_changed(side, now, old);

/** The AI took a side's commander's chair (on 1) or left it (0). */
forward st_ai_commander_changed(side, on);

/** A side's credit pool changed by delta, to pool. */
forward st_pool_changed(side, pool, delta);

/** The match is won: winner 1 or 2 (0 a draw), reasons the ST_WIN_* bits that decided it: every goal switched on, or ST_WIN_WIPE, or ST_WIN_TIME; under the tickets rules ST_WIN_SCORE, ST_WIN_BASE or ST_WIN_TIME (0: an admin or the core). Sent before ts_matchmode ends the round. */
forward st_match_won(winner, reasons);

/** A side's respawns stopped (open false: no ready barracks, or no credits for one; its dead wait) or run again (open true). */
forward st_respawn_state(side, bool:open);

/** A mutiny vote on a side: result 0 as starter starts it, 1 when it passed (the commander is out), -1 when it failed. */
forward st_mutiny(side, starter, result);

/** A mark was put down (or moved) in a side's slot: kind ST_MARK_*, origin its place on the floor. The hook for the AI's orders (st_units). */
forward st_mark_placed(side, slot, kind, Float:origin[3]);

/** A side's mark in a slot went: taken away by the commander, replaced by another kind, lapsed, or cleared by a new match. */
forward st_mark_removed(side, slot);

#endif

/* =================================================================================================================== */
/* ---- ST_LOADOUT'S BLOCK: the kits, the research state, the class played (st_loadout.amxx registers these, NOT the core) */
/* =================================================================================================================== */

// st_loadout (docs\STRATEGY.txt 7, 10, 11.3) registers the natives and sends the forwards of this block. Where st_loadout is
// not loaded they are unbound: give your plugin a native filter, as for the core's. The research state lives here until the
// Research Lab's plugin owns research: that plugin then calls st_research_set as each item finishes, and nothing else changes.

#if !defined ST_CORE

#include <st_kits>   // ST_RES_* (the research items), ST_GADGET_*, ST_SLOT_* and the kits table

/** Whether side 1 or 2 has finished research item (ST_RES_*) this match. Item 0: always true. */
native bool:st_research_done(side, item);

/** A side's finished research as a mask: bit (1 << item) for each item done (St_ResearchBit). */
native st_research_mask(side);

/**
 * Marks a research item finished (done true) or not for a side: the Research Lab's plugin as an item completes, an admin's
 * amx_st_research. Kept for the match (STRATEGY.txt 7: even if the lab falls); a new match (ST_PHASE_VOTE) clears it.
 * st_research_changed is sent. 1 when it changed.
 */
native st_research_set(side, item, bool:done = true);

/** A side's research item finished (done) or was taken back. */
forward st_research_changed(side, item, bool:done);

/**
 * The gadget a player's kit carries (ST_GADGET_*) and how many (amount): the demolition charges for st_build, the designator
 * and the radio for their plugins, the Engineer's ammo pack (ST_GADGET_AMMO, amount the extra clips) for ts_matchmode's
 * resupply. For the class he plays now. ST_GADGET_NONE for no kit (not a Strategy map, a class without kits).
 */
native st_kit_gadget(id, &amount = 0);

/** The armour a player's kit gives (0 none), for the class he plays now. */
native st_kit_armour(id);

/** The seconds a player has played class cls (tsm_classN, 1 and up) this match, alive in ST_PHASE_PLAY. For ranking. */
native st_class_time(id, cls);

/**
 * A living player becomes class cls (tsm_classN, 1 and up) in place, with its health, kit, tools and model: before play, or at an Armory of
 * its side, as the loadout window's Apply does. 1 when it did; 0 for a full class, or anywhere else (tsm_set_class before a spawn then).
 */
native st_class_now(id, cls);

/**
 * What a living player carries against his class's kit, from the game's own WStatus messages. extra: the first weapon of TS's that the kit has
 * not (the tools, the rocket launcher and the briefcase are nobody's fault: never one); missing: the kit's first gun or blade he has not
 * (a thrown grenade is no fault). 0 for none. Returns the weapons he owns, -1 when he has no kit class.
 */
native st_kit_look(id, &extra, &missing);

/** Whether he owns a weapon (TS's ids, 1 to 63), by the same messages. */
native bool:st_kit_owns(id, weapon);

/**
 * A living BOT armed with its class's kit where it stands: health, weapons, tools, armour and model, as class cls when that is another one
 * (0: the one it has). For st_bots: a bot that came to its side in play is armed by nobody. 1 when it did.
 */
native st_kit_give(id, cls);

/** Every weapon that is not of its kit taken off a living bot, its kit's first gun put in its hands. Returns how many. */
native st_kit_tidy(id);

/** A player was armed in Strategy as class cls (tsm_classN) on side 1 or 2: at the match going live and at each respawn. For ranking. */
forward st_class_played(id, cls, side);

/** A living player was stripped and armed again with his class's kit (an Armory, the spawn window, a class change): what another
 *  plugin had given him is gone and is its to give again (st_antiveh). */
forward st_rearmed(id);

#endif

/* =================================================================================================================== */
/* ---- ASKED OF THE CORE (ts_strategy): the building table's kind. NOT REGISTERED YET: st_loadout reads it when it is ---- */
/* =================================================================================================================== */

// st_loadout finds a side's Armories through the core's building table (st_building_register's kind). The core keeps the kind
// but has no native to read it, and does not know a frame from a finished building. These two natives are what st_loadout
// needs; until ts_strategy registers them, st_loadout's native filter leaves them unbound and no Armory is found (the kit
// window still opens at death, at spawn and on .loadout).

// The building kinds (STRATEGY.txt 5.1, in its order), the number st_build hands st_building_register as kind.
#define ST_BLD_BARRACKS     1
#define ST_BLD_REFINERY     2
#define ST_BLD_ARMORY       3
#define ST_BLD_FACTORY      4
#define ST_BLD_LAB          5
#define ST_BLD_RADAR        6
#define ST_BLD_DEPOT        7
#define ST_BLD_HELIPAD      8
#define ST_BLD_MG_TOWER     9
#define ST_BLD_ROCKET_TOWER 10
#define ST_BLD_SUPPLYDEPOT  13   // 11 and 12 are the sentry and the pad, below
#define ST_BLD_ATGUN        14   // the Anti-Tank Gun

#if !defined ST_CORE

/**
 * A building of the core's table (1 to ST_MAX_BUILDINGS, st_building_register's handle): its side, entity, kind (ST_BLD_*),
 * whether it stands, and whether it is finished (not a frame; st_building_ready). 0 when there is no such building.
 */
native st_building_info(building, &side, &ent, &kind, &bool:alive, &bool:ready);

/** st_build reports a frame finished (ready true) or a building back to a frame. A building starts as not ready. */
native st_building_ready(building, bool:ready);

#endif

/* ---- natives of st_build (st_build.amxx registers these, not the core) ------------------------ */
// A separate block: the construction kit and the build tool (held weapons the weapons engineer makes) call these. With st_build
// missing they are unbound: give the calling plugin a native filter, as for the others. The rules are docs\STRATEGY.txt 3.2 and 5.2.
#if !defined ST_CORE

/**
 * The construction kit: opens the build menu for a player, with what he may place (SETTLED: the commander the base buildings, at
 * his command truck in M1, and anything else; an Engineer the defences only, the MG Tower and the barricades), and for the
 * commander razing. The menu puts the placement ghost at his aim. @return 1 when the menu opened, 0 when he may place nothing.
 */
native st_build_menu(id);

/**
 * One stroke of the build tool (SETTLED: every player builds and repairs with it): the player works on ent, one of his side's
 * frames (building it up) or damaged buildings (repairing it), for the next 0.3 seconds, so call it at least that often while the
 * tool hits. rate is his speed in percent of an ordinary builder's (100); 0 lets st_build decide (st_build_eng_rate for an
 * Engineer, else 100). The fastest st_build_workers on one frame stack. @return 1 when the stroke counts (ent is his side's,
 * within st_eng_range, and not finished and whole), else 0.
 */
native st_build_work(id, ent, rate = 0);

/**
 * An AI soldier (its entity) or a bot at an enemy building, frame or command truck plants a demolition charge on it: a soldier one every
 * st_ai_charge_gap seconds, a bot those of its kit (st_kit_gadget). 1 when it did, 0 (out of reach, none left, three lie there already).
 */
native st_build_charge(unit, ent);

/** st_build: whether a soldier (its entity) is one of a standing Barracks' own guards (14.6): 1, else 0. */
native st_barracks_guard(ent);

/* ---- st_build's natives for the commander's top-down view (st_command.amxx calls them; docs\STRATEGY.txt 15.7) ---- */
// In the view his eyes are a camera over the map: the ghost of what he places stands at the point under his cursor, which the client
// sends (st_cmd_aim), not at his aim. Every rule of st_build holds unchanged: the commander only, at his truck, the pool, the ground.

/**
 * The point under the commander's cursor in the view (on: true), or back to his own aim (on: false, which also takes his ghost away).
 * yaw: the camera's yaw, so a ghost faces the camera as it faces the placer (a barricade across the view). The ghost moves at once.
 */
native st_build_aim(id, bool:on, const Float:at[3] = {0.0, 0.0, 0.0}, Float:yaw = 0.0);

/** Places the ghost where it stands now, every rule checked again (as the place menu's 1). @return ST_PLACE_OK when it stands, else why not. */
native st_build_place(id);

/** Takes the player's ghost away (and its place menu). */
native st_build_cancel(id);

/** Turns the player's ghost by degrees (as the place menu's 2 and 3: 15 a step). */
native st_build_turn(id, degrees);

/**
 * The player's ghost now: kind (ST_KIND_*), where it stands, its yaw, the verdict (ST_PLACE_*; a moment's cooldown reads as OK), its cost,
 * its footprint's half length and width, the kind's name and the verdict's words. @return 1 when a ghost stands, 0 none.
 */
native st_build_ghost(id, &kind, Float:origin[3], &Float:yaw, &why, &cost, &Float:hx, &Float:hy, name[], nlen, reason[], rlen);

/** Asks to raze the side's building, frame or barricade standing at a point (the raze menu opens: the commander confirms). 1 when one was found. */
native st_build_raze_at(id, const Float:at[3]);

/** A side's research now: the item under way (0 none), its progress in percent, its name. @return the item. */
native st_build_research(side, &percent, name[], len);

/* ---- st_build's command truck (M3, second pass; STRATEGY.txt 8.8) ----
 * The command truck is reTS's h9_veh_truck, made through st_vehicles at each base's spot as a match begins (st_truck_vehicle 1; M1's static
 * truck stands in where no vehicle can be made). It is the side's st_truck (st_truck_register / _alive / _ent), deployed at the start. Only
 * the commander drives it (h9_veh_driver keeps its driver's seat for him) and deploys or packs it up (.deploy, .undeploy, st_truck_deploy,
 * the build menu's Command page), st_truck_deploy seconds each way. Deployed it is the HQ (the command view, the build area's centre, the
 * income: st_truck_report) and holds still; packed up it drives and is none of those. include\st_factory.inc has ST_TRUCK_* and the rules. */

/** A side's command truck's state: ST_TRUCK_DRIVING, _DEPLOYING, _DEPLOYED or _UNDEPLOYING (M1's static truck: deployed); -1 none standing. */
native st_truck_state(side);

/** A new command truck for a side with none standing (st_win_truck 0: st_factory's purchase, 8.8), packed up at origin. Its entity, or 0. */
native st_truck_rebuild(side, const Float:origin[3], Float:yaw);

#endif

// The kinds st_build gives the core's building table for the match mode's own pieces an Engineer places from the construction
// kit (ts_matchmode's sentry turret and transporter pad), beside the ST_BLD_* above, so that the radar shows them. They are
// defences, not base buildings: the core leaves them out of st_win_buildings and st_building_count (St_WinKind; 13.1).
#define ST_BLD_SENTRY       11
#define ST_BLD_PAD          12

/* =================================================================================================================== */
/* ---- ST_COMMAND'S BLOCK: the commander's top-down view (st_command.amxx registers these, NOT the core; STRATEGY.txt 15.7) */
/* =================================================================================================================== */

// st_command puts the commander in his RTS view at his truck (the use key on it, st_command_view), holds his body there, sends his
// client the view's feed (H9StCmd) and takes the view's commands (st_cmd_cam, st_cmd_aim, st_cmd_place, st_cmd_cancel, st_cmd_turn,
// st_cmd_raze, st_cmd_mark, st_cmd_unmark), checking each. Where st_command is not loaded these are unbound: give your plugin a
// native filter, as for the core's.
#if !defined ST_CORE

/** Whether a player is in his top-down view now. */
native bool:st_in_command_view(id);

/** The point the player's camera looks at in the view (its middle on the ground). 1 while he is in it, else 0. */
native st_command_view_at(id, Float:origin[3]);

/** A commander went into his top-down view (on true) or out of it (on false: by choice, death, losing the chair, the match's end). */
forward st_command_view(id, bool:on);

#endif

/* =================================================================================================================== */
/* ---- ST_UNITS' BLOCK: the AI as units (st_units.amxx registers these, NOT the core; docs\STRATEGY.txt 14) ---------- */
/* =================================================================================================================== */

// st_units owns the order layer over the side's msscript faction soldiers and RCBots; human players are never units. A unit is its
// entity index (a bot's player id, a soldier's edict). The order kinds (ST_ORDER_*), the unit kinds (ST_UNIT_*), the answers, the
// reasons an order ends (ST_END_*), the dot kinds and the plain rules are include\st_units.inc. Where st_units is not loaded these
// natives are unbound: give your plugin a native filter, as for the core's. Board, unload and build are part of the contract now and
// answer ST_ORDER_NOT_YET until M3.
//
// The commander's view (client.dll) asks through console commands, not natives: st_sel_box <x1> <y1> <x2> <y2> [mode] [kinds] (the
// floor rectangle under a box drawn on the screen), st_sel_pick <x> <y> [z] [mode], st_sel_all, st_sel_group <g>, st_sel_clear,
// st_group_save <g>, st_mark_group <g>, st_order <kind> [x y z | aim | mark] [target]; st_units answers with the message H9StUnits
// (st_units.sma's header has its bytes). A mark the view places (st_mark_placed, kind 1 attack, 2 move, 3 defend) orders the
// commander's selection, or the group st_mark_group chose.

#if !defined ST_CORE

#include <st_units>

/** A side's units (entity indexes) of the kinds asked for (ST_UNIT_* bits). Returns how many were written. */
native st_units_list(side, units[], max, kinds = ST_UNIT_ANY);

/** A unit's side, order (ST_ORDER_*, 0 none), the order's point on the floor and its groups (St_GroupBit bits). Returns its kind (ST_UNIT_*), 0 for no unit. */
native st_unit_info(unit, &side, &order, Float:point[3], &groups);

/**
 * ALL ATTACK (14.3): an attack mark at the point, and every AI unit of the side goes there whatever its order (St_AllTakes: not the barracks'
 * guards, an Officer's squad, Engineers at a building, supply truck drivers). by: the commander who asked, told how many go. Nothing is asked
 * again: the caller has the commander confirm. Returns how many go, -1 when no mark could be put down.
 */
native st_order_all_attack(side, by, const Float:at[3]);

/**
 * Gives a unit an order (STRATEGY.txt 14.3), only in ST_PHASE_PLAY:
 *   ST_ORDER_MOVE, ST_ORDER_DEFEND   origin the point (the floor under it is used)
 *   ST_ORDER_ATTACKMOVE              origin a point, or target a zone handle (its middle; its radius the leash)
 *   ST_ORDER_ATTACK                  target an enemy st_building or turret (the truck too); 0: the one at origin
 *   ST_ORDER_CAPTURE                 target a zone handle; 0: the zone origin lies in
 *   ST_ORDER_HOLD                    where the unit stands; origin is not read
 *   ST_ORDER_FOLLOW                  target a living player of the unit's side
 *   ST_ORDER_RELEASE                 back to its own play
 *   ST_ORDER_BOARD, _UNLOAD, _BUILD  M3: ST_ORDER_NOT_YET
 * The order it had ends as ST_END_REPLACED. @return ST_ORDER_GIVEN, ST_ORDER_REFUSED or ST_ORDER_NOT_YET.
 */
native st_unit_order(unit, kind, const Float:origin[3], target = 0);

/** The player who has the say over a unit now: whoever gave the order it has, or the Officer it follows (.follow). 0: nobody, or the mode. While it is
 *  somebody, st_unit_order refuses the AI commander (st_aicmdr). */
native st_unit_person(unit);

/** As st_unit_order, given by a player (who has the say over it until it is done or released). */
native st_unit_order_by(id, unit, kind, const Float:origin[3], target = 0);

/** A bot that follows a player (ST_ORDER_FOLLOW) stands at this floor point instead of anywhere near him (has false: anywhere again), and shoots
 *  first at foe, an entity it sees (0 none). Say it again as he moves: at most once a second is read. 1 taken. Needs rcbot's CHANGE 65. */
native st_unit_spot(unit, bool:has, const Float:spot[3], foe = 0);

/** The player whose Officer a bot follows (.follow), 0 none. */
native st_unit_officer(unit);

/**
 * A player's order to the AI near (STRATEGY.txt 14.13), at most st_ai_own_orders (4), within 1200: what is ST_NEAR_FOLLOW, _HOLD, _ATTACK (what the player
 * looks at: an enemy building, a zone, else the ground there), _BUILD (the nearest unfinished building), _BOARD (into the player's vehicle), _OUT (out of
 * it), _BACK (the commander has them again). Those that follow the player's orders already are taken first. Bots and soldiers.
 * @return how many take it, bots how many of them are bots (the rest are soldiers); 0: why holds a line for the player.
 */
native st_near_order(id, what, why[], len, &bots = 0);

/** How many AI near would take such an order now, bots of them bots; mine: how many have this player's order. */
native st_near_count(id, &mine, &bots = 0);

/** The AI soldiers that ride in a vehicle's passenger seats (they hold none of st_vehicle_seat's); put_out: they get out, and the one at its gun: how many. */
native st_riders(veh, bool:put_out = false);

/** Whether an AI soldier could man the vehicle's turret gun now (8.10.10; needs the mp.dll with h9_veh_aigunner). */
native bool:st_gun_free(veh);

/** The AI soldier at a vehicle's turret gun (its entity), 0 none. */
native st_gun_man(veh);

/** st_duty: 1 while a duty holds this bot (a Medic on the way to the wounded, an Engineer to what is damaged): the AI commander gives it no order. */
native st_duty_has(unit);

/** st_duty: the place (a zone, ore node or base, as the map shows them) nobody of the side has had in sight for the longest time, 90 seconds at least:
 * its number, 0 none. from, far: where somebody would set out and how far he may go; skip: a place not to be named. Never one of the side's own, one a
 * Recon is on his way to, or one an enemy tower the side knows of reaches. at: where; age: seconds since anybody saw it. Needs st_duty 1. */
native st_duty_unseen(side, const Float:from[3], far, skip, Float:at[3], &age);

/** st_duty: seconds since anybody of the side had that place in sight; who asks has somebody on the way there, so no Recon goes too. */
native st_duty_looked(side, place);

/** Makes a side's group (1 to ST_GROUPS) exactly these units (others' are skipped). Returns how many are in it. */
native st_group_set(side, group, const units[], n);

/** A side's group: its units (entity indexes). Returns how many were written. */
native st_group_get(side, group, units[], max);

/** Gives every unit of a side's group an order, as st_unit_order. Returns how many took it, or ST_ORDER_NOT_YET. */
native st_group_order(side, group, kind, const Float:origin[3], target = 0);

/** A commander's selection (entity indexes). Returns how many were written. */
native st_units_selected(id, units[], max);

/** Sets a commander's selection from a list of units (ST_SEL_REPLACE, _ADD or _TOGGLE), at most st_select_max. Returns how many are selected. */
native st_units_select(id, const units[], n, mode = ST_SEL_REPLACE);

/** A side's n-th order dot (0 to 7): the point of its units' orders, the near ones of one kind merged. Returns its kind (ST_DOT_*), 0 for none. st_radar sends them. */
native st_order_dot(side, n, Float:origin[3]);

/** A unit's order ended: kind the order (ST_ORDER_*), reason why (ST_END_*). A done move, attack or capture leaves the unit holding there. */
forward st_unit_order_end(unit, kind, reason);

#endif

/* =================================================================================================================== */
/* ---- ST_VEHICLES' BLOCK: the ground vehicles (st_vehicles.amxx registers these, NOT the core; docs\STRATEGY.txt 8) ---- */
/* =================================================================================================================== */

// The vehicles are reTS entities (dlls\h9_vehicle.cpp: h9_veh_tank, h9_veh_apc, h9_veh_truck, h9_veh_buggy, h9_veh_arty): reTS drives them, seats the crews, fires
// the guns, takes the damage by facing and leaves the wrecks. st_vehicles makes them, keeps the match's table (handles 1 to ST_VEH_MAX),
// hands seats to bots, takes the Sapper's Torch's repair strokes and tells the other plugins what happens. Where st_vehicles is not
// loaded these natives are unbound: give your plugin a native filter, as for the core's.
//
// BOARDING, THE CONTRACT FOR ST_UNITS (14.3, ST_ORDER_BOARD and _UNLOAD; live from M3's second pass): st_units walks a unit to the
// vehicle and seats it with st_vehicle_board(unit, ent, seat): an RCBot is a player, and takes the seat st_factory.inc's St_AiSeat picks
// (passengers first, the APC's seats 3 to 8 and the truck's 3 and 4, then the gunner's seat 2, then a gun of his own, the tank's 3; never
// the driver's in this pass); it gets out with st_vehicle_unboard(unit) at its unload point or on the order. In a seat the patched rcbot
// (CHANGE 31) rides as a passenger, and as a gunner aims the seat's gun at the enemies it sees and fires. An msscript soldier is not a
// player: st_vehicle_board answers 0 for it and st_units refuses the order (msscript's soldier would need an order of its own that parks
// and hides its body: a later pass). A unit's seat is read back with st_vehicle_seat. h9_veh_driver keeps a driver's seat for one player
// (the command truck's for its commander).

/* st_seats.amxx (8.14): people and bots share a vehicle's seats. */
/** Who sits in a seat (1..8): a player, 0 nobody, -1 a soldier. */
native st_seat_holder(ent, seat);
/** id takes the seat a bot or soldier of his side holds (0: the best such). 1 when he sits there. */
native st_seat_take(id, ent, seat = 0);
/** Every bot and soldier out of the vehicle (0: id's own). How many seats were freed. */
native st_seat_bots_out(id, ent, &bots = 0);
/** id calls the AI near the vehicle to its free seats behind the wheel: bots to any, soldiers as passengers. How many come. */
native st_seat_call(id, ent);
/** The same for the vehicle id sits in, stands beside or left last nearby, at most `most`; why: a line for the player when nobody comes. */
native st_seat_call_near(id, most, why[], len, &bots = 0);
/** The bots of his own squad (st_party) near the vehicle he sits in take its free seats; nobody else is asked or told. Returns how many come. */
native st_seat_call_party(id, ent);
/** A bot called to a vehicle or just put out of one: leave it alone. */
native st_seat_busy(bot);

/** st_party (STRATEGY.txt 14.17): the players' squad a player or bot is in, 1 to ST_PARTIES of his own side; 0 none. */
native st_party_of(id);
/** st_party: the person who leads his squad (himself, perhaps); 0: he is in none. */
native st_party_leader(id);
/** st_party: everybody in his squad, himself too, people and bots. Returns how many were written, 0 when he is in none. */
native st_party_list(id, ids[], max);
/** st_party: whether a person may come back at his squad now: ST_PBK_* (st_party.inc; 0 also without st_party). lead: beside whom: the person who
 * leads it, or a bot of it when he leads it himself. */
native st_party_back(id, &lead);

#define ST_VEH_TANK     1
#define ST_VEH_APC      2
#define ST_VEH_TRUCK    3
#define ST_VEH_BUGGY    4   // the light buggy (M3's third pass): driver, a gunner on its MG and a passenger beside the driver, all seats open
#define ST_VEH_ARTY     5   // the self-propelled artillery (8.4): deploys, fires on an arc at its gunner's aim or the side's marks
#define ST_VEH_HELI     6   // the helicopter (M4, reTS TYPE_HELI h9_veh_heli)
#define ST_VEH_WALKER   7   // the Mech walker (8.5): st_mech.amxx's h9_veh_walker, no reTS entity; its pilot is a player wearing the Mech
#define ST_VEH_GUNSHIP  8   // the gunship (8.16, reTS TYPE_GUNSHIP h9_veh_gunship): flies as the helicopter does, and fights
#define ST_VEH_SUPPLY   9   // the supply truck (11.5, reTS h9_veh_supply); without it in mp.dll the command truck's body serves
#define ST_VEH_VTOL     10  // the VTOL gunship (8.11.9, reTS TYPE_VTOL h9_veh_vtol): a pilot with rocket pods, a gunner with the nose cannon
#define ST_VEH_TYPES    10  // the types there are
#define ST_VEH_MAX      64  // vehicles in the table at once, wrecks included
#define ST_VEH_SEATS    8   // the most seats a vehicle has (the APC)

#if !defined ST_CORE

/**
 * Makes a vehicle: type "tank", "apc", "truck", "buggy", "arty" or "walker" (or its classname), side 0 (neutral: anyone may climb in), 1 or 2, standing at origin
 * (on the floor) facing yaw. design: the factory's hook, "key value" words over the stock design (STRATEGY.txt 8.9): hull <health>,
 * plates <front> <side> <rear>, power <engine power>, weight <tons>, maxweight <tons>, top <the chassis's top speed>, design <a name, one
 * word>; "" the stock design.
 * Only on a Strategy map. @return its entity, 0 when it could not be made (not Strategy, st_vehicles 0, reTS refused it).
 */
native st_vehicle_spawn(const type[], side, const Float:origin[3], Float:yaw = 0.0, const design[] = "");

/** Takes a vehicle away now (a wreck too), its crew put out beside it first. 1 when ent was a vehicle. */
native st_vehicle_despawn(ent);

/**
 * A vehicle that was made neutral (side 0) goes to a side: 1 when it is that side's now, 0 when it is another side's, or in another side's hands. A
 * neutral one is also the side's whose crew sits in it, and nobody's again a minute after the last one left. Not a walker, not a wreck.
 */
native st_vehicle_claim(ent, side);

/** The highest handle in the table (handles run 1 to it); 0 for none. */
native st_vehicle_max();

/**
 * A vehicle of the table: its entity, type (ST_VEH_*), side, whether it stands (false: a wreck), the seats taken (a bit each, bit 0
 * seat 1), its health (hull and armour left) and their whole. 0 when the handle holds none.
 */
native st_vehicle_info(handle, &ent, &type, &side, &bool:alive, &crew, &Float:health, &Float:maxhealth);

/** The handle of a vehicle's entity, 0 for none. */
native st_vehicle_of(ent);

/** A side's vehicles (0: every side's), standing ones unless wrecks, as entities into out (at most max). Returns how many. */
native st_vehicle_list(side, out[], max, bool:wrecks = false);

/**
 * Seats a player in a vehicle (a bot by st_units, a test): seat 1 to 8, or 0 the free one nearest him. Not an enemy's vehicle (unless
 * st_veh_steal 1), not a wreck. Only players: an msscript soldier answers 0 in this pass. @return 1 when he sat.
 */
native st_vehicle_board(id, ent, seat = 0);

/** Puts a player out of his seat, beside the vehicle. 1 when he was in one. */
native st_vehicle_unboard(id);

/** The vehicle a player sits in (0 none) and his seat in it, 1 to 8. */
native st_vehicle_seat(id, &seat = 0);

/**
 * One stroke of the Sapper's Torch on a vehicle (st_tools calls it for every stroke on one): the player repairs his side's vehicle at
 * st_repair_rate_vehicle hp a second (an Engineer st_build_eng_rate times as fast), the hull first, then the most worn armour; only
 * in play. @return 1 when the stroke counted.
 */
native st_vehicle_repair(id, ent);

/**
 * Deploys a vehicle (on) or packs it up: the APC's deployed pose (it cannot move: the mobile spawn's, 11.2), the command truck held
 * still; the artillery lowers its legs over st_arty_deploy seconds, and only standing still (8.4). 1 when ent was a vehicle.
 */
native st_vehicle_deploy(ent, bool:on);

/**
 * A vehicle action for a seated player, as his keys do it (the menus' hook; 8.10.11). action, with arg:
 *   "deploy"  ""  toggle, "1" deploy, "0" pack up: the artillery, by its driver or gunner (Q in the seat)
 *   "target"  ""  or "next": the artillery gunner's next target (attack2 in the seat): his own aim, then each of the side's marks;
 *             "aim" his own aim; "0".."7" the side's mark in that slot (st_mark_info), if it is one he may fire at
 *   "group"   ""  the next of his seat's weapon groups (F in the seat; 8.9.6), "1" attack fires the first weapon, "2" the second,
 *             "3" both (attack2 the other / the second)
 *   "restart" ""  the driver turns the starter of a stalled engine (it also turns by itself every 1.2 s once st_veh_stall_time is over)
 * @return 1 when he sits in a vehicle (what came of it is the vehicle's: see st_vehicle_state).
 */
native st_vehicle_act(id, const action[], const arg[] = "");

/**
 * A vehicle's state for the menus: deploy 0 travelling, 1 deploying, 2 deployed, 3 packing up (the APC and the truck: 0 or 2 at once);
 * marks the side's marks its artillery may fire at now. 1 when ent was a vehicle.
 */
native st_vehicle_state(ent, &deploy, &marks = 0);

/*
 * THE MECH WALKER (8.5; st_mech.amxx registers these, library "st_mech"). st_vehicles' own natives take walkers too (st_vehicle_spawn
 * "walker", st_vehicle_board, st_vehicle_unboard, st_vehicle_despawn, st_vehicle_repair, st_vehicle_rearm), so a plugin rarely needs these.
 */
/** A new walker of a side standing at origin (on the floor) facing yaw. Its entity (h9_veh_walker), 0 none. */
native st_walker_spawn(side, const Float:origin[3], Float:yaw = 0.0);
/** He climbs into that walker (he IS the Mech until he climbs out). 1 when he did. */
native st_walker_board(id, ent);
/** He climbs out of his walker, beside it. 1 when he was in one. */
native st_walker_leave(id);
/** The walker taken away now, its pilot put out first. 1 when ent was a walker. */
native st_walker_remove(ent);
/** A standing walker's rounds and rockets refilled by that share of a full load. 1 when it took any. */
native st_walker_rearm(ent, Float:share);
/** What is left of a walker's rounds and rockets, piloted or not, per cent of a full load: three quarters the M60E3's, one the launcher's. -1: no walker. */
native st_walker_ammo(ent);
/** A walker repaired by amount (a standing one's health, a piloted one's pilot's), to its full. The health it took. */
native Float:st_walker_repair(ent, Float:amount);

/**
 * Rearms a vehicle (8.9.4): each weapon's ammunition by share (0 to 1) of a full load, at least a round, never past full (a walker's rounds
 * and rockets too). st_factory does it on a depot's or a factory's pad (st_veh_rearm a second). 1 when ent was a vehicle.
 */
native st_vehicle_rearm(ent, Float:share);

/**
 * Whether a model fits a vehicle type's profile (st_vmod.amxx, library "st_vmod"; docs\strategy\STRATEGY_VEHICLE_MODELS.txt): the bone
 * controllers, sequences, size and the points the type table puts in the model's space. type is st_vehicles' 1 tank 2 apc 3 truck 4 buggy
 * 5 arty 6 heli; wreck checks a wreck model. @return 1 when it may be used; reason holds the first misfit (0) or the first warning (1).
 */
native st_vmodel_check(const path[], type, bool:wreck, reason[], len);

/** The n-th look the designer offers (from 1; st_veh_looks_<type>, read while the map loads): its type (as above), name and model. 0: no more. */
native st_vmodel_look(n, &type, name[], nlen, path[], plen);

/** Puts the n-th look on a vehicle of its type; its box, guns and seats stay. 1 when it wears it. */
native st_vmodel_put(ent, n);

/**
 * A design as the server sees it for this player's side (st_factory.amxx): design is the d[ST_DES_CELLS] the St_Design* stocks of
 * <st_factory> take. cost: its price with the map's multipliers (st_veh_cost_*); secs: its build time; refit: the difference to pay
 * to refit the vehicle of his last .refit to it (while he is still at it), else -1. @return the ST_DCHK_* verdict (ST_DCHK_CHASSIS
 * also for a player with no side; cost and secs are 0 then).
 */
native st_design_quote(id, const design[], &cost, &secs, &refit);

/** Repairs a vehicle by hp (the hull first, then the most worn armour; a walker's health): a depot's, a script's. 1 when ent was one. */
native st_vehicle_fix(ent, Float:hp);

/**
 * A vehicle's state for the menus and the HUDs (8.9.2, 8.9.4, 8.9.5): its heat (0 to 100), whether its engine is stalled, whether it is
 * overheated, and each weapon's rounds left (ammo[0..3], by the type's weapons; 0 past them). 1 when ent was a vehicle.
 */
native st_vehicle_status(ent, &Float:heat, &bool:stalled, &bool:overheated, ammo[4]);

/** A vehicle is in the table: made by st_vehicle_spawn, an admin's amx_st_vehicle, or the map. */
forward st_vehicle_spawned(ent, type, side);

/** A vehicle was destroyed: killer the player whose hit finished it (0: none known). Its crew died with it unless st_veh_crew_dies 0. */
forward st_vehicle_destroyed(ent, type, side, killer);

/** A player took a seat (in true) or left it (in false: by choice, death, a switch, the vehicle's end). seat 1 to 8. */
forward st_vehicle_crew(ent, id, seat, bool:in);

/** A kill made from a vehicle's seat: killer the crewman who fired (or drove), victim the player killed. */
forward st_vehicle_kill(ent, killer, victim);

#endif

/* =================================================================================================================== */
/* ---- ST_FACTORY'S BLOCK: the factory's queues, requests, designs, refits (st_factory.amxx registers these; STRATEGY.txt 8.2, 8.9) */
/* =================================================================================================================== */

// st_factory builds the side's vehicles at its finished Vehicle Factories from the side's library of designs (include\st_factory.inc: the
// parts, the stock designs, every rule), paid by the commander; players request, the commander approves in one key (.approve, .deny, his
// menu), the vehicle is reserved for its requester for st_veh_reserve seconds. Where st_factory is not loaded these are unbound: give your
// plugin a native filter, as for the core's.

#include <st_factory>

#if !defined ST_CORE

/** The requests waiting on a side for its commander. */
native st_request_count(side);

/** A side's n-th waiting request (0 the oldest): who asked, the design's name, its cost (a refit's: the difference). 1 when there is one. */
native st_request_info(side, n, &player, name[], len, &cost);

/** The commander answers his side's n-th request: ST_ANSWER_DENY, _APPROVE (paid and queued for the requester) or _SAVE (approved, and
 * his own design saved to the library). 1 when it was answered (an approval the pool cannot pay stays waiting). */
native st_request_answer(id, n, answer);

/** A player asked for a vehicle or a refit (cost the credits it would take). */
forward st_vehicle_requested(side, player, cost);

/** A factory's vehicle rolled out on its pad: requester the player it is reserved for, 0 the commander's own. */
forward st_vehicle_built(ent, side, requester);

#endif

/* =================================================================================================================== */
/* ---- ST_MEDIC'S BLOCK: the Medic's medpack (st_medic.amxx registers these, NOT the core; STRATEGY.txt 10.3) -------- */
/* =================================================================================================================== */

// st_medic owns every rule of a heal with the medpack (weapon 49 of H9's reTS, TSW_MEDPACK; only on h9_st_ maps): whom a Medic may heal,
// how much, the channel (st_medpack_channel seconds, broken off when the two move apart or the medic takes a hard hit), the charges and
// the cooldown, the Armory's refill, and the bots' own heals. The medpack's left button heals the teammate it points at, its right button
// the medic himself at st_medpack_self percent; the teammate E context menu calls st_medpack_heal. Where st_medic is not loaded these are
// unbound: give your plugin a native filter (match "st_medpack_" before a general "st_" so the rest of your plugin stays live).

#if !defined ST_CORE

/** Starts a heal of target by medic (target == medic: his own, at st_medpack_self percent). The medic is told why when refused, and
 * hears the medpack's buzz. 1 when the heal started (its channel runs; the health comes at its end). */
native st_medpack_heal(medic, target);

/** Whether medic could start a heal of target now (the same checks as st_medpack_heal, nothing said, nothing started): 1 or 0. For a
 * menu that shows "Heal" only when it would work. */
native st_medpack_can_heal(medic, target);

/** A medic's charges left (0 for anyone but a Medic of a Strategy match), and in max the most he carries. */
native st_medpack_charges(id, &max = 0);

/** Gives a medic his charges back to the full (an Armory's resupply, an admin). 1 when he is a Medic. */
native st_medpack_refill(id);

/** A heal landed: medic healed target (his own: target == medic) by hp. */
forward st_medpack_healed(medic, target, hp);

#endif

/* =================================================================================================================== */
/* ---- ST_SENTRY'S BLOCK: the Engineer's sentry turret (st_sentry.amxx registers these, NOT the core; STRATEGY.txt 5.1) */
/* =================================================================================================================== */

// st_sentry owns Strategy's sentry turret: a copy of ts_matchmode's .turret (its model, aim, fire, damage, repair and destroy) under
// Strategy's rules. An Engineer carries sentry KITS (st_sentry_carry), placed through the construction kit's ghost (st_build calls
// st_sentry_place); E on a sentry is its context menu (repair, pick up, scrap). Where st_sentry is not loaded these are unbound: give your
// plugin a native filter (match "st_sentry_" before a general "st_").

#if !defined ST_CORE

/** Stands one of id's kits as a sentry of side at org facing yaw (st_build's ghost, every rule of its already checked); cost is what the
 * side paid, for a scrap's refund. The sentry's entity, 0 when refused (no kit, not an Engineer); he is told why. */
native st_sentry_place(id, side, const Float:org[3], Float:yaw, cost);

/** The sentry kits id carries (0 for anyone but an Engineer of a Strategy match). */
native st_sentry_kits(id);

/** An Armory's restock: id's kits back up to st_sentry_carry less the sentries he has standing. How many were given. */
native st_sentry_restock(id);

/** 1 when ent is a standing sentry of st_sentry's. */
native st_sentry_is(ent);

/** A stroke of the Sapper's Torch on a sentry (st_tools): its repair, by anyone of its side. 1 when it counted. */
native st_sentry_torch(id, ent);

/** The player whose sentry this is, 0 when it is none of st_sentry's. */
native st_sentry_owner(ent);

/** id packs up his own sentry, within 128 of it, into his kits with its health: the same as E on it and Pick up, with the same refusals (below
 * st_sentry_scrap_below percent, four kits already). 1 when he did. */
native st_sentry_pickup(id, ent);

#endif

/* =================================================================================================================== */
/* ---- ST_TPAD'S BLOCK: the teleporter kit (st_tpad.amxx registers these, NOT the core; STRATEGY.txt 5.1b) */
/* =================================================================================================================== */

// st_tpad owns who carries ts_matchmode's transporter pads on a Strategy map: two a player a life, free for Combat Engineers, taken at an
// Armory by anyone. Match "st_tpad_" before a general "st_" in a native filter.

#if !defined ST_CORE

/** 1 while the teleporter kit is in play (st_tpad 1, the pads on); 0: a pad is an Engineer's, under his feet, from the pool. */
native st_tpad_on();

/** The teleporters id carries. */
native st_tpad_kits(id);

/** Lays one of id's as a pad of side at org (st_build's ghost, every rule of its already checked). Its entity, 0 when refused; he is told why. */
native st_tpad_place(id, side, const Float:org[3]);

/** An Armory's restock: a Combat Engineer's back up to st_tpad_carry less those standing. How many were given. */
native st_tpad_restock(id);

/** A stroke of the Sapper's Torch on a pad, by anyone of its side (st_tpad_torch_rate). 1 when it lacked health. */
native st_tpad_torch(id, ent);

#endif

/* =================================================================================================================== */
/* ---- THE AI COMMANDER'S BLOCK (STRATEGY.txt 3.8): its hands, and tables read as data. Each native is registered by the plugin named. */
/* =================================================================================================================== */

// st_aicmdr.amxx plays the chair the AI holds through these. The st_ai_* ones answer a refusal for a side whose chair the AI does not
// hold, and keep every rule, price and limit of a human commander.

#if !defined ST_CORE

/** st_radar: whether a side sees a player or an AI soldier (an entity) now (its own always; an enemy spotted within st_spot_hold), an enemy vehicle (st_vehicles' handle),
 * whether it has found an enemy building (the core's handle) or an enemy's command truck (foe: that side's; 0: any). What its radar shows, nothing more. */
native bool:st_side_sees(side, player);
native bool:st_side_sees_vehicle(side, handle);
native bool:st_side_knows_building(side, building);
native bool:st_side_knows_truck(side, foe = 0);

/** st_build: may the AI's side place a kind (ST_KIND_*) here; commit: the frame stands and is paid. ST_PLACE_OK or the first refusal. */
native st_ai_place(side, kind, const Float:origin[3], Float:yaw, bool:commit);

/** st_build: the AI's side razes a finished building of its own (ent its entity), as a human commander does (3.4). 1 when it began. */
native st_ai_raze(side, ent);

/** st_build: starts a research item (ST_RES_*) for the AI's side. ST_PLACE_OK, _CREDITS, or _NEEDS. */
native st_ai_research(side, item);

/** st_build: deploys the AI side's command truck where it stands, or packs it up. ST_TDEP_OK, or why not. */
native st_ai_truck(side, bool:deploy);

/** st_build: the bot that may take the command truck's wheel while the AI commands (0 nobody). */
native st_ai_truck_driver(side, id);

/** st_build: a building kind's name, price, cap (0 none) and half length and width. 0 for no such kind. */
native st_build_kind(kind, name[], len, &cost, &cap, &Float:hx, &Float:hy);

/** st_build: how many of a kind a side has standing (frames too); frames: how many frames it has in all. */
native st_build_count(side, kind, &frames);

/** st_build: a research item's name, price, seconds and the item it needs (0 none). 1; -1 for one not offered; 0 past the last. */
native st_research_item(item, name[], len, &cost, &secs, &need);

/** st_squads: a squad for the AI's side. ST_SQUAD_OK, or why not. */
native st_ai_squad(side);

/** st_squads: squad soldiers alive, squads queued, the soldiers' cap (0: squads are off), a squad's price and size. */
native st_squad_state(side, &alive, &queued, &most, &cost, &size);

/** st_factory: how many designs a side may order from: the stock ones and its library. */
native st_ai_design_count(side);

/** st_factory: design n (1 and up): its name, chassis (ST_CH_*), price, how many of the chassis the side has or builds, and how many orders of
 * the side wait or are built. ST_FAC_OK when it could be ordered now but for the credits, else why not. */
native st_ai_design(side, n, name[], len, &chassis, &cost, &have, &queued);

/** st_factory: the AI's side orders design n, paid from its pool. ST_FAC_OK, or why not. */
native st_ai_order(side, n);

/** st_factory: as st_ai_order, but a stock design is fitted for the enemy the side has met: armour, air and foot how many of each it has seen
 * lately. money: the most the fitted one may cost, else the stock one is ordered. name and cost: of what was ordered. */
native st_ai_order_for(side, n, armour, air, foot, money, name[], len, &cost);

/** st_factory: the AI answers its side's n-th waiting request (ST_ANSWER_DENY or _APPROVE). 1 when it was answered. */
native st_ai_answer(side, n, answer);

/** st_aicmdr: writes a line to the AI's log (st_ai_log 1). */
native st_ai_log(side, const text[]);

/** st_aicmdr: what 0 to 7 its counts this match (frames placed, items researched, squads and vehicles ordered, operations, won, failed,
 * stalls), 8 its operation's stage (ST_AIO_*), 9 how hard it is pressed (0 to 100). */
native st_ai_state(side, what);

/** st_aicmdr: the map's n-th bridge (from 1), found on its drive net: the middle of its deck at a standing man's height, and the way over it in
 * degrees (either way). 0 when there is no such one. */
native st_ai_bridge(n, Float:at[3], &Float:yaw);

/** st_aicmdr: 1 when a point lies on one of the ways the side's vehicles take out of its base, or nearer than room to its middle line. */
native st_ai_on_way(side, const Float:at[3], room);

/** st_aicmdr: the spawn point a dead bot of an AI-led side is wanted at (st_ai_spawns): near a place under attack, the attack's target or, for an
 * Engineer, a frame that waits. 0: the one nearest the front, and always for a person. st_loadout asks. */
native st_ai_spawn(id);

/** st_aicmdr: the held zone a dead bot of an AI-led side is wanted at instead of its spawn point (st_zone_spawns), because that is much nearer to
 * where he is needed; 0: none, and always for a person. ts_strategy asks as it places him. */
native st_ai_zone(id);

/** st_aicmdr: what an AI-led side's bots should answer with their classes (st_ai_classes): enemy armour, aircraft and men on foot seen lately,
 * and whether it attacks a building. 0, and nothing set: a person leads it, or st_ai_classes 0. */
native st_ai_met(side, &armour, &air, &foot, &siege);

/** st_lance: the AI's side fires the Orbital Lance at a point. ST_LANCE_OK, or why not. */
native st_ai_lance(side, const Float:at[3]);

#endif

/* ---- the supply system (st_supply.amxx, STRATEGY.txt 11.5) -------------------------------------------------------------------- */

/// While st_supply is on a respawn takes supplies, not credits (st_supply_charge_credits 1: both).
stock bool:st_supplies_pay()
{
	return get_cvar_num("st_supply") != 0 && get_cvar_num("st_supply_charge_credits") == 0;
}

/// The credits the pool keeps back for respawns (st_respawn_reserve): none while supplies pay for them.
stock st_reserve_now()
{
	return st_supplies_pay() ? 0 : max(get_cvar_num("st_respawn_reserve"), 0);
}

#if !defined ST_CORE
/// What the side's pool lacks for a price above the respawn reserve: 0 when it can pay (St_CanSpend's rule).
stock st_credits_short(side, cost)
{
	return cost > 0 ? max(cost + st_reserve_now() - st_pool_get(side), 0) : 0;
}

/*
 * A "place" is a building handle (st_building_info's) of a barracks, a factory or a helipad; place 0 is the home stock. A place
 * inside the home base draws from the home stock (home 1) and needs no delivery. Every native answers 0 while the system is off.
 */
native st_spawn_ent(spawn);                                      // ts_strategy: the entity a spawn point stands for, 0 none
native st_supply_places(side, places[], max);                    // how many places (home not listed)
// used: spent there in the last 180 s; coming: loads already on the way
native st_supply_place(place, &side, &kind, &amount, &cap, &used, &coming, &bool:home, Float:at[3]);
native st_supply_trucks(side, ents[], max);                      // living supply trucks
native st_supply_truck(ent, &load, &cap, &driver, &from, &to);   // driver: a player, a soldier's entity, 0 none; to -1: no order
// 1 taken. truck 0: any idle one; from 0: home. A truck a player drives keeps the order and shows it to him. It ends on delivery,
// loss or after 180 s
native st_supply_order(side, truck, from, to, amount);
native st_supply_truck_buy(side);                                // another truck at home from the pool; 1 ok
native st_supply_danger(side, place, percent);                   // 0..100, forgotten after 60 s; 100: no truck is sent there
/** st_supply: a truck the AI drives goes by way of a place first (another road, after an ambush): forgotten there (600 units), after 90 s or when
 *  its order ends. 1 taken. */
native st_supply_via(side, truck, const Float:via[3]);
native st_supply_price(veh_type);                                // supplies an ST_VEH_* costs; 0 off
native st_supply_check(side, ent);                               // the stock at a building (home: the home stock); -1 off
native st_supply_take(side, ent, amount);                        // 1 taken from it
native st_supply_give(side, ent, amount);                        // put back (a refunded order)
/** st_supply: the Supply Depot a barracks, factory or helipad of the side draws from first (place numbers, as st_supply_place) and
 *  what it holds. 0 none in reach (or a place inside the home base, or off). A depot itself is a place of kind ST_BLD_SUPPLYDEPOT. */
native st_supply_from(place, &depot, &amount);

native st_supply_crates(side, list[], max);                      // crates of lost cargo the side knows; how many
native st_supply_crate(crate, &amount, &owner, Float:at[3], &secs); // 0 gone; owner: the side that lost it
forward st_supply_delivered(side, place, amount);
forward st_supply_truck_lost(side, ent, to, load);
#endif

