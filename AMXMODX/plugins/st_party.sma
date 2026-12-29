/*
 * st_party.sma -- STRATEGY: the players' squads (docs\STRATEGY.txt 14.17), up to five of a side who play together. The commander's bought
 * soldier squads (st_squads) are another thing: here the code says party, and people read "squad".
 *
 * WHO IS IN ONE. A person on a side is put in its first squad with a place, else in a new one, which he leads. Bots fill the places people
 * leave (st_party_bots), the nearest free one to the leader first, the smallest squad first, and all squads together have at most
 * st_party_share percent of the side's bots, so that the commander keeps an army. A person takes a bot's place at once. A bot that died
 * gives its place up as it comes back, so that the nearest one takes it. A squad with no person in it is gone.
 * THE LEADER is a person: the one who came into the squad first. He leaves or changes side: the next one.
 * COMMANDS. .party (the squad: the window's page), .party leave (none until he asks for one again), .party join [n], .party lead (a squad
 * of his own); st_party_do the same from the console. The Strategy window's Team tab has them as rows.
 * A PLAYER'S ORDER WINS: a bot with another player's order or behind an Officer (.follow) leaves the squad and is not taken.
 *
 * ONLY IN STRATEGY. With ts_strategy missing the native filter lets it load and it does nothing; without st_units or st_seats it does what
 * it still can.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 * Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <st_api>
#include <st_side>
#include <st_menu>
#include <st_party>

#define PLUGIN  "ST Party"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define PA_SLOTS   33
#define PA_TICK    1.0
#define PA_PAGE    6       // the Team tab's page about the squads (st_factory has 5)
#define PA_TELL    3.0     // alive in play this long: the line about his squad

new g_cv_on, g_cv_size, g_cv_bots, g_cv_share;
new g_maxplayers;
new bool:g_have_core = true;

new g_party[PA_SLOTS];             // the squad he is in, 1 to ST_PARTIES of his own side; 0 none
new g_side[PA_SLOTS];              // the side that squad is of
new g_since[PA_SLOTS];             // when he came into it: a number that only grows
new bool:g_out[PA_SLOTS];          // a person who left and wants none
new bool:g_dead[PA_SLOTS];
new bool:g_told[PA_SLOTS];
new Float:g_live_at[PA_SLOTS];     // alive in play since
new g_lead[ST_SIDES + 1][ST_PARTIES + 1];
new g_serial;

public plugin_natives()
{
	set_native_filter("native_filter");
	register_native("st_party_of",     "nat_party_of");
	register_native("st_party_leader", "nat_party_leader");
	register_native("st_party_list",   "nat_party_list");
}

public native_filter(const name[], index, trap)
{
	if (!trap || equal(name, "st_menu_", 8))
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_unit", 7) || equal(name, "st_seat_", 8) || equal(name, "st_duty_", 8) || equal(name, "st_vehicle_", 11))
	{
		return PLUGIN_HANDLED;   // that plugin is missing: nobody seated, called, on duty or ordered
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
	g_cv_on    = register_cvar("st_party",       "1");    // 1: the people of a side play in squads of their own; 0: none
	g_cv_size  = register_cvar("st_party_size",  "5");    // places a squad has (2 to 5)
	g_cv_bots  = register_cvar("st_party_bots",  "1");    // 1: bots fill the places people leave free; 0: people only
	g_cv_share = register_cvar("st_party_share", "50");   // percent of a side's bots all its squads may have together (0 to 100)
	register_clcmd("say", "cmd_say");
	register_clcmd("say_team", "cmd_say");
	register_clcmd("st_party_do", "cmd_party", 0, "[leave | join <n> | lead] - STRATEGY: your squad");
	register_concmd("amx_st_party", "cmd_status", ADMIN_KICK, "- STRATEGY: each side's squads, who is in them, and the bots left to the commander");
	set_task(PA_TICK, "tick", _, _, _, "b");
}

/* ---- the switch and who is who --------------------------------------------------------------------------------------------- */

