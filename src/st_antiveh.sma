/*
 * st_antiveh.sma -- STRATEGY: the satchel charge and the light rocket launcher, taken at an Armory (docs\STRATEGY.txt 8.23), on
 * ts_strategy. Both OFF by default until their models and the game library's part are there.
 *
 * TAKING. E on the side's Armory ("Take a satchel", "Take a light rocket"), or st_take_satchel / st_take_rocket beside it. Paid from the
 * side's pool, never into the respawn reserve. Lost at death.
 *
 * THE SATCHEL. st_satchel (say .satchel): stuck to the vehicle, wall or building he looks at within reach, else thrown a short way. It goes
 * off after st_satchel_fuse, or when he says st_satchel_fire. It beeps and blinks. A vehicle it sits on carries it, its crew is told, its
 * bots get out. An enemy Combat Engineer beside it takes it off with st_satchel. Its classname, "Satchel", is its name in the kill feed.
 *
 * THE LIGHT ROCKET is weapon 41 with one rocket loaded and st_rocket_light_spare more: mp.dll's part ("h9_rocket_light <player> <0|1>",
 * 1 again fills it), offered only while mp.dll has the cvar h9_rocket_light_has.
 *
 * ASCII only. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <tsfun>
#include <tsx>
#include <tsm_api>
#include <st_api>
#include <st_field>
#include <st_menu>
#include <st_antiveh>
#include <st_sphere>

#define AV_SLOTS        129
#define AV_MAX          32          // satchels out at once
#define AV_TICK         0.05
#define AV_TASK         75801
#define AV_LAUNCHER     41          // TS's weapon id of the rocket launcher
#define AV_REACH        96.0
#define AV_BOT_LOOK     220.0       // how far off a bot's eye looks for a thing to stick his satchel on
#define AV_BIG_SPARE    4           // the four-rocket launcher's spare rockets, as st_kits' row
#define AV_THROW        500.0
#define AV_BLAST        200.0       // men this near are hurt
#define AV_BLAST_HURT   200.0

new const g_model[] = "models/h9/strategy/st_charge.mdl";
new const g_wmodel[] = "models/h9/w_satchel.mdl";   // the satchel's own, when installed: origin on its flat back, z off the surface, x to the lid
new const g_name[] = "Satchel";     // the classname, and so the kill feed's word
new const g_snd_place[] = "buttons/latchunlocked1.wav";
new const g_snd_beep[] = "buttons/blip1.wav";

new g_cv_on, g_cv_cost, g_cv_carry, g_cv_max, g_cv_fuse, g_cv_damage, g_cv_building, g_cv_remove;
new g_cv_rocket, g_cv_rocket_cost, g_cv_rocket_refill, g_cv_ff;
new bool:g_ready, bool:g_have_st = true, bool:g_have_veh = true;
new bool:g_has_wmodel;
new Float:g_show[AV_MAX];                  // placed from the hand: unseen until the view model has let go
new Float:g_ang[AV_MAX][3];                // how it lies on what carries it, the yaw from that thing's
new g_out_told[AV_SLOTS];                   // his charges still out, as the game library was told
new g_spr_boom, g_maxplayers;

new g_ent[AV_MAX], g_side[AV_MAX], g_by[AV_MAX];
new g_on_ent[AV_MAX];                       // the vehicle or building it sits on, 0 the world or still flying
new Float:g_off[AV_MAX][3];                 // where on it, in its own frame (ahead, left, up)
new Float:g_placed[AV_MAX], Float:g_boom[AV_MAX], Float:g_beep[AV_MAX];
new bool:g_lit[AV_MAX];

new g_carry[AV_SLOTS];                      // satchels on him
new Float:g_hold_next[AV_SLOTS], Float:g_hold_told;   // the satchel in the hand: the next press taken, the last count told
new bool:g_light[AV_SLOTS];                 // his launcher is the light one
new g_work[AV_SLOTS], Float:g_from[AV_SLOTS], Float:g_stand[AV_SLOTS][3];   // taking one off: its entity

// the class kit (st_satchel_kit, st_rocket_light_kit)
new g_cv_kit, g_cv_rocket_kit;
new bool:g_have_kit = true;                 // st_loadout's word on what a player owns
new bool:g_have_res = true;                 // st_loadout's research is there
new bool:g_have_ws = true;                  // the TS module's ts_weaponstate: what a player owns, gun by gun
new Float:g_kit_at[AV_SLOTS];               // when his kit items are seen to, 0 not due
new g_kit_left[AV_SLOTS], g_kit_held[AV_SLOTS];   // this life's kit satchels: still to give (-1 not read yet), on him
new bool:g_kit_rl[AV_SLOTS];                // this life's kit launcher is given
new bool:g_light_kit[AV_SLOTS];             // his light one came with the class, not from the Armory
new bool:g_rebuy[AV_SLOTS];                 // a bought light one went with a re-arm: given again
new Float:g_bot_next;                       // the bots' satchels looked at next
new g_fw_placed;                            // st_satchel_placed(id, charge, target): one is out; target what it sits on, 0 none

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_antiveh");
	register_native("st_av_light", "nat_light");
	register_native("st_av_satchels", "nat_satchels");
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
	if (equal(name, "ts_weaponstate"))
	{
		g_have_ws = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_kit_owns"))
	{
		g_have_kit = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_research_done"))
	{
		g_have_res = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3) || equal(name, "tsm_", 4))
	{
		g_have_st = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

/// st_av_satchels(id): the satchels he carries, 0 while st_satchel is 0.
public nat_satchels(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id < AV_SLOTS && g_ready && get_pcvar_num(g_cv_on) ? g_carry[id] : 0;
}

/// st_av_light(id): whether the launcher he carries is the light one (no lock-on: st_aa).
public nat_light(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id < AV_SLOTS && g_light[id];
}

public plugin_precache()
{
	new map[40];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6) || !file_exists(g_model, true))
	{
		return;
	}
	precache_model(g_model);
	g_has_wmodel = file_exists(g_wmodel, true) != 0;
	if (g_has_wmodel)
	{
		precache_model(g_wmodel);
	}
	g_spr_boom = precache_model("sprites/zerogxplode.spr");
	precache_sound(g_snd_place);
	precache_sound(g_snd_beep);
	g_ready = true;
}

public plugin_init()
{
	register_plugin("ST Anti-Vehicle", "0.1", "HAVOC 9");
	g_cv_on = register_cvar("st_satchel", "1");                 // 1: the satchel charge is offered
	g_cv_cost = register_cvar("st_satchel_cost", "150");        // credits from the side's pool
	g_cv_carry = register_cvar("st_satchel_carry", "2");        // on a man at once
	g_cv_max = register_cvar("st_satchel_max", "12");           // out at once, a side
	g_cv_fuse = register_cvar("st_satchel_fuse", "12");         // seconds until it goes off by itself
	g_cv_damage = register_cvar("st_satchel_damage", "700");    // to the vehicle it sits on
	g_cv_building = register_cvar("st_satchel_building", "400"); // to the building it sits on
	g_cv_remove = register_cvar("st_satchel_remove", "3");      // seconds an enemy Engineer takes to take one off
	g_cv_rocket = register_cvar("st_rocket_light", "1");        // 1: the light launcher is offered (needs mp.dll's part)
	g_cv_rocket_cost = register_cvar("st_rocket_light_cost", "100");
	g_cv_rocket_refill = register_cvar("st_rocket_light_refill", "40");   // the price of filling one he has
	register_cvar("st_rocket_light_spare", "2");                // mp.dll reads these three by name
	register_cvar("st_rocket_light_damage", "500");
	register_cvar("st_rocket_light_tank", "400");
	register_cvar("st_rocket_light_kit_spare", "2");
	register_cvar("st_rocket_light_reload", "8");
	g_cv_kit = register_cvar("st_satchel_kit", "1");            // satchels a Combat Engineer spawns with (0 none)
	g_cv_rocket_kit = register_cvar("st_rocket_light_kit", "1");   // 1: a Heavy spawns with a launcher
	g_maxplayers = get_maxplayers();
	if (!g_ready)
	{
		return;
	}
	register_clcmd("st_take_satchel", "cmd_take_satchel", -1, "- take a satchel charge at your Armory");
	register_clcmd("st_take_rocket", "cmd_take_rocket", -1, "- take or fill a light rocket launcher at your Armory");
	register_clcmd("st_satchel", "cmd_satchel", -1, "- stick or throw a satchel; an enemy Engineer: take one off");
	register_clcmd("st_satchel_fire", "cmd_fire", -1, "- set off your satchels");
	register_clcmd("say .satchel", "cmd_satchel");
	register_clcmd("say_team .satchel", "cmd_satchel");
	register_forward(FM_Touch, "fw_touch");
	register_forward(FM_PlayerPreThink, "fw_prethink");
	RegisterHam(Ham_Spawn, "player", "fw_spawn", 1);
	g_fw_placed = CreateMultiForward("st_satchel_placed", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	set_task(AV_TICK, "task_tick", AV_TASK, _, _, "b");
}

public plugin_cfg()
{
	g_cv_ff = get_cvar_pointer("st_vehicle_ff");
}

/* The satchel in the hand (mp.dll's and client.dll's weapon 51): h9_satchel is 1 when the game library has it and its models are
   there. The library is told the count, and does nothing on the buttons: those are read here. Without it, the commands alone. */
