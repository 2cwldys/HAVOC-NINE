/*
 * st_supply.sma -- STRATEGY: the supply system (STRATEGY.txt 11.5; include\st_supply.inc the rules).
 *
 * A side starts with its home stock full. Only finished SUPPLY DEPOTS make supplies after that (st_supply_depot_rate): an outlying
 * one into its own store, one inside the home base into the home stock. A PLACE is a barracks, a vehicle factory, a helipad or a
 * depot: one inside the home base draws from the home stock, every other has its own. A respawn takes one from its barracks (and no credits), a vehicle
 * takes its price from the place that builds it (beside its credits). Supply trucks load at home (or where they are sent from) and unload
 * at a place; a soldier drives one while no player does, to the place that needs it most or to the one ordered.
 * ts_strategy.amxx does the spawning (st_spawn_supply, the forward st_supply_spent); st_factory.amxx asks for a vehicle's price here
 * (st_supply_check, _take, _give). st_supply 0 (the default): none of this.
 */
#include <amxmodx>
#include <fakemeta>
#include <st_api>
#include <st_field>
#include <st_menu>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search
#include <st_side>
#include <st_supply>
#include <h9_uinfo>    // the one-flag userinfo keys (h9_uinfo_get)

#define PLUGIN  "ST Supply"
#define VERSION "0.2"
#define AUTHOR  "tsm"

#define SP_TR      4         // truck slots a side: slot 0 the free one, the rest bought
#define SP_PLACES  (ST_MAX_BUILDINGS + 1)
#define SP_DEPOT_MODEL "models/h9/strategy/st_supplydepot.mdl"
#define SP_LANE     179.0    // the lorry lane's middle, in front of a depot
#define SP_LANE_CLEAR 200.0  // another vehicle this near it: the lane is taken
#define SP_NEAR    500.0     // a truck this near a place loads or unloads there
#define SP_STILL   20.0      // units a second: standing
#define SP_AI_WAIT 5         // seconds an empty-seated truck stands before a soldier takes the wheel
#define SP_STUCK   20        // seconds without getting on before an AI truck is sent again
#define SP_ORDER   180.0     // seconds an order lasts
#define SP_DANGER  60.0      // seconds a danger word lasts
#define SP_BUCKETS 6         // of 30 s each: what a place used lately
#define SP_NAME     48
#define SP_ROWS     40       // places in one side's supply list (the home stock with them)
#define SP_ROW      6        // place, amount, cap, bits, rate, depot
#define SP_CRATES   24       // crates lying at once (lost cargo and what was put down by hand)
#define SP_CRATE_USE 110.0   // the use key on a crate: this near, and looked at
#define SP_VIA_NEAR 600.0    // st_supply_via: the way point is passed this near
#define SP_HOLD_DRIVE 300.0  // a lorry unloaded or filled by hand does nothing by itself until it has driven this far
#define SP_HOLD_AI  90       // seconds after which an AI lorry that has not moved does so again
#define SP_CRATE_REACH 200.0 // a standing supply truck this near loads one
#define SP_CRATE_SEE 1500.0  // an enemy of its owners this near, with a clear line, has found it
#define SP_CRATE_DANGER 1000.0 // an AI truck does not fetch one with an enemy this near
#define SP_CRATE_MODEL "models/h9/strategy/st_supplycrate.mdl"
#define SP_CRATE_STANDIN "models/h9/cargo_crate.mdl"
#define OP_SUPPLY    11      // H9StRadar's ops of this plugin (the bytes: STRATEGY.txt 8.19)
#define OP_SUPTRUCKS 12
#define OP_SUPCRATES 13

new g_cv_on, g_cv_rate, g_cv_zone_pct, g_cv_home_cap, g_cv_home_start, g_cv_home_radius, g_cv_bar_cap, g_cv_bar_start;
new g_cv_place_cap, g_cv_place_start, g_cv_truck_cap, g_cv_load_rate, g_cv_truck_respawn, g_cv_truck_type, g_cv_truck_cost, g_cv_truck_max;
new g_cv_ai, g_cv_vehicles, g_cv_price[ST_VEH_TYPES + 1];
new g_cv_depot_cap, g_cv_depot_reach, g_cv_depot_rate;
new g_made[SP_PLACES];                  // what a depot has made of its next whole supply, hundredths
new bool:g_fresh;                       // the first look at the places of a match: what stands then starts full
new bool:g_loading[ST_SIDES + 1][SP_TR];           // standing at a depot it came to empty: it takes on there
new Float:g_told_low[ST_SIDES + 1];                // when the commander was last told to build a depot
new g_depot_side[SP_PLACES];            // a standing depot's side, 0: no depot (its loss is told)

new bool:g_live;                        // the system is running this round
new bool:g_have_menu = true;
new g_maxplayers, g_seconds;
new g_home[ST_SIDES + 1];                          // hundredths of a supply at each side's home
new Float:g_home_at[ST_SIDES + 1][3];
new bool:g_home_known[ST_SIDES + 1];
new g_stock[SP_PLACES];                 // an outlying place's supplies; -1 none of its own
new bool:g_warned[SP_PLACES];
new g_used[SP_PLACES][SP_BUCKETS];
new g_danger[ST_SIDES + 1][SP_PLACES];
new Float:g_danger_until[ST_SIDES + 1][SP_PLACES];
new Float:g_truck_back[ST_SIDES + 1];              // when the free truck is given again
new g_fw_delivered, g_fw_lost;

// names, the clients' lists, lost cargo
new g_pname[SP_PLACES][SP_NAME];        // each place as the notices call it
new g_cv_drop_pct, g_cv_drop_secs, g_cv_crate_fetch;
new g_msg;                              // H9StRadar (st_radar's), 0 when it is not there
new g_rows[ST_SIDES + 1][SP_ROWS][SP_ROW], g_nrows[ST_SIDES + 1];
new bool:g_rows_changed[ST_SIDES + 1];
new g_row_side[MAX_PLAYERS + 1];        // the side whose list a player's game has, 0 none
new g_trk_side[MAX_PLAYERS + 1], g_crate_side[MAX_PLAYERS + 1];   // ... and whose trucks and crates it was last sent any of
new Float:g_click[MAX_PLAYERS + 1];
new g_crate_model[64];
new g_crate[SP_CRATES], g_cr_amount[SP_CRATES], g_cr_side[SP_CRATES], g_cr_secs[SP_CRATES], g_cr_seen[SP_CRATES];
new bool:g_cr_hand[SP_CRATES], g_cr_age[SP_CRATES];   // put down by hand, and how long ago
new g_hold[ST_SIDES + 1][SP_TR];                   // seconds since a lorry was unloaded or filled by hand, 0 not held
new Float:g_hold_at[ST_SIDES + 1][SP_TR][3];
new g_cv_hand_secs, g_cv_hand_wait, g_cv_crate_truck;

// the trucks, by side and slot
new g_hud_hold;   // the line that says what the crate or lorry he looks at holds
new g_truck[ST_SIDES + 1][SP_TR], g_cargo[ST_SIDES + 1][SP_TR], g_driver[ST_SIDES + 1][SP_TR], g_idle[ST_SIDES + 1][SP_TR], g_stuck[ST_SIDES + 1][SP_TR];
new g_moved[ST_SIDES + 1][SP_TR];                  // the second supplies last moved into or out of it, 0 never
new g_spot[ST_SIDES + 1][SP_TR];                   // the next place round it tried for a driver (St_SupplySpotTurn)
new g_goal[ST_SIDES + 1][SP_TR];                   // where the AI was last sent: -1 nowhere, 0 home, else a place (-2 a way point)
new Float:g_via[ST_SIDES + 1][SP_TR][3];           // st_supply_via: a point an AI truck passes first
new Float:g_via_until[ST_SIDES + 1][SP_TR];        // ... until this game time (0 none)
new g_from[ST_SIDES + 1][SP_TR], g_to[ST_SIDES + 1][SP_TR];   // the order: g_to -1 none
new g_amount[ST_SIDES + 1][SP_TR];                 // the order's amount still to unload, 0 as many as fit
new g_given[ST_SIDES + 1][SP_TR], g_at_place[ST_SIDES + 1][SP_TR];   // what it has put down where it stands
new Float:g_until[ST_SIDES + 1][SP_TR];
new Float:g_last[ST_SIDES + 1][SP_TR][3];

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on            = register_cvar("st_supply",                    "0");     // 1: respawns and vehicles need supplies
	g_cv_rate          = register_cvar("st_supply_rate",               "0");     // supplies the home base makes a minute by itself (0: none, only depots)
	g_cv_zone_pct      = register_cvar("st_supply_zone_pct",           "10");    // percent faster for each zone held
	g_cv_home_cap      = register_cvar("st_supply_home_cap",           "200");
	g_cv_home_start    = register_cvar("st_supply_home_start",         "200");   // the home stock as the match starts
	g_cv_home_radius   = register_cvar("st_supply_home_radius",        "2500");  // a place this near home draws from the home stock
	g_cv_bar_cap       = register_cvar("st_supply_barracks_cap",       "30");
	g_cv_bar_start     = register_cvar("st_supply_barracks_start",     "10");    // a new outlying barracks
	g_cv_place_cap     = register_cvar("st_supply_place_cap",          "60");    // an outlying factory or helipad
	g_cv_place_start   = register_cvar("st_supply_place_start",        "20");
	g_cv_depot_cap     = register_cvar("st_supply_depot_cap",          "200");   // what a Supply Depot holds
	g_cv_depot_reach   = register_cvar("st_supply_depot_reach",        "1500");  // the buildings this near it draw from it first
	g_cv_depot_rate    = register_cvar("st_supply_depot_rate",         "12");    // supplies a finished depot makes a minute
	g_cv_truck_cap     = register_cvar("st_supply_truck_cap",          "60");
	g_cv_load_rate     = register_cvar("st_supply_load_rate",          "10");    // supplies a second, loading and unloading
	register_cvar("st_supply_charge_credits", "0");                              // 1: a respawn costs credits as well
	g_cv_truck_respawn = register_cvar("st_supply_truck_respawn",      "90");    // seconds before a lost free truck is back
	g_cv_truck_type    = register_cvar("st_supply_truck_type",         "supply");
	g_cv_truck_cost    = register_cvar("st_supply_truck_cost",         "150");   // credits for another truck
	g_cv_truck_max     = register_cvar("st_supply_truck_max",          "3");     // a side's trucks, the free one with them (at most 4)
	g_cv_ai            = register_cvar("st_supply_ai",                 "1");     // 1: a soldier drives a truck while no player does
	g_cv_vehicles      = register_cvar("st_supply_vehicles",           "1");     // 0: vehicles cost credits only
	g_cv_price[ST_VEH_TANK]    = register_cvar("st_supply_veh_tank",    "20");
	g_cv_price[ST_VEH_APC]     = register_cvar("st_supply_veh_apc",     "10");
	g_cv_price[ST_VEH_BUGGY]   = register_cvar("st_supply_veh_buggy",   "5");
	g_cv_price[ST_VEH_ARTY]    = register_cvar("st_supply_veh_arty",    "15");
	g_cv_price[ST_VEH_HELI]    = register_cvar("st_supply_veh_heli",    "20");
	g_cv_price[ST_VEH_WALKER]  = register_cvar("st_supply_veh_walker",  "15");
	g_cv_price[ST_VEH_GUNSHIP] = register_cvar("st_supply_veh_gunship", "25");
	g_cv_price[ST_VEH_VTOL]    = register_cvar("st_supply_veh_vtol",    "30");
	g_cv_drop_pct      = register_cvar("st_supply_drop_pct",           "50");    // percent of a destroyed truck's load left as crates
	g_cv_drop_secs     = register_cvar("st_supply_drop_secs",          "120");   // seconds the crates lie
	g_cv_crate_fetch   = register_cvar("st_supply_crate_fetch",        "2500");  // an empty AI truck goes for a safe crate this near (0 never)
	g_cv_hand_secs     = register_cvar("st_supply_hand_secs",          "600");   // seconds crates put down by hand lie
	g_cv_hand_wait     = register_cvar("st_supply_hand_wait",          "300");   // seconds AI lorries leave their own side's hand-placed crates alone
	g_cv_crate_truck   = register_cvar("st_supply_crate_truck",        "400");   // the use key on a crate loads the own lorry this near it
	register_forward(FM_PlayerPreThink, "fw_prethink");
	register_clcmd("st_sup_send", "cmd_send", -1, "<place> - the commander: a supply truck to this place");
	g_maxplayers = get_maxplayers();
	register_clcmd("st_supply_buytruck", "cmd_buytruck", -1, "- the commander: another supply truck");
}

