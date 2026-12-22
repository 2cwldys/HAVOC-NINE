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
 *     mode: 0 replace (default), 1 add, 2 toggle; kinds: 1 bots, 2 soldiers, 3 both (default). At most st_select_max units are selected.
 * Every request answers with the message H9StUnits to the commander (below) and a line in his chat when it changed nothing.
 *
 * MARKS (st_mark_placed, the view's): an attack, move or defend mark of the side orders the commander's selection, or, with nothing
 * selected, the group st_mark_group chose: attack on an enemy building is ATTACK, in a zone the side does not hold CAPTURE, else
 * ATTACK-MOVE; move MOVE; defend DEFEND (St_MarkOrder). The last mark of each side is kept for "at the last mark".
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
#include <st_api>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search
#include <st_field>     // ST_BSTATE_WRECK
#include <st_menu>      // .units opens the Strategy window's Units tab where the game draws it (docs\STRATEGY.txt 15.8)
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)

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
#define SU_HOLDING_FAR   800.0     // an attacker this near its building's foot is at it (the lapse clock does not run)
#define SU_PER_MSG       22        // units in one H9StUnits message: 4 bytes of header and 8 a unit, 180 bytes
#define SU_OP_UNITS      1
#define SU_MENU_TITLE    "ST Units"

// Engine values, spelled out so this file needs nothing beyond fakemeta.
#define SU_EF_NODRAW     128
#define SU_SOLID_NOT     0
#define SU_MT_NONE       0

new g_cv_on, g_cv_select_max, g_cv_timeout, g_cv_leash, g_cv_drivers, g_cv_queue;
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
new g_mark_group[3];                 // by side: the group a mark orders when nothing is selected, 0 none
new Float:g_mark[3][3];
new bool:g_mark_ok[3];

// The order dots of each side, as st_order_dot gives them.
new g_dotn[3];
new g_dotkind[3][SU_MAX_DOTS];
new Float:g_dot[3][SU_MAX_DOTS][3];

