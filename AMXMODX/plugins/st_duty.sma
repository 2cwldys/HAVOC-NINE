/*
 * st_duty.sma -- STRATEGY: the bots' first duty, "GO TO WHO NEEDS YOU" (docs\STRATEGY.txt 14.14). On ts_strategy (include\st_api.inc).
 *
 *   A MEDIC goes to the wounded of his side: bots, AI soldiers and people below ST_DUTY_HEAL_BELOW percent of their health, within
 *   ST_DUTY_HEAL_FAR units. The heal itself is st_medic's, with every rule a person's has (reach, channel, charges, cooldown). When he is almost
 *   there, a wounded bot or soldier who neither fights nor is under a player's order stands still for him, ST_DUTY_WAIT_SECS seconds at most.
 *   A COMBAT ENGINEER goes to a damaged vehicle that stands still (or has a track off), or to a damaged building or sentry of his side, within
 *   ST_DUTY_MEND_FAR units, and works on it with strokes of the Sapper's Torch at a person's pace and reach (st_vehicle_repair, st_build_work,
 *   st_sentry_torch), not while he shoots.
 *   A RECON scouts (st_duty_scout): to the zone, ore node or base that nobody of his side has had in sight for the longest time (ST_SCOUT_OLD seconds
 *   at least), never where the side sees enemies or knows of a tower that reaches it. He puts his cloak on near it, looks for ST_SCOUT_LOOK seconds from
 *   ST_SCOUT_VIEW units on, and goes back to the nearest thing of his own side; hurt, hit or with ST_SCOUT_FOES enemies round him he turns back at once.
 *   What he sees his side sees (st_radar): no news is made up here.
 *   A COMBAT ENGINEER with nothing to repair lays mines and stands sentries (st_duty_lay) where the enemy comes: a mine on a spot where the side saw
 *   an enemy vehicle drive (never in a base, not beside another mine), a sentry at a building or zone of his side towards where most enemies near it were
 *   seen. He also lifts an enemy mine his side has seen (st_duty_lift). By a person's own commands: st_mine; turret and st_build's ghost, so research, price, kits and caps hold as for anybody. A sentry stands by the
 *   base, a held zone or a bridge that is the side's (st_ai_bridge), never on a road or one of its vehicle ways, on a deck, in a doorway or before a
 *   building's door; st_sentry_bots_max a side. One of his that nobody was seen near for ST_PACK_QUIET seconds, or whose zone is lost, he packs up, for
 *   where the enemy comes now.
 *
 *   A COMBAT ENGINEER with a satchel (st_duty_satchel, 1; only while st_antiveh's st_satchel is 1) carries it to an enemy vehicle that stands or an enemy
 *   building his side sees or knows, never within reach of a tower it knows of; st_antiveh sticks it on, not with his own people in the blast. Then he runs,
 *   and sets it off from ST_SAT_SAFE units on when nobody of his side is near it. One who placed his in passing runs too, but not from a player's order.
 *
 *   ANY BOT whose guns are empty goes to the nearest Armory of his side (st_duty_rearm, 1, also with st_duty 0), within ST_REARM_FAR units, waits there
 *   for his rounds (st_loadout's restock, as a person's) and is given back; nearly empty (ST_REARM_LOW percent) he goes only when no enemy is near. A
 *   sixth of a side's bots at once, at least one. With no Armory in reach he goes on with his blade.
 *
 * WHO HAS THE BOT. A player's order, then a duty, then the AI commander. A duty never takes a bot a player has the say over (st_unit_person),
 * one in a vehicle or on its way to one, one on the last 1500 units of an attack, one alone on guard, one in a fight or badly hurt itself
 * (St_DutyTake). It holds a bot ST_DUTY_SECS seconds at most (a scout ST_SCOUT_OUT and back) and st_duty_share percent (never over 25) of a side's bots and soldiers at once,
 * those who wait included. Any other order ends it at once. st_duty_has(unit) says so to the others: st_aicmdr leaves such a unit alone.
 *
 * The bot walks by st_units' order alone (st_unit_order: MOVE to the place, HOLD for him who waits, RELEASE at the end); nothing here reaches into
 * rcbot or msscript. What it knows: its own side's people and things, and of the enemy only what the side sees (st_side_sees).
 *
 * THE NUMBERS. With st_duty_log 1 it also counts, with the duties on and with st_duty 0 alike, how long everybody who fell below ST_DUTY_HEAL_BELOW
 * percent stayed there and how it ended (whole again, dead), and the same for the vehicles, buildings and sentries: what the duties are measured by.
 *
 * st_duty 0 turns all but the way for rounds off (st_medic still heals who is within a bot Medic's reach). amx_st_duty prints who does what and the numbers of the map.
 *
 * ONLY IN STRATEGY: off an h9_st_ map there is no task. ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <tsm_api>
#include <st_api>
#include <st_dev>
#include <st_kits>
#include <h9_ai_sight>
#include <st_duty>
#include <st_side>
#include <tsfun>

#define PLUGIN  "ST Duty"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define DU_UNITS     128
#define DU_IDS       129       // players 1 to 128 (the loops go to maxplayers)
#define DU_ENTS      4097        // a duty is kept by entity: a bot's id, a soldier's edict
#define DU_FOES      128
#define DU_TASK_SIDE 83310       // + side: that side's turn (three or four sides)
#define DU_PLACES    64
#define DU_SIGHTS    96          // sightings kept a side
#define DU_NEW       2           // new duties a side and second
#define DU_FOE_NEAR  600.0       // enemies this near somebody count for him
#define DU_MATE_NEAR 700.0       // others of the side this near a guard's point
#define DU_WORK      0.2         // the torch's stroke
#define DU_REACH     96.0        // and how far a person's reaches
#define DU_STANDS    24.0        // a vehicle that moved less in a second stands
#define DU_EVENT     "events/h9_stwork.sc"
#define ST_TORCH_WEAPON 47
#define DU_STROKE    1           // iparam2: a stroke of the torch, drawn by the clients
#define DU_GUNS      45          // TS's weapons 1 to 44
#define DU_BRIDGES   8
#define DU_WORTHS    (ST_MAX_BUILDINGS + DU_PLACES + DU_BRIDGES)   // buildings, zones and bridges a sentry can guard
#define DU_GUNSAT    32          // sentries of a side looked at at once
#define DU_SOLID     -2          // the engine's CONTENTS_SOLID
#define DU_NODRAW    128         // EF_NODRAW: a soldier who rides
#define DU_TRACKS    (64 | 128)  // pev vuser2.y of a vehicle: its left, its right track is off (1 and 2 are the engine stalled and overheated)

// st_units' and st_build's newer natives, until every st_api.inc has them
#if !defined st_unit_person
native st_unit_person(unit);
#endif
#if !defined st_barracks_guard
native st_barracks_guard(ent);
#endif
native st_av_satchels(id);     // st_antiveh: the satchels he carries, 0 while they are off

new bool:g_on;
new g_event;
new g_maxplayers;
new bool:g_have_st = true, bool:g_have_tsm = true, bool:g_have_medic = true, bool:g_have_person = true, bool:g_have_guard = true;
new bool:g_have_busy = true, bool:g_have_sentry = true, bool:g_have_state = true, bool:g_have_av = true;
new g_cv_on, g_cv_share, g_cv_log, g_cv_range, g_cv_scout, g_cv_tower;

// by entity
new g_duty[DU_ENTS];              // ST_DUTY_*
new g_for[DU_ENTS];               // whom or what it is for: the patient, the vehicle, the building; he who waits: his Medic
new Float:g_since[DU_ENTS];
new g_left0[DU_ENTS];             // the target's health in percent when it began
new Float:g_told_at[DU_ENTS];     // when it was told its place, 0 not yet
new Float:g_told[DU_ENTS][3];
new Float:g_there_at[DU_ENTS];    // when it came within reach, 0 not yet
new Float:g_free_at[DU_ENTS];     // before this it gets no new duty
new g_block[DU_ENTS];             // what it could not reach, not again before
new Float:g_block_until[DU_ENTS];
new g_hp[DU_ENTS];                // its health at the last look, and when it last lost some
new Float:g_hurt_at[DU_ENTS];
new Float:g_was[DU_ENTS][3];      // a vehicle's place at the last look
new bool:g_stands[DU_ENTS];

// scouts, by player; the places worth a look, and when each side last had one of them in sight
new g_part[DU_IDS], Float:g_part_at[DU_IDS], bool:g_cloaked_once[DU_IDS];
new Float:g_place[DU_PLACES + 1][3], g_place_zone[DU_PLACES + 1], g_place_node[DU_PLACES + 1], g_place_base[DU_PLACES + 1], g_places;
new Float:g_looked[DU_PLACES + 1][ST_SIDES + 1];
new g_ai_place[ST_SIDES + 1], Float:g_ai_until[ST_SIDES + 1];   // where the AI commander has a scout on the way (st_duty_looked), until when that is so
new g_n_turned, g_n_home, g_n_seen;     // scouts that turned back before they looked; that came home; places looked at by one
new g_cover[ST_SIDES + 1], g_cover_of[ST_SIDES + 1];          // st_duty_log: places looked at within ST_SCOUT_OLD seconds, of how many looks
// where the side saw the enemy: a place, when last, how often, a vehicle or a man
new Float:g_sight[ST_SIDES + 1][DU_SIGHTS][3], Float:g_sight_at[ST_SIDES + 1][DU_SIGHTS], g_sight_n[ST_SIDES + 1][DU_SIGHTS], bool:g_sight_car[ST_SIDES + 1][DU_SIGHTS];
new g_sight_way[ST_SIDES + 1][DU_SIGHTS];   // ST_LW_* + 1 of a vehicle's spot, 0 not looked at yet (st_ai_mines)
new Float:g_lay[DU_IDS][3], Float:g_lay_yaw[DU_IDS], Float:g_lay_from[DU_IDS];   // an Engineer's spot, the sentry's facing, his work there begun at
new Float:g_lay_at[DU_IDS][3], g_lay_secs[DU_IDS];                               // where the sentry itself is to stand; how long he may take
new Float:g_gunat[DU_GUNSAT][3], g_gunats, Float:g_lay_look[DU_IDS];                 // the side's sentries, while the places are weighed; when an Engineer looks for a place again
new g_worth[DU_WORTHS], g_worths, Float:g_stood_at[DU_ENTS];                     // what each place is worth one; by sentry, since when it stands
new g_n_laid, g_n_stood, g_n_refused, g_n_packed, g_n_lifted;
new g_cv_lift, Float:g_lift_look[DU_IDS];
new g_cv_lay, g_cv_smax, g_cv_bmax;
// rounds, by bot: the most each gun had since he was armed, what is left (ST_RG_*), when he may go for more
new g_gun_most[DU_IDS][DU_GUNS], bool:g_had_gun[DU_IDS], g_rounds[DU_IDS], Float:g_rearm_at[DU_IDS], bool:g_rearmed[DU_IDS];
new g_cv_rearm, g_cv_arange, g_n_rearmed;
new g_charge[DU_IDS], bool:g_fired[DU_IDS];                   // the satchel an Engineer placed, and whether he has set it off
new g_cv_sat, g_n_placed, g_n_blown;
new g_known[ST_SIDES + 1], g_known_of[ST_SIDES + 1];          // and enemy buildings the side knows, of how many that stood

new g_only;                       // a test (amx_st_duty side <1|2>): only this side's bots have duties, 0 all
new bool:g_giving;                // this plugin gives the order: the end of the old one is no one else's doing

// a side as it is this second
new g_unit[DU_UNITS], g_units;
new Float:g_uo[DU_UNITS][3];
new Float:g_foe[DU_FOES][3], g_foes;

// the map's numbers: by duty
new g_n_begun[ST_DUTY_KINDS + 1], g_n_end[ST_DUTY_KINDS + 1][ST_DE_KINDS + 1], g_n_there[ST_DUTY_KINDS + 1], g_n_good[ST_DUTY_KINDS + 1];   // good: percent points of health put back
new Float:g_walk[ST_DUTY_KINDS + 1];
new g_n_people, g_n_soldiers, g_heals, g_healed_hp, g_most_held;
new g_n_lost[ST_DUTY_KINDS + 1], g_n_stuck[ST_DUTY_KINDS + 1];    // died before it was there; ran out of time or way before it was there
new g_n_kind[5];                  // duties that ended done: a bot, a soldier, a person healed; a vehicle, a building or sentry repaired
new g_told_sum;
new g_mend_no[4];                 // why an Engineer left a damaged thing alone, a look each: it drives, enemies there, Engineers enough, too far

// what waits for help (st_duty_log 1), duties or not: by entity since when it is badly hurt, 0 not; the sums a side: people and soldiers 0, things 1
new Float:g_bad_at[DU_ENTS];
new g_bad_side[DU_ENTS], g_bad_what[DU_ENTS];
new g_w_whole[ST_SIDES + 1][2], g_w_lost[ST_SIDES + 1][2];
new Float:g_w_secs[ST_SIDES + 1][2], Float:g_w_most[ST_SIDES + 1][2];
new Float:g_wait_log;
new Float:g_told_log;

new const g_dname[ST_DUTY_KINDS + 1][] = { "nothing", "heal", "mend", "wait", "scout", "mine", "sentry", "rearm", "satchel", "pack", "lift" };
new const g_ename[ST_DE_KINDS + 1][] = { "goes on", "done", "gone", "no charge", "time", "danger", "another order", "died", "no way" };

public plugin_natives()
{
	register_library("st_duty");
	register_native("st_duty_has", "nat_has");
	register_native("st_duty_unseen", "nat_unseen");
	register_native("st_duty_looked", "nat_looked");
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_unit_person"))
	{
		g_have_person = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_barracks_guard"))
	{
		g_have_guard = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_seat_busy"))
	{
		g_have_busy = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_sentry_", 10))
	{
		g_have_sentry = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_kit_gadget") || equal(name, "st_ai_bridge") || equal(name, "st_ai_on_way"))
	{
		return PLUGIN_HANDLED;   // no such kits, no bridge known, no ways to keep clear
	}
	if (equal(name, "st_medpack_", 11))
	{
		g_have_medic = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "ts_weaponstate"))
	{
		g_have_state = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_av_satchels"))
	{
		g_have_av = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "tsm_", 4))
	{
		g_have_tsm = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_", 3))
	{
		g_have_st = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_precache()
{
	new map[32];
	get_mapname(map, charsmax(map));
	g_on = equali(map, "h9_st_", 6) != 0;
	if (g_on)
	{
		g_event = engfunc(EngFunc_PrecacheEvent, 1, DU_EVENT);
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_maxplayers = get_maxplayers();
	g_cv_on    = register_cvar("st_duty",       "0");    // 1: bot Medics go to the wounded, bot Engineers to what is damaged; 0: off
	g_cv_share = register_cvar("st_duty_share", "25");   // percent of a side's bots and soldiers a duty may hold at once (at most 25)
	g_cv_log   = register_cvar("st_duty_log",   "0");    // 1: a line in the log for every duty that ends
	g_cv_scout = register_cvar("st_duty_scout", "0");    // 1: bot Recons scout where nobody of their side has looked for a while; 0: not
	g_cv_lift  = register_cvar("st_duty_lift",  "1");    // 1: with st_duty 1 and st_ai_mines 1 bot Engineers lift the enemy mines their side has seen; 0: not
	g_cv_lay   = register_cvar("st_duty_lay",   "0");    // 1: bot Engineers lay mines and stand sentries where the enemy comes; 0: not
	g_cv_rearm = register_cvar("st_duty_rearm", "1");    // 1: a bot whose guns are empty goes to an Armory of its side; 0: not. Also with st_duty 0
	g_cv_sat   = register_cvar("st_duty_satchel", "1");  // 1: bot Engineers carry their satchel to enemy vehicles and buildings (with st_duty 1 and st_satchel 1); 0: not
	register_concmd("amx_st_duty", "cmd_status", ADMIN_KICK, "[side <0|1|2>] - STRATEGY: who is out to heal or repair, and the map's numbers; side: a test, only that side has duties until the map ends (0: all)");
	if (g_on)
	{
		set_task(1.0, "think", _, _, _, "b");
		set_task(DU_WORK, "work", _, _, _, "b");
	}
}

public plugin_cfg()
{
	g_cv_range = get_cvar_pointer("st_medpack_range");
	g_cv_tower = get_cvar_pointer("st_tower_range");
	g_cv_smax = get_cvar_pointer("st_eng_turret_max");
	g_cv_bmax = get_cvar_pointer("st_sentry_bots_max");
	g_cv_arange = get_cvar_pointer("st_loadout_armory_range");
}

/// The mode is played now, duties or not.
bool:playing()
{
	return g_on && g_have_st && g_have_tsm && st_active() && st_phase() == ST_PHASE_PLAY;
}

/// The duties, all but the way for rounds.
bool:active()
{
	return playing() && get_pcvar_num(g_cv_on) > 0;
}

bool:rearms()
{
	return playing() && g_have_state && get_pcvar_num(g_cv_rearm) > 0;
}

/* ---- what is where ------------------------------------------------------------------------------------------------ */

