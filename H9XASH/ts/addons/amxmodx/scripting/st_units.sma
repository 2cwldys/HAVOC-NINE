/*
 * st_units.sma -- STRATEGY: the AI as units (docs\STRATEGY.txt 14), on the mode's core (ts_strategy, include\st_api.inc).
 *
 * One order layer over both kinds of AI of a side: msscript's faction soldiers (noise1 ms_guard, iuser3 -1, team their side) and the
 * RCBots. Human players are never units and are never moved: they only see the orders, as dots on the radar (st_radar's MARKS).
 *
 * THE UNITS. Each tick (st_units_rate is fixed at 0.5 s) the living bots of side 1 and 2 (st_side) and the living faction soldiers of
 * side 1 and 2 are the units. A unit is its entity index. One that dies or goes is no unit any more: its order ends (ST_END_DIED) and it
 * leaves its groups; a respawned bot comes back with neither.
 *
 * GROUPS (14.2). Each side has groups 1 to 9; a unit may be in several. The commander saves his selection as a group (st_group_save, the
 * menu) and picks one (st_sel_group); plugins use st_group_set / st_group_get. Groups are the side's, so a new commander keeps them; a new
 * match clears them.
 *
 * ORDERS (14.3, include\st_units.inc ST_ORDER_*): move, attack-move (a point or a zone), attack (an enemy building or the truck),
 * capture (a zone), defend, hold, follow (a player of the side), release, and from M3's second pass BOARD and UNLOAD; build answers
 * ST_ORDER_NOT_YET (its contract, a frame as target, is fixed here).
 *   BOARD (bots only: an msscript soldier is no player and takes no seat, so it is refused): target a vehicle of the side (0: the one
 *   at the point). The bot is walked there as a move order to the vehicle, followed as it moves; within ST_BOARD_REACH of its box it is
 *   seated (st_vehicle_board, the seat include\st_factory.inc's St_AiSeat picks: passengers, then the gunner, then a gun of its own;
 *   never the driver's) and the order is done: it rides (rcbot CHANGE 31: a gunner aims and fires the seat's gun, a passenger rides).
 *   A vehicle that is gone, or full, loses the order. Board given to a unit already seated is UNLOAD at the point.
 *   UNLOAD: a seated unit gets out (st_vehicle_unboard) once its vehicle comes within ST_UNLOAD_REACH of the point (at once when it is
 *   there already), then holds where it stands. Any other order to a seated unit puts it out first.
 *   A SOLDIER gets one msscript_soldier_order (docs\MSSCRIPT.txt, STRATEGY'S AI): move, attack <x y z> <leash> (attack-move; a zone: its
 *   middle and its radius; a building: its foot), defend <x y z> <st_ai_leash>, stay (hold), follow <player>, free (release).
 *   A BOT gets an entity of its own, classname st_order, that rcbot_mm.dll (rcbot-patch CHANGE 30) reads once a second and plays
 *   ahead of its objectives (docs\BOT_OBJECTIVES.txt 2.7): iuser1 the bot, iuser2 the kind, iuser3 the target, iuser4 the order's
 *   serial, team the side, origin the point on the floor, fuser1 a zone's radius, fuser2 the leash. Taking it away ends the order.
 * DRIVERS (8.10.10; ST_ORDER_DRIVE 12): a unit is walked to a vehicle of its side whose driver's seat is free (not the command truck,
 *   which is its commander's) and takes the wheel: a bot sits in seat 1 (st_vehicle_board), a soldier is hidden in it by msscript
 *   (msscript_soldier_order <soldier> board <vehicle> <dies>) and seated by reTS as its AI driver (h9_veh_aidriver). A side has at most
 *   st_ai_drivers AI drivers (0: none). From then on its move, attack-move, attack, capture, defend, hold, follow and unload orders DRIVE
 *   THE VEHICLE: reTS's pilot goes to the point over the map's drive net (h9_veh_pilot <vehicle> go <x y z> <arrive>; an attacking tank
 *   stops ST_DRIVE_STANDOFF off, other vehicles ST_DRIVE_CLOSE; a following driver's point moves with its player) and a move, an
 *   attack-move or an unload is done when the pilot has arrived (pev vuser4); a stuck pilot ends the order as lapsed and holds. An unload
 *   to a driver also unloads every AI passenger of its vehicle at the point. Release, board and build put a driver out first (beside its
 *   vehicle), and so does the window's "get out". The order layer is otherwise the same: dots, groups, the lapse.
 * WHEN AN ORDER ENDS (14.5; st_units.inc St_OrderEnd): a move or attack-move within ST_ORDER_REACH (96) of its point, an attack when its
 * building falls, a capture when the side holds the zone (ST_END_DONE); a new order (ST_END_REPLACED); release (ST_END_RELEASED); no
 * progress for st_order_timeout seconds (ST_END_LAPSED: the unit releases itself); death (ST_END_DIED); a follow whose player died or
 * left (ST_END_LOST). Each sends st_unit_order_end. A unit whose order is done holds there (a captured zone: defends it), as msscript's
 * soldiers hold their point, until the next order or release.
 *
 * THE COMMANDER'S VIEW (the client's top-down camera, M2) calls the console commands below; until it lands the text menu (.units,
 * st_units_menu) does the same at the commander's crosshair or at the side's last mark. Only the side's commander (st_is_commander) may
 * select and order, and only while the match is in play. The selection request: the client turns a box drawn on the screen into the floor
 * rectangle under it and sends its two corners in world units; a click sends the point under the cursor.
 *   st_sel_box <x1> <y1> <x2> <y2> [mode] [kinds]   the side's units whose x, y lie in the rectangle (either corner order)
 *   st_sel_pick <x> <y> [z] [mode]                  the unit nearest the point within ST_PICK_RADIUS (96) across the floor
 *   st_sel_all [kinds]                              every unit of the side
 *   st_sel_group <1-9>                              a group becomes the selection
 *   st_sel_clear                                    nothing selected
 *   st_group_save <1-9>                             the selection becomes that group (Ctrl+1..9)
 *   st_mark_group <0-9>                             the group a mark orders when nothing is selected (0: none)
 *   st_order <kind> [x y z | aim | mark] [target]   the selection takes an order (kind a word or its number; no place: the aim)
 *     a kind with a leading + (the view's Shift + right click: st_order +1 x y z) QUEUES the order (14.3): it joins the end of each
 *     unit's queue (st_order_queue orders at the most, include\st_units.inc St_OrderQueueTake) and runs when the orders before it are done;
 *     a unit whose order would never end (none, a done move's hold, defend, follow) takes it at once. Any order without + (and any a
 *     plugin gives, st_unit_order) replaces the order and the queue; a lapse, a death, a release or a lost target empties it.
 *   st_order_all attack [x y z | aim | mark] [now]  ALL ATTACK there: given the second time within SU_ALL_AGAIN seconds, or at once with now
 *     mode: 0 replace (default), 1 add, 2 toggle; kinds: 1 bots, 2 soldiers, 3 both (default). At most st_select_max units are selected.
 * Every request answers with the message H9StUnits to the commander (below) and a line in his chat when it changed nothing.
 *
 * MARKS (st_mark_placed, the view's): an attack, move or defend mark of the side orders the commander's selection, or, with nothing
 * selected, the group st_mark_group chose: attack on an enemy building is ATTACK, in a zone the side does not hold CAPTURE, else
 * ATTACK-MOVE; move MOVE; defend DEFEND (St_MarkOrder). The last mark of each side is kept for "at the last mark".
 * NOTHING SELECTED AND NO GROUP CHOSEN: such a mark sends the st_mark_send (6) nearest FREE units instead (free_near: no order of the
 * commander's, no seat, no barracks guard, nobody an Officer leads), and the commander is told how many go. Never for the AI commander's marks.
 * ALL ATTACK (st_order_all attack, the .units menu, a zone's rows, st_order_all_attack): one attack mark, and every AI of the side goes there
 * whatever its order, but for St_AllTakes' few; when it is done they play on by themselves. It is always confirmed.
 *
 * THE MESSAGE H9StUnits (registered here, size -1), to the side's commander whose game says _h9st 1 in its userinfo, at each tick while he
 * commands and at once after a selection request; byte 0 the op:
 *   1 UNITS   byte parts (1 the first part of a new set, 2 the last), byte group (the group last picked, 0 none), byte n,
 *             n x { short unit (entity index), byte kind (1 bot, 2 soldier) | 4 selected | group << 3 (the lowest, 0-9),
 *             byte order (ST_ORDER_*), short x, short y }   every unit of his side, at most 22 a message
 * ORDER DOTS: st_order_dot(side, n) gives the side's order points (at most 8, the near ones of one kind merged) to st_radar, which sends
 * them in its MARKS after the commander's marks (ids 9 to 16, kinds 1 attack, 2 move, 3 defend, 4 other), so every player of the side
 * sees them on the radar and as world dots. Nothing here moves a human.
 *
 * THE STRATEGY WINDOW (st_menu, include\st_menu.inc): on the Units tab's first page a row "Squads and drivers" opens its page 1, where
 * this plugin adds the drivers' rows (st_squads.amxx adds the squads'): the selection takes the wheels of the side's nearest free
 * vehicles; the selected drivers go to the commander's aim, stand, or get out. The use key on a vehicle of the side with an AI driver
 * offers "Driver: come here", "hold" and "get out", on one with a free wheel "Get an AI driver" (the nearest idle unit); on a unit that
 * drives nothing, "Drive the nearest vehicle".
 * ONLY IN STRATEGY. Everything waits for st_active() (the core claimed the map) and st_units 1: elsewhere no command does anything (the
 * line is passed on), no entity is made, no message is sent, and every other mode is as it was. With ts_strategy missing the native
 * filter lets it load and it does nothing.
 *
 * Written to the same rules as ts_matchmode.sma, for a strict compiler and a strict log: ASCII only, explicit braces, no warnings.
 * GPLv3, as the other plugins (src\LICENSE-GPLV3.txt). Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <tsm_api>
#include <st_api>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search
#include <st_field>     // ST_BSTATE_WRECK
#include <st_menu>      // .units opens the Strategy window's Units tab where the game draws it (docs\STRATEGY.txt 15.8)
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)
#include <st_side>

#define PLUGIN  "ST Units"
#define VERSION "0.1"
#define AUTHOR  "tsm"

// Printed by amx_st_units, so there is never any doubt which build is loaded.
#define SU_BUILD "0.1-m3board"

#define SU_MAX_UNITS     256
#define SU_SEL_CAP       64        // the selection's table; st_select_max is held to it
#define SU_SLOTS         129
#define SU_TICK          0.5
#define SU_TASK_TICK     72601
#define SU_MAX_DOTS      8
#define SU_DOT_MERGE     192.0     // two orders' points of one kind nearer than this show as one dot
#define SU_NEAREST       8         // the menu's "the nearest 8" (STRATEGY.txt 14.2, M1)
#define SU_AROUND        1500.0    // the menu's "within 1500 of my aim"
#define SU_BUILDING_NEAR 192.0     // a mark or an aim this near an enemy building's box goes for it
#define SU_GOT_ON      60.0          // STUCK: a unit that came this far got on
#define SU_ROUND       320.0         // how far a unit goes beside its way to get round something
#define SU_ROUND_LEAST 120.0         // ... at the least
#define SU_SPOT_GAP      72.0      // between the spots of a group sent to one point
#define SU_ROUND_STEP    600.0     // a unit this far from where it last counted gets on, nearer its point or not
#define SU_ROUND_MOST    24        // so often in one order at the most (it may walk in circles)
#define SU_HOLDING_FAR   800.0     // an attacker this near its building's foot is at it (the lapse clock does not run)
#define SU_PER_MSG       22        // units in one H9StUnits message: 4 bytes of header and 8 a unit, 180 bytes
#define SU_OP_UNITS      1
#define SU_BUILD_NEAR    160.0     // an Engineer this near a frame or a damaged building works on it
#define SU_ALL_AGAIN     5         // seconds in which ALL ATTACK is asked for again to be given
#define SU_MENU_TITLE    "ST Units"

// Engine values, spelled out so this file needs nothing beyond fakemeta.
#define SU_EF_NODRAW     128
#define SU_SOLID_NOT     0
#define SU_MT_NONE       0

new g_cv_help, g_cv_own, g_cv_on, g_cv_select_max, g_cv_timeout, g_cv_leash, g_cv_drivers, g_cv_queue;
new g_msg;
new g_maxplayers;
new bool:g_have_core = true;     // cleared by the native filter when ts_strategy is missing
new g_fw_end;

// The units, 0 .. g_n - 1 (a unit is known by its entity index; the table is packed, so its slots move).
new g_n;
new g_ent[SU_MAX_UNITS];
new g_kind[SU_MAX_UNITS];            // ST_UNIT_BOT, ST_UNIT_SOLDIER
new g_side[SU_MAX_UNITS];
new g_groups[SU_MAX_UNITS];          // St_GroupBit bits
new g_order[SU_MAX_UNITS];           // ST_ORDER_*, 0 none
new Float:g_pt[SU_MAX_UNITS][3];     // the order's point, on the floor
new g_target[SU_MAX_UNITS];          // a building, a zone handle, a player; 0 none
new Float:g_radius[SU_MAX_UNITS];    // a zone's radius; 0 a point
new Float:g_leash[SU_MAX_UNITS];
new g_best[SU_MAX_UNITS];            // the nearest it has come to its point (whole units), -1 not yet
new Float:g_progress_at[SU_MAX_UNITS];
new g_post[SU_MAX_UNITS];            // a bot's st_order entity, 0 none
new bool:g_seen[SU_MAX_UNITS];
new g_person[SU_MAX_UNITS];          // the player whose order it has (0: the mode's or an AI's): it wins until it is done, released or lapses
new Float:g_wpt[SU_MAX_UNITS][3], g_wn[SU_MAX_UNITS];   // a long way round: where it was when it last counted as getting on, and how often it did so
new g_nth;                           // the place in a group of the unit that is ordered now (0: the point itself): each its own spot
new g_by;                            // the player who gives the orders of this moment
new Float:g_sat[SU_MAX_UNITS][3], Float:g_sats[SU_MAX_UNITS], g_shelp[SU_MAX_UNITS], Float:g_sround[SU_MAX_UNITS];   // STUCK: where it was, since when, the helps it had, on a way round until
new g_nstuck[2][ST_STUCK_NO + 1];    // how often each help was given: bots, soldiers
new g_cant[SU_SLOTS], Float:g_cantt[SU_SLOTS];   // whose units could not get there, not told yet; when it was last told
new g_frame[SU_MAX_UNITS];           // the unfinished building it helps with while ST_LOOSE_HELP
new g_loose[SU_MAX_UNITS];           // ST_LOOSE_*: whose its order is
new g_ride[SU_MAX_UNITS];            // RIDERS: the vehicle a soldier rides in, hidden (BOARD), 0 none
new bool:g_gun[SU_MAX_UNITS];        // ... at its turret's gun (h9_veh_aigunner), not in a passenger seat
new bool:g_ridein[SU_MAX_UNITS];     // ... whoever called it has sat in that vehicle since
new Float:g_rideat[SU_MAX_UNITS];    // ... when it got in, or when that player was last in it
new g_gunseat[SU_MAX_UNITS];         // ... in what flies: the seat of the gun it has (1 on), 0 none
// FLYERS (8.11.8): an order that waits until its aircraft is down (g_airk 0 none); an AI pilot who waits for those coming aboard since (g_airwait), or is
// on his way to the pad or stands on it (g_home: the pad's entity; g_homeat since when, g_homein since he stands, g_homearm his rounds, g_homeup when
// they last grew)
new g_airk[SU_MAX_UNITS], g_airt[SU_MAX_UNITS], g_airby[SU_MAX_UNITS], Float:g_airp[SU_MAX_UNITS][3], Float:g_airwait[SU_MAX_UNITS];
new g_gotveh[ST_VEH_MAX + 1], Float:g_gotat[ST_VEH_MAX + 1];   // per vehicle handle: when a person last took a seat in it (which entity that was)
new g_home[SU_MAX_UNITS], g_homearm[SU_MAX_UNITS], Float:g_homein[SU_MAX_UNITS], Float:g_homeat[SU_MAX_UNITS], Float:g_homeup[SU_MAX_UNITS];
new g_cv_home;
new g_park[SU_MAX_UNITS];            // DRIVERS: the vehicle a soldier was seated in as its AI driver, 0 none
new Float:g_sent[SU_MAX_UNITS][3];   // DRIVERS: the point its pilot was last sent to
// THE QUEUE (14.3): the orders waiting behind a unit's order, the next first (kind, target, point x y z)
new g_qn[SU_MAX_UNITS];
new g_qkind[SU_MAX_UNITS][ST_QUEUE_MOST];
new g_qtarget[SU_MAX_UNITS][ST_QUEUE_MOST];
new Float:g_qpt[SU_MAX_UNITS][ST_QUEUE_MOST * 3];
new g_serial;

// Each commander's selection (entity indexes, checked again whenever used).
new g_sel[SU_SLOTS][SU_SEL_CAP];
new g_seln[SU_SLOTS];
new g_picked[SU_SLOTS];              // the group he picked last, 0 none
new g_page[SU_SLOTS];                // the text menu's page
new g_mark_group[ST_SIDES + 1];                 // by side: the group a mark orders when nothing is selected, 0 none
new Float:g_mark[ST_SIDES + 1][3];
new bool:g_mark_ok[ST_SIDES + 1];
new bool:g_all_mark;                 // the mark being put down is ALL ATTACK's: it orders nobody by itself
new Float:g_all_asked[SU_SLOTS];     // when he asked for ALL ATTACK the first time, 0 not
new Float:g_all_at[SU_SLOTS][3];     // ... and where
new g_officer[SU_SLOTS];             // the Officer a bot follows (.follow, ts_matchmode's), 0 nobody
new g_cv_marksend;

// The order dots of each side, as st_order_dot gives them.
new g_dotn[ST_SIDES + 1];
new g_dotkind[ST_SIDES + 1][SU_MAX_DOTS];
new Float:g_dot[ST_SIDES + 1][SU_MAX_DOTS][3];

new g_buf[192], g_len;

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_units");
	register_native("st_units_list",     "nat_units_list");
	register_native("st_unit_info",      "nat_unit_info");
	register_native("st_unit_person", "nat_unit_person");
	register_native("st_unit_order",     "nat_unit_order");
	register_native("st_group_set",      "nat_group_set");
	register_native("st_group_get",      "nat_group_get");
	register_native("st_group_order",    "nat_group_order");
	register_native("st_units_selected", "nat_units_selected");
	register_native("st_units_select",   "nat_units_select");
	register_native("st_order_dot",      "nat_order_dot");
	register_native("st_order_all_attack", "nat_order_all_attack");
	register_native("st_unit_order_by",  "nat_unit_order_by");
	register_native("st_unit_spot",      "nat_unit_spot");
	register_native("st_unit_officer",   "nat_unit_officer");
	register_native("st_near_order",     "nat_near_order");
	register_native("st_near_count",     "nat_near_count");
	register_native("st_riders",         "nat_riders");
	register_native("st_gun_free",       "nat_gun_free");
	register_native("st_gun_man",        "nat_gun_man");
}

/// Lets every st_* native be missing instead of refusing to load: called at run time, a missing one answers 0, which every caller reads as "not Strategy".
public native_filter(const name[], index, trap)
{
	if (!trap || equal(name, "st_menu_", 8))
	{
		return PLUGIN_HANDLED;   // st_menu missing: the units menu stands (every call is behind st_menu_live)
	}
	if (equal(name, "st_vehicle_", 11))
	{
		return PLUGIN_HANDLED;   // st_vehicles missing: nobody boards (st_vehicle_seat answers 0)
	}
	if (equal(name, "st_build_charge") || equal(name, "st_barracks_guard"))
	{
		return PLUGIN_HANDLED;   // st_build missing, or one without it: soldiers plant no charges, no guard is known
	}
	if (equal(name, "tsm_", 4))
	{
		return PLUGIN_HANDLED;   // ts_matchmode without it: nobody is known as an Officer or an Engineer
	}
	if (equal(name, "st_", 3))
	{
		g_have_core = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	g_msg = engfunc(EngFunc_RegUserMsg, "H9StUnits", -1);
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_maxplayers = get_maxplayers();

	g_cv_on         = register_cvar("st_units",         "1");
	g_cv_select_max = register_cvar("st_select_max",    "32");
	g_cv_timeout    = register_cvar("st_order_timeout", "60");
	g_cv_own        = register_cvar("st_ai_own_orders", "4");    // how many AI a player may order while the AI commands (0: none)
	g_cv_leash      = register_cvar("st_ai_leash",      "600");
	g_cv_drivers    = register_cvar("st_ai_drivers",    "6");     // AI drivers a side may have at once (8.10.10; 0: none)
	g_cv_home       = register_cvar("st_ai_fly_home",   "35");    // an AI pilot turns back to the Helipad below this percent of his hull, or with no rockets left (8.11.8; 0: never)
	g_cv_queue      = register_cvar("st_order_queue",   "4");     // orders a unit's queue holds (Shift, 14.3; 0: none, at most 8)
	g_cv_help       = register_cvar("st_build_help",    "3000");  // free AI this near an unfinished building goes to help build it (0: none)
	g_cv_marksend   = register_cvar("st_mark_send",     "6");     // free AI units a mark sends when nothing is selected (14.3; 0: none, at most 64)

	register_clcmd("st_sel_box",    "cmd_sel_box");
	register_clcmd("st_sel_pick",   "cmd_sel_pick");
	register_clcmd("st_sel_all",    "cmd_sel_all");
	register_clcmd("st_sel_group",  "cmd_sel_group");
	register_clcmd("st_sel_clear",  "cmd_sel_clear");
	register_clcmd("st_group_save", "cmd_group_save");
	register_clcmd("st_mark_group", "cmd_mark_group");
	register_clcmd("st_order",      "cmd_order");
	register_clcmd("st_order_all",  "cmd_order_all");
	register_clcmd("say .follow",      "cmd_follow");   // ts_matchmode's: heard here only to know whom an Officer leads
	register_clcmd("say .squad",       "cmd_follow");
	register_clcmd("say_team .follow", "cmd_follow");
	register_clcmd("say_team .squad",  "cmd_follow");
	register_clcmd("say .unfollow",      "cmd_unfollow");
	register_clcmd("say .dismiss",       "cmd_unfollow");
	register_clcmd("say_team .unfollow", "cmd_unfollow");
	register_clcmd("say_team .dismiss",  "cmd_unfollow");
	register_clcmd("st_units_menu", "cmd_menu");
	register_clcmd("say .units",      "cmd_menu");
	register_clcmd("say_team .units", "cmd_menu");
	register_concmd("amx_st_units", "cmd_status", ADMIN_KICK, "- STRATEGY: every AI unit of both sides, its order and its groups");

	register_menucmd(register_menuid(SU_MENU_TITLE), 1023, "menu_units");

	g_fw_end = CreateMultiForward("st_unit_order_end", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);

	set_task(SU_TICK, "task_tick", SU_TASK_TICK, _, _, "b");
}

/* ---- the switch -------------------------------------------------------------------------------------------------------- */

