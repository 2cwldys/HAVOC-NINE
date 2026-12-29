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
 * HIS BOTS STAY WITH HIM. They have his follow order (st_units), each with a place of its own about him: out of his field of fire, apart from
 * one another, in no doorway, on ground it can walk to (spots; include\st_party.inc has the rules), kept while it is good. Whom he shoots at
 * they shoot at first, when they see him. In a vehicle they take the free seats (st_seats; who gets out for a fight
 * there does it st_seats' way: where it stops, or at his T), those without one stay near it; more than 3000
 * away they are the commander's until he is on foot again. An order of his own (Nearby AI) stands before all this. When he comes back from
 * the dead, those far from him give their places to nearer ones.
 * COMING BACK. A dead person may come back beside the person who leads his squad, or, when he leads it himself, beside one bot of it
 * (st_party_back; back_why has the rules).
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
#include <h9_uinfo>
#include <st_party>

#define PLUGIN  "ST Party"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define PA_SLOTS   129     // player ids 1..128
#define PA_TICK    1.0
#define PA_PAGE    6       // the Team tab's page about the squads (st_factory has 5)
#define PA_THINK   0.5     // the bots' places are looked at this often
#define PA_FOE     4.0     // whom the leader shot at is their target so long
#define PA_BACK    3000.0  // a leader back from the dead: bots farther than this give their places to nearer ones
#define PA_MARK    3.0     // a person's game is told of his squad at least this often (it forgets after 8 s)
#define PA_OP      23      // H9StNote's (client.dll h9_strategy_calc.h ParseSquad)
#define PA_TELL    3.0     // alive in play this long: the line about his squad

new g_cv_on, g_cv_size, g_cv_bots, g_cv_share, g_cv_order, g_cv_back;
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

new bool:g_mine[PA_SLOTS];         // it has the follow order of its squad
new bool:g_has[PA_SLOTS];          // it has a place about its leader
new Float:g_spot[PA_SLOTS][3];     // where, on the floor
new g_foe[PA_SLOTS];               // whom a leader shot at last
new Float:g_foe_at[PA_SLOTS];
new g_rides[PA_SLOTS], Float:g_call_at[PA_SLOTS], g_calls[PA_SLOTS];   // the vehicle a leader sits in; when his squad is called to it again; how often
new bool:g_lead_dead[PA_SLOTS];
new bool:g_lent[PA_SLOTS];         // st_seats has it: called to a seat, or out of his vehicle for a fight (its orders may bear the commander's name)

// a squad's order from its leader, by side and squad
new g_ord[ST_SIDES + 1][ST_PARTIES + 1], Float:g_ord_at[ST_SIDES + 1][ST_PARTIES + 1][3], g_ord_ent[ST_SIDES + 1][ST_PARTIES + 1];
new Float:g_ord_when[ST_SIDES + 1][ST_PARTIES + 1], Float:g_ord_there[ST_SIDES + 1][ST_PARTIES + 1], g_ord_n[ST_SIDES + 1][ST_PARTIES + 1];
new g_near[PA_SLOTS], Float:g_near_at[PA_SLOTS];   // a bot's least distance to its leader, and when it last came nearer
new Float:g_bar[PA_SLOTS];         // it did not come to a leader: no squad takes it until then
new g_back_bot[PA_SLOTS], Float:g_back_at[PA_SLOTS];   // the bot a leader's card names, and when it was asked for last
new g_ord_got[PA_SLOTS];           // the number of the order this bot has; 0 none
new bool:g_ord_done[PA_SLOTS];     // it is there, and holds the place

new Float:g_hot_at[PA_SLOTS], Float:g_hp[PA_SLOTS];   // when he was last hit, or shot at an enemy; his health (his vehicle's in one) a moment ago
new const g_seats[] = { 0, 3, 8, 4, 3, 2, 6, 1, 6, 2 };   // by ST_VEH_*, as st_menu has them

new g_msg, g_sent[PA_SLOTS][40], Float:g_sent_at[PA_SLOTS];   // what his game was told last, and when

public plugin_natives()
{
	set_native_filter("native_filter");
	register_native("st_party_of",     "nat_party_of");
	register_native("st_party_leader", "nat_party_leader");
	register_native("st_party_list",   "nat_party_list");
	register_native("st_party_back",   "nat_party_back");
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
	g_cv_order = register_cvar("st_party_order", "1");    // 1: a leader sends his squad: attack, defend or go where he looks; 0: they only follow
	g_cv_back  = register_cvar("st_party_back",  "2");    // a person may come back 1: beside his squad's leader, 2: a leader also beside a bot of his squad; 0: never
	register_clcmd("say", "cmd_say");
	register_clcmd("say_team", "cmd_say");
	register_clcmd("st_party_do", "cmd_party", 0, "[leave | join <n> | lead | attack | defend | go | back] - STRATEGY: your squad, and the leader's order where he looks");
	register_concmd("amx_st_party", "cmd_status", ADMIN_KICK, "- STRATEGY: each side's squads, who is in them, and the bots left to the commander");
	set_task(PA_TICK, "tick", _, _, _, "b");
	set_task(PA_THINK, "think", _, _, _, "b");
	set_task(PA_THINK, "tell_squads", _, _, _, "b");
}

/* ---- the switch and who is who --------------------------------------------------------------------------------------------- */

bool:active()
{
	return g_have_core && st_active() && get_pcvar_num(g_cv_on) != 0;
}

bool:is_person(id)
{
	return is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id) && !umpire(id);
}

