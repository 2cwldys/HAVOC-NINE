/*
 * st_guide.sma -- STRATEGY: WHAT TO DO NEXT (docs\STRATEGY.txt 15.11). On ts_strategy (include\st_api.inc); the rules are include\st_guide.inc.
 *
 *   THE GOAL. One for each person, chosen once a second from what stands on the map: the zone he is taking, somebody hurt or something damaged
 *   beside a Medic or an Engineer, the commander's marks, what of his side is being taken or shot at, else the best zone to take from where he is,
 *   else the front or what the enemy has left. It changes only for a clearly better one (St_GoalChanges). His game draws it as a line under the
 *   match bar and an orange marker on the world with the distance (client.dll h9_stgoal_v2.h). A person who commands gets what his base lacks first.
 *   Only what his side knows is told: enemy buildings and people as st_radar has them.
 *   THE HINTS. A card with the keys the first times something comes up: a seat in a vehicle, death, a zone's ring, a wounded man beside a Medic.
 *   His game counts them over maps (cl_h9_st_hints_seen) and shows none with cl_h9_st_hints 0.
 *
 * THE WIRE: H9StNote (ts_strategy's message) to a game whose userinfo says _h9stn 4 or more. Any other game gets neither.
 *   20 GOAL  byte kind (ST_GOAL_*, 0 none), byte flags (1 it has a place, 2 the commander's word, 4 a zone's place: the zone's own icon stands
 *            there), short entity (0 none: his game follows it while it has it), short x, y, z, string title, string line
 *   21 HINT  byte hint (ST_HINT_*), byte how often he ever sees it, byte seconds, byte 1 it takes another's place, string title, string text ("[E]" is drawn
 *            as a key, "{u}" as his own key for use: the letters are h9_stgoal_v2.h's Keys)
 *
 * st_goal 2 also gives bots goals (nothing is sent to them): for tests, read back with st_goal_get.
 * ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <tsfun>
#include <tsx>
#include <tsm_api>
#include <st_api>
#include <st_side>
#include <st_field>
#include <st_factory>
#include <st_duty>
#include <st_guide>
#include <st_kits>
#include <h9_uinfo>

#define PLUGIN  "ST Guide"
#define VERSION "1.0"
#define AUTHOR  "H9"

#define GD_IDS       129
#define GD_ENTS      2048
#define GD_FOES      96
#define GD_FOE_NEAR  600.0
#define GD_THINGS    64          // damaged things and frames of a side, looked at once a second
#define GD_HURT_SECS 12.0        // a building shot at counts as under attack so long
#define GD_LAUNCHER  41
#define GD_OP_GOAL   20
#define GD_OP_HINT   21
#define GD_PLACE     1
#define GD_ORDER     2
#define GD_ATZONE    4
#define GD_TITLE     48
#define GD_CAN_AIM   2         // in a living player's iuser3: attack2 aims the gun in his hands (reTS common/h9_aim.h IU3_CAN)
#define GD_LINE      56

// a goal's key: what it is about. The same key is the same goal, whatever is said of it
#define GK_ZONE      10000
#define GK_ENT       20000
#define GK_MARK      30000
#define GK_SPAWN     40000
#define GK_CHAIR     50000

new const g_bld_names[][] = { "", "Barracks", "Refinery", "Armory", "Vehicle Factory", "Research Lab", "Radar Mast", "Repair Depot", "Helipad", "MG Tower", "Rocket Tower",
	"sentry", "transporter", "Supply Depot", "Anti-Tank Gun" };
new const g_veh_names[][] = { "", "Tank", "APC", "Command Truck", "Buggy", "Artillery", "Helicopter", "Mech", "Gunship", "Supply Truck", "VTOL Gunship" };

new bool:g_on, bool:g_have_st = true, bool:g_have_tsm = true, bool:g_have_medic = true;
new g_maxplayers, g_msg;
new g_cv_goal, g_cv_hints, g_cv_notice, g_cv_barred;
new g_turn;                               // which tenth of the players is looked at now

// each player's goal
new g_kind[GD_IDS], g_src[GD_IDS], g_key[GD_IDS], g_ent[GD_IDS], g_flags[GD_IDS], Float:g_at[GD_IDS][3], Float:g_since[GD_IDS], g_dist0[GD_IDS], g_changes[GD_IDS];
new g_title[GD_IDS][GD_TITLE], g_line[GD_IDS][GD_LINE];
new bool:g_told[GD_IDS], g_told_kind[GD_IDS], g_told_flags[GD_IDS], g_told_ent[GD_IDS], Float:g_told_at[GD_IDS][3], g_told_title[GD_IDS][GD_TITLE], g_told_line[GD_IDS][GD_LINE];

// the best one while a player is looked at
new b_cost, b_kind, b_src, b_key, b_ent, b_flags, Float:b_at[3], b_title[GD_TITLE], b_line[GD_LINE];
new n_cost, bool:n_valid;                 // what his goal counts now
new p_id;                                 // whom it is for

// the hints
new g_times[GD_IDS][ST_HINT_KINDS + 1], Float:g_shown[GD_IDS][ST_HINT_KINDS + 1], Float:g_card[GD_IDS];
new Float:g_came[GD_IDS], Float:g_play_from;   // when he connected; when the match's play began, 0 while it is not on
new g_seat_hint[GD_IDS], g_gun[GD_IDS], Float:g_spawned[GD_IDS], bool:g_was_alive[GD_IDS];

// a side's things, once a second
new Float:g_foe[ST_SIDES + 1][GD_FOES][3], g_foes[ST_SIDES + 1];
new g_mates[ST_SIDES + 1][ST_MAX_ZONES + 1], g_held[ST_SIDES + 1];
new g_fix[ST_SIDES + 1][GD_THINGS], g_fix_left[ST_SIDES + 1][GD_THINGS], bool:g_fix_track[ST_SIDES + 1][GD_THINGS], bool:g_fix_crew[ST_SIDES + 1][GD_THINGS], g_fixes[ST_SIDES + 1];
new g_frame[ST_SIDES + 1][GD_THINGS], g_frames[ST_SIDES + 1];
new g_hp[GD_ENTS], Float:g_hurt_at[GD_ENTS], Float:g_was[GD_ENTS][3];
new Float:g_chair_need[ST_SIDES + 1][3], g_chair[ST_SIDES + 1], g_chair_ent[ST_SIDES + 1];   // what a commander's base lacks: 0 nothing, 1 the truck deployed, 2 a refinery, 3 a factory

public plugin_natives()
{
	register_library("st_guide");
	set_native_filter("native_filter");
	register_native("st_goal_on", "nat_on");
	register_native("st_goal_get", "nat_get");
}

public native_filter(const name[], index, trap)
{
	if (trap)
	{
		if (equal(name, "st_active") || equal(name, "st_phase"))
		{
			g_have_st = false;
		}
		else if (equal(name, "tsm_", 4))
		{
			g_have_tsm = false;
		}
		else if (equal(name, "st_medpack_", 11))
		{
			g_have_medic = false;
		}
	}
	return (equal(name, "st_", 3) || equal(name, "tsm_", 4)) ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	new map[32];
	get_mapname(map, charsmax(map));
	g_on = equali(map, "h9_st_", 6) != 0;
	g_maxplayers = get_maxplayers();
	g_cv_goal  = register_cvar("st_goal",  "1");   // 1: each person's next goal as a line and a marker on his screen; 0: none; 2: bots get one too (tests)
	g_cv_hints = register_cvar("st_hints", "1");   // 1: cards with the keys the first times something comes up; 0: none
	register_concmd("amx_st_goals", "cmd_goals", ADMIN_KICK, "- STRATEGY: the goal each player has now, and how often it changed on this map");
	if (g_on)
	{
		set_task(0.1, "tick", _, _, _, "b");
	}
}

public plugin_cfg()
{
	g_cv_barred = get_cvar_pointer("st_zone_buildings");
	set_task(1.0, "seat_notice");
}

/// The game library's own line at a seat (its name and keys, every time): not to a game that shows the seat's hint instead (2).
public seat_notice()
{
	g_cv_notice = get_cvar_pointer("h9_veh_seat_notice");
	if (!g_cv_notice)
	{
		return;
	}
	new now = get_pcvar_num(g_cv_notice);
	if (g_on && now == 1 && get_pcvar_num(g_cv_hints) > 0)
	{
		set_pcvar_num(g_cv_notice, 2);
	}
	else if (!g_on && now == 2)
	{
		set_pcvar_num(g_cv_notice, 1);
	}
}

bool:playing()
{
	return g_on && g_have_st && g_have_tsm && st_active() && st_phase() == ST_PHASE_PLAY;
}

/// A person whose game draws the goal and the hints.
bool:draws(id)
{
	if (is_user_bot(id) || is_user_hltv(id))
	{
		return false;
	}
	new info[4];
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	return info[0] >= '4' && info[0] <= '9';
}

public client_putinserver(id)
{
	if (id < 1 || id >= GD_IDS)
	{
		return;
	}
	drop(id);
	g_came[id] = get_gametime();
	g_told[id] = false;
	g_changes[id] = 0;
	g_seat_hint[id] = 0;
	g_gun[id] = 0;
	g_card[id] = 0.0;
	g_was_alive[id] = false;
	for (new h = 0; h <= ST_HINT_KINDS; h++)
	{
		g_times[id][h] = 0;
		g_shown[id][h] = 0.0;
	}
}

drop(id)
{
	g_kind[id] = ST_GOAL_NONE;
	g_src[id] = 0;
	g_key[id] = 0;
	g_ent[id] = 0;
	g_flags[id] = 0;
	g_title[id][0] = 0;
	g_line[id][0] = 0;
}

/* ---- once a second: what each side has and sees ------------------------------------------------------------------------ */

