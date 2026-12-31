// msscript: the Metamod plugin. Master Sword Classic's script engine, run inside The Specialists.
//
// The game (TS) is untouched: the plugin keeps its own objects for the entities the scripts see (a stand-in for
// each TS player, its own monsters and effects later), runs their scripts every frame, and draws with standard
// messages. Load it from addons/metamod/plugins.ini:   win32 addons/msscript/msscript_mm.dll
// Scripts: ts/msscript/scripts/<name>.script, then the pack ts/msscript/sc.dll.
//
// Server commands (also the route from AMXX: server_cmd("msscript_levelup %d", id)):
//   msscript_levelup <player index|all> [<level>]      the level-up effect on a player
//   msscript_skill <player index> <skill|all> <0-100>  sets a skill of the player's character (skillset.cpp)
//   msscript_stat <player index> <stat>                a natural stat (Strength ...) in msscript_skill_got (skillset.cpp)
//   msscript_event <player index|all> <event> [params]  calls an event on a player's scripts
//   msscript_spawn <monster script> [<player index>]    a monster in front of a player (default: the first player)
//   msscript_monster_place <monster> [<player index>]   a monster on the spot a player looks at (place.cpp)
//   msscript_after <seconds> <command...>              a server command later (a map config stages a test with it)
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Script.h"
#include "Global.h"
#include "soundent.h"
#include "Stats/Stats.h"
#include "Stats/statdefs.h"
// Classic's eiface.h makes DLLEXPORT __stdcall; Metamod's exports are __cdecl and exported
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

extern int gmsgTextMsg;
void MSPlugin_CheckFreed(bool All);
void MSPlugin_EdictFreed(edict_t *pEdict);
CBaseEntity *MSHost_Entity(int idx);
void MSSheet_MapStart();
bool MSSheet_Toggle(CBasePlayer *pPlayer);
bool MSSheet_Command(edict_t *pEdict);
void MSSheet_Think();
void MSSheet_Left(edict_t *pEdict);
void MSInvWindow_MapStart();
bool MSInvWindow_Command(edict_t *pEdict);
void MSInvWindow_Register();
void MSPickups_RegisterFuel();
void MSPickups_RegisterGrenades();
void MSPickups_RegisterFood();
void MSInvWindow_Think();
void MSInvWindow_Left(edict_t *pEdict);
void MSGear_MapStart(); // gearshare.cpp: one inventory with Apollo RP
void MSGear_Left(edict_t *pEdict);
void MSGear_Think();
void MSGear_Register();
void MSEquip_Activate();
void MSEquip_MapStart(); // MSSlots (equip.cpp)
void MSEquip_Think();
void MSEquip_Left(edict_t *pEdict);
void MSSheen_MapStart(); // sheen.cpp: the rarity sheen, what each player holds told to the H9 games
void MSSheen_Joined(edict_t *pEdict);
void MSSheen_Left(edict_t *pEdict);
void MSSheen_Think();
void MSEquip_PreThink(edict_t *pEdict);
bool MSEquip_Command(edict_t *pEdict);
void MSSpawnGate_MapStart(const char *pszMap);
bool MSSpawnGate_Command(edict_t *pEdict);
void MSSpawnGate_Think();
void MSSpawnGate_Left(edict_t *pEdict);
void MSDeath_MapStart(const char *pszMap);
bool MSDeath_Command(edict_t *pEdict);
void MSDeath_Think();
void MSDeath_Left(edict_t *pEdict);
void MSPickups_MapStart();
bool MSPickups_KeyValue(edict_t *pEdict, KeyValueData *pkvd);
void MSPickups_Spawn(edict_t *pEdict);
void MSPickups_Activate();
bool MSPickups_Touch(edict_t *pTouched, edict_t *pOther);
void MSPickups_Think();
void MSPickups_Frame();
void MSBodies_Register(); // chests.cpp: how long a body that holds something lasts
void MSPickups_CmdLoot(); // msscript_loot: a rolled drop in front of a player (pickups.cpp)
void MSCharWin_MapStart();
void MSCharWin_Think();
bool MSCharWin_Stay(edict_t *pEdict);
extern bool g_MSCharCentral; // character.h
void MSCharLink_Attach();
void MSCharLink_Think();
void MSCharWin_Command(edict_t *pEdict, const char *pszKey);
void MSCharWin_Left(edict_t *pEdict);
void MSCharWin_Register();
void MSCharWin_Attach(); // the cvar msscript_classes
void MSCharWin_Select(edict_t *pEdict);
void MSCentralChars_Attach(); // central.cpp
void MSCentralChars_MapStart();
void MSCentralChars_Think();
void MSClassFx_Activate();
void MSClassFx_MapStart(); // the characters' models
void MSFx_SetMessages(int Shake, int Fade, int TSFade);
void MSFx_Status();
void MSClassFx_Think();
void MSClassFx_MapEnd();
void MSClassFx_Left(edict_t *pEdict);
void MSAbility_MapStart(); // abilities.cpp: the grenade, the class ability, the super and their HUD
void MSAbility_Think();
void MSAbility_MapEnd();
bool MSAbility_Command(edict_t *pEdict);
void MSAbility_Left(edict_t *pEdict);
void MSAbility_Register();
void MSImplant_MapStart(); // implants.cpp: implants, their commands, MSImp and msscript_implant
void MSImplant_Think();
void MSImplant_MapEnd();
bool MSImplant_Command(edict_t *pEdict);
void MSImplant_Left(edict_t *pEdict);
void MSImplant_Register();
void MSStrike_MapStart(); // strike.cpp: arenas, waves, the boss and its bar, the end chest
void MSStrike_Think();
void MSStrike_MapEnd();
void MSStrike_Left(edict_t *pEdict);
void MSStrike_Register();
void MSStrike_ShowObjective(edict_t *pEdict); // strike.cpp: the objective command
void MSDialog_Register(); // dialog.cpp: conversations with NPCs, their window
void MSDialog_MapStart();
bool MSDialog_Command(edict_t *pEdict);
void MSDialog_Left(edict_t *pEdict);
void MSQuests_Register(); // quests.cpp: the stories a server plays, their NPCs and quests
void MSSalesmen_Register(); // salesmen.cpp: Apollo RP's salesmen, alive
void MSSalesmen_MapStart();
void MSSalesmen_MapEnd();
void MSSalesmen_Think();
void MSDoctor_MapStart(); // doctor.cpp: the field doctors (info_ms_doctor)
void MSDoctor_MapEnd();
void MSDoctor_Think();
void MSCivilians_Register(); // civilians.cpp: citizens on foot
void MSCivilians_MapStart();
void MSCivilians_MapEnd();
void MSCivilians_Think();
void MSQuests_MapStart();
void MSQuests_MapEnd();
void MSQuests_Think();
bool MSQuests_Command(edict_t *pEdict);
void MSQuests_Left(edict_t *pEdict);
void MSTravel_MapStart(); // travel.cpp: the exits to other maps, their vote, the arrival and their light
void MSTravel_Think();
bool MSTravel_Command(edict_t *pEdict);
void MSTravel_Left(edict_t *pEdict);
void MSTravel_Register();
void MSAmmo_MapStart(); // ammo.cpp: the ammo economy of adv_ maps
void MSAmmo_Think();
bool MSAmmo_Touch(edict_t *pTouched, edict_t *pOther);
void MSAmmo_Left(edict_t *pEdict);
void MSAmmo_Register();
void MSAmmo_ReadSlowMotion();
void MSDifficulty_Register(); // difficulty.cpp: msscript_difficulty
void MSShield_MapStart(); // shield.cpp: the players' shield, its HUD message MSShield and msscript_shield
void MSShield_Think();
void MSEventLog_MapStart(); // eventlog.cpp: the event log, its HUD message MSLog, and the player's hits summed
void MSEventLog_Think();
void MSMartial_MapStart(); // martial.cpp: the bare hands' moves by the Martial Arts level
void MSMartial_Think();
void MSMartial_Register();
void MSNpcVoice_MapStart(); // npcvoice.cpp: what NPCs say, in the event log and aloud
void MSNpcVoice_Think();
void MSNpcVoice_Register();
void MSShield_MapEnd();
void MSShield_Left(edict_t *pEdict);
void MSShield_Register();
void MSLurk_MapStart(const char *pszMap); // lurkers.cpp: mutants in a roleplay map's dark corners
void MSLurk_Think();
void MSLurk_Register();
void MSGuards_Register(); // guards.cpp: Apollo RP's soldiers, guards at posts and hunters
void MSGuards_MapStart();
void MSGuards_MapEnd();
void MSGuards_Think();
void MSGuards_Left(edict_t *pEntity);
void MSBotFoes_MapStart(); // botfoes.cpp: the monsters RCBot's bots fight
void MSBotFoes_Think();
void MSStructures_MapStart(); // structures.cpp: the turrets monsters go for
void MSStructures_Think();
void MSBotFoes_Register();
void MSCloakSight_MapStart(); // cloaksight.cpp: a cloaked player is no target
void MSCloakSight_Think();
void MSCloakSight_Register();
void MSHeavy_Register(); // heavies.cpp: the heavy mutants' dodging, rounds and stun
void MSHeavy_MapStart();
void MSHeavy_Think();
void MSKnock_Register(); // knockaway.cpp: a mutant's blow may knock the weapon out of a player's hands
void MSProbe_Register(); // monprobe.cpp
void MSSkillSet_Register(); // skillset.cpp
void MSPlace_MapStart();	// place.cpp: monsters placed by an admin, and noclip
void MSPlace_Think();
void MSPlace_Register();
void MSSandevistan_MapStart(), MSSandevistan_Think(), MSSandevistan_MapEnd(), MSSandevistan_Register(); // sandevistan.cpp: the Chrono Core
void MSScanner_MapStart(), MSScanner_Think(), MSScanner_MapEnd(); // implants_basic.cpp: the Scanner Eye
void MSSmartLink_MapStart(), MSSmartLink_Think(), MSSmartLink_MapEnd(); // smartlink.cpp: the Smart Link's locks
extern bool g_MSCharSlotsOn;
#include "../character/inventory.h"

