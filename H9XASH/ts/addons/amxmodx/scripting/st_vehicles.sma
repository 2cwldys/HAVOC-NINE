/*
 * st_vehicles.sma -- STRATEGY: the ground vehicles, the plugins' side (docs\STRATEGY.txt 8; M3).
 *
 * THE VEHICLES are entities of H9's reTS (dlls\h9_vehicle.cpp, SDK-licensed): h9_veh_tank, h9_veh_apc, h9_veh_truck, h9_veh_buggy and
 * h9_veh_arty. reTS drives
 * them, seats their crews, fires their guns, takes their damage by facing and leaves their wrecks. reTS and the plugins (GPL) meet only
 * through entities, keys, pev fields and server commands, never shared code:
 *   spawn     this plugin makes the entity (CreateNamedEntity), sets its place and its keys (side, steal, crewdies, wrecktime, and the
 *             design's hooks hull, plates, power, weight, maxweight, design) and spawns it. reTS removes one it cannot dress (a map that
 *             is not Strategy's and placed none: its models are not precached).
 *   read      team its side; iuser1 its type (1 tank, 2 APC, 3 truck, 4 buggy, 5 artillery, 7 the Mech walker: st_mech's); vuser2[1] the deploy (4 going down, 8 set,
 *             16 packing up), vuser2[2] the artillery's marks; iuser2 the seats taken, a bit each; iuser3 1 once a wreck;
 *             health / max_health; euser1..4 the players in seats 1..4; enemy the last player who hurt it (its killer once a wreck).
 *   commands  h9_veh_board <player> <vehicle> [seat], h9_veh_leave <player>, h9_veh_repair <vehicle> <amount>, h9_veh_remove <vehicle>,
 *             h9_veh_deploy <vehicle> <0|1>, h9_veh_act <player> <action> [arg], h9_veh_marks <vehicle> <n> [slot kind x y z]...
 *
 * THE ARTILLERY (8.4) fires at its gunner's own aim or at a mark of the side's: this plugin hands reTS the side's marks it may fire at
 * (the commander's attack marks, unless st_arty_radar 1, and the players' order marks) as they change, and registers st_arty_*, which
 * reTS reads by name.
 *
 * WHAT IT DOES
 *   - keeps the match's vehicles in a table (handles 1 to ST_VEH_MAX), its own spawns and any other a map or an admin made;
 *   - natives for the other plugins (st_api.inc's ST_VEHICLES block): spawn and despawn by type and side, the table, boarding and
 *     unboarding (a bot is a player: st_units seats its RCBots through st_vehicle_board), repair by the Sapper's Torch (st_tools calls
 *     st_vehicle_repair for a stroke on a vehicle), deploy;
 *   - forwards: st_vehicle_spawned, st_vehicle_destroyed (with the killer), st_vehicle_crew (a seat taken or left), st_vehicle_kill (a
 *     kill made from a vehicle's seat), so the core and the radar hear of them; the side is told in chat when one of its vehicles falls;
 *   - the admin's test: amx_st_vehicle <tank|apc|truck> [side] spawns one at his aim; amx_st_vehicle remove takes away the one he aims
 *     at; amx_st_vehicle list.
 * The factory, purchases, requests and designs are st_factory's (M3's second pass): they spawn through st_vehicle_spawn (its design
 * string is the hook: hull, plates, power, weight, maxweight, top (the chassis's top speed, a light or heavy tank on the tank type) and
 * design) and pay with st_pool_spend; nothing here charges anyone. The command truck is st_build's (st_vehicle_spawn "truck").
 *
 * ONLY IN STRATEGY: nothing runs, and no command answers but to say so, unless st_active(). Off Strategy maps reTS makes no vehicle.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 * Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <tsm_api>
#include <st_api>
#include <st_dev>
#include <st_menu>   // the Strategy window's rows and the vehicle's E menu (include\st_menu.inc; st_menu.amxx)
#include <st_side>
#include <st_botwork>   // a bot at work holds the torch

#define PLUGIN  "ST Vehicles"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define SV_SLOTS        129
#define SV_TICK         0.25    // seconds between two looks at the vehicles
#define SV_TASK_TICK    83400
#define SV_SCAN_EVERY   4       // ticks between two looks for vehicles nobody registered
#define SV_NEUTRAL_HOLD 60.0    // seconds an empty vehicle of nobody's stays the side's that last had it
#define SV_TOOL_STROKE  0.2     // the Sapper's Torch's stroke, seconds (reTS TS_STWORK)
#define SV_TRACK_L      64      // pev vuser2.y, as mp.dll publishes it: the left track is off
#define SV_TRACK_R      128     // and the right one
#define SV_FIX_GAP      1.0     // a track's repair starts over after the torch has been away this long

new const g_classes[ST_VEH_TYPES + 1][] = { "", "h9_veh_tank", "h9_veh_apc", "h9_veh_truck", "h9_veh_buggy", "h9_veh_arty", "h9_veh_heli", "h9_veh_walker", "h9_veh_gunship", "h9_veh_supply", "h9_veh_vtol" };
new const g_names[ST_VEH_TYPES + 1][] = { "", "tank", "apc", "truck", "buggy", "arty", "heli", "walker", "gunship", "supply", "vtol" };
new const g_titles[ST_VEH_TYPES + 1][] = { "", "Tank", "APC", "Truck", "Buggy", "Artillery", "Helicopter", "Mech walker", "Gunship", "Supply truck", "VTOL gunship" };

new g_ent[ST_VEH_MAX + 1];          // 0: a free handle
new g_type[ST_VEH_MAX + 1];
new g_vside[ST_VEH_MAX + 1];
new bool:g_neutral[ST_VEH_MAX + 1];      // made for nobody: it is its crew's side's while it has one (neutral_side)
new Float:g_held_at[ST_VEH_MAX + 1];     // when a neutral one last had a crew, or a crew was called to it
new bool:g_wreck[ST_VEH_MAX + 1];
new g_crew[ST_VEH_MAX + 1][ST_VEH_SEATS]; // the player in each seat as last seen (0 none)
new g_max;                          // the highest handle in use this match
new g_maxplayers;
new g_ticks;
new bool:g_have_core = true;        // the core's natives (ts_strategy); cleared by the native filter when it is missing

new g_cv_on, g_cv_steal, g_cv_wreck, g_cv_crew_dies, g_cv_repair, g_cv_gunship, g_cv_vtol, g_cv_track_fix;
new g_tracks[ST_VEH_MAX + 1];       // the tracks off as last seen (SV_TRACK_*)
new Float:g_fix_done[ST_VEH_MAX + 1];  // seconds of torch on the track being fixed
new Float:g_fix_last[ST_VEH_MAX + 1];
new g_cv_eng_rate;                  // st_build's st_build_eng_rate, when it is there
new g_cv_arty_radar;
new g_cv_eng_cool;                  // ts_matchmode's tsm_eng_cooldown: an Engineer's rearm of a vehicle waits this long (8.9.4)
new Float:g_rearm_at[SV_SLOTS];     // when each Engineer may next rearm a vehicle

// THE MENUS (st_menu.inc): what each type's guns hold full (8.9.4; reTS h9_vehicle_calc.h), for the rows' rounds; 0 past its guns
new const g_full[ST_VEH_TYPES + 1][4] = {
	{ 0, 0, 0, 0 }, { 30, 300, 300, 0 }, { 300, 0, 0, 0 }, { 300, 0, 0, 0 }, { 300, 0, 0, 0 }, { 20, 0, 0, 0 }, { 300, 300, 0, 0 }, { 0, 0, 0, 0 }, { 24, 300, 300, 300 }, { 0, 0, 0, 0 }, { 24, 150, 0, 0 }
};
#define SV_PAGE_LIST    41          // the Vehicles tab's page listing the side's vehicles (st_factory builds pages 0 and its own)
#define SV_ENG_REACH    220.0       // how near a vehicle an Engineer rearms it from
new g_marks_sent[ST_VEH_MAX + 1][192]; // the marks last handed to each artillery (h9_veh_marks), so only a change is sent
new g_fw_spawned, g_fw_destroyed, g_fw_crew, g_fw_kill;

/* ---- start ---------------------------------------------------------------------------------------------------------------- */

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_vehicles");
	register_native("st_vehicle_spawn", "nat_spawn");
	register_native("st_vehicle_despawn", "nat_despawn");
	register_native("st_vehicle_claim", "nat_claim");
	register_native("st_vehicle_max", "nat_max");
	register_native("st_vehicle_info", "nat_info");
	register_native("st_vehicle_of", "nat_of");
	register_native("st_vehicle_list", "nat_list");
	register_native("st_vehicle_board", "nat_board");
	register_native("st_vehicle_unboard", "nat_unboard");
	register_native("st_vehicle_seat", "nat_seat");
	register_native("st_vehicle_repair", "nat_repair");
	register_native("st_vehicle_deploy", "nat_deploy");
	register_native("st_vehicle_act", "nat_act");
	register_native("st_vehicle_state", "nat_state");
	register_native("st_vehicle_rearm", "nat_rearm");
	register_native("st_vehicle_fix", "nat_fix");
	register_native("st_vehicle_status", "nat_status");
}

