/*
 * st_medic.sma -- STRATEGY: the Medic's MEDPACK (docs\STRATEGY.txt 10.3), every rule of a heal, on ts_strategy (include\st_api.inc).
 *
 * THE MEDPACK is weapon 49 of H9's reTS (TSW_MEDPACK; export-weapons\medpack): a held tool made only on a Strategy map (a map named
 * h9_st_), never sold, never dropped. st_loadout hands it to every Medic at each spawn (st_medpack_weapon), outside the kit's slots.
 *   left mouse button    heal the teammate it points at (reTS finds him: a line, then a head-sized hull, 96 units from the eye)
 *   right mouse button   heal myself, at st_medpack_self percent of a heal
 *   E on a teammate      the Strategy UI's context menu calls st_medpack_heal (and asks st_medpack_can_heal to show "Heal")
 *
 * A HEAL. It starts when every check passes (who may heal whom, below), then CHANNELS for st_medpack_channel seconds: a green beam
 * from the medpack to the patient, a hum, a bar under both players' crosshairs. At its end the patient gets st_medpack_heal health
 * (never past his class's own health, tsm_class_hp), one charge is used and the cooldown starts; both see the number, the patient's
 * screen flashes green, a chime plays. The channel BREAKS (nothing healed, no charge used, st_medpack_retry seconds before the next)
 * when: the two are more than st_medpack_leash apart, the medic loses st_medpack_break health or more in one tenth of a second (a hard
 * hit; a scratch does not stop him), either dies, leaves, changes side or takes a vehicle seat, or the match ends. A patient who is
 * full by its end (another medic, an Armory) costs nothing either.
 *
 * A SOLDIER of the side (msscript's faction AI) is healed by the same rules from the use key's menu; its patient is its entity.
 *
 * WHO MAY HEAL WHOM (st_medpack_can_heal answers this without a word; st_medpack_heal says why not, with the medpack's buzz):
 *   the medic: alive, a Medic (tsm_class_of_perk(TSM_PERK_MEDIC)), not in a vehicle seat, not already channelling, his cooldown
 *              over, a charge left;
 *   the patient: alive, on the medic's side (st_side), not in a vehicle seat, below his class's health, within st_medpack_range
 *              (centre to centre), not already in another medic's channel; himself only through the self-heal;
 *   the match: a Strategy map in its lobby, vote, countdown or play (not after the end).
 *
 * CHARGES. st_medpack_charges at each spawn; an Armory's resupply fills them again (st_loadout calls st_medpack_refill); with
 * st_medpack_recharge above 0 one comes back on its own every that many seconds.
 *
 * BOTS. RCBot never holds the medpack (its weapon table gives 49 no fire and no priority). Instead, with st_medpack_bots 1, this
 * plugin heals for a bot Medic: once a second he heals the most wounded teammate or AI soldier within reach (below st_medpack_bot_pct
 * of his health), else himself when he is below it, by the same rules and the same channel, which breaks if he walks away.
 * Who sends him to the wounded farther off is st_duty.
 *
 * HOW THE GAME AND THE CLIENTS ARE TOLD. reTS (SDK-licensed) and the plugins (GPL) share no code. A press of the medpack plays the
 * event events/h9_stwork.sc with iparam2 3 (TS_STWORK_MEDPACK): invoker the medic, iparam1 the player pointed at (0 none), bparam2 1
 * for the right button. This plugin reads it (fakemeta's FM_PlaybackEvent) and plays the same event back for the clients to draw
 * (reTS cl_dll\h9_medpack_fx.cpp): iparam2 4 START (fparam1 the channel's seconds), 5 DONE (fparam1 the health given), 6 STOP,
 * 7 DENIED (to the medic alone); invoker the medic, iparam1 the patient. The medpack's back screen hears of the charges and the cooldown
 * from the message H9StMed (send_status), to the holder alone.
 *
 * THE ONE HEAL. ts_matchmode's Medic perk heals a teammate with E (tsm_medic_range units along his look); on a Strategy map E on a
 * teammate is the Strategy context menu's, and the medpack is the one heal (docs\STRATEGY.txt 10.3). So while Strategy has claimed
 * the map this plugin holds tsm_medic_range at 0 (asserted each second; what it was is put back at the map's end): the perk's look
 * reaches nobody. Every other mode keeps it as it is.
 *
 * ONLY IN STRATEGY. Off an h9_st_ map the event is not precached, no hook or timer is made and every native answers 0; with
 * ts_strategy missing the native filter lets it load, inert.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 * Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <fakemeta>
#include <fun>
#include <tsm_api>
#include <st_api>
#include <st_sphere>  // the walk over the entities near a point
#include <st_medic>   // the rules themselves (St_MedWhy, St_MedAmount, St_MedBreak ...), tested by tools\strategy\st_medic.test.mjs
#include <st_side>

#define PLUGIN  "ST Medic"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define MD_EVENT        "events/h9_stwork.sc"
#define MD_PRESS        3       // iparam2: a press of the medpack (reTS)
#define MD_START        4       // iparam2: a heal begins (this plugin)
#define MD_DONE         5
#define MD_STOP         6
#define MD_DENIED       7

#define MD_SLOTS        (MAX_PLAYERS + 1)
#define MD_TASK_TICK    74901
#define MD_TASK_BOTS    74902
#define MD_TICK         0.1

// why a heal cannot start or broke off: ST_MED_* (include\st_medic.inc)

new g_event;                        // events/h9_stwork.sc's index; 0 off a Strategy map
new g_msg_status;                   // the message H9StMed (the medpack's back screen); 0 off a Strategy map
new g_maxplayers;
new bool:g_have_st = true;          // cleared by the native filter: ts_strategy missing
new bool:g_have_tsm = true;         // ts_matchmode missing
new bool:g_have_veh = true;         // st_vehicles missing (nobody is ever seated then)
new g_fw_healed = -1;

new g_cv_heal, g_cv_self, g_cv_channel, g_cv_range, g_cv_leash, g_cv_break, g_cv_charges, g_cv_cooldown, g_cv_retry;
new g_cv_recharge, g_cv_bots, g_cv_bot_pct;

new g_charges[MD_SLOTS];
new Float:g_ready_at[MD_SLOTS];     // his cooldown ends
new Float:g_recharge_at[MD_SLOTS];  // the next charge comes back on its own (st_medpack_recharge)
new g_patient[MD_SLOTS];            // his channel's patient, 0 none
new Float:g_end_at[MD_SLOTS];       // when it lands
new g_last_hp[MD_SLOTS];            // his health at the last tick (a hard hit breaks it)
new bool:g_told[MD_SLOTS];          // the how-to line, once a map
new g_medrange_was = -1;            // tsm_medic_range before this map held it at 0 (hold_core_heal)

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_medic");
	register_native("st_medpack_heal",     "nat_heal");
	register_native("st_medpack_can_heal", "nat_can_heal");
	register_native("st_medpack_charges",  "nat_charges");
	register_native("st_medpack_refill",   "nat_refill");
}

/// Every st_* and tsm_* native may be missing: a missing one answers 0, and the plugin stays inert where the core is missing.
public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_vehicle_", 11))
	{
		g_have_veh = false;
		return PLUGIN_HANDLED;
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
	if (equali(map, "h9_st_", 6))
	{
		g_event = engfunc(EngFunc_PrecacheEvent, 1, MD_EVENT);
		g_msg_status = engfunc(EngFunc_RegUserMsg, "H9StMed", 3);
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_maxplayers = get_maxplayers();

	// configs\ts_strategy.cfg explains each (its "the Medic's medpack" part); docs\STRATEGY.txt 10.3 the rules.
	g_cv_heal     = register_cvar("st_medpack_heal",     "40");
	g_cv_self     = register_cvar("st_medpack_self",     "50");
	g_cv_channel  = register_cvar("st_medpack_channel",  "1.5");
	g_cv_range    = register_cvar("st_medpack_range",    "80");
	g_cv_leash    = register_cvar("st_medpack_leash",    "128");
	g_cv_break    = register_cvar("st_medpack_break",    "20");
	g_cv_charges  = register_cvar("st_medpack_charges",  "4");
	g_cv_cooldown = register_cvar("st_medpack_cooldown", "4");
	g_cv_retry    = register_cvar("st_medpack_retry",    "1.5");
	g_cv_recharge = register_cvar("st_medpack_recharge", "0");
	g_cv_bots     = register_cvar("st_medpack_bots",     "1");
	g_cv_bot_pct  = register_cvar("st_medpack_bot_pct",  "70");

	g_fw_healed = CreateMultiForward("st_medpack_healed", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	if (g_event > 0)
	{
		register_forward(FM_PlaybackEvent, "fw_playback");
		set_task(MD_TICK, "task_tick", MD_TASK_TICK, _, _, "b");
		set_task(1.0, "task_bots", MD_TASK_BOTS, _, _, "b");
	}
}

public client_putinserver(id)
{
	clear_player(id);
	g_told[id] = false;
}

public client_disconnected(id)
{
	stop_heals_of(id);
	clear_player(id);
}

clear_player(id)
{
	if (id < 1 || id >= MD_SLOTS)
	{
		return;
	}
	g_charges[id] = 0;
	g_ready_at[id] = 0.0;
	g_recharge_at[id] = 0.0;
	g_patient[id] = 0;
	g_end_at[id] = 0.0;
	g_last_hp[id] = 0;
}

/* ---- the gates ------------------------------------------------------------------------------------------------- */

