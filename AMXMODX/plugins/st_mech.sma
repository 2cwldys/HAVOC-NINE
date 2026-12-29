/*
 * st_mech.sma -- STRATEGY: the Mech walker, a vehicle (docs\STRATEGY.txt 8.5, 8.10.11; M3).
 *
 * In Strategy the Mech is no class (10.1): it is a WALKER the factory builds (.request walker) and anybody of its side climbs into. A
 * walker stands in the world as the Mech's own model (mech_msr_bot, mech_ins_bot; a neutral one mech_bm_bot). The use key on it climbs
 * in; the use key again climbs out, beside it. It is the Apollo RP mech's enter and exit (ARP_H9Mech.sma: climb_in, climb_out), ported
 * here with none of the roleplay's inventory, items, owners or file: Strategy's own kit is put away and handed back.
 *
 * CLIMBING IN. His weapons are taken (their state kept here: ts_takeweapon), his health and armour kept; then he IS the Mech:
 *   - the Mech's model on him, drawn for everyone (AddToFullPack, over the class model the match mode enforces) in the skin its health
 *     asks for (0 whole, 1 damaged under tsm_mech_wear percent of its health, 2 wrecked under half of that: ts_mechwarrior's rule and
 *     the models' own skins); pev model names it too, so ts_matchmode's Mech code hears his steps and his hum, draws the minigun's view
 *     model and the M60's flash and tracers, and keeps him from picking weapons up (wears_mech);
 *   - the walker's health is his (st_mech_health full, 300), no armour; every hit on him x st_mech_resist (0.25: the Mech's 75 percent
 *     off), the laser rifle and the red laser MG42 x tsm_mech_laser_mult before that, as for the match mode's Mech;
 *   - st_mech_speed of the run speed (0.60), written every frame after the game's own;
 *   - the Mech's arms: the M60E3 (32) with what is left in it and the rocket launcher (41: ts_mechrocket's 4-rocket salvo) with its
 *     rockets; the mark reTS reads in pev fuser4: no drop, no disarm, no death scatter;
 *   - the Mech's effects (ts_mechwarrior's, which draws them only for the Mech class): a thruster from his back while he stunts or
 *     super-jumps, a ring of dust where he lands hard, sparks and black smoke under tsm_mech_smoke percent;
 *   - the power-on sounds (the Apollo RP mech's: the hatch clamps, the hydraulics, the systems, the reactor spooling up, the stand).
 * CLIMBING OUT (the use key, on the ground and standing): a free place beside him takes him; the walker stands where he stood with what
 * it has left (its health, its guns' rounds and rockets), and his own health, armour, model and weapons come back. A pilot who dies:
 * the walker explodes (the explosion, its metal debris, his faction's soldier thrown out dead: h9_mechpilot.inc) and is gone. A pilot
 * who leaves the server: the walker stands where he was.
 * A STANDING walker can be shot (x st_mech_resist); at 0 it explodes and is gone.
 *
 * FOR THE OTHER PLUGINS. The walker is an entity of class h9_veh_walker (an info_target), so st_vehicles keeps it in its table as type
 * ST_VEH_WALKER (7) with the reTS vehicles: pev team its side, iuser1 7, iuser2 1 while piloted, iuser3 1 once destroyed, health and
 * max_health, euser1 its pilot; a pilot's pev owner is his walker (st_menu leaves him his use key; st_vehicles names it in a kill).
 * Natives (include\st_api.inc's ST_VEHICLES block, library "st_mech"): st_walker_spawn, st_walker_board, st_walker_leave,
 * st_walker_remove; st_vehicles calls them for its own natives' walkers (st_vehicle_spawn "walker", st_vehicle_board, st_vehicle_unboard,
 * st_vehicle_despawn), so st_factory and st_menu need nothing of their own. st_vehicle_rearm refills a standing walker's rounds.
 *
 * ONLY IN STRATEGY: with st_active() false (any other map, ARP and adventure included) nothing here runs: ARP_H9Mech keeps the roleplay's
 * mech, which this plugin never touches.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 * Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <fun>
#include <hamsandwich>
#include <tsfun>
#include <h9_mechpilot>
#include <tsm_api>
#include <st_api>
#include <st_dev>
#include <st_side>
#include <st_vff>

#define PLUGIN  "ST Mech Walker"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define SW_CLASS        "h9_veh_walker"
#define SW_MAX          16              // walkers at once
#define SW_SLOTS        129
#define SW_WEAPONS      50              // TS's weapons and H9's (ApolloRP_TS.inc TS_MAX_WEAPONS)
#define SW_KEEP         24              // weapons kept for one pilot
#define SW_M60          32
#define SW_ROCKET       41
#define SW_FLAG         29              // TS's briefcase: never taken
#define SW_TICK         0.1
#define SW_TASK_TICK    83500
#define SW_TASK_SEQ     83600           // + a running number
#define SW_TASK_AFTER   83800           // + player: after a pilot's death
#define SW_TASK_GONE    83950           // + walker slot: a destroyed walker's entity goes
#define SW_RUN_MAX      330.0           // TS's own fastest run (msscript raises sv_maxspeed past it)
#define SW_STUNT_MASK   0x10c10         // TS's own "is stunting" bits in pev iuser4 (reTS player.cpp)
#define SW_LEAP_UP      250.0           // leaving the ground this fast upward is a super-jump
#define SW_LAND_Z       -300.0          // a fall this fast raises dust
#define SW_LAND_Z_FULL  -900.0
#define SW_USE          32              // IN_USE

#define SND_THRUST      "weapons/rocketfire1.wav"
#define SND_BOOM        "weapons/explode3.wav"
#define SND_DOWN        "death/droid_powerdown.wav"
#define MDL_GIBS        "models/mechgibs.mdl"

new g_side_model[ST_SIDES_MAX + 1][32] = { "mech_bm_bot", "mech_msr_bot", "mech_ins_bot", "mech_bm_bot", "mech_bm_bot" };   // the walker's player model per side (st_mech_model1 .. 4 change the sides'; 3 and 4: the neutral walker)
new g_pilot_name[ST_SIDES_MAX + 1][32];   // the dead pilot's model per side (0 free, 1 .. 4): st_mech_pilot1 .. 4, else tsm_class1's, else h9_mechpilot.inc's
new const g_hit_snd[][] = { "debris/metal1.wav", "debris/metal2.wav", "debris/metal3.wav", "debris/metal4.wav", "debris/metal5.wav" };
new const g_spark_snd[][] = { "buttons/spark1.wav", "buttons/spark3.wav", "buttons/spark4.wav", "buttons/spark5.wav", "buttons/spark6.wav" };

enum _:STEP
{
	Float:ST_AT,
	ST_SND[40],
	Float:ST_VOL,
	ST_PITCH,
	ST_CHAN
}
// the Apollo RP mech's power sequences (ARP_H9Mech.sma g_PowerOn, g_PowerOff)
new const g_power_on[][STEP] =
{
	{ 0.00, "h9/ship_clamp.wav", 0.9, 100, CHAN_ITEM },
	{ 0.35, "ambience/loader_hydra1.wav", 1.0, 95, CHAN_BODY },
	{ 0.80, "buttons/button9.wav", 0.6, 100, CHAN_VOICE },
	{ 1.00, "buttons/button9.wav", 0.6, 115, CHAN_VOICE },
	{ 1.10, "h9/ship_takeoff.wav", 0.7, 100, CHAN_STREAM },
	{ 1.25, "buttons/button3.wav", 0.6, 125, CHAN_VOICE },
	{ 2.40, "ambience/loader_step1.wav", 1.0, 100, CHAN_AUTO },
	{ 2.90, "items/suitchargeok1.wav", 0.6, 100, CHAN_VOICE },
	{ 3.20, "h9/ship_takeoff.wav", 0.0, 100, CHAN_STREAM }
};
new const g_power_off[][STEP] =
{
	{ 0.00, "h9/ship_cutoff.wav", 0.8, 110, CHAN_STREAM },
	{ 0.40, "ambience/steamburst1.wav", 0.7, 100, CHAN_ITEM },
	{ 1.00, "ambience/loader_hydra1.wav", 0.9, 80, CHAN_BODY },
	{ 1.70, "ambience/loader_step1.wav", 1.0, 90, CHAN_AUTO },
	{ 2.20, "h9/ship_clamp.wav", 0.8, 85, CHAN_AUTO },
	{ 2.60, "h9/ship_cutoff.wav", 0.0, 110, CHAN_STREAM }
};
new bool:g_on_ok[sizeof g_power_on], bool:g_off_ok[sizeof g_power_off];
new bool:g_hit_ok[sizeof g_hit_snd], bool:g_spark_ok[sizeof g_spark_snd];
new bool:g_snd_thrust, bool:g_snd_boom, bool:g_snd_down;
new g_model_idx[ST_SIDES + 1];             // the three Mech models (0: not on disk)
new g_spr_flash, g_spr_smoke, g_spr_bigdust, g_spr_billow, g_spr_boom, g_mdl_gibs;
new bool:g_pilot_ok[ST_SIDES + 1];

// the walkers: slot 0 .. SW_MAX - 1
new g_ent[SW_MAX];              // its entity (0: a free slot)
new g_side[SW_MAX];
new g_pilot[SW_MAX];            // the player in it, 0 none
new Float:g_hp[SW_MAX];         // a standing walker's health (a piloted one's is its pilot's)
new g_m60[SW_MAX][TSWS_SIZE];   // its M60's state (g_m60_set: once it has been in a pilot's hands)
new bool:g_m60_set[SW_MAX];
new g_rockets[SW_MAX];
new Float:g_smoke_at[SW_MAX];

// the pilots: by player
new g_in[SW_SLOTS];             // his walker's slot + 1, 0 none
new Float:g_own_hp[SW_SLOTS], g_own_armor[SW_SLOTS], g_slots[SW_SLOTS];
new g_kept_n[SW_SLOTS], g_kept[SW_SLOTS][SW_KEEP][TSWS_SIZE + 1];
new g_pev_model[SW_SLOTS][64];
new bool:g_was_stunt[SW_SLOTS], bool:g_was_air[SW_SLOTS], bool:g_stunt_air[SW_SLOTS], bool:g_leap[SW_SLOTS], bool:g_flip[SW_SLOTS];
new Float:g_fall_z[SW_SLOTS];
new g_old_buttons[SW_SLOTS];
new Float:g_entered[SW_SLOTS];

new g_maxplayers, g_seq_run;
new bool:g_have_core = true;
new g_cv_on, g_cv_health, g_cv_resist, g_cv_speed, g_cv_rockets, g_cv_reserve;
new g_cv_wear, g_cv_smoke, g_cv_laser, g_cv_fx, g_cv_reach;

/* ---- start -------------------------------------------------------------------------------------------------------------------- */

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_mech");
	register_native("st_walker_spawn", "nat_spawn");
	register_native("st_walker_board", "nat_board");
	register_native("st_walker_leave", "nat_leave");
	register_native("st_walker_remove", "nat_remove");
	register_native("st_walker_rearm", "nat_rearm");
	register_native("st_walker_repair", "nat_repair");
	register_native("st_walker_ammo", "nat_ammo");
}

