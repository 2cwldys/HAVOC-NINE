/*
 * st_sentry.sma -- STRATEGY: the Combat Engineer's SENTRY TURRET (docs\STRATEGY.txt 5.1), on ts_strategy (include\st_api.inc).
 *
 * A COPY OF THE MATCH MODE'S TURRET. The sentry is ts_matchmode's .turret (src\ts_matchmode.sma, "the Combat Engineer's sentry turret":
 * turret_muzzle, turret_can_shoot, turret_seek, turret_trail, turret_fire, task_turrets, turret_damage, turret_destroy, turret_repair),
 * copied here under the same GPL and changed only where Strategy's rules differ, so that Strategy never calls the match mode's turret:
 *   the same models (tsm_turret_blue.mdl side 1, tsm_turret_red.mdl side 2), sounds, sequences, bone controllers and shots (the TS
 *   bullet with H9's trail, the muzzle flash and light, the blood), its eyes ten times a second, its nearest target of the other side
 *   (and msscript's hostile monsters), never a cloaked Recon; its armour (st_sentry_resist) and health (st_sentry_hp); its own side's
 *   fire does nothing to it; at no health it blows up. It goes down with its Engineer (st_sentry_with_owner 1, as the match mode's).
 *   Its classname is "turret" and its pev_team its side, so the patched rcbot shoots an enemy sentry, as it does the match mode's.
 * STRATEGY'S RULES.
 *   KITS. An Engineer (and, st_sentry_commander 1, the side's commander of any class) carries sentry kits, st_sentry_carry (2) at each spawn and at each Armory restock (st_loadout calls
 *   st_sentry_restock), less the sentries he has standing. Placing one takes a kit; there is no once-a-round rule. A destroyed or
 *   scrapped sentry does not come back by itself: the next spawn (st_sentry_respawn_restock 1) or an Armory gives a new kit.
 *   PLACING. The construction kit's menu and ghost (st_build: its rules, its cost from the side's pool, st_eng_turret_max a side) and,
 *   where the ghost stood, st_sentry_place. It deploys there and starts looking a second later.
 *   E ON A SENTRY (its context menu, the Strategy E menus): REPAIR (st_sentry_repair health, once every st_sentry_repair_cooldown
 *   seconds: the match mode's +USE repair) for its Engineer and any Combat Engineer of its side; PICK UP for its Engineer, back into
 *   his kits with its health (a damaged sentry stays damaged when set down again), refused below st_sentry_scrap_below percent of its
 *   health; SCRAP for its Engineer, gone for good, st_sentry_scrap_refund percent of what it cost back to the side's pool. .pickup (and
 *   pickup in the console) is the same Pick up on the sentry he looks at; with none, the line goes on to the match mode (a pad).
 *   The Sapper's Torch repairs a sentry too, by anyone of its side, st_sentry_torch_rate health a second (st_tools).
 *
 * ONLY IN STRATEGY. Off an h9_st_ map nothing is precached, no hook or timer is made, and every native answers 0.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <tsm_api>
#include <st_api>
#include <h9_ai_sight>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search
#include <st_field>
#include <st_vff>
#include <st_menu>
#include <st_side>
#include <st_botwork>   // a bot at work holds the torch
#include <st_smoke>
#include <st_farfire>
#include <h9_wear>

#define PLUGIN  "ST Sentry"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define SN_MAX          32                    // sentries on the map
#define SN_KITS         4                     // kits one Engineer may carry
#define SN_SLOTS        (MAX_PLAYERS + 1)
#define SN_TASK_TICK    75101
#define SN_TASK_GLOW    75200                 // + slot

// ts_matchmode's turret (TSM_TURRET_*, TURRET_*): the model's sequences and the gun's measures
#define SN_MDL_1        "models/tsm_turret_blue.mdl"
#define SN_MDL_2        "models/tsm_turret_red.mdl"
#define SN_PING         "turret/turret_ping.wav"
#define SN_DEPLOY       "turret/turret_deploy.wav"
#define SN_BOOM_SPR     "sprites/zerogxplode.spr"
#define SN_BOOM_SND     "weapons/explode4.wav"
#define SN_SEQ_IDLE     0
#define SN_SEQ_FIRE     1
#define SN_SEQ_SPIN     2
#define SN_SEQ_DEPLOY   3
#define SN_SEQ_DIE      5
#define SN_AXIS_X       2.5
#define SN_PIVOT_BACK   2.7
#define SN_GUN_Z        42.8
#define SN_BARREL       22.3
#define SN_TRAIL_LIFE   1
#define SN_TRAIL_WIDTH  2
#define SN_USE_RANGE    128.0                 // .pickup's reach along his look

new const g_fire_snd[][] = { "turret/turret-1.wav", "turret/turret-2.wav", "turret/turret-3.wav", "turret/turret-4.wav" };
new const g_hit_snd[][] = { "debris/metal1.wav", "debris/metal2.wav", "debris/metal3.wav", "debris/metal4.wav", "debris/metal5.wav" };

new bool:g_map;                 // an h9_st_ map with the turret's files: everything here runs
new g_maxplayers;
new bool:g_have_st = true, bool:g_have_tsm = true;
new g_boom, g_blood, g_bloodspray, g_flash, g_trail, g_ribbon;
new bool:g_bullet;

new g_cv_hp, g_cv_resist, g_cv_range, g_cv_dmg, g_cv_rate, g_cv_spread, g_cv_repair, g_cv_repaircd, g_cv_carry, g_cv_restock;
new g_cv_scrap_below, g_cv_scrap_refund, g_cv_with_owner, g_cv_torch, g_cv_cmdr, g_cv_bots;

// The sentries, by slot.
new g_ent[SN_MAX], g_owner[SN_MAX], g_side[SN_MAX], g_cost[SN_MAX], g_target[SN_MAX], g_shots[SN_MAX];
new Float:g_slow_until[SN_MAX];   // h9_ai_sight: no first shot before this
#define SN_HAZE_WAIT  0.5   // seconds more at the very edge of sight
new Float:g_wear[SN_MAX], Float:g_hit[SN_MAX];   // h9_wear.inc's clocks: its smoke, the sparks of a hit
new Float:g_hp[SN_MAX], Float:g_repair_at[SN_MAX], Float:g_ready_at[SN_MAX], Float:g_seek_at[SN_MAX], Float:g_shot_at[SN_MAX];
new Float:g_yaw[SN_MAX];
new Float:g_far_at[SN_MAX];        // st_farfire: when those far away are told of its fire again

// Each Engineer's kits: how many, and the health of each (a picked-up sentry's; the full health for a new one).
new g_kits[SN_SLOTS];
new bool:g_in_menu;             // inside st_menu_do: the answer is the context menu's line
new Float:g_kit_hp[SN_SLOTS][SN_KITS];
new bool:g_given[SN_SLOTS];     // the kits of this life were given (a spawn, or the chair taken in it): the chair taken again gives no more

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_sentry");
	register_native("st_sentry_place",   "nat_place");
	register_native("st_sentry_kits",    "nat_kits");
	register_native("st_sentry_restock", "nat_restock");
	register_native("st_sentry_is",      "nat_is");
	register_native("st_sentry_torch",   "nat_torch");
	register_native("st_sentry_owner",   "nat_owner");
	register_native("st_sentry_pickup",  "nat_pickup");
}

public native_filter(const name[], index, trap)
{
	if (!trap || equal(name, "st_menu_", 8) || equal(name, "st_vehicle_", 11))
	{
		return PLUGIN_HANDLED;   // st_vehicles missing: no vehicle's smoke
	}
	if (equal(name, "st_", 3))
	{
		g_have_st = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "tsm_", 4))
	{
		g_have_tsm = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	new map[32];
	get_mapname(map, charsmax(map));
	if (!equali(map, "h9_st_", 6))
	{
		return;
	}
	// every file is checked first, as ts_matchmode checks its own: a missing one is a fatal error at map load
	new path[64];
	g_map = file_exists(SN_MDL_1, true) && file_exists(SN_MDL_2, true);
	formatex(path, charsmax(path), "sound/%s", SN_PING);
	g_map = g_map && file_exists(path, true);
	formatex(path, charsmax(path), "sound/%s", SN_DEPLOY);
	g_map = g_map && file_exists(path, true);
	for (new s = 0; g_map && s < sizeof g_fire_snd; s++)
	{
		formatex(path, charsmax(path), "sound/%s", g_fire_snd[s]);
		g_map = file_exists(path, true) != 0;
	}
	if (!g_map)
	{
		return;
	}
	precache_model(SN_MDL_1);
	precache_model(SN_MDL_2);
	precache_sound(SN_PING);
	precache_sound(SN_DEPLOY);
	h9wear_precache();
	precache_sound(SN_BOOM_SND);
	for (new s = 0; s < sizeof g_fire_snd; s++)
	{
		precache_sound(g_fire_snd[s]);
	}
	for (new s = 0; s < sizeof g_hit_snd; s++)
	{
		precache_sound(g_hit_snd[s]);
	}
	g_boom = precache_model(SN_BOOM_SPR);
	if (file_exists("sprites/blood.spr", true) && file_exists("sprites/bloodspray.spr", true))
	{
		g_blood = precache_model("sprites/blood.spr");
		g_bloodspray = precache_model("sprites/bloodspray.spr");
	}
	if (file_exists("sprites/ts_muzzleflash1.spr", true))
	{
		g_flash = precache_model("sprites/ts_muzzleflash1.spr");
	}
	if (file_exists("sprites/bullet_trail.spr", true) && file_exists("models/bullet.mdl", true))
	{
		g_trail = precache_model(file_exists("sprites/laserrifle_trail.spr", true) ? "sprites/laserrifle_trail.spr" : "sprites/bullet_trail.spr");
		if (file_exists("sprites/h9_bullet_trail.spr", true))
		{
			g_ribbon = precache_model("sprites/h9_bullet_trail.spr");
		}
		precache_model("models/bullet.mdl");
		g_bullet = true;
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_maxplayers = get_maxplayers();

	// configs\ts_strategy.cfg explains each (its "the Engineer's sentry" part); the first numbers are ts_matchmode.cfg's tsm_turret_*.
	g_cv_hp           = register_cvar("st_sentry_hp",              "400");
	g_cv_resist       = register_cvar("st_sentry_resist",          "0.5");
	register_cvar("st_sentry_crush", "1");   // 1: vehicles run over the other side's sentries (mp.dll reads it, h9_vehicle.cpp RunsOver); 0: a sentry stops them all
	g_cv_range        = register_cvar("st_sentry_range",           "1200");
	g_cv_dmg          = register_cvar("st_sentry_damage",          "16");
	g_cv_rate         = register_cvar("st_sentry_rate",            "8.0");
	g_cv_spread       = register_cvar("st_sentry_spread",          "1.5");
	g_cv_repair       = register_cvar("st_sentry_repair",          "100");
	g_cv_repaircd     = register_cvar("st_sentry_repair_cooldown", "30");
	g_cv_carry        = register_cvar("st_sentry_carry",           "2");
	g_cv_restock      = register_cvar("st_sentry_respawn_restock", "1");
	g_cv_scrap_below  = register_cvar("st_sentry_scrap_below",     "25");
	g_cv_scrap_refund = register_cvar("st_sentry_scrap_refund",    "15");
	g_cv_with_owner   = register_cvar("st_sentry_with_owner",      "1");
	g_cv_torch        = register_cvar("st_sentry_torch_rate",      "40");
	g_cv_cmdr         = register_cvar("st_sentry_commander",       "1");
	g_cv_bots         = register_cvar("st_sentry_bots",            "1");
	register_cvar("st_sentry_bots_max", "4");   // sentries of a side its bots may have standing at once, of st_eng_turret_max (st_duty reads it)

	if (!g_map)
	{
		return;
	}
	// .pickup on his own sentry (listed before ts_matchmode in plugins.ini: a pad's .pickup goes on to it)
	register_clcmd("say .pickup",      "cmd_pickup");
	register_clcmd("say_team .pickup", "cmd_pickup");
	register_clcmd("pickup",           "cmd_pickup");
	RegisterHam(Ham_TakeDamage, "func_breakable", "fw_damage", 0);
	set_task(0.1, "task_sentries", SN_TASK_TICK, "", 0, "b");
}

bool:active()
{
	return g_map && g_have_st && g_have_tsm && st_active();
}

bool:is_engineer(id)
{
	new c = tsm_class_of(id);
	return c > 0 && c == tsm_class_of_perk(TSM_PERK_ENGINEER);
}

/// Whose the sentries are: a Combat Engineer's, and his side's commander's whatever his class (st_sentry_commander 1).
bool:sentry_man(id)
{
	return is_engineer(id) || (get_pcvar_num(g_cv_cmdr) && st_is_commander(id));
}

/// Who carries and places sentry kits: those, but no bot while st_sentry_bots is 0. A bot places and packs up by st_duty.
bool:carries(id)
{
	return sentry_man(id) && (!is_user_bot(id) || get_pcvar_num(g_cv_bots));
}

/* ---- the kits ------------------------------------------------------------------------------------------------- */