/// An umpire of st_aitest's matches: a fake client without the bot's flag. It stands outside the fight, so no squad is its own and no bot follows
/// it, or a measured match would lack those bots. (st_ai_umpire_body 1: a test plays them as persons.)
bool:umpire(id)
{
	new auth[12];
	get_user_authid(id, auth, charsmax(auth));
	return contain(auth, "BOT") >= 0 && !(cvar_exists("st_ai_umpire_body") && get_cvar_num("st_ai_umpire_body"));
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
	if (g_mine[id])
	{
		g_mine[id] = false;
		new s, order, Float:pt[3], groups;
		if (is_user_alive(id) && st_unit_info(id, s, order, pt, groups) && order == ST_ORDER_FOLLOW)
		{
			st_unit_order(id, ST_ORDER_RELEASE, pt);
		}
	}
	if (g_ord_got[id])
	{
		new s, order, Float:pt[3], groups;
		if (is_user_connected(id) && is_user_alive(id) && g_party[id] && st_unit_info(id, s, order, pt, groups) && st_unit_person(id) == g_lead[g_side[id]][g_party[id]])
		{
			st_unit_order(id, ST_ORDER_RELEASE, pt);
		}
		g_ord_got[id] = 0;
	}
	g_has[id] = false;
	g_lent[id] = false;
	g_hp[id] = 0.0;
	g_party[id] = 0;
	g_side[id] = 0;
	g_since[id] = 0;
}

put_in(id, side, p)
{
	g_party[id] = p;
	g_side[id] = side;
	g_since[id] = ++g_serial;
	g_near[id] = -1;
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
	if (best != was)
	{
		order_over(side, p);   // it was the other one's (while he is still the leader: his bots' orders are in his name)
	}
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
	if (get_gametime() < g_bar[b])
	{
		return false;
	}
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
			new who = (g_party[i] && !g_lent[i]) ? st_unit_person(i) : 0;
			if (g_party[i] && ((g_dead[i] && alive) || (who && who != g_lead[side][g_party[i]]) || st_unit_officer(i)))
			{
				put_out(i);   // back from the dead: the nearest one takes the place; or another player's now
			}
			if (g_party[i] && alive && strays(i))
			{
				put_out(i);
				g_bar[i] = get_gametime() + ST_PARTY_BAR;
			}
			g_dead[i] = !alive;
			continue;
		}
		if (!g_party[i] && !g_out[i] && St_IsSide(side) && is_person(i))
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

/// Whether a bot of a squad keeps its place without coming to its leader (in a gunner's seat, cut off, on another errand): a nearer one takes it.
bool:strays(b)
{
	new side = g_side[b], p = g_party[b], lead = g_lead[side][p], seat, Float:now = get_gametime();
	if (!lead || !is_user_alive(lead) || st_vehicle_seat(lead, seat) || st_phase() != ST_PHASE_PLAY || (g_ord[side][p] && g_ord_got[b] == g_ord_n[side][p]))
	{
		g_near[b] = -1;
		return false;
	}
	new Float:me[3], Float:o[3];
	pev(lead, pev_origin, me);
	pev(b, pev_origin, o);
	new d = floatround(get_distance_f(me, o));
	if (St_PartyComes(d, g_near[b]))
	{
		g_near[b] = d;
		g_near_at[b] = now;
		return false;
	}
	return now - g_near_at[b] > ST_PARTY_STRAY;
}

/* ---- the bots with their leader ------------------------------------------------------------------------------------------------- */

public think()
{
	if (!active() || st_phase() != ST_PHASE_PLAY)
	{
		return;
	}
	for (new i = 1; i <= g_maxplayers; i++)
	{
		if (g_party[i] && is_user_bot(i))
		{
			if (!is_user_alive(i))
			{
				g_hp[i] = 0.0;
			}
			else if (get_pcvar_num(g_cv_back) > 1)
			{
				look_foe(i);   // whether it is in a fight: its leader may want to come back beside it
				look_hurt(i);
			}
			continue;
		}
		if (!g_party[i] || g_lead[g_side[i]][g_party[i]] != i)
		{
			continue;
		}
		order_look(i);
		if (!is_user_alive(i))
		{
			g_hp[i] = 0.0;
			g_lead_dead[i] = true;
			g_rides[i] = 0;
			continue;
		}
		if (g_lead_dead[i])
		{
			g_lead_dead[i] = false;
			come_back(i);
		}
		look_foe(i);
		look_hurt(i);
		lead_on(i);
	}
}

