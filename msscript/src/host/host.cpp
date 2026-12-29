// msscript: what both hosts (the Metamod plugin and the test harness) share: the engine's tables, the
// interpreter's own entity table, and the parts of Classic's server that differ in TS.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Script.h"
#include "Titles.h"
#include "mscentral.h"
#include "SVGlobals.h"
#include "soundent.h"

enginefuncs_t g_engfuncs;
globalvars_t *gpGlobals;
const Vector g_vecZero = Vector(0, 0, 0);
int gmsgTextMsg; // set by the host: the game's own TextMsg
int g_netmsg[NETMSG_NUM]; // Master Sword's own messages: never registered in TS, so 0, and dropped (enginecallback.h)
bool g_MSHost_DropMsg;

//
// The entity table. In TS an edict's private data is the game's object; the interpreter's objects for the same
// edict (a TS player's stand-in) or its own edicts (monsters) are kept here, by edict index.
//
#define MSHOST_MAX_ENTS 4096 // also in mshost.h
static CBaseEntity *s_Ents[MSHOST_MAX_ENTS];

void *MSHost_Private(edict_t *pent)
{
	if (!pent)
		return NULL;
	int idx = ENTINDEX(pent);
	return (idx >= 0 && idx < MSHOST_MAX_ENTS) ? s_Ents[idx] : NULL;
}
// Makes pEnt the interpreter's object for pEdict
void MSHost_Bind(edict_t *pEdict, CBaseEntity *pEnt)
{
	int idx = ENTINDEX(pEdict);
	if (idx < 0 || idx >= MSHOST_MAX_ENTS)
		return;
	s_Ents[idx] = pEnt;
	if (pEnt)
		pEnt->pev = VARS(pEdict);
}
CBaseEntity *MSHost_Unbind(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx < 0 || idx >= MSHOST_MAX_ENTS)
		return NULL;
	CBaseEntity *pEnt = s_Ents[idx];
	s_Ents[idx] = NULL;
	return pEnt;
}
CBaseEntity *MSHost_Entity(int idx) { return (idx >= 0 && idx < MSHOST_MAX_ENTS) ? s_Ents[idx] : NULL; }

//
// Precache: the engine's own, as Classic's SVGlobals.cpp does without its developer logs
//
int PRECACHE_SOUND(const char *pszSound) { return (*g_engfuncs.pfnPrecacheSound)((char *)pszSound); }
int PRECACHE_MODEL(const char *pszModelname) { return (*g_engfuncs.pfnPrecacheModel)((char *)pszModelname); }

// From Classic's SVGlobals.cpp:270
const char *EngineFunc::GetGameDir()
{
	static char cGameDir[MAX_PATH];
	cGameDir[0] = 0;
	GET_GAME_DIR(cGameDir);
	return cGameDir;
}

//
// Classic's server parts that TS has no use for, or that come in a later stage
//
void LogMemoryUsage(msstring_ref Title) {}
void CSVGlobals::LogScript(msstring_ref ScriptName, CBaseEntity *pOwner, int includelevel, bool PrecacheOnly, bool Sucess) {}
msstring_ref PM_GetValue(msstringlist &Params) { return "0"; }	  // Classic's player movement; TS moves its own players
void UTIL_BloodDecalTrace(TraceResult *pTrace, int bloodColor) {} // looks: a later stage

// Titles are a Master Sword player's; the global script registers them, nothing reads them in TS

// No central server: characters are not kept anywhere but the game
__int64 MSCentral::m_CentralTime = 0;
__int64 MSCentral::m_CentralTimeLastRecd = 0;
bool MSCentral::Enabled() { return false; }
void MSCentral::ReadFNFile(msstring a, msstring b) {}
void MSCentral::WriteFNFile(msstring a, msstring b, msstring c, int d) {}

// Server-side effects ("effect beam|glow|screenshake|..."): CScript::ScriptedEffect is in effects.cpp

// Classic's sentences ("!name" sounds) and languages: TS has its own sentences.txt, read by its own code
int g_Language = 0;
int SENTENCEG_Lookup(const char *sample, char *sentencenum) { return -1; }