public client_putinserver(id)
{
	if (id >= 1 && id < SN_SLOTS)
	{
		g_kits[id] = 0;
		g_given[id] = false;
	}
}

public client_disconnected(id)
{
	if (id < 1 || id >= SN_SLOTS)
	{
		return;
	}
	g_kits[id] = 0;
	for (new t = 0; t < SN_MAX; t++)
	{
		if (g_ent[t] && g_owner[t] == id)
		{
			sentry_remove(t);
		}
	}
}

standing(id)
{
	new n = 0;
	for (new t = 0; t < SN_MAX; t++)
	{
		if (g_ent[t] && g_owner[t] == id)
		{
			n++;
		}
	}
	return n;
}

/// His kits back up to st_sentry_carry less his standing sentries, each new one at full health. How many were given.
restock(id)
{
	if (!active() || id < 1 || id >= SN_SLOTS || !is_user_alive(id) || !carries(id))
	{
		return 0;
	}
	new want = clamp(get_pcvar_num(g_cv_carry), 0, SN_KITS) - standing(id);
	new gave = 0;
	while (g_kits[id] < want && g_kits[id] < SN_KITS)
	{
		g_kit_hp[id][g_kits[id]++] = get_pcvar_float(g_cv_hp);
		gave++;
	}
	return gave;
}

