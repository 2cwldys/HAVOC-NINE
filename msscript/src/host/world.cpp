// msscript: the map's life as Classic's server lives it (CWorld::Precache, StartFrame), and the monsters' entities.
// What both hosts share; each host supplies MSHost_GameEntity (the plugin: a TS info_target, the harness: its own).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Script.h"
#include "Global.h"
#include "soundent.h"

void MSGlobalItemInit();
extern DLL_GLOBAL bool g_fInPrecache;
void *MSHost_Private(edict_t *pent);
void MSHost_Bind(edict_t *pEdict, CBaseEntity *pEnt);
CBaseEntity *MSHost_Unbind(edict_t *pEdict);

// The monsters Classic precaches at a map's start (its ms_dynamicnpc cvar, here with TS's first five as the
// default): a monster can only be spawned later if its models and sounds were precached then
#define MSHOST_MONSTERS "monsters/skeleton;monsters/giantrat;monsters/spider;monsters/bat;monsters/zombie"

static bool s_MapStarted;
static msmode_e s_Mode = MSMODE_OFF;

static bool HasCI(const char *psz, const char *pszPart)
{
	for (size_t n = strlen(pszPart); psz && *psz; psz++)
		if (!strnicmp(psz, pszPart, n))
			return true;
	return false;
}
bool MSHost_RoleplayMapName(const char *pszMap)
{
	return !strnicmp(pszMap, "rp_", 3) || !strnicmp(pszMap, "tsrp_", 5) || HasCI(pszMap, "_rp_") || HasCI(pszMap, "_tsrp_");
}
// msscript_mode, when it names one (a game mode sets it before the map loads: the map's own config runs too late,
// after the precache); otherwise the map's name: adv_ an adventure, Apollo RP's roleplay maps, any other off
static msmode_e DecideMode(const char *pszMap)
{
	const char *pszSet = CVAR_GET_STRING("msscript_mode");
	if (pszSet && !stricmp(pszSet, "adventure"))
		return MSMODE_ADVENTURE;
	if (pszSet && !stricmp(pszSet, "rp"))
		return MSMODE_RP;
	if (pszSet && !stricmp(pszSet, "survival"))
		return MSMODE_SURVIVAL;
	if (pszSet && !stricmp(pszSet, "off"))
		return MSMODE_OFF;
	if (!strnicmp(pszMap, "adv_", 4))
		return MSMODE_ADVENTURE;
	if (MSHost_RoleplayMapName(pszMap))
		return MSMODE_RP;
	return MSMODE_OFF;
}
msmode_e MSHost_Mode() { return s_Mode; }
const char *MSHost_ModeName()
{
	static const char *s_Names[] = {"off", "adventure", "rp", "survival"};
	return s_Names[s_Mode];
}

// From Classic's CWorld::Precache (world.cpp:439): what a map's start sets up for the scripts and monsters,
// while the engine still takes precaches. TS's own world does the rest (game rules, light styles, nodes).
void MSHost_MapStart(const char *pszMapName)
{
	if (s_MapStarted)
		return;
	s_MapStarted = true;
	s_Mode = DecideMode(pszMapName);
	ALERT(at_console, "msscript: %s plays %s\n", pszMapName, s_Mode == MSMODE_OFF ? "no adventure (msscript_mode, or adv_, rp_, tsrp_ maps)" : MSHost_ModeName());
	g_fInPrecache = true;
	MSGlobals::IsServer = true;
	MSGlobalItemInit();
	MSGlobals::MapName = pszMapName;
	MSHost_BindWorld();

	CSoundEnt::m_gSoundEnt.Spawn(); // what monsters hear
	MSHost_PrecacheCombat();		// blood sprites and decals
	PRECACHE_SOUND("common/bodydrop1.wav"); // dead bodies hitting the ground (animation events)
	PRECACHE_SOUND("common/bodydrop2.wav");
	PRECACHE_SOUND("common/bodydrop3.wav");
	PRECACHE_SOUND("common/bodydrop4.wav");

	MSGlobals::NewMap();
	MSHost_PrecachePlayer();

	// Classic's CMSMonster::DynamicPrecache (NPCGlobal.cpp): each monster spawned in precache mode only. None on a
	// map with no adventure: their models and sounds would take a match's precache slots for nothing
	const char *pszList = CVAR_GET_STRING("ms_dynamicnpc");
	msstringlist Monsters;
	if (s_Mode != MSMODE_OFF)
		TokenizeString(pszList && *pszList ? pszList : MSHOST_MONSTERS, Monsters);
	for (int i = 0; i < Monsters.size(); i++)
	{
		ALERT(at_console, "msscript: precaching monster %s\n", Monsters[i].c_str());
		MSHost_SpawnMonster(Monsters[i], g_vecZero, g_vecZero);
	}

	g_fInPrecache = false;
}
bool MSHost_MapStarted() { return s_MapStarted; }

// From Classic's StartFrame (client.cpp:1913): the scripts' shared think, and the sounds monsters hear growing old
void MSHost_Frame()
{
	if (!s_MapStarted)
		return;
	MSGlobals::SharedThink();
	MSHost_CharactersThink();
	if (gpGlobals->time > CSoundEnt::m_gSoundEnt.m_TimeLastThink + 0.3f)
		CSoundEnt::m_gSoundEnt.Think();
}

void MSHost_MapEnd()
{
	if (!s_MapStarted)
		return;
	s_MapStarted = false;
	MSHost_ClientScriptsEnd();
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		MSHost_PlayerLeft(INDEXENT(i));
	MSGlobals::EndMap();
}

// A monster: Classic's CMSMonster on an entity of the host's. Its script decides the rest (model, size, health).
// While the map precaches, it only precaches and is removed (Classic's CMSMonster::Spawn does that).
CMSMonster *MSHost_SpawnMonster(msstring_ref ScriptName, const Vector &Origin, const Vector &Angles)
{
	edict_t *pEdict = MSHost_GameEntity();
	if (!pEdict)
		return NULL;
	pEdict->v.origin = Origin;
	pEdict->v.angles = Angles;
	CMSMonster *pMonster = new CMSMonster;
	MSHost_Bind(pEdict, pMonster);
	pMonster->Spawn(ScriptName);
	return FBitSet(pEdict->v.flags, FL_KILLME) ? NULL : pMonster; // removed: precache only, or its script is missing
}

// The engine frees an edict (the plugin: TS frees its object; the harness: its frame): the interpreter's object for
// it goes too. Players are left to MSHost_PlayerLeft.
void MSHost_EntityFreed(edict_t *pEdict)
{
	CBaseEntity *pEnt = (CBaseEntity *)MSHost_Private(pEdict);
	if (!pEnt || pEnt->IsPlayer() || !ENTINDEX(pEdict))
		return;
	MSHost_Unbind(pEdict);
	// Classic's entity classes have no virtual destructor: each is deleted as what it is
	if (pEnt->IsMSMonster())
		delete (CMSMonster *)pEnt; // its destructor deactivates it
	else
	{
		pEnt->Deactivate();
		delete pEnt;
	}
}
