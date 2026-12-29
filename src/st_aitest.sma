/*
 * st_aitest.amxx -- STRATEGY's AI commander against itself (docs\STRATEGY.txt 3.8): whole matches with nobody on the server, for testing.
 *
 *   amx_st_ai_match [matches] [economy] [minutes]    plays so many matches (1), every income tick times economy (1), each ended as a
 *                                                    draw after so many minutes (90)
 *   amx_st_ai_match stop                             the running match ends as a draw and no more begin
 *
 * ts_matchmode keeps the bots off the sides while no person is on one, and ends a match whose side has nobody. Rather than change it, this
 * puts two umpires in: fake clients without the bot's flag, one a side, which the match mode counts as people. They stand outside the
 * fight (no body, no damage, not drawn) and go when the last match is over. They take two of the server's slots while it runs.
 *
 * The log is st_aicmdr's (logs\st_ai): its decisions, and from here a line a minute (zones, credits, buildings, men, vehicles, the server's
 * frame time), every stall, and a summary of each match. The same summary goes to the console of whoever began it.
 *
 * Off by itself: nothing here runs until the command. GPLv3, as the rest of the plugins (LICENSE.md).
 */
#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <tsm_api>
#include <st_api>
#include <st_side>

#pragma semicolon 1

#define TT_TASK   77410
#define TT_STALL  240      // seconds without a zone, a building or an operation begun: a stall

enum
{
	TT_OFF = 0,
	TT_SEATS,       // the umpires come in and take their sides
	TT_BEGIN,       // the match is asked for
	TT_PLAY,
	TT_OVER
};

new g_cv_running;
new g_state, g_left, g_done, g_economy = 1, g_minutes = 90;
new g_ump[ST_SIDES + 1];
new Float:g_since;
new bool:g_adding;
new g_favour;                    // the side whose income alone is multiplied, 0 both
new g_logwas;
new g_win[3];
// this match
#define DC_BOT 0
#define DC_PERSON 1
#define DC_SOLDIER 2
#define DC_NEUTRAL 3
#define DC_TOWER 4
#define DC_SEAT 5
#define DC_MUTANT 6   // a roaming one
#define DC_ZONEMUT 7  // a mutant that stands guard in a neutral zone
#define DC_OTHER 8
#define DC_KINDS 9
new g_built[ST_SIDES + 1], g_lost[ST_SIDES + 1], g_vbuilt[ST_SIDES + 1], g_vlost[ST_SIDES + 1], g_zones_most[ST_SIDES + 1], g_kills[ST_SIDES + 1], g_stalls;
new g_resp[ST_SIDES + 1], g_respbad[ST_SIDES + 1], g_age[130];   // respawns, those whose body overlapped something solid two seconds later, and each one's seconds alive
new g_mword[130], g_mmates[130], g_malone[ST_SIDES + 1][2];      // each player's order and friends within 900 units a second ago; deaths by roaming mutants alone, with friends near
new g_burn[ST_SIDES + 1][2], g_low[ST_SIDES + 1], Float:g_thp[ST_SIDES + 1], Float:g_bhp[ST_MAX_BUILDINGS + 1];   // seconds a side's truck and its barracks were losing health, the truck's lowest percent
new g_died[ST_SIDES + 1][DC_KINDS], g_zwas[ST_MAX_ZONES + 1], g_flips[ST_SIDES + 1], g_freed[ST_SIDES + 1], g_mines[ST_SIDES + 1][2], Float:g_mseen[4097], g_mside[4097], Float:g_mat[4097][3], g_mby[4097], g_mbld[4097] = { -1, ... }, Float:g_mhp[4097], g_mkills[ST_SIDES + 1], Float:g_bat[ST_MAX_BUILDINGS + 1][3];   // charges planted (by bots, by soldiers), deaths by what killed them, zones taken and enemy zones broken
new g_drv[ST_SIDES + 1], g_gun[ST_SIDES + 1], g_seatk[ST_SIDES + 1], g_marks[ST_SIDES + 1];      // seconds of a wheel held and of a gun manned, kills from a seat, attack marks set
new bool:g_bwas[ST_MAX_BUILDINGS + 1];               // that building stood a second ago
new g_sig, Float:g_sig_at;
new g_last_minute, g_secs;
new g_armed_as[33 + 32], Float:g_fall[130];
new g_frames, Float:g_fsum, Float:g_fmax, Float:g_flast, g_slow, g_fw_frame;
new g_mframes, Float:g_mfsum, Float:g_mfmax;

public plugin_natives()
{
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	return PLUGIN_HANDLED;
}

public cmd_empty(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	st_ai_commander_set(1, false);
	st_ai_commander_set(2, false);
	console_print(id, "[ST AI match] the AI commands: side 1 %s, side 2 %s", st_ai_commander(1) ? "yes" : "no", st_ai_commander(2) ? "yes" : "no");
	return PLUGIN_HANDLED;
}