bool:in_hand()
{
	return get_cvar_num("h9_satchel") != 0;
}

/// how: "" the count alone, "select" into his hand, "place" one has left it, "fire" the thumb on the detonator.
hand_set(id, const how[] = "-")
{
	if (in_hand() && is_user_connected(id) && !is_user_bot(id))
	{
		// the last word: his charges still out, which keep the detonator in his hand when he carries none
		g_out_told[id] = charges_out(id);
		server_cmd("h9_satchel_set %d %d %s %d", id, g_carry[id], how, g_out_told[id]);
	}
}

charges_out(id)
{
	new n = 0;
	for (new i = 0; i < AV_MAX; i++)
	{
		if (g_ent[i] && g_by[i] == id)
		{
			n++;
		}
	}
	return n;
}

/// Turns a charge so that its back lies on the surface of normal n: z along n, x up a wall, else along `along` (the thrower's way).
orient(ent, const Float:n[3], const Float:along[3], Float:out[3])
{
	new Float:f[3], Float:len;
	f[0] = -n[0] * n[2];
	f[1] = -n[1] * n[2];
	f[2] = 1.0 - n[2] * n[2];
	len = floatsqroot(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
	if (len < 0.1)
	{
		new Float:d = along[0] * n[0] + along[1] * n[1] + along[2] * n[2];
		for (new k = 0; k < 3; k++)
		{
			f[k] = along[k] - n[k] * d;
		}
		len = floatsqroot(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
	}
	if (len < 0.001)
	{
		return;
	}
	for (new k = 0; k < 3; k++)
	{
		f[k] /= len;
	}
	new Float:ang[3];
	vector_to_angle(f, ang);
	// the model's right and up at no roll, then the roll that brings up onto n
	new Float:right[3], Float:up[3];
	right[0] = floatsin(ang[1], degrees);
	right[1] = -floatcos(ang[1], degrees);
	right[2] = 0.0;
	up[0] = right[1] * f[2] - right[2] * f[1];
	up[1] = right[2] * f[0] - right[0] * f[2];
	up[2] = right[0] * f[1] - right[1] * f[0];
	ang[2] = floatatan2(n[0] * right[0] + n[1] * right[1], n[0] * up[0] + n[1] * up[1] + n[2] * up[2], degrees);
	out = ang;
	set_pev(ent, pev_angles, ang);
}

public fw_prethink(id)
{
	if (!is_user_alive(id) || is_user_bot(id) || !active() || !in_hand())
	{
		return FMRES_IGNORED;
	}
	new model[40];
	pev(id, pev_viewmodel2, model, charsmax(model));
	if (!equali(model, "models/h9/v_satchel.mdl"))
	{
		return FMRES_IGNORED;
	}
	new pressed = pev(id, pev_button) & ~pev(id, pev_oldbuttons);
	new Float:now = get_gametime();
	if ((pressed & IN_ATTACK) && now >= g_hold_next[id])
	{
		g_hold_next[id] = now + 1.6;
		if (st_phase() == ST_PHASE_PLAY && !(g_have_veh && st_vehicle_seat(id) > 0))
		{
			place(id);
		}
	}
	else if (pressed & IN_ATTACK2)
	{
		cmd_fire(id);
	}
	return FMRES_IGNORED;
}

bool:active()
{
	return g_ready && g_have_st && st_active();
}

bool:friendly_fire()
{
	return g_cv_ff && get_pcvar_num(g_cv_ff) != 0;
}

/* ---- taking one at the Armory ---------------------------------------------------------------------------------------------------- */

bool:at_armory(id)
{
	new side = st_side(id), Float:me[3], Float:at[3];
	pev(id, pev_origin, me);
	new most = st_building_max();
	for (new b = 1; b <= most; b++)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && kind == ST_BLD_ARMORY && bs == side && alive && ready && pev_valid(ent))
		{
			pev(ent, pev_origin, at);
			if (get_distance_f(me, at) <= get_cvar_float("st_loadout_armory_range"))
			{
				return true;
			}
		}
	}
	return false;
}