meta_globals_t *gpMetaGlobals;
gamedll_funcs_t *gpGamedllFuncs;
mutil_funcs_t *gpMetaUtilFuncs;

plugin_info_t Plugin_info = {
	META_INTERFACE_VERSION,
	"msscript",
	"0.1.0",
	__DATE__,
	"Master Sword Classic's script engine (GPLv3), for HAVOC 9",
	"https://github.com/2cwldys/HAVOC-NINE",
	"MSSCRIPT",
	PT_STARTUP, // it registers cvars and must be there when the map's entities spawn
	PT_ANYTIME,
};

// The engine's own export, undecorated (as a .def file would give it)
#pragma comment(linker, "/EXPORT:GiveFnptrsToDll=_GiveFnptrsToDll@8")
C_DLLEXPORT void WINAPI GiveFnptrsToDll(enginefuncs_t *pengfuncsFromEngine, globalvars_t *pGlobals)
{
	memcpy(&g_engfuncs, pengfuncsFromEngine, sizeof(enginefuncs_t));
	gpGlobals = pGlobals;
}

// Players, as the scripts see them
static CBasePlayer *Player(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

// The map: Classic's start of a map (CWorld::Precache, in MSHost_MapStart), while the engine still takes precaches
static void MapEnd()
{
	if (!MSHost_MapStarted())
		return;
	MSPlugin_CheckFreed(true); // the monsters go before the map's scripts end
	MSHost_MapEnd();
}

//
// The game's functions, before and after TS's own
//
static int s_MsgAdv; // H9Adv (below, TellMode)
static float s_TellModeAt[MAXPLAYERS + 1];
static int Spawn(edict_t *pent)
{
	if (pent && FStrEq(STRING(pent->v.classname), "worldspawn"))
	{
		MSSpawnGate_MapStart(STRING(gpGlobals->mapname)); // the map's info_ms_charselect, read from its BSP (spawngate.cpp)
		MSDeath_MapStart(STRING(gpGlobals->mapname)); // its info_ms_checkpoint entities (death.cpp)
		MSSheet_MapStart(); // H9Vgui, while the engine takes registrations
		MSInvWindow_MapStart(); // H9Inv
		MSGear_MapStart();
		MSCharWin_Register(); // MSChar: the client's character screen (charwindow.cpp)
		MSCentralChars_MapStart();
		s_MsgAdv = REG_USER_MSG("H9Adv", 1);
		memset(s_TellModeAt, 0, sizeof(s_TellModeAt));
		MSHost_MapStart(STRING(gpGlobals->mapname));
		MSPickups_MapStart(); // after the mode is decided
		MSClassFx_MapStart(); // the characters' models (classplay.cpp)
		MSAbility_MapStart(); // MSAbil and the abilities' precaches (abilities.cpp)
		MSImplant_MapStart(); // MSImp (implants.cpp)
		MSStrike_MapStart(); // MSBoss, the map's strike entities and their monsters' precaches (strike.cpp)
		MSDialog_MapStart(); // dialog.cpp
		MSQuests_MapStart(); // the stories and their NPCs' precaches (quests.cpp), after the mode is decided
		MSSalesmen_MapStart(); // the salesman's script and his other models (salesmen.cpp)
		MSDoctor_MapStart(); // the map's info_ms_doctor entities (doctor.cpp)
		MSTravel_MapStart(); // the map's exits and entrances (travel.cpp)
		MSAmmo_MapStart(); // the ammo pickups' models (ammo.cpp)
		MSShield_MapStart(); // MSShield and the break's sound (shield.cpp)
		MSLurk_MapStart(STRING(gpGlobals->mapname)); // the map's dark spots (lurkers.cpp), after the mode is decided
		MSGuards_MapStart(); // the soldier's script, the sides' models and the gun (guards.cpp), after pickups.cpp's death hook
		MSCivilians_MapStart(); // the citizens' script and roam spots (civilians.cpp), after the Proletarians' models
		MSBotFoes_MapStart(); // botfoes.cpp
		MSCloakSight_MapStart(); // cloaksight.cpp
		MSPlace_MapStart(); // place.cpp
		MSStructures_MapStart(); // structures.cpp
		MSEquip_MapStart(); // MSSlots, the weapon bar's keys by slot (equip.cpp)
		MSHeavy_MapStart();
		MSSheen_MapStart(); // after it: its messages are MSSlots' (sheen.cpp)
		MSEventLog_MapStart(); // MSLog, the event log at the bottom left (eventlog.cpp)
		MSMartial_MapStart(); // the level unlocks the bare hands' moves (martial.cpp)
		MSNpcVoice_MapStart(); // npcvoice.cpp
		MSSandevistan_MapStart(); // MSImpGhost (sandevistan.cpp)
		MSScanner_MapStart(); // MSScan (implants_basic.cpp)
		MSSmartLink_MapStart(); // MSSmart (smartlink.cpp)
	}
	else if (pent && MSHost_MapStarted())
		MSPickups_Spawn(pent); // an entity with msscript_ keys: a spot for an item or a monster
	RETURN_META_VALUE(MRES_IGNORED, 0);
}
void MSAccident_NewMap();
static void ServerActivate_Post(edict_t *pEdictList, int edictCount, int clientMax)
{
	gmsgTextMsg = GET_USER_MSG_ID(PLID, "TextMsg", NULL);
	MSFx_SetMessages(GET_USER_MSG_ID(PLID, "ScreenShake", NULL), GET_USER_MSG_ID(PLID, "ScreenFade", NULL), GET_USER_MSG_ID(PLID, "TSFade", NULL)); // effects.cpp
	MSEquip_Activate();
	MSPickups_Activate();
	MSAccident_NewMap(); // accident.cpp
	MSCharWin_MapStart();
	MSClassFx_Activate();
	RETURN_META(MRES_IGNORED);
}
static void ServerDeactivate()
{
	MSClassFx_MapEnd(); // the players' own models back, and sv_maxspeed (classplay.cpp)
	MSAbility_MapEnd(); // the shells' looks back (abilities.cpp)
	MSImplant_MapEnd(); // the passives told they are off (implants.cpp)
	MSStrike_MapEnd(); // strike.cpp
	MSQuests_MapEnd(); // quests.cpp
	MSSalesmen_MapEnd(); // salesmen.cpp
	MSDoctor_MapEnd(); // doctor.cpp
	MSCivilians_MapEnd(); // civilians.cpp
	MSGuards_MapEnd(); // guards.cpp
	MSShield_MapEnd(); // shield.cpp
	MSSandevistan_MapEnd(); // sandevistan.cpp
	MSScanner_MapEnd(); // implants_basic.cpp
	MSSmartLink_MapEnd(); // smartlink.cpp
	MapEnd();
	RETURN_META(MRES_IGNORED);
}
// H9Adv: the map's mode (msmode_e, a byte), for an H9 client's adventure key layout (h9/proposals/adventure-keys: the client's
// cl_h9_keys_adventure, h9/keys/adventure.txt). Sent to a game that draws H9 VGUI only, as a player joins and again a little later
// (the client forgets it at its next map start, which may come after the first)
bool MSSheet_Supported(edict_t *pEdict);
static void TellMode(edict_t *pEntity)
{
	if (s_MsgAdv <= 0 || !MSSheet_Supported(pEntity))
		return;
	MESSAGE_BEGIN(MSG_ONE, s_MsgAdv, NULL, pEntity);
	WRITE_BYTE(MSHost_Mode());
	MESSAGE_END();
}
static void ClientPutInServer_Post(edict_t *pEntity)
{
	if (MSHost_MapStarted())
		MSHost_PlayerJoined(pEntity);
	TellMode(pEntity);
	MSSheen_Joined(pEntity);
	int idx = ENTINDEX(pEntity);
	if (idx >= 1 && idx <= MAXPLAYERS)
		s_TellModeAt[idx] = gpGlobals->time + 2.0f;
	RETURN_META(MRES_IGNORED);
}
// /stats (chat) or ms_stats (console): the player's Classic character, as HUD text and in their console. Classic
// shows it in its own VGUI panel, which a TS client does not have; these are messages every client reads.
static void ShowStats(CBasePlayer *pPlayer)
{
	msstring Text = UTIL_VarArgs("%s, %s (level %d)\n", STRING(pPlayer->pev->netname), pPlayer->GetTitle(), pPlayer->SkillAvg());
	for (int i = 0; i < SKILL_MAX_STATS; i++)
	{
		if (!SkillIsListed(SKILL_FIRSTSKILL + i)) // the skills a TS player trains, and Crafting (stats.cpp)
			continue;
		CStat *pStat = pPlayer->FindStat(SKILL_FIRSTSKILL + i);
		if (!pStat)
			continue;
		long Exp = 0;
		for (int r = 0; r < pStat->m_SubStats.size(); r++)
			Exp += pStat->m_SubStats[r].Exp;
		Text += UTIL_VarArgs("%s %d  (%ld xp)\n", SkillStatList[i].Name, pPlayer->GetSkillStat(SKILL_FIRSTSKILL + i), Exp);
	}
	hudtextparms_t htp;
	memset(&htp, 0, sizeof(htp));
	htp.x = 0.02f;
	htp.y = 0.25f;
	htp.channel = 3;
	htp.r1 = 255, htp.g1 = 220, htp.b1 = 150, htp.a1 = 255;
	htp.fadeinTime = 0.05f;
	htp.fadeoutTime = 1.0f;
	htp.holdTime = 8.0f;
	UTIL_HudMessage(pPlayer, htp, Text.c_str());
	CLIENT_PRINTF(pPlayer->edict(), print_console, Text.c_str());
}
// Apollo RP's test of a roleplay map (ARP_Core.sma, H9_RoleplayMap): on any other map it stands down, whatever
// msscript_mode says
static bool RoleplayMap() { return MSHost_RoleplayMapName(STRING(gpGlobals->mapname)); }
// Normal chat is speech: the living monsters and NPCs nearby hear it, as Classic's hear its local chat (game_heardtext, and
// the phrases their scripts wait for). The other chat key, say_team, is out of character and heard by nobody here
static void Heard(CBasePlayer *pPlayer, const char *pszArgs)
{
	if (!pPlayer || !MSHost_Adventure() || pPlayer->m_CharacterState != CHARSTATE_LOADED || !pPlayer->IsAlive() || !pszArgs)
		return;
	char szText[192];
	while (*pszArgs == '"' || *pszArgs == ' ')
		pszArgs++;
	_snprintf(szText, sizeof(szText) - 1, "%s", pszArgs);
	szText[sizeof(szText) - 1] = 0;
	for (int n = strlen(szText); n > 0 && (szText[n - 1] == '"' || szText[n - 1] == ' '); n--)
		szText[n - 1] = 0;
	if (!szText[0] || strchr("/.!@", szText[0]))
		return; // a command
	for (char *p = szText; *p; p++)
		if (*p == ';' || *p == '"' || *p == '$' || *p == '(' || *p == ')' || *p == '%')
			*p = ' '; // what a script would read as its own
	for (int i = gpGlobals->maxClients + 1; i < MSHOST_MAX_ENTS && i < gpGlobals->maxEntities; i++)
	{
		CBaseEntity *pEnt = MSHost_Entity(i);
		if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || !pEnt->IsAlive() || (pEnt->pev->origin - pPlayer->pev->origin).Length() > SPEECH_LOCAL_RANGE)
			continue;
		CMSMonster *pMonster = (CMSMonster *)pEnt;
		pMonster->StoreEntity(pPlayer, ENT_LASTSPOKE);
		msstringlist Parameters;
		Parameters.add(szText);
		Parameters.add(EntToString(pPlayer));
		pMonster->CallScriptEvent("game_heardtext", &Parameters);
		pMonster->HearPhrase(pPlayer, szText);
	}
}
static void ClientCommand(edict_t *pEntity)
{
	if (MSDialog_Command(pEntity))
		RETURN_META(MRES_SUPERCEDE); // an answer to an NPC: h9vgui ms.talk, ms_answer (dialog.cpp), before the other ms.* windows
	if (MSTravel_Command(pEntity))
		RETURN_META(MRES_SUPERCEDE); // an answer to an exit's vote: h9vgui ms.travel, ms_travel, /yes, /no (travel.cpp), before the other ms.* windows
	if (MSSheet_Command(pEntity))
		RETURN_META(MRES_SUPERCEDE); // an answer from our own panel (h9vgui ms.*); any other id goes on to AMX Mod X
	if (MSSpawnGate_Command(pEntity))
		RETURN_META(MRES_SUPERCEDE); // respawn, jointeam: no play before a character is chosen (spawngate.cpp)
	if (MSDeath_Command(pEntity))
		RETURN_META(MRES_SUPERCEDE); // respawn: not before the death's wait is over (death.cpp)
	if (MSAbility_Command(pEntity))
		RETURN_META(MRES_SUPERCEDE); // ms_ability grenade|class|super (abilities.cpp)
	if (MSImplant_Command(pEntity))
		RETURN_META(MRES_SUPERCEDE); // ms_implant use|install|remove (implants.cpp)
	if (MSEquip_Command(pEntity))
		RETURN_META(MRES_SUPERCEDE); // TS's drop of an equipped weapon, on adv_ maps (equip.cpp)
	const char *pszCmd = CMD_ARGV(0);
	bool Say = !stricmp(pszCmd, "say") || !stricmp(pszCmd, "say_team");
	const char *pszWhat = Say ? CMD_ARGV(1) : pszCmd;
	if (!stricmp(pszCmd, "say"))
		Heard(Player(ENTINDEX(pEntity)), CMD_ARGS());
	if (pszWhat && (!stricmp(pszWhat, "/stats") || !stricmp(pszWhat, "!stats") || !stricmp(pszWhat, "ts_stats") || !stricmp(pszWhat, "ms_stats")))
	{
		CBasePlayer *pPlayer = Player(ENTINDEX(pEntity));
		if (pPlayer && !MSHost_Adventure())
			CLIENT_PRINTF(pEntity, print_center, "Your character is kept on adventure and roleplay maps\n");
		else if (pPlayer && !MSSheet_Toggle(pPlayer)) // H9's panel, else the text
			ShowStats(pPlayer);
		RETURN_META(Say ? MRES_IGNORED : MRES_SUPERCEDE); // the chat line still shows, as other /commands' do
	}
	// objective (console), /objective or !objective (chat): the running objectives (strike.cpp), on an adventure map
	if (pszWhat && MSHost_Adventure() && !RoleplayMap() &&
		(!stricmp(pszWhat, "/objective") || !stricmp(pszWhat, "!objective") || (!Say && (!stricmp(pszWhat, "objective") || !stricmp(pszWhat, "ms_objective")))))
	{
		MSStrike_ShowObjective(pEntity);
		RETURN_META(Say ? MRES_IGNORED : MRES_SUPERCEDE);
	}
	if (MSQuests_Command(pEntity)) // /quests, ms_quests (quests.cpp)
		RETURN_META(Say ? MRES_IGNORED : MRES_SUPERCEDE);
	// The character window (charwindow.cpp): ts_character opens or closes it, ts_character <key> presses a key on it
	if (pszWhat && (!stricmp(pszWhat, "/character") || !stricmp(pszWhat, "!character") || !stricmp(pszWhat, "ts_character") || !stricmp(pszWhat, "ms_character")))
	{
		MSCharWin_Command(pEntity, Say ? "" : CMD_ARGV(1));
		RETURN_META(Say ? MRES_IGNORED : MRES_SUPERCEDE);
	}
	// /characters: the same. Central ones are ARP_H9Central's to list again first, which then opens it
	if (Say && pszWhat && !stricmp(pszWhat, "/characters") && MSHost_Adventure())
	{
		if (MSCharWin_Stay(pEntity))
			RETURN_META(MRES_SUPERCEDE);
		if (g_MSCharCentral)
			RETURN_META(MRES_IGNORED);
		MSCharWin_Command(pEntity, "");
		RETURN_META(MRES_SUPERCEDE);
	}
	// The client's character screen answers (charwindow.cpp): ms_charsel load|new|class|delete|close ...
	if (!stricmp(pszCmd, "ms_charsel"))
	{
		MSCharWin_Select(pEntity);
		RETURN_META(MRES_SUPERCEDE);
	}
	// H9's inventory key (cl_h9_inventory sends h9inv): the window is ours or ARP_Inventory's (invwindow.cpp decides). On a
	// map that is neither an adventure nor roleplay (ARP_Core's own test, H9_RoleplayMap) nothing would
	// answer it, and the engine would print "Unknown command" for each: said once in a while instead.
	if (!stricmp(pszCmd, "h9inv") && MSHost_Adventure())
	{
		if (!MSInvWindow_Command(pEntity))
			RETURN_META(MRES_IGNORED);
		RETURN_META(MRES_SUPERCEDE);
	}
	if (!stricmp(pszCmd, "h9inv") && !RoleplayMap())
	{
		static float s_NextSaid[MAXPLAYERS + 1];
		int idx = ENTINDEX(pEntity);
		if (idx >= 1 && idx <= MAXPLAYERS && (gpGlobals->time >= s_NextSaid[idx] || gpGlobals->time < s_NextSaid[idx] - 5.0f))
		{
			s_NextSaid[idx] = gpGlobals->time + 3.0f;
			if (!stricmp(CMD_ARGV(1), "open"))
				CLIENT_PRINTF(pEntity, print_center, "There is no inventory on this map yet\n");
		}
		RETURN_META(MRES_SUPERCEDE);
	}
	RETURN_META(MRES_IGNORED);
}
static void ClientDisconnect(edict_t *pEntity)
{
	MSSheet_Left(pEntity);
	MSInvWindow_Left(pEntity);
	MSEquip_Left(pEntity);
	MSSheen_Left(pEntity);
	MSGear_Left(pEntity);
	MSCharWin_Left(pEntity);
	MSSpawnGate_Left(pEntity);
	MSDeath_Left(pEntity);
	MSClassFx_Left(pEntity);
	MSAbility_Left(pEntity);
	MSImplant_Left(pEntity);
	MSStrike_Left(pEntity);
	MSDialog_Left(pEntity);
	MSQuests_Left(pEntity);
	MSGuards_Left(pEntity); // guards.cpp
	MSTravel_Left(pEntity);
	MSAmmo_Left(pEntity);
	MSShield_Left(pEntity);
	MSHost_PlayerLeft(pEntity);
	RETURN_META(MRES_IGNORED);
}
// Before the game reads a player's buttons (its weapons fire in PostThink): what equip.cpp keeps a stand-in from doing
static void PlayerPreThink(edict_t *pEntity)
{
	MSEquip_PreThink(pEntity);
	RETURN_META(MRES_IGNORED);
}
// msscript_after: server commands waiting for their time (a map's config can stage a test without the engine's
// wait, which other plugins' commands upset)
struct aftercmd_t
{
	float Time;
	msstring Command;
};
static mslist<aftercmd_t> s_After;
static void RunAfterCommands()
{
	for (int i = 0; i < s_After.size(); i++)
		if (gpGlobals->time >= s_After[i].Time)
		{
			msstring Command = s_After[i].Command + "\n";
			s_After.erase(i--);
			SERVER_COMMAND((char *)Command.c_str());
		}
}