bool:active()
{
	return g_have_core && st_active() && get_pcvar_num(g_cv_on) != 0;
}

bool:is_person(id)
{
	return is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id);
}

size_now()
{
	return St_PartySize(get_pcvar_num(g_cv_size));
}

/// How many are in a side's squad: its people, or its bots.
count_of(side, p, bool:bots)
{
	new n = 0;
	for (new i = 1; i <= g_maxplayers; i++)
	{
		if (g_party[i] == p && g_side[i] == side && (is_user_bot(i) != 0) == bots)
		{
			n++;
		}
	}
	return n;
}

put_out(id)
{
	g_party[id] = 0;
	g_side[id] = 0;
	g_since[id] = 0;
}

put_in(id, side, p)
{
	g_party[id] = p;
	g_side[id] = side;
	g_since[id] = ++g_serial;
}

/// The person who leads: the one there first. A squad with nobody left to lead it lets its bots go.
elect(side, p)
{
	new best = 0, since = 0;
	for (new i = 1; i <= g_maxplayers; i++)
	{
		if (g_party[i] == p && g_side[i] == side && is_person(i) && St_PartyLeadsBefore(g_since[i], since))
		{
			best = i;
			since = g_since[i];
		}
	}
	new was = g_lead[side][p];
	g_lead[side][p] = best;
	if (!best)
	{
		for (new i = 1; i <= g_maxplayers; i++)
		{
			if (g_party[i] == p && g_side[i] == side)
			{
				put_out(i);
			}
		}
	}
	else if (best != was && was)
	{
		st_notify(best, ST_NK_SQUAD, ST_NF_PERSONAL | ST_NF_GOOD, 0, "Your squad", "", "You lead squad %d now.", p);
	}
}

/// A side's first squad with a place for a person; none: the first number free. 0: neither.
default_party(side)
{
	new size = size_now();
	for (new pass = 0; pass < 2; pass++)
	{
		for (new p = 1; p <= ST_PARTIES; p++)
		{
			new persons = count_of(side, p, false);
			if (pass ? persons < 1 : St_PartyWhy(true, false, persons, size) == ST_PARTY_OK)
			{
				return p;
			}
		}
	}
	return 0;
}

/* ---- the bots -------------------------------------------------------------------------------------------------------------- */

bool:bot_free(b, side)
{
	new seat, s, order, Float:pt[3], groups;
	st_unit_info(b, s, order, pt, groups);
	return St_PartyBotFree(is_user_alive(b) != 0, st_side(b) == side, st_vehicle_seat(b, seat) != 0, st_seat_busy(b) != 0 || st_duty_has(b) != 0,
		st_unit_person(b) != 0, order != ST_ORDER_NONE, st_ai_commander(side));
}

/// The free bot of a side nearest a player, 0 none.
bot_near(side, id)
{
	new best = 0, Float:bestd, Float:me[3];
	pev(id, pev_origin, me);
	for (new b = 1; b <= g_maxplayers; b++)
	{
		if (!is_user_connected(b) || !is_user_bot(b) || g_party[b] || !bot_free(b, side))
		{
			continue;
		}
		new Float:o[3];
		pev(b, pev_origin, o);
		new Float:d = get_distance_f(o, me);
		if (!best || d < bestd)
		{
			best = b;
			bestd = d;
		}
	}
	return best;
}

/// The bot of a squad that gives its place up: the one that came last. 0 none.
bot_last(side, p)
{
	new best = 0;
	for (new b = 1; b <= g_maxplayers; b++)
	{
		if (g_party[b] == p && g_side[b] == side && is_user_bot(b) && (!best || g_since[b] > g_since[best]))
		{
			best = b;
		}
	}
	return best;
}