Float:flat(const Float:a[3], const Float:b[3])
{
	return floatsqroot((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]));
}

/// A player's or soldier's health in percent of his own; 0 when he is dead.
body_left(e)
{
	new Float:hp, Float:most;
	pev(e, pev_health, hp);
	if (hp <= 0.0 || pev(e, pev_deadflag) != DEAD_NO)
	{
		return 0;
	}
	if (e <= g_maxplayers)
	{
		most = float(tsm_class_hp(e));
	}
	else
	{
		pev(e, pev_max_health, most);
	}
	if (most <= 0.0)
	{
		most = 100.0;
	}
	return max(floatround(hp * 100.0 / most, floatround_floor), 1);
}

/// A living unit or player of the side: whom a Medic may be sent to.
bool:patient(e, side)
{
	if (e < 1 || e >= DU_ENTS)
	{
		return false;
	}
	if (e <= g_maxplayers)
	{
		new mech = tsm_class_of_perk(TSM_PERK_MECH);
		return is_user_connected(e) && is_user_alive(e) && st_side(e) == side && !st_vehicle_seat(e) && (mech <= 0 || tsm_class_of(e) != mech);
	}
	if (!pev_valid(e) || pev(e, pev_team) != side || (pev(e, pev_effects) & DU_NODRAW))
	{
		return false;
	}
	new mark[16];
	pev(e, pev_noise1, mark, charsmax(mark));
	return equal(mark, "ms_guard") && body_left(e) > 0;
}

/// Whether it fights: it shoots now, or lost health within three seconds.
bool:fights(e, Float:now)
{
	if (now - g_hurt_at[e] < 3.0 && g_hurt_at[e] > 0.0)
	{
		return true;
	}
	if (e <= g_maxplayers)
	{
		return (pev(e, pev_button) & IN_ATTACK) != 0;
	}
	new foe = pev(e, pev_enemy);
	return foe > 0 && pev_valid(foe) && pev(foe, pev_deadflag) == DEAD_NO;
}

/// Whether a player has the say over a unit. Where st_units cannot say so, every order on a side with a person in command counts as his.
bool:persons(e, side, order)
{
	if (g_have_person)
	{
		new who = st_unit_person(e);
		if (g_have_person)   // the first call of a native that is missing says so (native_filter)
		{
			return who != 0;
		}
	}
	return order != ST_ORDER_NONE && !st_ai_commander(side);
}

/// The nearest point of a thing's box to a place, `out` units off it, at its foot.
box_near(ent, const Float:from[3], Float:off, Float:at[3])
{
	new Float:lo[3], Float:hi[3];
	pev(ent, pev_absmin, lo);
	pev(ent, pev_absmax, hi);
	at[0] = floatclamp(from[0], lo[0] - off, hi[0] + off);
	at[1] = floatclamp(from[1], lo[1] - off, hi[1] + off);
	at[2] = floatclamp(from[2], lo[2] + 20.0, hi[2]);
}

/// The enemies the side sees now: players and, where st_radar knows them, soldiers.
look_foes(side)
{
	g_foes = 0;
	for (new p = 1; p <= g_maxplayers && g_foes < DU_FOES; p++)
	{
		if (is_user_connected(p) && is_user_alive(p) && St_IsFoe(side, st_side(p)) && st_side_sees(side, p))
		{
			pev(p, pev_origin, g_foe[g_foes++]);
		}
	}
	new list[DU_UNITS];
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		new n = st_units_list(foe, list, sizeof list, ST_UNIT_SOLDIER);
		for (new i = 0; i < n && g_foes < DU_FOES; i++)
		{
			if (pev_valid(list[i]) && st_side_sees(side, list[i]))
			{
				pev(list[i], pev_origin, g_foe[g_foes++]);
			}
		}
	}
}

foes_near(const Float:at[3])
{
	new n = 0;
	for (new i = 0; i < g_foes; i++)
	{
		if (get_distance_f(at, g_foe[i]) <= DU_FOE_NEAR)
		{
			n++;
		}
	}
	return n;
}

/// Others of the side near a place.
mates_near(e, const Float:at[3])
{
	new n = 0;
	for (new i = 0; i < g_units; i++)
	{
		if (g_unit[i] != e && get_distance_f(at, g_uo[i]) <= DU_MATE_NEAR)
		{
			n++;
		}
	}
	return n;
}

/// A vehicle, building or sentry to repair, as it is: whether it stands on the side, its health in percent, a track off, somebody in it.
bool:thing(ent, side, &left, &bool:track, &bool:crewed)
{
	left = 0;
	track = false;
	crewed = false;
	if (ent <= g_maxplayers || ent >= DU_ENTS || !pev_valid(ent) || pev(ent, pev_team) != side)
	{
		return false;
	}
	new h = st_vehicle_of(ent), Float:hp, Float:most;
	if (h)
	{
		new e, type, vs, bool:alive, crew;
		if (!st_vehicle_info(h, e, type, vs, alive, crew, hp, most) || !alive || vs != side || e != ent)
		{
			return false;
		}
		new Float:v[3];
		pev(ent, pev_vuser2, v);
		track = (floatround(v[1]) & DU_TRACKS) != 0 && type != ST_VEH_WALKER;
		crewed = crew != 0;
	}
	else
	{
		pev(ent, pev_health, hp);
		pev(ent, pev_max_health, most);
	}
	if (hp <= 0.0 || most <= 0.0)
	{
		return false;
	}
	left = max(floatround(hp * 100.0 / most, floatround_floor), 1);
	return true;
}

/* ---- a duty ------------------------------------------------------------------------------------------------------- */

give(e, order, const Float:at[3])
{
	g_giving = true;
	new got = st_unit_order(e, order, at);
	g_giving = false;
	return got == ST_ORDER_GIVEN;
}

begin(e, duty, what, left, Float:now)
{
	g_duty[e] = duty;
	g_for[e] = what;
	g_since[e] = now;
	g_left0[e] = left;
	g_told_at[e] = 0.0;
	g_there_at[e] = 0.0;
	if (duty == ST_DUTY_SCOUT || duty == ST_DUTY_SATCHEL)
	{
		g_part[e] = ST_SP_OUT;
		g_part_at[e] = now;
		g_cloaked_once[e] = false;
	}
	g_n_begun[duty]++;
}

/// A duty is over. let_go: the unit is given back (not when another order has it already).
over(e, why, bool:let_go, Float:now, left = 0)
{
	new duty = g_duty[e], what = g_for[e];
	if (duty == ST_DUTY_NONE)
	{
		return;
	}
	g_duty[e] = ST_DUTY_NONE;
	g_for[e] = 0;
	g_free_at[e] = now + float(ST_DUTY_GAP);
	g_n_end[duty][why]++;
	if (duty != ST_DUTY_WAIT)
	{
		if (duty == ST_DUTY_REARM)
		{
			g_rearm_at[e] = now + float(ST_REARM_GAP);
			g_n_rearmed += why == ST_DE_DONE ? 1 : 0;
		}
		if (duty == ST_DUTY_SATCHEL && g_part[e] == ST_SP_OUT && why != ST_DE_TAKEN)
		{
			g_block[e] = what;   // it came to nothing there: not the same thing again at once
			g_block_until[e] = now + float(ST_DUTY_BLOCK);
		}
		if (g_there_at[e] <= 0.0 && (duty < ST_DUTY_MINE || duty == ST_DUTY_REARM) && (why == ST_DE_TIME || why == ST_DE_NOWAY))
		{
			g_block[e] = what;
			g_block_until[e] = now + float(ST_DUTY_BLOCK);
		}
		g_n_good[duty] += max(left - g_left0[e], 0);
		if (g_there_at[e] <= 0.0)
		{
			g_n_lost[duty] += why == ST_DE_DIED ? 1 : 0;
			g_n_stuck[duty] += (why == ST_DE_TIME || why == ST_DE_NOWAY) ? 1 : 0;
		}
		if (why == ST_DE_DONE && duty < ST_DUTY_SCOUT)
		{
			new k = duty == ST_DUTY_MEND ? (st_vehicle_of(what) ? 3 : 4) : (what > g_maxplayers ? 1 : (is_user_bot(what) ? 0 : 2));
			g_n_kind[k]++;
		}
		if (get_pcvar_num(g_cv_log))
		{
			log_amx("[ST DUTY] unit %d side %d %s %d: %s after %.1f s, %s, %d%% to %d%%.", e, side_of(e), g_dname[duty], what, g_ename[why], now - g_since[e],
				g_there_at[e] > 0.0 ? "was there" : "never there", g_left0[e], left);
		}
		for (new i = 1; i < DU_ENTS; i++)
		{
			if (g_duty[i] == ST_DUTY_WAIT && g_for[i] == e)
			{
				over(i, why, true, now);   // his patient need wait no longer
			}
		}
	}
	if (let_go)
	{
		new side, order, groups, Float:pt[3];
		if (st_unit_info(e, side, order, pt, groups) && (order == ST_ORDER_MOVE || order == ST_ORDER_HOLD) && !persons_now(e))
		{
			give(e, ST_ORDER_RELEASE, pt);
		}
	}
}

/// A player's order has it since (st_units says it; without that native no player's order reaches a unit a duty holds unseen).
bool:persons_now(e)
{
	return g_have_person && st_unit_person(e) != 0;
}

side_of(e)
{
	return e <= g_maxplayers ? st_side(e) : pev(e, pev_team);
}

/// How far a Medic or Engineer still is from being able to work: 0 within reach. at: where he should stand.
Float:way_left(e, Float:at[3], bool:mark)
{
	new Float:o[3], t = g_for[e];
	pev(e, pev_origin, o);
	if (g_duty[e] == ST_DUTY_HEAL)
	{
		new Float:p[3];
		pev(t, pev_origin, p);
		at[0] = p[0];
		at[1] = p[1];
		at[2] = p[2];
		new Float:d = get_distance_f(o, p);
		if (mark && d > 1.0)
		{
			// a little past him, where nothing is in the way: a bot stops up to 96 units short of its point, the medpack reaches 80
			new Float:past[3], Float:frac;
			past[0] = p[0] + (p[0] - o[0]) * 34.0 / d;
			past[1] = p[1] + (p[1] - o[1]) * 34.0 / d;
			past[2] = p[2];
			engfunc(EngFunc_TraceLine, p, past, IGNORE_MONSTERS, t, 0);
			get_tr2(0, TR_flFraction, frac);
			if (frac >= 1.0)
			{
				at[0] = past[0];
				at[1] = past[1];
			}
		}
		new Float:reach = g_cv_range ? get_pcvar_float(g_cv_range) : 80.0;
		return d <= reach ? 0.0 : d;
	}
	new Float:edge[3];
	box_near(t, o, 0.0, edge);
	new Float:d = flat(o, edge);
	box_near(t, o, 12.0, at);
	return (d <= DU_REACH && floatabs(o[2] - edge[2]) <= 100.0) ? 0.0 : floatmax(d, 1.0);
}

/// One duty, looked at once a second.
go_on(e, Float:now)
{
	new side = side_of(e), t = g_for[e], left = 0, bool:track, bool:crewed, bool:there, charges = 1, bool:working;
	new secs = floatround(now - g_since[e], floatround_floor);
	if (g_duty[e] == ST_DUTY_WAIT)
	{
		new Float:a[3], Float:b[3];
		there = t >= 1 && t <= g_maxplayers && is_user_alive(t) && g_duty[t] == ST_DUTY_HEAL && g_for[t] == e;
		if (there)
		{
			pev(e, pev_origin, a);
			pev(t, pev_origin, b);
			there = get_distance_f(a, b) < 600.0;
		}
		if (!there || secs >= ST_DUTY_WAIT_SECS)
		{
			over(e, there ? ST_DE_TIME : ST_DE_GONE, true, now);
		}
		return;
	}
	if (e <= g_maxplayers && st_vehicle_seat(e))
	{
		over(e, ST_DE_TAKEN, false, now);
		return;
	}
	if (g_duty[e] == ST_DUTY_SCOUT)
	{
		scout_on(e, side, t, now);
		return;
	}
	if (g_duty[e] == ST_DUTY_MINE || g_duty[e] == ST_DUTY_SENTRY)
	{
		lay_on(e, side, now);
		return;
	}
	if (g_duty[e] == ST_DUTY_PACK)
	{
		pack_on(e, t, now);
		return;
	}
	if (g_duty[e] == ST_DUTY_LIFT)
	{
		lift_on(e, side, t, now);
		return;
	}
	if (g_duty[e] == ST_DUTY_REARM)
	{
		rearm_on(e, side, t, now);
		return;
	}
	if (g_duty[e] == ST_DUTY_SATCHEL)
	{
		satchel_on(e, side, t, now);
		return;
	}
	if (g_duty[e] == ST_DUTY_HEAL)
	{
		there = patient(t, side);
		left = there ? body_left(t) : 0;
		charges = g_have_medic ? st_medpack_charges(e) : 0;
	}
	else
	{
		there = thing(t, side, left, track, crewed);
		if (there && st_vehicle_of(t) && !g_stands[t])
		{
			there = false;   // it drove off
		}
	}
	new Float:at[3], Float:d = 0.0;
	if (there)
	{
		d = way_left(e, at, true);
		if (d <= 0.0 && g_there_at[e] <= 0.0)
		{
			g_there_at[e] = now;
			g_n_there[g_duty[e]]++;
			g_walk[g_duty[e]] += now - g_since[e];
		}
		working = d <= 0.0;
	}
	new why = St_DutyEnd(g_duty[e], there, left, track, charges, working && (g_duty[e] == ST_DUTY_MEND || charges > 0), there ? foes_near(at) : 0, secs);
	if (why != ST_DE_GOES_ON)
	{
		over(e, why, true, now, left);
		return;
	}
	new us, order, groups, Float:pt[3];
	if (!st_unit_info(e, us, order, pt, groups))
	{
		over(e, ST_DE_DIED, false, now, left);
		return;
	}
	if (St_DutyTell(g_told_at[e] > 0.0, floatround(d), floatround(flat(at, g_told[e])), floatround((now - g_told_at[e]) * 10.0),
		order == ST_ORDER_HOLD || order == ST_ORDER_NONE, d <= 0.0))
	{
		if (!give(e, ST_ORDER_MOVE, at))
		{
			over(e, ST_DE_NOWAY, false, now, left);
			return;
		}
		g_told_at[e] = now;
		g_told[e][0] = at[0];
		g_told[e][1] = at[1];
		g_told[e][2] = at[2];
	}
	if (g_duty[e] == ST_DUTY_HEAL)
	{
		stand_still(e, t, side, now);
	}
}

