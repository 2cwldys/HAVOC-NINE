/*
 * st_callouts.sma -- STRATEGY: the side's voice on the radio (cvar st_callouts, default 1; live). docs\STRATEGY.txt 15.12.
 *
 * It watches the match by the other plugins' natives, once a second, and tells the persons of a side the few things that matter: a zone
 * taken or lost, the base under attack or nearly gone, the tickets low, an enemy's armour near him that the side sees, victory and defeat.
 * Any plugin can say one too: st_callout (include\st_callouts.inc). Each person has one radio: one line at a time, the most important
 * that waits next, and none twice within its gap.
 * The message is H9StNote op 19, four bytes; his game has the lines (cl_h9_st_callouts). Bots and older games are told nothing.
 * ASCII only, explicit braces, no warnings. GPLv3.
 */

#include <amxmodx>
#include <fakemeta>
#include <st_api>
#include <h9_uinfo>
#include <st_callouts>

#define PLUGIN  "ST Callouts"
#define VERSION "0.1"
#define AUTHOR  "HAVOC 9"

#define CO_SND_TICK  "h9/strategy/ticket_tick"   // tools\strategy\match_sounds.py
#define CO_SLOTS     129            // player ids 1..128
#define CO_SIDES     5
#define CO_ARMOUR    2200.0         // how near an enemy's armour is told
#define CO_BASE      2000.0         // a building this near the base's middle is the base (or its build radius, when that is more)

new g_cv_on, g_cv_tick;
new g_msg;
new g_maxplayers;
new bool:g_live;                                    // this map is Strategy's
new Float:g_until[CO_SLOTS][ST_CO_EVENTS + 1];      // an event waits for its turn until then; 0 none
new Float:g_said[CO_SLOTS][ST_CO_EVENTS + 1];       // when he last heard it; 0 never
new g_letter[CO_SLOTS][ST_CO_EVENTS + 1];
new Float:g_free[CO_SLOTS];                         // his radio is free from then
new g_owner[ST_MAX_ZONES + 1];                      // who held each zone a second ago; -1 not known
new bool:g_low[CO_SIDES];
new g_edge[CO_SIDES];
new g_had[CO_SIDES];                                // its tickets a second ago
new g_most[CO_SIDES];                               // respawn tickets: the most the side had

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_callouts");
	register_native("st_callout", "nat_callout");
}

public native_filter(const name[], index, trap)
{
	return equal(name, "st_", 3) ? PLUGIN_HANDLED : PLUGIN_CONTINUE;   // unbound: they answer 0
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on = register_cvar("st_callouts", "1");   // 1: the side's voice tells its persons what matters (cl_h9_st_callouts plays it)
	g_cv_tick = register_cvar("st_ticket_tick", "1");   // 1: each ticket lost while the side has few left is heard by its persons
	new map[32];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6))
	{
		return;
	}
	g_live = true;
	g_maxplayers = min(get_maxplayers(), CO_SLOTS - 1);
	g_msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
	afresh();
	set_task(1.0, "watch", _, _, _, "b");
	set_task(0.3, "speak", _, _, _, "b");
}

public client_putinserver(id)
{
	quiet(id);
}

public client_disconnected(id)
{
	quiet(id);
}

/// Nothing waits for him and nothing was said.
quiet(id)
{
	if (id < 1 || id >= CO_SLOTS)
	{
		return;
	}
	for (new e = 0; e <= ST_CO_EVENTS; e++)
	{
		g_until[id][e] = 0.0;
		g_said[id][e] = 0.0;
	}
	g_free[id] = 0.0;
}

afresh()
{
	for (new z = 0; z <= ST_MAX_ZONES; z++)
	{
		g_owner[z] = -1;
	}
	for (new s = 0; s < CO_SIDES; s++)
	{
		g_low[s] = false;
		g_edge[s] = 0;
		g_had[s] = 0;
		g_most[s] = 0;
	}
	for (new id = 1; id < CO_SLOTS; id++)
	{
		quiet(id);
	}
}

public st_phase_changed(old, now)
{
	if (now == ST_PHASE_VOTE || now == ST_PHASE_COUNTDOWN || now == ST_PHASE_LOBBY)
	{
		afresh();
	}
}

