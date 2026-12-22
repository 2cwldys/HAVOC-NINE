/*
 * st_supply.sma -- STRATEGY: barracks need supplies (STRATEGY.txt 11.5; include\st_supply.inc the rules).
 *
 * The side's home base (its base zone) makes supplies into a home stock. A barracks inside it draws from that stock; every other has
 * its own, spent one a respawn, and is closed for spawning when empty. A supply truck loads at home and unloads at a barracks; a
 * soldier drives it while no player does. ts_strategy.amxx does the spawning: it is told each barracks' stock (st_spawn_supply) and
 * says when one is spent (the forward st_supply_spent). st_supply 0 (the default): none of this, respawns as before.
 */
#include <amxmodx>
#include <fakemeta>
#include <st_api>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search
#include <st_side>
#include <st_supply>

#define PLUGIN  "ST Supply"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define SP_SLOTS   33
#define SP_NEAR    500.0     // a truck this near a barracks unloads
#define SP_STILL   20.0      // units a second: standing
#define SP_AI_WAIT 5         // seconds an empty truck stands before a soldier takes the wheel
#define SP_STUCK   20        // seconds without getting on before an AI truck is sent again

new g_cv_on, g_cv_rate, g_cv_zone_pct, g_cv_home_cap, g_cv_home_start, g_cv_home_radius, g_cv_bar_cap, g_cv_bar_start;
new g_cv_truck_cap, g_cv_load_rate, g_cv_charge, g_cv_truck_respawn, g_cv_truck_type, g_cv_ai;

new bool:g_live;                        // the system is running this round
new g_home[3];                          // hundredths of a supply at each side's home
new Float:g_home_at[3][3];
new bool:g_home_known[3];
new g_stock[ST_MAX_SPAWNS + 1];         // an outlying barracks' supplies; -1 not one seen yet
new bool:g_warned[ST_MAX_SPAWNS + 1];
new g_truck[3], g_cargo[3], g_driver[3], g_idle[3], g_stuck[3], g_goal[3];
new Float:g_truck_back[3];              // when a lost truck is given again
new Float:g_last[3][3];

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on            = register_cvar("st_supply",                    "0");     // 1: barracks need supplies
	g_cv_rate          = register_cvar("st_supply_rate",               "12");    // supplies the home base makes a minute
	g_cv_zone_pct      = register_cvar("st_supply_zone_pct",           "10");    // percent faster for each zone held
	g_cv_home_cap      = register_cvar("st_supply_home_cap",           "200");
	g_cv_home_start    = register_cvar("st_supply_home_start",         "60");
	g_cv_home_radius   = register_cvar("st_supply_home_radius",        "2500");  // a barracks this near home draws from the home stock
	g_cv_bar_cap       = register_cvar("st_supply_barracks_cap",       "30");
	g_cv_bar_start     = register_cvar("st_supply_barracks_start",     "10");    // a new outlying barracks
	g_cv_truck_cap     = register_cvar("st_supply_truck_cap",          "60");
	g_cv_load_rate     = register_cvar("st_supply_load_rate",          "10");    // supplies a second, loading and unloading
	g_cv_charge        = register_cvar("st_supply_charge_credits",     "0");     // 1: a respawn costs credits as well
	g_cv_truck_respawn = register_cvar("st_supply_truck_respawn",      "90");    // seconds before a lost free truck is back
	g_cv_truck_type    = register_cvar("st_supply_truck_type",         "truck");
	g_cv_ai            = register_cvar("st_supply_ai",                 "1");     // 1: a soldier drives the truck while no player does
}

public plugin_natives()
{
	register_native("st_supply_info", "nat_info");
	register_native("st_supply_barracks", "nat_barracks");
}

public plugin_cfg()
{
	new map[32];
	get_mapname(map, charsmax(map));
	if (equali(map, "h9_st_", 6))
	{
		set_task(1.0, "task_second", 83201, _, _, "b");
	}
}