public plugin_init()
{
	server_cmd("log on");   // the bot DLL's counts go to the server's log
	register_plugin("Strategy AI match", "1.0", "HAVOC 9");
	register_concmd("amx_st_ai_match", "cmd_match", ADMIN_CFG, "[matches|stop] [economy] [minutes] [side] - STRATEGY: AI commanders play whole matches against each other, for testing (side: only its income is multiplied)");
	register_concmd("amx_st_ai_say", "cmd_say", ADMIN_CFG, "<1|2> <text> - STRATEGY: that side's umpire says it, as a person would (.command, .mutiny, .vote ...), for testing");
	register_concmd("amx_st_ai_bare", "cmd_bare", ADMIN_CFG, "- STRATEGY: puts an entity without private data at every building, which froze the towers' search once (st_sphere.inc), for testing");
	register_concmd("amx_st_ai_empty", "cmd_empty", ADMIN_CFG, "- STRATEGY: the AI leaves both chairs of a running match (set st_ai_commander 0 before it), for testing a person's orders");
	register_concmd("amx_st_ai_raid", "cmd_raid", ADMIN_CFG, "- STRATEGY: puts up to 4 bots of the other side in front of every finished MG tower, for testing the towers");
	g_cv_running = register_cvar("st_ai_test", "0");   // 1 while a test match runs (this plugin sets it): st_bots leaves such a match alone
	set_pcvar_num(g_cv_running, 0);
	register_event("DeathMsg", "ev_death", "a");
	register_forward(FM_PlayerPreThink, "fw_post_think");
}

say_all(const fmt[], any:...)
{
	new text[220];
	vformat(text, charsmax(text), fmt, 2);
	server_print("[ST AI match] %s", text);
	st_ai_log(0, text);
}

public cmd_match(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	new a[8];
	read_argv(1, a, charsmax(a));
	if (equali(a, "stop"))
	{
		g_left = 0;
		if (g_state == TT_PLAY)
		{
			st_end(0);
		}
		else if (g_state)
		{
			finish();
		}
		console_print(id, "[ST AI match] stopped.");
		return PLUGIN_HANDLED;
	}
	if (!st_active() || !cvar_exists("st_ai_difficulty"))
	{
		console_print(id, "[ST AI match] a Strategy map and st_aicmdr.amxx are needed.");
		return PLUGIN_HANDLED;
	}
	if (g_state)
	{
		console_print(id, "[ST AI match] one runs already (amx_st_ai_match stop).");
		return PLUGIN_HANDLED;
	}
	g_left = read_argc() > 1 ? clamp(str_to_num(a), 1, 100) : 1;
	read_argv(2, a, charsmax(a));
	g_economy = read_argc() > 2 ? clamp(str_to_num(a), 1, 20) : 1;
	read_argv(3, a, charsmax(a));
	g_minutes = read_argc() > 3 ? clamp(str_to_num(a), 5, 600) : 90;
	read_argv(4, a, charsmax(a));
	g_favour = read_argc() > 4 ? clamp(str_to_num(a), 0, 2) : 0;
	g_done = 0;
	g_win[0] = g_win[1] = g_win[2] = 0;
	g_logwas = get_cvar_num("st_ai_log");
	set_cvar_num("st_ai_log", 1);
	go(TT_SEATS);
	set_task(1.0, "task_second", TT_TASK, _, _, "b");
	if (!g_fw_frame)
	{
		g_fw_frame = register_forward(FM_StartFrame, "fw_frame", 0);
	}
	console_print(id, "[ST AI match] %d match(es), economy x%d, %d minutes at the most. The log: logs\st_ai.", g_left, g_economy, g_minutes);
	return PLUGIN_HANDLED;
}

go(step)
{
	g_state = step;
	set_pcvar_num(g_cv_running, 1);
	g_since = get_gametime();
}

finish()
{
	say_all("done: %d match(es); side 1 won %d, side 2 won %d, draws %d", g_done, g_win[1], g_win[2], g_win[0]);
	remove_task(TT_TASK);
	if (g_fw_frame)
	{
		unregister_forward(FM_StartFrame, g_fw_frame, 0);
		g_fw_frame = 0;
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (g_ump[s] && is_user_connected(g_ump[s]))
		{
			server_cmd("kick #%d", get_user_userid(g_ump[s]));
		}
		g_ump[s] = 0;
	}
	set_cvar_num("st_ai_log", g_logwas);
	g_state = TT_OFF;
	set_pcvar_num(g_cv_running, 0);
}

// an entity without private data at every building: the bare search over the entities near a point never ended at one
public cmd_bare(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	new n, bside, ent, kind, bool:alive, bool:ready, bare, Float:at[3];
	for (new b = 1; b <= st_building_max(); b++)
	{
		if (!st_building_info(b, bside, ent, kind, alive, ready) || !alive || !pev_valid(ent))
		{
			continue;
		}
		// made and placed as an ordinary one, then its private data goes: AMXX refuses every call on one that never had any
		bare = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
		if (bare <= 0)
		{
			break;
		}
		pev(ent, pev_origin, at);
		at[2] += 40.0;
		engfunc(EngFunc_SetOrigin, bare, at);
		engfunc(EngFunc_FreeEntPrivateData, bare);
		n++;
		console_print(id, "[AI test] bare entity %d at building %d (kind %d, side %d, ready %d), pev_valid %d", bare, b, kind, bside, ready, pev_valid(bare));
	}
	console_print(id, "[AI test] %d entities without private data put at the buildings", n);
	return PLUGIN_HANDLED;
}