bool:active()
{
	return g_have_core && st_active() && get_pcvar_num(g_cv_on) != 0;
}

bool:in_play()
{
	return active() && st_phase() == ST_PHASE_PLAY;
}

/// The commander of his side, in play: the one who may select and order. Tells him why not.
bool:may_command(id)
{
	if (!in_play())
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Not now", "", "The AI takes orders only while the match is in play.");
		return false;
	}
	if (!st_is_commander(id))
	{
		if (st_ai_commander(st_side(id)))
		{
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "The AI commands", "", "The AI commands your side: E on an AI asks it to follow, hold or attack. Say .command to take over.");
		}
		else
		{
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Commander only", "", "Only your side's commander orders the AI.");
		}
		return false;
	}
	return true;
}

/* ---- the units --------------------------------------------------------------------------------------------------------- */

/// The table slot of an entity, -1 when it is no unit.
unit_of(ent)
{
	for (new u = 0; u < g_n; u++)
	{
		if (g_ent[u] == ent)
		{
			return u;
		}
	}
	return -1;
}

/// Whether an entity is a living faction soldier of side 1 or 2: its side, else 0.
soldier_side(ent)
{
	if (ent <= g_maxplayers || !pev_valid(ent))
	{
		return 0;
	}
	new mark[16];
	pev(ent, pev_noise1, mark, charsmax(mark));
	if (!equal(mark, "ms_guard") || pev(ent, pev_iuser3) != -1 || pev(ent, pev_deadflag) != 0)
	{
		return 0;
	}
	new Float:hp;
	pev(ent, pev_health, hp);
	new side = pev(ent, pev_team);
	return (hp > 0.0 && (St_IsSide(side))) ? side : 0;
}

/// A unit seen this tick: kept, or put in the table.
note_unit(ent, kind, side)
{
	new u = unit_of(ent);
	if (u >= 0 && (g_kind[u] != kind || g_side[u] != side))
	{
		unit_gone(u);
		u = -1;
	}
	if (u < 0)
	{
		if (g_n >= SU_MAX_UNITS)
		{
			return;
		}
		u = g_n++;
		g_ent[u] = ent;
		g_kind[u] = kind;
		g_side[u] = side;
		g_groups[u] = 0;
		g_order[u] = ST_ORDER_NONE;
		g_target[u] = 0;
		g_post[u] = 0;
		g_best[u] = -1;
		g_park[u] = 0;
		g_ride[u] = 0;
		g_gun[u] = false;
		g_gunseat[u] = 0;
		g_airk[u] = 0;
		g_airwait[u] = 0.0;
		g_home[u] = 0;
		g_homeat[u] = 0.0;
		g_qn[u] = 0;
		g_loose[u] = ST_LOOSE_NOT;
		g_person[u] = 0;
		g_sats[u] = 0.0;
		g_shelp[u] = 0;
		g_sround[u] = 0.0;
	}
	g_seen[u] = true;
}

/// A unit died or went: its order ends, its post goes, and its slot is filled from the end.
unit_gone(u)
{
	if (g_order[u] != ST_ORDER_NONE)
	{
		end_order(u, ST_END_DIED);
	}
	drop_post(u);
	new last = g_n - 1;
	if (u != last)
	{
		g_ent[u] = g_ent[last];
		g_kind[u] = g_kind[last];
		g_side[u] = g_side[last];
		g_groups[u] = g_groups[last];
		g_order[u] = g_order[last];
		g_pt[u][0] = g_pt[last][0];
		g_pt[u][1] = g_pt[last][1];
		g_pt[u][2] = g_pt[last][2];
		g_target[u] = g_target[last];
		g_radius[u] = g_radius[last];
		g_leash[u] = g_leash[last];
		g_best[u] = g_best[last];
		g_progress_at[u] = g_progress_at[last];
		g_wpt[u] = g_wpt[last];
		g_wn[u] = g_wn[last];
		g_post[u] = g_post[last];
		g_seen[u] = g_seen[last];
		g_park[u] = g_park[last];
		g_ride[u] = g_ride[last];
		g_gun[u] = g_gun[last];
		g_gunseat[u] = g_gunseat[last];
		g_airk[u] = g_airk[last];
		g_airt[u] = g_airt[last];
		g_airby[u] = g_airby[last];
		g_airp[u][0] = g_airp[last][0];
		g_airp[u][1] = g_airp[last][1];
		g_airp[u][2] = g_airp[last][2];
		g_airwait[u] = g_airwait[last];
		g_home[u] = g_home[last];
		g_homearm[u] = g_homearm[last];
		g_homein[u] = g_homein[last];
		g_homeat[u] = g_homeat[last];
		g_homeup[u] = g_homeup[last];
		g_ridein[u] = g_ridein[last];
		g_rideat[u] = g_rideat[last];
		g_loose[u] = g_loose[last];
		g_person[u] = g_person[last];
		g_sat[u][0] = g_sat[last][0];
		g_sat[u][1] = g_sat[last][1];
		g_sats[u] = g_sats[last];
		g_shelp[u] = g_shelp[last];
		g_frame[u] = g_frame[last];
		g_sround[u] = g_sround[last];
		g_sent[u][0] = g_sent[last][0];
		g_sent[u][1] = g_sent[last][1];
		g_sent[u][2] = g_sent[last][2];
		queue_copy(u, last);
	}
	g_n = last;
}

/// The units of both sides, as they stand now.
refresh_units()
{
	for (new u = 0; u < g_n; u++)
	{
		g_seen[u] = false;
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_user_connected(id) && is_user_bot(id) && is_user_alive(id))
		{
			new side = st_side(id);
			if (St_IsSide(side))
			{
				note_unit(id, ST_UNIT_BOT, side);
			}
		}
	}
	new ent = g_maxplayers;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "noise1", "ms_guard")) > 0)
	{
		new side = soldier_side(ent);
		if (side)
		{
			note_unit(ent, ST_UNIT_SOLDIER, side);
		}
	}
	for (new u = g_n - 1; u >= 0; u--)
	{
		if (!g_seen[u])
		{
			unit_gone(u);
		}
	}
}

/* ---- places ------------------------------------------------------------------------------------------------------------ */

/// The floor under a point (a mark, an aim, a zone's middle): traced down from a little above it; the point itself when there is none.
floor_under(const Float:at[3], Float:out[3])
{
	new Float:from[3], Float:to[3];
	from[0] = at[0];
	from[1] = at[1];
	from[2] = at[2] + 16.0;
	to[0] = at[0];
	to[1] = at[1];
	to[2] = at[2] - 1024.0;
	engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	if (frac < 1.0)
	{
		get_tr2(0, TR_vecEndPos, out);
		return;
	}
	out[0] = at[0];
	out[1] = at[1];
	out[2] = at[2];
}

/// The zone a point lies in (across its radius, within its height window), 0 none.
zone_at(const Float:at[3])
{
	new name[2], Float:o[3], Float:r, Float:h, base, start;
	new n = st_zone_count();
	for (new z = 1; z <= n; z++)
	{
		if (!st_zone_info(z, name, charsmax(name), o, r, h, base, start))
		{
			continue;
		}
		new Float:dx = at[0] - o[0], Float:dy = at[1] - o[1];
		if (dx * dx + dy * dy <= r * r && floatabs(at[2] - o[2]) <= floatmax(h, 128.0))
		{
			return z;
		}
	}
	return 0;
}

/// Whether ent is a building of the side's enemy that may still be attacked: an st_building (the truck among them) or a turret of the
/// other side, not a wreck.
bool:enemy_building(ent, side)
{
	if (ent <= g_maxplayers || !pev_valid(ent))
	{
		return false;
	}
	new cls[16];
	pev(ent, pev_classname, cls, charsmax(cls));
	if (equal(cls, "h9_veh_", 7) && !equal(cls, "h9_veh_shell"))
	{
		// M3: the command truck (reTS's h9_veh_truck) and the other side's vehicles, standing
		return St_IsFoe(side, pev(ent, pev_team)) && !pev(ent, pev_iuser3);
	}
	if (!equal(cls, "st_building") && !equal(cls, "turret"))
	{
		return false;
	}
	if (!St_IsFoe(side, pev(ent, pev_team)))
	{
		return false;
	}
	if (equal(cls, "st_building") && pev(ent, pev_iuser2) == ST_BSTATE_WRECK)
	{
		return false;
	}
	new Float:hp;
	pev(ent, pev_health, hp);
	return hp > 0.0;
}

/// The enemy building whose box comes nearest a point within SU_BUILDING_NEAR, 0 none.
building_near(const Float:at[3], side)
{
	new best = 0, Float:bestd = SU_BUILDING_NEAR;
	new ent = g_maxplayers;
	while ((ent = st_sphere_next(ent, at, 2048.0)) > 0)
	{
		if (!enemy_building(ent, side))
		{
			continue;
		}
		new Float:a[3], Float:b[3];
		pev(ent, pev_absmin, a);
		pev(ent, pev_absmax, b);
		new Float:dx = floatmax(floatmax(a[0] - at[0], at[0] - b[0]), 0.0);
		new Float:dy = floatmax(floatmax(a[1] - at[1], at[1] - b[1]), 0.0);
		new Float:d = floatsqroot(dx * dx + dy * dy);
		if (d <= bestd)
		{
			bestd = d;
			best = ent;
		}
	}
	return best;
}

/* ---- giving and ending orders ------------------------------------------------------------------------------------------ */

/// An order ends: st_unit_order_end is sent, and the unit has none. Its soldier or post is the caller's.
end_order(u, reason)
{
	new kind = g_order[u];
	g_order[u] = ST_ORDER_NONE;
	if (reason != ST_END_DONE && reason != ST_END_REPLACED)
	{
		g_qn[u] = 0;   // a lapse, a death, a release, a lost target: what waited behind it goes too
	}
	new ret;
	ExecuteForward(g_fw_end, ret, g_ent[u], kind, reason);
	if (reason == ST_END_LAPSED && g_person[u] > 0 && g_person[u] < SU_SLOTS)
	{
		g_cant[g_person[u]]++;   // told in the tick, several together
	}
	g_person[u] = 0;
}

/// A bot's st_order entity goes: its order is over for rcbot.
drop_post(u)
{
	if (g_post[u] && pev_valid(g_post[u]))
	{
		engfunc(EngFunc_RemoveEntity, g_post[u]);
	}
	g_post[u] = 0;
}

/// A bot's order, written where rcbot reads it (docs\BOT_OBJECTIVES.txt 2.7).
publish(u)
{
	new post = g_post[u];
	if (!post || !pev_valid(post))
	{
		post = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
		if (!post)
		{
			g_post[u] = 0;
			return;
		}
		set_pev(post, pev_classname, "st_order");
		set_pev(post, pev_solid, SU_SOLID_NOT);
		set_pev(post, pev_movetype, SU_MT_NONE);
		set_pev(post, pev_effects, SU_EF_NODRAW);
		g_post[u] = post;
	}
	g_serial = (g_serial % 1000000) + 1;
	set_pev(post, pev_iuser1, g_ent[u]);
	// rcbot plays a board as a move to the vehicle (st_units seats it at the box); an unload rides (CHANGE 31): a quiet hold
	set_pev(post, pev_iuser2, (g_order[u] == ST_ORDER_BOARD || g_order[u] == ST_ORDER_DRIVE) ? ST_ORDER_MOVE : (g_order[u] == ST_ORDER_UNLOAD ? ST_ORDER_HOLD : g_order[u]));
	set_pev(post, pev_iuser3, (g_order[u] == ST_ORDER_ATTACK || g_order[u] == ST_ORDER_FOLLOW) ? g_target[u] : 0);
	set_pev(post, pev_iuser4, g_serial);
	set_pev(post, pev_team, g_side[u]);
	set_pev(post, pev_fuser1, g_radius[u]);
	set_pev(post, pev_fuser2, g_leash[u]);
	engfunc(EngFunc_SetOrigin, post, g_pt[u]);
}

/// A soldier's order, through msscript (docs\MSSCRIPT.txt, STRATEGY'S AI). Its point is a standing body's middle: the floor and 36.
tell_soldier(u)
{
	new ent = g_ent[u];
	new x = floatround(g_pt[u][0]), y = floatround(g_pt[u][1]), z = floatround(g_pt[u][2]) + 36;
	new leash = floatround(g_leash[u]);
	switch (g_order[u])
	{
		case ST_ORDER_MOVE, ST_ORDER_DRIVE, ST_ORDER_BOARD:
		{
			server_cmd("msscript_soldier_order %d move %d %d %d", ent, x, y, z);
		}
		case ST_ORDER_ATTACKMOVE, ST_ORDER_ATTACK, ST_ORDER_CAPTURE:
		{
			server_cmd("msscript_soldier_order %d attack %d %d %d %d", ent, x, y, z, leash);
		}
		case ST_ORDER_DEFEND:
		{
			server_cmd("msscript_soldier_order %d defend %d %d %d %d", ent, x, y, z, leash);
		}
		case ST_ORDER_HOLD:
		{
			server_cmd("msscript_soldier_order %d stay 0", ent);
		}
		case ST_ORDER_FOLLOW:
		{
			server_cmd("msscript_soldier_order %d follow %d", ent, g_target[u]);
		}
		default:
		{
			server_cmd("msscript_soldier_order %d free 0", ent);
		}
	}
}

/// The unit takes a resolved order (its point, target, radius and leash set by the caller): the one it had ends as replaced.
apply_order(u, kind, const Float:pt[3], target, Float:radius, Float:leash, bool:tell)
{
	if (g_order[u] != ST_ORDER_NONE)
	{
		end_order(u, ST_END_REPLACED);
	}
	g_order[u] = kind;
	g_loose[u] = ST_LOOSE_NOT;   // whoever gives it for a mark or for the mode says so afterwards
	g_person[u] = g_by;
	g_sats[u] = 0.0;
	g_shelp[u] = 0;
	g_sround[u] = 0.0;
	g_pt[u][0] = pt[0];
	g_pt[u][1] = pt[1];
	g_pt[u][2] = pt[2];
	g_target[u] = target;
	g_radius[u] = radius;
	g_leash[u] = leash;
	g_best[u] = -1;
	g_progress_at[u] = get_gametime();
	g_wn[u] = 0;
	pev(g_ent[u], pev_origin, g_wpt[u]);
	if (kind != ST_ORDER_DRIVE && unit_drives(u) && St_DriveKeeps(kind))
	{
		drop_post(u);   // DRIVERS: the vehicle goes, the unit rides at the wheel
		if (tell)
		{
			drive_go(u);
		}
		return;
	}
	if (g_kind[u] == ST_UNIT_BOT)
	{
		publish(u);
	}
	else if (tell)
	{
		tell_soldier(u);
	}
}

/// The unit goes back to its own play: its order ends (reason), a soldier is freed, a bot's post goes.
release_unit(u, reason)
{
	if (g_order[u] != ST_ORDER_NONE)
	{
		end_order(u, reason);
	}
	if (g_kind[u] == ST_UNIT_SOLDIER)
	{
		if (unit_drives(u))
		{
			drive_leave(u);   // out beside its vehicle first; reTS lets the seat go
		}
		else if (g_ride[u])
		{
			ride_out(u);
		}
		server_cmd("msscript_soldier_order %d free 0", g_ent[u]);
	}
	drop_post(u);
}

/**
 * An order for a unit, as st_unit_order takes it: checked and resolved (the floor under the point, a zone's middle and radius, the
 * building or the player). Returns ST_ORDER_GIVEN, ST_ORDER_REFUSED or ST_ORDER_NOT_YET.
 */
order_unit(u, kind, const Float:origin[3], target)
{
	if (!St_OrderKnown(kind))
	{
		return ST_ORDER_REFUSED;
	}
	if (St_OrderLater(kind))
	{
		return ST_ORDER_NOT_YET;
	}
	if (u < 0 || !in_play())
	{
		return ST_ORDER_REFUSED;
	}
	new side = g_side[u];
	new Float:pt[3], Float:radius = 0.0, Float:leash = get_pcvar_float(g_cv_leash);
	new seat;
	new riding = (g_kind[u] == ST_UNIT_BOT) ? st_vehicle_seat(g_ent[u], seat) : g_ride[u];
	new drives = unit_drives(u);
	if (walker_of(u))
	{
		// he is the walker: orders are for him as for a man on foot, only those that need another seat or his hands put him out first
		if (kind == ST_ORDER_DRIVE && (target <= 0 || target == riding))
		{
			return ST_ORDER_GIVEN;
		}
		if (kind == ST_ORDER_UNLOAD || (kind == ST_ORDER_BOARD && (target <= 0 || target == riding)))
		{
			kind = kind == ST_ORDER_UNLOAD ? ST_ORDER_MOVE : ST_ORDER_HOLD;   // out here, then to the point
			target = 0;
			st_vehicle_unboard(g_ent[u]);
		}
		else if (!St_DriveKeeps(kind) || kind == ST_ORDER_DRIVE)
		{
			st_vehicle_unboard(g_ent[u]);
		}
		riding = 0;
	}
	g_airk[u] = 0;
	new air = drives ? drives : riding;
	if (air && off_ground(air) && (!drives || !St_DriveKeeps(kind) || (kind == ST_ORDER_DRIVE && target > 0 && target != drives)))
	{
		return air_wait(u, kind, origin, target, air, drives > 0);
	}
	if (g_kind[u] == ST_UNIT_SOLDIER && riding && !drives)
	{
		if (kind == ST_ORDER_BOARD && target == riding)
		{
			return ST_ORDER_GIVEN;   // in it already
		}
		ride_out(u);   // any other order: out first; an unload is no more than that
		riding = 0;
		if (kind == ST_ORDER_UNLOAD)
		{
			kind = ST_ORDER_HOLD;
		}
	}
	if (kind == ST_ORDER_BOARD && riding && !drives)
	{
		kind = ST_ORDER_UNLOAD;   // the view's one key: board, or get out when in already
	}
	if (kind == ST_ORDER_DRIVE && drives && (target <= 0 || target == drives))
	{
		return ST_ORDER_GIVEN;   // at that wheel already
	}
	if (drives && (!St_DriveKeeps(kind) || kind == ST_ORDER_DRIVE))
	{
		drive_leave(u);   // release, board, build, another wheel: out first
		drives = 0;
		riding = 0;
	}
	else if (riding && kind != ST_ORDER_UNLOAD && !drives)
	{
		st_vehicle_unboard(g_ent[u]);   // any other order: out first
	}
	switch (kind)
	{
		case ST_ORDER_BOARD:
		{
			if (target <= 0)
			{
				target = vehicle_near(origin, side);
			}
			if (!boardable(target, side) || (g_kind[u] == ST_UNIT_SOLDIER && ride_room(target) < 1 && !gun_free(target)))
			{
				return ST_ORDER_REFUSED;   // a soldier rides as a passenger, or mans a turret's free gun
			}
			pev(target, pev_origin, pt);
			leash = 0.0;
		}
		case ST_ORDER_UNLOAD:
		{
			if (!riding && !drives)
			{
				return ST_ORDER_REFUSED;
			}
			floor_under(origin, pt);
			target = drives ? drives : riding;
			leash = 0.0;
			if (drives)
			{
				unload_passengers(drives, pt);   // every AI passenger gets out there too; the driver goes there first
			}
		}
		case ST_ORDER_DRIVE:
		{
			if (target <= 0)
			{
				target = vehicle_near(origin, side);
			}
			if (!drivable(target, side) || (g_kind[u] == ST_UNIT_SOLDIER && pev(target, pev_iuser1) == ST_VEH_WALKER))
			{
				return ST_ORDER_REFUSED;   // (a walker is worn by a player or a bot)
			}
			pev(target, pev_origin, pt);
			leash = 0.0;
		}
		case ST_ORDER_RELEASE:
		{
			release_unit(u, ST_END_RELEASED);
			return ST_ORDER_GIVEN;
		}
		case ST_ORDER_MOVE, ST_ORDER_DEFEND:
		{
			floor_under(origin, pt);
			target = 0;
		}
		case ST_ORDER_ATTACKMOVE, ST_ORDER_CAPTURE:
		{
			new zone = target;
			if (kind == ST_ORDER_CAPTURE && zone <= 0)
			{
				zone = zone_at(origin);
			}
			if (zone > 0)
			{
				new name[2], Float:zo[3], Float:h, base, start;
				if (!st_zone_info(zone, name, charsmax(name), zo, radius, h, base, start))
				{
					return ST_ORDER_REFUSED;
				}
				floor_under(zo, pt);
				leash = radius;
				target = zone;
			}
			else if (kind == ST_ORDER_CAPTURE)
			{
				return ST_ORDER_REFUSED;
			}
			else
			{
				floor_under(origin, pt);
				target = 0;
			}
		}
		case ST_ORDER_ATTACK:
		{
			if (target <= 0)
			{
				target = building_near(origin, side);
			}
			if (!enemy_building(target, side))
			{
				return ST_ORDER_REFUSED;
			}
			new Float:a[3], Float:b[3];
			pev(target, pev_absmin, a);
			pev(target, pev_absmax, b);
			pt[0] = (a[0] + b[0]) * 0.5;
			pt[1] = (a[1] + b[1]) * 0.5;
			pt[2] = a[2];
		}
		case ST_ORDER_HOLD:
		{
			new Float:here[3];
			pev(g_ent[u], pev_origin, here);
			floor_under(here, pt);
			target = 0;
			leash = 0.0;
		}
		case ST_ORDER_FOLLOW:
		{
			if (target < 1 || target > g_maxplayers || target == g_ent[u] || !is_user_alive(target) || st_side(target) != side)
			{
				return ST_ORDER_REFUSED;
			}
			pev(target, pev_origin, pt);
			leash = 0.0;
		}
	}
	if (g_nth > 0 && !drives && spreads(kind))
	{
		own_spot(pt, g_nth, radius > 0.0 ? radius * 0.6 : 1000.0);
	}
	apply_order(u, kind, pt, target, radius, leash, true);
	return ST_ORDER_GIVEN;
}