Float:flat(const Float:a[3], const Float:b[3])
{
	return floatsqroot((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]));
}

foes_near(side, const Float:at[3], Float:far)
{
	new n = 0;
	for (new i = 0; i < g_foes[side]; i++)
	{
		if (get_distance_f(at, g_foe[side][i]) <= far)
		{
			n++;
		}
	}
	return n;
}

/// The health of a building or vehicle in percent; a loss since the last look is an attack.
left_of(ent, Float:hp, Float:most, Float:now)
{
	new left = (hp <= 0.0 || most <= 0.0) ? 0 : max(floatround(hp * 100.0 / most, floatround_floor), 1);
	new had = g_hp[ent];
	g_hp[ent] = floatround(hp);
	if (had > g_hp[ent] && had - g_hp[ent] >= 5)
	{
		g_hurt_at[ent] = now;
	}
	return left;
}

add_fix(side, ent, left, bool:track, bool:crew)
{
	if (g_fixes[side] < GD_THINGS)
	{
		new i = g_fixes[side]++;
		g_fix[side][i] = ent;
		g_fix_left[side][i] = left;
		g_fix_track[side][i] = track;
		g_fix_crew[side][i] = crew;
	}
}

/// Which zones each side holds. Each tick, not once a second with the rest: a zone just taken opens the next ones, and a stale answer names a wrong one.
holders()
{
	arrayset(g_held, 0, sizeof(g_held));
	new zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		new owner = st_zone_owner(z);
		if (St_IsSide(owner))
		{
			g_held[owner] |= 1 << (z - 1);
		}
	}
}

look(Float:now)
{
	new Float:o[3], Float:hp, Float:most;
	for (new side = 1; side <= St_Sides(); side++)
	{
		g_foes[side] = g_fixes[side] = g_frames[side] = 0;
		arrayset(g_mates[side], 0, ST_MAX_ZONES + 1);
	}
	new zones = min(st_zone_count(), ST_MAX_ZONES), Float:zo[ST_MAX_ZONES + 1][3], Float:zr[ST_MAX_ZONES + 1];
	for (new z = 1; z <= zones; z++)
	{
		new name[4], Float:h, base, start;
		st_zone_info(z, name, charsmax(name), zo[z], zr[z], h, base, start);
	}
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!is_user_alive(p))
		{
			continue;
		}
		new ps = st_side(p);
		if (!St_IsSide(ps))
		{
			continue;
		}
		pev(p, pev_origin, o);
		for (new z = 1; z <= zones; z++)
		{
			if (flat(o, zo[z]) <= zr[z])
			{
				g_mates[ps][z]++;
				break;
			}
		}
		for (new side = St_NextFoe(ps, 0); side; side = St_NextFoe(ps, side))
		{
			if (g_foes[side] < GD_FOES && st_side_sees(side, p))
			{
				g_foe[side][g_foes[side]++] = o;
			}
		}
	}
	new n = st_building_max();
	for (new b = 1; b <= n; b++)
	{
		new side, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, side, ent, kind, alive, ready) || !alive || !St_IsSide(side) || ent <= g_maxplayers || ent >= GD_ENTS || !pev_valid(ent) || kind == ST_BLD_PAD)
		{
			continue;
		}
		if (!ready)
		{
			if (g_frames[side] < GD_THINGS && kind != ST_BLD_SENTRY)
			{
				g_frame[side][g_frames[side]++] = ent;
			}
			continue;
		}
		pev(ent, pev_health, hp);
		pev(ent, pev_max_health, most);
		new left = left_of(ent, hp, most, now);
		if (left > 0 && left < 90)
		{
			add_fix(side, ent, left, false, false);
		}
	}
	n = min(st_vehicle_max(), ST_VEH_MAX);
	for (new h = 1; h <= n; h++)
	{
		new ent, type, side, bool:alive, crew;
		if (!st_vehicle_info(h, ent, type, side, alive, crew, hp, most) || !alive || !St_IsSide(side) || ent <= g_maxplayers || ent >= GD_ENTS || !pev_valid(ent))
		{
			continue;
		}
		new left = left_of(ent, hp, most, now), Float:v[3];
		pev(ent, pev_vuser2, v);
		new bool:track = (floatround(v[1]) & (64 | 128)) != 0 && type != ST_VEH_WALKER;   // a track is off, as st_duty reads it
		pev(ent, pev_origin, o);
		new bool:stands = get_distance_f(o, g_was[ent]) < 24.0;
		g_was[ent] = o;
		if (stands && ((left > 0 && left < 90) || track))
		{
			add_fix(side, ent, left, track, crew != 0);
		}
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		chair_need(side);
	}
}

