/*
 * st_menu.sma -- STRATEGY's menus (docs\STRATEGY.txt 15.8): the Strategy window on the menu key and the E context menus on Strategy's
 * things, on the mode's core (ts_strategy, include\st_api.inc) and include\st_menu.inc.
 *
 * THE WINDOW. On a map Strategy claimed, the menu key (the client command arp_menu, M; also st_menu and .menu) opens the Strategy window:
 * tabs Loadout, Spawn and Team for everyone, and for the commander Build, Vehicles, Research, Units and Raze; a strip of live chips (the
 * credits, the zones, the commander, the clock); the rows of the tab on show with a value, a progress bar and a help line each. It is the
 * user message H9StTab (reTS cl_dll\h9_sttab_model.h has the bytes), drawn by an H9 game that said "sttab_hello 1"; the game answers
 * "sttab pick|tab|close <serial> ..". Every other game gets one H9 VGUI menu of the same tabs, each opening the plugin's own menu. Off a
 * Strategy map arp_menu passes on untouched: Apollo RP's menu is exactly what it was.
 *
 * THE CONTEXT MENU. The use key on a Strategy thing opens the ARP context menu's window (the user message H9Ctx, a game at _h9vgui 10):
 *   a teammate, an AI unit                                     a tap of E, or a hold of it (st_menu_hold); the crosshair need only
 *                                                              pass within 20 units of the body
 *   a finished building, a node                                a tap of E
 *   a frame, or one of the side's damaged buildings            a tap of E (holding E builds and repairs, as before)
 *   the side's finished MG tower                               a tap of E is the game's (it takes the gun); holding E opens it, or
 *                                                              repairs a damaged one
 *   a vehicle, the command truck                               holding E for st_menu_hold seconds (a tap boards it, or opens the
 *                                                              commander's view at the truck, as before: the press is held back
 *                                                              until it is known to be a tap, then given to the game); a press
 *                                                              the game would board with, the crosshair off it, counts as on it
 *   open ground inside a zone                                  holding E
 * Its rows come from the plugins that know the thing (include\st_menu.inc); this plugin adds the seats of a vehicle, the heal of a
 * teammate (the Medic's medpack: st_medpack_can_heal and st_medpack_heal, st_medic.amxx, when it is loaded), the commander's orders to
 * an AI unit and his marks on a zone. A costly or destructive row asks again ("again to confirm") before it is done.
 *
 * THE MAP'S CLICKS (15.6). A click on the MAP tab's map (or the commander's minimap in his view) is a point of the world: the game finds it
 * through the overview's transform and sends it. The commander's game opens a small mark menu there and sends "st_map_mark <kind> <x> <y>
 * [z]" (1 attack, 2 move, 3 defend, 5 rally: st_mark_set, as the view's marks; 9 the Orbital Lance: st_lance_fire); anyone else's sends
 * "st_map_ping <x> <y> [z]": a ping the side sees for a few seconds (the message H9StPing to a game with the map's clicks, sttab_hello 2;
 * a chat line naming the nearest zone to the others), at most one a second and st_map_pings in ten seconds. Every point is checked here:
 * on the map, the floor under it found again, the commander's chair, the match.
 *
 * THE WRIST. While a window or context menu is up the player's left wrist comes up with its light (the game library's contextual
 * animations, docs\CONTEXT_ANIMATIONS.txt): this plugin turns them on for a Strategy map (h9_anim on 1, st_menu_wrist 1); the game
 * itself asks for the wrist while its window is open.
 *
 * Every choice is checked again here and by the plugin that owns it: the row must still be on offer and enabled for the serial the
 * game sent. Commands are held to st_menu_rate a second. Nothing runs and nothing is sent unless st_active().
 *
 * Written to the same rules as ts_strategy.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <tsm_api>
#include <st_api>
#include <st_seats>
#include <st_sphere>   // the walk over the entities near a point: never a loop on the engine's own search
#include <st_side>
#include <st_field>
#include <st_menu>
#include <st_lance>     // the map's mark menu fires the Orbital Lance (st_lance.amxx; unbound where it is not loaded)
#include <h9_vgui>
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)

#define PLUGIN  "ST Menu"
#define VERSION "0.1"
#define AUTHOR  "tsm"

// Printed by amx_st_menu, so there is never any doubt which build is loaded.
#define SM_BUILD "0.1-onewindow"

#if !defined st_medpack_heal
/** st_medic.amxx (the Medic's medpack): starts a heal of target by medic; 1 when it started. Unbound where st_medic is not loaded. */
native st_medpack_heal(medic, target);
#endif
#if !defined st_medpack_can_heal
/** st_medic.amxx: whether medic may heal target with his medpack now. */
native st_medpack_can_heal(medic, target);
#endif
#if !defined st_medpack_charges
/** st_medic.amxx: a medic's charges left, and in max the most he carries. */
native st_medpack_charges(id, &max = 0);
#endif

#define SM_SLOTS        129     // player slots (H9 runs 128-player servers)
#define SM_ROWS         12      // rows of a page or a context menu, Back or Close included
#define SM_ZONE_MORE    100     // + n: the Map tab's further pages of zones (pages 1 up are one zone's marks)
#define SM_LABEL        28
#define SM_NOTE         34
#define SM_VERB         16
#define SM_TIP          96
#define SM_ACTION       32
#define SM_CHIPS        6
#define SM_CHIP         16
#define SM_MSG          188     // bytes of one user message
#define SM_TICK         0.5     // seconds between refreshes of what is open
#define SM_TASK         72901
#define SM_AIM_TASK     72902
#define SM_AIM_TICK     0.25    // the plate of who the crosshair is on
#define SM_AIM_REACH    2000.0
#define SM_CONFIRM      3.0     // a context menu's confirm row waits this long for the second choice
#define SM_SEL_MAX      32
#define SM_PING_GAP     1.0     // seconds between two pings of one player
#define SM_LANCE_KIND   9       // st_map_mark's kind for the Orbital Lance
#define SM_CONTENTS_EMPTY -1

// the window's flags (H9StTab OPEN) and ops
#define W_SAME          1
#define W_COMMANDER     2
#define W_TOPDOWN       4
#define OP_OPEN         1
#define OP_TABS         2
#define OP_CHIPS        3
#define OP_ROWS         4
#define OP_TIP          5
#define OP_NOTE         6
#define OP_CLOSE        7
#define OP_VERBS        8
#define OP_ZNAMES       15      // H9StNote: the zones' names
#define NAMES_ROOM      180     // bytes of them in one message
#define T_ON            1
#define T_ALERT         2
#define T_CMDR          4
#define T_MAP           8       // the game draws the map in the window's body (15.6)

// the context menu (H9Ctx, the ARP context menu's own message: docs\ARP_INVENTORY.txt 10)
#define CTX_PROTOCOL    10
#define CTX_OPEN        1
#define CTX_ROWS        2
#define CTX_CLOSE       3
#define CTX_NOTE        4
#define CTXC_SERVER     0
#define CTXC_TARGET     1
#define CTXC_FAR        2
#define CTXC_DONE       3
#define CTXC_DIED       4

// what a player has open
#define MODE_NONE       0
#define MODE_TAB        1
#define MODE_CTX        2

#define SM_IN_USE       32
#define SM_AIM_SLACK    20.0    // a teammate's or a unit's body counts as aimed at when the line of sight passes this close to it
#define SM_USE_RADIUS   64.0    // the game's own reach for the use key (reTS dlls\player.cpp, PlayerUse: PLAYER_SEARCH_RADIUS)
#define SM_USE_DOT      0.7     // and its cone (VIEW_FIELD_NARROW)

// a vehicle's seats (reTS dlls\h9_vehicle_calc.h: the tank 3, the APC 8, the truck 4) and their names
// by ST_VEH_* (sized by their initialisers: a type past the end reads as 0 seats and "Vehicle", so a new type never breaks the compile)
new const g_seats[] = { 0, 3, 8, 4, 3, 2, 6, 1, 6, 2, 2 };
new const g_type_name[][] = { "Vehicle", "Tank", "APC", "Command truck", "Buggy", "Artillery", "Helicopter", "Mech walker", "Gunship", "Supply truck", "VTOL gunship" };
new const g_tab_name[ST_TABS][] = { "Loadout", "Spawn", "Team", "Build", "Vehicles", "Research", "Units", "Raze", "Map" };
// the order the window shows them in: the map, the player's three, the commander's five
new const g_tab_order[ST_TABS] = { ST_TAB_MAP, ST_TAB_LOADOUT, ST_TAB_SPAWN, ST_TAB_TEAM, ST_TAB_BUILD, ST_TAB_VEHICLES, ST_TAB_RESEARCH, ST_TAB_UNITS, ST_TAB_RAZE };
new g_side_name[ST_SIDES + 1][32];                 // the sides' names, as the match mode names them (st_side.inc), read again every few seconds

new g_cv_on, g_cv_ctx, g_cv_wrist, g_cv_range, g_cv_hold, g_cv_tap, g_cv_rate;
new g_msg_tab, g_msg_ctx;
new g_msg_ping;                  // H9StPing (the map's pings); 0 off a Strategy map
new g_cv_pings;
new g_fw_build = -1, g_fw_ctx = -1, g_fw_status = -1;
new g_self;                      // this plugin's id: the rows it adds itself
new bool:g_have_near = true;     // st_units' st_near_order / st_near_count (NEARBY AI)
new bool:g_have_busy = true;     // st_seats' st_seat_busy (the names of the bots that come to a vehicle)
new bool:g_near_told[SM_SLOTS];  // the "call nearby AI" notice was shown on this map
new g_maxplayers;
new bool:g_have_core = true;
new bool:g_have_units = true;
new bool:g_have_veh = true;
new bool:g_have_supply = true;
new bool:g_have_medpack = true;  // st_medic's natives are bound
new bool:g_claimed;              // the wrist was turned on for this map

// per player
new g_proto[SM_SLOTS];           // what his game said in sttab_hello (0: no window)
new bool:g_ctx_ok[SM_SLOTS];     // his game draws the context menu (_h9vgui 10 and up), read at each tick, not at each command
new g_mode[SM_SLOTS];
new g_cv_look, g_cv_look_foe, g_msg_plate;
new g_look_ent[SM_SLOTS], g_look_sum[SM_SLOTS], g_look_gen[SM_SLOTS], Float:g_look_sent[SM_SLOTS], Float:g_look_seen[SM_SLOTS];   // the plate each has up
new const g_look_class[][] = { "", "Assault", "Combat Engineer", "Marksman", "Heavy", "Breacher", "Medic", "Officer", "Recon" };   // as st_loadout names them
new g_serial[SM_SLOTS];          // 1 to 255 while something is open
new g_tab[SM_SLOTS];             // the tab on show
new g_last_tab[SM_SLOTS];        // the tab he had last (st_menu_open with -1)
new g_page[SM_SLOTS];
new g_n[SM_SLOTS];
new g_rflags[SM_SLOTS][SM_ROWS];
new g_rplugin[SM_SLOTS][SM_ROWS];
new g_raction[SM_SLOTS][SM_ROWS][SM_ACTION];
new g_sig_rows[SM_SLOTS];        // what was sent last: the rows' words and states
new g_sig_keys[SM_SLOTS];        // the rows' actions (a change is a new serial: a stale click is refused)
new g_sig_chips[SM_SLOTS];
new g_sig_tabs[SM_SLOTS];
new g_ctx_ent[SM_SLOTS];         // a context menu's target (0 for a node or a zone)
new g_ctx_kind[SM_SLOTS];
new g_ctx_place[SM_SLOTS];       // its node or zone handle
new g_armed[SM_SLOTS];           // a context menu's confirm row chosen once, -1 none
new Float:g_armed_until[SM_SLOTS];
new Float:g_cmd_at[SM_SLOTS];
new g_cmd_n[SM_SLOTS];
new g_fallback_tab[SM_SLOTS][10];
new Float:g_ping_at[SM_SLOTS];   // his last ping
new Float:g_ping_win[SM_SLOTS];  // the start of his ten seconds
new g_ping_n[SM_SLOTS];          // pings in them

// the use key
new g_old_buttons[SM_SLOTS];
new Float:g_press_at[SM_SLOTS];
new g_press_ent[SM_SLOTS];
new g_press_kind[SM_SLOTS];
new g_press_place[SM_SLOTS];
new bool:g_withheld[SM_SLOTS];   // the press is held back from the game (a vehicle, the truck, open ground)
new bool:g_press_done[SM_SLOTS]; // the hold opened the menu: the rest of the press goes nowhere

// what is being built: the rows, the chips, the alerts, a context menu's heading
new bool:g_building;
new g_bn;
new g_bflags[SM_ROWS];
new g_bplugin[SM_ROWS];
new g_bprog[SM_ROWS];
new g_blabel[SM_ROWS][SM_LABEL];
new g_bnote[SM_ROWS][SM_NOTE];
new g_btip[SM_ROWS][SM_TIP];
new g_bverb[SM_ROWS][SM_VERB];   // what the row's button says it does (st_menu_verb)
new g_baction[SM_ROWS][SM_ACTION];
new bool:g_status;
new g_cn;
new g_ctone[SM_CHIPS];
new g_clabel[SM_CHIPS][SM_CHIP];
new g_cvalue[SM_CHIPS][SM_CHIP];
new g_alerts;
new g_title[40];
new g_sub[40];
new g_do_id;                     // the player whose choice is being carried out (st_menu_page)
new g_next_page;

/* ---- start ------------------------------------------------------------------------------------------------------------------ */

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_menu");
	register_native("st_menu_open", "nat_open");
	register_native("st_menu_has", "nat_has");
	register_native("st_menu_row", "nat_row");
	register_native("st_menu_verb", "nat_verb");
	register_native("st_menu_title", "nat_title");
	register_native("st_menu_chip", "nat_chip");
	register_native("st_menu_alert", "nat_alert");
	register_native("st_menu_page", "nat_page");
	register_native("st_menu_note", "nat_note");
	register_native("st_menu_close", "nat_close");
	register_native("st_menu_ctx_place", "nat_ctx_place");
}