/// st_supply_info(side, &home, &home_cap, &cargo, &truck): 0 while the system is off.
public nat_info()
{
	new side = get_param(1);
	if (!g_live || side < 1 || side > 2)
	{
		return 0;
	}
	set_param_byref(2, g_home[side] / ST_SUP_PART);
	set_param_byref(3, get_pcvar_num(g_cv_home_cap));
	set_param_byref(4, g_cargo[side]);
	set_param_byref(5, g_truck[side]);
	return 1;
}

/// st_supply_barracks(spawn, &amount, &cap): 0 while the system is off or spawn is no barracks.
public nat_barracks()
{
	new h = get_param(1), side, kind, bool:ready, Float:at[3];
	if (!g_live || h < 1 || h > ST_MAX_SPAWNS || !st_spawn_info(h, side, kind, ready, at) || kind != ST_SPAWN_BARRACKS || side < 1 || side > 2)
	{
		return 0;
	}
	if (at_home(side, at))
	{
		set_param_byref(2, g_home[side] / ST_SUP_PART);
		set_param_byref(3, get_pcvar_num(g_cv_home_cap));
	}
	else
	{
		set_param_byref(2, max(g_stock[h], 0));
		set_param_byref(3, get_pcvar_num(g_cv_bar_cap));
	}
	return 1;
}

bool:at_home(side, const Float:at[3])
{
	new Float:dx = at[0] - g_home_at[side][0], Float:dy = at[1] - g_home_at[side][1];
	new Float:r = get_pcvar_float(g_cv_home_radius);
	return g_home_known[side] && dx * dx + dy * dy <= r * r;
}

find_homes()
{
	new n = st_zone_count();
	for (new z = 1; z <= n; z++)
	{
		new name[32], Float:o[3], Float:r, Float:height, base, start;
		if (st_zone_info(z, name, charsmax(name), o, r, height, base, start) && (base == 1 || base == 2))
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
		g_truck[side] = 0;
		g_cargo[side] = 0;
		g_driver[side] = 0;
		g_idle[side] = 0;
		g_truck_back[side] = 0.0;
		g_home_known[side] = false;
	}
	arrayset(g_stock, -1, sizeof g_stock);
	arrayset(g_warned, false, sizeof g_warned);
	find_homes();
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
		driver_out(side);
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
	for (new side = 1; side <= 2; side++)
	{
		g_home[side] = min(g_home[side] + St_SupplyMade(1000, get_pcvar_num(g_cv_rate), zones_held(side), get_pcvar_num(g_cv_zone_pct)),
			get_pcvar_num(g_cv_home_cap) * ST_SUP_PART);
	}
	barracks_tick();
	for (new side = 1; side <= 2; side++)
	{
		truck_tick(side);
	}
}

/// Every barracks' stock told to the spawning.
barracks_tick()
{
	new bool:free = get_pcvar_num(g_cv_charge) == 0;
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		new side, kind, bool:ready, Float:at[3];
		if (!st_spawn_info(h, side, kind, ready, at) || kind != ST_SPAWN_BARRACKS || side < 1 || side > 2)
		{
			g_stock[h] = -1;
			continue;
		}
		if (at_home(side, at))
		{
			g_stock[h] = -1;
			st_spawn_supply(h, g_home[side] / ST_SUP_PART, free);
			continue;
		}
		if (!ready)
		{
			st_spawn_supply(h, 0, free);
			continue;
		}
		if (g_stock[h] < 0)
		{
			g_stock[h] = min(get_pcvar_num(g_cv_bar_start), get_pcvar_num(g_cv_bar_cap));
			g_warned[h] = false;
		}
		st_spawn_supply(h, g_stock[h], free);
		if (g_stock[h] > get_pcvar_num(g_cv_bar_cap) / 5)
		{
			g_warned[h] = false;
		}
		else if (!g_warned[h])
		{
			g_warned[h] = true;
			st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_WARN, side, "Barracks low", "", "A barracks is low on supplies: %d left.", g_stock[h]);
		}
	}
}

/// ts_strategy: a respawn used one supply of this barracks.
public st_supply_spent(h)
{
	new side, kind, bool:ready, Float:at[3];
	if (!g_live || h < 1 || h > ST_MAX_SPAWNS || !st_spawn_info(h, side, kind, ready, at) || side < 1 || side > 2)
	{
		return;
	}
	if (at_home(side, at))
	{
		g_home[side] = max(g_home[side] - ST_SUP_PART, 0);
		return;
	}
	if (g_stock[h] > 0 && --g_stock[h] == 0)
	{
		st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "Barracks empty", "", "A barracks has run out of supplies: nobody respawns there until a delivery.");
	}
}