/// A spawn (ts_matchmode's arm): an Engineer's or the commander's kits are given again (st_sentry_respawn_restock); one who is neither
/// has none left from before.
public tsm_armed(id)
{
	if (!active() || id < 1 || id >= SN_SLOTS)
	{
		return;
	}
	g_given[id] = false;
	if (!carries(id))
	{
		g_kits[id] = 0;
		return;
	}
	if (get_pcvar_num(g_cv_restock))
	{
		restock(id);
		g_given[id] = true;
	}
}

/// The chair taken: its commander gets his kits at once, one time a life, so leaving the chair and taking it again gives nothing. The one
/// who lost it keeps what he carries but cannot place it (carries) until he has the chair again; his standing sentries stay his.
public st_commander_changed(side, now, old)
{
	if (!active() || now < 1 || now >= SN_SLOTS || !is_user_alive(now) || g_given[now] || is_engineer(now) || !carries(now)
		|| !get_pcvar_num(g_cv_restock))
	{
		return;
	}
	restock(now);
	g_given[now] = true;
}

/* ---- placing ------------------------------------------------------------------------------------------------------- */

/// The free slot, -1 for none.
free_slot()
{
	for (new t = 0; t < SN_MAX; t++)
	{
		if (!g_ent[t])
		{
			return t;
		}
	}
	return -1;
}

slot_of(ent)
{
	if (ent <= g_maxplayers)
	{
		return -1;
	}
	for (new t = 0; t < SN_MAX; t++)
	{
		if (g_ent[t] == ent)
		{
			return t;
		}
	}
	return -1;
}

/// One of his kits stood at org facing yaw (turret_place's body: a func_breakable never spawned, the side's model). Its entity or 0.
place(id, side, const Float:org[3], Float:yaw, cost)
{
	if (!active() || !is_user_alive(id) || (!St_IsSide(side)))
	{
		return 0;
	}
	if (!carries(id))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No sentry", "", get_pcvar_num(g_cv_cmdr)
			? "Only a Combat Engineer or the commander places sentries." : "Only a Combat Engineer places sentries.");
		return 0;
	}
	if (g_kits[id] <= 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No sentry kit", "",
			"You carry no sentry kit: an Armory or your next spawn gives you %d.", get_pcvar_num(g_cv_carry));
		return 0;
	}
	new t = free_slot();
	if (t < 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No sentry", "", "No more sentries can stand on this map.");
		return 0;
	}
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "func_breakable"));
	if (!pev_valid(ent))
	{
		return 0;
	}
	new Float:hp = g_kit_hp[id][--g_kits[id]];
	new Float:full = get_pcvar_float(g_cv_hp);
	if (hp <= 0.0 || hp > full)
	{
		hp = full;
	}
	set_pev(ent, pev_targetname, "st_sentry");
	set_pev(ent, pev_classname, "turret");   // TS names a kill by it; the bots and st_menu read it
	set_pev(ent, pev_team, side);
	set_pev(ent, pev_iuser1, ST_KIND_SENTRY);
	set_pev(ent, pev_iuser2, ST_BSTATE_DONE);
	engfunc(EngFunc_SetModel, ent, (side == 1 || side == 3) ? SN_MDL_1 : SN_MDL_2);
	new Float:body[3];
	body[1] = yaw;
	set_pev(ent, pev_angles, body);
	set_pev(ent, pev_solid, SOLID_BBOX);
	set_pev(ent, pev_movetype, MOVETYPE_NONE);
	engfunc(EngFunc_SetSize, ent, Float:{-16.0, -16.0, 0.0}, Float:{16.0, 16.0, 52.0});
	engfunc(EngFunc_SetOrigin, ent, org);
	set_pev(ent, pev_takedamage, 1.0);
	set_pev(ent, pev_health, hp);
	set_pev(ent, pev_controller_0, 0);
	set_pev(ent, pev_controller_1, 128);

	g_ent[t] = ent;
	g_owner[t] = id;
	g_side[t] = side;
	g_cost[t] = max(cost, 0);
	g_hp[t] = hp;
	g_repair_at[t] = 0.0;
	g_ready_at[t] = get_gametime() + 1.0;
	g_seek_at[t] = 0.0;
	g_shot_at[t] = 0.0;
	g_target[t] = 0;
	g_shots[t] = 0;
	g_yaw[t] = yaw;
	sequence(ent, SN_SEQ_DEPLOY);
	// at the spot, not on the entity: no client has the new entity yet (turret_place's note)
	engfunc(EngFunc_EmitAmbientSound, ent, org, SN_DEPLOY, 1.0, ATTN_NORM, 0, PITCH_NORM);
	st_notify(id, ST_NK_BUILDING, ST_NF_PERSONAL | ST_NF_GOOD, side, "Sentry placed", "",
		"Sentry placed (%.0f / %.0f). E on it: repair, pick up, scrap. %d kit%s left.", hp, full, g_kits[id], g_kits[id] == 1 ? "" : "s");
	return ent;
}