public native_filter(const name[], index, trap)
{
	if (equal(name, "st_lance_", 9))
	{
		return PLUGIN_HANDLED;    // st_lance is not loaded: the mark menu's LANCE is refused (every call is behind st_lance_live)
	}
	if (equal(name, "st_medpack_", 11))
	{
		g_have_medpack = false;   // st_medic is not loaded: no Heal row
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_near_", 8))
	{
		g_have_near = false;      // st_units has no NEARBY AI orders: the menu says so
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_seat_busy"))
	{
		g_have_busy = false;      // st_seats is not loaded: no names of who comes
		return PLUGIN_HANDLED;
	}
	if (!trap || equal(name, "st_seat_", 8))
	{
		return PLUGIN_HANDLED;    // (st_seats not loaded: no seat of a bot's is offered)
	}
	if (equal(name, "st_unit", 7) || equal(name, "st_group_", 9) || equal(name, "st_sel", 6))
	{
		g_have_units = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_supply_", 10))
	{
		g_have_supply = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_vehicle_", 11))
	{
		g_have_veh = false;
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
	h9vgui_precache();
	// variable length; the same names as reTS's client hooks. H9Ctx is Apollo RP's context menu message too (ARP_H9Ctx registers it on its
	// maps): the engine hands back the number it has, whichever registers first.
	g_msg_tab = engfunc(EngFunc_RegUserMsg, "H9StTab", -1);
	g_msg_plate = engfunc(EngFunc_RegUserMsg, "H9ArpHud", -1);   // Roleplay's panels: the plate of who the crosshair is on
	g_msg_ctx = engfunc(EngFunc_RegUserMsg, "H9Ctx", -1);
	new map[32];
	get_mapname(map, charsmax(map));
	if (equali(map, "h9_st_", 6))
	{
		g_msg_ping = engfunc(EngFunc_RegUserMsg, "H9StPing", -1);
	}
}

/// The sides' names: tsm_team1_name_h9 / tsm_team2_name_h9 (a mapconfig may change them), else tsm_team1_name / tsm_team2_name.
public names_read()
{
	for (new s = 1; s <= St_Sides(); s++)
	{
		st_side_name(s, g_side_name[s], charsmax(g_side_name[]));
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	h9vgui_init("stmenu");
	g_maxplayers = get_maxplayers();
	g_self = get_plugin(-1);
	// NEARBY AI: the client sends st_nearby for F4 while neither has a bind of the player's (h9_fullmap and N are the map's)
	register_clcmd("st_nearby", "cmd_nearby", 0, "- STRATEGY: call the AI near you (get in, follow, hold, attack, build)");
	register_clcmd("say .ai", "cmd_nearby");
	register_clcmd("say_team .ai", "cmd_nearby");
	set_task(1.0, "task_near_tell", 83409, _, _, "b");
	names_read();
	set_task(5.0, "names_read", 83401, _, _, "b");

	g_cv_on = register_cvar("st_menu", "1");              // the Strategy window and the context menus (0: the chat commands and their menus only)
	g_cv_ctx = register_cvar("st_menu_ctx", "1");         // the use key's context menus on Strategy's things
	g_cv_wrist = register_cvar("st_menu_wrist", "1");     // the wrist comes up with the window (the game library's h9_anim, on for the map)
	g_cv_range = register_cvar("st_menu_range", "160");   // how far a context menu's thing may be from the eye
	g_cv_hold = register_cvar("st_menu_hold", "0.4");     // seconds of E held on a vehicle, the truck or open ground for its menu
	g_cv_tap = register_cvar("st_menu_tap", "0.3");       // a press of E shorter than this is a tap
	g_cv_rate = register_cvar("st_menu_rate", "12");      // commands a second a player's game may send the menus
	g_cv_look = register_cvar("st_look", "1");            // the plate about whoever the crosshair is on
	g_cv_look_foe = register_cvar("st_look_enemy_range", "1200");   // units from which an enemy's comes up (0: never)
	g_cv_pings = register_cvar("st_map_pings", "4");      // pings a player may make on the map in ten seconds (0: none)

	register_clcmd("arp_menu", "cmd_menu");
	register_clcmd("st_menu", "cmd_menu", 0, "- STRATEGY: the Strategy window (the menu key)");
	register_clcmd("say .menu", "cmd_menu");
	register_clcmd("say_team .menu", "cmd_menu");
	register_clcmd("sttab", "cmd_sttab");
	register_clcmd("sttab_hello", "cmd_hello");
	register_clcmd("h9ctx", "cmd_h9ctx");
	register_clcmd("st_map_mark", "cmd_map_mark");
	register_clcmd("st_map_ping", "cmd_map_ping");
	register_menucmd(register_menuid("ST Menu"), 1023, "menu_fallback");
	register_concmd("amx_st_menu", "cmd_status", ADMIN_KICK, "- STRATEGY: who has the Strategy window or a context menu open");

	register_forward(FM_CmdStart, "fw_cmdstart");
	register_event("DeathMsg", "ev_death", "a");

	g_fw_build = CreateMultiForward("st_menu_build", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_ctx = CreateMultiForward("st_menu_ctx", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_status = CreateMultiForward("st_menu_status", ET_IGNORE, FP_CELL);

	set_task(SM_TICK, "task_tick", SM_TASK, _, _, "b");
	set_task(SM_AIM_TICK, "task_aim", SM_AIM_TASK, _, _, "b");
}

bool:active()
{
	return g_have_core && st_active() && get_pcvar_num(g_cv_on) != 0;
}

bool:human(id)
{
	return id >= 1 && id <= g_maxplayers && id < SM_SLOTS && is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id);
}

public client_putinserver(id)
{
	if (id > 0 && id < SM_SLOTS)
	{
		g_near_told[id] = false;
	}
	if (id >= 1 && id < SM_SLOTS)
	{
		g_proto[id] = 0;
		g_look_ent[id] = 0;
		forget(id);
		g_last_tab[id] = ST_TAB_MAP;
		g_ping_at[id] = g_ping_win[id] = 0.0;
		g_ping_n[id] = 0;
	}
}

/// st_vehicles: he has taken a seat. The vehicle's menu he opened from beside it is done with: it stood over his view for a minute.
public st_vehicle_crew(ent, id, seat, bool:in)
{
	#pragma unused seat
	if (in && id >= 1 && id < SM_SLOTS && g_mode[id] == MODE_CTX && g_ctx_ent[id] == ent)
	{
		ctx_close(id, CTXC_DONE);
	}
}

public client_disconnected(id)
{
	if (id >= 1 && id < SM_SLOTS)
	{
		g_proto[id] = 0;
		forget(id);
	}
	// a context menu about him is over
	for (new i = 1; i < SM_SLOTS; i++)
	{
		if (g_mode[i] == MODE_CTX && g_ctx_ent[i] == id)
		{
			ctx_close(i, CTXC_TARGET);
		}
	}
}

forget(id)
{
	g_mode[id] = MODE_NONE;
	g_n[id] = 0;
	g_page[id] = 0;
	g_armed[id] = -1;
	g_withheld[id] = false;
	g_press_done[id] = false;
	g_press_at[id] = 0.0;
	g_old_buttons[id] = 0;
	g_sig_rows[id] = g_sig_keys[id] = g_sig_chips[id] = g_sig_tabs[id] = 0;
}

/// The game says it draws the window: "sttab_hello <protocol>".
public cmd_hello(id)
{
	if (!human(id))
	{
		return PLUGIN_HANDLED;
	}
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	g_proto[id] = clamp(str_to_num(arg), 0, 99);
	send_zone_names(id);
	return PLUGIN_HANDLED;
}

/*
 * The zones' names for the full map and the Map tab (reTS\cl_dll\h9_fullmap_v2.h): H9StNote op 15, a count, then each zone's letter and its
 * name as a string; as many messages as they need, each under NAMES_ROOM bytes.
 */
send_zone_names(id)
{
	static msg;
	if (!msg)
	{
		msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
	}
	new v[8];
	h9_uinfo_get(id, "_h9stn", v, charsmax(v));
	if (msg <= 0 || !active() || str_to_num(v) < 2)
	{
		return;
	}
	new letters[64], names[64][24], n, room, total = st_zone_count();
	new Float:origin[3], Float:radius, Float:height, base, start;
	for (new z = 1; z <= total + 1; z++)
	{
		new letter, size;
		if (z <= total && n < sizeof(letters))
		{
			letter = st_zone_info(z, names[n], charsmax(names[]), origin, radius, height, base, start);
			size = letter ? strlen(names[n]) + 2 : 0;
		}
		if (n && (z > total || room + size > NAMES_ROOM || n >= sizeof(letters)))
		{
			engfunc(EngFunc_MessageBegin, MSG_ONE, msg, Float:{ 0.0, 0.0, 0.0 }, id);
			write_byte(OP_ZNAMES);
			write_byte(n);
			for (new i = 0; i < n; i++)
			{
				write_byte(letters[i]);
				write_string(names[i]);
			}
			message_end();
			if (letter)
			{
				copy(names[0], charsmax(names[]), names[n]);
			}
			n = room = 0;
		}
		if (letter)
		{
			letters[n++] = letter;
			room += size;
		}
	}
}

/*
 * THE ONE DECISION: this player's game draws the Strategy window. Every plugin asks it (st_menu_has, st_menu_open) before any menu,
 * and shows its old menu only when the answer is no. An H9 game says so in its userinfo from the connect on (_h9sttab, the window's
 * protocol, 0 when cl_h9_sttab is off); an older one only by its hello (sttab_hello), which comes once Strategy's own HELLO has reached
 * it: a menu shown before that went out as the old menu, and the window came as well later, the same menu twice (the owner's playtest).
 */
window_proto(id)
{
	new v[8];
	h9_uinfo_get(id, "_h9sttab", v, charsmax(v));
	return v[0] ? str_to_num(v) : g_proto[id];
}

bool:has_window(id)
{
	return human(id) && g_msg_tab > 0 && window_proto(id) >= 1;
}

bool:has_ctx(id)
{
	if (!human(id) || g_msg_ctx <= 0)
	{
		return false;
	}
	new v[8];
	get_user_info(id, "_h9vgui", v, charsmax(v));
	return str_to_num(v) >= CTX_PROTOCOL;
}

bool:rate_ok(id)
{
	new Float:now = get_gametime();
	if (now - g_cmd_at[id] >= 1.0 || now < g_cmd_at[id])
	{
		g_cmd_at[id] = now;
		g_cmd_n[id] = 0;
	}
	return ++g_cmd_n[id] <= max(get_pcvar_num(g_cv_rate), 2);
}

/* ---- the tick: the wrist for the map, every open window and menu refreshed ---------------------------------------------------- */

public task_tick()
{
	if (!active())
	{
		for (new id = 1; id < SM_SLOTS; id++)
		{
			if (g_mode[id] == MODE_TAB && is_user_connected(id))
			{
				tab_close(id, true);
			}
			else if (g_mode[id] == MODE_CTX && is_user_connected(id))
			{
				ctx_close(id, CTXC_SERVER);
			}
		}
		return;
	}
	if (!g_claimed && get_pcvar_num(g_cv_wrist) && get_cvar_pointer("h9_ctxanim"))
	{
		g_claimed = true;
		server_cmd("h9_anim on 1");   // a map starts with them off (dlls\h9_ctxanim.cpp); Apollo RP's ARP_H9Anim stands down here
	}
	for (new id = 1; id < SM_SLOTS; id++)
	{
		if (!is_user_connected(id))
		{
			g_ctx_ok[id] = false;
			continue;
		}
		g_ctx_ok[id] = has_ctx(id);
		if (g_mode[id] == MODE_TAB)
		{
			tab_send(id, false);
		}
		else if (g_mode[id] == MODE_CTX)
		{
			ctx_refresh(id);
		}
	}
}

public ev_death()
{
	new victim = read_data(2);
	if (victim >= 1 && victim < SM_SLOTS)
	{
		// the window stays for the dead (his kit and spawn); a context menu goes
		if (g_mode[victim] == MODE_CTX)
		{
			ctx_close(victim, CTXC_DIED);
		}
		g_withheld[victim] = false;
	}
	// a context menu about him is over
	for (new i = 1; i < SM_SLOTS; i++)
	{
		if (g_mode[i] == MODE_CTX && g_ctx_ent[i] == victim)
		{
			ctx_close(i, CTXC_TARGET);
		}
	}
}

/* ---- the window ------------------------------------------------------------------------------------------------------------- */

public cmd_menu(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;   // not a Strategy map: arp_menu is Apollo RP's, as it always was
	}
	if (!human(id))
	{
		return PLUGIN_HANDLED;
	}
	if (g_mode[id] == MODE_TAB)
	{
		tab_close(id, true);      // the key that opened it closes it (a game without the window's own key rule)
		return PLUGIN_HANDLED;
	}
	if (!open_window(id, -1, 0))
	{
		fallback_menu(id);
	}
	return PLUGIN_HANDLED;
}

#define SEES_PLAYER    0
#define SEES_BUILD     1   // an Engineer: the Build tab too, with the defences (st_build)
#define SEES_ALL       2   // the commander

/// What a player sees of the window.
tab_sees(id)
{
	if (st_is_commander(id))
	{
		return SEES_ALL;
	}
	new c = tsm_class_of_perk(TSM_PERK_ENGINEER);
	return (c > 0 && tsm_class_of(id) == c) ? SEES_BUILD : SEES_PLAYER;
}

/// The tabs a player sees: the map and the three of every player, an Engineer's Build, and the commander's five.
tab_count(sees)
{
	return sees == SEES_ALL ? ST_TABS : ST_TAB_CMDR + 1 + sees;
}

/// A tab's place in the window's strip, -1 when he does not see it.
tab_index(tab, sees)
{
	for (new i = 0; i < tab_count(sees); i++)
	{
		if (g_tab_order[i] == tab)
		{
			return i;
		}
	}
	return -1;
}

bool:tab_cmdr(tab)
{
	return tab >= ST_TAB_CMDR && tab < ST_TAB_MAP;
}

/// Whether a player who sees this much has the tab.
bool:tab_shown(tab, sees)
{
	return !tab_cmdr(tab) || sees == SEES_ALL || (tab == ST_TAB_BUILD && sees == SEES_BUILD);
}

/// Opens the window for a player on a tab (-1: his last) and page. 0 when his game has no window, he is on no side, or this is no Strategy map.
open_window(id, tab, page)
{
	if (!active() || !has_window(id))
	{
		return 0;
	}
	new side = st_side(id);
	if (!St_IsSide(side))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No side", "", "Join a side first.");
		return 1;
	}
	new sees = tab_sees(id);
	if (tab < 0)
	{
		tab = g_last_tab[id];
	}
	if (tab < 0 || tab >= ST_TABS || !tab_shown(tab, sees))
	{
		tab = ST_TAB_MAP;
	}
	if (g_mode[id] == MODE_CTX)
	{
		ctx_close(id, CTXC_SERVER);
	}
	new bool:fresh = g_mode[id] != MODE_TAB;
	g_mode[id] = MODE_TAB;
	g_tab[id] = tab;
	g_last_tab[id] = tab;
	g_page[id] = page;
	if (fresh)
	{
		g_serial[id] = next_serial(g_serial[id]);
		g_sig_rows[id] = g_sig_keys[id] = g_sig_chips[id] = g_sig_tabs[id] = 0;
	}
	tab_send(id, true);
	return 1;
}

next_serial(s)
{
	s++;
	return (s < 1 || s > 255) ? 1 : s;
}

/// Asks the plugins for the rows of his tab and page, adds Back or Close, and sends what changed. force: everything again.
tab_send(id, bool:force)
{
	if (!active() || !has_window(id))
	{
		tab_close(id, false);
		return;
	}
	new side = st_side(id);
	new sees = tab_sees(id);
	new bool:cmdr = sees == SEES_ALL;
	if ((!St_IsSide(side)) || !tab_shown(g_tab[id], sees))
	{
		// he left his side, or lost the chair while on a commander's tab
		if (!St_IsSide(side))
		{
			tab_close(id, true);
			return;
		}
		g_tab[id] = ST_TAB_TEAM;
		g_page[id] = 0;
		force = true;
	}

	// the rows
	build_begin();
	new ret;
	ExecuteForward(g_fw_build, ret, id, g_tab[id], g_page[id]);
	if (g_bn == 0)
	{
		add_row(g_self, 0, "Nothing here yet", "", "", "", -1);
	}
	add_row(g_self, STM_ON | STM_GAP, g_page[id] > 0 ? "Back" : "Close", "", "", g_page[id] > 0 ? "back" : "close", -1);
	g_building = false;

	// the chips and the tabs' dots
	g_status = true;
	g_cn = 0;
	g_alerts = 0;
	own_chips(side);
	ExecuteForward(g_fw_status, ret, id);
	g_status = false;

	new ntabs = tab_count(sees);
	new flags = cmdr ? W_COMMANDER : 0;
	if (g_have_core && st_in_command_view(id))
	{
		flags |= W_TOPDOWN;
	}
	new sig_keys = sig_actions(g_tab[id] * 7 + g_page[id] * 131 + ntabs);
	new sig_rows = sig_words(flags);
	new sig_chips = sig_chipset();
	new sig_tabs = ntabs * 1000 + g_alerts * 3 + g_tab[id];
	if (sig_keys != g_sig_keys[id])
	{
		g_serial[id] = next_serial(g_serial[id]);   // other rows: a click on the old ones is refused
	}
	new bool:rows = force || sig_keys != g_sig_keys[id] || sig_rows != g_sig_rows[id] || sig_tabs != g_sig_tabs[id];
	keep_rows(id);
	if (rows)
	{
		new same = (!force && sig_keys == g_sig_keys[id]) ? W_SAME : 0;
		new title[40], sub[40], cname[32];
		formatex(title, charsmax(title), "Strategy  //  %s", g_side_name[side]);
		if (cmdr)
		{
			copy(sub, charsmax(sub), "Commander");
		}
		else if (st_commander_name(side, cname, charsmax(cname)))
		{
			formatex(sub, charsmax(sub), "Cmdr %s", cname);
		}
		else
		{
			copy(sub, charsmax(sub), "No commander");
		}
		w_open(id, flags | same, ntabs, tab_index(g_tab[id], sees), g_bn, title, sub);
		w_tabs(id, ntabs, cmdr);
		w_chips(id);
		w_rows(id);
		w_verbs(id);
		w_tips(id);
	}
	else if (sig_chips != g_sig_chips[id])
	{
		w_chips(id);
	}
	g_sig_keys[id] = sig_keys;
	g_sig_rows[id] = sig_rows;
	g_sig_chips[id] = sig_chips;
	g_sig_tabs[id] = sig_tabs;
}

/// The chips st_menu knows: credits (tickets), zones held, the clock or the phase.
own_chips(side)
{
	new value[SM_CHIP];
	new pool = st_pool_get(side);
	new cost;
	new mode = st_respawn_mode(cost);
	formatex(value, charsmax(value), "%c%d", 0xA2, pool);
	chip((mode == ST_RESPAWN_CREDITS && pool < cost) ? STM_TONE_WARN : STM_TONE_GOOD, "CREDITS", value);
	if (mode == ST_RESPAWN_TICKETS)
	{
		formatex(value, charsmax(value), "%d", st_tickets_get(side));
		chip(STM_TONE_ACCENT, "TICKETS", value);
	}
	new held = 0, zones = st_zone_count();
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) == side)
		{
			held++;
		}
	}
	formatex(value, charsmax(value), "%d of %d", held, zones);
	chip(STM_TONE_ACCENT, "ZONES", value);
	new home = 0, home_cap = 0, cargo = 0, truck = 0;
	if (g_have_supply && st_supply_info(side, home, home_cap, cargo, truck))
	{
		formatex(value, charsmax(value), "%d of %d", home, home_cap);
		chip(home < home_cap / 10 ? STM_TONE_WARN : STM_TONE_ACCENT, "SUPPLIES", value);
	}
	new phase = st_phase();
	switch (phase)
	{
		case ST_PHASE_LOBBY: chip(STM_TONE_PLAIN, "LOBBY", "warm-up");
		case ST_PHASE_VOTE: chip(STM_TONE_WARN, "VOTE", "commander");
		case ST_PHASE_COUNTDOWN: chip(STM_TONE_WARN, "STARTING", "soon");
		case ST_PHASE_PLAY:
		{
			new s = st_play_seconds();
			formatex(value, charsmax(value), "%d:%02d", s / 60, s % 60);
			chip(STM_TONE_PLAIN, "LIVE", value);
		}
		case ST_PHASE_END: chip(STM_TONE_PLAIN, "OVER", "");
	}
}

chip(tone, const label[], const value[])
{
	if (g_cn >= SM_CHIPS)
	{
		return;
	}
	g_ctone[g_cn] = tone;
	copy(g_clabel[g_cn], SM_CHIP - 1, label);
	copy(g_cvalue[g_cn], SM_CHIP - 1, value);
	g_cn++;
}

tab_close(id, bool:tell)
{
	if (g_mode[id] != MODE_TAB)
	{
		return;
	}
	if (tell && is_user_connected(id) && g_msg_tab > 0 && !is_user_bot(id))
	{
		msg_begin(id, g_msg_tab);
		write_byte(OP_CLOSE);
		write_byte(g_serial[id]);
		write_byte(0);
		message_end();
	}
	g_mode[id] = MODE_NONE;
	g_n[id] = 0;
}

/* ---- the wire: H9StTab ------------------------------------------------------------------------------------------------------- */

msg_begin(id, msg)
{
	engfunc(EngFunc_MessageBegin, MSG_ONE, msg, Float:{0.0, 0.0, 0.0}, id);
}

w_open(id, flags, ntabs, tab, rows, const title[], const sub[])
{
	msg_begin(id, g_msg_tab);
	write_byte(OP_OPEN);
	write_byte(g_serial[id]);
	write_byte(flags);
	write_byte(ntabs);
	write_byte(tab);
	write_byte(rows);
	write_string(title);
	write_string(sub);
	message_end();
}

w_tabs(id, ntabs, bool:cmdr)
{
	msg_begin(id, g_msg_tab);
	write_byte(OP_TABS);
	write_byte(g_serial[id]);
	write_byte(0);
	write_byte(ntabs);
	for (new i = 0; i < ntabs; i++)
	{
		new t = g_tab_order[i];
		new f = T_ON;
		if (tab_cmdr(t) && cmdr)
		{
			f |= T_CMDR;
		}
		if (t == ST_TAB_MAP)
		{
			f |= T_MAP;
		}
		if (g_alerts & (1 << t))
		{
			f |= T_ALERT;
		}
		write_byte(f);
		write_string(g_tab_name[t]);
	}
	message_end();
}

w_chips(id)
{
	msg_begin(id, g_msg_tab);
	write_byte(OP_CHIPS);
	write_byte(g_serial[id]);
	write_byte(g_cn);
	for (new c = 0; c < g_cn; c++)
	{
		write_byte(g_ctone[c]);
		write_string(g_clabel[c]);
		write_string(g_cvalue[c]);
	}
	message_end();
}

w_rows(id)
{
	new i = 0;
	while (i < g_bn)
	{
		new size = 4, cnt = 0;
		while (i + cnt < g_bn)
		{
			new row = 3 + strlen(g_blabel[i + cnt]) + 1 + strlen(g_bnote[i + cnt]) + 1;
			if (cnt > 0 && size + row > SM_MSG)
			{
				break;
			}
			size += row;
			cnt++;
		}
		msg_begin(id, g_msg_tab);
		write_byte(OP_ROWS);
		write_byte(g_serial[id]);
		write_byte(i);
		write_byte(cnt);
		for (new k = i; k < i + cnt; k++)
		{
			write_byte(g_bflags[k]);
			write_byte(row_key(k));
			write_byte(g_bprog[k] < 0 ? 255 : clamp(g_bprog[k] * 2, 0, 200));
			write_string(g_blabel[k]);
			write_string(g_bnote[k]);
		}
		message_end();
		i += cnt;
	}
}

/// The buttons' words, in one message, only when a row has one.
w_verbs(id)
{
	new n = 0, size = 3;
	for (new i = 0; i < g_bn; i++)
	{
		if (g_bverb[i][0] && size + strlen(g_bverb[i]) + 2 <= SM_MSG)
		{
			size += strlen(g_bverb[i]) + 2;
			n++;
		}
	}
	if (!n)
	{
		return;
	}
	msg_begin(id, g_msg_tab);
	write_byte(OP_VERBS);
	write_byte(g_serial[id]);
	write_byte(n);
	for (new i = 0; i < g_bn && n > 0; i++)
	{
		if (g_bverb[i][0])
		{
			write_byte(i);
			write_string(g_bverb[i]);
			n--;
		}
	}
	message_end();
}

w_tips(id)
{
	for (new i = 0; i < g_bn; i++)
	{
		if (!g_btip[i][0])
		{
			continue;
		}
		msg_begin(id, g_msg_tab);
		write_byte(OP_TIP);
		write_byte(g_serial[id]);
		write_byte(i);
		write_string(g_btip[i]);
		message_end();
	}
}

/// The number key of a built row: 1 to 9 in order for the rows that are not headings, 0 (10) for the last row (Back or Close).
row_key(k)
{
	if (k == g_bn - 1)
	{
		return 10;
	}
	if (g_bflags[k] & STM_HEAD)
	{
		return 0;
	}
	new key = 0;
	for (new i = 0; i <= k; i++)
	{
		if (!(g_bflags[i] & STM_HEAD))
		{
			key++;
		}
	}
	return key <= 9 ? key : 0;
}

/* ---- building rows ------------------------------------------------------------------------------------------------------------ */

build_begin()
{
	g_building = true;
	g_bn = 0;
}

/// A row; the last place is kept for Back or Close.
add_row(plugin, flags, const label[], const note[], const tip[], const action[], progress)
{
	if (g_bn >= SM_ROWS || (g_bn == SM_ROWS - 1 && plugin != g_self))
	{
		// a page is rebuilt every second: the same row is said once
		static said[SM_LABEL];
		if (!equal(said, label))
		{
			copy(said, charsmax(said), label);
			log_amx("[STRATEGY] st_menu: no room for the row ^"%s^" (%d rows are the most, Back or Close included): it is not shown.", label, SM_ROWS);
		}
		return;
	}
	g_bflags[g_bn] = flags & 127;
	g_bplugin[g_bn] = plugin;
	g_bprog[g_bn] = progress < 0 ? -1 : clamp(progress, 0, 100);
	copy(g_blabel[g_bn], SM_LABEL - 1, label);
	copy(g_bnote[g_bn], SM_NOTE - 1, note);
	copy(g_btip[g_bn], SM_TIP - 1, tip);
	g_bverb[g_bn][0] = EOS;
	copy(g_baction[g_bn], SM_ACTION - 1, action);
	g_bn++;
}

/// What was built becomes what the player can choose from.
keep_rows(id)
{
	g_n[id] = g_bn;
	for (new i = 0; i < g_bn; i++)
	{
		g_rflags[id][i] = g_bflags[i];
		g_rplugin[id][i] = g_bplugin[i];
		copy(g_raction[id][i], SM_ACTION - 1, g_baction[i]);
	}
}

sig_actions(seed)
{
	new h = seed;
	for (new i = 0; i < g_bn; i++)
	{
		h = h * 31 + g_bplugin[i] * 7 + (g_bflags[i] & (STM_HEAD | STM_MORE));
		h = sig_str(h, g_baction[i]);
	}
	return h;
}

sig_words(seed)
{
	new h = seed;
	for (new i = 0; i < g_bn; i++)
	{
		h = h * 31 + g_bflags[i] * 3 + g_bprog[i];
		h = sig_str(h, g_blabel[i]);
		h = sig_str(h, g_bnote[i]);
		h = sig_str(h, g_btip[i]);
		h = sig_str(h, g_bverb[i]);
	}
	return h;
}

sig_chipset()
{
	new h = g_cn;
	for (new c = 0; c < g_cn; c++)
	{
		h = h * 31 + g_ctone[c];
		h = sig_str(h, g_clabel[c]);
		h = sig_str(h, g_cvalue[c]);
	}
	return h;
}

sig_str(h, const s[])
{
	for (new i = 0; s[i]; i++)
	{
		h = h * 33 + s[i];
	}
	return h;
}

/* ---- the game's answers ------------------------------------------------------------------------------------------------------ */

/// sttab pick <serial> <row> | tab <serial> <tab> | close <serial>
public cmd_sttab(id)
{
	if (!human(id) || !rate_ok(id))
	{
		return PLUGIN_HANDLED;
	}
	new what[8], a1[8], a2[8];
	read_argv(1, what, charsmax(what));
	read_argv(2, a1, charsmax(a1));
	read_argv(3, a2, charsmax(a2));
	new serial = str_to_num(a1), arg = str_to_num(a2);
	if (g_mode[id] != MODE_TAB || !active())
	{
		return PLUGIN_HANDLED;
	}
	if (equal(what, "close"))
	{
		if (serial == g_serial[id])
		{
			g_mode[id] = MODE_NONE;
			g_n[id] = 0;
		}
		return PLUGIN_HANDLED;
	}
	if (serial != g_serial[id])
	{
		w_note(id, STM_NOTE_REFUSED, "The menu changed: choose again.");
		tab_send(id, true);
		return PLUGIN_HANDLED;
	}
	if (equal(what, "tab"))
	{
		if (arg < 0 || arg >= tab_count(tab_sees(id)))
		{
			return PLUGIN_HANDLED;
		}
		g_tab[id] = g_tab_order[arg];
		g_last_tab[id] = g_tab[id];
		g_page[id] = 0;
		tab_send(id, true);
		return PLUGIN_HANDLED;
	}
	if (equal(what, "pick"))
	{
		choose(id, arg);
	}
	return PLUGIN_HANDLED;
}

/// A row of his window or context menu chosen: checked, then carried out by the plugin that added it.
choose(id, row)
{
	if (row < 0 || row >= g_n[id])
	{
		return;
	}
	new flags = g_rflags[id][row];
	if (!(flags & STM_ON) || (flags & STM_HEAD))
	{
		return;
	}
	new action[SM_ACTION];
	copy(action, charsmax(action), g_raction[id][row]);
	new plugin = g_rplugin[id][row];
	new mode = g_mode[id];
	new tab = (mode == MODE_TAB) ? g_tab[id] : -1;
	new ent = (mode == MODE_CTX) ? g_ctx_ent[id] : 0;

	// a context menu's costly or destructive row asks again first
	if (mode == MODE_CTX && (flags & STM_CONFIRM))
	{
		new Float:now = get_gametime();
		if (g_armed[id] != row || now > g_armed_until[id])
		{
			g_armed[id] = row;
			g_armed_until[id] = now + SM_CONFIRM;
			ctx_refresh(id);
			ctx_note(id, 1, "Choose it again to confirm.");
			return;
		}
	}
	g_armed[id] = -1;

	if (plugin == g_self)
	{
		own_action(id, action, ent);
	}
	else
	{
		new fn = get_func_id("st_menu_do", plugin);
		if (fn >= 0 && callfunc_begin_i(fn, plugin) == 1)
		{
			g_do_id = id;
			g_next_page = -1;
			callfunc_push_int(id);
			callfunc_push_int(tab);
			callfunc_push_int(mode == MODE_TAB ? g_page[id] : 0);
			callfunc_push_int(ent);
			callfunc_push_str(action, false);
			callfunc_end();
			if (g_next_page >= 0 && g_mode[id] == MODE_TAB)
			{
				g_page[id] = g_next_page;
			}
			g_do_id = 0;
		}
	}
	// what it did shows at once
	if (g_mode[id] == MODE_TAB && is_user_connected(id))
	{
		tab_send(id, false);
	}
	else if (g_mode[id] == MODE_CTX && is_user_connected(id))
	{
		ctx_refresh(id);
	}
}

w_note(id, level, const text[])
{
	if (g_mode[id] == MODE_TAB && g_msg_tab > 0)
	{
		msg_begin(id, g_msg_tab);
		write_byte(OP_NOTE);
		write_byte(g_serial[id]);
		write_byte(level);
		write_string(text);
		message_end();
	}
	else if (g_mode[id] == MODE_CTX)
	{
		ctx_note(id, level == STM_NOTE_REFUSED ? 1 : 0, text);
	}
	else if (is_user_connected(id))
	{
		// a popup on an H9 game (STRATEGY.txt 15.10), the centre line on another
		st_notify(id, level == STM_NOTE_REFUSED ? ST_NK_DENIED : ST_NK_INFO,
			ST_NF_PERSONAL | ST_NF_CENTRE | (level == STM_NOTE_DONE ? ST_NF_GOOD : 0), 0, level == STM_NOTE_REFUSED ? "Refused" : "Strategy", "", "%s", text);
	}
}

/* ---- this plugin's own rows ---------------------------------------------------------------------------------------------------- */

own_action(id, const action[], ent)
{
	if (equal(action, "near", 4))
	{
		near_order(id, str_to_num(action[4]));
		return;
	}
	if (equal(action, "close"))
	{
		if (g_mode[id] == MODE_TAB)
		{
			tab_close(id, true);
		}
		else
		{
			ctx_close(id, CTXC_DONE);
		}
		return;
	}
	if (equal(action, "back"))
	{
		g_page[id] = 0;
		return;
	}
	if (equal(action, "towergun"))
	{
		ctx_close(id, CTXC_DONE);
		st_notify(id, ST_NK_BUILDING, ST_NL_INFO | ST_NF_PERSONAL | ST_NF_CENTRE, 0, "Tower gun", "", "Tap E on the tower: you take its gun. Tap E again to get down.");
		return;
	}
	if (equal(action, "window"))
	{
		ctx_close(id, CTXC_DONE);
		if (!open_window(id, -1, 0))
		{
			fallback_menu(id);
		}
		return;
	}
	if (equal(action, "heal"))
	{
		if (g_have_medpack && ent >= 1 && st_medpack_can_heal(id, ent) && st_medpack_heal(id, ent))
		{
			ctx_close(id, CTXC_DONE);
		}
		else
		{
			w_note(id, STM_NOTE_REFUSED, "You cannot heal him now.");
		}
		return;
	}
	if (equal(action, "shove"))
	{
		ctx_close(id, CTXC_DONE);
		shove(id, ent);
		return;
	}
	if (equal(action, "take", 4) || equal(action, "botsout") || equal(action, "crew"))
	{
		new ok = 0;
		if (g_have_veh && ent > 0 && pev_valid(ent))
		{
			ok = action[0] == 't' ? st_seat_take(id, ent, str_to_num(action[4])) : (action[0] == 'b' ? st_seat_bots_out(id, ent) : st_seat_call(id, ent));
		}
		if (ok)
		{
			ctx_close(id, CTXC_DONE);
		}
		else
		{
			w_note(id, STM_NOTE_REFUSED, "That cannot be done now.");
		}
		return;
	}
	if (equal(action, "seat", 4))
	{
		new seat = str_to_num(action[4]);
		if (g_have_veh && ent > 0 && pev_valid(ent) && st_vehicle_board(id, ent, seat))
		{
			ctx_close(id, CTXC_DONE);
		}
		else
		{
			w_note(id, STM_NOTE_REFUSED, "That seat cannot take you.");
		}
		return;
	}
	if (equal(action, "ord", 3))
	{
		unit_order(id, str_to_num(action[3]), ent);
		return;
	}
	if (equal(action, "sel", 3))
	{
		units_select(id, str_to_num(action[3]));
		return;
	}
	if (equal(action, "gord", 4))
	{
		selection_order(id, str_to_num(action[4]));
		return;
	}
	if (equal(action, "mark", 4))
	{
		zone_mark(id, str_to_num(action[4]));
		return;
	}
	if (equal(action, "zmore"))
	{
		g_page[id] = g_page[id] > SM_ZONE_MORE ? g_page[id] + 1 : SM_ZONE_MORE + 1;
		return;
	}
	if (equal(action, "zi", 2))
	{
		new z = str_to_num(action[2]);
		if (st_is_commander(id) && z >= 1 && z <= st_zone_count())
		{
			g_page[id] = z;
		}
		else
		{
			w_note(id, STM_NOTE_PLAIN, "Only the commander marks zones; the map shows who holds each.");
		}
		return;
	}
	if (equal(action, "zm", 2))
	{
		new z = g_page[id];
		if (st_is_commander(id) && g_mode[id] == MODE_TAB && z >= 1)
		{
			g_ctx_place[id] = z;
			new kind = str_to_num(action[2]);
			new name[32], Float:org[3], Float:radius, Float:height, base, start;
			if (st_zone_info(z, name, charsmax(name), org, radius, height, base, start) && st_mark_set(st_side(id), kind, org, -1, id) >= 0)
			{
				w_note(id, STM_NOTE_DONE, "Marked for your side.");
				g_page[id] = 0;
			}
			else
			{
				w_note(id, STM_NOTE_REFUSED, "No mark can be put down now.");
			}
		}
		return;
	}
}

/* ---- the Map tab: the game draws the map; the rows are the zones (15.6) --------------------------------------------------------- */

map_rows(id, page)
{
	new side = st_side(id);
	new bool:cmdr = st_is_commander(id);
	new zones = st_zone_count();
	if (page > 0 && cmdr && page <= zones)
	{
		// a zone's marks: two clicks from the map
		new name[32], Float:org[3], Float:radius, Float:height, base, start, label[SM_LABEL];
		new letter = st_zone_info(page, name, charsmax(name), org, radius, height, base, start);
		formatex(label, charsmax(label), "%c  %s", letter, name);
		st_menu_title_head(label);
		add_row(g_self, STM_ON, "Mark: attack it", "red", "The side sees the mark on the radar and as a dot; your selected AI attack-move there.", "zm1", -1);
		add_row(g_self, STM_ON, "Mark: defend it", "blue", "Your selected AI hold the ground around it.", "zm3", -1);
		add_row(g_self, STM_ON, "Mark: rally here", "white", "Where the front is: the default spawn moves toward it.", "zm5", -1);
		add_row(g_self, STM_ON, "Mark: move here", "green", "", "zm2", -1);
		return;
	}
	new held = 0;
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) == side)
		{
			held++;
		}
	}
	new note[SM_NOTE], label[SM_LABEL], action[8], tip[SM_TIP];
	formatex(note, charsmax(note), "%d of %d held", held, zones);
	// more zones than a page holds: the first ones and "More zones", the rest on a second page
	new from = 1, to = zones;
	if (zones > SM_ROWS - 2)
	{
		// the heading, this many zones, "More zones" and Back or Close
		new each = SM_ROWS - 3;
		from = 1 + each * (page > SM_ZONE_MORE ? page - SM_ZONE_MORE : 0);
		to = min(from + each - 1, zones);
	}
	add_row(g_self, STM_HEAD, "Zones", note, "", "", -1);
	for (new z = from; z <= to && g_bn < SM_ROWS - 1; z++)
	{
		new name[32], Float:org[3], Float:radius, Float:height, base, start;
		new letter = st_zone_info(z, name, charsmax(name), org, radius, height, base, start);
		if (!letter)
		{
			continue;
		}
		new owner = st_zone_owner(z), taker = st_zone_taker(z), progress = -1;
		formatex(label, charsmax(label), "%c  %s", letter, name);
		if (taker && taker != owner)
		{
			progress = clamp(st_zone_progress(z), 0, 100);
			formatex(note, charsmax(note), taker == side ? "taking %d%%" : "LOSING %d%%", progress);
		}
		else if (owner == side)
		{
			copy(note, charsmax(note), "ours");
		}
		else if (owner)
		{
			copy(note, charsmax(note), g_side_name[clamp(owner, 0, St_Sides())]);
		}
		else
		{
			copy(note, charsmax(note), st_zone_defenders(z) > 0 ? "defended" : "neutral");
		}
		formatex(action, charsmax(action), "zi%d", z);
		if (cmdr)
		{
			copy(tip, charsmax(tip), "Click to mark it for your side: attack, defend, rally or move.");
		}
		else
		{
			copy(tip, charsmax(tip), "Shown on your radar and the world in its holder's colour; amber while it is being taken.");
		}
		add_row(g_self, STM_ON | (cmdr ? STM_MORE : 0) | (owner == side ? STM_SEL : 0) | ((taker && taker != side && owner == side) ? STM_RED : 0),
			label, note, tip, action, progress);
	}
	if (to < zones)
	{
		add_row(g_self, STM_ON | STM_MORE, "More zones", "", "The rest of the map's zones.", "zmore", -1);
	}
}

