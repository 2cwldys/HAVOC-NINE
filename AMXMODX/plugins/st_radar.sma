/*
 * st_radar.sma -- STRATEGY's radar and world-marker feed (docs\STRATEGY.txt 15.2, 15.3), for the client's radar, its icons over the zones and
 * nodes and its team chat window (reTS cl_dll h9_strategy_hud.cpp, h9_teamchat.cpp).
 *
 * The client sees only what is in its PVS, so the far teammates, the zones, the nodes, the buildings and the enemies its side has spotted
 * come from here, in the message H9StRadar, to a human whose game says _h9st 1 in its userinfo (a game without the radar never gets it). It
 * reads the mode through include\st_api.inc (ts_strategy.amxx) and makes no entity and changes nothing of the game.
 *
 * WHEN. The feed runs while st_phase() is not ST_PHASE_OFF (an h9_st_ map with the mode on); st_radar 0 stops it. Anywhere else nothing is
 * sent, and a game that was told Strategy is told it is off (HELLO with no flags), so other modes look exactly as before.
 *   on join, a team change, _h9st turning 1, a new match:  HELLO, the zones and nodes (where, and how they stand), the buildings the side
 *                                                          knows, the marks
 *   every st_radar_rate seconds (0.5):                     what changed of the zones, nodes and buildings (to everyone it concerns), and
 *                                                          each player's units
 *   every st_spot_rate seconds (1.0), spread over frames:  SPOTTING. An enemy player is spotted while any living player or bot of the other
 *                                                          side has a clear line from his eyes to the enemy's eyes or middle within
 *                                                          st_spot_range units, and no farther than the haze lets a player see
 *                                                          (h9_ai_sight, h9_weather.sma). He stays on the side's radar st_spot_hold seconds after
 *                                                          the last sight (5), with his age, so the client fades him over the last second.
 *                                                          An enemy building or truck seen so is known to the side for the match.
 *                                                          The AI soldiers not of a side and the mutants are spotted by the same rule,
 *                                                          at most 16 a tenth of a second, and by a Radar Mast (st_radar_mast_soldiers,
 *                                                          st_radar_mast_mutants). st_fog_strict keeps the unspotted out of the command view.
 *
 * THE MESSAGE H9StRadar (registered here, size -1); byte 0 the op; coordinates whole units in a short, never write_coord:
 *   1 HELLO   byte version (1), byte flags (1 on, 2 radar, 4 markers, 8 no ping for chat), byte the player's side, byte st_spot_hold
 *   2 ZONES   byte n, n x { byte zone, byte letter, short x, short y, short z, short radius }
 *   3 ZSTATE  byte n, n x { byte zone, byte owner | taker << 2 | base << 4 | 64 defended, byte progress (0-100, 255 unknown), byte defenders }
 *   4 NODES   byte n, n x { byte node, short x, short y, short z, byte zone, byte home }
 *   5 NSTATE  byte n, n x { byte node, byte owner | state << 2 }   state 0 standing or free, 1 a frame, 2 cut off
 *   6 BUILD   byte n, n x { short handle, byte kind, byte side | flags << 2, short x, short y }   flags 1 standing (0 gone), 2 frame, 4 seen
 *   7 UNITS   byte parts (1 first, 2 last), short anchor x, short anchor y, byte n,
 *             n x { byte player (0 none; a vehicle: 200 + its type ST_VEH_*), byte kind | side2 << 3 | age << 4, char dx / 64, char dy / 64, byte yaw / 1.40625 }
 *             kind 0 teammate, 1 spotted enemy, 2 vehicle, 3 truck, 4 commander, 5 AI soldier; side2 1 for side 2
 *             6 a mutant, 7 an AI soldier that is not of the side (side2 the enemy's; player byte 255 when of no side): to a game whose
 *             _h9st is "12" only, after everything else, the nearest 24 mutants and 64 soldiers
 *   8 MARKS   byte n, n x { byte id, byte kind (1 attack, 2 move, 3 defend, 4 order, 5 rally), short x, short y, short z }
 *             ids 1 to 8 the commander's marks (st_mark_info), 9 to 16 the side's order dots (st_units' st_order_dot: where its AI
 *             units were sent, STRATEGY.txt 14.3), so the side sees them on the radar and as world dots
 *  14 COND    byte n, n x { short handle, byte percent, byte state (st_field.inc ST_BSTATE_*) }   the side's own buildings: how far a frame is
 *             built, or the health of a finished one; on join and as it changes by 3 or more (11 to 13 are st_supply's, STRATEGY.txt 8.19)
 *             Version 2 (st_sides_play 3 or 4, the whole map; only to a game that says _h9st 124, older ones get no feed): HELLO's version
 *             is 2, sides are 0 to 4, ZSTATE is zone, owner | taker << 3 | 64 defended, base, progress, defenders; NSTATE's byte is
 *             owner | state << 3; BUILD's side byte is side | flags << 3; a UNITS unit is player, kind | age << 4, side, dx, dy, yaw
 *   9 NAMES   byte n (2, or the sides in play), then for side 1 to n { byte n, n name bytes, byte m, m tag bytes }: tsm_teamN_name_h9 and tsm_teamN_tag_h9 (st_side.inc)
 *  15 LOOK    byte side, byte sides in play, byte flags (1 a colour is given), byte r, g, b, then byte length and text of the soldiers'
 *             model, the emblem and the picture ("" none). One a side after HELLO and NAMES, only to a game that says _h9st 123.
 * reTS cl_dll\h9_strategy_calc.h reads the same, and its test (tests\strategy_test.cpp) writes it byte by byte.
 *
 * BANDWIDTH. The zones, nodes and buildings go once and then only as they change (4 bytes a zone, 2 a node, 8 a building). The units go at
 * st_radar_rate, 5 bytes each, at most UNITS_PER_MSG to a message, only those within st_radar_send_range of the player (the radar's largest
 * range is 8000): 64 a side with everyone in range is about 130 units, four messages of about 180 bytes twice a second, about 1.4 KB/s a
 * player; a 32-a-side match about 0.7 KB/s. Bots get nothing.
 *
 * WHAT IT NEEDS OF ts_strategy. st_api.inc gives the zones, nodes, their holders and defenders. The natives under "not yet in st_api.inc"
 * below are what this feed also reads; until ts_strategy (or st_build) has them they are unbound and answer 0 (the native filter), so the
 * feed sends no takers' progress, no buildings, no truck and no marks, and works out a refinery's "cut off" from its zone's holder.
 *
 * GPLv3, as the rest of the plugins (LICENSE.md).
 */
#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <st_api>
#include <st_side>
#include <st_radar>
#include <st_look>
#include <tsm_api>
#include <h9_ai_sight> // h9_ai_sight: nobody spots farther than the haze lets a player see
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)

#define PLUGIN  "st_radar"
#define VERSION "1.0"
#define AUTHOR  "H9"

/* ---- not yet in st_api.inc: what the feed asks of ts_strategy / st_build (unbound until they exist; see the report) ---- */
#if !defined st_zone_taker
/** The side taking a zone now (0 none, 1 or 2). */
native st_zone_taker(zone);
#endif
#if !defined st_zone_progress
/** How far the taker is, 0 to 100; -1 when nobody is taking it. */
native st_zone_progress(zone);
#endif
#if !defined st_node_state
/** A node's state: 0 free or a finished refinery, 1 a refinery frame being built, 2 a refinery cut off (its zone held or being taken by the enemy). */
native st_node_state(node);
#endif
#if !defined st_building_max
/** The highest building handle there has been this match (handles run 1 to it). */
native st_building_max();
#endif
#if !defined st_building_info
/** A building's side, entity, kind (the builder's number), whether it stands and whether it is finished (false: a frame). 1 when there is such a handle. */
native st_building_info(building, &side, &ent, &kind, &bool:alive, &bool:ready);
#endif
#if !defined st_truck_ent
/** A side's command truck entity, 0 for none. */
native st_truck_ent(side);
#endif
#if !defined st_mark_info
/** A side's mark in slot 0 to 7: its kind (1 attack, 2 move, 3 defend, 4 order, 5 rally; 0 an empty slot) and place. */
native st_mark_info(side, slot, Float:origin[3]);
#endif
// st_order_dot (st_units.amxx, st_api.inc's ST_UNITS block): unbound without st_units, and then no order dot is sent.
// st_vehicle_max, st_vehicle_info (st_vehicles.amxx, st_api.inc's ST_VEHICLES block): unbound without st_vehicles, and then no
// vehicle is sent. A side's own vehicles are always on its radar; an enemy's for st_spot_hold seconds after the side last saw it.

