/*
 * st_factory.sma -- STRATEGY: the Vehicle Factory's work (docs\STRATEGY.txt 8.1, 8.2, 8.9; M3, second pass), on the mode's core
 * (ts_strategy), st_build (the Vehicle Factory and the Repair and Refit Depot are its buildings) and st_vehicles (the vehicles).
 *
 * THE FACTORY. Who buys is st_factory_who's (8.2; 1: the commander alone). The commander buys from his menu (.factory, st_factory, the build menu's "Research, vehicles, truck..."), he
 * picks a design of his side's LIBRARY (the stock designs of 8.9.7 that have a vehicle yet, and the side's saved ones) and it is paid
 * from the pool at once through st_pool_spend (the commander only, never below st_respawn_reserve, nothing while the chair is empty).
 * It goes into the queue of the side's finished factory with the least in it: each builds one at a time, st_veh_queue waiting besides,
 * for the design's build time (the chassis's, plus st_veh_build_slot a filled weapon slot), then the vehicle rolls out on the pad in
 * front of it (st_factory.inc ST_FACTORY_PAD; pushed along when a vehicle stands there) through st_vehicle_spawn with the design's
 * string. Caps (8.1, 8.9.1): each chassis's own, four tanks in all, and st_veh_max + st_veh_scale for every tier of tsm_scale_players
 * per side (the truck is not counted, wrecks are not); an order in a queue counts. A factory that falls hands its queue to another of
 * the side's, or refunds it.
 *
 * REQUESTS (8.2, 8.9.8). Any player of the side asks with .request <design> (a stock name: buggy, apc, light, tank, heavy, artillery, walker; or a library
 * design's name), or from his menu, or for a design of his own from the designer. The commander is shown it at once (a menu with one
 * key to approve and one to deny, unless he has another menu open: then a line on his screen and .requests), and .approve / .deny
 * answer the oldest. Approved, it is paid and queued for the requester, and the vehicle is RESERVED for him for st_veh_reserve
 * seconds: anyone else who climbs in is put out. One waiting a player (st_veh_request_max); a request lapses after
 * st_veh_request_time seconds or when its player leaves the side.
 *
 * DESIGNS (8.9). The library: the stock designs (never deleted) and up to st_design_max saved ones a side, kept in
 * configs\strategy\designs.ini ([msr] side 1, [ins] side 2) from match to match. The DESIGNER is the client's window (h9_vehdes_v2.h: the
 * parts, the library and the state go over H9StNote ops 10 to 13, its buttons come back as st_des_do), a text menu on any other game: chassis, engine, plates on each facing, a weapon in each slot, with the live cost, weight against the max, top speed,
 * armour, heat a second at full fire against the heat out, and the verdict of include\st_factory.inc's St_DesignCheck, which the
 * server asks again of every design it saves, orders or builds. Only the commander saves and deletes; anyone requests. st_veh_custom 0
 * leaves the stock designs only. A vehicle is built as reTS's type for its chassis (h9_veh_apc, h9_veh_tank for the light, medium and
 * heavy tanks) with the design's hull, plates, power, weight and top speed (st_vehicles' design keys), its
 * weapons in the type's slots (the key mounts) and its look (st_vmod's list; no part of the rules).
 *
 * REFITS (8.9.9). A vehicle of the side parked on a depot's pad or a factory's (ST_PAD_REACH) is refitted by .refit (a crewman, or one
 * standing at it) to another design of its chassis: a dearer one is a request the commander approves and the pool pays the
 * difference; a cheaper one needs nobody and st_refit_refund of the difference comes back. It takes st_refit_time and
 * st_refit_part_time a changed part, holds still meanwhile, and comes out of it with its crew aboard, rearmed and whole.
 * THE DEPOT also repairs the side's vehicles on its pad, st_depot_repair hp a second, free.
 *
 * THE TRUCK. With st_win_truck 0 and the side's command truck destroyed, the commander can buy a new one at a finished factory
 * (st_truck_rebuild_cost, st_truck_rebuild_time; 8.8); st_build makes it (st_truck_rebuild), packed up on the pad.
 *
 * ONLY IN STRATEGY. Nothing runs, nothing is made and every command passes the line on unless st_active() and st_factory 1. A new
 * match takes away the vehicles the factories built and empties the queues and the requests.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt). Nothing in
 * it is taken from another game's code.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <st_api>
#include <h9_uinfo>
#include <st_factory>
#include <st_field>
#include <st_menu>   // the Strategy window's Vehicles tab and the request rows of its Team tab (docs\STRATEGY.txt 15.8)
#include <st_side>

#define PLUGIN  "ST Factory"
#define VERSION "0.1"
#define AUTHOR  "tsm"

// Printed by amx_st_factory, so there is never any doubt which build is loaded.
#define SF_BUILD "0.1-m3factory"

#define SF_SLOTS     129
#define SF_LIB       16       // saved designs a side at most (st_design_max is held to it)
#define SF_ORD       48       // orders in every queue at once
#define SF_REQ       32       // requests waiting at once
#define SF_BUILT     64       // vehicles the factories made, standing or wrecks
#define SF_TICK      0.5
#define SF_TASK      72801
#define SF_FLEET     72811         // the starting vehicles, a task a side
#define SF_GROUND    8             // places of st_start_vehicles
#define SF_PLACES    10            // and two of st_start_air
#define SF_HOME      1500.0        // a vehicle this near the base's middle is at the base
#define SF_PER_PAGE  7
#define SF_NAME      24
#define SF_STOPPED   20.0     // a vehicle slower than this stands still
#define SF_MENU_REQUEST 5     // the Team tab's page of the Strategy window that lists the designs to request
#define SF_MENU_ALL     1     // the Vehicles tab's page that lists every design

// What the library menu is open for.
#define LM_ORDER     1
#define LM_REQUEST   2
#define LM_REFIT     3
#define LM_LOAD      4
#define LM_DELETE    5

new const g_ch_name[ST_CHASSIS + 1][] = { "", "Buggy", "APC", "Light tank", "Medium tank", "Heavy tank", "Artillery", "Walker",
	"Transport", "Gunship", "VTOL gunship" };
new const g_en_name[ST_ENGINES + 1][] = { "", "Economy", "Standard", "Performance", "Armoured", "Fusion cell" };
new const g_wp_name[ST_WEAPONS + 1][] = { "--", "MG", "Heavy MG", "Grenade launcher", "Light cannon", "Cannon", "Missile launcher",
	"Rocket pod", "Artillery gun" };
new const g_slot_name[4][] = { "-", "S", "M", "L" };
new const g_stock_name[ST_STOCKS + 1][] = { "", "Buggy", "APC", "Light tank", "Tank", "Heavy tank", "Artillery", "Transport", "Gunship", "Mech walker", "VTOL gunship" };
new const g_stock_key[ST_STOCKS + 1][] = { "", "buggy", "apc", "light", "tank", "heavy", "artillery", "transport", "gunship", "walker", "vtol" };
new const g_dchk[ST_DCHK_COUNT][] = { "it can be built", "no vehicle of that chassis yet", "no such engine", "too many plates on a facing",
	"a weapon does not fit its slot", "no such weapon", "too heavy for the chassis", "its research is not finished",
	"only the stock designs (st_veh_custom 0)", "this map does not offer that vehicle (st_veh_allow)", "that defence part or armour does not go on it" };
new const g_res_short[18][] = { "", "Field Armour", "Improved Arms", "Anti-Armour Rockets", "Demolitions", "Reinforced Barricades",
	"Heavy Chassis", "Ballistics", "Walker Program", "Rotor Flight", "Gunship Armament", "Energy Weapons", "Orbital Lance", "Heavy Hull", "Combat Shielding",
	"Smoke and Flares", "Reactive Armour", "Cage Armour" };
new const g_def_name[ST_DEFENCES + 1][] = { "None", "Smoke launchers" };
new const g_arm_name[ST_ARMOURS + 1][] = { "Plate", "Reactive plate", "Cage" };

new bool:g_have_core = true;
new g_maxplayers;
new g_cv_on, g_cv_custom, g_cv_max, g_cv_scale, g_cv_queue, g_cv_reserve, g_cv_slot, g_cv_req_max, g_cv_req_time, g_cv_design_max;
new g_cv_refit_time, g_cv_refit_part, g_cv_refit_refund, g_cv_depot, g_cv_truck_cost, g_cv_truck_time;
new g_cv_rearm; // st_vehicles' st_veh_rearm: percent of a full load a second a depot's or a factory's pad gives (8.9.4)
new g_cv_tiers, g_cv_win_truck;
new g_cv_who, g_cv_per, g_cv_cool, g_cv_reach, g_cv_cust_ok, g_cv_refit_ok, g_cv_tankcap;
new g_cv_allow, g_cv_allow1, g_cv_allow2, g_cv_allow3, g_cv_allow4, g_cv_cscale;   // which vehicles a map offers (st_veh_allow, _1 .. _4), and the price of all
new g_cv_ccost[ST_CHASSIS + 1], g_cv_ccap[ST_CHASSIS + 1];   // a chassis's price multiplier (st_veh_cost_<key>) and its cap a side (st_veh_max_<key>)   // open buying (8.2): st_factory_who, _per_player, _cooldown, _reach
new g_fw_requested, g_fw_built;

// The library: saved designs a side (the stock ones are include\st_factory.inc's).
new g_lib_n[ST_SIDES + 1];
new g_lib_name[ST_SIDES + 1][SF_LIB][SF_NAME];
new g_lib_d[ST_SIDES + 1][SF_LIB][ST_DES_CELLS];
new g_lib_look[ST_SIDES + 1][SF_LIB][96];         // the look's model as the file has it, kept while the server does not offer it

// The queues.
new bool:g_ord_used[SF_ORD];
new g_ord_side[SF_ORD];
new g_ord_fac[SF_ORD];
new g_ord_d[SF_ORD][ST_DES_CELLS];
new g_ord_name[SF_ORD][SF_NAME];
new g_ord_for[SF_ORD];          // the requester, 0 the commander's own
new g_ord_by[SF_ORD];           // the player who paid for it with st_factory_who 0 (open buying), else 0
new g_ord_cost[SF_ORD];
new g_ord_sup[SF_ORD];          // the supplies taken for it at its factory (st_supply)
new bool:g_have_supply = true;
new Float:g_ord_start[SF_ORD];  // 0: waiting
new g_ord_secs[SF_ORD];
new g_ord_seq[SF_ORD];
new bool:g_ord_truck[SF_ORD];   // a new command truck
new g_seq;

// The requests.
new bool:g_req_used[SF_REQ];
new g_req_side[SF_REQ];
new g_req_by[SF_REQ];
new g_req_d[SF_REQ][ST_DES_CELLS];
new g_req_name[SF_REQ][SF_NAME];
new g_req_cost[SF_REQ];
new Float:g_req_at[SF_REQ];
new g_req_refit[SF_REQ];        // a refit: its vehicle; 0 a new vehicle
new bool:g_req_custom[SF_REQ];  // not in the library: the commander may save it

// The vehicles the factories made.
new g_cv_fleet, g_cv_air, g_cv_air_time, g_cv_back, g_cv_back_heavy, g_cv_pool, g_cv_keep, g_cv_abandon, g_cv_recycle;
// The base's own vehicles (8.2.1): the places of st_start_vehicles, then those of st_start_air.
new g_fl_ent[ST_SIDES + 1][SF_PLACES];       // the vehicle last put there
new bool:g_fl_had[ST_SIDES + 1][SF_PLACES];
new Float:g_fl_seen[ST_SIDES + 1][SF_PLACES]; // when it was last at the base; before its first, when play began
new Float:g_fl_try[ST_SIDES + 1];            // no place was found: not again before this
new Float:g_fl_home[ST_SIDES + 1][3];        // the base: where the truck stood as play began
new Float:g_fl_yaw[ST_SIDES + 1];
new bool:g_fl_on[ST_SIDES + 1];
new g_bv_ent[SF_BUILT];
new g_bv_side[SF_BUILT];
new g_bv_d[SF_BUILT][ST_DES_CELLS];
new g_bv_name[SF_BUILT][SF_NAME];
new g_bv_owner[SF_BUILT];
new g_bv_by[SF_BUILT];          // the player who ordered it by open buying (st_factory_who 0): counts against his st_factory_per_player while it stands
new Float:g_last_buy[SF_SLOTS];       // when each player last ordered one by open buying
new Float:g_bv_until[SF_BUILT];
new bool:g_bv_dead[SF_BUILT];
new bool:g_bv_free[SF_BUILT];         // one of the base's own (8.2.1): nothing was paid, nothing comes back for it
new bool:g_bv_kept[SF_BUILT];         // its wheel is kept for people (h9_veh_driver -2)
new Float:g_bv_left[SF_BUILT];        // since when it stands empty away from everybody, 0 it does not
new Float:g_bv_refit_end[SF_BUILT];   // 0: no refit under way
new g_bv_refit_d[SF_BUILT][ST_DES_CELLS];
new g_bv_refit_name[SF_BUILT][SF_NAME];

// The players' menus.
new g_wd[SF_SLOTS][ST_DES_CELLS];     // the designer's design
new g_lm_mode[SF_SLOTS];
new g_lm_page[SF_SLOTS];
new g_lm_map[SF_SLOTS][10];           // a key of the open library menu: its library index (-1 none)
new g_refit_ent[SF_SLOTS];
new g_ask_req[SF_SLOTS];              // the request the commander's ask menu shows
// the designer's window
new g_msg;                             // H9StNote
new bool:g_dz_up[SF_SLOTS];
new g_dz_refit[SF_SLOTS];             // opened at this vehicle, 0 none
new g_dz_print[SF_SLOTS];             // what its lists were made from (des_print)
new g_dz_state[SF_SLOTS];             // the credits and rights last sent
new Float:g_dz_at[SF_SLOTS];
new g_said[SF_SLOTS][128];            // why his last order was refused
new bool:g_quiet;                     // the window answers him: no notice besides
new g_lib_rev;
new g_menu_main, g_menu_lib, g_menu_design, g_menu_act, g_menu_ask;

/* ---- start ---------------------------------------------------------------------------------------------------------------- */

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_factory");
	register_native("st_request_count", "nat_request_count");
	register_native("st_request_info", "nat_request_info");
	register_native("st_request_answer", "nat_request_answer");
	register_native("st_design_quote", "nat_design_quote");
	register_native("st_ai_design_count", "nat_ai_design_count");
	register_native("st_ai_design", "nat_ai_design");
	register_native("st_ai_order", "nat_ai_order");
	register_native("st_ai_order_for", "nat_ai_order_for");
	register_native("st_ai_answer", "nat_ai_answer");
}