public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3) || equal(name, "tsm_", 4))
	{
		g_have_core = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

bool:sound_ok(const name[])
{
	new path[96];
	formatex(path, charsmax(path), "sound/%s", name);
	if (!file_exists(path, true))
	{
		return false;
	}
	precache_sound(name);
	return true;
}

sprite_ok(const path[])
{
	return file_exists(path, true) ? precache_model(path) : 0;
}

/// The models of the sides, as the cvars name them (registered here: plugin_precache runs before plugin_init). The walker's: st_mech_model1 /
/// st_mech_model2 (a folder of models/player; blank keeps mech_msr_bot / mech_ins_bot; the match mode knows a Mech by "mech_msr" or "mech_ins" in the
/// name, so a model of another name is the walker's body in the world only). The pilot's: st_mech_pilot1 / st_mech_pilot2, blank: the side's first
/// Assault model (tsm_class1), else h9_mechpilot.inc's.
models_read()
{
	new word[32], cv_walker[ST_SIDES_MAX + 1], cv_pilot[ST_SIDES_MAX + 1];
	cv_walker[1] = register_cvar("st_mech_model1", "");   // side 1's Mech walker model (a folder of models/player); blank: mech_msr_bot
	cv_walker[2] = register_cvar("st_mech_model2", "");   // side 2's Mech walker model; blank: mech_ins_bot
	cv_walker[3] = register_cvar("st_mech_model3", "");   // side 3's; blank: the neutral walker
	cv_walker[4] = register_cvar("st_mech_model4", "");   // side 4's; blank: the neutral walker
	cv_pilot[1] = register_cvar("st_mech_pilot1", "");    // side 1's dead pilot's model; blank: the first model of side 1 in tsm_class1
	cv_pilot[2] = register_cvar("st_mech_pilot2", "");    // side 2's dead pilot's model; blank: the first model of side 2 in tsm_class1
	cv_pilot[3] = register_cvar("st_mech_pilot3", "");    // side 3's; blank: h9_mechpilot.inc's neutral one
	cv_pilot[4] = register_cvar("st_mech_pilot4", "");    // side 4's; blank: h9_mechpilot.inc's neutral one
	copy(g_pilot_name[0], charsmax(g_pilot_name[]), H9PILOT_FREE);
	copy(g_pilot_name[1], charsmax(g_pilot_name[]), H9PILOT_MSR);
	copy(g_pilot_name[2], charsmax(g_pilot_name[]), H9PILOT_INS);
	copy(g_pilot_name[3], charsmax(g_pilot_name[]), H9PILOT_FREE);
	copy(g_pilot_name[4], charsmax(g_pilot_name[]), H9PILOT_FREE);
	for (new s = 1; s <= St_Sides(); s++)
	{
		get_pcvar_string(cv_walker[s], word, charsmax(word));
		trim(word);
		if (!word[0] && s > 2)
		{
			st_faction_model(s, "mech", word, charsmax(word));
		}
		if (word[0])
		{
			copy(g_side_model[s], charsmax(g_side_model[]), word);
		}
		get_pcvar_string(cv_pilot[s], word, charsmax(word));
		trim(word);
		if (!word[0] && s > 2)
		{
			st_faction_model(s, "pilot", word, charsmax(word));
		}
		if (!word[0])
		{
			st_class_side_model(1, s, word, charsmax(word));
		}
		if (word[0])
		{
			copy(g_pilot_name[s], charsmax(g_pilot_name[]), word);
		}
	}
}

/// Only on a Strategy map: the models, sprites and sounds of the walker. Elsewhere nothing is precached.
public plugin_precache()
{
	new map[32];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6))
	{
		return;
	}
	models_read();
	for (new s = 0; s < St_Sides() + 1; s++)
	{
		new path[96];
		formatex(path, charsmax(path), "models/player/%s/%s.mdl", g_side_model[s], g_side_model[s]);
		g_model_idx[s] = file_exists(path, true) ? precache_model(path) : 0;
	}
	g_spr_flash = sprite_ok("sprites/afire.spr");
	g_spr_smoke = sprite_ok("sprites/h9_rocket_smoke.spr");
	g_spr_bigdust = sprite_ok("sprites/taxi_dust.spr");
	g_spr_billow = sprite_ok("sprites/black_smoke1.spr");
	g_spr_boom = sprite_ok("sprites/zerogxplode.spr");
	g_mdl_gibs = sprite_ok(MDL_GIBS);
	for (new s = 0; s < St_Sides() + 1; s++)
	{
		g_pilot_ok[s] = h9pilot_precache(g_pilot_name[s]);
	}
	g_snd_thrust = sound_ok(SND_THRUST);
	g_snd_boom = sound_ok(SND_BOOM);
	g_snd_down = sound_ok(SND_DOWN);
	for (new i = 0; i < sizeof g_hit_snd; i++)
	{
		g_hit_ok[i] = sound_ok(g_hit_snd[i]);
	}
	for (new i = 0; i < sizeof g_spark_snd; i++)
	{
		g_spark_ok[i] = sound_ok(g_spark_snd[i]);
	}
	for (new i = 0; i < sizeof g_power_on; i++)
	{
		g_on_ok[i] = sound_ok(g_power_on[i][ST_SND]);
	}
	for (new i = 0; i < sizeof g_power_off; i++)
	{
		g_off_ok[i] = sound_ok(g_power_off[i][ST_SND]);
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on      = register_cvar("st_mech",          "1");     // 0: no walker is made, and none can be climbed into
	g_cv_health  = register_cvar("st_mech_health",   "300");   // a walker's full health (8.5); every hit x st_mech_resist
	g_cv_resist  = register_cvar("st_mech_resist",   "0.25");  // the share of a hit a walker takes (8.5: the Mech's 75 percent off)
	g_cv_speed   = register_cvar("st_mech_speed",    "0.60");  // a walker's speed, a share of the run speed (8.5: 198)
	g_cv_rockets = register_cvar("st_mech_rockets",  "12");    // a new walker's rockets (three salvos of 4)
	g_cv_reserve = register_cvar("st_mech_m60",      "200");   // a new walker's M60 rounds beside its 100 in the gun
	g_cv_reach   = register_cvar("st_mech_reach",    "96");    // how near a walker the use key climbs in
	g_cv_fx      = register_cvar("st_mech_fx",       "1");     // 1: the thruster, the landing dust, the damaged walker's smoke; 0 none
	g_maxplayers = get_maxplayers();

	RegisterHam(Ham_TakeDamage, "info_target", "ham_walker_hurt");
	RegisterHam(Ham_ObjectCaps, "info_target", "ham_walker_caps");
	RegisterHam(Ham_Use, "info_target", "ham_walker_use");
	RegisterHam(Ham_TraceAttack, "info_target", "ham_walker_traced");
	RegisterHam(Ham_TakeDamage, "player", "ham_pilot_hurt");
	RegisterHam(Ham_Killed, "player", "ham_pilot_killed", 1);
	register_forward(FM_CmdStart, "fw_cmdstart");
	register_forward(FM_PlayerPreThink, "fw_prethink_post", 1);
	register_forward(FM_PlayerPostThink, "fw_postthink_post", 1);
	register_forward(FM_AddToFullPack, "fw_addtofullpack_post", 1);
	register_clcmd("drop", "cmd_drop");
	register_concmd("amx_st_walker", "cmd_walker", ADMIN_CFG, " [side 0-2] | list - STRATEGY: a Mech walker at your aim (a test)");
	set_task(SW_TICK, "task_tick", SW_TASK_TICK, _, _, "b");
}

