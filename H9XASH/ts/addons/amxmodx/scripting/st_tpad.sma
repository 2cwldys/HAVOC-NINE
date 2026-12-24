/*
 * st_tpad.sma -- STRATEGY: the TELEPORTER KIT (docs\STRATEGY.txt 5.1b), on ts_strategy (include\st_api.inc) and ts_matchmode's
 * transporter pads (include\tsm_api.inc tsm_tpad_*: the pads, their pairs, their health and the ride are its own).
 *
 * WHO HAS THEM. A Combat Engineer gets two at each spawn (st_tpad_engineer 1), and again at an Armory's restock. Anybody else takes one at
 * his side's Armory: E on it, "Take a teleporter" (or st_take_teleporter beside it), for st_tpad_cost credits of the side's pool, never
 * into the respawn reserve.
 * HOW MANY. Two a player a life (st_tpad_carry), carried and standing together. A destroyed pad frees its place: an Armory gives another.
 * They are lost at death, and the pads go down with their owner (ts_matchmode's rule).
 * PLACING. The kit is weapon 53 of H9's reTS (h9_teleporter_set, told by st_tools): held, st_build shows where the pad would lie, green or
 * red, and the left mouse button lays it there (st_tpad_place). Two of one player's are a pair: his side steps on one and is at the other.
 * BACK IN THE HAND. E on his own pad and Pick up, or .pickup beside it.
 * Bots have none.
 *
 * ONLY IN STRATEGY. Off an h9_st_ map no command is made and every native answers 0.
 *
 * ASCII only. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <fakemeta>
#include <hamsandwich>
#include <tsm_api>
#include <st_api>
#include <st_field>
#include <st_side>
#include <st_menu>
#include <st_antiveh>
#include <st_tpad>

#define TP_SLOTS        (MAX_PLAYERS + 1)
#define TP_REACH        128.0           // .pickup and E on his own pad
#define TP_TASK_CLASS   75900           // + player

new bool:g_map, bool:g_have_st = true, bool:g_have_tsm = true;
new g_cv_on, g_cv_carry, g_cv_cost, g_cv_eng, g_cv_torch;
new g_kits[TP_SLOTS];                   // carried
new g_free[TP_SLOTS];                   // of those, the class's (they go back when he changes class)

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_tpad");
	register_native("st_tpad_on",      "nat_on");
	register_native("st_tpad_kits",    "nat_kits");
	register_native("st_tpad_place",   "nat_place");
	register_native("st_tpad_restock", "nat_restock");
	register_native("st_tpad_torch",   "nat_torch");
}

public native_filter(const name[], index, trap)
{
	if (equal(name, "st_menu_", 8))
	{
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

public plugin_init()
{
	register_plugin("ST Teleporter", "0.1", "HAVOC 9");
	g_cv_on = register_cvar("st_tpad", "1");                // 1: the teleporter kit; 0: the Engineer's pad under his feet, as before
	g_cv_carry = register_cvar("st_tpad_carry", "2");       // a player's, carried and standing together (0 to 2)
	g_cv_cost = register_cvar("st_tpad_cost", "60");        // credits for one at an Armory
	g_cv_eng = register_cvar("st_tpad_engineer", "1");      // 1: Combat Engineers get theirs free, at a spawn and at an Armory
	g_cv_torch = register_cvar("st_tpad_torch_rate", "40"); // health a second the Sapper's Torch puts back on a pad
	new map[32];
	get_mapname(map, charsmax(map));
	g_map = equali(map, "h9_st_", 6) != 0;
	if (!g_map)
	{
		return;
	}
	register_clcmd("st_take_teleporter", "cmd_take", -1, "- take a teleporter at your Armory");
	// .pickup by his own pad (listed after st_sentry and before ts_matchmode in plugins.ini)
	register_clcmd("say .pickup", "cmd_pickup");
	register_clcmd("say_team .pickup", "cmd_pickup");
	register_clcmd("pickup", "cmd_pickup");
	RegisterHam(Ham_Killed, "player", "fw_killed", 1);
}

bool:active()
{
	return g_map && g_have_st && g_have_tsm && st_active() && get_pcvar_num(g_cv_on) && tsm_tpad_on();
}

/// Who gets them free.
bool:is_free(id)
{
	new c = tsm_class_of(id);
	return get_pcvar_num(g_cv_eng) != 0 && c > 0 && c == tsm_class_of_perk(TSM_PERK_ENGINEER);
}

most()
{
	return St_TpMost(get_pcvar_num(g_cv_carry));
}

/* ---- the kits -------------------------------------------------------------------------------------------------------------- */

forget(id)
{
	if (id >= 1 && id < TP_SLOTS)
	{
		g_kits[id] = 0;
		g_free[id] = 0;
		remove_task(TP_TASK_CLASS + id);
	}
}