/// Orders to a point where each of a group stands on a spot of his own: all of them made for the very same one, and hung on one another there.
bool:spreads(kind)
{
	return kind == ST_ORDER_MOVE || kind == ST_ORDER_ATTACKMOVE || kind == ST_ORDER_DEFEND || kind == ST_ORDER_CAPTURE;
}

/// The nth spot about a point (on the floor): SU_SPOT_GAP apart in a spiral, straight from the point, on its floor and free. None: the point.
own_spot(Float:pt[3], nth, Float:most)
{
	new Float:from[3], Float:to[3], Float:f[3], Float:frac;
	from[0] = pt[0];
	from[1] = pt[1];
	from[2] = pt[2] + 56.0;
	for (new i = 0; i < 4; i++)
	{
		new n = nth + i * 7, Float:r = floatmin(SU_SPOT_GAP * floatsqroot(float(n)), most);
		to[0] = pt[0] + floatcos(float(n) * 137.5, degrees) * r;
		to[1] = pt[1] + floatsin(float(n) * 137.5, degrees) * r;
		to[2] = from[2];
		engfunc(EngFunc_TraceHull, from, to, IGNORE_MONSTERS, HULL_HUMAN, 0, 0);
		get_tr2(0, TR_flFraction, frac);
		if (get_tr2(0, TR_StartSolid) || frac < 1.0)
		{
			continue;
		}
		floor_under(to, f);
		if (floatabs(f[2] - pt[2]) <= 72.0)
		{
			pt[0] = f[0];
			pt[1] = f[1];
			pt[2] = f[2];
			return;
		}
	}
}

/// An order for a unit in the air that would put it out: it waits until the machine is down (an AI pilot goes down for it).
air_wait(u, kind, const Float:origin[3], target, veh, bool:pilot)
{
	if (!pilot && kind == ST_ORDER_BOARD && target == veh)
	{
		return ST_ORDER_GIVEN;   // in it already
	}
	if (!pilot && kind == ST_ORDER_UNLOAD && g_kind[u] == ST_UNIT_BOT)
	{
		new Float:pt[3];
		floor_under(origin, pt);
		apply_order(u, ST_ORDER_UNLOAD, pt, veh, 0.0, 0.0, true);   // (unload_step waits for the ground)
		return ST_ORDER_GIVEN;
	}
	if (!pilot && kind == ST_ORDER_RELEASE && g_kind[u] == ST_UNIT_BOT)
	{
		release_unit(u, ST_END_RELEASED);   // a free bot, and it keeps its seat
		return ST_ORDER_GIVEN;
	}
	g_airk[u] = kind;
	g_airt[u] = target;
	g_airby[u] = g_by;
	g_airp[u][0] = origin[0];
	g_airp[u][1] = origin[1];
	g_airp[u][2] = origin[2];
	if (pilot)
	{
		new Float:o[3];
		pev(veh, pev_origin, o);
		g_home[u] = 0;
		server_cmd("h9_veh_pilot %d land %d %d %d 2500", veh, floatround(o[0]), floatround(o[1]), floatround(o[2]));
	}
	return ST_ORDER_GIVEN;
}

/// ... and is given once it is down (an unload: near its point).
air_step(u)
{
	if (!g_airk[u])
	{
		return;
	}
	new seat, veh = g_kind[u] == ST_UNIT_BOT ? st_vehicle_seat(g_ent[u], seat) : (g_ride[u] ? g_ride[u] : unit_drives(u));
	if (veh && pev_valid(veh) && (off_ground(veh) || (g_airk[u] == ST_ORDER_UNLOAD && !unload_near(veh, g_airp[u]))))
	{
		return;
	}
	new kind = g_airk[u], by = g_by, Float:pt[3];
	pt[0] = g_airp[u][0];
	pt[1] = g_airp[u][1];
	pt[2] = g_airp[u][2];
	g_airk[u] = 0;
	if (!veh && kind == ST_ORDER_UNLOAD)
	{
		return;   // out already
	}
	g_by = g_airby[u];
	order_unit(u, kind, pt, g_airt[u]);
	g_by = by;
}

/// An order whose end is done: the unit holds there (a captured zone: defends it), or goes back to its own play.
order_done(u, reason)
{
	new kind = g_order[u];
	new after = St_OrderAfter(kind, reason), loose = g_loose[u], person = g_person[u], by = g_by;
	end_order(u, reason);
	g_by = person;   // what waited behind it is the same player's
	new bool:more = reason == ST_END_DONE && queue_next(u);
	g_by = by;
	if (more)
	{
		return;   // the next queued order runs (14.3)
	}
	if (loose == ST_LOOSE_ALL)
	{
		after = ST_ORDER_NONE;   // ALL ATTACK is over for it: its own play goes on from there
	}
	if (after == ST_ORDER_NONE)
	{
		release_unit(u, reason);
		return;
	}
	new Float:pt[3];
	pt[0] = g_pt[u][0];
	pt[1] = g_pt[u][1];
	pt[2] = g_pt[u][2];
	if (kind == ST_ORDER_ATTACK || kind == ST_ORDER_UNLOAD)
	{
		new Float:here[3];
		pev(g_ent[u], pev_origin, here);
		floor_under(here, pt);
	}
	// msscript's soldier already holds its point (with its leash) once there: it is told nothing more
	apply_order(u, after, pt, after == ST_ORDER_DEFEND ? g_target[u] : 0, after == ST_ORDER_DEFEND ? g_radius[u] : 0.0,
		after == ST_ORDER_DEFEND ? g_radius[u] : 0.0, false);
	g_loose[u] = loose;
}

/* ---- the queue (14.3) -------------------------------------------------------------------------------------------------- */

/// An order with or without Shift (queue): St_OrderQueueTake says whether it is given now (the queue emptied), joins the queue's end, takes
/// the place of a last queued order that would never end, or is refused (the queue full). Returns as order_unit.
queue_order(u, kind, const Float:origin[3], target, bool:queue)
{
	if (u < 0 || u >= g_n)
	{
		return ST_ORDER_REFUSED;
	}
	new n = g_qn[u];
	new take = St_OrderQueueTake(queue, St_OrderQueueRoom(get_pcvar_num(g_cv_queue)), g_order[u], n, n > 0 ? g_qkind[u][n - 1] : ST_ORDER_NONE);
	if (take == ST_QUEUE_NOW)
	{
		g_qn[u] = 0;
		return order_unit(u, kind, origin, target);
	}
	if (take == ST_QUEUE_FULL || !St_OrderKnown(kind) || St_OrderLater(kind) || !in_play())
	{
		return ST_ORDER_REFUSED;
	}
	if (take == ST_QUEUE_LAST)
	{
		n--;
	}
	g_qkind[u][n] = kind;
	g_qtarget[u][n] = target;
	new Float:at[3];
	at[0] = origin[0];
	at[1] = origin[1];
	at[2] = origin[2];
	if (g_nth > 0 && target <= 0 && spreads(kind) && !unit_drives(u))
	{
		floor_under(origin, at);
		own_spot(at, g_nth, 1000.0);
	}
	g_qpt[u][n * 3] = at[0];
	g_qpt[u][n * 3 + 1] = at[1];
	g_qpt[u][n * 3 + 2] = at[2];
	g_qn[u] = n + 1;
	return ST_ORDER_GIVEN;
}

/// The unit's order is done: the first queued order that it takes is given (order_unit, so a seated unit gets out first as for any
/// order). false when nothing waited, or nothing waiting could be given (its target gone).
bool:queue_next(u)
{
	while (g_qn[u] > 0)
	{
		new kind = g_qkind[u][0], target = g_qtarget[u][0];
		new Float:pt[3];
		pt[0] = g_qpt[u][0];
		pt[1] = g_qpt[u][1];
		pt[2] = g_qpt[u][2];
		g_qn[u]--;
		for (new i = 0; i < g_qn[u]; i++)
		{
			g_qkind[u][i] = g_qkind[u][i + 1];
			g_qtarget[u][i] = g_qtarget[u][i + 1];
			g_qpt[u][i * 3] = g_qpt[u][i * 3 + 3];
			g_qpt[u][i * 3 + 1] = g_qpt[u][i * 3 + 4];
			g_qpt[u][i * 3 + 2] = g_qpt[u][i * 3 + 5];
		}
		if (order_unit(u, kind, pt, target) == ST_ORDER_GIVEN)
		{
			return true;
		}
	}
	return false;
}

/// A unit's queue moves with it to another slot of the table (unit_gone fills a slot from the end).
queue_copy(u, from)
{
	g_qn[u] = g_qn[from];
	for (new i = 0; i < g_qn[from]; i++)
	{
		g_qkind[u][i] = g_qkind[from][i];
		g_qtarget[u][i] = g_qtarget[from][i];
		g_qpt[u][i * 3] = g_qpt[from][i * 3];
		g_qpt[u][i * 3 + 1] = g_qpt[from][i * 3 + 1];
		g_qpt[u][i * 3 + 2] = g_qpt[from][i * 3 + 2];
	}
}

/* ---- STUCK: a unit with an order that does not get on ------------------------------------------------------------------- */

/// Whether a unit fights just now: it does not get on because it shoots.
bool:unit_fights(u)
{
	new e = g_ent[u];
	if (g_kind[u] == ST_UNIT_BOT)
	{
		return (pev(e, pev_button) & IN_ATTACK) != 0;
	}
	new foe = pev(e, pev_enemy);
	return foe > 0 && pev_valid(foe) && pev(foe, pev_deadflag) == DEAD_NO;
}

/// Told again as it is: rcbot and msscript work out a new way from where it stands.
tell_again(u)
{
	if (g_kind[u] == ST_UNIT_BOT)
	{
		publish(u);
	}
	else
	{
		tell_soldier(u);
	}
}

/// A point beside what a unit hangs on, toward the one side or the other of its way (more to the side with each try): false when it is hemmed in.
bool:way_round(u, try, const Float:o[3], Float:out[3])
{
	new Float:a = floatatan2(g_pt[u][1] - o[1], g_pt[u][0] - o[0], degrees), Float:best = 0.0, tr = create_tr2();
	for (new i = 0; i < 6 && best < 1.0; i++)
	{
		new Float:turn = float(St_RoundTurn(try, i));
		new Float:from[3], Float:to[3], Float:part, Float:end[3], Float:down[3], Float:fall;
		from = o;
		from[2] += 14.0;
		to[0] = from[0] + floatcos(a + turn, degrees) * SU_ROUND;
		to[1] = from[1] + floatsin(a + turn, degrees) * SU_ROUND;
		to[2] = from[2];
		engfunc(EngFunc_TraceHull, from, to, DONT_IGNORE_MONSTERS, HULL_HEAD, g_ent[u], tr);
		get_tr2(tr, TR_flFraction, part);
		if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid) || part * SU_ROUND < SU_ROUND_LEAST || part <= best)
		{
			continue;
		}
		// a floor there, no drop
		get_tr2(tr, TR_vecEndPos, end);
		down = end;
		down[2] -= 160.0;
		engfunc(EngFunc_TraceLine, end, down, IGNORE_MONSTERS, g_ent[u], tr);
		get_tr2(tr, TR_flFraction, fall);
		if (fall >= 1.0)
		{
			continue;
		}
		best = part;
		get_tr2(tr, TR_vecEndPos, out);
	}
	free_tr2(tr);
	return best > 0.0;
}

/// Sends a unit to a point for a moment; its order stays what it is.
send_round(u, const Float:at[3])
{
	if (g_kind[u] == ST_UNIT_SOLDIER)
	{
		server_cmd("msscript_soldier_order %d move %d %d %d", g_ent[u], floatround(at[0]), floatround(at[1]), floatround(at[2]) + 36);
		return;
	}
	publish(u);
	new post = g_post[u];
	if (post && pev_valid(post))
	{
		set_pev(post, pev_iuser2, ST_ORDER_MOVE);
		set_pev(post, pev_iuser3, 0);
		set_pev(post, pev_fuser1, 0.0);
		engfunc(EngFunc_SetOrigin, post, at);
	}
}

/// A unit that should be on its way and is not: told again, then sent round what is there, and at the end let go. true when it was let go. The units an
/// AI commander orders are helped by it (st_aicmdr.sma), with the map's net.
bool:unstick_unit(u, const Float:o[3], Float:now, bool:holding)
{
	if (st_ai_commander(g_side[u]) && !g_person[u])
	{
		return false;
	}
	if (g_sround[u] > 0.0)
	{
		if (now >= g_sround[u])
		{
			g_sround[u] = 0.0;
			tell_again(u);   // round it or not: its order again
		}
		return false;
	}
	new Float:dx = o[0] - g_sat[u][0], Float:dy = o[1] - g_sat[u][1], bool:on = dx * dx + dy * dy > SU_GOT_ON * SU_GOT_ON;
	if (holding || g_sats[u] <= 0.0 || now < g_sats[u] || on || unit_fights(u))
	{
		g_sat[u][0] = o[0];
		g_sat[u][1] = o[1];
		g_sats[u] = now;
		g_shelp[u] = 0;
		return false;
	}
	new help = St_StuckHelp(floatround(now - g_sats[u], floatround_floor), g_shelp[u]);
	if (help == ST_STUCK_WAIT)
	{
		return false;
	}
	g_shelp[u]++;
	g_nstuck[g_kind[u] == ST_UNIT_BOT ? 0 : 1][help]++;
	if (help == ST_STUCK_NO)
	{
		log_message("[STRATEGY] unit %d (%s) cannot get from %.0f %.0f %.0f to %.0f %.0f: order %d let go", g_ent[u], g_kind[u] == ST_UNIT_BOT ? "bot" : "soldier", o[0], o[1], o[2],
			g_pt[u][0], g_pt[u][1], g_order[u]);
		release_unit(u, ST_END_LAPSED);
		return true;
	}
	new Float:at[3];
	if (help == ST_STUCK_ROUND && way_round(u, g_shelp[u], o, at))
	{
		send_round(u, at);
		g_sround[u] = now + 3.0;
	}
	else
	{
		tell_again(u);
	}
	return false;
}

/// Whoever gave the orders hears how many could not get there.
cant_tell()
{
	new Float:now = get_gametime();
	for (new id = 1; id <= g_maxplayers && id < SU_SLOTS; id++)
	{
		if (!g_cant[id] || (now >= g_cantt[id] && now - g_cantt[id] < 4.0))
		{
			continue;
		}
		if (is_user_connected(id) && !is_user_bot(id))
		{
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Cannot get there", "", "%d of your AI could not get there: free for a new order.", g_cant[id]);
		}
		g_cant[id] = 0;
		g_cantt[id] = now;
	}
}

/* ---- a player's own few, while the AI commands -------------------------------------------------------------------------- */

/// How many units have a player's order now.
own_count(id)
{
	new n = 0;
	for (new u = 0; u < g_n; u++)
	{
		n += (g_person[u] == id && g_order[u] != ST_ORDER_NONE) ? 1 : 0;
	}
	return n;
}

/// Why a player may not order a unit while the AI commands: 0 when that is allowed (St_OwnOrder).
own_why(id, u)
{
	new Float:a[3], Float:b[3], who = unit_person(u);
	pev(id, pev_origin, a);
	pev(g_ent[u], pev_origin, b);
	return St_OwnOrder(who == id, who > 0 && who != id, is_guard(u), unit_drives(u) > 0 || unit_rides(u) > 0, own_count(id), get_pcvar_num(g_cv_own),
		floatround(get_distance_f(a, b)));
}

own_reason(why, text[], len)
{
	switch (why)
	{
		case ST_OWN_OTHER: copy(text, len, "another player's");
		case ST_OWN_GUARD: copy(text, len, "a guard");
		case ST_OWN_SEAT:  copy(text, len, "in a vehicle");
		case ST_OWN_FULL:  formatex(text, len, "you lead %d already", get_pcvar_num(g_cv_own));
		case ST_OWN_FAR:   copy(text, len, "too far away");
		case ST_OWN_OFF:   copy(text, len, "switched off here");
		default:           text[0] = 0;
	}
}

/// The rows for a player who is not the commander, on an AI of the side.
own_rows(id, u)
{
	new side = g_side[u];
	if (!st_ai_commander(side))
	{
		st_menu_row(0, "Orders", "commander only", "Only your side's commander orders the AI.", "");
		return;
	}
	new why = own_why(id, u), note[32], f = why ? 0 : STM_ON;
	own_reason(why, note, charsmax(note));
	st_menu_row(f, "Follow me", note, "It stays with you until you send it back.", "ofollow");
	st_menu_row(f, "Hold here", note, "It stays where it is until you send it back.", "ohold");
	st_menu_row((!why && g_mark_ok[side]) ? STM_ON : 0, "Attack our mark", why ? note : (g_mark_ok[side] ? "" : "no mark yet"), "It attacks the side's newest mark.", "omark");
	if (unit_person(u) == id)
	{
		st_menu_row(STM_ON, "Back to the AI commander", "", "The AI commander orders it again.", "oback");
	}
	st_menu_row(STM_ON | STM_GAP, "Take command", "the AI commands", "You command your side instead of the AI: at once when you are its only player, else by a vote.", "otake");
}

/// One of those rows chosen.
own_do(id, ent, const action[])
{
	if (equal(action, "otake"))
	{
		st_menu_close(id);
		amxclient_cmd(id, "say", ".command");
		return;
	}
	new u = unit_of(ent), side = st_side(id);
	if (u < 0 || g_side[u] != side || !in_play() || !st_ai_commander(side))
	{
		st_menu_note(id, STM_NOTE_REFUSED, "It takes no order now.");
		return;
	}
	new why = own_why(id, u), text[32], Float:at[3], bool:ok = false;
	if (equal(action, "oback"))
	{
		if (unit_person(u) == id)
		{
			release_unit(u, ST_END_RELEASED);
			ok = true;
		}
	}
	else if (why)
	{
		own_reason(why, text, charsmax(text));
		st_menu_note(id, STM_NOTE_REFUSED, "It cannot take that: %s.", text);
		return;
	}
	else
	{
		g_by = id;
		if (equal(action, "ofollow"))
		{
			ok = order_unit(u, ST_ORDER_FOLLOW, at, id) == ST_ORDER_GIVEN;
		}
		else if (equal(action, "ohold"))
		{
			ok = order_unit(u, ST_ORDER_HOLD, at, 0) == ST_ORDER_GIVEN;
		}
		else if (equal(action, "omark") && g_mark_ok[side])
		{
			new target;
			at[0] = g_mark[side][0];
			at[1] = g_mark[side][1];
			at[2] = g_mark[side][2];
			new order = mark_order(side, ST_MARK_ATTACK, at, target);
			ok = order != ST_ORDER_NONE && order_unit(u, order, at, target) == ST_ORDER_GIVEN;
		}
		g_by = 0;
	}
	st_menu_note(id, ok ? STM_NOTE_DONE : STM_NOTE_REFUSED, ok ? "Order given." : "It cannot take that order.");
	if (ok)
	{
		st_menu_close(id);
	}
}

