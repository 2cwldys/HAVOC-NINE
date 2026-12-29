/*
 * st_mines.sma -- STRATEGY: anti-tank mines, research 18 (docs\STRATEGY.txt 8.14, st_tech_mines), on ts_strategy.
 *
 * LAYING. A Combat Engineer: "Lay a mine" in the Build tab, .mine or the command st_mine: he stands still for st_mine_time seconds and a
 * mine lies one step in front of him, st_mine_cost credits from the side's pool, at most st_mine_max standing a side. Level ground, clear
 * of other mines and of either side's base, never on a building.
 *
 * GOING OFF. The other side's vehicle over it: st_mine_damage to the belly, which wears the rear plates. Men, his own side's vehicles and a
 * helicopter in the air do not set it off. An explosion beside it does, so shells and grenades clear a field.
 *
 * WHAT THE AI'S DRIVERS KNOW (st_ai_mines 1). Once a second: a mine that somebody of another side has within st_mine_see and in a clear line is known
 * to that side from then on (pev iuser1, 1 << side), and the pilots of its vehicles go round it (reTS). The bots lay by the same command, as anybody.
 *
 * SEEN. By its own side always; by the other side only from st_mine_see units (reTS client.cpp's AddToFullPack reads iuser4 MN_HIDE, team
 * and fuser4). An Engineer of either side lifts it with the same command beside it; his own side's gives the credits back.
 *
 * ONLY IN STRATEGY. Off a Strategy map nothing is precached. ASCII only. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <tsm_api>
#include <st_api>
#include <st_dev>
#include <st_kits>
#include <st_menu>
#include <st_side>

#define MN_MAX      64           // mines on the map at once
#define MN_SLOTS    129
#define MN_TICK     0.1
#define MN_TASK     75601
#define MN_HEALTH   10000.0      // a blast is read from what is gone of it
#define MN_BLAST    20.0         // as much splash as sets it off
#define MN_HIDE     1296649797   // 'MINE' (reTS: H9_SEEN_NEAR)
#define MN_REACH    90.0         // how near an Engineer lifts one
#define MN_ARM      2.0          // seconds after it is laid

new const g_model[][] = { "models/h9/strategy/st_mine.mdl", "models/h9/strategy/st_charge.mdl" };
new const g_snd_lay[] = "buttons/latchunlocked1.wav";
new const g_snd_arm[] = "buttons/blip1.wav";
// half the body of each vehicle type ST_VEH_* (reTS h9_vehicle_calc.h's length and width); the walker's feet
new const Float:g_half[ST_VEH_TYPES + 1][2] = { {0.0, 0.0}, {150.0, 85.0}, {150.0, 75.0}, {175.0, 63.0}, {106.0, 54.0}, {180.0, 65.0}, {60.0, 45.0}, {34.0, 34.0}, {60.0, 45.0}, {175.0, 63.0}, {60.0, 45.0} };

new g_cv_on, g_cv_cost, g_cv_max, g_cv_damage, g_cv_see, g_cv_time;
new bool:g_ready, bool:g_have_st = true, bool:g_have_veh = true;
new g_mdl, g_spr_boom, g_maxplayers;

new g_ent[MN_MAX], g_mside[MN_MAX], g_by[MN_MAX], g_paid[MN_MAX];
new Float:g_at[MN_MAX][3], Float:g_live_at[MN_MAX];
new g_count[ST_SIDES + 1];
new g_cv_know, Float:g_look_at;

// a man at work: 0 none, 1 laying, 2 lifting (g_what the mine)
new g_work[MN_SLOTS], g_what[MN_SLOTS];
new Float:g_from[MN_SLOTS], Float:g_stand[MN_SLOTS][3];

public plugin_natives()
{
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (equal(name, "st_vehicle_", 11))
	{
		g_have_veh = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_menu_", 8))
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3) || equal(name, "tsm_", 4))
	{
		g_have_st = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	new map[40];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6))
	{
		return;
	}
	g_mdl = file_exists(g_model[0], true) ? 0 : 1;
	if (!file_exists(g_model[g_mdl], true))
	{
		return;
	}
	precache_model(g_model[g_mdl]);
	g_spr_boom = precache_model("sprites/zerogxplode.spr");
	precache_sound(g_snd_lay);
	precache_sound(g_snd_arm);
	g_ready = true;
}

public plugin_init()
{
	register_plugin("ST Mines", "0.1", "HAVOC 9");
	g_cv_on = register_cvar("st_tech_mines", "1");        // 0: the research is not offered and nobody lays one
	g_cv_cost = register_cvar("st_mine_cost", "60");      // credits from the side's pool
	g_cv_max = register_cvar("st_mine_max", "10");        // standing at once, a side
	g_cv_damage = register_cvar("st_mine_damage", "400"); // to the vehicle that runs over it
	g_cv_see = register_cvar("st_mine_see", "300");       // units from which the other side sees it
	g_cv_time = register_cvar("st_mine_time", "2.5");     // seconds to lay or lift one
	g_cv_know = register_cvar("st_ai_mines", "1");         // 1: a side's AI drivers go round the mines one of its people saw (st_aicmdr, st_duty: and more)
	g_maxplayers = get_maxplayers();
	if (!g_ready)
	{
		return;
	}
	register_clcmd("st_mine", "cmd_mine", -1, "- a Combat Engineer lays a mine, or lifts the one beside him");
	register_clcmd("say .mine", "cmd_mine");
	register_clcmd("say_team .mine", "cmd_mine");
	register_concmd("amx_st_mines", "cmd_list", ADMIN_CFG, " [clear] - the mines on the map");
	set_task(MN_TICK, "task_tick", MN_TASK, _, _, "b");
}

bool:active()
{
	return g_ready && g_have_st && st_active() && get_pcvar_num(g_cv_on) != 0;
}

bool:is_engineer(id)
{
	new c = tsm_class_of(id);
	return c > 0 && c == tsm_class_of_perk(TSM_PERK_ENGINEER);
}

/* ---- the mines ------------------------------------------------------------------------------------------------------------------- */

