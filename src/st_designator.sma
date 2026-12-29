/*
 * st_designator.sma -- STRATEGY: the TARGET DESIGNATOR, the gadget of the Marksman's and the Recon's kit (docs\STRATEGY.txt 10.3, 14.15), and the
 * bot at the artillery's gun, which shells what is marked. On ts_strategy and st_loadout (include\st_api.inc).
 *
 *   A PERSON holds attack2 on a point for ST_DES_HOLD tenths of a second (st_designator_key 0: only the command st_designate, for a key of his own).
 *   Not while he aims a gun with it (mp.dll st_aim, docs\STRATEGY.txt 10.2f): then st_designate, or from the hip, or through a scope.
 *   A BOT marks what it has in sight and in front of it for as long: an enemy building, a vehicle that stands, three men or more together; only
 *   while a manned artillery piece of its side reaches the place and nobody of its side is within ST_DES_FRIENDS units of it.
 *
 * THE MARK is one of the side's marks (st_mark_set, ST_MARK_ORDER: it orders no unit): a dot for the side on the world and the radar, and what its
 * artillery may fire at (8.4). One a player, ST_DES_LIFE seconds. It never takes the place of another mark. A bot's goes earlier: when what it marked
 * is destroyed or moved away, or when somebody of its side comes near.
 *
 * THE BOT AT THE GUN. A bot in the artillery's gunner seat has no aim of its own on ground it cannot see: once a second it is given the best mark in
 * the piece's range with nobody of its side near it (St_DesGun), or none, and the piece deploys when it stands and has one. The bot DLL (rcbot-patch
 * CHANGE 40) fires only while a mark is chosen.
 *
 * A bot never knows more than it could see: a line from its eye, in its field of view, through the haze (h9_ai_sight).
 *
 * ONLY IN STRATEGY: off an h9_st_ map there is no task. ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <st_api>
#include <h9_ai_sight>
#include <st_designator>
#include <st_side>

#define PLUGIN  "ST Designator"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define DS_TICK      0.2
#define DS_AIMING    4         // in a living player's iuser3: he aims a gun (reTS common/h9_aim.h IU3_ON)
#define DS_IDS       129       // players 1 to 128: the loops go to the server's maxplayers, not to 32
#define DS_UNITS     128
#define DS_FACING    0.7         // the cosine: what a bot marks is within 45 degrees of its look
#define DS_PILOT_DRIVE 1         // vuser4[0]: the AI pilot is on its way (reTS PILOT_DRIVE)
#define DS_STANDS    24.0        // a vehicle that moved less in a second stands

new bool:g_on;
new bool:g_have = true;
new g_maxplayers;
new g_cv_on, g_cv_bots, g_cv_key, g_cv_log, g_cv_min, g_cv_max;

// by player
new g_slot[DS_IDS];              // the slot of his mark + 1, 0 none
new g_side[DS_IDS];              // and its side
new g_thing[DS_IDS];             // what a bot marked, 0 a person's
new Float:g_at[DS_IDS][3];
new Float:g_since[DS_IDS];
new Float:g_hold[DS_IDS];        // the point is held since, 0 not
new g_want[DS_IDS];              // what a bot holds it on
new g_kind[DS_IDS];              // and what that is, ST_DES_*
new bool:g_done[DS_IDS];         // this press has put its mark down
new g_gun[DS_IDS];               // the slot + 1 the bot at a gun was given

new Float:g_was[ST_VEH_MAX + 1][3];
new g_was_ent[ST_VEH_MAX + 1];
new bool:g_stands[ST_VEH_MAX + 1];
new Float:g_next_look, bool:g_moving;   // the marks change by this plugin's own hand

// the map's numbers
new g_n_people, g_n_kind[4], g_n_drop[4], g_n_given, g_n_deploy;
new Float:g_log_at;

public plugin_natives()
{
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (equal(name, "st_", 3))
	{
		if (trap)
		{
			g_have = false;
		}
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_maxplayers = get_maxplayers();
	g_cv_on   = register_cvar("st_designator",      "0");   // 1: the Marksman's and Recon's target designator works; 0: off
	g_cv_bots = register_cvar("st_designator_bots", "1");   // 1: bots with it mark targets for the artillery, and bots at its gun choose a mark
	g_cv_key  = register_cvar("st_designator_key",  "1");   // 1: attack2 held for a second marks; 0: only the command st_designate
	g_cv_log  = register_cvar("st_designator_log",  "0");   // 1: a line in the log for every mark a bot puts down
	register_clcmd("st_designate", "cmd_mark", 0, "- STRATEGY: marks the point you look at for your side's artillery (the target designator)");
	register_concmd("amx_st_designator", "cmd_status", ADMIN_KICK, "- STRATEGY: the designator marks that stand, and the map's numbers");
	new map[32];
	get_mapname(map, charsmax(map));
	g_on = equali(map, "h9_st_", 6) != 0;
	if (g_on)
	{
		set_task(DS_TICK, "tick", _, _, _, "b");
	}
}

public plugin_cfg()
{
	g_cv_min = get_cvar_pointer("st_arty_min");
	g_cv_max = get_cvar_pointer("st_arty_max");
}

bool:active()
{
	return g_on && g_have && get_pcvar_num(g_cv_on) > 0 && st_active() && st_phase() == ST_PHASE_PLAY && g_have;
}

arty_min()
{
	return g_cv_min ? get_pcvar_num(g_cv_min) : 2000;
}

arty_max()
{
	return g_cv_max ? get_pcvar_num(g_cv_max) : 10000;
}

/// Whether he carries the designator and can use it now.
bool:has_it(id)
{
	new amount;
	return is_user_alive(id) && St_IsSide(st_side(id)) && !st_vehicle_seat(id) && st_kit_gadget(id, amount) == ST_GADGET_DESIGNATOR;
}

Float:flat(const Float:a[3], const Float:b[3])
{
	return floatsqroot((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]));
}

eye_of(id, Float:eye[3])
{
	new Float:ofs[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	eye[0] += ofs[0];
	eye[1] += ofs[1];
	eye[2] += ofs[2];
}

/* ---- what is where ------------------------------------------------------------------------------------------------ */