// The core's natives and the match mode's (missing: inert).
public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_walker_", 10) || equal(name, "st_menu_", 8))
	{
		return PLUGIN_HANDLED; // st_mech's (the walker) and st_menu's: called only when their library is there
	}
	if (equal(name, "st_", 3) || equal(name, "tsm_", 4))
	{
		g_have_core = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

/// st_mech is loaded (the walker's natives are bound).
bool:have_mech()
{
	return LibraryExists("st_mech", LibType_Library) != 0;
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on         = register_cvar("st_vehicles",            "1");    // 0: no vehicle is spawned or tracked by the plugins
	g_cv_steal      = register_cvar("st_veh_steal",           "0");    // 1: the enemy may climb into a side's vehicles (8.2)
	g_cv_gunship    = register_cvar("st_gunship",             "1");    // 0: no gunship is made (8.16)
	g_cv_vtol       = register_cvar("st_vtol",                "1");    // 0: no VTOL gunship is made nor offered (8.11.9)
	// tracks shot off (8.22): mp.dll reads the first three by name and does the breaking; the repair is here
	register_cvar("st_veh_tracks",      "1");     // 0: no track is ever shot off
	register_cvar("st_veh_track_hp",    "150");   // the damage a track takes before it comes off
	register_cvar("st_veh_track_share", "0.5");   // the share of a hit on a bare side's lower part its track takes
	g_cv_track_fix  = register_cvar("st_veh_track_fix", "8");      // seconds of the Sapper's Torch to put a track back
	g_cv_wreck      = register_cvar("st_veh_wreck",           "60");   // seconds a wreck stays (8.1)
	g_cv_crew_dies  = register_cvar("st_veh_crew_dies",       "1");    // 1: everyone aboard dies when it is destroyed (8.1); 0: put out
	g_cv_repair     = register_cvar("st_repair_rate_vehicle", "25");   // hp a second the Sapper's Torch repairs a vehicle (8.2)
	// the artillery (8.4): reTS reads these by name
	register_cvar("st_arty_deploy", "6");      // seconds the artillery takes to deploy, and to pack up
	register_cvar("st_veh_mg_men",       "0.45");  // the share of its damage a vehicle's machine gun does to men
	register_cvar("st_veh_ai_men_reach", "2000"); // how far an AI gunner's MG shoots at men (3500 at vehicles); 0: as far
	register_cvar("st_arty_drive_pack", "1");  // 1: a person who holds W or S at the wheel packs it up
	register_cvar("st_arty_min",    "2000");   // its least range, units across the ground
	register_cvar("st_arty_max",    "10000");  // its greatest range
	register_cvar("st_arty_damage", "300");    // a shell's damage, whole within a quarter of the radius
	register_cvar("st_arty_radius", "400");    // a shell's splash, nothing past it
	register_cvar("st_arty_rate",   "6");      // seconds between two shells
	register_cvar("st_arty_spread", "150");    // the most a shell lands from its mark, at the greatest range (nearer, less)
	g_cv_arty_radar = register_cvar("st_arty_radar", "0"); // 1: the commander's attack marks are no target (8.4: they need a Radar Mast, not built yet)
	// heat, ammunition, stalls (8.9.2, 8.9.4, 8.9.5): reTS reads these by name
	register_cvar("st_veh_heat",          "1");   // 0: no heat, no overheating
	register_cvar("st_veh_heat_warn",     "80");  // the heat the crew's HUD flashes and warns at
	register_cvar("st_veh_overheat_time", "4");   // seconds an overheated vehicle cannot fire or move; it comes back at 40 heat
	register_cvar("st_veh_throttle_heat", "2");   // heat a second full throttle makes (a Performance engine's twice)
	register_cvar("st_veh_ammo",          "1");   // 0: the vehicles' guns never run dry
	register_cvar("st_veh_stall",         "1");   // 0: no engine stalls
	register_cvar("st_veh_stall_time",    "3");   // seconds a stalled engine cannot restart
	register_cvar("st_veh_stall_damaged", "15");  // percent a hit into the hull stalls a vehicle under a third of its health
	register_cvar("st_veh_restart",       "50");  // percent a turn of the starter brings a stalled engine back (more on a sound hull)
	register_cvar("st_veh_rearm",         "10");  // percent of a full load a second a depot's or a factory's pad gives (st_factory)
	g_maxplayers = get_maxplayers();

	register_concmd("amx_st_vehicle", "cmd_vehicle", ADMIN_CFG, " <tank|apc|truck|buggy|arty|heli|walker|gunship|supply|vtol> [side 0-2] | remove | list - STRATEGY: a vehicle at your aim (a test)");
	register_event("DeathMsg", "ev_death", "a");

	g_fw_spawned   = CreateMultiForward("st_vehicle_spawned", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_destroyed = CreateMultiForward("st_vehicle_destroyed", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_CELL);
	g_fw_crew      = CreateMultiForward("st_vehicle_crew", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_CELL);
	g_fw_kill      = CreateMultiForward("st_vehicle_kill", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	set_task(SV_TICK, "task_tick", SV_TASK_TICK, _, _, "b");
}

public plugin_precache()
{
	precache_sound("items/9mmclip1.wav"); // an Engineer's rearm of a vehicle (the game's own clip sound)
}

public plugin_cfg()
{
	g_cv_eng_rate = get_cvar_pointer("st_build_eng_rate");
	g_cv_eng_cool = get_cvar_pointer("tsm_eng_cooldown");
}

bool:active()
{
	return g_have_core && get_pcvar_num(g_cv_on) != 0 && st_active();
}

/* ---- the table -------------------------------------------------------------------------------------------------------------- */

/// The vehicle type (ST_VEH_*) of an entity by its classname; 0 for anything else.
type_of_ent(ent)
{
	if (ent <= g_maxplayers || !pev_valid(ent))
	{
		return 0;
	}
	new cls[24];
	pev(ent, pev_classname, cls, charsmax(cls));
	for (new t = 1; t <= ST_VEH_TYPES; t++)
	{
		if (equal(cls, g_classes[t]))
		{
			return t;
		}
	}
	return 0;
}

/// The type a name names ("tank", "apc", "truck", "buggy", "arty", "walker", any case; or the classname); 0 for none.
type_by_name(const name[])
{
	if (equali(name, "artillery"))
	{
		return ST_VEH_ARTY;
	}
	for (new t = 1; t <= ST_VEH_TYPES; t++)
	{
		if (equali(name, g_names[t]) || equali(name, g_classes[t]))
		{
			return t;
		}
	}
	return 0;
}

handle_of(ent)
{
	if (ent <= 0)
	{
		return 0;
	}
	for (new h = 1; h <= g_max; h++)
	{
		if (g_ent[h] == ent)
		{
			return h;
		}
	}
	return 0;
}

/// Puts a vehicle in the table (once); its handle, 0 when the table is full.
register_vehicle(ent)
{
	new h = handle_of(ent);
	if (h)
	{
		return h;
	}
	new t = type_of_ent(ent);
	if (!t)
	{
		return 0;
	}
	for (h = 1; h <= ST_VEH_MAX; h++)
	{
		if (!g_ent[h])
		{
			break;
		}
	}
	if (h > ST_VEH_MAX)
	{
		return 0;
	}
	g_ent[h] = ent;
	g_type[h] = t;
	g_marks_sent[h][0] = 0;
	g_vside[h] = pev(ent, pev_team);
	g_neutral[h] = t != ST_VEH_WALKER && !St_IsSide(g_vside[h]);
	g_held_at[h] = 0.0;
	g_wreck[h] = pev(ent, pev_iuser3) != 0;
	for (new s = 0; s < ST_VEH_SEATS; s++)
	{
		g_crew[h][s] = 0;
	}
	if (h > g_max)
	{
		g_max = h;
	}
	new ret;
	ExecuteForward(g_fw_spawned, ret, ent, t, g_vside[h]);
	return h;
}

free_handle(h)
{
	g_ent[h] = 0;
	g_type[h] = 0;
	g_wreck[h] = false;
	while (g_max > 0 && !g_ent[g_max])
	{
		g_max--;
	}
}

/// A vehicle made for nobody (side 0) belongs to the side whose crew sits in it, so that a crew can be called to it, the Engineer repairs it and
/// the enemy fires at it. mp.dll still lets anyone climb in. A minute after the last one left it is nobody's again.
neutral_side(h, ent, const crew[ST_VEH_SEATS])
{
	if (!g_neutral[h] || pev(ent, pev_iuser3))
	{
		return;
	}
	new side = 0;
	for (new s = 0; s < ST_VEH_SEATS; s++)
	{
		new his = (crew[s] && is_user_connected(crew[s])) ? st_side(crew[s]) : 0;
		if (!St_IsSide(his))
		{
			continue;
		}
		if (his == g_vside[h])
		{
			side = his;   // one of those who hold it is still aboard
			break;
		}
		if (!side)
		{
			side = his;
		}
	}
	if (side || pev(ent, pev_iuser2))
	{
		g_held_at[h] = get_gametime();
	}
	else if (get_gametime() - g_held_at[h] < SV_NEUTRAL_HOLD)
	{
		return;
	}
	if (side || !pev(ent, pev_iuser2))
	{
		set_side(h, ent, side);
	}
}

set_side(h, ent, side)
{
	if (g_vside[h] != side)
	{
		g_vside[h] = side;
		set_pev(ent, pev_team, side);
	}
}

/// st_vehicle_claim(ent, side): a neutral vehicle goes to the side, unless another side holds it. 1 when it is the side's.
public nat_claim(plugin, params)
{
	new ent = get_param(1), side = get_param(2), h = handle_of(ent);
	if (!h || !pev_valid(ent) || pev(ent, pev_iuser3) || !St_IsSide(side))
	{
		return 0;
	}
	if (g_neutral[h] && !g_vside[h])
	{
		g_held_at[h] = get_gametime();
		set_side(h, ent, side);
	}
	return g_vside[h] == side ? 1 : 0;
}

/// The players in a vehicle's seats now: seats 1..4 from euser1..4; the rest, players held by it (their owner) for the seats left.
read_crew(ent, crew[ST_VEH_SEATS])
{
	new bits = pev(ent, pev_iuser2);
	new fields[4] = { pev_euser1, pev_euser2, pev_euser3, pev_euser4 };
	for (new s = 0; s < ST_VEH_SEATS; s++)
	{
		crew[s] = 0;
	}
	for (new s = 0; s < 4; s++)
	{
		new p = pev(ent, fields[s]);
		crew[s] = (p >= 1 && p <= g_maxplayers && (bits & (1 << s))) ? p : 0;
	}
	if (bits >> 4)
	{
		for (new p = 1; p <= g_maxplayers; p++)
		{
			if (!is_user_connected(p) || pev(p, pev_owner) != ent || crew[0] == p || crew[1] == p || crew[2] == p || crew[3] == p)
			{
				continue;
			}
			for (new s = 4; s < ST_VEH_SEATS; s++)
			{
				if ((bits & (1 << s)) && !crew[s])
				{
					crew[s] = p;
					break;
				}
			}
		}
	}
}

/* ---- the tick: wrecks, crews, strays -------------------------------------------------------------------------------------- */

public task_tick()
{
	if (!active())
	{
		return;
	}
	g_ticks++;
	if (g_ticks % SV_SCAN_EVERY == 0)
	{
		for (new t = 1; t <= ST_VEH_TYPES; t++)
		{
			new ent = 0;
			while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", g_classes[t])) > 0)
			{
				if (!handle_of(ent) && !(pev(ent, pev_flags) & FL_KILLME))
				{
					register_vehicle(ent);
				}
			}
		}
	}
	new crew[ST_VEH_SEATS], ret;
	for (new h = 1; h <= g_max; h++)
	{
		new ent = g_ent[h];
		if (!ent)
		{
			continue;
		}
		if (!pev_valid(ent) || type_of_ent(ent) != g_type[h])
		{
			// gone (its wreck's time is up, or removed): its crew, if any was left, has left
			for (new s = 0; s < ST_VEH_SEATS; s++)
			{
				if (g_crew[h][s])
				{
					ExecuteForward(g_fw_crew, ret, ent, g_crew[h][s], s + 1, 0);
					g_crew[h][s] = 0;
				}
			}
			free_handle(h);
			continue;
		}
		read_crew(ent, crew);
		neutral_side(h, ent, crew);
		tell_tracks(h, ent, crew);
		for (new s = 0; s < ST_VEH_SEATS; s++)
		{
			if (crew[s] == g_crew[h][s])
			{
				continue;
			}
			if (g_crew[h][s])
			{
				ExecuteForward(g_fw_crew, ret, ent, g_crew[h][s], s + 1, 0);
			}
			if (crew[s])
			{
				ExecuteForward(g_fw_crew, ret, ent, crew[s], s + 1, 1);
			}
			g_crew[h][s] = crew[s];
		}
		if (g_type[h] == ST_VEH_ARTY && !pev(ent, pev_iuser3))
		{
			send_marks(h, ent);
		}
		if (!g_wreck[h] && pev(ent, pev_iuser3))
		{
			g_wreck[h] = true;
			new killer = pev(ent, pev_enemy);
			if (killer < 1 || killer > g_maxplayers)
			{
				killer = 0;
			}
			ExecuteForward(g_fw_destroyed, ret, ent, g_type[h], g_vside[h], killer);
			tell_side(g_vside[h], killer, g_type[h]);
		}
	}
}

/// The artillery's targets (8.4): the side's marks it may fire at, handed to reTS (h9_veh_marks) when they change. The commander's attack
/// marks (unless st_arty_radar 1) and the players' order marks; never a move, defend or rally mark.
send_marks(h, ent)
{
	new side = pev(ent, pev_team);
	new list[192], n = 0, Float:at[3];
	if (St_IsSide(side))
	{
		for (new slot = 0; slot < ST_MARK_SLOTS; slot++)
		{
			new kind = st_mark_info(side, slot, at);
			if (kind == ST_MARK_ORDER || (kind == ST_MARK_ATTACK && !get_pcvar_num(g_cv_arty_radar)))
			{
				format(list, charsmax(list), "%s %d %d %.0f %.0f %.0f", list, slot, kind, at[0], at[1], at[2]);
				n++;
			}
		}
	}
	if (equal(list, g_marks_sent[h]))
	{
		return;
	}
	copy(g_marks_sent[h], charsmax(g_marks_sent[]), list);
	server_cmd("h9_veh_marks %d %d%s", ent, n, list);
}

tell_side(side, killer, type)
{
	if (!St_IsSide(side))
	{
		return;
	}
	new name[32];
	if (killer)
	{
		get_user_name(killer, name, charsmax(name));
	}
	// our side's loss (STRATEGY.txt 15.10): merged into "3 of our vehicles destroyed"; the enemy hears of its kill
	if (killer)
	{
		st_notify(ST_TO_SIDE(side), ST_NK_VEHICLE, ST_NL_WARN, side, "Vehicle lost", "# of our vehicles destroyed", "Our %s was destroyed by %s.",
			g_titles[type], name);
	}
	else
	{
		st_notify(ST_TO_SIDE(side), ST_NK_VEHICLE, ST_NL_WARN, side, "Vehicle lost", "# of our vehicles destroyed", "Our %s was destroyed.", g_titles[type]);
	}
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		st_notify(ST_TO_SIDE(foe), ST_NK_VEHICLE, ST_NL_INFO | ST_NF_GOOD, side, "Enemy vehicle destroyed", "# enemy vehicles destroyed",
			"An enemy %s was destroyed.", g_titles[type]);
	}
}

/// A kill made from a vehicle's seat: the killer is held by it (his owner), so st_vehicle_kill names the vehicle.
public ev_death()
{
	if (!active())
	{
		return;
	}
	new killer = read_data(1), victim = read_data(2);
	if (killer < 1 || killer > g_maxplayers || killer == victim || !is_user_connected(killer))
	{
		return;
	}
	new ent = pev(killer, pev_owner);
	if (ent > g_maxplayers && handle_of(ent))
	{
		new ret;
		ExecuteForward(g_fw_kill, ret, ent, killer, victim);
	}
}

/* ---- spawning ------------------------------------------------------------------------------------------------------------- */

kv_set(ent, const classname[], const key[], const value[])
{
	set_kvd(0, KV_ClassName, classname);
	set_kvd(0, KV_KeyName, key);
	set_kvd(0, KV_Value, value);
	set_kvd(0, KV_fHandled, 0);
	dllfunc(DLLFunc_KeyValue, ent, 0);
}

/// Makes a vehicle: type ST_VEH_*, side 0..2, standing at origin facing yaw. design: "key value" pairs over the stock design (the
/// factory's hook: "hull 2600 plates 6 3 2 power 1.25"), or "". Returns its entity, 0 when reTS refused it.
spawn_vehicle(type, side, const Float:origin[3], Float:yaw, const design[])
{
	if (type < 1 || type > ST_VEH_TYPES || (type == ST_VEH_GUNSHIP && !get_pcvar_num(g_cv_gunship)) || (type == ST_VEH_VTOL && !get_pcvar_num(g_cv_vtol)))
	{
		return 0;
	}
	if (type == ST_VEH_WALKER)
	{
		// st_mech's walker: no reTS entity, no design keys (8.5: its own arms)
		new w = have_mech() ? st_walker_spawn(St_IsSide(side) ? side : 0, origin, yaw) : 0;
		if (w)
		{
			register_vehicle(w);
		}
		return w;
	}
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, g_classes[type]));
	if (ent <= 0)
	{
		return 0;
	}
	new Float:angles[3];
	angles[1] = yaw;
	set_pev(ent, pev_origin, origin);
	set_pev(ent, pev_angles, angles);
	new value[16];
	num_to_str(clamp(side, 0, St_Sides()), value, charsmax(value));
	kv_set(ent, g_classes[type], "side", value);
	num_to_str(get_pcvar_num(g_cv_steal) ? 1 : 0, value, charsmax(value));
	kv_set(ent, g_classes[type], "steal", value);
	num_to_str(get_pcvar_num(g_cv_crew_dies) ? 1 : 0, value, charsmax(value));
	kv_set(ent, g_classes[type], "crewdies", value);
	num_to_str(clamp(get_pcvar_num(g_cv_wreck), 1, 3600), value, charsmax(value));
	kv_set(ent, g_classes[type], "wrecktime", value);
	apply_design(ent, g_classes[type], design);
	dllfunc(DLLFunc_Spawn, ent);
	if (!pev_valid(ent) || (pev(ent, pev_flags) & FL_KILLME))
	{
		return 0;
	}
	register_vehicle(ent);
	return ent;
}