drop(i)
{
	if (g_ent[i] && pev_valid(g_ent[i]))
	{
		engfunc(EngFunc_RemoveEntity, g_ent[i]);
	}
	if (g_ent[i])
	{
		g_count[g_mside[i]]--;
	}
	g_ent[i] = 0;
}

clear_all()
{
	for (new i = 0; i < MN_MAX; i++)
	{
		if (g_ent[i])
		{
			drop(i);
		}
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		g_work[id] = 0;
	}
}

public st_match_start()
{
	clear_all();
}

public st_match_won(winner, reasons)
{
	clear_all();
}

public client_disconnected(id)
{
	g_work[id] = 0;
	for (new i = 0; i < MN_MAX; i++)
	{
		if (g_by[i] == id)
		{
			g_by[i] = 0;   // it stays, nobody's kill
		}
	}
}

/// The mine nearest a player within reach, -1 none: any side's he can see.
near_mine(id)
{
	new Float:p[3], Float:best = MN_REACH, at = -1;
	pev(id, pev_origin, p);
	for (new i = 0; i < MN_MAX; i++)
	{
		if (g_ent[i])
		{
			new Float:d = get_distance_f(p, g_at[i]);
			if (d < best)
			{
				best = d;
				at = i;
			}
		}
	}
	return at;
}

deny(id, const text[])
{
	st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Mine", "", "%s", text);
}

