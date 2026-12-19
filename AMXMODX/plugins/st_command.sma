/*
 * st_command.sma -- STRATEGY: the commander's top-down RTS view (docs\STRATEGY.txt 3.1, 3.2, 15.5, 15.7), on the mode's core (ts_strategy,
 * include\st_api.inc) and st_build.
 *
 * GOING IN AND OUT. The commander, alive, at his side's DEPLOYED command truck (M3: st_build's st_truck_state; within st_cmd_view_reach
 * of its box), presses the use key
 * on it (or types st_command_view, or says .view) and is in the view; the same again takes him out, as do death, losing the chair, the
 * truck falling, the match's end or leaving the truck's reach. His game must have the view (client.dll item 180: it says so with
 * st_cmd_hello as it starts on a Strategy map); a game without it is told and stays out, so nobody is held still with no camera.
 *
 * WHILE IN IT. He SITS INSIDE the command truck (the owner's word, STRATEGY.txt 15.7): going in seats him in the truck's closed command seat
 * (reTS h9_veh_truck's last seat, h9_veh_board <him> <truck> 5): his body hidden in the cab, not to be shot; hits land on the truck's hull
 * and armour, and his view's red edge shows them (client.dll: the truck's H9VehHud falling). He neither walks nor shoots (his commands'
 * movement and buttons are taken out, FM_CmdStart). The truck cannot drive while he commands: the view needs it deployed (a deployed truck
 * holds still, and it deploys only stopped), its driver's seat is his alone (h9_veh_driver), and a pack-up takes him out of the view
 * first. Its other seats keep working: a gunner on its ring MG, its passengers. Out of the view (the use key, .view, losing the chair, the
 * match's end, the truck packed up) he is put out at the truck's door as from any seat. Killed in the seat (the truck destroyed with him
 * in it): as any closed seat's crew of a destroyed vehicle (st_veh_crew_dies: killed, else put out beside it). st_cmd_view_god is moot in
 * the seat (a closed seat takes no damage); it is kept for an mp.dll before the seat (his body then stands at the truck, as before).
 * His game is a camera over the map; what the server sends him is seen from that camera's middle as well as from his body (every entity
 * within st_cmd_view_see of the point the camera looks at, FM_CheckVisibility while his AddToFullPack runs), so the buildings, players and
 * the ghost far from the truck are drawn.
 *
 * THE FEED: the message H9StCmd, to him alone (reTS cl_dll\h9_commander_calc.h reads it; its header has the bytes):
 *   1 VIEW   byte on, byte side, short truck x, y, z, byte flags (1 he takes no damage, 2 st_build is there)
 *   2 STATE  long credits, short income a minute, byte refineries, byte nodes, byte buildings standing, byte frames, byte frames at
 *            most, byte zones held, byte zones, short respawn reserve, byte research item, byte its percent, string its name
 *            (every second while he is in the view)
 *   3 GHOST  byte kind (0 none), byte verdict, short x, y, z, short yaw, short half length, short half width, short cost, string name,
 *            string verdict (when his ghost of st_build changes)
 *
 * HIS GAME'S COMMANDS (each checked here and by st_build: the commander only, in the view, at his truck, the pool, every rule):
 *   st_command_view                 in or out
 *   st_cmd_hello <version>          his game has the view
 *   st_cmd_cam <x> <y> <z>          the point his camera looks at (what is sent to him is seen from there)
 *   st_cmd_aim <x> <y> <z> <yaw>    the point under his cursor: his ghost stands there (st_build_aim)
 *   st_cmd_place / st_cmd_cancel / st_cmd_turn <degrees>     the ghost: place it, take it away, turn it
 *   st_cmd_raze <x> <y> <z>         the raze menu for his side's building standing there
 *   st_cmd_mark <kind> [<x> <y> <z>]   a mark (1 attack, 2 move, 3 defend, 5 rally) on the floor there, or at his aim out of the view
 *   st_cmd_unmark <x> <y> <z> | all    the side's mark nearest that point (within st_cmd_unmark_reach), or every one
 * The build and research menus are st_build's own (st_build, st_research). The marks are the core's (st_mark_set); its st_mark_placed
 * forward is the hook the AI's orders take (st_units).
 *
 * ONLY IN STRATEGY. Everything waits for st_active(): elsewhere the commands pass the line on, nothing is hooked, nothing is sent. With
 * ts_strategy missing the native filter lets it load, inert; with st_build missing the view works without the build buttons.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <st_api>
#include <st_menu>   // the truck's context row: the command view (docs\STRATEGY.txt 15.8)

#define PLUGIN  "ST Command"
#define VERSION "0.1"
#define AUTHOR  "tsm"

// Printed by amx_st_view, so there is never any doubt which build is loaded.
#define SC_BUILD "0.1-m2view"

#define SC_SLOTS       (MAX_PLAYERS + 1)
#define SC_TASK_TICK   72701
#define SC_TICK        0.25
#define SC_IN_USE      32       // IN_USE
#define SC_DEAD_NO     0

#define OP_VIEW        1
#define OP_STATE       2
#define OP_GHOST       3
#define VIEW_GOD       1
#define VIEW_BUILD     2
#define SC_CLIENT_VERSION 1     // the view's feed this plugin writes (st_cmd_hello answers it)

new g_msg;
new bool:g_have_core = true;
new bool:g_have_build = true;
new bool:g_have_tstate = true;   // st_build's st_truck_state (M3's drivable truck); an older st_build: the truck is always deployed
new bool:g_on;                  // active(), as of the last tick (FM_CmdStart reads it)
new g_maxplayers;
new g_cv_on, g_cv_reach, g_cv_god, g_cv_see, g_cv_unmark;
new g_cv_ref_amount, g_cv_ref_tick, g_cv_truck_income, g_cv_frames_max, g_cv_reserve;
new g_fw_view = -1;
new g_fw_pack, g_fw_pack_post, g_fw_vis;
new g_host;                     // the player whose AddToFullPack runs now (0 outside it)
new g_ticks;

new bool:g_client_ok[SC_SLOTS]; // his game has the view (st_cmd_hello)
new bool:g_view[SC_SLOTS];
new bool:g_seated[SC_SLOTS];        // he sits in his truck's command seat (an mp.dll before it: his body stands at the truck)
#define SC_HQ_SEAT     5            // the command truck's command seat (reTS h9_vehicle_calc.h MakeTruck: ROLE_HQ, the last)
new Float:g_cam[SC_SLOTS][3];
new Float:g_cam_at[SC_SLOTS];
new Float:g_aim_at[SC_SLOTS];
new g_oldbuttons[SC_SLOTS];
// the ghost as last sent: kind, verdict, place and yaw (in whole units)
new g_gs_kind[SC_SLOTS], g_gs_why[SC_SLOTS], g_gs_x[SC_SLOTS], g_gs_y[SC_SLOTS], g_gs_z[SC_SLOTS], g_gs_yaw[SC_SLOTS];

/* ---- start ------------------------------------------------------------------------------------- */

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_command");
	register_native("st_in_command_view", "nat_in_view");
	register_native("st_command_view_at", "nat_view_at");
}