public plugin_precache()
{
	new map[32];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6))
	{
		return;
	}
	g_msg = engfunc(EngFunc_RegUserMsg, "H9StRadar", -1);   // st_radar's: the same number for the same name
	copy(g_crate_model, charsmax(g_crate_model), file_exists(SP_CRATE_MODEL) ? SP_CRATE_MODEL : SP_CRATE_STANDIN);
	if (file_exists(g_crate_model))
	{
		precache_model(g_crate_model);
	}
	else
	{
		g_crate_model[0] = 0;
	}
}

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_supply");
	register_native("st_supply_info", "nat_info");
	register_native("st_supply_barracks", "nat_barracks");
	register_native("st_supply_places", "nat_places");
	register_native("st_supply_place", "nat_place");
	register_native("st_supply_trucks", "nat_trucks");
	register_native("st_supply_truck", "nat_truck");
	register_native("st_supply_order", "nat_order");
	register_native("st_supply_truck_buy", "nat_truck_buy");
	register_native("st_supply_danger", "nat_danger");
	register_native("st_supply_via", "nat_via");
	register_native("st_supply_price", "nat_price");
	register_native("st_supply_check", "nat_check");
	register_native("st_supply_take", "nat_take");
	register_native("st_supply_give", "nat_give");
	register_native("st_supply_from", "nat_from");
	register_native("st_supply_crates", "nat_crates");
	register_native("st_supply_crate", "nat_crate");
}

public native_filter(const name[], index, trap)
{
	if (equal(name, "st_menu_", 8))
	{
		g_have_menu = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_cfg()
{
	g_hud_hold = CreateHudSyncObj();
	g_fw_delivered = CreateMultiForward("st_supply_delivered", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_lost = CreateMultiForward("st_supply_truck_lost", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_CELL);
	new map[32];
	get_mapname(map, charsmax(map));
	if (equali(map, "h9_st_", 6))
	{
		set_task(1.0, "task_second", 83201, _, _, "b");
		set_task(0.4, "task_prompt", 83202, _, _, "b");
	}
}

bool:good_side(side)
{
	return St_IsSide(side);
}

/* ---- the places -------------------------------------------------------------------------------------------------- */

bool:at_home(side, const Float:at[3])
{
	new Float:dx = at[0] - g_home_at[side][0], Float:dy = at[1] - g_home_at[side][1];
	new Float:r = get_pcvar_float(g_cv_home_radius);
	return g_home_known[side] && dx * dx + dy * dy <= r * r;
}

/// Building p as a place: a standing barracks, factory, helipad or Supply Depot.
bool:place_info(p, &side, &kind, &ent, &bool:ready, Float:at[3])
{
	new bool:alive;
	if (p < 1 || p > ST_MAX_BUILDINGS || p > st_building_max() || !st_building_info(p, side, ent, kind, alive, ready))
	{
		return false;
	}
	if (!alive || !good_side(side) || ent <= 0 || !pev_valid(ent)
		|| (kind != ST_BLD_BARRACKS && kind != ST_BLD_FACTORY && kind != ST_BLD_HELIPAD && kind != ST_BLD_SUPPLYDEPOT))
	{
		return false;
	}
	pev(ent, pev_origin, at);
	return true;
}

place_of_ent(ent)
{
	new most = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new p = 1; p <= most; p++)
	{
		new side, kind, e, bool:ready, Float:at[3];
		if (place_info(p, side, kind, e, ready, at) && e == ent)
		{
			return p;
		}
	}
	return 0;
}

/// The home stock's cap, the home base's finished depots with it.
home_cap(side)
{
	new n = 0;
	for (new p = 1; p < SP_PLACES; p++)
	{
		new s, kind, ent, bool:ready, Float:at[3];
		if (place_info(p, s, kind, ent, ready, at) && kind == ST_BLD_SUPPLYDEPOT && s == side && ready && at_home(side, at))
		{
			n++;
		}
	}
	return St_SupplyHomeCap(get_pcvar_num(g_cv_home_cap), n, get_pcvar_num(g_cv_depot_cap));
}

/// The outlying depot a building at `at` draws from: the nearest in reach that has any (empty_too: any at all), 0 none.
depot_of(side, const Float:at[3], bool:empty_too = false)
{
	new best = 0, Float:reach = get_pcvar_float(g_cv_depot_reach);
	for (new p = 1; p < SP_PLACES; p++)
	{
		new s, kind, ent, bool:ready, Float:o[3];
		if (g_stock[p] < 0 || (!g_stock[p] && !empty_too) || !place_info(p, s, kind, ent, ready, o)
			|| kind != ST_BLD_SUPPLYDEPOT || s != side || !ready)
		{
			continue;
		}
		new Float:d = get_distance_f(at, o);
		if (d <= reach)
		{
			reach = d;
			best = p;
		}
	}
	return best;
}

place_cap(side, kind, const Float:at[3])
{
	if (at_home(side, at))
	{
		return home_cap(side);
	}
	if (kind == ST_BLD_SUPPLYDEPOT)
	{
		return get_pcvar_num(g_cv_depot_cap);
	}
	return get_pcvar_num(kind == ST_BLD_BARRACKS ? g_cv_bar_cap : g_cv_place_cap);
}

stock_of(side, p, const Float:at[3])
{
	return at_home(side, at) ? g_home[side] / ST_SUP_PART : max(g_stock[p], 0);
}

used_of(p)
{
	new n = 0;
	for (new k = 0; k < SP_BUCKETS; k++)
	{
		n += g_used[p][k];
	}
	return n;
}

danger_of(side, p)
{
	return (get_gametime() < g_danger_until[side][p]) ? g_danger[side][p] : 0;
}

/* ---- names ------------------------------------------------------------------------------------------------------- */

/// Where a point is, as the side says it: "home", else the nearest zone's name.
spot_name(side, const Float:at[3], out[], len)
{
	copy(out, len, "home");
	if (at_home(side, at))
	{
		return;
	}
	new n = st_zone_count(), Float:best = 0.0;
	for (new z = 1; z <= n; z++)
	{
		new name[32], Float:o[3], Float:r, Float:height, base, start;
		if (!st_zone_info(z, name, charsmax(name), o, r, height, base, start))
		{
			continue;
		}
		new Float:d = (o[0] - at[0]) * (o[0] - at[0]) + (o[1] - at[1]) * (o[1] - at[1]);
		if (best == 0.0 || d < best)
		{
			best = d;
			copy(out, len, name);
		}
	}
}

/// Every place's name for the notices: "Barracks at Tailings", "Barracks 2 at Tailings" where two of a side would read the same.
name_places()
{
	static spot[SP_PLACES][32], sides[SP_PLACES], kinds[SP_PLACES];
	for (new p = 1; p < SP_PLACES; p++)
	{
		new side, kind, ent, bool:ready, Float:at[3];
		if (!place_info(p, side, kind, ent, ready, at))
		{
			sides[p] = 0;   // its name stays for the word that it was lost
			continue;
		}
		sides[p] = side;
		kinds[p] = kind;
		spot_name(side, at, spot[p], charsmax(spot[]));
	}
	for (new p = 1; p < SP_PLACES; p++)
	{
		if (!sides[p])
		{
			continue;
		}
		new before = 0, same = 0;
		for (new q = 1; q < SP_PLACES; q++)
		{
			if (sides[q] == sides[p] && kinds[q] == kinds[p] && equal(spot[q], spot[p]))
			{
				same++;
				before += (q < p) ? 1 : 0;
			}
		}
		new word[20];
		copy(word, charsmax(word), kinds[p] == ST_BLD_BARRACKS ? "Barracks" : (kinds[p] == ST_BLD_FACTORY ? "Vehicle factory"
			: (kinds[p] == ST_BLD_HELIPAD ? "Helipad" : "Supply depot")));
		if (same > 1)
		{
			formatex(g_pname[p], SP_NAME - 1, "%s %d at %s", word, before + 1, spot[p]);
		}
		else
		{
			formatex(g_pname[p], SP_NAME - 1, "%s at %s", word, spot[p]);
		}
	}
}

/// What the side's other trucks are already taking there.
coming_to(side, p, skip)
{
	new n = 0;
	for (new k = 0; k < SP_TR; k++)
	{
		if (k != skip && g_truck[side][k] && (g_to[side][k] == p || (g_to[side][k] < 0 && g_goal[side][k] == p)))
		{
			n += g_cargo[side][k];
		}
	}
	return n;
}

/* ---- the second ---------------------------------------------------------------------------------------------------- */

find_homes()
{
	new n = st_zone_count();
	for (new z = 1; z <= n; z++)
	{
		new name[32], Float:o[3], Float:r, Float:height, base, start;
		if (st_zone_info(z, name, charsmax(name), o, r, height, base, start) && good_side(base))
		{
			g_home_at[base] = o;
			g_home_known[base] = true;
		}
	}
}

zones_held(side)
{
	new n = st_zone_count(), held = 0;
	for (new z = 1; z <= n; z++)
	{
		if (st_zone_owner(z) == side)
		{
			held++;
		}
	}
	return held;
}

reset()
{
	for (new side = 1; side <= St_Sides(); side++)
	{
		g_home[side] = get_pcvar_num(g_cv_home_start) * ST_SUP_PART;
		for (new k = 0; k < SP_TR; k++)
		{
			truck_clear(side, k);
		}
		g_truck_back[side] = 0.0;
		g_told_low[side] = 0.0;
		g_home_known[side] = false;
		for (new p = 0; p < SP_PLACES; p++)
		{
			g_danger_until[side][p] = 0.0;
		}
	}
	for (new p = 0; p < SP_PLACES; p++)
	{
		g_stock[p] = -1;
		g_warned[p] = false;
		g_depot_side[p] = 0;
		for (new k = 0; k < SP_BUCKETS; k++)
		{
			g_used[p][k] = 0;
		}
	}
	g_fresh = true;
	crates_clear();
	find_homes();
}

truck_clear(side, k)
{
	g_truck[side][k] = 0;
	g_loading[side][k] = false;
	g_moved[side][k] = 0;
	g_hold[side][k] = 0;
	g_cargo[side][k] = 0;
	g_driver[side][k] = 0;
	g_idle[side][k] = 0;
	g_stuck[side][k] = 0;
	g_goal[side][k] = -1;
	g_to[side][k] = -1;
	g_from[side][k] = 0;
	g_amount[side][k] = 0;
	g_given[side][k] = 0;
	g_at_place[side][k] = 0;
}

/// Off again (the cvar, or the round over): every barracks without a limit, the AI's soldiers out.
stand_down()
{
	g_live = false;
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		st_spawn_supply(h, -1, false);
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		for (new k = 0; k < SP_TR; k++)
		{
			driver_out(side, k);
		}
	}
	crates_clear();
	for (new id = 1; id <= g_maxplayers; id++)
	{
		lists_clear(id);
	}
}

public task_second()
{
	new bool:on = get_pcvar_num(g_cv_on) != 0 && st_active() && st_phase() == ST_PHASE_PLAY;
	if (!on)
	{
		if (g_live)
		{
			stand_down();
		}
		return;
	}
	if (!g_live)
	{
		g_live = true;
		reset();
	}
	if (++g_seconds % 30 == 0)
	{
		new slot = (g_seconds / 30) % SP_BUCKETS;
		for (new p = 0; p < SP_PLACES; p++)
		{
			g_used[p][slot] = 0;
		}
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		g_home[side] = min(g_home[side] + St_SupplyMade(1000, get_pcvar_num(g_cv_rate), zones_held(side), get_pcvar_num(g_cv_zone_pct)),
			home_cap(side) * ST_SUP_PART);
	}
	name_places();
	places_tick();
	g_fresh = false;
	for (new side = 1; side <= St_Sides(); side++)
	{
		tell_low(side);
	}
	spawns_tick();
	for (new side = 1; side <= St_Sides(); side++)
	{
		if (!g_truck[side][0])
		{
			truck_give(side, 0);
		}
		for (new k = 0; k < SP_TR; k++)
		{
			truck_tick(side, k);
		}
	}
	crates_tick();
	lists_tick();
}

/// Every outlying place's stock: a new one starts with some; a low barracks is told once.
places_tick()
{
	for (new p = 1; p < SP_PLACES; p++)
	{
		new side, kind, ent, bool:ready, Float:at[3];
		new bool:there = place_info(p, side, kind, ent, ready, at);
		if (g_depot_side[p] && (!there || kind != ST_BLD_SUPPLYDEPOT))
		{
			st_notify(ST_TO_SIDE(g_depot_side[p]), ST_NK_RESPAWN, ST_NL_ALERT, g_depot_side[p], "Supply depot lost", "", "%s was destroyed, and what it held with it.", g_pname[p]);
			g_depot_side[p] = 0;
			g_stock[p] = -1;
		}
		if (!there || at_home(side, at))
		{
			g_stock[p] = -1;
			if (there && ready && kind == ST_BLD_SUPPLYDEPOT)
			{
				// a home depot fills the home stock and keeps none of its own
				g_depot_side[p] = side;
				depot_make(side, p, ent, true);
				depot_look(ent, g_home[side] / ST_SUP_PART, home_cap(side));
			}
			continue;
		}
		if (!ready)
		{
			continue;
		}
		new cap = place_cap(side, kind, at);
		if (kind == ST_BLD_SUPPLYDEPOT)
		{
			if (g_stock[p] < 0)
			{
				g_stock[p] = g_fresh ? cap : 0;   // a new one is empty: it makes its own
				g_made[p] = 0;
				g_warned[p] = true;
			}
			g_depot_side[p] = side;
			if (g_stock[p] > cap / 5)
			{
				g_warned[p] = false;
			}
			else if (!g_warned[p])
			{
				g_warned[p] = true;
				st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_WARN, side, "Depot low", "", "%s is low: %d of %d.", g_pname[p], g_stock[p], cap);
			}
			depot_make(side, p, ent, false);
			depot_look(ent, g_stock[p], cap);
			continue;
		}
		if (g_stock[p] < 0)
		{
			g_stock[p] = g_fresh ? cap : min(get_pcvar_num(kind == ST_BLD_BARRACKS ? g_cv_bar_start : g_cv_place_start), cap);
			g_warned[p] = false;
		}
		if (g_stock[p] > cap / 5)
		{
			g_warned[p] = false;
		}
		else if (!g_warned[p] && kind == ST_BLD_BARRACKS)
		{
			g_warned[p] = true;
			st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_WARN, side, "Barracks low", "", "%s is low: %d of %d.", g_pname[p], g_stock[p], cap);
		}
	}
}