/// Each tick: every order is checked for its end (St_OrderEnd) and for a lapse (St_OrderLapsed).
check_orders()
{
	new Float:now = get_gametime();
	new timeout = get_pcvar_num(g_cv_timeout);
	for (new u = 0; u < g_n; u++)
	{
		new kind = g_order[u];
		if (kind == ST_ORDER_NONE)
		{
			continue;
		}
		new side = g_side[u];
		new Float:o[3];
		pev(g_ent[u], pev_origin, o);
		new bool:gone = false;
		new owner = 0;
		if (kind == ST_ORDER_ATTACK)
		{
			gone = !enemy_building(g_target[u], side);
			if (!gone && !unit_drives(u) && !walker_of(u))
			{
				st_build_charge(g_ent[u], g_target[u]);   // at the wall: rifles do next to nothing to a building
			}
		}
		else if (kind == ST_ORDER_FOLLOW)
		{
			new t = g_target[u];
			gone = t < 1 || t > g_maxplayers || !is_user_alive(t) || st_side(t) != side;
			if (!gone)
			{
				pev(t, pev_origin, g_pt[u]);   // the dot and the leash go with him
			}
		}
		else if (kind == ST_ORDER_CAPTURE)
		{
			owner = st_zone_owner(g_target[u]);
			gone = owner < 0;
		}
		else if (kind == ST_ORDER_BOARD)
		{
			if (board_step(u))
			{
				continue;   // seated (or lost): the order is over
			}
			gone = !boardable(g_target[u], side);
		}
		else if (kind == ST_ORDER_DRIVE)
		{
			if (drive_step(u))
			{
				continue;   // at the wheel (or lost): the order is over
			}
		}
		new dx = floatround(o[0] - g_pt[u][0]), dy = floatround(o[1] - g_pt[u][1]), dz = floatround(o[2] - g_pt[u][2]);
		new bool:reached = St_OrderReached(dx, dy, dz);
		new veh = (kind != ST_ORDER_DRIVE && St_DriveKeeps(kind)) ? unit_drives(u) : 0;
		if (veh && flies(veh) && fly_step(u, veh))
		{
			g_progress_at[u] = now;   // to the pad first, or he waits for those coming aboard: his order goes on after that
			continue;
		}
		if (veh)
		{
			// DRIVERS: the pilot says how it goes
			if (kind == ST_ORDER_FOLLOW && !gone && get_distance_f(g_pt[u], g_sent[u]) > float(ST_DRIVE_REFOLLOW))
			{
				drive_go(u);
			}
			new pilot = pilot_state(veh);
			new dend = St_DriveEnd(kind, pilot);
			if (dend == ST_END_LAPSED)
			{
				end_order(u, ST_END_LAPSED);   // stuck or no way: it ends, and the vehicle holds where it stands
				new Float:here[3];
				pev(veh, pev_origin, here);
				apply_order(u, ST_ORDER_HOLD, here, 0, 0.0, 0.0, true);
				continue;
			}
			reached = dend == ST_END_DONE;
		}
		else if (kind == ST_ORDER_UNLOAD)
		{
			reached = unload_step(u);
		}
		new dist = floatround(floatsqroot(float(dx * dx + dy * dy)));
		new bool:holding = reached || (g_radius[u] > 0.0 && float(dist) <= g_radius[u]) || (kind == ST_ORDER_ATTACK && float(dist) <= SU_HOLDING_FAR);
		if (veh && (pilot_state(veh) == ST_PILOT_ARRIVED || (flies(veh) && pilot_state(veh) == ST_PILOT_DRIVE)))
		{
			holding = true;   // a driver's vehicle stands where its pilot brought it (an attack's standoff, a zone's edge)
		}
		if (St_OrderProgress(g_best[u], dist) || holding)
		{
			if (St_OrderProgress(g_best[u], dist))
			{
				g_best[u] = dist;
			}
			g_progress_at[u] = now;
		}
		else if (g_wn[u] < SU_ROUND_MOST && get_distance_f(o, g_wpt[u]) >= SU_ROUND_STEP)
		{
			// a way that leads round something big first takes it away from its point: it gets on all the same
			g_wpt[u] = o;
			g_wn[u]++;
			g_progress_at[u] = now;
		}
		if (!veh && kind != ST_ORDER_HOLD && kind != ST_ORDER_UNLOAD && unstick_unit(u, o, now, holding || (kind == ST_ORDER_FOLLOW && dist < 350)))
		{
			continue;
		}
		new reason = St_OrderEnd(kind, reached, gone, owner, side);
		if (reason)
		{
			order_done(u, reason);
		}
		else if (St_OrderLapsed(kind, holding, floatround(now - g_progress_at[u], floatround_floor), timeout))
		{
			if (veh)
			{
				end_order(u, ST_END_LAPSED);   // a driver keeps its wheel: its vehicle holds
				apply_order(u, ST_ORDER_HOLD, o, 0, 0.0, 0.0, true);
			}
			else
			{
				release_unit(u, ST_END_LAPSED);
			}
		}
	}
}

/* ---- vehicles: board and unload (M3) -------------------------------------------------------------------------------------- */

/// Whether a vehicle may be boarded by a unit of the side: one of its side's, standing, with a seat free for the AI.
bool:boardable(veh, side)
{
	if (veh <= g_maxplayers || !pev_valid(veh) || !st_vehicle_of(veh) || pev(veh, pev_team) != side || pev(veh, pev_iuser3))
	{
		return false;
	}
	return !off_ground(veh) && St_AiSeat(pev(veh, pev_iuser1), pev(veh, pev_iuser2), 0, false) > 0;
}

/// The side's vehicle whose box is nearest a point (within SU_BUILDING_NEAR), 0 none.
vehicle_near(const Float:at[3], side)
{
	new list[ST_VEH_MAX];
	new n = st_vehicle_list(side, list, ST_VEH_MAX);
	new best = 0, Float:bestd = SU_BUILDING_NEAR;
	for (new i = 0; i < n; i++)
	{
		new Float:a[3], Float:b[3];
		pev(list[i], pev_absmin, a);
		pev(list[i], pev_absmax, b);
		new Float:dx = floatmax(floatmax(a[0] - at[0], at[0] - b[0]), 0.0);
		new Float:dy = floatmax(floatmax(a[1] - at[1], at[1] - b[1]), 0.0);
		new Float:d = floatsqroot(dx * dx + dy * dy);
		if (d <= bestd)
		{
			bestd = d;
			best = list[i];
		}
	}
	return best;
}

/// It stands at a vehicle that does not let it in: after three seconds of that it is a free man again. true: its order is over.
bool:no_entry(u)
{
	static Float:first[SU_MAX_UNITS], Float:last[SU_MAX_UNITS], of[SU_MAX_UNITS];
	new Float:now = get_gametime();
	if (of[u] != g_ent[u] || now - last[u] > 1.5 || now < last[u])
	{
		of[u] = g_ent[u];
		first[u] = now;
	}
	last[u] = now;
	if (now - first[u] < 3.0)
	{
		return false;
	}
	log_amx("[STRATEGY] unit %d gets no seat in vehicle %d (type %d, seats %d): on foot.", g_ent[u], g_target[u], pev(g_target[u], pev_iuser1), pev(g_target[u], pev_iuser2));
	of[u] = 0;
	release_unit(u, ST_END_LOST);
	return true;
}

/// A boarding bot this tick: the walk follows the vehicle; at its box it is seated. true when the order is over (seated or lost).
bool:board_step(u)
{
	new veh = g_target[u], side = g_side[u], ent = g_ent[u];
	new seat, bool:soldier = g_kind[u] == ST_UNIT_SOLDIER;
	if (soldier && g_ride[u])
	{
		ride_step(u);
		return true;   // it rides: nothing else of its order is looked at
	}
	if (!soldier && st_vehicle_seat(ent, seat) == veh && veh)
	{
		order_done(u, ST_END_DONE);   // it is in (St_OrderAfter: it rides)
		return true;
	}
	if (!boardable(veh, side) || (soldier && ride_room(veh) < 1 && !gun_free(veh)))
	{
		release_unit(u, ST_END_LOST);   // gone, a wreck, or full
		return true;
	}
	new Float:vo[3], Float:a[3], Float:b[3], Float:me[3];
	pev(veh, pev_origin, vo);
	pev(veh, pev_absmin, a);
	pev(veh, pev_absmax, b);
	pev(ent, pev_origin, me);
	new Float:dx = floatmax(floatmax(a[0] - me[0], me[0] - b[0]), 0.0);
	new Float:dy = floatmax(floatmax(a[1] - me[1], me[1] - b[1]), 0.0);
	if (dx * dx + dy * dy <= float(ST_BOARD_REACH * ST_BOARD_REACH) && floatabs(me[2] - vo[2]) <= 160.0)
	{
		if (soldier)
		{
			server_cmd("msscript_soldier_order %d board %d %d", ent, veh, get_cvar_num("st_veh_crew_dies") ? 1 : 0);
			server_exec();
			g_ride[u] = veh;
			g_ridein[u] = false;
			g_rideat[u] = get_gametime();
			g_gun[u] = false;
			if (gun_free(veh))
			{
				gun_take(u);
			}
			return true;
		}
		new want = g_person[u] ? St_AiSeatOf(pev(veh, pev_iuser1), pev(veh, pev_iuser2), ST_ROLE_GUNNER) : 0;   // called by a player: the gun first
		if (want <= 0)
		{
			want = St_AiSeat(pev(veh, pev_iuser1), pev(veh, pev_iuser2), 0, false);
		}
		if (want > 0 && st_vehicle_board(ent, veh, want))
		{
			order_done(u, ST_END_DONE);
			return true;
		}
		if (no_entry(u))
		{
			return true;
		}
	}
	// the walk goes where the vehicle is now (a new post when it moved far, so the bot asks for a path again)
	if (get_distance_f(vo, g_pt[u]) > 160.0)
	{
		floor_under(vo, g_pt[u]);
		tell_again(u);
	}
	return false;
}

/* ---- RIDERS: AI soldiers in a vehicle's passenger seats (14.6). msscript hides the soldier's body and lets nobody hurt it (its board order); it has no
 * seat of the game library's, so the free passenger seats are counted here. With the mp.dll that has h9_veh_aigunner it mans the turret's gun when nobody
 * sits there (h9_vehicle_ai.h lays and fires it); a bot or a player who takes that seat has it at once, and the soldier rides on as a passenger, or gets out. */

/// How many soldiers ride in a vehicle's passenger seats.
riders(veh)
{
	new n = 0;
	for (new u = 0; u < g_n; u++)
	{
		n += (g_ride[u] == veh && veh && !g_gun[u]) ? 1 : 0;
	}
	return n;
}

/// Whether a soldier could man its turret's gun now.
bool:gun_free(veh)
{
	new type = pev(veh, pev_iuser1);
	if (St_TypeFlies(type))
	{
		return pilots_fly() && get_cvar_num("h9_veh_soldier_gun") > 0 && St_AiGunSeat(type, pev(veh, pev_iuser2)) > 0;
	}
	return St_SoldierGun(cvar_exists("h9_veh_soldier_gun") && get_cvar_num("h9_veh_soldier_gun") > 0, St_VehSeatRole(type, 2) == ST_ROLE_GUNNER,
		type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL, pev(veh, pev_iuser2), pev(veh, pev_playerclass));
}

/// A soldier that rides goes to the gun. true when it has it.
bool:gun_take(u)
{
	new veh = g_ride[u];
	if (flies(veh))
	{
		new seat = St_AiGunSeat(pev(veh, pev_iuser1), pev(veh, pev_iuser2));
		server_cmd("h9_veh_aigunner %d %d %d", veh, g_ent[u], seat);
		server_exec();
		g_gunseat[u] = seat;
		g_gun[u] = has_gun(u, veh);
		return g_gun[u];
	}
	server_cmd("h9_veh_aigunner %d %d", veh, g_ent[u]);
	server_exec();
	g_gun[u] = pev(veh, pev_playerclass) == g_ent[u];
	return g_gun[u];
}

/// Whether a soldier still has the gun it took: a bot or a player who takes the seat has it at once.
bool:has_gun(u, veh)
{
	if (!flies(veh))
	{
		return pev(veh, pev_playerclass) == g_ent[u];
	}
	new s = g_gunseat[u];
	if (s < 2 || s > 4 || !((pev(veh, pev_iuser2) >> (s - 1)) & 1))
	{
		return false;
	}
	return pev(veh, s == 2 ? pev_euser2 : (s == 3 ? pev_euser3 : pev_euser4)) <= 0;
}

/// Whether a vehicle is a helicopter or a gunship.
bool:flies(veh)
{
	return St_TypeFlies(pev(veh, pev_iuser1));
}

/// Whether this mp.dll has AI pilots who fly (h9_heli_pilot).
bool:pilots_fly()
{
	return cvar_exists("h9_heli_pilot") && get_cvar_num("h9_heli_pilot") > 0;
}

/// The passenger seats of a vehicle nobody sits or rides in; less than 0 when players took more since.
ride_room(veh)
{
	new type = pev(veh, pev_iuser1), taken = pev(veh, pev_iuser2), n = 0;
	for (new s = 1; s <= St_VehSeats(type); s++)
	{
		n += (St_VehSeatRole(type, s) == ST_ROLE_PASSENGER && ((taken >> (s - 1)) & 1) == 0) ? 1 : 0;
	}
	return n - riders(veh);
}

bool:off_ground(veh)
{
	new Float:o[3], Float:f[3];
	if (!flies(veh))
	{
		return false;
	}
	if (cvar_exists("h9_heli_pilot"))
	{
		new Float:height;
		pev(veh, pev_fuser4, height);   // mp.dll says it: 0 on its skids
		return height > 0.0;
	}
	pev(veh, pev_origin, o);
	floor_under(o, f);
	return o[2] - f[2] > 200.0;
}

/// A soldier that rides, each tick: it goes where its vehicle goes. Out when the vehicle is gone or a wreck (msscript sees to its body), when a player
/// took the seat, and when whoever called it got out: then it follows that player.
ride_step(u)
{
	new veh = g_ride[u], who = g_person[u], Float:now = get_gametime(), seat;
	if (!pev_valid(veh) || !st_vehicle_of(veh) || pev(veh, pev_iuser3))
	{
		g_ride[u] = 0;
		g_gun[u] = false;
		release_unit(u, ST_END_LOST);
		return;
	}
	g_progress_at[u] = now;
	new Float:o[3];
	pev(veh, pev_origin, o);
	g_pt[u][0] = o[0];
	g_pt[u][1] = o[1];
	g_pt[u][2] = o[2];
	if (g_gun[u] && !has_gun(u, veh))
	{
		g_gun[u] = false;   // a bot or a player has the seat now
	}
	if (!g_gun[u] && gun_free(veh))
	{
		gun_take(u);
	}
	if (!g_gun[u])   // (the vehicle itself holds the one at the gun in its seat)
	{
		o[2] += 44.0;
		engfunc(EngFunc_SetOrigin, g_ent[u], o);
	}
	if (off_ground(veh))
	{
		return;   // nobody is put out in the air
	}
	if (!g_gun[u] && ride_room(veh) < 0)
	{
		release_unit(u, ST_END_LOST);
		return;
	}
	if (who < 1 || who > g_maxplayers)
	{
		return;
	}
	new bool:there = is_user_alive(who) && st_side(who) == g_side[u];
	if (there && st_vehicle_seat(who, seat) == veh)
	{
		g_ridein[u] = true;
		g_rideat[u] = now;
		return;
	}
	if (now - g_rideat[u] < (g_ridein[u] ? 2.0 : 60.0))
	{
		return;
	}
	new Float:none[3], bool:follows = g_ridein[u] && there;
	release_unit(u, ST_END_DONE);
	if (follows)
	{
		g_by = who;
		order_unit(u, ST_ORDER_FOLLOW, none, who);
		g_by = 0;
	}
}

/// Out beside its vehicle.
ride_out(u)
{
	new veh = g_ride[u], bool:gun = g_gun[u];
	g_ride[u] = 0;
	g_gun[u] = false;
	if (veh <= g_maxplayers || !pev_valid(veh))
	{
		return;
	}
	if (gun && flies(veh))
	{
		server_cmd("h9_veh_aigunner %d %d 0", veh, g_ent[u]);
	}
	else if (gun)
	{
		server_cmd("h9_veh_aigunner %d 0", veh);
	}
	new at[3];
	beside_of(veh, at);
	server_cmd("msscript_soldier_order %d unload %d %d %d", g_ent[u], at[0], at[1], at[2]);
	server_exec();
}

/// A point on the right of a vehicle, clear of its box.
beside_of(veh, at[3])
{
	new Float:o[3], Float:ang[3], Float:mx[3];
	pev(veh, pev_origin, o);
	pev(veh, pev_angles, ang);
	pev(veh, pev_maxs, mx);
	new Float:side = floatmax(mx[0], mx[1]) + 48.0;
	at[0] = floatround(o[0] + floatsin(ang[1], degrees) * side);
	at[1] = floatround(o[1] - floatcos(ang[1], degrees) * side);
	at[2] = floatround(o[2]) + 40;
}

/// A seated unit with an unload order: out once its vehicle is near the point. true when it is out (done).
bool:unload_step(u)
{
	new ent = g_ent[u];
	new seat;
	new veh = st_vehicle_seat(ent, seat);
	if (!veh)
	{
		return true;   // out already (put out, the vehicle gone)
	}
	new Float:pt[3];
	pt[0] = g_pt[u][0];
	pt[1] = g_pt[u][1];
	if (!off_ground(veh) && unload_near(veh, pt))
	{
		st_vehicle_unboard(ent);
		return true;
	}
	return false;
}

/// Whether a vehicle is where those aboard get out for an unload at a point: near it; what flies, within ST_AIR_NEAR of it.
bool:unload_near(veh, const Float:pt[3])
{
	new Float:vo[3];
	pev(veh, pev_origin, vo);
	new Float:dx = vo[0] - pt[0], Float:dy = vo[1] - pt[1], Float:reach = float(flies(veh) ? ST_AIR_NEAR : ST_UNLOAD_REACH);
	return dx * dx + dy * dy <= reach * reach;
}

/* ---- drivers (8.10.10): a unit at the wheel drives its vehicle through reTS's pilot ------------------------------------------ */

/// The walker a bot wears (st_mech), 0 none: he walks and shoots as a man, no vehicle's pilot steers it.
walker_of(u)
{
	if (g_kind[u] != ST_UNIT_BOT)
	{
		return 0;
	}
	new seat, veh = st_vehicle_seat(g_ent[u], seat);
	return (veh && seat == 1 && pev(veh, pev_iuser1) == ST_VEH_WALKER) ? veh : 0;
}

/// The vehicle a unit drives (0 none): a bot in seat 1, or a soldier reTS holds at the wheel as its AI driver (the vehicle's vuser4[1]).
unit_drives(u)
{
	new ent = g_ent[u];
	if (g_kind[u] == ST_UNIT_BOT)
	{
		new seat;
		new veh = st_vehicle_seat(ent, seat);
		return (veh && seat == 1 && pev(veh, pev_iuser1) != ST_VEH_WALKER) ? veh : 0;   // a walker has no AI pilot: walker_of
	}
	new veh = g_park[u];
	if (veh <= g_maxplayers || !pev_valid(veh) || pev(veh, pev_iuser3))
	{
		g_park[u] = 0;
		return 0;
	}
	new Float:v[3];
	pev(veh, pev_vuser4, v);
	if (floatround(v[1]) != ent)
	{
		g_park[u] = 0;
		return 0;
	}
	return veh;
}

/// The pilot's state of a vehicle (ST_PILOT_*), as reTS publishes it.
pilot_state(veh)
{
	new Float:v[3];
	pev(veh, pev_vuser4, v);
	return floatround(v[0]);
}

/// How many of a side's units drive now; what flies is not counted (st_ai_drivers is for the ground).
drivers_of(side)
{
	new n = 0;
	for (new u = 0; u < g_n; u++)
	{
		new veh = g_side[u] == side ? unit_drives(u) : 0;
		if (veh && !flies(veh))
		{
			n++;
		}
	}
	return n;
}

/// Whether a vehicle takes an AI driver of the side: its own, standing, the wheel free and kept for nobody, and the side under st_ai_drivers.
bool:drivable(veh, side)
{
	if (veh <= g_maxplayers || !pev_valid(veh) || !st_vehicle_of(veh) || pev(veh, pev_team) != side)
	{
		return false;
	}
	new Float:v[3];
	pev(veh, pev_vuser4, v);
	if (floatround(v[1]) != 0)
	{
		return false;   // an AI driver has it
	}
	if (flies(veh))
	{
		return pilots_fly() && get_pcvar_num(g_cv_drivers) > 0 && !off_ground(veh) && St_DriveSeatFree(pev(veh, pev_iuser2), pev(veh, pev_iuser4), pev(veh, pev_iuser3));
	}
	return St_DriveSeatFree(pev(veh, pev_iuser2), pev(veh, pev_iuser4), pev(veh, pev_iuser3)) &&
		(pev(veh, pev_iuser1) == ST_VEH_WALKER || St_DriveRoom(drivers_of(side), get_pcvar_num(g_cv_drivers)));   // st_ai_drivers counts those reTS steers
}

/// A driver's order sent to its vehicle's pilot: where to go and how near is there (hold: stand).
drive_go(u)
{
	new veh = unit_drives(u);
	if (!veh)
	{
		return;
	}
	new kind = g_order[u];
	if (flies(veh))
	{
		fly_go(u, veh);
		return;
	}
	if (kind == ST_ORDER_HOLD || kind == ST_ORDER_NONE)
	{
		server_cmd("h9_veh_pilot %d stop", veh);
		return;
	}
	new arrive = St_DriveArrive(kind, floatround(g_radius[u]), pev(veh, pev_iuser1) == ST_VEH_TANK);
	g_sent[u][0] = g_pt[u][0];
	g_sent[u][1] = g_pt[u][1];
	g_sent[u][2] = g_pt[u][2];
	server_cmd("h9_veh_pilot %d go %d %d %d %d", veh, floatround(g_pt[u][0]), floatround(g_pt[u][1]), floatround(g_pt[u][2]) + 36, arrive);
}

/* ---- FLYERS: an AI pilot (8.11.8) ---------------------------------------------------------------------------------------- */

/// The side's finished Helipad nearest a point, within reach (0: any), with nobody else on it or on his way to it. 0 none; at: its middle.
pad_for(side, veh, const Float:near[3], Float:reach, Float:at[3])
{
	new most = min(st_building_max(), ST_MAX_BUILDINGS), best = 0, Float:bestd = reach > 0.0 ? reach : 99999.0;
	for (new b = 1; b <= most; b++)
	{
		new bs, e, kind, bool:alive, bool:ready, Float:o[3];
		if (!st_building_info(b, bs, e, kind, alive, ready) || bs != side || kind != ST_BLD_HELIPAD || !alive || !ready || !pev_valid(e))
		{
			continue;
		}
		pev(e, pev_origin, o);
		new Float:dx = o[0] - near[0], Float:dy = o[1] - near[1], Float:d = floatsqroot(dx * dx + dy * dy);
		if (d < bestd && pad_open(veh, e, o))
		{
			bestd = d;
			best = e;
			at[0] = o[0];
			at[1] = o[1];
			at[2] = o[2];
		}
	}
	return best;
}