// The core's natives (ts_strategy missing: inert) and st_build's (missing: the view works without building).
public native_filter(const name[], index, trap)
{
	if (!trap || equal(name, "st_menu_", 8))
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_build_", 9))
	{
		g_have_build = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_truck_state"))
	{
		g_have_tstate = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3))
	{
		g_have_core = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	g_msg = engfunc(EngFunc_RegUserMsg, "H9StCmd", -1);
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on      = register_cvar("st_cmd_view",              "1");      // 0: nobody goes into the top-down view
	g_cv_reach   = register_cvar("st_cmd_view_reach",        "300");    // how near the truck's box he must stand to go in and stay
	g_cv_god     = register_cvar("st_cmd_view_god",          "0");      // 1: he takes no damage while in it; moot in the truck's closed command seat (an older mp.dll)
	g_cv_see     = register_cvar("st_cmd_view_see",          "8000");   // what stands this near his camera's middle is sent to him
	g_cv_unmark  = register_cvar("st_cmd_unmark_reach",      "600");    // a right click takes away the mark this near it
	g_maxplayers = get_maxplayers();

	register_clcmd("st_command_view", "cmd_view");
	register_clcmd("say .view", "cmd_view");
	register_clcmd("say_team .view", "cmd_view");
	register_clcmd("st_cmd_hello", "cmd_hello");
	register_clcmd("st_cmd_cam", "cmd_cam");
	register_clcmd("st_cmd_aim", "cmd_aim");
	register_clcmd("st_cmd_place", "cmd_place");
	register_clcmd("st_cmd_cancel", "cmd_cancel");
	register_clcmd("st_cmd_turn", "cmd_turn");
	register_clcmd("st_cmd_raze", "cmd_raze");
	register_clcmd("st_cmd_mark", "cmd_mark");
	register_clcmd("st_cmd_unmark", "cmd_unmark");
	register_concmd("amx_st_view", "cmd_status", ADMIN_KICK, "- STRATEGY: who is in the commander's view");

	register_forward(FM_CmdStart, "fw_cmdstart");
	RegisterHam(Ham_TakeDamage, "player", "fw_damage", 0);
	RegisterHam(Ham_Killed, "player", "fw_killed", 1);
	g_fw_view = CreateMultiForward("st_command_view", ET_IGNORE, FP_CELL, FP_CELL);
	set_task(SC_TICK, "task_tick", SC_TASK_TICK, _, _, "b");
}

public plugin_cfg()
{
	g_cv_ref_amount   = get_cvar_pointer("st_refinery_amount");
	g_cv_ref_tick     = get_cvar_pointer("st_refinery_tick");
	g_cv_truck_income = get_cvar_pointer("st_truck_income");
	g_cv_frames_max   = get_cvar_pointer("st_frames_max");
	g_cv_reserve      = get_cvar_pointer("st_respawn_reserve");
}

bool:active()
{
	return g_have_core && g_msg > 0 && get_pcvar_num(g_cv_on) != 0 && st_active();
}

/* ---- going in and out ------------------------------------------------------------------------- */

/// Why a player may not be in the view now: "" when he may.
why_not(id, reason[], len)
{
	reason[0] = 0;
	new side = st_side(id);
	if (!is_user_alive(id) || (side != 1 && side != 2))
	{
		copy(reason, len, "You are not in play.");
	}
	else if (!st_is_commander(id))
	{
		copy(reason, len, "Only your side's commander has the command view.");
	}
	else if (st_phase() < ST_PHASE_COUNTDOWN || st_phase() > ST_PHASE_PLAY)
	{
		copy(reason, len, "The command view opens once the match has its commanders.");
	}
	else if (!st_truck_alive(side) || st_truck_ent(side) <= 0 || !pev_valid(st_truck_ent(side)))
	{
		copy(reason, len, "Your side has no command truck.");
	}
	else if (!truck_deployed(side))
	{
		copy(reason, len, "Your command truck is not deployed: deploy it first (.deploy).");
	}
	else if (!near_truck(id, st_truck_ent(side)))
	{
		copy(reason, len, "Go to your command truck: the command view is in it.");
	}
	return reason[0] != 0;
}

/// Whether a side's truck is deployed (M3, 8.8: the command seat is the deployed truck's); with an st_build before M3, always.
bool:truck_deployed(side)
{
	if (!g_have_tstate)
	{
		return true;
	}
	new st = st_truck_state(side);
	if (!g_have_tstate)
	{
		return true;
	}
	return st == ST_TRUCK_DEPLOYED;
}

/// Whether a player stands within st_cmd_view_reach of the truck's box.
bool:near_truck(id, truck)
{
	new Float:p[3], Float:mins[3], Float:maxs[3];
	pev(id, pev_origin, p);
	pev(truck, pev_absmin, mins);
	pev(truck, pev_absmax, maxs);
	new Float:d2 = 0.0;
	for (new k = 0; k < 3; k++)
	{
		new Float:out = floatmax(floatmax(mins[k] - p[k], p[k] - maxs[k]), 0.0);
		d2 += out * out;
	}
	new Float:reach = floatmax(get_pcvar_float(g_cv_reach), 32.0);
	return d2 <= reach * reach;
}

/// Whether a player looks at his truck from near it (the use key's test): his sight meets it within 160, or he touches its box.
bool:looks_at_truck(id, truck)
{
	new Float:eye[3], Float:ofs[3], Float:ang[3], Float:dir[3], Float:end[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	for (new k = 0; k < 3; k++)
	{
		eye[k] += ofs[k];
	}
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, dir);
	for (new k = 0; k < 3; k++)
	{
		end[k] = eye[k] + dir[k] * 160.0;
	}
	engfunc(EngFunc_TraceLine, eye, end, DONT_IGNORE_MONSTERS, id, 0);
	if (get_tr2(0, TR_pHit) == truck)
	{
		return true;
	}
	new Float:p[3], Float:mins[3], Float:maxs[3];
	pev(id, pev_origin, p);
	pev(truck, pev_absmin, mins);
	pev(truck, pev_absmax, maxs);
	return p[0] >= mins[0] - 32.0 && p[0] <= maxs[0] + 32.0 && p[1] >= mins[1] - 32.0 && p[1] <= maxs[1] + 32.0;
}

/// Seats him in his truck's closed command seat (out of another of its seats first). True when he sits in it.
bool:seat_in(id, truck)
{
	if (pev(id, pev_owner) == truck)
	{
		server_cmd("h9_veh_leave %d", id);
		server_exec();
	}
	server_cmd("h9_veh_board %d %d %d", id, truck, SC_HQ_SEAT);
	server_exec();
	return pev(id, pev_owner) == truck;
}

enter(id)
{
	new side = st_side(id);
	new truck = st_truck_ent(side);
	g_seated[id] = seat_in(id, truck);
	g_view[id] = true;
	pev(truck, pev_origin, g_cam[id]);
	g_cam_at[id] = 0.0;
	g_aim_at[id] = 0.0;
	g_gs_kind[id] = -1;   // the ghost is sent at the next look
	new Float:none[3];
	set_pev(id, pev_velocity, none);
	hooks_update();
	send_view(id, true);
	send_state(id);
	send_ghost(id, true);
	st_notify(id, ST_NK_COMMAND, ST_NF_PERSONAL, 0, "Command view", "", "Command view: WASD or the screen's edges pan, the wheel zooms, B builds, R researches, Q F V C mark, E leaves.");
	fire_view(id, true);
}

leave(id, const reason[] = "")
{
	if (!g_view[id])
	{
		return;
	}
	g_view[id] = false;
	if (g_seated[id])
	{
		// out of the command seat, at the truck's door (dead: reTS has put him out already)
		g_seated[id] = false;
		if (is_user_alive(id) && pev(id, pev_owner) > 0)
		{
			server_cmd("h9_veh_leave %d", id);
			server_exec();
		}
	}
	if (g_have_build)
	{
		new Float:none[3];
		st_build_aim(id, false, none, 0.0);
	}
	hooks_update();
	if (is_user_connected(id))
	{
		send_view(id, false);
		if (reason[0])
		{
			st_notify(id, ST_NK_COMMAND, ST_NL_WARN | ST_NF_PERSONAL, 0, "Command view", "", "Out of the command view: %s", reason);
		}
	}
	fire_view(id, false);
}

fire_view(id, bool:on)
{
	if (g_fw_view != -1)
	{
		new ret;
		ExecuteForward(g_fw_view, ret, id, on);
	}
}

public cmd_view(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	toggle(id);
	return PLUGIN_HANDLED;
}

toggle(id)
{
	if (g_view[id])
	{
		leave(id);
		return;
	}
	new reason[96];
	if (why_not(id, reason, charsmax(reason)))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Command view", "", "%s", reason);
		return;
	}
	if (!g_client_ok[id])
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Command view", "", "Your game has no command view yet: update H9 to the client with the Strategy command view.");
		return;
	}
	enter(id);
}