public native_filter(const name[], index, trap)
{
	if (!trap || equal(name, "st_menu_", 8) || equal(name, "st_vmodel_", 10))
	{
		return PLUGIN_HANDLED;   // st_menu missing: the factory's menus stand (every call is behind st_menu_live)
	}
	if (equal(name, "st_supply_", 10))
	{
		g_have_supply = false;   // st_supply is not loaded: vehicles cost credits only
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_research_mask") || equal(name, "st_truck_rebuild") || equal(name, "st_building_info") || equal(name, "st_vehicle_", 11))
	{
		return PLUGIN_HANDLED;   // a plugin above the core is missing: that part answers 0
	}
	if (equal(name, "st_", 3) || equal(name, "tsm_", 4))
	{
		g_have_core = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on          = register_cvar("st_factory",             "1");     // 0: no factory work, requests or refits
	g_cv_custom      = register_cvar("st_veh_custom",          "1");     // 0: the stock designs only (8.9)
	g_cv_max         = register_cvar("st_veh_max",             "12");    // vehicles a side may have standing (the truck not counted)
	g_cv_scale       = register_cvar("st_veh_scale",           "4");     // and this many more for every tier of tsm_scale_players
	// what stands at each side's base as play begins, free and for anybody of the side: words of buggy, apc, light, tank, arty, up to 8; "" none
	g_cv_fleet       = register_cvar("st_start_vehicles",      "");
	// and one of them comes again so many seconds after it was destroyed or driven off (buggies; the others): 0 never. At most st_veh_pool of them a side.
	g_cv_back        = register_cvar("st_veh_respawn",         "45");
	g_cv_back_heavy  = register_cvar("st_veh_respawn_heavy",   "180");
	g_cv_pool        = register_cvar("st_veh_pool",            "6");
	g_cv_keep        = register_cvar("st_veh_keep",            "1");     // buggies at the base no bot drives off while people play on the side
	g_cv_air         = register_cvar("st_start_air",           "");      // the same for aircraft: words of heli, gunship, vtol, up to 2; "" none
	g_cv_air_time    = register_cvar("st_start_air_time",      "480");   // seconds of play before the first stands there, and before one lost comes again
	g_cv_abandon     = register_cvar("st_veh_abandon",         "180");   // seconds an empty vehicle stands far from everybody before it is taken back; 0 never
	g_cv_recycle     = register_cvar("st_veh_recycle",         "0.25");  // and the share of its price the pool gets (one the side paid for)
	g_cv_queue       = register_cvar("st_veh_queue",           "3");     // orders waiting in a factory besides the one it builds
	g_cv_reserve     = register_cvar("st_veh_reserve",         "30");    // seconds a requested vehicle is kept for its requester
	g_cv_slot        = register_cvar("st_veh_build_slot",      "3");     // build seconds added for each filled weapon slot
	g_cv_req_max     = register_cvar("st_veh_request_max",     "1");     // requests one player may have waiting
	g_cv_req_time    = register_cvar("st_veh_request_time",    "120");   // seconds a request waits for the commander (0 for ever)
	g_cv_design_max  = register_cvar("st_design_max",          "16");    // saved designs a side (at most 16)
	g_cv_refit_time  = register_cvar("st_refit_time",          "10");    // seconds a refit takes
	g_cv_refit_part  = register_cvar("st_refit_part_time",     "2");     // and this many more a changed engine, weapon or facing
	g_cv_refit_refund = register_cvar("st_refit_refund",       "0.5");   // share of a cheaper refit's difference given back
	g_cv_depot       = register_cvar("st_depot_repair",        "50");    // hp a second a depot repairs a vehicle on its pad
	g_cv_truck_cost  = register_cvar("st_truck_rebuild_cost",  "2000");  // a new command truck (st_win_truck 0)
	g_cv_truck_time  = register_cvar("st_truck_rebuild_time",  "120");   // and its build seconds
	// WHO BUYS (8.2): 0 anyone of the side orders a library design at his side's finished factory himself, paid from the pool; 1 the commander
	// alone (the others .request and he approves). A host's ts\mapconfigs\<map>.cfg may set it; it is read at every order.
	g_cv_who         = register_cvar("st_factory_who",         "0");
	g_cv_per         = register_cvar("st_factory_per_player",  "1");     // vehicles one player may have queued or standing, ordered by open buying; 0 no limit
	g_cv_cool        = register_cvar("st_factory_cooldown",    "45");    // seconds before the same player may order again; 0 none
	g_cv_reach       = register_cvar("st_factory_reach",       "400");   // units from a finished factory's walls an open order is made within; 0 anywhere
	g_cv_cust_ok     = register_cvar("st_factory_custom_approve", "1");  // open buying: 1 a design not in the library is still a request; 0 ordered like a stock one
	g_cv_refit_ok    = register_cvar("st_factory_refit_approve",  "1");  // open buying: 1 a dearer refit is still a request; 0 the player pays it from the pool
	g_cv_tankcap     = register_cvar("st_veh_max_tanks",       "4");     // light, medium and heavy tanks a side in all; 0 no limit
	// WHICH VEHICLES A MAP OFFERS (8.10.12): stock keys buggy apc light tank heavy artillery transport gunship walker vtol, separated by spaces; empty
	// or "all" offers every type. st_veh_allow1 / st_veh_allow2 override it for one side when they are not empty. What is not listed is hidden
	// from the factory's lists, the designer and the requests; a saved design of it shows as unavailable and stays in the library.
	g_cv_allow       = register_cvar("st_veh_allow",           "all");
	g_cv_allow1      = register_cvar("st_veh_allow1",          "");
	g_cv_allow2      = register_cvar("st_veh_allow2",          "");
	g_cv_allow3      = register_cvar("st_veh_allow3",          "");      // (sides 3 and 4, when they play)
	g_cv_allow4      = register_cvar("st_veh_allow4",          "");
	g_cv_cscale      = register_cvar("st_veh_cost_scale",      "1.0");   // the price of every design, times this (0.5 half, 2 twice)
	for (new c = 1; c <= ST_CHASSIS; c++)
	{
		new key[16], name[32];
		St_ChassisKey(c, key, charsmax(key));
		formatex(name, charsmax(name), "st_veh_cost_%s", key);
		g_cv_ccost[c] = register_cvar(name, "1.0");   // and this type's own multiplier on top
		formatex(name, charsmax(name), "st_veh_max_%s", key);
		g_cv_ccap[c] = register_cvar(name, "0");      // most of this type a side may have alive or queued; 0 the game's cap (8.1), -1 none
	}
	g_maxplayers = get_maxplayers();

	register_clcmd("say .factory", "cmd_factory");
	register_clcmd("say_team .factory", "cmd_factory");
	register_clcmd("say .vehicles", "cmd_factory");
	register_clcmd("say_team .vehicles", "cmd_factory");
	register_clcmd("st_factory", "cmd_factory");
	register_clcmd("say", "cmd_say");
	register_clcmd("say_team", "cmd_say");
	register_clcmd("st_request", "cmd_request");
	register_clcmd("st_requests", "cmd_requests");
	register_clcmd("st_approve", "cmd_approve");
	register_clcmd("st_deny", "cmd_deny");
	register_clcmd("st_refit", "cmd_refit");
	register_clcmd("st_designer", "cmd_designer");
	register_clcmd("st_design_save", "cmd_design_save");
	register_clcmd("st_des_do", "cmd_des_do");
	g_msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
	register_concmd("amx_st_factory", "cmd_status", ADMIN_KICK, "- STRATEGY: the factories' queues, the requests, the libraries");

	g_menu_main = register_menuid("SF Main");
	g_menu_lib = register_menuid("SF Library");
	g_menu_design = register_menuid("SF Designer");
	g_menu_act = register_menuid("SF Design Act");
	g_menu_ask = register_menuid("SF Ask");
	register_menucmd(g_menu_main, 1023, "menu_main");
	register_menucmd(g_menu_lib, 1023, "menu_lib");
	register_menucmd(g_menu_design, 1023, "menu_design");
	register_menucmd(g_menu_act, 1023, "menu_act");
	register_menucmd(g_menu_ask, 1023, "menu_ask");

	g_fw_requested = CreateMultiForward("st_vehicle_requested", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_built = CreateMultiForward("st_vehicle_built", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	set_task(SF_TICK, "task_tick", SF_TASK, _, _, "b");
}

public plugin_cfg()
{
	g_cv_tiers = get_cvar_pointer("tsm_scale_players");
	g_cv_win_truck = get_cvar_pointer("st_win_truck");
	g_cv_rearm = get_cvar_pointer("st_veh_rearm"); // st_vehicles'
	library_load();
}

bool:active()
{
	return g_have_core && get_pcvar_num(g_cv_on) != 0 && st_active();
}

/// Says no to a player: the open window's own line when he has one (g_said), else a notice.
deny(id, const title[], const fmt[], any:...)
{
	vformat(g_said[id], charsmax(g_said[]), fmt, 4);
	if (!g_quiet && !g_dz_up[id])
	{
		if (title[0])
		{
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, title, "", "%s", g_said[id]);
		}
		else
		{
			st_notify(id, ST_NK_CREDITS, ST_NL_WARN | ST_NF_PERSONAL, 0, "Not enough credits", "", "%s", g_said[id]);
		}
	}
}

bool:in_play()
{
	return active() && st_phase() == ST_PHASE_PLAY;
}

/* ---- the library ---------------------------------------------------------------------------------------------------------- */

library_path(path[], len)
{
	new dir[64];
	get_configsdir(dir, charsmax(dir));
	formatex(path, len, "%s/strategy/designs.ini", dir);
}

library_load()
{
	arrayset(g_lib_n, 0, sizeof g_lib_n);
	new path[128];
	library_path(path, charsmax(path));
	new f = fopen(path, "rt");
	if (!f)
	{
		return;
	}
	new line[256], side = 0, name[SF_NAME], rest[120], look[96];
	while (fgets(f, line, charsmax(line)))
	{
		trim(line);
		if (!line[0] || line[0] == ';' || line[0] == '#')
		{
			continue;
		}
		if (line[0] == '[')
		{
			side = equali(line, "[msr]") ? 1 : (equali(line, "[ins]") ? 2 : (equali(line, "[side3]") ? 3 : (equali(line, "[side4]") ? 4 : 0)));
			continue;
		}
		if (side < 1 || g_lib_n[side] >= SF_LIB)
		{
			continue;
		}
		look[0] = 0;
		parse(line, name, charsmax(name), rest, charsmax(rest), look, charsmax(look));
		new d[ST_DES_CELLS];
		if (!name[0] || !design_from_text(rest, d))
		{
			continue;
		}
		if (look[0])
		{
			d[ST_DES_LOOK] = look_find(look, St_ChassisType(d[ST_DES_CHASSIS]));
			if (!d[ST_DES_LOOK])
			{
				log_amx("[STRATEGY] st_factory: %s's look %s is not in st_veh_looks_*: it wears the stock one", name, look);
			}
			copy(g_lib_look[side][g_lib_n[side]], charsmax(g_lib_look[][]), look);
		}
		new n = g_lib_n[side]++;
		copy(g_lib_name[side][n], SF_NAME - 1, name);
		St_DesignCopy(g_lib_d[side][n], d);
	}
	fclose(f);
}

library_save()
{
	new path[128];
	library_path(path, charsmax(path));
	new f = fopen(path, "wt");
	if (!f)
	{
		log_amx("[STRATEGY] st_factory: cannot write %s", path);
		return;
	}
	fputs(f, "; STRATEGY's design libraries (st_factory.amxx; docs\STRATEGY.txt 8.9.8): the designs each side's commanders saved.^n");
	fputs(f, "; ^"name^" ^"chassis engine front side rear weapon1 weapon2 weapon3 defence armour^" ^"look's model^" (include\st_factory.inc's numbers).^n");
	static const section[][] = { "", "msr", "ins", "side3", "side4" };
	for (new side = 1; side <= ST_SIDES; side++)
	{
		if (side > 2 && !g_lib_n[side])
		{
			continue;   // sides 3 and 4 have a section once they saved a design (kept through a match without them)
		}
		fprintf(f, "^n[%s]^n", section[side]);
		for (new i = 0; i < g_lib_n[side]; i++)
		{
			new text[64];
			design_to_text(g_lib_d[side][i], text, charsmax(text));
			if (g_lib_look[side][i][0])
			{
				fprintf(f, "^"%s^" ^"%s^" ^"%s^"^n", g_lib_name[side][i], text, g_lib_look[side][i]);
			}
			else
			{
				fprintf(f, "^"%s^" ^"%s^"^n", g_lib_name[side][i], text);
			}
		}
	}
	fclose(f);
}

design_to_text(const d[], out[], len)
{
	new n = 0;
	for (new i = 0; i < ST_DES_LOOK; i++)
	{
		n += formatex(out[n], len - n, "%s%d", i ? " " : "", d[i]);
	}
}

/// The number of the look with this model among those offered for a vehicle type, 0 none.
look_find(const model[], type)
{
	new t, name[SF_NAME], path[96];
	for (new n = 1; st_vmodel_look(n, t, name, charsmax(name), path, charsmax(path)); n++)
	{
		if (t == type && equali(path, model))
		{
			return n;
		}
	}
	return 0;
}

/// A design's look: "" the stock one (or none of its type's).
look_path(const d[], path[], len)
{
	new t, name[SF_NAME];
	path[0] = 0;
	if (d[ST_DES_LOOK] < 1 || !st_vmodel_look(d[ST_DES_LOOK], t, name, charsmax(name), path, len) || t != St_ChassisType(d[ST_DES_CHASSIS]))
	{
		path[0] = 0;
	}
}

/// The numbers of a file's line; a line from before the defence part and the armour type has eight.
bool:design_from_text(const text[], d[ST_DES_CELLS])
{
	new rest[120], word[12], left[120];
	copy(rest, charsmax(rest), text);
	for (new i = 0; i < ST_DES_LOOK; i++)
	{
		trim(rest);
		if (!rest[0])
		{
			return i >= ST_DES_DEFENCE;
		}
		copy(left, charsmax(left), rest);
		strtok(left, word, charsmax(word), rest, charsmax(rest), ' ', 1);
		d[i] = str_to_num(word);
	}
	return true;
}

/// The library's entries: 1 .. ST_STOCKS the stock designs, then ST_STOCKS + 1 .. the side's saved ones. false: no such entry.
bool:lib_get(side, idx, d[ST_DES_CELLS], name[], len)
{
	if (idx >= 1 && idx <= ST_STOCKS)
	{
		St_StockDesign(idx, d);
		copy(name, len, g_stock_name[idx]);
		return true;
	}
	new n = idx - ST_STOCKS - 1;
	if (!St_IsSide(side) || n < 0 || n >= g_lib_n[side])
	{
		return false;
	}
	St_DesignCopy(d, g_lib_d[side][n]);
	copy(name, len, g_lib_name[side][n]);
	return true;
}

lib_count(side)
{
	return ST_STOCKS + ((St_IsSide(side)) ? g_lib_n[side] : 0);
}

/// A library entry by name (a stock key "tank", a stock or saved design's name); 0 none.
lib_find(side, const what[])
{
	for (new i = 1; i <= ST_STOCKS; i++)
	{
		if (equali(what, g_stock_key[i]) || equali(what, g_stock_name[i]))
		{
			return i;
		}
	}
	if (St_IsSide(side))
	{
		for (new i = 0; i < g_lib_n[side]; i++)
		{
			if (equali(what, g_lib_name[side][i]))
			{
				return ST_STOCKS + 1 + i;
			}
		}
	}
	return 0;
}

/// Whether a design is in the side's library (a stock one or a saved one).
bool:in_library(side, const d[])
{
	if (St_StockOf(d))
	{
		return true;
	}
	if (St_IsSide(side))
	{
		for (new i = 0; i < g_lib_n[side]; i++)
		{
			if (St_DesignSame(d, g_lib_d[side][i]))
			{
				return true;
			}
		}
	}
	return false;
}

/// The library entry that is this design and wears its look, 0 none.
lib_exact(side, const d[])
{
	new have[ST_DES_CELLS], name[SF_NAME];
	for (new i = lib_count(side); i >= 1; i--)   // the saved ones first
	{
		if (lib_get(side, i, have, name, charsmax(name)) && St_DesignSame(d, have) && d[ST_DES_LOOK] == have[ST_DES_LOOK])
		{
			return i;
		}
	}
	return 0;
}

/// What a design is called: its name in the library (another look of it too), else "Custom <chassis>".
design_name(side, const d[], name[], len)
{
	new i = lib_exact(side, d), have[ST_DES_CELLS];
	if (i)
	{
		lib_get(side, i, have, name, len);
		return;
	}
	for (i = 1; i <= lib_count(side); i++)
	{
		if (lib_get(side, i, have, name, len) && St_DesignSame(d, have))
		{
			return;
		}
	}
	formatex(name, len, "Custom %s", g_ch_name[clamp(d[ST_DES_CHASSIS], 0, ST_CHASSIS)]);
}

/// A name a player typed, made safe: letters, digits, space, - _ . ' only, at most SF_NAME - 1.
clean_name(const raw[], out[], len)
{
	new j = 0;
	for (new i = 0; raw[i] && j < len; i++)
	{
		new c = raw[i];
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_' || c == '.' || c == 39)   // 39: an apostrophe
		{
			out[j++] = c;
		}
	}
	out[j] = 0;
	trim(out);
}

/* ---- the rules, with the game's numbers --------------------------------------------------------------------------------- */

/// The stock key of a chassis (ST_CH_*), the cvars' suffix: st_veh_cost_tank, st_veh_max_artillery.
St_ChassisKey(c, out[], len)
{
	switch (c)
	{
		case ST_CH_BUGGY: copy(out, len, "buggy");
		case ST_CH_APC: copy(out, len, "apc");
		case ST_CH_LIGHT: copy(out, len, "light");
		case ST_CH_MEDIUM: copy(out, len, "tank");
		case ST_CH_HEAVY: copy(out, len, "heavy");
		case ST_CH_ARTILLERY: copy(out, len, "artillery");
		case ST_CH_WALKER: copy(out, len, "walker");
		case ST_CH_TRANSPORT: copy(out, len, "transport");
		case ST_CH_GUNSHIP: copy(out, len, "gunship");
		case ST_CH_VTOL: copy(out, len, "vtol");
		default: copy(out, len, "none");
	}
}

/// Whether the map offers a chassis to a side: its st_veh_allow1 .. 4 when that is not empty, else st_veh_allow.
bool:chassis_offered(side, c)
{
	if (!tech_offered(side, St_ChassisNeeds(c)) || (c == ST_CH_VTOL && cvar_exists("st_vtol") && !get_cvar_num("st_vtol")))
	{
		return false;
	}
	new list[96];
	if (St_IsSide(side))
	{
		get_pcvar_string(side == 1 ? g_cv_allow1 : side == 2 ? g_cv_allow2 : side == 3 ? g_cv_allow3 : g_cv_allow4, list, charsmax(list));
		trim(list);
	}
	else
	{
		list[0] = 0;
	}
	if (!list[0])
	{
		get_pcvar_string(g_cv_allow, list, charsmax(list));
	}
	return St_VehListAllows(list, c);
}

/// A design's price with the map's multipliers: st_veh_cost_scale, and its chassis's st_veh_cost_<key>.
design_cost(const d[])
{
	new cost = St_DesignCost(d);
	new c = d[ST_DES_CHASSIS];
	new Float:k = get_pcvar_float(g_cv_cscale);
	if (c >= 1 && c <= ST_CHASSIS)
	{
		k *= get_pcvar_float(g_cv_ccost[c]);
	}
	if (k == 1.0)
	{
		return cost;
	}
	return max(floatround(float(cost) * k), 1);
}

design_check(side, const d[])
{
	new ch = d[ST_DES_CHASSIS];
	if (ch >= 1 && ch <= ST_CHASSIS && !chassis_offered(side, ch))
	{
		return (St_StockOf(d) != 0) ? ST_DCHK_CHASSIS : ST_DCHK_MAP;   // a stock design is hidden; a saved one stays in the library, unavailable
	}
	new mask = (St_IsSide(side)) ? st_research_mask(side) : 0;
	return St_DesignCheck(d, mask, get_pcvar_num(g_cv_custom) != 0, St_StockOf(d) != 0);
}

/// The side's tier of players (tsm_scale_players: how many of its counts the players on the two sides reach).
player_tier()
{
	if (!g_cv_tiers)
	{
		return 0;
	}
	new list[96];
	get_pcvar_string(g_cv_tiers, list, charsmax(list));
	new players = 0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_connected(p) && St_IsSide(st_side(p)))
		{
			players++;
		}
	}
	new tier = 0, word[12], left[96];
	for (;;)
	{
		trim(list);
		if (!list[0])
		{
			break;
		}
		copy(left, charsmax(left), list);
		strtok(left, word, charsmax(word), list, charsmax(list), ',', 1);
		replace_all(word, charsmax(word), " ", "");
		new n = str_to_num(word);
		if (n > 0 && players >= n)
		{
			tier++;
		}
	}
	return tier;
}

/// What a side has of a chassis (standing, the factories' and in the queues), its tanks in all, and every vehicle (not the truck).
side_counts(side, c, &count, &tanks, &total)
{
	count = 0;
	tanks = 0;
	total = 0;
	new list[ST_VEH_MAX];
	new n = st_vehicle_list(side, list, ST_VEH_MAX);
	for (new i = 0; i < n; i++)
	{
		if (pev_valid(list[i]) && pev(list[i], pev_iuser1) != ST_VEH_TRUCK && pev(list[i], pev_iuser1) != ST_VEH_SUPPLY)
		{
			total++;
		}
	}
	for (new b = 0; b < SF_BUILT; b++)
	{
		if (!g_bv_ent[b] || g_bv_dead[b] || g_bv_side[b] != side)
		{
			continue;
		}
		new bc = g_bv_d[b][ST_DES_CHASSIS];
		if (bc == c)
		{
			count++;
		}
		if (St_ChassisTank(bc))
		{
			tanks++;
		}
	}
	for (new o = 0; o < SF_ORD; o++)
	{
		if (!g_ord_used[o] || g_ord_side[o] != side || g_ord_truck[o])
		{
			continue;
		}
		total++;
		if (g_ord_d[o][ST_DES_CHASSIS] == c)
		{
			count++;
		}
		if (St_ChassisTank(g_ord_d[o][ST_DES_CHASSIS]))
		{
			tanks++;
		}
	}
}

bool:cap_ok(side, c)
{
	new count, tanks, total;
	side_counts(side, c, count, tanks, total);
	new own = (c >= 1 && c <= ST_CHASSIS) ? get_pcvar_num(g_cv_ccap[c]) : 0;
	return St_VehCapOk(c, count, tanks, total, St_VehOverallCap(get_pcvar_num(g_cv_max), get_pcvar_num(g_cv_scale), player_tier()), own,
		get_pcvar_num(g_cv_tankcap));
}

/// A side's finished buildings of a kind (ST_BLD_*), their entities into out. How many.
side_buildings(side, kind, out[], most)
{
	new n = 0, top = st_building_max();
	for (new b = 1; b <= top && n < most; b++)
	{
		new bside, ent, bkind, bool:alive, bool:ready;
		if (!st_building_info(b, bside, ent, bkind, alive, ready))
		{
			continue;
		}
		if (bside == side && bkind == kind && alive && ready && ent > 0 && pev_valid(ent))
		{
			out[n++] = ent;
		}
	}
	return n;
}

/// The point a building's pad lies at (dist in front of it, on the floor), and its yaw.
pad_point(ent, dist, Float:out[3], &Float:yaw)
{
	new Float:org[3], Float:ang[3];
	pev(ent, pev_origin, org);
	pev(ent, pev_angles, ang);
	yaw = ang[1];
	new Float:at[3];
	at[0] = org[0] + floatcos(yaw, degrees) * float(dist);
	at[1] = org[1] + floatsin(yaw, degrees) * float(dist);
	at[2] = org[2] + 32.0;
	floor_under(at, out);
}

floor_under(const Float:at[3], Float:out[3])
{
	new Float:to[3];
	to = at;
	to[2] -= 512.0;
	engfunc(EngFunc_TraceLine, at, to, IGNORE_MONSTERS, 0, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	if (frac < 1.0)
	{
		get_tr2(0, TR_vecEndPos, out);
		out[2] += 4.0;
	}
	else
	{
		out = at;
	}
}

Float:dist2d(const Float:a[3], const Float:b[3])
{
	new Float:dx = a[0] - b[0], Float:dy = a[1] - b[1];
	return floatsqroot(dx * dx + dy * dy);
}

orders_at(fac)
{
	new n = 0;
	for (new o = 0; o < SF_ORD; o++)
	{
		if (g_ord_used[o] && g_ord_fac[o] == fac)
		{
			n++;
		}
	}
	return n;
}

/// The supplies a design costs (0 while st_supply is off).
sup_price(const d[])
{
	return g_have_supply ? st_supply_price(St_ChassisType(d[ST_DES_CHASSIS])) : 0;
}

/// An order's supplies back to the factory that took them (one that fell: home).
sup_back(o)
{
	if (g_ord_sup[o] > 0 && g_have_supply)
	{
		st_supply_give(g_ord_side[o], g_ord_fac[o], g_ord_sup[o]);
	}
	g_ord_sup[o] = 0;
}

/// The side's factory with room in its queue and the least in it, one with `need` supplies before one without; 0 none.
pick_factory(side, need = 0, kind = ST_BLD_FACTORY)
{
	new facs[16];
	new n = side_buildings(side, kind, facs, sizeof facs);
	new best = 0, bestn = 0;
	for (new i = 0; i < n; i++)
	{
		new q = orders_at(facs[i]);
		if (!St_QueueRoom(q, get_pcvar_num(g_cv_queue)))
		{
			continue;
		}
		if (need > 0 && st_supply_check(side, facs[i]) < need)
		{
			q += 100;   // short of supplies: only when none has them
		}
		if (!best || q < bestn)
		{
			best = facs[i];
			bestn = q;
		}
	}
	return best;
}

bool:has_factory(side, kind = ST_BLD_FACTORY)
{
	new facs[2];
	return side_buildings(side, kind, facs, 1) > 0;
}

/// The building a design is made at: the Helipad for what flies, else the Vehicle Factory.
design_kind(const d[])
{
	return St_TypeFlies(St_ChassisType(d[ST_DES_CHASSIS])) ? ST_BLD_HELIPAD : ST_BLD_FACTORY;
}

/* ---- ordering ------------------------------------------------------------------------------------------------------------ */

/// Why the factory will not take this design for the side now (ST_FAC_*).
order_why(side, const d[], &fac)
{
	fac = 0;
	new kind = design_kind(d);
	if (!has_factory(side, kind))
	{
		return kind == ST_BLD_HELIPAD ? ST_FAC_NOHELIPAD : ST_FAC_NOFACTORY;
	}
	if (design_check(side, d) != ST_DCHK_OK)
	{
		return ST_FAC_DESIGN;
	}
	if (!cap_ok(side, d[ST_DES_CHASSIS]))
	{
		return ST_FAC_CAP;
	}
	new need = sup_price(d);
	fac = pick_factory(side, need, kind);
	if (!fac)
	{
		return ST_FAC_QUEUE;
	}
	if (need > 0 && st_supply_check(side, fac) < need)
	{
		return ST_FAC_SUPPLY;
	}
	return ST_FAC_OK;
}

fac_reason(why, out[], len)
{
	switch (why)
	{
		case ST_FAC_NOFACTORY: copy(out, len, "Your side has no finished Vehicle Factory.");
		case ST_FAC_NOHELIPAD: copy(out, len, "It needs a Helipad: your side has none finished.");
		case ST_FAC_QUEUE: copy(out, len, "Every factory's queue is full.");
		case ST_FAC_CAP: copy(out, len, "Your side has as many of those as it may (8.1).");
		case ST_FAC_DESIGN: copy(out, len, "That design cannot be built.");
		case ST_FAC_CREDITS: copy(out, len, "Not enough credits: the respawn reserve is kept.");
		case ST_FAC_SUPPLY: copy(out, len, "Not enough supplies at the factory: a truck must bring them.");
		case ST_FAC_COMMANDER: copy(out, len, "Only the commander buys vehicles: request one (.request).");
		default: out[0] = 0;
	}
}

/// 1 when a player who is not the commander may order for himself now (st_factory_who 0).
bool:open_buy_allowed(id)
{
	return get_pcvar_num(g_cv_who) == 0 && St_IsSide(st_side(id));
}

/// How far a player stands from the walls of a finished building of his side of one kind (the nearest): -1 when the side has none.
Float:building_gap(id, kind)
{
	new facs[16];
	new n = side_buildings(st_side(id), kind, facs, sizeof facs);
	new Float:o[3], Float:mn[3], Float:mx[3], Float:best = -1.0;
	pev(id, pev_origin, o);
	for (new i = 0; i < n; i++)
	{
		pev(facs[i], pev_absmin, mn);
		pev(facs[i], pev_absmax, mx);
		new Float:d2 = 0.0;
		for (new k = 0; k < 3; k++)
		{
			new Float:e = (o[k] < mn[k]) ? mn[k] - o[k] : ((o[k] > mx[k]) ? o[k] - mx[k] : 0.0);
			d2 += e * e;
		}
		new Float:dd = floatsqroot(d2);
		if (best < 0.0 || dd < best)
		{
			best = dd;
		}
	}
	return best;
}

/// Vehicles a player has by open buying: his orders in a queue and the vehicles of his that stand.
open_count(id)
{
	new n = 0;
	for (new o = 0; o < SF_ORD; o++)
	{
		if (g_ord_used[o] && g_ord_by[o] == id)
		{
			n++;
		}
	}
	for (new b = 0; b < SF_BUILT; b++)
	{
		if (g_bv_ent[b] && !g_bv_dead[b] && g_bv_by[b] == id && pev_valid(g_bv_ent[b]))
		{
			n++;
		}
	}
	return n;
}

/// Why an open purchase is refused to a player now (ST_OPEN_*), 0 none: not at the factory, too many of his own, too soon after the last.
/// A refit makes no new vehicle (no per-player count) and may be made at a Repair Depot, whose pad takes refits too.
open_why(id, bool:refit, kind = ST_BLD_FACTORY)
{
	new Float:gap = building_gap(id, kind);
	if (refit)
	{
		new Float:dg = building_gap(id, ST_BLD_DEPOT);
		if (dg >= 0.0 && (gap < 0.0 || dg < gap))
		{
			gap = dg;
		}
		new Float:pg = building_gap(id, ST_BLD_HELIPAD);
		if (pg >= 0.0 && (gap < 0.0 || pg < gap))
		{
			gap = pg;
		}
	}
	new Float:wait = g_last_buy[id] + get_pcvar_float(g_cv_cool) - get_gametime();
	if (g_last_buy[id] <= 0.0)
	{
		wait = 0.0;
	}
	return St_OpenBuyWhy(gap < 0.0 ? -1 : floatround(gap), get_pcvar_num(g_cv_reach), refit ? 0 : open_count(id), get_pcvar_num(g_cv_per), floatround(wait, floatround_ceil));
}

open_reason(why, id, out[], len)
{
	switch (why)
	{
		case ST_OPEN_FAR: formatex(out, len, "Stand at your side's Vehicle Factory, or its Helipad for what flies (within %d units), to order.", get_pcvar_num(g_cv_reach));
		case ST_OPEN_MANY: formatex(out, len, "You have %d vehicle%s ordered or standing already: that is all one player may have.", open_count(id), open_count(id) == 1 ? "" : "s");
		case ST_OPEN_SOON: formatex(out, len, "Wait %d more seconds before you order again.", floatround(g_last_buy[id] + get_pcvar_float(g_cv_cool) - get_gametime(), floatround_ceil));
		default: out[0] = 0;
	}
}

/// Pays an open order from the side's pool: in play, never below st_respawn_reserve, no commander needed (the core's st_pool_spend is the commander's alone).
bool:pool_pay_open(side, cost)
{
	if (st_phase() != ST_PHASE_PLAY)
	{
		return false;
	}
	if (!St_CanSpend(st_pool_get(side), cost, true, st_reserve_now()))
	{
		return false;
	}
	st_pool_add(side, -cost);
	return true;
}

/// The commander cancels a queued order of his side (not the command truck's): its whole price back to the pool while it waits, half once its
/// factory has begun it. 1 when it was cancelled. o -1: the newest order that has not begun, else the newest.
cancel_order(id, o)
{
	new side = st_side(id);
	if (!st_is_commander(id))
	{
		deny(id, "Commander only", "Only the commander cancels an order.");
		return 0;
	}
	if (o < 0)
	{
		for (new i = 0; i < SF_ORD; i++)
		{
			if (!g_ord_used[i] || g_ord_side[i] != side || g_ord_truck[i])
			{
				continue;
			}
			new bool:better = o < 0;
			if (!better)
			{
				new bool:iw = g_ord_start[i] <= 0.0, bool:ow = g_ord_start[o] <= 0.0;
				better = (iw && !ow) || (iw == ow && g_ord_seq[i] > g_ord_seq[o]);
			}
			if (better)
			{
				o = i;
			}
		}
	}
	if (o < 0 || o >= SF_ORD || !g_ord_used[o] || g_ord_side[o] != side || g_ord_truck[o])
	{
		deny(id, "No order", "No vehicle order of your side's can be cancelled.");
		return 0;
	}
	new back = (g_ord_start[o] > 0.0) ? g_ord_cost[o] / 2 : g_ord_cost[o];
	new by = g_ord_by[o] ? g_ord_by[o] : g_ord_for[o];
	g_ord_used[o] = false;
	sup_back(o);
	st_pool_add(side, back);
	if (by && is_user_connected(by))
	{
		g_last_buy[by] = 0.0;
		new who[32];
		get_user_name(by, who, charsmax(who));
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_WARN, side, "Order cancelled", "", "The commander cancelled the %s ordered for %s: %d credits are back in the pool.", g_ord_name[o], who, back);
	}
	else
	{
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_WARN, side, "Order cancelled", "", "The commander cancelled the %s: %d credits are back in the pool.", g_ord_name[o], back);
	}
	return 1;
}