/// Whether anybody or anything of a side stands near a place: its players, soldiers, vehicles, buildings.
bool:friends_near(side, const Float:at[3])
{
	new Float:o[3], Float:reach = float(ST_DES_FRIENDS);
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_connected(p) && is_user_alive(p) && st_side(p) == side)
		{
			pev(p, pev_origin, o);
			if (get_distance_f(o, at) < reach)
			{
				return true;
			}
		}
	}
	new list[DS_UNITS], n = st_units_list(side, list, sizeof list, ST_UNIT_SOLDIER);
	for (new i = 0; i < n; i++)
	{
		if (pev_valid(list[i]))
		{
			pev(list[i], pev_origin, o);
			if (get_distance_f(o, at) < reach)
			{
				return true;
			}
		}
	}
	n = st_vehicle_list(side, list, sizeof list);
	for (new i = 0; i < n; i++)
	{
		if (pev_valid(list[i]))
		{
			pev(list[i], pev_origin, o);
			if (get_distance_f(o, at) < reach)
			{
				return true;
			}
		}
	}
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && alive && bs == side && pev_valid(ent))
		{
			pev(ent, pev_origin, o);
			if (get_distance_f(o, at) < reach)
			{
				return true;
			}
		}
	}
	return false;
}

/// Whether a manned artillery piece of the side reaches a place.
bool:gun_reaches(side, const Float:at[3])
{
	for (new h = 1; h <= ST_VEH_MAX; h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:most, Float:o[3];
		if (!st_vehicle_info(h, ent, type, vs, alive, crew, hp, most) || !alive || type != ST_VEH_ARTY || vs != side || !(crew & 3))
		{
			continue;
		}
		pev(ent, pev_origin, o);
		new d = floatround(flat(o, at));
		if (d >= arty_min() && d <= arty_max())
		{
			return true;
		}
	}
	return false;
}