/// Whether he has a gun, in his hand or not. The game's weapon list cannot say: every TS gun is its one weapon (get_user_weapons
/// gives 16 whatever he carries). ts_weaponstate answers gun by gun; where the TS module has no such native (or its mp.dll cannot
/// answer it, which reads as "no"), st_loadout's record of what the game told his client, and the gun in his hand.
bool:owns_gun(id, w)
{
	new ws[TSWS_SIZE];
	if (g_have_ws && ts_weaponstate(id, w, ws))
	{
		return true;
	}
	if (g_have_kit && st_kit_owns(id, w))
	{
		return true;
	}
	new clip, ammo, mode, extra;
	return ts_getuserwpn(id, clip, ammo, mode, extra) == w;
}

/// The launcher shares its rounds with the Barrett (the reserve is by caliber): mp.dll refuses it then, so nothing is charged.
bool:has_barrett(id)
{
	return owns_gun(id, TSW_M82A1);
}

bool:has_launcher(id)
{
	return owns_gun(id, AV_LAUNCHER);
}

price(id, what)
{
	if (what == ST_AV_ROCKET)
	{
		return get_pcvar_num(g_light[id] ? g_cv_rocket_refill : g_cv_rocket_cost);
	}
	return get_pcvar_num(g_cv_cost);
}

bool:rocket_offered()
{
	return get_pcvar_num(g_cv_rocket) != 0 && cvar_exists("h9_rocket_light_has");   // mp.dll's part is there; h9_rocket_light is its command, never a cvar
}

take_why(id, what)
{
	new side = st_side(id), bool:rocket = what == ST_AV_ROCKET;
	new bool:on = rocket ? rocket_offered() : (get_pcvar_num(g_cv_on) != 0);
	new have = rocket ? ((!g_light[id] && has_launcher(id)) ? 1 : 0) : g_carry[id];
	new most = rocket ? 1 : get_pcvar_num(g_cv_carry);
	return St_AvTakeWhy(what, on && side >= 1 && st_phase() == ST_PHASE_PLAY, is_user_alive(id) != 0, at_armory(id), have, most,
		side >= 1 ? st_pool_get(side) : 0, price(id, what), st_reserve_now());
}

public cmd_take_satchel(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	take(id, ST_AV_SATCHEL);
	return PLUGIN_HANDLED;
}

public cmd_take_rocket(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	take(id, ST_AV_ROCKET);
	return PLUGIN_HANDLED;
}

