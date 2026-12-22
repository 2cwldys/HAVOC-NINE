/*
 * st_lance.sma -- STRATEGY: the ORBITAL LANCE, the commander's laser barrage (docs\STRATEGY.txt 9), on the mode's core (ts_strategy,
 * include\st_api.inc); its rules are include\st_lance.inc's stocks, tested by tools\strategy\st_lance.test.mjs.
 *
 * WHO FIRES, WHERE. Only the side's commander, in play, once Orbital Lance (research item 12) is done, while no strike of his side is under
 * way and its cooldown (st_barrage_cooldown, counted from the firing) is over, when the pool pays st_barrage_cost and keeps the respawns'
 * reserve (st_respawn_reserve). The point must have a floor under it, lie at least st_barrage_own_gap from his own command truck, and be seen
 * by his side: within st_barrage_sight of one of its living players or AI units, a vehicle, a standing building or the truck (0: anywhere).
 * He picks it from the MAP tab (a click on the map: its mark menu's LANCE; a zone's page: "Orbital Lance on it"), the top-down view (LANCE [L],
 * then a click on the ground or the minimap), a zone's E menu, or .lance at his aim (the camera's middle in the view). Refused, he is told why.
 *
 * THE WARNING. For st_barrage_warn seconds everyone sees the ring: a red circle on the ground of st_barrage_radius plus one beam's blast (the
 * danger: nothing beyond it is hit), a thin red beam standing at its middle, and on the radars, the minimaps and the map. An alarm sounds at
 * the mark every second (heard to about st_barrage_alarm units), a rising charge in its last two seconds; a player inside it sees "ORBITAL
 * STRIKE" and the seconds left. Both sides see and hear the same: there is time to run. With st_barrage_bots 1 the AI units of both sides
 * inside it are walked out (an order of st_units: move out past the ring), and given back what they were doing after the strike.
 *
 * THE STRIKE. st_barrage_beams beams land over st_barrage_spread seconds in a pattern round the mark (St_LanceSpot: the first on the rim, each
 * next nearer the middle and turned across the ring, the last in the middle a beat later). Each comes down from the sky: a flash, a scorch on
 * the ground, a shake for those near, and st_barrage_damage within st_barrage_blast of where it lands, full in the blast's inner quarter and
 * falling to a fifth at its edge (St_LanceFalloff), through nothing solid. It reaches players (not inside a vehicle: the vehicle takes it),
 * msscript's soldiers and mutants, vehicles and buildings, frames, barricades and turrets; vehicles and buildings take st_barrage_structures
 * percent of it, the firing side's own things st_barrage_own percent (0: none). The enemy's are blamed on the commander.
 *
 * WHAT THE CLIENTS GET. A game that said "st_lance_hello 1" (client.dll's h9_stfx.cpp) gets the message H9StLance (include\st_lance.inc has
 * its bytes) and draws the ring, the beams, the flashes and the warning itself; every other game gets the same from the engine's own temporary
 * effects in the same red (beams of sprites/laserbeam.spr, rings, a light, red sparks). The sounds, the scorch decals and the shake are the server's, for all.
 * The side's players get STATE (researched, ready, cooling, the cost) for the commander's LANCE button, the map's mark menu and its chip.
 *
 * ONLY IN STRATEGY. Off an h9_st_ map nothing is precached, registered or sent and every command passes on; with ts_strategy missing the
 * native filter lets it load, inert.
 *
 * Written to the same rules as ts_matchmode.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 * Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <st_api>
#include <st_menu>
#include <st_lance>
#include <st_side>

#define PLUGIN  "ST Lance"
#define VERSION "0.1"
#define AUTHOR  "tsm"

// Printed by amx_st_lance, so there is never any doubt which build is loaded.
#define SL_BUILD "0.1-m4lance"

#define SL_SLOTS        129
#define SL_TICK         0.05
#define SL_TASK         75901
#define SL_FLEE_MAX     32
#define SL_FLEE_MARGIN  200     // units past the ring a fleeing unit walks to
#define SL_SKY          6000.0  // a beam's top when no sky is found over it
#define SL_SHAKE_NEAR   1800.0  // the shake reaches this far from a beam
#define SL_CLIENT_V     1       // the H9StLance this plugin writes ("st_lance_hello" answers it)

// sounds: tools\make-lance-sounds.py makes them (sound\h9\strategy\)
#define SL_SND_ALARM    "h9/strategy/lance_alarm.wav"
#define SL_SND_CHARGE   "h9/strategy/lance_charge.wav"
#define SL_SND_BEAM     "h9/strategy/lance_beam.wav"
#define SL_SND_UPLINK   "h9/strategy/lance_uplink.wav"
#define SL_SND_READY    "h9/strategy/lance_ready.wav"
#define SL_SND_DENY     "common/wpn_denyselect.wav"

// the engine's temporary effects (the fallback for a game without the Lance's own drawing)
#define TE_BEAMPOINTS     0
#define TE_STREAK_SPLASH  25
#define TE_BEAMCYLINDER   21
#define TE_DLIGHT         27
#define TE_WORLDDECAL     116
#define TE_WORLDDECALHIGH 117

// THE LANCE IS ONE RED (the owner's word): the client's h9_stfx_calc.h RING_RED and RING_HOT, the engine's effects the same
#define SL_RED_R          255
#define SL_RED_G          32
#define SL_RED_B          24
#define SL_HOT_R          255
#define SL_HOT_G          84
#define SL_HOT_B          70
#define SL_SPARK_COLOUR   247     // the particle palette's blood red

#define SL_DMG_BLAST     64
#define SL_DMG_ENERGY    1024
#define SL_FL_MONSTER    32
#define SL_CONTENTS_EMPTY -1
#define SL_CONTENTS_SKY   -6

new g_cv_on, g_cv_cost, g_cv_cool, g_cv_warn, g_cv_beams, g_cv_spread, g_cv_radius, g_cv_damage, g_cv_blast, g_cv_own, g_cv_struct;
new g_cv_gap, g_cv_sight, g_cv_alarm, g_cv_bots;
new g_msg;                       // H9StLance; 0 off a Strategy map
new g_msg_shake;
new g_spr_beam;
new g_decal[3];
new g_maxplayers;
new bool:g_strategy_map;
new bool:g_have_core = true;
new bool:g_have_units = true;
new bool:g_have_veh = true;
new bool:g_have_res = true;
new bool:g_have_cmd = true;
new g_fw_strike = -1;
new g_ticks;

// per player
new g_proto[SL_SLOTS];           // what his game said in st_lance_hello (0: the engine's effects)
new Float:g_told_at[SL_SLOTS];   // the last centre line of the warning a game without the drawing got
new g_state_sig[SL_SLOTS];       // the STATE he was last sent

// per side: the strike under way
new bool:g_busy[ST_SIDES + 1];
new g_id[ST_SIDES + 1];                     // its message id (1, 2)
new g_by[ST_SIDES + 1];                     // the commander who fired it
new g_ent[ST_SIDES + 1];                    // the info_target at the mark: the sounds' source and the beams' inflictor
new Float:g_mark[ST_SIDES + 1][3];
new g_ring[ST_SIDES + 1], g_radius[ST_SIDES + 1], g_blast[ST_SIDES + 1], g_n[ST_SIDES + 1], g_seed[ST_SIDES + 1], g_next[ST_SIDES + 1], g_spread_ms[ST_SIDES + 1];
new Float:g_damage[ST_SIDES + 1];
new Float:g_fire_at[ST_SIDES + 1];          // when the first beam lands (the warning's end)
new Float:g_alarm_at[ST_SIDES + 1];
new bool:g_charged[ST_SIDES + 1];
new Float:g_ring_at[ST_SIDES + 1];          // the next fallback ring
new Float:g_end_at[ST_SIDES + 1];
new Float:g_cool_until[ST_SIDES + 1];
new bool:g_ready_told[ST_SIDES + 1];
// the units walked out of the ring, and what they were doing
new g_flee_n[ST_SIDES + 1];
new g_flee_unit[ST_SIDES + 1][SL_FLEE_MAX];
new g_flee_order[ST_SIDES + 1][SL_FLEE_MAX];
new Float:g_flee_pt[ST_SIDES + 1][SL_FLEE_MAX][3];
new Float:g_flee_to[ST_SIDES + 1][SL_FLEE_MAX][3];

new const g_why_text[ST_LANCE_REASONS + 1][] = {
	"Fire.",
	"The Lance is off on this server.",
	"Only while the match is in play.",
	"Only the commander fires the Lance.",
	"Research Orbital Lance first.",
	"A strike is under way.",
	"The Lance is cooling down.",
	"Not enough credits (the respawns' reserve stays).",
	"There is no ground there.",
	"Too near your own command truck.",
	"Your side has no eyes there."
};

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_lance");
	register_native("st_lance_fire", "nat_fire");
	register_native("st_ai_lance", "nat_ai_lance");
	register_native("st_lance_state", "nat_state");
	register_native("st_lance_why", "nat_why");
}

public native_filter(const name[], index, trap)
{
	if (!trap || equal(name, "st_menu_", 8))
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_unit", 7))
	{
		g_have_units = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_vehicle_", 11))
	{
		g_have_veh = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_research_", 12))
	{
		g_have_res = false;   // st_loadout missing: nothing is ever researched, the Lance stays locked
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_in_command_view") || equal(name, "st_command_view_at"))
	{
		g_have_cmd = false;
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
	new map[32];
	get_mapname(map, charsmax(map));
	g_strategy_map = equali(map, "h9_st_", 6) != 0;
	if (!g_strategy_map)
	{
		return;
	}
	precache_sound(SL_SND_ALARM);
	precache_sound(SL_SND_CHARGE);
	precache_sound(SL_SND_BEAM);
	precache_sound(SL_SND_UPLINK);
	precache_sound(SL_SND_READY);
	g_spr_beam = precache_model("sprites/laserbeam.spr");
	g_msg = engfunc(EngFunc_RegUserMsg, "H9StLance", -1);
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_maxplayers = get_maxplayers();

	// configs\ts_strategy.cfg explains each (its "the Orbital Lance" part); docs\STRATEGY.txt 9 the rules.
	g_cv_on      = register_cvar("st_barrage",            "1");
	g_cv_cost    = register_cvar("st_barrage_cost",       "600");
	g_cv_cool    = register_cvar("st_barrage_cooldown",   "240");
	g_cv_warn    = register_cvar("st_barrage_warn",       "6");
	g_cv_beams   = register_cvar("st_barrage_beams",      "7");
	g_cv_spread  = register_cvar("st_barrage_spread",     "3");
	g_cv_radius  = register_cvar("st_barrage_radius",     "400");
	g_cv_damage  = register_cvar("st_barrage_damage",     "250");
	g_cv_blast   = register_cvar("st_barrage_blast",      "192");
	g_cv_own     = register_cvar("st_barrage_own",        "0");
	g_cv_struct  = register_cvar("st_barrage_structures", "100");
	g_cv_gap     = register_cvar("st_barrage_own_gap",    "1000");
	g_cv_sight   = register_cvar("st_barrage_sight",      "3000");
	g_cv_alarm   = register_cvar("st_barrage_alarm",      "3000");
	g_cv_bots    = register_cvar("st_barrage_bots",       "1");

	register_concmd("amx_st_lance", "cmd_status", ADMIN_ALL, "- ST Lance: the build, and each side's Lance");
	g_fw_strike = CreateMultiForward("st_lance_strike", ET_IGNORE, FP_CELL, FP_ARRAY, FP_CELL);
	if (!g_strategy_map)
	{
		return;
	}
	register_clcmd("st_lance_hello", "cmd_hello");
	register_clcmd("st_lance_at", "cmd_at");
	register_clcmd("st_lance", "cmd_lance");
	register_clcmd("say .lance", "cmd_lance");
	register_clcmd("say_team .lance", "cmd_lance");
	g_msg_shake = get_user_msgid("ScreenShake");
	g_decal[0] = engfunc(EngFunc_DecalIndex, "{scorch1");
	g_decal[1] = engfunc(EngFunc_DecalIndex, "{scorch2");
	g_decal[2] = engfunc(EngFunc_DecalIndex, "{scorch3");
	set_task(SL_TICK, "task_tick", SL_TASK, _, _, "b");
}

public client_putinserver(id)
{
	if (id >= 1 && id < SL_SLOTS)
	{
		g_proto[id] = 0;
		g_told_at[id] = 0.0;
		g_state_sig[id] = -1;
	}
}

public client_disconnected(id)
{
	if (id >= 1 && id < SL_SLOTS)
	{
		g_proto[id] = 0;
	}
}

/* ---- the gates ------------------------------------------------------------------------------------------------- */