/// Whether a bot has a thing in sight and in front of it: at its middle, a line from its eye that ends on it. dist: how far.
bool:in_sight(id, ent, const Float:mid[3], &dist)
{
	new Float:eye[3], Float:look[3], Float:way[3];
	eye_of(id, eye);
	new Float:d = get_distance_f(eye, mid);
	dist = floatround(d);
	if (d < 1.0 || !St_DesReach(dist, floatround(H9_SightOf()), ST_DES_BOT_FAR))
	{
		return false;
	}
	pev(id, pev_v_angle, look);
	angle_vector(look, ANGLEVECTOR_FORWARD, look);
	way[0] = (mid[0] - eye[0]) / d;
	way[1] = (mid[1] - eye[1]) / d;
	way[2] = (mid[2] - eye[2]) / d;
	if (look[0] * way[0] + look[1] * way[1] + look[2] * way[2] < DS_FACING)
	{
		return false;
	}
	new Float:frac, Float:end[3];
	engfunc(EngFunc_TraceLine, eye, mid, DONT_IGNORE_MONSTERS, id, 0);
	get_tr2(0, TR_flFraction, frac);
	get_tr2(0, TR_vecEndPos, end);
	return frac >= 1.0 || get_tr2(0, TR_pHit) == ent || get_distance_f(end, mid) < 48.0;
}

/// The middle of a thing's box, and its foot.
middle(ent, Float:mid[3], Float:foot[3])
{
	new Float:lo[3], Float:hi[3];
	pev(ent, pev_absmin, lo);
	pev(ent, pev_absmax, hi);
	for (new k = 0; k < 3; k++)
	{
		mid[k] = (lo[k] + hi[k]) * 0.5;
	}
	foot[0] = mid[0];
	foot[1] = mid[1];
	foot[2] = lo[2] + 8.0;
}

/// Whether a thing a bot marked is still there, and where.
bool:still_there(ent, side, Float:foot[3])
{
	if (!pev_valid(ent) || pev(ent, pev_deadflag) != DEAD_NO)
	{
		return false;
	}
	new Float:hp, Float:mid[3];
	pev(ent, pev_health, hp);
	if (ent <= g_maxplayers)
	{
		if (!is_user_alive(ent) || !St_IsFoe(side, st_side(ent)))
		{
			return false;
		}
	}
	else if (st_vehicle_of(ent))
	{
		new e, type, vs, bool:alive, crew, Float:most;
		if (!st_vehicle_info(st_vehicle_of(ent), e, type, vs, alive, crew, hp, most) || !alive || !St_IsFoe(side, vs))
		{
			return false;
		}
	}
	else if (hp <= 0.0 || !St_IsFoe(side, pev(ent, pev_team)))
	{
		return false;
	}
	middle(ent, mid, foot);
	return true;
}

/* ---- the marks ---------------------------------------------------------------------------------------------------- */

/// Whether his mark still stands as he put it down (the commander may have taken it away).
bool:stands(id)
{
	if (!g_slot[id])
	{
		return false;
	}
	new Float:o[3];
	if (st_mark_info(g_side[id], g_slot[id] - 1, o) == ST_MARK_ORDER && get_distance_f(o, g_at[id]) < 1.0)
	{
		return true;
	}
	g_slot[id] = 0;
	return false;
}

drop(id, why)
{
	if (stands(id))
	{
		g_moving = true;
		st_mark_clear(g_side[id], g_slot[id] - 1);
		g_moving = false;
		g_n_drop[why]++;
	}
	g_slot[id] = 0;
	g_thing[id] = 0;
}

