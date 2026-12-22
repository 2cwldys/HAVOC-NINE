/*
 * st_shield.sma -- STRATEGY: COMBAT SHIELDING, Apollo RP's worn field (docs\ARP_SHIELDING.txt) as a kit gadget, on ts_strategy
 * (docs\STRATEGY.txt 10.3).
 *
 * WHO HAS ONE. Research 14, Combat Shielding, opens it in the gadget slot of every class (st_loadout). Each spawn with it takes
 * st_shield_cost credits from the side's pool; a pool that is short keeps nobody from spawning: he spawns without it and is told.
 *
 * USING IT. .shield, the command st_shield, or the held item once the game library has it (its press: events/h9_stwork.sc, iparam2
 * ST_STWORK_SHIELD). The left wrist comes up (the game library's h9_anim, as at an Apollo RP window), and after st_shield_toggle seconds the
 * field is up or down. Down it is not drawn and takes nothing. The points stay as they are: switching gives none back.
 *
 * THE POINTS (st_shield_points) come back slowly, up or down, st_shield_delay seconds after the last hit. At 0 it is gone: out of his
 * hands, until he spawns with a new one. Death loses it too. In a vehicle's seat and in the Mech it goes down and keeps its points.
 *
 * WHO COUNTS. While the field is up the game library counts (reTS dlls\h9_shielding.cpp, the server command h9_shielding), because every
 * source of damage comes by there; it says so with arp_h9_shield_ev. While it is down this plugin does.
 *
 * ONLY IN STRATEGY. Off a Strategy map nothing is precached and every native answers 0. ASCII only. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <st_api>
#include <st_shield>
#include <h9_uinfo>   // _h9stn 2: the game draws Strategy's screens
#include <st_side>

#define SH_SLOTS   129
#define SH_TICK    0.5
#define SH_TASK    75301
#define SH_NOTE    0.25          // the note goes out at most four times a second
#define SH_NOTE_TASK 75001       // clear of SH_TASK + a slot
#define OP_SHIELD  16            // H9StNote: byte flags (ST_SHN_*), short points left, short the most (reTS\cl_dll reads it)

// the library's events (arp_h9_shield_ev)
#define EV_HIT     1
#define EV_BACK    2
#define EV_BROKE   3
#define EV_DIED    4
#define EV_OFF     5

new const g_sound[][] = { "on", "off", "hit1", "hit2", "hit3", "low", "break", "recharge" };

new g_cv_on, g_cv_cost, g_cv_points, g_cv_rate, g_cv_delay, g_cv_toggle, g_cv_wrist;
new bool:g_ready;                // a Strategy map with the sounds precached
new bool:g_have_st = true;       // cleared by the native filter
new g_event;                     // events/h9_stwork.sc
new g_maxplayers;

new bool:g_has[SH_SLOTS];
new g_pts[SH_SLOTS];             // tenths, as last known
new g_most[SH_SLOTS];            // tenths, as it was bought
new bool:g_up[SH_SLOTS];         // the library has it on
new Float:g_busy[SH_SLOTS];      // being switched until then; 0 not
new Float:g_hit_at[SH_SLOTS];
new Float:g_hp[SH_SLOTS];
new Float:g_arm_at[SH_SLOTS];    // when he got this one: the end of the one before may still be told a frame later
new bool:g_told[SH_SLOTS];       // how it is switched: said once a visit
new g_msg;                       // H9StNote
new g_sent_flags[SH_SLOTS] = { -1, ... };   // the last note to that game; -1 none yet
new g_sent_pts[SH_SLOTS];

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_shield");
	register_native("st_shield_arm", "nat_arm");
	register_native("st_shield_points", "nat_points");
	register_native("st_shield_toggle", "nat_toggle");
	register_native("st_shield_here", "nat_here");
}

public native_filter(const name[], index, trap)
{
	if (equal(name, "st_vehicle_", 11))
	{
		return PLUGIN_HANDLED;   // no vehicles: nobody sits in one
	}
	if (equal(name, "st_", 3))
	{
		g_have_st = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	new map[40], path[64];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6))
	{
		return;
	}
	for (new i = 0; i < sizeof g_sound; i++)
	{
		formatex(path, charsmax(path), "sound/h9_shield/%s.wav", g_sound[i]);
		if (!file_exists(path, true))
		{
			log_amx("[ST] shield: %s is missing: no combat shielding.", path);
			return;
		}
	}
	for (new i = 0; i < sizeof g_sound; i++)
	{
		formatex(path, charsmax(path), "h9_shield/%s.wav", g_sound[i]);
		precache_sound(path);
	}
	g_event = engfunc(EngFunc_PrecacheEvent, 1, "events/h9_stwork.sc");
	g_ready = true;
}

public plugin_init()
{
	register_plugin("ST Shield", "0.1", "HAVOC 9");
	g_cv_on = register_cvar("st_tech_shield", "1");          // 0: the research is not offered and nobody has one
	g_cv_cost = register_cvar("st_shield_cost", "75");       // credits from the side's pool at each spawn with it
	g_cv_points = register_cvar("st_shield_points", "150");  // damage a full one takes
	g_cv_rate = register_cvar("st_shield_recharge", "5");    // points a second that come back; 0 never
	g_cv_delay = register_cvar("st_shield_delay", "8");      // seconds without a hit before they do
	g_cv_toggle = register_cvar("st_shield_toggle", "1.0");  // seconds it takes to switch it on or off
	g_cv_wrist = register_cvar("st_shield_wrist", "1");      // the left wrist comes up meanwhile
	g_maxplayers = get_maxplayers();
	if (!g_ready)
	{
		return;
	}
	register_clcmd("st_shield", "cmd_shield", -1, "- switches your combat shielding on or off");
	register_clcmd("say .shield", "cmd_shield");
	register_clcmd("say_team .shield", "cmd_shield");
	register_srvcmd("arp_h9_shield_ev", "cmd_event");
	register_forward(FM_PlaybackEvent, "fw_playback");
	set_task(SH_TICK, "task_tick", SH_TASK, _, _, "b");
	g_msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
	register_event("ResetHUD", "ev_resethud", "be");   // a spawn and a full update: the note once more
	set_task(SH_NOTE, "task_note", SH_NOTE_TASK, _, _, "b");
}

/* ---- the note to the player's game ----------------------------------------------------------------------------------------------- */

