/*
 * st_bots.sma -- STRATEGY: the server is filled with bots, and they make way for people (docs\STRATEGY.txt 18; the owner,
 * 2026-12-21: 63 bots by default, one slot left to join, a bot leaving for each player who does).
 *
 * The bots themselves are the match mode's to fill (tsm_bots: ts_matchmode's task_bot_fill adds or kicks one every 2 s). This
 * plugin only says how many, on a Strategy map:
 *
 *   target = min(st_bots, slots - st_bots_free - people)      people: connecting, playing, spectating, HLTV
 *
 * st_bots (63; -1: tsm_bots is left alone), st_bots_free (1), st_bots_join_gap (0.2: tsm_bot_flow_interval on these maps,
 * so that the bots are on their sides within a minute; 0: left alone). Read every second: a mapconfig or rcon changes them.
 *
 * WHICH BOT LEAVES. The match mode kicks the first bot it finds, whatever it is doing, so this plugin kicks first and only then
 * lowers tsm_bots: it takes a bot of the bigger side, never the commander, one on foot before one aboard a vehicle, a dead one
 * before a live one. One a second.
 *
 * THE LAST BOT. With the people all but filling the server the target is 0, and tsm_bots 0 means "bots off" to the match mode
 * (it stops filling and clears rcbot's quota). That is what is wanted then; when a person leaves, tsm_bots goes to 1 again and
 * the match mode turns them back on.
 *
 * THEIR CLASSES (st_bot_classes 1; docs\STRATEGY.txt 10.5). The match mode gives every bot tsm_bot_class, one class for all. Here each side's
 * bots are a mix (st_bots.inc: Combat Engineers, Medics, Heavies, Breachers, a few Marksmen and Recon, the rest Assault) within
 * st_class_limits, and a person comes first: a place of every capped class stays open while people are on the side, and a bot gives its
 * class up when they fill it. A class goes on before the match is in play (st_class_now: body, kit and record at once) or while the bot is
 * dead, so what it wears, what it carries and what the scoreboard says agree. tsm_bot_class itself is never changed. A Breacher bot
 * plants its kit's demolition charges on an enemy building it stands at (st_build_charge).
 *
 * THEIR KITS. A bot carries its class's kit and nothing else. Two things gave it other guns: a bot that comes to its side while the match is in
 * play is spawned by the game and armed by nobody (the match mode arms at the round's start and at the waves), and rcbot makes every bot
 * three guns of its own choice at each spawn, in every mode. So once a second (bot_kits, St_BotKitDo) a bot nobody armed this life is put on
 * its class and armed where it stands, and guns that are not its kit's are taken off. rcbot itself makes none while
 * its rcbot_kit_only is 1 (CHANGE 37), which this plugin sets on these maps alone.
 *
 * Leaving the map puts tsm_bots back as it was. ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <fakemeta>
#include <tsm_api>
#include <st_api>
#include <st_side>
#include <st_sphere>   // the walk over the entities near a point
#include <st_bots>

#define PLUGIN  "ST Bots"
#define VERSION "0.1"
#define AUTHOR  "tsm"

#define TASK_NOW 7610

#define BC_BREACHER   5      // tsm_class5
#define BC_A_SECOND   6      // living bots given another class a second before play (each is armed again)
#define BC_CHARGE_AT  200.0  // how near a building's box is looked for; st_build_charge has the reach itself

new g_cv_bots, g_cv_free, g_cv_tsm, g_cv_gap, g_cv_tsmgap;
new Float:g_saved_gap = -1.0;  // tsm_bot_flow_interval as it was, -1 not changed
new g_saved = -1;            // tsm_bots as it was before this map's first change, -1 not changed
new g_cv_empty;
new g_cv_halt;
new g_saved_halt = -1;       // tsm_halt_humans as it was, -1 not changed
new g_empty;                 // seconds a match has run with no person here
new bool:g_on;
new bool:g_have_st = true;
new bool:g_have_tsm = true;
new bool:g_have_now = true;     // st_loadout with st_class_now
new bool:g_have_met = true;     // st_aicmdr with st_ai_met
new bool:g_have_charge = true;  // st_build with st_build_charge
new g_cv_classes, g_cv_limits;

// this life of a bot
new bool:g_have_kit = true;     // st_loadout with st_kit_look
new bool:g_up[65];              // it was alive at the last look
new Float:g_up_at[65];          // since when
new Float:g_arm_at[65];         // when it was armed, 0 not
new g_arm_as[65];               // as which class
new bool:g_seen[65];            // the first look at its kit is done
new g_n_late, g_n_given, g_n_tidied, g_n_tidy_new, g_n_told;   // this map: armed by nobody, armed again, guns taken off (of them within 10 s of the arm), told
new Float:g_kit_told;

public plugin_natives()
{
	set_native_filter("native_filter");
}

public native_filter(const name[], index, trap)
{
	if (!trap)
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_class_now"))
	{
		g_have_now = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_ai_met"))
	{
		g_have_met = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_kit_", 7))
	{
		g_have_kit = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_build_charge"))
	{
		g_have_charge = false;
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

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_bots = register_cvar("st_bots",      "63");   // bots a Strategy map is filled with, slots allowing; -1: tsm_bots is left alone
	g_cv_free = register_cvar("st_bots_free", "1");    // slots kept empty for people to join
	g_cv_gap  = register_cvar("st_bots_join_gap", "0.2"); // seconds between the bots the match mode puts on their sides here; 0: its own
	g_cv_empty = register_cvar("st_empty_reset", "60");  // a match nobody is left in is cancelled after this many seconds (0: never)
	g_cv_classes = register_cvar("st_bot_classes", "1"); // 1: each side's bots are a mix of classes; 0: all as tsm_bot_class says
	register_event("DeathMsg", "ev_death", "a");
	new map[32];
	get_mapname(map, charsmax(map));
	g_on = equali(map, "h9_st_", 6) != 0;
}

public plugin_cfg()
{
	g_cv_tsm = get_cvar_pointer("tsm_bots");
	g_cv_tsmgap = get_cvar_pointer("tsm_bot_flow_interval");
	g_cv_halt = get_cvar_pointer("tsm_halt_humans");
	g_cv_limits = get_cvar_pointer("st_class_limits");
	if (g_on && g_cv_tsm)
	{
		set_task(5.0, "start");   // after ts_strategy.cfg and the map's own config
	}
}

public start()
{
	update();
	set_task(1.0, "update", _, _, _, "b");
}

public plugin_end()
{
	restore_gap();
	restore_halt();
	if (g_on && cvar_exists("rcbot_kit_only"))
	{
		set_cvar_num("rcbot_kit_only", 0);
	}
	if (g_saved >= 0 && g_cv_tsm)
	{
		set_pcvar_num(g_cv_tsm, g_saved);
	}
}

restore_halt()
{
	if (g_saved_halt >= 0 && g_cv_halt)
	{
		set_pcvar_num(g_cv_halt, g_saved_halt);
		g_saved_halt = -1;
	}
}

restore_gap()
{
	if (g_saved_gap >= 0.0 && g_cv_tsmgap)
	{
		set_pcvar_float(g_cv_tsmgap, g_saved_gap);
		g_saved_gap = -1.0;
	}
}

// A person connecting takes a slot: a bot makes way at once, not at the next second.
public client_connect(id)
{
	if (g_on && g_cv_tsm && !is_user_bot(id))
	{
		remove_task(TASK_NOW);
		set_task(0.1, "update", TASK_NOW);
	}
}

/// The people holding slots.
people()
{
	new n = 0, most = get_maxplayers();
	for (new id = 1; id <= most; id++)
	{
		if (is_user_connecting(id) || (is_user_connected(id) && !is_user_bot(id)))
		{
			n++;
		}
	}
	return n;
}

public update()
{
	if (g_have_st && !st_active())
	{
		return;
	}
	if (g_have_kit && cvar_exists("rcbot_kit_only") && !get_cvar_num("rcbot_kit_only"))
	{
		set_cvar_num("rcbot_kit_only", 1);   // the bot library's own three guns a life are left out
	}
	empty_check();
	bot_lives();
	bot_classes();
	bot_kits();
	bot_charges();
	new want = get_pcvar_num(g_cv_bots);
	new Float:gap = get_pcvar_float(g_cv_gap);
	if (want >= 0 && gap > 0.0 && g_cv_tsmgap)
	{
		// 63 bots at the match mode's own pace are minutes getting onto their sides
		if (g_saved_gap < 0.0)
		{
			g_saved_gap = get_pcvar_float(g_cv_tsmgap);
		}
		set_pcvar_float(g_cv_tsmgap, gap);
	}
	else
	{
		restore_gap();
	}
	// With bots filling the sides, one person leaving must not halt everybody's match (ts_matchmode's rule for the people alone).
	if (want >= 0 && g_cv_halt)
	{
		if (g_saved_halt < 0)
		{
			g_saved_halt = get_pcvar_num(g_cv_halt);
		}
		set_pcvar_num(g_cv_halt, 0);
	}
	else
	{
		restore_halt();
	}
	if (want < 0)
	{
		if (g_saved >= 0)
		{
			set_pcvar_num(g_cv_tsm, g_saved);
			g_saved = -1;
		}
		return;
	}
	new target = St_BotTarget(want, get_maxplayers(), get_pcvar_num(g_cv_free), people());
	new bots = 0, most = get_maxplayers();
	for (new id = 1; id <= most; id++)
	{
		if (is_user_connected(id) && is_user_bot(id))
		{
			bots++;
		}
	}
	if (bots > target)
	{
		new out = pick_leaver();
		if (out)
		{
			server_cmd("kick #%d", get_user_userid(out));
			server_exec();
			bots--;
		}
	}
	// never below what is on: the match mode would kick a bot of its own choosing
	new set = max(target, bots);
	if (set != get_pcvar_num(g_cv_tsm))
	{
		if (g_saved < 0)
		{
			g_saved = get_pcvar_num(g_cv_tsm);
		}
		set_pcvar_num(g_cv_tsm, set);
	}
}

/// A class's limit in st_class_limits: 0 none, below 0 not played. The Assault never has one.
class_cap(cls)
{
	if (cls <= 1 || !g_cv_limits)
	{
		return 0;
	}
	new list[96], tok[8], rest[96];
	get_pcvar_string(g_cv_limits, list, charsmax(list));
	for (new i = 1; list[0]; i++)
	{
		strtok(list, tok, charsmax(tok), rest, charsmax(rest), ',', 1);
		if (i == cls)
		{
			return str_to_num(tok);
		}
		copy(list, charsmax(list), rest);
	}
	return 0;
}

/// Each side's bots put on their classes: a living one before play, any time a dead one, for its next life.
bot_classes()
{
	if (!g_have_st || !g_have_tsm || !g_cv_classes || get_pcvar_num(g_cv_classes) <= 0)
	{
		return;
	}
	new phase = st_phase();
	if (phase < ST_PHASE_VOTE || phase > ST_PHASE_PLAY)
	{
		return;
	}
	new most = get_maxplayers(), budget = BC_A_SECOND;
	for (new side = 1; side <= St_Sides(); side++)
	{
		new have[ST_BC_COUNT + 1], held[ST_BC_COUNT + 1], want[ST_BC_COUNT + 1], bots = 0, humans = 0;
		for (new id = 1; id <= most; id++)
		{
			if (!is_user_connected(id) || is_user_hltv(id) || st_side(id) != side)
			{
				continue;
			}
			new c = tsm_class_of(id);
			if (is_user_bot(id))
			{
				bots++;
				if (c >= 1 && c <= ST_BC_COUNT)
				{
					have[c]++;
				}
			}
			else
			{
				humans++;
				if (c >= 1 && c <= ST_BC_COUNT)
				{
					held[c]++;
				}
			}
		}
		if (!bots)
		{
			continue;
		}
		new armour = 0, air = 0, foot = 0, siege = 0;
		if (g_have_met && !st_ai_met(side, armour, air, foot, siege))
		{
			armour = foot = siege = 0;
		}
		for (new c = 1; c <= ST_BC_COUNT; c++)
		{
			want[c] = St_BotClassWantLean(c, bots, class_cap(c), humans, held[c], St_BotClassLean(c, armour, foot, siege));
		}
		for (new id = 1; id <= most; id++)
		{
			if (!is_user_connected(id) || !is_user_bot(id) || st_side(id) != side)
			{
				continue;
			}
			new bool:alive = is_user_alive(id) != 0;
			new bool:raw = alive && phase >= ST_PHASE_PLAY && g_have_kit && g_arm_at[id] <= 0.0;   // it came in play: armed by nobody yet
			if (alive && ((phase >= ST_PHASE_PLAY && !raw) || budget <= 0 || !g_have_now))
			{
				continue;
			}
			if (raw && (get_gametime() - g_up_at[id] < 1.0 || st_vehicle_seat(id)))
			{
				continue;
			}
			new old = tsm_class_of(id), next = St_BotClassNext(old, have, want);
			if (next == old)
			{
				continue;
			}
			if (raw)
			{
				budget--;
				if (!st_kit_give(id, next))
				{
					continue;
				}
				g_n_late++;
				kit_on(id);
			}
			else if (alive)
			{
				budget--;
				if (!st_class_now(id, next))
				{
					continue;
				}
				kit_on(id);
			}
			else if (!tsm_set_class(id, next))
			{
				continue;
			}
			if (old >= 1 && old <= ST_BC_COUNT)
			{
				have[old]--;
			}
			have[next]++;
		}
	}
}

/// The core has armed a player: at the round going live, and at a wave.
public tsm_armed(id)
{
	if (g_on && id >= 1 && id < sizeof g_arm_at && is_user_connected(id) && is_user_bot(id) && g_have_tsm)
	{
		g_arm_at[id] = get_gametime();
		g_arm_as[id] = tsm_class_of(id);
		g_seen[id] = false;
	}
}

public ev_death()
{
	new id = read_data(2);
	if (id >= 1 && id < sizeof g_up)
	{
		g_up[id] = false;
		g_arm_at[id] = 0.0;
	}
}

public client_putinserver(id)
{
	if (id >= 1 && id < sizeof g_up)
	{
		g_up[id] = false;
		g_arm_at[id] = 0.0;
	}
}

/// This plugin armed it.
kit_on(id)
{
	g_arm_at[id] = get_gametime();
	g_arm_as[id] = tsm_class_of(id);
	g_seen[id] = true;
}

/// Who stood up since the last look.
bot_lives()
{
	new most = get_maxplayers();
	for (new id = 1; id <= most; id++)
	{
		new bool:up = is_user_connected(id) && is_user_bot(id) && is_user_alive(id);
		if (up && !g_up[id])
		{
			g_up_at[id] = get_gametime();
			g_seen[id] = false;
		}
		g_up[id] = up;
	}
}

/// Every living bot's weapons against its class's kit, once a second: armed where nobody armed it, foreign guns taken off.
bot_kits()
{
	if (!g_have_st || !g_have_tsm || !g_have_kit)
	{
		return;
	}
	new phase = st_phase(), Float:now = get_gametime();
	if (phase < ST_PHASE_VOTE || phase > ST_PHASE_PLAY)
	{
		return;
	}
	new most = get_maxplayers(), budget = BC_A_SECOND;
	for (new id = 1; id <= most && budget > 0; id++)
	{
		if (!g_up[id] || !is_user_alive(id) || st_side(id) < 1 || st_vehicle_seat(id))
		{
			continue;
		}
		new cls = tsm_class_of(id), extra, missing;
		if (st_kit_look(id, extra, missing) < 0)
		{
			continue;   // no class yet: bot_classes gives one
		}
		new bool:armed = g_arm_at[id] > 0.0;
		new what = St_BotKitDo(g_seen[id], armed, floatround((now - (armed ? g_arm_at[id] : g_up_at[id])) * 10.0), cls, armed ? g_arm_as[id] : cls,
			extra, missing);
		if (what == ST_BK_WAIT)
		{
			continue;
		}
		if (what == ST_BK_GIVE && st_kit_give(id, 0))
		{
			budget--;
			if (armed)
			{
				g_n_given++;
			}
			else
			{
				g_n_late++;
			}
			kit_on(id);
		}
		else if (what == ST_BK_TIDY)
		{
			g_n_tidy_new += (now - g_arm_at[id] < 10.0) ? 1 : 0;
			g_n_tidied += st_kit_tidy(id);
		}
		g_seen[id] = true;
	}
	new all = g_n_late + g_n_given + g_n_tidied;
	if (all != g_n_told && (now - g_kit_told >= 60.0 || now < g_kit_told))
	{
		g_n_told = all;
		g_kit_told = now;
		log_amx("[STRATEGY] bots' kits since the map began: %d came in play with no kit and got theirs, %d armed again, %d foreign guns taken off (%d times just after a spawn).",
			g_n_late, g_n_given, g_n_tidied, g_n_tidy_new);
	}
}

/// A Breacher bot at an enemy building, frame or command truck plants one of its kit's charges (st_build_charge checks all of it).
bot_charges()
{
	if (!g_have_st || !g_have_tsm || !g_have_charge || st_phase() != ST_PHASE_PLAY)
	{
		return;
	}
	new most = get_maxplayers();
	for (new id = 1; id <= most; id++)
	{
		if (!is_user_alive(id) || !is_user_bot(id) || tsm_class_of(id) != BC_BREACHER || st_vehicle_seat(id))
		{
			continue;
		}
		new Float:o[3], ent = 0, cls[24];
		pev(id, pev_origin, o);
		while ((ent = st_sphere_next(ent, o, BC_CHARGE_AT)) > 0)
		{
			pev(ent, pev_classname, cls, charsmax(cls));
			if (equal(cls, "st_building") && !pev(ent, pev_team))
			{
				continue;   // the map's own barricades are nobody's: his charges are for the enemy's buildings
			}
			if ((equal(cls, "st_building") || equal(cls, "turret") || equal(cls, "h9_veh_truck")) && st_build_charge(id, ent))
			{
				break;
			}
		}
	}
}

/// People here to play or watch: connecting, playing, spectating; not bots, not HLTV.
present()
{
	new n = 0, most = get_maxplayers();
	for (new id = 1; id <= most; id++)
	{
		if (is_user_connecting(id) || (is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id)))
		{
			n++;
		}
	}
	return n;
}

/// A match the last person left is cancelled: back to a clean lobby, where bots alone wait (docs\STRATEGY.txt 18).
empty_check()
{
	if (!g_have_st)
	{
		return;
	}
	new phase = st_phase();
	new after = get_pcvar_num(g_cv_empty);
	new bool:test = cvar_exists("st_ai_test") && get_cvar_num("st_ai_test") != 0;   // st_aitest: an AI against AI match
	g_empty = St_EmptyStep(g_empty, phase >= ST_PHASE_VOTE && phase <= ST_PHASE_PLAY, present(), test, after);
	if (g_empty > 0 && g_empty >= after)
	{
		g_empty = 0;
		log_amx("[STRATEGY] nobody is left in the match: it is cancelled, back to the lobby.");
		server_cmd("amx_match_cancel");
	}
}

/// The bot to take out: the bigger side's, never a commander, on foot before aboard, dead before alive. 0 none.
pick_leaver()
{
	new most = get_maxplayers(), count[ST_SIDES + 1], side;
	for (new id = 1; id <= most; id++)
	{
		if (is_user_connected(id))
		{
			side = g_have_st ? st_side(id) : 0;
			if (St_IsSide(side))
			{
				count[side]++;
			}
		}
	}
	new best = 0, bests = -1, seat;
	for (new id = 1; id <= most; id++)
	{
		if (!is_user_connected(id) || !is_user_bot(id) || (g_have_st && st_is_commander(id)))
		{
			continue;
		}
		side = g_have_st ? st_side(id) : 0;
		new mine = 0, other = 0;
		if (St_IsSide(side))
		{
			mine = count[side];
			// against the smallest of the other sides
			for (new foe = St_NextFoe(side, 0), first = foe; foe; foe = St_NextFoe(side, foe))
			{
				other = (foe == first) ? count[foe] : min(other, count[foe]);
			}
		}
		new score = St_BotLeaveScore(side, mine, other, (g_have_st && st_vehicle_seat(id, seat) > 0) ? 1 : 0, is_user_alive(id) ? 1 : 0);
		if (score > bests)
		{
			best = id;
			bests = score;
		}
	}
	return best;
}