/// The heading of a sub-page of the map: a plain heading row.
st_menu_title_head(const label[])
{
	add_row(g_self, STM_HEAD, label, "", "", "", -1);
}

/* ---- the map's clicks: the commander's mark menu, everyone's pings (15.6) ---------------------------------------------------- */

/// x, y (and z, a hint) from a command's arguments first on; false when they are not there.
bool:read_point(first, Float:at[3])
{
	if (read_argc() < first + 2)
	{
		return false;
	}
	new arg[16];
	read_argv(first, arg, charsmax(arg));
	at[0] = floatclamp(str_to_float(arg), -32767.0, 32767.0);
	read_argv(first + 1, arg, charsmax(arg));
	at[1] = floatclamp(str_to_float(arg), -32767.0, 32767.0);
	at[2] = 30000.0;
	if (read_argc() >= first + 3)
	{
		read_argv(first + 2, arg, charsmax(arg));
		at[2] = floatclamp(str_to_float(arg), -32767.0, 32767.0);
	}
	return true;
}

/// The floor under a point of the map (x, y; z a hint): from a little above the hint, else from the first open air under the top of the
/// world. False off the map.
bool:map_floor(Float:at[3])
{
	if (floatabs(at[0]) > 32000.0 || floatabs(at[1]) > 32000.0)
	{
		return false;
	}
	new Float:from[3], Float:to[3], Float:frac;
	from[0] = at[0];
	from[1] = at[1];
	from[2] = floatclamp(at[2], -30000.0, 30000.0) + 96.0;
	to[0] = at[0];
	to[1] = at[1];
	to[2] = from[2] - 4096.0;
	if (engfunc(EngFunc_PointContents, from) == SM_CONTENTS_EMPTY)
	{
		engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
		get_tr2(0, TR_flFraction, frac);
		if (frac < 1.0 && !get_tr2(0, TR_StartSolid))
		{
			get_tr2(0, TR_vecEndPos, to);
			at[2] = to[2];
			return true;
		}
	}
	for (new Float:z = 30000.0; z > -30000.0; z -= 256.0)
	{
		from[2] = z;
		if (engfunc(EngFunc_PointContents, from) != SM_CONTENTS_EMPTY)
		{
			continue;
		}
		to[2] = z - 32768.0;
		engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, 0);
		get_tr2(0, TR_flFraction, frac);
		if (frac < 1.0)
		{
			get_tr2(0, TR_vecEndPos, to);
			at[2] = to[2];
			return true;
		}
		return false;
	}
	return false;
}