/// He is back from the dead: the bots far from where he is now give their places up, and the nearest free ones take them.
come_back(lead)
{
	if (g_ord[g_side[lead]][g_party[lead]])
	{
		return;   // they do what he told them before he fell
	}
	new Float:me[3], Float:o[3], seat;
	pev(lead, pev_origin, me);
	for (new b = 1; b <= g_maxplayers; b++)
	{
		if (g_party[b] == g_party[lead] && g_side[b] == g_side[lead] && is_user_bot(b) && !st_vehicle_seat(b, seat))
		{
			pev(b, pev_origin, o);
			if (get_distance_f(o, me) > PA_BACK)
			{
				put_out(b);
			}
		}
	}
	fill_side(g_side[lead]);
}

/// Whom he shoots at: what stands at the end of his gun, a man, a soldier, a vehicle or a building of the enemy's.
look_foe(lead)
{
	new Float:now = get_gametime();
	if (g_foe[lead] && (now - g_foe_at[lead] > PA_FOE || !pev_valid(g_foe[lead]) || pev(g_foe[lead], pev_deadflag) != 0))
	{
		g_foe[lead] = 0;
	}
	new seat;
	if (!(pev(lead, pev_button) & IN_ATTACK) || st_vehicle_seat(lead, seat))
	{
		return;
	}
	new Float:from[3], Float:to[3], Float:view[3], Float:ofs[3];
	pev(lead, pev_origin, from);
	pev(lead, pev_view_ofs, ofs);
	pev(lead, pev_v_angle, view);
	angle_vector(view, ANGLEVECTOR_FORWARD, view);
	for (new k = 0; k < 3; k++)
	{
		from[k] += ofs[k];
		to[k] = from[k] + view[k] * 6000.0;
	}
	engfunc(EngFunc_TraceLine, from, to, DONT_IGNORE_MONSTERS, lead, 0);
	new hit = get_tr2(0, TR_pHit);
	if (hit <= 0 || !pev_valid(hit) || pev(hit, pev_takedamage) == 0.0)
	{
		return;
	}
	new side = hit <= g_maxplayers ? st_side(hit) : pev(hit, pev_team);
	if (St_IsSide(side) && St_IsFoe(g_side[lead], side) && pev(hit, pev_deadflag) == 0)
	{
		g_foe[lead] = hit;
		g_foe_at[lead] = now;
	}
}

/// Whether he (a leader, or a bot of a squad) is under fire: his health or his vehicle's fell since the last look, or he shoots at an enemy.
look_hurt(lead)
{
	new seat, veh = st_vehicle_seat(lead, seat), Float:hp, Float:now = get_gametime();
	if (veh)
	{
		pev(veh, pev_health, hp);
		hp += 100000.0;   // getting in or out is no hit
	}
	else
	{
		new Float:armour;
		pev(lead, pev_health, hp);
		pev(lead, pev_armorvalue, armour);
		hp += armour;
	}
	if (g_hp[lead] > 0.0 && hp < g_hp[lead] - 0.5 && (hp > 50000.0) == (g_hp[lead] > 50000.0))
	{
		g_hot_at[lead] = now;
	}
	g_hp[lead] = hp;
	if (g_foe[lead])
	{
		g_hot_at[lead] = floatmax(g_hot_at[lead], g_foe_at[lead]);
	}
}

/// Whether a person may come back at his squad now: ST_PBK_*. lead: beside whom, the person who leads it, or a bot of it when he leads it himself.
back_why(id, &lead)
{
	new side = g_side[id], p = g_party[id];
	lead = p ? g_lead[side][p] : 0;
	if (!active() || get_pcvar_num(g_cv_back) < 1 || !lead || !is_person(id) || st_side(id) != side || st_phase() != ST_PHASE_PLAY)
	{
		return ST_PBK_NONE;
	}
	if (lead == id)
	{
		return get_pcvar_num(g_cv_back) > 1 ? back_bot(id, side, p, lead) : ST_PBK_NONE;
	}
	return back_at(side, lead);
}