public cmd_raid(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	new n, bside, ent, kind, bool:alive, bool:ready, Float:at[3], Float:to[3], k, p = 1;
	for (new b = 1; b <= st_building_max(); b++)
	{
		if (!st_building_info(b, bside, ent, kind, alive, ready) || !alive || !ready || kind != ST_BLD_MG_TOWER || !pev_valid(ent))
		{
			continue;
		}
		pev(ent, pev_origin, at);
		for (k = 0; p <= get_maxplayers() && k < 4; p++)
		{
			if (!is_user_alive(p) || !is_user_bot(p) || p == g_ump[1] || p == g_ump[2] || !St_IsFoe(bside, st_side(p)))
			{
				continue;
			}
			to[0] = at[0] + float(k * 80 - 120);
			to[1] = at[1] + (at[1] > 0.0 ? -450.0 : 450.0);
			to[2] = at[2] + 60.0;
			engfunc(EngFunc_SetOrigin, p, to);
			k++;
			n++;
			console_print(id, "[AI test] %n in front of tower %d (side %d)", p, b, bside);
		}
	}
	console_print(id, "[AI test] %d bots put there", n);
	return PLUGIN_HANDLED;
}

public cmd_say(id, level, cid)
{
	if (!cmd_access(id, level, cid, 3))
	{
		return PLUGIN_HANDLED;
	}
	new arg[4], text[96];
	read_argv(1, arg, charsmax(arg));
	read_argv(2, text, charsmax(text));
	new side = str_to_num(arg);
	if (!St_IsSide(side) || !g_ump[side] || !is_user_connected(g_ump[side]))
	{
		console_print(id, "[ST AI match] no umpire on that side");
		return PLUGIN_HANDLED;
	}
	umpire_person(g_ump[side]);
	amxclient_cmd(g_ump[side], "say", text);
	console_print(id, "[ST AI match] side %d's umpire said %s", side, text);
	return PLUGIN_HANDLED;
}

/* ---- the umpires -------------------------------------------------------------------------------------------------------------- */

umpire_make(side)
{
	new name[24], reject[128];
	formatex(name, charsmax(name), "AI Umpire %d", side);
	new id = engfunc(EngFunc_CreateFakeClient, name);
	if (id <= 0 || !pev_valid(id))
	{
		return 0;
	}
	engfunc(EngFunc_FreeEntPrivateData, id);
	dllfunc(MetaFunc_CallGameEntity, "player", id);
	engfunc(EngFunc_SetClientKeyValue, id, engfunc(EngFunc_GetInfoKeyBuffer, id), "model", "gordon");
	dllfunc(DLLFunc_ClientConnect, id, name, "127.0.0.1", reject);
	dllfunc(DLLFunc_ClientPutInServer, id);
	set_pev(id, pev_spawnflags, pev(id, pev_spawnflags) | FL_FAKECLIENT);
	// the flag stays until it is connected: the engine announces a new client a frame later, and AMX Mod X takes one of these only as a bot
	set_pev(id, pev_flags, pev(id, pev_flags) | FL_FAKECLIENT);
	return id;
}

/// Counted as a person: without the bot's flag (is_user_bot reads it).
umpire_person(id)
{
	set_pev(id, pev_flags, pev(id, pev_flags) & ~FL_FAKECLIENT);
}

/// Out of the fight: no body to hit or see, nothing hurts it.
umpire_ghost(id)
{
	umpire_person(id);
	if (is_user_alive(id) && !(cvar_exists("st_ai_umpire_body") && get_cvar_num("st_ai_umpire_body")))   // (another test plugin uses them as persons)
	{
		set_pev(id, pev_takedamage, 0.0);
		set_pev(id, pev_solid, SOLID_NOT);
		set_pev(id, pev_movetype, MOVETYPE_NOCLIP);
		set_pev(id, pev_effects, pev(id, pev_effects) | EF_NODRAW);
		set_pev(id, pev_flags, pev(id, pev_flags) | FL_NOTARGET);
		new Float:at[3], Float:yaw, Float:bb[4], Float:r;
		if (st_base_info(st_side(id), at, yaw, bb, r))
		{
			at[2] += 3000.0;
			engfunc(EngFunc_SetOrigin, id, at);
		}
	}
}

/* ---- the clock ------------------------------------------------------------------------------------------------------------------ */

public fw_frame()
{
	new Float:t = get_gametime();
	static real, was_alive, was_ents;
	new now = tickcount();   // thousandths
	new living, ents = engfunc(EngFunc_NumberOfEntities);
	for (new p = 1; p <= get_maxplayers(); p++)
	{
		living += is_user_alive(p) ? 1 : 0;
	}
	if (g_flast > 0.0 && t > g_flast)
	{
		new Float:d = float(now - real);
		if (d >= 0.0 && d < 5000.0)
		{
			g_frames++;
			g_fsum += d;
			g_fmax = floatmax(g_fmax, d);
			g_mframes++;
			g_mfsum += d;
			g_mfmax = floatmax(g_mfmax, d);
			if (d > 50.0)
			{
				g_slow++;
			}
			if (d > 80.0 && g_state == TT_PLAY)
			{
				// what came or went in that frame: a wave, soldiers, a vehicle. The clock is for a look at the other logs
				new clock[12];
				get_time("%H:%M:%S", clock, charsmax(clock));
				say_all("slow frame: %.0f ms at %s, players alive %d (change %d), entities %d (change %d)", d, clock, living, living - was_alive, ents, ents - was_ents);
			}
		}
	}
	g_flast = t;
	real = now;
	was_alive = living;
	was_ents = ents;
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (g_ump[s] && is_user_connected(g_ump[s]))
		{
			umpire_person(g_ump[s]);
			new Float:a[3];
			engfunc(EngFunc_RunPlayerMove, g_ump[s], a, 0.0, 0.0, 0.0, 0, 0, 16);
			umpire_person(g_ump[s]);
		}
	}
	return FMRES_IGNORED;
}

