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

// ts_strategy itself defines ST_CORE before including this file, so it takes only the constants.
#if !defined ST_CORE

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
native st_zone_report(zone, owner, taker = 0);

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
native st_node_report(node, owner);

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

/** A spawn point's side, kind, ready state and place. 1 when there is such a point. */
native st_spawn_info(spawn, &side, &kind, &bool:ready, Float:origin[3]);

/** Whether a side can respawn now: it has a ready barracks and, in the credits mode, the credits for one (or, with st_base_respawn 1, the match is not yet in play). */
native bool:st_can_respawn(side);

/** The spawn point a player chose: its handle, or 0 for the automatic choice (the side's first ready barracks). */
native st_spawn_choice(id);

/** Chooses a player's spawn point (0: automatic): the spawn screen's pick. 1 when it is a usable point of his side, or 0. */
native st_spawn_choose(id, spawn);

/* ---- room kept for M3 ------------------------------------------------------------------------ */

// The commander buys vehicles and approves the players' requests for one (.request <type>; STRATEGY.txt 8). That code is M3's
// (st_vehicles): its purchases go through st_pool_spend(commander, cost), so the commander-only and empty-chair rules hold for
// it with nothing added here; the requests and their approval will be natives and forwards of their own beside these
// (st_request_*), and the APC is already a spawn point kind (ST_SPAWN_APC).

/* ---- forwards ------------------------------------------------------------------------------- */

/** The match has gone live (ST_PHASE_PLAY): the start ranking counts from. Its end is st_match_won, then ts_matchmode's tsm_match_complete. */
forward st_match_start();

/** The phase changed from old to now (ST_PHASE_*). A new match (ST_PHASE_VOTE) has cleared the buildings, trucks and spawn points: register them again. */
forward st_phase_changed(old, now);

/** Side 1's or 2's commander changed: now the new one (0: an empty chair), old the one before (0: none). By a vote, .command, .resign, a mutiny, a leave or an admin. */
forward st_commander_changed(side, now, old);

/** A side's credit pool changed by delta, to pool. */
forward st_pool_changed(side, pool, delta);

/** The match is won: winner 1 or 2 (0 a draw), reasons the ST_WIN_* bits that decided it: every goal switched on, or ST_WIN_WIPE, or ST_WIN_TIME (0: an admin or the core). Sent before ts_matchmode ends the round. */
forward st_match_won(winner, reasons);

/** A side's respawns stopped (open false: no ready barracks, or no credits for one; its dead wait) or run again (open true). */
forward st_respawn_state(side, bool:open);

/** A mutiny vote on a side: result 0 as starter starts it, 1 when it passed (the commander is out), -1 when it failed. */
forward st_mutiny(side, starter, result);

#endif