/* ---- rounds from an Armory --------------------------------------------------------------------------------------- */

/// A gun that fires rounds: no hands, grenade, blade, flag, mining laser or rocket launcher (its rocket is bought, not restocked).
bool:is_gun(w)
{
	return w >= 1 && w < DU_GUNS && w != 24 && w != 25 && w != 29 && w != 34 && w != 35 && w != 38 && w != 41;
}

/// Once a second: how many rounds each bot has left.
look_rounds()
{
	new mech = tsm_class_of_perk(TSM_PERK_MECH);
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!is_user_connected(p) || !is_user_bot(p))
		{
			continue;
		}
		if (!is_user_alive(p) || (mech > 0 && tsm_class_of(p) == mech))
		{
			rounds_new(p);
			continue;
		}
		new guns = 0, low = 0, empty = 0, info[TSWS_SIZE];
		for (new w = 1; w < DU_GUNS; w++)
		{
			if (!is_gun(w) || !ts_weaponstate(p, w, info))
			{
				if (!g_have_state)
				{
					return;
				}
				continue;
			}
			new left = max(info[TSWS_CLIP], 0) + max(info[TSWS_RESERVE], 0);
			g_gun_most[p][w] = max(g_gun_most[p][w], left);
			if (g_gun_most[p][w] <= 0)
			{
				continue;   // one that never had a round is no gun to go for rounds with
			}
			guns++;
			g_had_gun[p] = true;
			switch (St_GunLow(left, g_gun_most[p][w]))
			{
				case ST_RG_LOW: low++;
				case ST_RG_EMPTY: empty++;
			}
		}
		g_rounds[p] = St_RoundsLeft(guns, low, empty, g_had_gun[p]);
	}
}

/// Whether a bot of the side looked at is short of rounds or on his way for some.
bool:rounds_short(side)
{
	for (new i = 0; i < g_units; i++)
	{
		if (g_unit[i] <= g_maxplayers && g_rounds[g_unit[i]] != ST_RG_FULL)
		{
			return true;
		}
	}
	return at_side(side, ST_DUTY_REARM) > 0;
}

/// Armed anew, or dead: what he had before counts no more.
rounds_new(id)
{
	arrayset(g_gun_most[id], 0, DU_GUNS);
	g_had_gun[id] = false;
	g_rounds[id] = ST_RG_FULL;
}

/// st_loadout armed him again: an Armory's restock, or a new kit.
public st_rearmed(id)
{
	if (id < 1 || id >= DU_IDS)
	{
		return;
	}
	rounds_new(id);
	g_rearmed[id] = true;
}

/// An Armory of the side that stands and works.
bool:armory(ent, side)
{
	if (ent <= g_maxplayers || !pev_valid(ent))
	{
		return false;
	}
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, be, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, be, kind, alive, ready) && be == ent)
		{
			return alive && ready && bs == side && kind == ST_BLD_ARMORY;
		}
	}
	return false;
}

/// The Armory a bot goes to for rounds: 0 none.
find_armory(e, side, Float:now)
{
	new Float:o[3], Float:p[3], best = 0, bests = -1;
	pev(e, pev_origin, o);
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, bs, ent, kind, alive, ready) || !alive || !ready || bs != side || kind != ST_BLD_ARMORY || !pev_valid(ent)
			|| (g_block[e] == ent && now < g_block_until[e]))
		{
			continue;
		}
		pev(ent, pev_origin, p);
		new s = St_RearmWorth(floatround(get_distance_f(o, p)), foes_near(p));
		if (s >= 0 && (best == 0 || s < bests))
		{
			best = ent;
			bests = s;
		}
	}
	return best;
}

/// Whether a bot goes for rounds now, and to which Armory: 0 not.
rearm_take(e, side, Float:now)
{
	new us, order, groups, Float:pt[3], Float:o[3];
	if (g_rounds[e] == ST_RG_FULL || now < g_rearm_at[e] || !is_user_alive(e) || !st_unit_info(e, us, order, pt, groups) || (g_have_busy && st_seat_busy(e)))
	{
		return 0;
	}
	pev(e, pev_origin, o);
	if (St_RearmTake(g_rounds[e], g_duty[e] != ST_DUTY_NONE, persons(e, side, order), st_vehicle_seat(e) != 0, fights(e, now), foes_near(o), order,
		order == ST_ORDER_NONE ? 0 : floatround(flat(o, pt)), order == ST_ORDER_NONE ? 1 : mates_near(e, pt)) != ST_DT_OK)
	{
		return 0;
	}
	return find_armory(e, side, now);
}

/// Once a second for the side looked at: one more of its bots goes for rounds, the empty before the nearly empty.
rearm_new(side, Float:now)
{
	new bots = 0;
	for (new i = 0; i < g_units; i++)
	{
		bots += g_unit[i] <= g_maxplayers ? 1 : 0;
	}
	if (!bots || at_side(side, ST_DUTY_REARM) >= St_RearmMost(bots))
	{
		return;
	}
	for (new want = ST_RG_EMPTY; want >= ST_RG_LOW; want--)
	{
		for (new i = 0; i < g_units; i++)
		{
			new e = g_unit[(i + floatround(now)) % g_units];
			if (e > g_maxplayers || g_rounds[e] != want)
			{
				continue;
			}
			new what = rearm_take(e, side, now);
			if (what)
			{
				g_rearmed[e] = false;
				begin(e, ST_DUTY_REARM, what, 0, now);
				go_on(e, now);
				return;
			}
		}
	}
}

/// On his way for rounds, or at the Armory, once a second.
rearm_on(e, side, t, Float:now)
{
	new bool:there = armory(t, side), bool:at_it = g_there_at[e] > 0.0, Float:o[3], Float:p[3], Float:at[3];
	pev(e, pev_origin, o);
	if (there)
	{
		pev(t, pev_origin, p);
		box_near(t, o, 12.0, at);
	}
	new why = St_RearmEnd(there, g_rearmed[e] || g_rounds[e] == ST_RG_FULL, there ? foes_near(p) : 0, at_it,
		floatround(now - (at_it ? g_there_at[e] : g_since[e]), floatround_floor));
	if (why != ST_DE_GOES_ON)
	{
		over(e, why, true, now);
		return;
	}
	new Float:reach = (g_cv_arange ? get_pcvar_float(g_cv_arange) : 256.0) - 16.0;
	if (get_distance_f(o, p) <= reach)
	{
		if (!at_it)
		{
			g_there_at[e] = now;
			g_n_there[ST_DUTY_REARM]++;
			g_walk[ST_DUTY_REARM] += now - g_since[e];
			if (!give(e, ST_ORDER_HOLD, o))
			{
				over(e, ST_DE_NOWAY, false, now);
			}
		}
		return;
	}
	new us, order, groups, Float:pt[3];
	if (!st_unit_info(e, us, order, pt, groups))
	{
		over(e, ST_DE_DIED, false, now);
		return;
	}
	if (St_DutyTell(g_told_at[e] > 0.0, floatround(flat(o, at)), 0, floatround((now - g_told_at[e]) * 10.0), order == ST_ORDER_HOLD || order == ST_ORDER_NONE, false))
	{
		if (!give(e, ST_ORDER_MOVE, at))
		{
			over(e, ST_DE_NOWAY, false, now);
			return;
		}
		g_told_at[e] = now;
	}
}

/* ---- scouts ------------------------------------------------------------------------------------------------------ */

/// The places of the map worth a look: the zones, the ore nodes, the bases. Everybody can read them off the map.
places_read()
{
	new name[32], Float:o[3], Float:f1, Float:f2, a, b;
	g_places = 0;
	for (new z = 1; z <= st_zone_count() && g_places < DU_PLACES; z++)
	{
		if (st_zone_info(z, name, charsmax(name), o, f1, f2, a, b))
		{
			place_add(o, z, 0, 0);
		}
	}
	for (new n = 1; n <= st_node_count() && g_places < DU_PLACES; n++)
	{
		if (st_node_info(n, o, f1, a, b, name, charsmax(name)))
		{
			place_add(o, 0, n, 0);
		}
	}
	for (new side = 1; side <= St_Sides() && g_places < DU_PLACES; side++)
	{
		new Float:yaw, Float:barracks[4];
		if (st_base_info(side, o, yaw, barracks, f1))
		{
			place_add(o, 0, 0, side);
		}
	}
}

place_add(const Float:o[3], zone, node, base)
{
	for (new i = 1; i <= g_places; i++)
	{
		if (get_distance_f(o, g_place[i]) < 700.0)
		{
			return;   // the same place under another name
		}
	}
	new Float:now = get_gametime();
	g_places++;
	g_place[g_places][0] = o[0];
	g_place[g_places][1] = o[1];
	g_place[g_places][2] = o[2];
	g_place_zone[g_places] = zone;
	g_place_node[g_places] = node;
	g_place_base[g_places] = base;
	for (new side = 1; side <= St_Sides(); side++)
	{
		g_looked[g_places][side] = now;
	}
}

/// Whether a clear line runs from somebody's eye to a man's height over a place.
bool:view_of(e, const Float:at[3])
{
	new Float:eye[3], Float:ofs[3], Float:to[3], Float:frac;
	pev(e, pev_origin, eye);
	pev(e, pev_view_ofs, ofs);
	eye[0] += ofs[0];
	eye[1] += ofs[1];
	eye[2] += ofs[2];
	to[0] = at[0];
	to[1] = at[1];
	to[2] = at[2] + 48.0;
	engfunc(EngFunc_TraceLine, eye, to, IGNORE_MONSTERS, e, 0);
	get_tr2(0, TR_flFraction, frac);
	return frac >= 0.97;
}

/// Once a second for the side looked at: the places somebody of it has in sight.
places_look(side, Float:now)
{
	new Float:sight = H9_SightOf(), Float:reach = float(ST_SCOUT_VIEW);
	if (sight > 0.0 && sight < reach)
	{
		reach = sight;
	}
	for (new i = 1; i <= g_places; i++)
	{
		if (now - g_looked[i][side] < 4.0 && now >= g_looked[i][side])
		{
			continue;   // looked at just now
		}
		new bool:seen = false;
		for (new k = -g_maxplayers; k < g_units && !seen; k++)
		{
			new e = k < 0 ? -k : g_unit[k];
			if (k < 0 ? (!is_user_connected(e) || !is_user_alive(e) || st_side(e) != side) : (e <= g_maxplayers || !pev_valid(e)))
			{
				continue;   // the bots are among the players
			}
			new Float:o[3];
			pev(e, pev_origin, o);
			seen = get_distance_f(o, g_place[i]) <= reach && view_of(e, g_place[i]);
		}
		if (seen)
		{
			g_looked[i][side] = now;
		}
	}
}

/// Enemy MG towers and sentries the side knows of that reach a place.
towers_near(side, const Float:at[3])
{
	new n = 0, Float:reach = (g_cv_tower ? get_pcvar_float(g_cv_tower) : 1500.0) + 100.0, Float:o[3];
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && alive && St_IsFoe(side, bs) && (kind == ST_BLD_MG_TOWER || kind == ST_BLD_SENTRY) && pev_valid(ent)
			&& st_side_knows_building(side, b))
		{
			pev(ent, pev_origin, o);
			n += get_distance_f(o, at) <= reach ? 1 : 0;
		}
	}
	return n;
}

/// The place a Recon goes to look at, 0 none.
find_place(e, side, Float:now)
{
	new Float:o[3], best = 0, bests = -1, scouts = 0;
	new us, order, groups, Float:pt[3];
	if (!st_unit_info(e, us, order, pt, groups) || !St_ScoutFree(order))
	{
		return 0;
	}
	for (new p = 1; p <= g_maxplayers; p++)
	{
		scouts += g_duty[p] == ST_DUTY_SCOUT && is_user_connected(p) && st_side(p) == side ? 1 : 0;
	}
	if (scouts >= ST_SCOUT_MOST)
	{
		return 0;
	}
	pev(e, pev_origin, o);
	for (new i = 1; i <= g_places; i++)
	{
		new age = floatround(now - g_looked[i][side]), owner = g_place_zone[i] ? st_zone_owner(g_place_zone[i]) : (g_place_node[i] ? st_node_owner(g_place_node[i]) : g_place_base[i]);
		if (age < ST_SCOUT_OLD || owner == side || (g_block[e] == i && now < g_block_until[e]) || (g_ai_place[side] == i && now < g_ai_until[side]))
		{
			continue;
		}
		new s = St_ScoutWorth(age, floatround(flat(o, g_place[i])), foes_near(g_place[i]), towers_near(side, g_place[i]), St_IsFoe(side, owner), at_it(i, ST_DUTY_SCOUT));
		if (s > bests)
		{
			best = i;
			bests = s;
		}
	}
	return best;
}

/// The nearest thing of his own side: a building, a zone it holds, else the base. Its distance, below 0 none.
Float:home_of(e, side, Float:at[3])
{
	new Float:o[3], Float:p[3], Float:best = -1.0, Float:d;
	pev(e, pev_origin, o);
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && alive && bs == side && pev_valid(ent))
		{
			box_near(ent, o, 60.0, p);
			d = flat(o, p);
			if (best < 0.0 || d < best)
			{
				best = d;
				at[0] = p[0];
				at[1] = p[1];
				at[2] = p[2];
			}
		}
	}
	for (new i = 1; i <= g_places; i++)
	{
		if ((g_place_zone[i] && st_zone_owner(g_place_zone[i]) == side) || g_place_base[i] == side)
		{
			d = flat(o, g_place[i]);
			if (best < 0.0 || d < best)
			{
				best = d;
				at[0] = g_place[i][0];
				at[1] = g_place[i][1];
				at[2] = g_place[i][2];
			}
		}
	}
	return best;
}

/// He puts his cloak on, by a person's words and rules (ts_matchmode's .cloak).
cloak(e)
{
	if (!g_cloaked_once[e])
	{
		g_cloaked_once[e] = true;
		amxclient_cmd(e, "say", ".cloak");
	}
}

