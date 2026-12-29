/*
 * st_squads.sma -- STRATEGY: soldier squads from the Barracks (docs\STRATEGY.txt 14.7), for the commander, on the mode's core (ts_strategy,
 * include\st_api.inc) and its order layer (st_units).
 *
 * THE ORDER. The side's commander orders a squad (the Strategy window's Units tab, its page "Squads and drivers"; or .squad): st_squad_size
 * msscript faction soldiers of his side, dressed in its models and colours as every soldier of the side is. It is paid at once from the
 * pool (st_pool_spend: st_squad_cost, the respawn reserve kept) and joins the side's queue (st_squad_queue squads at the most). The rules
 * are include\st_squads.inc's (tools\strategy\st_squads.test.mjs): a finished Barracks is needed; the side's squad soldiers standing and
 * queued stay within st_squad_max; a squad trains st_squad_time seconds, shortened by each finished Barracks the side has (up to three).
 * THE BARRACKS. A squad trains at the side's finished Barracks nearest the commander when he ordered it; one that falls hands its squad to
 * another, and with none left the queue's credits come back. Squads train one after another. A trained squad comes out beside its
 * Barracks (msscript_soldier, at the first clear place round it), becomes the side's units at once, joins the group the commander chose
 * for new squads (none, or 1 to 9: the window's row turns it), and goes to the side's rally point (the window's "Rally at my aim") as a
 * move, or else holds beside the Barracks as a defend (st_ai_leash). From then on it is the commander's like any soldier: groups, orders,
 * the wheels of vehicles (st_units' drivers).
 * CANCEL. The last squad of the queue: all its credits back while it waits, st_squad_refund percent once it trains.
 * A BOT COMMANDER (st_squad_bot 1) orders them itself: every SQ_BOT_EVERY seconds, with nothing in the queue, when its pool holds
 * twice a squad's price above the respawn reserve, it orders one at the Barracks nearest it, and they attack-move to the nearest zone
 * its side does not hold (else they hold the Barracks).
 * The Barracks' own guards (st_build's st_barracks_guards) are not squads and are not counted here.
 * THE SIDE'S SOLDIERS AT THE COUNTDOWN (st_ms_soldiers, 16): a second into the countdown each side gets that many msscript faction soldiers
 * (0 to 16, include\st_squads.inc St_StartSoldiers) beside its start Barracks, or its command truck where it has none, made six at a time
 * round it as a trained squad is. They are the side's units like any soldier (st_units), not a squad: st_squad_max does not count them.
 * As play starts they defend where they stand (st_ai_leash) until the commander orders them.
 * BETWEEN MATCHES. As the match goes back to the lobby every faction soldier of side 1 and 2 goes (msscript_soldiers_clear): squads,
 * start soldiers, guards and AI drivers of the match that ended do not stand about in the lobby or pile up match after match.
 *
 * ONLY IN STRATEGY. Nothing runs off play; a new match clears the queues and the rally. With ts_strategy, st_units or st_menu missing the
 * native filter lets it load, and it does what it still can (no window: .squad alone).
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 * Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <st_api>
#include <st_dev>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search
#include <st_side>
#include <st_menu>
#include <st_squads>

#define PLUGIN  "ST Squads"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define SQ_TICK          0.5
#define SQ_TASK          73101
#define SQ_MEMBERS       64        // squad soldiers a side keeps count of
#define SQ_TRIES         20        // ticks a trained squad may wait for room beside its barracks before its credits come back
#define SQ_PAGE          1         // the Units tab's page for squads and drivers (st_units opens it)
#define SQ_FIND          320.0     // the new soldiers are looked for this far round the place they were made
#define SQ_BOT_EVERY     10.0      // a bot commander thinks about squads this often
#define SQ_TASK_START    73102     // the start soldiers, a second into the countdown

new g_cv_on, g_cv_size, g_cv_cost, g_cv_time, g_cv_queue, g_cv_max, g_cv_refund, g_cv_bot, g_cv_ms;
new g_start[ST_SIDES + 1][ST_START_SOLDIERS_MOST];   // each side's soldiers made at the countdown (st_ms_soldiers), told to defend as play starts
new Float:g_bot_next[ST_SIDES + 1];                  // a bot commander's next thought about squads
new g_maxplayers;
new bool:g_have_core = true;
new bool:g_have_units = true;

// each side's queue: the squads ordered, the first training
new g_qn[ST_SIDES + 1];
new g_qcost[ST_SIDES + 1][ST_SQUAD_QUEUE_MOST];      // what each was paid
new g_qbarracks[ST_SIDES + 1][ST_SQUAD_QUEUE_MOST];  // the barracks' entity it trains at
new g_done[ST_SIDES + 1];                            // tenths the first has trained
new g_total[ST_SIDES + 1];                           // tenths it takes
new g_tries[ST_SIDES + 1];
new g_out[ST_SIDES + 1];                             // of the first, trained: how many of its soldiers are out already, one a tick
new g_owant[ST_SIDES + 1];                           // of how many
// the squad soldiers of each side (entity indexes), the group new squads join, the rally point
new g_mem[ST_SIDES + 1][SQ_MEMBERS];
new g_group[ST_SIDES + 1];
new Float:g_rally[ST_SIDES + 1][3];
new bool:g_rally_on[ST_SIDES + 1];

public plugin_natives()
{
	set_native_filter("native_filter");
	register_native("st_ai_squad", "nat_ai_squad");
	register_native("st_squad_state", "nat_squad_state");
}

public native_filter(const name[], index, trap)
{
	if (!trap || equal(name, "st_menu_", 8))
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_in_command_view") || equal(name, "st_command_view_at"))
	{
		return PLUGIN_HANDLED;   // st_command missing: the aim is the crosshair's
	}
	if (equal(name, "st_unit", 7) || equal(name, "st_group_", 9))
	{
		g_have_units = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3))
	{
		g_have_core = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_maxplayers = get_maxplayers();
	g_cv_on     = register_cvar("st_squads",       "1");     // 0: the commander orders no squads
	g_cv_size   = register_cvar("st_squad_size",   "4");     // soldiers a squad has (1 to 6)
	g_cv_cost   = register_cvar("st_squad_cost",   "200");   // credits a squad costs (0 free)
	g_cv_time   = register_cvar("st_squad_time",   "20");    // seconds a squad trains at one Barracks
	g_cv_queue  = register_cvar("st_squad_queue",  "3");     // squads a side's queue holds (1 to 8)
	g_cv_max    = register_cvar("st_squad_max",    "16");    // squad soldiers a side may have, standing and queued (0: no squads)
	g_cv_refund = register_cvar("st_squad_refund", "50");    // percent of a training squad's price a cancel gives back
	g_cv_bot    = register_cvar("st_squad_bot",    "1");     // 1: a bot commander orders squads itself
	g_cv_ms     = register_cvar("st_ms_soldiers",  "0");     // msscript soldiers each side gets at the countdown (0 to 16)
	register_clcmd("say .squad", "cmd_squad");
	register_clcmd("say_team .squad", "cmd_squad");
	register_clcmd("st_squad", "cmd_squad");
	register_clcmd("say .squads", "cmd_status");
	register_clcmd("say_team .squads", "cmd_status");
	register_concmd("amx_st_squads", "cmd_admin", ADMIN_KICK, "- STRATEGY: each side's squad queue, squad soldiers and rally");
	register_concmd("amx_st_squad", "cmd_admin_squad", ADMIN_CFG, "<1|2> - STRATEGY: order a squad for a side, paid from its pool");
	set_task(SQ_TICK, "task_tick", SQ_TASK, _, _, "b");
}

/* ---- the switch -------------------------------------------------------------------------------------------------------- */