bool:on_map()
{
	return g_strategy_map && g_have_core && g_msg > 0 && st_active();
}

bool:human(id)
{
	return id >= 1 && id <= g_maxplayers && id < SL_SLOTS && is_user_connected(id) && !is_user_bot(id);
}

/// The game draws the Lance itself.
bool:draws(id)
{
	return human(id) && g_proto[id] >= 1;
}

bool:researched(side)
{
	return g_have_res && st_research_done(side, ST_RES_LANCE);
}

cooling_left(side)
{
	new Float:left = g_cool_until[side] - get_gametime();
	return left > 0.0 ? floatround(left, floatround_ceil) : 0;
}

ring_of()
{
	return St_LanceRing(max(get_pcvar_num(g_cv_radius), 0), max(get_pcvar_num(g_cv_blast), 1));
}

/* ---- the floor and the sight --------------------------------------------------------------------------------- */

/// The floor under a point (x, y given; z a hint): traced down from a little above it; failing that, down from the first open air under
/// the top of the world. False when there is none (off the map).
bool:floor_at(Float:at[3])
{
	if (floatabs(at[0]) > 32000.0 || floatabs(at[1]) > 32000.0)
	{
		return false;
	}
	new Float:from[3], Float:to[3], Float:end[3], Float:frac;
	from[0] = at[0];
	from[1] = at[1];
	from[2] = floatclamp(at[2], -30000.0, 30000.0) + 96.0;
	to[0] = at[0];
	to[1] = at[1];
	to[2] = from[2] - 4096.0;
	if (engfunc(EngFunc_PointContents, from) == SL_CONTENTS_EMPTY)
	{
		engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
		get_tr2(0, TR_flFraction, frac);
		if (frac < 1.0 && !get_tr2(0, TR_StartSolid) && !get_tr2(0, TR_AllSolid))
		{
			get_tr2(0, TR_vecEndPos, end);
			at[2] = end[2];
			return true;
		}
	}
	// the column: down from the top of the world to the first open air, then to the floor under it
	for (new Float:z = 30000.0; z > -30000.0; z -= 256.0)
	{
		from[2] = z;
		if (engfunc(EngFunc_PointContents, from) != SL_CONTENTS_EMPTY)
		{
			continue;
		}
		to[2] = z - 32768.0;
		engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
		get_tr2(0, TR_flFraction, frac);
		if (frac < 1.0)
		{
			get_tr2(0, TR_vecEndPos, end);
			at[2] = end[2];
			return true;
		}
		return false;
	}
	return false;
}