public cmd_hello(id)
{
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	g_client_ok[id] = str_to_num(arg) >= SC_CLIENT_VERSION;
	return PLUGIN_HANDLED;
}

/* ---- holding him: no walking, no shooting; the use key at the truck --------------------------------------- */

public fw_cmdstart(id, uc, seed)
{
	if (!g_on || id < 1 || id > g_maxplayers)
	{
		return FMRES_IGNORED;
	}
	new buttons = get_uc(uc, UC_Buttons);
	new pressed = buttons & ~g_oldbuttons[id];
	g_oldbuttons[id] = buttons;
	if (g_view[id])
	{
		if (pressed & SC_IN_USE)
		{
			leave(id);   // a game that sends the use key (its own client takes it and sends st_command_view)
		}
		set_uc(uc, UC_Buttons, 0);
		set_uc(uc, UC_Impulse, 0);
		set_uc(uc, UC_ForwardMove, 0.0);
		set_uc(uc, UC_SideMove, 0.0);
		set_uc(uc, UC_UpMove, 0.0);
		return FMRES_IGNORED;
	}
	if ((pressed & SC_IN_USE) && pev(id, pev_deadflag) == SC_DEAD_NO && st_is_commander(id))
	{
		new side = st_side(id);
		new truck = (side == 1 || side == 2) ? st_truck_ent(side) : 0;
		if (truck > 0 && pev_valid(truck) && pev(id, pev_owner) != truck && looks_at_truck(id, truck))
		{
			new bool:was = g_view[id];
			toggle(id);
			if (g_view[id] != was)
			{
				// the use key went to the view: reTS's truck (a vehicle from M3) must not seat him as well
				set_uc(uc, UC_Buttons, buttons & ~SC_IN_USE);
			}
		}
	}
	return FMRES_IGNORED;
}