public task_second()
{
	new Float:now = get_gametime(), waited = floatround(now - g_since);
	switch (g_state)
	{
		case TT_SEATS:
		{
			new seated = 0;
			for (new s = 1; s <= St_Sides(); s++)
			{
				if (g_ump[s] && !is_user_connected(g_ump[s]) && waited < 10)
				{
					continue;   // on its way in
				}
				if (!g_ump[s] || !is_user_connected(g_ump[s]))
				{
					g_ump[s] = umpire_make(s);
					if (!g_ump[s])
					{
						say_all("no free slot for an umpire: start the server with two more (+maxplayers)");
						g_left = 0;
						finish();
						return;
					}
					continue;
				}
				if (st_side(g_ump[s]) == s)
				{
					seated++;
				}
				else if (waited % 3 == 1)
				{
					// the match mode's own side menu, answered as a person would (its first row is side 1)
					if (callfunc_begin("team_menu_key", "ts_matchmode.amxx") == 1)
					{
						callfunc_push_int(g_ump[s]);
						callfunc_push_int(s - 1);
						callfunc_end();
					}
				}
			}
			if (seated == 2)
			{
				go(TT_BEGIN);
			}
			else if (waited > 60)
			{
				say_all("the umpires could not take their sides (%d, %d)", st_side(g_ump[1]), st_side(g_ump[2]));
				g_left = 0;
				finish();
			}
		}
		case TT_BEGIN:
		{
			new phase = st_phase();
			if (phase == ST_PHASE_PLAY)
			{
				match_reset();
				say_all("match %d begins: bots %d", g_done + 1, bots_on(1) + bots_on(2));
				go(TT_PLAY);
			}
			else if (phase == ST_PHASE_VOTE || phase == ST_PHASE_COUNTDOWN)
			{
				for (new s = 1; s <= St_Sides(); s++)
				{
					if (!st_ai_commander(s))
					{
						st_ai_commander_set(s, true);
					}
				}
			}
			else if (phase == ST_PHASE_LOBBY && waited % 15 == 5)
			{
				server_cmd("amx_match_start");
			}
			if (waited > 240 && g_state == TT_BEGIN)
			{
				say_all("the match did not begin (phase %d)", phase);
				g_left = 0;
				finish();
			}
		}
		case TT_PLAY:
		{
			if (st_phase() != ST_PHASE_PLAY)
			{
				if (waited > 5)
				{
					go(TT_OVER);
				}
				return;
			}
			play_second(now);
		}
		case TT_OVER:
		{
			if (st_phase() == ST_PHASE_LOBBY)
			{
				if (g_left > 0)
				{
					go(TT_SEATS);
				}
				else
				{
					finish();
				}
			}
			else if (waited > 180)
			{
				say_all("the lobby did not come back after the match (phase %d)", st_phase());
				g_left = 0;
				finish();
			}
		}
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (g_ump[s] && is_user_connected(g_ump[s]))
		{
			umpire_ghost(g_ump[s]);
		}
	}
}

bots_on(side)
{
	new n = 0;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		n += is_user_connected(id) && is_user_bot(id) && st_side(id) == side ? 1 : 0;
	}
	return n;
}

match_reset()
{
	for (new s = 1; s <= St_Sides(); s++)
	{
		g_built[s] = g_lost[s] = g_vbuilt[s] = g_vlost[s] = g_zones_most[s] = g_kills[s] = 0;
		g_drv[s] = g_gun[s] = g_seatk[s] = g_marks[s] = 0;
		g_burn[s][0] = g_burn[s][1] = g_resp[s] = g_respbad[s] = g_malone[s][0] = g_malone[s][1] = 0;
		g_low[s] = 100;
		g_thp[s] = 0.0;
		g_flips[s] = g_freed[s] = g_mines[s][0] = g_mines[s][1] = g_mkills[s] = 0;
		for (new c = 0; c < DC_KINDS; c++)
		{
			g_died[s][c] = 0;
		}
	}
	for (new b = 0; b <= ST_MAX_BUILDINGS; b++)
	{
		g_bwas[b] = false;
	}
	for (new z = 1; z <= ST_MAX_ZONES; z++)
	{
		g_zwas[z] = -1;
	}
	g_stalls = 0;
	g_sig = -1;
	g_sig_at = get_gametime();
	g_last_minute = -1;
	g_frames = g_mframes = g_slow = 0;
	g_fsum = g_fmax = g_mfsum = g_mfmax = 0.0;
}

/// The class a player was last armed as: the body, the kit and the record must agree (st_bot_classes).
public tsm_armed(id)
{
	if (id >= 1 && id < sizeof g_armed_as)
	{
		g_armed_as[id] = tsm_class_of(id);
	}
}

/// The bots' classes a side, and how many living bots wear another class than the record (the scoreboard) says, or hold no gun.
say_classes()
{
	new most = get_maxplayers(), n[ST_SIDES + 1][10], odd = 0, bare = 0, clip, ammo, who[160], idle[120];
	for (new id = 1; id <= most; id++)
	{
		if (!is_user_connected(id) || !is_user_bot(id))
		{
			continue;
		}
		new s = st_side(id), c = tsm_class_of(id);
		if (s < 1 || s > 2 || c < 0 || c > 9)
		{
			continue;
		}
		n[s][c]++;
		if (is_user_alive(id) && !st_vehicle_seat(id))
		{
			new w = get_user_weapon(id, clip, ammo);
			if (g_armed_as[id] != c)
			{
				odd++;
				format(who, charsmax(who), "%s %d:%d->%d(gun %d)", who, id, g_armed_as[id], c, w);
			}
			if (w <= 0 || w == 36)
			{
				bare++;
				format(idle, charsmax(idle), "%s %d(class %d, item %d, weapons %x)", idle, id, c, w, pev(id, pev_weapons));
			}
		}
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		say_all("classes side %d: Assault %d Engineer %d Marksman %d Heavy %d Breacher %d Medic %d Officer %d Recon %d Mech %d none %d", s, n[s][1],
			n[s][2], n[s][3], n[s][4], n[s][5], n[s][6], n[s][7], n[s][8], n[s][9], n[s][0]);
	}
	say_all("classes: %d living bots armed as another class than their record, %d with empty hands%s%s%s%s", odd, bare, odd ? ";" : "", who, bare ? "; empty:" : "", idle);
}