/// A side's squads get the bots they may have, and give up what is too many.
fill_side(side)
{
	new size = size_now(), all = 0, inside = 0;
	for (new b = 1; b <= g_maxplayers; b++)
	{
		if (is_user_connected(b) && is_user_bot(b) && st_side(b) == side)
		{
			all++;
			inside += g_party[b] ? 1 : 0;
		}
	}
	new most = (get_pcvar_num(g_cv_bots) && st_phase() == ST_PHASE_PLAY) ? St_PartyBotsMost(all, get_pcvar_num(g_cv_share)) : 0;
	for (new p = 1; p <= ST_PARTIES; p++)
	{
		new room = St_PartyBotRoom(count_of(side, p, false), size);
		for (new over = count_of(side, p, true) - room; over > 0; over--)
		{
			put_out(bot_last(side, p));
			inside--;
		}
	}
	while (inside > most)
	{
		new largest = 0, largest_n = 0;
		for (new p = 1; p <= ST_PARTIES; p++)
		{
			new n = count_of(side, p, true);
			if (n > largest_n)
			{
				largest = p;
				largest_n = n;
			}
		}
		if (!largest)
		{
			break;
		}
		put_out(bot_last(side, largest));
		inside--;
	}
	while (inside < most)
	{
		new best = 0, best_n = -1;
		for (new p = 1; p <= ST_PARTIES; p++)
		{
			new persons = count_of(side, p, false), bots = count_of(side, p, true), lead = g_lead[side][p];
			if (lead && is_user_alive(lead) && St_PartyFillFirst(St_PartyBotRoom(persons, size), bots, persons + bots, best_n))
			{
				best = p;
				best_n = persons + bots;
			}
		}
		new b = best ? bot_near(side, g_lead[side][best]) : 0;
		if (!b)
		{
			break;
		}
		put_in(b, side, best);
		inside++;
	}
}

/* ---- every second ----------------------------------------------------------------------------------------------------------- */

public tick()
{
	if (!g_have_core || !st_active())
	{
		return;
	}
	if (!active())
	{
		for (new i = 1; i <= g_maxplayers; i++)
		{
			put_out(i);
		}
		for (new side = 1; side <= St_Sides(); side++)
		{
			arrayset(g_lead[side], 0, ST_PARTIES + 1);
		}
		return;
	}
	for (new i = 1; i <= g_maxplayers; i++)
	{
		if (!is_user_connected(i) || is_user_hltv(i))
		{
			put_out(i);
			continue;
		}
		new side = st_side(i), bool:alive = is_user_alive(i) != 0;
		if (g_party[i] && g_side[i] != side)
		{
			put_out(i);
		}
		if (is_user_bot(i))
		{
			new who = g_party[i] ? st_unit_person(i) : 0;
			if (g_party[i] && ((g_dead[i] && alive) || (who && who != g_lead[side][g_party[i]])))
			{
				put_out(i);   // back from the dead: the nearest one takes the place; or another player's now
			}
			g_dead[i] = !alive;
			continue;
		}
		if (!g_party[i] && !g_out[i] && St_IsSide(side))
		{
			new p = default_party(side);
			if (p)
			{
				put_in(i, side, p);
			}
		}
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		for (new p = 1; p <= ST_PARTIES; p++)
		{
			elect(side, p);
		}
		fill_side(side);
	}
	tell_new();
}

/// The first life in play: one line about his squad.
tell_new()
{
	new Float:now = get_gametime(), bool:play = st_phase() == ST_PHASE_PLAY;
	for (new i = 1; i <= g_maxplayers; i++)
	{
		if (!play || !is_person(i) || !is_user_alive(i))
		{
			g_live_at[i] = 0.0;
			continue;
		}
		if (g_live_at[i] <= 0.0)
		{
			g_live_at[i] = now;
		}
		if (g_told[i] || !g_party[i] || now - g_live_at[i] < PA_TELL)
		{
			continue;
		}
		g_told[i] = true;
		new line[96];
		squad_line(i, line, charsmax(line));
		st_notify(i, ST_NK_SQUAD, ST_NF_PERSONAL | ST_NF_GOOD, 0, "Your squad", "", "%s Say .party, or see the Team tab.", line);
	}
}