public plugin_cfg()
{
	// the match mode's own rules for the Mech, read where they are registered (ts_mechwarrior, ts_matchmode)
	g_cv_wear = get_cvar_pointer("tsm_mech_wear");
	g_cv_smoke = get_cvar_pointer("tsm_mech_smoke");
	g_cv_laser = get_cvar_pointer("tsm_mech_laser_mult");
}

bool:active()
{
	return g_have_core && get_pcvar_num(g_cv_on) != 0 && st_active();
}

Float:full_hp()
{
	return floatmax(get_pcvar_float(g_cv_health), 1.0);
}

/* ---- the walkers ------------------------------------------------------------------------------------------------------------- */

slot_of_ent(ent)
{
	if (ent <= g_maxplayers)
	{
		return -1;
	}
	for (new r = 0; r < SW_MAX; r++)
	{
		if (g_ent[r] == ent)
		{
			return r;
		}
	}
	return -1;
}

bool:is_walker(ent)
{
	if (ent <= g_maxplayers || !pev_valid(ent))
	{
		return false;
	}
	new cls[16];
	pev(ent, pev_classname, cls, charsmax(cls));
	return equal(cls, SW_CLASS) != 0;
}

model_of(side)
{
	new s = (St_IsSide(side)) ? side : 0;
	return g_model_idx[s] ? s : (g_model_idx[1] ? 1 : 2);
}

/// A new walker of a side standing at origin (on the floor) facing yaw: its entity, 0 when none could be made.
make_walker(side, const Float:origin[3], Float:yaw)
{
	new r = -1;
	for (new i = 0; i < SW_MAX; i++)
	{
		if (!g_ent[i])
		{
			r = i;
			break;
		}
	}
	new m = model_of(side);
	if (r < 0 || !g_model_idx[m])
	{
		return 0;
	}
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (!pev_valid(ent))
	{
		return 0;
	}
	new path[96];
	formatex(path, charsmax(path), "models/player/%s/%s.mdl", g_side_model[m], g_side_model[m]);
	set_pev(ent, pev_classname, SW_CLASS);
	engfunc(EngFunc_SetModel, ent, path);
	engfunc(EngFunc_SetSize, ent, Float:{ -16.0, -16.0, -36.0 }, Float:{ 16.0, 16.0, 36.0 });
	new Float:at[3];
	at[0] = origin[0];
	at[1] = origin[1];
	at[2] = origin[2] + 37.0; // a standing player's origin over the floor
	engfunc(EngFunc_SetOrigin, ent, at);
	new Float:ang[3];
	ang[1] = yaw;
	set_pev(ent, pev_angles, ang);
	g_ent[r] = ent;
	g_side[r] = (St_IsSide(side)) ? side : 0;
	g_pilot[r] = 0;
	g_hp[r] = full_hp();
	g_m60_set[r] = false;
	g_rockets[r] = max(get_pcvar_num(g_cv_rockets), 0);
	g_smoke_at[r] = 0.0;
	stand(r);
	return ent;
}

/// The walker standing where its entity is: solid, to be shot, in its idle pose, its fields for the plugins.
stand(r)
{
	new ent = g_ent[r];
	set_pev(ent, pev_solid, SOLID_BBOX);
	set_pev(ent, pev_movetype, MOVETYPE_TOSS);
	set_pev(ent, pev_effects, pev(ent, pev_effects) & ~EF_NODRAW);
	set_pev(ent, pev_takedamage, DAMAGE_YES);
	set_pev(ent, pev_team, g_side[r]);
	set_pev(ent, pev_iuser1, ST_VEH_WALKER);
	set_pev(ent, pev_iuser2, 0);
	set_pev(ent, pev_iuser3, 0);
	set_pev(ent, pev_euser1, 0);
	set_pev(ent, pev_health, g_hp[r]);
	set_pev(ent, pev_max_health, full_hp());
	set_pev(ent, pev_skin, wear_skin(g_hp[r]));
	new seq = lookup_sequence(ent, "standard_idle");
	set_pev(ent, pev_sequence, seq > 0 ? seq : 1);
	set_pev(ent, pev_frame, 0.0);
	set_pev(ent, pev_framerate, 1.0);
	set_pev(ent, pev_animtime, get_gametime());
	engfunc(EngFunc_SetSize, ent, Float:{ -16.0, -16.0, -36.0 }, Float:{ 16.0, 16.0, 36.0 });
}

/// The walker's entity while its pilot has it: hidden, not solid, following him (the radar's and the table's).
hide(r, id)
{
	new ent = g_ent[r];
	set_pev(ent, pev_solid, SOLID_NOT);
	set_pev(ent, pev_movetype, MOVETYPE_NONE);
	set_pev(ent, pev_effects, pev(ent, pev_effects) | EF_NODRAW);
	set_pev(ent, pev_takedamage, DAMAGE_NO);
	set_pev(ent, pev_iuser2, 1);
	set_pev(ent, pev_euser1, id);
}