/// A finished depot's second of making: into its own store, or the home stock; none while it is full or being razed.
depot_make(side, p, ent, bool:home)
{
	if (pev(ent, pev_iuser2) == ST_BSTATE_RAZING)
	{
		return;
	}
	new made = St_SupplyMade(1000, get_pcvar_num(g_cv_depot_rate), zones_held(side), get_pcvar_num(g_cv_zone_pct));
	if (home)
	{
		g_home[side] = min(g_home[side] + made, home_cap(side) * ST_SUP_PART);
		return;
	}
	new cap = get_pcvar_num(g_cv_depot_cap);
	if (g_stock[p] >= cap)
	{
		g_made[p] = 0;
		return;
	}
	g_made[p] += made;
	g_stock[p] = min(g_stock[p] + g_made[p] / ST_SUP_PART, cap);
	g_made[p] %= ST_SUP_PART;
}

/// The depot model's goods as its stock stands: body 0 empty, 1 to 3 by thirds. A stand-in model is left alone.
depot_look(ent, stock_now, cap)
{
	new model[64];
	pev(ent, pev_model, model, charsmax(model));
	if (!equali(model, SP_DEPOT_MODEL))
	{
		return;
	}
	new level = St_SupplyLoad(stock_now, cap);
	if (pev(ent, pev_body) != level)
	{
		set_pev(ent, pev_body, level);
	}
}

/// The side's commander, when his home stock is low and he has no depot: told now and then.
tell_low(side)
{
	if (g_home[side] / ST_SUP_PART * 4 >= get_pcvar_num(g_cv_home_cap) || get_gametime() < g_told_low[side])
	{
		return;
	}
	for (new p = 1; p < SP_PLACES; p++)
	{
		new s, kind, ent, bool:ready, Float:at[3];
		if (place_info(p, s, kind, ent, ready, at) && s == side && kind == ST_BLD_SUPPLYDEPOT)
		{
			return;
		}
	}
	new id = st_commander(side);
	if (id > 0 && id <= g_maxplayers && is_user_connected(id))
	{
		g_told_low[side] = get_gametime() + 90.0;
		st_notify(id, ST_NK_RESPAWN, ST_NL_WARN, side, "Supplies low", "", "Supplies at home are running low (%d): research Logistics Management and build a Supply Depot.", g_home[side] / ST_SUP_PART);
	}
}

/// A depot of the side within reach of a point, at home or not: its entity, 0 none.
depot_by(side, const Float:at[3])
{
	for (new p = 1; p < SP_PLACES; p++)
	{
		new s, kind, ent, bool:ready, Float:o[3];
		if (place_info(p, s, kind, ent, ready, o) && s == side && kind == ST_BLD_SUPPLYDEPOT && ready && get_distance_f(at, o) <= SP_NEAR)
		{
			return ent;
		}
	}
	return 0;
}

/// A point in a depot's own frame (ahead, left), over its floor.
depot_point(ent, Float:ahead, Float:left, Float:out[3])
{
	new Float:o[3], Float:a[3];
	pev(ent, pev_origin, o);
	pev(ent, pev_angles, a);
	new Float:c = floatcos(a[1], degrees), Float:s = floatsin(a[1], degrees);
	out[0] = o[0] + ahead * c - left * s;
	out[1] = o[1] + ahead * s + left * c;
	out[2] = o[2] + 40.0;
}

/// The lorry lane alongside a depot's dock is free of other vehicles.
bool:lane_free(const Float:lane[3], veh)
{
	new most = st_vehicle_max();
	for (new h = 1; h <= most; h++)
	{
		new ent, type, s, bool:alive, crew, Float:hp, Float:hpmax, Float:o[3];
		if (st_vehicle_info(h, ent, type, s, alive, crew, hp, hpmax) && ent != veh && pev_valid(ent))
		{
			pev(ent, pev_origin, o);
			if (get_distance_f(o, lane) < SP_LANE_CLEAR)
			{
				return false;
			}
		}
	}
	return true;
}

/// Every barracks spawn point's stock told to the spawning.
spawns_tick()
{
	new bool:free = st_supplies_pay();
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		new side, kind, bool:ready, Float:at[3];
		if (!st_spawn_info(h, side, kind, ready, at) || kind != ST_SPAWN_BARRACKS || !good_side(side))
		{
			continue;
		}
		if (at_home(side, at))
		{
			st_spawn_supply(h, g_home[side] / ST_SUP_PART, free);
			continue;
		}
		new p = place_of_ent(st_spawn_ent(h));
		new d = depot_of(side, at);
		st_spawn_supply(h, (p && ready) ? max(g_stock[p], 0) + (d ? g_stock[d] : 0) : 0, free);
	}
}

/// ts_strategy: a respawn used one supply of this barracks.
public st_supply_spent(h)
{
	new side, kind, bool:ready, Float:at[3];
	if (!g_live || h < 1 || h > ST_MAX_SPAWNS || !st_spawn_info(h, side, kind, ready, at) || !good_side(side))
	{
		return;
	}
	new p = place_of_ent(st_spawn_ent(h));
	if (p)
	{
		g_used[p][(g_seconds / 30) % SP_BUCKETS]++;
	}
	if (at_home(side, at))
	{
		g_home[side] = max(g_home[side] - ST_SUP_PART, 0);
		return;
	}
	new d = depot_of(side, at);
	if (d)
	{
		g_used[d][(g_seconds / 30) % SP_BUCKETS]++;
		if (--g_stock[d] == 0)
		{
			st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "Depot empty", "", "%s has run out of supplies.", g_pname[d]);
		}
		return;
	}
	if (p && g_stock[p] > 0 && --g_stock[p] == 0)
	{
		st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "Barracks empty", "", "%s is empty: nobody respawns there until a delivery.", g_pname[p]);
	}
}

/* ---- the trucks ---------------------------------------------------------------------------------------------------- */

/// The truck as st_vehicles knows it: true while it lives, with its crew of players.
bool:truck_alive(veh, &crew)
{
	new most = st_vehicle_max();
	for (new h = 1; h <= most; h++)
	{
		new ent, type, s, bool:alive, c, Float:hp, Float:hpmax;
		if (st_vehicle_info(h, ent, type, s, alive, c, hp, hpmax) && ent == veh)
		{
			crew = c;
			return alive;
		}
	}
	return false;
}

/// A truck at the side's home into slot k. 1 when it stands.
truck_give(side, k)
{
	if (!g_home_known[side] || (k == 0 && get_gametime() < g_truck_back[side]))
	{
		return 0;
	}
	new type[16], Float:at[3];
	get_pcvar_string(g_cv_truck_type, type, charsmax(type));
	for (new j = 0; j < 8; j++)
	{
		at = g_home_at[side];
		at[0] += floatcos(float(j + k) * 45.0, degrees) * 500.0;
		at[1] += floatsin(float(j + k) * 45.0, degrees) * 500.0;
		at[2] += 80.0;
		if (engfunc(EngFunc_PointContents, at) == CONTENTS_SOLID)
		{
			continue;
		}
		new ent = st_vehicle_spawn(type, side, at, 0.0);
		if (ent <= 0 && !equal(type, "truck"))
		{
			ent = st_vehicle_spawn("truck", side, at, 0.0);   // mp.dll without the supply truck's type: the command truck's body
		}
		if (ent > 0)
		{
			truck_clear(side, k);
			g_truck[side][k] = ent;
			st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_INFO, side, "Supply truck", "", "A supply truck stands at home. Stop at home to load, at a barracks or factory to unload.");
			return 1;
		}
	}
	if (k == 0)
	{
		g_truck_back[side] = get_gametime() + 10.0;
	}
	return 0;
}

truck_lost(side, k)
{
	new ent = g_truck[side][k], to = g_to[side][k], load = g_cargo[side][k], ret;
	// destroyed (a wreck, st_vehicles' mark) leaves crates; scrapped, razed or removed leaves nothing
	new Float:at[3], where[32], left = 0;
	new bool:wreck = ent > 0 && pev_valid(ent) && pev(ent, pev_iuser3) != 0;
	if (wreck)
	{
		pev(ent, pev_origin, at);
		spot_name(side, at, where, charsmax(where));
		left = crates_drop(side, ent, St_SupplyDrop(load, get_pcvar_num(g_cv_drop_pct)));
	}
	driver_out(side, k);
	truck_clear(side, k);
	if (k == 0)
	{
		g_truck_back[side] = get_gametime() + get_pcvar_float(g_cv_truck_respawn);
	}
	if (left > 0)
	{
		st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "Supply truck lost", "", "Supply truck lost near %s: %d supplies lie there for %d seconds.",
			where, left, get_pcvar_num(g_cv_drop_secs));
	}
	else if (wreck)
	{
		st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "Supply truck lost", "", "Supply truck lost near %s.", where);
	}
	else
	{
		st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "Supply truck lost", "", "A supply truck is gone, and its cargo with it.");
	}
	ExecuteForward(g_fw_lost, ret, side, ent, to, load);
}

truck_tick(side, k)
{
	new veh = g_truck[side][k], crew = 0;
	if (!veh)
	{
		return;
	}
	if (!pev_valid(veh) || !truck_alive(veh, crew))
	{
		truck_lost(side, k);
		return;
	}
	// only a player in the driver's seat takes the wheel from the AI: the vehicle's seat bits (crew) count the AI driver too, and a
	// passenger rides along
	new wheel = pev(veh, pev_euser1);
	crew = (wheel >= 1 && wheel <= g_maxplayers && is_user_connected(wheel)) ? 1 : 0;
	if (g_to[side][k] >= 0 && get_gametime() > g_until[side][k])
	{
		order_end(side, k);
	}
	new Float:at[3], Float:vel[3];
	pev(veh, pev_origin, at);
	pev(veh, pev_velocity, vel);
	if (vel[0] * vel[0] + vel[1] * vel[1] < SP_STILL * SP_STILL)
	{
		if (!g_hold[side][k])
		{
			crates_take(side, k, at);
			cargo_tick(side, k, at);
		}
	}
	else if (g_loading[side][k] && !place_near(side, at))
	{
		g_loading[side][k] = false;   // it has left the depot it filled at
	}
	if (g_hold[side][k])
	{
		g_hold[side][k]++;
		new d = pev(veh, pev_euser1);
		if (get_distance_f(at, g_hold_at[side][k]) > SP_HOLD_DRIVE || (g_hold[side][k] > SP_HOLD_AI && !(d >= 1 && d <= g_maxplayers && is_user_connected(d) && !is_user_bot(d))))
		{
			g_hold[side][k] = 0;
		}
	}
	// its load as the model shows it (mp.dll sets the supply truck's body from this)
	set_pev(veh, pev_fuser4, float(St_SupplyLoad(g_cargo[side][k], get_pcvar_num(g_cv_truck_cap))));
	drive_tick(side, k, at, crew);
}