/// Queues a design: paid now by the commander (id) through st_pool_spend. requester: the player it answers (0: the commander's own).
/// 1 when it is in a queue.
order_design(id, const d[], const name[], requester)
{
	new side = st_side(id);
	new bool:open = !st_is_commander(id);
	if (open && !open_buy_allowed(id))
	{
		deny(id, "Commander only", "Only the commander buys vehicles: request one with .request <design>.");
		return 0;
	}
	if (open && St_OpenNeedsApproval(!in_library(side, d), false, get_pcvar_num(g_cv_cust_ok), 1))
	{
		deny(id, "Commander only", "A custom design needs the commander's approval: request it.");
		return 0;
	}
	if (open)
	{
		requester = id;   // an open order is held for the one who made it
	}
	if (!in_play())
	{
		deny(id, "Not now", "Vehicles are bought while the match is in play.");
		return 0;
	}
	new fac;
	new why = order_why(side, d, fac);
	if (why == ST_FAC_DESIGN)
	{
		deny(id, "Cannot build", "%s cannot be built: %s.", name, g_dchk[design_check(side, d)]);
		return 0;
	}
	if (why != ST_FAC_OK)
	{
		new text[96];
		fac_reason(why, text, charsmax(text));
		if (why == ST_FAC_SUPPLY)
		{
			formatex(text, charsmax(text), "The %s needs %d supplies here, %d in stock.", name, sup_price(d), st_supply_check(side, fac));
		}
		deny(id, "Factory", "%s", text);
		return 0;
	}
	if (open)
	{
		new why2 = open_why(id, false, design_kind(d));
		if (why2)
		{
			new text[96];
			open_reason(why2, id, text, charsmax(text));
			deny(id, "Factory", "%s", text);
			return 0;
		}
	}
	new cost = design_cost(d);
	// the commander spends through the core (st_pool_spend); an open order spends the same pool on the same terms (in play, never below
	// st_respawn_reserve) but needs no commander in the chair: the core refuses everyone while it is empty
	new bool:paid = open ? pool_pay_open(side, cost) : (st_pool_spend(id, cost) != 0);
	if (!paid)
	{
		deny(id, "", "Not enough credits for the %s: it costs %d, and it is %d short.", name, cost, st_credits_short(side, cost));
		return 0;
	}
	new o = queue_add(side, fac, d, name, requester, cost, St_DesignBuildSecs(d, get_pcvar_num(g_cv_slot)), false);
	if (o < 0)
	{
		st_pool_add(side, cost);
		deny(id, "Queue full", "Every queue is full.");
		return 0;
	}
	g_ord_sup[o] = sup_price(d);
	if (g_ord_sup[o] > 0)
	{
		st_supply_take(side, fac, g_ord_sup[o]);
	}
	if (open)
	{
		g_ord_by[o] = id;
		g_last_buy[id] = get_gametime();
		new buyer[32];
		get_user_name(id, buyer, charsmax(buyer));
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Vehicle ordered", "", "%s ordered a %s (%d credits, %d s).", buyer, name, cost, g_ord_secs[o]);
		return 1;
	}
	new who[32];
	if (requester)
	{
		get_user_name(requester, who, charsmax(who));
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Vehicle ordered", "", "The commander ordered a %s for %s (%d credits, %d s).", name, who, cost, g_ord_secs[o]);
	}
	else
	{
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Vehicle ordered", "", "The commander ordered a %s (%d credits, %d s).", name, cost, g_ord_secs[o]);
	}
	return 1;
}

queue_add(side, fac, const d[], const name[], requester, cost, secs, bool:truck)
{
	for (new o = 0; o < SF_ORD; o++)
	{
		if (g_ord_used[o])
		{
			continue;
		}
		g_ord_used[o] = true;
		g_ord_side[o] = side;
		g_ord_fac[o] = fac;
		St_DesignCopy(g_ord_d[o], d);
		copy(g_ord_name[o], SF_NAME - 1, name);
		g_ord_for[o] = requester;
		g_ord_by[o] = 0;
		g_ord_cost[o] = cost;
		g_ord_start[o] = 0.0;
		g_ord_secs[o] = secs;
		g_ord_seq[o] = ++g_seq;
		g_ord_truck[o] = truck;
		g_ord_sup[o] = 0;
		return o;
	}
	return -1;
}

/// The order a factory works on now (its oldest), -1 none.
queue_head(fac)
{
	new best = -1;
	for (new o = 0; o < SF_ORD; o++)
	{
		if (g_ord_used[o] && g_ord_fac[o] == fac && (best < 0 || g_ord_seq[o] < g_ord_seq[best]))
		{
			best = o;
		}
	}
	return best;
}

/// The queues' tick: a lost factory hands its orders on (or refunds them); a finished order rolls out.
queue_tick()
{
	new Float:now = get_gametime();
	for (new o = 0; o < SF_ORD; o++)
	{
		if (!g_ord_used[o])
		{
			continue;
		}
		new fac = g_ord_fac[o];
		new kind = design_kind(g_ord_d[o]);   // a truck order's design is empty: the factory's
		if (!factory_stands(g_ord_side[o], fac, kind))
		{
			new other = pick_factory(g_ord_side[o], 0, kind);
			if (other)
			{
				g_ord_fac[o] = other;
				g_ord_start[o] = 0.0;
			}
			else
			{
				sup_back(o);
				st_pool_add(g_ord_side[o], g_ord_cost[o]);
				st_notify(ST_TO_SIDE(g_ord_side[o]), ST_NK_CREDITS, ST_NL_WARN, g_ord_side[o], "Order lost", "", "The %s fell: the %s's %d credits are back in the pool.", kind == ST_BLD_HELIPAD ? "Helipad" : "factory", g_ord_name[o], g_ord_cost[o]);
				g_ord_used[o] = false;
			}
		}
	}
	for (new o = 0; o < SF_ORD; o++)
	{
		if (!g_ord_used[o] || queue_head(g_ord_fac[o]) != o)
		{
			continue;
		}
		if (g_ord_start[o] <= 0.0)
		{
			g_ord_start[o] = now;
			continue;
		}
		if (now < g_ord_start[o] + float(g_ord_secs[o]))
		{
			continue;
		}
		roll_out(o);
	}
}

bool:factory_stands(side, fac, kind)
{
	new facs[16];
	new n = side_buildings(side, kind, facs, sizeof facs);
	for (new i = 0; i < n; i++)
	{
		if (facs[i] == fac)
		{
			return true;
		}
	}
	return false;
}

/// How far a vehicle could go from a place in a direction before the world stops it (up to 800).
pad_free(const Float:at[3], Float:yaw)
{
	new Float:a[3], Float:b[3], Float:frac;
	a = at;
	a[2] += 80.0;
	b = a;
	b[0] += floatcos(yaw, degrees) * 800.0;
	b[1] += floatsin(yaw, degrees) * 800.0;
	engfunc(EngFunc_TraceHull, a, b, IGNORE_MONSTERS, HULL_LARGE, 0, 0);
	get_tr2(0, TR_flFraction, frac);
	return get_tr2(0, TR_StartSolid) ? 0 : floatround(frac * 800.0);
}

/// A clear place on a factory's pad: the pad's point, or along it to either side while a vehicle stands there (8.2: pushed off). Where a wall is
/// right ahead the vehicle stands along the pad: with its nose in the wall and the factory behind it it would never get away.
pad_spot(fac, Float:out[3], &Float:yaw)
{
	new Float:pad[3];
	pad_point(fac, ST_FACTORY_PAD, pad, yaw);
	new list[ST_VEH_MAX];
	new n = st_vehicle_list(0, list, ST_VEH_MAX, true);
	new const Float:steps[5] = { 0.0, 260.0, -260.0, 520.0, -520.0 };
	new Float:face = yaw, bool:have = false;
	for (new k = 0; k < sizeof steps; k++)
	{
		new Float:at[3];
		at[0] = pad[0] + floatcos(face + 90.0, degrees) * steps[k];
		at[1] = pad[1] + floatsin(face + 90.0, degrees) * steps[k];
		at[2] = pad[2] + 32.0;
		new Float:spot[3];
		floor_under(at, spot);
		new bool:clear = true, turn = St_PadTurn(pad_free(spot, face), pad_free(spot, face + 90.0), pad_free(spot, face - 90.0));
		if (turn && have)
		{
			continue;
		}
		for (new i = 0; i < n && clear; i++)
		{
			new Float:o[3];
			pev(list[i], pev_origin, o);
			if (dist2d(o, spot) < (turn ? 340.0 : 220.0))
			{
				clear = false;
			}
		}
		if (clear)
		{
			out = spot;
			yaw = face + float(turn);
			if (!turn)
			{
				return;
			}
			have = true;   // a place with nothing ahead is better, if there is one
		}
	}
	if (!have)
	{
		out = pad;
	}
}

/// The weapon mp.dll puts in a slot (0 none): -1 where the slot is not the design's, a light or medium tank's pintle MG.
mount_of(const d[], slot)
{
	if (!St_ChassisSlot(d[ST_DES_CHASSIS], slot))
	{
		return (slot == 3 && St_ChassisTank(d[ST_DES_CHASSIS])) ? -1 : 0;
	}
	return d[ST_DES_W1 + slot - 1];
}

/// A new vehicle's look, when its design has one.
wear_look(ent, const d[])
{
	if (d[ST_DES_LOOK] > 0)
	{
		st_vmodel_put(ent, d[ST_DES_LOOK]);
	}
}

/// The design's string for st_vehicle_spawn (st_vehicles' keys: hull, plates, power, weight, maxweight, top, mounts, plating, decoys, design).
design_keys(const d[], const name[], out[], len)
{
	new c = d[ST_DES_CHASSIS];
	new tag[SF_NAME];
	copy(tag, charsmax(tag), name);
	replace_all(tag, charsmax(tag), " ", "_");
	// the engine's heat out, stall chance and throttle heat (8.9.2, 8.9.5): heatout in heat a second, stall in percent, throttle a factor
	formatex(out, len, "hull %d plates %d %d %d power %.2f weight %.1f maxweight %.1f top %d heatout %.1f stall %d throttle %d mounts %d %d %d plating %d decoys %d design %s",
		St_ChassisHull(c), d[ST_DES_FRONT], d[ST_DES_SIDE], d[ST_DES_REAR], float(St_EnginePower(d[ST_DES_ENGINE])) / 100.0,
		float(St_DesignWeight(d)) / 2.0, float(St_ChassisMaxWt(c)) / 2.0, St_ChassisTop(c), float(St_DesignHeatOut(d)) / 10.0,
		St_EngineStall(d[ST_DES_ENGINE]), d[ST_DES_ENGINE] == ST_EN_PERFORMANCE ? 2 : 1,
		mount_of(d, 1), mount_of(d, 2), mount_of(d, 3), d[ST_DES_ARMOUR], d[ST_DES_DEFENCE] == ST_DEF_SMOKE ? ST_SMOKE_CHARGES : 0, tag);
}

/// The middle of a Helipad's deck. false while a vehicle stands on it: the new machine waits.
bool:deck_spot(pad, Float:out[3], &Float:yaw)
{
	new Float:ang[3];
	pev(pad, pev_origin, out);
	pev(pad, pev_angles, ang);
	yaw = ang[1];
	out[2] += float(ST_DECK_LIFT);
	new list[ST_VEH_MAX];
	new n = st_vehicle_list(0, list, ST_VEH_MAX, true);
	for (new i = 0; i < n; i++)
	{
		new Float:o[3];
		pev(list[i], pev_origin, o);
		if (dist2d(o, out) < float(ST_PAD_REACH) && floatabs(o[2] - out[2]) < 200.0)
		{
			return false;
		}
	}
	return true;
}

type_name(const d[], out[], len)
{
	switch (St_ChassisType(d[ST_DES_CHASSIS]))
	{
		case ST_FVEH_APC:
		{
			copy(out, len, "apc");
		}
		case ST_FVEH_BUGGY:
		{
			copy(out, len, "buggy");
		}
		case ST_FVEH_ARTY:
		{
			copy(out, len, "arty");
		}
		case ST_FVEH_WALKER:
		{
			copy(out, len, "walker");
		}
		case ST_FVEH_HELI:
		{
			copy(out, len, "heli");
		}
		case ST_FVEH_GUNSHIP:
		{
			copy(out, len, "gunship");
		}
		case ST_FVEH_VTOL:
		{
			copy(out, len, "vtol");
		}
		default:
		{
			copy(out, len, "tank");
		}
	}
}

roll_out(o)
{
	new side = g_ord_side[o], fac = g_ord_fac[o];
	new Float:spot[3], Float:yaw;
	if (design_kind(g_ord_d[o]) == ST_BLD_HELIPAD)
	{
		if (!deck_spot(fac, spot, yaw))
		{
			return;   // the deck is taken: the order stays at the head of the queue
		}
	}
	else
	{
		pad_spot(fac, spot, yaw);
	}
	g_ord_used[o] = false;
	if (g_ord_truck[o])
	{
		if (!st_truck_rebuild(side, spot, yaw))
		{
			st_pool_add(side, g_ord_cost[o]);
			st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_WARN, side, "Truck order failed", "", "The new command truck could not be made: %d credits are back in the pool.", g_ord_cost[o]);
		}
		return;
	}
	new keys[256], type[8];
	design_keys(g_ord_d[o], g_ord_name[o], keys, charsmax(keys));
	type_name(g_ord_d[o], type, charsmax(type));
	new ent = st_vehicle_spawn(type, side, spot, yaw, keys);
	if (!ent)
	{
		sup_back(o);
		st_pool_add(side, g_ord_cost[o]);
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_WARN, side, "Order failed", "", "The %s could not roll out: %d credits are back in the pool.", g_ord_name[o], g_ord_cost[o]);
		return;
	}
	wear_look(ent, g_ord_d[o]);
	new b = built_add(ent, side, g_ord_d[o], g_ord_name[o]);
	if (b >= 0)
	{
		g_bv_by[b] = g_ord_by[o];
	}
	new who = g_ord_for[o];
	if (b >= 0 && who && is_user_connected(who) && st_side(who) == side)
	{
		g_bv_owner[b] = who;
		g_bv_until[b] = get_gametime() + floatmax(get_pcvar_float(g_cv_reserve), 0.0);
		new name[32];
		get_user_name(who, name, charsmax(name));
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NF_GOOD, side, "Vehicle ready", "# vehicles rolled out", "A %s rolled out of the factory for %s: reserved for them for %d seconds.", g_ord_name[o], name, get_pcvar_num(g_cv_reserve));
		st_notify(who, ST_NK_FACTORY, ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Your vehicle", "", "Your %s is on the factory's pad.", g_ord_name[o]);
	}
	else
	{
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NF_GOOD, side, "Vehicle ready", "# vehicles rolled out", "A %s rolled out of the factory.", g_ord_name[o]);
	}
	new ret;
	ExecuteForward(g_fw_built, ret, ent, side, who);
}

built_add(ent, side, const d[], const name[])
{
	for (new b = 0; b < SF_BUILT; b++)
	{
		if (g_bv_ent[b] && pev_valid(g_bv_ent[b]))
		{
			continue;
		}
		g_bv_ent[b] = ent;
		g_bv_side[b] = side;
		St_DesignCopy(g_bv_d[b], d);
		copy(g_bv_name[b], SF_NAME - 1, name);
		g_bv_owner[b] = 0;
		g_bv_by[b] = 0;
		g_bv_until[b] = 0.0;
		g_bv_dead[b] = false;
		g_bv_free[b] = false;
		g_bv_kept[b] = false;
		g_bv_left[b] = 0.0;
		g_bv_refit_end[b] = 0.0;
		return b;
	}
	return -1;
}

built_of(ent)
{
	for (new b = 0; b < SF_BUILT; b++)
	{
		if (ent > 0 && g_bv_ent[b] == ent)
		{
			return b;
		}
	}
	return -1;
}

/* ---- requests ------------------------------------------------------------------------------------------------------------ */

waiting_of(id)
{
	new n = 0;
	for (new r = 0; r < SF_REQ; r++)
	{
		if (g_req_used[r] && g_req_by[r] == id)
		{
			n++;
		}
	}
	return n;
}

/// A player asks the commander for a vehicle (refit 0) or a refit of his vehicle. 1 when it waits.
request_add(id, const d[], const name[], refit)
{
	new side = st_side(id);
	if (!in_play())
	{
		deny(id, "Not now", "Vehicles are requested while the match is in play.");
		return 0;
	}
	// open buying (st_factory_who 0): a library design is ordered at once, by the one who asks, at the factory he stands at; a custom design
	// too with st_factory_custom_approve 0, else it is a request the commander answers (a refit is decided in refit_ask)
	if (!refit && !st_is_commander(id) && open_buy_allowed(id) && !St_OpenNeedsApproval(!in_library(side, d), false, get_pcvar_num(g_cv_cust_ok), 1))
	{
		return order_design(id, d, name, id);
	}
	new check = design_check(side, d);
	new why = St_RequestWhy(st_is_commander(id), refit ? true : has_factory(side, design_kind(d)), waiting_of(id), get_pcvar_num(g_cv_req_max), check);
	if (why == ST_REQ_COMMANDER)
	{
		deny(id, "Request", "You are the commander: order it from .factory.");
		return 0;
	}
	if (why == ST_REQ_NOFACTORY)
	{
		if (design_kind(d) == ST_BLD_HELIPAD)
		{
			deny(id, "No Helipad", "It needs a Helipad: your side has none finished.");
		}
		else
		{
			deny(id, "No factory", "Your side has no finished Vehicle Factory.");
		}
		return 0;
	}
	if (why == ST_REQ_DESIGN)
	{
		deny(id, "Cannot build", "%s cannot be built: %s.", name, g_dchk[check]);
		return 0;
	}
	if (why == ST_REQ_WAITING)
	{
		deny(id, "Request", "You have a request waiting already.");
		return 0;
	}
	for (new r = 0; r < SF_REQ; r++)
	{
		if (g_req_used[r])
		{
			continue;
		}
		g_req_used[r] = true;
		g_req_side[r] = side;
		g_req_by[r] = id;
		St_DesignCopy(g_req_d[r], d);
		copy(g_req_name[r], SF_NAME - 1, name);
		g_req_refit[r] = refit;
		g_req_cost[r] = refit ? refit_price(refit, d) : design_cost(d);
		g_req_at[r] = get_gametime();
		g_req_custom[r] = !in_library(side, d);
		st_notify(id, ST_NK_REQUEST, ST_NF_PERSONAL, 0, "Request sent", "", "Your request for %s%s (%d credits) went to the commander.", refit ? "a refit to " : "a ", name, g_req_cost[r]);
		new cmdr = st_commander(side);
		if (cmdr && is_user_connected(cmdr))
		{
			new who[32];
			get_user_name(id, who, charsmax(who));
			if (st_notify_has(cmdr))
			{
				st_notify(cmdr, ST_NK_REQUEST, ST_NL_WARN | ST_NF_PERSONAL, side, "Vehicle request", "", "%s requests %s%s (%d cr): .approve / .deny, or .requests",
					who, refit ? "a refit to " : "a ", name, g_req_cost[r]);
			}
			else
			{
				set_hudmessage(255, 200, 60, -1.0, 0.22, 0, 0.0, 6.0, 0.2, 0.5, -1);
				show_hudmessage(cmdr, "%s requests %s%s (%d cr)^n.approve / .deny, or .requests", who, refit ? "a refit to " : "a ", name, g_req_cost[r]);
			}
			new menu, keys;
			get_user_menu(cmdr, menu, keys);
			// the request is a row of the window's Vehicles tab (its marker lit by the status) where his game draws the window: the old
			// pop-up menu is for a game without it, never both
			if (!(st_menu_live() && st_menu_has(cmdr)) && (menu <= 0 || menu == g_menu_ask))
			{
				ask_menu(cmdr, r);
			}
		}
		new ret;
		ExecuteForward(g_fw_requested, ret, side, id, g_req_cost[r]);
		return 1;
	}
	deny(id, "Request", "Too many requests wait already.");
	return 0;
}