/// The design string: words, "key value" (plates and mounts take three values), each handed to reTS as a key.
apply_design(ent, const classname[], const design[])
{
	new rest[256], left[256], key[16], value[48];
	copy(rest, charsmax(rest), design);
	trim(rest);
	while (rest[0])
	{
		copy(left, charsmax(left), rest);
		strtok(left, key, charsmax(key), rest, charsmax(rest), ' ', 1);
		if (!key[0])
		{
			break;
		}
		new parts = (equali(key, "plates") || equali(key, "mounts")) ? 3 : 1;
		value[0] = 0;
		for (new i = 0; i < parts && rest[0]; i++)
		{
			new word[32];
			copy(left, charsmax(left), rest);
			strtok(left, word, charsmax(word), rest, charsmax(rest), ' ', 1);
			if (i)
			{
				add(value, charsmax(value), " ");
			}
			add(value, charsmax(value), word);
		}
		if (equali(key, "hull") || equali(key, "plates") || equali(key, "power") || equali(key, "weight") || equali(key, "maxweight") ||
			equali(key, "top") || equali(key, "design") || equali(key, "heatout") || equali(key, "stall") || equali(key, "throttle") ||
			equali(key, "mounts") || equali(key, "plating") || equali(key, "decoys"))
		{
			kv_set(ent, classname, key, value);
		}
	}
}