/// A scout's trip, looked at once a second.
scout_on(e, side, place, Float:now)
{
	new Float:o[3], Float:at[3], Float:d, part = g_part[e], secs = floatround(now - g_part_at[e], floatround_floor);
	if (place < 1 || place > g_places)
	{
		over(e, ST_DE_GONE, true, now);
		return;
	}
	pev(e, pev_origin, o);
	if (part == ST_SP_BACK)
	{
		d = home_of(e, side, at);
		if (d < 0.0 || secs >= ST_SCOUT_BACK)
		{
			over(e, ST_DE_TIME, true, now);
			return;
		}
	}
	else
	{
		at[0] = g_place[place][0];
		at[1] = g_place[place][1];
		at[2] = g_place[place][2];
		d = flat(o, at);
		if (d <= float(ST_SCOUT_CLOAK))
		{
			cloak(e);
		}
	}
	new next = St_ScoutStep(part, floatround(d), part != ST_SP_BACK && d <= float(ST_SCOUT_VIEW) && view_of(e, at), body_left(e), g_hurt_at[e] > g_since[e],
		foes_near(o), secs);
	if (next == ST_SP_DONE)
	{
		g_n_home++;
		over(e, ST_DE_DONE, true, now);
		return;
	}
	if (next != part)
	{
		g_part[e] = next;
		g_part_at[e] = now;
		g_told_at[e] = 0.0;
		if (next == ST_SP_LOOK)
		{
			g_there_at[e] = now;
			g_n_there[ST_DUTY_SCOUT]++;
			g_n_seen++;
			g_walk[ST_DUTY_SCOUT] += now - g_since[e];
			g_looked[place][side] = now;
			if (!give(e, ST_ORDER_HOLD, o))
			{
				over(e, ST_DE_NOWAY, false, now);
			}
			return;
		}
		if (part == ST_SP_OUT)
		{
			g_n_turned++;
			if (secs < ST_SCOUT_OUT)
			{
				cloak(e);   // the enemy found him
			}
			else
			{
				g_block[e] = place;
				g_block_until[e] = now + 180.0;
			}
		}
		d = home_of(e, side, at);
	}
	if (next == ST_SP_LOOK)
	{
		return;
	}
	new us, order, groups, Float:pt[3];
	if (!st_unit_info(e, us, order, pt, groups))
	{
		over(e, ST_DE_DIED, false, now);
		return;
	}
	if (St_DutyTell(g_told_at[e] > 0.0, floatround(d), floatround(flat(at, g_told[e])), floatround((now - g_told_at[e]) * 10.0),
		order == ST_ORDER_HOLD || order == ST_ORDER_NONE, false))
	{
		if (!give(e, ST_ORDER_MOVE, at))
		{
			over(e, ST_DE_NOWAY, false, now);
			return;
		}
		g_told_at[e] = now;
		g_told[e][0] = at[0];
		g_told[e][1] = at[1];
		g_told[e][2] = at[2];
	}
}

/* ---- mines and sentries -------------------------------------------------------------------------------------------- */

/// One enemy in sight, a man or a vehicle on the ground: his place is remembered.
sighting(side, const Float:at[3], bool:car, Float:now)
{
	new slot = 0, Float:oldest = now + 1.0;
	for (new i = 0; i < DU_SIGHTS; i++)
	{
		if (g_sight_n[side][i] && g_sight_car[side][i] == car && get_distance_f(g_sight[side][i], at) < 250.0)
		{
			if (now - g_sight_at[side][i] > 10.0)
			{
				g_sight_n[side][i]++;   // another time, not the same one standing there
			}
			g_sight_at[side][i] = now;
			return;
		}
		new Float:t = g_sight_n[side][i] ? g_sight_at[side][i] : -1.0;
		if (t < oldest)
		{
			oldest = t;
			slot = i;
		}
	}
	g_sight[side][slot][0] = at[0];
	g_sight[side][slot][1] = at[1];
	g_sight[side][slot][2] = at[2];
	g_sight_at[side][slot] = now;
	g_sight_n[side][slot] = 1;
	g_sight_car[side][slot] = car;
	g_sight_way[side][slot] = 0;
}

/// Once a second for the side looked at: the enemies it sees (st_side_sees, st_side_sees_vehicle: no others).
sightings(side, Float:now)
{
	for (new i = 0; i < g_foes; i++)
	{
		sighting(side, g_foe[i], false, now);
	}
	for (new h = 1; h <= ST_VEH_MAX; h++)
	{
		new ent, type, vs, bool:alive, crew, Float:hp, Float:most, Float:o[3];
		if (st_vehicle_info(h, ent, type, vs, alive, crew, hp, most) && alive && St_IsFoe(side, vs) && type != ST_VEH_HELI && type != ST_VEH_GUNSHIP && type != ST_VEH_VTOL
			&& pev_valid(ent) && st_side_sees_vehicle(side, h))
		{
			pev(ent, pev_origin, o);
			sighting(side, o, true, now);
		}
	}
}

/// How far a place is from the nearest thing of the side.
Float:ours_near(side, const Float:at[3])
{
	new Float:best = 99999.0, Float:o[3];
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && alive && bs == side && pev_valid(ent))
		{
			pev(ent, pev_origin, o);
			best = floatmin(best, flat(o, at));
		}
	}
	for (new i = 1; i <= g_places; i++)
	{
		if ((g_place_zone[i] && st_zone_owner(g_place_zone[i]) == side) || g_place_base[i] == side)
		{
			best = floatmin(best, flat(g_place[i], at));
		}
	}
	return best;
}

/// The nearest mine of the side's own (another side's is not known to it), and how many of its own lie about.
Float:mines_near(side, const Float:at[3], &count)
{
	new e = -1, Float:best = 99999.0, Float:o[3];
	count = 0;
	while ((e = engfunc(EngFunc_FindEntityByString, e, "classname", "st_mine")) > 0)
	{
		if (pev(e, pev_team) == side)
		{
			count++;
			pev(e, pev_origin, o);
			best = floatmin(best, get_distance_f(o, at));
		}
	}
	return best;
}

bool:in_a_base(const Float:at[3])
{
	for (new side = 1; side <= St_Sides(); side++)
	{
		new Float:o[3], Float:yaw, Float:barracks[4], Float:radius;
		if (st_base_info(side, o, yaw, barracks, radius) && get_distance_f(o, at) < (radius > 0.0 ? radius : 1200.0) + 60.0)
		{
			return true;
		}
	}
	return false;
}

/// What a spot where a vehicle was seen lies on: a bridge (of anybody's), a road or a railway, neither. Looked at once for each spot.
way_at(side, i)
{
	if (!g_sight_way[side][i])
	{
		new Float:at[3], Float:yaw, way = ST_LW_NONE;
		for (new n = 1; n <= DU_BRIDGES && way == ST_LW_NONE && st_ai_bridge(n, at, yaw); n++)
		{
			way = get_distance_f(at, g_sight[side][i]) < 700.0 ? ST_LW_BRIDGE : ST_LW_NONE;
		}
		if (way == ST_LW_NONE && lay_road(g_sight[side][i]))
		{
			way = ST_LW_ROAD;
		}
		g_sight_way[side][i] = way + 1;
	}
	new way = g_sight_way[side][i] - 1;
	return way == ST_LW_BRIDGE && !bridge_ours(side, g_sight[side][i]) ? ST_LW_NONE : way;
}

/// Whether an Engineer has a mine to lay, and where (g_lay).
bool:find_mine(e, side, Float:now)
{
	if (!st_research_done(side, ST_RES_MINES))
	{
		return false;
	}
	new Float:o[3], bests = -1, best = -1, count, at_work = 0;
	pev(e, pev_origin, o);
	mines_near(side, o, count);
	new pc = get_cvar_pointer("st_mine_max");
	for (new p = 1; p <= g_maxplayers; p++)
	{
		at_work += g_duty[p] == ST_DUTY_MINE && is_user_connected(p) && st_side(p) == side ? 1 : 0;
	}
	new bool:ways = get_cvar_num("st_ai_mines") > 0, bool:idle = ways && St_ScoutFree(order_of(e)), room = pc ? get_pcvar_num(pc) : 10;
	if (at_work >= ST_LAY_MINES || count + at_work >= (ways ? St_MinesOfBots(room) : room))
	{
		return false;
	}
	for (new i = 0; i < DU_SIGHTS; i++)
	{
		if (!g_sight_n[side][i] || !g_sight_car[side][i])
		{
			continue;
		}
		new Float:d = flat(o, g_sight[side][i]), age = floatround(now - g_sight_at[side][i]), bool:taken = false;
		if (d > float(idle ? ST_LAY_FAR_ZONE : ST_LAY_FAR) || age < ST_LAY_SETTLED || age > ST_LAY_FRESH)
		{
			continue;
		}
		for (new p = 1; p <= g_maxplayers && !taken; p++)
		{
			taken = g_duty[p] == ST_DUTY_MINE && get_distance_f(g_lay[p], g_sight[side][i]) < float(ST_LAY_MINE_GAP);
		}
		if (taken || (g_block[e] == DU_ENTS + i && now < g_block_until[e]))
		{
			continue;
		}
		new n, s, own = floatround(ours_near(side, g_sight[side][i])), gap = floatround(mines_near(side, g_sight[side][i], n)), bool:base = in_a_base(g_sight[side][i]);
		if (ways)
		{
			s = St_MineWays(age, g_sight_n[side][i], floatround(d), own, gap, base, foes_near(g_sight[side][i]), idle, way_at(side, i));
		}
		else
		{
			s = St_MineWorth(age, g_sight_n[side][i], floatround(d), own, gap, base, foes_near(g_sight[side][i]));
		}
		if (s > bests)
		{
			best = i;
			bests = s;
		}
	}
	if (best < 0)
	{
		return false;
	}
	g_lay[e][0] = g_sight[side][best][0];
	g_lay[e][1] = g_sight[side][best][1];
	g_lay[e][2] = g_sight[side][best][2];
	g_lay_from[e] = 0.0;
	g_block[e] = DU_ENTS + best;   // whatever comes of it: not the same spot again at once
	g_block_until[e] = now + 120.0;
	return true;
}

/// Sentries of the side near a place; count: all of them.
guns_near(side, const Float:at[3], &count)
{
	new n = 0, Float:o[3];
	count = 0;
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && alive && bs == side && kind == ST_BLD_SENTRY && pev_valid(ent))
		{
			count++;
			pev(ent, pev_origin, o);
			n += get_distance_f(o, at) < float(ST_LAY_SENTRY_GAP) ? 1 : 0;
		}
	}
	return n;
}

/// The side's sentries, into g_gunat.
guns_read(side)
{
	g_gunats = 0;
	for (new b = st_building_max(); b >= 1 && g_gunats < DU_GUNSAT; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && alive && bs == side && kind == ST_BLD_SENTRY && pev_valid(ent))
		{
			pev(ent, pev_origin, g_gunat[g_gunats++]);
		}
	}
}

guns_there(const Float:at[3], Float:reach)
{
	new n = 0;
	for (new i = 0; i < g_gunats; i++)
	{
		n += get_distance_f(g_gunat[i], at) < reach ? 1 : 0;
	}
	return n;
}

/// The enemies seen near a place lately: how many, and the middle of where they were.
seen_near(side, const Float:at[3], Float:mid[3], Float:now, fresh = ST_LAY_FRESH)
{
	new n = 0;
	mid[0] = 0.0;
	mid[1] = 0.0;
	mid[2] = 0.0;
	for (new i = 0; i < DU_SIGHTS; i++)
	{
		if (g_sight_n[side][i] && now - g_sight_at[side][i] <= float(fresh))
		{
			new Float:d = get_distance_f(g_sight[side][i], at);
			if (d <= float(ST_LAY_WATCH) && d > 200.0)
			{
				n += g_sight_n[side][i];
				for (new k = 0; k < 3; k++)
				{
					mid[k] += g_sight[side][i][k] * float(g_sight_n[side][i]);
				}
			}
		}
	}
	if (n)
	{
		for (new k = 0; k < 3; k++)
		{
			mid[k] /= float(n);
		}
	}
	return n;
}

/// Sentries of the side whose Engineers are bots.
bots_guns(side)
{
	new n = 0;
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && alive && bs == side && kind == ST_BLD_SENTRY && pev_valid(ent))
		{
			new p = st_sentry_owner(ent);
			n += p >= 1 && p <= g_maxplayers && is_user_bot(p) ? 1 : 0;
		}
	}
	return n;
}

/// The side's bots have as many sentries as they may.
bool:guns_full(side)
{
	new all, Float:o[3];
	guns_near(side, o, all);
	return all >= (g_cv_smax ? get_pcvar_num(g_cv_smax) : 6) || (g_cv_bmax && bots_guns(side) >= get_pcvar_num(g_cv_bmax));
}

/// A place of the side a sentry can guard: c from 0, its buildings first, then the zones, then the bridges. kind ST_LK_*; ent the building, else 0;
/// way: a bridge's direction. false: none under this number.
bool:lay_place(side, c, Float:at[3], &kind, &ent, &Float:way)
{
	new most = st_building_max();
	ent = 0;
	way = 0.0;
	if (c < most)
	{
		new bs, what, bool:alive, bool:ready;
		kind = ST_LK_BASE;
		if (!st_building_info(c + 1, bs, ent, what, alive, ready) || !alive || !ready || bs != side || what == ST_BLD_SENTRY || what == ST_BLD_PAD || !pev_valid(ent))
		{
			return false;
		}
		pev(ent, pev_origin, at);
		if (what == ST_BLD_ATGUN && get_cvar_num("st_ai_atgun") > 0)
		{
			kind = ST_LK_GUN;
		}
		return true;
	}
	c -= most;
	if (c < g_places)
	{
		kind = ST_LK_ZONE;
		at[0] = g_place[c + 1][0];
		at[1] = g_place[c + 1][1];
		at[2] = g_place[c + 1][2];
		return g_place_zone[c + 1] && st_zone_owner(g_place_zone[c + 1]) == side;
	}
	kind = ST_LK_BRIDGE;
	return st_ai_bridge(c - g_places + 1, at, way) && bridge_ours(side, at);
}

/// A bridge is the side's to guard: near a zone or base of its own, and nearer to that than to any an enemy holds.
bool:bridge_ours(side, const Float:at[3])
{
	new Float:own = 99999.0, Float:foe = 99999.0;
	for (new i = 1; i <= g_places; i++)
	{
		new owner = g_place_zone[i] ? st_zone_owner(g_place_zone[i]) : g_place_base[i];
		if (owner == side)
		{
			own = floatmin(own, flat(g_place[i], at));
		}
		else if (St_IsFoe(side, owner))
		{
			foe = floatmin(foe, flat(g_place[i], at));
		}
	}
	return own <= float(ST_LAY_BRIDGE_OURS) && own < foe;
}

/// Where the enemy comes from when nobody was seen yet: his nearest base (it is on everybody's map), in degrees from a place.
Float:foe_way(side, const Float:at[3])
{
	new Float:best = -1.0, Float:yaw = 0.0;
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		new Float:o[3], Float:turn, Float:barracks[4], Float:radius;
		if (!st_base_info(foe, o, turn, barracks, radius))
		{
			continue;
		}
		new Float:d = flat(o, at);
		if (best < 0.0 || d < best)
		{
			best = d;
			yaw = floatatan2(o[1] - at[1], o[0] - at[0], degrees);
		}
	}
	return yaw;
}

/// The ground under a point. false: a wall there, or no ground near.
bool:lay_floor(const Float:at[3], Float:out[3])
{
	new Float:end[3], Float:frac, Float:up[3];
	end[0] = at[0];
	end[1] = at[1];
	end[2] = at[2] - 420.0;
	engfunc(EngFunc_TraceLine, at, end, IGNORE_MONSTERS, 0, 0);
	get_tr2(0, TR_flFraction, frac);
	get_tr2(0, TR_vecPlaneNormal, up);
	if (get_tr2(0, TR_StartSolid) || frac >= 1.0 || up[2] < 0.85)
	{
		return false;
	}
	get_tr2(0, TR_vecEndPos, out);
	return true;
}