/// The side's oldest waiting request after skip (-1: from the start); -1 none.
next_request(side, after = -1)
{
	new best = -1;
	new Float:from = (after >= 0 && g_req_used[after]) ? g_req_at[after] : -1.0;
	for (new r = 0; r < SF_REQ; r++)
	{
		if (!g_req_used[r] || g_req_side[r] != side || r == after || g_req_at[r] < from)
		{
			continue;
		}
		if (g_req_at[r] == from && r < after)
		{
			continue;
		}
		if (best < 0 || g_req_at[r] < g_req_at[best])
		{
			best = r;
		}
	}
	return best;
}

/// The commander answers a request (ST_ANSWER_*). 1 when it was answered.
answer(id, r, how)
{
	if (r < 0 || r >= SF_REQ || !g_req_used[r] || !st_is_commander(id) || st_side(id) != g_req_side[r])
	{
		return 0;
	}
	new by = g_req_by[r];
	if (how == ST_ANSWER_DENY)
	{
		g_req_used[r] = false;
		if (is_user_connected(by))
		{
			st_notify(by, ST_NK_REQUEST, ST_NL_WARN | ST_NF_PERSONAL, 0, "Request denied", "", "The commander turned down your request for %s.", g_req_name[r]);
		}
		st_notify(id, ST_NK_REQUEST, ST_NF_PERSONAL, 0, "Request denied", "", "Request denied.");
		return 1;
	}
	if (g_req_refit[r])
	{
		if (!refit_paid(id, g_req_refit[r], g_req_d[r], g_req_name[r]))
		{
			return 0;
		}
		g_req_used[r] = false;
		return 1;
	}
	new d[ST_DES_CELLS], name[SF_NAME];
	St_DesignCopy(d, g_req_d[r]);
	copy(name, charsmax(name), g_req_name[r]);
	new bool:custom = g_req_custom[r];
	if (!order_design(id, d, name, is_user_connected(by) ? by : 0))
	{
		return 0;   // it stays waiting: no credits, no room
	}
	g_req_used[r] = false;
	if (how == ST_ANSWER_SAVE && custom)
	{
		library_add(id, d, name);
	}
	return 1;
}

requests_tick()
{
	new life = get_pcvar_num(g_cv_req_time);
	new Float:now = get_gametime();
	for (new r = 0; r < SF_REQ; r++)
	{
		if (!g_req_used[r])
		{
			continue;
		}
		new by = g_req_by[r];
		new bool:on = is_user_connected(by) != 0;
		if (!St_RequestLives(on, g_req_side[r], on ? st_side(by) : 0, floatround(now - g_req_at[r]), life) ||
			(g_req_refit[r] && !pev_valid(g_req_refit[r])))
		{
			g_req_used[r] = false;
			if (on)
			{
				st_notify(by, ST_NK_REQUEST, ST_NF_PERSONAL, 0, "Request lapsed", "", "Your request for %s lapsed.", g_req_name[r]);
			}
		}
	}
}

/* ---- refits and the depot ----------------------------------------------------------------------------------------------- */

/// The design a vehicle carries now: the factory's record, or its type's stock design; 0 for one that cannot be refitted (the truck).
bool:vehicle_design(ent, d[ST_DES_CELLS], name[], len)
{
	new b = built_of(ent);
	if (b >= 0)
	{
		St_DesignCopy(d, g_bv_d[b]);
		copy(name, len, g_bv_name[b]);
		return true;
	}
	new type = pev(ent, pev_iuser1);
	if (type == ST_VEH_TANK || type == ST_VEH_APC)
	{
		new n = (type == ST_VEH_TANK) ? ST_STOCK_TANK : ST_STOCK_APC;
		St_StockDesign(n, d);
		copy(name, len, g_stock_name[n]);
		return true;
	}
	return false;
}

refit_price(ent, const d[])
{
	new cur[ST_DES_CELLS], name[SF_NAME];
	if (!vehicle_design(ent, cur, name, charsmax(name)))
	{
		return 0;
	}
	return St_RefitPrice(design_cost(d), design_cost(cur));
}

/// A flying one landed and still on a Helipad's deck of its side.
bool:on_deck(ent, side)
{
	new Float:vel[3], Float:org[3];
	pev(ent, pev_velocity, vel);
	if (vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2] > SF_STOPPED * SF_STOPPED)
	{
		return false;
	}
	pev(ent, pev_origin, org);
	new list[16];
	new n = side_buildings(side, ST_BLD_HELIPAD, list, sizeof list);
	for (new i = 0; i < n; i++)
	{
		new Float:at[3];
		pev(list[i], pev_origin, at);
		if (dist2d(at, org) <= float(ST_PAD_REACH) && floatabs(org[2] - at[2]) < 80.0)
		{
			return true;
		}
	}
	return false;
}

bool:flying_ent(ent)
{
	new type = pev(ent, pev_iuser1);
	return type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL;
}

/// Whether a vehicle stands on a pad of its side (a finished depot's or factory's), stopped.
bool:on_pad(ent, side)
{
	if (flying_ent(ent))
	{
		return on_deck(ent, side);
	}
	new Float:speed;
	pev(ent, pev_fuser2, speed);
	if (floatabs(speed) > SF_STOPPED)
	{
		return false;
	}
	new Float:org[3];
	pev(ent, pev_origin, org);
	new list[16];
	for (new pass = 0; pass < 2; pass++)
	{
		new n = side_buildings(side, pass ? ST_BLD_FACTORY : ST_BLD_DEPOT, list, sizeof list);
		for (new i = 0; i < n; i++)
		{
			new Float:pad[3], Float:yaw;
			pad_point(list[i], pass ? ST_FACTORY_PAD : ST_DEPOT_PAD, pad, yaw);
			if (dist2d(pad, org) <= float(ST_PAD_REACH))
			{
				return true;
			}
		}
	}
	return false;
}

/// The vehicle a player refits: the one he sits in, else the one of his side he stands at (within 200 of its box). 0 none.
refit_target(id)
{
	new seat;
	new ent = st_vehicle_seat(id, seat);
	if (ent > 0)
	{
		return ent;
	}
	new Float:me[3];
	pev(id, pev_origin, me);
	new list[ST_VEH_MAX];
	new n = st_vehicle_list(st_side(id), list, ST_VEH_MAX);
	for (new i = 0; i < n; i++)
	{
		new Float:mins[3], Float:maxs[3];
		pev(list[i], pev_absmin, mins);
		pev(list[i], pev_absmax, maxs);
		new Float:dx = floatmax(floatmax(mins[0] - me[0], me[0] - maxs[0]), 0.0);
		new Float:dy = floatmax(floatmax(mins[1] - me[1], me[1] - maxs[1]), 0.0);
		if (dx * dx + dy * dy <= 200.0 * 200.0)
		{
			return list[i];
		}
	}
	return 0;
}

/// A refit of ent to d asked for by id: a dearer one is a request (or the commander's own purchase), a cheaper one starts at once.
bool:refit_ask(id, ent, const d[], const name[])
{
	new side = st_side(id);
	if (!in_play() || !pev_valid(ent) || pev(ent, pev_team) != side || pev(ent, pev_iuser3))
	{
		return false;
	}
	new cur[ST_DES_CELLS], curname[SF_NAME];
	if (!vehicle_design(ent, cur, curname, charsmax(curname)))
	{
		deny(id, "Refit", "That vehicle cannot be refitted.");
		return false;
	}
	if (!St_RefitAllowed(cur, d))
	{
		deny(id, "Refit", "A refit keeps the chassis and changes the design: pick another design of the %s chassis.", g_ch_name[cur[ST_DES_CHASSIS]]);
		return false;
	}
	if (!on_pad(ent, side))
	{
		deny(id, "Refit", "Park the vehicle on a Repair Depot's or a factory's pad, stopped.");
		return false;
	}
	new check = design_check(side, d);
	if (check != ST_DCHK_OK)
	{
		deny(id, "Refit", "%s cannot be fitted: %s.", name, g_dchk[check]);
		return false;
	}
	new b = built_of(ent);
	if (b >= 0 && g_bv_refit_end[b] > 0.0)
	{
		deny(id, "Refit", "It is being refitted already.");
		return false;
	}
	if (St_RefitNeedsApproval(design_cost(d), design_cost(cur)))
	{
		if (st_is_commander(id) || open_refit(id, d))
		{
			return refit_paid(id, ent, d, name) != 0;
		}
		return request_add(id, d, name, ent) != 0;
	}
	new back = St_RefitRefund(design_cost(d), design_cost(cur), floatround(get_pcvar_float(g_cv_refit_refund) * 100.0));
	if (back > 0)
	{
		st_pool_add(side, back);
	}
	refit_start(ent, side, cur, d, name);
	st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Refit", "", "A %s is being refitted to %s (%d credits back to the pool).", curname, name, back);
	return true;
}

/// Whether a player who is not the commander pays this dearer refit himself (st_factory_who 0 and no approval asked for it).
bool:open_refit(id, const d[])
{
	return open_buy_allowed(id) && !St_OpenNeedsApproval(!in_library(st_side(id), d), true, get_pcvar_num(g_cv_cust_ok), get_pcvar_num(g_cv_refit_ok));
}

/// A dearer refit's difference is paid (by the commander, or by a player with st_factory_refit_approve 0) and it starts. 1 when it started.
refit_paid(id, ent, const d[], const name[])
{
	new side = st_side(id);
	new cur[ST_DES_CELLS], curname[SF_NAME];
	if (!pev_valid(ent) || pev(ent, pev_iuser3) || !vehicle_design(ent, cur, curname, charsmax(curname)) || !St_RefitAllowed(cur, d))
	{
		deny(id, "Refit", "That vehicle cannot be refitted now.");
		return 0;
	}
	if (!on_pad(ent, side))
	{
		deny(id, "Refit", "The vehicle has left the pad.");
		return 0;
	}
	new price = St_RefitPrice(design_cost(d), design_cost(cur));
	new bool:open = !st_is_commander(id);
	if (open)
	{
		if (!open_refit(id, d))
		{
			return 0;
		}
		new why = open_why(id, true);
		if (why)
		{
			new text[96];
			open_reason(why, id, text, charsmax(text));
			deny(id, "Refit", "%s", text);
			return 0;
		}
	}
	if (price > 0 && !(open ? pool_pay_open(side, price) : (st_pool_spend(id, price) != 0)))
	{
		deny(id, "", "Not enough credits for the refit: it costs %d, and it is %d short.", price, st_credits_short(side, price));
		return 0;
	}
	refit_start(ent, side, cur, d, name);
	new buyer[32] = "The commander";
	if (open)
	{
		g_last_buy[id] = get_gametime();
		get_user_name(id, buyer, charsmax(buyer));
	}
	st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Refit ordered", "", "%s paid %d for a refit of a %s to %s.", buyer, price, curname, name);
	return 1;
}

refit_start(ent, side, const cur[], const d[], const name[])
{
	new b = built_of(ent);
	if (b < 0)
	{
		new curname[SF_NAME], dd[ST_DES_CELLS];
		vehicle_design(ent, dd, curname, charsmax(curname));
		b = built_add(ent, side, cur, curname);
		if (b < 0)
		{
			return;
		}
	}
	new secs = St_RefitSecs(St_DesignChanges(cur, d), get_pcvar_num(g_cv_refit_time), get_pcvar_num(g_cv_refit_part));
	g_bv_refit_end[b] = get_gametime() + float(secs);
	St_DesignCopy(g_bv_refit_d[b], d);
	copy(g_bv_refit_name[b], SF_NAME - 1, name);
	st_vehicle_deploy(ent, true);   // it holds still while the refit runs
}

/// A refit ends: the vehicle is made again to its new design where it stood, its crew back in their seats.
refit_end(b)
{
	new ent = g_bv_ent[b];
	g_bv_refit_end[b] = 0.0;
	if (!pev_valid(ent) || pev(ent, pev_iuser3))
	{
		return;
	}
	new crew[SF_SLOTS], seats = 0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		crew[p] = 0;
		if (!is_user_connected(p))
		{
			continue;
		}
		new seat;
		if (st_vehicle_seat(p, seat) == ent)
		{
			crew[p] = seat;
			seats++;
		}
	}
	new Float:org[3], Float:ang[3];
	pev(ent, pev_origin, org);
	pev(ent, pev_angles, ang);
	new side = g_bv_side[b];
	new keys[256], type[8];
	design_keys(g_bv_refit_d[b], g_bv_refit_name[b], keys, charsmax(keys));
	type_name(g_bv_refit_d[b], type, charsmax(type));
	st_vehicle_despawn(ent);
	new now = st_vehicle_spawn(type, side, org, ang[1], keys);
	if (!now)
	{
		g_bv_ent[b] = 0;
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_WARN, side, "Refit failed", "", "The refit failed: the vehicle could not be made again.");
		return;
	}
	g_bv_ent[b] = now;
	wear_look(now, g_bv_refit_d[b]);
	St_DesignCopy(g_bv_d[b], g_bv_refit_d[b]);
	copy(g_bv_name[b], SF_NAME - 1, g_bv_refit_name[b]);
	if (seats)
	{
		for (new p = 1; p <= g_maxplayers; p++)
		{
			if (crew[p] && is_user_alive(p))
			{
				st_vehicle_board(p, now, crew[p]);
			}
		}
	}
	st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NF_GOOD, side, "Refit done", "", "The refit is done: a %s stands on the pad.", g_bv_name[b]);
}

/// Each second: the depots repair the side's vehicles on their pads (free, 5.1); a depot's pad and a factory's rearm them (8.9.4: st_veh_rearm
/// percent of a full load a second, stopped on the pad); refits run out.
depot_tick()
{
	new Float:now = get_gametime();
	for (new b = 0; b < SF_BUILT; b++)
	{
		if (g_bv_ent[b] && g_bv_refit_end[b] > 0.0 && now >= g_bv_refit_end[b])
		{
			refit_end(b);
		}
	}
	new Float:share = g_cv_rearm ? get_pcvar_float(g_cv_rearm) / 100.0 : 0.1;
	if (share > 0.0)
	{
		for (new side = 1; side <= St_Sides(); side++)
		{
			new list[ST_VEH_MAX];
			new n = st_vehicle_list(side, list, ST_VEH_MAX);
			for (new i = 0; i < n; i++)
			{
				if (on_pad(list[i], side))
				{
					st_vehicle_rearm(list[i], share);
				}
			}
		}
	}
	new rate = get_pcvar_num(g_cv_depot);
	if (rate <= 0)
	{
		return;
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		new list[ST_VEH_MAX];
		new n = st_vehicle_list(side, list, ST_VEH_MAX);
		for (new i = 0; i < n; i++)
		{
			new Float:hp, Float:most;
			pev(list[i], pev_health, hp);
			pev(list[i], pev_max_health, most);
			if (hp >= most || most <= 0.0 || !flying_ent(list[i]) || !on_deck(list[i], side))
			{
				continue;
			}
			st_vehicle_fix(list[i], float(rate));
			new pilot = pev(list[i], pev_euser1);
			if (pilot > 0 && pilot <= g_maxplayers && is_user_connected(pilot) && !is_user_bot(pilot))
			{
				st_notify_progress(pilot, ST_LIVE_BUILD, ST_NK_FACTORY, ST_NL_INFO, clamp(floatround(1000.0 * (hp + float(rate)) / most), 0, 1000), 1.5,
					"Repairing on the Helipad");
			}
		}
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		new depots[16];
		new nd = side_buildings(side, ST_BLD_DEPOT, depots, sizeof depots);
		if (!nd)
		{
			continue;
		}
		new list[ST_VEH_MAX];
		new n = st_vehicle_list(side, list, ST_VEH_MAX);
		for (new i = 0; i < n; i++)
		{
			new Float:hp, Float:most, Float:org[3];
			pev(list[i], pev_health, hp);
			pev(list[i], pev_max_health, most);
			if (hp >= most)
			{
				continue;
			}
			pev(list[i], pev_origin, org);
			for (new k = 0; k < nd; k++)
			{
				new Float:pad[3], Float:yaw;
				pad_point(depots[k], ST_DEPOT_PAD, pad, yaw);
				if (dist2d(pad, org) <= float(ST_PAD_REACH))
				{
					st_vehicle_fix(list[i], float(rate)); // a walker's too (st_mech)
					break;
				}
			}
		}
	}
	server_exec();
}

/* ---- the tick, the match, the forwards --------------------------------------------------------------------------------- */

new g_ticks;

public task_tick()
{
	if (!active())
	{
		return;
	}
	g_ticks++;
	des_tick();
	for (new b = 0; b < SF_BUILT; b++)
	{
		if (g_bv_ent[b] && !pev_valid(g_bv_ent[b]))
		{
			g_bv_ent[b] = 0;
		}
	}
	if (st_phase() != ST_PHASE_PLAY)
	{
		return;
	}
	queue_tick();
	if (g_ticks % 2 == 0)
	{
		requests_tick();
		depot_tick();
		fleet_tick();
		abandoned_tick();
	}
}

/* ---- the starting vehicles (8.2.1) ------------------------------------------------------------------------------------------ */

/// The stock design a word of st_start_vehicles means, 0 none.
fleet_design(const word[], name[], len)
{
	new const words[][] = { "buggy", "apc", "light", "tank", "arty", "heli", "gunship", "vtol" };
	new const names[][] = { "Buggy", "APC", "Light Tank", "Tank", "Artillery", "Transport Helicopter", "Gunship", "VTOL Gunship" };
	new const stock_n[] = { ST_STOCK_BUGGY, ST_STOCK_APC, ST_STOCK_LIGHT, ST_STOCK_TANK, ST_STOCK_ARTILLERY, ST_STOCK_TRANSPORT, ST_STOCK_GUNSHIP, ST_STOCK_VTOL };
	for (new i = 0; i < sizeof words; i++)
	{
		if (equali(word, words[i]))
		{
			copy(name, len, names[i]);
			return stock_n[i];
		}
	}
	return 0;
}

/// Whether a vehicle may stand at a place: level with its base, open sky above its floor, nothing solid within `round` (its half length), no other vehicle
/// and nobody standing there.
bool:fleet_clear(const Float:at[3], Float:base_z, Float:out[3], Float:round)
{
	floor_under(at, out);
	if (floatabs(out[2] - base_z) > 96.0 || engfunc(EngFunc_PointContents, out) != CONTENTS_EMPTY)
	{
		return false;
	}
	new Float:eye[3], Float:to[3], Float:frac, Float:edge[3];
	eye = out;
	eye[2] += 48.0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_alive(p))
		{
			pev(p, pev_origin, to);
			if (dist2d(to, out) < round + 30.0 && floatabs(to[2] - out[2]) < 200.0)
			{
				return false;
			}
		}
	}
	for (new k = 0; k < 12; k++)
	{
		to[0] = eye[0] + floatcos(float(k) * 30.0, degrees) * round;
		to[1] = eye[1] + floatsin(float(k) * 30.0, degrees) * round;
		to[2] = eye[2];
		engfunc(EngFunc_TraceLine, eye, to, DONT_IGNORE_MONSTERS, 0, 0);
		get_tr2(0, TR_flFraction, frac);
		if (frac < 1.0)
		{
			return false;
		}
		floor_under(to, edge);
		if (floatabs(edge[2] - out[2]) > 40.0)
		{
			return false;       // a ledge, a pit or a steep slope
		}
	}
	new list[ST_VEH_MAX], Float:o[3];
	new n = st_vehicle_list(0, list, ST_VEH_MAX, true);
	for (new i = 0; i < n; i++)
	{
		pev(list[i], pev_origin, o);
		if (dist2d(o, out) < round + 190.0)
		{
			return false;
		}
	}
	return true;
}

/// The design a place of a side's list means: its stock number (0 none) and name.
fleet_word(place, name[], len)
{
	new rest[96], word[16], left[96];
	get_pcvar_string(place < SF_GROUND ? g_cv_fleet : g_cv_air, rest, charsmax(rest));
	trim(rest);
	for (new i = place < SF_GROUND ? 0 : SF_GROUND; rest[0]; i++)
	{
		copy(left, charsmax(left), rest);
		strtok(left, word, charsmax(word), rest, charsmax(rest), ' ', 1);
		if (i == place)
		{
			new n = fleet_design(word, name, len);
			new d[ST_DES_CELLS];
			if (!n || !St_StockDesign(n, d))
			{
				return 0;
			}
			return (St_TypeFlies(St_ChassisType(d[ST_DES_CHASSIS])) != (place >= SF_GROUND)) ? 0 : n;   // each list its own kind
		}
	}
	return 0;
}

/// Puts one of the base's own vehicles in the nearest clear place about the base, facing as its truck did. Its entity, 0 when there is no room.
fleet_put(side, n, const name[])
{
	new d[ST_DES_CELLS], Float:base[3], Float:at[3], Float:spot[3];
	St_StockDesign(n, d);
	new bool:air = St_TypeFlies(St_ChassisType(d[ST_DES_CHASSIS]));
	floor_under(g_fl_home[side], base);
	for (new ring = 0; ring < 6; ring++)
	{
		for (new turn = 0; turn < 16; turn++)
		{
			// ahead first, then to both sides, then farther out
			new Float:a = g_fl_yaw[side] + ((turn & 1) ? -1.0 : 1.0) * float((turn + 1) / 2) * 22.5;
			new Float:far_out = (air ? 700.0 : 480.0) + float(ring) * 200.0;
			at[0] = g_fl_home[side][0] + floatcos(a, degrees) * far_out;
			at[1] = g_fl_home[side][1] + floatsin(a, degrees) * far_out;
			at[2] = base[2] + 128.0;
			if (!fleet_clear(at, base[2], spot, air ? 340.0 : 170.0))
			{
				continue;
			}
			new keys[256], type[8];
			design_keys(d, name, keys, charsmax(keys));
			type_name(d, type, charsmax(type));
			new ent = st_vehicle_spawn(type, side, spot, g_fl_yaw[side], keys);
			if (ent)
			{
				new b = built_add(ent, side, d, name);
				if (b >= 0)
				{
					g_bv_free[b] = true;
				}
			}
			return ent;
		}
	}
	return 0;
}