take(id, what)
{
	new why = take_why(id, what);
	new const text[][] = { "", "Not offered now.", "Not while dead.", "Go to your side's Armory.", "You carry all the satchels you can.",
		"You have a launcher already.", "Your side is short of credits." };
	if (why != ST_AV_OK)
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Not taken", "", "%s", text[why]);
		return;
	}
	if (what == ST_AV_ROCKET && !g_light[id] && has_barrett(id))
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Not taken", "", "Drop the Barrett first: it takes the launcher's rounds.");
		return;
	}
	new cost = price(id, what);
	st_pool_add(st_side(id), -cost);
	if (what == ST_AV_ROCKET)
	{
		// the command gives the launcher itself (never ts_giveweapon: he would own the big one and it would refuse)
		new bool:had = g_light[id];
		server_cmd("h9_rocket_light %d 1", id);
		server_exec();
		if (!has_launcher(id))
		{
			st_pool_add(st_side(id), cost);
			st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Not taken", "", "No launcher for you now.");
			return;
		}
		g_light[id] = true;
		g_light_kit[id] = false;
		st_notify(id, ST_NK_KIT, ST_NF_PERSONAL | ST_NF_GOOD, 0, "Rocket launcher", "", "Light rocket launcher %s: no lock-on. %d credits.", had ? "filled" : "taken", cost);
		return;
	}
	g_carry[id]++;
	hand_set(id, "select");
	st_notify(id, ST_NK_KIT, ST_NF_PERSONAL | ST_NF_GOOD, 0, "Satchel", "", "Satchel (%d carried): st_satchel sticks or throws it, st_satchel_fire sets it off. %d credits.", g_carry[id], cost);
}

public st_menu_ctx(id, ent, kind)
{
	if (!active() || kind != ST_CTX_BUILDING || ent <= 0 || !pev_valid(ent) || pev(ent, pev_iuser1) != ST_KIND_ARMORY || !is_user_alive(id))
	{
		return;
	}
	new note[24];
	if (get_pcvar_num(g_cv_on))
	{
		formatex(note, charsmax(note), "%c%d, %d of %d", 0xA2, price(id, ST_AV_SATCHEL), g_carry[id], get_pcvar_num(g_cv_carry));
		st_menu_row(g_carry[id] < get_pcvar_num(g_cv_carry) ? STM_ON : 0, "Take a satchel", note, "Sticks to a vehicle or building. Engineers spawn with one.", "av_satchel");
	}
	if (rocket_offered())
	{
		formatex(note, charsmax(note), "%c%d", 0xA2, price(id, ST_AV_ROCKET));
		st_menu_row((g_light[id] || !has_launcher(id)) ? STM_ON : 0, g_light[id] ? "Fill the light rocket" : "Take a light rocket", note, "Light anti-vehicle rockets, no lock-on. Heavies spawn with it.", "av_rocket");
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (active() && equal(action, "av_satchel"))
	{
		take(id, ST_AV_SATCHEL);
	}
	else if (active() && equal(action, "av_rocket"))
	{
		take(id, ST_AV_ROCKET);
	}
}

/* ---- placing, taking off, going off ----------------------------------------------------------------------------------------------- */

forget(id)
{
	if (g_carry[id] > 0)
	{
		g_carry[id] = 0;
		hand_set(id);
	}
	g_hold_next[id] = 0.0;
	g_work[id] = 0;
	if (g_light[id])
	{
		g_light[id] = false;
		server_cmd("h9_rocket_light %d 0", id);
	}
	g_kit_at[id] = 0.0;
	g_kit_left[id] = -1;
	g_kit_held[id] = 0;
	g_kit_rl[id] = false;
	g_light_kit[id] = false;
	g_rebuy[id] = false;
}

/* ---- the class kit: an Engineer's satchel, a Heavy's launcher ---------------------------------------------------------------- */

/// ts_matchmode armed him: the kit items follow its arm.
public tsm_armed(id)
{
	kit_due(id, 0.5);
}

/// st_loadout stripped and armed him again (an Armory, a class change): the launcher went with it.
public st_rearmed(id)
{
	if (!active() || id < 1 || id > g_maxplayers)
	{
		return;
	}
	if (g_light[id])
	{
		g_rebuy[id] = !g_light_kit[id];
		g_light[id] = false;
		server_cmd("h9_rocket_light %d 0", id);
	}
	g_kit_rl[id] = false;
	kit_due(id, 0.3);
}

kit_due(id, Float:after)
{
	if (g_ready && id >= 1 && id <= g_maxplayers)
	{
		g_kit_at[id] = get_gametime() + after;
	}
}

/// The light launcher in his hands, with `spare` rockets beyond the loaded one. False when the game library gave none.
bool:give_light(id, spare)
{
	new was = get_cvar_num("st_rocket_light_spare");
	set_cvar_num("st_rocket_light_spare", spare);
	server_cmd("h9_rocket_light %d 1", id);
	server_exec();
	set_cvar_num("st_rocket_light_spare", was);
	g_light[id] = has_launcher(id);
	return g_light[id];
}

kit(id)
{
	new phase = st_phase(), side = st_side(id);
	if (!active() || !is_user_alive(id) || side < 1 || phase < ST_PHASE_COUNTDOWN || phase > ST_PHASE_PLAY)
	{
		return;
	}
	new cls = tsm_class_of(id);
	if (get_pcvar_num(g_cv_on))
	{
		new bool:eng = cls > 0 && cls == tsm_class_of_perk(TSM_PERK_ENGINEER);
		if (g_kit_left[id] < 0)
		{
			g_kit_left[id] = max(get_pcvar_num(g_cv_kit), 0);
		}
		new back = St_AvKitBack(eng, g_kit_held[id], g_carry[id]);
		new give = St_AvKitGive(eng, g_kit_left[id], g_carry[id], get_pcvar_num(g_cv_carry));
		if (!eng)
		{
			g_kit_held[id] = 0;
		}
		g_carry[id] += give - back;
		g_kit_left[id] += back - give;
		g_kit_held[id] += give;
		if (give || back || g_carry[id] > 0)
		{
			hand_set(id);
		}
	}
	// a bot only with an rcbot that aims it at vehicles: an older one aims it at men and turrets only
	if ((is_user_bot(id) && !bots_aim_rockets()) || !rocket_offered())
	{
		return;
	}
	if (g_rebuy[id])
	{
		g_rebuy[id] = false;
		if (!has_launcher(id) && !has_barrett(id) && give_light(id, get_cvar_num("st_rocket_light_spare")))
		{
			g_kit_rl[id] = true;
			return;
		}
	}
	new bool:big = g_have_res && st_research_done(side, ST_RES_ROCKETS);
	new what = St_AvKitLauncher(true, get_pcvar_num(g_cv_rocket_kit), cls == ST_AV_CLASS_HEAVY, g_kit_rl[id], big);
	if (!what || has_barrett(id))
	{
		return;
	}
	if (what == 1)
	{
		if (has_launcher(id))
		{
			g_kit_rl[id] = true;
		}
		else if (give_light(id, get_cvar_num("st_rocket_light_kit_spare")))
		{
			g_light_kit[id] = true;
			g_kit_rl[id] = true;
		}
		return;
	}
	if (g_light[id])
	{
		g_light[id] = false;
		server_cmd("h9_rocket_light %d 0", id);
		server_exec();
	}
	if (!has_launcher(id))
	{
		ts_setuserslots(id, 999);
		ts_giveweapon(id, AV_LAUNCHER, AV_BIG_SPARE, 0);
	}
	g_kit_rl[id] = true;
}

/// rcbot_mm.dll registers rcbot_st_rockets, 1, once its bots take the launcher to enemy vehicles.
bool:bots_aim_rockets()
{
	new p = get_cvar_pointer("rcbot_st_rockets");
	return p && get_pcvar_num(p) > 0;
}

/* A bot Engineer has no weapon to hold (the game library's buttons are not rcbot's): he sticks his satchel on an enemy vehicle or
   building he stands beside, with nobody of his own side in reach of the blast. st_duty walks him there and away from it. */
bot_satchels()
{
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_carry[id] <= 0 || !is_user_alive(id) || !is_user_bot(id) || (g_have_veh && st_vehicle_seat(id) > 0))
		{
			continue;
		}
		new Float:eye[3], Float:ofs[3], Float:at[3], Float:dir[3], Float:end[3], Float:frac;
		pev(id, pev_origin, eye);
		pev(id, pev_view_ofs, ofs);
		for (new k = 0; k < 3; k++)
		{
			eye[k] += ofs[k];
		}
		new side = st_side(id), ent = g_maxplayers;
		while ((ent = st_sphere_next(ent, eye, AV_BOT_LOOK)) > 0)
		{
			new bool:vehicle, hs = target_side(ent, vehicle);
			if (hs < 1 || hs == side || carries_one(ent, side))
			{
				continue;
			}
			// towards its middle, a little over its floor: what the trace meets within a reach is what he sticks it on
			pev(ent, pev_origin, at);
			at[2] += 24.0;
			new Float:len = get_distance_f(eye, at);
			if (len < 1.0)
			{
				continue;
			}
			for (new k = 0; k < 3; k++)
			{
				dir[k] = (at[k] - eye[k]) / len;
				end[k] = eye[k] + dir[k] * AV_REACH;
			}
			engfunc(EngFunc_TraceLine, eye, end, DONT_IGNORE_MONSTERS, id, 0);
			get_tr2(0, TR_flFraction, frac);
			if (frac < 1.0 && get_tr2(0, TR_pHit) == ent)
			{
				get_tr2(0, TR_vecEndPos, end);
				if (!own_in_blast(id, side, end))
				{
					place(id, dir);
				}
				break;
			}
		}
	}
}