/// The one bot of a squad its leader may come back beside: of those who can take him, the nearest to the squad's order, without one the
/// nearest to the front (a zone that is not the side's); kept while it can take him, so that the card does not jump between two. When none can, the nearest one's reason; all dead: ST_PBK_DOWN; no bots: ST_PBK_NONE.
back_bot(id, side, p, &lead)
{
	new best = ST_PBK_NONE, near = -1, was = g_back_bot[id], Float:now = get_gametime();
	if (was && now - g_back_at[id] < 3.0 && g_party[was] == p && g_side[was] == side && is_user_bot(was) && back_at(side, was) == ST_PBK_OPEN)
	{
		g_back_at[id] = now;
		lead = was;
		return ST_PBK_OPEN;
	}
	lead = 0;
	for (new b = 1; b <= g_maxplayers; b++)
	{
		if (g_party[b] != p || g_side[b] != side || !is_user_bot(b))
		{
			continue;
		}
		if (!is_user_alive(b))
		{
			if (!lead)
			{
				lead = b;
				best = ST_PBK_DOWN;
			}
			continue;
		}
		new why = back_at(side, b), far = ahead(b, side, p);
		if (St_PartyBackBefore(why, far, best, near))
		{
			lead = b;
			best = why;
			near = far;
		}
	}
	g_back_bot[id] = best == ST_PBK_OPEN ? lead : 0;
	g_back_at[id] = now;
	return best;
}

/// How far a bot is from the place of its squad's order, or from the front.
ahead(b, side, p)
{
	new Float:me[3], Float:o[3], far = -1;
	pev(b, pev_origin, me);
	if (g_ord[side][p])
	{
		nearer(far, me, g_ord_at[side][p]);
		return far;
	}
	for (new z = 1; z <= st_zone_count(); z++)
	{
		new name[2], Float:rad, Float:high, zb, start;
		if (st_zone_owner(z) != side && st_zone_info(z, name, charsmax(name), o, rad, high, zb, start))
		{
			nearer(far, me, o);
		}
	}
	return far;
}

/// Whether somebody of a squad can take a man beside him now, by where everybody really is.
back_at(side, lead)
{
	if (!is_user_alive(lead))
	{
		return ST_PBK_DOWN;
	}
	new Float:me[3], Float:o[3], foe = -1, base = -1, units[128];
	pev(lead, pev_origin, me);
	for (new i = 1; i <= g_maxplayers; i++)
	{
		if (is_user_alive(i) && St_IsSide(st_side(i)) && St_IsFoe(side, st_side(i)))
		{
			pev(i, pev_origin, o);
			nearer(foe, me, o);
		}
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (!St_IsFoe(side, s))
		{
			continue;
		}
		new n = st_units_list(s, units, sizeof units, ST_UNIT_SOLDIER);
		for (new i = 0; i < n; i++)
		{
			if (pev_valid(units[i]))
			{
				pev(units[i], pev_origin, o);
				nearer(foe, me, o);
			}
		}
		new Float:yaw, Float:bar[4], Float:rad;
		if (st_base_info(s, o, yaw, bar, rad))
		{
			nearer(base, me, o);
		}
	}
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		new s, kind, bool:ready;
		if (st_spawn_info(h, s, kind, ready, o) && kind == ST_SPAWN_BARRACKS && St_IsFoe(side, s))
		{
			nearer(base, me, o);
		}
	}
	new bool:hot = false;
	for (new z = 1; z <= st_zone_count() && !hot; z++)
	{
		new name[2], Float:rad, Float:high, zb, start;
		if (st_zone_info(z, name, charsmax(name), o, rad, high, zb, start) && float(floor_dist(me, o)) <= rad + 200.0)
		{
			hot = st_zone_owner(z) != side || st_zone_taker(z) != 0;
		}
	}
	new seat, veh = st_vehicle_seat(lead, seat), bool:room;
	if (veh)
	{
		new h = st_vehicle_of(veh), ent, type, vs, bool:up, crew, Float:hp, Float:most, taken = 0;
		if (h && st_vehicle_info(h, ent, type, vs, up, crew, hp, most) && up && type > 0 && type < sizeof g_seats)
		{
			for (new k = 1; k < g_seats[type]; k++)   // the wheel is his, or nobody's to give
			{
				taken += (crew >> k) & 1;
			}
			room = taken < g_seats[type] - 1;
		}
	}
	else
	{
		room = (pev(lead, pev_flags) & FL_ONGROUND) != 0;
	}
	new Float:since = get_gametime() - g_hot_at[lead];
	return St_PartyBack(true, g_hot_at[lead] <= 0.0 ? 999 : floatround(since, floatround_floor), foe, hot, base, room);
}

nearer(&best, const Float:a[3], const Float:b[3])
{
	new d = floatround(get_distance_f(a, b));
	if (best < 0 || d < best)
	{
		best = d;
	}
}

