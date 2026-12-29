/*
 * st_hitmark.sma -- STRATEGY: the hit marker (cvar st_hitmark, default 1; live). docs\STRATEGY.txt 10.2c.
 *
 * When a person's shot costs an enemy health, his game alone is told: what kind of hit (a man, his head, a machine, or armour that
 * shrugged it off), whether it was the last, and how hard. The health is compared before and after the damage, so every rule of the
 * other plugins and of mp.dll has had its say. Hits on his own side, on himself and on neutral things say nothing, nor does what
 * works without him (his sentry, his mines, the Lance): St_HmOwnShot.
 * The message is H9StNote op 17, two bytes, at most one every HM_GAP seconds a player (the best hit since the last), a kill at once.
 * It stands before st_loadout and st_build in plugins.ini: they take a hit over in their own hook, and the health must be read before.
 * ASCII only, explicit braces, no warnings. GPLv3.
 */

#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <st_api>
#include <h9_uinfo>
#include <st_hitmark>

#define PLUGIN  "ST Hitmark"
#define VERSION "0.1"
#define AUTHOR  "HAVOC 9"

#define HM_SLOTS    129             // player ids 1..128
#define HM_ENTS     4097
#define HM_GAP      0.07            // seconds between two messages to one player
#define HM_BULLET   (1 << 1)
#define HM_WALKER   "h9_veh_walker"

new g_cv_on;
new g_maxplayers;
new g_msg;
new bool:g_monsters;
new Float:g_before[HM_ENTS];        // the health before the hit being dealt; below 0: no marker for it
new Float:g_head_at[HM_SLOTS];      // when a bullet last struck this player's head
new g_kind[HM_SLOTS];               // the shooter's best hit not sent yet
new Float:g_taken[HM_SLOTS];        // what his hits since the last message cost together
new Float:g_next[HM_SLOTS];
new g_waiting;                      // how many shooters have one

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on = register_cvar("st_hitmark", "1");   // 1: a person's hits on the enemy are told to his game (cl_h9_st_hitmark draws them)
	new map[32];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6))
	{
		return;
	}
	g_maxplayers = get_maxplayers();
	g_msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
	RegisterHam(Ham_TraceAttack, "player", "fw_trace", 0);
	hook("player");
	hook("func_breakable");   // buildings, towers, sentries
	hook("info_target");      // the walkers
	new probe = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "h9_veh_truck"));   // one class's table is every vehicle's
	if (probe > 0 && pev_valid(probe))
	{
		engfunc(EngFunc_RemoveEntity, probe);
		hook("h9_veh_truck");
	}
	set_task(2.0, "find_soldiers", _, _, _, "b");
	register_forward(FM_StartFrame, "fw_frame");
}

hook(const cls[])
{
	RegisterHam(Ham_TakeDamage, cls, "fw_before", 0);
	RegisterHam(Ham_TakeDamage, cls, "fw_after", 1);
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
		RegisterHamFromEntity(Ham_TakeDamage, ent, "fw_before", 0);
		RegisterHamFromEntity(Ham_TakeDamage, ent, "fw_after", 1);
	}
}

public client_putinserver(id)
{
	forget(id);
}

public client_disconnected(id)
{
	forget(id);
}

forget(id)
{
	if (id >= 1 && id < HM_SLOTS)
	{
		if (g_kind[id])
		{
			g_waiting--;
		}
		g_kind[id] = ST_HM_NONE;
		g_taken[id] = 0.0;
		g_next[id] = 0.0;
		g_head_at[id] = -1.0;
	}
}

public fw_trace(id, attacker, Float:damage, Float:dir[3], tr, bits)
{
	if (id >= 1 && id < HM_SLOTS && (bits & HM_BULLET) && get_tr2(tr, TR_iHitgroup) == HIT_HEAD)
	{
		g_head_at[id] = get_gametime();
	}
	return HAM_IGNORED;
}

/// The side of what is hit, 0 for a thing that is nobody's (a window, a crate, the scenery).
victim_side(ent, bool:machine)
{
	if (ent <= g_maxplayers)
	{
		return st_side(ent);
	}
	if (machine && !is_mark(ent))
	{
		return 0;
	}
	return pev(ent, pev_team);
}

/// A machine of the match: a vehicle, a walker, a building or a sentry. Not a map's own breakable.
bool:is_mark(ent)
{
	static cls[24];
	pev(ent, pev_classname, cls, charsmax(cls));
	return equal(cls, "h9_veh_", 7) || equal(cls, "st_building") || equal(cls, "turret");
}