/// "You lead squad 1, with 4 bots."
squad_line(id, out[], len)
{
	new side = g_side[id], p = g_party[id];
	new persons = count_of(side, p, false) - 1, bots = count_of(side, p, true), with[40], name[32];
	if (persons > 0 && bots > 0)
	{
		formatex(with, charsmax(with), "%d player%s and %d bot%s", persons, persons == 1 ? "" : "s", bots, bots == 1 ? "" : "s");
	}
	else if (persons > 0)
	{
		formatex(with, charsmax(with), "%d player%s", persons, persons == 1 ? "" : "s");
	}
	else if (bots > 0)
	{
		formatex(with, charsmax(with), "%d bot%s", bots, bots == 1 ? "" : "s");
	}
	else
	{
		copy(with, charsmax(with), "nobody yet");
	}
	if (g_lead[side][p] == id)
	{
		formatex(out, len, "You lead squad %d, with %s.", p, with);
		return;
	}
	get_user_name(g_lead[side][p], name, charsmax(name));
	formatex(out, len, "Squad %d, led by %s: you, with %s.", p, name, with);
}

public st_phase_changed(old, now)
{
	if (now != ST_PHASE_PLAY)
	{
		arrayset(g_told, false, PA_SLOTS);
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
	put_out(id);
	g_out[id] = false;
	g_told[id] = false;
	g_dead[id] = false;
	g_live_at[id] = 0.0;
}

/* ---- what a person asks for -------------------------------------------------------------------------------------------------- */

/// He goes into a squad of his side (fresh: a new one), or leaves (p 0). why: a line for him when it is refused. A bot makes room at once.
bool:go(id, p, bool:fresh, why[], len)
{
	new side = st_side(id), was = g_party[id], from = g_side[id];
	why[0] = 0;
	if (!active() || !St_IsSide(side))
	{
		copy(why, len, "Squads are for players on a side.");
		return false;
	}
	if (p)
	{
		new got = (p < 1 || p > ST_PARTIES) ? ST_PARTY_NONE : St_PartyWhy(true, was == p, fresh ? 1 : count_of(side, p, false), size_now());
		if (got != ST_PARTY_OK)
		{
			switch (got)
			{
				case ST_PARTY_MINE: copy(why, len, "You are in that squad.");
				case ST_PARTY_FULL: copy(why, len, "That squad is full.");
				default: copy(why, len, "Your side has no such squad.");
			}
			return false;
		}
	}
	else if (!was)
	{
		copy(why, len, "You are in no squad.");
		return false;
	}
	put_out(id);
	g_out[id] = p == 0;
	if (was)
	{
		elect(from, was);
	}
	if (p)
	{
		put_in(id, side, p);
		elect(side, p);
	}
	fill_side(side);
	return true;
}

/// A squad of his own: the first free number.
bool:go_lead(id, why[], len)
{
	new side = st_side(id);
	if (!active() || !St_IsSide(side))
	{
		return go(id, 0, false, why, len);   // says why not
	}
	if (g_party[id] && g_lead[side][g_party[id]] == id)
	{
		copy(why, len, "You lead your squad already.");
		return false;
	}
	for (new p = 1; p <= ST_PARTIES; p++)
	{
		if (count_of(side, p, false) < 1)
		{
			return go(id, p, true, why, len);
		}
	}
	copy(why, len, "Your side has all its squads.");
	return false;
}

/// One word and a number, from the chat, the console or the window. true: done, and `line` says so; false: `line` says why not.
bool:ask(id, const what[], n, line[], len)
{
	new bool:done = false, side = st_side(id);
	if (equali(what, "leave"))
	{
		done = go(id, 0, false, line, len);
		if (done)
		{
			copy(line, len, "You are in no squad now.");
		}
		return done;
	}
	if (equali(what, "lead"))
	{
		done = go_lead(id, line, len);
	}
	else if (equali(what, "join"))
	{
		new p = n;
		if (!p && active() && St_IsSide(side))
		{
			p = default_party(side);
		}
		done = go(id, p ? p : -1, !n && p && count_of(side, p, false) < 1, line, len);
	}
	else
	{
		copy(line, len, "Say .party leave, .party join <number> or .party lead.");
	}
	if (done)
	{
		squad_line(id, line, len);
	}
	return done;
}

/// ".party" and ".party ..." typed in the chat.
public cmd_say(id)
{
	new text[64], word[16], what[16], num[8];
	read_args(text, charsmax(text));
	remove_quotes(text);
	trim(text);
	if (!equali(text, ".party", 6) || (text[6] && text[6] != ' ') || !g_have_core || !st_active())
	{
		return PLUGIN_CONTINUE;
	}
	parse(text, word, charsmax(word), what, charsmax(what), num, charsmax(num));
	if (what[0])
	{
		answer(id, what, str_to_num(num));
	}
	else
	{
		show(id);
	}
	return PLUGIN_HANDLED;
}

public cmd_party(id)
{
	new what[16], num[8];
	if (!g_have_core || !st_active())
	{
		return PLUGIN_CONTINUE;
	}
	read_argv(1, what, charsmax(what));
	read_argv(2, num, charsmax(num));
	if (what[0])
	{
		answer(id, what, str_to_num(num));
	}
	else
	{
		show(id);
	}
	return PLUGIN_HANDLED;
}

/// His squad: the window's page, or a line where his game has no window.
show(id)
{
	if (active() && st_menu_live() && st_menu_open(id, ST_TAB_TEAM, PA_PAGE))
	{
		return;
	}
	new line[96];
	if (active() && g_party[id])
	{
		squad_line(id, line, charsmax(line));
	}
	else
	{
		copy(line, charsmax(line), active() ? "You are in no squad." : "Squads are off here.");
	}
	st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Your squad", "", "%s .party leave, join <number>, lead.", line);
}

answer(id, const what[], n)
{
	new line[96];
	new bool:done = ask(id, what, n, line, charsmax(line));
	st_notify(id, done ? ST_NK_SQUAD : ST_NK_DENIED, ST_NF_PERSONAL, 0, "Your squad", "", "%s", line);
}

/* ---- the Strategy window's Team tab ------------------------------------------------------------------------------------------ */

public st_menu_build(id, tab, page)
{
	if (tab != ST_TAB_TEAM || (page != 0 && page != PA_PAGE) || !active() || !St_IsSide(st_side(id)))
	{
		return;
	}
	new side = st_side(id), size = size_now(), label[32], note[34], name[32], act[16];
	new mine = g_side[id] == side ? g_party[id] : 0;
	if (page == 0)
	{
		if (mine)
		{
			formatex(label, charsmax(label), "Your squad: %d", mine);
			formatex(note, charsmax(note), "%d of %d%s", count_of(side, mine, false) + count_of(side, mine, true), size, g_lead[side][mine] == id ? ", you lead" : "");
		}
		else
		{
			copy(label, charsmax(label), "Squads");
			copy(note, charsmax(note), "you are in none");
		}
		st_menu_row(STM_ON | STM_MORE | STM_GAP, label, note, "Who plays with you: leave, join another squad, or lead one of your own.", "party");
		return;
	}
	if (mine)
	{
		formatex(label, charsmax(label), "Squad %d", mine);
		formatex(note, charsmax(note), "%d of %d", count_of(side, mine, false) + count_of(side, mine, true), size);
		st_menu_row(STM_HEAD, label, note);
		for (new pass = 0; pass < 2; pass++)
		{
			for (new i = 1; i <= g_maxplayers; i++)
			{
				if (g_party[i] == mine && g_side[i] == side && (is_user_bot(i) != 0) == (pass == 1))
				{
					get_user_name(i, name, charsmax(name));
					st_menu_row(i == id ? STM_SEL : 0, name, g_lead[side][mine] == i ? "leads" : (is_user_alive(i) ? (pass ? "bot" : "") : "down"));
				}
			}
		}
		if (g_lead[side][mine] != id)
		{
			st_menu_row(STM_ON | STM_GAP, "Lead a squad of my own", "", "You leave this squad; bots fill the new one.", "lead");
		}
		st_menu_row(STM_ON | (g_lead[side][mine] == id ? STM_GAP : 0), "Leave the squad", "", "You play alone until you join a squad again.", "leave");
	}
	else
	{
		st_menu_row(STM_ON, "Lead a squad of my own", "", "Bots fill it until people join.", "lead");
	}
	new shown = 0, most = mine ? 3 : 8;   // the page holds twelve rows with Close
	for (new p = 1; p <= ST_PARTIES && shown < most; p++)
	{
		new persons = count_of(side, p, false);
		if (p == mine || persons < 1)
		{
			continue;
		}
		get_user_name(g_lead[side][p], name, charsmax(name));
		formatex(label, charsmax(label), "Join squad %d (%s)", p, name);
		formatex(note, charsmax(note), persons >= size ? "full" : "%d player%s", persons, persons == 1 ? "" : "s");
		formatex(act, charsmax(act), "j%d", p);
		st_menu_row((persons >= size ? 0 : STM_ON) | (shown ? 0 : STM_GAP), label, note, "You take a free place, or a bot's.", act);
		shown++;
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	#pragma unused page
	#pragma unused ent
	if (tab != ST_TAB_TEAM || !g_have_core || !st_active())
	{
		return;
	}
	if (equal(action, "party"))
	{
		st_menu_open(id, ST_TAB_TEAM, PA_PAGE);
		return;
	}
	new line[96], bool:done;
	if (action[0] == 'j' && isdigit(action[1]))
	{
		done = ask(id, "join", str_to_num(action[1]), line, charsmax(line));
	}
	else
	{
		done = ask(id, action, 0, line, charsmax(line));
	}
	st_menu_note(id, done ? STM_NOTE_DONE : STM_NOTE_REFUSED, "%s", line);
}

/* ---- natives and the admin's list --------------------------------------------------------------------------------------------- */

public nat_party_of(plugin, params)
{
	new id = get_param(1);
	return (id > 0 && id < PA_SLOTS && active()) ? g_party[id] : 0;
}

public nat_party_leader(plugin, params)
{
	new id = get_param(1);
	return (id > 0 && id < PA_SLOTS && active() && g_party[id]) ? g_lead[g_side[id]][g_party[id]] : 0;
}

public nat_party_list(plugin, params)
{
	new id = get_param(1), most = get_param(3), out[PA_SLOTS], n = 0;
	if (id < 1 || id >= PA_SLOTS || !active() || !g_party[id])
	{
		return 0;
	}
	for (new i = 1; i <= g_maxplayers && n < most; i++)
	{
		if (g_party[i] == g_party[id] && g_side[i] == g_side[id])
		{
			out[n++] = i;
		}
	}
	set_array(2, out, n);
	return n;
}

public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	if (!active())
	{
		console_print(id, "[STRATEGY] squads: off.");
		return PLUGIN_HANDLED;
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		new bots = 0, inside = 0, persons = 0;
		for (new i = 1; i <= g_maxplayers; i++)
		{
			if (is_user_connected(i) && st_side(i) == side)
			{
				bots += is_user_bot(i) ? 1 : 0;
				persons += is_user_bot(i) ? 0 : 1;
				inside += (is_user_bot(i) && g_party[i]) ? 1 : 0;
			}
		}
		console_print(id, "[STRATEGY] side %d: %d people, %d bots, %d of them in squads, %d left to the commander.", side, persons, bots, inside, bots - inside);
		for (new p = 1; p <= ST_PARTIES; p++)
		{
			if (!g_lead[side][p])
			{
				continue;
			}
			new text[192], len = 0, name[32];
			for (new i = 1; i <= g_maxplayers; i++)
			{
				if (g_party[i] == p && g_side[i] == side)
				{
					get_user_name(i, name, charsmax(name));
					len += formatex(text[len], charsmax(text) - len, "%s%s%s", len ? ", " : "", name, g_lead[side][p] == i ? " (leads)" : "");
				}
			}
			console_print(id, "[STRATEGY]   squad %d: %s", p, text);
		}
	}
	return PLUGIN_HANDLED;
}