/* ---- the truck ---------------------------------------------------------------------------------------------------- */

/// The side's supply truck as st_vehicles knows it: true while it lives, with its crew of players.
bool:truck_alive(side, &crew)
{
	new most = st_vehicle_max();
	for (new h = 1; h <= most; h++)
	{
		new ent, type, s, bool:alive, c, Float:hp, Float:hpmax;
		if (st_vehicle_info(h, ent, type, s, alive, c, hp, hpmax) && ent == g_truck[side])
		{
			crew = c;
			return alive;
		}
	}
	return false;
}

truck_tick(side)
{
	new crew = 0;
	if (g_truck[side] && (!pev_valid(g_truck[side]) || !truck_alive(side, crew)))
	{
		driver_out(side);
		g_truck[side] = 0;
		g_cargo[side] = 0;
		g_truck_back[side] = get_gametime() + get_pcvar_float(g_cv_truck_respawn);
		st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "Supply truck lost", "", "Our supply truck was destroyed, and its cargo with it.");
	}
	if (!g_truck[side])
	{
		truck_give(side);
		return;
	}
	new veh = g_truck[side], Float:at[3], Float:vel[3];
	pev(veh, pev_origin, at);
	pev(veh, pev_velocity, vel);
	new bool:still = vel[0] * vel[0] + vel[1] * vel[1] < SP_STILL * SP_STILL;
	if (still)
	{
		cargo_tick(side, at);
	}
	drive_tick(side, at, crew);
}

truck_give(side)
{
	if (!g_home_known[side] || get_gametime() < g_truck_back[side])
	{
		return;
	}
	new type[16], Float:at[3];
	get_pcvar_string(g_cv_truck_type, type, charsmax(type));
	for (new k = 0; k < 8; k++)
	{
		at = g_home_at[side];
		at[0] += floatcos(float(k) * 45.0, degrees) * 500.0;
		at[1] += floatsin(float(k) * 45.0, degrees) * 500.0;
		at[2] += 80.0;
		if (engfunc(EngFunc_PointContents, at) == CONTENTS_SOLID)
		{
			continue;
		}
		new ent = st_vehicle_spawn(type, side, at, 0.0);
		if (ent > 0)
		{
			g_truck[side] = ent;
			g_idle[side] = 0;
			st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_INFO, side, "Supply truck", "", "A supply truck stands at home. Stop at home to load, at a barracks to unload.");
			return;
		}
	}
	g_truck_back[side] = get_gametime() + 10.0;
}

/// Standing: load at home, unload at an own outlying barracks.
cargo_tick(side, const Float:at[3])
{
	if (at_home(side, at))
	{
		new n = St_SupplyMove(g_home[side] / ST_SUP_PART, g_cargo[side], get_pcvar_num(g_cv_truck_cap), get_pcvar_num(g_cv_load_rate));
		g_home[side] -= n * ST_SUP_PART;
		g_cargo[side] += n;
		return;
	}
	new h = barracks_near(side, at);
	if (!h || g_cargo[side] <= 0)
	{
		return;
	}
	new n = St_SupplyMove(g_cargo[side], g_stock[h], get_pcvar_num(g_cv_bar_cap), get_pcvar_num(g_cv_load_rate));
	if (n <= 0)
	{
		return;
	}
	g_stock[h] += n;
	g_cargo[side] -= n;
	if (g_cargo[side] == 0 || g_stock[h] >= get_pcvar_num(g_cv_bar_cap))
	{
		new who[32] = "A soldier", crew[1];
		new driver = pev(g_truck[side], pev_euser1);
		if (driver > 0 && driver <= get_maxplayers() && is_user_connected(driver))
		{
			get_user_name(driver, who, charsmax(who));
		}
		crew[0] = 0;
		st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NF_GOOD, side, "Delivery made", "", "%s delivered supplies: the barracks has %d.", who, g_stock[h]);
	}
}