/* ---- the turret's own (ts_matchmode's, copied) ------------------------------------------------------------------- */

sequence(ent, seq)
{
	if (pev(ent, pev_sequence) == seq)
	{
		return;
	}
	set_pev(ent, pev_sequence, seq);
	set_pev(ent, pev_frame, 0.0);
	set_pev(ent, pev_framerate, 1.0);
	set_pev(ent, pev_animtime, get_gametime());
}

muzzle_of(ent, Float:muzzle[3])
{
	new Float:ang[3];
	pev(ent, pev_origin, muzzle);
	pev(ent, pev_angles, ang);
	muzzle[0] += floatcos(ang[1], degrees) * SN_AXIS_X;
	muzzle[1] += floatsin(ang[1], degrees) * SN_AXIS_X;
	muzzle[2] += SN_GUN_Z;
}

bool:hostile_monster(ent)
{
	if (ent <= g_maxplayers || !pev_valid(ent) || !(pev(ent, pev_flags) & FL_MONSTER))
	{
		return false;
	}
	new mark[16], Float:health;
	pev(ent, pev_noise3, mark, charsmax(mark));
	pev(ent, pev_health, health);
	return equal(mark, "ms_hostile") && health > 0.0 && pev(ent, pev_deadflag) == DEAD_NO
		&& pev(ent, pev_takedamage) != DAMAGE_NO && !(pev(ent, pev_effects) & EF_NODRAW);
}

bool:by_monster(ent)
{
	new cls[16];
	if (!pev_valid(ent) || !(pev(ent, pev_flags) & FL_MONSTER))
	{
		return false;
	}
	pev(ent, pev_classname, cls, charsmax(cls));
	return !equal(cls, "turret");
}

aim_point(id, Float:at[3])
{
	if (id > g_maxplayers)
	{
		new Float:mins[3], Float:maxs[3];
		pev(id, pev_absmin, mins);
		pev(id, pev_absmax, maxs);
		for (new k = 0; k < 3; k++)
		{
			at[k] = (mins[k] + maxs[k]) / 2.0;
		}
		return;
	}
	pev(id, pev_origin, at);
	at[2] += 8.0;
}

/// A player's side for the sentry: Strategy's (st_side), else the match's.
side_of(id)
{
	new s = st_side(id);
	if (!St_IsSide(s))
	{
		s = tsm_side_of(id);
	}
	return St_IsSide(s) ? s : 0;
}

/// A cloaked Recon (ts_matchmode hides him: EF_NODRAW, or rendered nearly see-through): the turret never sees him.
bool:cloaked(id)
{
	if (pev(id, pev_effects) & EF_NODRAW)
	{
		return true;
	}
	new Float:amt;
	pev(id, pev_renderamt, amt);
	return pev(id, pev_rendermode) != kRenderNormal && amt < 60.0;
}

/// turret_can_shoot: the other side's player in play (or a hostile monster), within range, in clear sight of the barrel.
bool:can_shoot(t, id, const Float:muzzle[3])
{
	if (id > g_maxplayers)
	{
		if (!hostile_monster(id))
		{
			return false;
		}
	}
	else
	{
		if (id < 1 || !is_user_alive(id) || !tsm_in_play(id))
		{
			return false;
		}
		new side = side_of(id);
		if (!side || side == g_side[t] || cloaked(id))
		{
			return false;
		}
	}
	new Float:at[3];
	aim_point(id, at);
	if (get_distance_f(muzzle, at) > get_pcvar_float(g_cv_range) || !H9_SightReach(H9_SightOf(), get_distance_f(muzzle, at)))
	{
		return false;
	}
	if (St_SmokeHides(muzzle, at))
	{
		return false;   // in or behind a vehicle's smoke
	}
	engfunc(EngFunc_TraceLine, muzzle, at, 0, g_ent[t], 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	return frac >= 1.0 || get_tr2(0, TR_pHit) == id;
}

seek(t, const Float:muzzle[3])
{
	new best = 0, Float:bestd = 999999.0;
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!is_user_connected(id) || !can_shoot(t, id, muzzle))
		{
			continue;
		}
		new Float:at[3];
		aim_point(id, at);
		new Float:d = get_distance_f(muzzle, at);
		if (d < bestd)
		{
			bestd = d;
			best = id;
		}
	}
	if (cvar_exists("msscript_hostiles") && get_cvar_num("msscript_hostiles") > 0)
	{
		new ent = -1;
		while ((ent = st_sphere_next(ent, muzzle, get_pcvar_float(g_cv_range))) > 0)
		{
			if (ent <= g_maxplayers || !can_shoot(t, ent, muzzle))
			{
				continue;
			}
			new Float:at[3];
			aim_point(ent, at);
			new Float:d = get_distance_f(muzzle, at);
			if (d < bestd)
			{
				bestd = d;
				best = ent;
			}
		}
	}
	return best;
}