order_end(side, k)
{
	g_to[side][k] = -1;
	g_from[side][k] = 0;
	g_amount[side][k] = 0;
	g_goal[side][k] = -1;
	g_via_until[side][k] = 0.0;
}

/// The own place a truck stands at (outlying ones only), 0 none.
place_near(side, const Float:at[3])
{
	for (new p = 1; p < SP_PLACES; p++)
	{
		new s, kind, ent, bool:ready, Float:o[3];
		if (g_stock[p] >= 0 && place_info(p, s, kind, ent, ready, o) && s == side && ready && get_distance_f(at, o) <= SP_NEAR)
		{
			return p;
		}
	}
	return 0;
}

/// What it has put down where it stood is one delivery.
delivery_done(side, k)
{
	new p = g_at_place[side][k], n = g_given[side][k], ret;
	g_at_place[side][k] = 0;
	g_given[side][k] = 0;
	if (!p || n <= 0)
	{
		return;
	}
	new who[32] = "A soldier";
	new driver = pev(g_truck[side][k], pev_euser1);
	if (driver > 0 && driver <= g_maxplayers && is_user_connected(driver))
	{
		get_user_name(driver, who, charsmax(who));
	}
	st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NF_GOOD, side, "Delivery made", "", "%s delivered %d supplies to %s: it has %d.", who, n, g_pname[p], max(g_stock[p], 0));
	ExecuteForward(g_fw_delivered, ret, side, p, n);
}

/// Standing: load at home (or where it is sent from), unload at an own outlying place.
/// The place within its reach a standing truck deals with (St_SupplyRank; an order's own two come first), 0 none.
truck_place(side, k, const Float:at[3])
{
	new best = 0, rank = -1;
	for (new p = 1; p < SP_PLACES; p++)
	{
		new s, kind, ent, bool:ready, Float:o[3];
		if (g_stock[p] < 0 || !place_info(p, s, kind, ent, ready, o) || s != side || !ready || get_distance_f(at, o) > SP_NEAR)
		{
			continue;
		}
		new r;
		if (g_to[side][k] >= 0)
		{
			r = (p == g_to[side][k] && g_cargo[side][k] > 0) ? 3 : (p == g_from[side][k] ? 2 : 1);
		}
		else
		{
			new cap = place_cap(side, kind, o);
			r = St_SupplyRank(g_cargo[side][k], get_pcvar_num(g_cv_truck_cap), g_loading[side][k], kind == ST_BLD_SUPPLYDEPOT,
				St_SupplyDepotKeeps(g_stock[p], cap, g_home[side] / ST_SUP_PART), g_stock[p], cap);
		}
		if (r > rank)
		{
			rank = r;
			best = p;
		}
	}
	return best;
}
cargo_tick(side, k, const Float:at[3])
{
	new cap = get_pcvar_num(g_cv_truck_cap), rate = get_pcvar_num(g_cv_load_rate);
	if (at_home(side, at))
	{
		delivery_done(side, k);
		if (g_to[side][k] == 0 && g_from[side][k] > 0)
		{
			// brought home: into the home stock
			new n = St_SupplyMove(g_cargo[side][k], g_home[side] / ST_SUP_PART, home_cap(side), rate);
			g_home[side] += n * ST_SUP_PART;
			g_cargo[side][k] -= n;
			g_moved[side][k] = n > 0 ? g_seconds : g_moved[side][k];
			if (g_cargo[side][k] == 0)
			{
				order_end(side, k);
			}
		}
		else if (g_from[side][k] == 0)
		{
			new most = rate;
			if (g_to[side][k] > 0 && g_amount[side][k] > 0)
			{
				most = min(most, max(g_amount[side][k] - g_cargo[side][k], 0));
			}
			new n = St_SupplyMove(g_home[side] / ST_SUP_PART, g_cargo[side][k], cap, most);
			g_home[side] -= n * ST_SUP_PART;
			g_cargo[side][k] += n;
			g_moved[side][k] = n > 0 ? g_seconds : g_moved[side][k];
		}
		return;
	}
	new p = truck_place(side, k, at);
	if (!p)
	{
		g_loading[side][k] = false;
		delivery_done(side, k);
		return;
	}
	if (g_to[side][k] < 0)
	{
		new s, kind, ent, bool:ready, Float:o[3];
		if (place_info(p, s, kind, ent, ready, o) && kind == ST_BLD_SUPPLYDEPOT)
		{
			// one that came empty takes on there; one that came loaded puts down
			if (g_cargo[side][k] == 0 && g_stock[p] > 0 && !St_SupplyDepotKeeps(g_stock[p], place_cap(side, kind, o), g_home[side] / ST_SUP_PART))
			{
				g_loading[side][k] = true;
			}
			if (g_loading[side][k])
			{
				new n = St_SupplyMove(g_stock[p], g_cargo[side][k], cap, rate);
				g_stock[p] -= n;
				g_cargo[side][k] += n;
				g_moved[side][k] = n > 0 ? g_seconds : g_moved[side][k];
				return;
			}
		}
	}
	if (g_to[side][k] >= 0 && p == g_from[side][k])
	{
		new most = rate;
		if (g_amount[side][k] > 0)
		{
			most = min(most, max(g_amount[side][k] - g_cargo[side][k], 0));
		}
		new n = St_SupplyMove(g_stock[p], g_cargo[side][k], cap, most);
		g_stock[p] -= n;
		g_cargo[side][k] += n;
		g_moved[side][k] = n > 0 ? g_seconds : g_moved[side][k];
		return;
	}
	if (g_to[side][k] >= 0 && g_to[side][k] != p)
	{
		return;   // on the way somewhere else
	}
	new s, kind, ent, bool:ready, Float:o[3];
	if (!place_info(p, s, kind, ent, ready, o))
	{
		return;
	}
	new bool:ordered = g_to[side][k] == p;
	new most = rate;
	if (ordered && g_amount[side][k] > 0)
	{
		most = min(most, g_amount[side][k]);
	}
	new n = St_SupplyMove(g_cargo[side][k], g_stock[p], place_cap(side, kind, o), most);
	if (g_at_place[side][k] && g_at_place[side][k] != p)
	{
		delivery_done(side, k);   // the one beside it is full: that delivery is told, this one counted by itself
	}
	g_stock[p] += n;
	g_cargo[side][k] -= n;
	g_moved[side][k] = n > 0 ? g_seconds : g_moved[side][k];
	g_given[side][k] += n;
	g_at_place[side][k] = p;
	new bool:spent = false;
	if (ordered && g_amount[side][k] > 0)
	{
		g_amount[side][k] -= n;
		spent = g_amount[side][k] <= 0;
	}
	if (g_cargo[side][k] == 0 || spent || g_stock[p] >= place_cap(side, kind, o))
	{
		if (ordered && g_given[side][k] > 0)
		{
			order_end(side, k);
		}
		delivery_done(side, k);
	}
}

/// Where the AI's truck should go and its place (0 home).
pick_goal(side, k, const Float:at[3], Float:goal[3])
{
	new s, kind, ent, bool:ready, Float:o[3];
	if (g_to[side][k] >= 0)
	{
		new p = (g_cargo[side][k] <= 0) ? g_from[side][k] : g_to[side][k];
		if (p > 0 && place_info(p, s, kind, ent, ready, o) && s == side)
		{
			goal = o;
			return p;
		}
		goal = g_home_at[side];
		return 0;
	}
	if (g_cargo[side][k] <= 0)
	{
		new c = crate_near(side, at);
		if (c >= 0)
		{
			pev(g_crate[c], pev_origin, goal);
			return SP_PLACES + c;
		}
		// to load: the nearest of home and the depots that has any (home when none has)
		new from = 0, Float:near = (g_home[side] >= ST_SUP_PART) ? get_distance_f(at, g_home_at[side]) : 1000000.0;
		goal = g_home_at[side];
		for (new p = 1; p < SP_PLACES; p++)
		{
			if (g_stock[p] <= 0 || !place_info(p, s, kind, ent, ready, o) || s != side || !ready || kind != ST_BLD_SUPPLYDEPOT
				|| St_SupplyDepotKeeps(g_stock[p], place_cap(side, kind, o), g_home[side] / ST_SUP_PART))
			{
				continue;
			}
			if (get_distance_f(at, o) < near)
			{
				near = get_distance_f(at, o);
				from = p;
				goal = o;
			}
		}
		return from;
	}
	new best = 0, score = -1;
	for (new p = 1; p < SP_PLACES && g_cargo[side][k] > 0; p++)
	{
		if (g_stock[p] < 0 || !place_info(p, s, kind, ent, ready, o) || s != side || !ready)
		{
			continue;
		}
		new bool:depot = kind == ST_BLD_SUPPLYDEPOT;
		if (depot ? !St_SupplyDepotHungry(g_stock[p], place_cap(side, kind, o), used_of(p), get_pcvar_num(g_cv_depot_rate)) : depot_of(side, o) != 0)
		{
			continue;   // a depot makes its own unless it is used up faster, and a building in its reach draws from it
		}
		new claim = St_SupplyClaim(g_stock[p], coming_to(side, p, k), place_cap(side, kind, o), floatround(get_distance_f(at, o)));
		new c = St_SupplyScore(claim, used_of(p), danger_of(side, p));
		if (depot)
		{
			c = c * 3 / 4;   // below an empty barracks of the same need
		}
		if (c > score)
		{
			score = c;
			best = p;
			goal = o;
		}
	}
	if (!best)
	{
		goal = g_home_at[side];
	}
	return best;
}

driver_out(side, k)
{
	new ent = g_driver[side][k];
	g_driver[side][k] = 0;
	g_goal[side][k] = -1;
	if (!ent || !pev_valid(ent))
	{
		return;
	}
	new veh = g_truck[side][k];
	if (veh && pev_valid(veh))
	{
		server_cmd("h9_veh_pilot %d stop", veh);
		server_cmd("h9_veh_aidriver %d 0", veh);
		new Float:o[3], Float:to[3], Float:foot[3];
		pev(veh, pev_origin, o);
		to = o;
		to[0] += 160.0;
		to[2] += 40.0;
		// at a depot: the foot of its ramp, when a man can walk there from the truck (not under a lorry parked in the lane)
		new depot = depot_by(side, o);
		if (depot)
		{
			depot_point(depot, 106.0, -78.0, foot);
			new Float:from[3], Float:frac;
			from = o;
			from[2] += 40.0;
			engfunc(EngFunc_TraceHull, from, foot, IGNORE_MONSTERS, HULL_HUMAN, veh, 0);
			get_tr2(0, TR_flFraction, frac);
			if (frac >= 1.0)
			{
				to = foot;
			}
		}
		server_cmd("msscript_soldier_order %d unload %d %d %d", ent, floatround(to[0]), floatround(to[1]), floatround(to[2]));
		server_exec();
	}
	set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
}

bool:loose_soldier(ent, side)
{
	new mark[16];
	pev(ent, pev_noise1, mark, charsmax(mark));
	return equal(mark, "ms_guard") && pev(ent, pev_team) == side && pev(ent, pev_iuser3) == -1;
}