public ev_resethud(id)
{
	if (id >= 1 && id < SH_SLOTS)
	{
		g_sent_flags[id] = -1;
	}
}

bool:note_game(id)
{
	new info[8];
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	return str_to_num(info) >= 2;
}

/// Four times a second: to each game whose shield changed (its flags, or a whole point), and to one that has just spawned.
public task_note()
{
	if (!g_msg)
	{
		return;
	}
	for (new id = 1; id <= g_maxplayers && id < SH_SLOTS; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id))
		{
			g_sent_flags[id] = -1;
			continue;
		}
		new flags = St_ShieldFlags(g_has[id], g_up[id], g_busy[id] > 0.0, g_has[id] && st_vehicle_seat(id) != 0, g_has[id] && in_mech(id));
		new pts = flags ? max(g_pts[id] / 10, 1) : 0;
		if (flags == g_sent_flags[id] && pts == g_sent_pts[id])
		{
			continue;
		}
		g_sent_flags[id] = flags;
		g_sent_pts[id] = pts;
		if (!note_game(id))
		{
			continue;
		}
		engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);   // our own message (docs\PITFALLS.txt 2)
		write_byte(OP_SHIELD);
		write_byte(flags);
		write_short(pts);
		write_short(flags ? g_most[id] / 10 : 0);
		message_end();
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
	if (id >= 1 && id < SH_SLOTS)
	{
		g_has[id] = false;
		g_up[id] = false;
		g_pts[id] = 0;
		g_busy[id] = 0.0;
		g_hit_at[id] = 0.0;
		g_arm_at[id] = 0.0;
		g_told[id] = false;
		g_sent_flags[id] = -1;
	}
}

bool:here()
{
	return g_ready && g_have_st && get_pcvar_num(g_cv_on) != 0 && cvar_exists("h9_shielding_lib") && st_active();
}

bool:in_mech(id)
{
	new Float:mark;
	pev(id, pev_fuser4, mark);   // the match mode's mark of a Mech, as the weapons read it
	return mark != 0.0;
}

/* ---- on and off ------------------------------------------------------------------------------------------------------------- */