#define FEED_VERSION   1
#define FEED_VERSION4  2      // more than two sides: only to a game that says _h9st 124
#define OP_HELLO       1
#define OP_ZONES       2
#define OP_ZSTATE      3
#define OP_NODES       4
#define OP_NSTATE      5
#define OP_BUILD       6
#define OP_UNITS       7
#define OP_MARKS       8
#define OP_NAMES       9
#define OP_LOOK        15   // how a side looks on the join team cards
#define OP_COND        14   // the side's own buildings: percent built or healthy, and the state
#define COND_PER_MSG   40   // 4 bytes each
#define UNIT_TYPE      200  // a vehicle's player byte: this and its type
#define OP_MAST        10   // short: the Radar Mast's radius (0: masts cover nothing), for the map's ring
#define FLAG_ON        1
#define FLAG_RADAR     2
#define FLAG_MARKERS   4
#define FLAG_QUIETCHAT 8
#define FLAG_NOSTAR    16
#define UNIT_MATE      0
#define UNIT_ENEMY     1
#define UNIT_VEHICLE   2
#define UNIT_TRUCK     3
#define UNIT_COMMANDER 4
// 5 is the client's AI soldier of the own side (not sent). 6 and 7 go only to a game whose _h9st is "12" (knows_hostiles).
#define UNIT_MUTANT    6   // a mutant; its side bit means nothing
#define UNIT_FOE_AI    7   // an AI soldier not of the side: side bit the enemy's; player byte 255 when it is of no side (a neutral zone's)
#define HOSTILE_MAX    256 // AI soldiers and mutants kept track of
#define ENT_MAX        2048
#define MUTANTS_SENT   24  // the nearest of them to the player
#define SOLDIERS_SENT  64
#define SPOT_HOSTILES  16  // the most the spotting looks at in one turn
#define BLD_STANDING   1
#define BLD_FRAME      2
#define BLD_SEEN       4

#define MAX_SLOTS      129
#define ZONES_PER_MSG  16     // 10 bytes each
#define ZSTATE_PER_MSG 37     // 4, or 5 with four sides
#define NODES_PER_MSG  18     // 9
#define NSTATE_PER_MSG 80     // 2
#define BUILD_PER_MSG  20     // 8
#define UNITS_PER_MSG  34     // 5, after 7 bytes of header: 177 bytes
#define UNITS_PER_MSG4 30     // 6 each with four sides: 187 bytes
#define UNITS_MOST     (g_v4 ? UNITS_PER_MSG4 : UNITS_PER_MSG)
#define MAX_MARKS      8
#define STEP           64.0   // units a step of a unit's dx, dy
#define MAX_BUILD      256
#define TASK_TICK      83100
#define TASK_SPOT      83101
#define TASK_FOG       83102
#define TASK_JOIN      83200  // + player

new g_msg;
new g_cv_on, g_cv_rate, g_cv_spot_range, g_cv_spot_hold, g_cv_spot_rate, g_cv_send_range, g_cv_markers, g_cv_radar, g_cv_chat_sound, g_cv_star;
new bool:g_feed[MAX_SLOTS];        // this player gets the feed (human, _h9st 1, told HELLO)
new g_side[MAX_SLOTS];             // the side he was last told
new Float:g_seen[MAX_SLOTS][ST_SIDES + 1];   // when each side that fights him last saw him, by the side that saw; -1 never

// the Radar Mast and the strict fog (STRATEGY.txt 15.3b)
#define MAST_MAX 8
new g_cv_mast, g_cv_mast_radius, g_cv_mast_rate, g_cv_fog;
new g_mast_n[ST_SIDES + 1], Float:g_mast_at[ST_SIDES + 1][MAST_MAX][3];
new Float:g_mast_next;
new g_mast_told[MAX_SLOTS];        // the radius each fed player was last told
new g_fw_hello;                    // st_radar_hello(id): a player was told HELLO
new g_viewers;                     // commanders in the top-down view now
new bool:g_viewing[MAX_SLOTS];
new g_fside[MAX_SLOTS];            // every player's side, for the pack filter
new g_veh_side[2048];              // a live vehicle's entity to its side
new g_veh_of[2048];                // ... and to its handle
new bool:g_have_core = true;       // tsm_shown (the match mode): without it nobody is cloaked
new g_zstate[ST_MAX_ZONES + 1];    // what each zone's state was last sent as (-1 never)
new g_nstate[ST_MAX_NODES + 1];
new g_bstate[MAX_BUILD + 1];       // a building's flags | side << 8 as last sent; 0 none
new g_cond[MAX_BUILD + 1];         // its percent | state << 8 | 65536 as last sent; 0 not told
new g_bknown[MAX_BUILD + 1];       // bit side: that side has seen this (enemy) building
new g_btold[MAX_BUILD + 1];        // bit side: that side was told of the building
new g_truck_known[ST_SIDES + 1];   // by side: the enemies whose truck it has seen, bit side
new g_look_cv[ST_SIDES_MAX + 1][3], g_look_sig, Float:g_look_at; // each side's colour, emblem and picture cvar, what they said, when they are read again
new Float:g_vseen[ST_VEH_MAX + 1][ST_SIDES + 1]; // when side 1 or 2 last saw an enemy vehicle (by st_vehicles' handle); 0 never
new g_spot_next = 1;               // the next enemy the spotting looks at
new g_cv_mast_mutants, g_cv_mast_soldiers;
new g_hos[HOSTILE_MAX], g_nhos;    // the living AI soldiers and mutants, listed again at each mast sweep
new g_hcode[ENT_MAX];              // ... and what each is: its side, ST_HOS_NEUTRAL, ST_HOS_MUTANT, 0 none
new Float:g_hseen[ENT_MAX][ST_SIDES];   // when each side last saw it, [side - 1]; 0 never
new g_hnext;                       // the next of them the spotting looks at
new Float:g_spot_round;            // when the round of spotting in progress began
new g_buf[192], g_len;
new g_card_missing;                 // the card files already logged as not there
new bool:g_v4;                      // three or four sides on this map: the feed is version 2
new g_most = 2;                     // the highest side the feed names

public plugin_precache()
{
	g_msg = engfunc(EngFunc_RegUserMsg, "H9StRadar", -1);
	precache_looks();
}

/// The emblem and picture files the faction files name, for players to download. Every faction file is read: which of them
/// sides 3 and 4 take (st_faction3/4) is not known yet as the map loads.
precache_looks()
{
	precache_side_dir();
	new dir[96], file[64], path[192];
	get_configsdir(dir, charsmax(dir));
	add(dir, charsmax(dir), "/strategy/factions");
	new h = open_dir(dir, file, charsmax(file));
	if (!h)
	{
		return;
	}
	do
	{
		new n = strlen(file);
		if (n < 5 || !equali(file[n - 4], ".ini"))
		{
			continue;
		}
		formatex(path, charsmax(path), "%s/%s", dir, file);
		new f = fopen(path, "rt");
		if (!f)
		{
			continue;
		}
		new line[256], key[16], value[64];
		while (!feof(f))
		{
			fgets(f, line, charsmax(line));
			trim(line);
			value[0] = 0;
			parse(line, key, charsmax(key), value, charsmax(value));
			new bool:emblem = equali(key, "emblem") != 0;
			if ((!emblem && !equali(key, "picture")) || !value[0])
			{
				continue;
			}
			new tga[96];
			if (!St_PlainName(value, emblem ? 23 : 31))
			{
				log_amx("[STRATEGY] %s: %s ^"%s^" is not a plain file name; not used.", file, key, value);
				continue;
			}
			look_file(emblem, value, tga, charsmax(tga));
			if (file_exists(tga, true))
			{
				precache_generic(tga);
			}
			else
			{
				log_amx("[STRATEGY] %s: %s is not there; players are sent nothing for it.", file, tga);
			}
		}
		fclose(f);
	}
	while (next_file(h, file, charsmax(file)));
	close_dir(h);
}

/// Every plainly named picture a host keeps with the side cards' ones: a mapconfig's cvars are not read yet when the files are listed, so
/// whatever they may name is listed. A game that has a file already is sent nothing.
precache_side_dir()
{
	new file[64];
	new h = open_dir("gfx/vgui/h9_sides", file, charsmax(file));
	if (!h)
	{
		return;
	}
	do
	{
		new n = strlen(file);
		if (n < 5 || !equali(file[n - 4], ".tga"))
		{
			continue;
		}
		new name[64], path[96];
		copy(name, n - 4, file);
		new bool:emblem = equali(name, "emblem_", 7) != 0;
		if (St_PlainName(name[emblem ? 7 : 0], emblem ? 23 : 31))
		{
			formatex(path, charsmax(path), "gfx/vgui/h9_sides/%s", file);
			precache_generic(path);
		}
	}
	while (next_file(h, file, charsmax(file)));
	close_dir(h);
}

look_file(bool:emblem, const name[], out[], len)
{
	formatex(out, len, emblem ? "gfx/vgui/h9_sides/emblem_%s.tga" : "gfx/vgui/h9_sides/%s.tga", name);
}

public plugin_natives()
{
	set_native_filter("native_filter");
	register_native("st_side_sees", "nat_side_sees");
	register_native("st_side_sees_vehicle", "nat_side_sees_vehicle");
	register_native("st_side_knows_building", "nat_side_knows_building");
	register_native("st_side_knows_truck", "nat_side_knows_truck");
}

