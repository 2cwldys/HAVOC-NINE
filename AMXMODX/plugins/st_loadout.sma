/*
 * st_loadout.sma -- STRATEGY's kits and spawn screen (milestone M1), on ts_strategy (include\st_api.inc).
 *
 * Only on a Strategy map (st_active): everywhere else every command and chat line passes on, nothing is blocked, nothing is
 * shown and nothing is stored. docs\STRATEGY.txt is the rules sheet; the section numbers below are its.
 *
 * THE BUY MENU (10.1). TS's equipment menu writes its purchases with the client commands tkw, tka, tki and cashala; on a
 * Strategy map they are refused (st_loadout_block_buy 1), whatever ts_matchmode's tsm_block_buy and tsm_loadoutrework say.
 * rst_cfg (the wash ts_matchmode runs at each arm) is left alone. Listed before ts_matchmode in plugins.ini so that the refusal
 * comes first.
 *
 * KITS (10.2, include\st_kits.inc). The eight siege classes of ts_matchmode.cfg (tsm_class1..8; the Mech, tsm_class9, is taken
 * out of the class list with tsm_class_rule -1) each have four slots: PRIMARY, SECONDARY, GADGET and ARMOUR. The first option of
 * each is today's class line and is always open; the others are opened by the side's research (st_research_done). Kits are
 * free. At each arm ts_matchmode asks for the weapons (tsm_loadout) and gets the kit's; the armour is set just after (tsm_armed).
 * The Engineer's sentry turret stays a class gadget (Q3); his other gadget, the ammo pack, refuses .turret. The other gadgets
 * (designator, demolition charges, radio) belong to the plugins that make them, which read st_kit_gadget.
 *
 * TOOLS OUTSIDE THE SLOTS (the owner's rule). Every player is also given the BUILD TOOL (st_tool_weapon), the commander and
 * every Combat Engineer the CONSTRUCTION KIT (st_kit_weapon), and every Medic the MEDPACK (st_medpack_weapon; its heals are
 * st_medic's, which an Armory's resupply refills: st_medpack_refill). They take no slot. Each cvar is a TS weapon id, "id:count"
 * for a count; empty (the default) gives nothing, until the weapons exist.
 *
 * A CHANGED KIT goes on at the next spawn; at once while the player stands at an Armory of his side, before the match is in
 * play, or within st_loadout_spawn_window seconds of his spawn (St_KitApplyNow). PICKING A CLASS (or kit options) works anywhere,
 * alive or dead, and is never refused for want of an Armory: it is saved and goes on at the next spawn (at once when he is dead).
 * The ARMORY is how a living player changes his loadout AT ONCE: standing at one of his side, a picked class goes on in place
 * (class_now: tsm_set_class, his class's health, the kit and its tools given again, the model asked again; nobody is killed or
 * respawned), as it does when he walks up to an Armory with a class picked. The class's speed, height and perks follow
 * tsm_class_of at once (ts_matchmode reads it every frame). Class caps: st_class_limits (10.5); the Officer's 0 there is one for
 * every 8 players of the biggest side, at most 4.
 *
 * STRATEGY'S OWN CLASS PICK, WITH THE MATCH MODE AS IT IS. ts_matchmode offers its siege class menu to anyone on a side with no
 * class of its record (the freeze, a late join, .class) and, under tsm_classchange 1, to anyone at all; it clears its record when a
 * match begins and when a side is picked again in warmup. On a Strategy map this plugin keeps the record set for every person here
 * (keep_classes, four times a second and at the round's start, before ts_matchmode offers its menu): the class he plays, else his
 * last (stored) where his side has room, else the Assault. It holds tsm_classchange at 0 for the map (put back at its end), and
 * answers .class itself (listed before ts_matchmode in plugins.ini) with the window, so the siege menu never opens; .ready in the
 * lobby is refused the same way (the lobby begins the match, docs\STRATEGY.txt 2.1). A class picked before the match is in play
 * goes on at once (class_now), as the siege menu's pick in the freeze did; one picked in the lobby goes on at the match's start.
 *
 * THE TOOLS ARE GIVEN HERE, after ts_matchmode's arm (tsm_armed, with the armour): its loadout takes weapon ids up to the launcher
 * (41), so the build tool, the construction kit and the medpack (47, 48, 49) are never in the spec this plugin answers. Whatever
 * he held stays in his hands (TS selects the last weapon given).
 *
 * THE WINDOW. One H9 VGUI menu (include\h9_vgui.inc: a panel on an H9 game, the same text menu on any other, one menucmd
 * handler for both), opened as a player joins a side (st_loadout_open_join), at death, at spawn (for st_loadout_spawn_window
 * seconds), with E on an Armory ("Change kit"), and on .loadout. Its rows: the class, the four slots, the spawn point, Ready. Each opens a list (the classes with their caps, the
 * slot's options with the research each needs, the side's spawn points), whose pick comes back to it.
 *
 * THE SPAWN PICKER (11.3). The side's spawn points (st_spawn_list: barracks, and radios and APCs once they exist), each named by
 * the zone it stands in or nearest to. The pick goes to the core with st_spawn_choose. A player who picks nothing respawns at the
 * default: his last pick while it is open, else the open point nearest the front (the nearest zone the side does not hold); a
 * pick that closes moves him to the open point nearest it, and he is told. With no point open: "no barracks: respawn blocked".
 *
 * STORAGE (10.1). A player's kit for each class and his last class are kept per server in the nvault "st_loadout", under his
 * h9_clientid (the havoc9.org account's id once linked), else a real authid; a player with neither has his kit for the visit
 * only. Bots are never stored. Kept st_loadout_days days from the last change. Nothing here reads or writes Apollo RP's or the
 * adventure's inventory.
 *
 * RESEARCH. Until the Research Lab's plugin owns research, this plugin keeps each side's finished research (st_research_set,
 * st_research_done; amx_st_research to test) and clears it at each new match. RANKING: st_class_played at each arm and
 * st_class_time (seconds alive in play per class), and a log line per player at the match's end.
 *
 * ARMORIES are read from the core's building table through st_building_info, which ts_strategy does not register yet: until it
 * does, no Armory is found (the native filter leaves it unbound) and the window opens at death, at spawn and on .loadout.
 *
 * Written to the same rules as ts_strategy.sma: ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <fun>
#include <tsfun>
#include <nvault>
#include <tsm_api>
#include <st_api>
#include <st_dev>
#include <st_field>
#include <st_shield>
#include <st_menu>
#include <h9_vgui>
#include <h9_clientid>
#include <h9_uinfo>
#include <st_party>
#include <st_side>

#define GUNS_BEFORE "weapons_before_strategy.txt"   // the guns as they were before this map (st_weapon_file)
#define PLUGIN  "TS Strategy Loadout"
#define VERSION "0.1"
#define AUTHOR  "tsm"

// Printed by amx_st_kit, so there is never any doubt which build is loaded.
#define KIT_BUILD "0.1-cdwindow2"

#define KIT_SLOTS        (MAX_PLAYERS + 1)
#define KIT_TASK_TICK    72451
#define KIT_TASK_CLASS   72452     // keep_classes, four times a second
#define KIT_JOIN_SECS   5.0     // after a side is joined: a HUD reset within this puts the window up again
#define KIT_TASK_OPEN    73000     // + player id: the window at death
#define KIT_TASK_ARMOUR  73200     // + player id: the armour just after an arm
#define KIT_ARMORIES     16        // most Armories a side is looked at for
#define KIT_SPAWN_ZONES  5         // held zones the Spawn tab and the picker list
#define KIT_CHOOSING_SECS 3.0      // he chose in the window this recently: it is not closed under his hands
#define KIT_TAB_ROWS     11        // rows the Spawn tab has (st_menu's 12 less Close)
#define KIT_SPAWN_ROWS   8         // spawn points the picker lists with a key (keys 2-9)
#define KIT_KEY_LEN      48
#define KIT_RES_MAX      31
#define KIT_TOP_WEAPON   64        // weapon ids below this are taken off a player before his kit goes on (take_all; the game refuses past its own)
#define KIT_OFFICER_PER  8         // st_class_limits' Officer 0: one for every this many players on the biggest side (10.5)
#define KIT_OFFICER_MAX  4         // and at most this many

#define MENU_MAIN   "ST Kit"
#define MENU_CLASS  "ST Kit Class"
#define MENU_SLOT   "ST Kit Slot"
#define MENU_SPAWN  "ST Kit Spawn"

#pragma dynamic 8192

new const g_class_name[ST_KIT_CLASSES + 1][] = {"", "Assault", "Combat Engineer", "Marksman", "Heavy", "Breacher", "Medic", "Officer", "Recon"};
new const g_slot_name[ST_SLOT_COUNT + 1][] = {"", "Primary", "Secondary", "Gadget", "Armour"};
new const g_res_name[ST_RES_COUNT + 1][] = {"", "Field Armour", "Improved Arms", "Anti-Armour Rockets", "Demolitions",
	"Reinforced Barricades", "Heavy Chassis", "Ballistics", "Walker Program", "Rotor Flight", "Gunship Armament", "Energy Weapons",
	"Orbital Lance", "Heavy Hull", "Combat Shielding",
	"Smoke and Flares", "Reactive Armour", "Cage Armour", "Mines", "Anti-Air", "Logistics Management"};
new const g_wpn_name[64][] = {"Kung fu", "Glock-18", "Beretta 92F", "Mini-Uzi", "Benelli M3", "M4A1", "MP5SD", "MP5K",
	"Akimbo Berettas", "SOCOM-MK23", "Akimbo MK23", "USAS-12", "Desert Eagle", "AK47", "Five-seveN", "STEYR-AUG", "Akimbo Mini-Uzi",
	"Skorpion", "Barrett M82A1", "MP7-PDW", "SPAS-12", "Golden Colts", "Glock-20C", "UMP", "M61 frag", "Combat Knife", "Mossberg 500",
	"M16A4", "Ruger-MK1", "Briefcase", "Akimbo Five-seveN", "Raging Bull", "M60E3", "Sawed-off", "Katana", "Seal Knife",
	"Contender G2", "Akimbo Skorpions", "Throwing Knife", "PPSh-41", "Laser Rifle", "Rocket launcher", "Red Laser MG42",
	"Smart Pistol", "Smart SMG", "Mining Laser", "Flashlight", "Sapper's Torch", "Construction Kit", "Medpack", "Sentry Kit", "Satchel",
	"Entity Mover", "Teleporter", "HR-7 Halcyon",
	"KV-7 Ripsaw", "HR-3 Kestrel", "KV-3 Jackal", "HR-9 Monsoon", "KV-12 Mauler", "HR-11 Meridian", "KV-50 Vulture", "S-9 Warden", "S-12 Breaker"};

new g_killer[KIT_SLOTS], g_kill_m[KIT_SLOTS];   // who killed him last (0 nobody) and from how many metres, for the respawn screen
new g_side_was[KIT_SLOTS], Float:g_join_until[KIT_SLOTS];   // the side each was last seen on; a side just joined: until then the window comes back up after a HUD reset
new g_cv_open_join;
new g_cv_on, g_cv_block_buy, g_cv_open_death, g_cv_open_spawn, g_cv_window, g_cv_armory_range, g_cv_resupply, g_cv_days;
new g_cv_limits, g_cv_tool, g_cv_ckit, g_cv_medpack, g_cv_shield_bots;
new g_cv_guns;
new bool:g_guns_on;          // st_weapon_file is in play: GUNS_BEFORE goes back as the map ends

new bool:g_have_st = true;     // ts_strategy is loaded (its natives are bound)
new bool:g_have_tsm = true;    // ts_matchmode is loaded
new bool:g_have_bld = true;    // the core registers st_building_info (asked of it; see include\st_api.inc)
new bool:g_have_medic = true;  // st_medic is loaded (st_medpack_refill is bound)
new bool:g_have_shield = true; // st_shield is loaded (st_shield_arm is bound)
new bool:g_bot_shield[KIT_SLOTS]; // this life the bot takes the shield as its gadget (rolled at each arm)
new bool:g_have_sentry = true; // st_sentry is loaded (st_sentry_restock is bound)
new bool:g_have_tpad = true;   // st_tpad is loaded (st_tpad_restock is bound)
new bool:g_claimed = false;    // this map is Strategy's and the claim has been seen
new g_vault = INVALID_HANDLE;
new g_fw_research = -1, g_fw_played = -1, g_fw_rearmed = -1;
new g_own[KIT_SLOTS][2];       // the weapons a player owns, a bit each, as the game told his client (WStatus)

new g_research[ST_SIDES + 1];             // each side's finished research (bit 1 << item)
new g_front[ST_SIDES + 1];                // each side's spawn point nearest the front (a core handle; 0 none), every second

// Per player.
new g_want[KIT_SLOTS][ST_KIT_CLASSES + 1][ST_SLOT_COUNT + 1];   // the option he chose for each class and slot (0 the default)
new g_key[KIT_SLOTS][KIT_KEY_LEN];        // his vault key; "" for a visit only
new g_last_cls[KIT_SLOTS];                // the class he last chose in the window (stored)
new g_edit_cls[KIT_SLOTS];                // the class the window shows
new g_next_cls[KIT_SLOTS];                // a class he asked for, put on at his death (0 none)
new g_slot_open[KIT_SLOTS];               // the slot list on screen
new bool:g_shut_told[KIT_SLOTS];                   // told that the zone he picked is shut for now
new g_spawn_keys[KIT_SLOTS][KIT_SPAWN_ROWS + 1];   // the spawn picker's keys 2-9: core handles
new g_last_pick[KIT_SLOTS];               // his last spawn pick (a core handle; 0 the default)
new Float:g_last_pick_org[KIT_SLOTS][3];  // where that point stood, to know a handle given to another point
new Float:g_spawned_at[KIT_SLOTS];
new Float:g_resupply_at[KIT_SLOTS];
new bool:g_at_armory[KIT_SLOTS];
new g_class_secs[KIT_SLOTS][ST_KIT_CLASSES + 1];
new g_play_cls[KIT_SLOTS];                // the class he plays, as this plugin last told ts_matchmode (set_class); 0 none yet
new g_cc_was = -1;                        // tsm_classchange as it was before this map held it at 0 (claim)

/* ---- natives and the filter ---------------------------------------------------------------------------- */

new bool:g_have_supply = true, bool:g_have_aispawn = true;

/// Respawns are paid with supplies (st_supply is on): a refusal is for want of them, not of credits.
bool:supply_on(h)
{
	new amount = 0, cap = 0;
	return g_have_supply && st_supply_barracks(h, amount, cap) != 0;
}

/// "12 of 30 supplies" at a barracks spawn point; "" while st_supply is off.
supply_note(h, out[], len)
{
	new amount = 0, cap = 0;
	out[0] = 0;
	if (g_have_supply && st_supply_barracks(h, amount, cap))
	{
		formatex(out, len, "%d of %d supplies", amount, cap);
	}
}

public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_loadout");
	register_native("st_research_done", "nat_research_done");
	register_native("st_research_mask", "nat_research_mask");
	register_native("st_research_set",  "nat_research_set");
	register_native("st_kit_gadget",    "nat_kit_gadget");
	register_native("st_kit_armour",    "nat_kit_armour");
	register_native("st_class_time",    "nat_class_time");
	register_native("st_class_now",     "nat_class_now");
	register_native("st_kit_look",      "nat_kit_look");
	register_native("st_kit_owns",      "nat_kit_owns");
	register_native("st_kit_give",      "nat_kit_give");
	register_native("st_kit_tidy",      "nat_kit_tidy");
}

