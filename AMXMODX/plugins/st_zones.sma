/*
 * st_zones.sma -- STRATEGY: taking the control zones (docs\STRATEGY.txt 12), on the mode's core (ts_strategy, include\st_api.inc).
 *
 * The zones are the map's (info_st_zone, configs\strategy\<map>.ini over them), read by the core as it claims the map. This plugin
 * makes them takeable: Assault's capture (ts_assault.sma) lifted into Strategy, with its own cvars.
 *
 * TAKING A ZONE (12.2). Every living player of a side standing in a zone (inside its radius across the floor and its height window
 * up or down; bots count like anyone, and so do msscript's soldiers of a side) moves it toward his side. One player takes a neutral
 * zone in st_zone_time seconds; each further player makes it st_zone_speedup faster, counting up to st_zone_maxcap. A zone the
 * other side holds is worn to neutral first (the core is told at once: it is nobody's), so it takes twice as long. Both sides
 * inside: contested, nothing moves. Nobody inside: it keeps what it has. A side wins back a zone of its own that was worn.
 *   It moves only if the core lets the side take it (st_zone_can_take): along the map's LINKS (st_zone_links 1: the side holds a
 *   zone linked to it), and not a NEUTRAL zone while its defenders live inside it (st_zone_defenders, 12.5). Nor does
 *   anybody move a zone while a finished enemy building stands in it, defences, barricades and the deployed truck included
 *   (st_zone_buildings 1; 2 without the barricades; 0 only in the enemy's BASE zone).
 *   Every change of holder, of the side taking it and of its progress is reported to the core (st_zone_report): its refineries are cut off while
 *   the enemy takes or holds the zone (4.2), and the win counts the zones from there. A capture gives each capturer the match's
 *   zone points (st_zone_score 0 none) and, in the tickets mode, the side st_zone_capture_tickets.
 *
 * WHAT IT SHOWS. A beacon (models/h9/strategy/st_beacon.mdl) stands at each zone's centre, its skin the holder's colour (0 neutral
 * grey, 1 MSR blue, 2 Insurrection red), with Assault's ring sprites on the ground where the game has them. Each player in a zone
 * sees its bar (an H9 VGUI notice, else a HUD line): who is taking it, contested, or why nothing moves ("defended: 4 left").
 *
 * THE BOTS (docs\BOT_OBJECTIVES.txt 2.1 and 2.5). Each zone has an entity of the classname tsm_cap, Assault's ring, with Assault's
 * fields (team holder, fuser1 radius, iuser1 the zone's handle, iuser2 state, iuser3 taker, fuser2 progress -1 to +1, fuser3 the
 * height window, vuser1 the sides' counts) and Strategy's own: iuser4 the sides that may move it now (side n is bit n - 1),
 * fuser4 the neutral defenders alive inside it, and vuser2 x the sides the links join to it (same bits, defenders or not). rcbot_mm.dll plays tsm_cap rings only where tsm_pres_mode is "assault" or "uplink";
 * for "strategy" it needs the rcbot change the report names.
 *
 * ONLY IN STRATEGY. Everything here waits for st_active() (the core claimed the map): elsewhere nothing is precached but on an h9_st_
 * map, no entity is made, its commands pass the line on, and every other mode is as it was. With ts_strategy missing the native
 * filter lets it load and it does nothing.
 *
 * Written to the same rules as ts_matchmode.sma, for a strict compiler and a strict log: ASCII only, explicit braces, no warnings.
 * GPLv3, as the other plugins (src\LICENSE-GPLV3.txt). Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <tsm_api>
#include <st_api>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search
#include <st_side>
#include <st_field>
#include <st_factory>   // ST_TRUCK_DEPLOYED
#include <h9_vgui>      // the capture bar on an H9 game
#include <tsm_botobj>   // the zones' state for the bots

#define PLUGIN  "ST Zones"
#define VERSION "0.1"
#define AUTHOR  "tsm"

// Printed by amx_st_zones, so there is never any doubt which build is loaded.
#define ZN_BUILD "0.1-m1zones"

#define ZN_TICK       0.25
#define ZN_TICK_MS    250
#define ZN_TASK_TICK  72501

#define ZN_BEACON     "models/h9/strategy/st_beacon.mdl"
// Assault's ring sprites (export-map/h9_drainage/sprites.mjs): 128 pixels across with the ring at 56.
#define ZN_RING_0     "sprites/tsm_zone_ring_0.spr"
#define ZN_RING_1     "sprites/tsm_zone_ring_1.spr"
#define ZN_RING_2     "sprites/tsm_zone_ring_2.spr"
#define ZN_RING_CAP   "sprites/tsm_zone_ring_cap.spr"
#define ZN_RING_PX    56.0
#define ZN_BLD_MAX    32      // most buildings noted in one zone
#define ZN_SND_TAKEN  "buttons/bell1.wav"
#define ZN_SND_LOST   "buttons/button10.wav"
#define ZN_OWN        "h9/strategy/zone_"       // taken, lost, tick1 to tick4 (tools\strategy\match_sounds.py); played by "spk", so not precached

// Engine values, spelled out so this file needs nothing beyond fakemeta.
#define ZN_MT_NONE     0
#define ZN_SOLID_NOT   0
#define ZN_RENDER_ADD  5
#define ZN_EF_NODRAW   128

new g_cv_buildings, g_cv_time, g_cv_speedup, g_cv_maxcap, g_cv_links, g_cv_score, g_cv_tickets, g_cv_radius, g_cv_soldiers, g_cv_sounds;

new Float:g_zero[3];             // a zero vector for set_pev
new bool:g_have_core = true;    // cleared by the native filter when ts_strategy or ts_matchmode is missing
new bool:g_strategy_map;        // an h9_st_ map, or one with configs/strategy/<map>.ini: what plugin_precache precached for
new bool:g_built;               // the zones' entities are made
new bool:g_beacon_ok, bool:g_ring_ok, bool:g_ringcap_ok;
new g_ticks;

// The zones, by the core's handle (1 .. g_zone_n).
new g_zone_n;
new Float:g_org[ST_MAX_ZONES + 1][3];
new Float:g_rad[ST_MAX_ZONES + 1];
new Float:g_height[ST_MAX_ZONES + 1];
new g_base[ST_MAX_ZONES + 1];
new g_letter[ST_MAX_ZONES + 1];
new g_name[ST_MAX_ZONES + 1][32];
new g_owner[ST_MAX_ZONES + 1];          // who holds it, as this plugin last reported it (the core sets it at the countdown)
new g_pside[ST_MAX_ZONES + 1];
new g_prog[ST_MAX_ZONES + 1];           // -full .. +full (include\st_field.inc)
new g_state[ST_MAX_ZONES + 1];          // TSB_QUIET, TSB_TAKING, TSB_CONTESTED (TSB_OFF out of play)
new g_taker[ST_MAX_ZONES + 1];          // the side moving it while g_state is TSB_TAKING
new Float:g_warned[ST_MAX_ZONES + 1]; // when the holders were last told their zone is being taken (STRATEGY.txt 15.10)
new g_told_taker[ST_MAX_ZONES + 1];     // the taker last reported to the core
new g_told_prog[ST_MAX_ZONES + 1];      // and the progress (0-100, -1 idle)
new g_block[ST_MAX_ZONES + 1];          // why the side inside does not move it (ST_CAPB_*)
new g_cnt[ST_MAX_ZONES + 1][ST_SIDES + 1];   // capturers of each side inside at the last tick
// with three or four sides a zone's progress counts up from 0 for one side only, this one (the holder, or who is building it up)
new g_bld_n[ST_MAX_ZONES + 1];         // the buildings standing in each zone, looked at each second (12.2)
new g_bld_ent[ST_MAX_ZONES + 1][ZN_BLD_MAX], g_bld_side[ST_MAX_ZONES + 1][ZN_BLD_MAX];
new g_soldiers[ST_MAX_ZONES + 1][ST_SIDES + 1];    // msscript soldiers of each side inside, counted each second
new g_ring[ST_MAX_ZONES + 1];
new g_beacon[ST_MAX_ZONES + 1];

public plugin_natives()
{
	set_native_filter("native_filter");
	register_native("st_zone_barring", "nat_zone_barring");
}

/// Lets every st_* and tsm_* native be missing instead of refusing to load: called at run time, a missing one answers 0, which every caller reads as "not Strategy".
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

/// Whether this map may become Strategy's: precache only there (the core decides later, at its claim).
bool:strategy_map()
{
	new map[32];
	get_mapname(map, charsmax(map));
	if (equali(map, "h9_st_", 6))
	{
		return true;
	}
	new dir[64], path[128];
	get_configsdir(dir, charsmax(dir));
	formatex(path, charsmax(path), "%s/strategy/%s.ini", dir, map);
	return file_exists(path) != 0;
}

public plugin_precache()
{
	h9vgui_precache();
	g_strategy_map = strategy_map();
	if (!g_strategy_map)
	{
		return;
	}
	g_beacon_ok = file_exists(ZN_BEACON, true) != 0;
	if (g_beacon_ok)
	{
		precache_model(ZN_BEACON);
	}
	g_ring_ok = file_exists(ZN_RING_0, true) && file_exists(ZN_RING_1, true) && file_exists(ZN_RING_2, true);
	if (g_ring_ok)
	{
		precache_model(ZN_RING_0);
		precache_model(ZN_RING_1);
		precache_model(ZN_RING_2);
	}
	g_ringcap_ok = file_exists(ZN_RING_CAP, true) != 0;
	if (g_ringcap_ok)
	{
		precache_model(ZN_RING_CAP);
	}
	precache_sound(ZN_SND_TAKEN);
	precache_sound(ZN_SND_LOST);
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_cv_buildings = register_cvar("st_zone_buildings",      "1");      // enemy buildings standing in a zone keep a side from moving it: 1 all, 2 not the barricades, 0 only in a base
	g_cv_time     = register_cvar("st_zone_time",            "30");     // seconds for one player to take a neutral zone
	g_cv_speedup  = register_cvar("st_zone_speedup",         "0.5");    // more speed for each further capturer
	g_cv_maxcap   = register_cvar("st_zone_maxcap",          "6");      // capturers who count toward that speed, at most
	g_cv_links    = register_cvar("st_zone_links",           "1");      // 1: zones are taken only along the map's links
	g_cv_score    = register_cvar("st_zone_score",           "5");      // 0: no points for a capture; else the match's zone points
	g_cv_tickets  = register_cvar("st_zone_capture_tickets", "5");      // tickets a capture gives its side (the tickets mode only)
	g_cv_radius   = register_cvar("st_zone_radius",          "512");    // a zone's radius where the map gives none (the core reads it at the claim)
	g_cv_soldiers = register_cvar("st_zone_soldiers",        "1");      // 1: msscript's soldiers of a side count as capturers

	g_cv_sounds   = register_cvar("st_zone_sounds",          "1");      // 1: a side hears its own zone taken or lost, and who takes one a tick a second, higher as it comes; 0: a bell and a buzzer for all

	tsb_register();
	h9vgui_init("stz");
	register_concmd("amx_st_zones", "cmd_zones", ADMIN_KICK, "- STRATEGY: each zone's holder, progress and who stands in it");
}

/* ---- the zones' entities ---------------------------------------------------------------------- */