bool:in_play()
{
	return g_have_core && st_active() && st_phase() == ST_PHASE_PLAY && get_pcvar_num(g_cv_on) != 0;
}

size_now()
{
	return St_SquadSize(get_pcvar_num(g_cv_size));
}

/* ---- the barracks and the members -------------------------------------------------------------------------------------- */

/// The side's finished barracks: their entities into out. Returns how many.
barracks_of(side, out[], most)
{
	new n = 0, top = st_building_max();
	for (new h = 1; h <= top && n < most; h++)
	{
		new s, ent, kind, bool:alive, bool:ready;
		if (st_building_info(h, s, ent, kind, alive, ready) && s == side && kind == ST_BLD_BARRACKS && alive && ready && pev_valid(ent))
		{
			out[n++] = ent;
		}
	}
	return n;
}

/// The side's finished barracks nearest a point, 0 none.
barracks_near(side, const Float:at[3])
{
	new list[16];
	new n = barracks_of(side, list, sizeof(list));
	new best = 0, Float:bestd = 1.0e9;
	for (new i = 0; i < n; i++)
	{
		new Float:o[3];
		pev(list[i], pev_origin, o);
		new Float:d = get_distance_f(o, at);
		if (d < bestd)
		{
			bestd = d;
			best = list[i];
		}
	}
	return best;
}

bool:barracks_stands(ent, side)
{
	new list[16];
	new n = barracks_of(side, list, sizeof(list));
	for (new i = 0; i < n; i++)
	{
		if (list[i] == ent)
		{
			return true;
		}
	}
	return false;
}

