/*
 * st_vff.sma -- STRATEGY: vehicle friendly fire on players, faction soldiers and vehicles (cvar st_vehicle_ff, default 0; live).
 *
 * 0: nothing fired from a vehicle (guns, shells and their splash, artillery) and no vehicle's wheels hurt their own side, and a
 * man's own weapons do nothing to his side's vehicles, whatever mp_friendlyfire is. 1: they hurt their own side. The firer's own
 * splash keeps the game's rules. Buildings, towers, sentries and mechs apply the same rule in their own plugins (st_vff.inc).
 * mp.dll is not changed, so with 1 and mp_friendlyfire 0 a friendly man is still not hurt by being run over.
 * ASCII only, explicit braces, no warnings. GPLv3.
 */

#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <st_api>
#include <st_vff>

#define PLUGIN  "ST Vehicle FF"
#define VERSION "0.1"
#define AUTHOR  "tsm"

new g_cv_ff;
new g_maxplayers;
new bool:g_monsters;
new g_hidden[4097];   // a vehicle's side, set aside while its own side's hit is applied

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_ff = register_cvar("st_vehicle_ff", "0");   // 1: vehicles' fire and wheels hurt their own side
	new map[32];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6))
	{
		return;
	}
	g_maxplayers = get_maxplayers();
	RegisterHam(Ham_TakeDamage, "player", "fw_player", 0);
	// one class's table is every vehicle's (mp.dll CH9Vehicle)
	new probe = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "h9_veh_truck"));
	if (probe > 0 && pev_valid(probe))
	{
		engfunc(EngFunc_RemoveEntity, probe);
		RegisterHam(Ham_TakeDamage, "h9_veh_truck", "fw_vehicle", 0);
		RegisterHam(Ham_TakeDamage, "h9_veh_truck", "fw_vehicle_after", 1);
	}
	set_task(2.0, "find_soldiers", _, _, _, "b");
}

/// The soldiers' class is msscript's (ms_npc): hooked from the first one seen.
public find_soldiers()
{
	if (g_monsters)
	{
		return;
	}
	new ent = engfunc(EngFunc_FindEntityByString, g_maxplayers, "classname", "ms_npc");
	if (ent > 0 && pev_valid(ent))
	{
		g_monsters = true;
		RegisterHamFromEntity(Ham_TakeDamage, ent, "fw_soldier", 0);
	}
}

public fw_player(id, inflictor, attacker, Float:damage, bits)
{
	if (id < 1 || id > g_maxplayers || !st_active())
	{
		return HAM_IGNORED;
	}
	return judge(St_VffHit(id, st_side(id), inflictor, attacker, bits), inflictor);
}

public fw_soldier(ent, inflictor, attacker, Float:damage, bits)
{
	if (!pev_valid(ent) || !st_active())
	{
		return HAM_IGNORED;
	}
	return judge(St_VffHit(ent, pev(ent, pev_team), inflictor, attacker, bits), inflictor);
}

judge(what, inflictor)
{
	if (what == ST_VFF_BLOCK)
	{
		return HAM_SUPERCEDE;
	}
	if (what == ST_VFF_THROUGH)
	{
		SetHamParamEntity(3, inflictor);   // credited to the shell or the vehicle: no teammate rule stops it, nobody is paid
		return HAM_HANDLED;
	}
	return HAM_IGNORED;
}

public fw_vehicle(ent, inflictor, attacker, Float:damage, bits)
{
	if (ent < 1 || ent > 4096 || !pev_valid(ent))
	{
		return HAM_IGNORED;
	}
	new side = pev(ent, pev_team);
	new what = St_VffHit(ent, side, inflictor, attacker, bits);
	if (what == ST_VFF_BLOCK)
	{
		return HAM_SUPERCEDE;
	}
	if (what == ST_VFF_THROUGH)
	{
		g_hidden[ent] = side;
		set_pev(ent, pev_team, 0);   // mp.dll refuses its own side's hit: for this one hit it has none
		return HAM_HANDLED;
	}
	// a man's own weapons on his side's vehicle
	if (!get_pcvar_num(g_cv_ff) && attacker >= 1 && attacker <= g_maxplayers && st_active() && side >= 1 && st_side(attacker) == side)
	{
		return HAM_SUPERCEDE;
	}
	return HAM_IGNORED;
}

public fw_vehicle_after(ent)
{
	if (ent >= 1 && ent <= 4096 && g_hidden[ent] && pev_valid(ent))
	{
		set_pev(ent, pev_team, g_hidden[ent]);
		g_hidden[ent] = 0;
	}
}