// What monsters hear of a TS player: Classic's players are heard only when they attack (giattack.cpp: a "combat"
// sound from the attacker, as loud as the attack reaches). A TS player attacking (shooting, a blade, kung fu) is
// heard the same way, every 0.3 seconds while the attack is held, as far as a blow or a scuffle carries. Gunfire is heard
// shot by shot through the game's fire events, at 1024 units, 256 when silenced (monsters/hearing.cpp, gunfire.cpp)
#define MSPLUGIN_ATTACK_HEARD 384
static void MakeNoise(CBasePlayer *pPlayer, int idx)
{
	static float s_NextNoise[MAXPLAYERS + 1];
	if (idx < 1 || idx > MAXPLAYERS || !pPlayer->IsAlive() || !FBitSet(pPlayer->pev->button, IN_ATTACK | IN_ATTACK2) || gpGlobals->time < s_NextNoise[idx])
		return;
	s_NextNoise[idx] = gpGlobals->time + 0.3f;
	CSoundEnt::InsertSound(pPlayer, "combat", pPlayer->pev->origin, MSPLUGIN_ATTACK_HEARD, 0.3f, 0);
}

static void StartFrame()
{
	if (MSHost_MapStarted())
	{
		MSPlugin_CheckFreed(false);
		MSHost_Frame();
		MSSheet_Think();
		MSCharLink_Think(); // before the gear: whose record Apollo RP has (charlink.cpp)
		MSGear_Think(); // before the others: they work on the cells it keeps current (gearshare.cpp)
		MSInvWindow_Think();
		MSEquip_Think();
		MSSheen_Think(); // after it: the gear in each player's hands as it now is (sheen.cpp)
		MSPickups_Think();
		MSPickups_Frame();
		MSCentralChars_Think(); // before it: whose characters the window offers
		MSCharWin_Think();
		MSSpawnGate_Think();
		MSDeath_Think();
		MSHeavy_Think(); // before it: a stunned player's speed (heavies.cpp)
		MSClassFx_Think();
		MSAbility_Think();
		MSImplant_Think(); // implants.cpp
		MSStrike_Think(); // after death.cpp's, as a respawn is placed (strike.cpp)
		MSQuests_Think(); // quests.cpp, and the conversations
		MSSalesmen_Think(); // salesmen.cpp
		MSDoctor_Think(); // doctor.cpp
		MSCivilians_Think(); // civilians.cpp
		MSTravel_Think(); // after both: an arrival is placed last (travel.cpp)
		MSAmmo_Think(); // ammo.cpp
		MSLurk_Think(); // lurkers.cpp
		MSGuards_Think(); // guards.cpp, after lurkers.cpp: the net it learns
		MSPlace_Think(); // place.cpp
		MSBotFoes_Think(); // botfoes.cpp
		MSCloakSight_Think(); // cloaksight.cpp: monsters drop a cloaked target
		MSStructures_Think(); // structures.cpp
		MSShield_Think(); // the shield: after the monsters' blows and the classes (shield.cpp)
		MSEventLog_Think(); // the player's hits summed, told once their window is over (eventlog.cpp)
		MSMartial_Think(); // the moves each level has (martial.cpp)
		MSNpcVoice_Think(); // after the monsters' scripts (npcvoice.cpp)
		MSSandevistan_Think(); // sandevistan.cpp
		MSScanner_Think(); // implants_basic.cpp
		MSSmartLink_Think(); // smartlink.cpp
		RunAfterCommands();
		for (int i = 1; i <= gpGlobals->maxClients; i++)
		{
			// Bots another plugin puts in the server (RCBot) call TS directly, never through Metamod's
			// hooks: every player in the server gets a stand-in here, and loses it when they are gone
			edict_t *pEdict = INDEXENT(i);
			bool InGame = pEdict && !pEdict->free && FBitSet(pEdict->v.flags, FL_CLIENT) && pEdict->v.netname && STRING(pEdict->v.netname)[0];
			if (InGame && !Player(i))
				MSHost_PlayerJoined(pEdict);
			else if (!InGame && Player(i))
				MSHost_PlayerLeft(pEdict);
			if (InGame && i <= MAXPLAYERS && s_TellModeAt[i] && gpGlobals->time >= s_TellModeAt[i])
			{
				s_TellModeAt[i] = 0;
				TellMode(pEdict);
			}
			CBasePlayer *pPlayer = Player(i);
			if (pPlayer)
			{
				pPlayer->pbs.ButtonsDown = pPlayer->pev->button;
				pPlayer->RunScriptEvents();
				MakeNoise(pPlayer, i);
			}
		}
		MSHost_ClientScriptsThink();
	}
	RETURN_META(MRES_IGNORED);
}
// The interpreter's own entities think, touch and are blocked here, never in TS (their edicts carry a TS
// info_target only so that TS's weapons can hit them)
static CBaseEntity *Ours(edict_t *pent)
{
	if (!pent || ENTINDEX(pent) <= gpGlobals->maxClients)
		return NULL;
	CBaseEntity *pEnt = (CBaseEntity *)GET_PRIVATE(pent);
	return (pEnt && !pEnt->IsPlayer() && !pEnt->IsStructure()) ? pEnt : NULL; // a structure is the game's own (structures.cpp)
}
// The map's msscript_ keys (src/plugin/pickups.cpp), which the game never sees
static void KeyValue(edict_t *pentKeyvalue, KeyValueData *pkvd)
{
	if (MSPickups_KeyValue(pentKeyvalue, pkvd))
		RETURN_META(MRES_SUPERCEDE);
	RETURN_META(MRES_IGNORED);
}
// One of the game's functions, by which its library is found (win32.cpp: MSPlugin_ReTS)
void *MSPlugin_GameFunction() { return gpGamedllFuncs && gpGamedllFuncs->dllapi_table ? (void *)gpGamedllFuncs->dllapi_table->pfnSpawn : NULL; }
static void Think(edict_t *pent)
{
	CBaseEntity *pEnt = Ours(pent);
	if (!pEnt)
		RETURN_META(MRES_IGNORED);
	pEnt->Think();
	RETURN_META(MRES_SUPERCEDE);
}
static void Touch(edict_t *pentTouched, edict_t *pentOther)
{
	if (MSAmmo_Touch(pentTouched, pentOther)) // an ammo pickup (ammo.cpp)
		RETURN_META(MRES_SUPERCEDE);
	if (MSPickups_Touch(pentTouched, pentOther))
		RETURN_META(MRES_SUPERCEDE);
	CBaseEntity *pEnt = Ours(pentTouched);
	if (!pEnt)
		RETURN_META(MRES_IGNORED);
	CBaseEntity *pOther = (CBaseEntity *)GET_PRIVATE(pentOther);
	if (pOther)
		pEnt->Touch(pOther);
	RETURN_META(MRES_SUPERCEDE);
}
static void Blocked(edict_t *pentBlocked, edict_t *pentOther)
{
	CBaseEntity *pEnt = Ours(pentBlocked);
	if (!pEnt)
		RETURN_META(MRES_IGNORED);
	CBaseEntity *pOther = (CBaseEntity *)GET_PRIVATE(pentOther);
	if (pOther)
		pEnt->Blocked(pOther);
	RETURN_META(MRES_SUPERCEDE);
}
static void OnFreeEntPrivateData(edict_t *pEdict)
{
	MSHost_EdictFreedSounds(pEdict); // while the entity is still whole
	MSPlugin_EdictFreed(pEdict);
	RETURN_META(MRES_IGNORED);
}