/// Whether a vehicle stands at its side's base.
bool:at_home(ent, side)
{
	new Float:o[3];
	pev(ent, pev_origin, o);
	return dist2d(o, g_fl_home[side]) < SF_HOME;
}

/// Nobody in it: no player, no soldier at the wheel, at the gun or in a place.
bool:veh_empty(ent)
{
	new Float:pilot[3];
	pev(ent, pev_vuser4, pilot);
	return !pev(ent, pev_iuser2) && pilot[1] <= 0.0 && !pev(ent, pev_playerclass) && st_riders(ent) < 1;
}

/// Play has begun: where the side's base is, and its first vehicles.
public task_fleet(task)
{
	new side = task - SF_FLEET;
	if (st_phase() != ST_PHASE_PLAY || !get_pcvar_num(g_cv_on))
	{
		return;
	}
	new Float:barracks[4], Float:radius;
	if (!st_base_info(side, g_fl_home[side], g_fl_yaw[side], barracks, radius))
	{
		return;
	}
	new truck = st_truck_ent(side);
	if (truck && pev_valid(truck))
	{
		new Float:ang[3];
		pev(truck, pev_origin, g_fl_home[side]);
		pev(truck, pev_angles, ang);
		g_fl_yaw[side] = ang[1];
	}
	new Float:now = get_gametime(), put = 0, name[SF_NAME];
	g_fl_try[side] = 0.0;
	for (new i = 0; i < SF_PLACES; i++)
	{
		g_fl_ent[side][i] = 0;
		g_fl_had[side][i] = false;
		g_fl_seen[side][i] = now;
		new n = i < SF_GROUND ? fleet_word(i, name, charsmax(name)) : 0;
		if (n)
		{
			g_fl_ent[side][i] = fleet_put(side, n, name);
			g_fl_had[side][i] = g_fl_ent[side][i] > 0;
			put += g_fl_had[side][i] ? 1 : 0;
		}
	}
	g_fl_on[side] = true;
	if (put)
	{
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NF_GOOD, side, "Vehicles at the base", "", "%d vehicle%s at the base, free for anybody: walk up and press E.", put, put == 1 ? " stands" : "s stand");
	}
}

/// Every second: the places of the lists whose vehicle is lost or was driven off are filled again, and the light ones at the base are kept for people.
fleet_tick()
{
	new Float:now = get_gametime(), name[SF_NAME];
	for (new side = 1; side <= St_Sides(); side++)
	{
		if (!g_fl_on[side] || !get_pcvar_num(g_cv_on))
		{
			continue;
		}
		// (past the pool by as many as are kept for people: bots with the whole pool in the field leave him one all the same)
		new standing = 0, most = get_pcvar_num(g_cv_pool);
		if (most > 0)
		{
			most += St_KeptForPeople(people_of(side), get_pcvar_num(g_cv_keep), SF_GROUND);
		}
		for (new b = 0; b < SF_BUILT; b++)
		{
			standing += (g_bv_ent[b] && g_bv_side[b] == side && g_bv_free[b] && !g_bv_dead[b] && !St_TypeFlies(St_ChassisType(g_bv_d[b][ST_DES_CHASSIS]))) ? 1 : 0;
		}
		for (new i = 0; i < SF_PLACES; i++)
		{
			new b = built_of(g_fl_ent[side][i]);
			new bool:alive = b >= 0 && !g_bv_dead[b] && pev_valid(g_fl_ent[side][i]) != 0;
			new bool:home = alive && at_home(g_fl_ent[side][i], side);
			if (home)
			{
				g_fl_seen[side][i] = now;
				continue;
			}
			if (now < g_fl_try[side])
			{
				continue;
			}
			new bool:air = i >= SF_GROUND;
			new n = fleet_word(i, name, charsmax(name));
			if (!n || (air && alive))   // one aircraft a place: the next when it is lost
			{
				if (n)
				{
					g_fl_seen[side][i] = now;
				}
				continue;
			}
			new d[ST_DES_CELLS];
			St_StockDesign(n, d);
			new wait = get_pcvar_num(air ? g_cv_air_time : (d[ST_DES_CHASSIS] == ST_CH_BUGGY ? g_cv_back : g_cv_back_heavy));
			if (!St_FleetDue(g_fl_had[side][i], home, floatround(now - g_fl_seen[side][i]), wait, air ? wait : 0, air ? 0 : standing, most)
				|| (air && !chassis_offered(side, d[ST_DES_CHASSIS])) || !cap_ok(side, d[ST_DES_CHASSIS]))
			{
				continue;
			}
			new ent = fleet_put(side, n, name);
			if (!ent)
			{
				g_fl_try[side] = now + 8.0;   // no room now
				continue;
			}
			g_fl_ent[side][i] = ent;
			g_fl_had[side][i] = true;
			g_fl_seen[side][i] = now;
			standing += air ? 0 : 1;
			if (air)
			{
				st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NF_GOOD, side, "Aircraft at the base", "", "A %s stands at the base, free for anybody: walk up and press E.", name);
			}
			else
			{
				st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Vehicle at the base", "# vehicles at the base", "A %s stands at the base again: walk up and press E.", name);
			}
		}
		keep_tick(side);
	}
}

/// How many people play on a side. The umpires of the AI match (st_aitest) pass for people everywhere; nothing is kept for them.
people_of(side)
{
	new n = 0, auth[12];
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_connected(p) && !is_user_bot(p) && st_side(p) == side)
		{
			get_user_authid(p, auth, charsmax(auth));
			n += equal(auth, "ID_BOT") ? 0 : 1;
		}
	}
	return n;
}

/// The empty buggies at the base that no bot may drive off (st_veh_keep), while people play on the side; the aircraft of st_start_air with them.
keep_tick(side)
{
	new people = people_of(side), there = 0;
	new bool:may[SF_BUILT];
	for (new b = 0; b < SF_BUILT; b++)
	{
		if (!g_bv_ent[b] || g_bv_side[b] != side || g_bv_dead[b] || !pev_valid(g_bv_ent[b]))
		{
			continue;
		}
		new bool:air = g_bv_free[b] && St_TypeFlies(St_ChassisType(g_bv_d[b][ST_DES_CHASSIS]));
		may[b] = (air || g_bv_d[b][ST_DES_CHASSIS] == ST_CH_BUGGY) && !g_bv_owner[b] && at_home(g_bv_ent[b], side) && veh_empty(g_bv_ent[b]);
		if (may[b] && air)
		{
			keep_set(b, people > 0 && get_pcvar_num(g_cv_keep) > 0);
			may[b] = false;
			continue;
		}
		there += may[b] ? 1 : 0;
		if (!may[b])
		{
			keep_set(b, false);
		}
	}
	new n = St_KeptForPeople(people, get_pcvar_num(g_cv_keep), there);
	// those kept already stay kept: the wheel does not change hands from one second to the next
	for (new pass = 0; pass < 2; pass++)
	{
		for (new b = 0; b < SF_BUILT; b++)
		{
			if (may[b] && g_bv_kept[b] == (pass == 0))
			{
				keep_set(b, n > 0);
				n--;
				may[b] = false;
			}
		}
	}
}

keep_set(b, bool:on)
{
	if (g_bv_kept[b] == on)
	{
		return;
	}
	g_bv_kept[b] = on;
	server_cmd("h9_veh_driver %d %d", g_bv_ent[b], on ? -2 : 0);
	server_exec();
}

/// Every second: a vehicle left empty away from the base with none of its side near for st_veh_abandon seconds is taken back (8.2).
abandoned_tick()
{
	new limit = get_pcvar_num(g_cv_abandon), Float:now = get_gametime();
	for (new b = 0; b < SF_BUILT; b++)
	{
		new ent = g_bv_ent[b];
		if (!ent || g_bv_dead[b] || !pev_valid(ent))
		{
			continue;
		}
		new side = g_bv_side[b];
		if (limit <= 0 || g_bv_refit_end[b] > 0.0 || !g_fl_on[side] || !veh_empty(ent) || at_home(ent, side) || mate_near(ent, side))
		{
			g_bv_left[b] = 0.0;
			continue;
		}
		if (g_bv_left[b] <= 0.0)
		{
			g_bv_left[b] = now;
		}
		if (!St_VehAbandoned(floatround(now - g_bv_left[b]), limit))
		{
			continue;
		}
		new back = g_bv_free[b] ? 0 : St_RecycleRefund(design_cost(g_bv_d[b]), floatround(get_pcvar_float(g_cv_recycle) * 100.0));
		g_bv_ent[b] = 0;
		st_vehicle_despawn(ent);
		if (back > 0)
		{
			st_pool_add(side, back);
			st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Vehicle recovered", "# vehicles recovered", "An abandoned %s was recovered: %d credits back in the pool.", g_bv_name[b], back);
		}
	}
}

/// Whether anyone of the side, a player or a soldier, is within 2000 units.
bool:mate_near(ent, side)
{
	new Float:o[3], Float:p[3], list[96];
	pev(ent, pev_origin, o);
	new n = st_units_list(side, list, sizeof list);
	for (new i = 0; i < n; i++)
	{
		if (pev_valid(list[i]))
		{
			pev(list[i], pev_origin, p);
			if (dist2d(o, p) < 2000.0)
			{
				return true;
			}
		}
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_user_alive(id) && st_side(id) == side)
		{
			pev(id, pev_origin, p);
			if (dist2d(o, p) < 2000.0)
			{
				return true;
			}
		}
	}
	return false;
}

public st_phase_changed(old, now)
{
	if (now == ST_PHASE_PLAY && old != ST_PHASE_PLAY)
	{
		for (new s = 1; s <= St_Sides(); s++)
		{
			remove_task(SF_FLEET + s);
			set_task(1.0 + float(s) * 0.5, "task_fleet", SF_FLEET + s);
		}
	}
	if (now != ST_PHASE_VOTE && now != ST_PHASE_LOBBY && now != ST_PHASE_OFF)
	{
		return;
	}
	arrayset(g_fl_on, false, sizeof g_fl_on);
	for (new id = 1; id <= g_maxplayers; id++)
	{
		des_shut(id);
	}
	// a new match: the factories' vehicles go, the queues and the requests are emptied (nothing was spent of this match's pool)
	for (new b = 0; b < SF_BUILT; b++)
	{
		if (g_bv_ent[b] && pev_valid(g_bv_ent[b]))
		{
			st_vehicle_despawn(g_bv_ent[b]);
		}
		g_bv_ent[b] = 0;
	}
	for (new o = 0; o < SF_ORD; o++)
	{
		g_ord_used[o] = false;
	}
	for (new r = 0; r < SF_REQ; r++)
	{
		g_req_used[r] = false;
	}
}

public st_vehicle_destroyed(ent, type, side, killer)
{
	new b = built_of(ent);
	if (b >= 0)
	{
		g_bv_dead[b] = true;   // a wreck counts toward no cap
		g_bv_refit_end[b] = 0.0;
	}
}

/// A seat taken in a reserved vehicle by anyone but its requester: he is put out until the reservation lapses (8.2).
public st_vehicle_crew(ent, id, seat, bool:in)
{
	if (!in || !active())
	{
		return;
	}
	new b = built_of(ent);
	if (b < 0 || !g_bv_owner[b])
	{
		return;
	}
	new Float:now = get_gametime();
	if (!St_ReserveAllows(g_bv_owner[b], id, floatround(now * 1000.0), floatround(g_bv_until[b] * 1000.0)))
	{
		if (!is_user_connected(g_bv_owner[b]))
		{
			g_bv_owner[b] = 0;
			return;
		}
		st_vehicle_unboard(id);
		new name[32];
		get_user_name(g_bv_owner[b], name, charsmax(name));
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Reserved", "", "This vehicle is %s's for %.0f more seconds.", name, g_bv_until[b] - now);
	}
	else if (id == g_bv_owner[b])
	{
		g_bv_owner[b] = 0;   // he took it: it is the side's from now
	}
}

public client_disconnected(id)
{
	g_dz_up[id] = false;
	g_wd[id][ST_DES_CHASSIS] = 0;
	g_last_buy[id] = 0.0;
	for (new o = 0; o < SF_ORD; o++)
	{
		if (g_ord_by[o] == id)
		{
			g_ord_by[o] = 0;   // his slot may be another player's next: the order stays the side's
		}
	}
	for (new b = 0; b < SF_BUILT; b++)
	{
		if (g_bv_by[b] == id)
		{
			g_bv_by[b] = 0;
		}
	}
	for (new r = 0; r < SF_REQ; r++)
	{
		if (g_req_used[r] && g_req_by[r] == id)
		{
			g_req_used[r] = false;
		}
	}
}

/* ---- commands ------------------------------------------------------------------------------------------------------------ */

bool:may_use(id)
{
	if (!active())
	{
		return false;
	}
	new side = st_side(id);
	if (!St_IsSide(side))
	{
		deny(id, "No side", "Join a side first.");
		return false;
	}
	return true;
}

public cmd_factory(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (may_use(id))
	{
		// the Strategy window where the game draws it: the commander's Vehicles tab, a player's request list on the Team tab
		new bool:cmdr = st_is_commander(id);
		if (!(st_menu_live() && st_menu_open(id, cmdr ? ST_TAB_VEHICLES : ST_TAB_TEAM, cmdr ? 0 : SF_MENU_REQUEST)))
		{
			main_menu(id);
		}
	}
	return PLUGIN_HANDLED;
}

/// The chat's own: .request <design>, .requests, .approve, .deny, .refit, .designer.
public cmd_say(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	new line[96];
	read_args(line, charsmax(line));
	remove_quotes(line);
	trim(line);
	if (line[0] != '.')
	{
		return PLUGIN_CONTINUE;
	}
	new word[16], rest[80];
	strtok(line, word, charsmax(word), rest, charsmax(rest), ' ', 1);
	if (equali(word, ".request"))
	{
		request_named(id, rest);
	}
	else if (equali(word, ".requests"))
	{
		requests_open(id);
	}
	else if (equali(word, ".approve"))
	{
		answer_oldest(id, ST_ANSWER_APPROVE);
	}
	else if (equali(word, ".deny"))
	{
		answer_oldest(id, ST_ANSWER_DENY);
	}
	else if (equali(word, ".refit"))
	{
		refit_open(id);
	}
	else if (equali(word, ".cancelorder"))
	{
		if (may_use(id))
		{
			cancel_order(id, -1);
		}
	}
	else if (equali(word, ".designer"))
	{
		if (may_use(id))
		{
			designer_open(id, false);
		}
	}
	else
	{
		return PLUGIN_CONTINUE;
	}
	return PLUGIN_HANDLED;
}

public cmd_request(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	new arg[48];
	read_args(arg, charsmax(arg));
	remove_quotes(arg);
	trim(arg);
	request_named(id, arg);
	return PLUGIN_HANDLED;
}

request_named(id, const what[])
{
	if (!may_use(id))
	{
		return;
	}
	if (!what[0])
	{
		// the window's request list (the Team tab's page) where his game draws it; else the old menu
		if (!(st_menu_live() && st_menu_open(id, ST_TAB_TEAM, SF_MENU_REQUEST)))
		{
			lib_open(id, LM_REQUEST, 0);
		}
		return;
	}
	new side = st_side(id);
	new idx = lib_find(side, what);
	if (!idx)
	{
		deny(id, "No such design", "No design called %s: buggy, apc, light, tank, heavy, artillery, walker, or one of your side's library (.request alone lists them).", what);
		return;
	}
	new d[ST_DES_CELLS], name[SF_NAME];
	lib_get(side, idx, d, name, charsmax(name));
	if (st_is_commander(id))
	{
		order_design(id, d, name, 0);
	}
	else
	{
		request_add(id, d, name, 0);
	}
}

public cmd_requests(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	requests_open(id);
	return PLUGIN_HANDLED;
}

requests_open(id)
{
	if (!may_use(id))
	{
		return;
	}
	if (!st_is_commander(id))
	{
		deny(id, "Commander only", "The commander answers the requests.");
		return;
	}
	new r = next_request(st_side(id));
	if (r < 0)
	{
		deny(id, "No request", "No request is waiting.");
		return;
	}
	// the window's Vehicles tab, where the oldest request is answered, where his game draws it; else the old menu
	if (st_menu_live() && st_menu_open(id, ST_TAB_VEHICLES))
	{
		return;
	}
	ask_menu(id, r);
}

public cmd_approve(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	answer_oldest(id, ST_ANSWER_APPROVE);
	return PLUGIN_HANDLED;
}

public cmd_deny(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	answer_oldest(id, ST_ANSWER_DENY);
	return PLUGIN_HANDLED;
}

answer_oldest(id, how)
{
	if (!may_use(id))
	{
		return;
	}
	if (!st_is_commander(id))
	{
		deny(id, "Commander only", "The commander answers the requests.");
		return;
	}
	new r = next_request(st_side(id));
	if (r < 0)
	{
		deny(id, "No request", "No request is waiting.");
		return;
	}
	answer(id, r, how);
}

public cmd_refit(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	refit_open(id);
	return PLUGIN_HANDLED;
}

refit_open(id)
{
	if (!may_use(id))
	{
		return;
	}
	new ent = refit_target(id);
	if (!ent)
	{
		deny(id, "Refit", "Sit in the vehicle, or stand at it, on a Repair Depot's or a factory's pad.");
		return;
	}
	refit_at(id, ent);
}

/// The refit of a vehicle: the designer's window opened on its design, or the old list.
refit_at(id, ent)
{
	g_refit_ent[id] = ent;
	if (!des_open(id, ent))
	{
		lib_open(id, LM_REFIT, 0);
	}
}

public cmd_designer(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (may_use(id))
	{
		designer_open(id, false);
	}
	return PLUGIN_HANDLED;
}

/// st_design_save <name> (the designer's "save", through messagemode): the commander saves the designer's design to the library.
public cmd_design_save(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	new raw[48], name[SF_NAME];
	read_args(raw, charsmax(raw));
	remove_quotes(raw);
	clean_name(raw, name, charsmax(name));
	if (!name[0])
	{
		deny(id, "Design", "A design needs a name (letters, digits, spaces).");
		return PLUGIN_HANDLED;
	}
	library_add(id, g_wd[id], name);
	return PLUGIN_HANDLED;
}

/// The commander saves a design to his side's library (8.9.8). 1 when saved.
library_add(id, const d[], const name[])
{
	new side = st_side(id);
	if (!st_is_commander(id) || (!St_IsSide(side)))
	{
		deny(id, "Commander only", "Only the commander saves designs.");
		return 0;
	}
	new check = design_check(side, d);
	if (check != ST_DCHK_OK && check != ST_DCHK_RESEARCH)
	{
		deny(id, "Design", "It cannot be saved: %s.", g_dchk[check]);
		return 0;
	}
	if (lib_exact(side, d))
	{
		deny(id, "Design", "That design is in the library already.");
		return 0;
	}
	if (lib_find(side, name))
	{
		deny(id, "Design", "A design of that name is in the library already.");
		return 0;
	}
	new most = clamp(get_pcvar_num(g_cv_design_max), 0, SF_LIB);
	if (g_lib_n[side] >= most)
	{
		deny(id, "Library full", "The library is full (%d designs): delete one first.", most);
		return 0;
	}
	new n = g_lib_n[side]++;
	copy(g_lib_name[side][n], SF_NAME - 1, name);
	St_DesignCopy(g_lib_d[side][n], d);
	look_path(d, g_lib_look[side][n], charsmax(g_lib_look[][]));
	g_lib_rev++;
	library_save();
	st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Design saved", "", "The commander saved the design %s to the library (%d credits).", name, design_cost(d));
	return 1;
}

bool:library_delete(id, idx)
{
	new side = st_side(id);
	new n = idx - ST_STOCKS - 1;
	if (!st_is_commander(id) || !St_IsSide(side) || n < 0 || n >= g_lib_n[side])
	{
		deny(id, "Design", "The stock designs cannot be deleted; only the commander deletes the saved ones.");
		return false;
	}
	new name[SF_NAME];
	copy(name, charsmax(name), g_lib_name[side][n]);
	for (new i = n; i < g_lib_n[side] - 1; i++)
	{
		copy(g_lib_name[side][i], SF_NAME - 1, g_lib_name[side][i + 1]);
		St_DesignCopy(g_lib_d[side][i], g_lib_d[side][i + 1]);
		copy(g_lib_look[side][i], charsmax(g_lib_look[][]), g_lib_look[side][i + 1]);
	}
	g_lib_n[side]--;
	g_lib_look[side][g_lib_n[side]][0] = 0;
	g_lib_rev++;
	library_save();
	st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Design deleted", "", "The commander deleted the design %s from the library.", name);
	return true;
}

/* ---- the menus ------------------------------------------------------------------------------------------------------------ */