/// The zones as the core read them, and their beacon and ring. Once a map.
build_zones()
{
	if (g_built)
	{
		return;
	}
	g_built = true;
	g_zone_n = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= g_zone_n; z++)
	{
		new Float:radius, Float:height, base, start;
		g_letter[z] = st_zone_info(z, g_name[z], charsmax(g_name[]), g_org[z], radius, height, base, start);
		g_rad[z] = (radius > 0.0) ? radius : get_pcvar_float(g_cv_radius);
		g_height[z] = (height > 0.0) ? height : 192.0;
		g_base[z] = base;
		if (!g_name[z][0])
		{
			formatex(g_name[z], charsmax(g_name[]), "Zone %c", g_letter[z]);
		}
		make_ring(z);
		make_beacon(z);
		reset_zone(z, 0);
	}
	log_amx("[STRATEGY] st_zones: %d zone(s), beacons %s, rings %s (build %s).", g_zone_n, g_beacon_ok ? "on" : "off (no model)",
		g_ring_ok ? "on" : "off (no sprites)", ZN_BUILD);
}

/// The floor under a point, within 512 below it; the point itself where there is none.
floor_under(const Float:at[3], Float:out[3])
{
	new Float:from[3], Float:to[3];
	from[0] = at[0];
	from[1] = at[1];
	from[2] = at[2] + 16.0;
	to[0] = at[0];
	to[1] = at[1];
	to[2] = at[2] - 512.0;
	engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
	new Float:frac;
	get_tr2(0, TR_flFraction, frac);
	if (frac < 1.0)
	{
		get_tr2(0, TR_vecEndPos, out);
		return;
	}
	out[0] = at[0];
	out[1] = at[1];
	out[2] = at[2];
}