/// turret_trail with mech set: TS's bullet in flight with H9's ribbon behind it, else the streak, else a plain tracer.
trail(const Float:from[3], const Float:to[3])
{
	new Float:dir[3];
	for (new k = 0; k < 3; k++)
	{
		dir[k] = to[k] - from[k];
	}
	new Float:dist = floatsqroot(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
	new b = 0;
	if (g_bullet && dist > 32.0)
	{
		b = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	}
	if (!b || !pev_valid(b))
	{
		engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, from, 0);
		write_byte(TE_TRACER);
		engfunc(EngFunc_WriteCoord, from[0]);
		engfunc(EngFunc_WriteCoord, from[1]);
		engfunc(EngFunc_WriteCoord, from[2]);
		engfunc(EngFunc_WriteCoord, to[0]);
		engfunc(EngFunc_WriteCoord, to[1]);
		engfunc(EngFunc_WriteCoord, to[2]);
		message_end();
		return;
	}
	new Float:speed = 2000.0, Float:vel[3], Float:ang[3];
	for (new k = 0; k < 3; k++)
	{
		vel[k] = dir[k] / dist * speed;
	}
	engfunc(EngFunc_VecToAngles, vel, ang);
	ang[0] = -ang[0];
	set_pev(b, pev_classname, "turret_bullet");
	engfunc(EngFunc_SetModel, b, "models/bullet.mdl");
	engfunc(EngFunc_SetOrigin, b, from);
	set_pev(b, pev_angles, ang);
	set_pev(b, pev_solid, SOLID_NOT);
	set_pev(b, pev_movetype, MOVETYPE_NOCLIP);
	set_pev(b, pev_velocity, vel);
	new Float:life = dist / speed;
	set_task(life > 0.1 ? life : 0.1, "task_remove", b);
	if (g_ribbon)
	{
		engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, from, 0);
		write_byte(TE_BEAMFOLLOW);
		write_short(b);
		write_short(g_ribbon);
		write_byte(SN_TRAIL_LIFE);
		write_byte(SN_TRAIL_WIDTH);
		write_byte(255);
		write_byte(247);
		write_byte(230);
		write_byte(255);
		message_end();
		return;
	}
	new tenths = clamp(floatround((life + 0.2) * 10.0, floatround_ceil), 2, 255);
	engfunc(EngFunc_MessageBegin, MSG_BROADCAST, SVC_TEMPENTITY, Float:{0.0, 0.0, 0.0}, 0);
	write_byte(TE_BEAMPOINTS);
	engfunc(EngFunc_WriteCoord, from[0]);
	engfunc(EngFunc_WriteCoord, from[1]);
	engfunc(EngFunc_WriteCoord, from[2]);
	engfunc(EngFunc_WriteCoord, to[0]);
	engfunc(EngFunc_WriteCoord, to[1]);
	engfunc(EngFunc_WriteCoord, to[2]);
	write_short(g_trail);
	write_byte(0);
	write_byte(10);
	write_byte(tenths);
	write_byte(14);
	write_byte(0);
	write_byte(255);
	write_byte(240);
	write_byte(200);
	write_byte(255);
	write_byte(0);
	message_end();
}

public task_remove(ent)
{
	if (pev_valid(ent))
	{
		engfunc(EngFunc_RemoveEntity, ent);
	}
}

/// turret_fire: one shot out of the barrels' end, spread by st_sentry_spread degrees; only the other side and monsters are hurt.
fire(t, const Float:pivot[3], Float:yaw, Float:pitch, Float:blur)
{
	new ent = g_ent[t];
	new Float:dir[3];
	dir[0] = floatcos(pitch, degrees) * floatcos(yaw, degrees);
	dir[1] = floatcos(pitch, degrees) * floatsin(yaw, degrees);
	dir[2] = floatsin(pitch, degrees);
	new Float:muzzle[3];
	for (new k = 0; k < 3; k++)
	{
		muzzle[k] = pivot[k] + dir[k] * SN_BARREL;
	}
	if (g_flash)
	{
		engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, muzzle, 0);
		write_byte(TE_SPRITE);
		engfunc(EngFunc_WriteCoord, muzzle[0]);
		engfunc(EngFunc_WriteCoord, muzzle[1]);
		engfunc(EngFunc_WriteCoord, muzzle[2]);
		write_short(g_flash);
		write_byte(random_num(4, 6));
		write_byte(220);
		message_end();
	}
	if (g_shots[t] % 2 == 0)
	{
		engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, muzzle, 0);
		write_byte(TE_DLIGHT);
		engfunc(EngFunc_WriteCoord, muzzle[0]);
		engfunc(EngFunc_WriteCoord, muzzle[1]);
		engfunc(EngFunc_WriteCoord, muzzle[2]);
		write_byte(14);
		write_byte(255);
		write_byte(190);
		write_byte(90);
		write_byte(1);
		write_byte(60);
		message_end();
	}
	new Float:spread = floattan(get_pcvar_float(g_cv_spread), degrees) * blur;
	for (new k = 0; k < 3; k++)
	{
		dir[k] += random_float(-spread, spread);
	}
	new Float:range = get_pcvar_float(g_cv_range);
	new Float:end[3];
	for (new k = 0; k < 3; k++)
	{
		end[k] = muzzle[k] + dir[k] * range;
	}
	engfunc(EngFunc_TraceLine, muzzle, end, 0, ent, 0);
	new hit = get_tr2(0, TR_pHit);
	get_tr2(0, TR_vecEndPos, end);
	trail(muzzle, end);
	if (g_shots[t]++ % 2 == 0)
	{
		emit_sound(ent, CHAN_WEAPON, g_fire_snd[random(sizeof g_fire_snd)], 0.9, ATTN_NORM, 0, PITCH_NORM);
		St_FarFire(ent, muzzle, get_pcvar_float(g_cv_rate) * 0.5, g_far_at[t]);
	}
	new bool:monster = hostile_monster(hit);
	if (monster || (hit >= 1 && hit <= g_maxplayers && is_user_alive(hit) && side_of(hit) && side_of(hit) != g_side[t]))
	{
		if (g_blood)
		{
			engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, end, 0);
			write_byte(TE_BLOODSPRITE);
			engfunc(EngFunc_WriteCoord, end[0]);
			engfunc(EngFunc_WriteCoord, end[1]);
			engfunc(EngFunc_WriteCoord, end[2]);
			write_short(g_bloodspray);
			write_short(g_blood);
			write_byte(247);
			write_byte(8);
			message_end();
		}
		new by = g_owner[t];
		if (!is_user_connected(by))
		{
			by = ent;
		}
		ExecuteHamB(Ham_TakeDamage, hit, ent, by, get_pcvar_float(g_cv_dmg), DMG_BULLET);
	}
}

