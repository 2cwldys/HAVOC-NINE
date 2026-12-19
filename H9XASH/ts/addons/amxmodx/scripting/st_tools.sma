/*
 * st_tools.sma -- STRATEGY: the two held tools (docs\STRATEGY.txt 5.2), the game's side handed to st_build (include\st_api.inc).
 *
 * THE TOOLS are weapons of H9's reTS, made only on a Strategy map (a map named h9_st_: reTS precaches them nowhere else and its
 * arsenal takes them nowhere else). st_loadout hands them out at each spawn, outside the kit's slots (st_tool_weapon,
 * st_kit_weapon):
 *   47  the SAPPER'S TORCH, every player's: the left mouse button held works on what its flame touches (building a frame up,
 *       repairing a damaged building); the right one is a light whack with it.
 *   48  the CONSTRUCTION KIT, the commander's and every Combat Engineer's: the left mouse button opens the build menu.
 *
 * HOW THE GAME TELLS US. reTS (SDK-licensed) and the plugins (GPL) meet only through messages, cvars, natives and forwards, never
 * shared code. Neither tool fires a round: each stroke of the torch (every 0.2 seconds while the trigger is held) and each press
 * of the kit plays the event events/h9_stwork.sc, which every client near draws (the torch's flame and sparks, the kit's chirp)
 * and which this plugin reads as the game library plays it (fakemeta's FM_PlaybackEvent):
 *     invoker   the player
 *     iparam1   the entity the torch's stroke touched along his look, within 96 units of his eye (0: the world or nothing)
 *     iparam2   1 a stroke of the torch, 2 a press of the kit (dlls\ts_weapon_info.h TS_STWORK_*)
 *     origin    the point the stroke touched; bparam1 1 when it touched something
 * A stroke is st_build_work(id, ent, 0) (ent 0 when it touched no entity: st_build then finds the building along his look itself, as
 * a tank trap, which is not solid, is never touched): st_build decides whether it counts (his side's frame or damaged building,
 * within st_eng_range, in play) and how fast (rate 0: st_build_eng_rate for an Engineer, 100 for anyone else), and holds the
 * stroke for 0.3 seconds, longer than the torch's 0.2 between strokes. A stroke on a vehicle (h9_veh_*, M3) is st_vehicle_repair(id,
 * ent) instead: st_vehicles repairs his side's vehicle at st_repair_rate_vehicle a second (8.2). A press of the kit is st_build_menu(id): st_build opens
 * the menu with what he may place, or tells him why not. Nothing a client sends reaches this: the event is the server's own.
 *
 * ONLY IN STRATEGY. Off an h9_st_ map the event is not precached, the hook is not made and nothing here runs; with ts_strategy or
 * st_build missing the native filter lets it load, inert.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 * Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <fakemeta>
#include <st_api>

#define PLUGIN  "ST Tools"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define TL_EVENT        "events/h9_stwork.sc"
#define TL_TORCH        1       // iparam2: a stroke of the Sapper's Torch
#define TL_KIT          2       // iparam2: a press of the construction kit

new g_event;                    // the event's index; 0 off a Strategy map
new g_maxplayers;
new bool:g_have_build = true;   // cleared by the native filter when st_build (or the core) is missing
new bool:g_have_veh = true;     // cleared by the native filter when st_vehicles is missing

public plugin_natives()
{
	set_native_filter("native_filter");
}

/// Lets every st_* native be missing instead of refusing to load: a missing one answers 0, which reads as "nothing done".
public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_vehicle_", 11))
	{
		g_have_veh = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3))
	{
		g_have_build = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	new map[32];
	get_mapname(map, charsmax(map));
	if (equali(map, "h9_st_", 6))
	{
		g_event = engfunc(EngFunc_PrecacheEvent, 1, TL_EVENT);
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_maxplayers = get_maxplayers();
	if (g_event > 0)
	{
		register_forward(FM_PlaybackEvent, "fw_playback");
	}
}

/// A stroke of the torch goes to st_build_work (to st_vehicle_repair on a vehicle), a press of the kit to st_build_menu.
public fw_playback(flags, invoker, eventid, Float:delay, Float:origin[3], Float:angles[3], Float:f1, Float:f2, i1, i2, b1, b2)
{
	if (eventid != g_event || g_event <= 0 || invoker < 1 || invoker > g_maxplayers)
	{
		return FMRES_IGNORED;
	}
	if (!is_user_alive(invoker) || !st_active())
	{
		return FMRES_IGNORED;
	}
	if (i2 == TL_TORCH)
	{
		if (i1 > g_maxplayers && b1 != 0 && pev_valid(i1) && is_vehicle(i1))
		{
			if (g_have_veh)
			{
				st_vehicle_repair(invoker, i1);
			}
		}
		else if (g_have_build)
		{
			// a building it touched; else (the world, nothing, a tank trap no trace meets) st_build looks along his look itself
			st_build_work(invoker, (i1 > g_maxplayers && b1 != 0 && pev_valid(i1)) ? i1 : 0, 0);
		}
	}
	else if (i2 == TL_KIT && g_have_build)
	{
		st_build_menu(invoker);
	}
	return FMRES_IGNORED;
}

/// A Strategy vehicle of reTS (h9_veh_tank, h9_veh_apc, h9_veh_truck; not its shell).
bool:is_vehicle(ent)
{
	new cls[16];
	pev(ent, pev_classname, cls, charsmax(cls));
	return equal(cls, "h9_veh_", 7) && !equal(cls, "h9_veh_shell");
}