/// Where a mine of his would lie: the ground a step ahead. False with why.
bool:spot(id, side, Float:at[3], Float:ang[3], why[], len)
{
	new Float:p[3], Float:v[3], Float:a[3], Float:b[3], Float:n[3];
	pev(id, pev_origin, p);
	pev(id, pev_v_angle, v);
	v[0] = 0.0;
	v[2] = 0.0;
	engfunc(EngFunc_MakeVectors, v);
	global_get(glb_v_forward, n);
	for (new k = 0; k < 3; k++)
	{
		a[k] = p[k] + n[k] * 44.0;
	}
	engfunc(EngFunc_TraceLine, p, a, IGNORE_MONSTERS, id, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	if (frac < 1.0)
	{
		copy(why, len, "Something is in the way.");
		return false;
	}
	b = a;
	b[2] -= 80.0;
	engfunc(EngFunc_TraceLine, a, b, IGNORE_MONSTERS, id, 0);
	get_tr2(0, TR_flFraction, frac);
	get_tr2(0, TR_vecPlaneNormal, n);
	if (frac >= 1.0 || n[2] < 0.8 || get_tr2(0, TR_pHit) > 0)
	{
		copy(why, len, "A mine needs open, level ground.");
		return false;
	}
	get_tr2(0, TR_vecEndPos, at);
	if (engfunc(EngFunc_PointContents, at) == CONTENTS_WATER)
	{
		copy(why, len, "Not in the water.");
		return false;
	}
	for (new i = 0; i < MN_MAX; i++)
	{
		if (g_ent[i] && get_distance_f(at, g_at[i]) < 110.0)
		{
			copy(why, len, "Too near another mine.");
			return false;
		}
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		new Float:base[3], Float:yaw, Float:bar[4], Float:radius;
		if (st_base_info(s, base, yaw, bar, radius))
		{
			if (radius <= 0.0)
			{
				radius = 1200.0;
			}
			if (get_distance_f(at, base) < radius)
			{
				copy(why, len, s == side ? "Not in your own base: your vehicles come out here." : "Not inside the enemy's base.");
				return false;
			}
		}
	}
	// it lies along the slope, turned as he stands
	ang[0] = floatatan2(n[0] * floatcos(v[1], degrees) + n[1] * floatsin(v[1], degrees), n[2], degrees) * -1.0;
	ang[1] = v[1];
	ang[2] = floatatan2(n[0] * floatsin(v[1], degrees) - n[1] * floatcos(v[1], degrees), n[2], degrees);
	return true;
}

/// Whether he may lay one now, but for the place.
bool:may_lay(id, side, why[], len)
{
	if (!is_engineer(id))
	{
		copy(why, len, "Only a Combat Engineer lays mines.");
	}
	else if (!st_research_done(side, ST_RES_MINES))
	{
		copy(why, len, "Your side has not researched Mines.");
	}
	else if (g_count[side] >= get_pcvar_num(g_cv_max))
	{
		formatex(why, len, "Your side has all its %d mines out.", get_pcvar_num(g_cv_max));
	}
	else if (st_pool_get(side) < get_pcvar_num(g_cv_cost) + st_reserve_now())
	{
		formatex(why, len, "A mine costs %d credits: your side is short.", get_pcvar_num(g_cv_cost));
	}
	else
	{
		return true;
	}
	return false;
}

public cmd_mine(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	start(id);
	return PLUGIN_HANDLED;
}

start(id)
{
	new side = st_side(id);
	if (!is_user_alive(id) || !St_IsSide(side) || st_phase() != ST_PHASE_PLAY || g_work[id])
	{
		return;
	}
	if ((pev(id, pev_flags) & FL_ONGROUND) == 0 || (g_have_veh && st_vehicle_seat(id) > 0))
	{
		deny(id, "Stand on the ground.");
		return;
	}
	new why[96], i = near_mine(id);
	if (i >= 0)
	{
		if (!is_engineer(id))
		{
			deny(id, "Only a Combat Engineer lifts mines.");
			return;
		}
		g_work[id] = 2;
		g_what[id] = g_ent[i];
	}
	else
	{
		new Float:at[3], Float:ang[3];
		if (!may_lay(id, side, why, charsmax(why)) || !spot(id, side, at, ang, why, charsmax(why)))
		{
			deny(id, why);
			return;
		}
		g_work[id] = 1;
	}
	g_from[id] = get_gametime();
	pev(id, pev_origin, g_stand[id]);
}

/// His work a tick on: done after st_mine_time, given up when he moves off, dies or fires.
work(id, Float:now)
{
	new Float:p[3];
	new side = st_side(id);
	new Float:most = floatmax(get_pcvar_float(g_cv_time), 0.1);
	pev(id, pev_origin, p);
	if (!is_user_alive(id) || side < 1 || get_distance_f(p, g_stand[id]) > 24.0 || (pev(id, pev_button) & IN_ATTACK))
	{
		g_work[id] = 0;
		st_notify_progress(id, ST_LIVE_BUILD, ST_NK_DEMOLITION, ST_NL_INFO, -1, 0.1, "");
		return;
	}
	if (now - g_from[id] < most)
	{
		st_notify_progress(id, ST_LIVE_BUILD, ST_NK_DEMOLITION, ST_NL_INFO, floatround((now - g_from[id]) / most * 1000.0), 0.4,
			g_work[id] == 1 ? "Laying a mine" : "Lifting the mine");
		return;
	}
	new what = g_work[id];
	g_work[id] = 0;
	st_notify_progress(id, ST_LIVE_BUILD, ST_NK_DEMOLITION, ST_NL_INFO, -1, 0.1, "");
	if (what == 2)
	{
		for (new i = 0; i < MN_MAX; i++)
		{
			if (g_ent[i] && g_ent[i] == g_what[id])
			{
				if (g_mside[i] == side)
				{
					st_pool_add(side, g_paid[i]);
				}
				st_notify(id, ST_NK_DEMOLITION, ST_NF_PERSONAL | ST_NF_GOOD, side, "Mine lifted", "", "%s mine lifted.", g_mside[i] == side ? "Your side's" : "An enemy");
				emit_sound(id, CHAN_ITEM, g_snd_lay, VOL_NORM, ATTN_NORM, 0, 90);
				drop(i);
				return;
			}
		}
		return;
	}
	lay(id, side);
}

lay(id, side)
{
	new why[96], Float:at[3], Float:ang[3], i = -1;
	for (new k = 0; k < MN_MAX && i < 0; k++)
	{
		if (!g_ent[k])
		{
			i = k;
		}
	}
	if (!may_lay(id, side, why, charsmax(why)) || !spot(id, side, at, ang, why, charsmax(why)) || i < 0)
	{
		deny(id, i < 0 ? "No more mines on this map." : why);
		return 0;
	}
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (!pev_valid(ent))
	{
		return 0;
	}
	g_paid[i] = max(get_pcvar_num(g_cv_cost), 0);
	st_pool_add(side, -g_paid[i]);
	set_pev(ent, pev_classname, "st_mine");
	engfunc(EngFunc_SetModel, ent, g_model[g_mdl]);
	set_pev(ent, pev_movetype, MOVETYPE_NONE);
	set_pev(ent, pev_solid, SOLID_NOT);
	set_pev(ent, pev_team, side);
	set_pev(ent, pev_skin, side);
	set_pev(ent, pev_angles, ang);
	set_pev(ent, pev_takedamage, 1.0);
	set_pev(ent, pev_health, MN_HEALTH);
	set_pev(ent, pev_iuser4, MN_HIDE);
	set_pev(ent, pev_fuser4, floatmax(get_pcvar_float(g_cv_see), 0.0));
	engfunc(EngFunc_SetOrigin, ent, at);
	g_ent[i] = ent;
	g_mside[i] = side;
	g_by[i] = id;
	g_at[i] = at;
	g_live_at[i] = get_gametime() + MN_ARM;
	g_count[side]++;
	emit_sound(ent, CHAN_ITEM, g_snd_lay, VOL_NORM, ATTN_NORM, 0, PITCH_NORM);
	st_notify(id, ST_NK_DEMOLITION, ST_NF_PERSONAL | ST_NF_GOOD, side, "Mine laid", "", "Mine laid: %d of %d out.", g_count[side], get_pcvar_num(g_cv_max));
	return ent;
}

/// It goes off: under `veh` (0: a blast beside it did it).
burst(i, veh)
{
	new ent = g_ent[i], by = g_by[i], side = g_mside[i], Float:at[3];
	at = g_at[i];
	at[2] += 8.0;
	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, at, 0);
	write_byte(TE_EXPLOSION);
	engfunc(EngFunc_WriteCoord, at[0]);
	engfunc(EngFunc_WriteCoord, at[1]);
	engfunc(EngFunc_WriteCoord, at[2] + 30.0);
	write_short(g_spr_boom);
	write_byte(25);
	write_byte(16);
	write_byte(0);
	message_end();
	g_ent[i] = 0;      // off the table first: its own blow may come back here
	g_count[side]--;
	set_pev(ent, pev_takedamage, 0.0);
	if (veh && pev_valid(veh))
	{
		new Float:under[3];
		pev(veh, pev_origin, under);
		under[2] -= 20.0;
		set_pev(ent, pev_origin, under);   // the belly: straight below its middle, the rear plates (reTS HitFacing)
		if (!is_user_connected(by) || st_side(by) != side)
		{
			by = ent;
		}
		ExecuteHamB(Ham_TakeDamage, veh, ent, by, get_pcvar_float(g_cv_damage), DMG_BLAST);
		if (by != ent)
		{
			st_notify(by, ST_NK_DEMOLITION, ST_NF_PERSONAL | ST_NF_GOOD, side, "Mine", "", "Your mine caught an enemy vehicle.");
		}
	}
	engfunc(EngFunc_RemoveEntity, ent);
}