// st_api.inc's natives (when ts_strategy is not loaded) and the ones it does not have yet: unbound, they answer 0.
public native_filter(const name[], index, trap)
{
	if (equal(name, "st_", 3))
	{
		return PLUGIN_HANDLED;
	}
	if (equal(name, "tsm_", 4))
	{
		g_have_core = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on = register_cvar("st_radar", "1");
	// The join team cards (STRATEGY.txt 15.10g). Sides 1 and 2 keep the client's blue and red while their colour is "". Emblem and picture: file
	// names in gfx/vgui/h9_sides, "" the game's own choice (sides 3 and 4: their faction file's). A value changed in a
	// match goes out to everybody within two seconds (changed_looks); a file added to the folder is downloaded from the next map.
	register_cvar("st_side1_color", "");
	register_cvar("st_side2_color", "");
	new cvar[24];
	for (new side = 1; side <= ST_SIDES_MAX; side++)
	{
		formatex(cvar, charsmax(cvar), "st_side%d_emblem", side);
		register_cvar(cvar, "");
		formatex(cvar, charsmax(cvar), "st_side%d_picture", side);
		register_cvar(cvar, "");
	}
	g_cv_radar = register_cvar("st_radar_allow", "1");
	g_cv_markers = register_cvar("st_markers_allow", "1");
	g_cv_chat_sound = register_cvar("st_chat_sound", "1");            // a ping in the players' games when somebody writes in the chat
	g_cv_star = register_cvar("st_cmd_star", "1");                    // a star over the side's commander, for his own side
	g_cv_rate = register_cvar("st_radar_rate", "0.5");
	g_cv_send_range = register_cvar("st_radar_send_range", "8000");
	g_cv_spot_range = register_cvar("st_spot_range", "3000");
	g_cv_spot_hold = register_cvar("st_spot_hold", "5");
	g_cv_spot_rate = register_cvar("st_spot_rate", "1.0");
	g_cv_mast = register_cvar("st_radar_mast", "1");                  // the Radar Mast covers its side (0 off)
	g_cv_mast_radius = register_cvar("st_radar_mast_radius", "6000");  // how far round a finished mast enemies show
	g_cv_mast_rate = register_cvar("st_radar_mast_rate", "1.0");      // seconds between two sweeps of the masts
	g_cv_fog = register_cvar("st_fog_strict", "1");                   // the commander's view shows only enemies his side has spotted
	g_cv_mast_mutants = register_cvar("st_radar_mast_mutants", "1");    // the mast shows its side the mutants in its ring
	g_cv_mast_soldiers = register_cvar("st_radar_mast_soldiers", "1");  // ... and the AI soldiers not of its side
	register_forward(FM_AddToFullPack, "fw_fog_pack", 0);
	for (new i = 0; i < MAX_SLOTS; i++)
	{
		unseen(i);
	}
	reset_sent();
}

public plugin_cfg()
{
	g_fw_hello = CreateMultiForward("st_radar_hello", ET_IGNORE, FP_CELL);
	// st_sides_play is set as the map loads (ts_strategy's precache): two, or the feed is version 2 for the whole map
	new sides = clamp(get_cvar_num("st_sides_play"), 2, ST_SIDES_MAX);
	g_v4 = sides > 2;
	g_most = g_v4 ? sides : St_Sides();
	// configs/st_radar.cfg: the server's own settings
	new file[160];
	get_configsdir(file, charsmax(file));
	add(file, charsmax(file), "/st_radar.cfg");
	if (file_exists(file))
	{
		server_cmd("exec %s", file);
		server_exec();
	}
	set_task(0.1, "task_spot", TASK_SPOT, _, _, "b");
	set_task(0.2, "task_fog", TASK_FOG, _, _, "b");
	schedule_tick();
}

schedule_tick()
{
	remove_task(TASK_TICK);
	new Float:rate = get_pcvar_float(g_cv_rate);
	if (rate < 0.2)
	{
		rate = 0.2;
	}
	set_task(rate, "task_tick", TASK_TICK);
}

bool:mode_on()
{
	return get_pcvar_num(g_cv_on) != 0 && g_msg > 0 && st_phase() != ST_PHASE_OFF;
}

/* ---- players ------------------------------------------------------------------------------- */

side_of(id)
{
	if (id < 1 || id >= MAX_SLOTS || !is_user_connected(id))
	{
		return 0;
	}
	new t = pev(id, pev_team);
	return St_IsSide(t) ? t : 0;
}

bool:wants_feed(id)
{
	if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
	{
		return false;
	}
	new info[4];
	h9_uinfo_get(id, "_h9st", info, charsmax(info));
	// with three or four sides an older game could not read the feed: it gets none
	return info[0] == '1' && (!g_v4 || St_ReadsV2(info));
}

public client_putinserver(id)
{
	g_feed[id] = false;
	g_side[id] = -1;
	unseen(id);
	remove_task(TASK_JOIN + id);
	set_task(1.5, "task_join", TASK_JOIN + id);
}

/// Nobody has seen him.
unseen(p)
{
	for (new side = 0; side <= St_Sides(); side++)
	{
		g_seen[p][side] = -1.0;
	}
}

public client_disconnected(id)
{
	g_feed[id] = false;
	unseen(id);
	remove_task(TASK_JOIN + id);
}

public client_infochanged(id)
{
	if (!is_user_connected(id))
	{
		return;
	}
	new bool:wants = wants_feed(id);
	if (wants && !g_feed[id])
	{
		remove_task(TASK_JOIN + id);
		set_task(0.5, "task_join", TASK_JOIN + id);
	}
	else if (!wants && g_feed[id])
	{
		g_feed[id] = false; // the game stops drawing it of itself
	}
}

public task_join(task)
{
	new id = task - TASK_JOIN;
	if (mode_on() && wants_feed(id))
	{
		send_all(id);
	}
}

public st_phase_changed(old, now)
{
	if (now == ST_PHASE_OFF)
	{
		// the mode went off: every game that was told it is on is told it is off
		for (new id = 1; id < MAX_SLOTS; id++)
		{
			if (g_feed[id] && is_user_connected(id))
			{
				hello(id, 0, 0);
			}
			g_feed[id] = false;
		}
		return;
	}
	if (now == ST_PHASE_VOTE || old == ST_PHASE_OFF)
	{
		// a new match: the buildings and what was seen are gone; everybody gets the whole picture again
		reset_sent();
		for (new i = 0; i < MAX_SLOTS; i++)
		{
			unseen(i);
		}
		for (new id = 1; id < MAX_SLOTS; id++)
		{
			if (wants_feed(id))
			{
				send_all(id);
			}
		}
	}
}

// The tsm_cap ring st_zones keeps for a zone (iuser1 its handle), found once and kept; 0 none.
new g_ring[ST_MAX_ZONES + 1];
new Float:g_ring_look[ST_MAX_ZONES + 1]; // when it was last looked for in vain: once every 5 seconds, not every tick
zone_ring(z)
{
	if (z < 1 || z > ST_MAX_ZONES)
	{
		return 0;
	}
	new r = g_ring[z];
	if (r > 0 && pev_valid(r) && pev(r, pev_iuser1) == z)
	{
		return r;
	}
	g_ring[z] = 0;
	new Float:now = get_gametime();
	if (g_ring_look[z] > 0.0 && now - g_ring_look[z] < 5.0 && now >= g_ring_look[z])
	{
		return 0;
	}
	g_ring_look[z] = now;
	r = -1;
	while ((r = engfunc(EngFunc_FindEntityByString, r, "classname", "tsm_cap")) > 0)
	{
		if (pev(r, pev_iuser1) == z)
		{
			g_ring[z] = r;
			return r;
		}
	}
	return 0;
}

reset_sent()
{
	for (new z = 0; z <= ST_MAX_ZONES; z++)
	{
		g_zstate[z] = -1;
	}
	for (new n = 0; n <= ST_MAX_NODES; n++)
	{
		g_nstate[n] = -1;
	}
	for (new b = 0; b <= MAX_BUILD; b++)
	{
		g_bstate[b] = 0;
		g_btold[b] = 0;
		g_cond[b] = 0;
		g_bknown[b] = 0;
	}
	arrayset(g_truck_known, 0, sizeof g_truck_known);
	for (new e = 0; e < ENT_MAX; e++)
	{
		for (new s = 0; s < St_Sides(); s++)
		{
			g_hseen[e][s] = 0.0;
		}
	}
	for (new h = 0; h <= ST_VEH_MAX; h++)
	{
		for (new s = 0; s <= ST_SIDES; s++)
		{
			g_vseen[h][s] = 0.0;
		}
	}
	for (new z = 0; z <= ST_MAX_ZONES; z++)
	{
		g_ring[z] = 0;
		g_ring_look[z] = 0.0;
	}
}

/* ---- the message ----------------------------------------------------------------------------- */

w_begin(op)
{
	g_len = 0;
	w_byte(op);
}
w_byte(v)
{
	if (g_len < sizeof(g_buf))
	{
		g_buf[g_len++] = v & 0xFF;
	}
}
w_short(v)
{
	if (v > 32767)
	{
		v = 32767;
	}
	if (v < -32767)
	{
		v = -32767;
	}
	w_byte(v);
	w_byte(v >> 8);
}
w_send(id)
{
	// Begun with fakemeta's EngFunc_MessageBegin, as h9_motd and st_menu do: AMX Mod X's message_begin refuses a message a plugin
	// registered (Metamod-R records only the game DLL's own), so every send failed with "invalid message id" and no radar was drawn.
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg, Float:{0.0, 0.0, 0.0}, id);
	for (new i = 0; i < g_len; i++)
	{
		write_byte(g_buf[i]);
	}
	message_end();
}

hello(id, flags, side)
{
	new hold = get_pcvar_num(g_cv_spot_hold);
	w_begin(OP_HELLO);
	w_byte((flags && g_v4) ? FEED_VERSION4 : FEED_VERSION);
	w_byte(flags);
	w_byte(side);
	w_byte(hold < 1 ? 1 : (hold > 60 ? 60 : hold));
	w_send(id);
	// his game starts clean: st_supply sends its lists again
	new ret;
	ExecuteForward(g_fw_hello, ret, id);
}