/// task_turrets: every sentry ten times a second, deploying, looking, turning its head, firing; only while the match is in play.
public task_sentries()
{
	new bool:on = active() && st_phase() == ST_PHASE_PLAY;
	new Float:now = get_gametime();
	for (new t = 0; t < SN_MAX; t++)
	{
		new ent = g_ent[t];
		if (!ent)
		{
			continue;
		}
		if (!pev_valid(ent))
		{
			g_ent[t] = 0;
			continue;
		}
		if (!active())
		{
			sentry_remove(t);
			continue;
		}
		new owner = g_owner[t];
		if (get_pcvar_num(g_cv_with_owner) && owner && is_user_connected(owner) && !is_user_alive(owner))
		{
			st_notify(owner, ST_NK_BUILDING, ST_NF_PERSONAL, g_side[t], "Sentry lost", "", "Your sentry went down with you.");
			destroy(t);
			continue;
		}
		h9wear_tick(ent, g_hp[t] / floatmax(get_pcvar_float(g_cv_hp), 1.0), 44.0, g_wear[t]);
		if (now < g_ready_at[t])
		{
			continue;
		}
		if (!on)
		{
			g_target[t] = 0;
			sequence(ent, SN_SEQ_IDLE);
			continue;
		}
		new Float:muzzle[3];
		muzzle_of(ent, muzzle);
		new target = g_target[t];
		if (now >= g_seek_at[t] || !can_shoot(t, target, muzzle))
		{
			g_seek_at[t] = now + 0.25;
			new best = seek(t, muzzle);
			if (best && best != target)
			{
				emit_sound(ent, CHAN_ITEM, SN_PING, 0.8, ATTN_NORM, 0, PITCH_NORM);
				// a target near the edge of sight: a moment before the first shot
				new Float:far[3];
				aim_point(best, far);
				g_slow_until[t] = now + (H9_SightBlur(H9_SightOf(), get_distance_f(muzzle, far)) - 1.0) * SN_HAZE_WAIT;
			}
			target = best;
			g_target[t] = best;
		}
		if (!target)
		{
			sequence(ent, SN_SEQ_SPIN);
			continue;
		}
		new Float:at[3];
		aim_point(target, at);
		new Float:wyaw = floatatan2(at[1] - muzzle[1], at[0] - muzzle[0], degrees);
		new Float:pivot[3];
		pivot[0] = muzzle[0] - floatcos(wyaw, degrees) * SN_PIVOT_BACK;
		pivot[1] = muzzle[1] - floatsin(wyaw, degrees) * SN_PIVOT_BACK;
		pivot[2] = muzzle[2];
		new Float:dx = at[0] - pivot[0], Float:dy = at[1] - pivot[1], Float:dz = at[2] - pivot[2];
		new Float:yaw = wyaw - g_yaw[t];
		while (yaw < 0.0)
		{
			yaw += 360.0;
		}
		while (yaw >= 360.0)
		{
			yaw -= 360.0;
		}
		new Float:pitch = floatclamp(floatatan2(dz, floatsqroot(dx * dx + dy * dy), degrees), -35.0, 60.0);
		set_pev(ent, pev_controller_0, floatround(yaw * 255.0 / 360.0));
		set_pev(ent, pev_controller_1, floatround((60.0 - pitch) * 255.0 / 120.0));
		sequence(ent, SN_SEQ_FIRE);
		new Float:rate = get_pcvar_float(g_cv_rate);
		if (rate <= 0.0 || now < g_slow_until[t])
		{
			continue;
		}
		new Float:gap = 1.0 / rate;
		if (g_shot_at[t] < now - 0.2)
		{
			g_shot_at[t] = now;
		}
		while (g_shot_at[t] <= now)
		{
			fire(t, pivot, wyaw, pitch, H9_SightBlur(H9_SightOf(), get_distance_f(muzzle, at)));
			g_shot_at[t] += gap;
		}
	}
}

/// turret_damage: its own side's fire, and anything neither a player nor a monster is behind, does nothing; st_sentry_resist of the rest
/// is turned aside; at no health it blows up.
public fw_damage(ent, inflictor, attacker, Float:damage, bits)
{
	new t = slot_of(ent);
	if (t < 0)
	{
		return HAM_IGNORED;
	}
	new who = attacker;
	if ((who < 1 || !pev_valid(who)) && inflictor > 0 && pev_valid(inflictor))
	{
		who = pev(inflictor, pev_owner);
	}
	new vff = St_VffHit(ent, g_side[t], inflictor, attacker, bits);   // a vehicle's fire: st_vehicle_ff
	if (vff == ST_VFF_BLOCK)
	{
		return HAM_SUPERCEDE;
	}
	if (who < 1 || damage <= 0.0)
	{
		return HAM_SUPERCEDE;
	}
	// a vehicle's shot counts with no man behind it too (an AI gunner's, a shell's)
	if (vff != ST_VFF_THROUGH && !St_VffFoe(g_side[t], inflictor, bits) && (who <= g_maxplayers ? side_of(who) == g_side[t] : !by_monster(who)))
	{
		return HAM_SUPERCEDE;
	}
	g_hp[t] -= damage * (1.0 - floatclamp(get_pcvar_float(g_cv_resist), 0.0, 0.95));
	set_pev(ent, pev_health, g_hp[t] > 1.0 ? g_hp[t] : 1.0);
	set_pev(ent, pev_fuser2, get_gametime());   // the mark of the last hit, as st_build's buildings carry it (the bots)
	emit_sound(ent, CHAN_BODY, g_hit_snd[random(sizeof g_hit_snd)], 1.0, ATTN_NORM, 0, PITCH_NORM);
	h9wear_hit(ent, 44.0, g_hit[t]);
	if (g_hp[t] <= 0.0)
	{
		if ((bits & DMG_CRUSH) && who <= g_maxplayers && is_user_connected(who) && !is_user_bot(who))
		{
			st_notify(who, ST_NK_BUILDING, ST_NF_PERSONAL | ST_NF_GOOD, g_side[t], "Enemy sentry destroyed", "# enemy sentries destroyed", "You ran over an enemy sentry.");
		}
		if (is_user_connected(g_owner[t]))
		{
			st_notify(g_owner[t], ST_NK_BUILDING, ST_NF_PERSONAL, g_side[t], "Sentry destroyed", "",
				"Your sentry was destroyed. An Armory or your next spawn gives you a new kit.");
		}
		destroy(t);
	}
	return HAM_SUPERCEDE;
}

/// turret_destroy: the explosion and its sounds, the body a moment in its death sequence, harmless, before it goes.
destroy(t)
{
	new ent = g_ent[t];
	if (!ent || !pev_valid(ent))
	{
		sentry_remove(t);
		return;
	}
	new Float:org[3];
	pev(ent, pev_origin, org);
	org[2] += 24.0;
	engfunc(EngFunc_MessageBegin, MSG_PVS, SVC_TEMPENTITY, org, 0);
	write_byte(TE_EXPLOSION);
	engfunc(EngFunc_WriteCoord, org[0]);
	engfunc(EngFunc_WriteCoord, org[1]);
	engfunc(EngFunc_WriteCoord, org[2]);
	write_short(g_boom);
	write_byte(35);
	write_byte(20);
	write_byte(TE_EXPLFLAG_NONE);
	message_end();
	emit_sound(ent, CHAN_WEAPON, SN_BOOM_SND, VOL_NORM, ATTN_NORM, 0, PITCH_NORM);
	emit_sound(ent, CHAN_BODY, "debris/metal2.wav", 1.0, ATTN_NORM, 0, PITCH_NORM);
	set_pev(ent, pev_takedamage, 0.0);
	set_pev(ent, pev_solid, SOLID_NOT);
	set_pev(ent, pev_iuser2, ST_BSTATE_WRECK);
	sequence(ent, SN_SEQ_DIE);
	set_task(1.4, "task_remove", ent);
	forget(t);
}