/// The answer to a map click: the window's line when it is up, else his chat.
map_note(id, level, const text[])
{
	if (g_mode[id] == MODE_TAB)
	{
		w_note(id, level, text);
	}
	else
	{
		st_notify(id, ST_NK_INFO, ST_NF_PERSONAL, 0, "Map", "", "%s", text);
	}
}

/// "st_map_mark <kind> <x> <y> [z]": the commander's mark menu on the map (1 attack, 2 move, 3 defend, 5 rally; 9 the Orbital Lance).
public cmd_map_mark(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (!human(id) || !rate_ok(id))
	{
		return PLUGIN_HANDLED;
	}
	new arg[8], Float:at[3];
	read_argv(1, arg, charsmax(arg));
	new kind = str_to_num(arg);
	if (!read_point(2, at))
	{
		return PLUGIN_HANDLED;
	}
	if (!st_is_commander(id))
	{
		map_note(id, STM_NOTE_REFUSED, "Only the commander marks the map: a click pings it for your side.");
		return PLUGIN_HANDLED;
	}
	if (!map_floor(at))
	{
		map_note(id, STM_NOTE_REFUSED, "There is no ground there.");
		return PLUGIN_HANDLED;
	}
	if (kind == SM_LANCE_KIND)
	{
		if (!st_lance_live())
		{
			map_note(id, STM_NOTE_REFUSED, "The Orbital Lance is not on this server.");
			return PLUGIN_HANDLED;
		}
		if (st_lance_fire(id, at) == ST_LANCE_OK)
		{
			map_note(id, STM_NOTE_DONE, "Orbital Lance fired: both sides see the ring.");
		}
		return PLUGIN_HANDLED;   // refused: st_lance said why
	}
	if (kind != ST_MARK_ATTACK && kind != ST_MARK_MOVE && kind != ST_MARK_DEFEND && kind != ST_MARK_RALLY)
	{
		return PLUGIN_HANDLED;
	}
	if (st_mark_set(st_side(id), kind, at, -1, id) >= 0)
	{
		map_note(id, STM_NOTE_DONE, "Marked for your side.");
	}
	else
	{
		map_note(id, STM_NOTE_REFUSED, "No mark can be put down now.");
	}
	return PLUGIN_HANDLED;
}

/// "st_map_ping <x> <y> [z]": a ping the side sees.
public cmd_map_ping(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (!human(id) || !rate_ok(id))
	{
		return PLUGIN_HANDLED;
	}
	new side = st_side(id);
	new Float:at[3];
	if ((!St_IsSide(side)) || !read_point(1, at))
	{
		return PLUGIN_HANDLED;
	}
	new most = get_pcvar_num(g_cv_pings);
	new Float:now = get_gametime();
	if (now - g_ping_win[id] >= 10.0 || now < g_ping_win[id])
	{
		g_ping_win[id] = now;
		g_ping_n[id] = 0;
	}
	if (most <= 0 || now - g_ping_at[id] < SM_PING_GAP || g_ping_n[id] >= most)
	{
		map_note(id, STM_NOTE_REFUSED, most <= 0 ? "Pings are off on this server." : "Not so fast: a ping a second at most.");
		return PLUGIN_HANDLED;
	}
	if (!map_floor(at))
	{
		return PLUGIN_HANDLED;
	}
	g_ping_at[id] = now;
	g_ping_n[id]++;
	ping_send(id, side, at);
	map_note(id, STM_NOTE_DONE, "Pinged for your side.");
	return PLUGIN_HANDLED;
}

/// The side sees the ping: H9StPing to a game that draws it (sttab_hello 2 and up), a chat line naming the nearest zone to the others.
///   H9StPing: byte op (1 PING), byte the player who pinged, byte kind (0 a ping), short x, short y, short z
ping_send(id, side, const Float:at[3])
{
	new name[32], zname[32], letter = 0, Float:best = 999999.0;
	get_user_name(id, name, charsmax(name));
	new zones = st_zone_count();
	for (new z = 1; z <= zones; z++)
	{
		new nm[32], Float:org[3], Float:radius, Float:height, base, start;
		new l = st_zone_info(z, nm, charsmax(nm), org, radius, height, base, start);
		new Float:dx = org[0] - at[0], Float:dy = org[1] - at[1], Float:d = floatsqroot(dx * dx + dy * dy);
		if (l && d < best)
		{
			best = d;
			letter = l;
			copy(zname, charsmax(zname), nm);
		}
	}
	for (new p = 1; p <= g_maxplayers; p++)
	{
		if (!human(p) || st_side(p) != side)
		{
			continue;
		}
		if (g_msg_ping > 0 && window_proto(p) >= 2)
		{
			engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_ping, Float:{0.0, 0.0, 0.0}, p);
			write_byte(1);
			write_byte(id);
			write_byte(0);
			write_short(clamp(floatround(at[0]), -32767, 32767));
			write_short(clamp(floatround(at[1]), -32767, 32767));
			write_short(clamp(floatround(at[2]), -32767, 32767));
			message_end();
		}
		else if (letter)
		{
			st_notify(p, ST_NK_ZONE, ST_NL_INFO, st_side(id), "Ping", "# pings", "%s: %s %c (%s)", name, best < 1500.0 ? "at" : "toward", letter, zname);
		}
		else
		{
			st_notify(p, ST_NK_ZONE, ST_NL_INFO, st_side(id), "Ping", "# pings", "%s pinged the map.", name);
		}
	}
}

/* ---- the Units tab and the commander's orders (st_units' natives; STRATEGY 14) --------------------------------------------------- */