/* ---- natives (st_api.inc's ST_VEHICLES block) ------------------------------------------------------------------------------ */

/// st_vehicle_spawn(const type[], side, const Float:origin[3], Float:yaw = 0.0, const design[] = ""): the entity, 0 refused.
public nat_spawn(plugin, params)
{
	if (!active())
	{
		return 0;
	}
	new name[24], design[256], Float:origin[3];
	get_string(1, name, charsmax(name));
	get_array_f(3, origin, 3);
	if (params >= 5)
	{
		get_string(5, design, charsmax(design));
	}
	return spawn_vehicle(type_by_name(name), get_param(2), origin, params >= 4 ? get_param_f(4) : 0.0, design);
}

/// st_vehicle_despawn(ent): takes it away now, its crew put out first. 1 when it was a vehicle.
public nat_despawn(plugin, params)
{
	new ent = get_param(1);
	if (!type_of_ent(ent))
	{
		return 0;
	}
	if (type_of_ent(ent) == ST_VEH_WALKER)
	{
		return have_mech() ? st_walker_remove(ent) : 0;
	}
	server_cmd("h9_veh_remove %d", ent);
	server_exec();
	return 1;
}

public nat_max(plugin, params)
{
	return g_max;
}

/// st_vehicle_info(handle, &ent, &type, &side, &bool:alive, &crew, &Float:health, &Float:maxhealth): 1 when the handle holds one.
public nat_info(plugin, params)
{
	new h = get_param(1);
	if (h < 1 || h > g_max || !g_ent[h] || !pev_valid(g_ent[h]))
	{
		return 0;
	}
	new ent = g_ent[h];
	set_param_byref(2, ent);
	set_param_byref(3, g_type[h]);
	set_param_byref(4, g_vside[h]);
	set_param_byref(5, (pev(ent, pev_iuser3) == 0) ? 1 : 0);
	set_param_byref(6, pev(ent, pev_iuser2));
	new Float:hp, Float:most;
	pev(ent, pev_health, hp);
	pev(ent, pev_max_health, most);
	set_float_byref(7, hp);
	set_float_byref(8, most);
	return 1;
}