/// The skin a walker's health asks for (ts_mechwarrior's rule: tsm_mech_wear percent, half of it): 0 whole, 1 damaged, 2 wrecked.
wear_skin(Float:hp)
{
	new Float:share = g_cv_wear ? get_pcvar_float(g_cv_wear) : 66.0;
	if (share <= 0.0)
	{
		return 0;
	}
	new Float:pct = hp * 100.0 / full_hp();
	return pct < share * 0.5 ? 2 : (pct < share ? 1 : 0);
}

/// A walker is gone: destroyed (its explosion; iuser3 1 a moment, for st_vehicles' tick) or taken away (none).
walker_gone(r, bool:destroyed)
{
	new ent = g_ent[r];
	if (!ent)
	{
		return;
	}
	if (pev_valid(ent))
	{
		set_pev(ent, pev_takedamage, DAMAGE_NO);
		set_pev(ent, pev_solid, SOLID_NOT);
		set_pev(ent, pev_effects, pev(ent, pev_effects) | EF_NODRAW);
		set_pev(ent, pev_iuser2, 0);
		set_pev(ent, pev_euser1, 0);
		if (destroyed)
		{
			set_pev(ent, pev_iuser3, 1);
			set_pev(ent, pev_health, 0.0);
			set_task(1.0, "task_gone", SW_TASK_GONE + ent);
		}
		else
		{
			set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
		}
	}
	g_ent[r] = 0;
	g_pilot[r] = 0;
}

public task_gone(task)
{
	new ent = task - SW_TASK_GONE;
	if (pev_valid(ent) && is_walker(ent))
	{
		set_pev(ent, pev_flags, pev(ent, pev_flags) | FL_KILLME);
	}
}

/* ---- climbing in and out ----------------------------------------------------------------------------------------------------- */

bool:may_board(id, r)
{
	if (!active() || !is_user_alive(id) || g_in[id] || g_pilot[r] || pev(id, pev_owner) > 0)
	{
		return false;
	}
	if (g_side[r] && st_side(id) != g_side[r] && !get_cvar_num("st_veh_steal"))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Enemy walker", "", "That is the enemy's walker");
		return false;
	}
	return true;
}

climb_in(id, r)
{
	if (!may_board(id, r))
	{
		return 0;
	}
	// his weapons, kept here with their state, and his own health and armour
	g_kept_n[id] = 0;
	new info[TSWS_SIZE];
	for (new w = 1; w < SW_WEAPONS && g_kept_n[id] < SW_KEEP; w++)
	{
		if (w == SW_FLAG || !ts_weaponstate(id, w, info))
		{
			continue;
		}
		new taken = ts_takeweapon(id, w, info);
		if (!taken)
		{
			continue;
		}
		g_kept[id][g_kept_n[id]][0] = taken;
		for (new i = 0; i < TSWS_SIZE; i++)
		{
			g_kept[id][g_kept_n[id]][1 + i] = info[i];
		}
		g_kept_n[id]++;
	}
	pev(id, pev_health, g_own_hp[id]);
	g_own_armor[id] = get_user_armor(id);

	// he stands where the walker stood, facing as it faced
	new ent = g_ent[r], Float:at[3], Float:ang[3];
	pev(ent, pev_origin, at);
	pev(ent, pev_angles, ang);
	ang[0] = 0.0;
	ang[2] = 0.0;
	g_pilot[r] = id;
	g_in[id] = r + 1;
	g_entered[id] = get_gametime();
	hide(r, id);
	engfunc(EngFunc_SetOrigin, id, at);
	set_pev(id, pev_velocity, Float:{ 0.0, 0.0, 0.0 });
	set_pev(id, pev_angles, ang);
	set_pev(id, pev_v_angle, ang);
	set_pev(id, pev_fixangle, 1);
	set_pev(id, pev_owner, ent);
	set_pev(id, pev_health, g_hp[r]);
	set_user_armor(id, 0);

	// the Mech's arms: the launcher first, the M60 last, which he then holds
	g_slots[id] = ts_getuserslots(id);
	ts_setuserslots(id, 999);
	if (g_rockets[r] > 0 && ts_giveweapon(id, SW_ROCKET, 0, 0) && ts_weaponstate(id, SW_ROCKET, info))
	{
		ts_setuserammo(id, SW_ROCKET, max(g_rockets[r] - info[TSWS_CLIP], 0));
	}
	if (g_m60_set[r])
	{
		ts_putweapon(id, SW_M60, g_m60[r], TSPUT_ASWAS | TSPUT_HOLD);
	}
	else if (ts_giveweapon(id, SW_M60, 0, 0))
	{
		ts_setuserammo(id, SW_M60, max(get_pcvar_num(g_cv_reserve), 0));
	}
	engclient_cmd(id, "weapon_32");
	set_pev(id, pev_fuser4, 1.0); // reTS: no drop, no disarm, no death scatter

	// the Mech's look: pev model for the match mode's Mech code; the model drawn is AddToFullPack's
	pev(id, pev_model, g_pev_model[id], charsmax(g_pev_model[]));
	model_keep(id);
	power_seq(id, true);
	st_notify(id, ST_NK_VEHICLE, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Mech walker", "", "Mech walker: %d health. The use key climbs out.", floatround(g_hp[r], floatround_ceil));
	return 1;
}

/// A place beside him where a standing player fits: behind, the sides, in front, the corners (ARP_H9Mech.sma exit_spot).
bool:exit_spot(id, Float:out[3])
{
	static const Float:turns[] = { 180.0, 90.0, 270.0, 0.0, 135.0, 225.0, 45.0, 315.0 };
	new Float:from[3], Float:ang[3];
	pev(id, pev_origin, from);
	pev(id, pev_v_angle, ang);
	new tr = create_tr2();
	for (new Float:dist = 48.0; dist <= 72.0; dist += 24.0)
	{
		for (new i = 0; i < sizeof turns; i++)
		{
			out[0] = from[0] + floatcos(ang[1] + turns[i], degrees) * dist;
			out[1] = from[1] + floatsin(ang[1] + turns[i], degrees) * dist;
			out[2] = from[2];
			engfunc(EngFunc_TraceHull, out, out, DONT_IGNORE_MONSTERS, HULL_HUMAN, id, tr);
			if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid))
			{
				continue;
			}
			// in his sight: not through a wall
			engfunc(EngFunc_TraceLine, from, out, IGNORE_MONSTERS, id, tr);
			new Float:frac;
			get_tr2(tr, TR_flFraction, frac);
			if (frac < 1.0)
			{
				continue;
			}
			free_tr2(tr);
			return true;
		}
	}
	free_tr2(tr);
	return false;
}

climb_out(id)
{
	new r = g_in[id] - 1;
	if (r < 0)
	{
		return 0;
	}
	if (!(pev(id, pev_flags) & FL_ONGROUND))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Mech walker", "", "Land first.");
		return 0;
	}
	new Float:spot[3];
	if (!exit_spot(id, spot))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Mech walker", "", "There is no room to climb out here.");
		return 0;
	}
	pilot_leave(id, true, spot);
	return 1;
}