bool:active()
{
	if (g_event <= 0 || !g_have_st || !g_have_tsm || !st_active())
	{
		return false;
	}
	new phase = st_phase();
	return phase >= ST_PHASE_LOBBY && phase <= ST_PHASE_PLAY;
}

bool:valid_id(id)
{
	return id >= 1 && id <= g_maxplayers && id < MD_SLOTS && is_user_connected(id);
}

bool:is_medic(id)
{
	new cls = tsm_class_of(id);
	return cls > 0 && cls == tsm_class_of_perk(TSM_PERK_MEDIC);
}

bool:is_seated(id)
{
	return g_have_veh && st_vehicle_seat(id) > 0;
}

player_side(id)
{
	new side = st_side(id);
	if (!St_IsSide(side))
	{
		side = tsm_side_of(id);
	}
	return (St_IsSide(side)) ? side : 0;
}

/// One of msscript's faction soldiers, living and in the open (one riding in a vehicle is not drawn: nobody reaches him).
bool:soldier(ent)
{
	if (ent <= g_maxplayers || !pev_valid(ent) || pev(ent, pev_deadflag) != DEAD_NO)
	{
		return false;
	}
	new mark[16], Float:hp;
	pev(ent, pev_noise1, mark, charsmax(mark));
	pev(ent, pev_health, hp);
	return equal(mark, "ms_guard") && hp > 0.0 && !(pev(ent, pev_effects) & EF_NODRAW);
}