/// The sky over a point (where a beam comes from): up to SL_SKY over it, or the first thing above.
Float:sky_over(const Float:at[3])
{
	new Float:from[3], Float:to[3], Float:end[3];
	from[0] = at[0];
	from[1] = at[1];
	from[2] = at[2] + 24.0;
	to[0] = at[0];
	to[1] = at[1];
	to[2] = at[2] + SL_SKY;
	engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
	get_tr2(0, TR_vecEndPos, end);
	return end[2];
}

Float:flat_dist(const Float:a[3], const Float:b[3])
{
	new Float:dx = a[0] - b[0], Float:dy = a[1] - b[1];
	return floatsqroot(dx * dx + dy * dy);
}

/// Whether the side has eyes within st_barrage_sight of a point (0: anywhere).
bool:seen_by(side, const Float:at[3])
{
	new Float:sight = get_pcvar_float(g_cv_sight);
	if (sight <= 0.0)
	{
		return true;
	}
	new Float:o[3];
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (is_user_alive(id) && st_side(id) == side)
		{
			pev(id, pev_origin, o);
			if (flat_dist(o, at) <= sight)
			{
				return true;
			}
		}
	}
	if (g_have_units)
	{
		new units[64];
		new n = st_units_list(side, units, sizeof(units));
		for (new i = 0; i < n; i++)
		{
			if (pev_valid(units[i]))
			{
				pev(units[i], pev_origin, o);
				if (flat_dist(o, at) <= sight)
				{
					return true;
				}
			}
		}
	}
	new bmax = st_building_max();
	for (new b = 1; b <= bmax; b++)
	{
		new bside, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, bside, ent, kind, alive, ready) && bside == side && alive && pev_valid(ent))
		{
			pev(ent, pev_origin, o);
			if (flat_dist(o, at) <= sight)
			{
				return true;
			}
		}
	}
	new truck = st_truck_ent(side);
	if (truck > 0 && pev_valid(truck))
	{
		pev(truck, pev_origin, o);
		if (flat_dist(o, at) <= sight)
		{
			return true;
		}
	}
	if (g_have_veh)
	{
		new vehs[64];
		new n = st_vehicle_list(side, vehs, sizeof(vehs));
		for (new i = 0; i < n; i++)
		{
			if (pev_valid(vehs[i]))
			{
				pev(vehs[i], pev_origin, o);
				if (flat_dist(o, at) <= sight)
				{
					return true;
				}
			}
		}
	}
	return false;
}

/* ---- may he fire, and firing ------------------------------------------------------------------------------- */

/// Why a side's commander could not fire at a point now (at: null-like when only the side's state is asked: point checks pass).
why_not(id, side, Float:at[3], bool:point)
{
	new bool:on = on_map() && get_pcvar_num(g_cv_on) != 0;
	new bool:play = on && st_phase() == ST_PHASE_PLAY;
	new bool:cmdr = id == 0 || (on && st_is_commander(id) && st_side(id) == side);
	new reserve = st_reserve_now();
	new bool:inmap = true, bool:gap = true, bool:seen = true;
	if (point && on)
	{
		inmap = floor_at(at);
		if (inmap)
		{
			new truck = st_truck_ent(side);
			if (truck > 0 && pev_valid(truck) && st_truck_alive(side))
			{
				new Float:t[3];
				pev(truck, pev_origin, t);
				gap = flat_dist(t, at) >= get_pcvar_float(g_cv_gap);
			}
			seen = seen_by(side, at);
		}
	}
	return St_LanceWhy(on, play, cmdr, on && researched(side), g_busy[side], cooling_left(side), on ? st_pool_get(side) : 0,
		max(get_pcvar_num(g_cv_cost), 0), max(reserve, 0), inmap, gap, seen);
}

/// The commander fires at a point: ST_LANCE_OK, or why not (he is told).
fire(id, const Float:where[3])
{
	new side = st_side(id);
	if (side != 1 && side != 2)
	{
		return ST_LANCE_NOT_CMDR;
	}
	new Float:at[3];
	at[0] = where[0];
	at[1] = where[1];
	at[2] = where[2];
	new why = why_not(id, side, at, true);
	if (why == ST_LANCE_OK && !st_pool_spend(id, max(get_pcvar_num(g_cv_cost), 0)))
	{
		why = ST_LANCE_CREDITS;
	}
	if (why != ST_LANCE_OK)
	{
		if (human(id))
		{
			new text[96];
			copy(text, charsmax(text), g_why_text[why]);
			if (why == ST_LANCE_COOLING)
			{
				format(text, charsmax(text), "%s (%d s)", text, cooling_left(side));
			}
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Orbital Lance", "", "%s", text); // a popup, or the chat line (STRATEGY.txt 15.10)
			if (st_menu_live())
			{
				st_menu_note(id, STM_NOTE_REFUSED, "%s", g_why_text[why]);
			}
			client_cmd(id, "spk %s", SL_SND_DENY);
		}
		return why;
	}
	start(side, id, at);
	return ST_LANCE_OK;
}