public st_match_won(winner, reasons)
{
	if (winner < 1 || winner >= CO_SIDES)
	{
		return;
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		new side = is_user_connected(id) ? st_side(id) : 0;
		if (side)
		{
			offer(id, side == winner ? ST_CO_VICTORY : ST_CO_DEFEAT, 0);
		}
	}
}

/* ---- saying ----------------------------------------------------------------------------------------------------------------- */

public nat_callout(plugin, params)
{
	return tell(get_param(1), get_param(2), params >= 3 ? get_param(3) : 0);
}

tell(to, event, letter)
{
	if (!g_live || event < 1 || event > ST_CO_EVENTS)
	{
		return 0;
	}
	if (to >= 1 && to <= g_maxplayers)
	{
		return offer(to, event, letter) ? 1 : 0;
	}
	new n = 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_user_connected(id) && (to == ST_TO_ALL || to == ST_TO_SIDE(st_side(id))) && offer(id, event, letter))
		{
			n++;
		}
	}
	return n;
}

/// The event waits for his radio, unless he heard it not long ago.
bool:offer(id, event, letter)
{
	if (!get_pcvar_num(g_cv_on) || !is_user_connected(id) || is_user_bot(id) || st_side(id) < 1)
	{
		return false;
	}
	new Float:now = get_gametime();
	if (g_said[id][event] > 0.0 && now < g_said[id][event] + St_CoGap(event))
	{
		return false;
	}
	static info[8];
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	if (!info[0])
	{
		return false;   // a game that does not know the message
	}
	g_until[id][event] = now + St_CoKeep(event);
	g_letter[id][event] = (letter >= 'A' && letter <= 'Z') ? letter - 'A' + 1 : 0;
	return true;
}

public speak()
{
	new Float:now = get_gametime();
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (now < g_free[id] || !is_user_connected(id))
		{
			continue;
		}
		for (new e = 1; e <= ST_CO_EVENTS; e++)
		{
			if (g_until[id][e] < now)   // 0 none, or no news any more
			{
				continue;
			}
			g_until[id][e] = 0.0;
			new side = st_side(id);
			if (side < 1)
			{
				continue;
			}
			g_said[id][e] = now;
			g_free[id] = now + St_CoLength(e) / 10.0;
			engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
			write_byte(ST_CO_OP);
			write_byte(St_CoVoice(side));
			write_byte(e);
			write_byte(g_letter[id][e]);
			message_end();
			break;
		}
	}
}

/* ---- watching --------------------------------------------------------------------------------------------------------------- */

public watch()
{
	if (!get_pcvar_num(g_cv_on) || st_phase() != ST_PHASE_PLAY)
	{
		return;
	}
	watch_zones();
	watch_bases();
	watch_tickets();
	watch_armour();
}

watch_zones()
{
	new n = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= n; z++)
	{
		new owner = st_zone_owner(z), old = g_owner[z];
		g_owner[z] = owner;
		if (owner == old || old < 0)
		{
			continue;
		}
		new name[32], Float:at[3], Float:radius, Float:height, base, start;
		new letter = st_zone_info(z, name, charsmax(name), at, radius, height, base, start);
		if (old > 0)
		{
			tell(ST_TO_SIDE(old), ST_CO_LOST, letter);
		}
		if (owner > 0)
		{
			tell(ST_TO_SIDE(owner), ST_CO_TAKEN, letter);
		}
	}
}