bool:pad_open(veh, pad, const Float:at[3])
{
	for (new u = 0; u < g_n; u++)
	{
		if (g_home[u] == pad && unit_drives(u) != veh)
		{
			return false;
		}
	}
	new list[ST_VEH_MAX];
	for (new side = 1; side <= St_Sides(); side++)
	{
		new n = st_vehicle_list(side, list, ST_VEH_MAX);
		for (new i = 0; i < n; i++)
		{
			new Float:o[3];
			pev(list[i], pev_origin, o);
			if (list[i] != veh && floatabs(o[0] - at[0]) < 260.0 && floatabs(o[1] - at[1]) < 260.0 && floatabs(o[2] - at[2]) < 300.0)
			{
				return false;
			}
		}
	}
	return true;
}

/// An AI pilot's order, sent to mp.dll. While he waits for somebody or is under way to the pad it is sent afterwards (fly_step).
fly_go(u, veh)
{
	if (g_home[u])
	{
		return;
	}
	new Float:o[3], Float:at[3], Float:to[3], kind = g_order[u], bool:pad = false;
	to[0] = g_pt[u][0];
	to[1] = g_pt[u][1];
	to[2] = g_pt[u][2];
	new x = floatround(to[0]), y = floatround(to[1]), z = floatround(to[2]) + 20;
	pev(veh, pev_origin, o);
	new Float:dx = o[0] - to[0], Float:dy = o[1] - to[1];
	if (kind == ST_ORDER_MOVE || kind == ST_ORDER_UNLOAD)
	{
		pad = pad_for(g_side[u], veh, to, float(ST_AIR_PAD), at) > 0;
	}
	new mode = St_FlyMode(kind, pev(veh, pev_iuser1) == ST_VEH_GUNSHIP || pev(veh, pev_iuser1) == ST_VEH_VTOL, dx * dx + dy * dy < 700.0 * 700.0, pad);
	if (mode != ST_FLY_STAY && !off_ground(veh))
	{
		if (g_airwait[u] <= 0.0)
		{
			g_airwait[u] = get_gametime();
		}
		if (St_FlyWaits(coming_aboard(veh), floatround(get_gametime() - g_airwait[u], floatround_floor)) || St_FlySettles(person_since(veh)))
		{
			return;   // those who were told to get in first; a person who has just climbed in has a few seconds to change his mind
		}
	}
	g_airwait[u] = 0.0;
	g_sent[u][0] = to[0];
	g_sent[u][1] = to[1];
	g_sent[u][2] = to[2];
	switch (mode)
	{
		case ST_FLY_STAY:
		{
			server_cmd("h9_veh_pilot %d stop", veh);
		}
		case ST_FLY_GO:
		{
			server_cmd("h9_veh_pilot %d go %d %d %d", veh, x, y, z);
		}
		case ST_FLY_LAND:
		{
			server_cmd("h9_veh_pilot %d land %d %d %d %d", veh, x, y, z, ST_AIR_LAND);
		}
		case ST_FLY_PAD:
		{
			server_cmd("h9_veh_pilot %d land %d %d %d", veh, floatround(at[0]), floatround(at[1]), floatround(at[2]));
		}
		default:
		{
			server_cmd("h9_veh_pilot %d circle %d %d %d 0 %d", veh, x, y, z, mode == ST_FLY_ATTACK ? 1 : 0);
		}
	}
	server_exec();
	if (mode != ST_FLY_STAY)
	{
		log_message("[STRATEGY] flyer %d of side %d: AI pilot %d, order %d, %s to %d %d, %d aboard", veh, g_side[u], g_ent[u], kind,
			mode == ST_FLY_GO ? "flies" : (mode == ST_FLY_LAND ? "lands near" : (mode == ST_FLY_PAD ? "lands on the pad" : "circles")), x, y, aboard(veh));
	}
}

/// A seat of a vehicle was taken (st_vehicles): a person's is remembered, for the AI pilot who is about to leave.
public st_vehicle_crew(ent, id, seat, bool:in)
{
	new h = st_vehicle_of(ent);
	if (in && h >= 1 && h <= ST_VEH_MAX && is_user_connected(id) && !is_user_bot(id))
	{
		g_gotveh[h] = ent;
		g_gotat[h] = get_gametime();
	}
}

/// Seconds since a person took a seat in a vehicle, -1 nobody has.
person_since(veh)
{
	new h = st_vehicle_of(veh);
	if (h < 1 || h > ST_VEH_MAX || g_gotveh[h] != veh || g_gotat[h] > get_gametime())
	{
		return -1;
	}
	return floatround(get_gametime() - g_gotat[h], floatround_floor);
}

/// How many are in a vehicle: its seats taken and the soldiers who ride.
aboard(veh)
{
	new bits = pev(veh, pev_iuser2), n = riders(veh);
	while (bits)
	{
		n += bits & 1;
		bits >>= 1;
	}
	return n;
}

/// How many units are on their way to get into a vehicle.
coming_aboard(veh)
{
	new n = 0;
	for (new u = 0; u < g_n; u++)
	{
		n += (g_order[u] == ST_ORDER_BOARD && g_target[u] == veh && !g_ride[u]) ? 1 : 0;
	}
	return n;
}

/// An AI pilot each tick: those coming aboard, and the way home to be mended and armed. true while his order has to wait.
bool:fly_step(u, veh)
{
	new Float:now = get_gametime(), Float:at[3];
	if (g_airwait[u] > 0.0)
	{
		fly_go(u, veh);
		return g_airwait[u] > 0.0;
	}
	if (g_airk[u])
	{
		return true;   // he goes down to get out
	}
	new Float:hp, Float:most, Float:shots[3], Float:rest[3];
	pev(veh, pev_health, hp);
	pev(veh, pev_max_health, most);
	pev(veh, pev_vuser1, shots);
	pev(veh, pev_vuser2, rest);
	new hull = most > 0.0 ? floatround(hp * 100.0 / most) : 100, rounds = floatround(shots[0] + shots[1] + shots[2] + rest[0]);
	if (!g_home[u])
	{
		if (now < g_homeat[u] || !St_FlyHome(hull, get_pcvar_num(g_cv_home), (pev(veh, pev_iuser1) == ST_VEH_GUNSHIP || pev(veh, pev_iuser1) == ST_VEH_VTOL) ? floatround(shots[0]) : -1))
		{
			return false;
		}
		new Float:o[3];
		pev(veh, pev_origin, o);
		new pad = pad_for(g_side[u], veh, o, 0.0, at);
		if (!pad)
		{
			g_homeat[u] = now + 5.0;
			return false;   // none is free: asked again in five seconds
		}
		g_home[u] = pad;
		g_homeat[u] = now;
		g_homein[u] = 0.0;
		server_cmd("h9_veh_pilot %d land %d %d %d", veh, floatround(at[0]), floatround(at[1]), floatround(at[2]));
		server_exec();
		log_message("[STRATEGY] flyer %d of side %d turns back to its Helipad: hull %d, %d rounds", veh, g_side[u], hull, rounds);
		return true;
	}
	new pilot = pilot_state(veh);
	if (!pev_valid(g_home[u]) || (pilot != ST_PILOT_DRIVE && pilot != ST_PILOT_ARRIVED) || now - g_homeat[u] > 240.0)
	{
		g_home[u] = 0;
		g_homeat[u] = now + 20.0;   // the pad fell or is taken: on with the order
		drive_go(u);
		return g_airwait[u] > 0.0;
	}
	if (pilot != ST_PILOT_ARRIVED || off_ground(veh))
	{
		return true;
	}
	if (g_homein[u] <= 0.0)
	{
		g_homein[u] = now;
		g_homeup[u] = now;
		g_homearm[u] = rounds;
	}
	if (rounds > g_homearm[u])
	{
		g_homearm[u] = rounds;
		g_homeup[u] = now;
	}
	if (!St_FlyServed(hull, now - g_homeup[u] < 2.5, floatround(now - g_homein[u], floatround_floor)))
	{
		return true;
	}
	log_message("[STRATEGY] flyer %d of side %d leaves its Helipad: hull %d, %d rounds", veh, g_side[u], hull, rounds);
	g_home[u] = 0;
	g_homeat[u] = now + 10.0;
	drive_go(u);
	return g_airwait[u] > 0.0;
}

/// A unit takes the wheel of a vehicle: a bot in seat 1, a soldier hidden by msscript and seated by reTS. true when it did.
bool:drive_seat(u, veh)
{
	new ent = g_ent[u];
	if (g_kind[u] == ST_UNIT_BOT)
	{
		return st_vehicle_board(ent, veh, 1) != 0;
	}
	server_cmd("msscript_soldier_order %d board %d %d", ent, veh, get_cvar_num("st_veh_crew_dies") ? 1 : 0);
	server_cmd("h9_veh_aidriver %d %d", veh, ent);
	server_exec();
	g_park[u] = veh;
	return unit_drives(u) == veh;
}

/// A driver gets out, beside its vehicle (a bot through st_vehicles, a soldier through reTS and msscript).
drive_leave(u)
{
	new veh = unit_drives(u);
	if (!veh)
	{
		return;
	}
	if (g_kind[u] == ST_UNIT_BOT)
	{
		st_vehicle_unboard(g_ent[u]);
		return;
	}
	new at[3];
	beside_of(veh, at);
	server_cmd("h9_veh_aidriver %d 0", veh);
	server_cmd("msscript_soldier_order %d unload %d %d %d", g_ent[u], at[0], at[1], at[2]);
	server_exec();
	g_park[u] = 0;
}

/// A unit ordered to drive, this tick: the walk follows the vehicle; at its box it takes the wheel. true when the order is over.
bool:drive_step(u)
{
	new veh = g_target[u], side = g_side[u], ent = g_ent[u];
	if (veh && walker_of(u) == veh)
	{
		order_done(u, ST_END_DONE);
		return true;
	}
	if (unit_drives(u) == veh && veh)
	{
		order_done(u, ST_END_DONE);   // at the wheel (St_OrderAfter: it holds)
		server_cmd("h9_veh_pilot %d stop", veh);
		return true;
	}
	if (!drivable(veh, side))
	{
		release_unit(u, ST_END_LOST);   // gone, a wreck, taken, or the side has its drivers
		return true;
	}
	new Float:vo[3], Float:a[3], Float:b[3], Float:me[3];
	pev(veh, pev_origin, vo);
	pev(veh, pev_absmin, a);
	pev(veh, pev_absmax, b);
	pev(ent, pev_origin, me);
	new Float:dx = floatmax(floatmax(a[0] - me[0], me[0] - b[0]), 0.0);
	new Float:dy = floatmax(floatmax(a[1] - me[1], me[1] - b[1]), 0.0);
	if (dx * dx + dy * dy <= float(ST_BOARD_REACH * ST_BOARD_REACH) && floatabs(me[2] - vo[2]) <= 160.0)
	{
		if (drive_seat(u, veh))
		{
			order_done(u, ST_END_DONE);
			if (pev(veh, pev_iuser1) == ST_VEH_WALKER)
			{
				return true;
			}
			server_cmd("h9_veh_pilot %d stop", veh);
			return true;
		}
		if (no_entry(u))
		{
			return true;
		}
	}
	if (get_distance_f(vo, g_pt[u]) > 160.0)
	{
		floor_under(vo, g_pt[u]);
		if (g_kind[u] == ST_UNIT_BOT)
		{
			publish(u);
		}
		else
		{
			tell_soldier(u);
		}
	}
	return false;
}

/// An unload to a driver: every AI passenger of its vehicle gets an unload at the same point (those at an aircraft's guns stay).
unload_passengers(veh, const Float:pt[3])
{
	for (new u = 0; u < g_n; u++)
	{
		new seat;
		if (flies(veh) && (g_gun[u] || (g_kind[u] == ST_UNIT_BOT && st_vehicle_seat(g_ent[u], seat) == veh && St_VehSeatRole(pev(veh, pev_iuser1), seat) != ST_ROLE_PASSENGER)))
		{
			continue;   // the crew at an aircraft's guns stays with it
		}
		if (g_kind[u] == ST_UNIT_BOT && st_vehicle_seat(g_ent[u], seat) == veh && seat != 1)
		{
			apply_order(u, ST_ORDER_UNLOAD, pt, veh, 0.0, 0.0, true);
		}
		else if (g_kind[u] == ST_UNIT_SOLDIER && g_ride[u] == veh)
		{
			if (!flies(veh) || (!off_ground(veh) && unload_near(veh, pt)))
			{
				release_unit(u, ST_END_DONE);
				continue;
			}
			g_airk[u] = ST_ORDER_UNLOAD;   // where it lands (air_step)
			g_airt[u] = veh;
			g_airby[u] = g_by;
			g_airp[u][0] = pt[0];
			g_airp[u][1] = pt[1];
			g_airp[u][2] = pt[2];
		}
	}
}

/// Every order ends (the match is over, the mode went off): reason for each.
release_all(reason)
{
	for (new u = 0; u < g_n; u++)
	{
		if (g_order[u] != ST_ORDER_NONE || g_post[u])
		{
			release_unit(u, reason);
		}
	}
}

/// The order dots of each side: the points of its units' orders, one per kind within SU_DOT_MERGE, at most SU_MAX_DOTS.
build_dots()
{
	arrayset(g_dotn, 0, sizeof g_dotn);
	for (new u = 0; u < g_n; u++)
	{
		new k = St_OrderDot(g_order[u]);
		new side = g_side[u];
		if (k == ST_DOT_NONE || g_dotn[side] >= SU_MAX_DOTS)
		{
			continue;
		}
		new bool:merged = false;
		for (new d = 0; d < g_dotn[side] && !merged; d++)
		{
			if (g_dotkind[side][d] == k && get_distance_f(g_dot[side][d], g_pt[u]) < SU_DOT_MERGE)
			{
				merged = true;
			}
		}
		if (!merged)
		{
			new d = g_dotn[side]++;
			g_dotkind[side][d] = k;
			g_dot[side][d][0] = g_pt[u][0];
			g_dot[side][d][1] = g_pt[u][1];
			g_dot[side][d][2] = g_pt[u][2];
		}
	}
}

/* ---- the tick ---------------------------------------------------------------------------------------------------------- */

public task_tick()
{
	if (!active())
	{
		if (g_n > 0)
		{
			release_all(ST_END_RELEASED);
			g_n = 0;
		}
		return;
	}
	refresh_units();
	if (st_phase() != ST_PHASE_PLAY)
	{
		release_all(ST_END_RELEASED);
	}
	else
	{
		officers_check();
		for (new u = 0; u < g_n; u++)
		{
			air_step(u);
		}
		check_orders();
		cant_tell();
		help_build();
	}
	build_dots();
	for (new side = 1; side <= St_Sides(); side++)
	{
		new id = st_commander(side);
		if (id > 0 && id <= g_maxplayers && is_user_connected(id))
		{
			send_units(id);
		}
	}
}

public st_phase_changed(old, now)
{
	if (now != ST_PHASE_PLAY)
	{
		release_all(ST_END_RELEASED);
	}
	// a new match: the groups, the selections and the marks of the last one go
	if (now == ST_PHASE_VOTE || now == ST_PHASE_OFF)
	{
		for (new u = 0; u < g_n; u++)
		{
			g_groups[u] = 0;
		}
		for (new id = 0; id < SU_SLOTS; id++)
		{
			g_seln[id] = 0;
			g_picked[id] = 0;
		}
		arrayset(g_mark_group, 0, sizeof g_mark_group);
		arrayset(g_mark_ok, false, sizeof g_mark_ok);
	}
}

public st_commander_changed(side, now, old)
{
	for (new u = 0; u < g_n; u++)
	{
		if (g_side[u] == side)
		{
			g_person[u] = 0;   // the chair changed hands: whoever has it now orders them
		}
	}
	if (old > 0 && old < SU_SLOTS)
	{
		g_seln[old] = 0;
		g_picked[old] = 0;
	}
}

public client_disconnected(id)
{
	if (id > 0 && id < SU_SLOTS)
	{
		g_seln[id] = 0;
		g_picked[id] = 0;
	}
}

/* ---- selecting --------------------------------------------------------------------------------------------------------- */

/// Whether a unit (table slot) is one of a commander's side and of the kinds asked for (ST_UNIT_* bits).
bool:unit_fits(u, side, kinds)
{
	return u >= 0 && g_side[u] == side && (g_kind[u] & kinds) != 0;
}

/// The commander's selection, checked: units that died or changed side are dropped. Returns how many remain.
sel_clean(id)
{
	new side = st_side(id), n = 0;
	for (new i = 0; i < g_seln[id]; i++)
	{
		if (unit_fits(unit_of(g_sel[id][i]), side, ST_UNIT_ANY))
		{
			g_sel[id][n++] = g_sel[id][i];
		}
	}
	g_seln[id] = n;
	return n;
}

bool:sel_has(id, ent)
{
	for (new i = 0; i < g_seln[id]; i++)
	{
		if (g_sel[id][i] == ent)
		{
			return true;
		}
	}
	return false;
}

/// The selection after a box, a click or a list (hits, as table slots): St_SelAfter for each unit of his side, at most st_select_max.
sel_apply(id, const hits[], nhits, mode)
{
	new side = st_side(id);
	new most = St_SelMax(get_pcvar_num(g_cv_select_max), SU_SEL_CAP);
	new keep[SU_SEL_CAP], n = 0;
	sel_clean(id);
	// those selected before, in their order
	for (new i = 0; i < g_seln[id]; i++)
	{
		new u = unit_of(g_sel[id][i]);
		new bool:hit = false;
		for (new h = 0; h < nhits && !hit; h++)
		{
			hit = hits[h] == u;
		}
		if (St_SelAfter(true, hit, mode) && n < most)
		{
			keep[n++] = g_sel[id][i];
		}
	}
	// then the new ones
	for (new h = 0; h < nhits && n < most; h++)
	{
		new u = hits[h];
		if (!unit_fits(u, side, ST_UNIT_ANY) || sel_has(id, g_ent[u]))
		{
			continue;
		}
		if (St_SelAfter(false, true, mode))
		{
			keep[n++] = g_ent[u];
		}
	}
	for (new i = 0; i < n; i++)
	{
		g_sel[id][i] = keep[i];
	}
	g_seln[id] = n;
	g_picked[id] = 0;
	send_units(id);
	return n;
}

/// The units of the commander's side within a floor rectangle.
sel_box(id, x1, y1, x2, y2, mode, kinds)
{
	new side = st_side(id);
	new hits[SU_MAX_UNITS], n = 0;
	for (new u = 0; u < g_n; u++)
	{
		if (!unit_fits(u, side, kinds))
		{
			continue;
		}
		new Float:o[3];
		pev(g_ent[u], pev_origin, o);
		if (St_RectHas(floatround(o[0]), floatround(o[1]), x1, y1, x2, y2))
		{
			hits[n++] = u;
		}
	}
	return sel_apply(id, hits, n, mode);
}

/// The unit of the side nearest a point (ST_PICK_RADIUS); -1 none.
pick_near(side, x, y)
{
	new best = -1, bestd2 = -1;
	for (new u = 0; u < g_n; u++)
	{
		if (!unit_fits(u, side, ST_UNIT_ANY))
		{
			continue;
		}
		new Float:o[3];
		pev(g_ent[u], pev_origin, o);
		new dx = floatround(o[0]) - x, dy = floatround(o[1]) - y;
		if (St_PickBetter(dx, dy, bestd2))
		{
			best = u;
			bestd2 = dx * dx + dy * dy;
		}
	}
	return best;
}

/// The side's units nearest a point, at most most of them (the menu's "nearest 8", "within 1500 of my aim": within, 0 no limit).
sel_near(id, const Float:at[3], most, Float:within)
{
	new side = st_side(id);
	new hits[SU_MAX_UNITS], Float:dist[SU_MAX_UNITS], n = 0;
	for (new u = 0; u < g_n; u++)
	{
		if (!unit_fits(u, side, ST_UNIT_ANY))
		{
			continue;
		}
		new Float:o[3];
		pev(g_ent[u], pev_origin, o);
		new Float:d = get_distance_f(o, at);
		if (within > 0.0 && d > within)
		{
			continue;
		}
		// insertion by distance
		new k = n++;
		while (k > 0 && dist[k - 1] > d)
		{
			hits[k] = hits[k - 1];
			dist[k] = dist[k - 1];
			k--;
		}
		hits[k] = u;
		dist[k] = d;
	}
	return sel_apply(id, hits, min(n, most), ST_SEL_REPLACE);
}

/// A group of the side becomes the commander's selection.
sel_group(id, group)
{
	new side = st_side(id);
	new hits[SU_MAX_UNITS], n = 0;
	for (new u = 0; u < g_n; u++)
	{
		if (unit_fits(u, side, ST_UNIT_ANY) && St_GroupHas(g_groups[u], group))
		{
			hits[n++] = u;
		}
	}
	n = sel_apply(id, hits, n, ST_SEL_REPLACE);
	g_picked[id] = group;
	send_units(id);
	return n;
}