/// A soldier for the wheel, made beside the truck: the one that was not standing there before.
/// The next place round the truck where a man can stand, nothing between it and the truck. False: none of them.
bool:driver_spot(side, k, const Float:at[3], Float:spot[3])
{
	new veh = g_truck[side][k], Float:angles[3], Float:from[3], Float:frac;
	pev(veh, pev_angles, angles);
	from = at;
	from[2] += 48.0;
	for (new i = 0; i < ST_SUP_SPOTS; i++)
	{
		new n = g_spot[side][k]++;
		new Float:turn = angles[1] + float(St_SupplySpotTurn(n)), Float:far = float(St_SupplySpotFar(n));
		spot[0] = at[0] + floatcos(turn, degrees) * far;
		spot[1] = at[1] + floatsin(turn, degrees) * far;
		spot[2] = from[2];
		engfunc(EngFunc_TraceLine, from, spot, IGNORE_MONSTERS, veh, 0);
		get_tr2(0, TR_flFraction, frac);
		if (frac < 1.0)
		{
			continue;
		}
		engfunc(EngFunc_TraceHull, spot, spot, DONT_IGNORE_MONSTERS, HULL_HUMAN, veh, 0);
		if (!get_tr2(0, TR_StartSolid) && !get_tr2(0, TR_AllSolid))
		{
			spot[2] = at[2] + 16.0;
			return true;
		}
	}
	return false;
}
driver_in(side, k, const Float:at[3])
{
	new Float:near[3], before[32], n = 0, ent = 0;
	if (!driver_spot(side, k, at, near))
	{
		return;
	}
	while (n < sizeof before && (ent = st_sphere_next(ent, near, 160.0)) > 0)
	{
		if (loose_soldier(ent, side))
		{
			before[n++] = ent;
		}
	}
	new marg[96];
	st_side_soldier_arg(side, marg, charsmax(marg));
	server_cmd("msscript_soldier %d %d %d %d 1%s", side, floatround(near[0]), floatround(near[1]), floatround(near[2]), marg);
	server_exec();
	new made = 0;
	ent = 0;
	while (!made && (ent = st_sphere_next(ent, near, 160.0)) > 0)
	{
		if (!loose_soldier(ent, side))
		{
			continue;
		}
		new i = 0;
		while (i < n && before[i] != ent)
		{
			i++;
		}
		if (i >= n)
		{
			made = ent;
		}
	}
	if (!made)
	{
		return;
	}
	server_cmd("msscript_soldier_order %d board %d 1", made, g_truck[side][k]);
	server_cmd("h9_veh_aidriver %d %d", g_truck[side][k], made);
	server_exec();
	g_driver[side][k] = made;
	g_stuck[side][k] = 0;
}

drive_tick(side, k, const Float:at[3], crew)
{
	if (crew > 0 || !get_pcvar_num(g_cv_ai))
	{
		// a player takes over: the soldier leaves the wheel to him, the order stays and is shown to him
		driver_out(side, k);
		g_idle[side][k] = 0;
		new driver = pev(g_truck[side][k], pev_euser1);
		if (g_to[side][k] >= 0 && g_seconds % 10 == 0 && driver > 0 && driver <= g_maxplayers && is_user_connected(driver))
		{
			st_notify(driver, ST_NK_TRUCK, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "Order: take supplies %s.", g_to[side][k] ? "to the place your commander chose" : "home");
		}
		return;
	}
	if (g_driver[side][k] && (!pev_valid(g_driver[side][k]) || pev(g_driver[side][k], pev_deadflag) != DEAD_NO))
	{
		g_driver[side][k] = 0;
	}
	if (!g_driver[side][k])
	{
		if (++g_idle[side][k] >= SP_AI_WAIT)
		{
			g_idle[side][k] = 0;
			driver_in(side, k, at);
		}
		return;
	}
	if (St_SupplyStays(g_seconds, g_moved[side][k]))
	{
		// it loads or unloads: it stands until that is done
		if (g_goal[side][k] != -1)
		{
			g_goal[side][k] = -1;
			server_cmd("h9_veh_pilot %d stop", g_truck[side][k]);
		}
		g_stuck[side][k] = 0;
		return;
	}
	new Float:goal[3];
	new to = pick_goal(side, k, at, goal);
	new Float:arrive = 350.0, stop = 300;
	if (g_via_until[side][k] > 0.0)
	{
		new Float:vx = g_via[side][k][0] - at[0], Float:vy = g_via[side][k][1] - at[1];
		if (get_gametime() >= g_via_until[side][k] || vx * vx + vy * vy <= SP_VIA_NEAR * SP_VIA_NEAR)
		{
			g_via_until[side][k] = 0.0;
			g_goal[side][k] = -1;   // the real goal is sent anew
		}
		else
		{
			if (get_distance_f(at, g_last[side][k]) < 8.0)
			{
				g_stuck[side][k]++;
			}
			else
			{
				g_stuck[side][k] = 0;
			}
			g_last[side][k] = at;
			if (g_goal[side][k] != -2 || g_stuck[side][k] >= SP_STUCK)
			{
				g_goal[side][k] = -2;
				g_stuck[side][k] = 0;
				server_cmd("h9_veh_pilot %d go %d %d %d %d", g_truck[side][k], floatround(g_via[side][k][0]), floatround(g_via[side][k][1]),
					floatround(g_via[side][k][2]) + 36, 96);
			}
			return;
		}
	}
	new s, kind, ent, bool:ready, Float:o[3];
	if (to > 0 && place_info(to, s, kind, ent, ready, o) && kind == ST_BLD_SUPPLYDEPOT)
	{
		new Float:lane[3];
		depot_point(ent, SP_LANE, 0.0, lane);
		if (lane_free(lane, g_truck[side][k]))
		{
			goal[0] = lane[0];
			goal[1] = lane[1];
			arrive = 120.0;
			stop = 96;
		}
	}
	if (to >= SP_PLACES)
	{
		arrive = 150.0;
		stop = 96;
	}
	new Float:dx = goal[0] - at[0], Float:dy = goal[1] - at[1];
	if (dx * dx + dy * dy <= arrive * arrive)
	{
		if (g_goal[side][k] != -1)
		{
			g_goal[side][k] = -1;
			server_cmd("h9_veh_pilot %d stop", g_truck[side][k]);
		}
		return;
	}
	// sent when the goal changes, and again when it has not got on for a while
	if (get_distance_f(at, g_last[side][k]) < 8.0)
	{
		g_stuck[side][k]++;
	}
	else
	{
		g_stuck[side][k] = 0;
	}
	g_last[side][k] = at;
	if (to != g_goal[side][k] || g_stuck[side][k] >= SP_STUCK)
	{
		g_goal[side][k] = to;
		g_stuck[side][k] = 0;
		server_cmd("h9_veh_pilot %d go %d %d %d %d", g_truck[side][k], floatround(goal[0]), floatround(goal[1]), floatround(goal[2]) + 36, stop);
	}
}

/* ---- lost cargo ---------------------------------------------------------------------------------------------------- */

bool:crate_ok(c)
{
	new name[20];
	if (!g_crate[c] || !pev_valid(g_crate[c]))
	{
		return false;
	}
	pev(g_crate[c], pev_classname, name, charsmax(name));
	return equal(name, "st_supply_crate") && !(pev(g_crate[c], pev_flags) & FL_KILLME);
}

crate_gone(c)
{
	if (crate_ok(c))
	{
		set_pev(g_crate[c], pev_flags, pev(g_crate[c], pev_flags) | FL_KILLME);
	}
	g_crate[c] = 0;
}

crates_clear()
{
	for (new c = 0; c < SP_CRATES; c++)
	{
		crate_gone(c);
	}
}

/// Crate c of `amount` on the ground beside a vehicle at bearing `dir`, short of any wall.
bool:crate_make(c, side, veh, const Float:o[3], Float:dir, amount, secs, bool:hand)
{
	new Float:to[3], Float:at[3], Float:down[3], Float:ang[3], Float:frac;
	to = o;
	to[0] += floatcos(dir, degrees) * 160.0;
	to[1] += floatsin(dir, degrees) * 160.0;
	engfunc(EngFunc_TraceLine, o, to, IGNORE_MONSTERS, veh, 0);
	get_tr2(0, TR_flFraction, frac);
	frac = floatmax(frac - 0.25, 0.0);
	for (new k = 0; k < 3; k++)
	{
		at[k] = o[k] + (to[k] - o[k]) * frac;
	}
	down = at;
	down[2] -= 1024.0;
	engfunc(EngFunc_TraceLine, at, down, IGNORE_MONSTERS, veh, 0);
	get_tr2(0, TR_vecEndPos, down);
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (!pev_valid(ent))
	{
		return false;
	}
	set_pev(ent, pev_classname, "st_supply_crate");
	engfunc(EngFunc_SetModel, ent, g_crate_model);
	set_pev(ent, pev_movetype, MOVETYPE_NONE);
	set_pev(ent, pev_solid, SOLID_NOT);
	ang[1] = dir;
	set_pev(ent, pev_angles, ang);
	engfunc(EngFunc_SetOrigin, ent, down);
	set_pev(ent, pev_body, St_SupplyCrateBody(amount));   // the size it is drawn at
	g_crate[c] = ent;
	g_cr_amount[c] = amount;
	g_cr_side[c] = side;
	g_cr_seen[c] = 1 << side;
	g_cr_secs[c] = secs;
	g_cr_hand[c] = hand;
	g_cr_age[c] = 0;
	return true;
}

/// A crate its own side put down by hand is left to the players for a while: no AI lorry takes it (veh 0: an AI's choosing).
bool:ai_leaves(c, side, veh)
{
	if (!g_cr_hand[c] || g_cr_side[c] != side || g_cr_age[c] >= get_pcvar_num(g_cv_hand_wait))
	{
		return false;
	}
	new d = veh ? pev(veh, pev_euser1) : 0;
	return !(d >= 1 && d <= g_maxplayers && is_user_connected(d) && !is_user_bot(d));
}

/* ---- by hand (the use key) ------------------------------------------------------------------------------------------- */

/// The slot of the side's lorry that is this vehicle, -1 none.
truck_slot(side, veh)
{
	for (new k = 0; k < SP_TR; k++)
	{
		if (veh && g_truck[side][k] == veh)
		{
			return k;
		}
	}
	return -1;
}

/// The nearest living lorry of the side within reach of a point, with room for more when asked. -1 none.
truck_by(side, const Float:at[3], Float:reach, bool:room)
{
	new best = -1, Float:near = reach, crew;
	for (new k = 0; k < SP_TR; k++)
	{
		new veh = g_truck[side][k];
		if (!veh || !pev_valid(veh) || !truck_alive(veh, crew) || (room && g_cargo[side][k] >= get_pcvar_num(g_cv_truck_cap)))
		{
			continue;
		}
		new Float:o[3];
		pev(veh, pev_origin, o);
		if (get_distance_f(o, at) <= near)
		{
			near = get_distance_f(o, at);
			best = k;
		}
	}
	return best;
}

bool:standing(veh)
{
	new Float:vel[3];
	pev(veh, pev_velocity, vel);
	return vel[0] * vel[0] + vel[1] * vel[1] < SP_STILL * SP_STILL;
}

hold_truck(side, k)
{
	g_hold[side][k] = 1;
	g_loading[side][k] = false;
	pev(g_truck[side][k], pev_origin, g_hold_at[side][k]);
	set_pev(g_truck[side][k], pev_fuser4, float(St_SupplyLoad(g_cargo[side][k], get_pcvar_num(g_cv_truck_cap))));
}

room_for_crates()
{
	new n = 0;
	for (new c = 0; c < SP_CRATES; c++)
	{
		if (!crate_ok(c))
		{
			n++;
		}
	}
	return n;
}

/// The lorry's whole load on the ground behind and beside it. What is taken off it is exactly what the crates hold.
unload_crates(id, side, k)
{
	new veh = g_truck[side][k], load = g_cargo[side][k];
	if (load <= 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "The truck is empty.");
		return;
	}
	if (!standing(veh) || !g_crate_model[0])
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "The truck is moving.");
		return;
	}
	new n = St_SupplyHandCount(load, room_for_crates());
	if (!n)
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "Too many crates lie about already.");
		return;
	}
	new Float:o[3], Float:ang[3], put = 0;
	pev(veh, pev_origin, o);
	pev(veh, pev_angles, ang);
	o[2] += 48.0;
	new const Float:turns[3] = { 180.0, 90.0, 270.0 };
	for (new i = 0, c = 0; i < n; i++)
	{
		while (c < SP_CRATES && crate_ok(c))
		{
			c++;
		}
		new share = St_SupplyCrateShare(load, n, i);
		if (c >= SP_CRATES || !crate_make(c, side, veh, o, ang[1] + turns[i], share, max(get_pcvar_num(g_cv_hand_secs), 1), true))
		{
			break;
		}
		put += share;
	}
	g_cargo[side][k] -= put;
	order_end(side, k);
	hold_truck(side, k);
	st_notify(id, ST_NK_RESPAWN, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "%d supplies put down in crates.", put);
}