//
// Server commands
//
static void ForPlayers(const char *Which, void (*Do)(CBasePlayer *))
{
	bool All = !stricmp(Which, "all");
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		if (All || atoi(Which) == i)
		{
			CBasePlayer *pPlayer = Player(i);
			if (pPlayer)
				Do(pPlayer);
		}
}
static msstringlist s_CmdParams;
static msstring s_CmdEvent;
static void CallEvent(CBasePlayer *pPlayer) { pPlayer->CallScriptEvent(s_CmdEvent, s_CmdParams.size() ? &s_CmdParams : NULL); }
static void Cmd_LevelUp()
{
	if (CMD_ARGC() < 2)
	{
		SERVER_PRINT("usage: msscript_levelup <player index|all> [<level>]\n");
		return;
	}
	s_CmdEvent = "h9_levelup";
	s_CmdParams.clearitems();
	if (CMD_ARGC() >= 3)
		s_CmdParams.add(CMD_ARGV(2));
	ForPlayers(CMD_ARGV(1), CallEvent);
}
int MSHost_SpritesMade();
void MSHost_ClientScriptsCount(int &Scripts, int &Sprites);
static void Cmd_Status()
{
	int Players = 0, Scripts, Sprites;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		Players += Player(i) ? 1 : 0;
	MSHost_ClientScriptsCount(Scripts, Sprites);
	SERVER_PRINT(UTIL_VarArgs("msscript: map %s (%s), %d players, %d client scripts running, %d sprites now, %d made\n", MSHost_MapStarted() ? STRING(gpGlobals->mapname) : "(none)", MSHost_ModeName(), Players, Scripts, Sprites, MSHost_SpritesMade()));
	MSFx_Status(); // what the effects sent (effects.cpp)
	// The monsters, and whom they are after
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && i < MSHOST_MAX_ENTS; i++)
	{
		CBaseEntity *pEnt = MSHost_Entity(i);
		if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || INDEXENT(i)->free || FBitSet(pEnt->pev->effects, EF_NODRAW))
			continue;
		CMSMonster *pMonster = (CMSMonster *)pEnt;
		CBaseEntity *pEnemy = pMonster->m_hEnemy;
		SERVER_PRINT(UTIL_VarArgs("msscript:   #%d %s, hp %.0f%s, at (%.0f %.0f %.0f), sees %d, enemy %s\n", i, pMonster->DisplayName(), pMonster->pev->health,
			pMonster->IsAlive() ? "" : " (dead)", pMonster->pev->origin.x, pMonster->pev->origin.y, pMonster->pev->origin.z, pMonster->m_EnemyListNum,
			pEnemy ? pEnemy->DisplayName() : "none"));
	}
}
static void Cmd_Event()
{
	if (CMD_ARGC() < 3)
	{
		SERVER_PRINT("usage: msscript_event <player index|all> <event> [params...]\n");
		return;
	}
	s_CmdEvent = CMD_ARGV(2);
	s_CmdParams.clearitems();
	for (int i = 3; i < CMD_ARGC(); i++)
		s_CmdParams.add(CMD_ARGV(i));
	ForPlayers(CMD_ARGV(1), CallEvent);
}
// A monster where a player looks: 64 units short of what the player's aim meets, at most 256 away
// msscript_after <seconds> <command...>: the command, once that many seconds of the map have passed from now
static void Cmd_After()
{
	if (CMD_ARGC() < 3)
	{
		SERVER_PRINT("usage: msscript_after <seconds> <command...>\n");
		return;
	}
	aftercmd_t After;
	After.Time = gpGlobals->time + atof(CMD_ARGV(1));
	for (int i = 2; i < CMD_ARGC(); i++)
		After.Command += msstring(i > 2 ? " " : "") + CMD_ARGV(i);
	s_After.add(After);
}

