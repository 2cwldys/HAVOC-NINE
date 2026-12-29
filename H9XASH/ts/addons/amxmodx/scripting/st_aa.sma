/*
 * st_aa.sma -- STRATEGY: anti-air, research 19 (docs\STRATEGY.txt 8.15, st_tech_aa), on ts_strategy: the rocket launcher's lock.
 *
 * THE LOCK. A man on foot with the rocket launcher in his hands, his side's research done: he holds his sight on an enemy helicopter he can
 * see, within st_aa_range, for st_aa_heavy_lock seconds; from then on the next rocket he fires goes after it (reTS: h9_rocket_seek), while he
 * keeps it. That rocket spends the lock: the others of the salvo fly straight, and he holds his sight on it as long again. Its crew is warned (h9_veh_lock). Losing sight of it, its flares, or looking away ends the lock. Without the research the launcher
 * fires straight, as ever.
 *
 * THE MISSILE (reTS, the towers' too: h9_veh_missile <vehicle> <x> <y> <z> <the tower> [player]) does st_aa_damage: two bring down a
 * transport, three a gunship. Flares draw it off.
 *
 * ONLY IN STRATEGY. ASCII only. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <fakemeta>
#include <tsfun>
#include <tsm_api>
#include <st_api>
#include <h9_ai_sight>   // a bot sees no farther than a player could through haze and weather
#include <st_kits>
#include <st_side>

#define AA_TICK     0.1
#define AA_TASK     75651
#define AA_SLOTS    129
#define AA_LAUNCHER 41        // TS's weapon id of the rocket launcher
#define AA_MECH     9         // tsm_class9: its launcher has no lock
#define AA_LARGE    1.3        // a helicopter is made out this much farther than a man (reTS h9_vehicle_drive.h SIGHT_LARGE)
#define AA_CONE     0.9945    // the cosine of 6 degrees: how near his sight it must be
#define AA_FLARES   32        // the vehicle's vuser2.y bit: in its own flares

new g_cv_on, g_cv_tech, g_cv_lock, g_cv_range;
new bool:g_have_st = true, bool:g_have_veh = true;
new bool:g_map, g_maxplayers;
new g_target[AA_SLOTS];          // the helicopter he is on, 0 none
new Float:g_since[AA_SLOTS];
new Float:g_beep[AA_SLOTS];
new bool:g_spent[AA_SLOTS];      // a rocket went with his lock (h9_rocket_spent)

native st_av_light(id);            // st_antiveh: the launcher he carries is the light one, which does not lock
new bool:g_have_light = true;

public plugin_natives()
{
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (equal(name, "st_av_light"))
	{
		g_have_light = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_vehicle_", 11))
	{
		g_have_veh = false;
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
	g_map = equali(map, "h9_st_", 6) != 0;
	if (g_map)
	{
		precache_sound("buttons/blip1.wav");
		precache_sound("buttons/blip2.wav");
	}
}

public plugin_init()
{
	register_plugin("ST Anti-Air", "0.1", "HAVOC 9");
	g_cv_on = register_cvar("st_aa", "1");                 // 0: nothing locks on to a helicopter
	g_cv_tech = register_cvar("st_tech_aa", "1");          // 0: the research is not offered
	g_cv_lock = register_cvar("st_aa_heavy_lock", "1.5");  // seconds the launcher needs; 0: it has no lock
	g_cv_range = register_cvar("st_aa_range", "6000");     // units, a launcher's and a tower's
	register_cvar("st_aa_lock_time", "2.0");               // seconds a tower needs (st_build)
	register_cvar("st_aa_damage", "800");                  // a missile's (reTS)
	register_cvar("st_heli_flares", "2");                  // charges a helicopter carries (reTS)
	register_cvar("st_heli_flare_time", "20");             // seconds for one to come back (reTS)
	register_srvcmd("h9_rocket_spent", "srv_spent");       // mp.dll: h9_rocket_spent <player>, a rocket of his went with the lock
	g_maxplayers = get_maxplayers();
	if (g_map)
	{
		set_task(AA_TICK, "task_tick", AA_TASK, _, _, "b");
	}
}

public client_disconnected(id)
{
	g_target[id] = 0;
	g_spent[id] = false;
}

public srv_spent()
{
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	new id = str_to_num(arg);
	if (id >= 1 && id <= g_maxplayers)
	{
		g_spent[id] = true;
	}
	return PLUGIN_HANDLED;
}

/// Whether he holds a launcher that may lock.
bool:armed(id)
{
	new side = st_side(id);
	if (!St_IsSide(side) || !st_research_done(side, ST_RES_ANTIAIR) || tsm_class_of(id) == AA_MECH || st_vehicle_seat(id) > 0)
	{
		return false;
	}
	new clip, ammo, mode, extra;
	return ts_getuserwpn(id, clip, ammo, mode, extra) == AA_LAUNCHER && !(g_have_light && st_av_light(id));
}

/// The helicopter or the gunship (the entity carries its ST_VEH_* type).
bool:flyer(ent)
{
	new type = pev(ent, pev_iuser1);
	return type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL;
}

/// A helicopter he can lock on to: an enemy's, whole, out of its flares, in range and in sight. dot: how near his sight, as a cosine.
bool:can_lock(id, ent, const Float:eye[3], const Float:fwd[3], Float:range, &Float:dot)
{
	new Float:mid[3], Float:v[3], Float:to[3];
	if (!pev_valid(ent) || !flyer(ent) || pev(ent, pev_iuser3) || pev(ent, pev_team) == st_side(id) || pev(ent, pev_team) < 1)
	{
		return false;
	}
	pev(ent, pev_vuser2, v);
	if (floatround(v[1]) & AA_FLARES)
	{
		return false;
	}
	pev(ent, pev_origin, mid);
	mid[2] += 75.0;
	xs_sub(mid, eye, to);
	new Float:far = vector_length(to);
	if (far > range || far < 1.0 || (is_user_bot(id) && !H9_SightReach(H9_SightOf() * AA_LARGE, far)))
	{
		return false;
	}
	dot = (to[0] * fwd[0] + to[1] * fwd[1] + to[2] * fwd[2]) / far;
	if (dot < AA_CONE)
	{
		return false;
	}
	new Float:frac;
	engfunc(EngFunc_TraceLine, eye, mid, IGNORE_MONSTERS, id, 0);
	get_tr2(0, TR_flFraction, frac);
	return frac >= 1.0 || get_tr2(0, TR_pHit) == ent;
}

xs_sub(const Float:a[3], const Float:b[3], Float:out[3])
{
	out[0] = a[0] - b[0];
	out[1] = a[1] - b[1];
	out[2] = a[2] - b[2];
}

public task_tick()
{
	new Float:need = get_pcvar_float(g_cv_lock);
	if (!g_have_st || !g_have_veh || !get_pcvar_num(g_cv_on) || !get_pcvar_num(g_cv_tech) || need <= 0.0 || !st_active() || st_phase() != ST_PHASE_PLAY)
	{
		return;
	}
	new list[ST_VEH_MAX], heli[ST_VEH_MAX], n = st_vehicle_list(0, list, sizeof list), nh;
	for (new i = 0; i < n; i++)
	{
		if (pev_valid(list[i]) && flyer(list[i]))
		{
			heli[nh++] = list[i];
		}
	}
	if (!nh)
	{
		return;
	}
	new Float:now = get_gametime(), Float:range = get_pcvar_float(g_cv_range);
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_alive(id) || !armed(id))
		{
			g_target[id] = 0;
			continue;
		}
		new Float:eye[3], Float:ofs[3], Float:ang[3], Float:fwd[3];
		pev(id, pev_origin, eye);
		pev(id, pev_view_ofs, ofs);
		pev(id, pev_v_angle, ang);
		eye[0] += ofs[0];
		eye[1] += ofs[1];
		eye[2] += ofs[2];
		angle_vector(ang, ANGLEVECTOR_FORWARD, fwd);
		new best, Float:most = AA_CONE, Float:dot;
		for (new i = 0; i < nh; i++)
		{
			if (can_lock(id, heli[i], eye, fwd, range, dot))
			{
				if (heli[i] == g_target[id])
				{
					best = heli[i];   // the one he is on, while he may
					break;
				}
				if (dot >= most)
				{
					most = dot;
					best = heli[i];
				}
			}
		}
		if (g_spent[id] || best != g_target[id])
		{
			g_spent[id] = false;
			g_since[id] = now;
			server_cmd("h9_rocket_seek %d 0", id);
		}
		if (best != g_target[id])
		{
			if (g_target[id])
			{
				st_notify_progress(id, ST_LIVE_STRIKE, ST_NK_VEHICLE, ST_NL_INFO, -1, 0.1, "");
			}
			g_target[id] = best;
			g_beep[id] = 0.0;
		}
		if (!best)
		{
			continue;
		}
		new Float:share = floatmin((now - g_since[id]) / need, 1.0);
		server_cmd("h9_veh_lock %d %.2f", best, share);
		new bool:locked = share >= 1.0;
		if (locked)
		{
			server_cmd("h9_rocket_seek %d %d", id, best);
		}
		if (is_user_bot(id))
		{
			continue;
		}
		st_notify_progress(id, ST_LIVE_STRIKE, ST_NK_VEHICLE, locked ? (ST_NL_INFO | ST_NF_GOOD) : ST_NL_WARN, floatround(share * 1000.0), 0.35,
			locked ? "LOCKED: fire" : "Locking on");
		if (now >= g_beep[id])
		{
			g_beep[id] = now + (locked ? 0.2 : 0.45);
			client_cmd(id, "spk buttons/%s", locked ? "blip2" : "blip1");
		}
	}
}