/// Whether somebody sees a mine from where he is: the way a person has it, from st_mine_see units and with nothing between.
bool:sees(e, i)
{
	new Float:eye[3], Float:ofs[3], Float:to[3], Float:frac, skip = e;
	pev(e, pev_origin, eye);
	pev(e, pev_view_ofs, ofs);
	eye[2] += ofs[2];
	to = g_at[i];
	to[2] += 8.0;
	if (e <= g_maxplayers && g_have_veh)
	{
		new veh = st_vehicle_seat(e);
		skip = veh > 0 ? veh : e;
		eye[2] += veh > 0 ? 60.0 : 0.0;
	}
	engfunc(EngFunc_TraceLine, eye, to, IGNORE_MONSTERS, skip, 0);
	get_tr2(0, TR_flFraction, frac);
	return frac >= 0.97;
}

/// Once a second while mines lie about: those that somebody of another side sees now are known to his side.
look()
{
	new Float:reach = floatmax(get_pcvar_float(g_cv_see), 0.0), list[160], Float:o[3];
	for (new side = 1; side <= St_Sides(); side++)
	{
		new n = st_units_list(side, list, 128, ST_UNIT_SOLDIER);
		for (new p = 1; p <= g_maxplayers && n < sizeof list; p++)
		{
			if (is_user_alive(p) && st_side(p) == side)
			{
				list[n++] = p;
			}
		}
		for (new k = 0; k < n; k++)
		{
			if (!pev_valid(list[k]))
			{
				continue;
			}
			pev(list[k], pev_origin, o);
			for (new i = 0; i < MN_MAX; i++)
			{
				if (!g_ent[i] || !St_IsFoe(side, g_mside[i]) || floatabs(o[0] - g_at[i][0]) > reach || floatabs(o[1] - g_at[i][1]) > reach || !pev_valid(g_ent[i]))
				{
					continue;
				}
				new known = pev(g_ent[i], pev_iuser1);
				if (!(known & (1 << side)) && get_distance_f(o, g_at[i]) <= reach && sees(list[k], i))
				{
					set_pev(g_ent[i], pev_iuser1, known | (1 << side));
				}
			}
		}
	}
}