/// Every living bot's weapons against its class's kit; each: a line for each bot too.
say_kits(bool:each)
{
	new most = get_maxplayers(), live = 0, more = 0, less = 0, none = 0, clip, ammo, who[140];
	for (new id = 1; id <= most; id++)
	{
		if (!is_user_connected(id) || !is_user_bot(id) || !is_user_alive(id) || st_side(id) < 1)
		{
			continue;
		}
		new extra, missing;
		live++;
		if (st_kit_look(id, extra, missing) < 0)
		{
			none++;
			format(who, charsmax(who), "%s %d(no class)", who, id);
			continue;
		}
		more += extra ? 1 : 0;
		less += missing ? 1 : 0;
		if (extra || missing)
		{
			format(who, charsmax(who), "%s %d(c%d +%d -%d)", who, id, tsm_class_of(id), extra, missing);
		}
		if (each)
		{
			new own[100];
			for (new w = 1; w < 64; w++)
			{
				if (st_kit_owns(id, w))
				{
					format(own, charsmax(own), "%s %d", own, w);
				}
			}
			say_all("kit of %d: side %d class %d owns%s, in hand %d, not its kit's %d, missing %d", id, st_side(id), tsm_class_of(id), own,
				get_user_weapon(id, clip, ammo), extra, missing);
		}
	}
	say_all("kits: %d living bots, wrong %d (with no class %d, with a gun not their kit's %d), a gun lost %d;%s", live, none + more, none, more, less, who);
}

zones_of(side)
{
	new n = 0, most = st_zone_count();
	for (new z = 1; z <= most; z++)
	{
		n += st_zone_owner(z) == side ? 1 : 0;
	}
	return n;
}