public fw_damage(victim, inflictor, attacker, Float:damage, bits)
{
	if (victim >= 1 && victim <= g_maxplayers && g_view[victim] && get_pcvar_num(g_cv_god) != 0)
	{
		return HAM_SUPERCEDE;
	}
	return HAM_IGNORED;
}

public fw_killed(victim, attacker, shouldgib)
{
	if (victim >= 1 && victim <= g_maxplayers && g_view[victim])
	{
		leave(victim, "you were killed.");
	}
	return HAM_IGNORED;
}

public st_commander_changed(side, now, old)
{
	if (old >= 1 && old <= g_maxplayers && g_view[old])
	{
		leave(old, "you are no longer the commander.");
	}
}

public client_putinserver(id)
{
	g_client_ok[id] = false;
	g_view[id] = false;
	g_seated[id] = false;
	g_oldbuttons[id] = 0;
}

public client_disconnected(id)
{
	if (g_view[id])
	{
		leave(id);
	}
	g_client_ok[id] = false;
}

/* ---- what he is sent is seen from his camera too -------------------------------------------------------- */

hooks_update()
{
	new bool:any = false;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (g_view[p])
		{
			any = true;
			break;
		}
	}
	if (any && !g_fw_pack)
	{
		g_fw_pack = register_forward(FM_AddToFullPack, "fw_pack", 0);
		g_fw_pack_post = register_forward(FM_AddToFullPack, "fw_pack_post", 1);
		g_fw_vis = register_forward(FM_CheckVisibility, "fw_vis", 0);
	}
	else if (!any && g_fw_pack)
	{
		unregister_forward(FM_AddToFullPack, g_fw_pack, 0);
		unregister_forward(FM_AddToFullPack, g_fw_pack_post, 1);
		unregister_forward(FM_CheckVisibility, g_fw_vis, 0);
		g_fw_pack = g_fw_pack_post = g_fw_vis = 0;
		g_host = 0;
	}
}