/// Crate c into the nearest own lorry beside it: what fits is taken, the rest stays.
load_crate(id, side, c)
{
	new Float:at[3], Float:reach = get_pcvar_float(g_cv_crate_truck);
	pev(g_crate[c], pev_origin, at);
	new k = truck_by(side, at, reach, true);
	if (k < 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "%s", truck_by(side, at, reach, false) < 0 ? "No supply truck of yours is near these crates." : "The supply truck is full.");
		return;
	}
	new n = St_SupplyMove(g_cr_amount[c], g_cargo[side][k], get_pcvar_num(g_cv_truck_cap), g_cr_amount[c]);
	g_cargo[side][k] += n;
	g_cr_amount[c] -= n;
	new left = g_cr_amount[c];
	set_pev(g_truck[side][k], pev_fuser4, float(St_SupplyLoad(g_cargo[side][k], get_pcvar_num(g_cv_truck_cap))));
	if (g_cr_side[c] != side)
	{
		st_notify(ST_TO_SIDE(g_cr_side[c]), ST_NK_RESPAWN, ST_NL_ALERT, g_cr_side[c], "Supplies taken", "", "The enemy took %d of your supplies.", n);
	}
	if (left <= 0)
	{
		crate_gone(c);
		st_notify(id, ST_NK_RESPAWN, ST_NL_INFO | ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "%d supplies loaded into the truck.", n);
	}
	else
	{
		set_pev(g_crate[c], pev_body, St_SupplyCrateBody(left));
		st_notify(id, ST_NK_RESPAWN, ST_NL_INFO | ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "%d supplies loaded, %d stay in the crate.", n, left);
	}
}

/// The depot's store (inside the home base: the home stock) into the own lorry standing beside it.
load_at_depot(id, side, p, const Float:at[3])
{
	new k = truck_by(side, at, SP_NEAR, true);
	if (k < 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "%s", truck_by(side, at, SP_NEAR, false) < 0 ? "No supply truck of yours is beside the depot." : "The supply truck is full.");
		return;
	}
	if (!standing(g_truck[side][k]))
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "The truck is moving.");
		return;
	}
	new bool:home = at_home(side, at), cap = get_pcvar_num(g_cv_truck_cap);
	new n = St_SupplyMove(home ? g_home[side] / ST_SUP_PART : g_stock[p], g_cargo[side][k], cap, cap);
	if (n <= 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "The depot is empty.");
		return;
	}
	if (home)
	{
		g_home[side] -= n * ST_SUP_PART;
	}
	else
	{
		g_stock[p] -= n;
	}
	g_cargo[side][k] += n;
	order_end(side, k);
	hold_truck(side, k);
	st_notify(id, ST_NK_RESPAWN, ST_NL_INFO | ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "%d supplies loaded into the truck.", n);
}

/// The crate the use key takes now: the nearest one looked at within reach, -1 none.
crate_at(id)
{
	new Float:me[3], Float:ang[3], best = -1, Float:near = SP_CRATE_USE;
	pev(id, pev_origin, me);
	pev(id, pev_v_angle, ang);
	for (new c = 0; c < SP_CRATES; c++)
	{
		if (!crate_ok(c))
		{
			continue;
		}
		new Float:o[3];
		pev(g_crate[c], pev_origin, o);
		new Float:d = looked_at(me, ang, o, near);
		if (d < 0.0)
		{
			continue;
		}
		near = d;
		best = c;
	}
	return best;
}

/// How far off o is when he stands within `reach` of it, on its level, and looks its way; -1 else.
Float:looked_at(const Float:me[3], const Float:ang[3], const Float:o[3], Float:reach)
{
	new Float:dx = o[0] - me[0], Float:dy = o[1] - me[1], Float:d = floatsqroot(dx * dx + dy * dy);
	if (d >= reach || floatabs(o[2] - me[2]) > 80.0 || (d > 40.0 && (dx * floatcos(ang[1], degrees) + dy * floatsin(ang[1], degrees)) / d < 0.6))
	{
		return -1.0;
	}
	return d;
}

/// On foot, before the use key: what the crate, or his side's supply truck, in front of him holds.
public task_prompt()
{
	if (!g_live)
	{
		return;
	}
	new players[MAX_PLAYERS], n;
	get_players(players, n, "ach");   // alive, no bots, no HLTV
	for (new i = 0; i < n; i++)
	{
		new id = players[i], side = st_side(id);
		if (!good_side(side) || pev(id, pev_owner) > 0)
		{
			continue;
		}
		new c = crate_at(id), text[96];
		if (c >= 0)
		{
			new Float:at[3];
			pev(g_crate[c], pev_origin, at);
			formatex(text, charsmax(text), "Crate: %d supplies^n%s", g_cr_amount[c],
				truck_by(side, at, get_pcvar_float(g_cv_crate_truck), false) < 0 ? "no truck of yours near" : "E: load into your truck");
		}
		else
		{
			new Float:me[3], Float:ang[3], Float:o[3];
			pev(id, pev_origin, me);
			pev(id, pev_v_angle, ang);
			for (new k = 0; k < SP_TR && !text[0]; k++)
			{
				new veh = g_truck[side][k], crew;
				if (!veh || !pev_valid(veh) || !truck_alive(veh, crew))
				{
					continue;
				}
				pev(veh, pev_origin, o);
				if (looked_at(me, ang, o, 180.0) >= 0.0)
				{
					formatex(text, charsmax(text), "Supply truck: %d of %d^nhold E: its menu", g_cargo[side][k], get_pcvar_num(g_cv_truck_cap));
				}
			}
		}
		if (text[0])
		{
			new line[96];
			copy(line, charsmax(line), text);
			replace_all(line, charsmax(line), "^n", " - ");   // the bar holds one line
			if (!st_notify_progress(id, ST_LIVE_PLACE, ST_NK_RESPAWN, ST_NL_INFO, -1, 0.6, "%s", line))
			{
				set_hudmessage(235, 235, 235, -1.0, 0.64, 0, 0.0, 0.5, 0.0, 0.1, -1);
				ShowSyncHudMsg(id, g_hud_hold, "%s", text);
			}
		}
	}
}

public fw_prethink(id)
{
	if (!g_live || !is_user_alive(id) || is_user_bot(id) || pev(id, pev_owner) > 0 || !(pev(id, pev_button) & IN_USE) || (pev(id, pev_oldbuttons) & IN_USE))
	{
		return FMRES_IGNORED;
	}
	new side = st_side(id);
	if (!good_side(side))
	{
		return FMRES_IGNORED;
	}
	new best = crate_at(id);
	if (best >= 0)
	{
		load_crate(id, side, best);
	}
	return FMRES_IGNORED;
}

/// The truck's row of its E menu: its load, or why it cannot be put down.
truck_row(side, veh)
{
	new k = truck_slot(side, veh);
	if (k < 0)
	{
		return;
	}
	new note[24], bool:ok = false;
	if (!g_cargo[side][k])
	{
		copy(note, charsmax(note), "empty");
	}
	else if (!standing(veh))
	{
		copy(note, charsmax(note), "moving");
	}
	else
	{
		formatex(note, charsmax(note), "%d of %d", g_cargo[side][k], get_pcvar_num(g_cv_truck_cap));
		ok = true;
	}
	st_menu_row(ok ? STM_ON : 0, "Unload crates here", note, "Its whole load, on the ground in crates.", "sp_unload");
}

/// A depot's "Load the truck" row.
depot_row(side, p, const Float:at[3])
{
	new k = truck_by(side, at, SP_NEAR, false), note[24], bool:ok = false;
	new have = at_home(side, at) ? g_home[side] / ST_SUP_PART : g_stock[p];
	if (k < 0)
	{
		copy(note, charsmax(note), "no truck beside it");
	}
	else if (g_cargo[side][k] >= get_pcvar_num(g_cv_truck_cap))
	{
		copy(note, charsmax(note), "truck full");
	}
	else if (have <= 0)
	{
		copy(note, charsmax(note), "depot empty");
	}
	else
	{
		formatex(note, charsmax(note), "takes %d", min(have, get_pcvar_num(g_cv_truck_cap) - g_cargo[side][k]));
		ok = true;
	}
	st_menu_row(ok ? STM_ON : 0, "Load the truck", note, "From this depot's store.", "sp_load");
}

/// `amount` of a destroyed truck's load on the ground round its wreck: a crate a 10, at most 3. What was put down.
crates_drop(side, veh, amount)
{
	new n = St_SupplyCrateCount(amount), put = 0;
	if (!n || !g_crate_model[0] || st_phase() != ST_PHASE_PLAY)
	{
		return 0;
	}
	new Float:o[3], Float:ang[3];
	pev(veh, pev_origin, o);
	pev(veh, pev_angles, ang);
	o[2] += 48.0;
	for (new i = 0; i < n; i++)
	{
		new c = -1;
		for (new j = 0; j < SP_CRATES && c < 0; j++)
		{
			if (!crate_ok(j))
			{
				c = j;
			}
		}
		new share = St_SupplyCrateShare(amount, n, i);
		if (c < 0)
		{
			// all lie already: this share goes into the one with the least time, so that nothing is lost
			c = 0;
			for (new j = 1; j < SP_CRATES; j++)
			{
				if (g_cr_secs[j] < g_cr_secs[c])
				{
					c = j;
				}
			}
			g_cr_amount[c] += share;
			set_pev(g_crate[c], pev_body, St_SupplyCrateBody(g_cr_amount[c]));
		}
		else if (!crate_make(c, side, veh, o, ang[1] + 90.0 + float(i) * 360.0 / float(n), share, max(get_pcvar_num(g_cv_drop_secs), 1), false))
		{
			break;
		}
		put += share;
	}
	return put;
}

/// Once a second: their time, the last 15 seconds blinking, and which side has found them.
crates_tick()
{
	for (new c = 0; c < SP_CRATES; c++)
	{
		if (!crate_ok(c))
		{
			g_crate[c] = 0;
			continue;
		}
		g_cr_age[c]++;
		if (--g_cr_secs[c] <= 0)
		{
			crate_gone(c);
			continue;
		}
		if (g_cr_secs[c] <= 15)
		{
			set_pev(g_crate[c], pev_renderfx, kRenderFxStrobeSlow);
			set_pev(g_crate[c], pev_rendermode, kRenderTransTexture);
			set_pev(g_crate[c], pev_renderamt, 255.0);
		}
		new others = 0;
		for (new foe = St_NextFoe(g_cr_side[c], 0); foe; foe = St_NextFoe(g_cr_side[c], foe))
		{
			others |= 1 << foe;
		}
		if ((g_cr_seen[c] & others) == others)
		{
			continue;
		}
		new Float:o[3];
		pev(g_crate[c], pev_origin, o);
		o[2] += 24.0;
		if (enemy_by(g_cr_side[c], o, SP_CRATE_SEE, true))
		{
			g_cr_seen[c] |= others;
		}
	}
}

/// A living enemy of `side` within reach of a point, with a clear line to it when asked.
bool:enemy_by(side, const Float:at[3], Float:reach, bool:sight)
{
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_alive(id) || !St_IsFoe(side, pev(id, pev_team)))
		{
			continue;
		}
		new Float:eye[3], Float:view[3], Float:frac = 1.0;
		pev(id, pev_origin, eye);
		pev(id, pev_view_ofs, view);
		eye[2] += view[2];
		if (get_distance_f(eye, at) > reach)
		{
			continue;
		}
		if (sight)
		{
			engfunc(EngFunc_TraceLine, eye, at, IGNORE_MONSTERS, id, 0);
			get_tr2(0, TR_flFraction, frac);
		}
		if (frac >= 1.0)
		{
			return true;
		}
	}
	return false;
}

/// A standing supply truck of either side takes what it has room for from the crates within reach.
crates_take(side, k, const Float:at[3])
{
	new cap = get_pcvar_num(g_cv_truck_cap);
	for (new c = 0; c < SP_CRATES && g_cargo[side][k] < cap; c++)
	{
		if (!crate_ok(c))
		{
			continue;
		}
		new Float:o[3];
		pev(g_crate[c], pev_origin, o);
		if (get_distance_f(at, o) > SP_CRATE_REACH || ai_leaves(c, side, g_truck[side][k]))
		{
			continue;
		}
		new n = St_SupplyMove(g_cr_amount[c], g_cargo[side][k], cap, g_cr_amount[c]);
		if (n <= 0)
		{
			continue;
		}
		g_cargo[side][k] += n;
		g_cr_amount[c] -= n;
		set_pev(g_crate[c], pev_body, St_SupplyCrateBody(g_cr_amount[c]));
		if (g_cr_side[c] != side)
		{
			st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NF_GOOD, side, "Supplies taken", "", "%d supplies taken from the enemy.", n);
			st_notify(ST_TO_SIDE(g_cr_side[c]), ST_NK_RESPAWN, ST_NL_ALERT, g_cr_side[c], "Supplies taken", "", "The enemy took %d of your supplies.", n);
		}
		else
		{
			st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NF_GOOD, side, "Supplies recovered", "", "%d supplies recovered from the wreck.", n);
		}
		if (g_cr_amount[c] <= 0)
		{
			crate_gone(c);
		}
	}
}