/// Where "my aim" is: the point his top-down camera looks at, else the floor his crosshair meets.
aim_point(id, Float:out[3])
{
	if (st_in_command_view(id) && st_command_view_at(id, out))
	{
		return 1;
	}
	new Float:eye[3], Float:ang[3], Float:dir[3], Float:end[3];
	pev(id, pev_origin, eye);
	new Float:ofs[3];
	pev(id, pev_view_ofs, ofs);
	eye[0] += ofs[0];
	eye[1] += ofs[1];
	eye[2] += ofs[2];
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, dir);
	end[0] = eye[0] + dir[0] * 8192.0;
	end[1] = eye[1] + dir[1] * 8192.0;
	end[2] = eye[2] + dir[2] * 8192.0;
	new tr = create_tr2();
	engfunc(EngFunc_TraceLine, eye, end, 1, id, tr);   // 1: IGNORE_MONSTERS
	get_tr2(tr, TR_vecEndPos, out);
	free_tr2(tr);
	return 1;
}

public st_menu_build(id, tab, page)
{
	if (tab == ST_TAB_MAP)
	{
		map_rows(id, page);
		return;
	}
	if (tab != ST_TAB_UNITS || page != 0)
	{
		return;   // the tab's other pages are st_units' and st_squads' (squads and drivers)
	}
	new side = st_side(id);
	if (!g_have_units)
	{
		add_row(g_self, 0, "AI orders are off", "st_units not loaded", "", "", -1);
		return;
	}
	new units[SM_SEL_MAX], sel[SM_SEL_MAX];
	new n = st_units_list(side, units, SM_SEL_MAX);
	new ns = st_units_selected(id, sel, SM_SEL_MAX);
	new note[SM_NOTE], label[SM_LABEL], action[8];
	formatex(note, charsmax(note), "%d AI", n);
	add_row(g_self, STM_HEAD, "Select", note, "", "", -1);
	formatex(note, charsmax(note), "%d", n);
	add_row(g_self, n ? STM_ON : 0, "All my AI", n ? note : "Your side has no AI", "Selects every bot and soldier of your side.", "sel0", -1);
	new shown = 0;
	for (new g = 1; g <= ST_GROUPS && shown < 1; g++)   // one group: the page holds twelve rows with Close, st_units' "Squads and drivers" one
	{
		new members[SM_SEL_MAX];
		new m = st_group_get(side, g, members, SM_SEL_MAX);
		if (m <= 0)
		{
			continue;
		}
		formatex(label, charsmax(label), "Group %d", g);
		formatex(note, charsmax(note), "%d", m);
		formatex(action, charsmax(action), "sel%d", g);
		add_row(g_self, STM_ON, label, note, "Ctrl and a number in the command view saves the selection as a group.", action, -1);
		shown++;
	}
	formatex(note, charsmax(note), "%d selected", ns);
	add_row(g_self, STM_HEAD | STM_GAP, "Order the selection", note, "", "", -1);
	new f = ns ? STM_ON : 0;
	new const why[] = "Select some AI first";
	add_row(g_self, f, "Attack-move to my aim", ns ? "" : why, "They fight their way to the point you look at (the camera's middle in the command view).", "gord2", -1);
	add_row(g_self, f, "Defend my aim", ns ? "" : why, "They hold the ground around the point you look at.", "gord5", -1);
	add_row(g_self, f, "Move to my aim", ns ? "" : why, "They go there, fighting back only when hit.", "gord1", -1);
	add_row(g_self, f, "Follow me", ns ? "" : why, "They stay with you.", "gord7", -1);
	add_row(g_self, f, "Hold", ns ? "" : why, "They stay where they are.", "gord6", -1);
	add_row(g_self, f, "Release", ns ? "" : why, "Back to their own ideas.", "gord11", -1);
}

units_select(id, g)
{
	if (!g_have_units || !st_is_commander(id))
	{
		return;
	}
	new side = st_side(id), units[SM_SEL_MAX], n;
	if (g == 0)
	{
		n = st_units_list(side, units, SM_SEL_MAX);
	}
	else
	{
		n = st_group_get(side, g, units, SM_SEL_MAX);
	}
	new got = st_units_select(id, units, n, ST_SEL_REPLACE);
	new text[48];
	formatex(text, charsmax(text), "%d AI selected.", got);
	w_note(id, STM_NOTE_DONE, text);
}

selection_order(id, kind)
{
	if (!g_have_units || !st_is_commander(id))
	{
		return;
	}
	if (st_phase() != ST_PHASE_PLAY)
	{
		w_note(id, STM_NOTE_REFUSED, "Orders are given once the match is live.");
		return;
	}
	new sel[SM_SEL_MAX], n = st_units_selected(id, sel, SM_SEL_MAX);
	new Float:at[3];
	aim_point(id, at);
	new took = 0;
	for (new i = 0; i < n; i++)
	{
		if (st_unit_order(sel[i], kind, at, kind == ST_ORDER_FOLLOW ? id : 0) == ST_ORDER_GIVEN)
		{
			took++;
		}
	}
	new text[48];
	formatex(text, charsmax(text), "%d of %d took the order.", took, n);
	w_note(id, took ? STM_NOTE_DONE : STM_NOTE_REFUSED, text);
}

unit_order(id, kind, unit)
{
	if (!g_have_units || !st_is_commander(id) || unit <= 0)
	{
		return;
	}
	new Float:at[3];
	if (kind == ST_ORDER_DEFEND || kind == ST_ORDER_MOVE)
	{
		pev(unit, pev_origin, at);
	}
	else
	{
		pev(id, pev_origin, at);
	}
	if (st_unit_order(unit, kind, at, kind == ST_ORDER_FOLLOW ? id : 0) == ST_ORDER_GIVEN)
	{
		w_note(id, STM_NOTE_DONE, "Order given.");
		ctx_close(id, CTXC_DONE);
	}
	else
	{
		w_note(id, STM_NOTE_REFUSED, st_phase() == ST_PHASE_PLAY ? "It cannot take that order." : "Orders are given once the match is live.");
	}
}

zone_mark(id, kind)
{
	new z = g_ctx_place[id];
	if (!st_is_commander(id) || z <= 0)
	{
		return;
	}
	new name[32], Float:org[3], Float:radius, Float:height, base, start;
	if (!st_zone_info(z, name, charsmax(name), org, radius, height, base, start))
	{
		return;
	}
	if (st_mark_set(st_side(id), kind, org, -1, id) >= 0)
	{
		w_note(id, STM_NOTE_DONE, "Marked for your side.");
		ctx_close(id, CTXC_DONE);
	}
	else
	{
		w_note(id, STM_NOTE_REFUSED, "No mark can be put down now.");
	}
}

/* ---- this plugin's context rows: seats, the heal, the commander's orders, a zone's marks -------------------------------------- */

/// Who the crosshair is on, as a plate in the look of Roleplay's (the message H9ArpHud, reTS cl_dll\h9_arphud.cpp: a plaque). One of his own side,
/// a player, a bot or a faction soldier: name, class, health, armour, kills and deaths. An enemy, in clear sight and within st_look_enemy_range: the
/// name, the class and the side alone. A game without the panels gets the readout in the older notice or as text, for his own side only.
public task_aim()
{
	if (!active() || !get_pcvar_num(g_cv_look))
	{
		return;
	}
	new Float:foe = get_pcvar_float(g_cv_look_foe);
	for (new id = 1; id <= g_maxplayers; id++)
	{
		if (!human(id))
		{
			continue;
		}
		new e = 0, bool:mate = false;
		if (is_user_alive(id) && pev(id, pev_owner) <= 0 && g_mode[id] == MODE_NONE && !st_in_command_view(id))
		{
			e = look_at_whom(id, foe, mate);
		}
		if (!e)
		{
			if (g_look_ent[id] && get_gametime() - g_look_seen[id] > 0.6)
			{
				look_down(id);
			}
			continue;
		}
		g_look_seen[id] = get_gametime();
		look_say(id, e, mate);
	}
}

/// The living player or faction soldier under his crosshair, 0 none; mate: of his own side.
look_at_whom(id, Float:foe, &bool:mate)
{
	new Float:eye[3], Float:ofs[3], Float:ang[3], Float:dir[3], Float:end[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, dir);
	for (new k = 0; k < 3; k++)
	{
		eye[k] += ofs[k];
		end[k] = eye[k] + dir[k] * SM_AIM_REACH;
	}
	engfunc(EngFunc_TraceLine, eye, end, 0, id, 0);
	new e = get_tr2(0, TR_pHit), side = st_side(id), his;
	if (e < 1 || e == id || !St_IsSide(side))
	{
		return 0;
	}
	if (e <= g_maxplayers)
	{
		if (!is_user_alive(e))
		{
			return 0;
		}
		his = st_side(e);
	}
	else
	{
		new mark[16], Float:hp;
		if (!pev_valid(e) || pev(e, pev_deadflag) != DEAD_NO)
		{
			return 0;
		}
		pev(e, pev_noise1, mark, charsmax(mark));
		pev(e, pev_health, hp);
		if (!equal(mark, "ms_guard") || hp <= 0.0)
		{
			return 0;
		}
		his = pev(e, pev_team);
	}
	if (!St_IsSide(his))
	{
		return 0;
	}
	mate = his == side;
	if (!mate)
	{
		new Float:at[3];
		get_tr2(0, TR_vecEndPos, at);
		if (foe <= 0.0 || get_distance_f(eye, at) > foe || smoke_between(eye, at))
		{
			return 0;
		}
	}
	return e;
}

/// A ground vehicle's smoke (bit 32 of its vuser2.y, a cloud of 210 units) stands between two points.
bool:smoke_between(const Float:from[3], const Float:to[3])
{
	for (new h = 1; h <= ST_VEH_MAX; h++)
	{
		new ent, type, side, bool:alive, crew, Float:hp, Float:most, Float:v[3], Float:c[3];
		if (!st_vehicle_info(h, ent, type, side, alive, crew, hp, most) || !alive || !pev_valid(ent))
		{
			continue;
		}
		pev(ent, pev_vuser2, v);
		if (!(floatround(v[1]) & 32))
		{
			continue;
		}
		pev(ent, pev_origin, c);
		c[2] += 50.0;
		new Float:dd = 0.0, Float:cd = 0.0, Float:off = 0.0;
		for (new k = 0; k < 3; k++)
		{
			dd += (to[k] - from[k]) * (to[k] - from[k]);
			cd += (c[k] - from[k]) * (to[k] - from[k]);
		}
		new Float:t = dd > 0.0 ? floatclamp(cd / dd, 0.0, 1.0) : 0.0;
		for (new k = 0; k < 3; k++)
		{
			new Float:x = c[k] - from[k] - (to[k] - from[k]) * t;
			off += x * x;
		}
		if (off <= 210.0 * 210.0)
		{
			return true;
		}
	}
	return false;
}

/// The plate about e, when it says something else than the last or a second has gone by.
look_say(id, e, bool:mate)
{
	new name[33], cls[24], bool:man = e <= g_maxplayers;
	new Float:health, Float:most;
	pev(e, pev_health, health);
	pev(e, pev_max_health, most);
	new hp = floatround(health, floatround_ceil), top = max(floatround(most), 1), armour = 0;
	if (man)
	{
		get_user_name(e, name, charsmax(name));
		new c = tsm_class_of(e);
		if (c >= 1 && c < sizeof(g_look_class))
		{
			copy(cls, charsmax(cls), g_look_class[c]);
		}
		new full = tsm_class_hp(e);
		top = full > 0 ? full : 100;
		armour = get_user_armor(e);
	}
	else
	{
		name = "Soldier";
		cls = "AI soldier";
	}
	top = max(top, hp);
	if (!look_panel(id))
	{
		if (mate)
		{
			look_text(id, name, cls, hp, top, armour);
		}
		return;
	}
	new kills = man ? get_user_frags(e) : 0, deaths = man ? get_user_deaths(e) : 0;
	new sum = ((hp * 131 + armour) * 131 + kills * 7 + deaths) * 131 + tsm_side_sum(e, mate);
	if (g_look_ent[id] == e && g_look_sum[id] == sum && get_gametime() - g_look_sent[id] < 1.0)
	{
		return;
	}
	g_look_ent[id] = e;
	g_look_sum[id] = sum;
	g_look_sent[id] = get_gametime();

	// H9ArpHud, op 1 (ARP_Core ArpHudSend): the notice (3) in one part; kinds 10 the heading, 24 a smaller plate's, 11 a field, 12 the badge
	new side = man ? st_side(e) : pev(e, pev_team), line[64];
	new rows = 2 + (cls[0] ? 1 : 0);
	if (mate)
	{
		rows += 1 + (armour > 0 ? 1 : 0) + (man ? 1 : 0);
	}
	g_look_gen[id] = (g_look_gen[id] + 1) & 255;
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_plate, Float:{0.0, 0.0, 0.0}, id);
	write_byte(1);
	write_byte(3);
	write_byte(g_look_gen[id]);
	write_byte(128);
	write_byte(rows);
	write_short(-1);
	write_short(620);
	write_byte(mate ? 10 : 24);
	write_string(name);
	if (cls[0])
	{
		write_byte(11);
		formatex(line, charsmax(line), "Class: %s", cls);
		write_string(line);
	}
	if (mate)
	{
		write_byte(11);
		formatex(line, charsmax(line), "Health: %d / %d", hp, top);
		write_string(line);
		if (armour > 0)
		{
			write_byte(11);
			formatex(line, charsmax(line), "Armour: %d", armour);
			write_string(line);
		}
		if (man)
		{
			write_byte(11);
			formatex(line, charsmax(line), "Kills: %d   Deaths: %d", kills, deaths);
			write_string(line);
		}
	}
	write_byte(12);
	formatex(line, charsmax(line), "%s: %s", mate ? "Side" : "Enemy", g_side_name[side]);
	write_string(line);
	message_end();
}

/// What else of a plate can change: his class and his side.
tsm_side_sum(e, bool:mate)
{
	return (e <= g_maxplayers ? tsm_class_of(e) * 16 + st_side(e) : 0) * 2 + (mate ? 1 : 0);
}

/// His game draws the plate: H9's panels, with cl_h9_arphud 1 (the userinfo key _h9arphud).
bool:look_panel(id)
{
	new on[4];
	if (g_msg_plate <= 0 || !h9vgui_supported(id))
	{
		return false;
	}
	h9_uinfo_get(id, "_h9arphud", on, charsmax(on));
	return str_to_num(on) >= 1;
}

look_down(id)
{
	g_look_ent[id] = 0;
	if (look_panel(id))
	{
		engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_plate, Float:{0.0, 0.0, 0.0}, id);
		write_byte(2);
		write_byte(3);
		message_end();
	}
}

/// The readout of a game without the plate: H9's notice with a bar, or text.
look_text(id, const name[], const cls[], hp, top, armour)
{
	new permille = clamp(hp * 1000 / top, 0, 1000), text[120];
	new n = formatex(text, charsmax(text), "%s^n%s^n%d HP", name, cls, hp);
	if (armour > 0)
	{
		formatex(text[n], charsmax(text) - n, "   %d AR", armour);
	}
	if (h9vgui_supported(id) && get_cvar_num("tsm_hover_plaque"))
	{
		h9vgui_notice_bar(id, "aim", text, permille, 0.45, permille >= 600 ? 96 : 236, permille >= 600 ? 200 : (permille >= 300 ? 204 : 96),
			permille >= 600 ? 120 : (permille >= 300 ? 84 : 96), -1.0, 0.56);
	}
	else
	{
		set_hudmessage(120, 220, 120, -1.0, 0.56, 0, 0.0, 0.4, 0.0, 0.0, 1);
		show_hudmessage(id, "%s", text);
	}
}