/// Whether anybody of a side but this one, a player or an AI soldier, is within the blast of a place.
bool:own_in_blast(id, side, const Float:at[3])
{
	new Float:o[3];
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (p != id && is_user_connected(p) && is_user_alive(p) && st_side(p) == side)
		{
			pev(p, pev_origin, o);
			if (get_distance_f(o, at) < AV_BLAST)
			{
				return true;
			}
		}
	}
	new e = g_maxplayers;
	while ((e = st_sphere_next(e, at, AV_BLAST)) > 0)
	{
		if (pev_valid(e) && (pev(e, pev_flags) & FL_MONSTER) && pev(e, pev_team) == side && pev(e, pev_deadflag) == DEAD_NO)
		{
			return true;
		}
	}
	return false;
}

bool:carries_one(target, side)
{
	for (new i = 0; i < AV_MAX; i++)
	{
		if (g_ent[i] && g_on_ent[i] == target && g_side[i] == side)
		{
			return true;
		}
	}
	return false;
}

public fw_spawn(id)
{
	if (g_ready && id >= 1 && id <= g_maxplayers)
	{
		forget(id);
	}
}

public client_disconnected(id)
{
	forget(id);
	for (new i = 0; i < AV_MAX; i++)
	{
		if (g_by[i] == id)
		{
			g_by[i] = 0;
		}
	}
}

drop(i)
{
	if (g_ent[i] && pev_valid(g_ent[i]))
	{
		engfunc(EngFunc_RemoveEntity, g_ent[i]);
	}
	g_ent[i] = 0;
}

clear_all()
{
	for (new i = 0; i < AV_MAX; i++)
	{
		drop(i);
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		forget(id);
	}
}