/// ts_strategy's and ts_matchmode's natives may be missing: the plugin then stays inert. st_building_info is asked of the core.
public native_filter(const name[], index, trap)
{
	if (equal(name, "st_menu_", 8))
	{
		return PLUGIN_HANDLED;   // st_menu missing: no Strategy window, the menus below stand (every call is behind st_menu_live)
	}
	if (equal(name, "st_supply_", 10))
	{
		g_have_supply = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_ai_spawn"))
	{
		g_have_aispawn = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_medpack_", 11))
	{
		g_have_medic = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_shield_", 10))
	{
		g_have_shield = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_sentry_", 10))
	{
		g_have_sentry = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_tpad_", 8))
	{
		g_have_tpad = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_building_", 12))
	{
		g_have_bld = false;
		return PLUGIN_HANDLED;
	}
	if (equal(name, "st_party_", 9))
	{
		return PLUGIN_HANDLED;   // no squads: nobody comes back at a leader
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
	h9vgui_precache();
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	// configs\ts_strategy.cfg explains each (its "kits and the spawn screen" part); docs\STRATEGY.txt 10 and 11.3 the rules.
	g_cv_on            = register_cvar("st_loadout",                "1");
	g_cv_block_buy     = register_cvar("st_loadout_block_buy",      "1");
	g_cv_open_death    = register_cvar("st_loadout_open_death",     "1");
	g_cv_open_join     = register_cvar("st_loadout_open_join",      "1");
	g_cv_open_spawn    = register_cvar("st_loadout_open_spawn",     "1");
	g_cv_window        = register_cvar("st_loadout_spawn_window",   "5");
	g_cv_armory_range  = register_cvar("st_loadout_armory_range",   "256");
	g_cv_resupply      = register_cvar("st_loadout_resupply",       "30");
	g_cv_days          = register_cvar("st_loadout_days",           "120");
	g_cv_limits        = register_cvar("st_class_limits",           "0,6,3,4,4,4,0,4");
	g_cv_tool          = register_cvar("st_tool_weapon",            "");
	g_cv_ckit          = register_cvar("st_kit_weapon",             "");
	g_cv_medpack       = register_cvar("st_medpack_weapon",         "");
	g_cv_shield_bots   = register_cvar("st_shield_bots",            "25");
	g_cv_guns          = register_cvar("st_weapon_file",            "weapons_strategy.txt");

	// TS's equipment menu: what it sends (ts_matchmode's cmd_blockbuy lists the same). rst_cfg is ts_matchmode's wash: passed.
	register_clcmd("tkw",     "cmd_block_buy");
	register_clcmd("tka",     "cmd_block_buy");
	register_clcmd("tki",     "cmd_block_buy");
	register_clcmd("cashala", "cmd_block_buy");

	// The Engineer who carries the ammo pack has no turret.
	register_clcmd("say .turret",      "cmd_turret");
	register_clcmd("say_team .turret", "cmd_turret");
	register_clcmd("turret",           "cmd_turret");

	// ts_matchmode's .class opens its siege class menu, and .ready starts its ready-up: on a Strategy map the window answers the first,
	// and the lobby the second (listed before ts_matchmode in plugins.ini, so these come first)
	register_clcmd("say .class",        "cmd_class");
	register_clcmd("say_team .class",   "cmd_class");
	register_clcmd("say .ready",        "cmd_ready");
	register_clcmd("say_team .ready",   "cmd_ready");

	register_clcmd("say .loadout",      "cmd_loadout");
	register_clcmd("say_team .loadout", "cmd_loadout");
	register_clcmd("say .kit",          "cmd_loadout");
	register_clcmd("say_team .kit",     "cmd_loadout");
	register_clcmd("st_loadout_menu",   "cmd_loadout", 0, "- the Strategy kit and spawn window");

	register_clcmd("st_spawn_at",       "cmd_spawn_at", 0, "<n> - where you respawn: spawn point n, 0 the one nearest the front");
	register_concmd("amx_st_research", "cmd_research", ADMIN_CFG, " <1|2> <item 1-19|all> [1|0] - mark a side's research finished (or not)");
	register_concmd("amx_st_kit",       "cmd_kit",      ADMIN_CFG, " [player] - a player's Strategy kit, class time and vault key");

	register_menucmd(register_menuid(MENU_MAIN),  1023, "main_key");
	register_menucmd(register_menuid(MENU_CLASS), 1023, "class_key");
	register_menucmd(register_menuid(MENU_SLOT),  1023, "slot_key");
	register_menucmd(register_menuid(MENU_SPAWN), 1023, "spawn_key");
	h9vgui_init("stkit");

	register_event("DeathMsg", "ev_death", "a");
	new msg = get_user_msgid("WStatus");
	if (msg)
	{
		register_message(msg, "msg_wstatus");
	}
	msg = get_user_msgid("ResetHUD");
	if (msg)
	{
		register_message(msg, "msg_resethud");
	}
	register_event("ResetHUD", "ev_resethud", "be");   // a spawn: the game's HUD reset closes the Strategy window on its screen

	g_fw_research = CreateMultiForward("st_research_changed", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_played   = CreateMultiForward("st_class_played",     ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_rearmed  = CreateMultiForward("st_rearmed",          ET_IGNORE, FP_CELL);
}

public plugin_cfg()
{
	set_task(1.0, "task_tick", KIT_TASK_TICK, "", 0, "b");
	set_task(0.25, "task_keep_classes", KIT_TASK_CLASS, "", 0, "b");
}

public plugin_end()
{
	guns_off();
	if (g_cc_was >= 0)
	{
		new pc = get_cvar_pointer("tsm_classchange");
		if (pc)
		{
			set_pcvar_num(pc, g_cc_was);
		}
	}
	if (g_vault != INVALID_HANDLE)
	{
		nvault_close(g_vault);
		g_vault = INVALID_HANDLE;
	}
}

/// Strategy's own handling of TS's guns (st_weapon_file: the kick, the accuracy and the damage of each; docs\STRATEGY.txt 10.2b). The game keeps
/// its table from map to map, so what stands now is saved first and put back as the map ends. Each client builds its own anew at every map.
guns_on()
{
	new file[64];
	get_pcvar_string(g_cv_guns, file, charsmax(file));
	trim(file);
	if (!file[0])
	{
		return;
	}
	for (new i = 0; file[i]; i++)
	{
		if (!isalnum(file[i]) && file[i] != '_' && file[i] != '-' && file[i] != '.')
		{
			log_amx("[ST KIT] st_weapon_file: a file name in the game's folder, letters, digits, _ - and . only.");
			return;
		}
	}
	if (!file_exists(file))
	{
		log_amx("[ST KIT] st_weapon_file: no %s in the game's folder: TS's own handling stays.", file);
		return;
	}
	if (file_exists(GUNS_BEFORE))
	{
		delete_file(GUNS_BEFORE);
	}
	server_cmd("saveweapons %s", GUNS_BEFORE);
	server_exec();
	if (!file_exists(GUNS_BEFORE))
	{
		log_amx("[ST KIT] could not save the guns as they are (%s): st_weapon_file is left out.", GUNS_BEFORE);
		return;
	}
	g_guns_on = true;
	server_cmd("loadweapons %s", file);
	server_exec();
	log_amx("[ST KIT] the guns handle as %s says.", file);
}

/// The guns as they were before this map.
guns_off()
{
	if (!g_guns_on)
	{
		return;
	}
	g_guns_on = false;
	server_cmd("loadweapons %s", GUNS_BEFORE);
	server_exec();
}

/// THE ONE GATE: a Strategy map, ts_strategy and ts_matchmode loaded, st_loadout 1.
bool:active()
{
	return g_have_st && g_have_tsm && get_pcvar_num(g_cv_on) != 0 && st_active();
}

bool:valid_id(id)
{
	return id >= 1 && id < KIT_SLOTS && is_user_connected(id);
}

/* ---- the claim, the phases --------------------------------------------------------------------------- */

/// The map turned out to be Strategy's: the vault, the players here, and the class rules.
claim()
{
	if (g_claimed)
	{
		return;
	}
	g_claimed = true;
	g_vault = nvault_open("st_loadout");
	if (g_vault == INVALID_HANDLE)
	{
		log_amx("[ST KIT] could not open the vault st_loadout: kits last only while a player is here.");
	}
	else
	{
		new days = get_pcvar_num(g_cv_days);
		if (days > 0)
		{
			nvault_prune(g_vault, 0, get_systime() - days * 86400);
		}
	}
	for (new id = 1; id < KIT_SLOTS; id++)
	{
		if (is_user_connected(id))
		{
			player_in(id);
		}
	}
	guns_on();
	class_rules();
	// ts_matchmode's tsm_classchange 1 offers its siege class menu to anyone at any time: Strategy picks classes in its own window
	new pc = get_cvar_pointer("tsm_classchange");
	if (pc && g_cc_was < 0)
	{
		g_cc_was = get_pcvar_num(pc);
		set_pcvar_num(pc, 0);
	}
	keep_classes();
	log_amx("[ST KIT] kits and the spawn screen on (build %s); armories %s.", KIT_BUILD,
		g_have_bld ? "read from the core" : "not found: the core has no st_building_info yet");
}

new g_look_tab[KIT_SLOTS], g_look_page[KIT_SLOTS], Float:g_did_at[KIT_SLOTS];   // the window's page he looks at, and when he last chose in it

public st_phase_changed(old, now)
{
	if (!active())
	{
		return;
	}
	claim();
	if (now == ST_PHASE_COUNTDOWN)
	{
		// 10.1: the window opens at the countdown, on its Loadout tab: the class and the kit for the first spawn
		for (new id = 1; id < KIT_SLOTS; id++)
		{
			if (valid_id(id) && !is_user_bot(id) && player_side(id) >= 1)
			{
				open_window(id);
			}
		}
	}
	if (now == ST_PHASE_PLAY)
	{
		// the match runs: the window the countdown opened goes by itself, or a player who does not know it stands blind behind it. It
		// stays for whoever is choosing in it, and M brings it back
		new Float:t = get_gametime();
		for (new id = 1; id < KIT_SLOTS; id++)
		{
			remove_task(KIT_TASK_OPEN + id);
			if (valid_id(id) && !is_user_bot(id) && has_window(id) && g_look_tab[id] == ST_TAB_LOADOUT && g_look_page[id] == 0 && t - g_did_at[id] > KIT_CHOOSING_SECS)
			{
				st_menu_close(id);
			}
		}
	}
	if (now == ST_PHASE_VOTE)
	{
		// a new match: research and the class time start again
		for (new side = 1; side <= St_Sides(); side++)
		{
			g_research[side] = 0;
		}
		for (new id = 1; id < KIT_SLOTS; id++)
		{
			for (new c = 0; c <= ST_KIT_CLASSES; c++)
			{
				g_class_secs[id][c] = 0;
			}
		}
	}
	if (now == ST_PHASE_VOTE || now == ST_PHASE_COUNTDOWN)
	{
		class_rules();
	}
}

/*
 * The class list while the mode runs (10.5): the Mech is not played (-1), and each kit class takes its st_class_limits cap
 * (empty: ts_matchmode.cfg's own; the Officer's 0 one for every 8 players). ts_matchmode's player tiers still add on top.
 */
class_rules()
{
	new mech = tsm_class_of_perk(TSM_PERK_MECH);
	if (mech > 0)
	{
		tsm_class_rule(mech, -1, 0);
	}
	for (new cls = 1; cls <= ST_KIT_CLASSES; cls++)
	{
		new lim = class_limit(cls);
		if (lim != -2)
		{
			tsm_class_rule(cls, lim, 0);
		}
	}
}

/// A kit class's cap: 0 none, -1 not played, -2 st_class_limits says nothing of it. The Assault (class 1) is never capped, whatever
/// st_class_limits or tsm_class_limits say, and no player tier adds a cap to it (10.5).
class_limit(cls)
{
	if (cls == 1)
	{
		return 0;
	}
	new list[96], tok[8], rest[96];
	get_pcvar_string(g_cv_limits, list, charsmax(list));
	if (!list[0])
	{
		return -2;
	}
	new lim = -2;
	for (new i = 1; list[0]; i++)
	{
		strtok(list, tok, charsmax(tok), rest, charsmax(rest), ',', 1);
		copy(list, charsmax(list), rest);
		if (i == cls)
		{
			lim = tok[0] ? str_to_num(tok) : -2;
			break;
		}
	}
	if (cls == tsm_class_of_perk(TSM_PERK_OFFICER) && lim == 0)
	{
		new most = 0;
		for (new side = 1; side <= St_Sides(); side++)
		{
			most = max(most, side_count(side));
		}
		new off = St_OfficerLimit(most, KIT_OFFICER_PER, KIT_OFFICER_MAX);
		if (off > 0)
		{
			lim = off;
		}
	}
	return lim;
}

side_count(side)
{
	new n = 0;
	for (new id = 1; id < KIT_SLOTS; id++)
	{
		if (is_user_connected(id) && player_side(id) == side)
		{
			n++;
		}
	}
	return n;
}

/* ---- players ------------------------------------------------------------------------------------------ */

public client_putinserver(id)
{
	if (id >= 1 && id < KIT_SLOTS)
	{
		reset_player(id);
		if (g_claimed)
		{
			player_in(id);
		}
	}
}

public client_disconnected(id)
{
	if (id >= 1 && id < KIT_SLOTS)
	{
		remove_task(KIT_TASK_OPEN + id);
		remove_task(KIT_TASK_ARMOUR + id);
		reset_player(id);
	}
}

reset_player(id)
{
	for (new c = 0; c <= ST_KIT_CLASSES; c++)
	{
		for (new s = 0; s <= ST_SLOT_COUNT; s++)
		{
			g_want[id][c][s] = 0;
		}
		g_class_secs[id][c] = 0;
	}
	g_key[id][0] = EOS;
	g_last_cls[id] = 0;
	g_edit_cls[id] = 0;
	g_next_cls[id] = 0;
	g_slot_open[id] = 0;
	g_last_pick[id] = 0;
	g_spawned_at[id] = 0.0;
	g_resupply_at[id] = 0.0;
	g_at_armory[id] = false;
	g_play_cls[id] = 0;
	g_side_was[id] = 0;
	g_join_until[id] = 0.0;
}

/// A player of a Strategy map: his vault key and his stored kits.
player_in(id)
{
	if (is_user_bot(id) || is_user_hltv(id))
	{
		return;
	}
	new cid[H9_CID_MAX];
	if (h9_cid_get(id, cid, charsmax(cid)))
	{
		formatex(g_key[id], charsmax(g_key[]), "h9:%s", cid);
	}
	else
	{
		new auth[40];
		get_user_authid(id, auth, charsmax(auth));
		if ((equal(auth, "STEAM_", 6) || equal(auth, "VALVE_", 6)) && !equal(auth[6], "ID_LAN") && !equal(auth[6], "ID_PENDING"))
		{
			formatex(g_key[id], charsmax(g_key[]), "a:%s", auth);
		}
	}
	load_kit(id);
}

/// The stored kits: "v3:<last class>:<32 digits, the option of each slot of classes 1 to 8>"; a "v1" or "v2" one is read as the same weapons
/// where the lists still have them (St_KitFromV1, St_KitFromV2).
load_kit(id)
{
	if (g_vault == INVALID_HANDLE || !g_key[id][0])
	{
		return;
	}
	new data[64], stamp;
	if (!nvault_lookup(g_vault, g_key[id], data, charsmax(data), stamp))
	{
		return;
	}
	new bool:v1 = equal(data, "v1:", 3) != 0;
	new bool:v2 = equal(data, "v2:", 3) != 0;
	if ((!v1 && !v2 && !equal(data, "v3:", 3)) || data[4] != ':' || strlen(data) < 5 + ST_KIT_CLASSES * ST_SLOT_COUNT)
	{
		return;
	}
	g_last_cls[id] = clamp(data[3] - '0', 0, ST_KIT_CLASSES);
	new p = 5;
	for (new c = 1; c <= ST_KIT_CLASSES; c++)
	{
		for (new s = 1; s <= ST_SLOT_COUNT; s++)
		{
			new d = data[p++] - '0';
			if (v1)
			{
				d = St_KitFromV1(c, s, d);
			}
			if (v1 || v2)
			{
				d = St_KitFromV2(c, s, d);
			}
			g_want[id][c][s] = (d >= 0 && d < ST_KIT_MAXOPT) ? d : 0;
		}
	}
}

save_kit(id)
{
	if (g_vault == INVALID_HANDLE || !g_key[id][0])
	{
		return;
	}
	new data[64], p;
	p = formatex(data, charsmax(data), "v3:%d:", clamp(g_last_cls[id], 0, ST_KIT_CLASSES));
	for (new c = 1; c <= ST_KIT_CLASSES; c++)
	{
		for (new s = 1; s <= ST_SLOT_COUNT; s++)
		{
			data[p++] = '0' + clamp(g_want[id][c][s], 0, 9);
		}
	}
	data[p] = EOS;
	nvault_set(g_vault, g_key[id], data);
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

/// The class he plays: tsm_class_of (1 and up), 0 none.
player_class(id)
{
	return tsm_class_of(id);
}

/* ---- the kit ------------------------------------------------------------------------------------------ */

/// The table row a player's kit holds for a class and slot, after the side's research; -1 for a class without kits.
kit_row(id, cls, slot)
{
	if (!St_KitClass(cls))
	{
		return -1;
	}
	new side = player_side(id);
	new mask = (side >= 1) ? g_research[side] : 0;
	new opt;
	if (is_user_bot(id))
	{
		opt = (slot == ST_SLOT_ARMOUR) ? St_KitBest(cls, slot, mask) : 0;
		if (slot == ST_SLOT_PRIMARY || slot == ST_SLOT_SECONDARY)
		{
			opt = St_KitBotPick(cls, slot, id, mask);
		}
		if (slot == ST_SLOT_GADGET && g_bot_shield[id])
		{
			opt = St_KitPick(cls, slot, St_KitGadgetOpt(cls, ST_GADGET_SHIELD), mask);
		}
	}
	else
	{
		opt = St_KitPick(cls, slot, g_want[id][cls][slot], mask);
	}
	return St_KitRow(cls, slot, opt);
}

/// Combat shielding is in this game: st_shield is loaded and st_tech_shield is on. Else its option is not shown.
bool:shield_here()
{
	return g_have_shield && st_shield_here() != 0;
}

/// How many options of a slot are shown: the shield is each class's last gadget (st_kits.inc).
kit_count(cls, slot)
{
	new all = St_KitCount(cls, slot);
	return (slot == ST_SLOT_GADGET && all > 1 && St_KitGadgetOpt(cls, ST_GADGET_SHIELD) == all - 1 && !shield_here()) ? all - 1 : all;
}

/// The player's shield as his kit has it: at a spawn (spawned) a new one, for the side's credits; a kit put on in place gives none before the next spawn.
arm_shield(id, bool:spawned)
{
	new amount;
	if (g_have_shield)
	{
		st_shield_arm(id, kit_gadget(id, amount) == ST_GADGET_SHIELD, spawned);
	}
}

/// A tool cvar ("id" or "id:count") into a weapon and its count; 0 for none.
tool_weapon(cv, &count)
{
	new v[16], w[8], c[8];
	get_pcvar_string(cv, v, charsmax(v));
	count = 0;
	if (!v[0])
	{
		return 0;
	}
	strtok(v, w, charsmax(w), c, charsmax(c), ':', 1);
	new wpn = str_to_num(w);
	count = max(str_to_num(c), 0);
	return (wpn > 0 && wpn < 64) ? wpn : 0;
}

/// Whether a player carries the construction kit: the commander and every Combat Engineer.
bool:gets_construction_kit(id)
{
	return st_is_commander(id) || (player_class(id) > 0 && player_class(id) == tsm_class_of_perk(TSM_PERK_ENGINEER));
}

/// Whether a player carries the medpack: every Medic.
bool:gets_medpack(id)
{
	return player_class(id) > 0 && player_class(id) == tsm_class_of_perk(TSM_PERK_MEDIC);
}

/// A row's weapon for a side (St_KitWeapon), and TS's own gun in place of one of H9's army guns (docs\STRATEGY.txt 10.2a) that is not in play:
/// a game library without it, or h9_customweapons 0. The same gun ts_matchmode's custom_standin gives.
kit_wpn(row, side)
{
	new w = St_KitWeapon(row, side);
	if (w >= 54 && (!cvar_exists("h9_armyguns") || w > get_cvar_num("h9_armyguns") || (cvar_exists("h9_customweapons") && !get_cvar_num("h9_customweapons"))))
	{
		new const donor[] = { 5, 13, 7, 23, 32, 32, 18, 18, 9, 4 };   // 54 to 63
		return w - 54 < sizeof donor ? donor[w - 54] : 0;
	}
	return w;
}

/*
 * The weapons a player is armed with, as pairs (weapon, clips) in giving order: primary, secondary, the gadget's, then (tools) the
 * build tool, the construction kit and the medpack, which take no slot. Returns how many pairs.
 */
kit_weapons(id, cls, wpn[], clips[], most, bool:tools = true)
{
	new n = 0, side = player_side(id);
	for (new slot = ST_SLOT_PRIMARY; slot <= ST_SLOT_GADGET; slot++)
	{
		new row = kit_row(id, cls, slot);
		if (row < 0)
		{
			continue;
		}
		new w = kit_wpn(row, side);
		if (w > 0 && n < most)
		{
			wpn[n] = w;
			clips[n++] = St_KitField(row, ST_KF_CLIPS);
		}
		w = St_KitField(row, ST_KF_WPN2);
		if (w > 0 && n < most)
		{
			wpn[n] = w;
			clips[n++] = St_KitField(row, ST_KF_CLIPS2);
		}
	}
	if (tools && n < most)
	{
		n += tool_weapons(id, wpn[n], clips[n], most - n);
	}
	return n;
}

/// The tools outside the slots a player carries, as pairs (weapon, clips): the build tool, the construction kit, the medpack.
tool_weapons(id, wpn[], clips[], most)
{
	new n = 0, count;
	new w = tool_weapon(g_cv_tool, count);
	if (w > 0 && n < most)
	{
		wpn[n] = w;
		clips[n++] = count;
	}
	w = tool_weapon(g_cv_ckit, count);
	if (w > 0 && n < most && gets_construction_kit(id))
	{
		wpn[n] = w;
		clips[n++] = count;
	}
	w = tool_weapon(g_cv_medpack, count);
	if (w > 0 && n < most && gets_medpack(id))
	{
		wpn[n] = w;
		clips[n++] = count;
	}
	return n;
}

/*
 * The tools after ts_matchmode's arm (task_armour), each one he does not own yet (the game's messages say which, owns(); after a
 * spawn that is all three), and then the weapon he held back in his hands, as TS leaves the last one
 * given selected ("weapon_<id>" is the game's own select).
 */
give_tools(id)
{
	new wpn[4], clips[4];
	new n = tool_weapons(id, wpn, clips, sizeof wpn);
	if (!n)
	{
		return;
	}
	new clip, ammo, mode, extra;
	new held = ts_getuserwpn(id, clip, ammo, mode, extra);
	new gave = 0;
	for (new i = 0; i < n; i++)
	{
		// what he owns as the game told his client: the game's weapon list holds only TS's one gun item
		if (!owns(id, wpn[i]) && wpn[i] != held)
		{
			ts_setuserslots(id, 999);
			if (ts_giveweapon(id, wpn[i], clips[i], 0))
			{
				gave++;
			}
		}
	}
	if (gave && held > 0)
	{
		new cmd[16];
		formatex(cmd, charsmax(cmd), "weapon_%d", held);
		engclient_cmd(id, cmd);
	}
}

/// ts_matchmode asks for this arm's weapons: the kit's, for the eight kit classes (the tools follow in task_armour: give_tools).
public tsm_loadout(id, spec[], len)
{
	if (!active() || !valid_id(id))
	{
		return PLUGIN_CONTINUE;
	}
	new cls = player_class(id);
	if (!St_KitClass(cls))
	{
		return PLUGIN_CONTINUE;
	}
	if (is_user_bot(id))
	{
		g_bot_shield[id] = St_ShieldBot(shield_here(), get_pcvar_num(g_cv_shield_bots), random_num(0, 99));
	}
	new wpn[TSM_LOADOUT_MAX], clips[TSM_LOADOUT_MAX];
	new n = kit_weapons(id, cls, wpn, clips, TSM_LOADOUT_MAX, false);
	new p = 0;
	spec[0] = EOS;
	for (new i = 0; i < n; i++)
	{
		p += formatex(spec[p], len - 1 - p, "%s%d:%d", i ? "," : "", wpn[i], clips[i]);
	}
	return PLUGIN_HANDLED;
}

/// A player armed: the armour and the tools follow a moment later (after ts_matchmode's own), the class is logged, the window opens.
public tsm_armed(id)
{
	if (!active() || !valid_id(id))
	{
		return;
	}
	g_spawned_at[id] = get_gametime();
	remove_task(KIT_TASK_ARMOUR + id);
	set_task(0.2, "task_armour", KIT_TASK_ARMOUR + id);

	new cls = player_class(id), side = player_side(id), phase = st_phase();
	if (!is_user_bot(id) && menu_page(id) != 0)
	{
		// the kit menu he left open tells of the life before ("Marksman (next spawn)" to one who is a Marksman): its first page, written again
		g_edit_cls[id] = 0;
		show_main(id, -1);
	}
	if (St_KitClass(cls) && side >= 1 && phase >= ST_PHASE_VOTE && phase <= ST_PHASE_PLAY && g_fw_played != -1)
	{
		new ret;
		ExecuteForward(g_fw_played, ret, id, cls, side);
	}
	if (!is_user_bot(id) && phase == ST_PHASE_COUNTDOWN)
	{
		// 10.1: the countdown's own arm (everyone respawned at his base) is where the window must be up, on its Loadout tab. The
		// timed kit menu this used to show here took the window's place and then timed out, so nothing was up by the countdown's
		// end (the second after-run, 2026-12-19); the window is opened a moment after the spawn, once the game has reset its HUD
		remove_task(KIT_TASK_OPEN + id);
		set_task(0.6, "task_open_window", KIT_TASK_OPEN + id);
		return;
	}
	// the timed kit menu at a spawn is the old menu: a game with the Strategy window had its Loadout tab at death, and the window on M,
	// so it is not shown the same menu again (the owner: the old and the new menus, the same menus twice)
	if (!is_user_bot(id) && !has_window(id) && get_pcvar_num(g_cv_open_spawn) && get_pcvar_num(g_cv_window) > 0)
	{
		remove_task(KIT_TASK_OPEN + id);
		g_edit_cls[id] = St_KitClass(cls) ? cls : 0;
		show_main(id, get_pcvar_num(g_cv_window));
	}
}

/*
 * A spawn during the countdown (everyone is put back at his base as it starts): the game's HUD reset there closes the Strategy window
 * (client.dll h9_sttab InitHUDData), whatever opened it a moment before (the phase change, the arm). So it is opened again 0.6 s after
 * every such spawn, and it is up through the countdown as 10.1 says (the fifth after-run: no window at "STRATEGY STARTS IN 2").
 */
public ev_resethud(id)
{
	if (active() && valid_id(id) && !is_user_bot(id) && (st_phase() == ST_PHASE_COUNTDOWN || get_gametime() < g_join_until[id]) && has_window(id))
	{
		remove_task(KIT_TASK_OPEN + id);
		set_task(0.6, "task_open_window", KIT_TASK_OPEN + id);
	}
}

public task_open_window(task)
{
	new id = task - KIT_TASK_OPEN;
	if (valid_id(id) && active() && is_user_connected(id) && player_side(id) >= 1)
	{
		open_window(id);
	}
}

public task_armour(task)
{
	new id = task - KIT_TASK_ARMOUR;
	if (valid_id(id) && is_user_alive(id) && active())
	{
		apply_armour(id);
		arm_shield(id, true);
		give_mg42(id);
		give_tools(id);
		if (is_user_bot(id))
		{
			hold_first(id);   // the frag is the last thing given: a bot went about with it in its hand until it met somebody
		}
	}
}

/*
 * The Heavy's red laser MG42 (42): ts_matchmode's reading of a mode's loadout stops at the launcher (41) and drops it, so it is
 * handed over here, a moment after the arm; the M60E3 stands in where the game has no MG42.
 */
give_mg42(id)
{
	new row = kit_row(id, player_class(id), ST_SLOT_PRIMARY);
	if (row < 0 || kit_wpn(row, player_side(id)) != 42)
	{
		return;
	}
	new w = (cvar_exists("h9_mg42") && (!cvar_exists("h9_customweapons") || get_cvar_num("h9_customweapons"))) ? 42 : 32;
	new cap = get_cvar_num("tsm_clip_max");
	give_one(id, w, St_KitField(row, ST_KF_CLIPS), get_cvar_num("tsm_clip_bonus"), cap > 0 ? cap : 6, get_cvar_num("tsm_clip_sparepct"));
}

apply_armour(id)
{
	new row = kit_row(id, player_class(id), ST_SLOT_ARMOUR);
	if (row >= 0 && St_KitField(row, ST_KF_AMOUNT) > 0)
	{
		set_user_armor(id, St_KitField(row, ST_KF_AMOUNT));
	}
}

/*
 * The kit at once, on a living player (an Armory, the spawn window, the lobby): stripped and armed again as ts_matchmode arms a
 * class (tsm_clip_bonus spare clips on a gun, at most tsm_clip_max, the spare rounds written as clips x magazine x
 * tsm_clip_sparepct), and the kit's armour. A full arm is also the Armory's ammunition.
 */
give_now(id)
{
	new cls = player_class(id);
	if (!St_KitClass(cls) || !is_user_alive(id))
	{
		return;
	}
	new wpn[TSM_LOADOUT_MAX], clips[TSM_LOADOUT_MAX];
	new n = kit_weapons(id, cls, wpn, clips, TSM_LOADOUT_MAX);
	new bonus = get_cvar_num("tsm_clip_bonus"), cap = get_cvar_num("tsm_clip_max"), pct = get_cvar_num("tsm_clip_sparepct");
	if (cap <= 0)
	{
		cap = 6;
	}
	take_all(id);
	for (new i = 0; i < n; i++)
	{
		give_one(id, wpn[i], clips[i], bonus, cap, pct);
	}
	apply_armour(id);
	arm_shield(id, false);
	if (g_fw_rearmed != -1)
	{
		new ret;
		ExecuteForward(g_fw_rearmed, ret, id);
	}
}

/*
 * Every weapon the player carries taken from him, his bare hands (kung fu) and the arsenal that holds them left in place. NOT
 * strip_user_weapons: that drops the game's whole arsenal (weapon_tsgun), and a living player left without it can neither be given a
 * weapon (each ts_giveweapon is a pickup into the arsenal, and with none it is refused) nor fight, switch or use kung fu: "Apply now"
 * left him with nothing that worked (the owner's playtest, 2026-12-19). ts_takeweapon leaves the weapons of other plugins' items.
 */
take_all(id)
{
	new ws[TSWS_SIZE];
	for (new w = 1; w < KIT_TOP_WEAPON; w++)
	{
		ts_takeweapon(id, w, ws);
	}
}

give_one(id, w, base, bonus, cap, pct)
{
	new bool:gun = is_gun(w);
	new clips = base;
	if (gun && base > 0)
	{
		clips = min(base + bonus, cap);
	}
	ts_setuserslots(id, 999);
	new gave = ts_giveweapon(id, w, clips, 0);
	if (gave && gun && clips > 0 && pct > 0 && (w <= 40 || w >= 54))   // 54 on: Strategy's own guns
	{
		new m_clip, m_ammo, m_mode, m_extra;
		if (ts_getuserwpn(id, m_clip, m_ammo, m_mode, m_extra) == w && m_clip > 0)
		{
			ts_setuserammo(id, w, (clips * m_clip * pct) / 100);
		}
	}
}

/// A gun: a weapon whose figure is spare clips (not kung fu, the frag, the knives, the briefcase, the katana, the launcher).
bool:is_gun(w)
{
	return !(w == 0 || w == 24 || w == 25 || w == 29 || w == 34 || w == 35 || w == 38 || w == 41);
}

/// The gadget a kit carries, for the class played now.
kit_gadget(id, &amount)
{
	amount = 0;
	new row = kit_row(id, player_class(id), ST_SLOT_GADGET);
	if (row < 0)
	{
		return ST_GADGET_NONE;
	}
	amount = St_KitField(row, ST_KF_AMOUNT);
	return St_KitField(row, ST_KF_GADGET);
}

/// What an option is called: "M4A1 x3", "Desert Eagle x2 + Katana", "2 frags", "Kevlar 50".
kit_label(row, side, out[], len)
{
	out[0] = EOS;
	if (row < 0)
	{
		return;
	}
	new slot = St_KitField(row, ST_KF_SLOT), amount = St_KitField(row, ST_KF_AMOUNT);
	if (slot == ST_SLOT_ARMOUR)
	{
		if (amount <= 0)
		{
			copy(out, len, "None");
		}
		else if (amount >= 100)
		{
			formatex(out, len, "Heavy armour %d", amount);
		}
		else
		{
			formatex(out, len, "%s %d", St_KitField(row, ST_KF_CLASS) == 4 ? "Armour" : "Kevlar", amount);
		}
		return;
	}
	switch (St_KitField(row, ST_KF_GADGET))
	{
		case ST_GADGET_FRAG:
		{
			formatex(out, len, "%d frag%s", amount, amount == 1 ? "" : "s");
			return;
		}
		case ST_GADGET_TURRET:
		{
			copy(out, len, "Sentry turret (.turret)");
			return;
		}
		case ST_GADGET_AMMO:
		{
			formatex(out, len, "Ammo pack (+%d team clips)", amount);
			return;
		}
		case ST_GADGET_DESIGNATOR:
		{
			copy(out, len, "Target designator");
			return;
		}
		case ST_GADGET_DEMO:
		{
			formatex(out, len, "%d demolition charge%s", amount, amount == 1 ? "" : "s");
			return;
		}
		case ST_GADGET_HEAL:
		{
			copy(out, len, tool_weapon(g_cv_medpack, amount) > 0 ? "Medpack (heals teammates)" : "Heal with E");
			return;
		}
		case ST_GADGET_RADIO:
		{
			copy(out, len, "Respawn radio");
			return;
		}
		case ST_GADGET_SHIELD:
		{
			new price = cvar_exists("st_shield_cost") ? get_cvar_num("st_shield_cost") : 0;
			if (price > 0)
			{
				formatex(out, len, "Combat shielding (%d a spawn)", price);
			}
			else
			{
				copy(out, len, "Combat shielding");
			}
			return;
		}
	}
	new w = kit_wpn(row, side), ins = St_KitField(row, ST_KF_WPN_INS);
	new p, a[20], b[20];
	wpn_name(w, a, charsmax(a));
	if (side < 1 && ins > 0)
	{
		wpn_name(ins, b, charsmax(b));
		p = formatex(out, len, "%s/%s", a, b);
	}
	else
	{
		p = formatex(out, len, "%s", a);
	}
	new clips = St_KitField(row, ST_KF_CLIPS);
	if (w == 41)
	{
		p += formatex(out[p], len - p, " +%d", clips);
	}
	else if (is_gun(w) && clips > 0)
	{
		p += formatex(out[p], len - p, " x%d", clips);
	}
	new w2 = St_KitField(row, ST_KF_WPN2);
	if (w2 > 0)
	{
		wpn_name(w2, b, charsmax(b));
		formatex(out[p], len - p, " + %s", b);
	}
}

wpn_name(w, out[], len)
{
	// Strategy's own frag, sword, knife and rocket launcher (h9_fieldgear) have names of their own, as the game says them (reTS h9_sentrykit.cpp)
	if ((w == 24 || w == 25 || w == 34 || w == 41) && get_cvar_num("h9_fieldgear"))
	{
		copy(out, len, w == 24 ? "Frag Grenade" : (w == 25 ? "Trench Knife" : (w == 34 ? "Field Saber" : "S-4 Quarrel")));
		return;
	}
	if (w >= 0 && w < sizeof g_wpn_name)
	{
		copy(out, len, g_wpn_name[w]);
	}
	else
	{
		formatex(out, len, "weapon %d", w);
	}
}

/// Whether a changed kit goes on at once for him now (10.1).
bool:apply_now(id)
{
	new since = -1;
	if (g_spawned_at[id] > 0.0)
	{
		since = floatround((get_gametime() - g_spawned_at[id]) * 1000.0);
	}
	return St_KitApplyNow(is_user_alive(id) != 0, g_at_armory[id], st_phase() < ST_PHASE_PLAY, since,
		get_pcvar_num(g_cv_window) * 1000);
}

/// The class a living player has picked and not yet been put on (0 none).
pending_class(id)
{
	return St_KitClass(g_next_cls[id]) ? g_next_cls[id] : 0;
}

/// Whether the window's Apply row does something now: the kit of the class he plays goes on at once (apply_now), or the Armory puts his picked class on.
bool:can_apply(id)
{
	return St_ApplyKind(is_user_alive(id) != 0, g_at_armory[id], pending_class(id) != 0,
		edit_class(id) == player_class(id) && apply_now(id)) != ST_APPLY_LATER;
}

/// The model asked again, as ts_matchmode sets a class's: writing the key raises the userinfo change its fw_userinfo_post answers with set_class_model for the class now played.
refresh_model(id)
{
	new buf = engfunc(EngFunc_GetInfoKeyBuffer, id);
	new mdl[32];
	mdl[0] = EOS;
	engfunc(EngFunc_InfoKeyValue, buf, "model", mdl, charsmax(mdl));
	if (mdl[0])
	{
		engfunc(EngFunc_SetClientKeyValue, id, buf, "model", mdl);
	}
}

/*
 * A living player at an Armory of his side, or anyone before the match is in play (the lobby, the vote, the countdown: where the siege
 * menu's pick in the freeze was his class at once), becomes class c in place (the owner: the Armory is how a loadout changes at once).
 * Never a kill, a team change or a respawn: set_class (ts_matchmode's speed, height and perks read it every frame), the class's health,
 * the kit's weapons and tools given again (give_now: the new class's, with its Medic medpack or Engineer's kit) and its armour,
 * the model asked again. False when he is neither at an Armory nor before play, c is not a class to change to, or his side has all of
 * c it may.
 */
bool:class_now(id, c)
{
	if (!is_user_alive(id) || !(g_at_armory[id] || st_phase() < ST_PHASE_PLAY) || !St_KitClass(c) || c == player_class(id))
	{
		return false;
	}
	new lim = class_limit(c);
	if (lim > 0 && !St_ClassOpen(lim, class_taken(c, player_side(id), id), false))
	{
		return false;
	}
	set_class(id, c);
	g_next_cls[id] = 0;
	set_user_armor(id, 0);
	new hp = tsm_class_hp(id);
	if (hp > 0)
	{
		set_user_health(id, hp);
	}
	give_now(id);
	if (g_have_medic)
	{
		st_medpack_refill(id);
	}
	refresh_model(id);
	return true;
}

/// What the window's Apply row (and the old menu's) does; says it as a note, never as a refusal.
apply_request(id, msg[], len)
{
	new c = pending_class(id);
	new kind = St_ApplyKind(is_user_alive(id) != 0, g_at_armory[id], c != 0, edit_class(id) == player_class(id) && apply_now(id));
	if (!is_user_alive(id))
	{
		if (St_KitClass(g_edit_cls[id]) && g_edit_cls[id] != player_class(id))
		{
			formatex(msg, len, "Saved: you respawn as %s.", g_class_name[g_edit_cls[id]]);
		}
		else
		{
			copy(msg, len, "Saved: it goes on when you respawn.");
		}
	}
	else if (kind == ST_APPLY_CLASS)
	{
		if (class_now(id, c))
		{
			formatex(msg, len, "You are %s now, with your kit on.", g_class_name[c]);
		}
		else
		{
			formatex(msg, len, "Your side has all the %ss it may: you stay %s.", g_class_name[c], g_class_name[player_class(id)]);
		}
	}
	else if (kind == ST_APPLY_KIT)
	{
		give_now(id);
		copy(msg, len, "Your kit is on.");
	}
	else if (c)
	{
		formatex(msg, len, "Saved: you are %s from your next spawn (at once at an Armory).", g_class_name[c]);
	}
	else
	{
		copy(msg, len, "Saved: it goes on at your next spawn (at once at an Armory).");
	}
}

/* ---- deaths, the tick ----------------------------------------------------------------------------------- */

public ev_death()
{
	new id = read_data(2);
	if (!active() || !valid_id(id))
	{
		return;
	}
	g_spawned_at[id] = 0.0;
	g_at_armory[id] = false;
	if (g_next_cls[id])
	{
		set_class(id, g_next_cls[id]);
		g_next_cls[id] = 0;
	}
	new killer = read_data(1);
	g_killer[id] = (killer != id && valid_id(killer)) ? killer : 0;
	g_kill_m[id] = -1;
	if (g_killer[id])
	{
		new Float:a[3], Float:b[3];
		pev(id, pev_origin, a);
		pev(killer, pev_origin, b);
		g_kill_m[id] = min(floatround(get_distance_f(a, b) / 39.37), 9999);
	}
	// a game that draws the respawn screen has it at once; the kit is one key of it (L). So a window left on the Loadout or Spawn tab goes,
	// or it covers the cards and the wait; it stays for whoever is choosing in it, as when the match starts to run. Nothing opens it here
	// again: st_loadout_open_death below is for a game without that screen, and an opening still waiting from the spawn is dropped
	if (has_respawn(id))
	{
		remove_task(KIT_TASK_OPEN + id);
		if (has_window(id) && (g_look_tab[id] == ST_TAB_LOADOUT || g_look_tab[id] == ST_TAB_SPAWN) && get_gametime() - g_did_at[id] > KIT_CHOOSING_SECS)
		{
			st_menu_close(id);
		}
		send_respawn(id);
		return;
	}
	if (!is_user_bot(id) && get_pcvar_num(g_cv_open_death))
	{
		remove_task(KIT_TASK_OPEN + id);
		set_task(1.5, "task_open_death", KIT_TASK_OPEN + id);
	}
}

/// This player's game draws the Strategy window (st_menu's one decision: _h9sttab in his userinfo, or his hello).
bool:has_window(id)
{
	return st_menu_live() && st_menu_has(id);
}

/// The Strategy window on its Loadout tab where the game draws it (st_menu, docs\STRATEGY.txt 15.8), else the kit menu.
open_window(id)
{
	g_edit_cls[id] = 0;
	if (!(st_menu_live() && st_menu_open(id, ST_TAB_LOADOUT)))
	{
		show_main(id, -1);
	}
}

/* ---- the class ts_matchmode keeps for him (its siege class menu never opens) ------------------------------------------ */

/// The class he plays: ts_matchmode is told (tsm_set_class) and this plugin remembers it, to tell it again (keep_classes).
set_class(id, c)
{
	g_play_cls[id] = c;
	tsm_set_class(id, c);
}

/// The class a person on a side who has none yet plays: his last (stored) while his side has room for it, else the Assault (class 1,
/// never capped).
first_class(id)
{
	new c = g_last_cls[id];
	if (St_KitClass(c))
	{
		new lim = class_limit(c);
		if (lim == 0 || lim == -2 || (lim > 0 && St_ClassOpen(lim, class_taken(c, player_side(id), id), false)))
		{
			return c;
		}
	}
	return 1;
}

/*
 * Every person on a side has a class in ts_matchmode's record, always: it offers its siege class menu to anyone on a side without one
 * (the freeze each second, a late join 0.8 s after his pick), and clears the record at a match's start (begin_match) and when a side
 * is picked again in warmup. Told again four times a second (tsm_set_class only writes the record) and at the round's start, which
 * comes before its offer. Bots are ts_matchmode's own (tsm_mode_bot_class), never touched.
 */
keep_classes()
{
	for (new id = 1; id < KIT_SLOTS; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id) || player_side(id) < 1)
		{
			continue;
		}
		if (!St_KitClass(g_play_cls[id]))
		{
			g_play_cls[id] = first_class(id);
		}
		tsm_set_class(id, g_play_cls[id]);
	}
}

public task_keep_classes()
{
	if (active() && g_claimed)
	{
		keep_classes();
		look_for_joins();
	}
}

/// A person who has just joined a side gets the window on its Loadout tab, to pick his class (the owner, 2026-12-28). The spawn that follows resets the
/// game's HUD, which closes the window: for the next seconds it comes back up after that (ev_resethud).
look_for_joins()
{
	for (new id = 1; id < KIT_SLOTS; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
		{
			continue;
		}
		new side = player_side(id);
		if (side == g_side_was[id])
		{
			continue;
		}
		g_side_was[id] = side;
		if (side >= 1 && get_pcvar_num(g_cv_open_join))
		{
			g_join_until[id] = get_gametime() + KIT_JOIN_SECS;
			remove_task(KIT_TASK_OPEN + id);
			set_task(0.6, "task_open_window", KIT_TASK_OPEN + id);
		}
	}
}

/// A match begins (ts_matchmode cleared its class record just before): everyone goes back to his base, which is the next spawn a
/// class picked in the lobby waits for, and the record is set again before ts_matchmode offers its menu.
public tsm_round_start(round)
{
	#pragma unused round
	if (!active())
	{
		return;
	}
	claim();
	for (new id = 1; id < KIT_SLOTS; id++)
	{
		if (is_user_connected(id) && !is_user_bot(id) && St_KitClass(g_next_cls[id]))
		{
			g_play_cls[id] = g_next_cls[id];
			g_next_cls[id] = 0;
		}
	}
	keep_classes();
}

public task_open_death(task)
{
	new id = task - KIT_TASK_OPEN;
	if (valid_id(id) && !is_user_alive(id) && active())
	{
		g_edit_cls[id] = 0;
		// the Strategy window's Loadout tab where the game draws it (st_menu, docs\STRATEGY.txt 15.8), else the kit menu
		if (!(st_menu_live() && st_menu_open(id, ST_TAB_LOADOUT)))
		{
			show_main(id, -1);
		}
	}
}

public task_tick()
{
	if (!active())
	{
		return;
	}
	claim();
	new phase = st_phase();
	for (new side = 1; side <= St_Sides(); side++)
	{
		g_front[side] = front_spawn(side);
	}

	new Float:arm[ST_SIDES + 1][KIT_ARMORIES * 3], narm[ST_SIDES + 1];
	if (g_have_bld)
	{
		find_armories(arm, narm);
	}
	new Float:range = get_pcvar_float(g_cv_armory_range);
	for (new id = 1; id < KIT_SLOTS; id++)
	{
		if (!is_user_connected(id))
		{
			continue;
		}
		new side = player_side(id);
		if (side < 1)
		{
			continue;
		}
		if (!is_user_alive(id))
		{
			if (phase >= ST_PHASE_VOTE && phase <= ST_PHASE_PLAY)
			{
				keep_spawn(id, side);
				send_respawn(id);
			}
			continue;
		}
		new cls = player_class(id);
		if (phase == ST_PHASE_PLAY && St_KitClass(cls))
		{
			g_class_secs[id][cls]++;
		}
		new bool:near = false;
		if (narm[side] > 0)
		{
			new Float:at[3];
			pev(id, pev_origin, at);
			for (new i = 0; i < narm[side] && !near; i++)
			{
				new Float:spot[3];
				spot[0] = arm[side][i * 3];
				spot[1] = arm[side][i * 3 + 1];
				spot[2] = arm[side][i * 3 + 2];
				near = get_distance_f(at, spot) <= range;
			}
		}
		if (near && !g_at_armory[id])
		{
			g_at_armory[id] = true;
			at_armory(id);
		}
		else if (near && get_gametime() >= g_resupply_at[id])
		{
			armory_resupply(id);   // standing at it: the restock again once its cooldown (st_loadout_resupply) is over
		}
		else if (!near)
		{
			g_at_armory[id] = false;
		}
	}
}

/// The finished, standing Armories of each side, from the core's building table.
find_armories(Float:arm[ST_SIDES + 1][KIT_ARMORIES * 3], narm[ST_SIDES + 1])
{
	for (new b = 1; b <= ST_MAX_BUILDINGS; b++)
	{
		new side, ent, kind, bool:alive, bool:ready;
		if (!st_building_info(b, side, ent, kind, alive, ready))
		{
			break;
		}
		if (!alive || !ready || kind != ST_BLD_ARMORY || !St_IsSide(side) || narm[side] >= KIT_ARMORIES || !pev_valid(ent))
		{
			continue;
		}
		new Float:o[3];
		pev(ent, pev_origin, o);
		arm[side][narm[side] * 3] = o[0];
		arm[side][narm[side] * 3 + 1] = o[1];
		arm[side][narm[side] * 3 + 2] = o[2];
		narm[side]++;
	}
}

/*
 * The Armory's restock (owner, 2026-12-21: "an Armory also refills munitions and throwables"): the kit armed again in full (give_now:
 * every gun's spare clips, the throwables up to the kit's count, the tools, the armour), the class's health and the Medic's medpack,
 * with a note that says what came back. At most once every st_loadout_resupply seconds a player, whether he stays at the Armory or
 * walks away and back (the cooldown is his, not the visit's).
 */
armory_resupply(id)
{
	if (!is_user_alive(id))
	{
		return;
	}
	g_resupply_at[id] = get_gametime() + get_pcvar_float(g_cv_resupply);
	give_now(id);
	new hp = tsm_class_hp(id);
	if (hp > 0 && get_user_health(id) < hp)
	{
		set_user_health(id, hp);
	}
	new bool:refilled = g_have_medic && st_medpack_refill(id) != 0;
	new kits = g_have_sentry ? st_sentry_restock(id) : 0;   // an Engineer's sentry kits back up to st_sentry_carry (st_sentry)
	new pads = g_have_tpad ? st_tpad_restock(id) : 0;       // and his teleporters (st_tpad)
	new what[128], n = 0, side = player_side(id), cls = player_class(id);
	for (new slot = ST_SLOT_PRIMARY; slot <= ST_SLOT_GADGET; slot++)
	{
		new row = kit_row(id, cls, slot), label[48];
		if (row < 0)
		{
			continue;
		}
		kit_label(row, side, label, charsmax(label));
		if (label[0])
		{
			n += formatex(what[n], charsmax(what) - n, "%s%s", n ? ", " : "", label);
		}
	}
	new kitline[56], kl = 0;
	kitline[0] = EOS;
	if (kits > 0)
	{
		kl = formatex(kitline, charsmax(kitline), ", %d sentry kit%s", kits, kits == 1 ? "" : "s");
	}
	if (pads > 0)
	{
		formatex(kitline[kl], charsmax(kitline) - kl, ", %d teleporter%s", pads, pads == 1 ? "" : "s");
	}
	st_notify(id, ST_NK_KIT, ST_NF_GOOD | ST_NF_PERSONAL, 0, "Armory", "", "Armory: restocked %s; health and armour%s%s. Again in %d s. Press E on it to change your kit and class.",
		n ? what : "your kit", refilled ? ", medpack refilled" : "", kitline, get_pcvar_num(g_cv_resupply));
}

/// A player walks up to an Armory of his side: ammunition, health and armour (once every st_loadout_resupply s). No menu comes up: the Armory's is
/// opened with E (st_menu_ctx, "Change kit").
at_armory(id)
{
	new Float:now = get_gametime();
	new c = pending_class(id);
	if (c && class_now(id, c))
	{
		// a class picked on the way here goes on now: the full re-arm of class_now is the Armory's resupply too
		g_resupply_at[id] = now + get_pcvar_float(g_cv_resupply);
		st_notify(id, ST_NK_KIT, ST_NF_GOOD | ST_NF_PERSONAL, 0, "Armory", "", "Armory: you are %s now, with your kit on.", g_class_name[c]);
	}
	else if (now >= g_resupply_at[id])
	{
		armory_resupply(id);
	}
}

/* ---- the spawn points ------------------------------------------------------------------------------- */

/// The usable spawn point of a side nearest the front: the nearest zone the side does not hold (St_SpawnDefault). 0: none.
front_spawn(side)
{
	new list[ST_MAX_SPAWNS], usable[ST_MAX_SPAWNS], dist[ST_MAX_SPAWNS];
	new n = st_spawn_list(side, list, ST_MAX_SPAWNS);
	if (n <= 0)
	{
		return 0;
	}
	new Float:zorg[ST_MAX_ZONES][3], nz = 0;
	new zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		if (st_zone_owner(z) == side)
		{
			continue;
		}
		new name[2], Float:radius, Float:height, base, start;
		if (st_zone_info(z, name, charsmax(name), zorg[nz], radius, height, base, start))
		{
			nz++;
		}
	}
	for (new i = 0; i < n; i++)
	{
		usable[i] = 1;
		dist[i] = -1;
		new s, kind, bool:ready, Float:org[3];
		if (!st_spawn_info(list[i], s, kind, ready, org))
		{
			usable[i] = 0;
			continue;
		}
		for (new z = 0; z < nz; z++)
		{
			new d = floatround(get_distance_f(org, zorg[z]));
			if (dist[i] < 0 || d < dist[i])
			{
				dist[i] = d;
			}
		}
	}
	new pick = St_SpawnDefault(n, usable, dist, -1);
	return (pick >= 0) ? list[pick] : 0;
}

/// Units from a place to the nearest zone the side does not hold; -1 when it holds them all.
Float:front_far(side, const Float:org[3])
{
	new Float:best = -1.0, zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		new name[2], Float:at[3], Float:radius, Float:height, base, start;
		if (st_zone_owner(z) == side || !st_zone_info(z, name, charsmax(name), at, radius, height, base, start))
		{
			continue;
		}
		new Float:d = get_distance_f(org, at);
		if (best < 0.0 || d < best)
		{
			best = d;
		}
	}
	return best;
}

bool:spawn_usable(h, side)
{
	if (h <= 0)
	{
		return false;
	}
	if (h > ST_SPAWN_ZONES)
	{
		return st_zone_owner(h - ST_SPAWN_ZONES) == side && st_zone_spawn_why(h - ST_SPAWN_ZONES, side) == ST_ZSW_OPEN;
	}
	new list[ST_MAX_SPAWNS];
	new n = st_spawn_list(side, list, ST_MAX_SPAWNS);
	for (new i = 0; i < n; i++)
	{
		if (list[i] == h)
		{
			return true;
		}
	}
	return false;
}

/// Whether handle h is still the point a player picked (a handle may be given to another point once its own is gone).
bool:same_point(id, h)
{
	new s, kind, bool:ready, Float:org[3];
	if (!st_spawn_info(h, s, kind, ready, org))
	{
		return false;
	}
	return get_distance_f(org, g_last_pick_org[id]) < 64.0;
}

/// A dead player's spawn point: his last pick while it is open; a pick that closed, the open one nearest it; else the front.
keep_spawn(id, side)
{
	new want = g_front[side];
	if (g_last_pick[id] == ST_SPAWN_LEADER)
	{
		new lead, why = st_party_back(id, lead);
		if (why == ST_PBK_NONE)
		{
			g_last_pick[id] = 0;   // nobody to come back to now
		}
		else if (why == ST_PBK_OPEN)
		{
			want = ST_SPAWN_LEADER;
			g_shut_told[id] = false;
		}
		else
		{
			// the pick stays, as a zone's does: the front's point until he can be taken there again
			if (!g_shut_told[id])
			{
				g_shut_told[id] = true;
				new text[24];
				back_text(why, text, charsmax(text), is_user_bot(lead) != 0);
				st_notify(id, ST_NK_RESPAWN, ST_NL_WARN | ST_NF_PERSONAL, 0, "Not at your squad yet", "", "%s. Until it can take you, you respawn at the point nearest the front.", text);
			}
		}
	}
	else if (g_last_pick[id])
	{
		new z = g_last_pick[id] > ST_SPAWN_ZONES ? g_last_pick[id] - ST_SPAWN_ZONES : 0;
		if (spawn_usable(g_last_pick[id], side) && same_point(id, g_last_pick[id]))
		{
			want = g_last_pick[id];
			g_shut_told[id] = false;
		}
		else if (z && st_zone_spawn_why(z, side) != ST_ZSW_NOT)
		{
			// his zone is shut for now: the pick stays, he comes back at the point nearest it unless it opens again before the wave
			new near = nearest_spawn(side, g_last_pick_org[id]);
			want = near ? near : g_front[side];
			if (!g_shut_told[id])
			{
				g_shut_told[id] = true;
				new where[48], why[24];
				spawn_name(g_last_pick[id], where, charsmax(where));
				zone_why_text(z, side, why, charsmax(why));
				st_notify(id, ST_NK_RESPAWN, ST_NL_WARN | ST_NF_PERSONAL, 0, "Zone closed for now", "", "%s: %s. Until it opens you respawn at the point nearest it.", where, why);
			}
		}
		else
		{
			new moved = nearest_spawn(side, g_last_pick_org[id]);
			if (moved)
			{
				new where[48];
				spawn_name(moved, where, charsmax(where));
				st_notify(id, ST_NK_RESPAWN, ST_NL_WARN | ST_NF_PERSONAL, 0, "Spawn point closed", "", "The spawn point you picked has closed: you respawn at the %s.", where);
				pick_spawn(id, moved);
				want = moved;
			}
			else
			{
				g_last_pick[id] = 0;
			}
		}
	}
	else if (is_user_bot(id) && g_have_aispawn)
	{
		new wanted = st_ai_spawn(id);   // its AI commander's: where he is needed. A person's pick is never touched
		if (wanted && spawn_usable(wanted, side))
		{
			want = wanted;
		}
	}
	if (want != st_spawn_choice(id))
	{
		st_spawn_choose(id, want);
	}
}

nearest_spawn(side, const Float:at[3])
{
	new list[ST_MAX_SPAWNS], best = 0, Float:bd = 0.0;
	new n = st_spawn_list(side, list, ST_MAX_SPAWNS);
	for (new i = 0; i < n; i++)
	{
		new s, kind, bool:ready, Float:org[3];
		if (!st_spawn_info(list[i], s, kind, ready, org))
		{
			continue;
		}
		new Float:d = get_distance_f(org, at);
		if (!best || d < bd)
		{
			best = list[i];
			bd = d;
		}
	}
	return best;
}

pick_spawn(id, h)
{
	g_last_pick[id] = h;
	g_shut_told[id] = false;
	if (h)
	{
		new s, kind, bool:ready;
		st_spawn_info(h, s, kind, ready, g_last_pick_org[id]);
	}
}

/// Why nobody comes back beside the leader (squad: a bot of his squad) now, as the card and the tab say it; "" while he may.
back_text(why, out[], len, bool:squad = false)
{
	switch (why)
	{
		case ST_PBK_OPEN: out[0] = EOS;
		case ST_PBK_DOWN: copy(out, len, squad ? "All are down" : "He is down");
		case ST_PBK_FIRE: copy(out, len, "Under fire");
		case ST_PBK_FOE: copy(out, len, "Enemy near");
		case ST_PBK_ZONE: copy(out, len, "In a contested zone");
		case ST_PBK_BASE: copy(out, len, "At an enemy base");
		case ST_PBK_ROOM: copy(out, len, squad ? "No room by them" : "No room by him");
		default: copy(out, len, "No squad");
	}
}

/// Why nobody comes back at a zone now, as the cards and the tab say it; "" while it is open.
zone_why_text(z, side, out[], len)
{
	switch (st_zone_spawn_why(z, side))
	{
		case ST_ZSW_OPEN:
		{
			out[0] = EOS;
		}
		case ST_ZSW_TAKEN:
		{
			copy(out, len, "Being taken");
		}
		case ST_ZSW_FOE:
		{
			copy(out, len, "Enemy near");
		}
		case ST_ZSW_FRESH:
		{
			formatex(out, len, "Held under %d s", ST_ZSP_HELD);
		}
		default:
		{
			copy(out, len, "Not yours");
		}
	}
}

/// The zones a side holds that its people may pick, open or not, at most `most`: those nearest the front, in the zones' order, so that a card keeps
/// its key while others open and shut.
held_zones(side, out[], most)
{
	new all[ST_MAX_ZONES], Float:far[ST_MAX_ZONES], n = 0, zones = min(st_zone_count(), ST_MAX_ZONES);
	for (new z = 1; z <= zones; z++)
	{
		new s, kind, bool:ready, Float:org[3];
		if (st_spawn_info(ST_SPAWN_ZONES + z, s, kind, ready, org) && s == side)
		{
			far[n] = front_far(side, org);
			all[n++] = ST_SPAWN_ZONES + z;
		}
	}
	while (n > most)
	{
		new worst = 0;
		for (new i = 1; i < n; i++)
		{
			if (far[i] > far[worst])
			{
				worst = i;
			}
		}
		n--;
		for (new i = worst; i < n; i++)
		{
			all[i] = all[i + 1];
			far[i] = far[i + 1];
		}
	}
	for (new i = 0; i < n; i++)
	{
		out[i] = all[i];
	}
	return n;
}

/// "Barracks, zone B (Ridge)" or "Radio, near zone D": the point named by the zone it stands in or is nearest to. A zone: "Zone B (Ridge)".
spawn_name(h, out[], len)
{
	if (h == ST_SPAWN_LEADER)
	{
		copy(out, len, "your squad");
		return;
	}
	new s, kind, bool:ready, Float:org[3];
	if (!st_spawn_info(h, s, kind, ready, org))
	{
		formatex(out, len, "spawn %d", h);
		return;
	}
	new kname[12];
	switch (kind)
	{
		case ST_SPAWN_BARRACKS:
		{
			copy(kname, charsmax(kname), "Barracks");
		}
		case ST_SPAWN_RADIO:
		{
			copy(kname, charsmax(kname), "Radio");
		}
		case ST_SPAWN_APC:
		{
			copy(kname, charsmax(kname), "APC");
		}
		default:
		{
			copy(kname, charsmax(kname), "Spawn");
		}
	}
	new best = 0, Float:bd = 0.0, Float:brad = 0.0, bname[24], bletter = 0;
	new zones = st_zone_count();
	for (new z = 1; z <= zones; z++)
	{
		new name[24], Float:zorg[3], Float:radius, Float:height, base, start;
		new letter = st_zone_info(z, name, charsmax(name), zorg, radius, height, base, start);
		if (!letter)
		{
			continue;
		}
		new Float:d = get_distance_f(org, zorg);
		if (!best || d < bd)
		{
			best = z;
			bd = d;
			brad = radius;
			bletter = letter;
			copy(bname, charsmax(bname), name);
		}
	}
	if (!best)
	{
		formatex(out, len, "%s %d", kname, h);
		return;
	}
	new zone[40];
	if (bname[0] && !equal(bname, "?"))
	{
		formatex(zone, charsmax(zone), "zone %c (%s)", bletter, bname);
	}
	else
	{
		formatex(zone, charsmax(zone), "zone %c", bletter);
	}
	if (kind == ST_SPAWN_ZONE)
	{
		copy(out, len, zone);
		out[0] = 'Z';
		return;
	}
	formatex(out, len, "%s, %s%s", kname, bd <= brad ? "" : "near ", zone);
}

/* ---- the window ------------------------------------------------------------------------------------- */

/// Sends a menu: on an H9 game a panel that asks for the mouse, else the text menu; both answer the same keys.
send_menu(id, keys, const text[], time, const amx[], const panel[], const title[])
{
	// st-window: fallback -- the kit menu's sender: every way in asks st_menu_open / has_window first (task_open_death, cmd_loadout, the Armory, the spawn); within the menu its own pages
	if (h9vgui_supported(id))
	{
		h9vgui_menu_from_text(text, panel, title);
		h9vgui_menu_mouse(true);
	}
	h9vgui_menu_send(id, keys, text, time, amx);
}

/// The page of the kit menu he has open (its menu id), 0 none.
menu_page(id)
{
	static page[4];
	if (!page[0])
	{
		page[0] = register_menuid(MENU_MAIN);
		page[1] = register_menuid(MENU_CLASS);
		page[2] = register_menuid(MENU_SLOT);
		page[3] = register_menuid(MENU_SPAWN);
	}
	new menu, keys;
	get_user_menu(id, menu, keys);
	for (new i = 0; menu > 0 && i < sizeof page; i++)
	{
		if (menu == page[i])
		{
			return menu;
		}
	}
	return 0;
}

/// He sat down in a vehicle: the kit menu goes, it would hide a third of what he drives or shoots at.
public st_vehicle_crew(ent, id, seat, bool:in)
{
	if (in && active() && valid_id(id) && is_user_connected(id) && !is_user_bot(id) && menu_page(id) != 0)
	{
		g_edit_cls[id] = 0;
		show_menu(id, 0, "^n", 1);
	}
}

/// The class the window shows: the one he picked in it, else the one asked for, else the one he plays, else his last.
edit_class(id)
{
	if (St_KitClass(g_edit_cls[id]))
	{
		return g_edit_cls[id];
	}
	new cls = g_next_cls[id];
	if (!St_KitClass(cls))
	{
		cls = player_class(id);
	}
	if (!St_KitClass(cls))
	{
		cls = St_KitClass(g_last_cls[id]) ? g_last_cls[id] : 1;
	}
	g_edit_cls[id] = cls;
	return cls;
}

/// The spawn row's text: where he respawns, or why nobody does.
bool:spawn_line(id, side, out[], len)
{
	new list[ST_MAX_SPAWNS];
	if (side < 1 || st_spawn_list(side, list, ST_MAX_SPAWNS) <= 0)
	{
		if (side >= 1 && st_phase() < ST_PHASE_PLAY)
		{
			copy(out, len, "your base (before play)");
			return true;
		}
		copy(out, len, "no barracks: respawn blocked");
		return false;
	}
	new h = st_spawn_choice(id);
	if (!h || !spawn_usable(h, side))
	{
		h = g_front[side] ? g_front[side] : list[0];
	}
	spawn_name(h, out, len);
	return true;
}

show_main(id, time)
{
	if (!valid_id(id) || is_user_bot(id) || !active())
	{
		return;
	}
	new cls = edit_class(id), side = player_side(id), playing = player_class(id);
	new text[512], len = 0, keys = (1 << 9), label[40];

	len += formatex(text[len], charsmax(text) - len, "\yKit and spawn^n");
	new phase = st_phase();
	if (!is_user_alive(id))
	{
		if (side >= 1 && phase >= ST_PHASE_VOTE && phase <= ST_PHASE_PLAY && !st_can_respawn(side))
		{
			new list[ST_MAX_SPAWNS];
			len += formatex(text[len], charsmax(text) - len, "\r%s^n^n",
				st_spawn_list(side, list, ST_MAX_SPAWNS) > 0 ? (supply_on(list[0]) ? "No supplies for a respawn: you wait" : "No credits for a respawn: you wait") : "No barracks: respawn blocked");
		}
		else
		{
			len += formatex(text[len], charsmax(text) - len, "\dYou respawn at the next wave^n^n");
		}
	}
	else if (apply_now(id) && cls == playing)
	{
		len += formatex(text[len], charsmax(text) - len, "\dChanges go on at once%s^n^n", g_at_armory[id] ? " (Armory)" : "");
	}
	else
	{
		len += formatex(text[len], charsmax(text) - len, "\dChanges go on at your next spawn^n^n");
	}

	if (cls != playing && St_KitClass(playing))
	{
		len += formatex(text[len], charsmax(text) - len, "\y1. \wClass  \y%s (next spawn)^n", g_class_name[cls]);
	}
	else
	{
		len += formatex(text[len], charsmax(text) - len, "\y1. \wClass  \y%s^n", g_class_name[cls]);
	}
	keys |= (1 << 0);
	for (new slot = ST_SLOT_PRIMARY; slot <= ST_SLOT_ARMOUR; slot++)
	{
		kit_label(kit_row(id, cls, slot), side, label, charsmax(label));
		len += formatex(text[len], charsmax(text) - len, "\y%d. \w%s  \y%s^n", slot + 1, g_slot_name[slot], label);
		keys |= (1 << slot);
	}
	new where[48];
	if (spawn_line(id, side, where, charsmax(where)))
	{
		len += formatex(text[len], charsmax(text) - len, "\y6. \wSpawn  \y%s^n", where);
	}
	else
	{
		len += formatex(text[len], charsmax(text) - len, "\r6. Spawn  %s^n", where);
	}
	keys |= (1 << 5);
	len += formatex(text[len], charsmax(text) - len, "^n\y7. \w%s^n", can_apply(id) ? "Apply now" : "Ready");
	keys |= (1 << 6);
	formatex(text[len], charsmax(text) - len, "^n\y0. \wClose");
	send_menu(id, keys, text, time, MENU_MAIN, "stkit.main", "Kit and spawn");
}

public main_key(id, key)
{
	if (!valid_id(id) || !active())
	{
		return PLUGIN_HANDLED;
	}
	switch (key)
	{
		case 0:
		{
			show_class(id);
		}
		case 1, 2, 3, 4:
		{
			show_slot(id, key);
		}
		case 5:
		{
			show_spawn(id);
		}
		case 6:
		{
			if (is_user_alive(id) && can_apply(id))
			{
				new msg[96];
				apply_request(id, msg, charsmax(msg));
				st_notify(id, ST_NK_KIT, ST_NF_GOOD | ST_NF_PERSONAL, 0, "Kit on", "", "%s", msg);
			}
		}
	}
	return PLUGIN_HANDLED;
}

show_class(id)
{
	new side = player_side(id), playing = player_class(id), cls = edit_class(id);
	new text[512], len = 0, keys = (1 << 9);
	len += formatex(text[len], charsmax(text) - len, "\yClass^n\dFrom your next spawn, at once at an Armory^n^n");
	for (new c = 1; c <= ST_KIT_CLASSES; c++)
	{
		new lim = class_limit(c);
		new taken = class_taken(c, side, id);
		new tag[16];
		tag[0] = EOS;
		if (c == playing)
		{
			copy(tag, charsmax(tag), "  (yours)");
		}
		else if (c == cls)
		{
			copy(tag, charsmax(tag), "  (next)");
		}
		if (lim <= 0)
		{
			len += formatex(text[len], charsmax(text) - len, "\y%d. \w%s\y%s^n", c, g_class_name[c], tag);
		}
		else if (!St_ClassOpen(lim, taken, c == playing))
		{
			len += formatex(text[len], charsmax(text) - len, "\d%d. %s  (full)^n", c, g_class_name[c]);
		}
		else
		{
			len += formatex(text[len], charsmax(text) - len, "\y%d. \w%s  \d%d left\y%s^n", c, g_class_name[c], lim - taken, tag);
		}
		keys |= (1 << (c - 1));
	}
	formatex(text[len], charsmax(text) - len, "^n\y0. \wBack");
	send_menu(id, keys, text, -1, MENU_CLASS, "stkit.class", "Class");
}

/// How many of a side play class c or have asked for it, the player himself not counted.
class_taken(c, side, skip)
{
	new n = 0;
	for (new i = 1; i < KIT_SLOTS; i++)
	{
		if (i == skip || !is_user_connected(i) || player_side(i) != side)
		{
			continue;
		}
		if ((g_next_cls[i] ? g_next_cls[i] : player_class(i)) == c)
		{
			n++;
		}
	}
	return n;
}

public class_key(id, key)
{
	if (!valid_id(id) || !active())
	{
		return PLUGIN_HANDLED;
	}
	if (key == 9)
	{
		show_main(id, -1);
		return PLUGIN_HANDLED;
	}
	new c = key + 1;
	if (!St_KitClass(c))
	{
		return PLUGIN_HANDLED;
	}
	new msg[80];
	if (!pick_class(id, c, msg, charsmax(msg)))
	{
		st_notify(id, ST_NK_KIT, ST_NF_PERSONAL, 0, "Loadout", "", "%s", msg);
		show_class(id);
		return PLUGIN_HANDLED;
	}
	if (msg[0])
	{
		st_notify(id, ST_NK_KIT, ST_NF_PERSONAL, 0, "Loadout", "", "%s", msg);
	}
	show_main(id, -1);
	return PLUGIN_HANDLED;
}

/// Picks class c for a player (the kit menu's and the Strategy window's): false with the reason when the side has all it may. msg says what
/// happens, "" when nothing changes.
bool:pick_class(id, c, msg[], len)
{
	msg[0] = EOS;
	new playing = player_class(id), lim = class_limit(c);
	if (lim > 0 && !St_ClassOpen(lim, class_taken(c, player_side(id), id), c == playing))
	{
		formatex(msg, len, "Your side has all the %ss it may (%d).", g_class_name[c], lim);
		return false;
	}
	g_edit_cls[id] = c;
	g_last_cls[id] = c;
	save_kit(id);
	if (c == playing)
	{
		g_next_cls[id] = 0;
	}
	else if (!is_user_alive(id))
	{
		set_class(id, c);
		g_next_cls[id] = 0;
		formatex(msg, len, "You respawn as %s.", g_class_name[c]);
	}
	else
	{
		g_next_cls[id] = c;
		if (class_now(id, c))
		{
			formatex(msg, len, "You are %s now, with your kit on.", g_class_name[c]);
		}
		else
		{
			formatex(msg, len, "You are %s from your next spawn.", g_class_name[c]);
		}
	}
	return true;
}

show_slot(id, slot)
{
	new cls = edit_class(id), side = player_side(id);
	new mask = (side >= 1) ? g_research[side] : 0;
	new cur = St_KitPick(cls, slot, g_want[id][cls][slot], mask);
	new n = kit_count(cls, slot);
	new text[512], len = 0, keys = (1 << 9), label[40];
	g_slot_open[id] = slot;
	len += formatex(text[len], charsmax(text) - len, "\y%s: %s^n^n", g_slot_name[slot], g_class_name[cls]);
	for (new opt = 0; opt < n && opt < 9; opt++)
	{
		new row = St_KitRow(cls, slot, opt);
		kit_label(row, side, label, charsmax(label));
		keys |= (1 << opt);
		if (!St_KitOpen(row, mask))
		{
			len += formatex(text[len], charsmax(text) - len, "\d%d. %s  needs %s^n", opt + 1, label, g_res_name[St_KitField(row, ST_KF_NEED)]);
		}
		else
		{
			len += formatex(text[len], charsmax(text) - len, "\y%d. \w%s%s^n", opt + 1, label, opt == cur ? "  \y(yours)" : "");
		}
	}
	formatex(text[len], charsmax(text) - len, "^n\y0. \wBack");
	send_menu(id, keys, text, -1, MENU_SLOT, "stkit.slot", g_slot_name[slot]);
}

public slot_key(id, key)
{
	if (!valid_id(id) || !active())
	{
		return PLUGIN_HANDLED;
	}
	new slot = g_slot_open[id];
	if (key == 9 || slot < ST_SLOT_PRIMARY || slot > ST_SLOT_ARMOUR)
	{
		show_main(id, -1);
		return PLUGIN_HANDLED;
	}
	new msg[80];
	if (!pick_option(id, slot, key, msg, charsmax(msg)))
	{
		if (msg[0])
		{
			st_notify(id, ST_NK_KIT, ST_NF_PERSONAL, 0, "Loadout", "", "%s", msg);
		}
		show_slot(id, slot);
		return PLUGIN_HANDLED;
	}
	show_main(id, -1);
	return PLUGIN_HANDLED;
}

/// Picks option opt of a slot of the class the window shows: false (with the reason, or "" for no such option) when it cannot be had.
bool:pick_option(id, slot, opt, msg[], len)
{
	msg[0] = EOS;
	new cls = edit_class(id), side = player_side(id);
	new mask = (side >= 1) ? g_research[side] : 0;
	new row = St_KitRow(cls, slot, opt);
	if (row < 0)
	{
		return false;
	}
	if (!St_KitOpen(row, mask))
	{
		formatex(msg, len, "That needs your side's %s research.", g_res_name[St_KitField(row, ST_KF_NEED)]);
		return false;
	}
	g_want[id][cls][slot] = opt;
	g_last_cls[id] = cls;
	save_kit(id);
	if (cls == player_class(id) && apply_now(id))
	{
		give_now(id);
		copy(msg, len, "Your kit is on.");
	}
	else if (cls == pending_class(id) && g_at_armory[id] && class_now(id, cls))
	{
		formatex(msg, len, "You are %s now, with your kit on.", g_class_name[cls]);
	}
	return true;
}

show_spawn(id)
{
	new side = player_side(id);
	new text[512], len = 0, keys = (1 << 9), where[48];
	len += formatex(text[len], charsmax(text) - len, "\yWhere you respawn^n^n");
	new list[ST_MAX_SPAWNS];
	new n = (side >= 1) ? st_spawn_list(side, list, ST_MAX_SPAWNS) : 0;
	for (new k = 0; k <= KIT_SPAWN_ROWS; k++)
	{
		g_spawn_keys[id][k] = 0;
	}
	if (n <= 0)
	{
		len += formatex(text[len], charsmax(text) - len, "\rNo barracks: respawn blocked^n");
	}
	else
	{
		new chosen = g_last_pick[id];
		if (g_front[side])
		{
			spawn_name(g_front[side], where, charsmax(where));
		}
		else
		{
			copy(where, charsmax(where), "the first barracks");
		}
		len += formatex(text[len], charsmax(text) - len, "\y1. \wNearest the front  \d%s%s^n", where, chosen ? "" : "  \y<");
		keys |= (1 << 0);
		new zone[KIT_SPAWN_ZONES], nz = held_zones(side, zone, KIT_SPAWN_ZONES), row = 0;
		for (new i = 0; i < n + nz && row < KIT_SPAWN_ROWS; i++)
		{
			new h = i < n ? list[i] : zone[i - n];
			if (i >= n && !spawn_usable(h, side))
			{
				continue;
			}
			row++;
			spawn_name(h, where, charsmax(where));
			g_spawn_keys[id][row] = h;
			keys |= (1 << row);
			len += formatex(text[len], charsmax(text) - len, "\y%d. \w%s%s^n", row + 1, where, (chosen == h) ? "  \y<" : "");
		}
	}
	// the side's points that cannot take anybody now, greyed, with the reason (at most three)
	new grey = 0;
	for (new h = 1; h <= ST_MAX_SPAWNS && grey < 3 && side >= 1; h++)
	{
		new s, kind, bool:ready, Float:org[3];
		if (!st_spawn_info(h, s, kind, ready, org) || s != side || spawn_usable(h, side))
		{
			continue;
		}
		spawn_name(h, where, charsmax(where));
		len += formatex(text[len], charsmax(text) - len, "\d   %s  %s^n", where, !ready ? "not ready" : (n <= 0 ? "no barracks" : "closed"));
		grey++;
	}
	formatex(text[len], charsmax(text) - len, "^n\y0. \wBack");
	send_menu(id, keys, text, -1, MENU_SPAWN, "stkit.spawn", "Where you respawn");
}

public spawn_key(id, key)
{
	if (!valid_id(id) || !active())
	{
		return PLUGIN_HANDLED;
	}
	if (key == 9)
	{
		show_main(id, -1);
		return PLUGIN_HANDLED;
	}
	new side = player_side(id);
	if (key == 0)
	{
		pick_spawn(id, 0);
		st_spawn_choose(id, g_front[side]);
		st_notify(id, ST_NK_RESPAWN, ST_NF_PERSONAL, 0, "Respawn point", "", "You respawn at the point nearest the front.");
	}
	else if (key <= KIT_SPAWN_ROWS)
	{
		new h = g_spawn_keys[id][key];
		if (h && st_spawn_choose(id, h))
		{
			pick_spawn(id, h);
			new where[48];
			spawn_name(h, where, charsmax(where));
			st_notify(id, ST_NK_RESPAWN, ST_NF_PERSONAL, 0, "Respawn point", "", "You respawn at %s%s.", h > ST_SPAWN_ZONES ? "" : "the ", where);
		}
		else
		{
			st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Respawn point", "", "That spawn point cannot take anybody now.");
		}
	}
	show_main(id, -1);
	return PLUGIN_HANDLED;
}

/* ---- commands --------------------------------------------------------------------------------------- */

public cmd_block_buy(id)
{
	if (!active() || !get_pcvar_num(g_cv_block_buy))
	{
		return PLUGIN_CONTINUE;
	}
	return PLUGIN_HANDLED;   // silent: the menu sends one per item
}

public cmd_turret(id)
{
	if (!active() || !valid_id(id))
	{
		return PLUGIN_CONTINUE;
	}
	new amount, gadget = kit_gadget(id, amount);
	if (gadget == ST_GADGET_AMMO || gadget == ST_GADGET_SHIELD)
	{
		st_notify(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "No turret", "", "Your kit carries the %s, not the turret: change your gadget with .loadout.",
			gadget == ST_GADGET_AMMO ? "ammo pack" : "combat shielding");
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

/// .class: on a Strategy map the window's Loadout tab (its class row), never ts_matchmode's siege class menu.
public cmd_class(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (valid_id(id) && !is_user_bot(id))
	{
		open_window(id);
	}
	return PLUGIN_HANDLED;
}

/// .ready in the lobby: ts_matchmode's ready-up never begins a Strategy match; the lobby does, when its time is up (2.1, amx_st_start).
public cmd_ready(id)
{
	if (!active() || st_phase() != ST_PHASE_LOBBY)
	{
		return PLUGIN_CONTINUE;
	}
	if (valid_id(id))
	{
		st_notify(id, ST_NK_MATCH, ST_NF_PERSONAL, 0, "Lobby", "", "No .ready in Strategy: the lobby begins the match when its time is up.");
	}
	return PLUGIN_HANDLED;
}

public cmd_loadout(id)
{
	if (!active())
	{
		return PLUGIN_CONTINUE;
	}
	if (valid_id(id) && !is_user_bot(id))
	{
		g_edit_cls[id] = 0;
		if (!(st_menu_live() && st_menu_open(id, ST_TAB_LOADOUT)))
		{
			show_main(id, -1);
		}
	}
	return PLUGIN_HANDLED;
}

/// The commander's chair changed: the new commander gets the construction kit now, if he lives and does not carry it.
public st_commander_changed(side, now, old)
{
	if (!active() || !valid_id(now) || !is_user_alive(now))
	{
		return;
	}
	new count;
	new w = tool_weapon(g_cv_ckit, count);
	if (w > 0)
	{
		ts_setuserslots(now, 999);
		ts_giveweapon(now, w, count, 0);
	}
}

public cmd_research(id, level, cid)
{
	if (!St_DevAccess(id, level, cid, 3))
	{
		return PLUGIN_HANDLED;
	}
	if (!active())
	{
		console_print(id, "[ST KIT] Not a Strategy map.");
		return PLUGIN_HANDLED;
	}
	new a[8], b[8], c[4];
	read_argv(1, a, charsmax(a));
	read_argv(2, b, charsmax(b));
	read_argv(3, c, charsmax(c));
	new side = str_to_num(a);
	new bool:done = !c[0] || str_to_num(c) != 0;
	if (!St_IsSide(side))
	{
		console_print(id, "[ST KIT] Usage: amx_st_research <1|2> <item 1-%d|all> [1|0]", ST_RES_COUNT);
		return PLUGIN_HANDLED;
	}
	if (equali(b, "all"))
	{
		for (new item = 1; item <= ST_RES_COUNT; item++)
		{
			research_set(side, item, done);
		}
		console_print(id, "[ST KIT] Side %d: every research item %s.", side, done ? "finished" : "taken back");
		return PLUGIN_HANDLED;
	}
	new item = str_to_num(b);
	if (item < 1 || item > ST_RES_COUNT)
	{
		console_print(id, "[ST KIT] Items run 1 to %d.", ST_RES_COUNT);
		return PLUGIN_HANDLED;
	}
	research_set(side, item, done);
	console_print(id, "[ST KIT] Side %d: %s %s.", side, g_res_name[item], done ? "finished" : "taken back");
	return PLUGIN_HANDLED;
}

public cmd_kit(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	console_print(id, "[ST KIT] st_loadout build %s, %s; armories %s; research side 1 %d, side 2 %d.", KIT_BUILD,
		active() ? "on (a Strategy map)" : "inert", g_have_bld ? "from the core" : "not found (no st_building_info)",
		g_research[1], g_research[2]);
	new target = id;
	if (read_argc() > 1)
	{
		new arg[32];
		read_argv(1, arg, charsmax(arg));
		target = cmd_target(id, arg, CMDTARGET_ALLOW_SELF);
	}
	if (!valid_id(target))
	{
		return PLUGIN_HANDLED;
	}
	new name[32], label[40];
	get_user_name(target, name, charsmax(name));
	new cls = player_class(target), side = player_side(target);
	console_print(id, "[ST KIT] %s: side %d, class %d (next %d), key %s, spawn pick %d (core %d).", name, side, cls,
		g_next_cls[target], g_key[target][0] ? g_key[target] : "(none: not stored)", g_last_pick[target], st_spawn_choice(target));
	for (new slot = ST_SLOT_PRIMARY; slot <= ST_SLOT_ARMOUR; slot++)
	{
		kit_label(kit_row(target, cls, slot), side, label, charsmax(label));
		console_print(id, "   %s: %s", g_slot_name[slot], label);
	}
	for (new c = 1; c <= ST_KIT_CLASSES; c++)
	{
		if (g_class_secs[target][c])
		{
			console_print(id, "   played %s %d s", g_class_name[c], g_class_secs[target][c]);
		}
	}
	return PLUGIN_HANDLED;
}

/* ---- research ------------------------------------------------------------------------------------- */

bool:research_set(side, item, bool:done)
{
	if (!St_IsSide(side) || item < 1 || item > KIT_RES_MAX)
	{
		return false;
	}
	new bit = St_ResearchBit(item);
	new was = g_research[side];
	if (done)
	{
		g_research[side] |= bit;
	}
	else
	{
		g_research[side] &= ~bit;
	}
	if (was == g_research[side])
	{
		return false;
	}
	if (g_fw_research != -1)
	{
		new ret;
		ExecuteForward(g_fw_research, ret, side, item, done);
	}
	return true;
}

/* ---- the match's end: the class time for ranking ---------------------------------------------- */

public st_match_won(winner, reasons)
{
	if (!active())
	{
		return;
	}
	for (new id = 1; id < KIT_SLOTS; id++)
	{
		if (!is_user_connected(id) || is_user_bot(id))
		{
			continue;
		}
		new line[192], p = 0, name[32];
		for (new c = 1; c <= ST_KIT_CLASSES; c++)
		{
			if (g_class_secs[id][c])
			{
				p += formatex(line[p], charsmax(line) - p, "%s%s %ds", p ? ", " : "", g_class_name[c], g_class_secs[id][c]);
			}
		}
		if (p)
		{
			get_user_name(id, name, charsmax(name));
			log_amx("[ST KIT] class time: %s <%s> side %d: %s", name, g_key[id][0] ? g_key[id] : "-", player_side(id), line);
		}
	}
}

/* ---- the natives -------------------------------------------------------------------------------- */

public nat_research_done(plugin, params)
{
	new side = get_param(1);
	if (!St_IsSide(side) || !active())
	{
		return 0;
	}
	return St_ResearchHas(g_research[side], get_param(2)) ? 1 : 0;
}

public nat_research_mask(plugin, params)
{
	new side = get_param(1);
	return (St_IsSide(side) && active()) ? g_research[side] : 0;
}

public nat_research_set(plugin, params)
{
	if (!active())
	{
		return 0;
	}
	return research_set(get_param(1), get_param(2), get_param(3) != 0) ? 1 : 0;
}

public nat_kit_gadget(plugin, params)
{
	new id = get_param(1), amount = 0, g = ST_GADGET_NONE;
	if (active() && valid_id(id))
	{
		g = kit_gadget(id, amount);
	}
	set_param_byref(2, amount);
	return g;
}

public nat_kit_armour(plugin, params)
{
	new id = get_param(1);
	if (!active() || !valid_id(id))
	{
		return 0;
	}
	new row = kit_row(id, player_class(id), ST_SLOT_ARMOUR);
	return (row >= 0) ? St_KitField(row, ST_KF_AMOUNT) : 0;
}

public nat_class_time(plugin, params)
{
	new id = get_param(1), c = get_param(2);
	if (id < 1 || id >= KIT_SLOTS || !St_KitClass(c))
	{
		return 0;
	}
	return g_class_secs[id][c];
}

/// st_class_now(id, cls): class_now for the plugin that gives the bots their classes (st_bots).
public nat_class_now(plugin, params)
{
	new id = get_param(1);
	return (active() && valid_id(id) && class_now(id, get_param(2))) ? 1 : 0;
}

/* ---- what a player carries against his kit (st_bots) ---------------------------------------------------- */

/// The game tells a client each weapon he starts or stops owning (WStatus: type, owned, clip), after a spawn all of them (ResetHUD first).
public msg_wstatus(msg, dest, id)
{
	if (id >= 1 && id < KIT_SLOTS)
	{
		new w = get_msg_arg_int(1);
		if (w >= 1 && w < 64)
		{
			new bit = 1 << (w & 31);
			g_own[id][w >> 5] = get_msg_arg_int(2) ? (g_own[id][w >> 5] | bit) : (g_own[id][w >> 5] & ~bit);
		}
	}
}

public msg_resethud(msg, dest, id)
{
	if (id >= 1 && id < KIT_SLOTS)
	{
		g_own[id][0] = g_own[id][1] = 0;
	}
}

bool:owns(id, w)
{
	return w >= 1 && w < 64 && (g_own[id][w >> 5] & (1 << (w & 31))) != 0;
}

/// A weapon that is nobody's fault to carry: the briefcase, the rocket launcher (st_antiveh's), whatever is no gun or blade of TS's.
bool:no_fault(w)
{
	return w == 29 || w == 38 || w == 41 || w > 45;
}

public nat_kit_look(plugin, params)
{
	new id = get_param(1), extra = 0, missing = 0, n = 0;
	if (!active() || !valid_id(id) || !is_user_alive(id) || !St_KitClass(player_class(id)))
	{
		return -1;
	}
	new wpn[TSM_LOADOUT_MAX], clips[TSM_LOADOUT_MAX];
	new k = kit_weapons(id, player_class(id), wpn, clips, TSM_LOADOUT_MAX, false);
	for (new w = 1; w < 64; w++)
	{
		if (!owns(id, w))
		{
			continue;
		}
		n++;
		if (!extra && !no_fault(w) && !in_list(w, wpn, k))
		{
			extra = w;
		}
	}
	for (new i = 0; i < k && !missing; i++)
	{
		if (wpn[i] != 24 && !owns(id, wpn[i]))
		{
			missing = wpn[i];
		}
	}
	set_param_byref(2, extra);
	set_param_byref(3, missing);
	return n;
}

bool:in_list(w, const list[], n)
{
	for (new i = 0; i < n; i++)
	{
		if (list[i] == w)
		{
			return true;
		}
	}
	return false;
}

public bool:nat_kit_owns(plugin, params)
{
	new id = get_param(1);
	return valid_id(id) && owns(id, get_param(2));
}

public nat_kit_give(plugin, params)
{
	new id = get_param(1), cls = get_param(2);
	if (!active() || !valid_id(id) || !is_user_alive(id) || !is_user_bot(id))
	{
		return 0;
	}
	if (cls && cls != player_class(id))
	{
		if (!St_KitClass(cls))
		{
			return 0;
		}
		set_class(id, cls);
		g_next_cls[id] = 0;
	}
	if (!St_KitClass(player_class(id)))
	{
		return 0;
	}
	set_user_armor(id, 0);
	new hp = tsm_class_hp(id);
	if (hp > 0 && get_user_health(id) < hp)
	{
		set_user_health(id, hp);
	}
	g_bot_shield[id] = St_ShieldBot(shield_here(), get_pcvar_num(g_cv_shield_bots), random_num(0, 99));
	give_now(id);
	if (g_have_medic)
	{
		st_medpack_refill(id);
	}
	refresh_model(id);
	hold_first(id);
	return 1;
}

public nat_kit_tidy(plugin, params)
{
	new id = get_param(1), n = 0;
	if (!active() || !valid_id(id) || !is_user_alive(id) || !is_user_bot(id) || !St_KitClass(player_class(id)))
	{
		return 0;
	}
	new wpn[TSM_LOADOUT_MAX], clips[TSM_LOADOUT_MAX], ws[TSWS_SIZE];
	new k = kit_weapons(id, player_class(id), wpn, clips, TSM_LOADOUT_MAX, false);
	for (new w = 1; w < 64; w++)
	{
		if (owns(id, w) && !no_fault(w) && !in_list(w, wpn, k))
		{
			ts_takeweapon(id, w, ws);
			n++;
		}
	}
	if (n)
	{
		hold_first(id);
	}
	return n;
}

/// The kit's first gun into the hands ("weapon_<id>" is the game's own select): TS leaves the last weapon given or picked up there.
hold_first(id)
{
	new wpn[TSM_LOADOUT_MAX], clips[TSM_LOADOUT_MAX], cmd[16];
	new k = kit_weapons(id, player_class(id), wpn, clips, TSM_LOADOUT_MAX, false);
	for (new i = 0; i < k; i++)
	{
		if (wpn[i] != 24 && owns(id, wpn[i]))
		{
			formatex(cmd, charsmax(cmd), "weapon_%d", wpn[i]);
			engclient_cmd(id, cmd);
			return;
		}
	}
}

/* ---- the Strategy window's Loadout and Spawn tabs, and the Armory's and the barracks' context rows (st_menu, STRATEGY 15.8) ---- */

new const g_class_tip[ST_KIT_CLASSES + 1][] = {"",
	"Rifles and grenades: the front line.",
	"Builds, repairs twice as fast, places defences; has a satchel and two teleporters.",
	"A long rifle, and the designator that marks targets.",
	"Heavy guns and a rocket launcher: holds a line, breaks vehicles.",
	"Shotguns and demolition charges for enemy buildings.",
	"Heals teammates with the medpack (E on a teammate).",
	"Carries the respawn radio: one per eight players.",
	"Light and quick: scouting and the far zones."};

public st_menu_build(id, tab, page)
{
	if (!active() || !valid_id(id))
	{
		return;
	}
	g_look_tab[id] = tab;
	g_look_page[id] = page;
	if (tab == ST_TAB_LOADOUT)
	{
		if (page == 1)
		{
			menu_classes(id);
		}
		else if (page >= 11 && page <= 10 + ST_SLOT_ARMOUR)
		{
			menu_options(id, page - 10);
		}
		else
		{
			menu_kit(id);
		}
	}
	else if (tab == ST_TAB_SPAWN)
	{
		menu_spawns(id);
	}
}

menu_kit(id)
{
	new cls = edit_class(id), side = player_side(id), playing = player_class(id);
	new bool:now = can_apply(id);
	new note[34], label[40], tip[96], action[8];
	if (cls != playing && St_KitClass(playing))
	{
		copy(note, charsmax(note), "from your next spawn");
	}
	else
	{
		copy(note, charsmax(note), now ? (g_at_armory[id] ? "at the Armory: at once" : "changes go on at once") : "changes: next spawn");
	}
	st_menu_row(STM_HEAD, "Class", note);
	new lim = class_limit(cls);
	if (lim > 0)
	{
		formatex(note, charsmax(note), "%d of %d taken", class_taken(cls, side, id) + 1, lim);
	}
	else
	{
		note[0] = EOS;
	}
	formatex(tip, charsmax(tip), "%s Click for the list.", g_class_tip[cls]);
	st_menu_row(STM_ON | STM_MORE | STM_SEL, g_class_name[cls], note, tip, "cls");
	st_menu_row(STM_HEAD | STM_GAP, "Kit", "");
	for (new slot = ST_SLOT_PRIMARY; slot <= ST_SLOT_ARMOUR; slot++)
	{
		kit_label(kit_row(id, cls, slot), side, label, charsmax(label));
		formatex(action, charsmax(action), "slot%d", slot);
		formatex(tip, charsmax(tip), "Your %s. More open as your side finishes its research.", g_slot_name[slot]);
		st_menu_row(STM_ON | STM_MORE, g_slot_name[slot], label, tip, action);
	}
	// the Medic's medpack (st_medic): its charges, refilled at an Armory
	if (cls == playing && LibraryExists("st_medic", LibType_Library) && cls == tsm_class_of_perk(TSM_PERK_MEDIC))
	{
		new most = 0;
		new left = st_medpack_charges(id, most);
		formatex(note, charsmax(note), "%d of %d charges", left, most);
		st_menu_row(STM_HEAD | STM_GAP, "Medpack", note);
	}
	if (!is_user_alive(id))
	{
		new where[48], why[34];
		new phase = st_phase();
		new list[ST_MAX_SPAWNS];
		if (side >= 1 && phase >= ST_PHASE_VOTE && phase <= ST_PHASE_PLAY && !st_can_respawn(side))
		{
			copy(why, charsmax(why), st_spawn_list(side, list, ST_MAX_SPAWNS) > 0 ? (supply_on(list[0]) ? "waiting for supplies" : "waiting for credits") : "blocked: no barracks");
		}
		else
		{
			spawn_line(id, side, where, charsmax(where));
			copy(why, charsmax(why), where);
		}
		// a row's value has 23 characters: the point without its zone's name
		new paren = contain(why, " (");
		if (strlen(why) > 23 && paren > 0)
		{
			why[paren] = EOS;
		}
		st_menu_row(STM_GAP, "Respawn", why, "You respawn at the next wave, at the point the Spawn tab shows.");
	}
	else
	{
		st_menu_row(now ? (STM_ON | STM_GAP) : STM_GAP, "Apply now", now ? "" : "Next spawn",
			"Saved. Goes on at once at an Armory, before play, or just after you spawn; else at your next spawn.", "apply");
	}
}

menu_classes(id)
{
	new side = player_side(id), playing = player_class(id), cls = edit_class(id);
	new note[34], action[8];
	for (new c = 1; c <= ST_KIT_CLASSES; c++)
	{
		new lim = class_limit(c);
		new taken = class_taken(c, side, id);
		new bool:open = lim <= 0 || St_ClassOpen(lim, taken, c == playing);
		if (lim <= 0)
		{
			copy(note, charsmax(note), c == 1 ? (c == playing ? "yours, no limit" : "no limit") : (c == playing ? "yours" : ""));
		}
		else if (!open)
		{
			formatex(note, charsmax(note), "Full: %d of %d", taken, lim);
		}
		else
		{
			formatex(note, charsmax(note), "%d of %d taken", taken, lim);
		}
		formatex(action, charsmax(action), "c%d", c);
		st_menu_row((open ? STM_ON : 0) | (c == cls ? STM_SEL : 0), g_class_name[c], note, g_class_tip[c], action);
	}
}

menu_options(id, slot)
{
	new cls = edit_class(id), side = player_side(id);
	new mask = (side >= 1) ? g_research[side] : 0;
	new cur = St_KitPick(cls, slot, g_want[id][cls][slot], mask);
	new n = kit_count(cls, slot);
	new label[40], note[34], action[8], tip[96];
	for (new opt = 0; opt < n && opt < 9; opt++)
	{
		new row = St_KitRow(cls, slot, opt);
		kit_label(row, side, label, charsmax(label));
		new bool:open = St_KitOpen(row, mask);
		if (!open)
		{
			formatex(note, charsmax(note), "Needs %s", g_res_name[St_KitField(row, ST_KF_NEED)]);
			if (strlen(note) > 23)   // a row's value holds 23 characters (st_menu)
			{
				copy(note, charsmax(note), St_KitField(row, ST_KF_NEED) == 3 ? "Needs Armour Rockets" : "Needs research");
			}
			formatex(tip, charsmax(tip), "Opens when your side finishes %s research at its Lab.", g_res_name[St_KitField(row, ST_KF_NEED)]);
		}
		else
		{
			copy(note, charsmax(note), opt == cur ? "yours" : "");
			formatex(tip, charsmax(tip), "%s for the %s.", g_slot_name[slot], g_class_name[cls]);
		}
		formatex(action, charsmax(action), "o%d", opt);
		st_menu_row((open ? STM_ON : 0) | (opt == cur ? STM_SEL : 0), label, note, tip, action);
	}
}

menu_spawns(id)
{
	new side = player_side(id);
	new list[ST_MAX_SPAWNS], where[48], action[12], room = 2;
	new n = (side >= 1) ? st_spawn_list(side, list, ST_MAX_SPAWNS) : 0;
	if (n <= 0)
	{
		st_menu_row(0, "No spawn point open", st_phase() < ST_PHASE_PLAY ? "your base before play" : "Build a barracks",
			"Every respawn needs a standing barracks of your side (11.0).");
	}
	else
	{
		new chosen = g_last_pick[id];
		if (g_front[side])
		{
			spawn_name(g_front[side], where, charsmax(where));
		}
		else
		{
			copy(where, charsmax(where), "the first barracks");
		}
		st_menu_row(STM_ON | (chosen ? 0 : STM_SEL), "Nearest the front", where,
			"Respawn at the open point nearest the zone your side is fighting for; it moves with the front.", "sp0");
		new zone[KIT_SPAWN_ZONES], nz = held_zones(side, zone, KIT_SPAWN_ZONES), lead, back = st_party_back(id, lead);
		if (back != ST_PBK_NONE)
		{
			new name[32], text[24];
			get_user_name(lead, name, charsmax(name));
			formatex(where, charsmax(where), is_user_bot(lead) ? "Squad (%.16s)" : "Squad leader (%.12s)", name);
			back_text(back, text, charsmax(text), is_user_bot(lead) != 0);
			formatex(action, charsmax(action), "sp%d", ST_SPAWN_LEADER);
			st_menu_row((text[0] ? 0 : STM_ON) | (chosen == ST_SPAWN_LEADER ? STM_SEL : 0), where, text[0] ? text : (chosen == ST_SPAWN_LEADER ? "yours" : ""),
				"Beside him, or in a free seat of his vehicle, while it is quiet about him.", action);
		}
		new most = KIT_TAB_ROWS - 1 - nz - (back != ST_PBK_NONE ? 1 : 0);
		n = min(n, most);
		room = most - n;
		for (new i = 0; i < n; i++)
		{
			spawn_name(list[i], where, charsmax(where));
			formatex(action, charsmax(action), "sp%d", list[i]);
			new left[24];
			supply_note(list[i], left, charsmax(left));
			st_menu_row(STM_ON | (chosen == list[i] ? STM_SEL : 0), where, left[0] ? left : (chosen == list[i] ? "yours" : ""),
				"Respawn here while it stands and no enemy is near it.", action);
		}
		// the zones the side holds: open ones to pick, the others greyed with the reason
		for (new i = 0; i < nz; i++)
		{
			new why[24];
			zone_why_text(zone[i] - ST_SPAWN_ZONES, side, why, charsmax(why));
			spawn_name(zone[i], where, charsmax(where));
			formatex(action, charsmax(action), "sp%d", zone[i]);
			st_menu_row((why[0] ? 0 : STM_ON) | (chosen == zone[i] ? STM_SEL : 0), where, why[0] ? why : (chosen == zone[i] ? "yours" : ""),
				"A held zone: open once held 20 s, with nobody taking it and no enemy within 50 m. A barracks pays as ever.", action);
		}
	}
	// the side's points that cannot take anybody now, greyed with the reason
	new grey = 0;
	for (new h = 1; h <= ST_MAX_SPAWNS && grey < min(room, 2) && side >= 1; h++)
	{
		new s, kind, bool:ready, Float:org[3];
		if (!st_spawn_info(h, s, kind, ready, org) || s != side || spawn_usable(h, side))
		{
			continue;
		}
		spawn_name(h, where, charsmax(where));
		new amount = 1, cap = 0;
		if (g_have_supply && !st_supply_barracks(h, amount, cap))
		{
			amount = 1;
		}
		st_menu_row(0, where, !ready ? "Not ready" : (amount <= 0 ? "No supplies" : "Enemy near"), "Closed while it is unbuilt, packed up or an enemy stands near it.");
		grey++;
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!active() || !valid_id(id))
	{
		return;
	}
	g_did_at[id] = get_gametime();
	new msg[80];
	if (tab == -1)
	{
		if (equal(action, "kit"))
		{
			st_menu_open(id, ST_TAB_LOADOUT);
		}
		else if (equal(action, "here", 4))
		{
			menu_spawn_pick(id, str_to_num(action[4]));
		}
		return;
	}
	if (equal(action, "cls"))
	{
		st_menu_page(id, 1);
	}
	else if (equal(action, "slot", 4))
	{
		st_menu_page(id, 10 + clamp(str_to_num(action[4]), ST_SLOT_PRIMARY, ST_SLOT_ARMOUR));
	}
	else if (action[0] == 'c' && page == 1)
	{
		new c = str_to_num(action[1]);
		if (St_KitClass(c))
		{
			new bool:ok = pick_class(id, c, msg, charsmax(msg));
			st_menu_note(id, ok ? STM_NOTE_DONE : STM_NOTE_REFUSED, "%s", msg[0] ? msg : "You play it already.");
			if (ok)
			{
				st_menu_page(id, 0);
			}
		}
	}
	else if (action[0] == 'o' && page > 10)
	{
		new bool:ok = pick_option(id, page - 10, str_to_num(action[1]), msg, charsmax(msg));
		st_menu_note(id, ok ? STM_NOTE_DONE : STM_NOTE_REFUSED, "%s", msg[0] ? msg : (ok ? "Kit saved: it goes on at your next spawn." : "That cannot be had."));
		if (ok)
		{
			st_menu_page(id, 0);
		}
	}
	else if (equal(action, "apply"))
	{
		apply_request(id, msg, charsmax(msg));
		st_menu_note(id, STM_NOTE_DONE, "%s", msg);
	}
	else if (equal(action, "sp", 2))
	{
		menu_spawn_pick(id, str_to_num(action[2]));
	}
}

/* ---- the respawn screen (STRATEGY.txt 15.12): the spawn points as cards, on a game that draws them ----------------------------- */

#define KIT_OP_SPAWN      7    // H9StNote's (h9_respawn_v2.h): how he died, where automatic goes, his kit
#define KIT_OP_SPAWNS     8    // and the points
#define KIT_SPAWN_CARDS   8
#define KIT_SPAWN_ENEMY   2    // a card's state: 0 open, 1 not ready, 2 an enemy near, 3 closed

/// This player's game draws the respawn screen: its userinfo says _h9stn 2.
bool:has_respawn(id)
{
	if (!valid_id(id) || is_user_bot(id) || player_side(id) < 1)
	{
		return false;
	}
	new info[4];
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	return info[0] >= '2' && info[0] <= '9';
}

/// The zone a point stands in or is nearest to: its letter (0 none) and its name.
spawn_zone(const Float:org[3], name[], len)
{
	new letter = 0, Float:bd = 0.0;
	name[0] = EOS;
	new zones = st_zone_count();
	for (new z = 1; z <= zones; z++)
	{
		new zname[24], Float:zorg[3], Float:radius, Float:height, base, start;
		new l = st_zone_info(z, zname, charsmax(zname), zorg, radius, height, base, start);
		if (!l)
		{
			continue;
		}
		new Float:d = get_distance_f(org, zorg);
		if (!letter || d < bd)
		{
			letter = l;
			bd = d;
			copy(name, len, equal(zname, "?") ? "" : zname);
		}
	}
	return letter;
}

/// The two messages of a dead player's respawn screen; the tick sends them again every second.
send_respawn(id)
{
	new msg = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
	if (!msg || is_user_alive(id) || !has_respawn(id))
	{
		return;
	}
	new side = player_side(id), cls = edit_class(id);
	new where[24], Float:org[3], s, kind, bool:ready;
	if (g_front[side] && st_spawn_info(g_front[side], s, kind, ready, org))
	{
		spawn_zone(org, where, charsmax(where));
	}
	new kit[90], n = 0;
	for (new slot = ST_SLOT_PRIMARY; slot <= ST_SLOT_ARMOUR; slot++)
	{
		new label[40];
		kit_label(kit_row(id, cls, slot), side, label, charsmax(label));
		if (label[0] && !equal(label, "None"))
		{
			n += formatex(kit[n], charsmax(kit) - n, "%s%s", n ? ", " : "", label);
		}
	}
	new phase = st_phase(), m = g_killer[id] ? g_kill_m[id] : -1;
	engfunc(EngFunc_MessageBegin, MSG_ONE, msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(KIT_OP_SPAWN);
	// 1: no respawn; 2 on top: for want of supplies (the client's screen says which)
	new blocked = (phase == ST_PHASE_PLAY && !st_can_respawn(side)) ? 1 : 0, at[ST_MAX_SPAWNS];
	if (blocked && st_spawn_list(side, at, ST_MAX_SPAWNS) > 0 && supply_on(at[0]))
	{
		blocked |= 2;
	}
	write_byte(blocked);
	write_byte(g_last_pick[id]);
	write_byte(cls);
	write_byte(g_killer[id]);
	write_byte(m & 255);
	write_byte((m >> 8) & 255);
	write_string(where);
	write_string(kit);
	message_end();

	// the points, then the zones; at least three cards for zones where there are as many
	new pt[KIT_SPAWN_CARDS], np = 0, zone[KIT_SPAWN_CARDS], nz = held_zones(side, zone, KIT_SPAWN_CARDS), lead, back = st_party_back(id, lead);
	new info[4];
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	if (back != ST_PBK_NONE && info[0] >= '4')
	{
		pt[np++] = ST_SPAWN_LEADER;   // first, so that it keeps its key
	}
	for (new h = 1; h <= ST_MAX_SPAWNS && np < KIT_SPAWN_CARDS - min(nz, 3); h++)
	{
		if (st_spawn_info(h, s, kind, ready, org) && s == side)
		{
			pt[np++] = h;
		}
	}
	if (nz > KIT_SPAWN_CARDS - np)
	{
		nz = held_zones(side, zone, KIT_SPAWN_CARDS - np);
	}
	for (new i = 0; i < nz; i++)
	{
		pt[np++] = zone[i];
	}
	engfunc(EngFunc_MessageBegin, MSG_ONE, msg, Float:{0.0, 0.0, 0.0}, id);
	write_byte(KIT_OP_SPAWNS);
	write_byte(np);
	for (new i = 0; i < np; i++)
	{
		if (pt[i] == ST_SPAWN_LEADER)
		{
			// kind 7 the leader, 8 a bot of his own squad: its words are the name while it is open, else why not
			back_text(back, where, 20, is_user_bot(lead) != 0);
			if (!where[0])
			{
				get_user_name(lead, where, 16);
			}
			write_byte(pt[i]);
			write_byte(is_user_bot(lead) ? 8 : 7);
			write_byte(back == ST_PBK_OPEN ? 0 : 3);
			write_byte(0);
			write_string(where);
			continue;
		}
		st_spawn_info(pt[i], s, kind, ready, org);
		new letter = spawn_zone(org, where, 16);   // 8 points in the message's 192 bytes
		if (kind == ST_SPAWN_ZONE)
		{
			// a zone: kind 4, shut because an enemy is near state 2; held too short a time kind 5 and being taken kind 6, both state 3, which a game
			// that does not know these kinds shows as "closed"
			new why = st_zone_spawn_why(pt[i] - ST_SPAWN_ZONES, side);
			write_byte(pt[i]);
			write_byte(why == ST_ZSW_FRESH ? 5 : (why == ST_ZSW_TAKEN ? 6 : ST_SPAWN_ZONE));
			write_byte(why == ST_ZSW_OPEN ? 0 : (why == ST_ZSW_FOE ? KIT_SPAWN_ENEMY : 3));
			write_byte(letter);
			write_string(where);
			continue;
		}
		for (new j = 0; j < np; j++)
		{
			// two of a kind at one place looked the same on their cards: how far from the front each is
			new s2, kind2, bool:ready2, Float:org2[3], where2[24];
			if (j != i && pt[j] != ST_SPAWN_LEADER && st_spawn_info(pt[j], s2, kind2, ready2, org2) && kind2 == kind && spawn_zone(org2, where2, 16) == letter)
			{
				new Float:far = front_far(side, org);
				if (far >= 0.0)
				{
					formatex(where, 16, "%d m to front", floatround(far / 39.37));
				}
				break;
			}
		}
		write_byte(pt[i]);
		write_byte(kind);
		write_byte(spawn_usable(pt[i], side) ? 0 : (ready ? 3 : (kind == ST_SPAWN_BARRACKS ? KIT_SPAWN_ENEMY : 1)));
		write_byte(letter);
		write_string(where);
	}
	message_end();
}

/// st_spawn_at <n>: a card of the respawn screen (0 the point nearest the front).
public cmd_spawn_at(id)
{
	if (!active() || !valid_id(id) || player_side(id) < 1)
	{
		return PLUGIN_HANDLED;
	}
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	menu_spawn_pick(id, str_to_num(arg));
	send_respawn(id);
	return PLUGIN_HANDLED;
}

/// A spawn point picked in the window or at a barracks (0: the one nearest the front).
menu_spawn_pick(id, h)
{
	new side = player_side(id);
	if (h == 0)
	{
		pick_spawn(id, 0);
		st_spawn_choose(id, g_front[side]);
		st_menu_note(id, STM_NOTE_DONE, "You respawn at the point nearest the front.");
		return;
	}
	if (st_spawn_choose(id, h))
	{
		pick_spawn(id, h);
		new where[48];
		spawn_name(h, where, charsmax(where));
		st_menu_note(id, STM_NOTE_DONE, "You respawn at %s%s.", h > ST_SPAWN_ZONES ? "" : "the ", where);
	}
	else
	{
		st_menu_note(id, STM_NOTE_REFUSED, "That spawn point cannot take anybody now.");
	}
}

/// E on the side's Armory: the kit; on one of its barracks: respawn there.
public st_menu_ctx(id, ent, kind)
{
	if (!active() || !valid_id(id) || kind != ST_CTX_BUILDING || ent <= 0)
	{
		return;
	}
	new k = pev(ent, pev_iuser1);
	if (k == ST_KIND_ARMORY)
	{
		st_menu_row(STM_ON, "Change kit", "at once here", "", "kit");
	}
	else if (k == ST_KIND_BARRACKS)
	{
		new Float:at[3];
		pev(ent, pev_origin, at);
		new side = player_side(id);
		for (new h = 1; h <= ST_MAX_SPAWNS; h++)
		{
			new s, skind, bool:ready, Float:org[3];
			if (!st_spawn_info(h, s, skind, ready, org) || s != side || skind != ST_SPAWN_BARRACKS || get_distance_f(org, at) > 700.0)
			{
				continue;
			}
			new action[12];
			formatex(action, charsmax(action), "here%d", h);
			new bool:mine = g_last_pick[id] == h;
			st_menu_row((spawn_usable(h, side) && !mine) ? STM_ON : 0, "Respawn here", mine ? "yours" : (spawn_usable(h, side) ? "" : "Closed now"), "", action);
			break;
		}
	}
}