/// The zone's tsm_cap: Assault's ring, which the bots read, drawn when the sprites are there.
make_ring(z)
{
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (ent <= 0)
	{
		return;
	}
	set_pev(ent, pev_classname, "tsm_cap");
	set_pev(ent, pev_netname, "st_zone");
	set_pev(ent, pev_movetype, ZN_MT_NONE);
	set_pev(ent, pev_solid, ZN_SOLID_NOT);
	new Float:org[3];
	floor_under(g_org[z], org);
	org[2] += 2.0;   // just off the floor, never inside it
	if (g_ring_ok)
	{
		engfunc(EngFunc_SetModel, ent, ZN_RING_0);
		set_pev(ent, pev_rendermode, ZN_RENDER_ADD);
		set_pev(ent, pev_renderamt, 255.0);
		new Float:ang[3] = { 90.0, 0.0, 0.0 };   // an oriented sprite laid flat
		set_pev(ent, pev_angles, ang);
		set_pev(ent, pev_scale, g_rad[z] / ZN_RING_PX);
	}
	else
	{
		set_pev(ent, pev_effects, ZN_EF_NODRAW);
	}
	engfunc(EngFunc_SetOrigin, ent, org);
	g_ring[z] = ent;
}

/// The zone's beacon: the mast on the floor at its centre, its skin its holder's.
make_beacon(z)
{
	if (!g_beacon_ok)
	{
		return;
	}
	new ent = engfunc(EngFunc_CreateNamedEntity, engfunc(EngFunc_AllocString, "info_target"));
	if (ent <= 0)
	{
		return;
	}
	set_pev(ent, pev_classname, "st_beacon");
	engfunc(EngFunc_SetModel, ent, ZN_BEACON);
	set_pev(ent, pev_movetype, ZN_MT_NONE);
	set_pev(ent, pev_solid, ZN_SOLID_NOT);
	new Float:org[3];
	floor_under(g_org[z], org);
	engfunc(EngFunc_SetOrigin, ent, org);
	g_beacon[z] = ent;
}

/// A zone as the match begins or the countdown sets it: held by owner in full (0 neutral), nobody taking it.
reset_zone(z, owner)
{
	new full = St_CapFull(get_pcvar_num(g_cv_time));
	g_owner[z] = owner;
	g_prog[z] = held_prog(owner, full);
	g_pside[z] = owner;
	g_state[z] = TSB_QUIET;
	g_taker[z] = 0;
	g_told_taker[z] = 0;
	g_told_prog[z] = -1;
	g_block[z] = ST_CAPB_OK;
	for (new s = 1; s <= ST_SIDES; s++)
	{
		g_cnt[z][s] = 0;
	}
	paint(z);
}

/// What a zone shows: the beacon's skin, the ring's sprite, and the fields the bots read.
paint(z)
{
	new b = g_beacon[z];
	if (b > 0 && pev_valid(b))
	{
		set_pev(b, pev_skin, g_owner[z] > 2 ? 0 : g_owner[z]);   // the beacon has skins for two sides
		if (St_Sides() > 2)
		{
			set_pev(b, pev_team, g_owner[z]);   // the client paints side 3's and 4's beacon by it (cl_h9_st_teamcolors)
		}
	}
	new r = g_ring[z];
	if (r > 0 && pev_valid(r) && g_ring_ok)
	{
		if (g_state[z] != TSB_QUIET && g_state[z] != TSB_OFF && g_ringcap_ok)
		{
			engfunc(EngFunc_SetModel, r, ZN_RING_CAP);
		}
		else if (g_owner[z] == 1)
		{
			engfunc(EngFunc_SetModel, r, ZN_RING_1);
		}
		else if (g_owner[z] == 2)
		{
			engfunc(EngFunc_SetModel, r, ZN_RING_2);
		}
		else
		{
			engfunc(EngFunc_SetModel, r, ZN_RING_0);
		}
		set_pev(r, pev_scale, g_rad[z] / ZN_RING_PX);
		if (St_Sides() > 2)
		{
			ring_tint(z, r);
		}
	}
	publish(z);
}