barracks_near(side, const Float:at[3])
{
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		new s, kind, bool:ready, Float:o[3];
		if (g_stock[h] >= 0 && st_spawn_info(h, s, kind, ready, o) && s == side && ready && get_distance_f(at, o) <= SP_NEAR)
		{
			return h;
		}
	}
	return 0;
}

/// Where the AI's truck should go: the barracks with the best claim while it has cargo, else home.
pick_goal(side, const Float:at[3], Float:goal[3])
{
	new best = 0, score = -1;
	for (new h = 1; h <= ST_MAX_SPAWNS && g_cargo[side] > 0; h++)
	{
		new s, kind, bool:ready, Float:o[3];
		if (g_stock[h] < 0 || !st_spawn_info(h, s, kind, ready, o) || s != side || !ready)
		{
			continue;
		}
		new c = St_SupplyClaim(g_stock[h], 0, get_pcvar_num(g_cv_bar_cap), floatround(get_distance_f(at, o)));
		if (c > score)
		{
			score = c;
			best = h;
			goal = o;
		}
	}
	if (best)
	{
		return best;
	}
	goal = g_home_at[side];
	return -1;
}

driver_out(side)
{
	new ent = g_driver[side];
	g_driver[side] = 0;
	g_goal[side] = 0;
	if (!ent || !pev_valid(ent))
	{
		return;
	}
	new veh = g_truck[side];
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

/// A soldier for the wheel, made beside the truck.
driver_in(side, const Float:at[3])
{
	new marg[96];
	st_side_soldier_arg(side, marg, charsmax(marg));
	server_cmd("msscript_soldier %d %d %d %d 1%s", side, floatround(at[0]) + 140, floatround(at[1]), floatround(at[2]) + 16, marg);
	server_exec();
	new Float:near[3];
	near = at;
	near[0] += 140.0;
	new ent = 0;
	while ((ent = st_sphere_next(ent, near, 160.0)) > 0)
	{
		new mark[16];
		pev(ent, pev_noise1, mark, charsmax(mark));
		if (equal(mark, "ms_guard") && pev(ent, pev_team) == side && pev(ent, pev_iuser3) == -1)
		{
			break;
		}
	}
	if (ent <= 0)
	{
		return;
	}
	server_cmd("msscript_soldier_order %d board %d 1", ent, g_truck[side]);
	server_cmd("h9_veh_aidriver %d %d", g_truck[side], ent);
	server_exec();
	g_driver[side] = ent;
	g_stuck[side] = 0;
}

drive_tick(side, const Float:at[3], crew)
{
	if (crew > 0 || !get_pcvar_num(g_cv_ai))
	{
		// a player takes over: the soldier leaves the wheel to him
		driver_out(side);
		g_idle[side] = 0;
		return;
	}
	if (g_driver[side] && (!pev_valid(g_driver[side]) || pev(g_driver[side], pev_deadflag) != DEAD_NO))
	{
		g_driver[side] = 0;
	}
	if (!g_driver[side])
	{
		if (++g_idle[side] >= SP_AI_WAIT)
		{
			g_idle[side] = 0;
			driver_in(side, at);
		}
		return;
	}
	new Float:goal[3];
	new to = pick_goal(side, at, goal);
	new Float:dx = goal[0] - at[0], Float:dy = goal[1] - at[1];
	if (dx * dx + dy * dy <= 350.0 * 350.0)
	{
		if (g_goal[side] != 0)
		{
			g_goal[side] = 0;
			server_cmd("h9_veh_pilot %d stop", g_truck[side]);
		}
		return;
	}
	// sent when the goal changes, and again when it has not got on for a while
	if (get_distance_f(at, g_last[side]) < 8.0)
	{
		g_stuck[side]++;
	}
	else
	{
		g_stuck[side] = 0;
	}
	g_last[side] = at;
	if (to != g_goal[side] || g_stuck[side] >= SP_STUCK)
	{
		g_goal[side] = to;
		g_stuck[side] = 0;
		server_cmd("h9_veh_pilot %d go %d %d %d 300", g_truck[side], floatround(goal[0]), floatround(goal[1]), floatround(goal[2]) + 36);
	}
}
