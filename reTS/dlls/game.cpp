/***
*
*	Copyright (c) 1996-2001, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
#include "extdll.h"
#include "eiface.h"
#include "util.h"
#include "h9_instance.h"
#include "client.h"
#include "game.h"
#include "race.h"
#include "h9_rally_srv.h"
#include "filesystem_utils.h"
#include "cbase.h"
#include "ts_gamerules.h" // TSGameRules/WeaponRestrictionByID (cmd_weaponrestriction)
#include "gamerules.h"
#include "teamplay_gamerules.h" // CHalfLifeTeamplay::ReloadTeamList (cmd_h9_teamlist)

cvar_t displaysoundlist = {"displaysoundlist", "0"};

// multiplayer server rules
cvar_t fragsleft = {"mp_fragsleft", "0", FCVAR_SERVER | FCVAR_UNLOGGED}; // Don't spam console/log files/users with this changing
cvar_t timeleft = {"mp_timeleft", "0", FCVAR_SERVER | FCVAR_UNLOGGED};	 // "      "

// multiplayer server rules
cvar_t teamplay = {"mp_teamplay", "0", FCVAR_SERVER};
cvar_t fraglimit = {"mp_fraglimit", "0", FCVAR_SERVER};
cvar_t timelimit = {"mp_timelimit", "0", FCVAR_SERVER};
cvar_t friendlyfire = {"mp_friendlyfire", "0", FCVAR_SERVER};
cvar_t falldamage = {"mp_falldamage", "0", FCVAR_SERVER};
cvar_t weaponstay = {"mp_weaponstay", "0", FCVAR_SERVER};
cvar_t forcerespawn = {"mp_forcerespawn", "1", FCVAR_SERVER};
cvar_t aimcrosshair = {"mp_autocrosshair", "1", FCVAR_SERVER};
cvar_t decalfrequency = {"decalfrequency", "30", FCVAR_SERVER};
cvar_t teamlist = {"mp_teamlist", "hitman;gordon", FCVAR_SERVER}; // TS default (ts_i386.so @0x108dd0; stock is "hgrunt;scientist")
cvar_t teammodels = {"mp_teammodels", "", FCVAR_SERVER}; // the team model lists (CHalfLifeTeamplay's constructor)
// reTS addition, not in TS 3.0 (reference/DEVIATIONS.md): how much the server forces player models.
// 0 off (a plugin or the player owns the model key), 1 TS 3.0's own forcing, 2 own team's list only.
cvar_t teammodels_force = {"mp_teammodels_force", "1", FCVAR_SERVER};
// reTS addition, not in TS 3.0 (reference/DEVIATIONS.md): 1 a team change without a kill puts the player in spectate behind a
// 5 s respawn gate, as TS 3.0 does; 0 leaves him in play (a plugin that moves a living player sets it around its jointeam).
cvar_t teamchange_spectate = {"mp_teamchange_spectate", "1", FCVAR_SERVER};
// H9: the hand light of the flashlight key (impulse 100) when the held gun has no flashlight attachment
// (player.cpp). TS 3.0 has neither the cvar nor the impulse. 0, the default: the key works only with a
// gun's flashlight attachment (bought in the buy menu); 1 gives everyone a hand light.
cvar_t flashlight = {"mp_flashlight", "0", FCVAR_SERVER};
// reTS addition, not in TS 3.0 (reference/DEVIATIONS.md): present and 1 when this game library has the PPSh-41 (weapon
// 39), so a plugin can give a library without it another gun.
cvar_t h9_ppsh41 = {"h9_ppsh41", "1", FCVAR_SERVER};
// Likewise for the laser rifle (weapon 40).
cvar_t h9_laserrifle = {"h9_laserrifle", "1", FCVAR_SERVER};
// Likewise for the red laser MG42 (weapon 42).
cvar_t h9_mg42 = {"h9_mg42", "1", FCVAR_SERVER};
// Likewise for the smart pistol (weapon 43) and the smart SMG (weapon 44).
cvar_t h9_smartpistol = {"h9_smartpistol", "1", FCVAR_SERVER};
cvar_t h9_smartsmg = {"h9_smartsmg", "1", FCVAR_SERVER};
cvar_t h9_mininglaser = {"h9_mininglaser", "1", FCVAR_SERVER}; // the mining laser (45) is in this game library
cvar_t h9_flashlight = {"h9_flashlight", "1", FCVAR_SERVER}; // the held flashlight (46) is in this game library
cvar_t h9_sapperstorch = {"h9_sapperstorch", "1", FCVAR_SERVER}; // Strategy's Sapper's Torch (47) is in this game library
cvar_t h9_buildkit = {"h9_buildkit", "1", FCVAR_SERVER}; // Strategy's construction kit (48) is in this game library
cvar_t h9_medpack = {"h9_medpack", "1", FCVAR_SERVER}; // Strategy's medpack (49) is in this game library
cvar_t h9_rocket_light = {"h9_rocket_light", "1", FCVAR_SERVER}; // Strategy's light rocket launcher is in this game library
// The engine refuses the cvar above: its name is already the server command's (TSLightRocket_Init). So st_antiveh asks for this one.
cvar_t h9_rocket_light_has = {"h9_rocket_light_has", "1", FCVAR_SERVER};
cvar_t h9_sentrykit = {"h9_sentrykit", "1", FCVAR_SERVER}; // Strategy's sentry kit in the hands (50) is in this game library
cvar_t h9_satchel = {"h9_satchel", "0", FCVAR_SERVER}; // 1: Strategy's satchel in the hand (51) is in this game library and its models are here (set at each map)
cvar_t h9_fieldgear = {"h9_fieldgear", "1", FCVAR_SERVER}; // H9: Strategy's maps give the frag, the katana, the knife and the rocket launcher H9's own models (0: TS's); read as a map starts
cvar_t h9_armyguns = {"h9_armyguns", "63", FCVAR_SERVER}; // the highest of Strategy's army guns (54 up) in this game library
cvar_t h9_matchkits = {"h9_matchkits", "0", FCVAR_SERVER}; // set by ts_matchmode before a map of the match mode loads: its Engineers hold the turret and the pads as weapons 50 and 53; 0 again when they are not here
cvar_t h9_teleporter = {"h9_teleporter", "0", FCVAR_SERVER}; // 1: Strategy's teleporter kit in the hands (53) is in this game library and its models are here (set at each map)
// reTS addition, not in TS 3.0 (reference/DEVIATIONS.md): 1 plays the weapons H9 adds to TS (the PPSh-41, the laser rifle
// and any added later: TS_IsCustomWeapon); 0 is TS 3.0's own roster: they cannot be bought or picked up, the buy menu
// leaves them out (SrvSett id 4), and the match mode gives its classes the stock guns in their place.
cvar_t h9_customweapons = {"h9_customweapons", "1", FCVAR_SERVER};
// Fall damage by the height fallen (multiplay_gamerules.cpp H9RealFall, player.cpp): 0 TS's own (mp_falldamage), 1 nothing up to
// h9_realfall_safe metres, 100 at h9_realfall_lethal metres, h9_realfall_curve the shape between (1 straight, above 1 the last metres hurt most)
cvar_t h9_realfall = {"h9_realfall", "0", FCVAR_SERVER};
cvar_t h9_realfall_safe = {"h9_realfall_safe", "3", FCVAR_SERVER};
cvar_t h9_realfall_lethal = {"h9_realfall_lethal", "15", FCVAR_SERVER};
cvar_t h9_realfall_curve = {"h9_realfall_curve", "1.5", FCVAR_SERVER};
// reTS addition, not in TS 3.0 (reference/DEVIATIONS.md): present and 1 when this game library has the Mech rocket
// launcher (weapon 41), so a plugin can give a library without it another gun. The others tune it: the damage at the
// middle of one rocket's blast, the radius of the blast, the rocket's speed in units a second, the seconds from a salvo
// to the next pull, the rounds in a clip, the rockets one pull launches (the salvo), the seconds between two rockets of
// a salvo, how far in degrees the rockets after the first may stray from the aim, the seconds a reload takes, whether the
// launcher is deleted instead of dropped, and whether the thrower is hurt by its own blast. The clip, the rate, the reload
// time, the salvo and the stagger are also in the weapon table, which the client's prediction reads: the server tells the
// clients what they are (SrvSett ids 5 to 9, TSMechRocketSyncCvars).
cvar_t h9_mechrocket = {"h9_mechrocket", "1", FCVAR_SERVER};
cvar_t h9_mechrocket_damage = {"h9_mechrocket_damage", "200", FCVAR_SERVER};
cvar_t h9_mechrocket_radius = {"h9_mechrocket_radius", "260", FCVAR_SERVER};
cvar_t h9_mechrocket_speed = {"h9_mechrocket_speed", "1100", FCVAR_SERVER};
cvar_t h9_mechrocket_rate = {"h9_mechrocket_rate", "1.5", FCVAR_SERVER};
cvar_t h9_mechrocket_clip = {"h9_mechrocket_clip", "4", FCVAR_SERVER};
cvar_t h9_mechrocket_salvo = {"h9_mechrocket_salvo", "4", FCVAR_SERVER};
cvar_t h9_mechrocket_stagger = {"h9_mechrocket_stagger", "0.12", FCVAR_SERVER};
cvar_t h9_mechrocket_spread = {"h9_mechrocket_spread", "2.5", FCVAR_SERVER};
cvar_t h9_mechrocket_reload = {"h9_mechrocket_reload", "3.0", FCVAR_SERVER};
cvar_t h9_mechrocket_nodrop = {"h9_mechrocket_nodrop", "1", FCVAR_SERVER};
cvar_t h9_mechrocket_selfdamage = {"h9_mechrocket_selfdamage", "0", FCVAR_SERVER};
cvar_t h9_mechrocket_push = {"h9_mechrocket_push", "400", FCVAR_SERVER};
cvar_t h9_mechrocket_lift = {"h9_mechrocket_lift", "250", FCVAR_SERVER};
// 1: a blow of a player or a bot on a player is TS's own: the adventure's worn gear, difficulty, armour, class and shield leave it be (msscript reads it); combat shielding still takes it
cvar_t h9_pvp_plain = {"h9_pvp_plain", "1", FCVAR_SERVER};
// the seconds a dead player's body lies on a map of TS's own deathmatch (its name begins ts_); on every other map TS's 10 (player.cpp)
cvar_t h9_corpse_dm = {"h9_corpse_dm", "10", FCVAR_SERVER};
cvar_t h9_corpse = {"h9_corpse", "15", FCVAR_SERVER}; // how long a body lies on every map but a ts_ one (ts_deadcorpse.cpp)
// Where a rocket leaves the Mech, sideways from the middle of it: the launcher is on its LEFT arm,
// and the player's gun position is the eye, dead centre, so without this a rocket comes out of the
// middle of its chest. Negative is the Mech's left, positive its right, 0 the centre as before.
cvar_t h9_mechrocket_side = {"h9_mechrocket_side", "-12", FCVAR_SERVER};
bool H9_CustomWeaponsOn()
{
	return h9_customweapons.value != 0.0f;
}
cvar_t teamoverride = {"mp_teamoverride", "1"};
cvar_t defaultteam = {"mp_defaultteam", "0"};
cvar_t allowmonsters = {"mp_allowmonsters", "0", FCVAR_SERVER};

cvar_t mp_chattime = {"mp_chattime", "10", FCVAR_SERVER};

// The Specialists' cvars, in the original's .data order (ts_i386.so @0x108e48..0x109014), names,
// defaults and flags as its cvar_t structs. Some globals are not named after their cvar: dmcashbased
// is "usecash", cv_ammocount "ammocount", weaponstay_time "weaponstay" (the dropped gun lifetime,
// not mp_weaponstay).
// initial_cash, cashforwin, cashforlose and respawnnumber are never registered (TS 3.0's changelog:
// "Removed initial_cash. Initial cash set at 1200.", the same for the other two), so a server config
// cannot set them. Their readers use the struct as compiled: the default string where they sscanf it
// (ClientPutInServer, TeamWin), the value field, which stays 0, where they read the float.
cvar_t initial_cash = {"initial_cash", "1200", FCVAR_SERVER};
cvar_t cashforwin = {"cashforwin", "10000", FCVAR_SERVER};
cvar_t cashforlose = {"cashforlose", "1200", FCVAR_SERVER};
cvar_t roundtime = {"roundtime", "150", FCVAR_SERVER};
cvar_t respawntime = {"respawntime", "3", FCVAR_SERVER};
cvar_t damagemult = {"damagemult", "0.0", FCVAR_SERVER};
cvar_t slowmatch = {"slowmatch", "1.0", FCVAR_SERVER};
cvar_t st_slowmotion = {"st_slowmotion", "0", FCVAR_SERVER}; // H9: 1: Strategy maps too give a killer TS's slow motion, blur and streak powers
cvar_t nopowerup = {"nopowerup", "0.0", FCVAR_SERVER};
cvar_t botlearn = {"botlearn", "0.0", FCVAR_SERVER};
cvar_t realbullet = {"realbullet", "0.0", FCVAR_SERVER};
cvar_t dmcashbased = {"usecash", "0.0", FCVAR_SERVER};
cvar_t cv_ammocount = {"ammocount", "0", FCVAR_SERVER};
cvar_t bottalk = {"bottalk", "1", FCVAR_SERVER};
cvar_t weaponstay_time = {"weaponstay", "15", FCVAR_SERVER};
cvar_t mp_theonemode = {"mp_theonemode", "0", FCVAR_SERVER};
cvar_t mp_theone = {"mp_theone", "gordon", FCVAR_SERVER};
cvar_t mp_theothers = {"mp_theothers", "seal", FCVAR_SERVER};
cvar_t lastmanstanding = {"lastmanstanding", "0", FCVAR_SERVER};
cvar_t spectacularness = {"spectacularness", "1", FCVAR_SERVER};
cvar_t respawnnumber = {"respawnnumber", "1", FCVAR_SERVER};
cvar_t customweapons = {"customweapons", "", FCVAR_SERVER};
cvar_t banfortk = {"banfortk", "0", FCVAR_SERVER};
cvar_t h9_story_jumpkick = {"h9_story_jumpkick", "1", FCVAR_SERVER}; // H9: 1: jump kicks and flip kicks on a roleplay or adventure map as everywhere; 0: there only with an attack button held
cvar_t dmgreport = {"dmgreport", "0", FCVAR_SERVER};
cvar_t botarmor = {"botarmor", "0", FCVAR_SERVER};

static bool SV_InitServer()
{
	if (!FileSystem_LoadFileSystem())
	{
		return false;
	}

	return true;
}

// Register your console variables here
// This gets called one time when the game is initialied
// --- the `weaponrestriction` server command (@0xb58a0 cmd_weaponrestriction +
// @0xb5770 display_weaponrestriction; star_SrvSett.md). Presets via WeaponRestrictionByID,
// AND-masked by the map's allowed categories; broadcasts SrvSett id 3 ONLY on change.
static const char *const g_szRestrictions[6] = {
	"Kung Fu ", "Knives ", "Pistols ", "SMGs ", "Rifles ", "Shotguns "}; // [0] never printed

static void display_weaponrestriction()
{
	CTSGameRules *rules = TSGameRules;
	if (rules->m_iWeaponRestriction == 0)
	{
		ALERT(at_console, "All weapons are restricted.\n");
		return;
	}
	char buf[128];
	buf[0] = 0;
	for (int bit = 0; bit < 5; bit++)
		if (rules->m_iWeaponRestriction & (1 << bit))
			strcat(buf, g_szRestrictions[bit + 1]);
	ALERT(at_console, "Weapons allowed: %s\n", buf);
}

static void cmd_weaponrestriction()
{
	CTSGameRules *rules = TSGameRules;
	if (CMD_ARGC() < 2)
	{
		display_weaponrestriction();
		return;
	}
	const int old = rules->m_iWeaponRestriction;
	if (atoi(CMD_ARGV(1)) == 5)
		rules->m_iWeaponRestriction = InitWeaponRestriction();
	else
		rules->m_iWeaponRestriction = WeaponRestrictionByID(atoi(CMD_ARGV(1))) & rules->m_iAllowedCategories;
	if (rules->m_iWeaponRestriction != old && gmsgTSServerSetting != 0)
	{
		MESSAGE_BEGIN(MSG_ALL, gmsgTSServerSetting);
		WRITE_BYTE(3);
		WRITE_SHORT(rules->m_iWeaponRestriction);
		MESSAGE_END();
	}
	display_weaponrestriction();
}

// @0xb5520 cmd_addbot / @0xb5550 cmd_addcustombot — the bot commands of a dedicated server: the
// original's bots are listen-server only, so both just say so (ALERT at_console).
static void cmd_addbot()
{
	ALERT(at_console, "Bots only in listen servers.\n");
}

static void cmd_addcustombot()
{
	ALERT(at_console, "Bots only in listen servers.\n");
}

// @0xb5748 cmd_restartround — the `restartround` server command: ResetRestartRound(2), which in last man
// standing or the objective modes restarts the round in a second and clears the team scores, and
// otherwise does nothing.
static void cmd_restartround()
{
	TSGameRules->ResetRestartRound(2);
}

// H9: h9_teamlist "A;B;C;D;Spectator" - the team list during a map (mp_teamlist itself is only read
// when the world spawns). Server console and plugins only. ts_matchmode sends it for 3 or 4 sides.
static void cmd_h9_teamlist()
{
	if (CMD_ARGC() != 2 || !strchr(CMD_ARGV(1), ';'))
	{
		ALERT(at_console, "usage: h9_teamlist \"Team 1;Team 2;...;Spectator\"\n");
		return;
	}
	if (!g_pGameRules || !g_pGameRules->IsTeamplay())
		return;
	static_cast<CHalfLifeTeamplay*>(g_pGameRules)->ReloadTeamList(CMD_ARGV(1));
}

// @0xb5580 cmd_globalslow — the "Permanent Slow-motion?" server setting (a COMMAND, not a cvar; the
// settings.scr entry sends `globalslow <percent>`). Parses percent -> a 0..2.0 scale (100% = normal =
// OFF), then drives CTSGameRules::SetGlobalSlowMotion (duration 0 = permanent).
static void cmd_globalslow()
{
	CTSGameRules *rules = TSGameRules;
	if (CMD_ARGC() < 2)
	{
		if (rules->m_flGlobalSlowActive != 0.0f)
			ALERT(at_console, "Globalslow is at %.0f%%.\n", rules->m_flGlobalSlowScale * 100.0f);
		else
			ALERT(at_console, "Globalslow is off.\n");
		return;
	}
	float scale = (float)atof(CMD_ARGV(1)) * 0.01f;
	if (scale > 2.0f) scale = 2.0f;                       // clamp(percent/100, 0, 2)
	if (scale < 0.0f) scale = 0.0f;
	if (scale > 0.999f && scale < 1.001f) scale = 0.0f;   // 100% = normal speed = OFF
	if (scale > 0.0f && scale < 0.01f)    scale = 0.01f;  // floor a tiny non-zero at 1%
	rules->SetGlobalSlowMotion(scale, 0.0f);              // duration 0 = permanent
	if (scale != 0.0f)
		ALERT(at_console, "Globalslow is at %.0f%%.\n", scale * 100.0f);
	else
		ALERT(at_console, "Globalslow is off.\n");
}

// --- customweapons load/save (@cmd_loadweapons/@cmd_saveweapons, game.cpp home). The console
// command NAMES are swap contract. loadweapons: adjust_weapon_value + broadcast the table;
// saveweapons: dump the current table. Default file per the original example.
int adjust_weapon_value(char *pszFile);   // TS_util.cpp
int save_weapon_value(char *pszFile);     // TS_util.cpp
void InformClientsOnWeaponsParams(CBaseEntity *pOnly); // TS_util.cpp

static void cmd_loadweapons()
{
	char *file = (char *)(CMD_ARGC() > 1 ? CMD_ARGV(1) : "weapons_custom.txt");
	if (adjust_weapon_value(file))
		InformClientsOnWeaponsParams(NULL);
	else
		ALERT(at_console, "Couldn't open %s\n", file);
}

static void cmd_saveweapons()
{
	char *file = (char *)(CMD_ARGC() > 1 ? CMD_ARGV(1) : "weapons_custom.txt");
	if (!save_weapon_value(file))
		ALERT(at_console, "Couldn't write %s\n", file);
}

void H9SubBsp_Init(); // h9_subbsp.cpp
void H9UseHint_Init(); // h9_usehint.cpp: h9_usehint
void H9CtxAnim_Init(); // h9_ctxanim.cpp: the contextual animations, the command h9_anim
void H9Heal_Init(); // h9_heal.cpp: the light about a player being healed, h9_healfx
void H9BotTorch_Init(); // h9_bottorch.cpp: Strategy's bots work with the torch in their hands, h9_bot_torch
void H9Blade_Init(); // h9_blade.cpp: the katana's directional fight, the cvars h9_blade*
void H9Gore_Init(); // h9_gore.cpp: what a blow takes off, the cvars h9_gore*
void H9Factions_Init(); // h9_factions.cpp: factions that players make, the command h9_faction
void H9Shielding_Init(); // h9_shielding.cpp: combat shielding, the command h9_shielding
void H9Push_Init(); // func_break.cpp: h9_push_players
void H9ShipTrip_Init(); // h9_shiptrip.cpp: the local ship trip, a development tool
void H9EntMover_Init(); // h9_entmover.cpp: EntMod's phaser as a weapon, the command h9_entmover
void H9Attach_Init(); // h9_attach.cpp: the held weapon's attachments, the command h9_attach
void TSLightRocket_Init(); // ts_mechrocket.cpp: Strategy's light rocket launcher, the command h9_rocket_light
void H9SentryKit_Init(); // h9_sentrykit.cpp: Strategy's sentry kit in the hands, the command h9_sentrykit_set
void H9QuickThrow_Init(); // h9_quickthrow.cpp: the cvar h9_grenade_enemiesonly
void H9Vehicle_Init(); // h9_vehicle.cpp: Strategy's vehicles, the commands h9_veh_board, _leave, _repair, _remove, _deploy, _list
void H9TowerMan_Init(); // h9_towerman.cpp: Strategy's MG Tower, st_tower_man_hp
void H9Unlag_Init(); // h9_unlag.cpp: a person's rounds meet others where he saw them, st_unlag
void TSGun_AimInit(); // ts_gun.cpp: aiming with Strategy's army guns, st_aim
void H9Soldier_Init(); // h9_soldier.cpp: Strategy's infantry movement, st_move and its numbers
void H9Para_Init(); // h9_parachute.cpp: Strategy's parachute, st_parachute, _height, _speed
extern void H9BlastLegs_Register();

void GameDLLInit()
{
	H9SubBsp_Init();
	H9UseHint_Init();
	H9ShipTrip_Init();
	H9CtxAnim_Init();
	H9Factions_Init();
	H9Shielding_Init();
	H9Gore_Init();
	H9Blade_Init();
	H9Heal_Init();
	H9BotTorch_Init();
	H9Attach_Init();
	H9EntMover_Init();
	H9SentryKit_Init();
	TSLightRocket_Init();
	H9QuickThrow_Init();
	H9Vehicle_Init();
	H9TowerMan_Init();
	H9Para_Init();
	H9Soldier_Init();
	H9BlastLegs_Register(); // H9 Strategy: st_blast_legs (player.cpp)
	TSGun_AimInit();
	H9Unlag_Init();
	void H9MeleeLag_Init(); // h9_meleelag.cpp
	H9MeleeLag_Init();
	// @0xb5aa0: the server commands first, then the engine cvar pointers, then the cvars
	H9Instance_Commands(); // H9: h9_duel, for src/ts_duel.sma
	g_engfuncs.pfnAddServerCommand("addbot", cmd_addbot);
	g_engfuncs.pfnAddServerCommand("addcustombot", cmd_addcustombot);
	g_engfuncs.pfnAddServerCommand("globalslow", cmd_globalslow);
	g_engfuncs.pfnAddServerCommand("restartround", cmd_restartround);
	g_engfuncs.pfnAddServerCommand("weaponrestriction", cmd_weaponrestriction);
	g_engfuncs.pfnAddServerCommand("loadweapons", cmd_loadweapons);
	g_engfuncs.pfnAddServerCommand("saveweapons", cmd_saveweapons);
	g_engfuncs.pfnAddServerCommand("h9_teamlist", cmd_h9_teamlist);

	g_psv_gravity = CVAR_GET_POINTER("sv_gravity");
	g_psv_aim = CVAR_GET_POINTER("sv_aim");
	g_psv_allow_autoaim = CVAR_GET_POINTER("sv_allow_autoaim");
	g_footsteps = CVAR_GET_POINTER("mp_footsteps");
	g_psv_cheats = CVAR_GET_POINTER("sv_cheats");

	if (!SV_InitServer())
	{
		g_engfuncs.pfnServerPrint("Error initializing server\n");
		//Shut the game down as soon as possible.
		SERVER_COMMAND("quit\n");
		return;
	}

	RaceRegisterCvars(); // H9 race mode: mp_racelaps, mp_racewarmup (race.cpp)
	H9RallyRegisterCvars(); // H9 rally mode: h9_rally (h9_rally_srv.cpp)
	CVAR_REGISTER(&displaysoundlist);

	CVAR_REGISTER(&teamplay);
	CVAR_REGISTER(&fraglimit);
	CVAR_REGISTER(&timelimit);

	CVAR_REGISTER(&fragsleft);
	CVAR_REGISTER(&timeleft);

	CVAR_REGISTER(&friendlyfire);
	CVAR_REGISTER(&falldamage);
	CVAR_REGISTER(&weaponstay);
	CVAR_REGISTER(&forcerespawn);
	CVAR_REGISTER(&aimcrosshair);
	CVAR_REGISTER(&decalfrequency);
	CVAR_REGISTER(&teamlist);
	CVAR_REGISTER(&teammodels);
	CVAR_REGISTER(&teammodels_force);
	CVAR_REGISTER(&teamchange_spectate);
	CVAR_REGISTER(&flashlight);
	H9Push_Init();
	CVAR_REGISTER(&h9_ppsh41);
	CVAR_REGISTER(&h9_laserrifle);
	CVAR_REGISTER(&h9_mg42);
	CVAR_REGISTER(&h9_smartpistol);
	CVAR_REGISTER(&h9_smartsmg);
	CVAR_REGISTER(&h9_mininglaser);
	CVAR_REGISTER(&h9_flashlight);
	CVAR_REGISTER(&h9_sapperstorch);
	CVAR_REGISTER(&h9_buildkit);
	CVAR_REGISTER(&h9_medpack);
	CVAR_REGISTER(&h9_sentrykit);
	CVAR_REGISTER(&h9_satchel);
	CVAR_REGISTER(&h9_teleporter);
	CVAR_REGISTER(&h9_armyguns);
	CVAR_REGISTER(&h9_fieldgear);
	CVAR_REGISTER(&h9_matchkits);
	CVAR_REGISTER(&h9_rocket_light);
	CVAR_REGISTER(&h9_rocket_light_has);
	CVAR_REGISTER(&h9_customweapons);
	CVAR_REGISTER(&h9_realfall);
	CVAR_REGISTER(&h9_realfall_safe);
	CVAR_REGISTER(&h9_realfall_lethal);
	CVAR_REGISTER(&h9_realfall_curve);
	CVAR_REGISTER(&h9_mechrocket);
	CVAR_REGISTER(&h9_mechrocket_damage);
	CVAR_REGISTER(&h9_mechrocket_radius);
	CVAR_REGISTER(&h9_mechrocket_speed);
	CVAR_REGISTER(&h9_mechrocket_rate);
	CVAR_REGISTER(&h9_mechrocket_clip);
	CVAR_REGISTER(&h9_mechrocket_salvo);
	CVAR_REGISTER(&h9_mechrocket_stagger);
	CVAR_REGISTER(&h9_mechrocket_spread);
	CVAR_REGISTER(&h9_mechrocket_reload);
	CVAR_REGISTER(&h9_mechrocket_nodrop);
	CVAR_REGISTER(&h9_mechrocket_selfdamage);
	CVAR_REGISTER(&h9_mechrocket_push);
	CVAR_REGISTER(&h9_mechrocket_lift);
	CVAR_REGISTER(&h9_pvp_plain);
	CVAR_REGISTER(&h9_corpse_dm);
	CVAR_REGISTER(&h9_corpse);
	CVAR_REGISTER(&h9_mechrocket_side);
	CVAR_REGISTER(&teamoverride);
	CVAR_REGISTER(&defaultteam);
	CVAR_REGISTER(&allowmonsters);

	CVAR_REGISTER(&mp_chattime);

	CVAR_REGISTER(&roundtime);
	CVAR_REGISTER(&respawntime);
	CVAR_REGISTER(&damagemult);
	CVAR_REGISTER(&slowmatch);
	CVAR_REGISTER(&st_slowmotion);
	CVAR_REGISTER(&botlearn);
	CVAR_REGISTER(&nopowerup);
	CVAR_REGISTER(&realbullet);
	CVAR_REGISTER(&dmcashbased);
	CVAR_REGISTER(&cv_ammocount);
	CVAR_REGISTER(&bottalk);
	CVAR_REGISTER(&weaponstay_time);
	CVAR_REGISTER(&mp_theonemode);
	CVAR_REGISTER(&mp_theone);
	CVAR_REGISTER(&mp_theothers);
	CVAR_REGISTER(&lastmanstanding);
	CVAR_REGISTER(&spectacularness);
	CVAR_REGISTER(&customweapons);
	CVAR_REGISTER(&banfortk);
	CVAR_REGISTER(&h9_story_jumpkick);
	CVAR_REGISTER(&dmgreport); // USER-APPROVED IMPROVEMENT: the original never registers it, so its cheat-gated prints are unreachable there
	CVAR_REGISTER(&botarmor);

	SERVER_COMMAND("exec skill.cfg\n");
}

void GameDLLShutdown()
{
	FileSystem_FreeFileSystem();
}
