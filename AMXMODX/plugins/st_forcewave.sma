/*
 * st_forcewave.sma -- STRATEGY: the commander pays to bring his side's waiting dead back at once (docs\STRATEGY.txt 11.3b; the
 * owner, 2026-12-21: "a cooldown commander ability that costs a lot of credits, to force respawn the wave").
 *
 * .forcewave (chat or console) by the side's commander; st_force_wave(side) for a plugin that commands (the AI commander).
 * The match mode's forced wave (tsm_fire_wave) brings everybody waiting back at the side's spawn points; ts_strategy charges
 * them nothing (st_wave_forced) and starts the side's wave timer again. The one price is st_forcewave_cost from the pool, never
 * under st_respawn_reserve. Refused, and nothing charged, without a standing barracks, during the cooldown, or with nobody
 * waiting. The enemy is told nothing.
 *
 * Cvars (live, a mapconfig may set them): st_forcewave 1, st_forcewave_cost 500, st_forcewave_cooldown 180, st_forcewave_min 1.
 * The commander's HUD: H9StNote op 14 (docs\STRATEGY.txt 11.3b). ASCII only, explicit braces, no warnings. GPLv3.
 */

#include <amxmodx>
#include <fakemeta>
#include <st_api>
#include <st_forcewave>
#include <tsm_api>
#include <h9_uinfo>

#define PLUGIN  "ST Force Wave"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define OP_WAVE 14
#define SLOTS   129

new g_cv_on, g_cv_cost, g_cv_cool, g_cv_min, g_cv_reserve;
new Float:g_ready[3];      // the game time the side's next call is allowed
new g_shown[3];            // the commander last told, per side
new g_sum[3];              // what he was told
new g_msg;
new bool:g_on;

/// A new lobby: nobody's cooldown carries into the next match.
public st_phase_changed(old, now)
{
	if (now == ST_PHASE_LOBBY)
	{
		g_ready[1] = 0.0;
		g_ready[2] = 0.0;
	}
}

public plugin_natives()
{
	register_native("st_force_wave", "nat_force_wave");
	register_native("st_force_wave_state", "nat_state");
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on   = register_cvar("st_forcewave",          "1");     // the commander's forced respawn wave (0 off)
	g_cv_cost = register_cvar("st_forcewave_cost",     "500");   // its price from the side's pool
	g_cv_cool = register_cvar("st_forcewave_cooldown", "180");   // seconds between two calls of one side
	g_cv_min  = register_cvar("st_forcewave_min",      "1");     // players who must be waiting
	new map[32];
	get_mapname(map, charsmax(map));
	g_on = equali(map, "h9_st_", 6) != 0;
	if (!g_on)
	{
		return;
	}
	g_msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
	register_clcmd(".forcewave", "cmd_wave");
	register_clcmd("say .forcewave", "cmd_wave");
	register_clcmd("say_team .forcewave", "cmd_wave");
	set_task(1.0, "tick", _, _, _, "b");
}

public plugin_cfg()
{
	g_cv_reserve = get_cvar_pointer("st_respawn_reserve");
}

public cmd_wave(id)
{
	if (!g_on || !st_active())
	{
		return PLUGIN_CONTINUE;
	}
	new side = st_side(id);
	if (side != 1 && side != 2)
	{
		return PLUGIN_HANDLED;
	}
	new why = why_now(side, st_is_commander(id) ? 1 : 0);
	if (why != ST_FW_OK)
	{
		new text[64];
		reason(side, why, text, charsmax(text));
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Respawn wave", "", "%s", text);
	}
	else
	{
		call_wave(side);
	}
	return PLUGIN_HANDLED;
}

public nat_force_wave(plugin, params)
{
	new side = get_param(1);
	if (!g_on || !st_active() || side < 1 || side > 2 || why_now(side, 1) != ST_FW_OK)
	{
		return 0;
	}
	return call_wave(side);
}

public nat_state(plugin, params)
{
	new side = get_param(1);
	if (!g_on || !st_active() || side < 1 || side > 2)
	{
		return 0;
	}
	set_param_byref(2, price());
	set_param_byref(3, left(side));
	set_param_byref(4, waiting(side));
	return why_now(side, 1) == ST_FW_OK;
}

price()
{
	return max(get_pcvar_num(g_cv_cost), 0);
}

reserve()
{
	return g_cv_reserve ? get_pcvar_num(g_cv_reserve) : 0;
}