/// Three or four sides: a zone side 3 or 4 holds wears the neutral ring (white) tinted their colour (st_side3_color,
/// st_side4_color); anything else is drawn in the sprite's own colours. The contested and capture ring keeps its amber.
ring_tint(z, r)
{
	new Float:tint[3];
	if (g_owner[z] > 2 && (g_state[z] == TSB_QUIET || g_state[z] == TSB_OFF || !g_ringcap_ok))
	{
		new rgb[3];
		st_side_colour(g_owner[z], rgb);
		for (new i = 0; i < 3; i++)
		{
			tint[i] = float(rgb[i]);
		}
	}
	set_pev(r, pev_rendercolor, tint);   // all 0: the sprite as it is
}

/// The fields of the zone's tsm_cap the bots read (docs\BOT_OBJECTIVES.txt 2.1, 2.5).
publish(z)
{
	new r = g_ring[z];
	if (r <= 0 || !pev_valid(r))
	{
		return;
	}
	set_pev(r, pev_team, g_owner[z]);
	set_pev(r, pev_fuser1, g_rad[z]);
	set_pev(r, pev_iuser1, z);
	new full = St_CapFull(get_pcvar_num(g_cv_time));
	new Float:progress = float(g_prog[z]) / float(full);
	if (st_phase() != ST_PHASE_PLAY)
	{
		tsb_ring(r, TSB_OFF, 0, progress, g_height[z], 0, 0);
		set_pev(r, pev_iuser4, 0);
		set_pev(r, pev_fuser4, 0.0);
		set_pev(r, pev_vuser2, g_zero);
		return;
	}
	tsb_ring(r, g_state[z], (g_state[z] == TSB_TAKING) ? g_taker[z] : 0, progress, g_height[z], g_cnt[z][1], g_cnt[z][2]);
	new may = 0;
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (block_for(z, s) == ST_CAPB_OK)
		{
			may |= 1 << (s - 1);
		}
	}
	set_pev(r, pev_iuser4, may);
	// the sides the links join to it, defenders or not (vuser2 x, side n is bit n - 1; docs\BOT_OBJECTIVES.txt 2.5)
	new linked = 0;
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (get_pcvar_num(g_cv_links) == 0 || St_CanTake(st_zone_links(z), held_mask(s)))
		{
			linked |= 1 << (s - 1);
		}
	}
	new Float:lk[3];
	lk[0] = float(linked);
	if (St_Sides() > 2)
	{
		// three or four sides (2.5.1): the third count beside the two of tsb_ring, the fourth here, and whose hold fuser2 is
		new Float:in[3];
		in[0] = float(g_cnt[z][1]);
		in[1] = float(g_cnt[z][2]);
		in[2] = float(g_cnt[z][3]);
		set_pev(r, pev_vuser1, in);
		lk[1] = float(g_prog[z] > 0 ? g_pside[z] : 0);
		lk[2] = float(g_cnt[z][4]);
	}
	set_pev(r, pev_vuser2, lk);
	set_pev(r, pev_fuser4, float(st_zone_defenders(z)));
}

/* ---- the match's phases ----------------------------------------------------------------------- */

public st_phase_changed(old, now)
{
	#pragma unused old
	if (!g_have_core || !st_active())
	{
		return;
	}
	build_zones();
	if (!task_exists(ZN_TASK_TICK))
	{
		set_task(ZN_TICK, "task_tick", ZN_TASK_TICK, "", 0, "b");
	}
	// The core sets every zone's holder as the countdown starts (its start key; a base zone its side) and clears them as a match
	// begins: this plugin takes them from it there.
	for (new z = 1; z <= g_zone_n; z++)
	{
		new owner = (now == ST_PHASE_LOBBY || now == ST_PHASE_VOTE) ? 0 : st_zone_owner(z);
		if (now == ST_PHASE_LOBBY || now == ST_PHASE_VOTE || now == ST_PHASE_COUNTDOWN || owner != g_owner[z])
		{
			reset_zone(z, max(owner, 0));
		}
		else
		{
			paint(z);
		}
	}
}

/* ---- the tick --------------------------------------------------------------------------------- */

public task_tick()
{
	if (!g_have_core || !st_active() || !g_built)
	{
		return;
	}
	g_ticks++;
	if (st_phase() != ST_PHASE_PLAY)
	{
		for (new z = 1; z <= g_zone_n; z++)
		{
			g_state[z] = TSB_QUIET;
			for (new s = 1; s <= ST_SIDES; s++)
			{
				g_cnt[z][s] = 0;
			}
			publish(z);
		}
		return;
	}
	if (g_ticks % 4 == 1)
	{
		count_soldiers();
	}
	if (g_ticks % 4 == 2)
	{
		scan_buildings();
		flag_buildings();
	}

	// Who stands in which zone, by side: the nearest zone takes one who stands in several.
	new cnt[ST_MAX_ZONES + 1][ST_SIDES + 1];
	new players[MAX_PLAYERS], pnum;
	get_players(players, pnum, "a");
	for (new i = 0; i < pnum; i++)
	{
		new id = players[i];
		new side = st_side(id);
		if ((!St_IsSide(side)) || !tsm_in_play(id))
		{
			continue;
		}
		new Float:p[3];
		pev(id, pev_origin, p);
		new z = zone_at(p);
		if (z)
		{
			cnt[z][side]++;
		}
	}
	new bool:show = (g_ticks % 2 == 0);   // the bars, twice a second
	for (new z = 1; z <= g_zone_n; z++)
	{
		for (new s = 1; s <= St_Sides(); s++)
		{
			g_cnt[z][s] = cnt[z][s] + g_soldiers[z][s];
		}
		step(z, players, pnum);
		if (show)
		{
			bars(z, players, pnum);
		}
	}
}