/// The crate an empty AI truck goes for: the nearest within st_supply_crate_fetch that its side has found and no enemy stands by. -1 none.
crate_near(side, const Float:at[3])
{
	new best = -1, Float:near = get_pcvar_float(g_cv_crate_fetch);
	for (new c = 0; c < SP_CRATES; c++)
	{
		if (!crate_ok(c) || !(g_cr_seen[c] & (1 << side)) || ai_leaves(c, side, 0))
		{
			continue;
		}
		new Float:o[3];
		pev(g_crate[c], pev_origin, o);
		new Float:d = get_distance_f(at, o);
		if (d < near && !enemy_by(side, o, SP_CRATE_DANGER, false))
		{
			near = d;
			best = c;
		}
	}
	return best;
}

/* ---- what the clients are sent (STRATEGY.txt 8.19) -------------------------------------------------------------- */

/// A game that draws the Strategy screen and reads the newer ops says _h9st "12".
bool:reads_lists(id)
{
	if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
	{
		return false;
	}
	new info[4];
	h9_uinfo_get(id, "_h9st", info, charsmax(info));
	return info[0] == '1' && info[1] == '2';
}

/// st_radar told this player HELLO: his game starts clean, so he is sent the whole again.
public st_radar_hello(id)
{
	if (id > 0 && id <= MAX_PLAYERS)
	{
		g_row_side[id] = g_trk_side[id] = g_crate_side[id] = 0;
	}
}

public client_disconnected(id)
{
	st_radar_hello(id);
}

/// The system went off: an empty set to everyone who has a list.
lists_clear(id)
{
	if (g_msg > 0 && is_user_connected(id))
	{
		if (g_row_side[id])
		{
			engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
			write_byte(OP_SUPPLY);
			write_byte(3);
			write_byte(0);
			message_end();
		}
		if (g_trk_side[id])
		{
			engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
			write_byte(OP_SUPTRUCKS);
			write_byte(0);
			message_end();
		}
		if (g_crate_side[id])
		{
			engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
			write_byte(OP_SUPCRATES);
			write_byte(0);
			message_end();
		}
	}
	st_radar_hello(id);
}

row_put(rows[][SP_ROW], &n, place, amount, cap, bits, rate, depot)
{
	if (n >= SP_ROWS)
	{
		return;
	}
	rows[n][0] = place;
	rows[n][1] = amount;
	rows[n][2] = cap;
	rows[n][3] = bits;
	rows[n][4] = clamp(rate, 0, 255);
	rows[n][5] = depot;
	n++;
}

/// The side's list: the home stock first, then every place of its own outside the home base.
rows_build(side)
{
	static rows[SP_ROWS][SP_ROW];
	new n = 0, home = g_home[side] / ST_SUP_PART, cap = home_cap(side);
	new made = get_pcvar_num(g_cv_depot_rate);
	made += made * zones_held(side) * get_pcvar_num(g_cv_zone_pct) / 100;
	new home_made = 0, home_used = 0;
	for (new p = 1; p < SP_PLACES; p++)
	{
		new s, kind, ent, bool:ready, Float:at[3];
		if (!place_info(p, s, kind, ent, ready, at) || s != side || !at_home(side, at))
		{
			continue;
		}
		home_used += used_of(p);
		if (kind == ST_BLD_SUPPLYDEPOT && ready && pev(ent, pev_iuser2) != ST_BSTATE_RAZING)
		{
			home_made += made;
		}
	}
	row_put(rows, n, 0, home, cap, St_SupplyBits(false, home, cap, false), home_made ? (home >= cap ? 0 : home_made) : home_used, -1);
	for (new p = 1; p < SP_PLACES; p++)
	{
		new s, kind, ent, bool:ready, Float:at[3];
		if (!place_info(p, s, kind, ent, ready, at) || s != side || at_home(side, at))
		{
			continue;
		}
		new bool:depot = kind == ST_BLD_SUPPLYDEPOT;
		new bool:idle = !ready || pev(ent, pev_iuser2) == ST_BSTATE_RAZING;
		new have = max(g_stock[p], 0), most = place_cap(side, kind, at);
		new d = depot ? 0 : depot_of(side, at, true);
		row_put(rows, n, p, have, most, St_SupplyBits(depot, have, most, idle),
			depot ? ((idle || have >= most) ? 0 : made) : used_of(p), d ? d : -1);
	}
	g_rows_changed[side] = n != g_nrows[side];
	for (new i = 0; i < n; i++)
	{
		for (new f = 0; f < SP_ROW; f++)
		{
			if (g_rows[side][i][f] != rows[i][f])
			{
				g_rows[side][i][f] = rows[i][f];
				g_rows_changed[side] = true;
			}
		}
	}
	g_nrows[side] = n;
}

rows_send(id, side)
{
	new n = g_nrows[side], sent = 0;
	do
	{
		new part = min(n - sent, 18);
		engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
		write_byte(OP_SUPPLY);
		write_byte((sent ? 0 : 1) | (sent + part >= n ? 2 : 0));
		write_byte(part);
		for (new i = sent; i < sent + part; i++)
		{
			write_short(g_rows[side][i][0]);
			write_short(g_rows[side][i][1]);
			write_short(g_rows[side][i][2]);
			write_byte(g_rows[side][i][3]);
			write_byte(g_rows[side][i][4]);
			write_short(g_rows[side][i][5]);
		}
		message_end();
		sent += part;
	}
	while (sent < n);
}

trucks_send(id, side)
{
	new n = 0;
	for (new k = 0; k < SP_TR; k++)
	{
		if (g_truck[side][k] && pev_valid(g_truck[side][k]))
		{
			n++;
		}
	}
	if (!n && !g_trk_side[id])
	{
		return;
	}
	g_trk_side[id] = n ? side : 0;
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(OP_SUPTRUCKS);
	write_byte(n);
	for (new k = 0; k < SP_TR; k++)
	{
		new veh = g_truck[side][k];
		if (!veh || !pev_valid(veh))
		{
			continue;
		}
		new Float:o[3];
		pev(veh, pev_origin, o);
		new driver = pev(veh, pev_euser1);
		if (driver < 1 || driver > g_maxplayers)
		{
			driver = g_driver[side][k] ? 255 : 0;
		}
		new from = -1, to = g_goal[side][k];
		if (g_to[side][k] >= 0)
		{
			from = g_from[side][k];
			to = g_to[side][k];
		}
		write_short(veh);
		write_short(floatround(o[0]));
		write_short(floatround(o[1]));
		write_short(g_cargo[side][k]);
		write_short(get_pcvar_num(g_cv_truck_cap));
		write_short(from);
		write_short(to < SP_PLACES ? to : -1);
		write_byte(driver);
	}
	message_end();
}

/// The crates the side lost, and those of the enemy it has found.
crates_send(id, side)
{
	new n = 0;
	for (new c = 0; c < SP_CRATES; c++)
	{
		if (crate_ok(c) && (g_cr_seen[c] & (1 << side)))
		{
			n++;
		}
	}
	if (!n && !g_crate_side[id])
	{
		return;
	}
	g_crate_side[id] = n ? side : 0;
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(OP_SUPCRATES);
	write_byte(n);
	for (new c = 0; c < SP_CRATES; c++)
	{
		if (!crate_ok(c) || !(g_cr_seen[c] & (1 << side)))
		{
			continue;
		}
		new Float:o[3];
		pev(g_crate[c], pev_origin, o);
		write_short(floatround(o[0]));
		write_short(floatround(o[1]));
		write_byte(min(g_cr_amount[c], 255));
		write_byte(g_cr_side[c]);
	}
	message_end();
}

/// Once a second: the list when something in it changed, the trucks and the crates while there are any.
lists_tick()
{
	if (g_msg <= 0)
	{
		return;
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		rows_build(s);
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!reads_lists(id))
		{
			g_row_side[id] = g_trk_side[id] = g_crate_side[id] = 0;
			continue;
		}
		new side = pev(id, pev_team);
		if (!good_side(side))
		{
			lists_clear(id);
			continue;
		}
		if (g_row_side[id] != side || g_rows_changed[side])
		{
			g_row_side[id] = side;
			rows_send(id, side);
		}
		trucks_send(id, side);
		crates_send(id, side);
	}
}

/// The commander's click on a place in the list or on the map.
public cmd_send(id)
{
	if (!g_live || !st_is_commander(id) || get_gametime() < g_click[id])
	{
		return PLUGIN_HANDLED;
	}
	g_click[id] = get_gametime() + 1.0;
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	new p = str_to_num(arg), side = st_side(id);
	if (p < 1 || p >= SP_PLACES || !order(side, 0, 0, p, 0))
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "No supply truck can take that order now.");
		return PLUGIN_HANDLED;
	}
	st_notify(id, ST_NK_TRUCK, ST_NL_INFO | ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "A supply truck is on its way to %s.", g_pname[p]);
	return PLUGIN_HANDLED;
}

/* ---- orders and buying ------------------------------------------------------------------------------------------- */

/// Truck veh (0: any idle one) takes amount (0: what fits) from `from` to `to`. 1 when it took the order.
order(side, veh, from, to, amount)
{
	if (!g_live || !good_side(side) || from < 0 || from >= SP_PLACES || to < 0 || to >= SP_PLACES || from == to)
	{
		return 0;
	}
	new s, kind, ent, bool:ready, Float:o[3];
	if (to > 0 && (!place_info(to, s, kind, ent, ready, o) || s != side || g_stock[to] < 0))
	{
		return 0;
	}
	if (from > 0 && (!place_info(from, s, kind, ent, ready, o) || s != side || g_stock[from] < 0))
	{
		return 0;
	}
	for (new k = 0; k < SP_TR; k++)
	{
		if (!g_truck[side][k] || (veh ? g_truck[side][k] != veh : g_to[side][k] >= 0))
		{
			continue;
		}
		order_end(side, k);
		g_from[side][k] = from;
		g_to[side][k] = to;
		g_amount[side][k] = max(amount, 0);
		g_until[side][k] = get_gametime() + SP_ORDER;
		return 1;
	}
	return 0;
}

/// Another truck for the side, paid from its pool.
buy_truck(side)
{
	if (!g_live || !good_side(side))
	{
		return 0;
	}
	new most = clamp(get_pcvar_num(g_cv_truck_max), 1, SP_TR), cost = get_pcvar_num(g_cv_truck_cost);
	for (new k = 1; k < most; k++)
	{
		if (g_truck[side][k])
		{
			continue;
		}
		if (st_pool_get(side) < cost + st_reserve_now() || !truck_give(side, k))
		{
			return 0;
		}
		st_pool_add(side, -cost);
		return 1;
	}
	return 0;
}

public cmd_buytruck(id)
{
	if (!g_live || !st_is_commander(id))
	{
		return PLUGIN_HANDLED;
	}
	if (!buy_truck(st_side(id)))
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supply truck", "", "No truck: your side has all it may, or too few credits.");
	}
	return PLUGIN_HANDLED;
}

/// What a building of the side has, in its E menu, for everyone of the side: a depot's store and what it makes a minute; a barracks', factory's
/// or helipad's own, and what the depot it draws from first holds.
stock_rows(p, side, kind, const Float:at[3])
{
	new note[34], have = stock_of(side, p, at), cap = place_cap(side, kind, at), bool:home = at_home(side, at);
	new n = formatex(note, charsmax(note), "%d of %d", have, cap);
	if (kind == ST_BLD_SUPPLYDEPOT)
	{
		new rate = get_pcvar_num(g_cv_depot_rate);
		rate += rate * zones_held(side) * get_pcvar_num(g_cv_zone_pct) / 100;
		if (have >= cap)
		{
			copy(note[n], charsmax(note) - n, ", full");
		}
		else
		{
			formatex(note[n], charsmax(note) - n, ", +%d a minute", rate);
		}
	}
	st_menu_row(0, home ? "Supplies at home" : "Supplies", note, "", "");
	if (home || kind == ST_BLD_SUPPLYDEPOT)
	{
		return;
	}
	new d = depot_of(side, at, true);
	if (d)
	{
		formatex(note, charsmax(note), "%d", g_stock[d]);
		st_menu_row(0, "From the depot", note, "", "");
	}
}