/// Gone at once, no explosion (a pick-up, a scrap, its Engineer leaving, the map no longer Strategy's).
sentry_remove(t)
{
	if (g_ent[t] && pev_valid(g_ent[t]))
	{
		engfunc(EngFunc_RemoveEntity, g_ent[t]);
	}
	forget(t);
}

forget(t)
{
	remove_task(SN_TASK_GLOW + t);
	g_ent[t] = 0;
	g_owner[t] = 0;
	g_target[t] = 0;
}

/* ---- repair, pick up, scrap ------------------------------------------------------------------------------------------ */

/// turret_glow: the engineer's yellow shell on a repaired sentry for a moment.
glow(t)
{
	new ent = g_ent[t];
	set_pev(ent, pev_renderfx, kRenderFxGlowShell);
	set_pev(ent, pev_rendercolor, Float:{255.0, 220.0, 0.0});
	set_pev(ent, pev_renderamt, 16.0);
	set_pev(ent, pev_rendermode, kRenderNormal);
	remove_task(SN_TASK_GLOW + t);
	set_task(1.5, "task_glow_off", SN_TASK_GLOW + t);
}

public task_glow_off(task)
{
	new ent = g_ent[task - SN_TASK_GLOW];
	if (ent && pev_valid(ent))
	{
		set_pev(ent, pev_renderfx, kRenderFxNone);
		set_pev(ent, pev_renderamt, 0.0);
	}
}

/// May id repair sentry t: its owner, or any Combat Engineer or the commander of its side.
bool:may_repair(id, t)
{
	return is_user_alive(id) && side_of(id) == g_side[t] && (id == g_owner[t] || sentry_man(id));
}

/// turret_repair: st_sentry_repair health back, once every st_sentry_repair_cooldown seconds. Says how it went.
repair(id, t)
{
	new Float:full = get_pcvar_float(g_cv_hp);
	if (g_hp[t] >= full)
	{
		st_menu_note_safe(id, STM_NOTE_REFUSED, "The sentry is undamaged.");
		return;
	}
	new Float:now = get_gametime();
	if (now < g_repair_at[t])
	{
		st_menu_note_safe(id, STM_NOTE_REFUSED, "Sentry repair ready in %.0f s.", g_repair_at[t] - now);
		return;
	}
	g_hp[t] = floatmin(g_hp[t] + get_pcvar_float(g_cv_repair), full);
	set_pev(g_ent[t], pev_health, g_hp[t]);
	g_repair_at[t] = now + get_pcvar_float(g_cv_repaircd);
	glow(t);
	st_menu_note_safe(id, STM_NOTE_DONE, "Sentry repaired: %.0f / %.0f.", g_hp[t], full);
}

/// Pick-up is refused below st_sentry_scrap_below percent of the full health.
bool:too_damaged(t)
{
	return g_hp[t] * 100.0 < get_pcvar_float(g_cv_hp) * float(get_pcvar_num(g_cv_scrap_below));
}

/// His own sentry back into his kits with its health. False (and he is told why) when it is too damaged or his kits are full.
bool:pick_up(id, t)
{
	if (too_damaged(t))
	{
		st_menu_note_safe(id, STM_NOTE_REFUSED, "Too damaged to pick up (below %d%%): repair it or scrap it.", get_pcvar_num(g_cv_scrap_below));
		return false;
	}
	if (g_kits[id] >= SN_KITS)
	{
		st_menu_note_safe(id, STM_NOTE_REFUSED, "You carry all the sentry kits you can.");
		return false;
	}
	new Float:org[3];
	pev(g_ent[t], pev_origin, org);
	g_kit_hp[id][g_kits[id]++] = g_hp[t];
	engfunc(EngFunc_EmitAmbientSound, 0, org, SN_DEPLOY, 1.0, ATTN_NORM, 0, 92);
	new Float:hp = g_hp[t];
	sentry_remove(t);
	st_menu_note_safe(id, STM_NOTE_DONE, "Sentry packed up (%.0f / %.0f): %d kit%s.", hp, get_pcvar_float(g_cv_hp), g_kits[id], g_kits[id] == 1 ? "" : "s");
	return true;
}

/// Scrapped: gone for good, st_sentry_scrap_refund percent of its cost back to the side's pool.
scrap(id, t)
{
	new side = g_side[t];
	new back = (g_cost[t] * clamp(get_pcvar_num(g_cv_scrap_refund), 0, 100)) / 100;
	new Float:org[3];
	pev(g_ent[t], pev_origin, org);
	engfunc(EngFunc_EmitAmbientSound, 0, org, "debris/metal2.wav", 1.0, ATTN_NORM, 0, 90);
	sentry_remove(t);
	if (back > 0)
	{
		st_pool_add(side, back);
	}
	if (back > 0)   // only where a server still charges for one (st_cost sentry)
	{
		st_menu_note_safe(id, STM_NOTE_DONE, "Sentry scrapped: %d credits back to the pool.", back);
		st_notify(ST_TO_SIDE(side), ST_NK_CREDITS, ST_NL_INFO, side, "Sentry scrapped", "", "A sentry was scrapped: %d credits back.", back);
		return;
	}
	st_menu_note_safe(id, STM_NOTE_DONE, "Sentry scrapped.");
	st_notify(ST_TO_SIDE(side), ST_NK_BUILDING, ST_NL_INFO, side, "Sentry scrapped", "", "A sentry was scrapped.");
}

/// The context menu's answer line for a row chosen there, else a personal notice (.pickup).
st_menu_note_safe(id, level, const fmt[], any:...)
{
	new text[128];
	vformat(text, charsmax(text), fmt, 4);
	if (g_in_menu && st_menu_live())
	{
		st_menu_note(id, level, "%s", text);
		return;
	}
	st_notify(id, level == STM_NOTE_REFUSED ? ST_NK_DENIED : ST_NK_BUILDING, ST_NF_PERSONAL, 0, "Sentry", "", "%s", text);
}