public nat_of(plugin, params)
{
	return handle_of(get_param(1));
}

/// st_vehicle_list(side, out[], max, bool:wrecks = false): the vehicles of a side (0: every side), standing unless wrecks.
public nat_list(plugin, params)
{
	new side = get_param(1), most = get_param(3), bool:wrecks = params >= 4 && get_param(4) != 0;
	new out[ST_VEH_MAX], n = 0;
	for (new h = 1; h <= g_max && n < most && n < ST_VEH_MAX; h++)
	{
		new ent = g_ent[h];
		if (!ent || !pev_valid(ent) || (side && g_vside[h] != side) || (!wrecks && pev(ent, pev_iuser3)))
		{
			continue;
		}
		out[n++] = ent;
	}
	if (n)
	{
		set_array(2, out, n);
	}
	return n;
}

/// st_vehicle_board(id, ent, seat = 0): seats a player (a bot, a test) in seat 1..8, or the nearest free one (0). 1 when he sat.
public nat_board(plugin, params)
{
	new id = get_param(1), ent = get_param(2), seat = params >= 3 ? get_param(3) : 0;
	if (!active() || id < 1 || id > g_maxplayers || !is_user_alive(id) || !type_of_ent(ent) || pev(ent, pev_iuser3))
	{
		return 0;
	}
	new side = pev(ent, pev_team);
	if (side && pev(id, pev_team) != side && !get_pcvar_num(g_cv_steal))
	{
		return 0;
	}
	if (type_of_ent(ent) == ST_VEH_WALKER)
	{
		return have_mech() && seat <= 1 ? st_walker_board(id, ent) : 0;
	}
	if (seat > 0)
	{
		server_cmd("h9_veh_board %d %d %d", id, ent, seat);
	}
	else
	{
		server_cmd("h9_veh_board %d %d", id, ent);
	}
	server_exec();
	return pev(id, pev_owner) == ent ? 1 : 0;
}

/// st_vehicle_unboard(id): out of his seat, beside the vehicle. 1 when he was in one.
public nat_unboard(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id > g_maxplayers || !is_user_connected(id))
	{
		return 0;
	}
	new ent = pev(id, pev_owner);
	if (!type_of_ent(ent))
	{
		return 0;
	}
	if (type_of_ent(ent) == ST_VEH_WALKER)
	{
		return have_mech() ? st_walker_leave(id) : 0;
	}
	server_cmd("h9_veh_leave %d", id);
	server_exec();
	return 1;
}

/// st_vehicle_seat(id, &seat): the vehicle he sits in (0 none) and his seat, 1..8.
public nat_seat(plugin, params)
{
	new id = get_param(1);
	set_param_byref(2, 0);
	if (id < 1 || id > g_maxplayers || !is_user_connected(id))
	{
		return 0;
	}
	new ent = pev(id, pev_owner);
	new h = type_of_ent(ent) ? handle_of(ent) : 0;
	if (!h)
	{
		return 0;
	}
	new crew[ST_VEH_SEATS];
	read_crew(ent, crew);
	for (new s = 0; s < ST_VEH_SEATS; s++)
	{
		if (crew[s] == id)
		{
			set_param_byref(2, s + 1);
			return ent;
		}
	}
	return 0;
}

/// st_vehicle_repair(id, ent): one stroke of the Sapper's Torch on a vehicle (st_tools), at st_repair_rate_vehicle hp a second over
/// the stroke, an Engineer st_build_eng_rate times as fast. Only his own side's, within reach, in play. 1 when it counted.
public nat_repair(plugin, params)
{
	new id = get_param(1), ent = get_param(2);
	if (!active() || id < 1 || id > g_maxplayers || !is_user_alive(id) || !type_of_ent(ent) || pev(ent, pev_iuser3))
	{
		return 0;
	}
	if (st_phase() != ST_PHASE_PLAY || pev(ent, pev_team) != pev(id, pev_team))
	{
		return 0;
	}
	if (tracks_off(ent) && pev(id, pev_owner) != ent)   // a track first, and from outside (8.22)
	{
		fix_track(id, ent);
		St_BotWork(id, ent);
		return 1;
	}
	new Float:hp, Float:most;
	pev(ent, pev_health, hp);
	pev(ent, pev_max_health, most);
	if (hp >= most)
	{
		return 0;
	}
	St_BotWork(id, ent);
	new Float:rate = get_pcvar_float(g_cv_repair) * SV_TOOL_STROKE;
	new eng = tsm_class_of_perk(TSM_PERK_ENGINEER);
	if (eng > 0 && tsm_class_of(id) == eng && g_cv_eng_rate)
	{
		rate *= floatmax(get_pcvar_float(g_cv_eng_rate), 1.0);
	}
	if (type_of_ent(ent) == ST_VEH_WALKER)
	{
		return have_mech() && st_walker_repair(ent, rate) > 0.0;
	}
	server_cmd("h9_veh_repair %d %.1f", ent, rate);
	server_exec();
	return 1;
}

tracks_off(ent)
{
	new Float:v[3];
	pev(ent, pev_vuser2, v);
	return floatround(v[1]) & (SV_TRACK_L | SV_TRACK_R);
}