public fw_pack(es, e, ent, host, hostflags, player, pset)
{
	g_host = (host >= 1 && host <= g_maxplayers && g_view[host]) ? host : 0;
	return FMRES_IGNORED;
}

public fw_pack_post(es, e, ent, host, hostflags, player, pset)
{
	g_host = 0;
	return FMRES_IGNORED;
}

public fw_vis(ent, pset)
{
	if (!g_host || ent <= 0 || !pev_valid(ent))
	{
		return FMRES_IGNORED;
	}
	new Float:mins[3], Float:maxs[3];
	pev(ent, pev_absmin, mins);
	pev(ent, pev_absmax, maxs);
	new Float:see = get_pcvar_float(g_cv_see);
	new Float:dx = (mins[0] + maxs[0]) * 0.5 - g_cam[g_host][0], Float:dy = (mins[1] + maxs[1]) * 0.5 - g_cam[g_host][1];
	if (dx * dx + dy * dy <= see * see)
	{
		forward_return(FMV_CELL, 1);
		return FMRES_SUPERCEDE;
	}
	return FMRES_IGNORED;
}

/* ---- his game's commands ------------------------------------------------------------------------ */

/// The command's arguments from first as a point; false when they are not there.
bool:read_point(first, Float:at[3])
{
	if (read_argc() < first + 3)
	{
		return false;
	}
	new arg[16];
	for (new k = 0; k < 3; k++)
	{
		read_argv(first + k, arg, charsmax(arg));
		at[k] = floatclamp(str_to_float(arg), -32767.0, 32767.0);
	}
	return true;
}

/// A point on the floor: the world under it (from a little above), or the point as given.
on_floor(Float:at[3])
{
	new Float:from[3], Float:to[3];
	from[0] = at[0];
	from[1] = at[1];
	from[2] = at[2] + 96.0;
	to[0] = at[0];
	to[1] = at[1];
	to[2] = at[2] - 2048.0;
	engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	if (frac < 1.0 && !get_tr2(0, TR_StartSolid))
	{
		get_tr2(0, TR_vecEndPos, at);
	}
}

