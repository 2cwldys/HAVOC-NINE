/*
 * st_bots.sma -- STRATEGY: the server is filled with bots, and they make way for people (docs\STRATEGY.txt 18; the owner,
 * 2026-12-21: 63 bots by default, one slot left to join, a bot leaving for each player who does).
 *
 * The bots themselves are the match mode's to fill (tsm_bots: ts_matchmode's task_bot_fill adds or kicks one every 2 s). This
 * plugin only says how many, on a Strategy map:
 *
 *   target = min(st_bots, slots - st_bots_free - people)      people: connecting, playing, spectating, HLTV
 *
 * st_bots (63; -1: tsm_bots is left alone), st_bots_free (1), st_bots_join_gap (0.2: tsm_bot_flow_interval on these maps,
 * so that the bots are on their sides within a minute; 0: left alone). Read every second: a mapconfig or rcon changes them.
 *
 * WHICH BOT LEAVES. The match mode kicks the first bot it finds, whatever it is doing, so this plugin kicks first and only then
 * lowers tsm_bots: it takes a bot of the bigger side, never the commander, one on foot before one aboard a vehicle, a dead one
 * before a live one. One a second.
 *
 * THE LAST BOT. With the people all but filling the server the target is 0, and tsm_bots 0 means "bots off" to the match mode
 * (it stops filling and clears rcbot's quota). That is what is wanted then; when a person leaves, tsm_bots goes to 1 again and
 * the match mode turns them back on.
 *
 * Leaving the map puts tsm_bots back as it was. ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <st_api>
#include <st_bots>

#define PLUGIN  "ST Bots"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define TASK_NOW 7610

new g_cv_bots, g_cv_free, g_cv_tsm, g_cv_gap, g_cv_tsmgap;
new Float:g_saved_gap = -1.0;  // tsm_bot_flow_interval as it was, -1 not changed
new g_saved = -1;            // tsm_bots as it was before this map's first change, -1 not changed
new g_cv_empty;
new g_cv_halt;
new g_saved_halt = -1;       // tsm_halt_humans as it was, -1 not changed
new g_empty;                 // seconds a match has run with no person here
new bool:g_on;
new bool:g_have_st = true;

public plugin_natives()
{
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3))
	{
		g_have_st = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_bots = register_cvar("st_bots",      "63");   // bots a Strategy map is filled with, slots allowing; -1: tsm_bots is left alone
	g_cv_free = register_cvar("st_bots_free", "1");    // slots kept empty for people to join
	g_cv_gap  = register_cvar("st_bots_join_gap", "0.2"); // seconds between the bots the match mode puts on their sides here; 0: its own
	g_cv_empty = register_cvar("st_empty_reset", "60");  // a match nobody is left in is cancelled after this many seconds (0: never)
	new map[32];
	get_mapname(map, charsmax(map));
	g_on = equali(map, "h9_st_", 6) != 0;
}

public plugin_cfg()
{
	g_cv_tsm = get_cvar_pointer("tsm_bots");
	g_cv_tsmgap = get_cvar_pointer("tsm_bot_flow_interval");
	g_cv_halt = get_cvar_pointer("tsm_halt_humans");
	if (g_on && g_cv_tsm)
	{
		set_task(5.0, "start");   // after ts_strategy.cfg and the map's own config
	}
}

public start()
{
	update();
	set_task(1.0, "update", _, _, _, "b");
}

public plugin_end()
{
	restore_gap();
	restore_halt();
	if (g_saved >= 0 && g_cv_tsm)
	{
		set_pcvar_num(g_cv_tsm, g_saved);
	}
}

restore_halt()
{
	if (g_saved_halt >= 0 && g_cv_halt)
	{
		set_pcvar_num(g_cv_halt, g_saved_halt);
		g_saved_halt = -1;
	}
}

restore_gap()
{
	if (g_saved_gap >= 0.0 && g_cv_tsmgap)
	{
		set_pcvar_float(g_cv_tsmgap, g_saved_gap);
		g_saved_gap = -1.0;
	}
}

// A person connecting takes a slot: a bot makes way at once, not at the next second.
public client_connect(id)
{
	if (g_on && g_cv_tsm && !is_user_bot(id))
	{
		remove_task(TASK_NOW);
		set_task(0.1, "update", TASK_NOW);
	}
}

/// The people holding slots.
people()
{
	new n = 0, most = get_maxplayers();
	for (new id = 1; id <= most; id++)
	{
		if (is_user_connecting(id) || (is_user_connected(id) && !is_user_bot(id)))
		{
			n++;
		}
	}
	return n;
}

public update()
{
	if (g_have_st && !st_active())
	{
		return;
	}
	empty_check();
	new want = get_pcvar_num(g_cv_bots);
	new Float:gap = get_pcvar_float(g_cv_gap);
	if (want >= 0 && gap > 0.0 && g_cv_tsmgap)
	{
		// 63 bots at the match mode's own pace are minutes getting onto their sides
		if (g_saved_gap < 0.0)
		{
			g_saved_gap = get_pcvar_float(g_cv_tsmgap);
		}
		set_pcvar_float(g_cv_tsmgap, gap);
	}
	else
	{
		restore_gap();
	}
	// With bots filling the sides, one person leaving must not halt everybody's match (ts_matchmode's rule for the people alone).
	if (want >= 0 && g_cv_halt)
	{
		if (g_saved_halt < 0)
		{
			g_saved_halt = get_pcvar_num(g_cv_halt);
		}
		set_pcvar_num(g_cv_halt, 0);
	}
	else
	{
		restore_halt();
	}
	if (want < 0)
	{
		if (g_saved >= 0)
		{
			set_pcvar_num(g_cv_tsm, g_saved);
			g_saved = -1;
		}
		return;
	}
	new target = St_BotTarget(want, get_maxplayers(), get_pcvar_num(g_cv_free), people());
	new bots = 0, most = get_maxplayers();
	for (new id = 1; id <= most; id++)
	{
		if (is_user_connected(id) && is_user_bot(id))
		{
			bots++;
		}
	}
	if (bots > target)
	{
		new out = pick_leaver();
		if (out)
		{
			server_cmd("kick #%d", get_user_userid(out));
			server_exec();
			bots--;
		}
	}
	// never below what is on: the match mode would kick a bot of its own choosing
	new set = max(target, bots);
	if (set != get_pcvar_num(g_cv_tsm))
	{
		if (g_saved < 0)
		{
			g_saved = get_pcvar_num(g_cv_tsm);
		}
		set_pcvar_num(g_cv_tsm, set);
	}
}

/// People here to play or watch: connecting, playing, spectating; not bots, not HLTV.
present()
{
	new n = 0, most = get_maxplayers();
	for (new id = 1; id <= most; id++)
	{
		if (is_user_connecting(id) || (is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id)))
		{
			n++;
		}
	}
	return n;
}

/// A match the last person left is cancelled: back to a clean lobby, where bots alone wait (docs\STRATEGY.txt 18).
empty_check()
{
	if (!g_have_st)
	{
		return;
	}
	new phase = st_phase();
	new after = get_pcvar_num(g_cv_empty);
	new bool:test = cvar_exists("st_ai_test") && get_cvar_num("st_ai_test") != 0;   // st_aitest: an AI against AI match
	g_empty = St_EmptyStep(g_empty, phase >= ST_PHASE_VOTE && phase <= ST_PHASE_PLAY, present(), test, after);
	if (g_empty > 0 && g_empty >= after)
	{
		g_empty = 0;
		log_amx("[STRATEGY] nobody is left in the match: it is cancelled, back to the lobby.");
		server_cmd("amx_match_cancel");
	}
}

/// The bot to take out: the bigger side's, never a commander, on foot before aboard, dead before alive. 0 none.
pick_leaver()
{
	new most = get_maxplayers(), count[3], side;
	for (new id = 1; id <= most; id++)
	{
		if (is_user_connected(id))
		{
			side = g_have_st ? st_side(id) : 0;
			if (side == 1 || side == 2)
			{
				count[side]++;
			}
		}
	}
	new best = 0, bests = -1, seat;
	for (new id = 1; id <= most; id++)
	{
		if (!is_user_connected(id) || !is_user_bot(id) || (g_have_st && st_is_commander(id)))
		{
			continue;
		}
		side = g_have_st ? st_side(id) : 0;
		new mine = 0, other = 0;
		if (side == 1 || side == 2)
		{
			mine = count[side];
			other = count[3 - side];
		}
		new score = St_BotLeaveScore(side, mine, other, (g_have_st && st_vehicle_seat(id, seat) > 0) ? 1 : 0, is_user_alive(id) ? 1 : 0);
		if (score > bests)
		{
			best = id;
			bests = score;
		}
	}
	return best;
}