start(side, id, const Float:at[3])
{
	new Float:now = get_gametime();
	g_busy[side] = true;
	g_id[side] = side;   // one strike a side at a time: its id is the side
	g_by[side] = id;
	g_mark[side][0] = at[0];
	g_mark[side][1] = at[1];
	g_mark[side][2] = at[2];
	g_radius[side] = max(get_pcvar_num(g_cv_radius), 0);
	g_blast[side] = max(get_pcvar_num(g_cv_blast), 16);
	g_ring[side] = St_LanceRing(g_radius[side], g_blast[side]);
	g_n[side] = St_LanceBeams(get_pcvar_num(g_cv_beams));
	g_seed[side] = random(16);
	g_next[side] = 0;
	g_damage[side] = floatmax(get_pcvar_float(g_cv_damage), 0.0);
	g_spread_ms[side] = clamp(floatround(get_pcvar_float(g_cv_spread) * 1000.0), 0, 25000);
	new Float:warn = floatclamp(get_pcvar_float(g_cv_warn), 1.0, 25.0);
	g_fire_at[side] = now + warn;
	g_alarm_at[side] = now;
	g_charged[side] = false;
	g_ring_at[side] = now;
	g_end_at[side] = g_fire_at[side] + float(g_spread_ms[side]) / 1000.0 + 1.0;
	g_cool_until[side] = now + floatmax(get_pcvar_float(g_cv_cool), 0.0);
	g_ready_told[side] = false;
	g_flee_n[side] = 0;

	// the mark's entity: the alarm's source, the beams' inflictor (its classname is what a kill is named by)
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (pev_valid(ent))
	{
		set_pev(ent, pev_classname, "orbital_lance");
		engfunc(EngFunc_SetOrigin, ent, at);
		set_pev(ent, pev_team, side);
		set_pev(ent, pev_owner, id);
		set_pev(ent, pev_effects, 128);   // EF_NODRAW
		g_ent[side] = ent;
	}
	else
	{
		g_ent[side] = 0;
	}

	// everyone: the ring
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (draws(p))
		{
			engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, p);
			write_byte(ST_LANCE_OP_STRIKE);
			write_byte(g_id[side]);
			write_byte(side);
			w_short(at[0]);
			w_short(at[1]);
			w_short(at[2]);
			write_short(g_ring[side]);
			write_byte(clamp(floatround(warn * 10.0), 1, 255));
			write_byte(g_n[side]);
			write_byte(clamp(g_spread_ms[side] / 100, 0, 255));
			message_end();
		}
	}
	if (id >= 1 && is_user_connected(id))
	{
		client_cmd(id, "spk %s", SL_SND_UPLINK);
	}
	new name[32];
	if (id >= 1 && is_user_connected(id))
	{
		get_user_name(id, name, charsmax(name));
	}
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!human(p))
		{
			continue;
		}
		new ps = st_side(p);
		if (ps == side)
		{
			st_notify(p, ST_NK_LANCE, ST_NL_WARN, side, "Orbital strike", "", "%s fired the Orbital Lance: it strikes in %.0f s.", name, warn);
		}
		else if (ps == 3 - side)
		{
			st_notify(p, ST_NK_LANCE, ST_NL_ALERT, side, "Enemy orbital strike", "", "ENEMY ORBITAL STRIKE INBOUND: get out of the red ring (%.0f s).",
				warn);
		}
	}
	flee_start(side);
	send_state_all();
	new ret, Float:o[3];
	o[0] = at[0];
	o[1] = at[1];
	o[2] = at[2];
	ExecuteForward(g_fw_strike, ret, side, PrepareArray(_:o, 3), 1);
}

w_short(Float:v)
{
	write_short(clamp(floatround(v), -32767, 32767));
}

/* ---- the tick: the warning, the beams, the end ---------------------------------------------------------- */

public task_tick()
{
	if (!on_map())
	{
		return;
	}
	new Float:now = get_gametime();
	for (new side = 1; side <= ST_SIDES; side++)
	{
		if (!g_busy[side])
		{
			// the commander hears it is ready again
			if (!g_ready_told[side] && g_cool_until[side] > 0.0 && now >= g_cool_until[side])
			{
				g_ready_told[side] = true;
				new c = st_commander(side);
				if (human(c) && researched(side) && st_phase() == ST_PHASE_PLAY)
				{
					client_cmd(c, "spk %s", SL_SND_READY);
					st_notify(c, ST_NK_LANCE, ST_NF_GOOD | ST_NF_PERSONAL, side, "Lance ready", "", "The Orbital Lance is ready.");
					send_state_all();
				}
			}
			continue;
		}
		if (st_phase() != ST_PHASE_PLAY)
		{
			finish(side);   // the match ended under it
			continue;
		}
		if (now < g_fire_at[side])
		{
			warn_tick(side, now);
			continue;
		}
		// the beams whose time came
		new elapsed = floatround((now - g_fire_at[side]) * 1000.0);
		while (g_next[side] < g_n[side] && St_LanceBeamAt(g_next[side], g_n[side], g_spread_ms[side]) <= elapsed)
		{
			land(side, g_next[side]);
			g_next[side]++;
		}
		if (g_next[side] >= g_n[side] && now >= g_end_at[side])
		{
			finish(side);
		}
	}
	// the side's state, as it changes (checked twice a second)
	if (++g_ticks % 10 != 0)
	{
		return;
	}
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (draws(p))
		{
			send_state(p, false);
		}
	}
}

warn_tick(side, Float:now)
{
	new Float:left = g_fire_at[side] - now;
	if (now >= g_alarm_at[side])
	{
		g_alarm_at[side] = now + 1.0;
		if (g_ent[side] && pev_valid(g_ent[side]))
		{
			emit_sound(g_ent[side], CHAN_STATIC, SL_SND_ALARM, 1.0, attn_for(get_pcvar_float(g_cv_alarm)), 0, PITCH_NORM);
		}
	}
	if (!g_charged[side] && left <= 2.0)
	{
		g_charged[side] = true;
		if (g_ent[side] && pev_valid(g_ent[side]))
		{
			emit_sound(g_ent[side], CHAN_ITEM, SL_SND_CHARGE, 1.0, attn_for(get_pcvar_float(g_cv_alarm)), 0, PITCH_NORM);
		}
	}
	new bool:ring = now >= g_ring_at[side];
	if (ring)
	{
		g_ring_at[side] = now + 0.9;
	}
	new Float:o[3], Float:r = float(g_ring[side]) + 300.0;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!human(p) || draws(p))
		{
			continue;
		}
		if (ring)
		{
			fallback_ring(p, side);
		}
		pev(p, pev_origin, o);
		if (is_user_alive(p) && flat_dist(o, g_mark[side]) <= r && now >= g_told_at[p])
		{
			g_told_at[p] = now + 0.5;
			// a live bar under the crosshair on a game with the popups (STRATEGY.txt 15.10), else the centre line
			if (!st_notify_progress(p, ST_LIVE_STRIKE, ST_NK_LANCE, ST_NL_ALERT, -1, 0.8, "Orbital strike in %.1f s: leave the red ring", left))
			{
				client_print(p, print_center, "ORBITAL STRIKE IN %.1f -- LEAVE THE RED RING", left);
			}
		}
	}
}