// msscript_give <player index|all> <item script> [<count>]: items into a character's inventory (an open window shows them)
static msstring s_GiveItem;
static int s_GiveCount;
static void GiveItem(CBasePlayer *pPlayer)
{
	int Given = MSInv_Give(pPlayer, s_GiveItem, s_GiveCount);
	SERVER_PRINT(UTIL_VarArgs("msscript: %s got %d of %d %s\n", STRING(pPlayer->pev->netname), Given, s_GiveCount, s_GiveItem.c_str()));
}
static void Cmd_Give()
{
	if (CMD_ARGC() < 3)
	{
		SERVER_PRINT("usage: msscript_give <player index|all> <item script, as health_apple> [<count>]\n");
		return;
	}
	if (!MSHost_Adventure())
	{
		SERVER_PRINT(UTIL_VarArgs("msscript_give: %s has no adventure\n", STRING(gpGlobals->mapname)));
		return;
	}
	s_GiveItem = CMD_ARGV(2);
	s_GiveCount = CMD_ARGC() >= 4 ? max(1, atoi(CMD_ARGV(3))) : 1;
	if (!MSItem_Kind(s_GiveItem))
	{
		SERVER_PRINT(UTIL_VarArgs("msscript_give: no item script items/%s\n", s_GiveItem.c_str()));
		return;
	}
	ForPlayers(CMD_ARGV(1), GiveItem);
}