/// He leaves the walker, alive (out: he is put at spot, his own health, armour, model and weapons back) or gone from the server: it
/// stands where he was, facing as he faced, with what it has left.
pilot_leave(id, bool:out, const Float:spot[3])
{
	new r = g_in[id] - 1;
	if (r < 0)
	{
		return;
	}
	new ent = g_ent[r], info[TSWS_SIZE];
	if (is_user_alive(id))
	{
		pev(id, pev_health, g_hp[r]);
	}
	// the walker's arms leave with it, with their rounds
	if (is_user_connected(id))
	{
		if (ts_weaponstate(id, SW_M60, info))
		{
			ts_takeweapon(id, SW_M60, info);
			g_m60[r] = info;
			g_m60_set[r] = true;
		}
		if (ts_weaponstate(id, SW_ROCKET, info))
		{
			g_rockets[r] = info[TSWS_CLIP] + info[TSWS_RESERVE];
			ts_takeweapon(id, SW_ROCKET, info);
		}
		else
		{
			g_rockets[r] = 0;
		}
		ts_setuserslots(id, g_slots[id]);
		set_pev(id, pev_fuser4, 0.0);
		if (pev(id, pev_owner) == ent)
		{
			set_pev(id, pev_owner, 0);
		}
	}
	g_pilot[r] = 0;
	g_in[id] = 0;
	// the walker stands where he stood
	if (ent && pev_valid(ent))
	{
		new Float:at[3], Float:ang[3];
		pev(id, pev_origin, at);
		pev(id, pev_v_angle, ang);
		ang[0] = 0.0;
		ang[2] = 0.0;
		engfunc(EngFunc_SetOrigin, ent, at);
		set_pev(ent, pev_angles, ang);
		stand(r);
		power_seq(ent, false);
	}
	if (out && is_user_alive(id))
	{
		engfunc(EngFunc_SetOrigin, id, spot);
		set_pev(id, pev_velocity, Float:{ 0.0, 0.0, 0.0 });
		set_pev(id, pev_health, floatmax(g_own_hp[id], 1.0));
		set_user_armor(id, g_own_armor[id]);
		model_off(id);
		weapons_back(id);
		st_notify(id, ST_NK_VEHICLE, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Mech walker", "", "You climb out. The walker stands with %d health.", floatround(g_hp[r], floatround_ceil));
	}
}

/// His own weapons, the first he carried last, so that it is in his hands.
weapons_back(id)
{
	new info[TSWS_SIZE];
	for (new k = g_kept_n[id] - 1; k >= 0; k--)
	{
		for (new i = 0; i < TSWS_SIZE; i++)
		{
			info[i] = g_kept[id][k][1 + i];
		}
		ts_putweapon(id, g_kept[id][k][0], info, k == 0 ? TSPUT_ASWAS | TSPUT_HOLD : TSPUT_ASWAS);
	}
	g_kept_n[id] = 0;
}

/// The Mech's name in pev model: ts_matchmode's wears_mech reads it (steps, hum, the minigun's view model, the M60's flash).
model_keep(id)
{
	new r = g_in[id] - 1;
	if (r < 0)
	{
		return;
	}
	// the match mode knows mech_msr and mech_ins alone: the neutral walker is the Insurrection's mech re-skinned, named as it there
	new want[64];
	copy(want, charsmax(want), (g_side[r] == 1 || g_side[r] == 3) ? "models/player/mech_msr_bot/mech_msr_bot.mdl" : "models/player/mech_ins_bot/mech_ins_bot.mdl");
	new have[64];
	pev(id, pev_model, have, charsmax(have));
	if (!equal(have, want))
	{
		set_pev(id, pev_model, want);
	}
}

model_off(id)
{
	if (!is_user_connected(id))
	{
		return;
	}
	set_pev(id, pev_model, g_pev_model[id][0] ? g_pev_model[id] : "models/player.mdl");
	set_pev(id, pev_skin, 0);
}

/* ---- the power sequences ----------------------------------------------------------------------------------------------------- */

power_seq(ent, bool:on)
{
	new data[3], n = on ? sizeof g_power_on : sizeof g_power_off;
	for (new i = 0; i < n; i++)
	{
		if (on ? !g_on_ok[i] : !g_off_ok[i])
		{
			continue;
		}
		data[0] = ent;
		data[1] = i;
		data[2] = on ? 1 : 0;
		set_task((on ? g_power_on[i][ST_AT] : g_power_off[i][ST_AT]) + 0.01, "task_seq", SW_TASK_SEQ + (g_seq_run++ % 150), data, 3);
	}
}

public task_seq(const data[])
{
	new ent = data[0], i = data[1];
	if (!pev_valid(ent) || (ent <= g_maxplayers && (!is_user_alive(ent) || !g_in[ent])) || (ent > g_maxplayers && slot_of_ent(ent) < 0))
	{
		return;
	}
	new step[STEP];
	if (data[2])
	{
		step = g_power_on[i];
	}
	else
	{
		step = g_power_off[i];
	}
	if (step[ST_VOL] <= 0.0)
	{
		emit_sound(ent, step[ST_CHAN], step[ST_SND], 0.0, ATTN_NORM, SND_STOP, step[ST_PITCH]);
	}
	else
	{
		emit_sound(ent, step[ST_CHAN], step[ST_SND], step[ST_VOL], ATTN_NORM, 0, step[ST_PITCH]);
	}
}

/* ---- damage and the end ------------------------------------------------------------------------------------------------------ */

/// The laser rifle (40) and the red laser MG42 (42) hurt a Mech more (tsm_mech_laser_mult), a shot the attacker fired himself.
Float:laser_factor(inflictor, attacker, bits)
{
	new Float:mult = g_cv_laser ? get_pcvar_float(g_cv_laser) : 1.15;
	if (mult == 1.0 || mult <= 0.0 || !(bits & DMG_BULLET) || inflictor != attacker || attacker < 1 || attacker > g_maxplayers || !is_user_connected(attacker))
	{
		return 1.0;
	}
	new model[48];
	pev(attacker, pev_weaponmodel2, model, charsmax(model));
	return containi(model, "laserrifle") != -1 || containi(model, "mg42") != -1 ? mult : 1.0;
}

hit_sound(ent)
{
	new pick[sizeof g_hit_snd], n;
	for (new i = 0; i < sizeof g_hit_snd; i++)
	{
		if (g_hit_ok[i])
		{
			pick[n++] = i;
		}
	}
	if (n)
	{
		emit_sound(ent, CHAN_ITEM, g_hit_snd[pick[random(n)]], 1.0, ATTN_NORM, 0, random_num(90, 110));
	}
}

/// A walker going up (ARP_H9Mech.sma boom): the explosion, its metal debris, the boom with the power-down under it.
boom(const Float:at[3])
{
	if (g_spr_boom)
	{
		message_begin_f(MSG_BROADCAST, SVC_TEMPENTITY, at);
		write_byte(TE_EXPLOSION);
		write_coord_f(at[0]);
		write_coord_f(at[1]);
		write_coord_f(at[2] + 16.0);
		write_short(g_spr_boom);
		write_byte(25);
		write_byte(20);
		write_byte(TE_EXPLFLAG_NOSOUND);
		message_end();
	}
	if (g_mdl_gibs)
	{
		message_begin_f(MSG_PVS, SVC_TEMPENTITY, at);
		write_byte(TE_BREAKMODEL);
		write_coord_f(at[0]);
		write_coord_f(at[1]);
		write_coord_f(at[2]);
		write_coord(32);
		write_coord(32);
		write_coord(64);
		write_coord(0);
		write_coord(0);
		write_coord(120);
		write_byte(20);
		write_short(g_mdl_gibs);
		write_byte(14);
		write_byte(40);
		write_byte(0x02);
		message_end();
	}
	new spot = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (pev_valid(spot))
	{
		set_pev(spot, pev_classname, "st_walker_boom");
		engfunc(EngFunc_SetOrigin, spot, at);
		if (g_snd_boom)
		{
			emit_sound(spot, CHAN_AUTO, SND_BOOM, 1.0, ATTN_NORM, 0, PITCH_NORM);
		}
		if (g_snd_down)
		{
			emit_sound(spot, CHAN_ITEM, SND_DOWN, 1.0, ATTN_NORM, 0, PITCH_NORM);
		}
		set_task(4.0, "task_spot_gone", spot);
	}
}

public task_spot_gone(spot)
{
	new cls[16];
	if (pev_valid(spot))
	{
		pev(spot, pev_classname, cls, charsmax(cls));
		if (equal(cls, "st_walker_boom"))
		{
			set_pev(spot, pev_flags, pev(spot, pev_flags) | FL_KILLME);
		}
	}
}

/// A hit on a standing walker: x st_mech_resist (and the lasers' more) off its health, sparks and the clang; at 0 it explodes.
public ham_walker_hurt(ent, inflictor, attacker, Float:damage, bits)
{
	if (!is_walker(ent))
	{
		return HAM_IGNORED;
	}
	new r = slot_of_ent(ent);
	if (r < 0 || damage <= 0.0 || g_pilot[r])
	{
		return HAM_SUPERCEDE;
	}
	new vff = St_VffHit(ent, g_side[r], inflictor, attacker, bits);   // a vehicle's fire: st_vehicle_ff
	if (vff == ST_VFF_BLOCK)
	{
		return HAM_SUPERCEDE;
	}
	if (vff != ST_VFF_THROUGH && attacker >= 1 && attacker <= g_maxplayers && g_side[r] && st_side(attacker) == g_side[r] && !get_cvar_num("mp_friendlyfire"))
	{
		return HAM_SUPERCEDE; // a teammate's, with friendly fire off
	}
	g_hp[r] -= damage * laser_factor(inflictor, attacker, bits) * floatmax(get_pcvar_float(g_cv_resist), 0.0);
	set_pev(ent, pev_health, floatmax(g_hp[r], 0.0));
	if (attacker >= 1 && attacker <= g_maxplayers)
	{
		set_pev(ent, pev_enemy, attacker);
	}
	hit_sound(ent);
	set_pev(ent, pev_skin, wear_skin(g_hp[r]));
	if (g_hp[r] <= 0.0)
	{
		new Float:at[3];
		pev(ent, pev_origin, at);
		boom(at);
		walker_gone(r, true);
	}
	return HAM_SUPERCEDE;
}

public ham_walker_traced(ent, attacker, Float:damage, Float:dir[3], tr, bits)
{
	if (!is_walker(ent))
	{
		return HAM_IGNORED;
	}
	new Float:end[3];
	get_tr2(tr, TR_vecEndPos, end);
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, end);
	write_byte(TE_SPARKS);
	write_coord_f(end[0]);
	write_coord_f(end[1]);
	write_coord_f(end[2]);
	message_end();
	return HAM_IGNORED;
}