/// The attenuation that makes a sound fade out at about this many units (the engine's: gone at 1000 / attn).
Float:attn_for(Float:units)
{
	if (units < 250.0)
	{
		units = 250.0;
	}
	return 1000.0 / units;
}

/// One beam lands: the message or the engine's effects, the sound, the decal, the shake, the damage.
land(side, i)
{
	new dx, dy;
	St_LanceSpot(i, g_n[side], g_radius[side], g_seed[side], dx, dy);
	new Float:at[3];
	at[0] = g_mark[side][0] + float(dx);
	at[1] = g_mark[side][1] + float(dy);
	at[2] = g_mark[side][2] + 64.0;
	if (!floor_at(at))
	{
		at[2] = g_mark[side][2];
	}
	new Float:top = sky_over(at);
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!human(p))
		{
			continue;
		}
		if (draws(p))
		{
			engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, p);
			write_byte(ST_LANCE_OP_BEAM);
			write_byte(g_id[side]);
			write_byte(i);
			w_short(at[0]);
			w_short(at[1]);
			w_short(at[2]);
			w_short(top);
			write_short(g_blast[side]);
			message_end();
		}
		else
		{
			fallback_beam(p, at, top, g_blast[side]);
		}
	}
	engfunc(EngFunc_EmitAmbientSound, 0, at, SL_SND_BEAM, 1.0, 0.45, 0, 90 + random(20));
	// the scorch, for everyone
	new d = g_decal[random(3)];
	if (d > 0)
	{
		message_begin(MSG_BROADCAST, SVC_TEMPENTITY);
		write_byte(d > 255 ? TE_WORLDDECALHIGH : TE_WORLDDECAL);
		engfunc(EngFunc_WriteCoord, at[0]);
		engfunc(EngFunc_WriteCoord, at[1]);
		engfunc(EngFunc_WriteCoord, at[2]);
		write_byte(d > 255 ? d - 256 : d);
		message_end();
	}
	shake(at);
	hurt(side, at);
}

/// The shake: strong at the beam, nothing past SL_SHAKE_NEAR.
shake(const Float:at[3])
{
	if (g_msg_shake <= 0)
	{
		return;
	}
	new Float:o[3];
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!is_user_alive(p) || is_user_bot(p))
		{
			continue;
		}
		pev(p, pev_origin, o);
		new Float:dist = get_distance_f(o, at);
		if (dist >= SL_SHAKE_NEAR)
		{
			continue;
		}
		new Float:k = 1.0 - dist / SL_SHAKE_NEAR;
		message_begin(MSG_ONE, g_msg_shake, _, p);
		write_short(floatround(k * 10.0 * 4096.0));   // amplitude, 4.12 fixed
		write_short(floatround(1.2 * 4096.0));        // duration
		write_short(floatround(40.0 * 256.0));        // frequency, 8.8 fixed
		message_end();
	}
}

/* ---- the damage ----------------------------------------------------------------------------------------------- */

/// The distance from a point to an entity's box.
Float:box_dist(ent, const Float:at[3])
{
	new Float:mn[3], Float:mx[3], Float:d2 = 0.0;
	pev(ent, pev_absmin, mn);
	pev(ent, pev_absmax, mx);
	for (new k = 0; k < 3; k++)
	{
		new Float:v = at[k] < mn[k] ? mn[k] - at[k] : (at[k] > mx[k] ? at[k] - mx[k] : 0.0);
		d2 += v * v;
	}
	return floatsqroot(d2);
}

/// Whether nothing solid of the world stands between the beam and the thing (its box's middle).
bool:clear_to(ent, const Float:from[3])
{
	new Float:mn[3], Float:mx[3], Float:to[3], Float:start[3];
	pev(ent, pev_absmin, mn);
	pev(ent, pev_absmax, mx);
	for (new k = 0; k < 3; k++)
	{
		to[k] = (mn[k] + mx[k]) * 0.5;
	}
	start[0] = from[0];
	start[1] = from[1];
	start[2] = from[2] + 32.0;
	engfunc(EngFunc_TraceLine, start, to, IGNORE_MONSTERS, 0, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	if (frac >= 1.0)
	{
		return true;
	}
	new hit = get_tr2(0, TR_pHit);
	return hit == ent;
}

/// What a beam reaches: a kind of ST_LT_*, 0 for nothing it hurts.
target_kind(ent)
{
	if (ent >= 1 && ent <= g_maxplayers)
	{
		return ST_LT_PLAYER;
	}
	new cls[32];
	pev(ent, pev_classname, cls, charsmax(cls));
	if (equal(cls, "h9_veh_", 7))
	{
		return ST_LT_VEHICLE;
	}
	if (equal(cls, "st_building") || equal(cls, "turret") || equal(cls, "transporter"))
	{
		return ST_LT_BUILDING;
	}
	if (pev(ent, pev_flags) & SL_FL_MONSTER)
	{
		return ST_LT_MONSTER;
	}
	return 0;
}

hurt(side, const Float:at[3])
{
	new blast = g_blast[side];
	new ownpct = clamp(get_pcvar_num(g_cv_own), 0, 100), structpct = clamp(get_pcvar_num(g_cv_struct), 0, 1000);
	new by = g_by[side];
	new bool:by_ok = by >= 1 && by <= g_maxplayers && is_user_connected(by) && st_side(by) == side;
	new inflictor = (g_ent[side] && pev_valid(g_ent[side])) ? g_ent[side] : 0;
	new maxent = global_get(glb_maxEntities);
	for (new ent = 1; ent < maxent; ent++)
	{
		if (!pev_valid(ent))
		{
			continue;
		}
		new kind = target_kind(ent);
		if (!kind)
		{
			continue;
		}
		new tside;
		if (kind == ST_LT_PLAYER)
		{
			if (!is_user_alive(ent) || (g_have_veh && st_vehicle_seat(ent) > 0))
			{
				continue;   // a seated player: his vehicle takes the beam
			}
			tside = st_side(ent);
		}
		else
		{
			new Float:tdmg;
			pev(ent, pev_takedamage, tdmg);
			if (tdmg <= 0.0)
			{
				continue;
			}
			tside = pev(ent, pev_team);
		}
		new Float:dist = box_dist(ent, at);
		if (dist >= float(blast) || !clear_to(ent, at))
		{
			continue;
		}
		new bool:own = tside == side;
		new dmg = St_LanceDamage(floatround(g_damage[side]), floatround(dist), blast, kind, own, ownpct, structpct);
		if (dmg <= 0)
		{
			continue;
		}
		// the enemy's and the neutrals' are the commander's kills; the side's own are the world's (friendly fire and the
		// buildings' own-side rule would refuse him)
		new attacker = (!own && by_ok) ? by : 0;
		new inf = inflictor ? inflictor : attacker;
		ExecuteHamB(Ham_TakeDamage, ent, inf, attacker, float(dmg), SL_DMG_BLAST | SL_DMG_ENERGY);
	}
}

/* ---- the end, and the units that fled ------------------------------------------------------------------- */

finish(side)
{
	if (!g_busy[side])
	{
		return;
	}
	g_busy[side] = false;
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (draws(p))
		{
			engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, p);
			write_byte(ST_LANCE_OP_END);
			write_byte(g_id[side]);
			message_end();
		}
	}
	if (g_ent[side] && pev_valid(g_ent[side]))
	{
		emit_sound(g_ent[side], CHAN_STATIC, SL_SND_ALARM, 0.0, ATTN_NORM, SND_STOP, PITCH_NORM);
		engfunc(EngFunc_RemoveEntity, g_ent[side]);
	}
	g_ent[side] = 0;
	flee_back(side);
	send_state_all();
	new ret, Float:o[3];
	o[0] = g_mark[side][0];
	o[1] = g_mark[side][1];
	o[2] = g_mark[side][2];
	ExecuteForward(g_fw_strike, ret, side, PrepareArray(_:o, 3), 0);
}