/// The zone a position stands in: within its radius across the floor and its height window; the nearest where it stands in several.
zone_at(const Float:at[3])
{
	new best = 0;
	new Float:bestd = 0.0;
	for (new z = 1; z <= g_zone_n; z++)
	{
		new Float:dz = at[2] - g_org[z][2];
		if (dz < -g_height[z] || dz > g_height[z])
		{
			continue;
		}
		new Float:dx = at[0] - g_org[z][0];
		new Float:dy = at[1] - g_org[z][1];
		new Float:d2 = dx * dx + dy * dy;
		if (d2 > g_rad[z] * g_rad[z])
		{
			continue;
		}
		if (!best || d2 < bestd)
		{
			best = z;
			bestd = d2;
		}
	}
	return best;
}

/// msscript's soldiers of a side (noise1 "ms_guard", team 1 or 2) standing in each zone: capturers too (12.2).
count_soldiers()
{
	for (new z = 1; z <= g_zone_n; z++)
	{
		for (new s = 1; s <= ST_SIDES; s++)
		{
			g_soldiers[z][s] = 0;
		}
	}
	if (!get_pcvar_num(g_cv_soldiers))
	{
		return;
	}
	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "noise1", "ms_guard")) > 0)
	{
		if (!pev_valid(ent) || pev(ent, pev_deadflag) != DEAD_NO)
		{
			continue;
		}
		new side = pev(ent, pev_team);
		new Float:hp;
		pev(ent, pev_health, hp);
		if ((!St_IsSide(side)) || hp <= 0.0)
		{
			continue;
		}
		new Float:at[3];
		pev(ent, pev_origin, at);
		new z = zone_at(at);
		if (z)
		{
			g_soldiers[z][side]++;
		}
	}
}

/// The zones a side holds, as a mask (St_ZoneBit).
held_mask(side)
{
	new m = 0;
	for (new z = 1; z <= g_zone_n; z++)
	{
		if (g_owner[z] == side)
		{
			m |= St_ZoneBit(z);
		}
	}
	return m;
}

/// Whether a position lies inside a zone: its radius across the floor and its height window.
bool:in_zone(z, const Float:at[3])
{
	new Float:dx = at[0] - g_org[z][0], Float:dy = at[1] - g_org[z][1], Float:dz = at[2] - g_org[z][2];
	return dx * dx + dy * dy <= g_rad[z] * g_rad[z] && dz >= -g_height[z] && dz <= g_height[z];
}

/// Notes a building in every zone its centre stands in.
building_note(ent, side)
{
	new Float:at[3];
	pev(ent, pev_origin, at);
	for (new z = 1; z <= g_zone_n; z++)
	{
		if (g_bld_n[z] < ZN_BLD_MAX && in_zone(z, at))
		{
			g_bld_ent[z][g_bld_n[z]] = ent;
			g_bld_side[z][g_bld_n[z]++] = side;
		}
	}
}

/// Which buildings stand in which zone (12.2, St_CapCounts), once a second.
scan_buildings()
{
	new mode = get_pcvar_num(g_cv_buildings);
	for (new z = 1; z <= g_zone_n; z++)
	{
		g_bld_n[z] = 0;
	}
	new const classes[][] = { "st_building", "turret" };   // the MG Tower and the sentries are turrets
	for (new c = 0; c < sizeof classes; c++)
	{
		new ent = -1;
		while ((ent = engfunc(EngFunc_FindEntityByString, ent, "classname", classes[c])) > 0)
		{
			new side = pev(ent, pev_team);
			if (side >= 1 && side <= St_Sides() && St_CapCounts(mode, pev(ent, pev_iuser1), pev(ent, pev_iuser2)))
			{
				building_note(ent, side);
			}
		}
	}
	// the command truck is reTS's h9_veh_truck, not an st_building: it counts deployed, and in its own base however it stands
	for (new s = 1; s <= St_Sides(); s++)
	{
		new truck = st_truck_ent(s);
		if (truck <= 0 || !pev_valid(truck) || !st_truck_alive(s))
		{
			continue;
		}
		new cls[16], Float:at[3];
		pev(truck, pev_classname, cls, charsmax(cls));
		if (equal(cls, "st_building"))
		{
			continue;
		}
		pev(truck, pev_origin, at);
		new bool:home = false;
		for (new z = 1; z <= g_zone_n && !home; z++)
		{
			home = g_base[z] == s && in_zone(z, at);
		}
		if (home || st_truck_state(s) == ST_TRUCK_DEPLOYED)
		{
			building_note(truck, s);
		}
	}
}

/// How many enemy buildings keep a side from moving a zone now (St_CapBarring); nth: which of them ent is (from 0).
barring(z, side, nth = 0, &ent = 0)
{
	new n = 0;
	ent = 0;
	for (new i = 0; i < g_bld_n[z]; i++)
	{
		if (!St_IsEnemy(side, g_bld_side[z][i]) || !pev_valid(g_bld_ent[z][i]))
		{
			continue;
		}
		if (n == nth)
		{
			ent = g_bld_ent[z][i];
		}
		n++;
	}
	n = St_CapBarring(get_pcvar_num(g_cv_buildings), g_owner[z], side, g_base[z], n);
	if (nth >= n)
	{
		ent = 0;
	}
	return n;
}