/// His bots' orders and places.
lead_on(lead)
{
	new side = g_side[lead], p = g_party[lead], seat, Float:now = get_gametime();
	new rides = st_vehicle_seat(lead, seat), Float:me[3], Float:o[3];
	pev(lead, pev_origin, me);
	if (rides != g_rides[lead])
	{
		g_rides[lead] = rides;
		g_calls[lead] = 0;
		g_call_at[lead] = now + 0.5;
	}
	if (rides && g_calls[lead] < 4 && now >= g_call_at[lead])
	{
		g_calls[lead]++;   // a few times: one that was called may not have come through
		g_call_at[lead] = now + 6.0;
		st_seat_call_party(lead, rides);
	}
	for (new b = 1; b <= g_maxplayers; b++)
	{
		if (g_party[b] != p || g_side[b] != side || !is_user_bot(b) || !is_user_alive(b))
		{
			continue;
		}
		new s, order, Float:pt[3], groups, who = st_unit_person(b);
		new bool:busy = st_seat_busy(b) != 0;
		new bool:unit = st_unit_info(b, s, order, pt, groups) != 0, bool:follows = order == ST_ORDER_FOLLOW && who == lead;
		if (busy && rides && !follows)
		{
			g_lent[b] = true;
		}
		if (!unit || (who && who != lead && !g_lent[b]))
		{
			continue;
		}
		if (g_ord[side][p] && !st_vehicle_seat(b, seat) && !(busy && rides))
		{
			continue;   // order_look has it
		}
		pev(b, pev_origin, o);
		if (!St_PartyFollows(st_vehicle_seat(b, seat) != 0, rides != 0, !follows && (busy || g_lent[b]), who == lead && !follows, floatround(get_distance_f(o, me))))
		{
			if (follows && rides)
			{
				st_unit_order(b, ST_ORDER_RELEASE, pt);   // he drives off without it: the commander has it meanwhile
				g_mine[b] = false;
			}
			continue;
		}
		if (!follows)
		{
			g_has[b] = false;
			if (st_unit_order_by(lead, b, ST_ORDER_FOLLOW, me, lead) != ST_ORDER_GIVEN)
			{
				continue;
			}
		}
		g_mine[b] = true;
		g_lent[b] = false;
		find_spot(b, lead);
		st_unit_spot(b, g_has[b], g_spot[b], g_foe[lead]);
	}
}

/* ---- the leader's order: attack, defend or go where he looks ------------------------------------------------------------------ */

/// The order is over: his bots on it go back to following him (lead_on, half a second later).
order_over(side, p)
{
	if (!g_ord[side][p])
	{
		return;
	}
	g_ord[side][p] = 0;
	new s, order, Float:pt[3], groups;
	for (new b = 1; b <= g_maxplayers; b++)
	{
		if (g_party[b] != p || g_side[b] != side || !g_ord_got[b])
		{
			continue;
		}
		g_ord_got[b] = 0;
		if (is_user_connected(b) && is_user_alive(b) && st_unit_person(b) == g_lead[side][p] && st_unit_info(b, s, order, pt, groups) && order != ST_ORDER_FOLLOW)
		{
			st_unit_order(b, ST_ORDER_RELEASE, pt);   // in his name it would stand before the following
		}
	}
}

/// A leader's order twice a second: a bot of his that has not got it gets it, one that has done it holds the place, and the order's end.
order_look(lead)
{
	new side = g_side[lead], p = g_party[lead], kind = g_ord[side][p], num = g_ord_n[side][p], Float:now = get_gametime();
	if (!kind)
	{
		return;
	}
	if (!get_pcvar_num(g_cv_order))
	{
		order_over(side, p);
		return;
	}
	new k = 0, on = 0, follow = 0, busy = 0;
	for (new b = 1; b <= g_maxplayers; b++)
	{
		if (g_party[b] != p || g_side[b] != side || !is_user_bot(b))
		{
			continue;
		}
		k++;
		if (!is_user_alive(b))
		{
			g_ord_got[b] = 0;
			continue;
		}
		new s, order, Float:pt[3], groups, seat, who = st_unit_person(b);
		if (st_vehicle_seat(b, seat) || st_seat_busy(b) || !st_unit_info(b, s, order, pt, groups) || (who && who != lead))
		{
			continue;   // in a vehicle, on its way to one, or somebody else's
		}
		if (g_ord_got[b] != num || St_PartyOrderLost(who, order != ST_ORDER_NONE))
		{
			if (order_give(lead, b, kind, k, g_ord_at[side][p], g_ord_ent[side][p]))
			{
				g_ord_got[b] = num;
				g_ord_done[b] = false;
				g_mine[b] = false;
				g_has[b] = false;
			}
			busy++;
			continue;
		}
		on++;
		if (order == ST_ORDER_FOLLOW)
		{
			follow++;   // he called it back himself (NEARBY AI, "Follow me")
			continue;
		}
		if (!g_ord_done[b] && (order == ST_ORDER_NONE || order == ST_ORDER_HOLD))
		{
			g_ord_done[b] = true;
			pev(b, pev_origin, pt);
			st_unit_order_by(lead, b, ST_ORDER_DEFEND, pt);   // holds there in his name, so that nobody sends it off meanwhile
		}
		if (!g_ord_done[b])
		{
			busy++;
		}
	}
	if (busy || !on)
	{
		g_ord_there[side][p] = now;
	}
	if (on && follow == on)
	{
		order_over(side, p);
		return;
	}
	// a squad of people alone: nobody is "there", so an attack or a move ends by its time
	new there = (on && !busy) ? floatround(now - g_ord_there[side][p], floatround_floor) : -1;
	if (St_PartyOrderOver(kind, floatround(now - g_ord_when[side][p], floatround_floor), there))
	{
		order_over(side, p);
	}
}