/// NAMES: byte 2, then for side 1 and 2 { byte length, the name's bytes, byte length, the tag's bytes }: what the sides are called (st_side.inc), for
/// the client's text ("COMMAND VIEW  <name>"). Sent with every full picture: at connect, a team change, a new match and the map's start.
names(id)
{
	w_begin(OP_NAMES);
	w_byte(g_most);
	for (new s = 1; s <= g_most; s++)
	{
		new name[32], tag[8];
		st_side_name(s, name, charsmax(name));
		st_side_tag(s, tag, charsmax(tag));
		new n = strlen(name);
		w_byte(n);
		for (new i = 0; i < n; i++)
		{
			w_byte(name[i]);
		}
		n = strlen(tag);
		w_byte(n);
		for (new i = 0; i < n; i++)
		{
			w_byte(tag[i]);
		}
	}
	w_send(id);
}

/// LOOK: one message a side in play, to a game that reads it.
looks(id)
{
	new info[4];
	h9_uinfo_get(id, "_h9st", info, charsmax(info));
	if (!St_ReadsLook(info))
	{
		return;
	}
	new sides = clamp(get_cvar_num("st_sides_play"), 2, ST_SIDES_MAX);
	for (new side = 1; side <= sides; side++)
	{
		new rgb[3], flags = 0, key[24], text[64], word[3][8];
		if (side > 2)
		{
			st_side_colour(side, rgb);
			flags = 1;
		}
		else
		{
			// sides 1 and 2 keep the client's blue and red unless a host set a colour
			formatex(key, charsmax(key), "st_side%d_color", side);
			new cv = get_cvar_pointer(key);
			if (cv)
			{
				get_pcvar_string(cv, text, charsmax(text));
				if (parse(text, word[0], 7, word[1], 7, word[2], 7) == 3)
				{
					for (new i = 0; i < 3; i++)
					{
						rgb[i] = clamp(str_to_num(word[i]), 0, 255);
					}
					flags = 1;
				}
			}
		}
		w_begin(OP_LOOK);
		w_byte(side);
		w_byte(sides);
		w_byte(flags);
		w_byte(rgb[0]);
		w_byte(rgb[1]);
		w_byte(rgb[2]);
		look_model(side, text, charsmax(text));
		w_string(text);
		for (new k = 0; k < 2; k++)
		{
			new name[64];
			card_file(side, k, name, charsmax(name));
			w_string(name);
		}
		w_send(id);
	}
}

/// A side's colour, emblem or picture set during a match (a config, the server's console): everybody is told how the sides look, as at a join.
changed_looks()
{
	new Float:now = get_gametime();
	if (now < g_look_at)
	{
		return;
	}
	g_look_at = now + 2.0;
	new key[24], text[64], sig = 5381;
	for (new side = 1; side <= ST_SIDES_MAX; side++)
	{
		for (new k = 0; k < 3; k++)
		{
			if (!g_look_cv[side][k])
			{
				formatex(key, charsmax(key), "st_side%d_%s", side, k == 0 ? "color" : (k == 1 ? "emblem" : "picture"));
				g_look_cv[side][k] = get_cvar_pointer(key);
			}
			text[0] = 0;
			if (g_look_cv[side][k])
			{
				get_pcvar_string(g_look_cv[side][k], text, charsmax(text));
			}
			for (new i = 0; text[i]; i++)
			{
				sig = (sig * 33) ^ text[i];
			}
			sig = sig * 33 + 7;
		}
	}
	if (sig == g_look_sig)
	{
		return;
	}
	new bool:first = g_look_sig == 0;
	g_look_sig = sig;
	for (new id = 1; id < MAX_SLOTS && !first; id++)
	{
		if (g_feed[id] && is_user_connected(id))
		{
			looks(id);
		}
	}
}

/// The emblem (k 0) or picture (k 1) of a side's card into name: st_sideN_emblem or _picture, else (sides 3 and 4) the faction file's; "" when
/// neither names a plain file that is there.
card_file(side, k, name[], len)
{
	new key[24];
	formatex(key, charsmax(key), "st_side%d_%s", side, k == 0 ? "emblem" : "picture");
	get_cvar_string(key, name, len);
	trim(name);
	if (name[0] && card_there(side, k, name))
	{
		return;
	}
	name[0] = 0;
	if (side > 2 && st_faction_get(side, k == 0 ? "emblem" : "picture", name, len) && !card_there(side, k, name))
	{
		name[0] = 0;
	}
}

/// Whether name is a card file that is there; one that is not is logged once a map.
bool:card_there(side, k, const name[])
{
	new tga[96];
	look_file(k == 0, name, tga, charsmax(tga));
	if (St_PlainName(name, k == 0 ? 23 : 31) && file_exists(tga, true))
	{
		return true;
	}
	new bit = 1 << (side * 2 + k);
	if (!(g_card_missing & bit))
	{
		g_card_missing |= bit;
		log_amx("[STRATEGY] side %d: ^"%s^" is not a picture in gfx/vgui/h9_sides; the game's own is shown.", side, name);
	}
	return false;
}

w_string(const s[])
{
	new n = strlen(s);
	w_byte(n);
	for (new i = 0; i < n; i++)
	{
		w_byte(s[i]);
	}
}

/// Whether name is a player model that is there.
bool:has_model(const name[])
{
	new path[96];
	if (!St_PlainName(name, 31))
	{
		return false;
	}
	formatex(path, charsmax(path), "models/player/%s/%s.mdl", name, name);
	return file_exists(path, true) != 0;
}

/// The model of a side's card, as the players get it on this map: its Assault class's (sides 1 and 2: with tsm_model_mode force; blank:
/// the class tsm_model_fallback_class names; sides 3 and 4: the faction file's line), else the side's soldier model, else "soldier".
look_model(side, out[], len)
{
	out[0] = 0;
	if (side <= 2)
	{
		new mode[16];
		get_cvar_string("tsm_model_mode", mode, charsmax(mode));
		if (equali(mode, "force"))
		{
			st_class_side_model(1, side, out, len);
			if (!out[0])
			{
				st_class_side_model(max(get_cvar_num("tsm_model_fallback_class"), 1), side, out, len);
			}
		}
	}
	else
	{
		new path[160];
		if (st_faction_path(side, path, charsmax(path)))
		{
			new f = fopen(path, "rt");
			if (f)
			{
				new line[256], key[16], cls[32], list[64];
				while (!out[0] && !feof(f))
				{
					fgets(f, line, charsmax(line));
					trim(line);
					list[0] = 0;
					parse(line, key, charsmax(key), cls, charsmax(cls), list, charsmax(list));
					if (equali(key, "class") && equali(cls, "Assault"))
					{
						new comma = contain(list, ",");
						if (comma >= 0)
						{
							list[comma] = 0;
						}
						copy(out, len, list);
					}
				}
				fclose(f);
			}
		}
	}
	if (!has_model(out))
	{
		st_side_soldier_model(side, out, len);
	}
	if (!has_model(out))
	{
		copy(out, len, "soldier");
	}
}

flags_now()
{
	new f = FLAG_ON;
	if (get_pcvar_num(g_cv_radar))
	{
		f |= FLAG_RADAR;
	}
	if (get_pcvar_num(g_cv_markers))
	{
		f |= FLAG_MARKERS;
	}
	if (!get_pcvar_num(g_cv_chat_sound))
	{
		f |= FLAG_QUIETCHAT;
	}
	if (!get_pcvar_num(g_cv_star))
	{
		f |= FLAG_NOSTAR;
	}
	return f;
}

/* ---- the zones and nodes ---------------------------------------------------------------------- */

zone_state(z)
{
	new owner = st_zone_owner(z);
	if (owner < 0 || owner > g_most)
	{
		owner = 0;
	}
	new taker = st_zone_taker(z), Float:ringProg = 0.0, bool:haveRing = false;
	new r = zone_ring(z);
	if (r > 0)
	{
		// st_zones' tsm_cap ring (docs\BOT_OBJECTIVES.txt 2.5): iuser3 the side taking it, fuser2 the progress, +1 side 1's, -1 side 2's (two sides only; 2.5.1)
		haveRing = true;
		if (!taker)
		{
			taker = pev(r, pev_iuser3);
		}
		pev(r, pev_fuser2, ringProg);
	}
	if (taker < 0 || taker > g_most || taker == owner)
	{
		taker = 0;
	}
	new name[2], Float:o[3], Float:radius, Float:height, base, start;
	st_zone_info(z, name, 0, o, radius, height, base, start);
	if (base < 0 || base > g_most)
	{
		base = 0;
	}
	new def = st_zone_defenders(z);
	def = def < 0 ? 0 : (def > 255 ? 255 : def);
	new prog = taker ? st_zone_progress(z) : 0;
	if (St_Sides() == 2 && taker && taker <= 2 && prog <= 0 && haveRing)
	{
		// toward the taker: 0 the other side's, 50 neutral, 100 his (a zone the enemy holds is worn to neutral first)
		new Float:toward = (taker == 1) ? ringProg : -ringProg;
		prog = floatround((toward + 1.0) * 50.0);
	}
	if (taker && (prog < 0 || prog > 100))
	{
		prog = 255;
	}
	// zone state packed (st_radar.inc)
	return St_ZonePack(owner, taker, base, def > 0 ? 1 : 0, prog & 255, def);
}