/// Tells the bots which buildings keep their side out of a zone it could otherwise move: iuser4 of the building, the sides as bits
/// (docs\BOT_OBJECTIVES.txt 2.6). Not on the truck: a vehicle's iuser4 is who may drive it.
flag_buildings()
{
	new flag[ST_MAX_ZONES + 1];
	for (new z = 1; z <= g_zone_n; z++)
	{
		for (new s = 1; s <= St_Sides(); s++)
		{
			if (block_for(z, s) == ST_CAPB_BUILDINGS)
			{
				flag[z] |= 1 << (s - 1);
			}
		}
	}
	for (new z = 1; z <= g_zone_n; z++)
	{
		for (new i = 0; i < g_bld_n[z]; i++)
		{
			new ent = g_bld_ent[z][i], cls[16];
			pev(ent, pev_classname, cls, charsmax(cls));
			if (!equal(cls, "h9_veh_", 7))
			{
				set_pev(ent, pev_iuser4, flag[z] & ~(1 << (g_bld_side[z][i] - 1)));
			}
		}
	}
}

/// Why a side would not move a zone now (ST_CAPB_*): the links and the defenders, and the enemy's buildings inside it.
block_for(z, side)
{
	new bool:links = get_pcvar_num(g_cv_links) != 0;
	new bool:linked = St_CanTake(st_zone_links(z), held_mask(side));
	return St_CapBlock(g_owner[z], side, links, linked, st_zone_defenders(z), barring(z, side));
}

/// st_zone_barring(zone, side, nth, &ent)
public nat_zone_barring(plugin, params)
{
	new z = get_param(1), side = get_param(2), ent;
	if (z < 1 || z > g_zone_n || side < 1 || side > St_Sides())
	{
		set_param_byref(4, 0);
		return 0;
	}
	new n = barring(z, side, max(get_param(3), 0), ent);
	set_param_byref(4, ent);
	return n;
}

/// One tick of one zone (12.2), from g_cnt.
step(z, const players[], pnum)
{
	new full = St_CapFull(get_pcvar_num(g_cv_time));
	new mover = zone_mover(z);
	g_block[z] = ST_CAPB_OK;
	if (mover < 0)
	{
		set_state(z, TSB_CONTESTED, 0);
		publish(z);
		return;
	}
	new bool:done = St_Sides() == 2 ? St_CapDone(g_owner[z], mover, g_prog[z], full) : (g_owner[z] == mover && g_prog[z] >= full);
	if (mover == 0 || done)
	{
		set_state(z, TSB_QUIET, 0);
		publish(z);
		return;
	}
	new why = block_for(z, mover);
	if (why != ST_CAPB_OK)
	{
		g_block[z] = why;
		set_state(z, TSB_QUIET, 0);
		publish(z);
		return;
	}
	new rate = St_CapRate(g_cnt[z][mover], get_pcvar_num(g_cv_maxcap), floatround(get_pcvar_float(g_cv_speedup) * 100.0));
	new ev;
	if (St_Sides() == 2)
	{
		g_prog[z] = St_CapStep(g_prog[z], mover, rate, ZN_TICK_MS, full);
		set_state(z, TSB_TAKING, mover);
		ev = St_CapEvent(g_owner[z], mover, g_prog[z], full);
	}
	else
	{
		ev = many_step(z, mover, rate * ZN_TICK_MS, full);
		set_state(z, TSB_TAKING, mover);
	}
	if (ev == ST_CAP_LOST)
	{
		lose(z, mover);
	}
	else if (ev == ST_CAP_TAKEN)
	{
		take(z, mover, players, pnum);
	}
	publish(z);
}

/// Who moves a zone this tick: the one side that has capturers inside; 0 nobody, -1 more than one (contested).
zone_mover(z)
{
	if (St_Sides() == 2)
	{
		return St_CapMover(g_cnt[z][1], g_cnt[z][2]);
	}
	new mover = 0;
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (g_cnt[z][s] > 0)
		{
			if (mover)
			{
				return -1;
			}
			mover = s;
		}
	}
	return mover;
}

/// A zone held by side (0 nobody) in full, as g_prog keeps it.
held_prog(side, full)
{
	if (St_Sides() == 2)
	{
		return St_CapHeld(side, full);
	}
	return side ? full : 0;
}

/// One tick of a zone with three or four sides: another side's progress is worn to 0 first, then the mover builds its own.
many_step(z, mover, work, full)
{
	if (g_pside[z] != mover && g_prog[z] > 0)
	{
		g_prog[z] = max(g_prog[z] - work, 0);
		if (g_prog[z] > 0)
		{
			return ST_CAP_NONE;
		}
		g_pside[z] = mover;
		return g_owner[z] ? ST_CAP_LOST : ST_CAP_NONE;
	}
	g_pside[z] = mover;
	g_prog[z] = min(g_prog[z] + work, full);
	return (!g_owner[z] && g_prog[z] >= full) ? ST_CAP_TAKEN : ST_CAP_NONE;
}

/// What a zone shows changes (TSB_*), and who moves it; the core hears of a new taker at once (a refinery there is cut off while the enemy takes it).
set_state(z, value, taker)
{
	new bool:repaint = (g_state[z] != value);
	g_state[z] = value;
	g_taker[z] = taker;
	// The core's taker: the side moving a zone it does not hold (its own side winning it back takes nothing).
	new told = (value == TSB_TAKING && taker != g_owner[z]) ? taker : 0;
	new progress = told ? taking_pct(z, told) : -1;
	if (told && told != g_told_taker[z] && (St_IsSide(g_owner[z])) && get_gametime() >= g_warned[z])
	{
		// the holders hear that the enemy is taking their zone, once in 30 s a zone
		g_warned[z] = get_gametime() + 30.0;
		new tname[24];
		side_name(told, tname, charsmax(tname));
		st_notify(ST_TO_SIDE(g_owner[z]), ST_NK_ZONE, ST_NL_WARN, told, "Zone under attack", "", "%s are taking zone %c (%s).", tname, g_letter[z], g_name[z]);
	}
	if (told != g_told_taker[z] || progress != g_told_prog[z])
	{
		g_told_taker[z] = told;
		g_told_prog[z] = progress;
		st_zone_report(z, g_owner[z], told, progress);
	}
	if (repaint)
	{
		paint(z);
	}
}