/// The side's group becomes exactly these units (table slots of that side). Returns how many are in it.
group_set(side, group, const units[], n)
{
	if (!St_GroupBit(group))
	{
		return 0;
	}
	for (new u = 0; u < g_n; u++)
	{
		if (g_side[u] == side)
		{
			g_groups[u] = St_GroupSet(g_groups[u], group, false);
		}
	}
	new count = 0;
	for (new i = 0; i < n; i++)
	{
		new u = units[i];
		if (u >= 0 && u < g_n && g_side[u] == side && !St_GroupHas(g_groups[u], group))
		{
			g_groups[u] = St_GroupSet(g_groups[u], group, true);
			count++;
		}
	}
	return count;
}

/// The commander's selection (checked) as table slots.
sel_slots(id, out[])
{
	new n = sel_clean(id);
	for (new i = 0; i < n; i++)
	{
		out[i] = unit_of(g_sel[id][i]);
	}
	return n;
}

/// The units a mark or an order of the commander goes to: his selection, else (marks) the side's chosen group.
order_set(id, out[], bool:or_mark_group)
{
	new n = sel_slots(id, out);
	new side = st_side(id);
	if (n == 0 && or_mark_group && (St_IsSide(side)) && g_mark_group[side] > 0)
	{
		for (new u = 0; u < g_n; u++)
		{
			if (g_side[u] == side && St_GroupHas(g_groups[u], g_mark_group[side]))
			{
				out[n++] = u;
			}
		}
	}
	return n;
}

/// An order to units (table slots): how many took it; ST_ORDER_NOT_YET for build.
order_many(const units[], n, kind, const Float:origin[3], target, bool:queue = false)
{
	if (St_OrderLater(kind))
	{
		return ST_ORDER_NOT_YET;   // build
	}
	new given = 0;
	for (new i = 0; i < n; i++)
	{
		g_nth = i;
		if (queue_order(units[i], kind, origin, target, queue) == ST_ORDER_GIVEN)
		{
			given++;
		}
	}
	g_nth = 0;
	return given;
}

/* ---- the commander's feed (H9StUnits) ---------------------------------------------------------------------------------- */

bool:wants_feed(id)
{
	if (is_user_bot(id) || !is_user_connected(id))
	{
		return false;
	}
	new info[4];
	h9_uinfo_get(id, "_h9st", info, charsmax(info));
	return info[0] == '1';
}

w_begin(op)
{
	g_len = 0;
	w_byte(op);
}

w_byte(v)
{
	if (g_len < sizeof(g_buf))
	{
		g_buf[g_len++] = v & 0xFF;
	}
}

w_short(v)
{
	w_byte(v & 0xFF);
	w_byte((v >> 8) & 0xFF);
}

w_send(id)
{
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	for (new i = 0; i < g_len; i++)
	{
		write_byte(g_buf[i]);
	}
	message_end();
}

/// Every unit of the commander's side, whether selected, its lowest group and its order, in parts of SU_PER_MSG.
send_units(id)
{
	if (!active() || !wants_feed(id) || !st_is_commander(id))
	{
		return;
	}
	new side = st_side(id);
	sel_clean(id);
	new list[SU_MAX_UNITS], total = 0;
	for (new u = 0; u < g_n; u++)
	{
		if (g_side[u] == side)
		{
			list[total++] = u;
		}
	}
	new at = 0;
	do
	{
		new n = min(total - at, SU_PER_MSG);
		new parts = (at == 0 ? 1 : 0) | (at + n >= total ? 2 : 0);
		w_begin(SU_OP_UNITS);
		w_byte(parts);
		w_byte(g_picked[id]);
		w_byte(n);
		for (new i = 0; i < n; i++)
		{
			new u = list[at + i];
			new Float:o[3];
			pev(g_ent[u], pev_origin, o);
			w_short(g_ent[u]);
			w_byte(g_kind[u] | (sel_has(id, g_ent[u]) ? 4 : 0) | (St_GroupFirst(g_groups[u]) << 3));
			w_byte(g_order[u]);
			w_short(floatround(o[0]));
			w_short(floatround(o[1]));
		}
		w_send(id);
		at += n;
	}
	while (at < total);
}

/* ---- the commands ------------------------------------------------------------------------------------------------------ */

arg_int(n)
{
	new s[16];
	read_argv(n, s, charsmax(s));
	return floatround(str_to_float(s));
}

/// A kind of order from its word or its number; 0 none.
order_kind(const word[])
{
	if (isdigit(word[0]))
	{
		return str_to_num(word);
	}
	if (equali(word, "move"))
	{
		return ST_ORDER_MOVE;
	}
	if (equali(word, "attackmove") || equali(word, "attack-move") || equali(word, "amove"))
	{
		return ST_ORDER_ATTACKMOVE;
	}
	if (equali(word, "attack"))
	{
		return ST_ORDER_ATTACK;
	}
	if (equali(word, "capture"))
	{
		return ST_ORDER_CAPTURE;
	}
	if (equali(word, "defend"))
	{
		return ST_ORDER_DEFEND;
	}
	if (equali(word, "hold") || equali(word, "stay"))
	{
		return ST_ORDER_HOLD;
	}
	if (equali(word, "follow"))
	{
		return ST_ORDER_FOLLOW;
	}
	if (equali(word, "board"))
	{
		return ST_ORDER_BOARD;
	}
	if (equali(word, "drive"))
	{
		return ST_ORDER_DRIVE;
	}
	if (equali(word, "unload"))
	{
		return ST_ORDER_UNLOAD;
	}
	if (equali(word, "build"))
	{
		return ST_ORDER_BUILD;
	}
	if (equali(word, "release") || equali(word, "free"))
	{
		return ST_ORDER_RELEASE;
	}
	return 0;
}

order_name(kind, out[], len)
{
	static const names[][] = { "nothing", "move", "attack-move", "attack", "capture", "defend", "hold", "follow", "board", "unload",
		"build", "release", "drive" };
	copy(out, len, (kind >= 0 && kind <= ST_ORDER_KINDS) ? names[kind] : "?");
}

/// The commander's aim: the point his crosshair is on.
aim_point(id, Float:out[3])
{
	new o[3];
	get_user_origin(id, o, 3);
	out[0] = float(o[0]);
	out[1] = float(o[1]);
	out[2] = float(o[2]);
}

/// Gives the commander's units an order and tells him how it went.
command(id, kind, const Float:at[3], target, bool:queue = false)
{
	new units[SU_MAX_UNITS];
	new n = order_set(id, units, false);
	new name[16];
	order_name(kind, name, charsmax(name));
	if (n == 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Nothing selected", "", "Nothing selected (.units, or the view's box).");
		return;
	}
	if (kind == ST_ORDER_FOLLOW && target <= 0)
	{
		target = id;
	}
	g_by = id;
	new given = order_many(units, n, kind, at, target, queue);
	g_by = 0;
	if (given == ST_ORDER_NOT_YET)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Not yet", "", "%s is not yet (a later pass).", name);
	}
	else
	{
		if (queue)
		{
			st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Order queued", "", "%d of %d units: %s, after their orders.", given, n, name);
		}
		else
		{
			st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Order given", "", "%d of %d units: %s.", given, n, name);
		}
	}
	send_units(id);
}

public cmd_sel_box(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (!may_command(id) || read_argc() < 5)
	{
		return PLUGIN_HANDLED;
	}
	new kinds = read_argc() > 6 ? arg_int(6) : ST_UNIT_ANY;
	sel_box(id, arg_int(1), arg_int(2), arg_int(3), arg_int(4), read_argc() > 5 ? arg_int(5) : ST_SEL_REPLACE, kinds ? kinds : ST_UNIT_ANY);
	return PLUGIN_HANDLED;
}

public cmd_sel_pick(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (!may_command(id) || read_argc() < 3)
	{
		return PLUGIN_HANDLED;
	}
	new u = pick_near(st_side(id), arg_int(1), arg_int(2));
	new hits[1];
	hits[0] = u;
	sel_apply(id, hits, u >= 0 ? 1 : 0, read_argc() > 4 ? arg_int(4) : ST_SEL_REPLACE);
	return PLUGIN_HANDLED;
}

public cmd_sel_all(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (!may_command(id))
	{
		return PLUGIN_HANDLED;
	}
	new kinds = read_argc() > 1 ? arg_int(1) : ST_UNIT_ANY;
	sel_box(id, -32768, -32768, 32767, 32767, ST_SEL_REPLACE, kinds ? kinds : ST_UNIT_ANY);
	return PLUGIN_HANDLED;
}

public cmd_sel_group(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (may_command(id))
	{
		new g = arg_int(1);
		if (St_GroupBit(g))
		{
			sel_group(id, g);
		}
	}
	return PLUGIN_HANDLED;
}

public cmd_sel_clear(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (may_command(id))
	{
		new none[1];
		sel_apply(id, none, 0, ST_SEL_REPLACE);
	}
	return PLUGIN_HANDLED;
}

public cmd_group_save(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (may_command(id))
	{
		save_group(id, arg_int(1));
	}
	return PLUGIN_HANDLED;
}

save_group(id, g)
{
	if (!St_GroupBit(g))
	{
		return;
	}
	new units[SU_SEL_CAP];
	new n = sel_slots(id, units);
	new count = group_set(st_side(id), g, units, n);
	g_picked[id] = g;
	st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Group", "", "Group %d: %d units.", g, count);
	send_units(id);
}

public cmd_mark_group(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (may_command(id))
	{
		new g = arg_int(1);
		new side = st_side(id);
		if ((g == 0 || St_GroupBit(g)) && (St_IsSide(side)))
		{
			g_mark_group[side] = g;
			if (g)
			{
				st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Marks", "", "Marks order group %d when nothing is selected.", g);
			}
			else
			{
				st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Marks", "", "Marks order the selection only.");
			}
		}
	}
	return PLUGIN_HANDLED;
}

public cmd_order(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (!may_command(id) || read_argc() < 2)
	{
		return PLUGIN_HANDLED;
	}
	new word[16];
	read_argv(1, word, charsmax(word));
	new bool:queue = word[0] == '+';   // Shift: the order joins the queue (14.3)
	new kind = queue ? order_kind(word[1]) : order_kind(word);
	if (!St_OrderKnown(kind))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "No such order", "", "No such order: %s.", word);
		return PLUGIN_HANDLED;
	}
	new Float:at[3], target = 0;
	new where[16];
	read_argv(2, where, charsmax(where));
	if (equali(where, "mark"))
	{
		new side = st_side(id);
		if (!St_IsSide(side) || !g_mark_ok[side])
		{
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "No mark", "", "Your side has no mark yet.");
			return PLUGIN_HANDLED;
		}
		at[0] = g_mark[side][0];
		at[1] = g_mark[side][1];
		at[2] = g_mark[side][2];
		target = read_argc() > 3 ? arg_int(3) : 0;
	}
	else if (where[0] == 0 || equali(where, "aim"))
	{
		aim_point(id, at);
		target = read_argc() > 3 ? arg_int(3) : 0;
	}
	else if (read_argc() >= 5)
	{
		at[0] = float(arg_int(2));
		at[1] = float(arg_int(3));
		at[2] = float(arg_int(4));
		target = read_argc() > 5 ? arg_int(5) : 0;
	}
	else
	{
		st_notify(id, ST_NK_INFO, ST_NF_PERSONAL, 0, "st_order", "", "st_order <kind> [x y z | aim | mark] [target]");
		return PLUGIN_HANDLED;
	}
	command(id, kind, at, target, queue);
	return PLUGIN_HANDLED;
}

/* ---- marks ------------------------------------------------------------------------------------------------------------- */

/// A mark of the commander's (the view's forward): attack, move and defend order his selection, or the side's chosen group.
public st_mark_placed(side, slot, kind, Float:origin[3])
{
	if (!in_play() || (!St_IsSide(side)))
	{
		return;
	}
	g_mark[side][0] = origin[0];
	g_mark[side][1] = origin[1];
	g_mark[side][2] = origin[2];
	g_mark_ok[side] = true;
	if (g_all_mark || st_ai_commander(side))
	{
		return;   // ALL ATTACK orders its units itself, and so does the AI commander
	}
	new target, order = mark_order(side, kind, origin, target);
	if (order == ST_ORDER_NONE)
	{
		return;
	}
	new id = st_commander(side);
	if (id < 1 || id > g_maxplayers || !is_user_connected(id))
	{
		return;
	}
	new units[SU_MAX_UNITS];
	new n = order_set(id, units, true);
	if (n > 0)
	{
		g_by = person_of(id);
		order_many(units, n, order, origin, target);
		g_by = 0;
		send_units(id);
		return;
	}
	new most = St_MarkSend(get_pcvar_num(g_cv_marksend));
	if (g_mark_group[side] > 0 || most == 0 || is_user_bot(id))
	{
		return;   // a group is chosen for the marks and nobody of it lives, or marks send nobody by themselves
	}
	n = free_near(side, origin, most, units);
	new given = 0;
	g_by = person_of(id);
	for (new i = 0; i < n; i++)
	{
		if (order_unit(units[i], order, origin, target) == ST_ORDER_GIVEN)
		{
			g_loose[units[i]] = ST_LOOSE_MARK;
			given++;
		}
	}
	g_by = 0;
	if (given == 1)
	{
		st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "On the way", "", "1 of your AI is going.");
	}
	else if (given > 1)
	{
		st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "On the way", "", "%d of your AI are going.", given);
	}
	else
	{
		st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Nobody is free", "", "Nobody is free: every AI has an order, a post or a seat.");
	}
	send_units(id);
}

/// A commander who is a person, else 0.
person_of(id)
{
	return (id > 0 && id <= g_maxplayers && is_user_connected(id) && !is_user_bot(id)) ? id : 0;
}

/// The player who has the say over a unit now: whoever ordered it, or the Officer it follows; 0 nobody.
unit_person(u)
{
	if (g_order[u] != ST_ORDER_NONE && g_person[u])
	{
		return g_person[u];
	}
	return officers_man(u) ? g_officer[g_ent[u]] : 0;
}

/// The order a mark means at a place (St_MarkOrder) and its target there: the enemy building or the zone, 0 none.
mark_order(side, kind, const Float:at[3], &target)
{
	new zone = zone_at(at), building = building_near(at, side);
	new order = St_MarkOrder(kind, building > 0, zone > 0 && st_zone_owner(zone) != side);
	target = order == ST_ORDER_ATTACK ? building : (order == ST_ORDER_CAPTURE ? zone : 0);
	return order;
}

/// The free units of a side nearest a place, at most `most`, into out (table slots). Free: St_UnitFree, not in a vehicle, no barracks
/// guard, nobody an Officer leads.
free_near(side, const Float:at[3], most, out[])
{
	new Float:dist[SU_MAX_UNITS], n = 0;
	for (new u = 0; u < g_n; u++)
	{
		if (g_side[u] != side || !St_UnitFree(g_order[u], g_loose[u]) || unit_rides(u) || unit_drives(u) || is_guard(u) || officers_man(u))
		{
			continue;
		}
		new Float:o[3];
		pev(g_ent[u], pev_origin, o);
		new Float:d = get_distance_f(o, at);
		if (n == most && d >= dist[n - 1])
		{
			continue;
		}
		new k = n < most ? n++ : n - 1;
		while (k > 0 && dist[k - 1] > d)
		{
			out[k] = out[k - 1];
			dist[k] = dist[k - 1];
			k--;
		}
		out[k] = u;
		dist[k] = d;
	}
	return n;
}

/* ---- NEARBY AI: a player's orders to the AI round about (14.13; the "Nearby AI" menu asks here) ------------------------------ */

/// Whether a player's nearby order may take a unit: 0 yes, else ST_NW_*. The side's commander may take any but a guard; anybody else the free ones, and
/// under an AI commander whatever no player ordered.
near_why(id, u)
{
	new Float:a[3], Float:b[3], who = unit_person(u);
	pev(id, pev_origin, a);
	pev(g_ent[u], pev_origin, b);
	return St_NearWhy(who == id, who > 0 && who != id, is_guard(u), unit_drives(u) > 0 || unit_rides(u) > 0, floatround(get_distance_f(a, b)),
		st_is_commander(id) || st_ai_commander(g_side[u]), St_UnitFree(g_order[u], g_loose[u]));
}

/// The units a nearby order goes to: the player's own followers when there are any (own), else the nearest that may be taken, at most `most`. bad: how
/// many near ones may not, by ST_NW_*.
near_units(id, most, out[], bool:own, bad[ST_NW_KINDS])
{
	new side = st_side(id), n = 0, Float:dist[ST_NEAR_CAP];
	most = clamp(most, 0, ST_NEAR_CAP);
	for (new pass = own ? 0 : 1; pass < 2 && n == 0; pass++)
	{
		for (new u = 0; u < g_n; u++)
		{
			if (g_side[u] != side || g_ent[u] == id || (pass == 0 && (g_person[u] != id || g_order[u] == ST_ORDER_NONE)))
			{
				continue;
			}
			new why = near_why(id, u);
			if (why)
			{
				bad[why] += pass ? 1 : 0;
				continue;
			}
			new Float:a[3], Float:b[3];
			pev(id, pev_origin, a);
			pev(g_ent[u], pev_origin, b);
			new Float:d = get_distance_f(a, b);
			if (n >= most && (n == 0 || d >= dist[n - 1]))
			{
				continue;
			}
			new k = n < most ? n++ : n - 1;
			while (k > 0 && dist[k - 1] > d)
			{
				out[k] = out[k - 1];
				dist[k] = dist[k - 1];
				k--;
			}
			out[k] = u;
			dist[k] = d;
		}
	}
	return n;
}

near_none(const bad[ST_NW_KINDS], why[], len)
{
	if (bad[ST_NW_OTHER])
	{
		copy(why, len, "Those near you follow another player.");
	}
	else if (bad[ST_NW_ORDER])
	{
		copy(why, len, "Those near you have the commander's orders.");
	}
	else if (bad[ST_NW_SEAT])
	{
		copy(why, len, "Those near you sit in vehicles.");
	}
	else if (bad[ST_NW_GUARD])
	{
		copy(why, len, "Those near you guard a barracks.");
	}
	else
	{
		copy(why, len, "No AI of your side is near you.");
	}
}

/// The unfinished building of a side nearest a place, within reach: its entity, 0 none.
frame_near(side, const Float:at[3], Float:reach)
{
	new most = min(st_building_max(), ST_MAX_BUILDINGS), best = 0, Float:bd = reach;
	for (new b = 1; b <= most; b++)
	{
		new bs, e, kind, bool:alive, bool:ready, Float:o[3];
		if (!st_building_info(b, bs, e, kind, alive, ready) || bs != side || !alive || ready || !pev_valid(e))
		{
			continue;
		}
		pev(e, pev_origin, o);
		new Float:d = get_distance_f(o, at);
		if (d < bd)
		{
			bd = d;
			best = e;
		}
	}
	return best;
}

/// st_near_order(id, what, why[], len): how many take it; why: a line for the player when nobody does.
near_order(id, what, why[], len, &bots)
{
	why[0] = 0;
	bots = 0;
	if (!in_play() || !is_user_connected(id) || !is_user_alive(id) || st_side(id) < 1)
	{
		copy(why, len, "The AI takes orders only while you play.");
		return 0;
	}
	new most = get_pcvar_num(g_cv_own), side = st_side(id);
	if (most <= 0)
	{
		copy(why, len, "Orders to nearby AI are switched off here.");
		return 0;
	}
	refresh_units();
	if (what == ST_NEAR_BOARD)
	{
		return st_seat_call_near(id, most, why, len, bots);
	}
	if (what == ST_NEAR_OUT)
	{
		new n = st_seat_bots_out(id, 0, bots);
		if (n < 1)
		{
			copy(why, len, "No AI sits in your vehicle.");
		}
		return n;
	}
	if (what == ST_NEAR_BACK)
	{
		new n = 0;
		for (new u = g_n - 1; u >= 0; u--)
		{
			if (g_side[u] == side && g_person[u] == id && g_order[u] != ST_ORDER_NONE)
			{
				bots += g_ent[u] <= g_maxplayers ? 1 : 0;
				release_unit(u, ST_END_RELEASED);
				n++;
			}
		}
		if (n < 1)
		{
			copy(why, len, "No AI follows your orders now.");
		}
		return n;
	}
	new Float:at[3], order = 0, target = 0, frame = 0;
	switch (what)
	{
		case ST_NEAR_FOLLOW:
		{
			order = ST_ORDER_FOLLOW;
			target = id;
		}
		case ST_NEAR_HOLD:
		{
			order = ST_ORDER_HOLD;
		}
		case ST_NEAR_ATTACK:
		{
			aim_point(id, at);
			order = mark_order(side, ST_MARK_ATTACK, at, target);
		}
		case ST_NEAR_BUILD:
		{
			pev(id, pev_origin, at);
			frame = frame_near(side, at, 2500.0);
			if (!frame)
			{
				copy(why, len, "No unfinished building of your side is near.");
				return 0;
			}
			order = ST_ORDER_MOVE;
		}
	}
	if (!order)
	{
		copy(why, len, "Nothing to attack there.");
		return 0;
	}
	new units[ST_NEAR_CAP], bad[ST_NW_KINDS], n = near_units(id, most, units, what != ST_NEAR_FOLLOW, bad), given = 0;
	for (new i = 0; i < n; i++)
	{
		units[i] = g_ent[units[i]];   // an order may move the table's slots
	}
	for (new i = 0; i < n; i++)
	{
		new u = unit_of(units[i]);
		if (u < 0)
		{
			continue;
		}
		if (frame)
		{
			spot_beside(frame, g_ent[u], at);
		}
		g_qn[u] = 0;
		g_by = id;
		if (order_unit(u, order, at, target) == ST_ORDER_GIVEN)
		{
			given++;
			bots += units[i] <= g_maxplayers ? 1 : 0;
			if (frame)
			{
				g_loose[u] = ST_LOOSE_HELP;
				g_frame[u] = frame;
			}
		}
		g_by = 0;
	}
	if (!given)
	{
		near_none(bad, why, len);
	}
	return given;
}