/// A patient: a player by his slot, or a soldier by its entity.
bool:patient_alive(t)
{
	return (t > g_maxplayers) ? soldier(t) : (valid_id(t) && is_user_alive(t) != 0);
}

patient_side(t)
{
	if (t <= g_maxplayers)
	{
		return player_side(t);
	}
	new side = pev(t, pev_team);
	return (St_IsSide(side)) ? side : 0;
}

patient_hp(t)
{
	if (t <= g_maxplayers)
	{
		return get_user_health(t);
	}
	new Float:hp;
	pev(t, pev_health, hp);
	return floatround(hp, floatround_ceil);
}

patient_max(t)
{
	if (t <= g_maxplayers)
	{
		return max_health(t);
	}
	new Float:most;
	pev(t, pev_max_health, most);
	return max(floatround(most), patient_hp(t));
}

patient_name(t, name[], len)
{
	if (t <= g_maxplayers)
	{
		get_user_name(t, name, len);
	}
	else
	{
		copy(name, len, "the soldier");
	}
}

max_health(id)
{
	new hp = tsm_class_hp(id);
	return hp > 0 ? hp : 100;
}

Float:distance(a, b)
{
	new Float:oa[3], Float:ob[3];
	pev(a, pev_origin, oa);
	pev(b, pev_origin, ob);
	return get_distance_f(oa, ob);
}

/// The medic channelling on a patient now, 0 none.
healer_of(patient)
{
	for (new m = 1; m <= g_maxplayers && m < MD_SLOTS; m++)
	{
		if (g_patient[m] == patient)
		{
			return m;
		}
	}
	return 0;
}