// Classic's server cvars that scripts read (SVGlobals.cpp), with Classic's values. ms_version is the version the
// scripts check themselves against ("game.revision", "ververify"): the scripts shipped with msscript are NOV2015's.
#include "versioncontrol.h"
static cvar_t s_Cvars[] = {
	{"ms_version", MS_VERSION, FCVAR_EXTDLL},
	{"ms_dev_mode", "0", FCVAR_SERVER},
	{"ms_dynamicnpc", "", 0},
	{"ms_pklevel", "0", FCVAR_SERVER},
	{"ms_fxlimit", "0", FCVAR_SERVER},
	{"ms_serverchar", "1", FCVAR_SERVER},
	{"ms_hp_limit", "0", FCVAR_SERVER},
	{"ms_central_enabled", "0", FCVAR_SERVER},
	{"ms_fake_hp", "0", FCVAR_SERVER},
	{"ms_fake_players", "0", FCVAR_SERVER},
	{"ms_debug_mem", "0", 0},
	{"ms_devlog", "0", 0},
	{"ms_allowdev", "0", 0},
	{"msscript_slowmonsters", "1", FCVAR_SERVER}, // a player's slow motion slows the monsters he sees (slowmo.cpp)
	{"msscript_soundreach", "1", 0}, // how far monsters are heard, times the reach of sounds.cpp; 0: as their scripts have it
	{"msscript_stepreach", "1", 0}, // times how far their steps alone are heard (250 units, a big one's 400); 0: no steps at all
	{"msscript_soundwalls", "0.35", 0}, // the part of that way a monster's sound goes through a wall or floor; 1: walls stop nothing, 0: nothing is heard through them
	{"msscript_soundlog", "0", 0}, // 1: every sound a script starts or stops on the console (sounds.cpp)
	{"msscript_mode", "auto", FCVAR_SERVER}, // adventure, rp, survival, off; auto: by the map's name (world.cpp)
};
void MSHost_RegisterCvars()
{
	for (int i = 0; i < ARRAYSIZE(s_Cvars); i++)
		CVAR_REGISTER(&s_Cvars[i]);
}

// Classic's message boxes (a script's "errormessage", a missing script) would stop a server until someone clicks
// them; here they are console text
void MSHost_Popup(const char *Text, const char *Title)
{
	ALERT(at_error, "msscript: %s: %s\n", Title, Text);
}

// The world, edict 0: Classic's world script and global arrays belong to it (Classic's CWorld)
class CMSWorld : public CBaseEntity
{
};
void MSHost_BindWorld()
{
	static CMSWorld *pWorld;
	if (!pWorld)
		pWorld = new CMSWorld;
	MSHost_Bind(INDEXENT(0), pWorld);
}

// A TS player as the scripts see one: made when they join, with the player script (scripts/h9/player.script)
#define MSHOST_PLAYER_SCRIPT "h9/player"
CBasePlayer *MSHost_PlayerJoined(edict_t *pEdict)
{
	CBasePlayer *pPlayer = (CBasePlayer *)MSHost_Private(pEdict);
	if (pPlayer)
		return pPlayer;
	pPlayer = new CBasePlayer;
	MSHost_Bind(pEdict, pPlayer);
	MSHost_CharacterLoad(pPlayer); // the character, its stats and skills (src/character/character.cpp)
	pPlayer->StoreEntity(pPlayer, ENT_ME);
	if (!pPlayer->Script_Add(MSHOST_PLAYER_SCRIPT, pPlayer))
		ALERT(at_console, "msscript: %s.script not found\n", MSHOST_PLAYER_SCRIPT);
	return pPlayer;
}
// A player who leaves keeps his edict and its serial number, so a monster's handle on him still reads as set
// while it now converts to NULL (his stand-in is deleted below): forget him everywhere a monster holds him
static void MSHost_ForgetPlayer(edict_t *pEdict)
{
	edict_t *pFirst = INDEXENT(0);
	for (int i = 1; i < gpGlobals->maxEntities; i++)
	{
		edict_t *pEd = pFirst + i;
		if (pEd->free || pEd == pEdict)
			continue;
		CBaseEntity *pEnt = (CBaseEntity *)MSHost_Private(pEd);
		if (!pEnt || pEnt->IsPlayer())
			continue;
		CBaseMonster *pMon = pEnt->MyMonsterPointer();
		if (!pMon)
			continue;
		if (pMon->m_hEnemy.Get() == pEdict)
			pMon->m_hEnemy = NULL;
		if (pMon->m_hTargetEnt.Get() == pEdict)
			pMon->m_hTargetEnt = NULL;
		for (int k = 0; k < MAX_OLD_ENEMIES; k++)
			if (pMon->m_hOldEnemy[k].Get() == pEdict)
				pMon->m_hOldEnemy[k] = NULL;
		if (pEnt->IsMSMonster())
		{
			CMSMonster *pMS = (CMSMonster *)pEnt;
			if (pMS->m_LastEnemy.Get() == pEdict)
				pMS->m_LastEnemy = NULL;
			for (int k = 0; k < MAX_ENEMYLIST; k++)
				if (pMS->m_hEnemyList[k].Get() == pEdict)
					pMS->m_hEnemyList[k] = NULL;
		}
	}
}
void MSHost_PlayerLeft(edict_t *pEdict)
{
	MSHost_ForgetPlayer(pEdict);
	CBaseEntity *pEnt = (CBaseEntity *)MSHost_Private(pEdict);
	if (pEnt && pEnt->IsPlayer())
		MSHost_CharacterSave((CBasePlayer *)pEnt);
	pEnt = MSHost_Unbind(pEdict);
	if (pEnt)
	{
		((CBasePlayer *)pEnt)->Deactivate();
		delete pEnt;
	}
}
// Precache what the player script and its client scripts use: at map start, while the engine allows it
void MSHost_PrecachePlayer()
{
	CScript TempScript;
	TempScript.Spawn(MSHOST_PLAYER_SCRIPT, NULL, NULL, true);
}