/// Seconds before he may shove again (h9_shovemod's cooldown); -1 when that plugin does not run.
shove_wait(id)
{
	new plugin = is_plugin_loaded("h9_shovemod.amxx", true);
	if (plugin < 0)
	{
		return -1;
	}
	new func = get_func_id("h9_shove_wait", plugin), ret = -1;
	if (func >= 0 && callfunc_begin_i(func, plugin) == 1)
	{
		callfunc_push_int(id);
		ret = callfunc_end();
	}
	return ret;
}

/// h9_shovemod's shove, on a player or on one of msscript's soldiers (which msscript moves itself).
shove(id, ent)
{
	new plugin = is_plugin_loaded("h9_shovemod.amxx", true);
	if (plugin < 0 || ent <= 0 || !pev_valid(ent) || (ent <= g_maxplayers && !is_user_alive(ent)))
	{
		return;
	}
	new func = get_func_id(ent <= g_maxplayers ? "ctx_shove" : "ctx_shove_npc", plugin);
	if (func >= 0 && callfunc_begin_i(func, plugin) == 1)
	{
		callfunc_push_int(id);
		callfunc_push_int(ent);
		callfunc_end();
	}
}

public st_menu_ctx(id, ent, kind)
{
	new side = st_side(id);
	new bool:cmdr = st_is_commander(id);
	switch (kind)
	{
		case ST_CTX_PLAYER, ST_CTX_UNIT:
		{
			if (g_have_medpack && st_medpack_can_heal(id, ent))
			{
				new most = 0, note[SM_NOTE];
				new left = st_medpack_charges(id, most);
				formatex(note, charsmax(note), most > 0 ? "medpack %d/%d" : "medpack", left, most);
				add_row(g_self, STM_ON, "Heal", note, "", "heal", -1);
			}
			new wait = shove_wait(id);
			if (wait >= 0)
			{
				new note[SM_NOTE];
				if (wait > 0)
				{
					formatex(note, charsmax(note), "wait %ds", wait);
				}
				add_row(g_self, wait > 0 ? 0 : STM_ON, "Shove", note, "", "shove", -1);
			}
			if (cmdr && g_have_units)
			{
				new s, order, groups, Float:pt[3];
				if (st_unit_info(ent, s, order, pt, groups) && s == side)
				{
					add_row(g_self, STM_ON, "Follow me", "", "", "ord7", -1);
					add_row(g_self, STM_ON, "Hold here", "", "", "ord6", -1);
					add_row(g_self, STM_ON, "Defend this spot", "", "", "ord5", -1);
					add_row(g_self, STM_ON, "Release", "own ideas", "", "ord11", -1);
				}
			}
		}
		case ST_CTX_VEHICLE, ST_CTX_TRUCK:
		{
			vehicle_rows(id, ent, side);
		}
		case ST_CTX_NEARBY:
		{
			near_rows(id);
		}
		case ST_CTX_ZONE:
		{
			if (cmdr)
			{
				add_row(g_self, STM_ON, "Mark: attack here", "", "", "mark1", -1);
				add_row(g_self, STM_ON, "Mark: defend here", "", "", "mark3", -1);
				add_row(g_self, STM_ON, "Mark: rally here", "", "", "mark5", -1);
			}
		}
	}
	if (kind == ST_CTX_BUILDING && tower_gun(ent))
	{
		add_row(g_self, STM_ON, "Take the gun", "tap E", "", "towergun", -1);
	}
	if (kind == ST_CTX_TRUCK || kind == ST_CTX_BUILDING)
	{
		add_row(g_self, STM_ON, "Strategy menu", "M", "", "window", -1);
	}
}

vehicle_rows(id, ent, side)
{
	if (!g_have_veh)
	{
		return;
	}
	new h = st_vehicle_of(ent);
	new vent, type, vside, bool:alive, crew, Float:hp, Float:maxhp;
	if (!h || !st_vehicle_info(h, vent, type, vside, alive, crew, hp, maxhp) || !alive)
	{
		return;
	}
	if (vside && vside != side)
	{
		add_row(g_self, 0, "Board", "The enemy's vehicle", "", "", -1);
		return;
	}
	new seats = (type >= 1 && type < sizeof g_seats) ? g_seats[type] : 0;
	new passengers = 0, free_pass = 0, first_pass = 0, take_pass = 0, take_name[32], bots = 0;
	new bool:taking = get_cvar_num("st_veh_take_bot_seat") != 0;
	for (new s = 1; s <= seats; s++)
	{
		new bool:taken = (crew & (1 << (s - 1))) != 0;
		new action[8];
		formatex(action, charsmax(action), "seat%d", s);
		new holder[32];
		if (taken && taking && seat_of_a_bot(ent, s, holder, charsmax(holder)))
		{
			bots++;
			if (s > 2)
			{
				passengers++;
				if (!take_pass)
				{
					take_pass = s;
					copy(take_name, charsmax(take_name), holder);
				}
				continue;
			}
			if (!(s == 1 && type == ST_VEH_TRUCK && !st_is_commander(id)))
			{
				new note[SM_NOTE];
				formatex(note, charsmax(note), "Take over from %s", holder);
				formatex(action, charsmax(action), "take%d", s);
				add_row(g_self, STM_ON, s == 1 ? "Drive" : "Gunner", note, "", action, -1);
				continue;
			}
		}
		if (s == 1)
		{
			new bool:mine = !(type == ST_VEH_TRUCK && !st_is_commander(id));
			add_row(g_self, (taken || !mine) ? 0 : STM_ON, "Drive", taken ? "Taken" : (mine ? "seat free" : "Only the commander"), "", action, -1);
		}
		else if (s == 2)
		{
			add_row(g_self, taken ? 0 : STM_ON, "Gunner", taken ? "Taken" : "seat free", "", action, -1);
		}
		else
		{
			passengers++;
			if (!taken)
			{
				free_pass++;
				if (!first_pass)
				{
					first_pass = s;
				}
			}
		}
	}
	if (passengers)
	{
		new note[SM_NOTE], action[8];
		formatex(note, charsmax(note), free_pass ? "%d of %d free" : "Full", free_pass, passengers);
		formatex(action, charsmax(action), "seat%d", first_pass);
		new on = free_pass ? STM_ON : 0;
		if (!free_pass && take_pass)
		{
			formatex(note, charsmax(note), "Take over from %s", take_name);
			formatex(action, charsmax(action), "take%d", take_pass);
			on = STM_ON;
		}
		add_row(g_self, on, type == ST_VEH_TANK ? "Second gun" : "Passenger", note, "", action, -1);
	}
	if (bots)
	{
		add_row(g_self, STM_ON, "Put the bots out", "", "", "botsout", -1);
	}
	if (type != ST_VEH_WALKER && get_cvar_num("st_veh_call") && St_SeatsWanted(seats, crew) > 0)
	{
		add_row(g_self, STM_ON, "Call a crew", "", "", "crew", -1);
	}
}

/// Whether a bot or a soldier holds a seat, and its name for the row.
bool:seat_of_a_bot(ent, seat, name[], len)
{
	new p = st_seat_holder(ent, seat);
	if (p < 0)
	{
		copy(name, len, "a soldier");
		return true;
	}
	if (p > 0 && is_user_bot(p))
	{
		get_user_name(p, name, len);
		return true;
	}
	return false;
}

/* ---- the context menu: what the use key is on ------------------------------------------------------------------------------- */

/// What the player's crosshair is on, within reach: the kind (ST_CTX_*, 0 nothing of Strategy's) with its entity and its node or zone.
aim_target(id, &ent, &place)
{
	ent = 0;
	place = 0;
	new side = st_side(id);
	new Float:range = get_pcvar_float(g_cv_range);
	new Float:eye[3], Float:ofs[3], Float:ang[3], Float:dir[3], Float:end[3], Float:hit[3];
	pev(id, pev_origin, eye);
	pev(id, pev_view_ofs, ofs);
	eye[0] += ofs[0];
	eye[1] += ofs[1];
	eye[2] += ofs[2];
	pev(id, pev_v_angle, ang);
	engfunc(EngFunc_MakeVectors, ang);
	global_get(glb_v_forward, dir);
	end[0] = eye[0] + dir[0] * range;
	end[1] = eye[1] + dir[1] * range;
	end[2] = eye[2] + dir[2] * range;
	new tr = create_tr2();
	engfunc(EngFunc_TraceLine, eye, end, 0, id, tr);
	new e = get_tr2(tr, TR_pHit);
	get_tr2(tr, TR_vecEndPos, hit);
	free_tr2(tr);
	if (e > 0 && pev_valid(e))
	{
		new cls[32];
		pev(e, pev_classname, cls, charsmax(cls));
		if (equal(cls, "h9_veh_shell"))
		{
			e = pev(e, pev_owner);
			pev(e, pev_classname, cls, charsmax(cls));
		}
		if (e >= 1 && e <= g_maxplayers)
		{
			if (is_user_alive(e) && st_side(e) == side)
			{
				ent = e;
				return ST_CTX_PLAYER;
			}
			return 0;
		}
		if (equal(cls, "h9_veh_", 7))
		{
			ent = e;
			if (pev(e, pev_iuser3))
			{
				return 0;   // a wreck
			}
			return (side >= 1 && e == st_truck_ent(side)) ? ST_CTX_TRUCK : ST_CTX_VEHICLE;
		}
		if (equal(cls, "h9_tower_man"))   // the man at an MG Tower's gun: the tower's
		{
			e = pev(e, pev_owner);
			if (!pev_valid(e))
			{
				return 0;
			}
			pev(e, pev_classname, cls, charsmax(cls));
		}
		if ((equal(cls, "st_building") || equal(cls, "turret") || (equal(cls, "transporter") && pev(e, pev_iuser1) == ST_KIND_PAD)) && pev(e, pev_team) == side)
		{
			ent = e;
			new bstate = pev(e, pev_iuser2);
			if (bstate == ST_BSTATE_WRECK)
			{
				return 0;
			}
			if (pev(e, pev_iuser1) == ST_KIND_TRUCK)
			{
				return ST_CTX_TRUCK;
			}
			return bstate == ST_BSTATE_FRAME ? ST_CTX_FRAME : ST_CTX_BUILDING;
		}
		if (pev(e, pev_flags) & FL_MONSTER)
		{
			new s, order, groups, Float:pt[3];
			if (g_have_units && st_unit_info(e, s, order, pt, groups) && s == side)
			{
				ent = e;
				return ST_CTX_UNIT;
			}
			return 0;
		}
	}
	// the aim's slack: a teammate or a unit the line of sight passes close by, then a vehicle the game would board on this press
	new kind = aim_body(id, side, eye, dir, range, ent);
	if (kind)
	{
		return kind;
	}
	kind = aim_vehicle(id, side, eye, dir, ent);
	if (kind)
	{
		return kind;
	}
	// a node near the point the eye met
	new nodes = st_node_count();
	for (new n = 1; n <= nodes; n++)
	{
		new Float:org[3], Float:rich, zone, home, name[4];
		if (st_node_info(n, org, rich, zone, home, name, charsmax(name)) && get_distance_f(org, hit) <= 160.0)
		{
			place = n;
			return ST_CTX_NODE;
		}
	}
	// open ground: the zone he stands in
	new Float:me[3];
	pev(id, pev_origin, me);
	new zones = st_zone_count();
	for (new z = 1; z <= zones; z++)
	{
		new zname[32], Float:org[3], Float:radius, Float:height, base, start;
		if (!st_zone_info(z, zname, charsmax(zname), org, radius, height, base, start))
		{
			continue;
		}
		new Float:dx = me[0] - org[0], Float:dy = me[1] - org[1];
		if (dx * dx + dy * dy <= radius * radius && floatabs(me[2] - org[2]) <= floatmax(height, 192.0))
		{
			place = z;
			return ST_CTX_ZONE;
		}
	}
	return 0;
}

/// Nothing of Strategy's right under the crosshair: a living teammate or a unit of the side whose body the line of sight passes within
/// SM_AIM_SLACK of (the nearest along it, in reach, with nothing solid between). A man is narrow, and one who moves takes the crosshair
/// off him between the look and the press: the trace alone missed them often.
aim_body(id, side, const Float:eye[3], const Float:dir[3], Float:range, &ent)
{
	if (side < 1)
	{
		return 0;
	}
	new best = 0, bestKind = 0, Float:bestT = range + 1.0;
	new e = 0;
	while ((e = st_sphere_next(e, eye, range + 40.0)) > 0)
	{
		if (e == id || !pev_valid(e))
		{
			continue;
		}
		new kind = 0;
		if (e <= g_maxplayers)
		{
			if (is_user_alive(e) && st_side(e) == side && pev(e, pev_owner) <= 0)
			{
				kind = ST_CTX_PLAYER;
			}
		}
		else if (g_have_units && (pev(e, pev_flags) & FL_MONSTER) && pev(e, pev_deadflag) == DEAD_NO)
		{
			new s, order, groups, Float:pt[3];
			if (st_unit_info(e, s, order, pt, groups) && s == side)
			{
				kind = ST_CTX_UNIT;
			}
		}
		if (!kind)
		{
			continue;
		}
		// the body as three points up its middle: the hips, the chest, the head
		new Float:mins[3], Float:maxs[3];
		pev(e, pev_absmin, mins);
		pev(e, pev_absmax, maxs);
		for (new k = 0; k < 3; k++)
		{
			new Float:p[3], Float:off[3];
			p[0] = (mins[0] + maxs[0]) * 0.5;
			p[1] = (mins[1] + maxs[1]) * 0.5;
			p[2] = mins[2] + (maxs[2] - mins[2]) * (0.35 + 0.25 * float(k));
			off[0] = p[0] - eye[0];
			off[1] = p[1] - eye[1];
			off[2] = p[2] - eye[2];
			new Float:t = off[0] * dir[0] + off[1] * dir[1] + off[2] * dir[2];
			if (t <= 0.0 || t > range || t >= bestT)
			{
				continue;
			}
			new Float:px = off[0] - dir[0] * t, Float:py = off[1] - dir[1] * t, Float:pz = off[2] - dir[2] * t;
			if (px * px + py * py + pz * pz > SM_AIM_SLACK * SM_AIM_SLACK)
			{
				continue;
			}
			new tr = create_tr2();
			engfunc(EngFunc_TraceLine, eye, p, IGNORE_MONSTERS, id, tr);
			new Float:frac;
			get_tr2(tr, TR_flFraction, frac);
			free_tr2(tr);
			if (frac < 1.0)
			{
				continue;   // a wall between
			}
			best = e;
			bestKind = kind;
			bestT = t;
		}
	}
	ent = best;
	return bestKind;
}