/*
 * How far a side taking a zone has come, 0 to 100, for the core (st_zone_report's progress: the radar and the markers): wearing
 * the other side's hold away fills it once, and taking the neutral zone then fills it again.
 */
taking_pct(z, taker)
{
	new full = St_CapFull(get_pcvar_num(g_cv_time));
	new owner = g_owner[z];
	if (St_Sides() > 2)
	{
		if (St_IsFoe(taker, owner))
		{
			return 100 - St_CapPercent(g_prog[z], full);
		}
		return St_CapPercent(g_pside[z] == taker ? g_prog[z] : 0, full);
	}
	if (St_IsFoe(taker, owner))
	{
		new held = (owner == 1) ? g_prog[z] : -g_prog[z];
		return 100 - St_CapPercent(max(held, 0), full);
	}
	new mine = (taker == 1) ? g_prog[z] : -g_prog[z];
	return St_CapPercent(max(mine, 0), full);
}

/// A zone goes neutral: its holder's hold was worn away.
lose(z, taker)
{
	new old = g_owner[z];
	g_owner[z] = 0;
	g_told_taker[z] = taker;
	g_told_prog[z] = 0;
	st_zone_report(z, 0, taker, 0);
	paint(z);
	new sname[24], tname[24];
	side_name(old, sname, charsmax(sname));
	side_name(taker, tname, charsmax(tname));
	// the holders lost it, the takers broke it; anyone else the line
	new line[128];
	formatex(line, charsmax(line), "%s lost zone %c (%s) to %s.", sname, g_letter[z], g_name[z], tname);
	st_notify(ST_TO_SIDE(old), ST_NK_ZONE, ST_NL_WARN, taker, "Zone lost", "", "%s", line);
	st_notify(ST_TO_SIDE(taker), ST_NK_ZONE, ST_NL_INFO | ST_NF_GOOD, taker, "Zone broken", "", "%s", line);
	if (get_pcvar_num(g_cv_sounds))
	{
		tell_sound(old, "lost");
	}
	else if (g_ring[z] > 0 && pev_valid(g_ring[z]))
	{
		emit_sound(g_ring[z], CHAN_AUTO, ZN_SND_LOST, VOL_NORM, ATTN_NONE, 0, PITCH_NORM);
	}
}

/// A zone goes to a side: the core is told, the capturers scored, and in the tickets mode the side's pool grows.
take(z, side, const players[], pnum)
{
	new full = St_CapFull(get_pcvar_num(g_cv_time));
	g_owner[z] = side;
	g_prog[z] = held_prog(side, full);
	g_pside[z] = side;
	g_state[z] = TSB_QUIET;
	g_taker[z] = 0;
	g_told_taker[z] = 0;
	g_told_prog[z] = -1;
	st_zone_report(z, side, 0, -1);
	paint(z);
	if (get_pcvar_num(g_cv_sounds))
	{
		tell_sound(side, "taken");
	}
	else if (g_ring[z] > 0 && pev_valid(g_ring[z]))
	{
		emit_sound(g_ring[z], CHAN_AUTO, ZN_SND_TAKEN, VOL_NORM, ATTN_NONE, 0, PITCH_NORM);
	}
	new first[32];
	first[0] = EOS;
	for (new i = 0; i < pnum; i++)
	{
		new id = players[i];
		if (st_side(id) != side || !tsm_in_play(id))
		{
			continue;
		}
		new Float:p[3];
		pev(id, pev_origin, p);
		if (zone_at(p) != z)
		{
			continue;
		}
		if (get_pcvar_num(g_cv_score) > 0)
		{
			tsm_points_award(id, TSM_POINTS_ZONE);
		}
		if (!first[0])
		{
			get_user_name(id, first, charsmax(first));
		}
	}
	new tickets = get_pcvar_num(g_cv_tickets);
	if (tickets > 0)
	{
		st_tickets_add(side, tickets);   // nothing outside the tickets mode
	}
	new held = 0;
	for (new k = 1; k <= g_zone_n; k++)
	{
		if (g_owner[k] == side)
		{
			held++;
		}
	}
	new sname[24];
	side_name(side, sname, charsmax(sname));
	new line[160];
	formatex(line, charsmax(line), "%s took zone %c (%s) -- %s holds %d of %d.", first[0] ? first : sname, g_letter[z], g_name[z], sname, held,
		g_zone_n);
	st_notify(ST_TO_SIDE(side), ST_NK_ZONE, ST_NL_INFO | ST_NF_GOOD, side, "Zone captured", "", "%s", line);
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		st_notify(ST_TO_SIDE(foe), ST_NK_ZONE, ST_NL_WARN, side, "Enemy took a zone", "", "%s", line);
	}
}

/// One of the zones' own sounds to the persons of a side.
tell_sound(side, const what[])
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && !is_user_bot(id) && st_side(id) == side)
		{
			client_cmd(id, "spk %s%s", ZN_OWN, what);
		}
	}
}