public st_match_start()
{
	clear_all();
	// those armed in the countdown are alive already: their kit items again
	for (new id = 1; id <= g_maxplayers; id++)
	{
		kit_due(id, 0.5);
	}
}

public st_match_won(winner, reasons)
{
	clear_all();
}

/// The side of the thing a satchel can sit on (a vehicle or a building), -1 when ent is neither.
target_side(ent, &bool:vehicle)
{
	vehicle = false;
	if (ent <= g_maxplayers || !pev_valid(ent))
	{
		return -1;
	}
	if (g_have_veh && st_vehicle_of(ent) > 0)
	{
		vehicle = true;
		return pev(ent, pev_team);
	}
	new most = st_building_max();
	for (new b = 1; b <= most; b++)
	{
		new side, e, kind, bool:alive, bool:ready;
		if (st_building_info(b, side, e, kind, alive, ready) && e == ent && alive)
		{
			return side;
		}
	}
	return -1;
}

/// The enemy satchel within reach, -1 none.
near_enemy(id)
{
	new Float:me[3], Float:at[3], Float:best = AV_REACH, found = -1, side = st_side(id);
	pev(id, pev_origin, me);
	for (new i = 0; i < AV_MAX; i++)
	{
		if (g_ent[i] && pev_valid(g_ent[i]) && g_side[i] != side)
		{
			pev(g_ent[i], pev_origin, at);
			new Float:d = get_distance_f(me, at);
			if (d < best)
			{
				best = d;
				found = i;
			}
		}
	}
	return found;
}

public cmd_satchel(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (!is_user_alive(id) || st_phase() != ST_PHASE_PLAY || (g_have_veh && st_vehicle_seat(id) > 0))
	{
		return PLUGIN_HANDLED;
	}
	new i = near_enemy(id), cls = tsm_class_of(id);
	if (i >= 0 && cls > 0 && cls == tsm_class_of_perk(TSM_PERK_ENGINEER))
	{
		g_work[id] = g_ent[i];
		g_from[id] = get_gametime();
		pev(id, pev_origin, g_stand[id]);
		st_notify(id, ST_NK_DEMOLITION, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Satchel", "", "Taking the satchel off: stand still.");
		return PLUGIN_HANDLED;
	}
	place(id);
	return PLUGIN_HANDLED;
}

place(id, const Float:aim[3] = { 0.0, 0.0, 0.0 })
{
	new side = st_side(id), n = 0, free = -1;
	if (!get_pcvar_num(g_cv_on) || side < 1 || g_carry[id] <= 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No satchel", "", "You carry no satchel: take one at your Armory.");
		return;
	}
	for (new i = 0; i < AV_MAX; i++)
	{
		if (!g_ent[i])
		{
			free = i;
		}
		else if (g_side[i] == side)
		{
			n++;
		}
	}
	if (free < 0 || n >= get_pcvar_num(g_cv_max))
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Satchels", "", "Your side has all its satchels out.");
		return;
	}
	new Float:eye[3], Float:ofs[3], Float:ang[3], Float:fwd[3], Float:end[3], Float:frac;
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, fwd);
	if (aim[0] != 0.0 || aim[1] != 0.0 || aim[2] != 0.0)
	{
		fwd = aim;
	}
	for (new k = 0; k < 3; k++)
	{
		eye[k] += ofs[k];
		end[k] = eye[k] + fwd[k] * AV_REACH;
	}
	engfunc(EngFunc_TraceLine, eye, end, DONT_IGNORE_MONSTERS, id, 0);
	get_tr2(0, TR_flFraction, frac);
	new hit = get_tr2(0, TR_pHit), bool:vehicle;
	new hs = frac < 1.0 ? target_side(hit, vehicle) : -1;
	if (hs == side && !friendly_fire())
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Satchel", "", "Not on your own side's.");
		return;
	}
	new Float:at[3], Float:nrm[3] = { 0.0, 0.0, 1.0 };
	if (frac < 1.0)
	{
		get_tr2(0, TR_vecEndPos, at);
		get_tr2(0, TR_vecPlaneNormal, nrm);
		for (new k = 0; k < 3; k++)
		{
			at[k] += nrm[k] * 2.0;
		}
	}
	else
	{
		for (new k = 0; k < 3; k++)
		{
			at[k] = eye[k] + fwd[k] * 24.0;
		}
	}
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (ent <= 0)
	{
		return;
	}
	set_pev(ent, pev_classname, g_name);
	engfunc(EngFunc_SetModel, ent, g_has_wmodel ? g_wmodel : g_model);
	set_pev(ent, pev_skin, side);   // w_satchel: 1 blue, 2 red
	set_pev(ent, pev_team, side);
	set_pev(ent, pev_owner, id);
	engfunc(EngFunc_SetOrigin, ent, at);
	if (frac < 1.0)
	{
		set_pev(ent, pev_movetype, MOVETYPE_NONE);
		set_pev(ent, pev_solid, SOLID_NOT);
	}
	else
	{
		new Float:vel[3];
		for (new k = 0; k < 3; k++)
		{
			vel[k] = fwd[k] * AV_THROW;
		}
		vel[2] += 120.0;
		engfunc(EngFunc_SetSize, ent, Float:{ -4.0, -4.0, 0.0 }, Float:{ 4.0, 4.0, 6.0 });
		set_pev(ent, pev_movetype, MOVETYPE_TOSS);
		set_pev(ent, pev_solid, SOLID_TRIGGER);
		set_pev(ent, pev_velocity, vel);
	}
	new Float:now = get_gametime();
	g_ent[free] = ent;
	g_side[free] = side;
	g_by[free] = id;
	g_on_ent[free] = 0;
	g_lit[free] = false;
	g_placed[free] = now;
	g_boom[free] = now + floatmax(get_pcvar_float(g_cv_fuse), 1.0);
	g_show[free] = 0.0;
	orient(ent, nrm, fwd, g_ang[free]);
	new model[40];
	pev(id, pev_viewmodel2, model, charsmax(model));
	if (in_hand() && equali(model, "models/h9/v_satchel.mdl"))
	{
		g_show[free] = now + 0.43;   // the view model carries it that long
		set_pev(ent, pev_effects, pev(ent, pev_effects) | EF_NODRAW);
	}
	g_beep[free] = now;
	g_carry[id]--;
	hand_set(id, "place");
	emit_sound(ent, CHAN_ITEM, g_snd_place, VOL_NORM, ATTN_NORM, 0, PITCH_NORM);
	if (hs >= 0)
	{
		stick(free, hit, at, vehicle);
	}
	new ret;
	ExecuteForward(g_fw_placed, ret, id, ent, hs >= 0 ? hit : 0);
}