/// The first thing a commander's base lacks, when the pool pays for it.
chair_need(side)
{
	g_chair[side] = 0;
	g_chair_ent[side] = 0;
	new who = st_commander(side), truck = st_truck_ent(side);
	if (who < 1 || !is_user_connected(who) || !truck || !pev_valid(truck))
	{
		return;
	}
	new drive = st_truck_state(side);
	pev(truck, pev_origin, g_chair_need[side]);
	g_chair_ent[side] = truck;
	if (drive == ST_TRUCK_DRIVING)
	{
		g_chair[side] = 1;
		return;
	}
	new name[4], cost, cap, Float:hx, Float:hy, frames, pool = st_pool_get(side);
	new have = st_build_count(side, ST_KIND_REFINERY, frames);
	if (have < 2 && st_build_kind(ST_KIND_REFINERY, name, charsmax(name), cost, cap, hx, hy) && pool >= cost)
	{
		new Float:best = 0.0, node = 0, Float:at[3], n = st_node_count();
		for (new i = 1; i <= n; i++)
		{
			new Float:rich, zone, home, word[4];
			if (!st_node_info(i, at, rich, zone, home, word, charsmax(word)) || st_node_owner(i) != 0 || st_node_state(i) != 0 || (home && home != side))
			{
				continue;
			}
			if (zone && st_zone_owner(zone) != side)
			{
				continue;
			}
			new Float:d = flat(at, g_chair_need[side]);
			if (!node || d < best)
			{
				node = i;
				best = d;
			}
		}
		if (node)
		{
			new Float:rich, zone, home, word[4];
			st_node_info(node, g_chair_need[side], rich, zone, home, word, charsmax(word));
			g_chair[side] = 2;
			g_chair_ent[side] = 0;
			return;
		}
	}
	have = st_build_count(side, ST_KIND_FACTORY, frames);
	if (have < 1 && st_build_kind(ST_KIND_FACTORY, name, charsmax(name), cost, cap, hx, hy) && pool >= cost)
	{
		g_chair[side] = 3;
	}
}

/* ---- the goal ------------------------------------------------------------------------------------------------------------ */

/// One that he could have. kind, key: as above; ent: what the marker follows, 0 a fixed place.
offer(source, kind, key, cost, ent, const Float:at[3], flags, const title[], const line[])
{
	if (cost >= ST_GG_NEVER)
	{
		return;
	}
	new bool:his = g_kind[p_id] != ST_GOAL_NONE && key == g_key[p_id];
	if (his && (!n_valid || cost < n_cost))
	{
		n_valid = true;
		n_cost = cost;
	}
	if (b_kind != ST_GOAL_NONE && (cost > b_cost || (cost == b_cost && !his)))
	{
		// his own goal is kept beside the best, so that its words and its place stay up to date
		if (his && cost == n_cost)
		{
			keep(kind, source, ent, at, flags, title, line);
		}
		return;
	}
	b_kind = kind;
	b_src = source;
	b_key = key;
	b_cost = cost;
	b_ent = ent;
	b_at = at;
	b_flags = flags | GD_PLACE;
	copy(b_title, charsmax(b_title), title);
	copy(b_line, charsmax(b_line), line);
	if (his && cost == n_cost)
	{
		keep(kind, source, ent, at, flags, title, line);
	}
}

keep(kind, source, ent, const Float:at[3], flags, const title[], const line[])
{
	g_kind[p_id] = kind;
	g_src[p_id] = source;
	g_ent[p_id] = ent;
	g_at[p_id] = at;
	g_flags[p_id] = flags | GD_PLACE;
	copy(g_title[p_id], GD_TITLE - 1, title);
	copy(g_line[p_id], GD_LINE - 1, line);
}

/// The core's number of a building's entity, its kind in kind; 0 none.
building_of(ent, &kind)
{
	new n = st_building_max();
	for (new b = 1; b <= n; b++)
	{
		new side, e, bool:alive, bool:ready;
		if (st_building_info(b, side, e, kind, alive, ready) && e == ent && alive)
		{
			return b;
		}
	}
	kind = 0;
	return 0;
}

/// What a building or vehicle is called.
thing_name(ent, name[], len)
{
	new h = st_vehicle_of(ent);
	if (h)
	{
		new e, type, side, bool:alive, crew, Float:hp, Float:most;
		if (st_vehicle_info(h, e, type, side, alive, crew, hp, most) && type >= 1 && type < sizeof(g_veh_names))
		{
			copy(name, len, g_veh_names[type]);
			return;
		}
	}
	new kind;
	building_of(ent, kind);
	if (kind >= 1 && kind < sizeof(g_bld_names))
	{
		copy(name, len, g_bld_names[kind]);
		return;
	}
	copy(name, len, "building");
}

/// A zone as a goal. air: he flies, and takes none.
offer_zone(source, side, z, Float:dist, more, bool:air, bool:arty, const order[])
{
	new name[32], Float:at[3], Float:radius, Float:height, base, start, title[GD_TITLE], line[GD_LINE];
	new letter = st_zone_info(z, name, charsmax(name), at, radius, height, base, start), kind, ent = 0, flags = GD_ATZONE;
	new owner = st_zone_owner(z), taker = st_zone_taker(z), soldiers = st_zone_defenders(z);
	if (order[0])
	{
		flags |= GD_ORDER;
		copy(line, charsmax(line), order);
	}
	else
	{
		copy(line, charsmax(line), name);
	}
	if (owner == side)
	{
		kind = ST_GOAL_DEFEND;
		formatex(title, charsmax(title), "Defend %c", letter);
		if (St_IsFoe(side, taker))
		{
			copy(line, charsmax(line), "the enemy is taking it");
		}
	}
	else if (arty || air)
	{
		kind = ST_GOAL_ATTACK;
		formatex(title, charsmax(title), arty ? "Shell %c" : "Attack %c", letter);
	}
	else if (soldiers > 0)
	{
		kind = ST_GOAL_CLEAR;
		formatex(title, charsmax(title), "Clear %c", letter);
		formatex(line, charsmax(line), "%d neutral soldier%s hold%s it", soldiers, soldiers == 1 ? "" : "s", soldiers == 1 ? "s" : "");
	}
	else
	{
		kind = ST_GOAL_CAPTURE;
		formatex(title, charsmax(title), "Capture %c", letter);
		new bars = (g_cv_barred && St_IsFoe(side, owner)) ? st_zone_barring(z, side, 0, ent) : 0;
		if (bars > 0 && ent > 0 && pev_valid(ent) && dist < radius + 2500.0)
		{
			new what[24];
			thing_name(ent, what, charsmax(what));
			kind = ST_GOAL_DESTROY;
			formatex(title, charsmax(title), "Destroy the %s", what);
			formatex(line, charsmax(line), "it keeps %c from being taken%s", letter, bars > 1 ? " (one of several)" : "");
			middle(ent, at);
			flags &= ~GD_ATZONE;
		}
		else if (source == ST_GS_HERE)
		{
			copy(line, charsmax(line), "stay in the ring");
			ent = 0;
		}
		else
		{
			ent = 0;
		}
	}
	offer(source, kind, GK_ZONE + z, St_GoalCost(source, floatround(dist), more), ent, at, flags, title, line);
}