main_menu(id)
{
	// st-window: fallback -- only after the window refused (cmd_factory's st_menu_open)
	new side = st_side(id);
	new bool:cmdr = st_is_commander(id);
	new text[512], len = 0, keys = (1 << 9);
	new facs[16];
	new nf = side_buildings(side, ST_BLD_FACTORY, facs, sizeof facs);
	len += formatex(text[len], charsmax(text) - len, "\yVehicles -- %d credits, %d factor%s^n^n", st_pool_get(side), nf, nf == 1 ? "y" : "ies");
	for (new i = 0; i < nf; i++)
	{
		new o = queue_head(facs[i]);
		if (o >= 0)
		{
			new left = (g_ord_start[o] > 0.0) ? floatround(g_ord_start[o] + float(g_ord_secs[o]) - get_gametime(), floatround_ceil) : g_ord_secs[o];
			len += formatex(text[len], charsmax(text) - len, "\dFactory %d: %s, %d s (%d queued)^n", i + 1, g_ord_name[o], max(left, 0), orders_at(facs[i]) - 1);
		}
	}
	if (nf)
	{
		len += formatex(text[len], charsmax(text) - len, "^n");
	}
	new waiting = 0;
	for (new r = 0; r < SF_REQ; r++)
	{
		if (g_req_used[r] && g_req_side[r] == side)
		{
			waiting++;
		}
	}
	if (cmdr)
	{
		len += formatex(text[len], charsmax(text) - len, "\w1. Build a vehicle...^n");
		len += formatex(text[len], charsmax(text) - len, "%s2. Requests (%d waiting)...^n", waiting ? "\w" : "\d", waiting);
		len += formatex(text[len], charsmax(text) - len, "\w3. Designer...^n");
		len += formatex(text[len], charsmax(text) - len, "\w4. Refit the vehicle here...^n");
		len += formatex(text[len], charsmax(text) - len, "\w5. Delete a saved design...^n");
		keys |= (1 << 0) | (1 << 2) | (1 << 3) | (1 << 4);
		if (waiting)
		{
			keys |= (1 << 1);
		}
		if (g_cv_win_truck && !get_pcvar_num(g_cv_win_truck) && !st_truck_alive(side))
		{
			len += formatex(text[len], charsmax(text) - len, "\w6. A new command truck  %d cr^n", get_pcvar_num(g_cv_truck_cost));
			keys |= (1 << 5);
		}
	}
	else
	{
		len += formatex(text[len], charsmax(text) - len, open_buy_allowed(id) ? "\w1. Order a vehicle...^n" : "\w1. Request a vehicle...^n");
		len += formatex(text[len], charsmax(text) - len, "\w3. Designer...^n");
		len += formatex(text[len], charsmax(text) - len, "\w4. Refit the vehicle here...^n");
		keys |= (1 << 0) | (1 << 2) | (1 << 3);
	}
	len += formatex(text[len], charsmax(text) - len, "^n\w0. Close");
	show_menu(id, keys, text, -1, "SF Main");
}

public menu_main(id, item)
{
	if (!active())
	{
		return PLUGIN_HANDLED;
	}
	new bool:cmdr = st_is_commander(id);
	switch (item + 1)
	{
		case 1:
		{
			lib_open(id, cmdr ? LM_ORDER : LM_REQUEST, 0);
		}
		case 2:
		{
			requests_open(id);
		}
		case 3:
		{
			designer_open(id, false);
		}
		case 4:
		{
			refit_open(id);
		}
		case 5:
		{
			lib_open(id, LM_DELETE, 0);
		}
		case 6:
		{
			truck_order(id);
		}
	}
	return PLUGIN_HANDLED;
}

/// A new command truck (st_win_truck 0, 8.8), paid and queued at a factory.
truck_order(id)
{
	new side = st_side(id);
	if (!st_is_commander(id) || st_truck_alive(side) || !g_cv_win_truck || get_pcvar_num(g_cv_win_truck))
	{
		return;
	}
	for (new o = 0; o < SF_ORD; o++)
	{
		if (g_ord_used[o] && g_ord_side[o] == side && g_ord_truck[o])
		{
			deny(id, "Truck", "A new truck is on order already.");
			return;
		}
	}
	new fac = pick_factory(side);
	if (!fac)
	{
		deny(id, "Truck", "It needs a finished Vehicle Factory with room in its queue.");
		return;
	}
	new cost = get_pcvar_num(g_cv_truck_cost);
	if (!st_pool_spend(id, cost))
	{
		deny(id, "", "The pool cannot pay %d for a new truck.", cost);
		return;
	}
	new none[ST_DES_CELLS];
	queue_add(side, fac, none, "Command truck", 0, cost, max(get_pcvar_num(g_cv_truck_time), 1), true);
	st_notify(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_INFO, side, "Truck ordered", "", "The commander ordered a new command truck (%d credits).", cost);
}

/// The library, for an order, a request, a refit, the designer or a delete; page from 0.
lib_open(id, mode, page)
{
	// st-window: fallback -- only for a game without the windows: the refit and the load have the designer's (refit_at, designer_open), .request alone the Strategy window's list (request_named)
	new side = st_side(id);
	g_lm_mode[id] = mode;
	new total = lib_count(side);
	new pages = (total + SF_PER_PAGE - 1) / SF_PER_PAGE;
	g_lm_page[id] = clamp(page, 0, max(pages - 1, 0));
	new cur[ST_DES_CELLS], curname[SF_NAME];
	new bool:refit = (mode == LM_REFIT);
	if (refit && !vehicle_design(g_refit_ent[id], cur, curname, charsmax(curname)))
	{
		deny(id, "Refit", "That vehicle cannot be refitted.");
		return;
	}
	new title[48];
	switch (mode)
	{
		case LM_ORDER: copy(title, charsmax(title), "Build a vehicle");
		case LM_REQUEST: copy(title, charsmax(title), "Request a vehicle");
		case LM_REFIT: formatex(title, charsmax(title), "Refit the %s to", curname);
		case LM_LOAD: copy(title, charsmax(title), "Load into the designer");
		default: copy(title, charsmax(title), "Delete a saved design");
	}
	new text[768], len = 0, keys = (1 << 9);
	len += formatex(text[len], charsmax(text) - len, "\y%s -- %d credits^n^n", title, st_pool_get(side));
	for (new k = 0; k < 10; k++)
	{
		g_lm_map[id][k] = -1;
	}
	new key = 1;
	for (new i = g_lm_page[id] * SF_PER_PAGE; i < total && key <= SF_PER_PAGE; i++)
	{
		new idx = i + 1;
		new d[ST_DES_CELLS], name[SF_NAME];
		if (!lib_get(side, idx, d, name, charsmax(name)))
		{
			continue;
		}
		if (mode == LM_DELETE && idx <= ST_STOCKS)
		{
			continue;
		}
		if (refit && d[ST_DES_CHASSIS] != cur[ST_DES_CHASSIS])
		{
			continue;
		}
		new check = design_check(side, d);
		new note[48];
		if (check == ST_DCHK_CHASSIS)
		{
			copy(note, charsmax(note), "  (later)");
		}
		else if (check == ST_DCHK_RESEARCH)
		{
			formatex(note, charsmax(note), "  (needs research)");
		}
		else if (check != ST_DCHK_OK)
		{
			formatex(note, charsmax(note), "  (%s)", g_dchk[check]);
		}
		else if ((mode == LM_ORDER || mode == LM_REQUEST) && !cap_ok(side, d[ST_DES_CHASSIS]))
		{
			copy(note, charsmax(note), "  (cap)");
		}
		new bool:may = (mode == LM_LOAD || mode == LM_DELETE) ? true : (check == ST_DCHK_OK);
		new price = refit ? (design_cost(d) - design_cost(cur)) : design_cost(d);
		len += formatex(text[len], charsmax(text) - len, "%s%d. %s  %d cr, %d s%s^n", may ? "\w" : "\d", key, name, price,
			St_DesignBuildSecs(d, get_pcvar_num(g_cv_slot)), note);
		g_lm_map[id][key] = idx;
		if (may)
		{
			keys |= (1 << (key - 1));
		}
		key++;
	}
	if (key == 1)
	{
		len += formatex(text[len], charsmax(text) - len, "\d(nothing here)^n");
	}
	len += formatex(text[len], charsmax(text) - len, "^n");
	if ((g_lm_page[id] + 1) * SF_PER_PAGE < total)
	{
		len += formatex(text[len], charsmax(text) - len, "\w8. More^n");
		keys |= (1 << 7);
	}
	len += formatex(text[len], charsmax(text) - len, "\w9. Back^n\w0. Close");
	keys |= (1 << 8);
	show_menu(id, keys, text, -1, "SF Library");
}

public menu_lib(id, item)
{
	if (!active())
	{
		return PLUGIN_HANDLED;
	}
	new key = item + 1;
	if (key == 10)
	{
		return PLUGIN_HANDLED;
	}
	if (key == 8)
	{
		lib_open(id, g_lm_mode[id], g_lm_page[id] + 1);
		return PLUGIN_HANDLED;
	}
	if (key == 9)
	{
		if (g_lm_page[id] > 0)
		{
			lib_open(id, g_lm_mode[id], g_lm_page[id] - 1);
		}
		else if (g_lm_mode[id] == LM_LOAD)
		{
			designer_open(id, true);
		}
		else
		{
			main_menu(id);
		}
		return PLUGIN_HANDLED;
	}
	new idx = g_lm_map[id][key];
	new side = st_side(id);
	new d[ST_DES_CELLS], name[SF_NAME];
	if (idx < 1 || !lib_get(side, idx, d, name, charsmax(name)))
	{
		return PLUGIN_HANDLED;
	}
	switch (g_lm_mode[id])
	{
		case LM_ORDER:
		{
			if (order_design(id, d, name, 0))
			{
				lib_open(id, LM_ORDER, g_lm_page[id]);
			}
		}
		case LM_REQUEST:
		{
			request_add(id, d, name, 0);
		}
		case LM_REFIT:
		{
			refit_ask(id, g_refit_ent[id], d, name);
		}
		case LM_LOAD:
		{
			St_DesignCopy(g_wd[id], d);
			designer_open(id, true);
		}
		case LM_DELETE:
		{
			library_delete(id, idx);
		}
	}
	return PLUGIN_HANDLED;
}

/// The designer (8.9.8): the client's window, else a text menu: each key turns a part to the next; 9 the actions.
designer_open(id, bool:keep)
{
	// st-window: fallback -- only for a game without the designer's window (des_open says no)
	new side = st_side(id);
	if (!keep || g_wd[id][ST_DES_CHASSIS] < 1)
	{
		first_design(id, side);
	}
	if (des_open(id, 0))
	{
		return;
	}
	new d[ST_DES_CELLS];
	St_DesignCopy(d, g_wd[id]);
	new c = d[ST_DES_CHASSIS];
	new most = St_ChassisPlates(c);
	new check = design_check(side, d);
	new text[900], len = 0, keys = (1 << 9) | (1 << 8) | 0xFF;
	len += formatex(text[len], charsmax(text) - len, "\yDesigner -- %d credits, %d s to build^n", design_cost(d), St_DesignBuildSecs(d, get_pcvar_num(g_cv_slot)));
	new over = St_DesignOverheat(d);
	new heat[32];
	if (over < 0)
	{
		copy(heat, charsmax(heat), "never overheats");
	}
	else
	{
		formatex(heat, charsmax(heat), "overheats in %d s", over);
	}
	len += formatex(text[len], charsmax(text) - len, "\d%.1f of %.1f t, top %d, hull %d, armour %d/%d/%d^nheat %.1f/s at full fire, %.1f/s out: %s^n",
		float(St_DesignWeight(d)) / 2.0, float(St_ChassisMaxWt(c)) / 2.0, St_DesignTop(d), St_ChassisHull(c), St_DesignArmour(d, 0),
		St_DesignArmour(d, 1), St_DesignArmour(d, 2), float(St_DesignHeat(d)) / 10.0, float(St_DesignHeatOut(d)) / 10.0, heat);
	if (check == ST_DCHK_RESEARCH)
	{
		new mask = st_research_mask(side);
		new need = St_ChassisNeeds(c);
		if (St_HasResearch(mask, need))
		{
			need = St_EngineNeeds(d[ST_DES_ENGINE]);
		}
		for (new sl = 0; sl < ST_SLOTS_MAX && St_HasResearch(mask, need); sl++)
		{
			need = St_WeaponNeeds(d[ST_DES_W1 + sl]);
		}
		len += formatex(text[len], charsmax(text) - len, "\rIt needs %s.^n^n", (need > 0 && need < sizeof g_res_short) ? g_res_short[need] : "research");
	}
	else
	{
		len += formatex(text[len], charsmax(text) - len, "%s%s^n^n", check == ST_DCHK_OK ? "\g" : "\r", check == ST_DCHK_OK ? "It can be built." : g_dchk[check]);
	}
	len += formatex(text[len], charsmax(text) - len, "\w1. Chassis: %s^n", g_ch_name[c]);
	len += formatex(text[len], charsmax(text) - len, "\w2. Engine: %s (power %d%%)^n", g_en_name[clamp(d[ST_DES_ENGINE], 0, ST_ENGINES)], St_EnginePower(d[ST_DES_ENGINE]));
	len += formatex(text[len], charsmax(text) - len, "\w3. Front plates: %d of %d^n", d[ST_DES_FRONT], most);
	len += formatex(text[len], charsmax(text) - len, "\w4. Side plates: %d of %d (each side)^n", d[ST_DES_SIDE], most);
	len += formatex(text[len], charsmax(text) - len, "\w5. Rear plates: %d of %d^n", d[ST_DES_REAR], most);
	for (new sl = 1; sl <= ST_SLOTS_MAX; sl++)
	{
		new size = St_ChassisSlot(c, sl);
		if (size)
		{
			len += formatex(text[len], charsmax(text) - len, "\w%d. Slot %d (%s): %s^n", 5 + sl, sl, g_slot_name[size], g_wp_name[clamp(d[ST_DES_W1 + sl - 1], 0, ST_WEAPONS)]);
		}
		else
		{
			len += formatex(text[len], charsmax(text) - len, "\d%d. Slot %d: none on this chassis^n", 5 + sl, sl);
		}
	}
	len += formatex(text[len], charsmax(text) - len, "\w9. Order, request, save...^n\w0. Close");
	show_menu(id, keys, text, -1, "SF Designer");
}

/// The next of a part, wrapping: the chassis among those with a vehicle; the weapons among those that fit the slot.
public menu_design(id, item)
{
	if (!active())
	{
		return PLUGIN_HANDLED;
	}
	new key = item + 1;
	if (key == 10)
	{
		return PLUGIN_HANDLED;
	}
	if (key == 9)
	{
		act_menu(id);
		return PLUGIN_HANDLED;
	}
	new c = g_wd[id][ST_DES_CHASSIS];
	switch (key)
	{
		case 1:
		{
			new next = c;
			for (new i = 0; i < ST_CHASSIS; i++)
			{
				next = (next % ST_CHASSIS) + 1;
				if (St_ChassisType(next) && next != ST_CH_WALKER && chassis_offered(st_side(id), next)) // the walker is its stock design alone: nothing to design
				{
					break;
				}
			}
			// the stock design of the new chassis, so the weapons fit
			for (new n = 1; n <= ST_STOCKS; n++)
			{
				new s[ST_DES_CELLS];
				St_StockDesign(n, s);
				if (s[ST_DES_CHASSIS] == next)
				{
					St_DesignCopy(g_wd[id], s);
					break;
				}
			}
		}
		case 2:
		{
			g_wd[id][ST_DES_ENGINE] = (g_wd[id][ST_DES_ENGINE] % ST_ENGINES) + 1;
		}
		case 3, 4, 5:
		{
			new cell = ST_DES_FRONT + key - 3;
			new most = St_ChassisPlates(c);
			g_wd[id][cell] = (g_wd[id][cell] >= most) ? 0 : g_wd[id][cell] + 1;
		}
		case 6, 7, 8:
		{
			new sl = key - 5;
			new size = St_ChassisSlot(c, sl);
			if (size)
			{
				new cell = ST_DES_W1 + sl - 1;
				new w = g_wd[id][cell];
				for (new i = 0; i <= ST_WEAPONS; i++)
				{
					w = (w + 1) % (ST_WEAPONS + 1);
					if (w == ST_WP_NONE || (St_WeaponSize(w) <= size && (w != ST_WP_ARTY || c == ST_CH_ARTILLERY)))
					{
						break;
					}
				}
				g_wd[id][cell] = w;
			}
		}
	}
	designer_open(id, true);
	return PLUGIN_HANDLED;
}

/* ---- the designer's window (reTS\cl_dll\h9_vehdes_v2.h reads these; H9StNote, at most 192 bytes each) ------------------------------- */

#define DZ_PART        10   // a part: byte group, byte index, byte flags, the group's numbers, strings name and need (and model)
#define DZ_STATE       11   // the design it opens with, and what he may do
#define DZ_LIB         12   // a row of the side's library
#define DZ_SAID        13   // a button's answer: byte 0 no, 1 yes, 2 yes and it closes
#define DZ_G_CHASSIS   0
#define DZ_G_ENGINE    1
#define DZ_G_WEAPON    2
#define DZ_G_DEFENCE   3
#define DZ_G_ARMOUR    4
#define DZ_G_LOOK      5
#define DZ_S_COMMANDER 1
#define DZ_S_ORDERS    2
#define DZ_S_CUSTOM    4
#define DZ_S_REFIT     8
#define DZ_S_STOCKONLY 16

new const g_type_model[ST_FVEH_VTOL + 1][] = { "", "models/h9/strategy/st_tank.mdl", "models/h9/strategy/st_apc.mdl", "models/h9/strategy/st_truck.mdl",
	"models/h9/strategy/st_buggy.mdl", "models/h9/strategy/st_arty.mdl", "models/h9/strategy/st_heli.mdl",
	"", "models/h9/strategy/st_gunship.mdl", "models/h9/strategy/st_supply.mdl", "models/h9/strategy/st_vtol.mdl" };
new const g_type_key[ST_FVEH_VTOL + 1][] = { "", "tank", "apc", "truck", "buggy", "arty", "heli", "walker", "gunship", "supply", "vtol" };

/// His game draws the designer: its userinfo says _h9stn 2.
bool:has_window(id)
{
	if (!is_user_connected(id) || is_user_bot(id))
	{
		return false;
	}
	new info[4];
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	return info[0] >= '2' && info[0] <= '9';
}

/// Whether the window lists a chassis: it has a vehicle, its design is not fixed (the walker) and the map offers it.
bool:des_chassis(side, c)
{
	return St_ChassisType(c) != 0 && c != ST_CH_WALKER && chassis_offered(side, c);
}

stock_of_chassis(c, d[ST_DES_CELLS])
{
	for (new n = 1; n <= ST_STOCKS; n++)
	{
		St_StockDesign(n, d);
		if (d[ST_DES_CHASSIS] == c)
		{
			return n;
		}
	}
	return 0;
}

/// The design a designer starts with: the medium tank, or the first chassis the map offers.
first_design(id, side)
{
	new d[ST_DES_CELLS];
	St_StockDesign(ST_STOCK_TANK, d);
	if (!des_chassis(side, ST_CH_MEDIUM))
	{
		for (new c = 1; c <= ST_CHASSIS; c++)
		{
			if (des_chassis(side, c))
			{
				stock_of_chassis(c, d);
				break;
			}
		}
	}
	St_DesignCopy(g_wd[id], d);
}

des_begin(id, op)
{
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(op);
}

des_part(id, group, index, flags)
{
	des_begin(id, DZ_PART);
	write_byte(group);
	write_byte(index);
	write_byte(flags);
}

/// The name of the research a part still needs, "" none.
des_need(mask, item)
{
	return (item > 0 && item < sizeof g_res_short && !St_HasResearch(mask, item)) ? item : 0;
}

/// Whether a part's research is offered (st_build's st_tech_ cvars) or done all the same: a part without it is not shown.
bool:tech_offered(side, item)
{
	new key[24];
	switch (item)
	{
		case ST_FRES_BALLISTICS: key = "st_tech_arty";
		case ST_FRES_WALKER: key = "st_tech_walker";
		case ST_FRES_ROTOR: key = "st_tech_heli";
		case ST_FRES_GUNSHIP: key = "st_tech_gunship";
		case ST_FRES_SMOKE: key = "st_tech_smoke";
		case ST_FRES_REACTIVE: key = "st_tech_reactive";
		case ST_FRES_CAGE: key = "st_tech_cage";
		default: return true;
	}
	return !cvar_exists(key) || get_cvar_num(key) != 0 || ((St_IsSide(side)) && St_HasResearch(st_research_mask(side), item));
}

/// Everything a design is made of, as data: the client works out the figures of a changed design from these.
des_parts(id, side)
{
	new mask = st_research_mask(side), first = 2, need, d[ST_DES_CELLS];
	for (new c = 1; c <= ST_CHASSIS; c++)
	{
		if (!des_chassis(side, c))
		{
			continue;
		}
		need = des_need(mask, St_ChassisNeeds(c));
		stock_of_chassis(c, d);
		new type = St_ChassisType(c), Float:k = get_pcvar_float(g_cv_cscale) * get_pcvar_float(g_cv_ccost[c]);
		des_part(id, DZ_G_CHASSIS, c, (need ? 1 : 0) | first);
		first = 0;
		write_byte(type);
		write_short(St_ChassisCost(c));
		write_short(clamp(floatround(k * 1000.0), 0, 32767));
		write_short(St_ChassisHull(c));
		write_byte(St_ChassisMaxWt(c));
		write_short(St_ChassisTop(c));
		for (new s = 1; s <= ST_SLOTS_MAX; s++)
		{
			write_byte(St_ChassisSlot(c, s));
		}
		write_byte(St_ChassisPlates(c));
		write_short(St_ChassisHeatOut(c));
		write_byte(St_ChassisBuild(c));
		write_byte(c == ST_CH_ARTILLERY ? ST_WP_ARTY : 0);   // its first slot takes this alone
		for (new i = 0; i < ST_DES_CELLS; i++)
		{
			write_byte(d[i]);
		}
		write_string(g_ch_name[c]);
		write_string(g_res_short[need]);
		new model[64];
		stock_look(side, type, model, charsmax(model));
		write_string(model);
		message_end();
	}
	for (new en = 1; en <= ST_ENGINES; en++)
	{
		need = des_need(mask, St_EngineNeeds(en));
		des_part(id, DZ_G_ENGINE, en, need ? 1 : 0);
		write_byte(St_EngineCostPct(en));
		write_byte(St_EnginePower(en));
		write_byte(St_EngineHeatPct(en));
		write_string(g_en_name[en]);
		write_string(g_res_short[need]);
		message_end();
	}
	for (new w = 0; w <= ST_WEAPONS; w++)
	{
		need = des_need(mask, St_WeaponNeeds(w));
		des_part(id, DZ_G_WEAPON, w, need ? 1 : 0);
		write_byte(St_WeaponSize(w));
		write_short(St_WeaponCost(w));
		write_byte(St_WeaponWeight(w));
		write_short(St_WeaponHeat(w));
		write_short(w == ST_WP_ARTY ? (1 << ST_CH_ARTILLERY) : 0xFFFF);
		write_string(w ? g_wp_name[w] : "Empty");
		write_string(g_res_short[need]);
		message_end();
	}
	new on = 0;
	for (new c = 1; c <= ST_CHASSIS; c++)
	{
		if (St_ChassisDefence(c))
		{
			on |= 1 << c;
		}
	}
	for (new p = 0; p <= ST_DEFENCES; p++)
	{
		if (!tech_offered(side, St_DefenceNeeds(p)))
		{
			continue;
		}
		need = des_need(mask, St_DefenceNeeds(p));
		des_part(id, DZ_G_DEFENCE, p, need ? 1 : 0);
		write_byte(0);
		write_short(St_DefenceCost(p));
		write_byte(St_DefenceWeight(p));
		write_short(0);
		write_short(p ? on : 0xFFFF);
		write_string(g_def_name[p]);
		write_string(g_res_short[need]);
		message_end();
	}
	for (new k = 0; k <= ST_ARMOURS; k++)
	{
		if (!tech_offered(side, St_PlateNeeds(k)))
		{
			continue;
		}
		need = des_need(mask, St_PlateNeeds(k));
		des_part(id, DZ_G_ARMOUR, k, need ? 1 : 0);
		write_byte(0);
		write_short(St_PlateCost(k));
		write_byte(St_PlateQuarters(k));   // one plate's quarter-tons and points
		write_short(St_PlateArmour(k));
		write_short(0xFFFF);
		write_string(g_arm_name[k]);
		write_string(g_res_short[need]);
		message_end();
	}
	new type, name[SF_NAME], path[96];
	for (type = ST_FVEH_TANK; type <= ST_FVEH_VTOL; type++)
	{
		if (type != ST_FVEH_TRUCK && type != ST_FVEH_WALKER && type != ST_FVEH_SUPPLY)
		{
			new model[64];
			stock_look(side, type, model, charsmax(model));
			des_look(id, 0, type, "Stock", model);
		}
	}
	for (new n = 1; st_vmodel_look(n, type, name, charsmax(name), path, charsmax(path)); n++)
	{
		des_look(id, n, type, name, path);
	}
}