/// What is done to the pilot is done to the walker: its resistance (the Mech's), the lasers' more.
public ham_pilot_hurt(id, inflictor, attacker, Float:damage, bits)
{
	if (id < 1 || id > g_maxplayers || !g_in[id] || damage <= 0.0)
	{
		return HAM_IGNORED;
	}
	SetHamParamFloat(4, damage * laser_factor(inflictor, attacker, bits) * floatmax(get_pcvar_float(g_cv_resist), 0.0));
	new r = g_in[id] - 1;
	if (attacker >= 1 && attacker <= g_maxplayers && g_ent[r])
	{
		set_pev(g_ent[r], pev_enemy, attacker);
	}
	return HAM_HANDLED;
}

/// The walker dies with its pilot: its explosion, and his faction's soldier thrown out dead.
public ham_pilot_killed(id, killer, gib)
{
	if (id < 1 || id > g_maxplayers || !g_in[id])
	{
		return HAM_IGNORED;
	}
	new r = g_in[id] - 1, Float:at[3], Float:ang[3];
	pev(id, pev_origin, at);
	pev(id, pev_angles, ang);
	boom(at);
	new k = (St_IsSide(g_side[r])) ? g_side[r] : 0;
	if (g_pilot_ok[k])
	{
		h9pilot_body(g_pilot_name[k], at, ang[1], 20.0);
	}
	if (killer >= 1 && killer <= g_maxplayers && g_ent[r])
	{
		set_pev(g_ent[r], pev_enemy, killer);
	}
	g_in[id] = 0;
	g_kept_n[id] = 0;
	set_pev(id, pev_fuser4, 0.0);
	if (g_ent[r] && pev(id, pev_owner) == g_ent[r])
	{
		set_pev(id, pev_owner, 0);
	}
	walker_gone(r, true);
	remove_task(SW_TASK_AFTER + id);
	set_task(1.5, "task_after_death", SW_TASK_AFTER + id);
	return HAM_IGNORED;
}

public task_after_death(task)
{
	new id = task - SW_TASK_AFTER;
	if (is_user_connected(id) && !g_in[id])
	{
		ts_setuserslots(id, g_slots[id]);
		model_off(id);
	}
}

public client_disconnected(id)
{
	if (id >= 1 && id <= g_maxplayers && g_in[id])
	{
		pilot_leave(id, false, Float:{ 0.0, 0.0, 0.0 });
	}
	if (id >= 1 && id < SW_SLOTS)
	{
		g_in[id] = 0;
		g_kept_n[id] = 0;
	}
}