/// The middle of a thing's box, a brush model's origin says nothing.
middle(ent, Float:at[3])
{
	new Float:lo[3], Float:hi[3];
	pev(ent, pev_absmin, lo);
	pev(ent, pev_absmax, hi);
	for (new i = 0; i < 3; i++)
	{
		at[i] = (lo[i] + hi[i]) * 0.5;
	}
}

zones_for(side, const Float:o[3], bool:air, bool:arty)
{
	new zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		new name[4], Float:at[3], Float:radius, Float:height, base, start;
		if (!st_zone_info(z, name, charsmax(name), at, radius, height, base, start))
		{
			continue;
		}
		new owner = st_zone_owner(z), taker = st_zone_taker(z), Float:d = flat(o, at);
		if (owner == side)
		{
			new foes = foes_near(side, at, radius + 500.0);
			if (St_IsFoe(side, taker) || St_GoalThreat(foes, g_key[p_id] == GK_ZONE + z && g_kind[p_id] == ST_GOAL_DEFEND))
			{
				offer_zone(ST_GS_THREAT, side, z, d, St_IsFoe(side, taker) ? 0 : 2500, air, arty, "");
			}
			continue;
		}
		new soldiers = st_zone_defenders(z);
		if (!st_zone_can_take(z, side) && !(soldiers > 0 && St_GoalLinked(st_zone_links(z), g_held[side])))
		{
			continue;
		}
		if (!air && !arty && soldiers <= 0 && d <= radius && floatabs(o[2] - at[2]) <= height)
		{
			offer_zone(ST_GS_HERE, side, z, d, 0, false, false, "");
			continue;
		}
		new more = St_GoalZone(base != 0, soldiers > 0, max(g_mates[side][z] - 1, 0));
		if ((air || arty) && !owner)
		{
			more += 4000;   // nobody to shoot at there
		}
		offer_zone(ST_GS_ZONE, side, z, d, more, air, arty, "");
	}
}

/// The zone a mark lies in, 0 none.
zone_at(const Float:at[3])
{
	new zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		new name[4], Float:zo[3], Float:radius, Float:height, base, start;
		if (st_zone_info(z, name, charsmax(name), zo, radius, height, base, start) && flat(at, zo) <= radius * 1.5)
		{
			return z;
		}
	}
	return 0;
}

marks_for(side, const Float:o[3], bool:air, bool:arty)
{
	new bool:ai = st_ai_commander(side), bool:fight = false, kinds[ST_MARK_SLOTS], Float:at[ST_MARK_SLOTS][3];
	for (new s = 0; s < ST_MARK_SLOTS; s++)
	{
		kinds[s] = st_mark_info(side, s, at[s]);
		if (kinds[s] == ST_MARK_ATTACK || kinds[s] == ST_MARK_DEFEND)
		{
			fight = true;
		}
	}
	for (new s = 0; s < ST_MARK_SLOTS; s++)
	{
		if (kinds[s] < ST_MARK_ATTACK || kinds[s] > ST_MARK_KINDS || kinds[s] == ST_MARK_ORDER)
		{
			continue;
		}
		new Float:d = flat(o, at[s]), source = ai ? ST_GS_AI : ST_GS_ORDER, bool:gather = kinds[s] == ST_MARK_MOVE || kinds[s] == ST_MARK_RALLY;
		if (gather && (fight || d < 700.0 || (ai && d > 6000.0)))
		{
			continue;   // he is there, or it is the front's rally point far behind an attack
		}
		new z = gather ? 0 : zone_at(at[s]);
		if (z && kinds[s] == ST_MARK_ATTACK && st_zone_owner(z) == side)
		{
			continue;   // taken: the mark is only not cleared yet
		}
		if (z)
		{
			offer_zone(source, side, z, d, 0, air, arty, ai ? "the commander's plan" : "the commander's order");
			continue;
		}
		new kind = gather ? ST_GOAL_GATHER : (kinds[s] == ST_MARK_ATTACK ? ST_GOAL_ATTACK : ST_GOAL_DEFEND);
		if (kinds[s] == ST_MARK_ATTACK && d < 400.0 && !foes_near(side, o, 1200.0))
		{
			continue;   // he stands on it and nobody is there
		}
		offer(source, kind, GK_MARK + side * 100 + s, St_GoalCost(source, floatround(d), gather ? 3000 : 0), 0, at[s], GD_ORDER,
			kinds[s] == ST_MARK_RALLY ? "Gather at the rally point" : (gather ? "Move to the mark" : (kind == ST_GOAL_ATTACK ? "Attack the mark" : "Defend the mark")),
			ai ? "the commander's plan" : "the commander's order");
	}
}

/// What of his side is shot at, and near enough.
attacked_for(side, const Float:o[3], Float:now)
{
	new n = st_building_max(), Float:at[3], title[GD_TITLE];
	for (new b = 0; b <= n; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (b == 0)
		{
			ent = st_truck_ent(side);
			if (!st_truck_alive(side))
			{
				continue;
			}
		}
		else if (!st_building_info(b, bs, ent, kind, alive, ready) || !alive || !ready || bs != side || kind == ST_BLD_PAD || kind == ST_BLD_SENTRY)
		{
			continue;
		}
		if (ent <= g_maxplayers || ent >= GD_ENTS || !pev_valid(ent) || g_hurt_at[ent] <= 0.0 || now - g_hurt_at[ent] > GD_HURT_SECS)
		{
			continue;
		}
		middle(ent, at);
		formatex(title, charsmax(title), "Defend the %s", b == 0 ? "Command Truck" : g_bld_names[clamp(kind, 1, sizeof(g_bld_names) - 1)]);
		offer(ST_GS_THREAT, ST_GOAL_DEFEND, GK_ENT + ent, St_GoalCost(ST_GS_THREAT, floatround(flat(o, at)), 500), 0, at, 0, title, "it is under attack");
	}
}

/// How badly hurt a man is, percent of his health; 0 dead.
body_left(e)
{
	new Float:hp, Float:most;
	pev(e, pev_health, hp);
	if (hp <= 0.0 || pev(e, pev_deadflag) != DEAD_NO)
	{
		return 0;
	}
	most = float(tsm_class_hp(e));
	return max(floatround(hp * 100.0 / (most <= 0.0 ? 100.0 : most), floatround_floor), 1);
}