static void Cmd_Spawn()
{
	if (CMD_ARGC() < 2)
	{
		SERVER_PRINT("usage: msscript_spawn <monster script> [<player index>]\n");
		return;
	}
	CBasePlayer *pPlayer = NULL;
	for (int i = CMD_ARGC() >= 3 ? atoi(CMD_ARGV(2)) : 1; i <= gpGlobals->maxClients && !pPlayer; i++)
		pPlayer = Player(i);
	if (!pPlayer || !MSHost_MapStarted())
	{
		SERVER_PRINT("msscript_spawn: no player in game\n");
		return;
	}
	if (!MSHost_Adventure() && !MSHost_Lurkers())
	{
		SERVER_PRINT(UTIL_VarArgs("msscript_spawn: %s has no adventure (an adv_ or roleplay map, or msscript_mode before the map loads)\n", STRING(gpGlobals->mapname)));
		return;
	}
	UTIL_MakeVectors(pPlayer->pev->v_angle);
	Vector Eyes = pPlayer->pev->origin + pPlayer->pev->view_ofs, Flat = Vector(gpGlobals->v_forward.x, gpGlobals->v_forward.y, 0).Normalize();
	TraceResult tr;
	UTIL_TraceLine(Eyes, Eyes + Flat * 320, ignore_monsters, pPlayer->edict(), &tr);
	Vector Origin = Eyes + Flat * max(0.0f, (tr.flFraction * 320) - 64);
	Origin.z = pPlayer->pev->origin.z;
	CMSMonster *pMonster = MSHost_SpawnMonster(CMD_ARGV(1), Origin, Vector(0, pPlayer->pev->v_angle.y + 180, 0));
	SERVER_PRINT(pMonster ? UTIL_VarArgs("msscript: %s spawned (#%d, %.0f hp)\n", pMonster->DisplayName(), pMonster->entindex(), pMonster->pev->health)
						  : UTIL_VarArgs("msscript_spawn: %s did not spawn (not precached at the map's start, or no such script)\n", CMD_ARGV(1)));
}