/// Puts his mark down (his old one goes): false when the side has no room for one more.
bool:put(id, const Float:at[3], thing)
{
	new side = st_side(id), slot = stands(id) && g_side[id] == side ? g_slot[id] - 1 : -1, Float:o[3];
	if (slot < 0)
	{
		drop(id, ST_DD_STAYS);
	}
	for (new s = ST_MARK_SLOTS - 1; s >= ST_DES_SLOT_LOW && slot < 0; s--)
	{
		if (!st_mark_info(side, s, o))
		{
			slot = s;
		}
	}
	if (slot < 0)
	{
		return false;
	}
	g_moving = true;
	slot = st_mark_set(side, ST_MARK_ORDER, at, slot, id);
	g_moving = false;
	if (slot < 0)
	{
		g_slot[id] = 0;
		return false;
	}
	st_mark_info(side, slot, g_at[id]);
	g_slot[id] = slot + 1;
	g_side[id] = side;
	g_thing[id] = thing;
	g_since[id] = get_gametime();
	return true;
}

/// The core: a mark went. Another's hand took a designator's away: its player has none now.
public st_mark_removed(side, slot)
{
	if (g_moving)
	{
		return;
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_slot[id] == slot + 1 && g_side[id] == side)
		{
			g_slot[id] = 0;
			g_thing[id] = 0;
		}
	}
}

/// A person marks the point he looks at. True when a mark stands there now.
bool:person_marks(id)
{
	new Float:eye[3], Float:to[3], Float:frac;
	eye_of(id, eye);
	pev(id, pev_v_angle, to);
	angle_vector(to, ANGLEVECTOR_FORWARD, to);
	to[0] = eye[0] + to[0] * float(ST_DES_FAR);
	to[1] = eye[1] + to[1] * float(ST_DES_FAR);
	to[2] = eye[2] + to[2] * float(ST_DES_FAR);
	engfunc(EngFunc_TraceLine, eye, to, DONT_IGNORE_MONSTERS, id, 0);
	get_tr2(0, TR_flFraction, frac);
	get_tr2(0, TR_vecEndPos, to);
	if (frac >= 1.0 || engfunc(EngFunc_PointContents, to) == CONTENTS_SKY)
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No mark", "", "Nothing to mark there");
		return false;
	}
	if (!put(id, to, 0))
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No mark", "", "Your side has no room for one more mark");
		return false;
	}
	g_n_people++;
	st_notify(id, ST_NK_ATTACK, ST_NL_INFO | ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Target marked", "", "Target marked for %d seconds", ST_DES_LIFE);
	return true;
}

public cmd_mark(id)
{
	if (active() && has_it(id))
	{
		person_marks(id);
	}
	return PLUGIN_HANDLED;
}

/* ---- the bots ----------------------------------------------------------------------------------------------------- */

bots_marks(side)
{
	new n = 0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		n += g_slot[p] && g_side[p] == side && is_user_bot(p) ? 1 : 0;
	}
	return n;
}

/// Whether a bot's mark of the side stands near a place already.
bool:marked(side, const Float:at[3])
{
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (g_slot[p] && g_side[p] == side && get_distance_f(g_at[p], at) < float(ST_DES_FRIENDS))
		{
			return true;
		}
	}
	return false;
}

/// One thing a bot might mark: better than the best so far? The dear looks last.
weigh(id, side, ent, kind, men, &best, &bests, &bestk)
{
	new Float:mid[3], Float:foot[3], dist;
	middle(ent, mid, foot);
	if (!in_sight(id, ent, mid, dist))
	{
		return;
	}
	new s = St_DesWorth(kind, men, dist, true, false);
	if (s < 0 || (best && s <= bests) || marked(side, foot) || !gun_reaches(side, foot) || friends_near(side, foot))
	{
		return;
	}
	best = ent;
	bests = s;
	bestk = kind;
}