node_state(n)
{
	new owner = st_node_owner(n);
	if (owner < 0 || owner > g_most)
	{
		owner = 0;
	}
	new nst = st_node_state(n);
	if (nst < 0 || nst > 2)
	{
		nst = 0;
	}
	if (!nst && owner)
	{
		// worked out here until ts_strategy says it: cut off while the enemy holds or takes the node's zone (4.2)
		new Float:o[3], Float:rich, zone, home, name[2];
		st_node_info(n, o, rich, zone, home, name, 0);
		if (zone > 0)
		{
			new zo = st_zone_owner(zone), zt = st_zone_taker(zone);
			if (St_IsFoe(owner, zo) || St_IsFoe(owner, zt))
			{
				nst = 2;
			}
		}
	}
	return owner | (nst << 3);
}

send_zones(id)
{
	new count = st_zone_count();
	if (count > ST_MAX_ZONES)
	{
		count = ST_MAX_ZONES;
	}
	for (new first = 1; first <= count; first += ZONES_PER_MSG)
	{
		new last = min(count, first + ZONES_PER_MSG - 1);
		w_begin(OP_ZONES);
		w_byte(last - first + 1);
		for (new z = first; z <= last; z++)
		{
			new name[32], Float:o[3], Float:radius, Float:height, base, start;
			new letter = st_zone_info(z, name, charsmax(name), o, radius, height, base, start);
			w_byte(z);
			w_byte(letter);
			w_short(floatround(o[0]));
			w_short(floatround(o[1]));
			w_short(floatround(o[2]));
			w_short(floatround(radius));
		}
		w_send(id);
	}
	for (new first = 1; first <= count; first += ZSTATE_PER_MSG)
	{
		new last = min(count, first + ZSTATE_PER_MSG - 1);
		w_begin(OP_ZSTATE);
		w_byte(last - first + 1);
		for (new z = first; z <= last; z++)
		{
			w_zstate(z, zone_state(z));
		}
		w_send(id);
	}
}

w_zstate(z, s)
{
	w_byte(z);
	if (g_v4)
	{
		w_byte(St_ZoneBits4(s));
		w_byte(St_ZoneBase(s));
	}
	else
	{
		w_byte(St_ZoneByte(s));
	}
	w_byte(St_ZoneProg(s));
	w_byte(St_ZoneDef(s));
}

send_nodes(id)
{
	new count = st_node_count();
	if (count > ST_MAX_NODES)
	{
		count = ST_MAX_NODES;
	}
	for (new first = 1; first <= count; first += NODES_PER_MSG)
	{
		new last = min(count, first + NODES_PER_MSG - 1);
		w_begin(OP_NODES);
		w_byte(last - first + 1);
		for (new n = first; n <= last; n++)
		{
			new Float:o[3], Float:rich, zone, home, name[2];
			st_node_info(n, o, rich, zone, home, name, 0);
			w_byte(n);
			w_short(floatround(o[0]));
			w_short(floatround(o[1]));
			w_short(floatround(o[2]));
			w_byte(zone);
			w_byte(home);
		}
		w_send(id);
	}
	for (new first = 1; first <= count; first += NSTATE_PER_MSG)
	{
		new last = min(count, first + NSTATE_PER_MSG - 1);
		w_begin(OP_NSTATE);
		w_byte(last - first + 1);
		for (new n = first; n <= last; n++)
		{
			w_byte(n);
			w_byte(St_NodeByte(node_state(n), g_v4));
		}
		w_send(id);
	}
}

/* ---- the buildings ------------------------------------------------------------------------------- */

// A building as it should be sent now: flags | side << 8 (0: none, or gone).
building_state(b, &ent)
{
	new side, kind, bool:alive, bool:ready;
	ent = 0;
	if (!st_building_info(b, side, ent, kind, alive, ready) || !alive || side < 1 || side > g_most)
	{
		return 0;
	}
	return (BLD_STANDING | (ready ? 0 : BLD_FRAME)) | (side << 8) | ((kind & 0xFF) << 16);
}

// Whether a side is to have a building: its own, or an enemy one it has seen.
bool:side_has(b, bst, side)
{
	if (!bst)
	{
		return false;
	}
	return St_BuildSide(bst) == side || (g_bknown[b] & (1 << side)) != 0;
}

// Every building the player's side has (on join), in parts.
send_buildings(id)
{
	new side = g_side[id], most = min(st_building_max(), MAX_BUILD), n = 0;
	w_begin(OP_BUILD);
	w_byte(0);
	for (new b = 1; b <= most; b++)
	{
		new ent, s = building_state(b, ent);
		if (!side_has(b, s, side))
		{
			continue;
		}
		w_building(b, s, ent, side);
		n++;
		if (n == BUILD_PER_MSG)
		{
			g_buf[1] = n;
			w_send(id);
			n = 0;
			w_begin(OP_BUILD);
			w_byte(0);
		}
	}
	if (n)
	{
		g_buf[1] = n;
		w_send(id);
	}
}

w_building(b, s, ent, side)
{
	new Float:o[3];
	if (ent > 0 && pev_valid(ent))
	{
		pev(ent, pev_origin, o);
	}
	new bside = St_BuildSide(s), flags = s & 7;
	if (s && bside != side)
	{
		flags |= BLD_SEEN;
	}
	w_short(b);
	w_byte((s >> 16) & 0xFF);
	w_byte(St_BuildByte(bside, flags, g_v4));
	w_short(floatround(o[0]));
	w_short(floatround(o[1]));
}

send_marks(id)
{
	new side = g_side[id];
	w_begin(OP_MARKS);
	w_byte(0);
	new n = 0;
	for (new slot = 0; slot < MAX_MARKS && side; slot++)
	{
		new Float:o[3];
		new kind = st_mark_info(side, slot, o);
		if (kind < 1 || kind > 5)
		{
			continue;
		}
		w_byte(slot + 1);
		w_byte(kind);
		w_short(floatround(o[0]));
		w_short(floatround(o[1]));
		w_short(floatround(o[2]));
		n++;
	}
	// the side's order dots, after the marks (ids 9 to 16)
	for (new d = 0; d < MAX_MARKS && side; d++)
	{
		new Float:o[3];
		new kind = st_order_dot(side, d, o);
		if (kind < 1 || kind > 4)
		{
			continue;
		}
		w_byte(MAX_MARKS + d + 1);
		w_byte(kind);
		w_short(floatround(o[0]));
		w_short(floatround(o[1]));
		w_short(floatround(o[2]));
		n++;
	}
	g_buf[1] = n;
	w_send(id);
}

// The whole picture to one player.
send_all(id)
{
	if (!mode_on() || !wants_feed(id))
	{
		return;
	}
	g_feed[id] = true;
	g_side[id] = side_of(id);
	hello(id, flags_now(), g_side[id]);
	names(id);
	looks(id);
	send_zones(id);
	send_nodes(id);
	send_buildings(id);
	send_conds(id, g_side[id], true);
	send_marks(id);
	send_mast(id);
}

mast_radius()
{
	return get_pcvar_num(g_cv_mast) ? get_pcvar_num(g_cv_mast_radius) : 0;
}

send_mast(id)
{
	g_mast_told[id] = mast_radius();
	w_begin(OP_MAST);
	w_short(g_mast_told[id]);
	w_send(id);
}

/// How far a frame is built, or how healthy a finished building is, and its state: percent | state << 8 | 65536; 0 for none.
cond_of(b, &side)
{
	new ent, kind, bool:alive, bool:ready;
	side = 0;
	if (!st_building_info(b, side, ent, kind, alive, ready) || !alive || !St_IsSide(side) || ent <= 0 || !pev_valid(ent))
	{
		return 0;
	}
	new bst = ready ? pev(ent, pev_iuser2) : 0, Float:part, Float:whole;
	if (ready)
	{
		pev(ent, pev_health, part);
		pev(ent, pev_max_health, whole);
		if (whole > 0.0)
		{
			part /= whole;
		}
		else
		{
			part = 1.0;
		}
	}
	else
	{
		pev(ent, pev_fuser1, part);
	}
	return clamp(floatround(part * 100.0, floatround_floor), ready ? 1 : 0, 100) | ((bst & 3) << 8) | 65536;
}

/// The side's buildings' conditions: to a player all of them, or (id 0) to the whole side those that changed since they were last sent.
send_conds(id, side, bool:all)
{
	if (!St_IsSide(side))
	{
		return;
	}
	new most = min(st_building_max(), MAX_BUILD), n = 0;
	for (new b = 1; b <= most; b++)
	{
		new bside, c = cond_of(b, bside);
		if (!c || bside != side)
		{
			continue;
		}
		if (!all)
		{
			new was = g_cond[b], now = c & 0xFF;
			if (was == c || (was && (was >> 8) == (c >> 8) && now != 100 && abs(now - (was & 0xFF)) < 3))
			{
				continue;
			}
			g_cond[b] = c;
		}
		if (!n)
		{
			w_begin(OP_COND);
			w_byte(0);
		}
		w_short(b);
		w_byte(c & 0xFF);
		w_byte((c >> 8) & 3);
		if (++n == COND_PER_MSG)
		{
			g_buf[1] = n;
			cond_out(id, side);
			n = 0;
		}
	}
	if (n)
	{
		g_buf[1] = n;
		cond_out(id, side);
	}
}

cond_out(id, side)
{
	if (id)
	{
		w_send(id);
	}
	else
	{
		w_send_feed(side);
	}
}

changed_conds()
{
	for (new b = 1; b <= MAX_BUILD; b++)
	{
		new side;
		if (g_cond[b] && !cond_of(b, side))
		{
			g_cond[b] = 0;
		}
	}
	send_conds(0, 1, false);
	send_conds(0, 2, false);
}

/* ---- the tick: what changed, and the units --------------------------------------------------------- */