//
// Metamod
//
static DLL_FUNCTIONS s_Dll, s_DllPost;
C_DLLEXPORT int GetEntityAPI2(DLL_FUNCTIONS *pFunctionTable, int *interfaceVersion)
{
	if (!pFunctionTable || *interfaceVersion != INTERFACE_VERSION)
	{
		*interfaceVersion = INTERFACE_VERSION;
		return FALSE;
	}
	memset(&s_Dll, 0, sizeof(s_Dll));
	s_Dll.pfnSpawn = Spawn;
	s_Dll.pfnKeyValue = KeyValue;
	s_Dll.pfnThink = Think;
	s_Dll.pfnTouch = Touch;
	s_Dll.pfnBlocked = Blocked;
	s_Dll.pfnServerDeactivate = ServerDeactivate;
	s_Dll.pfnClientDisconnect = ClientDisconnect;
	s_Dll.pfnPlayerPreThink = PlayerPreThink;
	s_Dll.pfnClientCommand = ClientCommand;
	s_Dll.pfnStartFrame = StartFrame;
	memcpy(pFunctionTable, &s_Dll, sizeof(DLL_FUNCTIONS));
	return TRUE;
}
C_DLLEXPORT int GetEntityAPI2_Post(DLL_FUNCTIONS *pFunctionTable, int *interfaceVersion)
{
	if (!pFunctionTable || *interfaceVersion != INTERFACE_VERSION)
	{
		*interfaceVersion = INTERFACE_VERSION;
		return FALSE;
	}
	memset(&s_DllPost, 0, sizeof(s_DllPost));
	s_DllPost.pfnServerActivate = ServerActivate_Post;
	s_DllPost.pfnClientPutInServer = ClientPutInServer_Post;
	memcpy(pFunctionTable, &s_DllPost, sizeof(DLL_FUNCTIONS));
	return TRUE;
}

