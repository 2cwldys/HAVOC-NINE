/*
 * st_supply.sma -- STRATEGY: the supply system (STRATEGY.txt 11.5; include\st_supply.inc the rules).
 *
 * The side's home base (its base zone) makes supplies into a home stock. A PLACE is a barracks, a vehicle factory or a helipad: one
 * inside the home base draws from that stock, every other has its own. A respawn takes one from its barracks (and no credits), a vehicle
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

#define PLUGIN  "ST Supply"
#define VERSION "0.2"
#define AUTHOR  "tsm"

#define SP_TR      4         // truck slots a side: slot 0 the free one, the rest bought
#define SP_PLACES  (ST_MAX_BUILDINGS + 1)
#define SP_DEPOT_FIRST 25    // the planner's points for a depot over a building as empty
#define SP_NEAR    500.0     // a truck this near a place loads or unloads there
#define SP_STILL   20.0      // units a second: standing
#define SP_AI_WAIT 5         // seconds an empty-seated truck stands before a soldier takes the wheel
#define SP_STUCK   20        // seconds without getting on before an AI truck is sent again
#define SP_ORDER   180.0     // seconds an order lasts
#define SP_DANGER  60.0      // seconds a danger word lasts
#define SP_BUCKETS 6         // of 30 s each: what a place used lately

new g_cv_on, g_cv_rate, g_cv_zone_pct, g_cv_home_cap, g_cv_home_start, g_cv_home_radius, g_cv_bar_cap, g_cv_bar_start;
new g_cv_place_cap, g_cv_place_start, g_cv_truck_cap, g_cv_load_rate, g_cv_truck_respawn, g_cv_truck_type, g_cv_truck_cost, g_cv_truck_max;
new g_cv_ai, g_cv_vehicles, g_cv_price[ST_VEH_TYPES + 1];
new g_cv_depot_cap, g_cv_depot_reach;
new g_depot_side[SP_PLACES];            // a standing depot's side, 0: no depot (its loss is told)

new bool:g_live;                        // the system is running this round
new bool:g_have_menu = true;
new g_maxplayers, g_seconds;
new g_home[3];                          // hundredths of a supply at each side's home
new Float:g_home_at[3][3];
new bool:g_home_known[3];
new g_stock[SP_PLACES];                 // an outlying place's supplies; -1 none of its own
new bool:g_warned[SP_PLACES];
new g_used[SP_PLACES][SP_BUCKETS];
new g_danger[3][SP_PLACES];
new Float:g_danger_until[3][SP_PLACES];
new Float:g_truck_back[3];              // when the free truck is given again
new g_fw_delivered, g_fw_lost;

// the trucks, by side and slot
new g_truck[3][SP_TR], g_cargo[3][SP_TR], g_driver[3][SP_TR], g_idle[3][SP_TR], g_stuck[3][SP_TR];
new g_goal[3][SP_TR];                   // where the AI was last sent: -1 nowhere, 0 home, else a place
new g_from[3][SP_TR], g_to[3][SP_TR];   // the order: g_to -1 none
new g_amount[3][SP_TR];                 // the order's amount still to unload, 0 as many as fit
new g_given[3][SP_TR], g_at_place[3][SP_TR];   // what it has put down where it stands
new Float:g_until[3][SP_TR];
new Float:g_last[3][SP_TR][3];

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on            = register_cvar("st_supply",                    "0");     // 1: respawns and vehicles need supplies
	g_cv_rate          = register_cvar("st_supply_rate",               "12");    // supplies the home base makes a minute
	g_cv_zone_pct      = register_cvar("st_supply_zone_pct",           "10");    // percent faster for each zone held
	g_cv_home_cap      = register_cvar("st_supply_home_cap",           "200");
	g_cv_home_start    = register_cvar("st_supply_home_start",         "60");
	g_cv_home_radius   = register_cvar("st_supply_home_radius",        "2500");  // a place this near home draws from the home stock
	g_cv_bar_cap       = register_cvar("st_supply_barracks_cap",       "30");
	g_cv_bar_start     = register_cvar("st_supply_barracks_start",     "10");    // a new outlying barracks
	g_cv_place_cap     = register_cvar("st_supply_place_cap",          "60");    // an outlying factory or helipad
	g_cv_place_start   = register_cvar("st_supply_place_start",        "20");
	g_cv_depot_cap     = register_cvar("st_supply_depot_cap",          "200");   // what a Supply Depot holds
	g_cv_depot_reach   = register_cvar("st_supply_depot_reach",        "1500");  // the buildings this near it draw from it first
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
	g_maxplayers = get_maxplayers();
	register_clcmd("st_supply_buytruck", "cmd_buytruck", -1, "- the commander: another supply truck");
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
	register_native("st_supply_price", "nat_price");
	register_native("st_supply_check", "nat_check");
	register_native("st_supply_take", "nat_take");
	register_native("st_supply_give", "nat_give");
	register_native("st_supply_from", "nat_from");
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
	g_fw_delivered = CreateMultiForward("st_supply_delivered", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_lost = CreateMultiForward("st_supply_truck_lost", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_CELL);
	new map[32];
	get_mapname(map, charsmax(map));
	if (equali(map, "h9_st_", 6))
	{
		set_task(1.0, "task_second", 83201, _, _, "b");
	}
}

bool:good_side(side)
{
	return side == 1 || side == 2;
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
	for (new side = 1; side <= 2; side++)
	{
		g_home[side] = get_pcvar_num(g_cv_home_start) * ST_SUP_PART;
		for (new k = 0; k < SP_TR; k++)
		{
			truck_clear(side, k);
		}
		g_truck_back[side] = 0.0;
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
	find_homes();
}

truck_clear(side, k)
{
	g_truck[side][k] = 0;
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
	for (new side = 1; side <= 2; side++)
	{
		for (new k = 0; k < SP_TR; k++)
		{
			driver_out(side, k);
		}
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
	for (new side = 1; side <= 2; side++)
	{
		g_home[side] = min(g_home[side] + St_SupplyMade(1000, get_pcvar_num(g_cv_rate), zones_held(side), get_pcvar_num(g_cv_zone_pct)),
			home_cap(side) * ST_SUP_PART);
	}
	places_tick();
	spawns_tick();
	for (new side = 1; side <= 2; side++)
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
			st_notify(ST_TO_SIDE(g_depot_side[p]), ST_NK_RESPAWN, ST_NL_ALERT, g_depot_side[p], "Supply depot lost", "", "A supply depot was destroyed, and what it held with it.");
			g_depot_side[p] = 0;
			g_stock[p] = -1;
		}
		if (!there || at_home(side, at))
		{
			g_stock[p] = -1;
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
				g_stock[p] = 0;          // a new depot is empty: a truck fills it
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
				st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_WARN, side, "Depot low", "", "A supply depot is low: %d left.", g_stock[p]);
			}
			continue;
		}
		if (g_stock[p] < 0)
		{
			g_stock[p] = min(get_pcvar_num(kind == ST_BLD_BARRACKS ? g_cv_bar_start : g_cv_place_start), cap);
			g_warned[p] = false;
		}
		if (g_stock[p] > cap / 5)
		{
			g_warned[p] = false;
		}
		else if (!g_warned[p] && kind == ST_BLD_BARRACKS)
		{
			g_warned[p] = true;
			st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_WARN, side, "Barracks low", "", "A barracks is low on supplies: %d left.", g_stock[p]);
		}
	}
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
			st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "Depot empty", "", "A supply depot has run out of supplies.");
		}
		return;
	}
	if (p && g_stock[p] > 0 && --g_stock[p] == 0)
	{
		st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "Barracks empty", "", "A barracks has run out of supplies: nobody respawns there until a delivery.");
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
	driver_out(side, k);
	truck_clear(side, k);
	if (k == 0)
	{
		g_truck_back[side] = get_gametime() + get_pcvar_float(g_cv_truck_respawn);
	}
	st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "Supply truck lost", "", "A supply truck was destroyed, and its cargo with it.");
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
	if (g_to[side][k] >= 0 && get_gametime() > g_until[side][k])
	{
		order_end(side, k);
	}
	new Float:at[3], Float:vel[3];
	pev(veh, pev_origin, at);
	pev(veh, pev_velocity, vel);
	if (vel[0] * vel[0] + vel[1] * vel[1] < SP_STILL * SP_STILL)
	{
		cargo_tick(side, k, at);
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
	st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NF_GOOD, side, "Delivery made", "", "%s delivered %d supplies: the place has %d.", who, n, max(g_stock[p], 0));
	ExecuteForward(g_fw_delivered, ret, side, p, n);
}

/// Standing: load at home (or where it is sent from), unload at an own outlying place.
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
		}
		return;
	}
	new p = place_near(side, at);
	if (!p)
	{
		delivery_done(side, k);
		return;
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
	g_stock[p] += n;
	g_cargo[side][k] -= n;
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
	new best = 0, score = -1;
	for (new p = 1; p < SP_PLACES && g_cargo[side][k] > 0; p++)
	{
		if (g_stock[p] < 0 || !place_info(p, s, kind, ent, ready, o) || s != side || !ready)
		{
			continue;
		}
		new claim = St_SupplyClaim(g_stock[p], coming_to(side, p, k), place_cap(side, kind, o), floatround(get_distance_f(at, o)));
		new c = St_SupplyScore(claim, used_of(p), danger_of(side, p));
		if (c >= 0 && kind == ST_BLD_SUPPLYDEPOT)
		{
			c += SP_DEPOT_FIRST;   // filled before the single buildings: it serves several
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
		new Float:o[3];
		pev(veh, pev_origin, o);
		server_cmd("msscript_soldier_order %d unload %d %d %d", ent, floatround(o[0]) + 160, floatround(o[1]), floatround(o[2]) + 40);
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
driver_in(side, k, const Float:at[3])
{
	new Float:near[3], before[32], n = 0, ent = 0;
	near = at;
	near[0] += 140.0;
	while (n < sizeof before && (ent = st_sphere_next(ent, near, 160.0)) > 0)
	{
		if (loose_soldier(ent, side))
		{
			before[n++] = ent;
		}
	}
	new marg[96];
	st_side_soldier_arg(side, marg, charsmax(marg));
	server_cmd("msscript_soldier %d %d %d %d 1%s", side, floatround(at[0]) + 140, floatround(at[1]), floatround(at[2]) + 16, marg);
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
			client_print(driver, print_center, "Order: take supplies %s.", g_to[side][k] ? "to the place your commander chose" : "home");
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
	new Float:goal[3];
	new to = pick_goal(side, k, at, goal);
	new Float:dx = goal[0] - at[0], Float:dy = goal[1] - at[1];
	if (dx * dx + dy * dy <= 350.0 * 350.0)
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
		server_cmd("h9_veh_pilot %d go %d %d %d 300", g_truck[side][k], floatround(goal[0]), floatround(goal[1]), floatround(goal[2]) + 36);
	}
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
		client_print(id, print_center, "No truck: your side has all it may, or too few credits.");
	}
	return PLUGIN_HANDLED;
}

public st_menu_ctx(id, ent, kind)
{
	if (!g_live || !g_have_menu || kind != ST_CTX_BUILDING || ent <= 0 || !st_is_commander(id))
	{
		return;
	}
	new p = place_of_ent(ent), side = st_side(id);
	if (!p || !good_side(side))
	{
		return;
	}
	new note[24];
	if (g_stock[p] >= 0)
	{
		formatex(note, charsmax(note), "%d there", g_stock[p]);
		st_menu_row(STM_ON, "Send a supply truck", note, "The next free truck brings supplies here.", "sp_send");
	}
	if (pev(ent, pev_iuser1) == ST_KIND_FACTORY)
	{
		formatex(note, charsmax(note), "%c%d", 0xA2, get_pcvar_num(g_cv_truck_cost));
		st_menu_row(STM_ON, "Another supply truck", note, "It stands at home.", "sp_buy");
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!g_live || !st_is_commander(id))
	{
		return;
	}
	new side = st_side(id);
	if (equal(action, "sp_send"))
	{
		new p = place_of_ent(ent);
		client_print(id, print_center, (p && order(side, 0, 0, p, 0)) ? "A supply truck is on its way." : "No supply truck is free.");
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
	for (new side = 1; g_live && veh > 0 && side <= 2; side++)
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

public nat_take()
{
	return change(get_param(1), get_param(2), max(get_param(3), 0));
}

public nat_give()
{
	return change(get_param(1), get_param(2), -max(get_param(3), 0));
}