/// How far it is from a point to a wall, at most so far.
Float:lay_free(const Float:from[3], Float:yaw, Float:most)
{
	new Float:end[3], Float:frac;
	end[0] = from[0] + floatcos(yaw, degrees) * most;
	end[1] = from[1] + floatsin(yaw, degrees) * most;
	end[2] = from[2];
	engfunc(EngFunc_TraceLine, from, end, IGNORE_MONSTERS, 0, 0);
	get_tr2(0, TR_flFraction, frac);
	return frac * most;
}

/// The ground there is a road or a railway, by its texture's name.
bool:lay_road(const Float:at[3])
{
	static const words[][] = { "track", "road", "asph", "tarmac", "street", "ballast", "sleeper", "rail" };
	new Float:from[3], Float:to[3], tex[32];
	from[0] = to[0] = at[0];
	from[1] = to[1] = at[1];
	from[2] = at[2] + 12.0;
	to[2] = at[2] - 24.0;
	engfunc(EngFunc_TraceTexture, 0, from, to, tex, charsmax(tex));
	for (new i = 0; i < sizeof words; i++)
	{
		if (containi(tex, words[i]) >= 0)
		{
			return true;
		}
	}
	return false;
}

/// Whether a sentry may stand on this ground: room for it, on no road, bridge or roof, on none of the side's vehicle ways, in no doorway or passage,
/// before no building's door, beside no building or vehicle.
bool:lay_ok(e, side, const Float:at[3])
{
	new Float:p[3];
	p[0] = at[0];
	p[1] = at[1];
	p[2] = at[2] + 46.0;
	engfunc(EngFunc_TraceHull, p, p, 0, 1, e, 0);
	if (get_tr2(0, TR_StartSolid) || get_tr2(0, TR_AllSolid) || lay_road(at) || st_ai_on_way(side, at, 90))
	{
		return false;
	}
	for (new i = 1; i <= 3; i++)
	{
		p[2] = at[2] - float(i) * 34.0;
		if (engfunc(EngFunc_PointContents, p) != DU_SOLID)
		{
			return false;   // a deck, a roof, a floor over a cellar
		}
	}
	p[2] = at[2] + 40.0;
	for (new i = 0; i < 4; i++)
	{
		new Float:yaw = float(i) * 45.0;
		if (St_LayTight(floatround(lay_free(p, yaw, 140.0)), floatround(lay_free(p, yaw + 180.0, 140.0))))
		{
			return false;
		}
	}
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready, Float:near[3];
		if (!st_building_info(b, bs, ent, kind, alive, ready) || !alive || !pev_valid(ent))
		{
			continue;
		}
		box_near(ent, at, 0.0, near);
		if (flat(near, at) < (kind == ST_BLD_SENTRY ? 120.0 : 96.0))
		{
			return false;
		}
		if (kind != ST_BLD_SENTRY && kind != ST_BLD_PAD && kind != ST_BLD_MG_TOWER && kind != ST_BLD_ATGUN)
		{
			new Float:o[3], Float:turn[3];
			pev(ent, pev_origin, o);
			pev(ent, pev_angles, turn);
			if (flat(o, at) < 700.0 && floatabs(turn_off(floatatan2(at[1] - o[1], at[0] - o[0], degrees), turn[1])) < 32.0)
			{
				return false;   // its door, or a factory's way out
			}
		}
	}
	new list[ST_VEH_MAX], n = st_vehicle_list(0, list, sizeof list, true);
	for (new i = 0; i < n; i++)
	{
		new Float:near[3];
		if (pev_valid(list[i]))
		{
			box_near(list[i], at, 0.0, near);
			if (flat(near, at) < 130.0)
			{
				return false;
			}
		}
	}
	return true;
}

/// The turn from one direction to another, -180 to 180.
Float:turn_off(Float:to, Float:from)
{
	new Float:d = to - from;
	while (d > 180.0)
	{
		d -= 360.0;
	}
	while (d < -180.0)
	{
		d += 360.0;
	}
	return d;
}

/// The best spot for a sentry at a place, looking that way (at a bridge: at the bridge, from the side's end of it, beside the way): g_lay, g_lay_at
/// and g_lay_yaw. false: none there.
bool:lay_spot(e, side, const Float:at[3], kind, ent, Float:yaw)
{
	static const Float:turns[] = { 0.0, 18.0, -18.0, 36.0, -36.0, 60.0, -60.0, 85.0, -85.0 };
	new Float:off = kind == ST_LK_BRIDGE ? 640.0 : 60.0, Float:best = -1.0;
	if (ent)
	{
		new Float:lo[3], Float:hi[3];
		pev(ent, pev_absmin, lo);
		pev(ent, pev_absmax, hi);
		off = floatmax(hi[0] - lo[0], hi[1] - lo[1]) * 0.5;
	}
	for (new i = 0; i < sizeof turns * 5; i++)
	{
		new Float:turn = turns[i % sizeof turns], Float:out = off + 140.0 + float(i / sizeof turns) * 130.0, Float:p[3], Float:spot[3], Float:stand[3], Float:look;
		p[0] = at[0] + floatcos(yaw + turn, degrees) * out;
		p[1] = at[1] + floatsin(yaw + turn, degrees) * out;
		p[2] = at[2] + 90.0;
		if (kind == ST_LK_BRIDGE && out * floatabs(floatsin(turn, degrees)) < 380.0)
		{
			continue;   // that is the way over it
		}
		if (!lay_floor(p, spot) || floatabs(spot[2] - at[2]) > 220.0)
		{
			continue;
		}
		look = kind == ST_LK_BRIDGE ? floatatan2(at[1] - spot[1], at[0] - spot[0], degrees) : yaw + turn * 0.3;
		if (!lay_ok(e, side, spot))
		{
			continue;
		}
		p[0] = spot[0] - floatcos(look, degrees) * 64.0;
		p[1] = spot[1] - floatsin(look, degrees) * 64.0;
		p[2] = spot[2] + 50.0;
		if (!lay_floor(p, stand) || floatabs(stand[2] - spot[2]) > 24.0)
		{
			continue;
		}
		stand[2] += 46.0;
		engfunc(EngFunc_TraceHull, stand, stand, 1, 1, e, 0);
		if (get_tr2(0, TR_StartSolid) || get_tr2(0, TR_AllSolid))
		{
			continue;
		}
		p = spot;
		p[2] += 44.0;
		new Float:ahead = lay_free(p, look, 1100.0);
		if (ahead < 450.0)
		{
			continue;   // it would look at a wall
		}
		new Float:s = ahead + lay_free(p, look + 25.0, 1100.0) * 0.6 + lay_free(p, look - 25.0, 1100.0) * 0.6 - floatabs(turn) * 4.0;
		if (s > best)
		{
			best = s;
			for (new k = 0; k < 3; k++)
			{
				g_lay[e][k] = stand[k];
				g_lay_at[e][k] = spot[k];
			}
			g_lay_yaw[e] = look;
		}
	}
	return best >= 0.0;
}

/// What every place is worth a sentry of this Engineer's, into g_worth; the best one's worth, -1 none.
lay_worths(e, side, Float:now, &best)
{
	new Float:o[3], Float:base[3], Float:yaw, Float:barracks[4], Float:radius, bool:idle = order_of(e) == ST_ORDER_NONE, bests = -1;
	guns_read(side);
	new bool:based = st_base_info(side, base, yaw, barracks, radius) && guns_there(base, 2500.0) > 0;
	pev(e, pev_origin, o);
	best = -1;
	g_worths = min(st_building_max() + g_places + DU_BRIDGES, DU_WORTHS);
	for (new c = 0; c < g_worths; c++)
	{
		new Float:at[3], Float:mid[3], Float:way, kind, ent;
		g_worth[c] = -1;
		if (!lay_place(side, c, at, kind, ent, way) || (g_block[e] == DU_ENTS * 2 + c && now < g_block_until[e]))
		{
			continue;
		}
		new dist = floatround(flat(o, at));
		if (dist > ST_LAY_FAR_BRIDGE)
		{
			continue;
		}
		g_worth[c] = St_SentryWorth(kind, seen_near(side, at, mid, now), dist, guns_there(at, kind == ST_LK_BRIDGE ? 1300.0 : float(ST_LAY_SENTRY_GAP)), foes_near(at), idle, based);
		if (g_worth[c] > bests)
		{
			bests = g_worth[c];
			best = c;
		}
	}
	return bests;
}

/// Whether an Engineer has a sentry to stand, and where and which way it faces.
bool:find_sentry(e, side, Float:now)
{
	if (!g_have_sentry || st_sentry_kits(e) <= 0 || !g_have_sentry || at_side(side, ST_DUTY_SENTRY) || guns_full(side))
	{
		return false;
	}
	new gadget = st_kit_gadget(e), best;
	if (gadget == ST_GADGET_AMMO || gadget == ST_GADGET_SHIELD)
	{
		return false;   // his kit has something else in the sentry's place (st_build's rule for everybody)
	}
	lay_worths(e, side, now, best);
	for (new tries = 0; tries < 3 && best >= 0; tries++)
	{
		new Float:at[3], Float:mid[3], Float:way, kind, ent, Float:yaw;
		if (lay_place(side, best, at, kind, ent, way))
		{
			if (kind == ST_LK_BRIDGE)
			{
				// from the end that is his side's
				new Float:own[3];
				yaw = near_ours(side, at, own) && (own[0] - at[0]) * floatcos(way, degrees) + (own[1] - at[1]) * floatsin(way, degrees) < 0.0 ? way + 180.0 : way;
			}
			else
			{
				yaw = seen_near(side, at, mid, now) ? floatatan2(mid[1] - at[1], mid[0] - at[0], degrees) : foe_way(side, at);
			}
			if (lay_spot(e, side, at, kind, ent, yaw))
			{
				new Float:o[3];
				pev(e, pev_origin, o);
				g_lay_from[e] = 0.0;
				g_lay_secs[e] = St_LaySecs(floatround(flat(o, g_lay[e])));
				g_block[e] = DU_ENTS * 2 + best;   // whatever comes of it: not the same place again at once
				g_block_until[e] = now + 120.0;
				return true;
			}
		}
		g_worth[best] = -1;
		best = -1;
		for (new c = 0; c < g_worths; c++)
		{
			if (g_worth[c] > 0 && (best < 0 || g_worth[c] > g_worth[best]))
			{
				best = c;
			}
		}
	}
	return false;
}

/// The side's nearest zone or base to a place.
bool:near_ours(side, const Float:at[3], Float:out[3])
{
	new Float:best = -1.0;
	for (new i = 1; i <= g_places; i++)
	{
		if ((g_place_zone[i] && st_zone_owner(g_place_zone[i]) == side) || g_place_base[i] == side)
		{
			new Float:d = flat(g_place[i], at);
			if (best < 0.0 || d < best)
			{
				best = d;
				out[0] = g_place[i][0];
				out[1] = g_place[i][1];
				out[2] = g_place[i][2];
			}
		}
	}
	return best >= 0.0;
}

/// A sentry of his own that an Engineer packs up, for a place where the enemy comes now: 0 none.
find_pack(e, side, Float:now)
{
	if (!g_have_sentry)
	{
		return 0;
	}
	new Float:o[3], better = -2, best = 0, Float:bd = 0.0;
	pev(e, pev_origin, o);
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready, Float:p[3], Float:mid[3], left, bool:track, bool:crewed;
		if (!st_building_info(b, bs, ent, kind, alive, ready) || !alive || bs != side || kind != ST_BLD_SENTRY || !pev_valid(ent) || ent >= DU_ENTS
			|| st_sentry_owner(ent) != e || !thing(ent, side, left, track, crewed) || (g_block[e] == ent && now < g_block_until[e]))
		{
			continue;
		}
		pev(ent, pev_origin, p);
		new Float:d = flat(o, p);
		if (d > float(ST_LAY_FAR) || (best && d >= bd))
		{
			continue;
		}
		if (g_stood_at[ent] <= 0.0 || g_stood_at[ent] > now)
		{
			g_stood_at[ent] = now;
		}
		if (better == -2)
		{
			new c;
			better = lay_worths(e, side, now, c);
		}
		new bool:lost = false;
		for (new i = 1; i <= g_places; i++)
		{
			if (g_place_zone[i] && flat(g_place[i], p) < 1000.0 && St_IsFoe(side, st_zone_owner(g_place_zone[i])))
			{
				lost = true;
			}
		}
		if (St_SentryPacks(floatround(now - g_stood_at[ent]), seen_near(side, p, mid, now, ST_PACK_QUIET), foes_near(p), left, lost, st_sentry_kits(e) <= 0 || guns_full(side), better))
		{
			best = ent;
			bd = d;
		}
	}
	return best;
}

/// An Engineer on his way to pack up a sentry of his, or at it, once a second.
pack_on(e, t, Float:now)
{
	new Float:o[3], Float:at[3];
	pev(e, pev_origin, o);
	if (!g_have_sentry || !st_sentry_is(t) || st_sentry_owner(t) != e)
	{
		over(e, ST_DE_GONE, true, now);
		return;
	}
	if (foes_near(o) > 0 || g_hurt_at[e] > g_since[e])
	{
		over(e, ST_DE_DANGER, true, now);
		return;
	}
	pev(t, pev_origin, at);
	new Float:d = flat(o, at);
	if (now - g_since[e] >= float(ST_LAY_SECS))
	{
		g_block[e] = t;
		g_block_until[e] = now + 120.0;
		over(e, ST_DE_TIME, true, now);
		return;
	}
	if (d <= 90.0)
	{
		if (g_there_at[e] <= 0.0)
		{
			g_there_at[e] = now;
			g_n_there[ST_DUTY_PACK]++;
			g_walk[ST_DUTY_PACK] += now - g_since[e];
		}
		if (st_sentry_pickup(e, t))
		{
			g_n_packed++;
			g_stood_at[t] = 0.0;
			over(e, ST_DE_DONE, true, now);
			return;
		}
		g_block[e] = t;
		g_block_until[e] = now + 120.0;
		over(e, ST_DE_NOWAY, true, now);
		return;
	}
	new us, order, groups, Float:pt[3];
	if (!st_unit_info(e, us, order, pt, groups))
	{
		over(e, ST_DE_DIED, false, now);
		return;
	}
	if (St_DutyTell(g_told_at[e] > 0.0, floatround(d), 0, floatround((now - g_told_at[e]) * 10.0), order == ST_ORDER_HOLD || order == ST_ORDER_NONE, false))
	{
		box_near(t, o, 36.0, at);
		if (!give(e, ST_ORDER_MOVE, at))
		{
			over(e, ST_DE_NOWAY, false, now);
			return;
		}
		g_told_at[e] = now;
	}
}

/// Whether an entity is an enemy mine that one of the side's people has seen (st_mines: pev iuser1, a bit a side).
bool:known_mine(m, side)
{
	new cls[12];
	if (m <= g_maxplayers || m >= DU_ENTS || !pev_valid(m) || !(pev(m, pev_iuser1) & (1 << side)) || !St_IsFoe(side, pev(m, pev_team)))
	{
		return false;
	}
	pev(m, pev_classname, cls, charsmax(cls));
	return equal(cls, "st_mine") != 0;
}