public cmd_drop(id)
{
	if (id >= 1 && id <= g_maxplayers && g_in[id])
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Mech walker", "", "The walker's arms stay with the walker.");
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

/* ---- every frame: the use key, his speed, his look --------------------------------------------------------------------------- */

/// A standing walker answers the game's use key (its +use finds it as it finds a door): st_menu passes a tap on (a hold opens its
/// context menu, whose "Drive" row is st_vehicle_board), so climbing in goes through the game's own use.
public ham_walker_caps(ent)
{
	if (!is_walker(ent))
	{
		return HAM_IGNORED;
	}
	new r = slot_of_ent(ent);
	SetHamReturnInteger(r >= 0 && !g_pilot[r] ? FCAP_IMPULSE_USE : 0);
	return HAM_OVERRIDE;
}

public ham_walker_use(ent, caller, activator, use_type, Float:value)
{
	if (!is_walker(ent))
	{
		return HAM_IGNORED;
	}
	new r = slot_of_ent(ent);
	if (r >= 0 && activator >= 1 && activator <= g_maxplayers && !g_in[activator])
	{
		climb_in(activator, r);
	}
	return HAM_SUPERCEDE;
}

/// The use key in a walker: out (a press, not a hold; not in the first second, the press that climbed in).
public fw_cmdstart(id, uc, seed)
{
	if (id < 1 || id > g_maxplayers || !is_user_alive(id))
	{
		return FMRES_IGNORED;
	}
	new buttons = get_uc(uc, UC_Buttons);
	new pressed = buttons & ~g_old_buttons[id];
	g_old_buttons[id] = buttons;
	if (g_in[id] && (pressed & SW_USE) && active() && get_gametime() > g_entered[id] + 1.0 && !is_user_bot(id))   // a bot presses it for other things; it climbs out by st_walker_leave
	{
		climb_out(id);
	}
	return FMRES_IGNORED;
}

/// The standing walker he aims at within st_mech_reach, else the nearest one within reach in front of him; -1 none.
stock aimed_walker(id)
{
	new Float:eye[3], Float:ofs[3], Float:ang[3], Float:dir[3], Float:end[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	eye[0] += ofs[0];
	eye[1] += ofs[1];
	eye[2] += ofs[2];
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, dir);
	new Float:reach = floatmax(get_pcvar_float(g_cv_reach), 32.0);
	for (new i = 0; i < 3; i++)
	{
		end[i] = eye[i] + dir[i] * reach;
	}
	new tr = create_tr2();
	engfunc(EngFunc_TraceLine, eye, end, DONT_IGNORE_MONSTERS, id, tr);
	new hit = get_tr2(tr, TR_pHit);
	free_tr2(tr);
	new r = slot_of_ent(hit);
	if (r >= 0 && !g_pilot[r])
	{
		return r;
	}
	new best = -1, Float:bestd = reach;
	for (new k = 0; k < SW_MAX; k++)
	{
		if (!g_ent[k] || g_pilot[k] || !pev_valid(g_ent[k]))
		{
			continue;
		}
		new Float:at[3], Float:to[3];
		pev(g_ent[k], pev_origin, at);
		to[0] = at[0] - eye[0];
		to[1] = at[1] - eye[1];
		to[2] = 0.0;
		new Float:d = vector_length(to);
		if (d < bestd && (d < 40.0 || (to[0] * dir[0] + to[1] * dir[1]) / d > 0.7))
		{
			best = k;
			bestd = d;
		}
	}
	return best;
}

/// After the game's own think: his speed, st_mech_speed of the run speed (as the Apollo RP mech's).
public fw_prethink_post(id)
{
	if (id < 1 || id > g_maxplayers || !g_in[id] || !is_user_alive(id))
	{
		return FMRES_IGNORED;
	}
	new Float:run = get_cvar_float("sv_maxspeed");
	if (run <= 1.0)
	{
		run = 320.0;
	}
	run = floatmin(run, SW_RUN_MAX);
	set_pev(id, pev_maxspeed, run * floatclamp(get_pcvar_float(g_cv_speed), 0.05, 2.0));
	return FMRES_IGNORED;
}

/// His arms are part of his model: no weapon model in his hands; the Mech's name kept in pev model.
public fw_postthink_post(id)
{
	if (id >= 1 && id <= g_maxplayers && g_in[id])
	{
		set_pev(id, pev_weaponmodel, 0);
		set_pev(id, pev_weaponmodel2, "");
		model_keep(id);
	}
	return FMRES_IGNORED;
}

/// The Mech drawn for everyone on its pilot, over whatever the match mode enforces, in the skin its health asks for.
public fw_addtofullpack_post(es, e, ent, host, flags, player, set)
{
	if (!player || ent < 1 || ent > g_maxplayers || !g_in[ent])
	{
		return FMRES_IGNORED;
	}
	new r = g_in[ent] - 1, m = model_of(g_side[r]);
	if (g_model_idx[m])
	{
		set_es(es, ES_ModelIndex, g_model_idx[m]);
		new Float:hp;
		pev(ent, pev_health, hp);
		set_es(es, ES_Skin, wear_skin(hp));
		set_es(es, ES_Body, 0);
	}
	return FMRES_IGNORED;
}

/* ---- the tick: the table's fields, the effects ------------------------------------------------------------------------------- */

public task_tick()
{
	if (!active())
	{
		return;
	}
	new Float:now = get_gametime();
	new bool:fx = get_pcvar_num(g_cv_fx) != 0;
	for (new r = 0; r < SW_MAX; r++)
	{
		new ent = g_ent[r];
		if (!ent)
		{
			continue;
		}
		if (!pev_valid(ent))
		{
			g_ent[r] = 0;
			continue;
		}
		new id = g_pilot[r];
		if (id)
		{
			if (!is_user_alive(id) || g_in[id] != r + 1)
			{
				continue;
			}
			// the entity rides with him: the radar's and the table's, his health its
			new Float:at[3], Float:hp;
			pev(id, pev_origin, at);
			engfunc(EngFunc_SetOrigin, ent, at);
			pev(id, pev_health, hp);
			set_pev(ent, pev_health, hp);
			if (fx)
			{
				mech_fx(id, at);
				wreck_fx(r, id, at, hp, now);
			}
		}
		else if (fx)
		{
			new Float:at[3];
			pev(ent, pev_origin, at);
			wreck_fx(r, ent, at, g_hp[r], now);
		}
	}
}

/// A stunt or a super-jump: the thruster; a hard landing: the ring of dust (ts_mechwarrior's mw_thruster and mw_landdust).
mech_fx(id, Float:origin[3])
{
	new Float:vel[3];
	pev(id, pev_velocity, vel);
	new bool:onground = (pev(id, pev_flags) & FL_ONGROUND) != 0;
	new bool:stunting = (pev(id, pev_iuser4) & SW_STUNT_MASK) != 0;
	new bool:took_off = false;
	if (onground || stunting || vel[2] <= 0.0)
	{
		g_leap[id] = false;
	}
	else if (!g_was_air[id] && vel[2] >= SW_LEAP_UP)
	{
		g_leap[id] = took_off = true;
	}
	if (stunting || g_leap[id])
	{
		if ((took_off || (stunting && !g_was_stunt[id])) && g_snd_thrust)
		{
			emit_sound(id, CHAN_STATIC, SND_THRUST, 0.7, ATTN_NORM, 0, 70);
			fx_sprite(origin, g_spr_smoke, 5, 120);
		}
		if (!g_flip[id] && g_spr_flash)
		{
			new Float:ang[3];
			pev(id, pev_angles, ang);
			new Float:fx = floatcos(ang[1], degrees), Float:fy = floatsin(ang[1], degrees);
			for (new s = -1; s <= 1; s += 2)
			{
				new Float:pos[3];
				pos[0] = origin[0] - fx * 16.0 - fy * 13.0 * float(s);
				pos[1] = origin[1] - fy * 16.0 + fx * 13.0 * float(s);
				pos[2] = origin[2] - 10.0;
				fx_sprite(pos, g_spr_flash, 4, 210);
			}
		}
		g_flip[id] = !g_flip[id];
	}
	g_was_stunt[id] = stunting;
	if (onground && g_was_air[id] && (g_stunt_air[id] || g_fall_z[id] <= SW_LAND_Z))
	{
		land_dust(origin, g_fall_z[id]);
	}
	if (!onground)
	{
		g_fall_z[id] = vel[2];
		if (stunting)
		{
			g_stunt_air[id] = true;
		}
	}
	else
	{
		g_stunt_air[id] = false;
	}
	g_was_air[id] = !onground;
}

/// Under tsm_mech_smoke percent of its health: sparks, a puff of smoke, black smoke off its back, a crackle now and then (mw_wreck).
wreck_fx(r, src, Float:origin[3], Float:hp, Float:now)
{
	new Float:under = g_cv_smoke ? get_pcvar_float(g_cv_smoke) : 33.0;
	if (under <= 0.0 || now < g_smoke_at[r])
	{
		return;
	}
	new Float:pct = hp * 100.0 / full_hp();
	if (pct >= under || pct <= 0.0)
	{
		return;
	}
	new Float:hurt = 1.0 - pct / under;
	g_smoke_at[r] = now + 0.9 - 0.6 * hurt + random_float(0.0, 0.2);
	new Float:p[3];
	p[0] = origin[0] + random_float(-16.0, 16.0);
	p[1] = origin[1] + random_float(-16.0, 16.0);
	p[2] = origin[2] + random_float(-10.0, 40.0);
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, p);
	write_byte(TE_SPARKS);
	write_coord_f(p[0]);
	write_coord_f(p[1]);
	write_coord_f(p[2]);
	message_end();
	if (!random(3))
	{
		fx_sprite(p, g_spr_smoke, 3, 90);
	}
	new Float:up[3];
	up[0] = origin[0] + random_float(-8.0, 8.0);
	up[1] = origin[1] + random_float(-8.0, 8.0);
	up[2] = origin[2] + 48.0;
	fx_sprite(up, g_spr_billow, 6 + floatround(hurt * 6.0), 120);
	if (!random(3))
	{
		new pick[sizeof g_spark_snd], n;
		for (new i = 0; i < sizeof g_spark_snd; i++)
		{
			if (g_spark_ok[i])
			{
				pick[n++] = i;
			}
		}
		if (n)
		{
			emit_sound(src, CHAN_AUTO, g_spark_snd[pick[random(n)]], 0.6, ATTN_NORM, 0, random_num(90, 110));
		}
	}
}

/// The landing: a column of dust at the feet and a ring thrown out round them, the bigger the harder it came down (mw_landdust).
land_dust(Float:origin[3], Float:fall)
{
	new Float:pos[3];
	pos[0] = origin[0];
	pos[1] = origin[1];
	pos[2] = origin[2] - 30.0;
	new Float:hard = floatclamp((fall - SW_LAND_Z) / (SW_LAND_Z_FULL - SW_LAND_Z), 0.0, 1.0);
	fx_sprite(pos, g_spr_bigdust, 14 + floatround(hard * 12.0), 175);
	new Float:up[3];
	up[0] = pos[0];
	up[1] = pos[1];
	up[2] = pos[2] + 18.0;
	fx_sprite(up, g_spr_billow, 10 + floatround(hard * 8.0), 150);
	new ring = 6 + floatround(hard * 4.0);
	new Float:radius = 42.0 + hard * 54.0;
	for (new k = 0; k < ring; k++)
	{
		new Float:a = 360.0 * float(k) / float(ring) + float(random_num(-14, 14));
		new Float:p[3];
		p[0] = pos[0] + floatcos(a, degrees) * radius;
		p[1] = pos[1] + floatsin(a, degrees) * radius;
		p[2] = pos[2] + float(random_num(0, 14));
		fx_sprite(p, g_spr_bigdust, 9 + random_num(0, 5), 155);
		if ((k % 2) == 0)
		{
			fx_sprite(p, g_spr_billow, 7 + random_num(0, 4), 135);
		}
	}
}