new g_buf[192], g_len;

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_units");
	register_native("st_units_list",     "nat_units_list");
	register_native("st_unit_info",      "nat_unit_info");
	register_native("st_unit_order",     "nat_unit_order");
	register_native("st_group_set",      "nat_group_set");
	register_native("st_group_get",      "nat_group_get");
	register_native("st_group_order",    "nat_group_order");
	register_native("st_units_selected", "nat_units_selected");
	register_native("st_units_select",   "nat_units_select");
	register_native("st_order_dot",      "nat_order_dot");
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
	if (equal(name, "st_build_charge"))
	{
		return PLUGIN_HANDLED;   // st_build missing, or one without it: soldiers plant no charges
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
	g_cv_timeout    = register_cvar("st_order_timeout", "180");
	g_cv_leash      = register_cvar("st_ai_leash",      "600");
	g_cv_drivers    = register_cvar("st_ai_drivers",    "6");     // AI drivers a side may have at once (8.10.10; 0: none)
	g_cv_queue      = register_cvar("st_order_queue",   "4");     // orders a unit's queue holds (Shift, 14.3; 0: none, at most 8)

	register_clcmd("st_sel_box",    "cmd_sel_box");
	register_clcmd("st_sel_pick",   "cmd_sel_pick");
	register_clcmd("st_sel_all",    "cmd_sel_all");
	register_clcmd("st_sel_group",  "cmd_sel_group");
	register_clcmd("st_sel_clear",  "cmd_sel_clear");
	register_clcmd("st_group_save", "cmd_group_save");
	register_clcmd("st_mark_group", "cmd_mark_group");
	register_clcmd("st_order",      "cmd_order");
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
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Commander only", "", "Only your side's commander orders the AI.");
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
	return (hp > 0.0 && (side == 1 || side == 2)) ? side : 0;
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
		g_qn[u] = 0;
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
		g_post[u] = g_post[last];
		g_seen[u] = g_seen[last];
		g_park[u] = g_park[last];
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
			if (side == 1 || side == 2)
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
		return pev(ent, pev_team) == 3 - side && !pev(ent, pev_iuser3);
	}
	if (!equal(cls, "st_building") && !equal(cls, "turret"))
	{
		return false;
	}
	if (pev(ent, pev_team) != 3 - side)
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
		case ST_ORDER_MOVE, ST_ORDER_DRIVE:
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
	g_pt[u][0] = pt[0];
	g_pt[u][1] = pt[1];
	g_pt[u][2] = pt[2];
	g_target[u] = target;
	g_radius[u] = radius;
	g_leash[u] = leash;
	g_best[u] = -1;
	g_progress_at[u] = get_gametime();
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
	new riding = (g_kind[u] == ST_UNIT_BOT) ? st_vehicle_seat(g_ent[u], seat) : 0;
	new drives = unit_drives(u);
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
			if (g_kind[u] != ST_UNIT_BOT)
			{
				return ST_ORDER_REFUSED;   // an msscript soldier takes no seat (it is no player)
			}
			if (target <= 0)
			{
				target = vehicle_near(origin, side);
			}
			if (!boardable(target, side))
			{
				return ST_ORDER_REFUSED;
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
			if (!drivable(target, side))
			{
				return ST_ORDER_REFUSED;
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
	apply_order(u, kind, pt, target, radius, leash, true);
	return ST_ORDER_GIVEN;
}

/// An order whose end is done: the unit holds there (a captured zone: defends it), or goes back to its own play.
order_done(u, reason)
{
	new kind = g_order[u];
	new after = St_OrderAfter(kind, reason);
	end_order(u, reason);
	if (reason == ST_END_DONE && queue_next(u))
	{
		return;   // the next queued order runs (14.3)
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
	g_qpt[u][n * 3] = origin[0];
	g_qpt[u][n * 3 + 1] = origin[1];
	g_qpt[u][n * 3 + 2] = origin[2];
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
			if (!gone && !unit_drives(u))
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
		if (veh && pilot_state(veh) == ST_PILOT_ARRIVED)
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
	return St_AiSeat(pev(veh, pev_iuser1), pev(veh, pev_iuser2), 0, false) > 0;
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

/// A boarding bot this tick: the walk follows the vehicle; at its box it is seated. true when the order is over (seated or lost).
bool:board_step(u)
{
	new veh = g_target[u], side = g_side[u], ent = g_ent[u];
	new seat;
	if (st_vehicle_seat(ent, seat) == veh && veh)
	{
		order_done(u, ST_END_DONE);   // it is in (St_OrderAfter: it rides)
		return true;
	}
	if (!boardable(veh, side))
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
		new want = St_AiSeat(pev(veh, pev_iuser1), pev(veh, pev_iuser2), 0, false);
		if (want > 0 && st_vehicle_board(ent, veh, want))
		{
			order_done(u, ST_END_DONE);
			return true;
		}
	}
	// the walk goes where the vehicle is now (a new post when it moved far, so the bot asks for a path again)
	if (get_distance_f(vo, g_pt[u]) > 160.0)
	{
		floor_under(vo, g_pt[u]);
		publish(u);
	}
	return false;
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
	new Float:vo[3];
	pev(veh, pev_origin, vo);
	new Float:dx = vo[0] - g_pt[u][0], Float:dy = vo[1] - g_pt[u][1];
	if (dx * dx + dy * dy <= float(ST_UNLOAD_REACH * ST_UNLOAD_REACH))
	{
		st_vehicle_unboard(ent);
		return true;
	}
	return false;
}

/* ---- drivers (8.10.10): a unit at the wheel drives its vehicle through reTS's pilot ------------------------------------------ */

/// The vehicle a unit drives (0 none): a bot in seat 1, or a soldier reTS holds at the wheel as its AI driver (the vehicle's vuser4[1]).
unit_drives(u)
{
	new ent = g_ent[u];
	if (g_kind[u] == ST_UNIT_BOT)
	{
		new seat;
		new veh = st_vehicle_seat(ent, seat);
		return (veh && seat == 1) ? veh : 0;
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

/// How many of a side's units drive now.
drivers_of(side)
{
	new n = 0;
	for (new u = 0; u < g_n; u++)
	{
		if (g_side[u] == side && unit_drives(u))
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
	return St_DriveSeatFree(pev(veh, pev_iuser2), pev(veh, pev_iuser4), pev(veh, pev_iuser3)) &&
		St_DriveRoom(drivers_of(side), get_pcvar_num(g_cv_drivers));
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
	new Float:o[3], Float:ang[3], Float:mx[3];
	pev(veh, pev_origin, o);
	pev(veh, pev_angles, ang);
	pev(veh, pev_maxs, mx);
	new Float:side = floatmax(mx[0], mx[1]) + 48.0;
	new x = floatround(o[0] + floatsin(ang[1], degrees) * side), y = floatround(o[1] - floatcos(ang[1], degrees) * side);
	server_cmd("h9_veh_aidriver %d 0", veh);
	server_cmd("msscript_soldier_order %d unload %d %d %d", g_ent[u], x, y, floatround(o[2]) + 40);
	server_exec();
	g_park[u] = 0;
}

/// A unit ordered to drive, this tick: the walk follows the vehicle; at its box it takes the wheel. true when the order is over.
bool:drive_step(u)
{
	new veh = g_target[u], side = g_side[u], ent = g_ent[u];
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
			server_cmd("h9_veh_pilot %d stop", veh);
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

/// An unload to a driver: every AI passenger of its vehicle gets an unload at the same point.
unload_passengers(veh, const Float:pt[3])
{
	for (new u = 0; u < g_n; u++)
	{
		new seat;
		if (g_kind[u] == ST_UNIT_BOT && st_vehicle_seat(g_ent[u], seat) == veh && seat != 1)
		{
			apply_order(u, ST_ORDER_UNLOAD, pt, veh, 0.0, 0.0, true);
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
	g_dotn[1] = 0;
	g_dotn[2] = 0;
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
		check_orders();
	}
	build_dots();
	for (new side = 1; side <= 2; side++)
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
		g_mark_group[1] = 0;
		g_mark_group[2] = 0;
		g_mark_ok[1] = false;
		g_mark_ok[2] = false;
	}
}

public st_commander_changed(side, now, old)
{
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
	if (n == 0 && or_mark_group && (side == 1 || side == 2) && g_mark_group[side] > 0)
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
		if (queue_order(units[i], kind, origin, target, queue) == ST_ORDER_GIVEN)
		{
			given++;
		}
	}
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
	new given = order_many(units, n, kind, at, target, queue);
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
		if ((g == 0 || St_GroupBit(g)) && (side == 1 || side == 2))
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
		if (side < 1 || side > 2 || !g_mark_ok[side])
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
	if (!in_play() || (side != 1 && side != 2))
	{
		return;
	}
	g_mark[side][0] = origin[0];
	g_mark[side][1] = origin[1];
	g_mark[side][2] = origin[2];
	g_mark_ok[side] = true;
	new zone = zone_at(origin);
	new building = building_near(origin, side);
	new order = St_MarkOrder(kind, building > 0, zone > 0 && st_zone_owner(zone) != side);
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
		order_many(units, n, order, origin, order == ST_ORDER_ATTACK ? building : (order == ST_ORDER_CAPTURE ? zone : 0));
		send_units(id);
	}
}

/* ---- the text menu (until the view lands, and beside it) --------------------------------------------------------------- */

#define PAGE_MAIN   0
#define PAGE_GROUP  1
#define PAGE_AIM    2
#define PAGE_MARK   3
#define PAGE_SAVE   4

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
				(side >= 1 && side <= 2 && g_mark_ok[side]) ? "..." : " (none yet)");
			len += formatex(text[len], charsmax(text) - len, "7. Save the selection as a group...^n8. Marks order: %s^n^n0. Exit",
				(side >= 1 && side <= 2 && g_mark_group[side]) ? "group" : "the selection");
			if (side >= 1 && side <= 2 && g_mark_group[side])
			{
				len += formatex(text[len], charsmax(text) - len, " (%d)", g_mark_group[side]);
			}
			keys |= MENU_KEY_1 | MENU_KEY_2 | MENU_KEY_3 | MENU_KEY_4 | MENU_KEY_5 | MENU_KEY_6 | MENU_KEY_7 | MENU_KEY_8;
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
					if (side >= 1 && side <= 2 && g_mark_ok[side])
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
					if (side >= 1 && side <= 2)
					{
						g_mark_group[side] = (g_mark_group[side] + 1) % (ST_GROUPS + 1);
					}
				}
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
			if (page == PAGE_MARK && side >= 1 && side <= 2)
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
	return queue_order(u, kind, at, params >= 4 ? get_param(4) : 0, false);
}

/// st_group_set(side, group, const units[], n): the side's group is exactly these units. Returns how many are in it.
public nat_group_set(plugin, params)
{
	new side = get_param(1), group = get_param(2), n = clamp(get_param(4), 0, SU_MAX_UNITS);
	if (!active() || (side != 1 && side != 2))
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
public nat_order_dot(plugin, params)
{
	new side = get_param(1), n = get_param(2);
	if (!active() || side < 1 || side > 2 || n < 0 || n >= g_dotn[side])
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
	for (new side = 1; side <= 2; side++)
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
	if (st_menu_live())
	{
		st_menu_note(id, took ? STM_NOTE_DONE : STM_NOTE_REFUSED, took ? "%d of %d took it." : "None of the selection could.", took, n);
	}
	send_units(id);
}

public st_menu_build(id, tab, page)
{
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
	if (!active() || !st_is_commander(id) || !in_play())
	{
		return;
	}
	new side = st_side(id);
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
	st_menu_note(id, ok ? STM_NOTE_DONE : STM_NOTE_REFUSED, ok ? "Order given." : "No AI could take that.");
	if (ok)
	{
		st_menu_close(id);
	}
}