/// The satchel rides on the thing from here on. A vehicle's crew is told; its bots get out, unless it flies.
stick(i, target, const Float:at[3], bool:vehicle)
{
	new Float:o[3], Float:a[3];
	pev(target, pev_origin, o);
	pev(target, pev_angles, a);
	new Float:c = floatcos(a[1], degrees), Float:s = floatsin(a[1], degrees);
	new Float:dx = at[0] - o[0], Float:dy = at[1] - o[1];
	g_on_ent[i] = target;
	g_off[i][0] = dx * c + dy * s;
	g_off[i][1] = dy * c - dx * s;
	g_off[i][2] = at[2] - o[2];
	new Float:own[3];
	pev(g_ent[i], pev_angles, own);
	g_ang[i] = own;
	g_ang[i][1] = own[1] - a[1];
	set_pev(g_ent[i], pev_movetype, MOVETYPE_NONE);
	set_pev(g_ent[i], pev_solid, SOLID_NOT);
	set_pev(g_ent[i], pev_velocity, Float:{ 0.0, 0.0, 0.0 });
	if (!vehicle)
	{
		return;
	}
	new type = pev(target, pev_iuser1);
	new bool:flies = type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_alive(id) || pev(id, pev_owner) != target)
		{
			continue;
		}
		if (!is_user_bot(id))
		{
			st_notify(id, ST_NK_DEMOLITION, ST_NL_ALERT | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Satchel", "", "A SATCHEL IS ON YOUR VEHICLE: get out! An Engineer can take it off.");
		}
		else if (!flies)
		{
			st_vehicle_unboard(id);
		}
	}
}

/// A thrown one lands on a vehicle or a building.
public fw_touch(ent, other)
{
	if (!g_ready || ent <= g_maxplayers || !pev_valid(ent) || other <= g_maxplayers)
	{
		return FMRES_IGNORED;
	}
	for (new i = 0; i < AV_MAX; i++)
	{
		if (g_ent[i] == ent && !g_on_ent[i])
		{
			new bool:vehicle, side = target_side(other, vehicle);
			if (side >= 0 && (side != g_side[i] || friendly_fire()))
			{
				new Float:at[3];
				pev(ent, pev_origin, at);
				// the face it struck, along its flight
				new Float:v[3], Float:from[3], Float:to[3], Float:frac, Float:len;
				pev(ent, pev_velocity, v);
				len = floatsqroot(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
				if (len > 1.0)
				{
					for (new k = 0; k < 3; k++)
					{
						v[k] /= len;
						from[k] = at[k] - v[k] * 32.0;
						to[k] = at[k] + v[k] * 32.0;
					}
					engfunc(EngFunc_TraceLine, from, to, DONT_IGNORE_MONSTERS, ent, 0);
					get_tr2(0, TR_flFraction, frac);
					if (frac < 1.0)
					{
						new Float:n[3];
						get_tr2(0, TR_vecPlaneNormal, n);
						get_tr2(0, TR_vecEndPos, at);
						for (new k = 0; k < 3; k++)
						{
							at[k] += n[k] * 2.0;
						}
						engfunc(EngFunc_SetOrigin, ent, at);
						orient(ent, n, v, g_ang[i]);
					}
				}
				stick(i, other, at, vehicle);
			}
			break;
		}
	}
	return FMRES_IGNORED;
}

public cmd_fire(id)
{
	if (!active() || !is_user_alive(id))
	{
		return PLUGIN_HANDLED;
	}
	new Float:now = get_gametime(), bool:any = false;
	for (new i = 0; i < AV_MAX; i++)
	{
		if (g_ent[i] && g_by[i] == id && St_SatchelArmed(g_placed[i], now))
		{
			g_boom[i] = now;
			any = true;
		}
	}
	if (any)
	{
		hand_set(id, "fire");
	}
	return PLUGIN_HANDLED;
}

burst(i)
{
	new ent = g_ent[i], on = g_on_ent[i], side = g_side[i], by = g_by[i], Float:at[3];
	pev(ent, pev_origin, at);
	g_ent[i] = 0;
	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, at, 0);
	write_byte(TE_EXPLOSION);
	engfunc(EngFunc_WriteCoord, at[0]);
	engfunc(EngFunc_WriteCoord, at[1]);
	engfunc(EngFunc_WriteCoord, at[2] + 20.0);
	write_short(g_spr_boom);
	write_byte(30);
	write_byte(15);
	write_byte(0);
	message_end();
	if (by < 1 || !is_user_connected(by) || st_side(by) != side)
	{
		by = ent;
	}
	new bool:vehicle;
	if (on && target_side(on, vehicle) >= 0)
	{
		ExecuteHamB(Ham_TakeDamage, on, ent, by, get_pcvar_float(vehicle ? g_cv_damage : g_cv_building), DMG_BLAST);
	}
	// men close by
	new other = 0;
	while ((other = st_sphere_next(other, at, AV_BLAST)) > 0)
	{
		new bool:player = other <= g_maxplayers;
		if (!pev_valid(other) || (player ? !is_user_alive(other) : !(pev(other, pev_flags) & FL_MONSTER)))
		{
			continue;
		}
		if ((player ? st_side(other) : pev(other, pev_team)) == side && other != by && !get_cvar_num("mp_friendlyfire"))
		{
			continue;
		}
		new Float:o[3];
		pev(other, pev_origin, o);
		new Float:hurt = St_SatchelHurt(get_distance_f(at, o), AV_BLAST, AV_BLAST_HURT);
		if (hurt > 0.0)
		{
			ExecuteHamB(Ham_TakeDamage, other, ent, by, hurt, DMG_BLAST);
		}
	}
	engfunc(EngFunc_RemoveEntity, ent);
}