public task_tick()
{
	if (!g_have_st)
	{
		return;
	}
	new Float:now = get_gametime();
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_work[id])
		{
			if (is_user_connected(id))
			{
				work(id, now);
			}
			else
			{
				g_work[id] = 0;
			}
		}
	}
	new out = 0;
	for (new s = 1; s <= St_Sides(); s++)
	{
		out += g_count[s];
	}
	if (!out)
	{
		return;
	}
	if (now >= g_look_at || g_look_at > now + 2.0)
	{
		g_look_at = now + 1.0;
		if (get_pcvar_num(g_cv_know))
		{
			look();
		}
	}
	new veh[ST_VEH_MAX], n = g_have_veh ? st_vehicle_list(0, veh, sizeof veh) : 0;
	new Float:org[3], Float:ang[3], Float:vel[3], Float:hp;
	for (new i = 0; i < MN_MAX; i++)
	{
		if (!g_ent[i])
		{
			continue;
		}
		if (!pev_valid(g_ent[i]))
		{
			g_ent[i] = 0;
			g_count[g_mside[i]]--;
			continue;
		}
		pev(g_ent[i], pev_health, hp);
		if (hp < MN_HEALTH - MN_BLAST)
		{
			burst(i, 0);
			continue;
		}
		if (now < g_live_at[i])
		{
			continue;
		}
		for (new v = 0; v < n; v++)
		{
			new ent = veh[v];
			if (!pev_valid(ent))
			{
				continue;
			}
			new side = pev(ent, pev_team);
			if (side == g_mside[i] || side < 1)
			{
				continue;
			}
			pev(ent, pev_origin, org);
			new Float:dx = g_at[i][0] - org[0], Float:dy = g_at[i][1] - org[1], Float:dz = g_at[i][2] - org[2];
			if (floatabs(dx) > 260.0 || floatabs(dy) > 260.0 || floatabs(dz) > 48.0)
			{
				continue;
			}
			new handle = st_vehicle_of(ent), type, s, bool:alive, crew, Float:h, Float:m, e;
			if (!handle || !st_vehicle_info(handle, e, type, s, alive, crew, h, m) || !alive || type < 1 || type > ST_VEH_TYPES)
			{
				continue;
			}
			pev(ent, pev_angles, ang);
			pev(ent, pev_velocity, vel);
			new Float:c = floatcos(ang[1], degrees), Float:sn = floatsin(ang[1], degrees);
			new Float:run = floatabs(vel[0] * c + vel[1] * sn) * MN_TICK * 0.5;   // what it covers between two looks
			if (floatabs(dx * c + dy * sn) <= g_half[type][0] + run && floatabs(dy * c - dx * sn) <= g_half[type][1])
			{
				burst(i, ent);
				break;
			}
		}
	}
}