/// A vehicle the game itself would board on this press (reTS dlls\player.cpp, PlayerUse: within SM_USE_RADIUS of the player, the nearest
/// corner of its box inside SM_USE_DOT of where he looks), when the crosshair is not on it. A press the game turns into boarding must be
/// held back like one on the vehicle, or a hold for its menu boarded it instead (the first in-game pictures: the artillery).
aim_vehicle(id, side, const Float:eye[3], const Float:dir[3], &ent)
{
	new Float:me[3];
	pev(id, pev_origin, me);
	new best = 0, Float:bestDot = SM_USE_DOT;
	new e = g_maxplayers;
	while ((e = st_sphere_next(e, me, SM_USE_RADIUS)) > 0)
	{
		if (!pev_valid(e))
		{
			continue;
		}
		new cls[32];
		pev(e, pev_classname, cls, charsmax(cls));
		if (!equal(cls, "h9_veh_", 7) || equal(cls, "h9_veh_shell") || equal(cls, "h9_veh_artyshell") || pev(e, pev_iuser3))
		{
			continue;   // not a vehicle, or a wreck
		}
		new Float:mins[3], Float:maxs[3], Float:los[3], Float:len = 0.0;
		pev(e, pev_absmin, mins);
		pev(e, pev_absmax, maxs);
		for (new k = 0; k < 3; k++)
		{
			new Float:half = (maxs[k] - mins[k]) * 0.5;
			new Float:v = mins[k] + half - eye[k];
			// UTIL_ClampVectorToBox: the box's nearest corner, not its middle
			if (v > half)
			{
				v -= half;
			}
			else if (v < -half)
			{
				v += half;
			}
			else
			{
				v = 0.0;
			}
			los[k] = v;
			len += v * v;
		}
		len = floatsqroot(len);
		if (len < 0.001)
		{
			best = e;   // the eye is inside its box
			break;
		}
		new Float:dot = (los[0] * dir[0] + los[1] * dir[1] + los[2] * dir[2]) / len;
		if (dot > bestDot)
		{
			best = e;
			bestDot = dot;
		}
	}
	if (!best)
	{
		return 0;
	}
	ent = best;
	return (side >= 1 && best == st_truck_ent(side)) ? ST_CTX_TRUCK : ST_CTX_VEHICLE;
}

/// Whether a press of E on this kind is held back from the game until it is known to be a tap.
bool:withheld_kind(kind)
{
	return kind == ST_CTX_VEHICLE || kind == ST_CTX_TRUCK || kind == ST_CTX_ZONE;
}

/// Whether this is a finished MG Tower or Anti-Tank Gun with a man at its gun (mp.dll's h9_tower_man): a tap of E takes the gun, a hold is the menu's, or the
/// repair's while the tower is damaged (st_build's mark in its pev fuser3).
bool:tower_gun(ent)
{
	if (!pev_valid(ent) || pev(ent, pev_iuser2) != ST_BSTATE_DONE)
	{
		return false;
	}
	new kind = pev(ent, pev_iuser1);
	if (!(kind == ST_KIND_TOWER && get_cvar_num("st_tower_man")) && !(kind == ST_KIND_ATGUN && cvar_exists("st_atgun_man") && get_cvar_num("st_atgun_man") >= 2))
	{
		return false;
	}
	new m = g_maxplayers;
	while ((m = engfunc(EngFunc_FindEntityByString, m, "classname", "h9_tower_man")) > 0)
	{
		if (pev(m, pev_owner) == ent)
		{
			return true;
		}
	}
	return false;
}

/// Whether he stands at a tower's gun himself: the use key is the game's (it gets him down).
bool:at_tower_gun(id)
{
	return pev(id, pev_movetype) == MOVETYPE_NONE && pev(id, pev_solid) == SOLID_NOT;
}

/// Whether a tap of E opens the menu (holding it is the game's: building, repairing).
bool:tap_kind(kind)
{
	return kind == ST_CTX_PLAYER || kind == ST_CTX_UNIT || kind == ST_CTX_BUILDING || kind == ST_CTX_FRAME || kind == ST_CTX_NODE;
}

/// Whether any press of E opens the menu, a tap or a hold of any length: a teammate or a unit, where holding E is nothing of the game's. A
/// hold opens it at st_menu_hold as a vehicle's does; a press let go sooner opens it as it is let go, however long past st_menu_tap.
bool:any_press_kind(kind)
{
	return kind == ST_CTX_PLAYER || kind == ST_CTX_UNIT;
}

public fw_cmdstart(id, uc, seed)
{
	if (id < 1 || id >= SM_SLOTS || !get_pcvar_num(g_cv_ctx) || !active() || is_user_bot(id))
	{
		return FMRES_IGNORED;
	}
	new buttons = get_uc(uc, UC_Buttons);
	new pressed = buttons & ~g_old_buttons[id];
	new released = g_old_buttons[id] & ~buttons;
	g_old_buttons[id] = buttons;
	new Float:now = get_gametime();

	// in a seat, in the command view, dead, or a game without the menu: the use key is the game's
	if (!g_ctx_ok[id] || !is_user_alive(id) || pev(id, pev_owner) > 0 || at_tower_gun(id) || st_in_command_view(id))
	{
		g_withheld[id] = false;
		g_press_at[id] = 0.0;
		return FMRES_IGNORED;
	}

	if (pressed & SM_IN_USE)
	{
		g_press_done[id] = false;
		g_withheld[id] = false;
		g_press_at[id] = 0.0;
		// a context menu already up does not stop a new press from being looked at: E on another thing opens that one's (ctx_open
		// replaces it), and a hold on a vehicle is still held back. With one up the press went to the game, and a hold for the
		// artillery's menu boarded it (the second after-run, 2026-12-19)
		if (g_mode[id] == MODE_NONE || g_mode[id] == MODE_CTX)
		{
			new ent, place;
			new kind = aim_target(id, ent, place);
			if (kind)
			{
				g_press_at[id] = now;
				g_press_ent[id] = ent;
				g_press_kind[id] = kind;
				g_press_place[id] = place;
				g_withheld[id] = withheld_kind(kind) || (kind == ST_CTX_BUILDING && tower_gun(ent));
			}
		}
	}

	if (g_press_at[id] > 0.0 && (buttons & SM_IN_USE) && !g_press_done[id])
	{
		// held long enough on a vehicle, the truck or open ground (or a teammate, a unit): its menu
		if ((g_withheld[id] || any_press_kind(g_press_kind[id])) && now - g_press_at[id] >= get_pcvar_float(g_cv_hold))
		{
			new Float:hurt = 0.0;
			if (g_press_kind[id] == ST_CTX_BUILDING && pev_valid(g_press_ent[id]))
			{
				pev(g_press_ent[id], pev_fuser3, hurt);
			}
			if (hurt > 0.0)
			{
				g_withheld[id] = false;   // held on a damaged tower: the repair's, from here on
				g_press_at[id] = 0.0;
				return FMRES_IGNORED;
			}
			g_press_done[id] = true;
			ctx_open(id, g_press_kind[id], g_press_ent[id], g_press_place[id]);
		}
	}

	if (released & SM_IN_USE)
	{
		new Float:held = now - g_press_at[id];
		if (g_press_at[id] > 0.0 && !g_press_done[id])
		{
			if (g_withheld[id])
			{
				// a tap: the game gets its press now (boarding, the commander's view at the truck), and the release on the next command
				g_withheld[id] = false;
				g_press_at[id] = 0.0;
				set_uc(uc, UC_Buttons, buttons | SM_IN_USE);
				g_old_buttons[id] = buttons | SM_IN_USE;
				return FMRES_IGNORED;
			}
			if (any_press_kind(g_press_kind[id]) || (tap_kind(g_press_kind[id]) && held < get_pcvar_float(g_cv_tap)))
			{
				ctx_open(id, g_press_kind[id], g_press_ent[id], g_press_place[id]);
			}
		}
		g_withheld[id] = false;
		g_press_at[id] = 0.0;
		g_press_done[id] = false;
	}

	if ((g_withheld[id] || g_press_done[id]) && (buttons & SM_IN_USE))
	{
		set_uc(uc, UC_Buttons, buttons & ~SM_IN_USE);
	}
	return FMRES_IGNORED;
}

ctx_open(id, kind, ent, place)
{
	if (g_mode[id] == MODE_TAB)
	{
		tab_close(id, true);
	}
	g_ctx_kind[id] = kind;
	g_ctx_ent[id] = ent;
	g_ctx_place[id] = place;
	g_armed[id] = -1;
	g_serial[id] = next_serial(g_serial[id]);
	g_mode[id] = MODE_CTX;
	g_sig_rows[id] = g_sig_keys[id] = 0;
	if (!ctx_send(id, true))
	{
		// nothing to offer: the press was a plain one after all
		g_mode[id] = MODE_NONE;
	}
}

/// Every half second while a context menu is up: still there, still near, and what it offers now.
ctx_refresh(id)
{
	if (!is_user_alive(id))
	{
		ctx_close(id, CTXC_DIED);
		return;
	}
	new ent = g_ctx_ent[id];
	new kind = g_ctx_kind[id];
	if (ent > 0)
	{
		if (!pev_valid(ent) || (ent <= g_maxplayers && !is_user_alive(ent)) || (kind == ST_CTX_UNIT && ent > g_maxplayers && pev(ent, pev_deadflag) != DEAD_NO) || (kind >= ST_CTX_BUILDING && kind <= ST_CTX_FRAME && pev(ent, pev_iuser2) == ST_BSTATE_WRECK))
		{
			ctx_close(id, CTXC_TARGET);
			return;
		}
		new Float:a[3], Float:b[3];
		pev(id, pev_origin, a);
		pev(ent, pev_origin, b);
		if (get_distance_f(a, b) > get_pcvar_float(g_cv_range) + 400.0)
		{
			ctx_close(id, CTXC_FAR);
			return;
		}
		// a frame finished while the menu was up is a building now
		if (kind == ST_CTX_FRAME && pev(ent, pev_iuser2) == ST_BSTATE_DONE)
		{
			g_ctx_kind[id] = ST_CTX_BUILDING;
		}
	}
	if (g_armed[id] >= 0 && get_gametime() > g_armed_until[id])
	{
		g_armed[id] = -1;
	}
	if (!ctx_send(id, false))
	{
		ctx_close(id, CTXC_SERVER);
	}
}

/* ---- NEARBY AI: orders to the side's own bots and soldiers near a player, on a key of its own (st_nearby) ------------- */

/// st_nearby / say .ai: the NEARBY AI menu, on foot or from a vehicle's seat; the same again closes it.
public cmd_nearby(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (!human(id) || !is_user_alive(id))
	{
		return PLUGIN_HANDLED;
	}
	new side = st_side(id);
	if (!St_IsSide(side))
	{
		return PLUGIN_HANDLED;
	}
	if (g_mode[id] == MODE_CTX && g_ctx_kind[id] == ST_CTX_NEARBY)
	{
		ctx_close(id, CTXC_DONE);
		return PLUGIN_HANDLED;
	}
	if (g_mode[id] == MODE_CTX)
	{
		ctx_close(id, CTXC_SERVER);
	}
	ctx_open(id, ST_CTX_NEARBY, 0, 0);
	return PLUGIN_HANDLED;
}

/// The vehicle of his side he means: the one he sits in, else the one he looks at, else the nearest within 260 units.
near_vehicle(id)
{
	if (!g_have_veh)
	{
		return 0;
	}
	new seat, ent = st_vehicle_seat(id, seat);
	if (ent)
	{
		return ent;
	}
	new body;
	get_user_aiming(id, ent, body, 512);
	if (ent > g_maxplayers && pev_valid(ent) && st_vehicle_of(ent) && pev(ent, pev_team) == st_side(id))
	{
		return ent;
	}
	new list[32], n = st_vehicle_list(st_side(id), list, sizeof list);
	new best = 0, Float:bestd = 260.0, Float:me[3], Float:at[3];
	pev(id, pev_origin, me);
	for (new i = 0; i < n; i++)
	{
		pev(list[i], pev_origin, at);
		new Float:d = get_distance_f(me, at);
		if (d < bestd)
		{
			bestd = d;
			best = list[i];
		}
	}
	return best;
}

/// The free seats behind the wheel of a vehicle, -1 for none there.
near_free_seats(ent)
{
	new h = ent ? st_vehicle_of(ent) : 0;
	new vent, type, side, bool:alive, crew, Float:hp, Float:maxhp;
	if (!h || !st_vehicle_info(h, vent, type, side, alive, crew, hp, maxhp) || !alive || type < 1 || type >= sizeof g_seats)
	{
		return -1;
	}
	new n = 0;
	for (new s = 2; s <= g_seats[type]; s++)
	{
		if (!(crew & (1 << (s - 1))))
		{
			n++;
		}
	}
	return n;
}

/// The menu's head and rows (st_menu_ctx).
near_rows(id)
{
	if (!g_have_near)
	{
		add_row(g_self, 0, "Nearby AI", "Not on this server", "", "", -1);
		return;
	}
	new mine = 0, bots = 0;
	new count = st_near_count(id, mine, bots);
	new soldiers = max(count - bots, 0);
	if (count > 0)
	{
		formatex(g_title, charsmax(g_title), "NEARBY AI");
		formatex(g_sub, charsmax(g_sub), "%d soldier%s, %d bot%s", soldiers, soldiers == 1 ? "" : "s", bots, bots == 1 ? "" : "s");
	}
	else
	{
		copy(g_title, charsmax(g_title), "NEARBY AI");
		copy(g_sub, charsmax(g_sub), "nobody near would come");
	}

	new veh = near_vehicle(id), free = near_free_seats(veh);
	new note[SM_NOTE], bool:some = count > 0 || mine > 0;
	if (free > 0)
	{
		formatex(note, charsmax(note), count > 0 ? "free seats: %d" : "nobody near", free);
	}
	else
	{
		copy(note, charsmax(note), free == 0 ? "no free seat" : "no vehicle of yours near");
	}
	add_row(g_self, (free > 0 && count > 0) ? STM_ON : 0, "Get in my vehicle", note, "", "near5", -1);
	add_row(g_self, some ? STM_ON : 0, "Follow me", some ? "" : "nobody near", "", "near1", -1);
	add_row(g_self, some ? STM_ON : 0, "Hold here", some ? "" : "nobody near", "", "near2", -1);
	add_row(g_self, some ? STM_ON : 0, "Attack what I look at", some ? "" : "nobody near", "", "near3", -1);
	add_row(g_self, some ? STM_ON : 0, "Help build", some ? "nearest unfinished" : "nobody near", "", "near4", -1);
	add_row(g_self, veh ? STM_ON : 0, "All out of my vehicle", veh ? "" : "no vehicle of yours near", "", "near6", -1);
	add_row(g_self, mine > 0 ? STM_ON : 0, "Back to the commander", mine > 0 ? "" : "none follows you", "", "near7", -1);
}

/// A row chosen: the order, then one line that says who takes it or why nobody does.
near_order(id, what)
{
	new why[96], bots = 0, bool:was[33];
	for (new p = 1; what == 5 && g_have_busy && p <= g_maxplayers && p <= 32; p++)
	{
		was[p] = is_user_connected(p) && is_user_bot(p) && st_seat_busy(p);
	}
	new n = (g_have_near && what >= 1 && what <= 7) ? st_near_order(id, what, why, charsmax(why), bots) : 0;
	ctx_close(id, CTXC_DONE);
	if (n <= 0)
	{
		if (!why[0])
		{
			copy(why, charsmax(why), "Nobody near you can do that.");
		}
		st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Nearby AI", "near", "%s", why);
		return;
	}
	new soldiers = max(n - bots, 0), who[48], len = 0;
	who[0] = EOS;
	if (soldiers > 0)
	{
		len = formatex(who, charsmax(who), "%d soldier%s", soldiers, soldiers == 1 ? "" : "s");
	}
	if (bots > 0)
	{
		formatex(who[len], charsmax(who) - len, "%s%d bot%s", len ? ", " : "", bots, bots == 1 ? "" : "s");
	}
	if (what == 5 && g_have_busy && bots > 0)
	{
		coming_line(id, n, soldiers, was);
		return;
	}
	static const does[][] = { "", "follow you", "hold here", "attack", "will help build", "are coming", "got out", "go back to the commander" };
	static const one[][]  = { "", "follows you", "holds here", "attacks", "will help build", "is coming", "got out", "goes back to the commander" };
	st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Nearby AI", "near", "%d %s: %s", n, n == 1 ? one[what] : does[what], who);
}