/// Living enemies round one of them that the bot sees too.
men_round(id, side, const Float:at[3])
{
	new n = 0, list[DS_UNITS], Float:mid[3], Float:foot[3], dist;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_connected(p) && is_user_alive(p) && St_IsFoe(side, st_side(p)) && !st_vehicle_seat(p))
		{
			middle(p, mid, foot);
			n += get_distance_f(mid, at) <= float(ST_DES_MEN_NEAR) && in_sight(id, p, mid, dist) ? 1 : 0;
		}
	}
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		new most = st_units_list(foe, list, sizeof list, ST_UNIT_SOLDIER);
		for (new i = 0; i < most; i++)
		{
			if (pev_valid(list[i]))
			{
				middle(list[i], mid, foot);
				n += get_distance_f(mid, at) <= float(ST_DES_MEN_NEAR) && in_sight(id, list[i], mid, dist) ? 1 : 0;
			}
		}
	}
	return n;
}

/// What a bot would mark now, 0 nothing.
bot_looks(id, side, &kind)
{
	new best = 0, bests = 0, list[DS_UNITS], Float:mid[3], Float:foot[3], dist;
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, k, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, k, alive, ready) && alive && St_IsFoe(side, bs) && pev_valid(ent))
		{
			weigh(id, side, ent, ST_DES_BUILDING, 0, best, bests, kind);
		}
	}
	for (new h = 1; h <= ST_VEH_MAX; h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:most;
		if (g_stands[h] && st_vehicle_info(h, ent, type, vs, alive, crew, hp, most) && alive && St_IsFoe(side, vs))
		{
			weigh(id, side, ent, ST_DES_VEHICLE, 0, best, bests, kind);
		}
	}
	new bool:group = false;
	for (new foe = St_NextFoe(side, 0); foe && !group; foe = St_NextFoe(side, foe))
	{
		new n = st_units_list(foe, list, sizeof list);
		for (new i = 0; i < n; i++)
		{
			if (!pev_valid(list[i]) || (list[i] <= g_maxplayers && st_vehicle_seat(list[i])))
			{
				continue;
			}
			middle(list[i], mid, foot);
			if (in_sight(id, list[i], mid, dist))
			{
				new men = men_round(id, side, mid);
				if (men >= ST_DES_MEN)
				{
					weigh(id, side, list[i], ST_DES_GROUP, men, best, bests, kind);
					group = true;
					break;   // one group is enough for one look
				}
			}
		}
	}
	return best;
}

/// Five times a second for a bot with the designator: it holds its point; once a second it looks for one.
bot_think(id, Float:now)
{
	new side = st_side(id), kind;
	if (g_slot[id])
	{
		return;   // its mark stands
	}
	if (!g_want[id])
	{
		if (bots_marks(side) >= ST_DES_BOTS_MOST)
		{
			return;
		}
		g_want[id] = bot_looks(id, side, kind);
		g_hold[id] = g_want[id] ? now : 0.0;
		g_kind[id] = kind;
		return;
	}
	new Float:mid[3], Float:foot[3], dist, thing = g_want[id];
	if (!still_there(thing, side, foot))
	{
		g_want[id] = 0;
		return;
	}
	middle(thing, mid, foot);
	if (!in_sight(id, thing, mid, dist))
	{
		g_want[id] = 0;
		return;
	}
	if (floatround((now - g_hold[id]) * 10.0) < ST_DES_HOLD)
	{
		return;
	}
	g_want[id] = 0;
	if (bots_marks(side) >= ST_DES_BOTS_MOST || marked(side, foot) || friends_near(side, foot) || !put(id, foot, thing))
	{
		return;
	}
	g_n_kind[g_kind[id]]++;
	if (get_pcvar_num(g_cv_log))
	{
		log_amx("[ST DESIGNATOR] bot %d of side %d marks %s at %.0f %.0f, %d units off.", id, side,
			g_kind[id] == ST_DES_BUILDING ? "a building" : (g_kind[id] == ST_DES_VEHICLE ? "a vehicle" : "men"), foot[0], foot[1], dist);
	}
}