/// The order for one bot: the building itself, else a spot of its own near the place, so that they do not stand in one another.
bool:order_give(lead, b, kind, k, const Float:at[3], ent)
{
	if (kind == ST_PARTY_ATTACK && ent && pev_valid(ent) && st_unit_order_by(lead, b, ST_ORDER_ATTACK, at, ent) == ST_ORDER_GIVEN)
	{
		return true;
	}
	new Float:a[3], Float:to[3], Float:f, what = kind == ST_PARTY_ATTACK ? ST_ORDER_ATTACKMOVE : (kind == ST_PARTY_DEFEND ? ST_ORDER_DEFEND : ST_ORDER_MOVE);
	a = at;
	a[2] += 40.0;
	to = a;
	to[0] += floatcos(72.0 * float(k), degrees) * 120.0;
	to[1] += floatsin(72.0 * float(k), degrees) * 120.0;
	engfunc(EngFunc_TraceHull, a, to, IGNORE_MONSTERS, HULL_HEAD, 0, 0);
	get_tr2(0, TR_flFraction, f);
	if (f >= 1.0 && !get_tr2(0, TR_StartSolid) && st_unit_order_by(lead, b, what, to) == ST_ORDER_GIVEN)
	{
		return true;
	}
	return st_unit_order_by(lead, b, what, at) == ST_ORDER_GIVEN;
}

/// Where he looks, on the floor, and an enemy's building there (0 none). false: he looks at the sky or too far off.
bool:aimed(id, Float:at[3], &ent)
{
	new Float:from[3], Float:to[3], Float:view[3], Float:ofs[3], Float:n[3], Float:f, seat;
	pev(id, pev_origin, from);
	pev(id, pev_view_ofs, ofs);
	pev(id, pev_v_angle, view);
	angle_vector(view, ANGLEVECTOR_FORWARD, view);
	for (new k = 0; k < 3; k++)
	{
		from[k] += ofs[k];
		to[k] = from[k] + view[k] * 6000.0;
	}
	new skip = st_vehicle_seat(id, seat);
	engfunc(EngFunc_TraceLine, from, to, DONT_IGNORE_MONSTERS, skip ? skip : id, 0);
	get_tr2(0, TR_flFraction, f);
	get_tr2(0, TR_vecEndPos, at);
	get_tr2(0, TR_vecPlaneNormal, n);
	ent = get_tr2(0, TR_pHit);
	if (f >= 1.0 || engfunc(EngFunc_PointContents, at) == CONTENTS_SKY)
	{
		return false;
	}
	if (ent <= g_maxplayers || !pev_valid(ent) || !St_IsSide(pev(ent, pev_team)) || !St_IsFoe(g_side[id], pev(ent, pev_team)))
	{
		ent = 0;
	}
	if (n[2] < 0.7)   // a wall, a man or a vehicle: the floor before it
	{
		at[0] -= view[0] * 40.0;
		at[1] -= view[1] * 40.0;
	}
	from = at;
	from[2] += 8.0;
	to = from;
	to[2] -= 2000.0;
	engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
	get_tr2(0, TR_flFraction, f);
	if (f >= 1.0)
	{
		return false;
	}
	get_tr2(0, TR_vecEndPos, at);
	return true;
}