/// Who comes to the vehicle: the bots called just now by name (three at most), then how many soldiers.
coming_line(id, n, soldiers, const bool:was[])
{
	new text[96], name[16], len = 0, named = 0, more = 0;
	for (new p = 1; p <= g_maxplayers && p <= 32; p++)
	{
		if (was[p] || !is_user_connected(p) || !is_user_bot(p) || st_side(p) != st_side(id) || !st_seat_busy(p))
		{
			continue;
		}
		if (named >= 3)
		{
			more++;
			continue;
		}
		get_user_name(p, name, charsmax(name));
		len += formatex(text[len], charsmax(text) - len, "%s%s", len ? ", " : "", name);
		named++;
	}
	if (more)
	{
		len += formatex(text[len], charsmax(text) - len, " +%d", more);
	}
	if (soldiers > 0)
	{
		formatex(text[len], charsmax(text) - len, "%s%d soldier%s", len ? ", " : "", soldiers, soldiers == 1 ? "" : "s");
	}
	st_notify(id, ST_NK_SQUAD, ST_NF_PERSONAL, 0, "Nearby AI", "near", "%d coming: %s", n, text);
}

/// The first time a person sits in a vehicle with a free seat on a map: what calls the AI into it.
public task_near_tell()
{
	if (!active() || !g_have_near || !g_have_veh)
	{
		return;
	}
	for (new id = 1; id <= g_maxplayers && id < SM_SLOTS; id++)
	{
		if (g_near_told[id] || !is_user_connected(id) || !is_user_alive(id) || is_user_bot(id))
		{
			continue;
		}
		new seat, ent = st_vehicle_seat(id, seat);
		if (ent && near_free_seats(ent) > 0)
		{
			g_near_told[id] = true;
			// a game of _h9stn 3 or more fills {key:..} with the player's own key (F4 without one); an older one gets the chat form
			new v[8];
			h9_uinfo_get(id, "_h9stn", v, charsmax(v));
			st_notify(id, ST_NK_VEHICLE, ST_NF_PERSONAL, 0, "Nearby AI", "near", "%s: call nearby AI into your vehicle.",
				str_to_num(v) >= 3 ? "{key:st_nearby|say .ai}" : "say .ai");
		}
	}
}

/// Builds the context menu and sends it when it changed. 0 when it offers nothing at all.
ctx_send(id, bool:force)
{
	new kind = g_ctx_kind[id], ent = g_ctx_ent[id];
	default_title(id, kind, ent);
	build_begin();
	new ret;
	ExecuteForward(g_fw_ctx, ret, id, ent, kind);
	new offered = g_bn;
	g_building = false;
	if (offered == 0)
	{
		return 0;
	}
	// the confirm row asked again says so
	if (g_armed[id] >= 0 && g_armed[id] < g_bn)
	{
		copy(g_bnote[g_armed[id]], SM_NOTE - 1, "again to confirm");
		g_bflags[g_armed[id]] |= STM_RED;
	}
	new sig_keys = sig_actions(kind * 17 + ent);
	new sig_rows = sig_words(0);
	sig_rows = sig_str(sig_rows, g_title);
	sig_rows = sig_str(sig_rows, g_sub);
	if (!force && sig_keys == g_sig_keys[id] && sig_rows == g_sig_rows[id])
	{
		return 1;
	}
	new bool:same = !force && sig_keys == g_sig_keys[id];
	if (!same && !force)
	{
		g_serial[id] = next_serial(g_serial[id]);
		g_armed[id] = -1;
	}
	keep_rows(id);
	g_sig_keys[id] = sig_keys;
	g_sig_rows[id] = sig_rows;

	msg_begin(id, g_msg_ctx);
	write_byte(CTX_OPEN);
	write_byte(g_serial[id]);
	write_byte(same ? 1 : 0);
	write_byte(0);
	write_byte(g_bn);
	write_string(g_title);
	write_string(g_sub);
	message_end();
	new i = 0, key = 0;
	while (i < g_bn)
	{
		new size = 4, cnt = 0;
		while (i + cnt < g_bn)
		{
			new row = 2 + min(strlen(g_blabel[i + cnt]), 23) + 1 + min(strlen(g_bnote[i + cnt]), 33) + 1;
			if (cnt > 0 && size + row > SM_MSG)
			{
				break;
			}
			size += row;
			cnt++;
		}
		msg_begin(id, g_msg_ctx);
		write_byte(CTX_ROWS);
		write_byte(g_serial[id]);
		write_byte(i);
		write_byte(cnt);
		for (new k = i; k < i + cnt; k++)
		{
			new label[24], note[34];
			copy(label, charsmax(label), g_blabel[k]);
			copy(note, charsmax(note), g_bnote[k]);
			write_byte(g_bflags[k] & 15);
			// a line to read (off, nothing to choose) takes no number key
			new bool:line = !(g_bflags[k] & STM_ON) && !g_baction[k][0];
			key += line ? 0 : 1;
			write_byte(line || key > 10 ? 0 : key);
			write_string(label);
			write_string(note);
		}
		message_end();
		i += cnt;
	}
	return 1;
}

/// The heading st_menu gives a context menu before the plugins name it better.
default_title(id, kind, ent)
{
	g_title[0] = EOS;
	g_sub[0] = EOS;
	switch (kind)
	{
		case ST_CTX_PLAYER, ST_CTX_UNIT:
		{
			if (ent >= 1 && ent <= g_maxplayers)
			{
				get_user_name(ent, g_title, charsmax(g_title));
				formatex(g_sub, charsmax(g_sub), "%d HP%s", get_user_health(ent), is_user_bot(ent) ? "  AI" : "");
			}
			else
			{
				copy(g_title, charsmax(g_title), "Soldier  AI");
				formatex(g_sub, charsmax(g_sub), "%d HP", floatround(entity_health(ent)));
			}
		}
		case ST_CTX_VEHICLE, ST_CTX_TRUCK:
		{
			new type = pev(ent, pev_iuser1);
			copy(g_title, charsmax(g_title), g_type_name[(type >= 1 && type < sizeof g_type_name) ? type : 0]);
			formatex(g_sub, charsmax(g_sub), "%s  %d/%d", g_side_name[clamp(pev(ent, pev_team), 0, St_Sides())], floatround(entity_health(ent)),
				floatround(entity_max_health(ent)));
		}
		case ST_CTX_NODE:
		{
			new Float:org[3], Float:rich, zone, home, name[32];
			st_node_info(g_ctx_place[id], org, rich, zone, home, name, charsmax(name));
			formatex(g_title, charsmax(g_title), "Resource node %s", name);
			new owner = st_node_owner(g_ctx_place[id]);
			formatex(g_sub, charsmax(g_sub), "%s  rich %.1fx", owner == 0 ? "free" : (owner == st_side(id) ? "your refinery" : "enemy refinery"), rich);
		}
		case ST_CTX_ZONE:
		{
			new name[32], Float:org[3], Float:radius, Float:height, base, start;
			st_zone_info(g_ctx_place[id], name, charsmax(name), org, radius, height, base, start);
			copy(g_title, charsmax(g_title), name);
			new owner = st_zone_owner(g_ctx_place[id]), taker = st_zone_taker(g_ctx_place[id]);
			if (taker)
			{
				formatex(g_sub, charsmax(g_sub), "%s taking it  %d%%", g_side_name[clamp(taker, 0, St_Sides())], st_zone_progress(g_ctx_place[id]));
			}
			else
			{
				formatex(g_sub, charsmax(g_sub), "held by %s", owner ? g_side_name[clamp(owner, 0, St_Sides())] : "nobody");
			}
		}
		default:
		{
			copy(g_title, charsmax(g_title), "Strategy");
		}
	}
}

Float:entity_health(ent)
{
	new Float:h;
	pev(ent, pev_health, h);
	return h;
}

Float:entity_max_health(ent)
{
	new Float:h;
	pev(ent, pev_max_health, h);
	return h > 0.0 ? h : entity_health(ent);
}

ctx_note(id, level, const text[])
{
	if (g_mode[id] != MODE_CTX || g_msg_ctx <= 0)
	{
		return;
	}
	msg_begin(id, g_msg_ctx);
	write_byte(CTX_NOTE);
	write_byte(g_serial[id]);
	write_byte(level);
	write_string(text);
	message_end();
}

ctx_close(id, reason)
{
	if (g_mode[id] != MODE_CTX)
	{
		return;
	}
	if (is_user_connected(id) && g_msg_ctx > 0 && !is_user_bot(id))
	{
		msg_begin(id, g_msg_ctx);
		write_byte(CTX_CLOSE);
		write_byte(g_serial[id]);
		write_byte(reason);
		message_end();
	}
	g_mode[id] = MODE_NONE;
	g_n[id] = 0;
	g_armed[id] = -1;
}

/// h9ctx pick <serial> <row> | close <serial>: the ARP context menu's commands, ours only while one of ours is up.
public cmd_h9ctx(id)
{
	if (!human(id) || g_mode[id] != MODE_CTX)
	{
		return PLUGIN_CONTINUE;   // Apollo RP's, where it runs
	}
	if (!rate_ok(id))
	{
		return PLUGIN_HANDLED;
	}
	new what[8], a1[8], a2[8];
	read_argv(1, what, charsmax(what));
	read_argv(2, a1, charsmax(a1));
	read_argv(3, a2, charsmax(a2));
	if (str_to_num(a1) != g_serial[id])
	{
		return PLUGIN_HANDLED;   // an old menu's
	}
	if (equal(what, "close"))
	{
		g_mode[id] = MODE_NONE;
		g_n[id] = 0;
		return PLUGIN_HANDLED;
	}
	if (equal(what, "pick"))
	{
		choose(id, str_to_num(a2));
	}
	return PLUGIN_HANDLED;
}

/* ---- the menu for a game without the window ---------------------------------------------------------------------------------- */

fallback_menu(id)
{
	// st-window: fallback -- only after open_window refused (cmd_menu, the context menu's "window" row)
	new side = st_side(id);
	if (!St_IsSide(side))
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL | ST_NF_CENTRE, 0, "No side", "", "Join a side first.");
		return;
	}
	new bool:cmdr = st_is_commander(id);
	new text[512], len = 0, keys = (1 << 9), key = 1;
	len += formatex(text[len], charsmax(text) - len, "\yStrategy -- %s^n\d%d credits^n^n", g_side_name[side], st_pool_get(side));
	for (new t = 0; t < ST_TAB_MAP; t++)
	{
		if (t >= ST_TAB_CMDR && !cmdr)
		{
			break;
		}
		if (t == ST_TAB_SPAWN || t == ST_TAB_RAZE || t == ST_TAB_MAP)
		{
			continue;   // the kit window has the spawn; razing is at the aim (.raze)
		}
		g_fallback_tab[id][key] = t;
		len += formatex(text[len], charsmax(text) - len, "\w%d. %s^n", key, t == ST_TAB_LOADOUT ? "Kit and spawn" : g_tab_name[t]);
		keys |= (1 << (key - 1));
		key++;
	}
	len += formatex(text[len], charsmax(text) - len, "^n\w0. Close");
	h9vgui_show_menu(id, keys, text, -1, "ST Menu", "stmenu.main", "Strategy");
}

public menu_fallback(id, item)
{
	if (!active() || item < 0 || item > 8)
	{
		return PLUGIN_HANDLED;
	}
	switch (g_fallback_tab[id][item + 1])
	{
		case ST_TAB_LOADOUT: amxclient_cmd(id, "st_loadout_menu");
		case ST_TAB_TEAM: amxclient_cmd(id, "st_vote");
		case ST_TAB_BUILD: amxclient_cmd(id, "st_build");
		case ST_TAB_VEHICLES: amxclient_cmd(id, "st_factory");
		case ST_TAB_RESEARCH: amxclient_cmd(id, "st_research");
		case ST_TAB_UNITS: amxclient_cmd(id, "st_units_menu");
	}
	return PLUGIN_HANDLED;
}

/* ---- natives ------------------------------------------------------------------------------------------------------------------ */

public nat_open(plugin, params)
{
	new id = get_param(1);
	new tab = params >= 2 ? get_param(2) : -1;
	new page = params >= 3 ? get_param(3) : 0;
	if (!human(id))
	{
		return 0;
	}
	return open_window(id, tab, max(page, 0));
}

public bool:nat_has(plugin, params)
{
	new id = get_param(1);
	return active() && has_window(id);
}

public nat_row(plugin, params)
{
	if (!g_building)
	{
		return 0;
	}
	new label[SM_LABEL], note[SM_NOTE], tip[SM_TIP], action[SM_ACTION];
	get_string(2, label, charsmax(label));
	get_string(3, note, charsmax(note));
	get_string(4, tip, charsmax(tip));
	get_string(5, action, charsmax(action));
	add_row(plugin, get_param(1), label, note, tip, action, get_param(6));
	return 1;
}

public nat_verb(plugin, params)
{
	if (g_building && g_bn > 0 && g_bplugin[g_bn - 1] == plugin)
	{
		get_string(1, g_bverb[g_bn - 1], SM_VERB - 1);
	}
}

public nat_title(plugin, params)
{
	if (!g_building)
	{
		return 0;
	}
	get_string(1, g_title, charsmax(g_title));
	get_string(2, g_sub, charsmax(g_sub));
	return 1;
}

public nat_chip(plugin, params)
{
	if (!g_status)
	{
		return 0;
	}
	new label[SM_CHIP], value[SM_CHIP];
	get_string(2, label, charsmax(label));
	get_string(3, value, charsmax(value));
	chip(clamp(get_param(1), 0, 4), label, value);
	return 1;
}

public nat_alert(plugin, params)
{
	new tab = get_param(1);
	if (g_status && tab >= 0 && tab < ST_TABS)
	{
		g_alerts |= (1 << tab);
	}
	return 1;
}

public nat_page(plugin, params)
{
	new id = get_param(1);
	if (id == g_do_id)
	{
		g_next_page = max(get_param(2), 0);
		return 1;
	}
	if (id >= 1 && id < SM_SLOTS && g_mode[id] == MODE_TAB)
	{
		g_page[id] = max(get_param(2), 0);
		return 1;
	}
	return 0;
}

public nat_note(plugin, params)
{
	new id = get_param(1);
	if (!human(id))
	{
		return 0;
	}
	new text[80];
	vdformat(text, charsmax(text), 3, 4);
	w_note(id, get_param(2), text);
	return 1;
}

public nat_close(plugin, params)
{
	new id = get_param(1);
	if (id < 1 || id >= SM_SLOTS)
	{
		return 0;
	}
	if (g_mode[id] == MODE_TAB)
	{
		tab_close(id, true);
	}
	else if (g_mode[id] == MODE_CTX)
	{
		ctx_close(id, CTXC_DONE);
	}
	return 1;
}

public nat_ctx_place(plugin, params)
{
	new id = get_param(1);
	return (id >= 1 && id < SM_SLOTS && g_mode[id] == MODE_CTX) ? g_ctx_place[id] : 0;
}

/* ---- admin -------------------------------------------------------------------------------------------------------------------- */

public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	console_print(id, "[st_menu %s] active %d, wrist %d, medpack %d, units %d, vehicles %d", SM_BUILD, active() ? 1 : 0, g_claimed ? 1 : 0,
		g_have_medpack ? 1 : 0, g_have_units ? 1 : 0, g_have_veh ? 1 : 0);
	for (new i = 1; i < SM_SLOTS; i++)
	{
		if (!is_user_connected(i) || is_user_bot(i))
		{
			continue;
		}
		new name[32];
		get_user_name(i, name, charsmax(name));
		console_print(id, "  %-20s window %d  ctx %d  open %s  tab %d page %d  rows %d  target %d", name, window_proto(i), has_ctx(i) ? 1 : 0,
			g_mode[i] == MODE_TAB ? "window" : (g_mode[i] == MODE_CTX ? "context" : "-"), g_tab[i], g_page[i], g_n[i], g_ctx_ent[i]);
	}
	return PLUGIN_HANDLED;
}