/// The wounded near a Medic (st_duty.inc's rules, people before bots).
wounded_for(id, side, const Float:o[3])
{
	if (!g_have_medic || st_medpack_charges(id) <= 0)
	{
		return;
	}
	new Float:at[3], title[GD_TITLE], name[32], mech = tsm_class_of_perk(TSM_PERK_MECH);
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (p == id || !is_user_alive(p) || st_side(p) != side || st_vehicle_seat(p) || (mech > 0 && tsm_class_of(p) == mech))
		{
			continue;
		}
		new left = body_left(p), bool:his = g_key[id] == GK_ENT + p && g_kind[id] == ST_GOAL_HEAL;
		if (his && left >= ST_DUTY_HEAL_BELOW && left < ST_DUTY_HEAL_TO)
		{
			left = ST_DUTY_HEAL_BELOW - 1;   // begun: until he is well
		}
		pev(p, pev_origin, at);
		new worth = St_DutyHeal(left, floatround(flat(o, at)), floatround(at[2] - o[2]), foes_near(side, at, GD_FOE_NEAR), !is_user_bot(p));
		if (worth < 0)
		{
			continue;
		}
		get_user_name(p, name, charsmax(name));
		formatex(title, charsmax(title), "Heal %s", name);
		offer(ST_GS_ROLE, ST_GOAL_HEAL, GK_ENT + p, St_GoalCost(ST_GS_ROLE, St_GoalWork(min(worth, ST_GG_ROLE_NEAR - 1), his), 0), p, at, 0, title, "wounded");
	}
}

/// Damaged things near an Engineer; frames near anybody.
damaged_for(id, side, const Float:o[3], bool:engineer)
{
	new Float:at[3], title[GD_TITLE], name[24];
	for (new i = 0; engineer && i < g_fixes[side]; i++)
	{
		new ent = g_fix[side][i], left = g_fix_left[side][i];
		if (!pev_valid(ent))
		{
			continue;
		}
		middle(ent, at);
		new Float:d = flat(o, at), bool:his = g_key[id] == GK_ENT + ent && g_kind[id] == ST_GOAL_REPAIR;
		new worth = St_DutyMend(left, floatround(d), floatround(at[2] - o[2]), foes_near(side, at, GD_FOE_NEAR), g_fix_track[side][i], g_fix_crew[side][i], 0, true);
		if (worth < 0 || (left >= ST_DUTY_MEND_BELOW && !g_fix_track[side][i] && !his && d > 900.0))
		{
			continue;
		}
		thing_name(ent, name, charsmax(name));
		formatex(title, charsmax(title), "Repair the %s", name);
		new cost = (left < ST_DUTY_MEND_BELOW || g_fix_track[side][i] || his) ? St_GoalCost(ST_GS_ROLE, St_GoalWork(floatround(d), his), 0) : floatround(d);
		offer(ST_GS_ROLE, ST_GOAL_REPAIR, GK_ENT + ent, cost, 0, at, 0, title, g_fix_track[side][i] ? "a track is off" : "damaged");
	}
	for (new i = 0; i < g_frames[side]; i++)
	{
		new ent = g_frame[side][i];
		if (!pev_valid(ent))
		{
			continue;
		}
		middle(ent, at);
		new Float:d = flat(o, at), bool:his = g_key[id] == GK_ENT + ent && g_kind[id] == ST_GOAL_BUILD;
		if (d > (engineer ? 3000.0 : (his ? 1400.0 : 800.0)) || foes_near(side, at, GD_FOE_NEAR) >= ST_DUTY_MEND_FOES)
		{
			continue;
		}
		thing_name(ent, name, charsmax(name));
		formatex(title, charsmax(title), "Build the %s", name);
		offer(ST_GS_ROLE, ST_GOAL_BUILD, GK_ENT + ent, engineer ? St_GoalCost(ST_GS_ROLE, St_GoalWork(floatround(d), his), 0) : St_GoalWork(floatround(d), his), 0, at, 0, title, "hold the use key on the frame");
	}
}

/// His vehicle is badly hurt: the depot, the only thing that mends it but an Engineer.
depot_for(id, side, veh, const Float:o[3])
{
	new Float:hp, Float:most, e, type, vs, bool:alive, crew, h = st_vehicle_of(veh);
	if (!h || !st_vehicle_info(h, e, type, vs, alive, crew, hp, most) || most <= 0.0 || type == ST_VEH_TRUCK)
	{
		return;
	}
	new left = floatround(hp * 100.0 / most), bool:his = g_kind[id] == ST_GOAL_REPAIR;
	if (left >= (his ? 85 : 35))
	{
		return;
	}
	new n = st_building_max(), Float:at[3], title[GD_TITLE];
	for (new b = 1; b <= n; b++)
	{
		new bs, ent, kind, bool:ready;
		if (!st_building_info(b, bs, ent, kind, alive, ready) || !alive || !ready || bs != side || kind != ST_BLD_DEPOT || !pev_valid(ent))
		{
			continue;
		}
		middle(ent, at);
		formatex(title, charsmax(title), "Repair your %s", g_veh_names[clamp(type, 1, sizeof(g_veh_names) - 1)]);
		offer(ST_GS_ROLE, ST_GOAL_REPAIR, GK_ENT + ent, St_GoalCost(ST_GS_ROLE, min(floatround(flat(o, at)) / 20, ST_GG_ROLE_NEAR - 1), 0), 0, at, 0, title, "drive onto the Repair Depot");
	}
}

/// Nothing to take: what the enemy has left that his side knows of, or the front.
last_for(side, const Float:o[3])
{
	new n = st_building_max(), Float:at[3], title[GD_TITLE];
	for (new b = 1; b <= n; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, bs, ent, kind, alive, ready) || !alive || !St_IsFoe(side, bs) || ent <= 0 || !pev_valid(ent) || kind >= sizeof(g_bld_names) || kind < 1 || !st_side_knows_building(side, b))
		{
			continue;
		}
		middle(ent, at);
		formatex(title, charsmax(title), "Destroy the %s", g_bld_names[kind]);
		offer(ST_GS_LAST, ST_GOAL_DESTROY, GK_ENT + ent, St_GoalCost(ST_GS_LAST, floatround(flat(o, at)), 0), 0, at, 0, title, "the enemy's");
	}
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		new ent = st_truck_alive(foe) ? st_truck_ent(foe) : 0;
		if (ent > 0 && pev_valid(ent) && st_side_knows_truck(side, foe))
		{
			middle(ent, at);
			offer(ST_GS_LAST, ST_GOAL_DESTROY, GK_ENT + ent, St_GoalCost(ST_GS_LAST, floatround(flat(o, at)), 0), 0, at, 0, "Destroy the Command Truck", "the enemy's headquarters");
		}
	}
	new zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) != side)
		{
			continue;
		}
		new name[4], Float:radius, Float:height, base, start;
		st_zone_info(z, name, charsmax(name), at, radius, height, base, start);
		new all = (1 << zones) - 1;
		offer_zone(ST_GS_LAST, side, z, flat(o, at), (st_zone_links(z) & all & ~g_held[side]) ? 4000 : 14000, false, false, "");
	}
}