public client_putinserver(id)
{
	forget(id);
}

public client_disconnected(id)
{
	forget(id);
}

/// What he carries is lost with his life (what lies goes down by ts_matchmode's rule).
public fw_killed(id)
{
	forget(id);
}

/// A Combat Engineer's kits back up to the limit. How many were given.
restock(id)
{
	if (!active() || id < 1 || id >= TP_SLOTS || !is_user_alive(id) || is_user_bot(id))
	{
		return 0;
	}
	new give = St_TpGive(is_free(id), g_kits[id], tsm_tpad_count(id), most());
	g_kits[id] += give;
	g_free[id] += give;
	return give;
}

/// A spawn: nothing is left of the life before.
public tsm_armed(id)
{
	forget(id);
	restock(id);
}

/// st_loadout armed him again (an Armory, another class): looked at once his class is the new one.
public st_rearmed(id)
{
	if (g_map && id >= 1 && id < TP_SLOTS)
	{
		remove_task(TP_TASK_CLASS + id);
		set_task(0.3, "task_class", TP_TASK_CLASS + id);
	}
}

public task_class(task)
{
	new id = task - TP_TASK_CLASS;
	if (!active() || !is_user_alive(id))
	{
		return;
	}
	new back = St_TpBack(is_free(id), g_free[id], g_kits[id]);
	g_kits[id] -= back;
	if (!is_free(id))
	{
		g_free[id] = 0;
	}
	restock(id);
}

/* ---- taking one at the Armory ------------------------------------------------------------------------------------------------ */