public task_tick()
{
	schedule_tick();
	if (!mode_on())
	{
		return;
	}
	for (new p = 1; p < MAX_SLOTS; p++)
	{
		if (g_feed[p] && is_user_connected(p) && g_mast_told[p] != mast_radius())
		{
			send_mast(p);
		}
	}
	// a team change: the whole picture again for that player
	for (new id = 1; id < MAX_SLOTS; id++)
	{
		if (g_feed[id] && (!is_user_connected(id) || side_of(id) != g_side[id]))
		{
			if (is_user_connected(id))
			{
				send_all(id);
			}
			else
			{
				g_feed[id] = false;
			}
		}
	}
	changed_looks();
	changed_zones();
	changed_nodes();
	changed_buildings();
	changed_conds();
	for (new id = 1; id < MAX_SLOTS; id++)
	{
		if (g_feed[id])
		{
			send_units(id);
			send_marks(id);
		}
	}
}

// To every player of the feed (side: only those of that side; 0 all).
w_send_feed(side)
{
	for (new id = 1; id < MAX_SLOTS; id++)
	{
		if (g_feed[id] && is_user_connected(id) && (!side || g_side[id] == side))
		{
			w_send(id);
		}
	}
}

changed_zones()
{
	new count = min(st_zone_count(), ST_MAX_ZONES), n = 0;
	w_begin(OP_ZSTATE);
	w_byte(0);
	for (new z = 1; z <= count; z++)
	{
		new s = zone_state(z);
		if (s == g_zstate[z])
		{
			continue;
		}
		g_zstate[z] = s;
		w_zstate(z, s);
		n++;
		if (n == ZSTATE_PER_MSG)
		{
			g_buf[1] = n;
			w_send_feed(0);
			n = 0;
			w_begin(OP_ZSTATE);
			w_byte(0);
		}
	}
	if (n)
	{
		g_buf[1] = n;
		w_send_feed(0);
	}
}

changed_nodes()
{
	new count = min(st_node_count(), ST_MAX_NODES), n = 0;
	w_begin(OP_NSTATE);
	w_byte(0);
	for (new k = 1; k <= count; k++)
	{
		new s = node_state(k);
		if (s == g_nstate[k])
		{
			continue;
		}
		g_nstate[k] = s;
		w_byte(k);
		w_byte(St_NodeByte(s, g_v4));
		n++;
	}
	if (n)
	{
		g_buf[1] = n;
		w_send_feed(0);
	}
}

changed_buildings()
{
	new most = min(st_building_max(), MAX_BUILD);
	for (new side = 1; side <= St_Sides(); side++)
	{
		new n = 0;
		w_begin(OP_BUILD);
		w_byte(0);
		for (new b = 1; b <= most; b++)
		{
			new ent, s = building_state(b, ent);
			new key = s | (g_bknown[b] << 24);
			// what this side was told of it: its bit in g_btold
			new bool:had = (g_btold[b] & (1 << side)) != 0;
			new bool:has = side_has(b, s, side);
			new bool:same = g_bstate[b] == key;
			if (has == had && (same || !has))
			{
				continue;
			}
			w_building(b, has ? s : 0, ent, side);
			n++;
			if (n == BUILD_PER_MSG)
			{
				g_buf[1] = n;
				w_send_feed(side);
				n = 0;
				w_begin(OP_BUILD);
				w_byte(0);
			}
		}
		if (n)
		{
			g_buf[1] = n;
			w_send_feed(side);
		}
	}
	// what was sent is the state now, with the told bits of every side
	for (new b = 1; b <= most; b++)
	{
		new ent, s = building_state(b, ent);
		new told = 0;
		for (new side = 1; side <= St_Sides(); side++)
		{
			if (side_has(b, s, side))
			{
				told |= 1 << side;
			}
		}
		g_bstate[b] = s | (g_bknown[b] << 24);
		g_btold[b] = told;
	}
}

// The player's units: his side's players, the commander, the truck, and the enemies the side has spotted, round him.
send_units(id)
{
	new side = g_side[id];
	if (!St_IsSide(side))
	{
		return; // a spectator: the zones and nodes alone
	}
	new Float:me[3];
	pev(id, pev_origin, me);
	new Float:reach = get_pcvar_float(g_cv_send_range);
	if (reach > 127.0 * STEP)
	{
		reach = 127.0 * STEP;
	}
	new Float:now = get_gametime(), Float:hold = get_pcvar_float(g_cv_spot_hold);
	new commander = st_commander(side);
	new n = 0, bool:first = true;
	units_begin(me, first);
	for (new p = 1; p < MAX_SLOTS; p++)
	{
		if (p == id || !is_user_alive(p))
		{
			continue;
		}
		new ps = side_of(p), kind;
		if (ps == side)
		{
			kind = (p == commander) ? UNIT_COMMANDER : UNIT_MATE;
		}
		else if (St_IsFoe(side, ps) && g_seen[p][side] >= 0.0 && now - g_seen[p][side] <= hold)
		{
			kind = UNIT_ENEMY;
		}
		else
		{
			continue;
		}
		new age = kind == UNIT_ENEMY ? floatround(now - g_seen[p][side], floatround_floor) : 0;
		if (unit(p, p, kind, ps, age, me, reach))
		{
			if (++n == UNITS_MOST)
			{
				units_end(id, false, first);
				first = false;
				n = 0;
				units_begin(me, first);
			}
		}
	}
	// the vehicles (M3): his side's own, and the enemy's while his side has seen them lately
	new most = min(st_vehicle_max(), ST_VEH_MAX);
	for (new h = 1; h <= most; h++)
	{
		new ent, vtype, vside, bool:alive, crew, Float:hp, Float:hpmax;
		if (!st_vehicle_info(h, ent, vtype, vside, alive, crew, hp, hpmax) || !alive || !pev_valid(ent))
		{
			continue;
		}
		new age = 0;
		if (vside != side)
		{
			if (g_vseen[h][side] <= 0.0 || now - g_vseen[h][side] > hold)
			{
				continue;
			}
			age = floatround(now - g_vseen[h][side], floatround_floor);
		}
		if (unit(ent, UNIT_TYPE + vtype, UNIT_VEHICLE, vside, age, me, reach) && ++n == UNITS_MOST)
		{
			units_end(id, false, first);
			first = false;
			n = 0;
			units_begin(me, first);
		}
	}
	// the trucks: his own, and the enemy's once his side has seen it
	for (new s = 1; s <= St_Sides(); s++)
	{
		new t = st_truck_ent(s);
		if (t <= 0 || !pev_valid(t) || !st_truck_alive(s) || (s != side && !(g_truck_known[side] & (1 << s))))
		{
			continue;
		}
		if (unit(t, 0, UNIT_TRUCK, s, 0, me, reach) && ++n == UNITS_MOST)
		{
			units_end(id, false, first);
			first = false;
			n = 0;
			units_begin(me, first);
		}
	}
	if (knows_hostiles(id))
	{
		send_hostiles(id, side, me, reach, now, hold, n, first);
	}
	g_buf[6] = n;
	units_end(id, true, first);
}

// A game that draws UNIT_MUTANT and UNIT_FOE_AI says _h9st "12"; an older one says "1" and would take them for teammates.
bool:knows_hostiles(id)
{
	new info[4];
	h9_uinfo_get(id, "_h9st", info, charsmax(info));
	return info[0] == '1' && info[1] == '2';
}

// The AI soldiers and mutants his side has spotted, round him: the nearest SOLDIERS_SENT and MUTANTS_SENT.
send_hostiles(id, side, const Float:me[3], Float:reach, Float:now, Float:hold, &n, &bool:first)
{
	static cand[HOSTILE_MAX], Float:dist[HOSTILE_MAX];
	new count = 0, Float:o[3];
	for (new i = 0; i < g_nhos; i++)
	{
		new e = g_hos[i];
		if (!St_Hostile(g_hcode[e], side) || g_hseen[e][side - 1] <= 0.0 || now - g_hseen[e][side - 1] > hold
			|| !pev_valid(e) || pev(e, pev_deadflag) != DEAD_NO)
		{
			continue;
		}
		pev(e, pev_origin, o);
		if (floatabs(o[0] - me[0]) > reach || floatabs(o[1] - me[1]) > reach)
		{
			continue;
		}
		cand[count] = e;
		dist[count] = (o[0] - me[0]) * (o[0] - me[0]) + (o[1] - me[1]) * (o[1] - me[1]);
		count++;
	}
	new mutants = 0, soldiers = 0;
	while (count > 0 && (mutants < MUTANTS_SENT || soldiers < SOLDIERS_SENT))
	{
		new best = 0;
		for (new k = 1; k < count; k++)
		{
			if (dist[k] < dist[best])
			{
				best = k;
			}
		}
		new e = cand[best], code = g_hcode[e];
		count--;
		cand[best] = cand[count];
		dist[best] = dist[count];
		if (code == ST_HOS_MUTANT ? mutants >= MUTANTS_SENT : soldiers >= SOLDIERS_SENT)
		{
			continue;
		}
		new kind = UNIT_FOE_AI, who = code == ST_HOS_NEUTRAL ? 255 : 0;
		if (code == ST_HOS_MUTANT)
		{
			kind = UNIT_MUTANT;
			mutants++;
		}
		else
		{
			soldiers++;
		}
		if (unit(e, who, kind, St_IsSide(code) ? code : St_NextFoe(side, 0), floatround(now - g_hseen[e][side - 1], floatround_floor), me, reach) && ++n == UNITS_MOST)
		{
			units_end(id, false, first);
			first = false;
			n = 0;
			units_begin(me, first);
		}
	}
}