/// The best goal for a player, and whether it takes the place of the one he has.
choose(id, side, Float:now)
{
	p_id = id;
	b_kind = ST_GOAL_NONE;
	b_cost = ST_GG_NEVER;
	n_valid = false;
	n_cost = ST_GG_NEVER;
	if (!is_user_alive(id))
	{
		if (!st_can_respawn(side))
		{
			drop(id);
			return;
		}
		b_kind = ST_GOAL_SPAWN;
		b_key = GK_SPAWN;
		b_src = ST_GS_HERE;
		b_ent = b_flags = 0;
		b_at = Float:{0.0, 0.0, 0.0};
		copy(b_title, charsmax(b_title), "You come back by yourself");
		copy(b_line, charsmax(b_line), "or choose where below");
		if (g_key[id] != b_key || g_kind[id] != b_kind)
		{
			take(id, now, 0);
		}
		return;
	}
	new Float:o[3], seat, veh = st_vehicle_seat(id, seat), type = 0;
	pev(id, pev_origin, o);
	if (veh)
	{
		new e, vs, bool:alive, crew, Float:hp, Float:most;
		st_vehicle_info(st_vehicle_of(veh), e, type, vs, alive, crew, hp, most);
	}
	new bool:air = type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL, bool:arty = type == ST_VEH_ARTY;
	if (g_chair[side] && st_commander(side) == id)
	{
		new const what[][] = { "", "Deploy the Command Truck", "Place a Refinery", "Place a Vehicle Factory" };
		new const how[][] = { "", "nothing is built without it", "on this ore node: it pays the side", "it builds the vehicles" };
		offer(ST_GS_CHAIR, ST_GOAL_BUILD, GK_CHAIR + g_chair[side], St_GoalCost(ST_GS_CHAIR, 0, 0), 0, g_chair_need[side], 0, what[g_chair[side]], how[g_chair[side]]);
	}
	zones_for(side, o, air, arty);
	marks_for(side, o, air, arty);
	attacked_for(side, o, now);
	if (veh)
	{
		if (seat == 1)
		{
			depot_for(id, side, veh, o);
		}
	}
	else
	{
		new cls = tsm_class_of(id);
		if (cls > 0 && cls == tsm_class_of_perk(TSM_PERK_MEDIC))
		{
			wounded_for(id, side, o);
		}
		damaged_for(id, side, o, cls > 0 && cls == tsm_class_of_perk(TSM_PERK_ENGINEER));
	}
	if (b_kind == ST_GOAL_NONE || g_src[id] == ST_GS_LAST)
	{
		last_for(side, o);
	}
	if (b_kind == ST_GOAL_NONE)
	{
		drop(id);
		return;
	}
	if (g_kind[id] != ST_GOAL_NONE && b_key == g_key[id])
	{
		return;   // his own, told anew by keep()
	}
	new dist = floatround(flat(o, g_at[id]));
	if (St_GoalChanges(n_valid, n_cost, b_cost, floatround(now - g_since[id]), dist < g_dist0[id] - 300))
	{
		take(id, now, floatround(flat(o, b_at)));
	}
}

take(id, Float:now, dist)
{
	g_kind[id] = b_kind;
	g_src[id] = b_src;
	g_key[id] = b_key;
	g_ent[id] = b_ent;
	g_flags[id] = b_flags;
	g_at[id] = b_at;
	copy(g_title[id], GD_TITLE - 1, b_title);
	copy(g_line[id], GD_LINE - 1, b_line);
	g_since[id] = now;
	g_dist0[id] = dist;
	g_changes[id]++;
}

/* ---- telling him ------------------------------------------------------------------------------------------------------------ */

w_short(v)
{
	v = clamp(v, -32767, 32767);
	write_byte(v & 0xFF);
	write_byte((v >> 8) & 0xFF);
}

message()
{
	if (!g_msg)
	{
		g_msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
	}
	return g_msg;
}

/// What changed of his goal. A man or vehicle that moves is told again only as it has moved: his game follows it while it sees it.
tell(id)
{
	new bool:same = g_told[id] && g_told_kind[id] == g_kind[id] && g_told_flags[id] == g_flags[id] && g_told_ent[id] == g_ent[id] && equal(g_told_title[id], g_title[id])
		&& equal(g_told_line[id], g_line[id]);
	if (same && (!(g_flags[id] & GD_PLACE) || get_distance_f(g_told_at[id], g_at[id]) < 64.0))
	{
		return;
	}
	if (!message() || (!g_told[id] && g_kind[id] == ST_GOAL_NONE))
	{
		return;
	}
	g_told[id] = true;
	g_told_kind[id] = g_kind[id];
	g_told_flags[id] = g_flags[id];
	g_told_ent[id] = g_ent[id];
	g_told_at[id] = g_at[id];
	copy(g_told_title[id], GD_TITLE - 1, g_title[id]);
	copy(g_told_line[id], GD_LINE - 1, g_line[id]);
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(GD_OP_GOAL);
	write_byte(g_kind[id]);
	write_byte(g_flags[id]);
	w_short(g_ent[id]);
	for (new i = 0; i < 3; i++)
	{
		w_short(floatround(g_at[id][i]));
	}
	write_string(g_title[id]);
	write_string(g_line[id]);
	message_end();
}

/* ---- the hints ---------------------------------------------------------------------------------------------------------------- */

/// A card, when its turn has come. True when it went out.
bool:hint(id, which, Float:now, const title[], const text[])
{
	new same = g_shown[id][which] <= 0.0 ? -1 : floatround(now - g_shown[id][which]);
	if (!St_HintSends(which, g_card[id] <= 0.0 ? 999 : floatround(now - g_card[id]), same, g_times[id][which]) || !message())
	{
		return false;
	}
	if (strlen(title) + strlen(text) + 7 > 190)
	{
		log_amx("ST Guide: hint %d is too long for a message", which);
		g_times[id][which] = ST_HINT_MAP;
		return false;
	}
	g_times[id][which]++;
	g_shown[id][which] = now;
	g_card[id] = now;
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(GD_OP_HINT);
	write_byte(which);
	write_byte(St_HintMost(which));
	write_byte(clamp(6 + strlen(text) / 18, 7, 12));
	write_byte(St_HintNow(which) ? 1 : 0);
	write_string(title);
	write_string(text);
	message_end();
	return true;
}