static NEW_DLL_FUNCTIONS s_NewDll;
C_DLLEXPORT int GetNewDLLFunctions(NEW_DLL_FUNCTIONS *pFunctionTable, int *interfaceVersion)
{
	if (!pFunctionTable || *interfaceVersion != NEW_DLL_FUNCTIONS_VERSION)
	{
		*interfaceVersion = NEW_DLL_FUNCTIONS_VERSION;
		return FALSE;
	}
	memset(&s_NewDll, 0, sizeof(s_NewDll));
	s_NewDll.pfnOnFreeEntPrivateData = OnFreeEntPrivateData;
	memcpy(pFunctionTable, &s_NewDll, sizeof(NEW_DLL_FUNCTIONS));
	return TRUE;
}

C_DLLEXPORT int Meta_Query(char *interfaceVersion, plugin_info_t **plinfo, mutil_funcs_t *pMetaUtilFuncs)
{
	*plinfo = &Plugin_info;
	gpMetaUtilFuncs = pMetaUtilFuncs;
	return TRUE;
}
int MSGunfire_GetEngineFunctions(enginefuncs_t *pengfuncsFromEngine, int *interfaceVersion); // gunfire.cpp: TS's shots, heard by monsters
int MSGunfire_GetEngineFunctions_Post(enginefuncs_t *pengfuncsFromEngine, int *interfaceVersion);
static META_FUNCTIONS s_MetaFunctions = {
	NULL,				 // pfnGetEntityAPI
	NULL,				 // pfnGetEntityAPI_Post
	GetEntityAPI2,		 // pfnGetEntityAPI2
	GetEntityAPI2_Post,	 // pfnGetEntityAPI2_Post
	GetNewDLLFunctions,	 // pfnGetNewDLLFunctions
	NULL,				 // pfnGetNewDLLFunctions_Post
	MSGunfire_GetEngineFunctions,	   // pfnGetEngineFunctions
	MSGunfire_GetEngineFunctions_Post, // pfnGetEngineFunctions_Post
};
C_DLLEXPORT int Meta_Attach(PLUG_LOADTIME now, META_FUNCTIONS *pFunctionTable, meta_globals_t *pMGlobals, gamedll_funcs_t *pGamedllFuncs)
{
	gpMetaGlobals = pMGlobals;
	gpGamedllFuncs = pGamedllFuncs;
	memcpy(pFunctionTable, &s_MetaFunctions, sizeof(META_FUNCTIONS));
	MSHost_RegisterCvars();
	MSAmmo_ReadSlowMotion(); // the players' slow motion, for the monsters (ammo.cpp, host/slowmo.cpp)
	MSCharLink_Attach();
	g_MSCharSlotsOn = true; // characters are chosen in the window (src/character/character.cpp)
	REG_SVR_COMMAND("msscript_levelup", Cmd_LevelUp);
	REG_SVR_COMMAND("msscript_event", Cmd_Event);
	REG_SVR_COMMAND("msscript_status", Cmd_Status);
	REG_SVR_COMMAND("msscript_spawn", Cmd_Spawn);
	REG_SVR_COMMAND("msscript_after", Cmd_After);
	REG_SVR_COMMAND("msscript_give", Cmd_Give);
	REG_SVR_COMMAND("msscript_loot", MSPickups_CmdLoot);
	MSBodies_Register();
	MSInvWindow_Register();
	MSGear_Register();
	MSPickups_RegisterFuel();
	MSPickups_RegisterGrenades();
	MSPickups_RegisterFood();
	MSAbility_Register(); // msscript_ability (abilities.cpp)
	MSImplant_Register(); // msscript_implant and its cvars (implants.cpp)
	MSStrike_Register(); // msscript_strike (strike.cpp)
	MSDialog_Register(); // dialog.cpp
	MSQuests_Register(); // msscript_stories, msscript_story (quests.cpp)
	MSSalesmen_Register(); // msscript_salesmen (salesmen.cpp)
	MSCivilians_Register(); // msscript_civilians (civilians.cpp)
	MSTravel_Register(); // msscript_travel, msscript_exits (travel.cpp)
	MSAmmo_Register(); // msscript_ammo (ammo.cpp)
	MSCharWin_Attach(); // the cvar msscript_classes (charwindow.cpp)
	MSCentralChars_Attach(); // ARP_H9Central's commands (central.cpp)
	MSDifficulty_Register(); // the cvar msscript_difficulty and msscript_difficulty_show (difficulty.cpp)
	MSShield_Register(); // msscript_shield (shield.cpp)
	MSLurk_Register(); // msscript_mutants (lurkers.cpp)
	MSGuards_Register(); // msscript_guard_post, msscript_hunt, msscript_hunt_end, msscript_guards (guards.cpp)
	MSNpcVoice_Register(); // msscript_log (npcvoice.cpp)
	MSBotFoes_Register(); // msscript_botfight (botfoes.cpp)
	MSCloakSight_Register(); // msscript_cloak_unseen (cloaksight.cpp)
	MSHeavy_Register();
	MSKnock_Register(); // msscript_knockaway (knockaway.cpp)
	MSProbe_Register(); // msscript_probe, msscript_tp (monprobe.cpp)
	MSSkillSet_Register(); // msscript_skill (skillset.cpp)
	MSPlace_Register(); // msscript_monster_place, msscript_noclip_hide (place.cpp)
	MSMartial_Register(); // msscript_martial, msscript_martial_show (martial.cpp)
	MSSandevistan_Register(); // msscript_sandevistan (sandevistan.cpp)
	SERVER_PRINT("msscript: Master Sword Classic's script engine loaded\n");
	return TRUE;
}
C_DLLEXPORT int Meta_Detach(PLUG_LOADTIME now, PL_UNLOAD_REASON reason)
{
	MapEnd();
	return TRUE;
}