des_look(id, n, type, const name[], const path[])
{
	des_part(id, DZ_G_LOOK, n, 0);
	write_byte(type);
	write_string(name);
	write_string(path);
	message_end();
}

/// The model a type has without a look of its design's: the host's (st_veh_model_<type>, its side's over both sides'), else the game's.
stock_look(side, type, out[], len)
{
	new cvar[32];
	formatex(cvar, charsmax(cvar), "st_veh_model_%s%d", g_type_key[type], side);
	out[0] = 0;
	if (cvar_exists(cvar))
	{
		get_cvar_string(cvar, out, len);
	}
	if (!out[0])
	{
		formatex(cvar, charsmax(cvar), "st_veh_model_%s", g_type_key[type]);
		if (cvar_exists(cvar))
		{
			get_cvar_string(cvar, out, len);
		}
	}
	if (!out[0] || !file_exists(out, true))
	{
		copy(out, len, g_type_model[type]);
	}
}

/// The library's rows a design may be loaded from.
des_lib(id, side)
{
	new d[ST_DES_CELLS], name[SF_NAME], n = 0, total = lib_count(side);
	for (new i = 1; i <= total; i++)
	{
		if (!lib_get(side, i, d, name, charsmax(name)) || !des_chassis(side, d[ST_DES_CHASSIS]))
		{
			continue;
		}
		des_begin(id, DZ_LIB);
		write_byte(n++);
		write_byte((i > ST_STOCKS ? 1 : 0) | (i == total ? 2 : 0));
		for (new k = 0; k < ST_DES_CELLS; k++)
		{
			write_byte(d[k]);
		}
		write_string(name);
		message_end();
	}
}

/// What he may do in the window (DZ_S_*).
des_flags(id)
{
	new f = 0;
	if (st_is_commander(id))
	{
		f = DZ_S_COMMANDER | DZ_S_ORDERS | DZ_S_CUSTOM;
	}
	else if (open_buy_allowed(id))
	{
		f = DZ_S_ORDERS | (get_pcvar_num(g_cv_cust_ok) ? 0 : DZ_S_CUSTOM);
	}
	if (g_dz_refit[id])
	{
		f |= DZ_S_REFIT;
	}
	return get_pcvar_num(g_cv_custom) ? f : (f | DZ_S_STOCKONLY);
}

des_state(id, bool:open)
{
	new side = st_side(id), flags = des_flags(id), was[ST_DES_CELLS], name[SF_NAME];
	if ((flags & DZ_S_REFIT) && !vehicle_design(g_dz_refit[id], was, name, charsmax(name)))
	{
		flags &= ~DZ_S_REFIT;
	}
	new credits = clamp(st_pool_get(side) / 10, 0, 32767);
	g_dz_state[id] = credits | (flags << 16);
	des_begin(id, DZ_STATE);
	write_byte(open ? 1 : 0);
	write_byte(flags);
	write_byte(side);
	write_short(credits);
	write_byte(clamp(get_pcvar_num(g_cv_slot), 0, 255));
	for (new i = 0; i < ST_DES_CELLS; i++)
	{
		write_byte(g_wd[id][i]);
	}
	if (flags & DZ_S_REFIT)
	{
		for (new i = 0; i < ST_DES_CELLS; i++)
		{
			write_byte(was[i]);
		}
	}
	message_end();
}

/// A number that changes with what the lists are made from: research, the map's offers and prices, the library.
des_print(side)
{
	new h = st_research_mask(side) * 31 + g_lib_rev;
	for (new c = 1; c <= ST_CHASSIS; c++)
	{
		h = h * 31 + (des_chassis(side, c) ? 1 : 0) + floatround(get_pcvar_float(g_cv_ccost[c]) * 1000.0);
	}
	return h * 31 + floatround(get_pcvar_float(g_cv_cscale) * 1000.0) + side;
}

/// Opens the window on g_wd's design (ent 0), or on a vehicle to refit. False: his game has no such window.
bool:des_open(id, ent)
{
	if (!has_window(id))
	{
		return false;
	}
	new side = st_side(id);
	if (ent)
	{
		new d[ST_DES_CELLS], name[SF_NAME];
		if (!vehicle_design(ent, d, name, charsmax(name)) || !des_chassis(side, d[ST_DES_CHASSIS]))
		{
			deny(id, "Refit", "That vehicle cannot be refitted.");
			return true;
		}
		St_DesignCopy(g_wd[id], d);
	}
	else if (!des_chassis(side, g_wd[id][ST_DES_CHASSIS]))
	{
		first_design(id, side);
		if (!des_chassis(side, g_wd[id][ST_DES_CHASSIS]))
		{
			deny(id, "Designer", "This map offers no vehicle to design.");
			return true;
		}
	}
	if (st_menu_live())
	{
		st_menu_close(id);
	}
	g_dz_refit[id] = ent;
	g_dz_print[id] = des_print(side);
	des_parts(id, side);
	des_lib(id, side);
	des_state(id, true);
	g_dz_up[id] = true;
	return true;
}

des_said(id, how, const text[])
{
	des_begin(id, DZ_SAID);
	write_byte(how);
	write_string(text);
	message_end();
	if (how == 2)
	{
		g_dz_up[id] = false;
	}
}

/// Takes the window down (the match ended, he changed sides).
des_shut(id)
{
	if (g_dz_up[id] && is_user_connected(id))
	{
		des_said(id, 2, "");
	}
	g_dz_up[id] = false;
}

/// Twice a second: the open windows follow the research, the offers, the library, the pool and the commander's chair.
des_tick()
{
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!g_dz_up[id])
		{
			continue;
		}
		new side = is_user_connected(id) ? st_side(id) : 0;
		if ((!St_IsSide(side)) || (g_dz_refit[id] && (!pev_valid(g_dz_refit[id]) || pev(g_dz_refit[id], pev_iuser3))))
		{
			des_shut(id);
			continue;
		}
		new now = des_print(side);
		if (now != g_dz_print[id])
		{
			g_dz_print[id] = now;
			des_parts(id, side);
			des_lib(id, side);
			des_state(id, false);
		}
		else if (g_dz_state[id] != (clamp(st_pool_get(side) / 10, 0, 32767) | (des_flags(id) << 16)))
		{
			des_state(id, false);
		}
	}
}

/// st_des_do <order|refit|save|delete> <the design's cells> ["name"], st_des_do close: a button of the window. The design is the client's
/// word: every rule is asked again here (order_design, request_add, refit_ask, library_add: St_DesignCheck, the research, the pool).
public cmd_des_do(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	new what[12], word[12], d[ST_DES_CELLS], text[128];
	read_argv(1, what, charsmax(what));
	if (equal(what, "close"))
	{
		g_dz_up[id] = false;
		return PLUGIN_HANDLED;
	}
	new Float:now = get_gametime(), side = st_side(id);
	if (!g_dz_up[id] || (!St_IsSide(side)) || (now >= g_dz_at[id] && now < g_dz_at[id] + 0.3) || read_argc() < 2 + ST_DES_CELLS)
	{
		return PLUGIN_HANDLED;
	}
	g_dz_at[id] = now;
	for (new i = 0; i < ST_DES_CELLS; i++)
	{
		read_argv(2 + i, word, charsmax(word));
		d[i] = str_to_num(word);
	}
	g_said[id][0] = 0;
	if (d[ST_DES_LOOK])
	{
		look_path(d, text, 95);
		if (!text[0])
		{
			des_said(id, 0, "That look is not offered here.");
			return PLUGIN_HANDLED;
		}
	}
	new check = design_check(side, d);
	if (check != ST_DCHK_OK && !(check == ST_DCHK_RESEARCH && equal(what, "save")) && !equal(what, "delete"))
	{
		formatex(text, charsmax(text), "It cannot be built: %s.", g_dchk[check]);
		des_said(id, 0, text);
		return PLUGIN_HANDLED;
	}
	St_DesignCopy(g_wd[id], d);
	new name[SF_NAME], how = 0;
	design_name(side, d, name, charsmax(name));
	if (equal(what, "order"))
	{
		new bool:cmdr = st_is_commander(id);
		new bool:orders = cmdr || (open_buy_allowed(id) && !St_OpenNeedsApproval(!in_library(side, d), false, get_pcvar_num(g_cv_cust_ok), 1));
		if (cmdr ? order_design(id, d, name, 0) : request_add(id, d, name, 0))
		{
			how = 1;
			if (orders)
			{
				formatex(text, charsmax(text), "%s ordered: %d credits, %d s to build.", name, design_cost(d), St_DesignBuildSecs(d, get_pcvar_num(g_cv_slot)));
			}
			else
			{
				formatex(text, charsmax(text), "Asked for: the commander has your request.");
			}
		}
	}
	else if (equal(what, "refit"))
	{
		new ent = g_dz_refit[id] ? g_dz_refit[id] : refit_target(id);
		if (!ent)
		{
			deny(id, "Refit", "Sit in the vehicle, or stand at it, on a Repair Depot's or a factory's pad.");
		}
		else if (refit_ask(id, ent, d, name))
		{
			new b = built_of(ent);
			how = 2;
			copy(text, charsmax(text), (b >= 0 && g_bv_refit_end[b] > 0.0) ? "The refit has begun." : "Asked for: the commander has your request.");
		}
	}
	else if (equal(what, "save"))
	{
		new raw[48], fresh[SF_NAME];
		read_argv(2 + ST_DES_CELLS, raw, charsmax(raw));
		clean_name(raw, fresh, charsmax(fresh));
		if (!fresh[0])
		{
			deny(id, "Design", "A design needs a name (letters, digits, spaces).");
		}
		else if (library_add(id, d, fresh))
		{
			how = 1;
			formatex(text, charsmax(text), "%s is in the library.", fresh);
		}
	}
	else if (equal(what, "delete"))
	{
		if (library_delete(id, lib_exact(side, d)))
		{
			how = 1;
			copy(text, charsmax(text), "Deleted from the library.");
		}
	}
	else
	{
		return PLUGIN_HANDLED;
	}
	if (!how)
	{
		copy(text, charsmax(text), g_said[id][0] ? g_said[id] : "It could not be done now.");
	}
	des_said(id, how, text);
	return PLUGIN_HANDLED;
}

act_menu(id)
{
	// st-window: fallback -- only a page of the text designer's, which has asked
	new bool:cmdr = st_is_commander(id);
	new text[384], len = 0, keys = (1 << 9) | (1 << 0) | (1 << 2) | (1 << 3) | (1 << 7);
	len += formatex(text[len], charsmax(text) - len, "\yThe design: %d credits^n^n", design_cost(g_wd[id]));
	new bool:orders = cmdr || (open_buy_allowed(id) && !St_OpenNeedsApproval(!in_library(st_side(id), g_wd[id]), false, get_pcvar_num(g_cv_cust_ok), 1));
	len += formatex(text[len], charsmax(text) - len, "\w1. %s it^n", orders ? "Order" : "Request");
	len += formatex(text[len], charsmax(text) - len, "%s2. Save it to the library (name it)^n", cmdr ? "\w" : "\d");
	len += formatex(text[len], charsmax(text) - len, "\w3. Load a library design^n");
	len += formatex(text[len], charsmax(text) - len, "\w4. Refit the vehicle here to it^n");
	len += formatex(text[len], charsmax(text) - len, "^n\w8. Back^n\w0. Close");
	if (cmdr)
	{
		keys |= (1 << 1);
	}
	show_menu(id, keys, text, -1, "SF Design Act");
}

public menu_act(id, item)
{
	if (!active())
	{
		return PLUGIN_HANDLED;
	}
	new name[SF_NAME];
	new side = st_side(id);
	design_name(side, g_wd[id], name, charsmax(name));
	switch (item + 1)
	{
		case 1:
		{
			if (st_is_commander(id))
			{
				order_design(id, g_wd[id], name, 0);
			}
			else
			{
				request_add(id, g_wd[id], name, 0);
			}
		}
		case 2:
		{
			client_cmd(id, "messagemode st_design_save");
			st_notify(id, ST_NK_FACTORY, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Design", "", "Type the design's name");
		}
		case 3:
		{
			lib_open(id, LM_LOAD, 0);
		}
		case 4:
		{
			new ent = refit_target(id);
			if (!ent)
			{
				deny(id, "Refit", "Sit in the vehicle, or stand at it, on a Repair Depot's or a factory's pad.");
			}
			else
			{
				refit_ask(id, ent, g_wd[id], name);
			}
		}
		case 8:
		{
			designer_open(id, true);
		}
	}
	return PLUGIN_HANDLED;
}

/// The commander's one-click answer to a request (8.2: SETTLED one click).
ask_menu(id, r)
{
	// st-window: fallback -- only for a game without the window (request_add and requests_open check st_menu_has / st_menu_open first)
	if (r < 0 || !g_req_used[r])
	{
		return;
	}
	g_ask_req[id] = r;
	new who[32];
	if (is_user_connected(g_req_by[r]))
	{
		get_user_name(g_req_by[r], who, charsmax(who));
	}
	new d[ST_DES_CELLS];
	St_DesignCopy(d, g_req_d[r]);
	new c = d[ST_DES_CHASSIS];
	new text[512], len = 0, keys = (1 << 9) | (1 << 0) | (1 << 2) | (1 << 3);
	len += formatex(text[len], charsmax(text) - len, "\yVehicle request from %s^n^n", who);
	len += formatex(text[len], charsmax(text) - len, "\w%s%s: %d credits%s^n", g_req_refit[r] ? "Refit to " : "", g_req_name[r], g_req_cost[r],
		g_req_custom[r] ? " (their own design)" : "");
	len += formatex(text[len], charsmax(text) - len, "\d%s, %s, plates %d/%d/%d, %.1f of %.1f t, top %d^n^n", g_ch_name[c],
		g_en_name[clamp(d[ST_DES_ENGINE], 0, ST_ENGINES)], d[ST_DES_FRONT], d[ST_DES_SIDE], d[ST_DES_REAR], float(St_DesignWeight(d)) / 2.0,
		float(St_ChassisMaxWt(c)) / 2.0, St_DesignTop(d));
	len += formatex(text[len], charsmax(text) - len, "\w1. Approve^n");
	if (g_req_custom[r] && !g_req_refit[r])
	{
		len += formatex(text[len], charsmax(text) - len, "\w2. Approve and save it to the library^n");
		keys |= (1 << 1);
	}
	len += formatex(text[len], charsmax(text) - len, "\w3. Deny^n\w4. Next request^n^n\w0. Later");
	show_menu(id, keys, text, -1, "SF Ask");
}

public menu_ask(id, item)
{
	if (!active())
	{
		return PLUGIN_HANDLED;
	}
	new r = g_ask_req[id];
	new side = st_side(id);
	switch (item + 1)
	{
		case 1:
		{
			answer(id, r, ST_ANSWER_APPROVE);
		}
		case 2:
		{
			answer(id, r, ST_ANSWER_SAVE);
		}
		case 3:
		{
			answer(id, r, ST_ANSWER_DENY);
		}
		case 4:
		{
			new next = next_request(side, r);
			if (next < 0)
			{
				next = next_request(side);
			}
			ask_menu(id, next);
			return PLUGIN_HANDLED;
		}
		default:
		{
			return PLUGIN_HANDLED;
		}
	}
	new next = next_request(side);
	if (next >= 0)
	{
		ask_menu(id, next);
	}
	return PLUGIN_HANDLED;
}

/* ---- natives (st_api.inc's ST_FACTORY block) ------------------------------------------------------------------------------ */

/// The side's waiting request number n (0 the oldest), -1 none.
nth_request(side, n)
{
	new r = next_request(side);
	for (new i = 0; i < n && r >= 0; i++)
	{
		r = next_request(side, r);
	}
	return r;
}

/// st_request_count(side): the requests waiting on a side.
public nat_request_count(plugin, params)
{
	new side = get_param(1), n = 0;
	for (new r = 0; r < SF_REQ; r++)
	{
		if (g_req_used[r] && g_req_side[r] == side)
		{
			n++;
		}
	}
	return n;
}

/// st_request_info(side, n, &player, name[], len, &cost): the n-th waiting request (0 the oldest). 1 when there is one.
public nat_request_info(plugin, params)
{
	new r = nth_request(get_param(1), get_param(2));
	if (r < 0)
	{
		return 0;
	}
	set_param_byref(3, g_req_by[r]);
	set_string(4, g_req_name[r], get_param(5));
	set_param_byref(6, g_req_cost[r]);
	return 1;
}

/// st_request_answer(id, n, answer): the commander answers his side's n-th request (ST_ANSWER_*). 1 when answered.
public nat_request_answer(plugin, params)
{
	new id = get_param(1);
	if (!active() || id < 1 || id > g_maxplayers || !is_user_connected(id))
	{
		return 0;
	}
	return answer(id, nth_request(st_side(id), get_param(2)), get_param(3));
}

/// st_design_quote(id, design, &cost, &secs, &refit): a design as the server sees it for this player's side.
public nat_design_quote(plugin, params)
{
	new id = get_param(1);
	new d[ST_DES_CELLS];
	get_array(2, d, ST_DES_CELLS);
	set_param_byref(3, 0);
	set_param_byref(4, 0);
	set_param_byref(5, -1);
	if (!active() || id < 1 || id > g_maxplayers || !is_user_connected(id) || !St_IsSide(st_side(id)))
	{
		return ST_DCHK_CHASSIS;
	}
	new check = design_check(st_side(id), d);
	if (check == ST_DCHK_CHASSIS && (d[ST_DES_CHASSIS] < 1 || d[ST_DES_CHASSIS] > ST_CHASSIS))
	{
		return check;   // no such chassis: nothing to price
	}
	set_param_byref(3, design_cost(d));
	set_param_byref(4, St_DesignBuildSecs(d, get_pcvar_num(g_cv_slot)));
	new ent = g_refit_ent[id];   // the vehicle of his last .refit, while it is still the one he is at
	if (ent > 0 && pev_valid(ent) && ent == refit_target(id))
	{
		set_param_byref(5, refit_price(ent, d));
	}
	return check;
}

/* ---- the admin's look ---------------------------------------------------------------------------------------------------- */

public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	console_print(id, "[STRATEGY] st_factory %s: %s", SF_BUILD, active() ? "on" : "off (not a Strategy map, or st_factory 0)");
	for (new o = 0; o < SF_ORD; o++)
	{
		if (g_ord_used[o])
		{
			console_print(id, "  order %d: side %d factory #%d %s cost %d for %d, %s", o, g_ord_side[o], g_ord_fac[o], g_ord_name[o], g_ord_cost[o],
				g_ord_for[o], g_ord_start[o] > 0.0 ? "building" : "waiting");
		}
	}
	for (new r = 0; r < SF_REQ; r++)
	{
		if (g_req_used[r])
		{
			console_print(id, "  request %d: side %d by %d: %s %d cr%s", r, g_req_side[r], g_req_by[r], g_req_name[r], g_req_cost[r], g_req_refit[r] ? " (refit)" : "");
		}
	}
	for (new b = 0; b < SF_BUILT; b++)
	{
		if (g_bv_ent[b])
		{
			console_print(id, "  built: #%d side %d %s%s%s", g_bv_ent[b], g_bv_side[b], g_bv_name[b], g_bv_dead[b] ? " (wreck)" : "",
				g_bv_refit_end[b] > 0.0 ? " (refitting)" : "");
		}
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		console_print(id, "  library %d: %d saved", side, g_lib_n[side]);
	}
	return PLUGIN_HANDLED;
}

/* ---- the Strategy window's Vehicles tab, the Team tab's requests, the factory's and depot's context rows (st_menu, STRATEGY 15.8) */

/// A design of the library as a row: to order (the commander) or to request (anyone else).
menu_design_row(id, idx, bool:request)
{
	new side = st_side(id);
	new d[ST_DES_CELLS], name[SF_NAME];
	if (!lib_get(side, idx, d, name, charsmax(name)))
	{
		return;
	}
	new check = design_check(side, d);
	if (check == ST_DCHK_CHASSIS)
	{
		return;   // no vehicle of that chassis yet: hidden until its milestone (19)
	}
	new cost = design_cost(d), secs = St_DesignBuildSecs(d, get_pcvar_num(g_cv_slot));
	new note[34], tip[96], action[8], fac;
	new bool:may = true;
	new bool:openbuy = request && !st_is_commander(id) && open_buy_allowed(id);   // st_factory_who 0: a library design is ordered, not asked for
	if (check == ST_DCHK_RESEARCH)
	{
		copy(note, charsmax(note), "Needs research");
		may = false;
	}
	else if (check != ST_DCHK_OK)
	{
		copy(note, charsmax(note), "Cannot be built");
		may = false;
	}
	else if (!request || openbuy)
	{
		new why = order_why(side, d, fac);
		if (why == ST_FAC_NOFACTORY)
		{
			copy(note, charsmax(note), "Needs a Factory");
			may = false;
		}
		else if (why == ST_FAC_NOHELIPAD)
		{
			copy(note, charsmax(note), "Needs a Helipad");
			may = false;
		}
		else if (why == ST_FAC_CAP)
		{
			copy(note, charsmax(note), "Cap reached");
			may = false;
		}
		else if (why == ST_FAC_QUEUE)
		{
			copy(note, charsmax(note), "Queues are full");
			may = false;
		}
		else if (why == ST_FAC_SUPPLY)
		{
			formatex(note, charsmax(note), "%d supplies, %d here", sup_price(d), st_supply_check(side, fac));
			may = false;
		}
	}
	else if (!cap_ok(side, d[ST_DES_CHASSIS]))
	{
		copy(note, charsmax(note), "Cap reached");
		may = false;
	}
	new lacks = (may && (!request || openbuy)) ? st_credits_short(side, cost) : 0;
	if (may && (!request || openbuy) && !in_play())
	{
		copy(note, charsmax(note), "Once the match is live");
		may = false;
	}
	else if (lacks > 0)
	{
		formatex(note, charsmax(note), "%d credits short", lacks);   // (the game's button reads this note)
		may = false;
	}
	if (may)
	{
		formatex(note, charsmax(note), "%c%d  %d s", 0xA2, cost, secs);
		if (sup_price(d) > 0)
		{
			formatex(note, charsmax(note), "%c%d + %d sup  %d s", 0xA2, cost, sup_price(d), secs);
		}
	}
	if (request && !openbuy)
	{
		copy(tip, charsmax(tip), "Ask the commander: one click approves it, and it is built and held for you.");
	}
	else if (lacks > 0)
	{
		formatex(tip, charsmax(tip), "It costs %d. The side has %d, and %d of them stay kept for respawns.", cost, st_pool_get(side), st_reserve_now());
	}
	else
	{
		formatex(tip, charsmax(tip), "Paid now from the pool, built at the factory with the shortest queue in %d s.", secs);
	}
	formatex(action, charsmax(action), "%c%d", request ? 'q' : 'o', idx);
	st_menu_row(may ? STM_ON : 0, name, note, tip, action);
	st_menu_verb((request && !openbuy) ? "Request" : "Order");
}