public nat_near_order(plugin, params)
{
	new why[96], bots = 0, n = active() ? near_order(get_param(1), get_param(2), why, charsmax(why), bots) : 0;
	set_string(3, why, get_param(4));
	set_param_byref(5, bots);
	return n;
}

/// st_near_count(id, &mine): how many AI near would come; mine: how many have this player's order now.
public nat_near_count(plugin, params)
{
	new id = get_param(1), n = 0, bots = 0;
	if (!in_play() || id < 1 || id > g_maxplayers || !is_user_connected(id))
	{
		set_param_byref(2, 0);
		set_param_byref(3, 0);
		return 0;
	}
	for (new u = 0; u < g_n; u++)
	{
		if (g_side[u] == st_side(id) && g_ent[u] != id && !near_why(id, u))
		{
			n++;
			bots += g_ent[u] <= g_maxplayers ? 1 : 0;
		}
	}
	set_param_byref(2, own_count(id));
	set_param_byref(3, bots);
	return n;
}

/// st_unit_order_by(id, unit, kind, origin, target): as st_unit_order, and that player has the say over it.
public nat_unit_order_by(plugin, params)
{
	new Float:at[3], id = get_param(1), u = active() ? unit_of(get_param(2)) : -1;
	get_array_f(4, at, 3);
	if (u < 0 || id < 1 || id > g_maxplayers || !is_user_connected(id))
	{
		return ST_ORDER_REFUSED;
	}
	g_qn[u] = 0;
	g_by = id;
	new got = order_unit(u, get_param(3), at, get_param(5));
	g_by = 0;
	return got;
}

/// st_unit_spot(unit, has, spot, foe): where a bot that follows a player stands (st_party), and whom that player shoots at. The bot's post carries
/// it: rcbot reads it once a second and keeps its path (CHANGE 65).
public nat_unit_spot(plugin, params)
{
	new u = active() ? unit_of(get_param(1)) : -1;
	if (u < 0 || g_kind[u] != ST_UNIT_BOT || g_order[u] != ST_ORDER_FOLLOW || !g_post[u] || !pev_valid(g_post[u]))
	{
		return 0;
	}
	new Float:at[3], bool:has = get_param(2) != 0;
	get_array_f(3, at, 3);
	set_pev(g_post[u], pev_fuser1, has ? 1.0 : 0.0);
	set_pev(g_post[u], pev_fuser2, float(max(get_param(4), 0)));
	if (has)
	{
		engfunc(EngFunc_SetOrigin, g_post[u], at);
	}
	return 1;
}

/// st_unit_officer(unit): the player whose Officer a bot follows (.follow), 0 none.
public nat_unit_officer(plugin, params)
{
	new u = active() ? unit_of(get_param(1)) : -1;
	return (u >= 0 && officers_man(u)) ? g_officer[g_ent[u]] : 0;
}

/// st_gun_free(veh), st_gun_man(veh): its turret's gun and the AI soldier at it.
public nat_gun_free(plugin, params)
{
	new veh = get_param(1);
	return (active() && veh > g_maxplayers && pev_valid(veh) && st_vehicle_of(veh) && gun_free(veh)) ? 1 : 0;
}

public nat_gun_man(plugin, params)
{
	new veh = get_param(1);
	return (active() && veh > g_maxplayers && pev_valid(veh) && st_vehicle_of(veh)) ? pev(veh, pev_playerclass) : 0;
}

/// st_riders(veh, put_out): how many AI soldiers ride in its passenger seats; put_out 1: they get out, and the one at its gun (not in the air).
public nat_riders(plugin, params)
{
	new veh = get_param(1), n = active() ? riders(veh) : 0;
	if (active() && veh > 0 && get_param(2) && pev_valid(veh) && !off_ground(veh))
	{
		n = 0;
		for (new u = g_n - 1; u >= 0; u--)
		{
			if (g_ride[u] == veh)
			{
				n++;
				release_unit(u, ST_END_RELEASED);
			}
		}
	}
	return n;
}

/// The point beside a building's box nearest a unit.
spot_beside(ent, unit, Float:at[3])
{
	new Float:lo[3], Float:hi[3];
	pev(unit, pev_origin, at);
	pev(ent, pev_absmin, lo);
	pev(ent, pev_absmax, hi);
	at[0] = floatclamp(at[0], lo[0] - 34.0, hi[0] + 34.0);
	at[1] = floatclamp(at[1], lo[1] - 34.0, hi[1] + 34.0);
	at[2] = lo[2] + 40.0;
}

/* ---- BUILDERS: free AI helps to build (14.12) ---------------------------------------------------------------------------- */

/// Every tick: the helpers at a frame work on it. Every second: a helper whose building stands or is gone is let go, and each unfinished building of a
/// side without an AI commander (which has builders of its own) gets the nearest free units, st_build_workers at the most: nobody with an order, in a fight,
/// in a seat, on guard or behind an Officer, and never more than half of the free ones. Whatever order comes takes a helper off at once.
help_build()
{
	static ticks;
	new Float:reach = get_pcvar_float(g_cv_help), bool:second = (++ticks & 1) == 0;
	new at_it[ST_MAX_BUILDINGS + 1], handle[SU_MAX_UNITS];
	for (new u = 0; u < g_n; u++)
	{
		if (g_loose[u] != ST_LOOSE_HELP || g_order[u] == ST_ORDER_NONE)
		{
			continue;
		}
		new b = frame_of(g_side[u], g_frame[u]);
		if (!b || (!g_person[u] && (reach <= 0.0 || st_ai_commander(g_side[u]))))
		{
			release_unit(u, ST_END_RELEASED);
			continue;
		}
		handle[u] = b;
		at_it[b]++;
		if (!unit_fights(u))
		{
			st_build_work(g_ent[u], g_frame[u]);   // counts only beside it
		}
	}
	if (!second || reach <= 0.0)
	{
		return;
	}
	new free[ST_SIDES + 1], used[ST_SIDES + 1];
	for (new u = 0; u < g_n; u++)
	{
		if (g_person[u] && handle[u])
		{
			continue;   // a player's own helpers count for no half
		}
		if (!St_IsSide(g_side[u]))
		{
			continue;
		}
		used[g_side[u]] += handle[u] ? 1 : 0;
		free[g_side[u]] += (handle[u] || helps(u)) ? 1 : 0;
	}
	new most = min(st_building_max(), ST_MAX_BUILDINGS), workers = clamp(get_cvar_num("st_build_workers"), 1, 8);
	for (new b = 1; b <= most; b++)
	{
		new side, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, side, ent, kind, alive, ready) || !alive || ready || !St_IsSide(side) || !pev_valid(ent) || at_it[b] >= workers || st_ai_commander(side))
		{
			continue;
		}
		if (used[side] >= St_HelpMost(free[side]))
		{
			continue;
		}
		new Float:o[3], Float:at[3], best = -1, Float:bd = reach;
		pev(ent, pev_origin, o);
		new zone = zone_at(o);
		if (zone > 0 && st_zone_taker(zone) > 0 && st_zone_taker(zone) != side)
		{
			continue;   // the enemy is taking the ground it stands on: that is a fight, not a building site
		}
		for (new u = 0; u < g_n; u++)
		{
			if (g_side[u] != side || handle[u] || !helps(u))
			{
				continue;
			}
			pev(g_ent[u], pev_origin, at);
			new Float:d = get_distance_f(o, at);
			if (d < bd)
			{
				bd = d;
				best = u;
			}
		}
		if (best < 0)
		{
			continue;
		}
		// one a building and second: beside its box, on the side it comes from
		spot_beside(ent, g_ent[best], at);
		if (order_unit(best, ST_ORDER_MOVE, at, 0) == ST_ORDER_GIVEN)
		{
			g_loose[best] = ST_LOOSE_HELP;
			g_frame[best] = ent;
			handle[best] = b;
			at_it[b]++;
			used[side]++;
		}
	}
}

/// Whether a unit may be sent to help build.
bool:helps(u)
{
	return St_UnitFree(g_order[u], g_loose[u]) && !unit_rides(u) && !unit_drives(u) && !is_guard(u) && !officers_man(u) && !unit_fights(u);
}

/// The handle of an unfinished building of a side by its entity, 0 when it is none (any more).
frame_of(side, ent)
{
	new most = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new b = 1; b <= most; b++)
	{
		new bs, e, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, e, kind, alive, ready) && e == ent && bs == side && alive && !ready)
		{
			return b;
		}
	}
	return 0;
}

/* ---- who stays out of it ----------------------------------------------------------------------------------------------- */

/// The vehicle a bot sits in without driving it, 0 none.
unit_rides(u)
{
	new seat, veh = g_kind[u] == ST_UNIT_BOT ? st_vehicle_seat(g_ent[u], seat) : g_ride[u];
	if (g_kind[u] == ST_UNIT_SOLDIER)
	{
		return veh;
	}
	return (veh && seat != 1) ? veh : 0;
}

bool:is_guard(u)
{
	return g_kind[u] == ST_UNIT_SOLDIER && st_barracks_guard(g_ent[u]) != 0;
}

/// Whether a bot follows a player's Officer (.follow).
bool:officers_man(u)
{
	return g_kind[u] == ST_UNIT_BOT && g_ent[u] < SU_SLOTS && g_officer[g_ent[u]] > 0;
}

/// Whether a player leads a squad now, as ts_matchmode's is_officer: alive, a person, playing the Officer.
bool:is_officer(id)
{
	new perk = tsm_class_of_perk(TSM_PERK_OFFICER);
	return is_user_connected(id) && is_user_alive(id) && !is_user_bot(id) && perk > 0 && tsm_class_of(id) == perk;
}

/// .follow (ts_matchmode takes the bots; no native of its says whom): every living bot of his side that follows nobody yet.
public cmd_follow(id)
{
	if (in_play() && is_officer(id))
	{
		for (new b = 1; b <= g_maxplayers && b < SU_SLOTS; b++)
		{
			if (is_user_connected(b) && is_user_bot(b) && is_user_alive(b) && st_side(b) == st_side(id) && !g_officer[b])
			{
				g_officer[b] = id;
			}
		}
	}
	return PLUGIN_CONTINUE;
}

public cmd_unfollow(id)
{
	if (active() && is_officer(id))
	{
		for (new b = 1; b < SU_SLOTS; b++)
		{
			if (g_officer[b] == id)
			{
				g_officer[b] = 0;
			}
		}
	}
	return PLUGIN_CONTINUE;
}

/// A squad ends as ts_matchmode ends it: the bot died, or its Officer did, left the side or plays another class.
officers_check()
{
	for (new b = 1; b <= g_maxplayers && b < SU_SLOTS; b++)
	{
		new o = g_officer[b];
		if (o && (!is_user_connected(b) || !is_user_alive(b) || !is_officer(o) || st_side(b) != st_side(o)))
		{
			g_officer[b] = 0;
		}
	}
}

/// Whether a bot is an Engineer at work: a frame or a damaged building of its side within SU_BUILD_NEAR of it.
bool:at_a_building(u)
{
	new perk = tsm_class_of_perk(TSM_PERK_ENGINEER);
	if (g_kind[u] != ST_UNIT_BOT || perk <= 0 || tsm_class_of(g_ent[u]) != perk)
	{
		return false;
	}
	new Float:o[3], n = st_building_max();
	pev(g_ent[u], pev_origin, o);
	for (new b = 1; b <= n; b++)
	{
		new side, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, side, ent, kind, alive, ready) || !alive || side != g_side[u] || !pev_valid(ent))
		{
			continue;
		}
		new Float:hp, Float:most, Float:lo[3], Float:hi[3];
		pev(ent, pev_health, hp);
		pev(ent, pev_max_health, most);
		if (ready && hp >= most)
		{
			continue;
		}
		pev(ent, pev_absmin, lo);
		pev(ent, pev_absmax, hi);
		if (o[0] > lo[0] - SU_BUILD_NEAR && o[0] < hi[0] + SU_BUILD_NEAR && o[1] > lo[1] - SU_BUILD_NEAR && o[1] < hi[1] + SU_BUILD_NEAR)
		{
			return true;
		}
	}
	return false;
}

/// Whether a vehicle is a supply truck, or the command truck, which ALL ATTACK leaves alone.
bool:is_truck(veh)
{
	new type = pev_valid(veh) ? pev(veh, pev_iuser1) : 0;
	return type == ST_VEH_SUPPLY || type == ST_VEH_TRUCK;
}

/* ---- ALL ATTACK (14.3) -------------------------------------------------------------------------------------------------- */

/// Every AI of the side that may go (St_AllTakes) gets the attack a mark there means, and the side sees the mark and the line. How many go; -1
/// when no mark could be put down.
all_attack(side, id, const Float:where[3])
{
	new Float:at[3];
	floor_under(where, at);
	g_all_mark = true;
	new slot = st_mark_set(side, ST_MARK_ATTACK, at, -1, id);
	g_all_mark = false;
	if (slot < 0)
	{
		return -1;
	}
	refresh_units();
	new target, order = mark_order(side, ST_MARK_ATTACK, at, target), went = 0;
	g_by = person_of(id);
	for (new u = 0; u < g_n; u++)
	{
		if (g_side[u] != side)
		{
			continue;
		}
		new drives = unit_drives(u), rides = unit_rides(u);
		new to = drives ? drives : (g_order[u] == ST_ORDER_DRIVE ? g_target[u] : 0);
		if (!St_AllTakes(is_guard(u), officers_man(u), at_a_building(u), to > 0 && is_truck(to), rides > 0 && (pev(rides, pev_iuser2) & 1) != 0))
		{
			continue;
		}
		g_qn[u] = 0;
		if (order_unit(u, order, at, target) == ST_ORDER_GIVEN)
		{
			g_loose[u] = ST_LOOSE_ALL;
			went++;
		}
	}
	g_by = 0;
	st_notify(ST_TO_SIDE(side), ST_NK_ATTACK, ST_NF_CENTRE, side, "ALL ATTACK", "", "ALL ATTACK: every AI of your side goes to the attack mark (%d). Go with them.", went);
	if (id > 0 && id <= g_maxplayers && is_user_connected(id))
	{
		send_units(id);
	}
	return went;
}

/// st_order_all attack [x y z | aim | mark] [now]: ALL ATTACK there. Without "now" it is asked for twice, within SU_ALL_AGAIN seconds.
public cmd_order_all(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (!may_command(id))
	{
		return PLUGIN_HANDLED;
	}
	new word[16];
	read_argv(1, word, charsmax(word));
	if (!equali(word, "attack"))
	{
		st_notify(id, ST_NK_INFO, ST_NF_PERSONAL, 0, "st_order_all", "", "st_order_all attack [x y z | aim | mark] [now]");
		return PLUGIN_HANDLED;
	}
	new last[8], Float:at[3], side = st_side(id), argc = read_argc();
	read_argv(argc - 1, last, charsmax(last));
	new bool:sure = argc > 2 && equali(last, "now") != 0;
	read_argv(2, word, charsmax(word));
	if (equali(word, "mark"))
	{
		if (!g_mark_ok[side])
		{
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "No mark", "", "Your side has no mark yet.");
			return PLUGIN_HANDLED;
		}
		at[0] = g_mark[side][0];
		at[1] = g_mark[side][1];
		at[2] = g_mark[side][2];
	}
	else if (argc >= 5)
	{
		at[0] = float(arg_int(2));
		at[1] = float(arg_int(3));
		at[2] = float(arg_int(4));
	}
	else
	{
		aim_point(id, at);
	}
	all_asked(id, at, sure);
	return PLUGIN_HANDLED;
}

/// ALL ATTACK asked for: at once when it is confirmed, else the second time, at the place asked for first.
all_asked(id, const Float:at[3], bool:sure)
{
	new Float:now = get_gametime();
	new ago = (g_all_asked[id] > 0.0 && g_all_asked[id] <= now) ? floatround(now - g_all_asked[id]) : -1;
	if (!St_AllNow(sure, ago, SU_ALL_AGAIN))
	{
		g_all_asked[id] = now;
		g_all_at[id][0] = at[0];
		g_all_at[id][1] = at[1];
		g_all_at[id][2] = at[2];
		st_notify(id, ST_NK_ATTACK, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "ALL ATTACK?", "", "ALL ATTACK sends every AI of your side there. Once more within %d seconds to give it.", SU_ALL_AGAIN);
		return;
	}
	new Float:to[3];
	to[0] = sure ? at[0] : g_all_at[id][0];
	to[1] = sure ? at[1] : g_all_at[id][1];
	to[2] = sure ? at[2] : g_all_at[id][2];
	g_all_asked[id] = 0.0;
	if (all_attack(st_side(id), id, to) < 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No mark", "", "No mark now.");
	}
}

/* ---- the text menu (until the view lands, and beside it) --------------------------------------------------------------- */

#define PAGE_MAIN   0
#define PAGE_GROUP  1
#define PAGE_AIM    2
#define PAGE_MARK   3
#define PAGE_SAVE   4
#define PAGE_ALL    5

public cmd_menu(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (may_command(id) && !(st_menu_live() && st_menu_open(id, ST_TAB_UNITS)))
	{
		show_page(id, PAGE_MAIN);
	}
	return PLUGIN_HANDLED;
}

show_page(id, page)
{
	// st-window: fallback -- only after the window refused (cmd_menu's st_menu_open ST_TAB_UNITS); then its own pages
	g_page[id] = page;
	new text[512], len = 0;
	new side = st_side(id);
	new n = sel_clean(id);
	len = formatex(text, charsmax(text), "\y%s\w -- %d selected", SU_MENU_TITLE, n);
	if (g_picked[id])
	{
		len += formatex(text[len], charsmax(text) - len, " (group %d)", g_picked[id]);
	}
	len += formatex(text[len], charsmax(text) - len, "^n^n");
	new keys = MENU_KEY_0;
	switch (page)
	{
		case PAGE_MAIN:
		{
			len += formatex(text[len], charsmax(text) - len, "1. Select all my AI^n2. Select the nearest %d AI^n3. Select AI within %d of my aim^n",
				SU_NEAREST, floatround(SU_AROUND));
			len += formatex(text[len], charsmax(text) - len, "4. Select a group...^n5. Order at my aim...^n6. Order at the last mark%s^n",
				(St_IsSide(side) && g_mark_ok[side]) ? "..." : " (none yet)");
			len += formatex(text[len], charsmax(text) - len, "7. Save the selection as a group...^n8. Marks order: %s^n9. ALL ATTACK at my aim...^n^n0. Exit",
				(St_IsSide(side) && g_mark_group[side]) ? "group" : "the selection");
			if (St_IsSide(side) && g_mark_group[side])
			{
				len += formatex(text[len], charsmax(text) - len, " (%d)", g_mark_group[side]);
			}
			keys |= MENU_KEY_1 | MENU_KEY_2 | MENU_KEY_3 | MENU_KEY_4 | MENU_KEY_5 | MENU_KEY_6 | MENU_KEY_7 | MENU_KEY_8 | MENU_KEY_9;
		}
		case PAGE_ALL:
		{
			len += formatex(text[len], charsmax(text) - len, "\rALL ATTACK\w at your aim^nEvery AI of your side goes there, whatever its order.^n^n1. Give it^n^n0. Back");
			keys |= MENU_KEY_1;
		}
		case PAGE_GROUP, PAGE_SAVE:
		{
			len += formatex(text[len], charsmax(text) - len, page == PAGE_GROUP ? "Select group:^n" : "Save the selection as group:^n");
			for (new g = 1; g <= ST_GROUPS; g++)
			{
				len += formatex(text[len], charsmax(text) - len, "%d. Group %d (%d)^n", g, g, group_count(side, g));
				keys |= (1 << (g - 1));
			}
			len += formatex(text[len], charsmax(text) - len, "^n0. Back");
		}
		case PAGE_AIM, PAGE_MARK:
		{
			len += formatex(text[len], charsmax(text) - len, page == PAGE_AIM ? "At my aim:^n" : "At the last mark:^n");
			len += formatex(text[len], charsmax(text) - len, "1. Move^n2. Attack-move^n3. Attack the building there^n4. Capture the zone there^n");
			len += formatex(text[len], charsmax(text) - len, "5. Defend^n6. Hold where they stand^n7. Follow me^n8. Release^n9. Board the vehicle / get out^n^n0. Back");
			keys |= MENU_KEY_1 | MENU_KEY_2 | MENU_KEY_3 | MENU_KEY_4 | MENU_KEY_5 | MENU_KEY_6 | MENU_KEY_7 | MENU_KEY_8 | MENU_KEY_9;
		}
	}
	show_menu(id, keys, text, -1, SU_MENU_TITLE);
}

group_count(side, g)
{
	new n = 0;
	for (new u = 0; u < g_n; u++)
	{
		if (g_side[u] == side && St_GroupHas(g_groups[u], g))
		{
			n++;
		}
	}
	return n;
}