/// st_vehicles: somebody took a seat or left it.
public st_vehicle_crew(ent, id, seat, bool:in)
{
	if (id >= 1 && id < GD_IDS && id <= g_maxplayers)
	{
		if (in)
		{
			g_seat_hint[id] = seat;
		}
		else if (!st_vehicle_seat(id))   // the seat left may be told after the seat taken
		{
			g_seat_hint[id] = 0;
		}
	}
}

/// The keys of the seat he has just taken.
seat_hint(id, side, Float:now)
{
	new seat, veh = st_vehicle_seat(id, seat);
	g_seat_hint[id] = 0;
	if (!veh)
	{
		return;
	}
	new e, type, vs, bool:alive, crew, Float:hp, Float:most, title[48], text[150];
	if (!st_vehicle_info(st_vehicle_of(veh), e, type, vs, alive, crew, hp, most) || type == ST_VEH_WALKER || type < 1 || type >= sizeof(g_veh_names))
	{
		return;
	}
	if (type == ST_VEH_TRUCK && st_commander(side) != id)
	{
		new bool:free = st_commander(side) < 1;
		formatex(text, charsmax(text), "Only the commander drives it.  [2] its gun   {u} out%s", free ? "   Type .command in the chat to take the command yourself." : "");
		hint(id, ST_HINT_TRUCK, now, "Command Truck", text);
		return;
	}
	new role = St_VehSeatRole(type, seat);
	if (role == ST_ROLE_DRIVER && (type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL))
	{
		formatex(title, charsmax(title), "%s: pilot", g_veh_names[type]);
		hint(id, ST_HINT_PILOT, now, title, "{j} up   {d} down   {f} {b} forward, back   the nose follows the mouse   {u} out: you fall");
		return;
	}
	if (type == ST_VEH_ARTY && role != ST_ROLE_PASSENGER)
	{
		formatex(title, charsmax(title), "Artillery: %s", role == ST_ROLE_DRIVER ? "driver" : "gunner");
		// two cards: whoever goes from the wheel to the gun is told the gun's keys at once
		hint(id, role == ST_ROLE_DRIVER ? ST_HINT_ARTY : ST_HINT_GUNNER, now, title, role == ST_ROLE_DRIVER ? "{q} legs down: it fires only standing on them   [2] the gun   {c} camera   {u} out"
			: "{q} lowers its legs   {a} fires   {A} next mark of your side   [1] the wheel   {u} out");
		return;
	}
	switch (role)
	{
		case ST_ROLE_DRIVER:
		{
			formatex(title, charsmax(title), "%s: driver", g_veh_names[type]);
			formatex(text, charsmax(text), "{f} {b} drive   {l} {r} steer   {j} brake   %s   {c} camera   {u} out",
				type == ST_VEH_SUPPLY ? "[2] beside you" : "[2] the gun");
			hint(id, ST_HINT_DRIVER, now, title, text);
		}
		case ST_ROLE_GUNNER, ST_ROLE_GUN:
		{
			formatex(title, charsmax(title), "%s: gunner", g_veh_names[type]);
			hint(id, ST_HINT_GUNNER, now, title, "{a} fires, the mouse aims   [1] the wheel: a bot there changes places with you   {c} camera   {u} out");
		}
		case ST_ROLE_PASSENGER:
		{
			formatex(title, charsmax(title), "%s: passenger", g_veh_names[type]);
			hint(id, ST_HINT_RIDER, now, title, "[1] the wheel   [2] the gun   a bot in the seat changes places with you   {u} out");
		}
	}
}

/// Whether he sits at an MG Tower or an Anti-Tank Gun (mp.dll writes its man in the building's euser1).
bool:at_gun(id)
{
	new n = st_building_max();
	for (new b = 1; b <= n; b++)
	{
		new side, e, kind, bool:alive, bool:ready;
		if (st_building_info(b, side, e, kind, alive, ready) && alive && (kind == ST_BLD_MG_TOWER || kind == ST_BLD_ATGUN) && pev_valid(e) && pev(e, pev_euser1) == id)
		{
			return true;
		}
	}
	return false;
}