units_begin(const Float:me[3], bool:first)
{
	w_begin(OP_UNITS);
	w_byte(first ? 1 : 0);
	w_short(floatround(me[0]));
	w_short(floatround(me[1]));
	w_byte(0); // the count, set as it ends
}

units_end(id, bool:last, bool:first)
{
	g_buf[1] = (first ? 1 : 0) | (last ? 2 : 0);
	if (!last)
	{
		g_buf[6] = UNITS_MOST;
	}
	w_send(id);
}

// One unit, when it is within reach of the anchor; true when it was written.
bool:unit(ent, player, kind, side, age, const Float:me[3], Float:reach)
{
	new Float:o[3], Float:ang[3];
	pev(ent, pev_origin, o);
	pev(ent, pev_angles, ang);
	new Float:dx = o[0] - me[0], Float:dy = o[1] - me[1];
	if (floatabs(dx) > reach || floatabs(dy) > reach)
	{
		return false;
	}
	new qx = floatround(dx / STEP), qy = floatround(dy / STEP);
	qx = clamp(qx, -127, 127);
	qy = clamp(qy, -127, 127);
	new Float:yaw = ang[1];
	while (yaw < 0.0)
	{
		yaw += 360.0;
	}
	while (yaw >= 360.0)
	{
		yaw -= 360.0;
	}
	w_byte(player > 0 && player < 256 ? player : 0);
	if (g_v4)
	{
		w_byte(kind | (clamp(age, 0, 15) << 4));
		w_byte(side);
	}
	else
	{
		w_byte(kind | ((side == 2) ? 8 : 0) | (clamp(age, 0, 15) << 4));
	}
	w_byte(qx);
	w_byte(qy);
	w_byte(floatround(yaw / 1.40625) & 0xFF);
	return true;
}

/* ---- spotting ----------------------------------------------------------------------------------------- */

// Ten times a second a share of the enemies is looked at, so a whole round takes st_spot_rate seconds and no frame does all the traces.
public task_spot()
{
	if (!mode_on())
	{
		return;
	}
	new Float:now = get_gametime(), Float:rate = get_pcvar_float(g_cv_spot_rate);
	if (rate < 0.2)
	{
		rate = 0.2;
	}
	new maxp = get_maxplayers();
	new per = floatround(float(maxp) * 0.1 / rate, floatround_ceil);
	if (per < 1)
	{
		per = 1;
	}
	if (g_spot_next == 1)
	{
		g_spot_round = now;
	}
	if (now >= g_mast_next || g_mast_next - now > 30.0)
	{
		g_mast_next = now + floatmax(get_pcvar_float(g_cv_mast_rate), 0.2);
		list_hostiles();
		mast_sweep(now);
	}
	spot_hostiles(now, rate);
	for (new k = 0; k < per; k++)
	{
		if (g_spot_next > maxp)
		{
			g_spot_next = 1;
			spot_objects();
			if (now - g_spot_round < rate)
			{
				return; // the round is done early: the next one waits for its time
			}
			g_spot_round = now;
		}
		spot_player(g_spot_next++, now);
	}
}

// Whether any living player or bot of `side` sees the point within range: a clear line from his eyes, and no farther than the haze lets
// anybody make out a man (h9_ai_sight; the Radar Mast's sweep goes through haze).
bool:side_sees(side, const Float:at[3], skip, Float:range)
{
	new Float:sight = H9_SightOf();
	if (sight > 0.0 && sight < range)
	{
		range = sight;
	}
	new Float:eye[3], Float:view[3], tr = create_tr2();
	new bool:seen = false;
	for (new v = 1; v < MAX_SLOTS && !seen; v++)
	{
		if (v == skip || !is_user_alive(v) || side_of(v) != side)
		{
			continue;
		}
		pev(v, pev_origin, eye);
		pev(v, pev_view_ofs, view);
		eye[0] += view[0];
		eye[1] += view[1];
		eye[2] += view[2];
		if (get_distance_f(eye, at) > range)
		{
			continue;
		}
		engfunc(EngFunc_TraceLine, eye, at, IGNORE_MONSTERS, v, tr);
		new Float:frac;
		get_tr2(tr, TR_flFraction, frac);
		if (frac >= 1.0)
		{
			seen = true;
		}
	}
	free_tr2(tr);
	return seen;
}

spot_player(e, Float:now)
{
	if (e < 1 || e >= MAX_SLOTS || !is_user_alive(e))
	{
		return;
	}
	new side = side_of(e);
	if ((!St_IsSide(side)) || !shown(e))
	{
		return;
	}
	new Float:range = get_pcvar_float(g_cv_spot_range);
	new Float:at[3], Float:view[3];
	pev(e, pev_origin, at);
	// each side that fights him looks for itself: at his feet, and if not there at his eyes
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		if (side_sees(foe, at, e, range))
		{
			g_seen[e][foe] = now;
		}
	}
	pev(e, pev_view_ofs, view);
	at[2] += view[2];
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		if (g_seen[e][foe] != now && side_sees(foe, at, e, range))
		{
			g_seen[e][foe] = now;
		}
	}
}

// Once a round: the enemy buildings and trucks a side has not seen yet.
spot_objects()
{
	new Float:range = get_pcvar_float(g_cv_spot_range);
	new most = min(st_building_max(), MAX_BUILD);
	for (new b = 1; b <= most; b++)
	{
		new ent, s = building_state(b, ent);
		if (!s || ent <= 0 || !pev_valid(ent))
		{
			continue;
		}
		new bside = St_BuildSide(s), Float:o[3];
		pev(ent, pev_origin, o);
		o[2] += 48.0;
		for (new foe = St_NextFoe(bside, 0); foe; foe = St_NextFoe(bside, foe))
		{
			if (!(g_bknown[b] & (1 << foe)) && side_sees(foe, o, ent, range))
			{
				g_bknown[b] |= 1 << foe;
			}
		}
	}
	// the enemy's vehicles: seen now (they move: the sighting lasts st_spot_hold seconds, as a man's)
	new Float:now = get_gametime();
	new vmost = min(st_vehicle_max(), ST_VEH_MAX);
	for (new h = 1; h <= vmost; h++)
	{
		new ent, vtype, vside, bool:alive, crew, Float:hp, Float:hpmax;
		if (!st_vehicle_info(h, ent, vtype, vside, alive, crew, hp, hpmax) || !alive || (!St_IsSide(vside)) || !pev_valid(ent))
		{
			continue;
		}
		new Float:o[3];
		pev(ent, pev_origin, o);
		o[2] += 48.0;
		for (new foe = St_NextFoe(vside, 0); foe; foe = St_NextFoe(vside, foe))
		{
			if (side_sees(foe, o, ent, range))
			{
				g_vseen[h][foe] = now;
			}
		}
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		new t = st_truck_ent(s);
		if (t <= 0 || !pev_valid(t))
		{
			continue;
		}
		new Float:o[3];
		pev(t, pev_origin, o);
		o[2] += 48.0;
		for (new foe = St_NextFoe(s, 0); foe; foe = St_NextFoe(s, foe))
		{
			if (!(g_truck_known[foe] & (1 << s)) && side_sees(foe, o, t, range))
			{
				g_truck_known[foe] |= 1 << s;
			}
		}
	}
}

/* ---- the Radar Mast and the strict fog (STRATEGY.txt 15.3b) --------------------------------------------- */

// A cloaked Recon is not seen, by eye or by mast.
bool:shown(id)
{
	return !g_have_core || tsm_shown(id) != 0;
}

mast_covers(side, const Float:at[3])
{
	new Float:r = get_pcvar_float(g_cv_mast_radius);
	for (new i = 0; i < g_mast_n[side]; i++)
	{
		if (St_InMast(at[0] - g_mast_at[side][i][0], at[1] - g_mast_at[side][i][1], r))
		{
			return true;
		}
	}
	return false;
}

// The sides' finished masts, and every enemy player and vehicle inside their rings marked as seen now.
mast_sweep(Float:now)
{
	arrayset(g_mast_n, 0, sizeof g_mast_n);
	if (!get_pcvar_num(g_cv_mast))
	{
		return;
	}
	new most = min(st_building_max(), MAX_BUILD);
	for (new b = 1; b <= most; b++)
	{
		new s, ent, kind, bool:alive, bool:ready;
		if (st_building_info(b, s, ent, kind, alive, ready) && kind == ST_BLD_RADAR && alive && ready && St_IsSide(s)
			&& g_mast_n[s] < MAST_MAX && ent > 0 && pev_valid(ent))
		{
			pev(ent, pev_origin, g_mast_at[s][g_mast_n[s]]);
			g_mast_n[s]++;
		}
	}
	new masts = 0;
	for (new s = 1; s <= St_Sides(); s++)
	{
		masts += g_mast_n[s];
	}
	if (!masts)
	{
		return;
	}
	new maxp = get_maxplayers(), Float:at[3];
	for (new p = 1; p <= maxp; p++)
	{
		if (!is_user_alive(p) || !shown(p))
		{
			continue;
		}
		new ps = side_of(p);
		if (!St_IsSide(ps))
		{
			continue;
		}
		pev(p, pev_origin, at);
		for (new foe = St_NextFoe(ps, 0); foe; foe = St_NextFoe(ps, foe))
		{
			if (mast_covers(foe, at))
			{
				g_seen[p][foe] = now;
			}
		}
	}
	new vmost = min(st_vehicle_max(), ST_VEH_MAX);
	for (new h = 1; h <= vmost; h++)
	{
		new ent, vtype, vside, bool:alive, crew, Float:hp, Float:hpmax;
		if (st_vehicle_info(h, ent, vtype, vside, alive, crew, hp, hpmax) && alive && (St_IsSide(vside)) && pev_valid(ent))
		{
			pev(ent, pev_origin, at);
			for (new foe = St_NextFoe(vside, 0); foe; foe = St_NextFoe(vside, foe))
			{
				if (mast_covers(foe, at))
				{
					g_vseen[h][foe] = now;
				}
			}
		}
	}
	new mutants = get_pcvar_num(g_cv_mast_mutants), soldiers = get_pcvar_num(g_cv_mast_soldiers);
	for (new i = 0; i < g_nhos; i++)
	{
		new e = g_hos[i];
		if (!St_MastTakes(g_hcode[e], mutants, soldiers))
		{
			continue;
		}
		pev(e, pev_origin, at);
		for (new s = 1; s <= St_Sides(); s++)
		{
			if (St_Hostile(g_hcode[e], s) && mast_covers(s, at))
			{
				g_hseen[e][s - 1] = now;
			}
		}
	}
}