public st_menu_ctx(id, ent, kind)
{
	if (g_live && g_have_menu && kind == ST_CTX_VEHICLE && ent > 0 && good_side(st_side(id)))
	{
		truck_row(st_side(id), ent);
	}
	if (!g_live || !g_have_menu || kind != ST_CTX_BUILDING || ent <= 0)
	{
		return;
	}
	new p = place_of_ent(ent), side = st_side(id);
	if (!p || !good_side(side))
	{
		return;
	}
	new s, bk, e, bool:ready, Float:at[3];
	if (place_info(p, s, bk, e, ready, at) && s == side && ready)
	{
		stock_rows(p, side, bk, at);
		if (bk == ST_BLD_SUPPLYDEPOT)
		{
			depot_row(side, p, at);
		}
	}
	if (!st_is_commander(id))
	{
		return;
	}
	new note[24];
	if (g_stock[p] >= 0 && bk != ST_BLD_SUPPLYDEPOT)
	{
		st_menu_row(STM_ON, "Send a supply truck", "the next free one", "The next free truck brings supplies here.", "sp_send");
	}
	if (pev(ent, pev_iuser1) == ST_KIND_FACTORY)
	{
		formatex(note, charsmax(note), "%c%d", 0xA2, get_pcvar_num(g_cv_truck_cost));
		st_menu_row(STM_ON, "Another supply truck", note, "It stands at home.", "sp_buy");
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!g_live || !is_user_alive(id))
	{
		return;
	}
	new side = st_side(id);
	if (good_side(side) && equal(action, "sp_unload"))
	{
		new k = truck_slot(side, ent);
		if (k >= 0)
		{
			unload_crates(id, side, k);
		}
		return;
	}
	if (good_side(side) && equal(action, "sp_load"))
	{
		new p = place_of_ent(ent), s, bk, e, bool:ready, Float:at[3];
		if (p && place_info(p, s, bk, e, ready, at) && s == side && ready && bk == ST_BLD_SUPPLYDEPOT)
		{
			load_at_depot(id, side, p, at);
		}
		return;
	}
	if (!st_is_commander(id))
	{
		return;
	}
	if (equal(action, "sp_send"))
	{
		new p = place_of_ent(ent);
		st_notify(id, ST_NK_TRUCK, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Supplies", "", "%s", (p && order(side, 0, 0, p, 0)) ? "A supply truck is on its way." : "No supply truck is free.");
	}
	else if (equal(action, "sp_buy"))
	{
		cmd_buytruck(id);
	}
}

/* ---- the natives -------------------------------------------------------------------------------------------------- */

/// st_supply_info(side, &home, &home_cap, &cargo, &truck): 0 while the system is off.
public nat_info()
{
	new side = get_param(1);
	if (!g_live || !good_side(side))
	{
		return 0;
	}
	new cargo = 0, truck = 0;
	for (new k = 0; k < SP_TR; k++)
	{
		cargo += g_cargo[side][k];
		if (!truck)
		{
			truck = g_truck[side][k];
		}
	}
	set_param_byref(2, g_home[side] / ST_SUP_PART);
	set_param_byref(3, home_cap(side));
	set_param_byref(4, cargo);
	set_param_byref(5, truck);
	return 1;
}

/// st_supply_barracks(spawn, &amount, &cap): 0 while the system is off or spawn is no barracks.
public nat_barracks()
{
	new h = get_param(1), side, kind, bool:ready, Float:at[3];
	if (!g_live || h < 1 || h > ST_MAX_SPAWNS || !st_spawn_info(h, side, kind, ready, at) || kind != ST_SPAWN_BARRACKS || !good_side(side))
	{
		return 0;
	}
	if (at_home(side, at))
	{
		set_param_byref(2, g_home[side] / ST_SUP_PART);
		set_param_byref(3, home_cap(side));
	}
	else
	{
		new p = place_of_ent(st_spawn_ent(h)), d = depot_of(side, at);
		set_param_byref(2, (p ? max(g_stock[p], 0) : 0) + (d ? g_stock[d] : 0));
		set_param_byref(3, get_pcvar_num(g_cv_bar_cap) + (d ? get_pcvar_num(g_cv_depot_cap) : 0));
	}
	return 1;
}

public nat_places()
{
	new side = get_param(1), most = get_param(3), list[SP_PLACES], n = 0;
	for (new p = 1; g_live && p < SP_PLACES && n < most; p++)
	{
		new s, kind, ent, bool:ready, Float:at[3];
		if (place_info(p, s, kind, ent, ready, at) && s == side)
		{
			list[n++] = p;
		}
	}
	if (n)
	{
		set_array(2, list, n);
	}
	return n;
}

public nat_place()
{
	new p = get_param(1), side, kind, ent, bool:ready, Float:at[3];
	if (!g_live || !place_info(p, side, kind, ent, ready, at))
	{
		return 0;
	}
	set_param_byref(2, side);
	set_param_byref(3, kind);
	set_param_byref(4, stock_of(side, p, at));
	set_param_byref(5, place_cap(side, kind, at));
	set_param_byref(6, used_of(p));
	set_param_byref(7, coming_to(side, p, -1));
	set_param_byref(8, at_home(side, at) ? 1 : 0);
	set_array_f(9, at, 3);
	return 1;
}

public nat_trucks()
{
	new side = get_param(1), most = get_param(3), list[SP_TR], n = 0;
	for (new k = 0; g_live && good_side(side) && k < SP_TR && n < most; k++)
	{
		if (g_truck[side][k])
		{
			list[n++] = g_truck[side][k];
		}
	}
	if (n)
	{
		set_array(2, list, n);
	}
	return n;
}

public nat_truck()
{
	new veh = get_param(1);
	for (new side = 1; g_live && veh > 0 && side <= St_Sides(); side++)
	{
		for (new k = 0; k < SP_TR; k++)
		{
			if (g_truck[side][k] != veh)
			{
				continue;
			}
			new driver = pev_valid(veh) ? pev(veh, pev_euser1) : 0;
			set_param_byref(2, g_cargo[side][k]);
			set_param_byref(3, get_pcvar_num(g_cv_truck_cap));
			set_param_byref(4, (driver > 0 && driver <= g_maxplayers) ? driver : g_driver[side][k]);
			set_param_byref(5, g_from[side][k]);
			set_param_byref(6, g_to[side][k]);
			return 1;
		}
	}
	return 0;
}

public nat_order()
{
	return order(get_param(1), get_param(2), get_param(3), get_param(4), get_param(5));
}

public nat_truck_buy()
{
	return buy_truck(get_param(1));
}

/// st_supply_via(side, truck, via): an AI-driven truck goes by way of a point first. 1 taken.
public nat_via(plugin, params)
{
	new side = get_param(1), truck = get_param(2);
	if (!g_live || !good_side(side) || truck <= 0 || !get_pcvar_num(g_cv_ai))
	{
		return 0;
	}
	new Float:v[3];
	get_array_f(3, v, 3);
	for (new k = 0; k < SP_TR; k++)
	{
		if (g_truck[side][k] == truck)
		{
			g_via[side][k] = v;
			g_via_until[side][k] = get_gametime() + 90.0;
			g_goal[side][k] = -1;
			return 1;
		}
	}
	return 0;
}

public nat_danger()
{
	new side = get_param(1), p = get_param(2);
	if (!g_live || !good_side(side) || p < 1 || p >= SP_PLACES)
	{
		return 0;
	}
	g_danger[side][p] = clamp(get_param(3), 0, 100);
	g_danger_until[side][p] = get_gametime() + SP_DANGER;
	return 1;
}

price_of(type)
{
	if (!g_live || !get_pcvar_num(g_cv_vehicles) || type < 1 || type > ST_VEH_TYPES || !g_cv_price[type])
	{
		return 0;   // the command truck and the supply truck never cost supplies
	}
	return max(get_pcvar_num(g_cv_price[type]), 0);
}

public nat_price()
{
	return price_of(get_param(1));
}

/// The stock a building draws from: the home stock in the home base, else its own and its depot's. -1 off (or no building of a place's kind).
public nat_check()
{
	new side = get_param(1), ent = get_param(2);
	if (!g_live || !good_side(side))
	{
		return -1;
	}
	new p = place_of_ent(ent), s, kind, e, bool:ready, Float:at[3];
	if (!p || !place_info(p, s, kind, e, ready, at))
	{
		return -1;
	}
	if (at_home(side, at) || kind == ST_BLD_SUPPLYDEPOT)
	{
		return stock_of(side, p, at);
	}
	new d = depot_of(side, at);
	return stock_of(side, p, at) + (d ? g_stock[d] : 0);
}

/// Takes (n > 0) or puts back (n < 0) at a building; what is put back to a building that fell goes home. 1 when done.
change(side, ent, n)
{
	if (!g_live || !good_side(side))
	{
		return 0;
	}
	new p = place_of_ent(ent), s, kind, e, bool:ready, Float:at[3];
	new bool:known = p && place_info(p, s, kind, e, ready, at);
	if (!known && n > 0)
	{
		return 0;
	}
	if (known && !at_home(side, at))
	{
		// out of the depot first, then out of its own; what is put back fills the depot first
		new d = (kind == ST_BLD_SUPPLYDEPOT) ? 0 : depot_of(side, at, n < 0);
		new own = max(g_stock[p], 0), held = d ? g_stock[d] : 0;
		if (n > own + held)
		{
			return 0;
		}
		new part = 0;
		if (d)
		{
			part = (n > 0) ? St_SupplyFromDepot(n, held) : -St_SupplyFromDepot(-n, get_pcvar_num(g_cv_depot_cap) - held);
			g_stock[d] -= part;
			if (part > 0)
			{
				g_used[d][(g_seconds / 30) % SP_BUCKETS] += part;
			}
		}
		g_stock[p] = clamp(own - (n - part), 0, place_cap(side, kind, at));
	}
	else
	{
		if (n > g_home[side] / ST_SUP_PART)
		{
			return 0;
		}
		g_home[side] = clamp(g_home[side] - n * ST_SUP_PART, 0, home_cap(side) * ST_SUP_PART);
	}
	if (known && n > 0)
	{
		g_used[p][(g_seconds / 30) % SP_BUCKETS] += n;
	}
	return 1;
}

/// st_supply_from(place, &depot, &amount): the depot a building draws from first.
public nat_from()
{
	new p = get_param(1), side, kind, ent, bool:ready, Float:at[3];
	if (!g_live || !place_info(p, side, kind, ent, ready, at) || kind == ST_BLD_SUPPLYDEPOT || at_home(side, at))
	{
		return 0;
	}
	new d = depot_of(side, at, true);
	if (!d)
	{
		return 0;
	}
	set_param_byref(2, d);
	set_param_byref(3, g_stock[d]);
	return 1;
}

/// st_supply_crates(side, list[], max): the crates of lost cargo the side knows (its own, and the enemy's it has found). How many.
public nat_crates()
{
	new side = get_param(1), most = get_param(3), list[SP_CRATES], n = 0;
	for (new c = 0; g_live && good_side(side) && c < SP_CRATES && n < most; c++)
	{
		if (crate_ok(c) && (g_cr_seen[c] & (1 << side)))
		{
			list[n++] = c + 1;
		}
	}
	if (n)
	{
		set_array(2, list, n);
	}
	return n;
}

/// st_supply_crate(crate, &amount, &owner, Float:at[3], &secs): 0 when it is gone.
public nat_crate()
{
	new c = get_param(1) - 1;
	if (!g_live || c < 0 || c >= SP_CRATES || !crate_ok(c))
	{
		return 0;
	}
	new Float:o[3];
	pev(g_crate[c], pev_origin, o);
	set_param_byref(2, g_cr_amount[c]);
	set_param_byref(3, g_cr_side[c]);
	set_array_f(4, o, 3);
	set_param_byref(5, g_cr_secs[c]);
	return 1;
}

public nat_take()
{
	return change(get_param(1), get_param(2), max(get_param(3), 0));
}

public nat_give()
{
	return change(get_param(1), get_param(2), -max(get_param(3), 0));
}