/// Whether an entity is a living msscript faction soldier of a side (st_units' units).
bool:soldier_of(ent, side)
{
	if (ent <= g_maxplayers || !pev_valid(ent))
	{
		return false;
	}
	new mark[16];
	pev(ent, pev_noise1, mark, charsmax(mark));
	new Float:hp;
	pev(ent, pev_health, hp);
	return equal(mark, "ms_guard") && pev(ent, pev_iuser3) == -1 && pev(ent, pev_team) == side && pev(ent, pev_deadflag) == 0 && hp > 0.0;
}

/// The side's squad soldiers standing (the dead and the gone are dropped).
members_alive(side)
{
	new n = 0;
	for (new i = 0; i < SQ_MEMBERS; i++)
	{
		if (g_mem[side][i] && !soldier_of(g_mem[side][i], side))
		{
			g_mem[side][i] = 0;
		}
		if (g_mem[side][i])
		{
			n++;
		}
	}
	return n;
}

bool:member_add(side, ent)
{
	for (new i = 0; i < SQ_MEMBERS; i++)
	{
		if (!g_mem[side][i])
		{
			g_mem[side][i] = ent;
			return true;
		}
	}
	return false;
}

/* ---- ordering and cancelling ------------------------------------------------------------------------------------------- */

/// Why the commander may not order a squad now (ST_SQUAD_*), 0 he may.
why_not(id)
{
	new side = st_side(id);
	if (!St_IsSide(side))
	{
		return ST_SQUAD_NOT_CMDR;
	}
	new list[16];
	return St_SquadWhy(in_play(), st_is_commander(id), barracks_of(side, list, sizeof(list)), members_alive(side), g_qn[side], size_now(),
		get_pcvar_num(g_cv_max), St_SquadQueueMost(get_pcvar_num(g_cv_queue)), st_pool_get(side), max(get_pcvar_num(g_cv_cost), 0),
		st_reserve_now());
}

why_text(why, out[], len)
{
	switch (why)
	{
		case ST_SQUAD_OFF:
		{
			copy(out, len, "Squads come once the match is live.");
		}
		case ST_SQUAD_NOT_CMDR:
		{
			copy(out, len, "Only your commander orders squads.");
		}
		case ST_SQUAD_NO_BARRACKS:
		{
			copy(out, len, "Build a Barracks first.");
		}
		case ST_SQUAD_CAP:
		{
			formatex(out, len, "Your side has its %d squad soldiers.", get_pcvar_num(g_cv_max));
		}
		case ST_SQUAD_QUEUE_FULL:
		{
			copy(out, len, "The queue is full.");
		}
		case ST_SQUAD_CREDITS:
		{
			copy(out, len, "Not enough credits (the respawn reserve stays).");
		}
		default:
		{
			out[0] = 0;
		}
	}
}

/// The commander orders a squad: paid, queued at the barracks nearest him. 0 done, else why not.
order_squad(id)
{
	new why = why_not(id);
	if (why != ST_SQUAD_OK)
	{
		return why;
	}
	new side = st_side(id);
	new cost = max(get_pcvar_num(g_cv_cost), 0);
	if (cost > 0 && !st_pool_spend(id, cost))
	{
		return ST_SQUAD_CREDITS;
	}
	new Float:me[3];
	pev(id, pev_origin, me);
	if (st_in_command_view(id))
	{
		st_command_view_at(id, me);
	}
	new q = g_qn[side]++;
	g_qcost[side][q] = cost;
	g_qbarracks[side][q] = barracks_near(side, me);
	if (q == 0)
	{
		start_first(side);
	}
	return ST_SQUAD_OK;
}

/// A squad queued for a side by an admin (amx_st_squad): the rules as the commander's, the price from the pool without a commander.
admin_squad(side)
{
	new list[16];
	new cost = max(get_pcvar_num(g_cv_cost), 0);
	new why = St_SquadWhy(in_play(), true, barracks_of(side, list, sizeof(list)), members_alive(side), g_qn[side], size_now(),
		get_pcvar_num(g_cv_max), St_SquadQueueMost(get_pcvar_num(g_cv_queue)), st_pool_get(side), cost, st_reserve_now());
	if (why != ST_SQUAD_OK)
	{
		return why;
	}
	if (cost > 0)
	{
		st_pool_add(side, -cost);
	}
	new q = g_qn[side]++;
	g_qcost[side][q] = cost;
	g_qbarracks[side][q] = list[0];
	if (q == 0)
	{
		start_first(side);
	}
	return ST_SQUAD_OK;
}

/// The first of the queue starts training.
start_first(side)
{
	new list[16];
	g_done[side] = 0;
	g_tries[side] = 0;
	g_out[side] = 0;
	g_total[side] = St_SquadTrainTenths(get_pcvar_num(g_cv_time), barracks_of(side, list, sizeof(list)));
}