/// E on a sentry: its rows (repair for its Engineer and his side's Engineers; pick up and scrap for its Engineer).
public st_menu_ctx(id, ent, kind)
{
	if (!active() || kind != ST_CTX_BUILDING)
	{
		return;
	}
	new t = slot_of(ent);
	if (t < 0)
	{
		return;
	}
	new full = floatround(get_pcvar_float(g_cv_hp));
	new title[32], sub[40], name[32];
	get_user_name(g_owner[t], name, charsmax(name));
	copy(title, charsmax(title), "Sentry turret");
	formatex(sub, charsmax(sub), "%d / %d  %s", floatround(g_hp[t]), full, name);
	st_menu_title(title, sub);
	new note[34];
	if (may_repair(id, t))
	{
		new Float:wait = g_repair_at[t] - get_gametime();
		if (g_hp[t] >= get_pcvar_float(g_cv_hp))
		{
			st_menu_row(0, "Repair", "Undamaged", "", "sn_repair");
		}
		else if (wait > 0.0)
		{
			formatex(note, charsmax(note), "Ready in %.0f s", wait);
			st_menu_row(0, "Repair", note, "", "sn_repair");
		}
		else
		{
			formatex(note, charsmax(note), "+%d", get_pcvar_num(g_cv_repair));
			st_menu_row(STM_ON, "Repair", note, "", "sn_repair");
		}
	}
	if (id != g_owner[t])
	{
		return;
	}
	if (too_damaged(t))
	{
		formatex(note, charsmax(note), "Below %d%%: repair or scrap", get_pcvar_num(g_cv_scrap_below));
		st_menu_row(0, "Pick up", note, "", "sn_pickup");
	}
	else
	{
		st_menu_row(STM_ON, "Pick up", "Back into your kits", "", "sn_pickup");
	}
	new back = (g_cost[t] * clamp(get_pcvar_num(g_cv_scrap_refund), 0, 100)) / 100;
	if (back > 0)
	{
		formatex(note, charsmax(note), "+%d credits, for good", back);
	}
	else
	{
		copy(note, charsmax(note), "For good");
	}
	st_menu_row(STM_ON | STM_RED | STM_CONFIRM, "Scrap", note, "", "sn_scrap");
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!active() || tab != -1 || !equal(action, "sn_", 3))
	{
		return;
	}
	new t = slot_of(ent);
	if (t < 0 || !is_user_alive(id))
	{
		return;
	}
	g_in_menu = true;
	if (equal(action, "sn_repair"))
	{
		if (may_repair(id, t))
		{
			repair(id, t);
		}
	}
	else if (equal(action, "sn_pickup"))
	{
		if (id == g_owner[t] && pick_up(id, t))
		{
			st_menu_close(id);
		}
	}
	else if (equal(action, "sn_scrap"))
	{
		if (id == g_owner[t])
		{
			scrap(id, t);
			st_menu_close(id);
		}
	}
	g_in_menu = false;
}

/// .pickup: his own sentry he looks at within reach; any other line (a pad) goes on to the match mode.
public cmd_pickup(id)
{
	if (!active() || !is_user_alive(id))
	{
		return PLUGIN_CONTINUE;
	}
	new Float:eye[3], Float:vo[3], Float:ang[3], Float:fwd[3], Float:dest[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, vo);
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, fwd);
	for (new k = 0; k < 3; k++)
	{
		eye[k] += vo[k];
		dest[k] = eye[k] + fwd[k] * SN_USE_RANGE;
	}
	engfunc(EngFunc_TraceLine, eye, dest, 0, id, 0);
	new t = slot_of(get_tr2(0, TR_pHit));
	if (t < 0 || g_owner[t] != id)
	{
		return PLUGIN_CONTINUE;
	}
	pick_up(id, t);
	return PLUGIN_HANDLED;
}

/* ---- the natives --------------------------------------------------------------------------------------------- */

public nat_place(plugin, params)
{
	new Float:org[3];
	get_array_f(3, org, 3);
	return place(get_param(1), get_param(2), org, get_param_f(4), get_param(5));
}

public nat_kits(plugin, params)
{
	new id = get_param(1);
	return (active() && id >= 1 && id < SN_SLOTS && carries(id)) ? g_kits[id] : 0;
}

public nat_restock(plugin, params)
{
	return restock(get_param(1));
}

public nat_is(plugin, params)
{
	return slot_of(get_param(1)) >= 0 ? 1 : 0;
}

/// st_sentry_owner(ent): whose it is.
public nat_owner(plugin, params)
{
	new t = slot_of(get_param(1));
	return t >= 0 ? g_owner[t] : 0;
}

/// st_sentry_pickup(id, ent): his own, packed up as by E on it.
public nat_pickup(plugin, params)
{
	new id = get_param(1), t = slot_of(get_param(2)), Float:a[3], Float:b[3];
	if (!active() || t < 0 || g_owner[t] != id || !is_user_alive(id))
	{
		return 0;
	}
	pev(id, pev_origin, a);
	pev(g_ent[t], pev_origin, b);
	return (get_distance_f(a, b) <= SN_USE_RANGE && pick_up(id, t)) ? 1 : 0;
}

/// A stroke of the torch (0.2 s apart): st_sentry_torch_rate health a second, by anyone of its side.
public nat_torch(plugin, params)
{
	new id = get_param(1), t = slot_of(get_param(2));
	if (!active() || t < 0 || !is_user_alive(id) || side_of(id) != g_side[t] || st_phase() != ST_PHASE_PLAY)
	{
		return 0;
	}
	new Float:full = get_pcvar_float(g_cv_hp);
	if (g_hp[t] >= full)
	{
		return 0;
	}
	g_hp[t] = floatmin(g_hp[t] + get_pcvar_float(g_cv_torch) * 0.2, full);
	set_pev(g_ent[t], pev_health, g_hp[t]);
	St_BotWork(id, g_ent[t]);
	if (!is_user_bot(id))
	{
		st_notify_progress(id, ST_LIVE_BUILD, ST_NK_BUILDING, ST_NL_INFO, floatround(g_hp[t] * 1000.0 / full), 0.5, "Repairing the sentry  %.0f / %.0f", g_hp[t], full);
	}
	return 1;
}