/// The vehicles' crews and the buildings that fell in the last second.
play_count()
{
	new list[64];
	for (new s = 1; s <= St_Sides(); s++)
	{
		new n = st_vehicle_list(s, list, sizeof list);
		for (new i = 0; i < n; i++)
		{
			new ent, type, vs, bool:alive, crew, Float:hp, Float:most;
			if (list[i] != st_truck_ent(s) && st_vehicle_info(st_vehicle_of(list[i]), ent, type, vs, alive, crew, hp, most) && alive)
			{
				g_drv[s] += (crew & 1) ? 1 : 0;
				g_gun[s] += (crew & 2) ? 1 : 0;
			}
		}
	}
	new zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		new owner = st_zone_owner(z), was = g_zwas[z];
		if (was >= 0 && owner != was)
		{
			if (St_IsSide(owner))
			{
				g_flips[owner]++;
			}
			else if (was == 1 || was == 2)
			{
				g_freed[3 - was]++;
			}
			say_all("zone %d: side %d -> %d", z, was, owner);
		}
		g_zwas[z] = owner;
	}
	// two seconds after a respawn: does the body stand free
	for (new id = 1; id <= get_maxplayers() && id < sizeof g_age; id++)
	{
		if (id == g_ump[1] || id == g_ump[2] || !is_user_alive(id) || !tsm_in_play(id))
		{
			g_age[id] = 0;
			continue;
		}
		new s = st_side(id);
		march_note(id, s);
		if (++g_age[id] != 2 || s < 1 || s > 2 || st_vehicle_seat(id))
		{
			continue;
		}
		g_resp[s]++;
		new Float:o[3], Float:low[3], Float:high[3], tr = create_tr2();
		pev(id, pev_origin, o);
		pev(id, pev_mins, low);
		pev(id, pev_maxs, high);
		engfunc(EngFunc_TraceHull, o, o, DONT_IGNORE_MONSTERS, high[2] - low[2] < 60.0 ? HULL_HEAD : HULL_HUMAN, id, tr);
		if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid))
		{
			new hit = get_tr2(tr, TR_pHit), cls[24];
			if (hit > 0 && pev_valid(hit))
			{
				pev(hit, pev_classname, cls, charsmax(cls));
			}
			g_respbad[s]++;
			say_all("respawn: %d of side %d stands in something (%d %s) at %.0f %.0f %.0f", id, s, hit, cls, o[0], o[1], o[2]);
		}
		free_tr2(tr);
	}
	// the demolition charges that lie there now and did not a second ago
	new c = 0, Float:now = get_gametime();
	while ((c = engfunc(EngFunc_FindEntityByString, c, "classname", "st_charge")) > 0 && c < sizeof g_mseen)
	{
		new t = pev(c, pev_team);
		if ((t == 1 || t == 2) && (g_mseen[c] <= 0.0 || now - g_mseen[c] > 2.5 || g_mseen[c] > now))
		{
			g_mines[t][pev(c, pev_owner) > 0 ? 0 : 1]++;   // a soldier's has no owner
			g_mside[c] = t;
			pev(c, pev_origin, g_mat[c]);
			g_mby[c] = pev(c, pev_owner);
			g_mbld[c] = charge_on(3 - t, g_mat[c]);
			if (g_mbld[c] > 0)
			{
				say_all("side %d: a charge is planted by %d on building %d", t, g_mby[c], g_mbld[c]);
			}
			else
			{
				charge_beside(t, g_mby[c], g_mat[c]);
			}
		}
		if (g_mbld[c] > 0)
		{
			new os, oe, ok, bool:oa, bool:ord;
			g_mhp[c] = st_building_info(g_mbld[c], os, oe, ok, oa, ord) && oa && pev_valid(oe) ? hp_of(oe) : 0.0;
		}
		g_mseen[c] = now;
	}
	for (new k = 1; k < sizeof g_mseen; k++)
	{
		if (g_mbld[k] >= 0 && g_mseen[k] > 0.0 && g_mseen[k] < now)
		{
			new os, oe, ok, bool:oa, bool:ord;
			new Float:left = g_mbld[k] > 0 && st_building_info(g_mbld[k], os, oe, ok, oa, ord) && oa && pev_valid(oe) ? hp_of(oe) : 0.0;
			say_all("side %d: the charge of %d went off on building %d (kind %d): health %.0f before, %.0f after; the one who planted it %s", g_mside[k], g_mby[k], g_mbld[k], ok, g_mhp[k], left,
				g_mby[k] < 1 ? "was a soldier" : is_user_alive(g_mby[k]) ? "lives" : "is dead");
			g_mbld[k] = -1;
		}
	}
	new n = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new b = 1; b <= n; b++)
	{
		new side, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, side, ent, kind, alive, ready))
		{
			continue;
		}
		if (g_bwas[b] && !alive && (St_IsSide(side)))
		{
			g_lost[side]++;
			new by = charge_at(3 - side, g_bat[b], now);
			g_mkills[3 - side] += by;
			say_all("side %d lost a building (kind %d)%s", side, kind, by ? ", a demolition charge went off there" : "");
		}
		g_bwas[b] = alive;
		if (alive && pev_valid(ent))
		{
			pev(ent, pev_origin, g_bat[b]);
			new Float:hp;
			pev(ent, pev_health, hp);
			if (kind == ST_BLD_BARRACKS && (St_IsSide(side)) && hp < g_bhp[b] - 1.0)
			{
				g_burn[side][1]++;
			}
			g_bhp[b] = hp;
		}
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		new h = st_vehicle_of(st_truck_ent(s)), ent, type, vs, bool:alive, crew, Float:hp, Float:most;
		if (h && st_vehicle_info(h, ent, type, vs, alive, crew, hp, most) && alive && most > 0.0)
		{
			g_burn[s][0] += hp < g_thp[s] - 1.0 ? 1 : 0;
			g_thp[s] = hp;
			g_low[s] = min(g_low[s], floatround(hp * 100.0 / most));
		}
	}
}

Float:hp_of(e)
{
	new Float:h;
	pev(e, pev_health, h);
	return h;
}

/// The building of a side a charge lies on: the nearest one's middle within 450 units, 0 for none.
/// Says what a charge that is on none of the enemy's buildings lies beside: the nearest building of anybody (side 0 too), and the enemy's truck.
charge_beside(t, by, const Float:at[3])
{
	new ent = 0, best = 0, Float:bd = 99999.0, Float:o[3];
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", "st_building")) > 0)
	{
		pev(ent, pev_origin, o);
		o[2] = at[2];
		if (get_distance_f(o, at) < bd)
		{
			bd = get_distance_f(o, at);
			best = ent;
		}
	}
	new truck = st_truck_ent(3 - t), Float:td = -1.0;
	if (truck > 0 && pev_valid(truck))
	{
		pev(truck, pev_origin, o);
		o[2] = at[2];
		td = get_distance_f(o, at);
	}
	say_all("side %d: a charge is planted by %d on no building of the enemy, at %.0f %.0f %.0f: nearest building side %d kind %d state %d, %.0f away; the enemy truck %.0f away", t, by, at[0], at[1], at[2],
		best ? pev(best, pev_team) : -1, best ? pev(best, pev_iuser1) : 0, best ? pev(best, pev_iuser2) : 0, best ? bd : -1.0, td);
}

charge_on(side, const Float:at[3])
{
	new best = 0, Float:bd = 450.0, n = min(st_building_max(), ST_MAX_BUILDINGS);
	for (new b = 1; b <= n; b++)
	{
		new s, e, k, bool:a, bool:r, Float:o[3];
		if (!st_building_info(b, s, e, k, a, r) || !a || s != side || !pev_valid(e))
		{
			continue;
		}
		pev(e, pev_origin, o);
		o[2] = at[2];
		if (get_distance_f(o, at) < bd)
		{
			bd = get_distance_f(o, at);
			best = b;
		}
	}
	return best;
}

/// Whether a side's charge that lay by a building was gone (so it went off) within the last seconds.
charge_at(by, const Float:at[3], Float:now)
{
	for (new c = 1; c < sizeof g_mseen; c++)
	{
		if (g_mside[c] == by && g_mseen[c] > 0.0 && g_mseen[c] < now && now - g_mseen[c] < 3.5)
		{
			new Float:d[3];
			d[0] = g_mat[c][0] - at[0];
			d[1] = g_mat[c][1] - at[1];
			if (floatsqroot(d[0] * d[0] + d[1] * d[1]) < 450.0)
			{
				return 1;
			}
		}
	}
	return 0;
}