public st_menu_build(id, tab, page)
{
	if (!active())
	{
		return;
	}
	new side = st_side(id);
	if (!St_IsSide(side))
	{
		return;
	}
	new note[34], label[28], action[16];
	if (tab == ST_TAB_TEAM && page == 0 && !st_is_commander(id))
	{
		new most = get_pcvar_num(g_cv_req_max);
		new bool:waiting = most > 0 && waiting_of(id) >= most;
		st_menu_row(STM_HEAD | STM_GAP, "Vehicles", "");
		new bool:openbuy = open_buy_allowed(id);
		st_menu_row((waiting && !openbuy) ? 0 : (STM_ON | STM_MORE), openbuy ? "Order a vehicle" : "Request a vehicle", (waiting && !openbuy) ? "One waits already" : "",
			openbuy ? "Stand at your side's Vehicle Factory: the pool pays, it is built for you." : "Ask the commander for a vehicle: one click approves it.", "req");
		for (new r = 0; r < SF_REQ; r++)
		{
			if (g_req_used[r] && g_req_by[r] == id)
			{
				formatex(label, charsmax(label), "Asked: %s", g_req_name[r]);
				st_menu_row(0, label, "waiting for the commander", "");
			}
		}
		for (new o = 0; o < SF_ORD; o++)
		{
			if (g_ord_used[o] && g_ord_for[o] == id)
			{
				new left = (g_ord_start[o] > 0.0) ? floatround(g_ord_start[o] + float(g_ord_secs[o]) - get_gametime(), floatround_ceil) : g_ord_secs[o];
				new prog = (g_ord_start[o] > 0.0) ? clamp(100 - 100 * max(left, 0) / max(g_ord_secs[o], 1), 0, 100) : 0;
				formatex(label, charsmax(label), "Yours: %s", g_ord_name[o]);
				formatex(note, charsmax(note), g_ord_start[o] > 0.0 ? "%d s left" : "queued", max(left, 0));
				st_menu_row(0, label, note, "Built at the factory: it is held for you when it rolls out.", "", prog);
			}
		}
		return;
	}
	if (tab == ST_TAB_TEAM && page == SF_MENU_REQUEST)
	{
		new total = lib_count(side);
		for (new idx = 1; idx <= total; idx++)
		{
			menu_design_row(id, idx, true);
		}
		return;
	}
	if (tab != ST_TAB_VEHICLES || !st_is_commander(id))
	{
		return;
	}
	if (page == SF_MENU_ALL)
	{
		new total = lib_count(side);
		for (new idx = 1; idx <= total; idx++)
		{
			menu_design_row(id, idx, false);
		}
		return;
	}
	if (page != 0)
	{
		return; // another plugin's page of the tab (st_vehicles' list of the side's vehicles)
	}
	// the queues
	new facs[16];
	new nf = side_buildings(side, ST_BLD_FACTORY, facs, sizeof facs);
	formatex(note, charsmax(note), "%d factor%s", nf, nf == 1 ? "y" : "ies");
	st_menu_row(STM_HEAD, "Factory queue", note);
	new shown = 0;
	for (new o = 0; o < SF_ORD && shown < 2; o++)   // the page holds twelve rows with Close
	{
		if (!g_ord_used[o] || g_ord_side[o] != side)
		{
			continue;
		}
		new left = (g_ord_start[o] > 0.0) ? floatround(g_ord_start[o] + float(g_ord_secs[o]) - get_gametime(), floatround_ceil) : g_ord_secs[o];
		new prog = (g_ord_start[o] > 0.0) ? clamp(100 - 100 * max(left, 0) / max(g_ord_secs[o], 1), 0, 100) : 0;
		formatex(note, charsmax(note), g_ord_start[o] > 0.0 ? "%d s left" : "waiting", max(left, 0));
		if (g_ord_start[o] > 0.0 && left <= 0 && design_kind(g_ord_d[o]) == ST_BLD_HELIPAD)
		{
			copy(note, charsmax(note), "deck taken");
		}
		new who[32];
		if (g_ord_for[o] && is_user_connected(g_ord_for[o]))
		{
			get_user_name(g_ord_for[o], who, charsmax(who));
			formatex(label, charsmax(label), "%s for %s", g_ord_name[o], who);
		}
		else
		{
			copy(label, charsmax(label), g_ord_name[o]);
		}
		new cancel[16];
		formatex(cancel, charsmax(cancel), "x%d", o);
		st_menu_row(STM_ON | STM_RED | STM_CONFIRM, label, note, "Built one at a time; it rolls out on the pad in front. Cancelled: the price comes back, half once begun.", cancel, prog);
		st_menu_verb("Cancel");
		shown++;
	}
	if (!shown)
	{
		st_menu_row(0, "Nothing in the queue", nf ? "" : "Build a Vehicle Factory", "");
	}
	// the requests
	new waiting = 0;
	for (new r = 0; r < SF_REQ; r++)
	{
		if (g_req_used[r] && g_req_side[r] == side)
		{
			waiting++;
		}
	}
	if (waiting)
	{
		formatex(note, charsmax(note), "%d waiting", waiting);
		st_menu_row(STM_HEAD | STM_GAP, "Requests", note);
		new r = next_request(side);
		if (r >= 0)
		{
			new who[32];
			get_user_name(g_req_by[r], who, charsmax(who));
			formatex(label, charsmax(label), "Approve: %s", g_req_name[r]);
			formatex(note, charsmax(note), "%s  %c%d", who, 0xA2, g_req_cost[r]);
			formatex(action, charsmax(action), "ra%d:%d", r, g_req_by[r]);
			st_menu_row(STM_ON, label, note, "Paid from the pool and built for the player who asked; it is held for them.", action);
			st_menu_verb("Approve");
			formatex(label, charsmax(label), "Deny: %s", g_req_name[r]);
			formatex(action, charsmax(action), "rd%d:%d", r, g_req_by[r]);
			st_menu_row(STM_ON | STM_RED, label, who, "Say no: they are told.", action);
			st_menu_verb("Deny");
		}
	}
	// ordering
	st_menu_row(STM_HEAD | STM_GAP, "Order", "");
	new total = lib_count(side), listed = 0;
	for (new idx = 1; idx <= total && listed < 1; idx++) // one here (the page is full with st_vehicles' "Side's vehicles"); Every design for the rest
	{
		new d[ST_DES_CELLS], name[SF_NAME];
		if (lib_get(side, idx, d, name, charsmax(name)) && design_check(side, d) != ST_DCHK_CHASSIS)
		{
			menu_design_row(id, idx, false);
			listed++;
		}
	}
	st_menu_row(STM_ON | STM_MORE, "Every design", "", "The whole library: the stock designs and your side's saved ones.", "all");
	st_menu_row(STM_ON, "Designer", "", "Chassis, engine, armour and weapons, with the live cost and verdict.", "design");
}

public st_menu_status(id)
{
	if (!active() || !st_is_commander(id))
	{
		return;
	}
	new side = st_side(id), waiting = 0, queued = 0;
	for (new r = 0; r < SF_REQ; r++)
	{
		if (g_req_used[r] && g_req_side[r] == side)
		{
			waiting++;
		}
	}
	for (new o = 0; o < SF_ORD; o++)
	{
		if (g_ord_used[o] && g_ord_side[o] == side)
		{
			queued++;
		}
	}
	if (waiting)
	{
		st_menu_alert(ST_TAB_VEHICLES);
	}
	if (queued)
	{
		new value[16];
		formatex(value, charsmax(value), "%d", queued);
		st_menu_chip(STM_TONE_ACCENT, "QUEUE", value);
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!active() || !may_use(id))
	{
		return;
	}
	new side = st_side(id);
	g_said[id][0] = 0;
	if (tab == -1)
	{
		if (equal(action, "veh"))
		{
			st_menu_open(id, st_is_commander(id) ? ST_TAB_VEHICLES : ST_TAB_TEAM, st_is_commander(id) ? 0 : SF_MENU_REQUEST);
		}
		else if (equal(action, "heli") || equal(action, "gship") || equal(action, "vtol"))
		{
			st_menu_close(id);
			request_named(id, equal(action, "heli") ? "transport" : (equal(action, "vtol") ? "vtol" : "gunship"));
		}
		else if (equal(action, "refit"))
		{
			st_menu_close(id);
			if (ent > 0 && st_vehicle_of(ent))
			{
				refit_at(id, ent);
			}
			else
			{
				refit_open(id);
			}
		}
		return;
	}
	if (equal(action, "req"))
	{
		st_menu_page(id, SF_MENU_REQUEST);
	}
	else if (equal(action, "all"))
	{
		st_menu_page(id, SF_MENU_ALL);
	}
	else if (equal(action, "design"))
	{
		st_menu_close(id);
		designer_open(id, false);
	}
	else if (equal(action, "info"))
	{
		st_menu_note(id, STM_NOTE_PLAIN, "It rolls out on the factory's pad when it is done.");
	}
	else if (action[0] == 'x')
	{
		if (cancel_order(id, str_to_num(action[1])))
		{
			st_menu_note(id, STM_NOTE_DONE, "Order cancelled.");
			st_menu_page(id, 0);
		}
	}
	else if (action[0] == 'o' || action[0] == 'q')
	{
		new idx = str_to_num(action[1]);
		new d[ST_DES_CELLS], name[SF_NAME];
		if (!lib_get(side, idx, d, name, charsmax(name)))
		{
			return;
		}
		if (action[0] == 'o')
		{
			g_said[id][0] = 0;
			g_quiet = true;
			new bool:done = st_is_commander(id) && order_design(id, d, name, 0);
			g_quiet = false;
			if (done)
			{
				st_menu_note(id, STM_NOTE_DONE, "%s ordered, %d s.", name, St_DesignBuildSecs(d, get_pcvar_num(g_cv_slot)));   // the page stays: another can follow
			}
			else
			{
				st_menu_note(id, STM_NOTE_REFUSED, "%s", g_said[id][0] ? g_said[id] : "It could not be ordered.");
			}
		}
		else if (request_add(id, d, name, 0))
		{
			if (open_buy_allowed(id))
			{
				st_menu_note(id, STM_NOTE_DONE, "%s ordered, %d s.", name, St_DesignBuildSecs(d, get_pcvar_num(g_cv_slot)));
			}
			else
			{
				st_menu_note(id, STM_NOTE_DONE, "Asked for a %s: the commander is told.", name);
			}
		}
		else if (open_buy_allowed(id))
		{
			st_menu_note(id, STM_NOTE_REFUSED, "%s", g_said[id][0] ? g_said[id] : "It could not be ordered.");
		}
	}
	else if (action[0] == 'r' && (action[1] == 'a' || action[1] == 'd'))
	{
		new colon = contain(action, ":");
		new r = str_to_num(action[2]);
		if (colon < 0 || r < 0 || r >= SF_REQ || !g_req_used[r] || g_req_by[r] != str_to_num(action[colon + 1]))
		{
			st_menu_note(id, STM_NOTE_REFUSED, "That request is gone.");
			return;
		}
		g_quiet = true;
		new done = answer(id, r, action[1] == 'a' ? ST_ANSWER_APPROVE : ST_ANSWER_DENY);
		g_quiet = false;
		if (done)
		{
			st_menu_note(id, STM_NOTE_DONE, action[1] == 'a' ? "Approved: it is queued." : "Denied.");
		}
		else
		{
			st_menu_note(id, STM_NOTE_REFUSED, "%s", g_said[id][0] ? g_said[id] : "It could not be approved.");
		}
	}
	#pragma unused page
}

/// E on the side's factory or depot, or on a vehicle standing on a pad: the vehicles, the requests, the refit.
/// A Helipad's E menu: one row for a flying stock design (as .request does it), with its price or why not. Not offered: no row.
helipad_row(id, side, design, const what[], const action[])
{
	new d[ST_DES_CELLS], name[SF_NAME];
	if (!lib_get(side, design, d, name, charsmax(name)) || !des_chassis(side, d[ST_DES_CHASSIS]))
	{
		return;
	}
	new label[32], note[24], bool:ok = false;
	formatex(label, charsmax(label), "%s %s", (st_is_commander(id) || open_buy_allowed(id)) ? "Order" : "Request", what);
	new check = design_check(side, d);
	if (check == ST_DCHK_RESEARCH)
	{
		copy(note, charsmax(note), "needs research");
	}
	else if (check != ST_DCHK_OK)
	{
		copy(note, charsmax(note), "not here");
	}
	else if (!cap_ok(side, d[ST_DES_CHASSIS]))
	{
		copy(note, charsmax(note), "no more allowed");
	}
	else
	{
		formatex(note, charsmax(note), "%c%d", 0xA2, design_cost(d));
		ok = true;
	}
	st_menu_row(ok ? STM_ON : 0, label, note, "", action);
}

public st_menu_ctx(id, ent, kind)
{
	if (!active() || ent <= 0)
	{
		return;
	}
	new side = st_side(id);
	if (kind == ST_CTX_BUILDING)
	{
		new k = pev(ent, pev_iuser1);
		if (k == ST_KIND_FACTORY || k == ST_KIND_HELIPAD)
		{
			st_menu_row(STM_ON | STM_MORE, st_is_commander(id) ? "Vehicles" : (open_buy_allowed(id) ? "Order a vehicle" : "Request a vehicle"), "", "", "veh");
		}
		if (k == ST_KIND_HELIPAD && (St_IsSide(side)))
		{
			helipad_row(id, side, ST_STOCK_TRANSPORT, "helicopter", "heli");
			helipad_row(id, side, ST_STOCK_GUNSHIP, "gunship", "gship");
			if (chassis_offered(side, ST_CH_VTOL))
			{
				helipad_row(id, side, ST_STOCK_VTOL, "VTOL gunship", "vtol");
			}
		}
		if (k == ST_KIND_FACTORY || k == ST_KIND_DEPOT || k == ST_KIND_HELIPAD)
		{
			new v = refit_target(id);
			st_menu_row(v ? (STM_ON | STM_MORE) : 0, "Refit a vehicle", v ? "" : "Park it on the pad", "", "refit");
		}
	}
	else if (kind == ST_CTX_VEHICLE && pev(ent, pev_team) == side && on_pad(ent, side))
	{
		st_menu_row(STM_ON | STM_MORE, "Refit", "on the pad", "", "refit");
	}
}

/* ---- the AI commander at the factory (3.8; st_aicmdr.amxx): the side's designs as data, its orders, its answers. The rules, prices and
 * caps are a human commander's (order_why, the respawn reserve); nothing here works for a side whose chair the AI does not hold. ---- */

/// The AI's order of a design, paid from its side's pool, for requester (0: the side's own). ST_FAC_OK, or why not.
ai_buy(side, const d[], const name[], requester)
{
	if (!in_play() || (!St_IsSide(side)) || !st_ai_commander(side))
	{
		return ST_FAC_COMMANDER;
	}
	new fac;
	new why = order_why(side, d, fac);
	if (why != ST_FAC_OK)
	{
		return why;
	}
	new cost = design_cost(d);
	if (!st_ai_spend(side, cost))
	{
		return ST_FAC_CREDITS;
	}
	new o = queue_add(side, fac, d, name, requester, cost, St_DesignBuildSecs(d, get_pcvar_num(g_cv_slot)), false);
	if (o < 0)
	{
		st_pool_add(side, cost);
		return ST_FAC_QUEUE;
	}
	g_ord_sup[o] = sup_price(d);
	if (g_ord_sup[o] > 0)
	{
		st_supply_take(side, fac, g_ord_sup[o]);
	}
	if (requester)
	{
		new who[32];
		get_user_name(requester, who, charsmax(who));
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Vehicle ordered", "", "The AI commander ordered a %s for %s (%d credits, %d s).", name, who, cost, g_ord_secs[o]);
	}
	else
	{
		st_notify(ST_TO_SIDE(side), ST_NK_FACTORY, ST_NL_INFO, side, "Vehicle ordered", "", "The AI commander ordered a %s (%d credits, %d s).", name, cost, g_ord_secs[o]);
	}
	return ST_FAC_OK;
}

/// st_ai_design_count(side): the stock designs and the side's library.
public nat_ai_design_count(plugin, params)
{
	return active() ? lib_count(get_param(1)) : 0;
}

/// st_ai_design(side, n, name[], len, &chassis, &cost, &have, &queued): design n (1 and up); have: of its chassis, standing or in
/// production; queued: every order of the side not rolled out. ST_FAC_OK when it could be ordered but for the credits, else why not.
public nat_ai_design(plugin, params)
{
	new side = get_param(1), d[ST_DES_CELLS], name[SF_NAME];
	if (!active() || !lib_get(side, get_param(2), d, name, charsmax(name)))
	{
		return ST_FAC_DESIGN;
	}
	new count, tanks, total, queued = 0, fac;
	side_counts(side, d[ST_DES_CHASSIS], count, tanks, total);
	for (new o = 0; o < SF_ORD; o++)
	{
		if (g_ord_used[o] && g_ord_side[o] == side)
		{
			queued++;
		}
	}
	set_string(3, name, get_param(4));
	set_param_byref(5, d[ST_DES_CHASSIS]);
	set_param_byref(6, design_cost(d));
	set_param_byref(7, count);
	set_param_byref(8, queued);
	return order_why(side, d, fac);
}

/// st_ai_order(side, n): the AI orders design n. ST_FAC_OK, or why not.
public nat_ai_order(plugin, params)
{
	new side = get_param(1), d[ST_DES_CELLS], name[SF_NAME];
	if (!active() || !lib_get(side, get_param(2), d, name, charsmax(name)))
	{
		return ST_FAC_DESIGN;
	}
	return ai_buy(side, d, name, 0);
}

/// st_ai_order_for(side, n, armour, air, foot, money, name[], len, &cost): the AI orders design n, a stock one fitted for the enemy it has met
/// (St_FitFor) when customising is on, the parts are researched and it costs no more than money; else as it is. A saved design is a person's: as it is.
/// st_ai_smoke 1: with smoke launchers when it can carry and pay them too.
public nat_ai_order_for(plugin, params)
{
	new side = get_param(1), n = get_param(2), d[ST_DES_CELLS], name[SF_NAME], count, tanks, total;
	if (!active() || !lib_get(side, n, d, name, charsmax(name)))
	{
		return ST_FAC_DESIGN;
	}
	if (n <= ST_STOCKS)
	{
		side_counts(side, d[ST_DES_CHASSIS], count, tanks, total);
		new fit = St_FitFor(count, get_param(3), get_param(4), get_param(5)), f[ST_DES_CELLS], why;
		new mask = st_research_mask(side), bool:fitted, bool:smoke = get_cvar_num("st_ai_smoke") > 0;
		for (new pass = smoke ? 0 : 1; pass < 3; pass++)   // fitted with smoke, fitted, the stock one with smoke
		{
			St_DesignCopy(f, d);
			fitted = pass < 2 && St_FitDesign(f, fit, mask);
			new bool:other = pass == 1 ? fitted : (smoke && St_FitSmoke(f, mask));
			if (!other || design_check(side, f) != ST_DCHK_OK || design_cost(f) > get_param(6))
			{
				continue;
			}
			new fname[SF_NAME];
			formatex(fname, charsmax(fname), "%s (%s)", name, !fitted ? "smoke" : (fit == ST_FIT_TANKS ? "anti-tank" : (fit == ST_FIT_AIR ? "anti-air" : "infantry")));
			why = ai_buy(side, f, fname, 0);
			if (why == ST_FAC_OK)
			{
				set_string(7, fname, get_param(8));
				set_param_byref(9, design_cost(f));
				return why;
			}
		}
	}
	set_string(7, name, get_param(8));
	set_param_byref(9, design_cost(d));
	return ai_buy(side, d, name, 0);
}

/// st_ai_answer(side, n, answer): the AI answers its side's n-th waiting request (ST_ANSWER_DENY, _APPROVE). 1 when it was answered; an
/// approval that cannot be built now stays waiting. A refit is turned down: its player pays nothing and may ask a human commander.
public nat_ai_answer(plugin, params)
{
	new side = get_param(1), how = get_param(3);
	if (!active() || (!St_IsSide(side)) || !st_ai_commander(side))
	{
		return 0;
	}
	new r = nth_request(side, get_param(2));
	if (r < 0)
	{
		return 0;
	}
	new by = g_req_by[r], bool:here = is_user_connected(by) != 0;
	if (how == ST_ANSWER_DENY || g_req_refit[r])
	{
		g_req_used[r] = false;
		if (here)
		{
			st_notify(by, ST_NK_REQUEST, ST_NL_WARN | ST_NF_PERSONAL, 0, "Request denied", "", "The AI commander turned down your request for %s.", g_req_name[r]);
		}
		return 1;
	}
	new d[ST_DES_CELLS], name[SF_NAME];
	St_DesignCopy(d, g_req_d[r]);
	copy(name, charsmax(name), g_req_name[r]);
	if (ai_buy(side, d, name, here ? by : 0) != ST_FAC_OK)
	{
		return 0;
	}
	g_req_used[r] = false;
	return 1;
}