/// The beep's lamp: a red glow shell on, off.
blink(i)
{
	g_lit[i] = !g_lit[i];
	set_pev(g_ent[i], pev_renderfx, g_lit[i] ? kRenderFxGlowShell : kRenderFxNone);
	set_pev(g_ent[i], pev_renderamt, g_lit[i] ? 40.0 : 0.0);
	set_pev(g_ent[i], pev_rendercolor, Float:{ 255.0, 0.0, 0.0 });
}

public task_tick()
{
	if (!g_have_st)
	{
		return;
	}
	new Float:now = get_gametime();
	// a new life's arsenal starts without it
	if (now - g_hold_told >= 2.0 || now < g_hold_told)
	{
		g_hold_told = now;
		for (new id = 1; id <= g_maxplayers; id++)
		{
			if (is_user_alive(id) && (g_carry[id] > 0 || charges_out(id) > 0))
			{
				hand_set(id);
			}
		}
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_kit_at[id] > 0.0 && now >= g_kit_at[id])
		{
			g_kit_at[id] = 0.0;
			kit(id);
		}
	}
	if (st_phase() == ST_PHASE_PLAY && get_pcvar_num(g_cv_on) && (now >= g_bot_next || now < g_bot_next - 1.0))
	{
		g_bot_next = now + 0.5;
		bot_satchels();
	}
	// one of his is gone (blown up, taken off, cleared): told at once, or the detonator stays in his hand
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_out_told[id] > 0 && charges_out(id) != g_out_told[id])
		{
			g_out_told[id] = 0;
			hand_set(id);
		}
	}
	for (new i = 0; i < AV_MAX; i++)
	{
		new ent = g_ent[i];
		if (!ent)
		{
			continue;
		}
		if (!pev_valid(ent))
		{
			g_ent[i] = 0;
			continue;
		}
		new on = g_on_ent[i];
		if (on)
		{
			if (!pev_valid(on))
			{
				g_on_ent[i] = 0;
				set_pev(ent, pev_movetype, MOVETYPE_TOSS);
			}
			else
			{
				new Float:o[3], Float:a[3], Float:p[3];
				pev(on, pev_origin, o);
				pev(on, pev_angles, a);
				new Float:c = floatcos(a[1], degrees), Float:s = floatsin(a[1], degrees);
				p[0] = o[0] + g_off[i][0] * c - g_off[i][1] * s;
				p[1] = o[1] + g_off[i][0] * s + g_off[i][1] * c;
				p[2] = o[2] + g_off[i][2];
				engfunc(EngFunc_SetOrigin, ent, p);
				new Float:turned[3];
				turned = g_ang[i];
				turned[1] += a[1];
				set_pev(ent, pev_angles, turned);
			}
		}
		if (g_show[i] > 0.0 && now >= g_show[i])
		{
			g_show[i] = 0.0;
			set_pev(ent, pev_effects, pev(ent, pev_effects) & ~EF_NODRAW);
		}
		if (now >= g_boom[i])
		{
			burst(i);
			continue;
		}
		if (now >= g_beep[i])
		{
			g_beep[i] = now + St_SatchelBeep(g_boom[i] - now);
			emit_sound(ent, CHAN_ITEM, g_snd_beep, 0.8, ATTN_NORM, 0, PITCH_NORM);
			blink(i);
		}
	}
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (g_work[id])
		{
			taking_off(id, now);
		}
	}
}

taking_off(id, Float:now)
{
	new ent = g_work[id], i = 0;
	while (i < AV_MAX && g_ent[i] != ent)
	{
		i++;
	}
	new Float:p[3];
	if (is_user_alive(id))
	{
		pev(id, pev_origin, p);
	}
	if (i >= AV_MAX || !is_user_alive(id) || get_distance_f(p, g_stand[id]) > 16.0 || (pev(id, pev_button) & IN_ATTACK))
	{
		g_work[id] = 0;
		return;
	}
	if (now - g_from[id] >= get_pcvar_float(g_cv_remove))
	{
		g_work[id] = 0;
		drop(i);
		st_notify(id, ST_NK_DEMOLITION, ST_NL_INFO | ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Satchel", "", "The satchel is off.");
	}
}