public st_mark_placed(side, slot, kind, Float:origin[3])
{
	if (g_state == TT_PLAY && (St_IsSide(side)) && kind == ST_MARK_ATTACK)
	{
		g_marks[side]++;
	}
}

play_second(Float:now)
{
	play_count();
	new secs = st_play_seconds(), sig = 0;
	for (new s = 1; s <= St_Sides(); s++)
	{
		g_zones_most[s] = max(g_zones_most[s], zones_of(s));
		sig = sig * 31 + zones_of(s) * 7 + st_building_count(s) * 101 + st_ai_state(s, 4) * 1009 + g_vbuilt[s];
	}
	if (sig != g_sig)
	{
		g_sig = sig;
		g_sig_at = now;
	}
	else if (now - g_sig_at >= float(TT_STALL))
	{
		g_stalls++;
		g_sig_at = now;
		say_all("STALL: nothing happened for %d s (zones %d:%d, pools %d:%d)", TT_STALL, zones_of(1), zones_of(2), st_pool_get(1), st_pool_get(2));
	}
	if (g_secs < 10 && secs >= 10)
	{
		say_kits(true);
	}
	g_secs = secs;
	if (secs / 60 != g_last_minute)
	{
		g_last_minute = secs / 60;
		new list[96], v1 = st_vehicle_list(1, list, 64), v2 = st_vehicle_list(2, list, 64);
		say_all("zones %d:%d  pool %d:%d  buildings %d:%d  units %d:%d  vehicles %d:%d  kills %d:%d  frame %.1f ms (worst %.0f)", zones_of(1), zones_of(2),
			st_pool_get(1), st_pool_get(2), st_building_count(1), st_building_count(2), st_units_list(1, list, 96), st_units_list(2, list, 96), v1, v2,
			g_kills[1], g_kills[2], g_mframes ? g_mfsum / float(g_mframes) : 0.0, g_mfmax);
		if (st_win_rules() == ST_RULES_SCORE)
		{
			say_all("tickets %d:%d  bleeding %d:%d a minute  left %d s  trucks %d:%d  barracks %d:%d", st_score(1), st_score(2), st_score_bleed(1), st_score_bleed(2), st_score_left(),
				st_truck_alive(1), st_truck_alive(2), st_base_barracks(1), st_base_barracks(2));
		}
		g_mframes = 0;
		g_mfsum = g_mfmax = 0.0;
		say_classes();
		say_kits(g_last_minute == 1 || g_last_minute == 5 || g_last_minute == 15);
	}
	if (secs >= g_minutes * 60)
	{
		say_all("time: %d minutes", g_minutes);
		st_end(0);
	}
}

public st_match_won(winner, reasons)
{
	if (g_state != TT_PLAY)
	{
		return;
	}
	g_done++;
	g_left--;
	g_win[clamp(winner, 0, 2)]++;
	new secs = g_secs;
	if (st_win_rules() == ST_RULES_SCORE)
	{
		say_all("SUMMARY match %d: tickets %d:%d, trucks %d:%d, barracks %d:%d", g_done, st_score(1), st_score(2), st_truck_alive(1), st_truck_alive(2), st_base_barracks(1), st_base_barracks(2));
	}
	say_all("SUMMARY match %d: winner %d (reasons %d) after %d:%02d, stalls %d, frame %.1f ms mean, %.0f worst, %d over 50 ms", g_done, winner, reasons,
		secs / 60, secs % 60, g_stalls, g_frames ? g_fsum / float(g_frames) : 0.0, g_fmax, g_slow);
	for (new s = 1; s <= St_Sides(); s++)
	{
		say_all("SUMMARY side %d: placed %d, researched %d, squads %d, vehicles ordered %d built %d lost %d, zones at the most %d now %d, buildings standing %d, kills %d, operations %d won %d failed %d, no place or target %d",
			s, st_ai_state(s, 0), st_ai_state(s, 1), st_ai_state(s, 2), st_ai_state(s, 3), g_vbuilt[s], g_vlost[s], g_zones_most[s], zones_of(s),
			st_building_count(s), g_kills[s], st_ai_state(s, 4), st_ai_state(s, 5), st_ai_state(s, 6), st_ai_state(s, 7));
		say_all("SUMMARY side %d: buildings lost %d, seconds at a wheel %d, at a vehicle's gun %d, kills from a seat %d, attack marks %d", s, g_lost[s], g_drv[s], g_gun[s], g_seatk[s], g_marks[s]);
		say_all("SUMMARY side %d: zones taken %d, enemy zones broken %d; its players killed by bots %d, people %d, soldiers %d, defenders %d, roaming mutants %d, zone mutants %d, towers %d, vehicles %d, else %d", s, g_flips[s], g_freed[s],
			g_died[s][DC_BOT], g_died[s][DC_PERSON], g_died[s][DC_SOLDIER], g_died[s][DC_NEUTRAL], g_died[s][DC_MUTANT], g_died[s][DC_ZONEMUT], g_died[s][DC_TOWER], g_died[s][DC_SEAT], g_died[s][DC_OTHER]);
		say_all("SUMMARY side %d: its truck was losing health for %d s (%d%% at the least), its barracks for %d s", s, g_burn[s][0], g_low[s], g_burn[s][1]);
		say_all("SUMMARY side %d: killed by a roaming mutant alone %d, with friends within 900 %d", s, g_malone[s][0], g_malone[s][1]);
		say_all("SUMMARY side %d: respawns %d, standing in something two seconds later %d", s, g_resp[s], g_respbad[s]);
		say_all("SUMMARY side %d: demolition charges planted by bots %d, by soldiers %d; enemy buildings that fell as one went off %d", s, g_mines[s][0], g_mines[s][1], g_mkills[s]);
	}
	go(TT_OVER);
}