/// The AI of both sides inside the ring walks out of it (st_barrage_bots 1): a move order past the ring, what it did kept for after.
flee_start(side)
{
	g_flee_n[side] = 0;
	if (!g_have_units || get_pcvar_num(g_cv_bots) == 0)
	{
		return;
	}
	new ring = g_ring[side];
	for (new s = 1; s <= ST_SIDES; s++)
	{
		new units[64];
		new n = st_units_list(s, units, sizeof(units));
		for (new i = 0; i < n && g_flee_n[side] < SL_FLEE_MAX; i++)
		{
			new u = units[i];
			if (!pev_valid(u))
			{
				continue;
			}
			new Float:o[3];
			pev(u, pev_origin, o);
			new dx = floatround(o[0] - g_mark[side][0]), dy = floatround(o[1] - g_mark[side][1]);
			if (!St_LanceInRing(dx, dy, ring, 64))
			{
				continue;
			}
			new us, order, groups, Float:pt[3];
			if (!st_unit_info(u, us, order, pt, groups))
			{
				continue;
			}
			if (order == ST_ORDER_FOLLOW || order == ST_ORDER_BOARD || order == ST_ORDER_UNLOAD || (g_have_veh && u <= g_maxplayers && st_vehicle_seat(u) > 0))
			{
				continue;   // with a player, or riding: left alone
			}
			new fx, fy;
			St_LanceFlee(dx, dy, ring, SL_FLEE_MARGIN, fx, fy);
			new Float:to[3];
			to[0] = g_mark[side][0] + float(fx);
			to[1] = g_mark[side][1] + float(fy);
			to[2] = o[2];
			if (!floor_at(to))
			{
				continue;
			}
			if (st_unit_order(u, ST_ORDER_MOVE, to) != ST_ORDER_GIVEN)
			{
				continue;
			}
			new k = g_flee_n[side]++;
			g_flee_unit[side][k] = u;
			g_flee_order[side][k] = order;
			g_flee_pt[side][k][0] = order == ST_ORDER_NONE || order == ST_ORDER_HOLD ? o[0] : pt[0];
			g_flee_pt[side][k][1] = order == ST_ORDER_NONE || order == ST_ORDER_HOLD ? o[1] : pt[1];
			g_flee_pt[side][k][2] = order == ST_ORDER_NONE || order == ST_ORDER_HOLD ? o[2] : pt[2];
			g_flee_to[side][k][0] = to[0];
			g_flee_to[side][k][1] = to[1];
			g_flee_to[side][k][2] = to[2];
		}
	}
}

/// After the strike: each unit still on its way out (or holding where it got to) gets back what it was doing.
flee_back(side)
{
	if (!g_have_units)
	{
		g_flee_n[side] = 0;
		return;
	}
	for (new k = 0; k < g_flee_n[side]; k++)
	{
		new u = g_flee_unit[side][k];
		new us, order, groups, Float:pt[3];
		if (!pev_valid(u) || !st_unit_info(u, us, order, pt, groups))
		{
			continue;
		}
		// a new order since (the commander's) stands
		if (order != ST_ORDER_NONE && order != ST_ORDER_HOLD && !(order == ST_ORDER_MOVE && flat_dist(pt, g_flee_to[side][k]) < 64.0))
		{
			continue;
		}
		new Float:back[3];
		back[0] = g_flee_pt[side][k][0];
		back[1] = g_flee_pt[side][k][1];
		back[2] = g_flee_pt[side][k][2];
		switch (g_flee_order[side][k])
		{
			case ST_ORDER_NONE:
			{
				st_unit_order(u, ST_ORDER_RELEASE, back);
			}
			case ST_ORDER_HOLD:
			{
				st_unit_order(u, ST_ORDER_MOVE, back);   // back to its place: a done move holds there
			}
			case ST_ORDER_CAPTURE, ST_ORDER_ATTACK:
			{
				st_unit_order(u, g_flee_order[side][k], back, 0);   // target 0: the zone / the building at the point
			}
			default:
			{
				st_unit_order(u, g_flee_order[side][k], back);
			}
		}
	}
	g_flee_n[side] = 0;
}

/* ---- the engine's effects, for a game without the Lance's own drawing ---------------------------------- */

fallback_ring(p, side)
{
	new Float:r = float(g_ring[side]);
	new Float:z = g_mark[side][2] + 8.0;
	for (new k = 0; k < 16; k++)
	{
		new Float:a0 = float(k) * 22.5, Float:a1 = float(k + 1) * 22.5;
		message_begin(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, _, p);
		write_byte(TE_BEAMPOINTS);
		engfunc(EngFunc_WriteCoord, g_mark[side][0] + r * floatcos(a0, degrees));
		engfunc(EngFunc_WriteCoord, g_mark[side][1] + r * floatsin(a0, degrees));
		engfunc(EngFunc_WriteCoord, z);
		engfunc(EngFunc_WriteCoord, g_mark[side][0] + r * floatcos(a1, degrees));
		engfunc(EngFunc_WriteCoord, g_mark[side][1] + r * floatsin(a1, degrees));
		engfunc(EngFunc_WriteCoord, z);
		write_short(g_spr_beam);
		write_byte(0);
		write_byte(0);
		write_byte(10);    // life, tenths
		write_byte(40);    // width
		write_byte(0);
		write_byte(SL_RED_R);
		write_byte(SL_RED_G);
		write_byte(SL_RED_B);
		write_byte(200);
		write_byte(0);
		message_end();
	}
	// the targeting beam at the middle
	message_begin(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, _, p);
	write_byte(TE_BEAMPOINTS);
	engfunc(EngFunc_WriteCoord, g_mark[side][0]);
	engfunc(EngFunc_WriteCoord, g_mark[side][1]);
	engfunc(EngFunc_WriteCoord, g_mark[side][2]);
	engfunc(EngFunc_WriteCoord, g_mark[side][0]);
	engfunc(EngFunc_WriteCoord, g_mark[side][1]);
	engfunc(EngFunc_WriteCoord, sky_over(g_mark[side]));
	write_short(g_spr_beam);
	write_byte(0);
	write_byte(0);
	write_byte(10);
	write_byte(12);
	write_byte(0);
	write_byte(SL_RED_R);
	write_byte(SL_RED_G);
	write_byte(SL_RED_B);
	write_byte(220);
	write_byte(0);
	message_end();
}