/// In the view now (the commands of the view work only there).
bool:in_view(id)
{
	return active() && id >= 1 && id <= g_maxplayers && g_view[id];
}

public cmd_cam(id)
{
	if (!in_view(id))
	{
		return active() ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
	}
	new Float:now = get_gametime();
	new Float:at[3];
	if (now - g_cam_at[id] >= 0.05 && read_point(1, at))
	{
		g_cam_at[id] = now;
		g_cam[id] = at;
	}
	return PLUGIN_HANDLED;
}

public cmd_aim(id)
{
	if (!in_view(id) || !g_have_build)
	{
		return active() ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
	}
	new Float:now = get_gametime();
	new Float:at[3];
	if (now - g_aim_at[id] < 0.04 || !read_point(1, at))
	{
		return PLUGIN_HANDLED;
	}
	g_aim_at[id] = now;
	new arg[16];
	read_argv(4, arg, charsmax(arg));
	st_build_aim(id, true, at, str_to_float(arg));
	send_ghost(id, false);
	return PLUGIN_HANDLED;
}

public cmd_place(id)
{
	if (!in_view(id) || !g_have_build)
	{
		return active() ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
	}
	st_build_place(id);
	send_ghost(id, false);
	return PLUGIN_HANDLED;
}

public cmd_cancel(id)
{
	if (!in_view(id) || !g_have_build)
	{
		return active() ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
	}
	st_build_cancel(id);
	send_ghost(id, false);
	return PLUGIN_HANDLED;
}

public cmd_turn(id)
{
	if (!in_view(id) || !g_have_build)
	{
		return active() ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
	}
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	st_build_turn(id, clamp(str_to_num(arg), -90, 90));
	send_ghost(id, false);
	return PLUGIN_HANDLED;
}

public cmd_raze(id)
{
	if (!in_view(id) || !g_have_build)
	{
		return active() ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
	}
	new Float:at[3];
	if (read_point(1, at) && !st_build_raze_at(id, at))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Raze", "", "Click one of your side's buildings, frames or barricades.");
	}
	return PLUGIN_HANDLED;
}

/// st_cmd_mark <kind> [x y z]: in the view at the point, else at his aim. The commander only (3.2); out of the view he may mark too (3.1).
public cmd_mark(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	new side = st_side(id);
	if (!st_is_commander(id) || (side != 1 && side != 2))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Commander only", "", "Only your side's commander puts down marks.");
		return PLUGIN_HANDLED;
	}
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	new kind = str_to_num(arg);
	if (kind != ST_MARK_ATTACK && kind != ST_MARK_MOVE && kind != ST_MARK_DEFEND && kind != ST_MARK_RALLY)
	{
		st_notify(id, ST_NK_INFO, ST_NF_PERSONAL, 0, "st_cmd_mark", "", "st_cmd_mark <kind>: 1 attack, 2 move, 3 defend, 5 rally.");
		return PLUGIN_HANDLED;
	}
	new Float:at[3];
	if (read_argc() >= 5)
	{
		if (!g_view[id] || !read_point(2, at))
		{
			return PLUGIN_HANDLED;   // a point is the view's alone
		}
	}
	else if (!aim_point(id, at))
	{
		return PLUGIN_HANDLED;
	}
	on_floor(at);
	if (st_mark_set(side, kind, at, -1, id) < 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No mark", "", "No mark now.");
	}
	return PLUGIN_HANDLED;
}