/// "attack", "defend", "go", "back" from a leader. false: line says why not.
bool:order_ask(id, kind, line[], len)
{
	new side = g_side[id], p = g_party[id], Float:at[3], ent;
	if (!active() || !get_pcvar_num(g_cv_order) || st_phase() != ST_PHASE_PLAY)
	{
		copy(line, len, "There is nobody to send now.");
		return false;
	}
	if (!p || g_lead[side][p] != id)
	{
		copy(line, len, "Only the leader sends a squad.");
		return false;
	}
	if (!kind)
	{
		if (!g_ord[side][p])
		{
			copy(line, len, "Your squad is with you already.");
			return false;
		}
		order_over(side, p);
		copy(line, len, "Your squad comes back to you.");
		return true;
	}
	if (!is_user_alive(id) || !aimed(id, at, ent))
	{
		copy(line, len, "Look at the place they are to go to.");
		return false;
	}
	order_over(side, p);
	g_ord[side][p] = kind;
	g_ord_at[side][p] = at;
	g_ord_ent[side][p] = kind == ST_PARTY_ATTACK ? ent : 0;
	g_ord_when[side][p] = get_gametime();
	g_ord_there[side][p] = get_gametime();
	g_ord_n[side][p] = ++g_serial;
	new Float:me[3], name[32];
	pev(id, pev_origin, me);
	new m = floatround(get_distance_f(me, at) / 39.37);
	static const does[][] = { "", "attacks", "defends a place", "goes to a place" };
	formatex(line, len, "Your squad %s, %d m from you.", does[kind], m);
	get_user_name(id, name, charsmax(name));
	static const tells[][] = { "", "Attack", "Defend", "Go to" };
	for (new i = 1; i <= g_maxplayers; i++)
	{
		if (i != id && g_party[i] == p && g_side[i] == side && is_person(i))
		{
			st_notify(i, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Your squad", "", "%s: %s the marked place.", name, tells[kind]);
		}
	}
	return true;
}

/// Each person's game: who else is of his squad, and the order's place. As it changes, and every few seconds.
public tell_squads()
{
	if (!g_have_core || !st_active())
	{
		return;
	}
	if (!g_msg)
	{
		g_msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
	}
	new Float:now = get_gametime(), info[4], out[40];
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_person(id))
		{
			g_sent[id][0] = 0;
			continue;
		}
		new p = active() ? g_party[id] : 0, side = g_side[id], n = 0;
		arrayset(out, 0, sizeof out);   // [0] the bytes in all, then the message
		out[1] = PA_OP;
		for (new i = 1; p && i <= g_maxplayers && n < ST_PARTY_MOST; i++)
		{
			if (i != id && g_party[i] == p && g_side[i] == side)
			{
				out[3 + n++] = i;
			}
		}
		out[2] = n;
		new at = 3 + n, kind = p ? g_ord[side][p] : 0;
		if (kind && !g_lead[side][p])
		{
			kind = 0;
		}
		out[at++] = p ? g_lead[side][p] : 0;
		out[at++] = kind;
		if (kind)
		{
			for (new k = 0; k < 3; k++)
			{
				new v = clamp(floatround(g_ord_at[side][p][k]), -32767, 32767);
				out[at++] = v & 0xFF;
				out[at++] = (v >> 8) & 0xFF;
			}
		}
		out[0] = at - 1;
		new bool:same = true;
		for (new k = 0; k < at && same; k++)
		{
			same = out[k] == g_sent[id][k];
		}
		if (same ? (!p || now - g_sent_at[id] < PA_MARK) : (!p && !g_sent[id][0]))
		{
			continue;
		}
		h9_uinfo_get(id, "_h9stn", info, charsmax(info));
		if (info[0] < '2' || info[0] > '9' || !g_msg)
		{
			continue;   // a game that does not draw it
		}
		engfunc(EngFunc_MessageBegin, same ? MSG_ONE_UNRELIABLE : MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
		for (new k = 1; k < at; k++)
		{
			write_byte(out[k]);
		}
		message_end();
		g_sent[id] = out;
		g_sent_at[id] = now;
	}
}

/// The NEARBY AI menu's last rows, for a leader: his squad's order where he looks.
public st_menu_ctx(id, ent, kind)
{
	if (kind != ST_CTX_NEARBY || !active() || !get_pcvar_num(g_cv_order) || !g_party[id] || g_lead[g_side[id]][g_party[id]] != id)
	{
		return;
	}
	st_menu_row(STM_ON | STM_GAP, "Squad: attack there", "where you look", "", "attack");
	st_menu_row(STM_ON, "Squad: defend there", "where you look", "", "defend");
	st_menu_row(STM_ON, "Squad: go there", "where you look", "", "go");
	if (g_ord[g_side[id]][g_party[id]])
	{
		st_menu_row(STM_ON, "Squad: back to me", "", "", "back");
	}
}

/// Degrees between where the leader looks and a place, 0 to 180.
off_view(Float:yaw, const Float:from[3], const Float:at[3])
{
	new Float:a = floatatan2(at[1] - from[1], at[0] - from[0], degrees) - yaw;
	while (a > 180.0)
	{
		a -= 360.0;
	}
	while (a < -180.0)
	{
		a += 360.0;
	}
	return floatround(floatabs(a));
}

/// How far the nearest place of another of the squad is from a place.
apart(b, const Float:at[3])
{
	new Float:best = 9999.0;
	for (new i = 1; i <= g_maxplayers; i++)
	{
		if (i != b && g_party[i] == g_party[b] && g_side[i] == g_side[b] && g_has[i])
		{
			best = floatmin(best, get_distance_f(g_spot[i], at));
		}
	}
	return floatround(best);
}