/// Once a second for the bot at an artillery piece's gun: the mark it shells, and the piece's legs.
gun_think(id, veh, bool:gunner)
{
	new side = st_side(id), best = -1, bests = 0, Float:o[3], Float:at[3], deploy;
	pev(veh, pev_origin, o);
	for (new s = 0; s < ST_MARK_SLOTS; s++)
	{
		new kind = st_mark_info(side, s, at);
		if (kind != ST_MARK_ORDER && kind != ST_MARK_ATTACK)
		{
			continue;
		}
		new d = floatround(flat(o, at));
		new w = St_DesGun(kind == ST_MARK_ORDER, d, arty_min(), arty_max(), d <= arty_max() && friends_near(side, at), g_gun[id] == s + 1);
		if (w > bests)
		{
			bests = w;
			best = s;
		}
	}
	if (!st_vehicle_state(veh, deploy))
	{
		return;
	}
	if (best >= 0 && !deploy && piece_stands(veh))
	{
		g_n_deploy += st_vehicle_act(id, "deploy", "1");
	}
	if (!gunner)
	{
		return;
	}
	// told anew each time: reTS lets go of a mark that went, and the shooter's own aim must never be shelled
	new arg[4];
	if (best >= 0)
	{
		num_to_str(best, arg, charsmax(arg));
	}
	else
	{
		copy(arg, charsmax(arg), "aim");
	}
	st_vehicle_act(id, "target", arg);
	if (best >= 0 && g_gun[id] != best + 1)
	{
		g_n_given++;
	}
	g_gun[id] = best + 1;
}

/// Whether a piece stands: it is not on its way.
bool:piece_stands(veh)
{
	new h = st_vehicle_of(veh), Float:pilot[3];
	pev(veh, pev_vuser4, pilot);   // the AI at its wheel, its state
	if (floatround(pilot[0]) == DS_PILOT_DRIVE)
	{
		return false;
	}
	return h >= 1 && h <= ST_VEH_MAX && g_stands[h];
}

/* ---- the round ---------------------------------------------------------------------------------------------------- */

public tick()
{
	new Float:now = get_gametime();
	if (!active())
	{
		if (g_have)
		{
			for (new id = 1; id <= g_maxplayers; id++)
			{
				g_slot[id] = 0;   // the core clears the marks itself
				g_want[id] = 0;
				g_hold[id] = 0.0;
				g_gun[id] = 0;
			}
		}
		return;
	}
	new bool:look = now >= g_next_look || g_next_look > now + 2.0;
	if (look)
	{
		g_next_look = now + 1.0;
		look_vehicles();
	}
	new bool:bots = get_pcvar_num(g_cv_bots) > 0, bool:key = get_pcvar_num(g_cv_key) > 0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_slot[id] && look)
		{
			keep(id, now);
		}
		if (!is_user_connected(id) || !is_user_alive(id))
		{
			g_want[id] = 0;
			g_hold[id] = 0.0;
			g_gun[id] = 0;
			continue;
		}
		if (is_user_bot(id))
		{
			if (!bots)
			{
				continue;
			}
			new seat, veh = st_vehicle_seat(id, seat);
			if (veh)
			{
				g_want[id] = 0;
				if (look && (seat == 1 || seat == 2) && pev_valid(veh) && pev(veh, pev_iuser1) == ST_VEH_ARTY)
				{
					gun_think(id, veh, seat == 2);
				}
				continue;
			}
			g_gun[id] = 0;
			// each bot looks in its own fifth of the second
			if (g_want[id] || g_slot[id] || (floatround(now / DS_TICK) % 5) == (id % 5))
			{
				if (has_it(id))
				{
					bot_think(id, now);
				}
				else
				{
					g_want[id] = 0;
				}
			}
			continue;
		}
		if (!key || !(pev(id, pev_button) & IN_ATTACK2) || (pev(id, pev_iuser3) & DS_AIMING))
		{
			g_hold[id] = 0.0;
			g_done[id] = false;
			continue;
		}
		if (g_done[id] || !has_it(id))
		{
			continue;
		}
		if (g_hold[id] <= 0.0)
		{
			g_hold[id] = now;
		}
		else if (floatround((now - g_hold[id]) * 10.0) >= ST_DES_HOLD)
		{
			g_done[id] = true;
			person_marks(id);
		}
	}
	if (now - g_log_at >= 60.0 || now < g_log_at)
	{
		g_log_at = now;
		if (get_pcvar_num(g_cv_log))
		{
			new text[256];
			numbers(text, charsmax(text));
			log_amx("[ST DESIGNATOR] %s", text);
		}
	}
}