fx_sprite(const Float:p[3], sprite, scale, bright)
{
	if (!sprite)
	{
		return;
	}
	message_begin_f(MSG_PVS, SVC_TEMPENTITY, p);
	write_byte(TE_SPRITE);
	write_coord_f(p[0]);
	write_coord_f(p[1]);
	write_coord_f(p[2]);
	write_short(sprite);
	write_byte(scale);
	write_byte(bright);
	message_end();
}

/* ---- natives ------------------------------------------------------------------------------------------------------------------ */

/// st_walker_spawn(side, const Float:origin[3], Float:yaw = 0.0): a new walker standing at origin (on the floor). Its entity, 0 none.
public nat_spawn(plugin, params)
{
	if (!active())
	{
		return 0;
	}
	new Float:origin[3];
	get_array_f(2, origin, 3);
	return make_walker(get_param(1), origin, params >= 3 ? get_param_f(3) : 0.0);
}

/// st_walker_board(id, ent): he climbs into that walker. 1 when he did.
public nat_board(plugin, params)
{
	new id = get_param(1), r = slot_of_ent(get_param(2));
	if (id < 1 || id > g_maxplayers || r < 0)
	{
		return 0;
	}
	return climb_in(id, r);
}

/// st_walker_leave(id): he climbs out of his walker, beside it (else where he stands). 1 when he was in one.
public nat_leave(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id > g_maxplayers || !g_in[id])
	{
		return 0;
	}
	if (!climb_out(id))
	{
		new Float:at[3];
		pev(id, pev_origin, at);
		pilot_leave(id, true, at);
	}
	return 1;
}

/// st_walker_remove(ent): the walker taken away now, its pilot put out first. 1 when ent was a walker.
public nat_remove(plugin, params)
{
	new r = slot_of_ent(get_param(1));
	if (r < 0)
	{
		return 0;
	}
	if (g_pilot[r])
	{
		new id = g_pilot[r], Float:at[3];
		pev(id, pev_origin, at);
		pilot_leave(id, true, at);
	}
	walker_gone(r, false);
	return 1;
}

/// st_walker_ammo(ent): what is left of its rounds (three quarters) and rockets (one), per cent; -1 for no walker.
public nat_ammo(plugin, params)
{
	new r = slot_of_ent(get_param(1));
	if (r < 0)
	{
		return -1;
	}
	new most = max(get_pcvar_num(g_cv_rockets), 0), full = 100 + max(get_pcvar_num(g_cv_reserve), 0), info[TSWS_SIZE];
	new rounds = g_m60_set[r] ? g_m60[r][TSWS_CLIP] + g_m60[r][TSWS_RESERVE] : full, rockets = g_rockets[r], id = g_pilot[r];
	if (id && is_user_alive(id))
	{
		rounds = ts_weaponstate(id, SW_M60, info) ? info[TSWS_CLIP] + info[TSWS_RESERVE] : 0;
		rockets = ts_weaponstate(id, SW_ROCKET, info) ? info[TSWS_CLIP] + info[TSWS_RESERVE] : 0;
	}
	return min(rounds * 75 / full, 75) + (most > 0 ? min(rockets * 25 / most, 25) : 25);
}

/// st_walker_rearm(ent, Float:share): a standing walker's rounds and rockets refilled by that share of a full load. 1 when it took any.
public nat_rearm(plugin, params)
{
	new r = slot_of_ent(get_param(1));
	if (r < 0 || g_pilot[r])
	{
		return 0;
	}
	new Float:share = floatclamp(get_param_f(2), 0.0, 1.0);
	new most = max(get_pcvar_num(g_cv_rockets), 0), add = max(floatround(float(most) * share, floatround_ceil), 1);
	new took = 0;
	if (g_rockets[r] < most)
	{
		g_rockets[r] = min(g_rockets[r] + add, most);
		took = 1;
	}
	if (g_m60_set[r])
	{
		new full = 100 + max(get_pcvar_num(g_cv_reserve), 0), have = g_m60[r][TSWS_CLIP] + g_m60[r][TSWS_RESERVE];
		if (have < full)
		{
			g_m60[r][TSWS_RESERVE] = min(g_m60[r][TSWS_RESERVE] + max(floatround(float(full) * share, floatround_ceil), 1), full - g_m60[r][TSWS_CLIP]);
			took = 1;
		}
	}
	return took;
}

/// Float:st_walker_repair(ent, Float:amount): a walker repaired by amount to its full (a standing one's health, a piloted one's pilot's).
public Float:nat_repair(plugin, params)
{
	new r = slot_of_ent(get_param(1));
	new Float:amount = get_param_f(2);
	if (r < 0 || amount <= 0.0)
	{
		return 0.0;
	}
	new Float:full = full_hp(), Float:hp, id = g_pilot[r];
	if (id)
	{
		pev(id, pev_health, hp);
	}
	else
	{
		hp = g_hp[r];
	}
	new Float:put = floatmin(amount, full - hp);
	if (put <= 0.0)
	{
		return 0.0;
	}
	if (id)
	{
		set_pev(id, pev_health, hp + put);
	}
	else
	{
		g_hp[r] = hp + put;
		set_pev(g_ent[r], pev_health, g_hp[r]);
		set_pev(g_ent[r], pev_skin, wear_skin(g_hp[r]));
	}
	return put;
}

/* ---- the admin's test --------------------------------------------------------------------------------------------------------- */

public cmd_walker(id, level, cid)
{
	if (!St_DevAccess(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	if (!active())
	{
		console_print(id, "[ST] Walkers are only on a Strategy map (h9_st_), with st_mech 1.");
		return PLUGIN_HANDLED;
	}
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	if (equali(arg, "list"))
	{
		for (new r = 0; r < SW_MAX; r++)
		{
			if (g_ent[r])
			{
				console_print(id, "  #%d side %d pilot %d health %.0f rockets %d", g_ent[r], g_side[r], g_pilot[r], g_pilot[r] ? 0.0 : g_hp[r], g_rockets[r]);
			}
		}
		return PLUGIN_HANDLED;
	}
	if (id < 1 || !is_user_alive(id))
	{
		console_print(id, "[ST] Use it from the game, alive: the walker stands where you aim.");
		return PLUGIN_HANDLED;
	}
	new side = arg[0] ? clamp(str_to_num(arg), 0, St_Sides()) : st_side(id);
	new Float:eye[3], Float:ofs[3], Float:ang[3], Float:dir[3], Float:end[3], Float:at[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	eye[0] += ofs[0];
	eye[1] += ofs[1];
	eye[2] += ofs[2];
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, dir);
	for (new i = 0; i < 3; i++)
	{
		end[i] = eye[i] + dir[i] * 400.0;
	}
	new tr = create_tr2();
	engfunc(EngFunc_TraceLine, eye, end, IGNORE_MONSTERS, id, tr);
	get_tr2(tr, TR_vecEndPos, at);
	new Float:down[3];
	down[0] = at[0] - dir[0] * 24.0;
	down[1] = at[1] - dir[1] * 24.0;
	down[2] = at[2] - 1024.0;
	at[0] = down[0];
	at[1] = down[1];
	at[2] += 8.0;
	engfunc(EngFunc_TraceLine, at, down, IGNORE_MONSTERS, id, tr);
	get_tr2(tr, TR_vecEndPos, at);
	free_tr2(tr);
	new ent = make_walker(side, at, ang[1]);
	console_print(id, ent ? "[ST] A walker of side %d, #%d." : "[ST] No walker: the table is full, or the Mech's model is not on disk.", side, ent);
	return PLUGIN_HANDLED;
}