/// The queue's first (or last) goes, its credits back (refund), the rest move up.
drop_queued(side, k, refund)
{
	if (k < 0 || k >= g_qn[side])
	{
		return;
	}
	if (refund > 0)
	{
		st_pool_add(side, refund);
	}
	for (new i = k; i + 1 < g_qn[side]; i++)
	{
		g_qcost[side][i] = g_qcost[side][i + 1];
		g_qbarracks[side][i] = g_qbarracks[side][i + 1];
	}
	g_qn[side]--;
	if (k == 0 && g_qn[side] > 0)
	{
		start_first(side);
	}
}

/// The commander cancels the last squad of the queue. Returns the credits back, -1 when there was none.
cancel_last(id)
{
	new side = st_side(id);
	if (!st_is_commander(id) || (!St_IsSide(side)) || g_qn[side] <= 0)
	{
		return -1;
	}
	new k = g_qn[side] - 1;
	new back = St_SquadRefund(g_qcost[side][k], k == 0, get_pcvar_num(g_cv_refund));
	drop_queued(side, k, back);
	return back;
}

/* ---- the tick: training and coming out --------------------------------------------------------------------------------- */

public task_tick()
{
	if (!in_play())
	{
		return;
	}
	bot_commanders();
	for (new side = 1; side <= St_Sides(); side++)
	{
		if (g_qn[side] <= 0)
		{
			continue;
		}
		// its barracks fell: another of the side's, or the whole queue's credits back
		if (!barracks_stands(g_qbarracks[side][0], side))
		{
			new Float:at[3];
			if (pev_valid(g_qbarracks[side][0]))
			{
				pev(g_qbarracks[side][0], pev_origin, at);
			}
			new other = barracks_near(side, at);
			if (!other)
			{
				new back = 0;
				while (g_qn[side] > 0)
				{
					back += g_qcost[side][0];
					drop_queued(side, 0, g_qcost[side][0]);
				}
				st_notify(ST_TO_SIDE(side), ST_NK_SQUAD, ST_NL_WARN, side, "Squads called off", "", "No Barracks stands: the squads in training are called off (%d credits back).", back);
				continue;
			}
			for (new k = 0; k < g_qn[side]; k++)
			{
				if (!barracks_stands(g_qbarracks[side][k], side))
				{
					g_qbarracks[side][k] = other;
				}
			}
		}
		g_done[side] += floatround(SQ_TICK * 10.0);
		if (g_done[side] < g_total[side])
		{
			continue;
		}
		if (!g_out[side])
		{
			g_owant[side] = size_now();
		}
		// one soldier a tick: four made in one frame held the server for 160 ms (measured 2026-12-21), a frame everybody feels
		if (squad_out(side, g_qbarracks[side][0], 1) > 0)
		{
			g_qcost[side][0] -= g_qcost[side][0] / max(g_owant[side] - g_out[side], 1);   // what is out is paid for
			g_out[side]++;
			g_tries[side] = 0;
			if (g_out[side] >= g_owant[side])
			{
				st_notify(ST_TO_SIDE(side), ST_NK_SQUAD, ST_NF_GOOD, side, "Squad ready", "# squads ready", "A squad of %d soldiers is ready at the Barracks.", g_out[side]);
				drop_queued(side, 0, 0);
			}
		}
		else if (++g_tries[side] >= SQ_TRIES)
		{
			st_notify(ST_TO_SIDE(side), ST_NK_SQUAD, ST_NL_WARN, side, "Squad called off", "", "No room beside the Barracks: the rest of the squad is called off (%d credits back).", g_qcost[side][0]);
			drop_queued(side, 0, g_qcost[side][0]);
		}
	}
}

/// A bot in a commander's chair orders squads itself (st_squad_bot): nothing queued, twice a squad's price above the reserve; its
/// squads go for the nearest zone its side does not hold.
bot_commanders()
{
	if (!get_pcvar_num(g_cv_bot))
	{
		return;
	}
	new Float:now = get_gametime();
	for (new side = 1; side <= St_Sides(); side++)
	{
		new id = st_commander(side);
		if (id < 1 || id > g_maxplayers || !is_user_connected(id) || !is_user_bot(id) || now < g_bot_next[side] || g_qn[side] > 0)
		{
			continue;
		}
		g_bot_next[side] = now + SQ_BOT_EVERY;
		new cost = max(get_pcvar_num(g_cv_cost), 0);
		if (st_pool_get(side) < cost * 2 + st_reserve_now())
		{
			continue;
		}
		if (order_squad(id) == ST_SQUAD_OK)
		{
			// the rally: the nearest zone its side does not hold, from its first barracks
			new list[16];
			if (barracks_of(side, list, sizeof(list)) > 0)
			{
				new Float:bo[3], Float:best = 1.0e9, Float:pick[3], bool:found = false;
				pev(list[0], pev_origin, bo);
				new zones = st_zone_count();
				for (new z = 1; z <= zones; z++)
				{
					new name[4], Float:zo[3], Float:r, Float:h, base, start;
					if (!st_zone_info(z, name, charsmax(name), zo, r, h, base, start) || st_zone_owner(z) == side)
					{
						continue;
					}
					new Float:d = get_distance_f(bo, zo);
					if (d < best)
					{
						best = d;
						pick = zo;
						found = true;
					}
				}
				g_rally_on[side] = found;
				if (found)
				{
					g_rally[side] = pick;
				}
			}
		}
	}
}