/// The torch works on the track at the side he stands on (the other one when that is whole): st_veh_track_fix seconds of strokes,
/// an Engineer st_build_eng_rate times as fast; then mp.dll puts it back.
fix_track(id, ent)
{
	new h = handle_of(ent), off = tracks_off(ent);
	new eng = tsm_class_of_perk(TSM_PERK_ENGINEER);
	new Float:step = SV_TOOL_STROKE;
	if (eng > 0 && tsm_class_of(id) == eng && g_cv_eng_rate)
	{
		step *= floatmax(get_pcvar_float(g_cv_eng_rate), 1.0);
	}
	if (!h)
	{
		return;
	}
	new Float:now = get_gametime();
	if (now - g_fix_last[h] > SV_FIX_GAP)
	{
		g_fix_done[h] = 0.0;
	}
	g_fix_last[h] = now;
	g_fix_done[h] += step;
	new Float:me[3], Float:at[3], Float:angles[3];
	pev(id, pev_origin, me);
	pev(ent, pev_origin, at);
	pev(ent, pev_angles, angles);
	new bool:right = (me[0] - at[0]) * floatsin(angles[1], degrees) - (me[1] - at[1]) * floatcos(angles[1], degrees) > 0.0;
	if (!(off & (right ? SV_TRACK_R : SV_TRACK_L)))
	{
		right = !right;
	}
	new Float:need = floatmax(get_pcvar_float(g_cv_track_fix), SV_TOOL_STROKE);
	if (g_fix_done[h] < need)
	{
		if (!st_notify_progress(id, ST_LIVE_BUILD, ST_NK_VEHICLE, ST_NL_INFO, floatround(g_fix_done[h] * 1000.0 / need), 0.6, "Fixing the %s track", right ? "right" : "left"))
		{
			client_print(id, print_center, "Fixing the %s track: %d%%", right ? "right" : "left", floatround(g_fix_done[h] * 100.0 / need, floatround_floor));
		}
		return;
	}
	g_fix_done[h] = 0.0;
	st_notify_progress(id, ST_LIVE_BUILD, ST_NK_VEHICLE, ST_NL_INFO, -1, 0.1, "");
	server_cmd("h9_veh_track %d %d 0", ent, right ? 1 : 0);
	server_exec();
	st_notify(id, ST_NK_VEHICLE, ST_NL_INFO | ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Track fixed", "", "The %s track is back on.", right ? "right" : "left");
}

/// A track newly off: its crew is told what to do.
tell_tracks(h, ent, const crew[])
{
	new off = tracks_off(ent), fresh = off & ~g_tracks[h];
	g_tracks[h] = off;
	if (!fresh)
	{
		return;
	}
	for (new s = 0; s < ST_VEH_SEATS; s++)
	{
		if (crew[s] > 0 && crew[s] <= g_maxplayers && is_user_connected(crew[s]))
		{
			st_notify(crew[s], ST_NK_VEHICLE, ST_NL_ALERT | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Track off", "", "%s TRACK OFF: get out and fix it with the Sapper's Torch",
				(fresh & SV_TRACK_L) ? ((fresh & SV_TRACK_R) ? "BOTH: EACH" : "LEFT") : "RIGHT");
		}
	}
}

/// st_vehicle_deploy(ent, bool:on): the APC's deployed pose (it cannot move; the mobile spawn's, 11.2). 1 when it was a vehicle.
public nat_deploy(plugin, params)
{
	new ent = get_param(1);
	if (!type_of_ent(ent) || type_of_ent(ent) == ST_VEH_WALKER)
	{
		return 0;
	}
	server_cmd("h9_veh_deploy %d %d", ent, get_param(2) ? 1 : 0);
	server_exec();
	return 1;
}

/// st_vehicle_act(id, const action[], const arg[] = ""): a vehicle action for a seated player (reTS h9_veh_act). 1 when he sits in one.
public nat_act(plugin, params)
{
	new id = get_param(1);
	if (!active() || id < 1 || id > g_maxplayers || !is_user_alive(id) || !type_of_ent(pev(id, pev_owner)))
	{
		return 0;
	}
	new action[16], arg[16];
	get_string(2, action, charsmax(action));
	if (params >= 3)
	{
		get_string(3, arg, charsmax(arg));
	}
	// only words reTS knows go to the console: letters, digits
	for (new i = 0; action[i]; i++)
	{
		if (!isalnum(action[i]))
		{
			return 0;
		}
	}
	for (new i = 0; arg[i]; i++)
	{
		if (!isalnum(arg[i]))
		{
			return 0;
		}
	}
	server_cmd("h9_veh_act %d %s %s", id, action, arg);
	server_exec();
	return 1;
}

/// st_vehicle_rearm(ent, Float:share): each weapon's ammunition by that share of a full load (reTS h9_veh_rearm; a walker's, st_mech).
public nat_rearm(plugin, params)
{
	new ent = get_param(1), t = type_of_ent(ent);
	new Float:share = floatclamp(get_param_f(2), 0.0, 1.0);
	if (!t || pev(ent, pev_iuser3))
	{
		return 0;
	}
	if (t == ST_VEH_WALKER)
	{
		if (have_mech())
		{
			st_walker_rearm(ent, share);
		}
		return 1;
	}
	server_cmd("h9_veh_rearm %d %.3f", ent, share);
	server_exec();
	return 1;
}

/// st_vehicle_fix(ent, Float:hp): repaired by hp, the hull first (reTS h9_veh_repair; a walker's health, st_mech).
public nat_fix(plugin, params)
{
	new ent = get_param(1), t = type_of_ent(ent);
	new Float:hp = get_param_f(2);
	if (!t || pev(ent, pev_iuser3) || hp <= 0.0)
	{
		return 0;
	}
	if (t == ST_VEH_WALKER)
	{
		if (have_mech())
		{
			st_walker_repair(ent, hp);
		}
		return 1;
	}
	server_cmd("h9_veh_repair %d %.1f", ent, hp);
	server_exec();
	return 1;
}

/// st_vehicle_status(ent, &Float:heat, &bool:stalled, &bool:overheated, ammo[4]): reTS's pev fields (fuser1, vuser2[1], vuser1, vuser2[0]).
public nat_status(plugin, params)
{
	new ent = get_param(1), t = type_of_ent(ent);
	if (!t)
	{
		return 0;
	}
	new Float:heat, Float:v1[3], Float:v2[3], ammo[4];
	if (t != ST_VEH_WALKER)
	{
		pev(ent, pev_fuser1, heat);
		pev(ent, pev_vuser1, v1);
		pev(ent, pev_vuser2, v2);
	}
	new bits = floatround(v2[1]);
	ammo[0] = floatround(v1[0]);
	ammo[1] = floatround(v1[1]);
	ammo[2] = floatround(v1[2]);
	ammo[3] = floatround(v2[0]);
	set_float_byref(2, heat);
	set_param_byref(3, (bits & 1) ? 1 : 0);
	set_param_byref(4, (bits & 2) ? 1 : 0);
	set_array(5, ammo, 4);
	return 1;
}

/// st_vehicle_state(ent, &deploy, &marks = 0): deploy 0 travelling, 1 deploying, 2 deployed, 3 packing up; the artillery's marks.
public nat_state(plugin, params)
{
	new ent = get_param(1);
	if (!type_of_ent(ent))
	{
		return 0;
	}
	new Float:v[3];
	pev(ent, pev_vuser2, v);
	new bits = floatround(v[1]);
	set_param_byref(2, (bits & 4) ? 1 : ((bits & 8) ? 2 : ((bits & 16) ? 3 : 0)));
	if (params >= 3)
	{
		set_param_byref(3, floatround(v[2]));
	}
	return 1;
}

/* ---- the menus: the vehicle's rows, the side's vehicles, an Engineer's rearm (include\st_menu.inc) ---------------------------- */

/// What a vehicle is doing, in a few words for a row's note: its health, heat, rounds and state (reTS's pev fields; a walker's health).
status_note(ent, type, out[], len)
{
	new Float:hp, Float:most;
	pev(ent, pev_health, hp);
	pev(ent, pev_max_health, most);
	new pct = floatround(hp * 100.0 / floatmax(most, 1.0));
	if (type == ST_VEH_WALKER)
	{
		formatex(out, len, "%d%%  walker", pct);
		return;
	}
	new Float:heat, Float:v1[3], Float:v2[3];
	pev(ent, pev_fuser1, heat);
	pev(ent, pev_vuser1, v1);
	pev(ent, pev_vuser2, v2);
	new bits = floatround(v2[1]), ammo[4];
	ammo[0] = floatround(v1[0]);
	ammo[1] = floatround(v1[1]);
	ammo[2] = floatround(v1[2]);
	ammo[3] = floatround(v2[0]);
	// the rounds left as a share of the fullest gun's load: what runs out first is what matters
	new low = 100;
	for (new i = 0; i < 4; i++)
	{
		if (g_full[type][i] > 0)
		{
			low = min(low, ammo[i] * 100 / g_full[type][i]);
		}
	}
	new what[16];
	if (bits & 2)
	{
		copy(what, charsmax(what), "  OVERHEATED");
	}
	else if (bits & 1)
	{
		copy(what, charsmax(what), "  STALLED");
	}
	else if (bits & 4)
	{
		copy(what, charsmax(what), "  deploying");
	}
	else if (bits & 8)
	{
		copy(what, charsmax(what), "  deployed");
	}
	else if (bits & 16)
	{
		copy(what, charsmax(what), "  packing up");
	}
	formatex(out, len, "%d%%  heat %d  ammo %d%%%s", pct, floatround(heat), low, what);
}

/// The vehicle he sits in and his seat (1 to 8); 0 none.
my_vehicle(id, &seat)
{
	seat = 0;
	new ent = pev(id, pev_owner);
	new h = type_of_ent(ent) ? handle_of(ent) : 0;
	if (!h)
	{
		return 0;
	}
	new crew[ST_VEH_SEATS];
	read_crew(ent, crew);
	for (new s = 0; s < ST_VEH_SEATS; s++)
	{
		if (crew[s] == id)
		{
			seat = s + 1;
			return ent;
		}
	}
	return 0;
}

/// In a seat: his vehicle's state and what his seat can do: the artillery's deploy (driver, gunner) and target (gunner), his seat's
/// weapon groups (two guns), the starter of a stalled engine (driver). The keys do the same in the seat (Q, attack2, F).
seat_rows(id)
{
	new seat, ent = my_vehicle(id, seat);
	if (!ent)
	{
		return;
	}
	new type = type_of_ent(ent), note[34], label[28];
	status_note(ent, type, note, charsmax(note));
	formatex(label, charsmax(label), "Your %s", g_titles[type]);
	st_menu_row(STM_HEAD, label, note);
	if (type == ST_VEH_WALKER)
	{
		return;
	}
	new Float:v2[3];
	pev(ent, pev_vuser2, v2);
	new bits = floatround(v2[1]), marks = floatround(v2[2]), packed = pev(ent, pev_impulse);
	if (type == ST_VEH_ARTY && seat <= 2)
	{
		new bool:down = (bits & (4 | 8)) != 0;
		st_menu_row(STM_ON, down ? "Pack up" : "Deploy", (bits & 4) ? "the legs going down" : ((bits & 8) ? "deployed" : "stand still first"),
			down ? "Raise the legs and the spade to drive (Q in the seat)." : "Lower the legs and the spade: it fires only deployed, and holds still (Q in the seat).",
			"vdeploy");
	}
	if (type == ST_VEH_ARTY && seat == 2 && (bits & 8))
	{
		new target = (packed >> 16) & 15;
		if (target)
		{
			formatex(note, charsmax(note), "now: mark %d of %d", target, marks);
		}
		else
		{
			formatex(note, charsmax(note), marks ? "now: your aim, %d marks" : "now: your aim", marks);
		}
		st_menu_row(STM_ON, "Next target", note, "Your aim, then each of your side's attack and order marks in turn (attack2 in the seat).", "vtarget");
		if (target)
		{
			st_menu_row(STM_ON, "Fire at your aim", "", "Lay the gun on the point you look at.", "vaim");
		}
	}
	if (packed & (1 << (20 + seat - 1)))
	{
		new mode = (packed >> (2 * (seat - 1))) & 3;
		st_menu_row(STM_ON, "Weapon group", mode == 3 ? "attack fires both" : (mode == 2 ? "attack fires the second" : "attack fires the first"),
			"What attack fires: your first gun, your second, or both (F in the seat).", "vgroup");
	}
	if ((bits & 1) && seat == 1)
	{
		st_menu_row(STM_ON, "Restart engine", "stalled", "Turn the starter: it catches more often on a sound hull.", "vrestart");
	}
}

/// The Vehicles tab's page of the side's vehicles: each with its health as the bar, its heat, its rounds and what it is doing.
list_rows(side)
{
	new shown = 0, label[28], note[34];
	for (new h = 1; h <= g_max && shown < 7; h++) // with his own vehicle's rows over them and Back, a page holds 12
	{
		new ent = g_ent[h];
		if (!ent || !pev_valid(ent) || g_vside[h] != side || pev(ent, pev_iuser3))
		{
			continue;
		}
		new Float:hp, Float:most;
		pev(ent, pev_health, hp);
		pev(ent, pev_max_health, most);
		new crew = 0, bits = pev(ent, pev_iuser2);
		for (new s = 0; s < ST_VEH_SEATS; s++)
		{
			crew += (bits >> s) & 1;
		}
		formatex(label, charsmax(label), crew ? "%s  (%d aboard)" : "%s  (empty)", g_titles[g_type[h]], crew);
		status_note(ent, g_type[h], note, charsmax(note));
		new action[12];
		formatex(action, charsmax(action), "vinfo%d", ent);
		st_menu_row(STM_ON, label, note, "Its health as the bar; its heat (100 overheats), the rounds left of its emptiest gun, what it is doing.", action,
			floatround(hp * 100.0 / floatmax(most, 1.0)));
		shown++;
	}
	if (!shown)
	{
		st_menu_row(0, "No vehicle standing", "", "Order them at the factory (the first page).");
	}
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
	new bool:cmdr = st_is_commander(id);
	// his own vehicle's rows: a player's on the Team tab; the commander's at the top of the side's vehicles (the Vehicles tab's first
	// page is the factory's, and full)
	if ((tab == ST_TAB_TEAM && page == 0 && !cmdr) || (tab == ST_TAB_VEHICLES && page == SV_PAGE_LIST && cmdr))
	{
		seat_rows(id);
	}
	if (tab != ST_TAB_VEHICLES || !cmdr)
	{
		return;
	}
	if (page == 0)
	{
		new n = 0, trouble = 0;
		for (new h = 1; h <= g_max; h++)
		{
			if (g_ent[h] && pev_valid(g_ent[h]) && g_vside[h] == side && !pev(g_ent[h], pev_iuser3))
			{
				n++;
				new Float:v2[3];
				pev(g_ent[h], pev_vuser2, v2);
				trouble += (floatround(v2[1]) & 3) ? 1 : 0;
			}
		}
		new note[34];
		formatex(note, charsmax(note), trouble ? "%d standing, %d in trouble" : "%d standing", n, trouble);
		st_menu_row(STM_ON | STM_MORE, "Side's vehicles", note, "Every vehicle of your side: health, heat, rounds, stalls.", "vlist");
	}
	else if (page == SV_PAGE_LIST)
	{
		list_rows(side);
	}
}

/// E on a vehicle: its state, and for an Engineer of its side the rearm (8.9.4: a quarter of each gun's load, once every tsm_eng_cooldown).
public st_menu_ctx(id, ent, kind)
{
	if (!active() || kind != ST_CTX_VEHICLE || !type_of_ent(ent) || pev(ent, pev_iuser3))
	{
		return;
	}
	new type = type_of_ent(ent), note[34];
	status_note(ent, type, note, charsmax(note));
	st_menu_row(STM_HEAD, "State", note);
	if (!is_engineer(id) || pev(ent, pev_team) != pev(id, pev_team))
	{
		return;
	}
	new Float:wait = g_rearm_at[id] - get_gametime();
	if (wait > 0.0)
	{
		formatex(note, charsmax(note), "in %d s", floatround(wait, floatround_ceil));
		st_menu_row(0, "Rearm a quarter", note);
	}
	else
	{
		st_menu_row(STM_ON, "Rearm a quarter", full_up(ent, type) ? "full" : "Engineer", "", "vrearm");
	}
}

bool:is_engineer(id)
{
	new eng = tsm_class_of_perk(TSM_PERK_ENGINEER);
	return eng > 0 && tsm_class_of(id) == eng;
}

/// Each of its guns holds its whole load (a walker: never known full here; st_mech says).
bool:full_up(ent, type)
{
	if (type == ST_VEH_WALKER)
	{
		return false;
	}
	new Float:v1[3], Float:v2[3], ammo[4];
	pev(ent, pev_vuser1, v1);
	pev(ent, pev_vuser2, v2);
	ammo[0] = floatround(v1[0]);
	ammo[1] = floatround(v1[1]);
	ammo[2] = floatround(v1[2]);
	ammo[3] = floatround(v2[0]);
	for (new i = 0; i < 4; i++)
	{
		if (ammo[i] < g_full[type][i])
		{
			return false;
		}
	}
	return true;
}

/// An Engineer rearms a vehicle of his side he stands at (8.9.4): a quarter of each gun's load, then tsm_eng_cooldown before the next.
/// Returns what to tell him.
engineer_rearm(id, ent, out[], len)
{
	new type = type_of_ent(ent);
	if (!is_user_alive(id) || !type || pev(ent, pev_iuser3) || !is_engineer(id) || pev(ent, pev_team) != pev(id, pev_team))
	{
		copy(out, len, "Only an Engineer rearms his side's vehicles.");
		return STM_NOTE_REFUSED;
	}
	new Float:now = get_gametime();
	if (now < g_rearm_at[id])
	{
		formatex(out, len, "Your ammunition pack is empty for %d s.", floatround(g_rearm_at[id] - now, floatround_ceil));
		return STM_NOTE_REFUSED;
	}
	new Float:a[3], Float:b[3];
	pev(id, pev_origin, a);
	pev(ent, pev_origin, b);
	a[2] = b[2];
	if (get_distance_f(a, b) > SV_ENG_REACH + 150.0)
	{
		copy(out, len, "Stand at the vehicle.");
		return STM_NOTE_REFUSED;
	}
	if (full_up(ent, type))
	{
		copy(out, len, "Its guns are full.");
		return STM_NOTE_REFUSED;
	}
	if (type == ST_VEH_WALKER)
	{
		if (!have_mech() || !st_walker_rearm(ent, 0.25))
		{
			copy(out, len, "Its arms are full.");
			return STM_NOTE_REFUSED;
		}
	}
	else
	{
		server_cmd("h9_veh_rearm %d 0.25", ent);
		server_exec();
	}
	g_rearm_at[id] = now + (g_cv_eng_cool ? floatmax(get_pcvar_float(g_cv_eng_cool), 1.0) : 30.0);
	emit_sound(ent, CHAN_ITEM, "items/9mmclip1.wav", 0.8, ATTN_NORM, 0, 95);
	copy(out, len, "Rearmed: a quarter of each gun's load.");
	return STM_NOTE_DONE;
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!active())
	{
		return;
	}
	new line[64];
	if (equal(action, "vlist"))
	{
		st_menu_page(id, SV_PAGE_LIST);
	}
	else if (equal(action, "vinfo", 5))
	{
		new v = str_to_num(action[5]);
		if (type_of_ent(v) && pev(v, pev_team) == st_side(id))
		{
			new note[34], Float:org[3];
			status_note(v, type_of_ent(v), note, charsmax(note));
			pev(v, pev_origin, org);
			st_menu_note(id, STM_NOTE_PLAIN, "%s at %.0f %.0f: %s", g_titles[type_of_ent(v)], org[0], org[1], note);
		}
	}
	else if (equal(action, "vrearm"))
	{
		new level = engineer_rearm(id, ent, line, charsmax(line));
		st_menu_note(id, level, "%s", line);
	}
	else if (equal(action, "vdeploy") || equal(action, "vtarget") || equal(action, "vaim") || equal(action, "vgroup") || equal(action, "vrestart"))
	{
		new seat;
		if (!my_vehicle(id, seat))
		{
			st_menu_note(id, STM_NOTE_REFUSED, "You are in no vehicle.");
			return;
		}
		if (equal(action, "vdeploy"))
		{
			server_cmd("h9_veh_act %d deploy", id);
		}
		else if (equal(action, "vtarget"))
		{
			server_cmd("h9_veh_act %d target next", id);
		}
		else if (equal(action, "vaim"))
		{
			server_cmd("h9_veh_act %d target aim", id);
		}
		else if (equal(action, "vgroup"))
		{
			server_cmd("h9_veh_act %d group", id);
		}
		else
		{
			server_cmd("h9_veh_act %d restart", id);
		}
		server_exec();
		st_menu_note(id, STM_NOTE_DONE, equal(action, "vrestart") ? "The starter turns..." : "Done.");
	}
	#pragma unused tab, page
}