/// What there is to say to him now: the first that may be said.
hints_for(id, side, Float:now)
{
	new bool:alive = is_user_alive(id) != 0;
	if (!alive)
	{
		g_was_alive[id] = false;   // the goal's line and the respawn screen say what to do
		return;
	}
	if (!g_was_alive[id])
	{
		g_was_alive[id] = true;
		g_spawned[id] = now;
		g_gun[id] = 0;
	}
	if (g_seat_hint[id])
	{
		seat_hint(id, side, now);
		return;
	}
	new Float:o[3], Float:at[3], alone = now - g_spawned[id] > 4.0;
	pev(id, pev_origin, o);
	if (!alone || st_vehicle_seat(id) || at_gun(id))
	{
		return;   // he is still looking round, or drives, or sits at a gun
	}
	if (st_commander(side) == id && hint(id, ST_HINT_CHAIR, now, "You command", "At your Command Truck press {u}: the view from above, where you build, research and put marks for your side."))
	{
		return;
	}
	if (g_kind[id] != ST_GOAL_NONE && hint(id, ST_HINT_GOAL, now, "Your next goal", "The orange marker shows where to go. The line at the top says what to do there."))
	{
		return;
	}
	// ts_strategy says this to everybody as the play begins: here for whoever came after that
	if (g_card[id] > 0.0 && g_came[id] > g_play_from && st_win_rules() == ST_RULES_SCORE
		&& hint(id, ST_HINT_WIN, now, "How to win", "Run the enemy out of tickets: hold more zones than they do. Or destroy their Command Truck and every Barracks."))
	{
		return;
	}
	// his hands: a gun that had rounds and has none; a launcher and something to shoot it at
	new clip, ammo, mode, extra, w = ts_getuserwpn(id, clip, ammo, mode, extra);
	if (w > 0 && w == g_gun[id] && clip <= 0 && ammo <= 0
		&& hint(id, ST_HINT_EMPTY, now, "No rounds left", "An Armory of your side fills them up: press {u} at it. A Combat Engineer can hand you some too."))
	{
		return;
	}
	if (clip > 0 && ammo > 0 && w != 24 && w != 25 && w < 64)
	{
		g_gun[id] = w;
	}
	if (w == GD_LAUNCHER)
	{
		new n = min(st_vehicle_max(), ST_VEH_MAX);
		for (new h = 1; h <= n; h++)
		{
			new ent, type, vs, bool:up, crew, Float:hp, Float:most;
			if (st_vehicle_info(h, ent, type, vs, up, crew, hp, most) && up && St_IsFoe(side, vs) && pev_valid(ent) && st_side_sees_vehicle(side, h))
			{
				pev(ent, pev_origin, at);
				if (flat(o, at) < 2500.0 && hint(id, ST_HINT_ROCKET, now, "Enemy vehicle", "Your launcher is made for it. Its sides and its back are the thinnest: go round it."))
				{
					return;
				}
			}
		}
	}
	if ((pev(id, pev_iuser3) & GD_CAN_AIM) && hint(id, ST_HINT_AIM, now, "Aim your gun", "Hold {A}: closer view, truer rounds, less kick. You walk while you do. Firing at a run is for close by."))
	{
		return;
	}
	// Strategy's own movement (mp.dll, st_move)
	if (get_cvar_num("st_move") > 0)
	{
		if (g_kind[id] != ST_GOAL_NONE && flat(o, g_at[id]) > 1500.0
			&& hint(id, ST_HINT_SPRINT, now, "Sprint", "Hold {s} while you run: faster, for some seconds. You cannot fire meanwhile, and your gun needs a moment to come up."))
		{
			return;
		}
		if (now - g_spawned[id] > 45.0
			&& hint(id, ST_HINT_PRONE, now, "Lie down", "Press {q}: lying a gun is steadiest, crouched it is steadier than standing. {q}, {j} or {d} gets you up again."))
		{
			return;
		}
	}
	if (now - g_spawned[id] > 20.0 && st_kit_gadget(id) == ST_GADGET_DESIGNATOR && get_cvar_num("st_designator") > 0
		&& hint(id, ST_HINT_MARK, now, "You can mark targets", "Look at an enemy building or vehicle and press {g}: your side's artillery and the Orbital Lance can fire at the mark."))
	{
		return;
	}
	new kind = g_kind[id], Float:d = kind != ST_GOAL_NONE && (g_flags[id] & GD_PLACE) ? flat(o, g_at[id]) : 99999.0;
	if (g_src[id] == ST_GS_HERE && kind == ST_GOAL_CAPTURE
		&& hint(id, ST_HINT_RING, now, "You are taking a zone", "Stay inside the ring until it is yours. More of you take it faster; one enemy in it stops everything."))
	{
		return;
	}
	if (kind == ST_GOAL_DESTROY && d < 1500.0
		&& hint(id, ST_HINT_BARRED, now, "The zone is held by buildings", "While an enemy building stands in it nobody can take it. Rockets, vehicles' guns, grenades and charges bring them down."))
	{
		return;
	}
	if (kind == ST_GOAL_HEAL && d < 500.0
		&& hint(id, ST_HINT_HEAL, now, "Wounded near you", "Take the medpack in hand and press {a} close to him. {A} heals yourself."))
	{
		return;
	}
	if (kind == ST_GOAL_REPAIR && d < 700.0 && hint(id, ST_HINT_MEND, now, "Damaged near you", "Hold {u} on it, or {a} with the Sapper's Torch, until it is whole."))
	{
		return;
	}
	if (kind == ST_GOAL_BUILD && g_src[id] != ST_GS_CHAIR && d < 700.0
		&& hint(id, ST_HINT_FRAME, now, "A frame to build", "Everybody can build it up: hold {u} on it. Combat Engineers are three times as fast."))
	{
		return;
	}
	if (d > 3000.0 && kind != ST_GOAL_NONE)
	{
		new n = min(st_vehicle_max(), ST_VEH_MAX), text[150];
		for (new h = 1; h <= n; h++)
		{
			new ent, type, vs, bool:up, crew, Float:hp, Float:most;
			if (!st_vehicle_info(h, ent, type, vs, up, crew, hp, most) || !up || vs != side || type == ST_VEH_TRUCK || type == ST_VEH_WALKER || (crew & 1) || !pev_valid(ent) || type < 1
				|| type >= sizeof(g_veh_names))
			{
				continue;
			}
			pev(ent, pev_origin, at);
			if (flat(o, at) > 700.0)
			{
				continue;
			}
			formatex(text, charsmax(text), "A %s beside you has nobody at the wheel: {u} gets in. It is a long way on foot.", g_veh_names[type]);
			if (hint(id, ST_HINT_WHEELS, now, "Take a vehicle", text))
			{
				return;
			}
			break;
		}
	}
	if (now - g_spawned[id] > 40.0)
	{
		hint(id, ST_HINT_MENU, now, "The Strategy menu", "{m} opens it: the map, your class and guns, where you respawn, a vehicle to ask for.");
	}
}

/* ---- the clock ------------------------------------------------------------------------------------------------------------------ */

public tick()
{
	new goals = get_pcvar_num(g_cv_goal), bool:hints = get_pcvar_num(g_cv_hints) > 0;
	if ((goals <= 0 && !hints) || !playing())
	{
		g_play_from = 0.0;
		if (g_turn != -1)
		{
			g_turn = -1;
			for (new id = 1; id <= g_maxplayers && id < GD_IDS; id++)
			{
				drop(id);
				g_was_alive[id] = false;
				if (is_user_connected(id) && g_told[id])
				{
					tell(id);
				}
			}
		}
		return;
	}
	new Float:now = get_gametime();
	if (g_play_from <= 0.0)
	{
		g_play_from = now;
	}
	g_turn = (g_turn + 1) % 10;
	holders();
	if (g_turn == 0)
	{
		look(now);
	}
	for (new id = 1 + g_turn; id <= g_maxplayers && id < GD_IDS; id += 10)
	{
		if (!is_user_connected(id) || is_user_hltv(id))
		{
			continue;
		}
		new side = st_side(id), bool:bot = is_user_bot(id) != 0;
		if ((bot && goals != 2) || (!bot && !draws(id)))
		{
			continue;
		}
		if (!St_IsSide(side))
		{
			drop(id);
		}
		else
		{
			choose(id, side, now);
		}
		if (bot)
		{
			continue;
		}
		if (goals <= 0)
		{
			drop(id);
		}
		tell(id);
		if (hints && St_IsSide(side))
		{
			hints_for(id, side, now);
		}
	}
}

/* ---- for others ------------------------------------------------------------------------------------------------------------------ */

/// st_goal_on(id): his screen has a goal now (st_aicmdr leaves out its own suggestions then).
public nat_on(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id < GD_IDS && g_kind[id] != ST_GOAL_NONE;
}

/// st_goal_get(id, &source, &key, Float:at[3], title[], len, line[], len2): his goal's kind (ST_GOAL_*), 0 none.
public nat_get(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id >= GD_IDS)
	{
		return 0;
	}
	set_param_byref(2, g_src[id]);
	set_param_byref(3, g_key[id]);
	set_array_f(4, g_at[id], 3);
	set_string(5, g_title[id], get_param(6));
	set_string(7, g_line[id], get_param(8));
	return g_kind[id];
}

public cmd_goals(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	for (new p = 1; p <= g_maxplayers && p < GD_IDS; p++)
	{
		if (is_user_connected(p) && g_kind[p] != ST_GOAL_NONE)
		{
			new name[32], Float:o[3];
			get_user_name(p, name, charsmax(name));
			pev(p, pev_origin, o);
			console_print(id, "  %-24s side %d  %s (%s), why %d, %d units, %d s, %d changes", name, st_side(p), g_title[p], g_line[p], g_src[p], floatround(flat(o, g_at[p])),
				floatround(get_gametime() - g_since[p]), g_changes[p]);
		}
	}
	return PLUGIN_HANDLED;
}