/// Soldiers of a trained squad come out beside its barracks: made, counted, grouped and ordered. Returns how many came (0: no room yet).
squad_out(side, barracks, want)
{
	if (!pev_valid(barracks))
	{
		return 0;
	}
	new Float:bo[3], Float:mn[3], Float:mx[3], Float:ang[3];
	pev(barracks, pev_origin, bo);
	pev(barracks, pev_mins, mn);
	pev(barracks, pev_maxs, mx);
	pev(barracks, pev_angles, ang);
	new Float:dist = floatmax(floatmax(mx[0], -mn[0]), floatmax(mx[1], -mn[1])) + 96.0;
	for (new k = 0; k < 12; k++)
	{
		// beside it, then round its back: the door (its yaw) is where the side's players come in, and stood soldiers were right before their eyes
		new Float:a = ang[1] - 90.0 - float(k) * 30.0;
		new Float:at[3], Float:feet[3];
		at[0] = bo[0] + floatcos(a, degrees) * dist;
		at[1] = bo[1] + floatsin(a, degrees) * dist;
		at[2] = bo[2] + 16.0;
		if (!floor_under(at, feet) || !body_fits(feet))
		{
			continue;
		}
		// the soldiers standing here before, so that the new ones are told from them
		new before[32], nb = 0;
		new ent = g_maxplayers;
		while ((ent = st_sphere_next(ent, feet, SQ_FIND)) > 0 && nb < sizeof(before))
		{
			if (soldier_of(ent, side))
			{
				before[nb++] = ent;
			}
		}
		new marg[96];
		st_side_soldier_arg(side, marg, charsmax(marg));
		server_cmd("msscript_soldier %d %d %d %d %d%s", side, floatround(feet[0]), floatround(feet[1]), floatround(feet[2]) + 40, want, marg);
		server_exec();
		new made[ST_SQUAD_MOST], n = 0;
		ent = g_maxplayers;
		while ((ent = st_sphere_next(ent, feet, SQ_FIND)) > 0 && n < want)
		{
			if (!soldier_of(ent, side))
			{
				continue;
			}
			new bool:old = false;
			for (new i = 0; i < nb && !old; i++)
			{
				old = before[i] == ent;
			}
			if (!old)
			{
				made[n++] = ent;
				member_add(side, ent);
			}
		}
		if (n > 0)
		{
			squad_orders(side, made, n, feet);
			return n;
		}
	}
	return 0;
}

/// The new squad joins its group and goes to the rally point, or holds beside its barracks.
squad_orders(side, const made[], n, const Float:at[3])
{
	if (!g_have_units)
	{
		return;
	}
	new g = g_group[side];
	if (g >= 1 && g <= ST_GROUPS)
	{
		new list[64];
		new m = st_group_get(side, g, list, sizeof(list));
		for (new i = 0; i < n && m < sizeof(list); i++)
		{
			list[m++] = made[i];
		}
		st_group_set(side, g, list, m);
	}
	for (new i = 0; i < n; i++)
	{
		if (g_rally_on[side])
		{
			new c = st_commander(side);
			st_unit_order(made[i], (st_ai_commander(side) || (c > 0 && c <= g_maxplayers && is_user_bot(c))) ? ST_ORDER_ATTACKMOVE : ST_ORDER_MOVE, g_rally[side]);
		}
		else
		{
			st_unit_order(made[i], ST_ORDER_DEFEND, at);
		}
	}
}