/* ---- the admin's test --------------------------------------------------------------------------------------------------------- */

/// Where the admin aims: the floor under the point his look meets (4096 units), and the vehicle there if he aims at one.
aim_point(id, Float:at[3], &hit)
{
	new Float:eye[3], Float:ofs[3], Float:ang[3], Float:dir[3], Float:end[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	eye[0] += ofs[0];
	eye[1] += ofs[1];
	eye[2] += ofs[2];
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, dir);
	for (new i = 0; i < 3; i++)
	{
		end[i] = eye[i] + dir[i] * 4096.0;
	}
	new tr = create_tr2();
	engfunc(EngFunc_TraceLine, eye, end, DONT_IGNORE_MONSTERS, id, tr);
	get_tr2(tr, TR_vecEndPos, at);
	hit = get_tr2(tr, TR_pHit);
	// the floor under that point
	new Float:down[3];
	down[0] = at[0] - dir[0] * 16.0;
	down[1] = at[1] - dir[1] * 16.0;
	down[2] = at[2] - 1024.0;
	new Float:from[3];
	from[0] = down[0];
	from[1] = down[1];
	from[2] = at[2] + 8.0;
	engfunc(EngFunc_TraceLine, from, down, IGNORE_MONSTERS, id, tr);
	get_tr2(tr, TR_vecEndPos, at);
	free_tr2(tr);
	at[2] += 4.0;
}