/// Whether medic may start a heal of target now: ST_MED_OK, or why not (the rule is St_MedWhy's).
why_not(medic, target)
{
	new bool:on = active();
	new bool:ok_medic = on && valid_id(medic) && is_medic(medic);
	new bool:palive = patient_alive(target);
	new bool:self = target == medic;
	new dist = 0, bool:same = true, bool:pseated = false, bool:mech = false, hp = 0, top = 100, bool:taken = false;
	if (ok_medic && palive)
	{
		if (!self)
		{
			new side = player_side(medic);
			same = side != 0 && patient_side(target) == side;
			dist = floatround(distance(medic, target));
			pseated = target <= g_maxplayers && is_seated(target);
		}
		new mcls = tsm_class_of_perk(TSM_PERK_MECH);
		mech = target <= g_maxplayers && mcls > 0 && tsm_class_of(target) == mcls;
		hp = patient_hp(target);
		top = patient_max(target);
		taken = healer_of(target) != 0;
	}
	return St_MedWhy(on, ok_medic, ok_medic && is_user_alive(medic) != 0, ok_medic && is_seated(medic), ok_medic && g_patient[medic] != 0,
		ok_medic && get_gametime() < g_ready_at[medic], ok_medic ? g_charges[medic] : 0, palive, self, same, dist,
		floatround(get_pcvar_float(g_cv_range)), pseated, mech, hp, top, taken);
}

/// Tells a medic why a heal did not start, with the medpack's buzz.
deny(medic, target, why)
{
	if (why == ST_MED_OFF || !valid_id(medic))
	{
		return;
	}
	new name[32];
	if (patient_alive(target))
	{
		patient_name(target, name, charsmax(name));
	}
	switch (why)
	{
		case ST_MED_NOT_MEDIC: st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "Only a Medic can use the medpack");
		case ST_MED_SEATED: st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "Leave the vehicle to heal");
		case ST_MED_BUSY: st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "Already healing");
		case ST_MED_COOLING: st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack recharging", "", "Medpack recharging: %.1f s", g_ready_at[medic] - get_gametime());
		case ST_MED_EMPTY: st_notify(medic, ST_NK_DENIED, ST_NL_WARN | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack empty", "", "Medpack empty: refill at an Armory");
		case ST_MED_NOBODY: st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "Aim at a wounded teammate (right click: heal yourself)");
		case ST_MED_ENEMY: st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "%s is not on your side", name);
		case ST_MED_FULL:
		{
			if (medic == target)
			{
				st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "You are at full health");
			}
			else
			{
				st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "%s is at full health", name);
			}
		}
		case ST_MED_FAR: st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "Get closer to %s", name);
		case ST_MED_TAKEN: st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "%s is already being healed", name);
		case ST_MED_PSEATED: st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "%s is in a vehicle", name);
		case ST_MED_MECH: st_notify(medic, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Medpack", "", "A Mech cannot be healed");
	}
	if (why != ST_MED_DEAD && is_user_alive(medic))
	{
		play(medic, target > 0 ? target : medic, MD_DENIED, 0.0, FEV_HOSTONLY);
	}
}

/// Plays the heal's event for the clients: invoker the medic, iparam1 the patient, iparam2 the kind, fparam1 its number.
play(medic, patient, kind, Float:f1, flags = FEV_RELIABLE)
{
	if (g_event <= 0 || !valid_id(medic))
	{
		return;
	}
	new Float:origin[3], Float:angles[3];
	pev(patient_alive(patient) ? patient : medic, pev_origin, origin);
	pev(medic, pev_v_angle, angles);
	engfunc(EngFunc_PlaybackEvent, flags, medic, g_event, 0.0, origin, angles, f1, 0.0, patient, kind, 0, 0);
}

/*
 * The medpack's back screen in its holder's first-person view (reTS cl_dll\h9_medpack_fx.cpp): the message H9StMed to him alone,
 * byte his charges, byte the most he carries (st_medpack_charges; 0 for anyone but a Medic), byte the cooldown left in tenths of a
 * second (at most 25.5). Sent when any of them changes: an arm, a heal landing or broken off, a refill, a charge back on its own.
 * Never to a bot. A game without the medpack's client has no hook for it and passes it by.
 */
send_status(id)
{
	if (g_msg_status <= 0 || !valid_id(id) || is_user_bot(id))
	{
		return;
	}
	new bool:medic = active() && is_medic(id);
	new most = medic ? clamp(get_pcvar_num(g_cv_charges), 0, 255) : 0;
	new tenths = medic ? clamp(floatround((g_ready_at[id] - get_gametime()) * 10.0, floatround_ceil), 0, 255) : 0;
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_status, Float:{0.0, 0.0, 0.0}, id);
	write_byte(medic ? clamp(g_charges[id], 0, 255) : 0);
	write_byte(most);
	write_byte(tenths);
	message_end();
}