/// An enemy mine for an Engineer to lift, 0 none.
find_lift(e, side, Float:now)
{
	new m = -1, best = 0, bests = -1, Float:o[3], Float:at[3];
	pev(e, pev_origin, o);
	while ((m = engfunc(EngFunc_FindEntityByString, m, "classname", "st_mine")) > 0)
	{
		if (!known_mine(m, side) || (g_block[e] == m && now < g_block_until[e]))
		{
			continue;
		}
		pev(m, pev_origin, at);
		new d = floatround(flat(o, at)), bool:taken = false;
		if (d > ST_LAY_FAR)
		{
			continue;
		}
		for (new p = 1; p <= g_maxplayers && !taken; p++)
		{
			taken = g_duty[p] == ST_DUTY_LIFT && g_for[p] == m;
		}
		new s = St_LiftWorth(d, floatround(ours_near(side, at)), foes_near(at), towers_near(side, at), taken);
		if (s > bests)
		{
			bests = s;
			best = m;
		}
	}
	return best;
}

/// An Engineer on his way to lift an enemy mine, or at it, once a second: by a person's own command, at a person's speed (st_mine_time).
lift_on(e, side, t, Float:now)
{
	new Float:o[3], Float:at[3], n;
	pev(e, pev_origin, o);
	if (!known_mine(t, side))
	{
		g_n_lifted += g_lay_from[e] > 0.0 ? 1 : 0;
		over(e, g_lay_from[e] > 0.0 ? ST_DE_DONE : ST_DE_GONE, true, now);
		return;
	}
	if (foes_near(o) > 0 || g_hurt_at[e] > g_since[e])
	{
		over(e, ST_DE_DANGER, true, now);
		return;
	}
	pev(t, pev_origin, at);
	new Float:d = flat(o, at), bool:late = now - g_since[e] >= float(ST_LAY_SECS);
	if (late || (g_lay_from[e] > 0.0 && now - g_lay_from[e] > floatmax(get_cvar_float("st_mine_time"), 0.1) + 3.0))
	{
		g_block[e] = t;
		g_block_until[e] = now + 120.0;
		over(e, late ? ST_DE_TIME : ST_DE_NOWAY, true, now);
		return;
	}
	if (g_lay_from[e] > 0.0)
	{
		return;   // at work
	}
	if (d <= 75.0 && get_distance_f(o, at) < 86.0)   // st_mines' reach is 90
	{
		if (g_there_at[e] <= 0.0)
		{
			g_there_at[e] = now;
			g_n_there[ST_DUTY_LIFT]++;
			g_walk[ST_DUTY_LIFT] += now - g_since[e];
			give(e, ST_ORDER_HOLD, o);
			return;
		}
		new Float:v[3];
		pev(e, pev_velocity, v);
		if (v[0] * v[0] + v[1] * v[1] > 100.0)
		{
			return;   // he has not come to a stand
		}
		if (mines_near(side, o, n) <= get_distance_f(o, at))
		{
			g_block[e] = t;   // one of his own is nearer: the command would lift that
			g_block_until[e] = now + 120.0;
			over(e, ST_DE_NOWAY, true, now);
			return;
		}
		g_lay_from[e] = now;
		amxclient_cmd(e, "st_mine");
		return;
	}
	new us, order, groups, Float:pt[3];
	if (!st_unit_info(e, us, order, pt, groups))
	{
		over(e, ST_DE_DIED, false, now);
		return;
	}
	if (St_DutyTell(g_told_at[e] > 0.0, floatround(d), 0, floatround((now - g_told_at[e]) * 10.0), order == ST_ORDER_HOLD || order == ST_ORDER_NONE, false))
	{
		// a little past it: an order is done some way before its point
		at[0] += (at[0] - o[0]) / floatmax(d, 1.0) * 40.0;
		at[1] += (at[1] - o[1]) / floatmax(d, 1.0) * 40.0;
		if (!give(e, ST_ORDER_MOVE, at))
		{
			over(e, ST_DE_NOWAY, false, now);
			return;
		}
		g_told_at[e] = now;
	}
}

/// He stands where his sentry is to go: it stands 64 before him, turned the way it is to look. 1 when it does.
sentry_stand(e, side, const Float:o[3], Float:now)
{
	new Float:look[3], Float:at[3], Float:p[3], count, count2;
	look[1] = g_lay_yaw[e];
	if (flat(o, g_lay_at[e]) > 24.0)
	{
		look[1] = floatatan2(g_lay_at[e][1] - o[1], g_lay_at[e][0] - o[0], degrees);
	}
	p[0] = o[0] + floatcos(look[1], degrees) * 64.0;
	p[1] = o[1] + floatsin(look[1], degrees) * 64.0;
	p[2] = o[2] + 20.0;
	if (!lay_floor(p, at) || !lay_ok(e, side, at))
	{
		return 0;   // not quite where he was to stand, and there it would be in the way
	}
	guns_near(side, o, count);
	set_pev(e, pev_v_angle, look);
	set_pev(e, pev_angles, look);
	amxclient_cmd(e, "turret");   // the ghost, at his feet's level in front of him; a bot never has the kit in his hands
	st_build_turn(e, floatround(turn_off(g_lay_yaw[e], look[1])));
	st_build_place(e);
	st_build_cancel(e);
	guns_near(side, o, count2);
	if (count2 <= count)
	{
		return 0;
	}
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && alive && kind == ST_BLD_SENTRY && ent > 0 && ent < DU_ENTS && pev_valid(ent))
		{
			pev(ent, pev_origin, p);
			if (flat(p, at) < 40.0)
			{
				g_stood_at[ent] = now;
			}
		}
	}
	return 1;
}

/* ---- satchels ----------------------------------------------------------------------------------------------------- */

/// Whether bot Engineers go out with their satchels.
bool:satchels()
{
	return g_have_av && get_pcvar_num(g_cv_sat) > 0;
}

/// An enemy vehicle or building as a satchel's target: whether it stands there for it. vehicle, crewed, frame: what it is.
bool:sat_thing(ent, side, &bool:vehicle, &bool:crewed, &bool:frame)
{
	vehicle = false;
	crewed = false;
	frame = false;
	if (ent <= g_maxplayers || ent >= DU_ENTS || !pev_valid(ent) || !St_IsFoe(side, pev(ent, pev_team)))
	{
		return false;
	}
	new h = st_vehicle_of(ent);
	if (h)
	{
		new e, type, vs, bool:alive, crew, Float:hp, Float:most, Float:up;
		pev(ent, pev_fuser4, up);
		vehicle = true;
		if (!st_vehicle_info(h, e, type, vs, alive, crew, hp, most) || !alive || !g_stands[ent] || !st_side_sees_vehicle(side, h)
			|| ((type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL) && up > 60.0))
		{
			return false;   // a wreck, one that drives or flies, or one his side does not see
		}
		crewed = crew != 0;
		return true;
	}
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, be, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, be, kind, alive, ready) && be == ent)
		{
			frame = !ready;
			return alive && kind != ST_BLD_PAD && st_side_knows_building(side, b) != false;
		}
	}
	return false;
}

/// What an Engineer carries his satchel to: 0 nothing.
find_satchel(e, side, Float:now)
{
	if (st_av_satchels(e) <= 0 || !g_have_av || at_side(side, ST_DUTY_SATCHEL) >= ST_SAT_MOST)
	{
		return 0;
	}
	new Float:o[3], best = 0, bests = -1, list[ST_VEH_MAX], bool:idle = St_ScoutFree(order_of(e));
	pev(e, pev_origin, o);
	new n = st_vehicle_list(0, list, sizeof list), most = st_building_max();
	for (new i = -most; i < n; i++)
	{
		new t = 0;
		if (i < 0)
		{
			new bs, kind, bool:alive, bool:ready;
			if (!st_building_info(-i, bs, t, kind, alive, ready) || !alive || !St_IsFoe(side, bs))
			{
				continue;
			}
		}
		else
		{
			t = list[i];
		}
		new bool:vehicle, bool:crewed, bool:frame, Float:p[3];
		if ((g_block[e] == t && now < g_block_until[e]) || !sat_thing(t, side, vehicle, crewed, frame))
		{
			continue;
		}
		box_near(t, o, 0.0, p);
		new s = St_SatchelWorth(floatround(flat(o, p)), floatround(p[2] - o[2]), foes_near(p), towers_near(side, p), at_it(t, ST_DUTY_SATCHEL), vehicle, crewed, frame, idle);
		if (s >= 0 && (best == 0 || s < bests))
		{
			best = t;
			bests = s;
		}
	}
	return best;
}

/// His own satchels that are out: the nearest to him, how near his side's people are to any of them.
Float:charges_of(e, side, &own)
{
	new Float:o[3], Float:p[3], Float:u[3], Float:best = 99999.0, c = -1;
	own = 0;
	pev(e, pev_origin, o);
	while ((c = engfunc(EngFunc_FindEntityByString, c, "classname", "Satchel")) > 0)
	{
		if (pev(c, pev_owner) != e)
		{
			continue;
		}
		pev(c, pev_origin, p);
		best = floatmin(best, get_distance_f(o, p));
		for (new i = -g_maxplayers; i < g_units; i++)
		{
			new t = i < 0 ? -i : g_unit[i];
			if (t == e || (i < 0 ? (!is_user_connected(t) || !is_user_alive(t) || st_side(t) != side) : (t <= g_maxplayers || !pev_valid(t))))
			{
				continue;   // the bots are among the players
			}
			pev(t, pev_origin, u);
			own += get_distance_f(p, u) < 260.0 ? 1 : 0;
		}
	}
	return best;
}

/// Where he runs from a charge: to what is his side's when that is far enough from it, else straight away from it as far as nothing is in the way.
run_from(e, side, const Float:c[3], Float:at[3])
{
	new Float:o[3], Float:home[3], Float:end[3];
	pev(e, pev_origin, o);
	if (home_of(e, side, home) >= 0.0 && flat(home, c) >= float(ST_SAT_SAFE) + 100.0
		&& (home[0] - o[0]) * (o[0] - c[0]) + (home[1] - o[1]) * (o[1] - c[1]) > 0.0)
	{
		at[0] = home[0];
		at[1] = home[1];
		at[2] = home[2];
		return;
	}
	new Float:d = floatmax(flat(o, c), 1.0);
	end[0] = o[0] + (o[0] - c[0]) * 700.0 / d;
	end[1] = o[1] + (o[1] - c[1]) * 700.0 / d;
	end[2] = o[2];
	engfunc(EngFunc_TraceLine, o, end, IGNORE_MONSTERS, e, 0);
	get_tr2(0, TR_vecEndPos, at);
}

/// An Engineer with a satchel, on his way, beside his target or running from it, once a second.
satchel_on(e, side, t, Float:now)
{
	new Float:o[3], Float:at[3], secs = floatround(now - g_part_at[e], floatround_floor);
	pev(e, pev_origin, o);
	if (g_part[e] == ST_SP_BACK)
	{
		new c = g_charge[e], name[16], own;
		if (pev_valid(c))
		{
			pev(c, pev_classname, name, charsmax(name));
		}
		new bool:gone = !equal(name, "Satchel") || pev(c, pev_owner) != e, why = St_SatchelBack(gone, secs);
		if (why != ST_DE_GOES_ON)
		{
			g_n_blown += gone ? 1 : 0;
			over(e, why, true, now);
			return;
		}
		new Float:d = charges_of(e, side, own);
		if (!g_fired[e] && St_SatchelFires(floatround(d), own, secs))
		{
			g_fired[e] = true;
			amxclient_cmd(e, "st_satchel_fire");   // a person's own button
			return;
		}
		if (d >= float(ST_SAT_SAFE))
		{
			if (order_of(e) != ST_ORDER_HOLD)
			{
				give(e, ST_ORDER_HOLD, o);   // far enough: he waits for it to go off
			}
			return;
		}
		new Float:p[3];
		pev(c, pev_origin, p);
		run_from(e, side, p, at);
	}
	else
	{
		new bool:vehicle, bool:crewed, bool:frame, bool:there = sat_thing(t, side, vehicle, crewed, frame), Float:edge[3], Float:d = 0.0;
		if (there)
		{
			box_near(t, o, 0.0, edge);
			box_near(t, o, -24.0, at);   // a little into it: a bot stops short of its point, and the satchel is stuck on from 96 units
			d = flat(o, edge);
			if (d <= 80.0 && g_there_at[e] <= 0.0)
			{
				g_there_at[e] = now;
				g_part_at[e] = now;
				g_n_there[ST_DUTY_SATCHEL]++;
				g_walk[ST_DUTY_SATCHEL] += now - g_since[e];
				secs = 0;
			}
		}
		new why = St_SatchelOut(there, st_av_satchels(e), body_left(e), there ? foes_near(edge) : 0, g_there_at[e] > 0.0, secs);
		if (why != ST_DE_GOES_ON)
		{
			over(e, why, true, now);
			return;
		}
		if (d <= 40.0)
		{
			return;   // st_antiveh sticks it on
		}
	}
	new us, order, groups, Float:pt[3];
	if (!st_unit_info(e, us, order, pt, groups))
	{
		over(e, ST_DE_DIED, false, now);
		return;
	}
	if (St_DutyTell(g_told_at[e] > 0.0, floatround(flat(o, at)), floatround(flat(at, g_told[e])), floatround((now - g_told_at[e]) * 10.0),
		order == ST_ORDER_HOLD || order == ST_ORDER_NONE, false))
	{
		if (!give(e, ST_ORDER_MOVE, at))
		{
			over(e, ST_DE_NOWAY, false, now);
			return;
		}
		g_told_at[e] = now;
		g_told[e][0] = at[0];
		g_told[e][1] = at[1];
		g_told[e][2] = at[2];
	}
}

/// st_antiveh: a satchel is out. A bot runs from it, unless a player has the say over him.
public st_satchel_placed(id, charge, target)
{
	if (id < 1 || id > g_maxplayers || !is_user_bot(id) || !active() || !satchels() || persons_now(id) || st_vehicle_seat(id))
	{
		return;
	}
	new Float:now = get_gametime();
	if (g_duty[id] != ST_DUTY_SATCHEL)
	{
		if (g_duty[id] != ST_DUTY_NONE)
		{
			over(id, ST_DE_TAKEN, false, now);
		}
		begin(id, ST_DUTY_SATCHEL, target, 0, now);
		g_there_at[id] = now;
		g_n_there[ST_DUTY_SATCHEL]++;
	}
	g_n_placed++;
	g_part[id] = ST_SP_BACK;
	g_part_at[id] = now;
	g_told_at[id] = 0.0;
	g_charge[id] = charge;
	g_fired[id] = false;
}

/// Bots of a side at a kind of duty.
at_side(side, duty)
{
	new n = 0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		n += g_duty[p] == duty && is_user_connected(p) && st_side(p) == side ? 1 : 0;
	}
	return n;
}