public cmd_vehicle(id, level, cid)
{
	if (!St_DevAccess(id, level, cid, 2))
	{
		return PLUGIN_HANDLED;
	}
	if (!active())
	{
		console_print(id, "[ST] Vehicles are only on a Strategy map (h9_st_), with st_vehicles 1.");
		return PLUGIN_HANDLED;
	}
	new arg[16];
	read_argv(1, arg, charsmax(arg));
	if (equali(arg, "list"))
	{
		for (new h = 1; h <= g_max; h++)
		{
			if (g_ent[h] && pev_valid(g_ent[h]))
			{
				new Float:hp;
				pev(g_ent[h], pev_health, hp);
				console_print(id, "  %d: #%d %s side %d health %.0f%s", h, g_ent[h], g_titles[g_type[h]], g_vside[h], hp,
					pev(g_ent[h], pev_iuser3) ? " (wreck)" : "");
			}
		}
		return PLUGIN_HANDLED;
	}
	if (id < 1 || !is_user_alive(id))
	{
		console_print(id, "[ST] Use it from the game, alive: the vehicle stands where you aim.");
		return PLUGIN_HANDLED;
	}
	new Float:at[3], hit;
	aim_point(id, at, hit);
	if (equali(arg, "remove"))
	{
		if (hit > g_maxplayers && type_of_ent(hit))
		{
			if (type_of_ent(hit) == ST_VEH_WALKER)
			{
				if (have_mech())
				{
					st_walker_remove(hit);
				}
			}
			else
			{
				server_cmd("h9_veh_remove %d", hit);
				server_exec();
			}
			console_print(id, "[ST] Removed.");
		}
		else
		{
			console_print(id, "[ST] Aim at a vehicle.");
		}
		return PLUGIN_HANDLED;
	}
	new type = type_by_name(arg);
	if (!type)
	{
		console_print(id, "[ST] amx_st_vehicle <tank|apc|truck|buggy|arty|heli|walker|gunship|supply|vtol> [side 0-2] | remove | list");
		return PLUGIN_HANDLED;
	}
	new side = st_side(id);
	if (read_argc() > 2)
	{
		new s[8];
		read_argv(2, s, charsmax(s));
		if (!is_str_num(s) || str_to_num(s) > St_Sides())
		{
			console_print(id, "[ST] The side is a number: 1 to %d, 0 for nobody's (anyone may climb in). Leave it out for your own.", St_Sides());
			return PLUGIN_HANDLED;
		}
		side = str_to_num(s);
	}
	new Float:ang[3];
	pev(id, pev_v_angle, ang);
	new ent = spawn_vehicle(type, clamp(side, 0, St_Sides()), at, ang[1], "");
	if (ent)
	{
		console_print(id, "[ST] A %s of side %d, #%d.", g_titles[type], clamp(side, 0, St_Sides()), ent);
		log_amx("amx_st_vehicle: %s side %d at %.0f %.0f %.0f", g_titles[type], clamp(side, 0, St_Sides()), at[0], at[1], at[2]);
	}
	else
	{
		console_print(id, "[ST] reTS refused it (its models are not on this map's precache list: is this an h9_st_ map?).");
	}
	return PLUGIN_HANDLED;
}