/* ---- a heal ---------------------------------------------------------------------------------------------------- */

/// Starts a heal when every check passes; else tells the medic why (say false: a menu's question, nothing told). 1 started.
start_heal(medic, target, bool:say)
{
	new why = why_not(medic, target);
	if (why != ST_MED_OK)
	{
		if (say)
		{
			deny(medic, target, why);
		}
		return 0;
	}
	new Float:secs = floatmax(get_pcvar_float(g_cv_channel), 0.1);
	g_patient[medic] = target;
	g_end_at[medic] = get_gametime() + secs;
	g_last_hp[medic] = get_user_health(medic);
	play(medic, target, MD_START, secs);
	return 1;
}

/// A channel broken off: nothing healed, no charge used, a short wait before the next.
break_heal(medic, const why[] = "")
{
	new target = g_patient[medic];
	if (target == 0)
	{
		return;
	}
	g_patient[medic] = 0;
	g_ready_at[medic] = floatmax(g_ready_at[medic], get_gametime() + get_pcvar_float(g_cv_retry));
	send_status(medic);
	play(medic, target, MD_STOP, 0.0);
	if (why[0] && is_user_connected(medic) && !is_user_bot(medic))
	{
		st_notify(medic, ST_NK_MEDIC, ST_NL_WARN | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Heal interrupted", "", "Heal interrupted: %s", why);
	}
}

/// Ends every channel a player is in, as the medic or as the patient (a death, a disconnect).
stop_heals_of(id)
{
	if (id < 1 || id >= MD_SLOTS)
	{
		return;
	}
	if (g_patient[id] != 0)
	{
		break_heal(id);
	}
	for (new m = 1; m <= g_maxplayers && m < MD_SLOTS; m++)
	{
		if (g_patient[m] == id)
		{
			break_heal(m, "your patient is gone");
		}
	}
}

/// The channel's end: the health, the charge, the cooldown, the number.
land_heal(medic)
{
	new target = g_patient[medic];
	g_patient[medic] = 0;
	if (!patient_alive(target))
	{
		return;
	}
	new cur = patient_hp(target);
	new given = St_MedAmount(cur, patient_max(target), get_pcvar_num(g_cv_heal), get_pcvar_num(g_cv_self), target == medic);
	new after = cur + given;
	if (given <= 0)
	{
		// full already (another medic, an Armory): nothing used
		g_ready_at[medic] = get_gametime() + get_pcvar_float(g_cv_retry);
		play(medic, target, MD_STOP, 0.0);
		send_status(medic);
		return;
	}
	if (target > g_maxplayers)
	{
		// msscript keeps a soldier's health of its own beside the engine's: its command sets both
		server_cmd("msscript_npc_heal %d %d", target, given);
		server_exec();
	}
	else
	{
		set_user_health(target, after);
	}
	g_charges[medic] = St_MedChargesAfter(g_charges[medic], false, 0);
	new Float:now = get_gametime();
	g_ready_at[medic] = now + get_pcvar_float(g_cv_cooldown);
	if (g_recharge_at[medic] < now)
	{
		g_recharge_at[medic] = now + get_pcvar_float(g_cv_recharge);
	}
	play(medic, target, MD_DONE, float(given));
	send_status(medic);

	new most = get_pcvar_num(g_cv_charges);
	if (!is_user_bot(medic))
	{
		if (target == medic)
		{
			st_notify(medic, ST_NK_MEDIC, ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Healed", "", "+%d HP   Medpack %d/%d", given, g_charges[medic], most);
		}
		else
		{
			new name[32];
			patient_name(target, name, charsmax(name));
			st_notify(medic, ST_NK_MEDIC, ST_NF_GOOD | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Healed", "", "Healed %s +%d HP   Medpack %d/%d", name, given, g_charges[medic], most);
		}
	}
	if (target != medic && target <= g_maxplayers && is_user_connected(target) && !is_user_bot(target) && st_notify_has(target))
	{
		// the patient hears who healed him (new, H9 games only: an old game never had this line)
		new mname[32];
		get_user_name(medic, mname, charsmax(mname));
		st_notify(target, ST_NK_MEDIC, ST_NF_GOOD | ST_NF_PERSONAL, 0, "Healed", "", "%s healed you: +%d HP.", mname, given);
	}
	if (g_fw_healed != -1 && target <= g_maxplayers)   // its listeners take a player
	{
		new ret;
		ExecuteForward(g_fw_healed, ret, medic, target, given);
	}
}

/* ---- the game's press ------------------------------------------------------------------------------------------ */

/// A press of the medpack (reTS plays it, TS_STWORK_MEDPACK): the left button heals the player pointed at, the right one the medic.
public fw_playback(flags, invoker, eventid, Float:delay, Float:origin[3], Float:angles[3], Float:f1, Float:f2, i1, i2, b1, b2)
{
	if (eventid != g_event || g_event <= 0 || i2 != MD_PRESS || invoker < 1 || invoker > g_maxplayers)
	{
		return FMRES_IGNORED;
	}
	if (!is_user_alive(invoker) || !active())
	{
		return FMRES_IGNORED;
	}
	start_heal(invoker, b2 ? invoker : (b1 ? i1 : 0), true);
	return FMRES_IGNORED;
}

/* ---- the timers ------------------------------------------------------------------------------------------------ */

/// Every tenth of a second: the channels (break or land) and the charges that come back on their own.
public task_tick()
{
	new bool:on = active();
	new Float:now = get_gametime();
	new Float:leash = get_pcvar_float(g_cv_leash);
	new hard = get_pcvar_num(g_cv_break);
	for (new m = 1; m <= g_maxplayers && m < MD_SLOTS; m++)
	{
		new target = g_patient[m];
		if (target != 0)
		{
			new bool:malive = is_user_connected(m) && is_user_alive(m);
			new bool:palive = patient_alive(target);
			new bool:both = malive && palive;
			new hp = malive ? get_user_health(m) : 0;
			new why = St_MedBreak(on, malive, palive, !both || target == m || patient_side(target) == player_side(m),
				both && (is_seated(m) || (target != m && target <= g_maxplayers && is_seated(target))), (both && target != m) ? floatround(distance(m, target)) : 0,
				floatround(leash), g_last_hp[m] - hp, hard);
			switch (why)
			{
				case ST_MED_OK:
				{
					g_last_hp[m] = hp;
					if (now >= g_end_at[m])
					{
						land_heal(m);
					}
				}
				case ST_MED_GONE: break_heal(m, malive ? "your patient is down" : "");
				case ST_MED_SEATED: break_heal(m, "vehicle");
				case ST_MED_LEASH: break_heal(m, "out of reach");
				case ST_MED_HIT: break_heal(m, "you were hit");
				default: break_heal(m);
			}
		}
		// a charge back on its own
		new Float:every = get_pcvar_float(g_cv_recharge);
		if (on && every > 0.0 && is_user_connected(m) && is_user_alive(m) && is_medic(m))
		{
			new most = get_pcvar_num(g_cv_charges);
			if (g_charges[m] >= most)
			{
				g_recharge_at[m] = now + every;
			}
			else if (now >= g_recharge_at[m])
			{
				g_charges[m]++;
				g_recharge_at[m] = now + every;
				send_status(m);
			}
		}
	}
}

/// Once a second: each bot Medic heals the most wounded teammate within reach, else himself, when one is below st_medpack_bot_pct.
/// THE ONE HEAL: ts_matchmode's E-heal of the Medic perk reaches nobody while Strategy has claimed the map (tsm_medic_range 0).
hold_core_heal()
{
	if (!g_have_st || !g_have_tsm || !st_active())
	{
		return;
	}
	new pc = get_cvar_pointer("tsm_medic_range");
	if (!pc)
	{
		return;
	}
	if (g_medrange_was < 0)
	{
		g_medrange_was = get_pcvar_num(pc);
	}
	if (get_pcvar_num(pc) != 0)
	{
		set_pcvar_num(pc, 0);
	}
}

public plugin_end()
{
	if (g_medrange_was >= 0)
	{
		new pc = get_cvar_pointer("tsm_medic_range");
		if (pc)
		{
			set_pcvar_num(pc, g_medrange_was);
		}
	}
}

public task_bots()
{
	hold_core_heal();
	if (!active() || !get_pcvar_num(g_cv_bots))
	{
		return;
	}
	new Float:now = get_gametime(), pct = clamp(get_pcvar_num(g_cv_bot_pct), 1, 100);
	new Float:range = get_pcvar_float(g_cv_range);
	for (new m = 1; m <= g_maxplayers && m < MD_SLOTS; m++)
	{
		if (!is_user_connected(m) || !is_user_bot(m) || !is_user_alive(m) || g_patient[m] != 0 || g_charges[m] <= 0
			|| now < g_ready_at[m] || !is_medic(m))
		{
			continue;
		}
		new side = player_side(m), best = 0, best_left = 101;
		for (new t = 1; t <= g_maxplayers; t++)
		{
			if (t == m || !is_user_connected(t) || !is_user_alive(t) || player_side(t) != side || healer_of(t) != 0)
			{
				continue;
			}
			new left = St_MedLeft(get_user_health(t), max_health(t));
			if (St_MedBotBetter(left, pct, best, best_left) && distance(m, t) <= range)
			{
				best = t;
				best_left = left;
			}
		}
		// the side's AI soldiers in reach, by the same choice
		new Float:o[3], ent = 0;
		pev(m, pev_origin, o);
		while ((ent = st_sphere_next(ent, o, range)) > 0)
		{
			if (!soldier(ent) || patient_side(ent) != side || healer_of(ent) != 0)
			{
				continue;
			}
			new left = St_MedLeft(patient_hp(ent), patient_max(ent));
			if (St_MedBotBetter(left, pct, best, best_left) && distance(m, ent) <= range)
			{
				best = ent;
				best_left = left;
			}
		}
		if (best == 0 && St_MedBotBetter(St_MedLeft(get_user_health(m), max_health(m)), pct, 0, 0))
		{
			best = m;
		}
		if (best != 0)
		{
			start_heal(m, best, false);
		}
	}
}

/* ---- the match's hooks ----------------------------------------------------------------------------------------- */

/// A player armed (each spawn, a class change): a Medic's charges full, his cooldown over; anyone else has none.
public tsm_armed(id)
{
	if (!valid_id(id) || g_event <= 0)
	{
		return;
	}
	stop_heals_of(id);
	if (!active() || !is_medic(id))
	{
		g_charges[id] = 0;
		g_ready_at[id] = 0.0;
		send_status(id);
		return;
	}
	g_charges[id] = max(get_pcvar_num(g_cv_charges), 0);
	g_ready_at[id] = 0.0;
	g_recharge_at[id] = get_gametime() + get_pcvar_float(g_cv_recharge);
	send_status(id);
	if (!g_told[id] && !is_user_bot(id))
	{
		g_told[id] = true;
		st_notify(id, ST_NK_MEDIC, ST_NF_PERSONAL, 0, "Medpack", "", "Medpack: %d charges. Left click a wounded teammate, right click to heal yourself, refill at an Armory.", g_charges[id]);
	}
}

/// The match ended (or went back to its lobby): every channel stops.
public st_phase_changed(old, now)
{
	if (now < ST_PHASE_LOBBY || now > ST_PHASE_PLAY)
	{
		for (new m = 1; m <= g_maxplayers && m < MD_SLOTS; m++)
		{
			if (g_patient[m] != 0)
			{
				break_heal(m);
			}
		}
	}
}

/* ---- the natives ----------------------------------------------------------------------------------------------- */

public nat_heal(plugin, params)
{
	return start_heal(get_param(1), get_param(2), true);
}

public nat_can_heal(plugin, params)
{
	return why_not(get_param(1), get_param(2)) == ST_MED_OK ? 1 : 0;
}

public nat_charges(plugin, params)
{
	new id = get_param(1);
	new most = (active() && valid_id(id) && is_medic(id)) ? max(get_pcvar_num(g_cv_charges), 0) : 0;
	set_param_byref(2, most);
	return most > 0 ? g_charges[id] : 0;
}

public nat_refill(plugin, params)
{
	new id = get_param(1);
	if (!active() || !valid_id(id) || !is_medic(id))
	{
		return 0;
	}
	g_charges[id] = St_MedChargesAfter(g_charges[id], true, get_pcvar_num(g_cv_charges));
	send_status(id);
	return 1;
}