/// The floor under a point: false when there is none within 512 below it.
bool:floor_under(const Float:at[3], Float:out[3])
{
	new Float:to[3];
	to[0] = at[0];
	to[1] = at[1];
	to[2] = at[2] - 512.0;
	new tr = create_tr2();
	engfunc(EngFunc_TraceLine, at, to, IGNORE_MONSTERS, 0, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	get_tr2(tr, TR_vecEndPos, out);
	new bool:solid = get_tr2(tr, TR_StartSolid) != 0;
	free_tr2(tr);
	return frac < 1.0 && !solid;
}

/// Whether a standing body fits on the floor at a point (a player's hull 37 over it).
bool:body_fits(const Float:feet[3])
{
	new Float:o[3];
	o[0] = feet[0];
	o[1] = feet[1];
	o[2] = feet[2] + 37.0;
	new tr = create_tr2();
	engfunc(EngFunc_TraceHull, o, o, DONT_IGNORE_MONSTERS, HULL_HUMAN, 0, tr);
	new bool:ok = get_tr2(tr, TR_StartSolid) == 0 && get_tr2(tr, TR_AllSolid) == 0;
	free_tr2(tr);
	return ok;
}

/* ---- the match --------------------------------------------------------------------------------------------------------- */

public st_phase_changed(old, now)
{
	if (now == ST_PHASE_COUNTDOWN)
	{
		remove_task(SQ_TASK_START);
		set_task(1.0, "task_start_soldiers", SQ_TASK_START);   // the start Barracks stands finished by now (st_build, the vote)
	}
	if (now == ST_PHASE_PLAY)
	{
		start_soldiers_defend();
		return;
	}
	if (now == ST_PHASE_LOBBY && old > ST_PHASE_LOBBY)
	{
		server_cmd("msscript_soldiers_clear 1");   // the match that ended takes its soldiers with it
		server_cmd("msscript_soldiers_clear 2");
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		g_qn[side] = 0;   // a match that ended takes its queue with it (the pools are set again at the next countdown)
		g_done[side] = 0;
		if (now == ST_PHASE_VOTE || now == ST_PHASE_OFF)
		{
			arrayset(g_mem[side], 0, SQ_MEMBERS);
			g_group[side] = 0;
			g_rally_on[side] = false;
		}
	}
}

/* ---- the side's soldiers at the countdown (st_ms_soldiers) ------------------------------------------------------------- */

public task_start_soldiers()
{
	if (!g_have_core || !st_active() || st_phase() != ST_PHASE_COUNTDOWN)
	{
		return;
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		arrayset(g_start[side], 0, ST_START_SOLDIERS_MOST);
		new want = St_StartSoldiers(get_pcvar_num(g_cv_ms));
		if (want <= 0)
		{
			continue;
		}
		new made = start_soldiers_out(side, want);
		if (made > 0)
		{
			st_notify(ST_TO_SIDE(side), ST_NK_SQUAD, ST_NF_GOOD, side, "Soldiers ready", "", "%d soldiers stand ready at the base.", made);
		}
		if (made < want)
		{
			log_amx("[ST SQUADS] side %d: %d of %d start soldiers made (st_ms_soldiers; no Barracks or truck, or no room round it).", side, made, want);
		}
	}
}

/// want soldiers of the side round its start Barracks (else its truck), six at a time on clear floor: into g_start. Returns how many came.
start_soldiers_out(side, want)
{
	new list[16];
	new anchor = (barracks_of(side, list, sizeof(list)) > 0) ? list[0] : st_truck_ent(side);
	if (anchor <= g_maxplayers || !pev_valid(anchor))
	{
		return 0;
	}
	new Float:bo[3], Float:mn[3], Float:mx[3], Float:ang[3];
	pev(anchor, pev_origin, bo);
	pev(anchor, pev_mins, mn);
	pev(anchor, pev_maxs, mx);
	pev(anchor, pev_angles, ang);
	new Float:dist = floatmax(floatmax(mx[0], -mn[0]), floatmax(mx[1], -mn[1])) + 96.0;
	new n = 0;
	for (new k = 0; k < 12 && n < want; k++)
	{
		new Float:a = ang[1] + 90.0 + float(k) * 30.0;   // beside it first, then round it
		new Float:at[3], Float:feet[3];
		at[0] = bo[0] + floatcos(a, degrees) * dist;
		at[1] = bo[1] + floatsin(a, degrees) * dist;
		at[2] = bo[2] + 16.0;
		if (!floor_under(at, feet) || !body_fits(feet))
		{
			continue;
		}
		new before[32], nb = 0;
		new ent = g_maxplayers;
		while ((ent = st_sphere_next(ent, feet, SQ_FIND)) > 0 && nb < sizeof(before))
		{
			if (soldier_of(ent, side))
			{
				before[nb++] = ent;
			}
		}
		new batch = St_StartBatch(want - n);
		new marg[96];
		st_side_soldier_arg(side, marg, charsmax(marg));
		server_cmd("msscript_soldier %d %d %d %d %d%s", side, floatround(feet[0]), floatround(feet[1]), floatround(feet[2]) + 40, batch, marg);
		server_exec();
		new got = 0;
		ent = g_maxplayers;
		while ((ent = st_sphere_next(ent, feet, SQ_FIND)) > 0 && got < batch && n < want)
		{
			if (!soldier_of(ent, side))
			{
				continue;
			}
			new bool:old = false;
			for (new i = 0; i < nb && !old; i++)
			{
				old = before[i] == ent;
			}
			if (!old)
			{
				g_start[side][n++] = ent;
				got++;
			}
		}
	}
	return n;
}

/// As play starts the start soldiers defend where they stand, the side's units from then on.
start_soldiers_defend()
{
	remove_task(SQ_TASK_START);
	if (!g_have_units)
	{
		return;
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		for (new i = 0; i < ST_START_SOLDIERS_MOST; i++)
		{
			new ent = g_start[side][i];
			g_start[side][i] = 0;
			if (ent && soldier_of(ent, side))
			{
				new Float:o[3], Float:feet[3];
				pev(ent, pev_origin, o);
				if (!floor_under(o, feet))
				{
					feet = o;
				}
				st_unit_order(ent, ST_ORDER_DEFEND, feet);
			}
		}
	}
}

/* ---- commands ---------------------------------------------------------------------------------------------------------- */

public cmd_squad(id)
{
	if (!g_have_core || !st_active())
	{
		return PLUGIN_CONTINUE;
	}
	new why = order_squad(id);
	if (why == ST_SQUAD_OK)
	{
		new side = st_side(id);
		st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, side, "Squad ordered", "", "Squad ordered: %d in the queue.", g_qn[side]);
	}
	else
	{
		new reason[64];
		why_text(why, reason, charsmax(reason));
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Squad", "", "%s", reason);
	}
	return PLUGIN_HANDLED;
}