/// Each human standing in a zone sees it: the taker's bar, contested, or why nothing moves.
bars(z, const players[], pnum)
{
	new inside = 0;
	for (new s = 1; s <= St_Sides(); s++)
	{
		inside += g_cnt[z][s];
	}
	if (!inside)
	{
		return;
	}
	new full = St_CapFull(get_pcvar_num(g_cv_time));
	new pct = St_CapPercent(g_prog[z], full);
	new text[80], r = 255, g = 220, b = 80, live = ST_NL_WARN;
	if (g_state[z] == TSB_CONTESTED)
	{
		formatex(text, charsmax(text), "ZONE %c IS CONTESTED", g_letter[z]);
	}
	else if (g_state[z] == TSB_TAKING)
	{
		new sname[24];
		side_name(g_taker[z], sname, charsmax(sname));
		strtoupper(sname);
		formatex(text, charsmax(text), "ZONE %c -- %s TAKING IT", g_letter[z], sname);
		live = ST_NL_INFO;
		if (g_taker[z] > 2)
		{
			new rgb[3];
			st_side_colour(g_taker[z], rgb);
			r = rgb[0]; g = rgb[1]; b = rgb[2];
		}
		else if (g_taker[z] == 1)
		{
			r = 0; g = 170; b = 255;
		}
		else
		{
			r = 255; g = 70; b = 60;
		}
	}
	else if (g_block[z] == ST_CAPB_DEFENDED)
	{
		formatex(text, charsmax(text), "ZONE %c IS DEFENDED: %d LEFT", g_letter[z], st_zone_defenders(z));
		r = 200; g = 200; b = 200;
	}
	else if (g_block[z] == ST_CAPB_LINK)
	{
		formatex(text, charsmax(text), "ZONE %c: TAKE A ZONE LINKED TO IT FIRST", g_letter[z]);
		r = 200; g = 200; b = 200;
	}
	else if (g_block[z] == ST_CAPB_BUILDINGS)
	{
		new n = barring(z, zone_mover(z));
		formatex(text, charsmax(text), "ZONE %c: DESTROY %d ENEMY BUILDING%s FIRST", g_letter[z], n, n == 1 ? "" : "S");
		r = 200; g = 200; b = 200;
	}
	else
	{
		return;
	}
	// a tick a second to those who take it, in four steps up by how far it has come
	new tick = 0;
	if (g_state[z] == TSB_TAKING && g_ticks % 4 == 0 && get_pcvar_num(g_cv_sounds))
	{
		tick = St_CapTick(taking_pct(z, g_taker[z]));
	}
	for (new i = 0; i < pnum; i++)
	{
		new id = players[i];
		if (is_user_bot(id) || !st_side(id))
		{
			continue;
		}
		new Float:p[3];
		pev(id, pev_origin, p);
		if (zone_at(p) != z)
		{
			continue;
		}
		if (tick && st_side(id) == g_taker[z])
		{
			client_cmd(id, "spk %stick%d", ZN_OWN, tick);
		}
		// what it is to him: his side taking it, the enemy, or what stops it
		new mine[80], level = live;
		copy(mine, charsmax(mine), text);
		if (g_state[z] == TSB_TAKING)
		{
			level = st_side(id) == g_taker[z] ? ST_NL_INFO : ST_NL_WARN;
			formatex(mine, charsmax(mine), st_side(id) == g_taker[z] ? "TAKING ZONE %c -- STAY IN THE RING" : "THE ENEMY IS TAKING ZONE %c", g_letter[z]);
		}
		else if (g_state[z] == TSB_CONTESTED)
		{
			formatex(mine, charsmax(mine), "ZONE %c CONTESTED -- CLEAR THE ENEMY OUT", g_letter[z]);
		}
		if (st_notify_progress(id, ST_LIVE_ZONE, ST_NK_ZONE, level, g_state[z] == TSB_TAKING ? pct * 10 : -1, 0.6, "%s", mine))
		{
			// the live bar under the crosshair (STRATEGY.txt 15.10)
		}
		else if (h9vgui_supported(id))
		{
			h9vgui_notice_bar(id, "stz.cap", text, pct * 10, 0.6, r, g, b);
		}
		else
		{
			set_hudmessage(r, g, b, -1.0, 0.47, 0, 0.0, 0.6, 0.05, 0.3, 3);
			show_hudmessage(id, "%s  %d%%", text, pct);
		}
	}
}

side_name(side, out[], len)
{
	st_side_name(side, out, len);
}

/* ---- the admin's view --------------------------------------------------------------------------- */

public cmd_zones(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	if (!g_have_core || !st_active())
	{
		console_print(id, "[STRATEGY] st_zones %s: this map is not Strategy's.", ZN_BUILD);
		return PLUGIN_HANDLED;
	}
	new full = St_CapFull(get_pcvar_num(g_cv_time));
	console_print(id, "[STRATEGY] st_zones %s: %d zone(s), phase %d, links %d, rcbot reads tsm_pres_mode ^"strategy^" only with its change.",
		ZN_BUILD, g_zone_n, st_phase(), get_pcvar_num(g_cv_links));
	for (new z = 1; z <= g_zone_n; z++)
	{
		console_print(id, "  %c %-20s holder %d, progress %d%% (%s), state %d, taker %d, inside %d/%d, defenders %d, enemy buildings for side 1/2 %d/%d, block %d, base %d, links 0x%x, may 0x%x",
			g_letter[z], g_name[z], g_owner[z], St_CapPercent(g_prog[z], full), g_prog[z] >= 0 ? "+" : "-", g_state[z], g_taker[z],
			g_cnt[z][1], g_cnt[z][2], st_zone_defenders(z), barring(z, 1), barring(z, 2), g_block[z], g_base[z], st_zone_links(z),
			(g_ring[z] > 0 && pev_valid(g_ring[z])) ? pev(g_ring[z], pev_iuser4) : 0);
	}
	return PLUGIN_HANDLED;
}