/// An Engineer on his way to lay a mine or stand a sentry, or at it, once a second.
lay_on(e, side, Float:now)
{
	new Float:o[3], duty = g_duty[e], secs = floatround(now - g_since[e], floatround_floor), n;
	pev(e, pev_origin, o);
	if (foes_near(o) > 0 || g_hurt_at[e] > g_since[e])
	{
		over(e, ST_DE_DANGER, true, now);
		return;
	}
	if (secs >= (duty == ST_DUTY_SENTRY ? g_lay_secs[e] : ST_LAY_SECS))
	{
		over(e, ST_DE_TIME, true, now);
		return;
	}
	new Float:d = flat(o, g_lay[e]);
	if (g_lay_from[e] > 0.0)
	{
		// at work: a mine takes st_mine_time seconds, a sentry stands at once
		if (mines_near(side, o, n) < 110.0)
		{
			g_n_laid++;
			over(e, ST_DE_DONE, true, now);
		}
		else if (now - g_lay_from[e] > 5.0)
		{
			g_n_refused++;
			over(e, ST_DE_NOWAY, true, now);
		}
		return;
	}
	if (d <= 110.0)
	{
		if (g_there_at[e] <= 0.0)
		{
			g_there_at[e] = now;
			g_n_there[duty]++;
			g_walk[duty] += now - g_since[e];
			give(e, ST_ORDER_HOLD, o);
			return;
		}
		new Float:v[3];
		pev(e, pev_velocity, v);
		if (v[0] * v[0] + v[1] * v[1] > 100.0)
		{
			return;   // he has not come to a stand
		}
		if (duty == ST_DUTY_MINE)
		{
			g_lay_from[e] = now;
			amxclient_cmd(e, "st_mine");
			return;
		}
		if (sentry_stand(e, side, o, now))
		{
			g_n_stood++;
			over(e, ST_DE_DONE, true, now);
		}
		else
		{
			g_n_refused++;
			g_free_at[e] = now + 30.0;
			over(e, ST_DE_NOWAY, true, now);
		}
		return;
	}
	new us, order, groups, Float:pt[3];
	if (!st_unit_info(e, us, order, pt, groups))
	{
		over(e, ST_DE_DIED, false, now);
		return;
	}
	if (St_DutyTell(g_told_at[e] > 0.0, floatround(d), 0, floatround((now - g_told_at[e]) * 10.0), order == ST_ORDER_HOLD || order == ST_ORDER_NONE, false))
	{
		if (!give(e, ST_ORDER_MOVE, g_lay[e]))
		{
			over(e, ST_DE_NOWAY, false, now);
			return;
		}
		g_told_at[e] = now;
	}
}

/// The Medic is almost there: a wounded bot or soldier stands still for him.
stand_still(medic, t, side, Float:now)
{
	if (g_duty[t] != ST_DUTY_NONE || now < g_free_at[t] || (t <= g_maxplayers && !is_user_bot(t)) || held() >= St_DutyMost(g_units, get_pcvar_num(g_cv_share)))
	{
		return;
	}
	new us, order, groups, Float:pt[3], Float:a[3], Float:b[3];
	if (!st_unit_info(t, us, order, pt, groups))
	{
		return;
	}
	pev(medic, pev_origin, a);
	pev(t, pev_origin, b);
	if (!St_DutyWaits(floatround(get_distance_f(a, b)), persons(t, side, order), fights(t, now), order == ST_ORDER_HOLD))
	{
		return;
	}
	if (St_DutyTake(false, false, false, false, order, floatround(flat(b, pt)), 1, 100) != ST_DT_OK
		|| (t > g_maxplayers && g_have_guard && st_barracks_guard(t)))
	{
		return;   // on its way to a vehicle, an attack's last way, a barracks' guard
	}
	if (give(t, ST_ORDER_HOLD, b))
	{
		begin(t, ST_DUTY_WAIT, medic, 0, now);
	}
}

/// How many of the side looked at a duty holds now.
held()
{
	new n = 0;
	for (new i = 0; i < g_units; i++)
	{
		n += g_duty[g_unit[i]] != ST_DUTY_NONE ? 1 : 0;
	}
	return n;
}

/// Once a second: both sides, their duties first, then new ones for who is free.
public think()
{
	new Float:now = get_gametime();
	if (get_pcvar_num(g_cv_log) && playing())
	{
		waits(now);
	}
	new bool:duties = active(), bool:rounds = rearms();
	if (!duties)
	{
		drop_all(now, rounds);
	}
	if (rounds)
	{
		look_rounds();
	}
	else
	{
		drop_kind(ST_DUTY_REARM, now);
	}
	if (!duties && !rounds)
	{
		return;
	}
	if (duties)
	{
		if (!g_places)
		{
			places_read();
		}
		look_vehicles();
	}
	for (new e = 1; e < DU_ENTS; e++)
	{
		if (g_duty[e] != ST_DUTY_NONE && (!pev_valid(e) || !body_left(e)))
		{
			over(e, ST_DE_DIED, false, now);
		}
	}
	if (St_Sides() > 2)
	{
		// three or four sides: one a frame, the others each a tenth of a second or more later, so that not all of them think in one
		side_duties(1, duties, rounds, now);
		for (new side = 2; side <= St_Sides(); side++)
		{
			remove_task(DU_TASK_SIDE + side);
			set_task(0.2 * float(side - 1), "task_side", DU_TASK_SIDE + side);
		}
		tell_log(now);
		return;
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		side_duties(side, duties, rounds, now);
	}
	tell_log(now);
}

public task_side(id)
{
	new bool:duties = active(), bool:rounds = rearms();
	if ((duties && g_places) || (!duties && rounds))
	{
		side_duties(id - DU_TASK_SIDE, duties, rounds, get_gametime());
	}
}

/// A side's second: its men looked at, those with a duty go on, new ones are given.
side_duties(side, bool:duties, bool:rounds, Float:now)
{
	new medics = tsm_class_of_perk(TSM_PERK_MEDIC), engineers = tsm_class_of_perk(TSM_PERK_ENGINEER);
	new recons = get_pcvar_num(g_cv_scout) ? tsm_class_of_perk(TSM_PERK_RECON) : 0;
	g_units = st_units_list(side, g_unit, DU_UNITS);
	for (new i = 0; i < g_units; i++)
	{
		new e = g_unit[i];
		if (e < 1 || e >= DU_ENTS)
		{
			g_unit[i--] = g_unit[--g_units];
			continue;
		}
		pev(e, pev_origin, g_uo[i]);
		new Float:hp;
		pev(e, pev_health, hp);
		new h = floatround(hp);
		if (h < g_hp[e] && g_hp[e] > 0)
		{
			g_hurt_at[e] = now;
		}
		g_hp[e] = h;
	}
	if (!duties && !rounds_short(side))
	{
		return;   // nobody of it is short of rounds
	}
	look_foes(side);
	if (duties)
	{
		places_look(side, now);
		sightings(side, now);
	}
	if (duties && get_pcvar_num(g_cv_log))
	{
		sight_count(side, now);
	}
	for (new i = 0; i < g_units; i++)
	{
		if (g_duty[g_unit[i]] != ST_DUTY_NONE)
		{
			go_on(g_unit[i], now);
		}
	}
	if (rounds && (!g_only || g_only == side))
	{
		rearm_new(side, now);
	}
	new most = duties ? St_DutyMost(g_units, get_pcvar_num(g_cv_share)) : 0, given = 0, bool:looked = false;
	for (new i = 0; i < g_units && given < DU_NEW && held() < most && (!g_only || g_only == side); i++)
	{
		new e = g_unit[(i + floatround(now)) % g_units];
		if (e > g_maxplayers)
		{
			continue;
		}
		new cls = tsm_class_of(e);
		if (cls > 0 && ((cls == medics && g_have_medic) || cls == engineers || cls == recons) && take(e, side, now))
		{
			new what, left, duty = cls == medics ? ST_DUTY_HEAL : (cls == engineers ? ST_DUTY_MEND : ST_DUTY_SCOUT);
			what = duty == ST_DUTY_HEAL ? find_wounded(e, side, now, left) : (duty == ST_DUTY_MEND ? find_damaged(e, side, now, left) : find_place(e, side, now));
			if (!what && duty == ST_DUTY_MEND && satchels())
			{
				what = find_satchel(e, side, now);
				duty = what ? ST_DUTY_SATCHEL : ST_DUTY_MEND;
			}
			if (!what && duty == ST_DUTY_MEND && get_pcvar_num(g_cv_lift) && (now >= g_lift_look[e] || g_lift_look[e] > now + 5.0) && St_ScoutFree(order_of(e)))
			{
				g_lift_look[e] = now + 4.0;
				g_lay_from[e] = 0.0;
				what = find_lift(e, side, now);
				duty = what ? ST_DUTY_LIFT : ST_DUTY_MEND;
			}
			if (!what && duty == ST_DUTY_MEND && get_pcvar_num(g_cv_lay) && St_ScoutFree(order_of(e)))
			{
				new bool:look = !looked && now >= g_lay_look[e];   // the places are weighed by one Engineer a side and second, by each every 6 seconds
				if (look)
				{
					looked = true;
					g_lay_look[e] = now + 6.0;
				}
				duty = find_mine(e, side, now) ? ST_DUTY_MINE : (look && find_sentry(e, side, now) ? ST_DUTY_SENTRY : ST_DUTY_NONE);
				what = duty == ST_DUTY_NONE ? 0 : e;
				if (!what && look)
				{
					what = find_pack(e, side, now);
					duty = what ? ST_DUTY_PACK : ST_DUTY_NONE;
				}
			}
			if (what)
			{
				begin(e, duty, what, left, now);
				go_on(e, now);
				given++;
				if (duty == ST_DUTY_HEAL && what > g_maxplayers)
				{
					g_n_soldiers++;
				}
				else if (duty == ST_DUTY_HEAL && !is_user_bot(what))
				{
					g_n_people++;
				}
			}
		}
	}
	g_most_held = max(g_most_held, held());
}

/// One that may be waiting for help: left its health in percent, 0 dead or gone; below what it counts as badly hurt.
wait_one(e, side, what, left, below, Float:now)
{
	if (g_bad_at[e] > 0.0 && (g_bad_side[e] != side || g_bad_what[e] != what))
	{
		g_bad_at[e] = 0.0;   // another one under the same number
	}
	if (g_bad_at[e] <= 0.0)
	{
		if (left > 0 && left < below)
		{
			g_bad_at[e] = now;
			g_bad_side[e] = side;
			g_bad_what[e] = what;
		}
		return;
	}
	if (left > 0 && left < below)
	{
		return;
	}
	if (left > 0)
	{
		new Float:secs = now - g_bad_at[e];
		g_w_whole[side][what]++;
		g_w_secs[side][what] += secs;
		g_w_most[side][what] = floatmax(g_w_most[side][what], secs);
	}
	else
	{
		g_w_lost[side][what]++;
	}
	g_bad_at[e] = 0.0;
}

/// Once a second with st_duty_log 1: who and what is badly hurt, since when, and how it ended.
waits(Float:now)
{
	for (new e = 1; e < DU_ENTS; e++)
	{
		// who was badly hurt and is no more on the lists below: dead or gone
		if (g_bad_at[e] <= 0.0)
		{
			continue;
		}
		new l, bool:track, bool:crewed;
		if (g_bad_what[e] == 0)
		{
			l = (e <= g_maxplayers ? is_user_alive(e) != 0 : pev_valid(e) != 0) ? body_left(e) : 0;
		}
		else if (!thing(e, g_bad_side[e], l, track, crewed))
		{
			l = 0;
		}
		if (!l)
		{
			wait_one(e, g_bad_side[e], g_bad_what[e], 0, 100, now);
		}
	}
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (is_user_connected(p) && is_user_alive(p) && St_IsSide(st_side(p)))
		{
			wait_one(p, st_side(p), 0, body_left(p), ST_DUTY_HEAL_BELOW, now);
		}
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		new list[DU_UNITS], n = st_units_list(side, list, sizeof list, ST_UNIT_SOLDIER), l, bool:track, bool:crewed;
		for (new i = 0; i < n; i++)
		{
			if (list[i] > g_maxplayers && list[i] < DU_ENTS && pev_valid(list[i]))
			{
				wait_one(list[i], side, 0, body_left(list[i]), ST_DUTY_HEAL_BELOW, now);
			}
		}
		n = st_vehicle_list(side, list, ST_VEH_MAX);
		for (new i = 0; i < n; i++)
		{
			if (thing(list[i], side, l, track, crewed))
			{
				wait_one(list[i], side, 1, l, ST_DUTY_MEND_BELOW, now);
			}
		}
		for (new b = st_building_max(); b >= 1; b--)
		{
			new bs, t, kind, bool:alive, bool:ready;
			if (st_building_info(b, bs, t, kind, alive, ready) && alive && ready && bs == side && kind != ST_BLD_PAD && thing(t, side, l, track, crewed))
			{
				wait_one(t, side, 1, l, ST_DUTY_MEND_BELOW, now);
			}
		}
	}
	if (now - g_wait_log >= 60.0 || now < g_wait_log)
	{
		g_wait_log = now;
		new text[320];
		for (new side = 1; side <= St_Sides(); side++)
		{
			wait_line(side, text, charsmax(text));
			log_amx("[ST DUTY] %s", text);
		}
	}
}

wait_line(side, text[], len)
{
	new n = formatex(text, len, "duties %s, side %d", (get_pcvar_num(g_cv_on) > 0 && (!g_only || g_only == side)) ? "on" : "off", side);
	for (new w = 0; w < 2; w++)
	{
		n += formatex(text[n], len - n, "%s %s badly hurt: %d well again after %.1f s (longest %.1f), %d lost", w ? ";" : ":", w ? "vehicles and buildings" : "men",
			g_w_whole[side][w], g_w_whole[side][w] ? g_w_secs[side][w] / float(g_w_whole[side][w]) : 0.0, g_w_most[side][w], g_w_lost[side][w]);
	}
	formatex(text[n], len - n, "; in sight %d%% of the map's places, knew %d%% of the enemy's buildings", g_cover_of[side] ? floatround(float(g_cover[side]) * 100.0 / float(g_cover_of[side])) : 0,
		g_known_of[side] ? floatround(float(g_known[side]) * 100.0 / float(g_known_of[side])) : 0);
}

/// With st_duty_log 1, once a second: how much of the map the side has in sight, and how many of the enemy's buildings it knows.
sight_count(side, Float:now)
{
	for (new i = 1; i <= g_places; i++)
	{
		g_cover_of[side]++;
		g_cover[side] += now - g_looked[i][side] < float(ST_SCOUT_OLD) ? 1 : 0;
	}
	for (new b = st_building_max(); b >= 1; b--)
	{
		new bs, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bs, ent, kind, alive, ready) && alive && St_IsFoe(side, bs))
		{
			g_known_of[side]++;
			g_known[side] += st_side_knows_building(side, b) ? 1 : 0;
		}
	}
}

/// Whether each vehicle stands: it hardly moved since the last look.
look_vehicles()
{
	new list[ST_VEH_MAX], n = st_vehicle_list(0, list, sizeof list);
	for (new i = 0; i < n; i++)
	{
		new v = list[i];
		if (v < 1 || v >= DU_ENTS || !pev_valid(v))
		{
			continue;
		}
		new Float:o[3];
		pev(v, pev_origin, o);
		g_stands[v] = get_distance_f(o, g_was[v]) < DU_STANDS;
		g_was[v][0] = o[0];
		g_was[v][1] = o[1];
		g_was[v][2] = o[2];
	}
}

/// Whether a duty may take this bot now.
bool:take(e, side, Float:now)
{
	new us, order, groups, Float:pt[3], Float:o[3];
	if (!is_user_alive(e) || !st_unit_info(e, us, order, pt, groups) || (g_have_busy && st_seat_busy(e)))
	{
		return false;
	}
	pev(e, pev_origin, o);
	return St_DutyTake(g_duty[e] != ST_DUTY_NONE || now < g_free_at[e], persons(e, side, order), st_vehicle_seat(e) != 0, fights(e, now), order,
		order == ST_ORDER_NONE ? 0 : floatround(flat(o, pt)), order == ST_ORDER_NONE ? 1 : mates_near(e, pt), body_left(e)) == ST_DT_OK;
}