public cmd_status(id)
{
	if (!g_have_core || !st_active())
	{
		return PLUGIN_CONTINUE;
	}
	new side = st_side(id);
	if (!St_IsSide(side))
	{
		return PLUGIN_HANDLED;
	}
	st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Squads", "", "Squads: %d in the queue (%d%%), %d squad soldiers of %d, group %d, rally %s.", g_qn[side], g_qn[side] ? St_SquadPercent(g_done[side], g_total[side]) : 0, members_alive(side), get_pcvar_num(g_cv_max), g_group[side], g_rally_on[side] ? "set" : "the Barracks");
	return PLUGIN_HANDLED;
}

public cmd_admin_squad(id, level, cid)
{
	if (!g_have_core || !st_active() || !St_DevAccess(id, level, cid, 2))
	{
		return PLUGIN_HANDLED;
	}
	new arg[4];
	read_argv(1, arg, charsmax(arg));
	new side = str_to_num(arg);
	if (!St_IsSide(side))
	{
		console_print(id, "[ST] amx_st_squad <1|2>");
		return PLUGIN_HANDLED;
	}
	new why = admin_squad(side);
	if (why == ST_SQUAD_OK)
	{
		console_print(id, "[ST] side %d: a squad ordered, %d in the queue.", side, g_qn[side]);
	}
	else
	{
		new reason[64];
		why_text(why, reason, charsmax(reason));
		console_print(id, "[ST] side %d: no squad: %s", side, reason);
	}
	return PLUGIN_HANDLED;
}

public cmd_admin(id, level, cid)
{
	if (!(get_user_flags(id) & level))
	{
		return PLUGIN_HANDLED;
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		console_print(id, "[ST] side %d: %d queued (first %d of %d tenths), %d squad soldiers, group %d, rally %s %.0f %.0f %.0f", side,
			g_qn[side], g_done[side], g_total[side], members_alive(side), g_group[side], g_rally_on[side] ? "at" : "none",
			g_rally[side][0], g_rally[side][1], g_rally[side][2]);
	}
	return PLUGIN_HANDLED;
}

/* ---- the Strategy window (st_menu): the squads' rows on the Units tab's page "Squads and drivers" ----------------------- */