bool:at_armory(id)
{
	new side = st_side(id), Float:me[3], Float:at[3];
	pev(id, pev_origin, me);
	new last = st_building_max();
	for (new b = 1; b <= last; b++)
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

price(id)
{
	return is_free(id) ? 0 : max(get_pcvar_num(g_cv_cost), 0);
}

public cmd_take(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	take(id);
	return PLUGIN_HANDLED;
}

take(id)
{
	new side = st_side(id), cost = price(id);
	new bool:alive = is_user_alive(id) != 0;
	new why = St_AvTakeWhy(ST_AV_SATCHEL, side >= 1 && st_phase() == ST_PHASE_PLAY, alive, alive && at_armory(id), g_kits[id] + tsm_tpad_count(id), most(),
		side >= 1 ? st_pool_get(side) : 0, cost, cost > 0 ? st_reserve_now() : 0);
	new const text[][] = { "", "Not offered now.", "Not while dead.", "Go to your side's Armory.",
		"You have all your teleporters. Pick one up, or lose one, to take another.", "", "Your side is short of credits." };
	if (why != ST_AV_OK)
	{
		st_notify(id, ST_NK_DENIED, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Not taken", "", "%s", text[why]);
		return;
	}
	if (cost > 0)
	{
		st_pool_add(side, -cost);
	}
	else
	{
		g_free[id]++;
	}
	g_kits[id]++;
	in_hand(id);
	st_notify(id, ST_NK_KIT, ST_NF_PERSONAL | ST_NF_GOOD, 0, "Teleporter", "", "Teleporter taken (%d carried). Lay two: your side steps on one and comes out at the other.", g_kits[id]);
}

/// The kit into his hands, where the game library has it (its models are here).
in_hand(id)
{
	if (get_cvar_num("h9_teleporter") && !is_user_bot(id))
	{
		server_cmd("h9_teleporter_set %d %d select", id, g_kits[id]);
	}
}

/* ---- laying one, and picking it up --------------------------------------------------------------------------------------- */

/// One of his kits laid at org (st_build's ghost, every rule of its already checked). The pad's entity, 0 when refused (he is told why).
lay(id, side, const Float:org[3])
{
	if (!active() || !is_user_alive(id) || !St_IsSide(side))
	{
		return 0;
	}
	if (g_kits[id] <= 0)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No teleporter", "", "You carry no teleporter: take one at an Armory.");
		return 0;
	}
	new ent = tsm_tpad_stand(id, side, org);
	if (!ent)
	{
		return 0;
	}
	g_kits[id]--;
	if (g_free[id] > 0)
	{
		g_free[id]--;
	}
	set_pev(ent, pev_iuser1, ST_KIND_PAD);       // st_menu's E on it
	set_pev(ent, pev_iuser2, ST_BSTATE_DONE);
	new bool:pair = tsm_tpad_count(id) >= 2;
	st_notify(id, ST_NK_BUILDING, ST_NF_PERSONAL | ST_NF_GOOD, 0, "Teleporter", "", "%s", pair
		? "Teleporter laid: the pair is linked. Your side steps on either to reach the other." : "Teleporter laid. Lay a second one to link them.");
	return ent;
}

bool:pick_up(id, ent)
{
	new Float:me[3], Float:at[3];
	pev(id, pev_origin, me);
	pev(ent, pev_origin, at);
	if (get_distance_f(me, at) > TP_REACH || !tsm_tpad_take(ent))
	{
		return false;
	}
	g_kits[id]++;
	if (is_free(id))
	{
		g_free[id]++;
	}
	st_notify(id, ST_NK_BUILDING, ST_NF_PERSONAL, 0, "Teleporter", "", "Teleporter packed up: %d carried.", g_kits[id]);
	return true;
}

/// .pickup: his own pad, the nearest within reach; any other line goes on to the match mode.
public cmd_pickup(id)
{
	if (!active() || !is_user_alive(id))
	{
		return PLUGIN_CONTINUE;
	}
	new Float:me[3], Float:at[3], Float:near = TP_REACH, best = 0, e = -1;
	pev(id, pev_origin, me);
	while ((e = engfunc(EngFunc_FindEntityByString, e, "classname", "transporter")) > 0)
	{
		if (tsm_tpad_owner(e) != id)
		{
			continue;
		}
		pev(e, pev_origin, at);
		new Float:d = get_distance_f(me, at);
		if (d <= near)
		{
			near = d;
			best = e;
		}
	}
	return best && pick_up(id, best) ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
}

/* ---- E on an Armory and on a pad ------------------------------------------------------------------------------------------- */

public st_menu_ctx(id, ent, kind)
{
	if (!active() || kind != ST_CTX_BUILDING || ent <= 0 || !pev_valid(ent) || !is_user_alive(id))
	{
		return;
	}
	new note[34];
	if (pev(ent, pev_iuser1) == ST_KIND_ARMORY)
	{
		new have = g_kits[id] + tsm_tpad_count(id), cost = price(id);
		if (cost > 0)
		{
			formatex(note, charsmax(note), "%c%d, %d of %d", 0xA2, cost, have, most());
		}
		else
		{
			formatex(note, charsmax(note), "Free, %d of %d", have, most());
		}
		st_menu_row(have < most() ? STM_ON : 0, "Take a teleporter", note, "Lay two: your side steps on one and is at the other.", "tp_take");
		return;
	}
	new owner = tsm_tpad_owner(ent);
	if (!owner)
	{
		return;
	}
	new sub[48], name[32], Float:hp;
	get_user_name(owner, name, charsmax(name));
	pev(ent, pev_health, hp);
	formatex(sub, charsmax(sub), "%d / %d  %s", floatround(hp), get_cvar_num("tsm_transporter_hp"), name);
	st_menu_title("Teleporter", sub);
	if (owner == id)
	{
		st_menu_row(STM_ON, "Pick up", "Back into your hands", "", "tp_pickup");
		st_menu_row(STM_ON | STM_RED | STM_CONFIRM, "Destroy", "Gone: an Armory has another", "", "tp_destroy");
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!active() || !is_user_alive(id))
	{
		return;
	}
	if (equal(action, "tp_take"))
	{
		take(id);
	}
	else if (equal(action, "tp_pickup") && tsm_tpad_owner(ent) == id && pick_up(id, ent))
	{
		st_menu_close(id);
	}
	else if (equal(action, "tp_destroy") && tsm_tpad_owner(ent) == id && tsm_tpad_take(ent, true))
	{
		st_menu_close(id);
		st_notify(id, ST_NK_BUILDING, ST_NF_PERSONAL, 0, "Teleporter", "", "Teleporter destroyed.");
	}
}

/* ---- the natives ----------------------------------------------------------------------------------------------------------- */

public nat_on(plugin, params)
{
	return active();
}

public nat_kits(plugin, params)
{
	new id = get_param(1);
	return (active() && id >= 1 && id < TP_SLOTS) ? g_kits[id] : 0;
}

public nat_place(plugin, params)
{
	new Float:org[3];
	get_array_f(3, org, 3);
	return lay(get_param(1), get_param(2), org);
}

public nat_restock(plugin, params)
{
	return restock(get_param(1));
}

/// A stroke of the torch (0.2 s apart, st_tools): st_tpad_torch_rate health a second, by anyone of the pad's side.
public nat_torch(plugin, params)
{
	new id = get_param(1), ent = get_param(2), hp, full;
	if (!active() || !is_user_alive(id) || st_phase() != ST_PHASE_PLAY || !tsm_tpad_owner(ent) || st_side(id) != pev(ent, pev_team)
		|| !tsm_tpad_mend(ent, get_pcvar_float(g_cv_torch) * 0.2, hp, full))
	{
		return 0;
	}
	if (!is_user_bot(id))
	{
		st_notify_progress(id, ST_LIVE_BUILD, ST_NK_BUILDING, ST_NL_INFO, hp * 1000 / max(full, 1), 0.5, "Repairing the teleporter  %d / %d", hp, full);
	}
	return 1;
}