/// The order a unit has, 0 none.
order_of(e)
{
	new us, order, groups, Float:pt[3];
	return st_unit_info(e, us, order, pt, groups) ? order : ST_ORDER_MOVE;
}

/// How many go to him, or are there, for a duty.
at_it(what, duty)
{
	new n = 0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		n += g_duty[p] == duty && g_for[p] == what ? 1 : 0;
	}
	return n;
}

/// The wounded one a Medic goes to: 0 nobody.
find_wounded(e, side, Float:now, &left)
{
	if (st_medpack_charges(e) <= 0)
	{
		return 0;
	}
	new Float:o[3], Float:p[3], best = 0, bests = -1;
	pev(e, pev_origin, o);
	for (new i = -g_maxplayers; i < g_units; i++)
	{
		new t = i < 0 ? -i : g_unit[i];
		if (i >= 0 && t <= g_maxplayers)
		{
			continue;   // a bot: among the players already
		}
		if (t == e || (g_block[e] == t && now < g_block_until[e]) || !patient(t, side))
		{
			continue;
		}
		new l = body_left(t);
		if (l >= ST_DUTY_HEAL_BELOW)
		{
			continue;
		}
		pev(t, pev_origin, p);
		new s = St_DutyHeal(l, floatround(flat(o, p)), floatround(p[2] - o[2]), foes_near(p), t <= g_maxplayers && !is_user_bot(t));
		if (s >= 0 && (best == 0 || s < bests) && !at_it(t, ST_DUTY_HEAL))
		{
			best = t;
			bests = s;
			left = l;
		}
	}
	return best;
}

/// The vehicle, building or sentry an Engineer goes to: 0 none.
find_damaged(e, side, Float:now, &left)
{
	new Float:o[3], best = 0, bests = -1, list[ST_VEH_MAX], bool:idle = St_ScoutFree(order_of(e));
	pev(e, pev_origin, o);
	new n = st_vehicle_list(side, list, sizeof list), most = st_building_max();
	for (new i = -most; i < n; i++)
	{
		new t = 0;
		if (i < 0)
		{
			new bs, kind, bool:alive, bool:ready;
			if (!st_building_info(-i, bs, t, kind, alive, ready) || !alive || !ready || bs != side || kind == ST_BLD_PAD)
			{
				continue;   // a frame is the builders' work
			}
		}
		else
		{
			t = list[i];
		}
		new l, bool:track, bool:crewed;
		if ((g_block[e] == t && now < g_block_until[e]) || !thing(t, side, l, track, crewed) || (l >= (idle ? ST_DUTY_MEND_IDLE : ST_DUTY_MEND_BELOW) && !track))
		{
			continue;
		}
		if (i >= 0 && !g_stands[t])
		{
			g_mend_no[0]++;
			continue;
		}
		new Float:p[3];
		box_near(t, o, 0.0, p);
		new s = St_DutyMend(l, floatround(flat(o, p)), floatround(p[2] - o[2]), foes_near(p), track, crewed, at_it(t, ST_DUTY_MEND), idle);
		if (s < 0)
		{
			g_mend_no[foes_near(p) >= ST_DUTY_MEND_FOES ? 1 : (at_it(t, ST_DUTY_MEND) >= ST_DUTY_MEND_CREW ? 2 : 3)]++;
		}
		if (s >= 0 && (best == 0 || s < bests))
		{
			best = t;
			bests = s;
			left = l;
		}
	}
	return best;
}

/// Five times a second: who is there works.
public work()
{
	if (!active())
	{
		return;
	}
	new Float:now = get_gametime();
	for (new e = 1; e <= g_maxplayers; e++)
	{
		if (g_duty[e] != ST_DUTY_HEAL && g_duty[e] != ST_DUTY_MEND)
		{
			continue;
		}
		new t = g_for[e];
		if (!is_user_alive(e) || !pev_valid(t))
		{
			continue;
		}
		if (g_duty[e] == ST_DUTY_HEAL)
		{
			if (g_have_medic && st_medpack_can_heal(e, t))
			{
				st_medpack_heal(e, t);
			}
			continue;
		}
		new Float:at[3];
		if ((pev(e, pev_button) & IN_ATTACK) || way_left(e, at, false) > 0.0)
		{
			continue;
		}
		new worked;
		if (st_vehicle_of(t))
		{
			worked = st_vehicle_repair(e, t);
		}
		else if (g_have_sentry && st_sentry_is(t))
		{
			worked = st_sentry_torch(e, t);
		}
		else
		{
			worked = st_build_work(e, t);
		}
		if (worked && g_event > 0 && ts_getuserwpn(e) != ST_TORCH_WEAPON)   // with the torch in its hands the game shows it (st_botwork.inc)
		{
			// the sparks and the hiss people see and hear from a torch
			new Float:o[3], Float:angles[3], Float:hit[3];
			pev(e, pev_origin, o);
			box_near(t, o, 0.0, hit);
			angles[1] = floatatan2(hit[1] - o[1], hit[0] - o[0], degrees);
			engfunc(EngFunc_PlaybackEvent, 0, e, g_event, 0.0, hit, angles, 0.0, 0.0, t, DU_STROKE, 1, 0);
		}
		if (g_there_at[e] <= 0.0)
		{
			g_there_at[e] = now;
			g_n_there[ST_DUTY_MEND]++;
			g_walk[ST_DUTY_MEND] += now - g_since[e];
		}
	}
}

/// Nobody does this duty any more.
drop_kind(duty, Float:now)
{
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (g_duty[p] == duty)
		{
			over(p, ST_DE_GONE, g_have_st && pev_valid(p) != 0, now);
		}
	}
}

/// The duties are off; keep: all but the ways for rounds.
drop_all(Float:now, bool:keep)
{
	g_places = 0;   // a new match begins with everything looked at
	arrayset(g_ai_place, 0, sizeof g_ai_place);
	for (new side = 1; side <= St_Sides(); side++)
	{
		arrayset(g_sight_n[side], 0, DU_SIGHTS);
	}
	for (new e = 1; e < DU_ENTS; e++)
	{
		if (g_duty[e] != ST_DUTY_NONE && !(keep && g_duty[e] == ST_DUTY_REARM))
		{
			over(e, ST_DE_GONE, g_have_st && pev_valid(e) != 0, now);
		}
	}
}

/* ---- what the others say ------------------------------------------------------------------------------------------- */

/// st_units: a unit's order ended. Not by this plugin's own order: a duty that held it is over, whoever has it now keeps it.
public st_unit_order_end(unit, kind, reason)
{
	if (g_giving || unit < 1 || unit >= DU_ENTS || g_duty[unit] == ST_DUTY_NONE)
	{
		return;
	}
	new Float:now = get_gametime();
	switch (reason)
	{
		case ST_END_REPLACED, ST_END_RELEASED: over(unit, ST_DE_TAKEN, false, now);
		case ST_END_LAPSED: over(unit, ST_DE_NOWAY, false, now);
		case ST_END_DIED: over(unit, ST_DE_DIED, false, now);
	}
}

public st_medpack_healed(medic, target, hp)
{
	if (medic >= 1 && medic <= g_maxplayers && is_user_bot(medic))
	{
		g_heals++;
		g_healed_hp += hp;
	}
}

public client_disconnected(id)
{
	if (g_duty[id] != ST_DUTY_NONE)
	{
		over(id, ST_DE_DIED, false, get_gametime());
	}
	g_hp[id] = 0;
	g_hurt_at[id] = 0.0;
	g_lay_look[id] = 0.0;
	g_lift_look[id] = 0.0;
	rounds_new(id);
	g_rearm_at[id] = 0.0;
	g_free_at[id] = 0.0;
	g_block[id] = 0;
}

/// st_duty_has(unit): 1 while a duty holds this unit.
public nat_has(plugin, params)
{
	new e = get_param(1);
	return (e >= 1 && e < DU_ENTS && g_duty[e] != ST_DUTY_NONE) ? 1 : 0;
}

/// st_duty_unseen(side, from[3], far, skip, at[3], &age): see st_api.inc.
public nat_unseen(plugin, params)
{
	new side = get_param(1), far = get_param(3), skip = get_param(4), best = 0, bests = -1, Float:from[3], Float:now = get_gametime();
	if (!St_IsSide(side) || !g_have_st)
	{
		return 0;
	}
	get_array_f(2, from, 3);
	for (new i = 1; i <= g_places; i++)
	{
		new age = floatround(now - g_looked[i][side]), dist = floatround(flat(from, g_place[i]));
		if (i == skip || age < ST_SCOUT_OLD || dist > far)
		{
			continue;
		}
		new owner = g_place_zone[i] ? st_zone_owner(g_place_zone[i]) : (g_place_node[i] ? st_node_owner(g_place_node[i]) : g_place_base[i]);
		if (owner == side)
		{
			continue;
		}
		new s = St_ScoutWorth(age, min(dist, ST_SCOUT_FAR), 0, 0, St_IsFoe(side, owner), at_it(i, ST_DUTY_SCOUT));
		if (s > bests && towers_near(side, g_place[i]) == 0)   // the towers are asked last: that is the dear part
		{
			best = i;
			bests = s;
		}
	}
	if (best)
	{
		set_array_f(5, g_place[best], 3);
		set_param_byref(6, floatround(now - g_looked[best][side]));
	}
	return best;
}

/// st_duty_looked(side, place): see st_api.inc.
public nat_looked(plugin, params)
{
	new side = get_param(1), i = get_param(2);
	if (!St_IsSide(side) || i < 1 || i > g_places)
	{
		return 0;
	}
	new Float:now = get_gametime();
	g_ai_place[side] = i;
	g_ai_until[side] = now + 10.0;
	return max(floatround(now - g_looked[i][side]), 0);
}

/* ---- the numbers --------------------------------------------------------------------------------------------------- */

line(duty, text[], len)
{
	new n = formatex(text, len, "%s: %d begun, %d there after %.1f s", g_dname[duty], g_n_begun[duty], g_n_there[duty],
		g_n_there[duty] ? g_walk[duty] / float(g_n_there[duty]) : 0.0);
	if (duty == ST_DUTY_MINE || duty == ST_DUTY_SENTRY)
	{
		n += formatex(text[n], len - n, ", %d laid or stood, %d refused (both kinds), %d died on the way", duty == ST_DUTY_MINE ? g_n_laid : g_n_stood, g_n_refused, g_n_lost[duty]);
	}
	else if (duty == ST_DUTY_PACK)
	{
		n += formatex(text[n], len - n, ", %d sentries packed up, %d died on the way", g_n_packed, g_n_lost[duty]);
	}
	else if (duty == ST_DUTY_LIFT)
	{
		n += formatex(text[n], len - n, ", %d enemy mines lifted, %d died on the way", g_n_lifted, g_n_lost[duty]);
	}
	else if (duty == ST_DUTY_SCOUT)
	{
		n += formatex(text[n], len - n, ", %d places looked at, %d turned back before that, %d came home, %d died before they looked", g_n_seen, g_n_turned, g_n_home, g_n_lost[duty]);
	}
	else if (duty == ST_DUTY_SATCHEL)
	{
		n += formatex(text[n], len - n, ", %d placed, %d went off or were taken off, %d died on the way", g_n_placed, g_n_blown, g_n_lost[duty]);
	}
	else if (duty == ST_DUTY_REARM)
	{
		n += formatex(text[n], len - n, ", %d got their rounds, on the way %d died and %d got stuck", g_n_rearmed, g_n_lost[duty], g_n_stuck[duty]);
	}
	else if (duty != ST_DUTY_WAIT)
	{
		n += formatex(text[n], len - n, ", %d points of health put back, on the way %d died and %d got stuck", g_n_good[duty], g_n_lost[duty], g_n_stuck[duty]);
	}
	for (new k = 1; k <= ST_DE_KINDS; k++)
	{
		if (g_n_end[duty][k])
		{
			n += formatex(text[n], len - n, ", %s %d", g_ename[k], g_n_end[duty][k]);
		}
	}
}

/// Once a minute while they change.
tell_log(Float:now)
{
	new sum = g_heals;
	for (new d = 1; d <= ST_DUTY_KINDS; d++)
	{
		sum += g_n_begun[d];
	}
	if (sum == g_told_sum || (now - g_told_log < 60.0 && now >= g_told_log))
	{
		return;
	}
	g_told_sum = sum;
	g_told_log = now;
	new text[320];
	for (new d = 1; d <= ST_DUTY_KINDS; d++)
	{
		line(d, text, charsmax(text));
		log_amx("[ST DUTY] %s", text);
	}
	log_amx("[ST DUTY] gone to %d people and %d soldiers; bot Medics healed players %d times, %d health; at most %d of a side held at once.",
		g_n_people, g_n_soldiers, g_heals, g_healed_hp, g_most_held);
	log_amx("[ST DUTY] whole again: %d bots, %d soldiers, %d people healed; %d vehicles, %d buildings or sentries repaired.",
		g_n_kind[0], g_n_kind[1], g_n_kind[2], g_n_kind[3], g_n_kind[4]);
}

public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	new text[320], Float:now = get_gametime(), arg[8];
	read_argv(1, arg, charsmax(arg));
	if (equali(arg, "side"))
	{
		if (!St_DevAccess(id, ADMIN_CFG, cid, 1))
		{
			return PLUGIN_HANDLED;
		}
		read_argv(2, arg, charsmax(arg));
		g_only = clamp(str_to_num(arg), 0, St_Sides());
		if (g_only)
		{
			console_print(id, "[ST DUTY] duties for side %d alone.", g_only);
		}
		else
		{
			console_print(id, "[ST DUTY] duties for all sides.");
		}
		return PLUGIN_HANDLED;
	}
	console_print(id, "[ST DUTY] %s, for rounds to an Armory %s, natives: person %d guard %d medpack %d rounds %d", active() ? "on" : "off", rearms() ? "on" : "off", g_have_person,
		g_have_guard, g_have_medic, g_have_state);
	for (new e = 1; e < DU_ENTS; e++)
	{
		if (g_duty[e] != ST_DUTY_NONE)
		{
			console_print(id, "  unit %d side %d: %s %d for %.0f s, %s", e, side_of(e), g_dname[g_duty[e]], g_for[e], now - g_since[e],
				g_there_at[e] > 0.0 ? "there" : "on its way");
		}
	}
	for (new d = 1; d <= ST_DUTY_KINDS; d++)
	{
		line(d, text, charsmax(text));
		console_print(id, "  %s", text);
	}
	console_print(id, "  gone to %d people and %d soldiers; bot Medics healed players %d times, %d health; at most %d of a side held at once",
		g_n_people, g_n_soldiers, g_heals, g_healed_hp, g_most_held);
	console_print(id, "  whole again: %d bots, %d soldiers, %d people healed; %d vehicles, %d buildings or sentries repaired",
		g_n_kind[0], g_n_kind[1], g_n_kind[2], g_n_kind[3], g_n_kind[4]);
	console_print(id, "  damaged things an Engineer looked at and left: %d times it drove, %d enemies there, %d Engineers enough, %d too far",
		g_mend_no[0], g_mend_no[1], g_mend_no[2], g_mend_no[3]);
	if (get_pcvar_num(g_cv_log))
	{
		for (new side = 1; side <= St_Sides(); side++)
		{
			wait_line(side, text, charsmax(text));
			console_print(id, "  %s", text);
		}
	}
	return PLUGIN_HANDLED;
}