public st_vehicle_built(ent, side, requester)
{
	if (St_IsSide(side))
	{
		g_vbuilt[side]++;
	}
}

public st_vehicle_destroyed(ent, type, side, killer)
{
	if (St_IsSide(side))
	{
		g_vlost[side]++;
	}
}

/// What killed a player: DC_*.
/// What a player is ordered to do now and how many of its side stand within 900 units: read as a mutant kills it.
march_note(id, s)
{
	new side, order, Float:pt[3], groups, Float:o[3], Float:m[3];
	g_mword[id] = st_unit_info(id, side, order, pt, groups) ? order : 0;
	g_mmates[id] = 0;
	pev(id, pev_origin, o);
	for (new k = 1; k <= get_maxplayers(); k++)
	{
		if (k == id || k == g_ump[1] || k == g_ump[2] || !is_user_alive(k) || st_side(k) != s)
		{
			continue;
		}
		pev(k, pev_origin, m);
		g_mmates[id] += (get_distance_f(o, m) < 900.0) ? 1 : 0;
	}
}

death_cause(k, v)
{
	if (k >= 1 && k <= get_maxplayers() && k != v)
	{
		return st_vehicle_seat(k) ? DC_SEAT : (is_user_bot(k) ? DC_BOT : DC_PERSON);
	}
	new by = pev(v, pev_dmg_inflictor);
	if (by <= get_maxplayers() || !pev_valid(by))
	{
		return DC_OTHER;
	}
	new cls[24], mark[16];
	pev(by, pev_classname, cls, charsmax(cls));
	pev(by, pev_noise1, mark, charsmax(mark));
	if (!equal(mark, "ms_guard") && pev(by, pev_owner) > get_maxplayers() && pev_valid(pev(by, pev_owner)))
	{
		by = pev(by, pev_owner);   // a soldier's gun is a thing of its own: whose it is
		pev(by, pev_noise1, mark, charsmax(mark));
	}
	if (equal(mark, "ms_guard"))
	{
		return pev(by, pev_team) == 99 ? DC_NEUTRAL : DC_SOLDIER;
	}
	if (equal(cls, "turret"))
	{
		return DC_TOWER;
	}
	new model[48];
	pev(by, pev_model, model, charsmax(model));
	if (equal(mark, "ms_placed"))
	{
		return DC_ZONEMUT;
	}
	if (containi(model, "/monsters/") >= 0)
	{
		return DC_MUTANT;
	}
	return equal(cls, "h9_veh", 6) ? DC_SEAT : DC_OTHER;
}

public fw_post_think(id)
{
	new Float:v[3];
	pev(id, pev_velocity, v);
	g_fall[id] = v[2] < -200.0 ? v[2] : 0.0;
}

public ev_death()
{
	new k = read_data(1), v = read_data(2), side = v ? st_side(v) : 0;
	if (g_state == TT_PLAY && (St_IsSide(side)))
	{
		new why = death_cause(k, v);
		g_died[side][why]++;
		if (why == DC_MUTANT)
		{
			new Float:at[3];
			pev(v, pev_origin, at);
			g_malone[side][g_mmates[v] > 0]++;
			say_all("a mutant killed %d of side %d: order %d, friends near %d, at %.0f %.0f %.0f", v, side, g_mword[v], g_mmates[v], at[0], at[1], at[2]);
		}
		if (why == DC_OTHER)
		{
			new by = pev(v, pev_dmg_inflictor), cls[24], word[24], mark[24], model[48], Float:o[3], owner = 0, team = 0;
			if (by > 0 && pev_valid(by))
			{
				pev(by, pev_classname, cls, charsmax(cls));
				pev(by, pev_noise1, mark, charsmax(mark));
				pev(by, pev_model, model, charsmax(model));
				owner = pev(by, pev_owner);
				team = pev(by, pev_team);
			}
			read_data(4, word, charsmax(word));
			pev(v, pev_origin, o);
			say_all("death: %d of side %d, killer %d, weapon '%s', inflictor %d '%s' '%s' %s (owner %d, team %d), %.0f a second down, at %.0f %.0f %.0f", v, side, k, word, by, cls, mark, model, owner, team, -g_fall[v], o[0], o[1], o[2]);
		}
	}
	if (g_state == TT_PLAY && k >= 1 && k <= get_maxplayers() && k != v)
	{
		new s = st_side(k);
		if (s == 1 || s == 2)
		{
			g_kills[s]++;
			if (st_vehicle_seat(k))
			{
				g_seatk[s]++;
			}
		}
	}
}

/// Every income tick times the economy (refunds and prices stay as they are: only small sums count as income).
public st_pool_changed(side, pool, delta)
{
	if (g_state != TT_PLAY || g_economy < 2 || g_adding || delta <= 0 || delta > 80 || (g_favour && side != g_favour))
	{
		return;
	}
	g_adding = true;
	st_pool_add(side, delta * (g_economy - 1));
	g_adding = false;
}

public client_disconnected(id)
{
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (g_ump[s] == id)
		{
			g_ump[s] = 0;
		}
	}
}