left(side)
{
	new Float:t = g_ready[side] - get_gametime();
	// a new match starts the game clock's sums again: never more than one cooldown
	new most = max(get_pcvar_num(g_cv_cool), 0);
	return t > 0.0 ? min(floatround(t, floatround_ceil), most) : 0;
}

waiting(side)
{
	new n = 0, most = get_maxplayers();
	for (new id = 1; id <= most; id++)
	{
		if (is_user_connected(id) && !is_user_alive(id) && st_side(id) == side)
		{
			n++;
		}
	}
	return n;
}

barracks(side)
{
	new most = st_building_max();
	for (new b = 1; b <= most; b++)
	{
		new s, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, s, ent, kind, alive, ready) && s == side && kind == ST_BLD_BARRACKS && alive && ready)
		{
			return 1;
		}
	}
	return 0;
}

why_now(side, commander)
{
	return St_ForceWaveWhy(get_pcvar_num(g_cv_on), st_phase() == ST_PHASE_PLAY ? 1 : 0, commander, barracks(side), left(side),
		waiting(side), get_pcvar_num(g_cv_min), st_pool_get(side), price(), reserve());
}

reason(side, why, out[], len)
{
	switch (why)
	{
		case ST_FW_OFF:        copy(out, len, "The forced wave is off on this server.");
		case ST_FW_NOTPLAY:    copy(out, len, "Only while the match is in play.");
		case ST_FW_NOTCMDR:    copy(out, len, "Only the commander calls a respawn wave.");
		case ST_FW_NOBARRACKS: copy(out, len, "Your side has no standing Barracks.");
		case ST_FW_COOLDOWN:   formatex(out, len, "Ready in %d seconds.", left(side));
		case ST_FW_NOBODY:     copy(out, len, "Not enough are waiting for a wave.");
		case ST_FW_CREDITS:    formatex(out, len, "Needs %d credits above the respawn reserve.", price());
		default:               out[0] = 0;
	}
}

/// The wave itself; the checks are the caller's. How many came back.
call_wave(side)
{
	new cost = price();
	if (cost > 0)
	{
		st_pool_add(side, -cost);
	}
	st_wave_forced(side);
	new n = tsm_fire_wave(side);
	if (n <= 0)
	{
		if (cost > 0)
		{
			st_pool_add(side, cost);
		}
		return 0;
	}
	g_ready[side] = get_gametime() + float(max(get_pcvar_num(g_cv_cool), 0));
	st_notify(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NF_GOOD, side, "Respawn wave", "", "The commander called a respawn wave: %d back in the fight.", n);
	log_amx("[ST WAVE] side %d: a forced wave, %d back, %d credits", side, n, cost);
	tick();
	return n;
}

/// The commander's HUD button, sent when something of it changes (the client counts the cooldown down itself).
public tick()
{
	if (!st_active())
	{
		return;
	}
	for (new side = 1; side <= 2; side++)
	{
		new c = st_commander(side);
		if (c && (!is_user_connected(c) || is_user_bot(c) || !hud_game(c)))
		{
			c = 0;
		}
		if (g_shown[side] && g_shown[side] != c && is_user_connected(g_shown[side]))
		{
			send(g_shown[side], 0, 0, 0, 0, 0, "");
		}
		if (c != g_shown[side])
		{
			g_shown[side] = c;
			g_sum[side] = 0;
		}
		if (!c)
		{
			continue;
		}
		new why = why_now(side, 1);
		new flags = (get_pcvar_num(g_cv_on) ? 1 : 0) | (why == ST_FW_OK ? 2 : 0);
		new wait = min(waiting(side), 255);
		// everything the HUD shows but the seconds running down: the time it is ready stands for them
		new sum = 1 + flags + why * 4 + wait * 64 + (price() / 10) * 16384 + floatround(g_ready[side]) * 7 + get_pcvar_num(g_cv_cool) * 131;
		if (sum != g_sum[side])
		{
			g_sum[side] = sum;
			new text[64];
			reason(side, why, text, 60);
			send(c, flags, price() / 10, left(side), max(get_pcvar_num(g_cv_cool), 0), wait, text);
		}
	}
}

bool:hud_game(id)
{
	new info[8];
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	return str_to_num(info) >= 2;
}

send(id, flags, tens, secs, length, wait, const text[])
{
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);   // our own message (docs\PITFALLS.txt 2)
	write_byte(OP_WAVE);
	write_byte(flags);
	write_short(tens);
	write_short(secs);
	write_short(length);
	write_byte(wait);
	write_string(text);
	message_end();
}