public menu_units(id, key)
{
	if (!active() || !may_command(id))
	{
		return PLUGIN_HANDLED;
	}
	new item = key + 1;   // key 0 is "1"; key 9 is "0"
	new page = g_page[id];
	new side = st_side(id);
	if (item == 10)
	{
		if (page != PAGE_MAIN)
		{
			show_page(id, PAGE_MAIN);
		}
		return PLUGIN_HANDLED;
	}
	switch (page)
	{
		case PAGE_MAIN:
		{
			new Float:at[3];
			switch (item)
			{
				case 1:
				{
					sel_box(id, -32768, -32768, 32767, 32767, ST_SEL_REPLACE, ST_UNIT_ANY);
				}
				case 2:
				{
					pev(id, pev_origin, at);
					sel_near(id, at, SU_NEAREST, 0.0);
				}
				case 3:
				{
					aim_point(id, at);
					sel_near(id, at, SU_SEL_CAP, SU_AROUND);
				}
				case 4:
				{
					show_page(id, PAGE_GROUP);
					return PLUGIN_HANDLED;
				}
				case 5:
				{
					show_page(id, PAGE_AIM);
					return PLUGIN_HANDLED;
				}
				case 6:
				{
					if (St_IsSide(side) && g_mark_ok[side])
					{
						show_page(id, PAGE_MARK);
						return PLUGIN_HANDLED;
					}
					st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "No mark", "", "Your side has no mark yet.");
				}
				case 7:
				{
					show_page(id, PAGE_SAVE);
					return PLUGIN_HANDLED;
				}
				case 8:
				{
					if (St_IsSide(side))
					{
						g_mark_group[side] = (g_mark_group[side] + 1) % (ST_GROUPS + 1);
					}
				}
				case 9:
				{
					show_page(id, PAGE_ALL);
					return PLUGIN_HANDLED;
				}
			}
			show_page(id, PAGE_MAIN);
		}
		case PAGE_ALL:
		{
			if (item == 1)
			{
				new Float:at[3];
				aim_point(id, at);
				all_asked(id, at, true);
			}
			show_page(id, PAGE_MAIN);
		}
		case PAGE_GROUP:
		{
			sel_group(id, item);
			show_page(id, PAGE_MAIN);
		}
		case PAGE_SAVE:
		{
			save_group(id, item);
			show_page(id, PAGE_MAIN);
		}
		case PAGE_AIM, PAGE_MARK:
		{
			static const kinds[] = { ST_ORDER_MOVE, ST_ORDER_ATTACKMOVE, ST_ORDER_ATTACK, ST_ORDER_CAPTURE, ST_ORDER_DEFEND, ST_ORDER_HOLD,
				ST_ORDER_FOLLOW, ST_ORDER_RELEASE, ST_ORDER_BOARD };
			new Float:at[3];
			if (page == PAGE_MARK && St_IsSide(side))
			{
				at[0] = g_mark[side][0];
				at[1] = g_mark[side][1];
				at[2] = g_mark[side][2];
			}
			else
			{
				aim_point(id, at);
			}
			if (item >= 1 && item <= sizeof(kinds))
			{
				command(id, kinds[item - 1], at, 0);
			}
			show_page(id, page);
		}
	}
	return PLUGIN_HANDLED;
}

/* ---- the natives (include\st_api.inc, ST_UNITS' block) ----------------------------------------------------------------- */

/// st_units_list(side, units[], max, kinds): the side's units (entity indexes) of the kinds asked for. Returns how many.
public nat_units_list(plugin, params)
{
	new side = get_param(1), most = get_param(3), kinds = params >= 4 ? get_param(4) : ST_UNIT_ANY;
	new out[SU_MAX_UNITS], n = 0;
	if (!active())
	{
		return 0;
	}
	for (new u = 0; u < g_n && n < most && n < SU_MAX_UNITS; u++)
	{
		if (unit_fits(u, side, kinds))
		{
			out[n++] = g_ent[u];
		}
	}
	if (n > 0)
	{
		set_array(2, out, n);
	}
	return n;
}

/// st_unit_info(unit, &side, &order, Float:point[3], &groups): the unit's kind (ST_UNIT_*), 0 for no unit.
public nat_unit_info(plugin, params)
{
	new u = active() ? unit_of(get_param(1)) : -1;
	new Float:pt[3];
	if (u < 0)
	{
		set_param_byref(2, 0);
		set_param_byref(3, 0);
		set_array_f(4, pt, 3);
		set_param_byref(5, 0);
		return 0;
	}
	set_param_byref(2, g_side[u]);
	set_param_byref(3, g_order[u]);
	set_array_f(4, g_pt[u], 3);
	set_param_byref(5, g_groups[u]);
	return g_kind[u];
}

/// st_unit_order(unit, kind, const Float:origin[3], target): ST_ORDER_GIVEN, ST_ORDER_REFUSED or ST_ORDER_NOT_YET.
public nat_unit_order(plugin, params)
{
	new Float:at[3];
	get_array_f(3, at, 3);
	new kind = get_param(2);
	if (St_OrderLater(kind))
	{
		return ST_ORDER_NOT_YET;
	}
	if (!active())
	{
		return ST_ORDER_REFUSED;
	}
	new u = unit_of(get_param(1));
	if (u < 0)
	{
		refresh_units();   // a soldier made this frame (st_squads) is a unit at once
		u = unit_of(get_param(1));
	}
	new file[32], none[2];
	get_plugin(plugin, file, charsmax(file), none, 0, none, 0, none, 0, none, 0);
	if (u >= 0 && equal(file, "st_aicmdr.amxx") && unit_person(u))
	{
		return ST_ORDER_REFUSED;   // a player's order wins until it is over
	}
	if (u >= 0 && (equal(file, "st_menu.amxx") || equal(file, "st_seats.amxx")))
	{
		g_by = person_of(st_commander(g_side[u]));   // the menu's rows: a player gives them
	}
	else if (u >= 0 && equal(file, "h9_orders.amxx"))
	{
		g_by = SU_SLOTS;         // the order test: as a player's
	}
	else if (u >= 0 && equal(file, "st_lance.amxx"))
	{
		g_by = g_person[u];      // it runs from the Lance and goes on with its order
	}
	new got = queue_order(u, kind, at, params >= 4 ? get_param(4) : 0, false);
	g_by = 0;
	if (got == ST_ORDER_GIVEN && u >= 0 && u < g_n)
	{
		if (equal(file, "st_squads.amxx"))
		{
			g_loose[u] = ST_LOOSE_MODE;   // a new squad, the start soldiers: nobody's order yet
		}
	}
	return got;
}

/// st_unit_person(unit): the player who has the say over it, 0 nobody.
public nat_unit_person(plugin, params)
{
	new u = active() ? unit_of(get_param(1)) : -1;
	return u >= 0 ? unit_person(u) : 0;
}

/// st_group_set(side, group, const units[], n): the side's group is exactly these units. Returns how many are in it.
public nat_group_set(plugin, params)
{
	new side = get_param(1), group = get_param(2), n = clamp(get_param(4), 0, SU_MAX_UNITS);
	if (!active() || (!St_IsSide(side)))
	{
		return 0;
	}
	new ents[SU_MAX_UNITS], slots[SU_MAX_UNITS];
	if (n > 0)
	{
		get_array(3, ents, n);
	}
	for (new pass = 0; pass < 2; pass++)
	{
		new unknown = 0;
		for (new i = 0; i < n; i++)
		{
			slots[i] = unit_of(ents[i]);
			unknown += slots[i] < 0 ? 1 : 0;
		}
		if (unknown == 0 || pass == 1)
		{
			break;
		}
		refresh_units();   // a soldier made this frame (st_squads) is a unit at once
	}
	return group_set(side, group, slots, n);
}

/// st_group_get(side, group, units[], max): the side's group (entity indexes). Returns how many.
public nat_group_get(plugin, params)
{
	new side = get_param(1), group = get_param(2), most = get_param(4);
	new out[SU_MAX_UNITS], n = 0;
	if (!active())
	{
		return 0;
	}
	for (new u = 0; u < g_n && n < most; u++)
	{
		if (g_side[u] == side && St_GroupHas(g_groups[u], group))
		{
			out[n++] = g_ent[u];
		}
	}
	if (n > 0)
	{
		set_array(3, out, n);
	}
	return n;
}

/// st_group_order(side, group, kind, const Float:origin[3], target): how many of the group took the order; ST_ORDER_NOT_YET.
public nat_group_order(plugin, params)
{
	new side = get_param(1), group = get_param(2), kind = get_param(3);
	new Float:at[3];
	get_array_f(4, at, 3);
	if (St_OrderLater(kind))
	{
		return ST_ORDER_NOT_YET;
	}
	if (!active())
	{
		return 0;
	}
	new units[SU_MAX_UNITS], n = 0;
	for (new u = 0; u < g_n; u++)
	{
		if (g_side[u] == side && St_GroupHas(g_groups[u], group))
		{
			units[n++] = u;
		}
	}
	return order_many(units, n, kind, at, params >= 5 ? get_param(5) : 0);
}

/// st_units_selected(id, units[], max): a commander's selection (entity indexes). Returns how many.
public nat_units_selected(plugin, params)
{
	new id = get_param(1), most = get_param(3);
	if (!active() || id < 1 || id >= SU_SLOTS)
	{
		return 0;
	}
	new n = min(sel_clean(id), most);
	if (n > 0)
	{
		set_array(2, g_sel[id], n);
	}
	return n;
}

/// st_units_select(id, const units[], n, mode): a commander's selection from a list (entity indexes). Returns how many are selected.
public nat_units_select(plugin, params)
{
	new id = get_param(1), n = clamp(get_param(3), 0, SU_MAX_UNITS), mode = params >= 4 ? get_param(4) : ST_SEL_REPLACE;
	if (!active() || id < 1 || id > g_maxplayers || !is_user_connected(id))
	{
		return 0;
	}
	new ents[SU_MAX_UNITS], slots[SU_MAX_UNITS];
	if (n > 0)
	{
		get_array(2, ents, n);
	}
	for (new i = 0; i < n; i++)
	{
		slots[i] = unit_of(ents[i]);
	}
	return sel_apply(id, slots, n, mode);
}

/// st_order_dot(side, n, Float:origin[3]): the side's n-th order dot (0 to 7): its kind (ST_DOT_*), 0 for none.
public nat_order_all_attack(plugin, params)
{
	new side = get_param(1), Float:at[3];
	get_array_f(3, at, 3);
	return ((St_IsSide(side)) && in_play()) ? all_attack(side, get_param(2), at) : -1;
}

public nat_order_dot(plugin, params)
{
	new side = get_param(1), n = get_param(2);
	if (!active() || !St_IsSide(side) || n < 0 || n >= g_dotn[side])
	{
		return ST_DOT_NONE;
	}
	set_array_f(3, g_dot[side][n], 3);
	return g_dotkind[side][n];
}

/* ---- amx_st_units ------------------------------------------------------------------------------------------------------ */

public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	console_print(id, "[ST UNITS] build %s, %s, %d units", SU_BUILD, active() ? "on" : "off (not a Strategy map, or st_units 0)", g_n);
	for (new u = 0; u < g_n; u++)
	{
		new name[16];
		order_name(g_order[u], name, charsmax(name));
		console_print(id, "  #%d %s side %d groups %d order %s at %.0f %.0f %.0f target %d%s", g_ent[u],
			g_kind[u] == ST_UNIT_BOT ? "bot" : "soldier", g_side[u], g_groups[u], name, g_pt[u][0], g_pt[u][1], g_pt[u][2], g_target[u],
			g_post[u] ? " (st_order)" : "");
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		console_print(id, "  side %d: %d order dots, marks order %s %d", side, g_dotn[side], g_mark_group[side] ? "group" : "the selection",
			g_mark_group[side]);
	}
	return PLUGIN_HANDLED;
}

/* ---- the Strategy window and the context menus: the drivers' rows (st_menu, include\st_menu.inc; 8.10.10) ------------------ */

#define SU_PAGE_MORE     1         // the Units tab's page for squads and drivers (st_squads adds its rows there too)
#define SU_DRIVE_NEAR    3000.0    // the window's "take the wheel" looks this far for a vehicle
#define SU_GET_DRIVER    2500.0    // a vehicle's "get an AI driver" looks this far for a unit

/// The side's vehicle nearest a point whose wheel takes an AI driver and that is not in `taken` (n of them), 0 none.
free_vehicle_near(const Float:at[3], side, Float:within, const taken[], n)
{
	new list[ST_VEH_MAX];
	new m = st_vehicle_list(side, list, ST_VEH_MAX);
	new best = 0, Float:bestd = within;
	for (new i = 0; i < m; i++)
	{
		new bool:skip = !drivable(list[i], side);
		for (new k = 0; k < n && !skip; k++)
		{
			skip = taken[k] == list[i];
		}
		if (skip)
		{
			continue;
		}
		new Float:vo[3];
		pev(list[i], pev_origin, vo);
		new Float:d = get_distance_f(vo, at);
		if (d < bestd)
		{
			bestd = d;
			best = list[i];
		}
	}
	return best;
}

/// The unit that drives a vehicle (table slot), -1 none.
driver_of(veh)
{
	for (new u = 0; u < g_n; u++)
	{
		if (unit_drives(u) == veh)
		{
			return u;
		}
	}
	return -1;
}

/// The window's drivers' orders to the selection: "wheel" (each takes the nearest free wheel), "go" (to the aim), "stop", "out".
drivers_order(id, const what[])
{
	if (!may_command(id))
	{
		return;
	}
	new units[SU_MAX_UNITS];
	new n = sel_slots(id, units);
	new side = st_side(id), took = 0;
	new Float:at[3];
	aim_point(id, at);
	new taken[SU_MAX_UNITS], nt = 0;
	g_by = id;
	for (new i = 0; i < n; i++)
	{
		new u = units[i];
		new veh = unit_drives(u);
		if (equal(what, "wheel"))
		{
			if (veh)
			{
				continue;
			}
			new Float:o[3];
			pev(g_ent[u], pev_origin, o);
			new pick = free_vehicle_near(o, side, SU_DRIVE_NEAR, taken, nt);
			if (pick && order_unit(u, ST_ORDER_DRIVE, o, pick) == ST_ORDER_GIVEN)
			{
				taken[nt++] = pick;
				took++;
			}
		}
		else if (veh && equal(what, "go"))
		{
			took += order_unit(u, ST_ORDER_MOVE, at, 0) == ST_ORDER_GIVEN ? 1 : 0;
		}
		else if (veh && equal(what, "stop"))
		{
			took += order_unit(u, ST_ORDER_HOLD, at, 0) == ST_ORDER_GIVEN ? 1 : 0;
		}
		else if (veh && equal(what, "out"))
		{
			drive_leave(u);
			new Float:o[3];
			pev(veh, pev_origin, o);
			apply_order(u, ST_ORDER_HOLD, o, 0, 0.0, 0.0, true);
			took++;
		}
	}
	g_by = 0;
	if (st_menu_live())
	{
		st_menu_note(id, took ? STM_NOTE_DONE : STM_NOTE_REFUSED, took ? "%d of %d took it." : "None of the selection could.", took, n);
	}
	send_units(id);
}

public st_menu_build(id, tab, page)
{
	if (tab == ST_TAB_MAP && page > 0 && active() && st_is_commander(id) && page <= st_zone_count())
	{
		st_menu_row(STM_ON | STM_RED | STM_CONFIRM | STM_GAP, "ALL ATTACK here", "every AI", "Every AI of your side goes there, whatever its order; guards and supply trucks stay.", "allzone");
		return;
	}
	if (tab != ST_TAB_UNITS || !active() || !st_is_commander(id))
	{
		return;
	}
	new side = st_side(id);
	if (page == 0)
	{
		st_menu_row(STM_ON | STM_MORE | STM_GAP, "Squads and drivers", "", "Train soldier squads at a Barracks; put AI at the wheels of your vehicles.", "sdmore");
		return;
	}
	if (page != SU_PAGE_MORE)
	{
		return;
	}
	new units[SU_MAX_UNITS];
	new n = sel_slots(id, units), drivers = 0, idle = 0;
	for (new i = 0; i < n; i++)
	{
		if (unit_drives(units[i]))
		{
			drivers++;
		}
		else
		{
			idle++;
		}
	}
	st_menu_row(STM_ON | STM_RED | STM_CONFIRM, "ALL ATTACK at my aim", "every AI", "Every AI of your side goes there, whatever its order; guards and supply trucks stay.", "allaim");
	new note[32];
	formatex(note, charsmax(note), "%d of %d at wheels", drivers_of(side), get_pcvar_num(g_cv_drivers));
	st_menu_row(STM_HEAD | STM_GAP, "AI drivers", note);
	new const why[] = "Select some AI first";
	formatex(note, charsmax(note), "%d selected", idle);
	st_menu_row(idle ? STM_ON : 0, "Take the nearest wheels", idle ? note : why,
		"Each selected unit walks to your side's nearest vehicle with a free driver's seat and drives it on your orders.", "dwheel");
	formatex(note, charsmax(note), "%d drivers", drivers);
	st_menu_row(drivers ? STM_ON : 0, "Drivers: go to my aim", drivers ? note : "No driver selected",
		"Their vehicles drive there over the map's roads, round what is in the way.", "dgo");
	st_menu_row(drivers ? STM_ON : 0, "Drivers: stop", drivers ? note : "No driver selected", "Their vehicles stand where they are.", "dstop");
	st_menu_row(drivers ? STM_ON : 0, "Drivers: get out", drivers ? note : "No driver selected", "They leave the wheel and stand beside.", "dout");
}

public st_menu_ctx(id, ent, kind)
{
	if (!active() || !in_play())
	{
		return;
	}
	new side = st_side(id);
	if (!st_is_commander(id))
	{
		new w = (kind == ST_CTX_UNIT || kind == ST_CTX_PLAYER) ? unit_of(ent) : -1;
		if (w >= 0 && g_side[w] == side)
		{
			own_rows(id, w);
		}
		return;
	}
	if (kind == ST_CTX_VEHICLE && pev_valid(ent) && pev(ent, pev_team) == side)
	{
		new u = driver_of(ent);
		if (u >= 0)
		{
			st_menu_row(STM_ON, "Driver: come here", "AI driver", "", "vcome");
			st_menu_row(STM_ON, "Driver: hold", "", "", "vhold");
			st_menu_row(STM_ON, "Driver: get out", "", "", "vout");
		}
		else if (drivable(ent, side))
		{
			st_menu_row(STM_ON, "Get an AI driver", "nearest idle AI", "", "vget");
		}
	}
	else if (kind == ST_CTX_UNIT)
	{
		new u = unit_of(ent);
		if (u >= 0 && g_side[u] == side && !unit_drives(u))
		{
			st_menu_row(STM_ON, "Drive the nearest vehicle", "", "", "udrive");
		}
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!active())
	{
		return;
	}
	if (equal(action, "sdmore"))
	{
		st_menu_page(id, SU_PAGE_MORE);
		return;
	}
	if (equal(action, "allaim") || equal(action, "allzone"))
	{
		if (!may_command(id))
		{
			return;
		}
		new Float:at[3], name[2], Float:r, Float:h, base, start;
		if (equal(action, "allaim"))
		{
			aim_point(id, at);
		}
		else if (!st_zone_info(page, name, charsmax(name), at, r, h, base, start))
		{
			return;
		}
		new went = all_attack(st_side(id), id, at);
		if (went < 0)
		{
			st_menu_note(id, STM_NOTE_REFUSED, "No mark can be put down now.");
		}
		else
		{
			st_menu_note(id, STM_NOTE_DONE, "ALL ATTACK: %d go.", went);
		}
		return;
	}
	if (equal(action, "dwheel"))
	{
		drivers_order(id, "wheel");
	}
	else if (equal(action, "dgo"))
	{
		drivers_order(id, "go");
	}
	else if (equal(action, "dstop"))
	{
		drivers_order(id, "stop");
	}
	else if (equal(action, "dout"))
	{
		drivers_order(id, "out");
	}
	else if (tab == -1 && action[0] == 'o')
	{
		own_do(id, ent, action);
	}
	else if (tab == -1 && may_command(id))
	{
		ctx_do(id, ent, action);
	}
}

/// A context row of this plugin's, on a vehicle or a unit.
ctx_do(id, ent, const action[])
{
	new side = st_side(id), bool:ok = false;
	new Float:me[3];
	pev(id, pev_origin, me);
	g_by = id;
	if (equal(action, "udrive"))
	{
		new u = unit_of(ent);
		if (u >= 0)
		{
			new Float:o[3], none[1];
			pev(ent, pev_origin, o);
			new veh = free_vehicle_near(o, side, SU_DRIVE_NEAR, none, 0);
			ok = veh && order_unit(u, ST_ORDER_DRIVE, o, veh) == ST_ORDER_GIVEN;
		}
	}
	else if (equal(action, "vget"))
	{
		new Float:vo[3];
		pev(ent, pev_origin, vo);
		new best = -1, Float:bestd = SU_GET_DRIVER;
		for (new u = 0; u < g_n; u++)
		{
			if (g_side[u] != side || unit_drives(u) || g_order[u] == ST_ORDER_DRIVE)
			{
				continue;
			}
			new seat;
			if (g_kind[u] == ST_UNIT_BOT && st_vehicle_seat(g_ent[u], seat))
			{
				continue;   // a passenger or a gunner already
			}
			new Float:o[3];
			pev(g_ent[u], pev_origin, o);
			new Float:d = get_distance_f(o, vo);
			if (d < bestd)
			{
				bestd = d;
				best = u;
			}
		}
		ok = best >= 0 && order_unit(best, ST_ORDER_DRIVE, vo, ent) == ST_ORDER_GIVEN;
	}
	else
	{
		new u = driver_of(ent);
		if (u >= 0)
		{
			if (equal(action, "vcome"))
			{
				ok = order_unit(u, ST_ORDER_MOVE, me, 0) == ST_ORDER_GIVEN;
			}
			else if (equal(action, "vhold"))
			{
				ok = order_unit(u, ST_ORDER_HOLD, me, 0) == ST_ORDER_GIVEN;
			}
			else if (equal(action, "vout"))
			{
				drive_leave(u);
				new Float:o[3];
				pev(ent, pev_origin, o);
				apply_order(u, ST_ORDER_HOLD, o, 0, 0.0, 0.0, true);
				ok = true;
			}
		}
	}
	g_by = 0;
	st_menu_note(id, ok ? STM_NOTE_DONE : STM_NOTE_REFUSED, ok ? "Order given." : "No AI could take that.");
	if (ok)
	{
		st_menu_close(id);
	}
}