/// Where a player's sight meets the world (out of the view), within 16384. False for the open sky.
bool:aim_point(id, Float:at[3])
{
	new Float:eye[3], Float:ofs[3], Float:ang[3], Float:dir[3], Float:end[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	for (new k = 0; k < 3; k++)
	{
		eye[k] += ofs[k];
	}
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, dir);
	for (new k = 0; k < 3; k++)
	{
		end[k] = eye[k] + dir[k] * 16384.0;
	}
	engfunc(EngFunc_TraceLine, eye, end, IGNORE_MONSTERS, id, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	if (frac >= 1.0)
	{
		return false;
	}
	get_tr2(0, TR_vecEndPos, at);
	return true;
}

/// st_cmd_unmark <x y z> | all: the commander takes away the mark nearest a point, or all of his side's.
public cmd_unmark(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	new side = st_side(id);
	if (!st_is_commander(id) || (side != 1 && side != 2))
	{
		return PLUGIN_HANDLED;
	}
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	if (equali(arg, "all"))
	{
		st_mark_clear(side, -1);
		return PLUGIN_HANDLED;
	}
	new Float:at[3];
	if (!read_point(1, at) && !aim_point(id, at))
	{
		return PLUGIN_HANDLED;
	}
	new best = -1, Float:bestd = floatmax(get_pcvar_float(g_cv_unmark), 32.0);
	for (new slot = 0; slot < ST_MARK_SLOTS; slot++)
	{
		new Float:o[3];
		new kind = st_mark_info(side, slot, o);
		if (!kind || kind == ST_MARK_ORDER)
		{
			continue;
		}
		new Float:dx = o[0] - at[0], Float:dy = o[1] - at[1];
		new Float:d = floatsqroot(dx * dx + dy * dy);
		if (d <= bestd)
		{
			bestd = d;
			best = slot;
		}
	}
	if (best >= 0)
	{
		st_mark_clear(side, best);
	}
	return PLUGIN_HANDLED;
}

/* ---- the feed ------------------------------------------------------------------------------------- */

w_coord(Float:v)
{
	write_short(clamp(floatround(v), -32767, 32767));
}

send_view(id, bool:on)
{
	new side = st_side(id);
	new Float:o[3];
	new truck = (side == 1 || side == 2) ? st_truck_ent(side) : 0;
	if (truck > 0 && pev_valid(truck))
	{
		pev(truck, pev_origin, o);
	}
	new flags = (get_pcvar_num(g_cv_god) || g_seated[id] ? VIEW_GOD : 0) | (g_have_build ? VIEW_BUILD : 0); // in the closed seat he takes none
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(OP_VIEW);
	write_byte(on ? 1 : 0);
	write_byte(side);
	w_coord(o[0]);
	w_coord(o[1]);
	w_coord(o[2]);
	write_byte(flags);
	message_end();
}

/// The side's state (15.1): credits, income a minute, refineries, buildings and frames, research, the zones.
send_state(id)
{
	new side = st_side(id);
	if (side != 1 && side != 2)
	{
		return;
	}
	// the income a minute: what the refineries that pay and a standing truck bring at st_refinery_tick (4.2, 4.3)
	new nodes = st_node_count(), refineries = 0;
	new Float:rich_sum = 0.0;
	for (new n = 1; n <= nodes; n++)
	{
		if (st_node_owner(n) != side)
		{
			continue;
		}
		refineries++;
		if (st_node_state(n) == 0)
		{
			new Float:at[3], Float:rich, zone, home, name[4];
			st_node_info(n, at, rich, zone, home, name, charsmax(name));
			rich_sum += rich;
		}
	}
	new tick = g_cv_ref_tick ? max(get_pcvar_num(g_cv_ref_tick), 1) : 10;
	new Float:per_tick = rich_sum * (g_cv_ref_amount ? get_pcvar_float(g_cv_ref_amount) : 25.0);
	if (st_truck_alive(side) && g_cv_truck_income)
	{
		per_tick += float(max(get_pcvar_num(g_cv_truck_income), 0));
	}
	new income = floatround(per_tick * 60.0 / float(tick));
	// buildings standing and frames
	new standing = 0, frames = 0;
	new most = st_building_max();
	for (new b = 1; b <= most; b++)
	{
		new bside, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bside, ent, kind, alive, ready) && bside == side && alive)
		{
			if (ready)
			{
				standing++;
			}
			else
			{
				frames++;
			}
		}
	}
	new zones = st_zone_count(), held = 0;
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) == side)
		{
			held++;
		}
	}
	new item = 0, pct = 0, rname[40];
	if (g_have_build)
	{
		item = st_build_research(side, pct, rname, charsmax(rname));
	}
	new credits = st_pool_get(side);
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(OP_STATE);
	write_long(credits);
	write_short(clamp(income, -32767, 32767));
	write_byte(min(refineries, 255));
	write_byte(min(nodes, 255));
	write_byte(min(standing, 255));
	write_byte(min(frames, 255));
	write_byte(g_cv_frames_max ? clamp(get_pcvar_num(g_cv_frames_max), 0, 255) : 4);
	write_byte(min(held, 255));
	write_byte(min(zones, 255));
	write_short(g_cv_reserve ? clamp(get_pcvar_num(g_cv_reserve), 0, 32767) : 150);
	write_byte(clamp(item, 0, 255));
	write_byte(clamp(pct, 0, 100));
	write_string(item ? rname : "");
	message_end();
}