bool:is_machine(ent)
{
	return ent > g_maxplayers && !(pev(ent, pev_flags) & FL_MONSTER);
}

/// Whether this hit is one to tell its shooter of.
bool:counts(ent, inflictor, attacker)
{
	if (attacker < 1 || attacker > g_maxplayers || attacker == ent || !get_pcvar_num(g_cv_on) || !st_active())
	{
		return false;
	}
	if (!is_user_connected(attacker) || is_user_bot(attacker) || pev(ent, pev_takedamage) == 0.0)
	{
		return false;
	}
	new mine = st_side(attacker);
	new theirs = victim_side(ent, is_machine(ent));
	if (mine < 1 || theirs == mine || (theirs < 1 && ent <= g_maxplayers) || (theirs < 1 && is_machine(ent)))
	{
		return false;
	}
	if (ent <= g_maxplayers && !is_user_alive(ent))
	{
		return false;
	}
	if (inflictor == attacker)
	{
		return true;
	}
	if (inflictor <= 0 || !pev_valid(inflictor))
	{
		return false;
	}
	static cls[24];
	pev(inflictor, pev_classname, cls, charsmax(cls));
	// a tower's gun with him at it is his own shot; a sentry has nobody at it
	return St_HmOwnShot(cls) || (equal(cls, "turret") && pev(inflictor, pev_euser1) == attacker);
}

public fw_before(ent, inflictor, attacker, Float:damage, bits)
{
	if (ent < 1 || ent >= HM_ENTS)
	{
		return HAM_IGNORED;
	}
	g_before[ent] = -1.0;
	if (damage > 0.0 && pev_valid(ent) && counts(ent, inflictor, attacker))
	{
		new Float:hp;
		pev(ent, pev_health, hp);
		g_before[ent] = floatmax(hp, 0.0);
	}
	return HAM_IGNORED;
}

/// It fell or was destroyed by the hit: a player or a soldier dead, a machine that takes no more damage (a wreck).
bool:is_gone(ent, Float:hp)
{
	if (ent <= g_maxplayers)
	{
		return !is_user_alive(ent);
	}
	if (is_machine(ent))
	{
		return pev(ent, pev_takedamage) == 0.0;
	}
	return hp <= 0.0 || pev(ent, pev_deadflag) != 0;
}

public fw_after(ent, inflictor, attacker, Float:damage, bits)
{
	if (ent < 1 || ent >= HM_ENTS || g_before[ent] < 0.0)
	{
		return HAM_IGNORED;
	}
	new Float:before = g_before[ent];
	g_before[ent] = -1.0;
	if (!pev_valid(ent) || attacker < 1 || attacker >= HM_SLOTS)
	{
		return HAM_IGNORED;
	}
	new Float:hp;
	pev(ent, pev_health, hp);
	new bool:gone = is_gone(ent, hp);
	new Float:taken = gone ? before : floatmax(before - hp, 0.0);
	new bool:head = ent < HM_SLOTS && (bits & HM_BULLET) && g_head_at[ent] == get_gametime();
	new kind = St_HmKind(damage, taken, is_machine(ent), head, gone);
	if (kind == ST_HM_NONE)
	{
		return HAM_IGNORED;
	}
	if (!g_kind[attacker])
	{
		g_waiting++;
	}
	g_kind[attacker] = St_HmBetter(g_kind[attacker], kind);
	g_taken[attacker] += taken;
	return HAM_IGNORED;
}

public fw_frame()
{
	if (g_waiting <= 0)
	{
		return FMRES_IGNORED;
	}
	new Float:now = get_gametime();
	for (new id = 1; id <= g_maxplayers && id < HM_SLOTS; id++)
	{
		if (!g_kind[id] || (now < g_next[id] && !(g_kind[id] & ST_HM_KILL)))
		{
			continue;
		}
		send(id);
		g_waiting--;
		g_kind[id] = ST_HM_NONE;
		g_taken[id] = 0.0;
		g_next[id] = now + HM_GAP;
	}
	return FMRES_IGNORED;
}

send(id)
{
	if (!is_user_connected(id))
	{
		return;
	}
	static info[8];
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	if (!info[0])
	{
		return;   // a game that does not know the message
	}
	// a lost marker is no harm, a lost kill is
	engfunc(EngFunc_MessageBegin, (g_kind[id] & ST_HM_KILL) ? MSG_ONE : MSG_ONE_UNRELIABLE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(ST_HM_OP);
	write_byte(St_HmByte(g_kind[id], St_HmForce(g_taken[id])));
	message_end();
}