/* ---- the window and the context menu ----------------------------------------------------------------------------------------------- */

lay_row(id, side, bool:gap)
{
	new why[96], note[34];
	formatex(note, charsmax(note), "%c%d  %d of %d", 0xA2, get_pcvar_num(g_cv_cost), g_count[side], get_pcvar_num(g_cv_max));
	new bool:may = may_lay(id, side, why, charsmax(why));
	if (!st_research_done(side, ST_RES_MINES))
	{
		copy(note, charsmax(note), "Needs Mines");
	}
	st_menu_row((may ? STM_ON : 0) | (gap ? STM_GAP : 0), "Lay a mine", note, may ? "One step ahead of you: only an enemy vehicle sets it off." : why, "mn_lay");
}

public st_menu_build(id, tab, page)
{
	if (!active() || tab != ST_TAB_BUILD || !is_user_alive(id) || !is_engineer(id) || (st_is_commander(id) && page != 1))
	{
		return;
	}
	lay_row(id, st_side(id), true);
}

public st_menu_ctx(id, ent, kind)
{
	if (!active() || kind != ST_CTX_ZONE || !is_user_alive(id) || !is_engineer(id))
	{
		return;
	}
	if (near_mine(id) >= 0)
	{
		st_menu_row(STM_ON, "Lift the mine", "", "", "mn_lay");
	}
	else if (st_research_done(st_side(id), ST_RES_MINES))
	{
		lay_row(id, st_side(id), false);
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (active() && equal(action, "mn_lay"))
	{
		st_menu_close(id);
		start(id);
	}
}

public cmd_list(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	if (equali(arg, "clear") && !St_DevAccess(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	if (equali(arg, "clear"))
	{
		clear_all();
	}
	console_print(id, "[ST] mines: %d and %d out, at most %d a side, %s.", g_count[1], g_count[2], get_pcvar_num(g_cv_max), g_model[g_mdl]);
	for (new i = 0; i < MN_MAX; i++)
	{
		if (g_ent[i])
		{
			console_print(id, "  side %d at %.0f %.0f %.0f by %d", g_mside[i], g_at[i][0], g_at[i][1], g_at[i][2], g_by[i]);
		}
	}
	return PLUGIN_HANDLED;
}