public cmd_shield(id)
{
	if (!g_ready || !g_have_st || !st_active())
	{
		return PLUGIN_CONTINUE;
	}
	switch_it(id);
	return PLUGIN_HANDLED;
}

/// The held item's press (the event the game library plays for Strategy's tools).
public fw_playback(flags, invoker, eventid, Float:delay, Float:origin[3], Float:angles[3], Float:f1, Float:f2, i1, i2, b1, b2)
{
	if (eventid == g_event && i2 == ST_STWORK_SHIELD && invoker >= 1 && invoker <= g_maxplayers)
	{
		switch_it(invoker);
	}
	return FMRES_IGNORED;
}

switch_it(id)
{
	new why = St_ShieldMay(here(), is_user_alive(id) != 0, g_has[id], st_vehicle_seat(id) != 0, in_mech(id), g_busy[id] > 0.0);
	if (why == ST_SHM_OK)
	{
		new Float:secs = floatclamp(get_pcvar_float(g_cv_toggle), 0.0, 5.0);
		g_busy[id] = get_gametime() + secs;
		if (get_pcvar_num(g_cv_wrist) && secs > 0.0)
		{
			server_cmd("h9_anim play %d 1 %.2f", id, secs);   // 1: the wrist (common\h9_ctxanim_kinds.h)
		}
		remove_task(SH_TASK + id);
		set_task(floatmax(secs, 0.1), "task_switch", SH_TASK + id);
		return why;
	}
	if (is_user_bot(id))
	{
		return why;
	}
	switch (why)
	{
		case ST_SHM_NONE: tell(id, "You have no combat shielding. It is a gadget of your kit, once your side has researched it.");
		case ST_SHM_SEAT: tell(id, "Not in a vehicle: its armour protects you.");
		case ST_SHM_MECH: tell(id, "Not in the Mech: it has its own armour.");
		case ST_SHM_OFF: tell(id, "Combat shielding does not work here.");
	}
	return why;
}

public task_switch(task)
{
	new id = task - SH_TASK;
	g_busy[id] = 0.0;
	if (St_ShieldMay(here(), is_user_alive(id) != 0, g_has[id], st_vehicle_seat(id) != 0, in_mech(id), false) != ST_SHM_OK)
	{
		return;
	}
	if (g_up[id])
	{
		down(id);
	}
	else
	{
		up(id);
	}
}

up(id)
{
	g_up[id] = true;
	server_cmd("h9_shielding map 1");
	server_cmd("h9_shielding fall 0");
	server_cmd("h9_shielding on %d %d %.1f %.1f %.2f %.2f", id, St_ShieldColour(st_side(id)), float(max(g_pts[id], 10)) / 10.0, float(g_most[id]) / 10.0,
		floatmax(get_pcvar_float(g_cv_delay), 0.0), floatmax(get_pcvar_float(g_cv_rate), 0.0));
	server_exec();
}

/// Down: the library says at its next frame what is left (EV_OFF).
down(id)
{
	g_up[id] = false;
	server_cmd("h9_shielding off %d", id);
	server_exec();
}

/// He has none any more. said: the message, if any.
lose(id, const said[] = "")
{
	new bool:was = g_has[id];
	if (g_up[id])
	{
		down(id);
	}
	remove_task(SH_TASK + id);
	g_has[id] = false;
	g_pts[id] = 0;
	g_busy[id] = 0.0;
	if (was && said[0] && !is_user_bot(id))
	{
		tell(id, said);
	}
}

tell(id, const text[])
{
	st_notify(id, ST_NK_KIT, ST_NL_INFO | ST_NF_PERSONAL, 0, "Combat shielding", "", "%s", text);
}

/// arp_h9_shield_ev <slot> <what> <points left> <who>
public cmd_event()
{
	new a[12];
	read_argv(1, a, charsmax(a));
	new id = str_to_num(a);
	read_argv(2, a, charsmax(a));
	new what = str_to_num(a);
	read_argv(3, a, charsmax(a));
	new points = str_to_num(a) * 10;
	if (id < 1 || id >= SH_SLOTS || id > g_maxplayers || !g_has[id])
	{
		return PLUGIN_HANDLED;
	}
	switch (what)
	{
		case EV_HIT:
		{
			g_pts[id] = points;
			g_hit_at[id] = get_gametime();
		}
		case EV_BACK:
		{
			g_pts[id] = points;
		}
		case EV_OFF:
		{
			if (g_up[id] || get_gametime() - g_arm_at[id] < 0.3)
			{
				return PLUGIN_HANDLED;   // the one before this
			}
			g_up[id] = false;
			g_pts[id] = max(points, 10);   // a last part of a point is not nothing: it did not break
		}
		case EV_BROKE:
		{
			g_up[id] = false;
			lose(id, "Your shield is destroyed. You can have a new one at your next spawn.");
		}
		case EV_DIED:
		{
			g_up[id] = false;
			lose(id);
		}
	}
	return PLUGIN_HANDLED;
}