fallback_beam(p, const Float:at[3], Float:top, blast)
{
	message_begin(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, _, p);
	write_byte(TE_BEAMPOINTS);
	engfunc(EngFunc_WriteCoord, at[0]);
	engfunc(EngFunc_WriteCoord, at[1]);
	engfunc(EngFunc_WriteCoord, top);
	engfunc(EngFunc_WriteCoord, at[0]);
	engfunc(EngFunc_WriteCoord, at[1]);
	engfunc(EngFunc_WriteCoord, at[2]);
	write_short(g_spr_beam);
	write_byte(0);
	write_byte(0);
	write_byte(8);
	write_byte(120);
	write_byte(2);
	write_byte(SL_RED_R);
	write_byte(SL_RED_G);
	write_byte(SL_RED_B);
	write_byte(255);
	write_byte(0);
	message_end();

	message_begin(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, _, p);
	write_byte(TE_BEAMCYLINDER);
	engfunc(EngFunc_WriteCoord, at[0]);
	engfunc(EngFunc_WriteCoord, at[1]);
	engfunc(EngFunc_WriteCoord, at[2] + 8.0);
	engfunc(EngFunc_WriteCoord, at[0]);
	engfunc(EngFunc_WriteCoord, at[1]);
	engfunc(EngFunc_WriteCoord, at[2] + 8.0 + float(blast) * 2.6);
	write_short(g_spr_beam);
	write_byte(0);
	write_byte(0);
	write_byte(5);
	write_byte(30);
	write_byte(0);
	write_byte(SL_HOT_R);
	write_byte(SL_HOT_G);
	write_byte(SL_HOT_B);
	write_byte(200);
	write_byte(0);
	message_end();

	message_begin(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, _, p);
	write_byte(TE_DLIGHT);
	engfunc(EngFunc_WriteCoord, at[0]);
	engfunc(EngFunc_WriteCoord, at[1]);
	engfunc(EngFunc_WriteCoord, at[2] + 48.0);
	write_byte(50);
	write_byte(SL_RED_R);
	write_byte(SL_RED_G);
	write_byte(SL_RED_B);
	write_byte(6);
	write_byte(60);
	message_end();

	// red sparks: a splash of streaks in the particle palette's blood red (the engine's TE_SPARKS are yellow)
	message_begin(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, _, p);
	write_byte(TE_STREAK_SPLASH);
	engfunc(EngFunc_WriteCoord, at[0]);
	engfunc(EngFunc_WriteCoord, at[1]);
	engfunc(EngFunc_WriteCoord, at[2] + 8.0);
	engfunc(EngFunc_WriteCoord, 0.0);
	engfunc(EngFunc_WriteCoord, 0.0);
	engfunc(EngFunc_WriteCoord, 1.0);
	write_byte(SL_SPARK_COLOUR);
	write_short(24);
	write_short(220);
	write_short(160);
	message_end();
}

/* ---- STATE: the side's Lance, for its players' games -------------------------------------------------- */

state_flags(side, id)
{
	new flags = 0;
	if (researched(side))
	{
		flags |= ST_LANCE_F_RESEARCHED;
	}
	if (g_busy[side])
	{
		flags |= ST_LANCE_F_FIRING;
	}
	new Float:none[3];
	if (why_not(0, side, none, false) == ST_LANCE_OK)
	{
		flags |= ST_LANCE_F_READY;
	}
	if (st_is_commander(id))
	{
		flags |= ST_LANCE_F_COMMANDER;
	}
	return flags;
}

send_state(id, bool:force)
{
	new side = st_side(id);
	if (side != 1 && side != 2)
	{
		return;
	}
	new flags = state_flags(side, id), left = cooling_left(side), cost = max(get_pcvar_num(g_cv_cost), 0), ring = ring_of();
	// the cooldown is counted down by the game: a new STATE when the flags, the cost or the ring change, or the cooldown jumps
	new sig = flags + (cost & 0xFFF) * 16 + (ring & 0x3FF) * 65536 + ((left + 4) / 5) * 67108864;
	if (!force && sig == g_state_sig[id])
	{
		return;
	}
	g_state_sig[id] = sig;
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(ST_LANCE_OP_STATE);
	write_byte(flags);
	write_short(clamp(left, 0, 32767));
	write_short(clamp(cost, 0, 32767));
	write_short(clamp(ring, 0, 32767));
	message_end();
}

send_state_all()
{
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (draws(p))
		{
			send_state(p, true);
		}
	}
}

/* ---- the commands ---------------------------------------------------------------------------------------- */

/// The game draws the Lance: "st_lance_hello <version>". A strike under way is sent to it at once.
public cmd_hello(id)
{
	if (!human(id))
	{
		return PLUGIN_HANDLED;
	}
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	g_proto[id] = clamp(str_to_num(arg), 0, 99);
	if (!on_map() || g_proto[id] < 1)
	{
		return PLUGIN_HANDLED;
	}
	new Float:now = get_gametime();
	for (new side = 1; side <= ST_SIDES; side++)
	{
		if (!g_busy[side] || now >= g_fire_at[side])
		{
			continue;
		}
		engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
		write_byte(ST_LANCE_OP_STRIKE);
		write_byte(g_id[side]);
		write_byte(side);
		w_short(g_mark[side][0]);
		w_short(g_mark[side][1]);
		w_short(g_mark[side][2]);
		write_short(g_ring[side]);
		write_byte(clamp(floatround((g_fire_at[side] - now) * 10.0), 1, 255));
		write_byte(g_n[side]);
		write_byte(clamp(g_spread_ms[side] / 100, 0, 255));
		message_end();
	}
	send_state(id, true);
	return PLUGIN_HANDLED;
}

/// From the commander's view and the map: "st_lance_at <x> <y> [z]" (no z: the floor is found from the top of the world).
public cmd_at(id)
{
	if (!on_map())
	{
		return PLUGIN_CONTINUE;
	}
	if (read_argc() < 3)
	{
		return PLUGIN_HANDLED;
	}
	new arg[16], Float:at[3];
	read_argv(1, arg, charsmax(arg));
	at[0] = floatclamp(str_to_float(arg), -32767.0, 32767.0);
	read_argv(2, arg, charsmax(arg));
	at[1] = floatclamp(str_to_float(arg), -32767.0, 32767.0);
	at[2] = 30000.0;
	if (read_argc() >= 4)
	{
		read_argv(3, arg, charsmax(arg));
		at[2] = floatclamp(str_to_float(arg), -32767.0, 32767.0);
	}
	fire(id, at);
	return PLUGIN_HANDLED;
}