/// A building of the base hurt within the last second and a half (st_build marks the hit in pev_fuser2).
watch_bases()
{
	new Float:now = get_gametime(), Float:base[CO_SIDES][3], Float:reach[CO_SIDES], bool:hit[CO_SIDES];
	for (new s = 1; s < CO_SIDES; s++)
	{
		new Float:at[3], Float:yaw, Float:barracks[4], Float:radius;
		if (st_base_info(s, at, yaw, barracks, radius))
		{
			base[s] = at;
			reach[s] = floatmax(radius, CO_BASE);
		}
	}
	new most = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new b = 1; b <= most; b++)
	{
		new side, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, side, ent, kind, alive, ready) || !alive || side < 1 || side >= CO_SIDES || hit[side] || reach[side] <= 0.0
			|| ent <= 0 || !pev_valid(ent))
		{
			continue;
		}
		new Float:last, Float:at[3];
		pev(ent, pev_fuser2, last);
		if (last <= 0.0 || last > now || now - last > 1.5)
		{
			continue;
		}
		middle(ent, at);
		hit[side] = get_distance_f(at, base[side]) <= reach[side];
	}
	for (new s = 1; s < CO_SIDES; s++)
	{
		if (hit[s])
		{
			tell(ST_TO_SIDE(s), ST_CO_BASE, 0);
		}
	}
}

/// A brush building's origin may be 0 0 0: the middle of its box is where it stands.
middle(ent, Float:at[3])
{
	new Float:a[3], Float:b[3];
	pev(ent, pev_absmin, a);
	pev(ent, pev_absmax, b);
	for (new i = 0; i < 3; i++)
	{
		at[i] = (a[i] + b[i]) / 2.0;
	}
}

/// A ticket lost while few are left, to the persons of the side.
tick(side)
{
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_user_connected(id) && !is_user_bot(id) && st_side(id) == side)
		{
			client_cmd(id, "spk %s", CO_SND_TICK);
		}
	}
}

watch_tickets()
{
	for (new s = 1; s < CO_SIDES; s++)
	{
		new now = 0, start = 0;
#if defined ST_RULES_SCORE
		if (st_win_rules() == ST_RULES_SCORE)   // match tickets (STRATEGY.txt 13.0)
		{
			now = st_score(s, start);
			new edge = st_base_edge(s);
			if (edge > g_edge[s])
			{
				tell(ST_TO_SIDE(s), ST_CO_EDGE, 0);
			}
			g_edge[s] = edge;
		}
		else
#endif
		if (st_respawn_mode() == ST_RESPAWN_TICKETS)
		{
			now = st_tickets_get(s);
			g_most[s] = max(g_most[s], now);
			start = g_most[s];
		}
		if (now < g_had[s] && now > 0 && St_CoLow(now, start) && get_pcvar_num(g_cv_tick))
		{
			tick(s);
		}
		g_had[s] = now;
		if (g_low[s] || !St_CoLow(now, start))
		{
			continue;
		}
		g_low[s] = true;
		tell(ST_TO_SIDE(s), ST_CO_LOW, 0);
		for (new foe = 1; foe < CO_SIDES; foe++)
		{
			if (foe != s)
			{
				tell(ST_TO_SIDE(foe), ST_CO_FOELOW, 0);
			}
		}
	}
}

/// Armour with somebody in it, near him, that his side has in sight: what his radar shows, nothing more.
watch_armour()
{
	new most = min(st_vehicle_max(), ST_VEH_MAX);
	for (new h = 1; h <= most; h++)
	{
		new ent, type, side, bool:alive, crew, Float:hp, Float:whole;
		if (!st_vehicle_info(h, ent, type, side, alive, crew, hp, whole) || !alive || !crew || side < 1 || ent <= 0 || !pev_valid(ent)
			|| (type != ST_VEH_TANK && type != ST_VEH_APC && type != ST_VEH_WALKER))
		{
			continue;
		}
		new Float:at[3], Float:me[3], seen[CO_SIDES];   // seen: 0 not asked, 1 no, 2 yes
		pev(ent, pev_origin, at);
		for (new id = 1; id <= g_maxplayers; id++)
		{
			if (!is_user_alive(id) || is_user_bot(id))
			{
				continue;
			}
			new mine = st_side(id);
			if (mine < 1 || mine >= CO_SIDES || mine == side)
			{
				continue;
			}
			pev(id, pev_origin, me);
			if (get_distance_f(me, at) > CO_ARMOUR)
			{
				continue;
			}
			if (!seen[mine])
			{
				seen[mine] = st_side_sees_vehicle(mine, h) ? 2 : 1;
			}
			if (seen[mine] == 2)
			{
				offer(id, ST_CO_ARMOUR, 0);
			}
		}
	}
}