/// Twice a second: the dead lose it, a seat or the Mech takes it down, and one that is down comes back slowly.
public task_tick()
{
	new bool:on = here(), Float:now = get_gametime();
	for (new id = 1; id <= g_maxplayers && id < SH_SLOTS; id++)
	{
		if (!g_has[id])
		{
			continue;
		}
		if (!on || !is_user_alive(id))
		{
			lose(id);
			continue;
		}
		if (g_up[id])
		{
			if (st_vehicle_seat(id) || in_mech(id))
			{
				down(id);   // never twice armoured; he puts it up again himself
			}
			continue;
		}
		if (is_user_bot(id) && g_pts[id] * 3 >= g_most[id] && !st_vehicle_seat(id) && !in_mech(id))
		{
			up(id);   // out of the seat again: a bot does not switch it itself
			continue;
		}
		new Float:hp;
		pev(id, pev_health, hp);
		if (hp < g_hp[id])
		{
			g_hit_at[id] = now;
		}
		g_hp[id] = hp;
		g_pts[id] = St_ShieldBack(g_pts[id], g_most[id], floatround((now - g_hit_at[id]) * 10.0), floatround(get_pcvar_float(g_cv_delay) * 10.0),
			floatround(get_pcvar_float(g_cv_rate) * 10.0), floatround(SH_TICK * 10.0));
	}
}

/* ---- the natives ------------------------------------------------------------------------------------------------------------- */

public nat_arm(plugin, params)
{
	new id = get_param(1), bool:want = get_param(2) != 0, bool:spawned = get_param(3) != 0;
	if (id < 1 || id >= SH_SLOTS || !is_user_alive(id))
	{
		return 0;
	}
	if (!want || !here())
	{
		lose(id);
		return 0;
	}
	if (!spawned)
	{
		if (!g_has[id] && !is_user_bot(id))
		{
			tell(id, "You get your combat shielding at your next spawn.");
		}
		return g_has[id];
	}
	lose(id);
	new side = st_side(id), cost = St_ShieldPrice(st_phase() == ST_PHASE_PLAY, get_pcvar_num(g_cv_cost), st_pool_get(side));
	if (!St_IsSide(side))
	{
		return 0;
	}
	if (cost < 0)
	{
		if (!is_user_bot(id))
		{
			tell(id, "Your side cannot pay for your combat shielding: you spawn without it.");
		}
		return 0;
	}
	if (cost > 0)
	{
		st_pool_add(side, -cost);
	}
	g_has[id] = true;
	g_most[id] = clamp(get_pcvar_num(g_cv_points), 1, 3000) * 10;
	g_pts[id] = g_most[id];
	g_busy[id] = 0.0;
	g_hit_at[id] = 0.0;
	g_arm_at[id] = get_gametime();
	pev(id, pev_health, g_hp[id]);
	if (is_user_bot(id))
	{
		up(id);   // a bot does not switch: it is up from the start
	}
	else if (!g_told[id])
	{
		g_told[id] = true;
		tell(id, "You carry combat shielding. Say .shield (or bind a key to st_shield) to switch it on and off.");
	}
	return 1;
}

public nat_points(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id >= SH_SLOTS || !g_has[id])
	{
		return 0;
	}
	if (params >= 2)
	{
		set_param_byref(2, g_up[id]);
	}
	return max(g_pts[id] / 10, 1);
}

public nat_toggle(plugin, params)
{
	new id = get_param(1);
	return (id >= 1 && id < SH_SLOTS && is_user_connected(id)) ? switch_it(id) : ST_SHM_NONE;
}

public nat_here(plugin, params)
{
	return here();
}