public st_menu_build(id, tab, page)
{
	if (tab != ST_TAB_UNITS || page != SQ_PAGE || !g_have_core || !st_active() || !st_is_commander(id))
	{
		return;
	}
	new side = st_side(id);
	if (!St_IsSide(side))
	{
		return;
	}
	new note[34], tip[96], why = why_not(id);
	formatex(note, charsmax(note), "%d of %d soldiers", members_alive(side), get_pcvar_num(g_cv_max));
	st_menu_row(STM_HEAD, "Squads", note);
	new cost = max(get_pcvar_num(g_cv_cost), 0);
	if (why == ST_SQUAD_OK)
	{
		formatex(note, charsmax(note), "%c%d  %d s", 0xA2, cost, get_pcvar_num(g_cv_time));
	}
	else if (why == ST_SQUAD_CREDITS)
	{
		formatex(note, charsmax(note), "%d credits short", st_credits_short(side, cost));   // (the game's button reads this note)
	}
	else
	{
		why_text(why, note, charsmax(note));
	}
	formatex(tip, charsmax(tip), "%d soldiers of your side train at the Barracks nearest you, then come out ready for orders.", size_now());
	new label[28];
	formatex(label, charsmax(label), "Train a squad of %d", size_now());
	st_menu_row(why == ST_SQUAD_OK ? STM_ON : 0, label, note, tip, "sqnew");
	st_menu_verb("Train");
	if (g_qn[side] > 0)
	{
		new pct = St_SquadPercent(g_done[side], g_total[side]);
		formatex(note, charsmax(note), g_qn[side] > 1 ? "%d%%, %d waiting" : "%d%%", pct, g_qn[side] - 1);
		st_menu_row(STM_ON | STM_RED | STM_CONFIRM, "Training: cancel the last", note,
			"The last squad of the queue is called off: all its credits back while it waits, part of them once it trains.", "sqcancel", pct);
		st_menu_verb("Cancel");
	}
	if (g_group[side])
	{
		formatex(note, charsmax(note), "group %d", g_group[side]);
	}
	else
	{
		copy(note, charsmax(note), "none");
	}
	st_menu_row(STM_ON, "New squads join", note, "Turns the group new squads join: none, then 1 to 9.", "sqgroup");
	st_menu_row(STM_ON, g_rally_on[side] ? "Rally: back to the Barracks" : "Rally new squads at my aim", g_rally_on[side] ? "rally set" : "they hold the Barracks",
		"Where a new squad goes when it comes out.", "sqrally");
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!g_have_core || !st_active() || !equal(action, "sq", 2))
	{
		return;
	}
	new side = st_side(id);
	if (!st_is_commander(id) || (!St_IsSide(side)))
	{
		return;
	}
	if (equal(action, "sqnew"))
	{
		new why = order_squad(id);
		if (why == ST_SQUAD_OK)
		{
			st_menu_note(id, STM_NOTE_DONE, "Squad ordered: %d in the queue.", g_qn[side]);
		}
		else
		{
			new reason[64];
			why_text(why, reason, charsmax(reason));
			st_menu_note(id, STM_NOTE_REFUSED, "%s", reason);
		}
	}
	else if (equal(action, "sqcancel"))
	{
		new back = cancel_last(id);
		st_menu_note(id, back >= 0 ? STM_NOTE_DONE : STM_NOTE_REFUSED, back >= 0 ? "Called off: %d credits back." : "Nothing to call off.", back);
	}
	else if (equal(action, "sqgroup"))
	{
		g_group[side] = St_SquadNextGroup(g_group[side]);
		st_menu_note(id, STM_NOTE_DONE, g_group[side] ? "New squads join group %d." : "New squads join no group.", g_group[side]);
	}
	else if (equal(action, "sqrally"))
	{
		if (g_rally_on[side])
		{
			g_rally_on[side] = false;
			st_menu_note(id, STM_NOTE_DONE, "New squads hold their Barracks.");
		}
		else
		{
			aim_point(id, g_rally[side]);
			g_rally_on[side] = true;
			st_menu_note(id, STM_NOTE_DONE, "New squads rally at your aim.");
		}
	}
	#pragma unused tab, page, ent
}

/// The commander's aim: the camera's middle in the command view, else his crosshair's point.
aim_point(id, Float:out[3])
{
	if (st_in_command_view(id) && st_command_view_at(id, out))
	{
		return;
	}
	new o[3];
	get_user_origin(id, o, 3);
	out[0] = float(o[0]);
	out[1] = float(o[1]);
	out[2] = float(o[2]);
}

/* ---- the AI commander's squads (3.8; st_aicmdr.amxx orders them, bot_commanders() never does for its side) ---- */

/// st_ai_squad(side): a squad for the AI's side, the commander's rules and price. ST_SQUAD_OK, or why not.
public nat_ai_squad(plugin, params)
{
	new side = get_param(1);
	if ((!St_IsSide(side)) || !g_have_core || !st_ai_commander(side))
	{
		return ST_SQUAD_NOT_CMDR;
	}
	return admin_squad(side);
}

/// st_squad_state(side, &alive, &queued, &most, &cost, &size): squad soldiers alive, squads queued, the soldiers' cap, a squad's price and size.
public nat_squad_state(plugin, params)
{
	new side = get_param(1);
	if (!St_IsSide(side))
	{
		return 0;
	}
	set_param_byref(2, members_alive(side));
	set_param_byref(3, g_qn[side]);
	set_param_byref(4, get_pcvar_num(g_cv_on) ? get_pcvar_num(g_cv_max) : 0);
	set_param_byref(5, max(get_pcvar_num(g_cv_cost), 0));
	set_param_byref(6, size_now());
	return 1;
}