/// Once a second for a mark that stands: whether it goes.
keep(id, Float:now)
{
	if (!stands(id))
	{
		g_thing[id] = 0;
		return;
	}
	new bool:bot = g_thing[id] != 0, bool:gone, moved = 0, Float:foot[3];
	if (bot)
	{
		gone = !still_there(g_thing[id], g_side[id], foot);
		moved = gone ? 0 : floatround(get_distance_f(foot, g_at[id]));
	}
	new why = St_DesDrop(floatround(now - g_since[id], floatround_floor), bot, gone, moved, bot && !gone && friends_near(g_side[id], g_at[id]));
	if (why != ST_DD_STAYS)
	{
		drop(id, why);
	}
}

look_vehicles()
{
	for (new h = 1; h <= ST_VEH_MAX; h++)
	{
		new ent, type, side, bool:alive, crew, Float:hp, Float:most, Float:o[3];
		if (!st_vehicle_info(h, ent, type, side, alive, crew, hp, most) || !pev_valid(ent))
		{
			g_stands[h] = false;
			g_was_ent[h] = 0;
			continue;
		}
		pev(ent, pev_origin, o);
		g_stands[h] = g_was_ent[h] == ent && get_distance_f(o, g_was[h]) < DS_STANDS;
		g_was_ent[h] = ent;
		g_was[h][0] = o[0];
		g_was[h][1] = o[1];
		g_was[h][2] = o[2];
	}
}

public client_disconnected(id)
{
	if (g_slot[id] && active())
	{
		drop(id, ST_DD_GONE);
	}
	g_slot[id] = 0;
	g_want[id] = 0;
	g_hold[id] = 0.0;
	g_gun[id] = 0;
}

/* ---- the numbers -------------------------------------------------------------------------------------------------- */

numbers(text[], len)
{
	formatex(text, len, "marks by people %d; by bots: buildings %d, vehicles %d, groups of men %d; went by time %d, what was marked gone %d, own side near %d; bots at a gun given a mark %d times, deployed %d times",
		g_n_people, g_n_kind[ST_DES_BUILDING], g_n_kind[ST_DES_VEHICLE], g_n_kind[ST_DES_GROUP], g_n_drop[ST_DD_TIME], g_n_drop[ST_DD_GONE], g_n_drop[ST_DD_FRIENDS],
		g_n_given, g_n_deploy);
}

public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	new text[256];
	console_print(id, "[ST DESIGNATOR] %s", active() ? "on" : "off");
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (g_slot[p] && is_user_connected(p))
		{
			console_print(id, "  player %d (%s) side %d: slot %d at %.0f %.0f for %.0f s", p, is_user_bot(p) ? "bot" : "person", g_side[p], g_slot[p] - 1, g_at[p][0], g_at[p][1],
				get_gametime() - g_since[p]);
		}
	}
	numbers(text, charsmax(text));
	console_print(id, "  %s", text);
	return PLUGIN_HANDLED;
}