/// Units to a wall from a place at a man's middle, that way; -1: none within 100.
wall(const Float:at[3], Float:yaw)
{
	new Float:a[3], Float:b[3], Float:f;
	a[0] = at[0];
	a[1] = at[1];
	a[2] = at[2] + 40.0;
	b[0] = a[0] + floatcos(yaw, degrees) * 100.0;
	b[1] = a[1] + floatsin(yaw, degrees) * 100.0;
	b[2] = a[2];
	engfunc(EngFunc_TraceLine, a, b, IGNORE_MONSTERS, 0, 0);
	get_tr2(0, TR_flFraction, f);
	return f < 1.0 ? floatround(f * 100.0) : -1;
}

/// Whether a place lies in a doorway or a gap.
bool:narrow(const Float:at[3])
{
	for (new Float:yaw = 0.0; yaw < 180.0; yaw += 45.0)
	{
		if (St_PartyNarrow(wall(at, yaw), wall(at, yaw + 180.0)))
		{
			return true;
		}
	}
	return false;
}

/// The bot's place about its leader: the one it has while that is good, else the best of twenty-four round him. None: anywhere near him.
find_spot(b, lead)
{
	new Float:at[3], Float:view[3], Float:v[3], Float:o[3];
	pev(lead, pev_origin, at);
	pev(lead, pev_v_angle, view);
	pev(lead, pev_velocity, v);
	pev(b, pev_origin, o);
	at[0] += v[0] * 0.8;   // where he will be when they get there
	at[1] += v[1] * 0.8;
	if (g_has[b] && St_PartySpotKeep(floor_dist(g_spot[b], at), off_view(view[1], at, g_spot[b]), apart(b, g_spot[b]), false))
	{
		return;
	}
	g_has[b] = false;
	new best = -1, Float:mid[3], Float:pick[3], Float:to[3], Float:low[3], Float:n[3], Float:f;
	pev(lead, pev_origin, mid);
	for (new k = 0; k < 24; k++)
	{
		new Float:turn = view[1] + 30.0 * float(k % 12) + 15.0, Float:reach = k < 12 ? 190.0 : 320.0;
		to[0] = at[0] + floatcos(turn, degrees) * reach;
		to[1] = at[1] + floatsin(turn, degrees) * reach;
		to[2] = mid[2] + 20.0;
		new walk = floor_dist(to, o);
		if ((best >= 0 && walk >= best) || St_PartySpotCost(floor_dist(to, at), off_view(view[1], at, to), apart(b, to), walk, false) < 0)
		{
			continue;
		}
		// open from the leader to there, and a floor to stand on
		engfunc(EngFunc_TraceHull, mid, to, IGNORE_MONSTERS, HULL_HEAD, lead, 0);
		get_tr2(0, TR_flFraction, f);
		if (f < 1.0 || get_tr2(0, TR_StartSolid))
		{
			continue;
		}
		low[0] = to[0];
		low[1] = to[1];
		low[2] = to[2] - 170.0;
		engfunc(EngFunc_TraceHull, to, low, IGNORE_MONSTERS, HULL_HEAD, lead, 0);
		get_tr2(0, TR_flFraction, f);
		get_tr2(0, TR_vecPlaneNormal, n);
		if (f >= 1.0 || n[2] < 0.7)
		{
			continue;
		}
		get_tr2(0, TR_vecEndPos, low);
		low[2] -= 18.0;
		new cost = St_PartySpotCost(floor_dist(low, at), off_view(view[1], at, low), apart(b, low), walk, narrow(low));
		if (cost >= 0 && (best < 0 || cost < best))
		{
			best = cost;
			pick = low;
		}
	}
	if (best >= 0)
	{
		g_spot[b] = pick;
		g_has[b] = true;
	}
}

/// Units between two places across the floor.
floor_dist(const Float:a[3], const Float:b[3])
{
	return floatround(floatsqroot((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1])));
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
	g_mine[id] = false;
	g_foe[id] = 0;
	g_rides[id] = 0;
	g_lead_dead[id] = false;
	put_out(id);
	g_out[id] = false;
	g_told[id] = false;
	g_dead[id] = false;
	g_live_at[id] = 0.0;
	g_sent[id][0] = 0;
	g_hot_at[id] = 0.0;
	g_hp[id] = 0.0;
	g_bar[id] = 0.0;
	g_back_bot[id] = 0;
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
	static const orders[][] = { "back", "attack", "defend", "go" };
	for (new k = 0; k < sizeof orders; k++)
	{
		if (equali(what, orders[k]))
		{
			return order_ask(id, k, line, len);
		}
	}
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
		copy(line, len, "Say .party leave, join <number>, lead, attack, defend, go or back.");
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
	if (tab == -1 && g_have_core && st_active())
	{
		answer(id, action, 0);   // a row of the NEARBY AI menu
		st_menu_close(id);
		return;
	}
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

public nat_party_back(plugin, params)
{
	new id = get_param(1), lead = 0, why = ST_PBK_NONE;
	if (id > 0 && id < PA_SLOTS && g_have_core && is_user_connected(id))
	{
		why = back_why(id, lead);
	}
	set_param_byref(2, lead);
	return why;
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