/* ---- AI soldiers and mutants ------------------------------------------------------------------------------ */

// The living ones: msscript's soldiers (noise1 ms_guard: team a side, or 99 a zone's of no side) and every other monster that fights
// players (noise3 ms_hostile, msscript's mark for RCBot). Two walks of the entities by name, once a sweep.
list_hostiles()
{
	for (new i = 0; i < g_nhos; i++)
	{
		g_hcode[g_hos[i]] = 0;
	}
	g_nhos = 0;
	new e = get_maxplayers();
	while ((e = engfunc(EngFunc_FindEntityByString, e, "noise1", "ms_guard")) > 0)
	{
		new team = pev(e, pev_team);
		if (St_IsSide(team) || team == 99)
		{
			add_hostile(e, team == 99 ? ST_HOS_NEUTRAL : team);
		}
	}
	e = get_maxplayers();
	while ((e = engfunc(EngFunc_FindEntityByString, e, "noise3", "ms_hostile")) > 0)
	{
		new mark[16];
		pev(e, pev_noise1, mark, charsmax(mark));
		if (!equal(mark, "ms_guard"))
		{
			add_hostile(e, ST_HOS_MUTANT);
		}
	}
}

add_hostile(e, code)
{
	new Float:hp;
	if (e >= ENT_MAX || g_nhos >= HOSTILE_MAX || g_hcode[e] || !pev_valid(e))
	{
		return;
	}
	pev(e, pev_health, hp);
	if (hp <= 0.0 || pev(e, pev_deadflag) != DEAD_NO || (pev(e, pev_effects) & EF_NODRAW))
	{
		return;
	}
	g_hcode[e] = code;
	g_hos[g_nhos++] = e;
}

// By eye, as an enemy player is: a few of them a turn, a whole round in st_spot_rate seconds or more.
spot_hostiles(Float:now, Float:rate)
{
	new per = St_SpotShare(g_nhos, rate, SPOT_HOSTILES);
	new Float:range = get_pcvar_float(g_cv_spot_range);
	new Float:at[3];
	for (new k = 0; k < per; k++)
	{
		if (g_hnext >= g_nhos)
		{
			g_hnext = 0;
		}
		new e = g_hos[g_hnext++];
		if (!pev_valid(e) || !g_hcode[e])
		{
			continue;
		}
		pev(e, pev_origin, at);
		at[2] += 24.0;
		for (new s = 1; s <= St_Sides(); s++)
		{
			// seen a moment ago (by a mast, say): no trace is spent on it
			if (St_Hostile(g_hcode[e], s) && !(g_hseen[e][s - 1] > 0.0 && now - g_hseen[e][s - 1] < rate) && side_sees(s, at, e, range))
			{
				g_hseen[e][s - 1] = now;
			}
		}
	}
}

// Who is in the command view, and which entities are whose vehicles: the pack filter only reads these.
public task_fog()
{
	g_viewers = 0;
	if (!mode_on() || !get_pcvar_num(g_cv_fog))
	{
		return;
	}
	new maxp = get_maxplayers();
	for (new p = 1; p <= maxp; p++)
	{
		g_fside[p] = is_user_connected(p) ? side_of(p) : 0;
		g_viewing[p] = is_user_connected(p) && !is_user_bot(p) && st_in_command_view(p);
		if (g_viewing[p])
		{
			g_viewers++;
		}
	}
	if (!g_viewers)
	{
		return;
	}
	arrayset(g_veh_side, 0, sizeof g_veh_side);
	new vmost = min(st_vehicle_max(), ST_VEH_MAX);
	for (new h = 1; h <= vmost; h++)
	{
		new ent, vtype, vside, bool:alive, crew, Float:hp, Float:hpmax;
		if (st_vehicle_info(h, ent, vtype, vside, alive, crew, hp, hpmax) && alive && ent > 0 && ent < sizeof g_veh_side)
		{
			g_veh_side[ent] = vside;
			g_veh_of[ent] = h;
		}
	}
}

/// The command view's camera sends him nothing of the enemy his side has not spotted: players, what they hold, vehicles.
public fw_fog_pack(es, e, ent, host, hostflags, player, pSet)
{
	if (!g_viewers || host < 1 || host >= MAX_SLOTS || !g_viewing[host] || ent == host)
	{
		return FMRES_IGNORED;
	}
	new side = g_fside[host];
	if (!St_IsSide(side))
	{
		return FMRES_IGNORED;
	}
	new who = ent;
	if (!player && pev_valid(ent) && pev(ent, pev_movetype) == MOVETYPE_FOLLOW)
	{
		who = pev(ent, pev_aiment);
	}
	new bool:hide = false;
	if (who >= 1 && who <= get_maxplayers())
	{
		hide = who != host && St_IsFoe(side, g_fside[who]) && !(g_seen[who][side] >= 0.0 && get_gametime() - g_seen[who][side] <= get_pcvar_float(g_cv_spot_hold));
	}
	else if (who > 0 && who < sizeof g_veh_side && St_IsFoe(side, g_veh_side[who]))
	{
		new h = g_veh_of[who];
		hide = !(g_vseen[h][side] > 0.0 && get_gametime() - g_vseen[h][side] <= get_pcvar_float(g_cv_spot_hold));
	}
	else if (who > 0 && who < ENT_MAX && St_Hostile(g_hcode[who], side))
	{
		hide = !(g_hseen[who][side - 1] > 0.0 && get_gametime() - g_hseen[who][side - 1] <= get_pcvar_float(g_cv_spot_hold));
	}
	if (!hide)
	{
		return FMRES_IGNORED;
	}
	forward_return(FMV_CELL, 0);
	return FMRES_SUPERCEDE;
}

/* ---- what a side knows, for the plugins that decide for it (the AI commander, 3.8): exactly what its radar shows ---- */

public nat_side_sees(plugin, params)
{
	new side = get_param(1), p = get_param(2);
	if ((St_IsSide(side)) && p > get_maxplayers() && p < ENT_MAX && pev_valid(p))
	{
		// an AI soldier (or a mutant), as the radar and the command view show it
		return (g_hcode[p] == side || (St_Hostile(g_hcode[p], side) && g_hseen[p][side - 1] > 0.0 && get_gametime() - g_hseen[p][side - 1] <= get_pcvar_float(g_cv_spot_hold))) ? 1 : 0;
	}
	if ((!St_IsSide(side)) || p < 1 || p >= MAX_SLOTS || !is_user_alive(p))
	{
		return 0;
	}
	new ps = side_of(p);
	if (ps == side)
	{
		return 1;
	}
	return (St_IsFoe(side, ps) && g_seen[p][side] >= 0.0 && get_gametime() - g_seen[p][side] <= get_pcvar_float(g_cv_spot_hold)) ? 1 : 0;
}

public nat_side_sees_vehicle(plugin, params)
{
	new side = get_param(1), h = get_param(2);
	if ((!St_IsSide(side)) || h < 1 || h > ST_VEH_MAX)
	{
		return 0;
	}
	new ent, vtype, vside, bool:alive, crew, Float:hp, Float:hpmax;
	if (!st_vehicle_info(h, ent, vtype, vside, alive, crew, hp, hpmax) || !alive)
	{
		return 0;
	}
	return (vside == side || (g_vseen[h][side] > 0.0 && get_gametime() - g_vseen[h][side] <= get_pcvar_float(g_cv_spot_hold))) ? 1 : 0;
}

public nat_side_knows_building(plugin, params)
{
	new side = get_param(1), b = get_param(2);
	if ((!St_IsSide(side)) || b < 1 || b > MAX_BUILD)
	{
		return 0;
	}
	new ent, bst = building_state(b, ent);
	if (!bst)
	{
		return 0;
	}
	return (St_BuildSide(bst) == side || (g_bknown[b] & (1 << side))) ? 1 : 0;
}

public nat_side_knows_truck(plugin, params)
{
	new side = get_param(1), foe = params >= 2 ? get_param(2) : 0;
	return (St_IsSide(side) && (g_truck_known[side] & (foe ? (St_IsFoe(side, foe) ? 1 << foe : 0) : -1)) != 0) ? 1 : 0;
}