/// "st_lance" or .lance: at his aim (the camera's middle in the view).
public cmd_lance(id)
{
	if (!on_map())
	{
		return PLUGIN_CONTINUE;
	}
	new Float:at[3];
	aim_point(id, at);
	fire(id, at);
	return PLUGIN_HANDLED;
}

aim_point(id, Float:out[3])
{
	if (g_have_cmd && st_in_command_view(id) && st_command_view_at(id, out))
	{
		return;
	}
	new Float:eye[3], Float:ofs[3], Float:ang[3], Float:dir[3], Float:end[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	eye[0] += ofs[0];
	eye[1] += ofs[1];
	eye[2] += ofs[2];
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, dir);
	end[0] = eye[0] + dir[0] * 16384.0;
	end[1] = eye[1] + dir[1] * 16384.0;
	end[2] = eye[2] + dir[2] * 16384.0;
	engfunc(EngFunc_TraceLine, eye, end, IGNORE_MONSTERS, id, 0);
	get_tr2(0, TR_vecEndPos, out);
}

public cmd_status(id, level, cid)
{
	console_print(id, "[ST Lance] build %s; on this map %s; st_barrage %d", SL_BUILD, on_map() ? "yes" : "no", get_pcvar_num(g_cv_on));
	for (new side = 1; side <= ST_SIDES; side++)
	{
		console_print(id, "  side %d: researched %d, strike %s, cooldown %d s, ring %d", side, on_map() && researched(side) ? 1 : 0,
			g_busy[side] ? "UNDER WAY" : "none", cooling_left(side), ring_of());
	}
	return PLUGIN_HANDLED;
}

/* ---- st_menu: the zone's page, the zone's E menu, the chip ---------------------------------------------- */

public st_menu_build(id, tab, page)
{
	if (tab != ST_TAB_MAP || page < 1 || !on_map() || !st_is_commander(id) || page > st_zone_count())
	{
		return;
	}
	lance_row(id);
}

public st_menu_ctx(id, ent, kind)
{
	if (kind != ST_CTX_ZONE || !on_map() || !st_is_commander(id))
	{
		return;
	}
	lance_row(id);
}

lance_row(id)
{
	new side = st_side(id);
	if (!researched(side))
	{
		return;   // hidden until researched (19: what a side cannot have yet is not shown)
	}
	new Float:none[3];
	new why = why_not(id, side, none, false);
	new note[34];
	if (why == ST_LANCE_OK)
	{
		formatex(note, charsmax(note), "%c%d", 0xA2, max(get_pcvar_num(g_cv_cost), 0));
	}
	else if (why == ST_LANCE_COOLING)
	{
		new left = cooling_left(side);
		formatex(note, charsmax(note), "ready in %d:%02d", left / 60, left % 60);
	}
	else if (why == ST_LANCE_BUSY)
	{
		copy(note, charsmax(note), "striking");
	}
	else
	{
		copy(note, charsmax(note), why == ST_LANCE_CREDITS ? "credits" : "not now");
	}
	st_menu_row(why == ST_LANCE_OK ? (STM_ON | STM_RED | STM_CONFIRM | STM_GAP) : STM_GAP, "Orbital Lance on it", note,
		"A ring warns both sides for a few seconds, then beams strike round its middle. Long cooldown.", "lance", -1);
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!equal(action, "lance") || !on_map())
	{
		return;
	}
	new zone = tab == ST_TAB_MAP ? page : st_menu_ctx_place(id);
	new name[32], Float:org[3], Float:radius, Float:height, base, start;
	if (zone < 1 || !st_zone_info(zone, name, charsmax(name), org, radius, height, base, start))
	{
		st_menu_note(id, STM_NOTE_REFUSED, "No zone to strike.");
		return;
	}
	if (fire(id, org) == ST_LANCE_OK)
	{
		st_menu_note(id, STM_NOTE_DONE, "Orbital Lance fired on %s.", name);
		st_menu_close(id);
	}
}

public st_menu_status(id)
{
	if (!on_map() || !st_is_commander(id))
	{
		return;
	}
	new side = st_side(id);
	if (!researched(side))
	{
		return;
	}
	if (g_busy[side])
	{
		st_menu_chip(STM_TONE_BAD, "LANCE", "FIRING");
		return;
	}
	new left = cooling_left(side);
	if (left > 0)
	{
		new v[16];
		formatex(v, charsmax(v), "%d:%02d", left / 60, left % 60);
		st_menu_chip(STM_TONE_BAD, "LANCE", v);   // the Lance's chip is its red in every state
		return;
	}
	st_menu_chip(STM_TONE_BAD, "LANCE", "READY");
}

/* ---- the core's news ------------------------------------------------------------------------------------- */

public st_phase_changed(old, now)
{
	if (now == ST_PHASE_VOTE || now == ST_PHASE_LOBBY || now == ST_PHASE_OFF)
	{
		// a new match: no strike, no cooldown
		for (new side = 1; side <= ST_SIDES; side++)
		{
			finish(side);
			g_cool_until[side] = 0.0;
			g_ready_told[side] = true;
		}
	}
}

public st_research_changed(side, item, bool:done)
{
	if (item == ST_RES_LANCE && done && on_map())
	{
		g_ready_told[side] = true;
		send_state_all();
	}
}

public st_commander_changed(side, now, old)
{
	if (on_map())
	{
		send_state_all();
	}
}

/* ---- natives ---------------------------------------------------------------------------------------------- */

public nat_fire(plugin, params)
{
	new id = get_param(1);
	new Float:at[3];
	get_array_f(2, at, 3);
	if (!on_map() || id < 1 || id > g_maxplayers || !is_user_connected(id))
	{
		return ST_LANCE_OFF;
	}
	return fire(id, at);
}

public nat_state(plugin, params)
{
	new side = get_param(1);
	if (side != 1 && side != 2)
	{
		set_param_byref(2, 0);
		return ST_LANCE_OFF;
	}
	set_param_byref(2, cooling_left(side));
	new Float:none[3];
	return why_not(0, side, none, false);
}

public nat_why(plugin, params)
{
	new r = clamp(get_param(1), 0, ST_LANCE_REASONS);
	set_string(2, g_why_text[r], get_param(3));
	return 1;
}

/// st_ai_lance(side, const Float:at[3]): the AI commander fires for its side (3.8), every rule and the price as a commander's.
public nat_ai_lance(plugin, params)
{
	new side = get_param(1);
	new Float:at[3];
	get_array_f(2, at, 3);
	if (!on_map() || (side != 1 && side != 2) || !st_ai_commander(side))
	{
		return ST_LANCE_OFF;
	}
	new why = why_not(0, side, at, true);
	if (why == ST_LANCE_OK && !st_ai_spend(side, max(get_pcvar_num(g_cv_cost), 0)))
	{
		why = ST_LANCE_CREDITS;
	}
	if (why == ST_LANCE_OK)
	{
		start(side, 0, at);
	}
	return why;
}