/// His ghost (st_build's), when it changed since it was last sent (force: whatever it is).
send_ghost(id, bool:force)
{
	if (!g_view[id] || !g_have_build)
	{
		return;
	}
	new kind, why, cost, name[40], reason[48];
	new Float:org[3], Float:yaw, Float:hx, Float:hy;
	if (!st_build_ghost(id, kind, org, yaw, why, cost, hx, hy, name, charsmax(name), reason, charsmax(reason)))
	{
		kind = 0;
	}
	new x = floatround(org[0]), y = floatround(org[1]), z = floatround(org[2]), iyaw = floatround(yaw);
	if (!force && kind == g_gs_kind[id] && (kind == 0 || (why == g_gs_why[id] && x == g_gs_x[id] && y == g_gs_y[id] && z == g_gs_z[id]
		&& iyaw == g_gs_yaw[id])))
	{
		return;
	}
	g_gs_kind[id] = kind;
	g_gs_why[id] = why;
	g_gs_x[id] = x;
	g_gs_y[id] = y;
	g_gs_z[id] = z;
	g_gs_yaw[id] = iyaw;
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(OP_GHOST);
	write_byte(kind);
	write_byte(kind ? why : 0);
	w_coord(org[0]);
	w_coord(org[1]);
	w_coord(org[2]);
	write_short(iyaw);
	write_short(floatround(hx));
	write_short(floatround(hy));
	write_short(clamp(cost, 0, 32767));
	if (kind)
	{
		write_string(name);
		write_string(reason);
	}
	message_end();
}

/* ---- the tick ------------------------------------------------------------------------------------- */

public task_tick()
{
	g_on = active();
	g_ticks++;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!g_view[id])
		{
			continue;
		}
		if (!g_on || !is_user_connected(id))
		{
			leave(id, "the command view is off.");
			continue;
		}
		new reason[96];
		if (why_not(id, reason, charsmax(reason)))
		{
			leave(id, reason);
			continue;
		}
		if (g_ticks % 4 == 0)
		{
			send_state(id);
		}
		send_ghost(id, false);
	}
}

/* ---- natives ------------------------------------------------------------------------------------- */

public bool:nat_in_view(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id <= g_maxplayers && g_view[id];
}

public nat_view_at(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id > g_maxplayers || !g_view[id])
	{
		new Float:none[3];
		set_array_f(2, none, 3);
		return 0;
	}
	set_array_f(2, g_cam[id], 3);
	return 1;
}

/* ---- the admin's look ------------------------------------------------------------------------------- */

public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	console_print(id, "[STRATEGY] st_command build %s, core %d, st_build %d, on %d", SC_BUILD, g_have_core, g_have_build, g_on);
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!is_user_connected(p) || (!g_view[p] && !g_client_ok[p]))
		{
			continue;
		}
		new name[32];
		get_user_name(p, name, charsmax(name));
		console_print(id, "  %s: game has the view %d, in it %d, camera at %.0f %.0f %.0f", name, g_client_ok[p], g_view[p], g_cam[p][0], g_cam[p][1], g_cam[p][2]);
	}
	return PLUGIN_HANDLED;
}

/* ---- the command truck's context row (st_menu, include\st_menu.inc; docs\STRATEGY.txt 15.8) ---------------------------------- */

/// E held on the side's truck: the commander's view, with the reason when it cannot be had now.
public st_menu_ctx(id, ent, kind)
{
	if (!active() || kind != ST_CTX_TRUCK || !st_is_commander(id))
	{
		return;
	}
	new reason[96];
	if (why_not(id, reason, charsmax(reason)))
	{
		new note[34];
		if (containi(reason, "deployed") != -1)
		{
			copy(note, charsmax(note), "Deploy the truck first");
		}
		else if (containi(reason, "no command truck") != -1)
		{
			copy(note, charsmax(note), "No command truck");
		}
		else if (containi(reason, "opens once") != -1)
		{
			copy(note, charsmax(note), "Once the match starts");
		}
		else if (containi(reason, "Go to") != -1)
		{
			copy(note, charsmax(note), "Stand at the truck");
		}
		else
		{
			copy(note, charsmax(note), "Not now");
		}
		st_menu_row(0, "Command view", note);
	}
	else
	{
		st_menu_row(STM_ON, "Command view", "tap E", "", "view");
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (active() && tab == -1 && equal(action, "view"))
	{
		st_menu_close(id);
		if (!g_view[id])
		{
			toggle(id);
		}
	}
}
