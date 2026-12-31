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

// The monsters Classic precaches at a map's start (its ms_dynamicnpc cvar, here with TS's first five and the
// mutants as the default): a monster can only be spawned later if its models and sounds were precached then. The hive's
// monsters after the first twelve mutants come in four kinds each, the plain one and its toxic, acid and alpha ones, all on
// one model (lurkers.cpp, s_Kinds)
#define MSHOST_MONSTERS "monsters/skeleton;monsters/giantrat;monsters/spider;monsters/bat;monsters/zombie;" MSHOST_MUTANTS
#define MSHOST_MUTANTS \
	"monsters/stealth_mutant;monsters/stealth_mutant_toxic;monsters/crawler_mutant;monsters/crawler_mutant_toxic;" \
	"monsters/leaper_mutant;monsters/shambler_mutant;monsters/burner_mutant;monsters/revenant_mutant;" \
	"monsters/brute_mutant;monsters/brute_mutant_toxic;monsters/ravager_mutant_acid;monsters/ravager_mutant_alpha;" \
	"monsters/ant_mutant;monsters/ant_mutant_toxic;monsters/ant_mutant_acid;monsters/ant_mutant_alpha;" \
	"monsters/soldier_ant_mutant;monsters/soldier_ant_mutant_toxic;monsters/soldier_ant_mutant_acid;monsters/soldier_ant_mutant_alpha;" \
	"monsters/beak_mutant;monsters/beak_mutant_toxic;monsters/beak_mutant_acid;monsters/beak_mutant_alpha;" \
	"monsters/chumtoad_mutant;monsters/chumtoad_mutant_toxic;monsters/chumtoad_mutant_acid;monsters/chumtoad_mutant_alpha;" \
	"monsters/demonwing_mutant;monsters/demonwing_mutant_toxic;monsters/demonwing_mutant_acid;monsters/demonwing_mutant_alpha;" \
	"monsters/big_demonwing_mutant;monsters/big_demonwing_mutant_toxic;monsters/big_demonwing_mutant_acid;" \
	"monsters/big_demonwing_mutant_alpha;" \
	"monsters/huge_demonwing_mutant;monsters/huge_demonwing_mutant_toxic;monsters/huge_demonwing_mutant_acid;" \
	"monsters/huge_demonwing_mutant_alpha;" \
	"monsters/fire_demonwing_mutant;monsters/fire_demonwing_mutant_toxic;monsters/fire_demonwing_mutant_acid;" \
	"monsters/fire_demonwing_mutant_alpha;" \
	"monsters/hunter_mutant;monsters/hunter_mutant_toxic;monsters/hunter_mutant_acid;monsters/hunter_mutant_alpha;" \
	"monsters/horror_mutant;monsters/horror_mutant_toxic;monsters/horror_mutant_acid;monsters/horror_mutant_alpha;" \
	"monsters/ravenous_mutant;monsters/ravenous_mutant_toxic;monsters/ravenous_mutant_acid;monsters/ravenous_mutant_alpha;" \
	"monsters/ember_ravenous_mutant;monsters/ember_ravenous_mutant_toxic;monsters/ember_ravenous_mutant_acid;" \
	"monsters/ember_ravenous_mutant_alpha;" \
	"monsters/pale_ravenous_mutant;monsters/pale_ravenous_mutant_toxic;monsters/pale_ravenous_mutant_acid;" \
	"monsters/pale_ravenous_mutant_alpha;" \
	"monsters/skeleton_mutant;monsters/skeleton_mutant_toxic;monsters/skeleton_mutant_acid;monsters/skeleton_mutant_alpha;" \
	"monsters/great_shambler_mutant;monsters/great_shambler_mutant_toxic;monsters/great_shambler_mutant_acid;" \
	"monsters/great_shambler_mutant_alpha;" \
	"monsters/tube_mutant;monsters/tube_mutant_toxic;monsters/tube_mutant_acid;monsters/tube_mutant_alpha;" \
	"monsters/huge_mutant;monsters/huge_mutant_toxic;monsters/huge_mutant_acid;monsters/huge_mutant_alpha;" \
	"monsters/rust_hound_mutant;monsters/rust_hound_mutant_toxic;monsters/rust_hound_mutant_acid;monsters/rust_hound_mutant_alpha;" \
	"monsters/gatecrusher_mutant;monsters/gatecrusher_mutant_toxic;monsters/gatecrusher_mutant_acid;monsters/gatecrusher_mutant_alpha;" \
	"monsters/sand_reaper_mutant;monsters/sand_reaper_mutant_toxic;monsters/sand_reaper_mutant_acid;monsters/sand_reaper_mutant_alpha;" \
	"monsters/heavy_mutant;monsters/heavy_mutant_toxic;monsters/heavy_mutant_acid;monsters/heavy_mutant_alpha;" \
	"monsters/heavy_mutant_crusher;monsters/heavy_mutant_crusher_toxic;monsters/heavy_mutant_crusher_acid;monsters/heavy_mutant_crusher_alpha;" \
	"monsters/heavy_mutant_ripper;monsters/heavy_mutant_ripper_toxic;monsters/heavy_mutant_ripper_acid;monsters/heavy_mutant_ripper_alpha;monsters/heavy_mutant_hive;monsters/heavy_mutant_hive_toxic;monsters/heavy_mutant_hive_acid;monsters/heavy_mutant_hive_alpha;"

static bool s_MapStarted;
static msmode_e s_Mode = MSMODE_OFF;
static bool s_Lurkers;
static msstringlist s_Loaded; // the monsters loaded as this map started: the only ones that can come later
const msstringlist &MSHost_Loaded() { return s_Loaded; }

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
// Mutants now and then: on a roleplay map, and with msscript_mutants_all on every other map too, as a third side in its game.
// Not on an adv_ map, which has monsters of its own, nor where msscript_mode is off, nor on a map whose name begins with a
// word of msscript_mutants_not, and never on an EntMod map (the owner, 2026-12-22), a map with "entmap" or "entmod" in its name
static bool EntModMap(const char *pszMap)
{
	for (; pszMap && *pszMap; pszMap++)
	{
		if (!strnicmp(pszMap, "entmap", 6) || !strnicmp(pszMap, "entmod", 6))
			return true;
	}
	return false;
}
static bool NotHere(const char *pszMap)
{
	const char *psz = CVAR_GET_STRING("msscript_mutants_not");
	while (psz && *psz)
	{
		size_t n = strcspn(psz, " ,;");
		if (n && !strnicmp(pszMap, psz, n))
			return true;
		psz += n + (psz[n] ? 1 : 0);
	}
	return false;
}
static bool DecideLurkers(const char *pszMap)
{
	if (s_Mode == MSMODE_RP)
		return true;
	const char *pszSet = CVAR_GET_STRING("msscript_mode");
	return s_Mode != MSMODE_ADVENTURE && !EntModMap(pszMap) && !NotHere(pszMap) && !(pszSet && !stricmp(pszSet, "off")) && CVAR_GET_FLOAT("msscript_mutants") >= 1 && CVAR_GET_FLOAT("msscript_mutants_all") != 0;
}
bool MSHost_Lurkers() { return s_Lurkers; }
// HAVOC 9's Strategy mode (ts_strategy.amxx, docs/STRATEGY.txt): a map named h9_st_, or one whose own mapconfig
// (mapconfigs/<map>.cfg, which h9_autoconfig runs after the precache) sets st_enabled 2, as ts_strategy's claim has it.
// Decided as the map starts, so that its soldiers are loaded then (guards.cpp) and its net may be big (lurkers.cpp)
static bool s_Strategy;
static bool MapconfigSays(const char *pszMap, const char *pszName, const char *pszValue)
{
	char cPath[128];
	_snprintf(cPath, sizeof(cPath) - 1, "mapconfigs/%s.cfg", pszMap);
	cPath[sizeof(cPath) - 1] = 0;
	int Size = 0;
	byte *pFile = LOAD_FILE_FOR_ME(cPath, &Size);
	if (!pFile)
		return false;
	bool Says = false;
	size_t Len = strlen(pszName);
	for (const char *p = (const char *)pFile, *End = p + Size; p < End;)
	{
		const char *Eol = p;
		while (Eol < End && *Eol != '\n')
			Eol++;
		while (p < Eol && (*p == ' ' || *p == '\t'))
			p++;
		if ((size_t)(Eol - p) > Len && !strnicmp(p, pszName, Len) && (p[Len] == ' ' || p[Len] == '\t'))
		{
			const char *v = p + Len;
			while (v < Eol && (*v == ' ' || *v == '\t' || *v == '"'))
				v++;
			size_t n = strlen(pszValue);
			Says = (size_t)(Eol - v) >= n && !strncmp(v, pszValue, n) && (v + n == Eol || v[n] == '"' || v[n] == ' ' || v[n] == '\t' || v[n] == '\r');
		}
		p = Eol + 1;
	}
	FREE_FILE(pFile);
	return Says;
}
static bool DecideStrategy(const char *pszMap) { return !strnicmp(pszMap, "h9_st_", 6) || MapconfigSays(pszMap, "st_enabled", "2"); }
bool MSHost_Strategy() { return s_Strategy; }
bool MSHost_OutOfPlay(entvars_t *pev)
{
	return FBitSet(pev->flags, FL_CLIENT) && (pev->iuser1 || FBitSet(pev->flags, FL_SPECTATOR) || pev->movetype == MOVETYPE_NOCLIP ||
										 (FBitSet(pev->effects, EF_NODRAW) && pev->takedamage == DAMAGE_NO));
}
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
	s_Lurkers = DecideLurkers(pszMapName);
	s_Strategy = DecideStrategy(pszMapName);
	ALERT(at_console, "msscript: %s plays %s\n", pszMapName, s_Mode == MSMODE_OFF ? "no adventure (msscript_mode, or adv_, rp_, tsrp_ maps)" : MSHost_ModeName());
	g_fInPrecache = true;
	s_Loaded.clear();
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

	// Classic's CMSMonster::DynamicPrecache (NPCGlobal.cpp): each monster spawned in precache mode only. On a map with
	// no adventure only the mutants, and none where they do not turn up: they would take a match's precache slots for nothing
	const char *pszList = CVAR_GET_STRING("ms_dynamicnpc");
	msstringlist Monsters;
	if (s_Mode != MSMODE_OFF)
		TokenizeString(pszList && *pszList ? pszList : MSHOST_MONSTERS, Monsters);
	else if (s_Lurkers)
		TokenizeString(MSHOST_MUTANTS, Monsters);
	// and on a Strategy map the adventure's Mutant, the neutral zones' defender (ts_strategy, ST_DEF_MUTANT: msscript_monster_at mutant)
	if (s_Mode == MSMODE_OFF && !strnicmp(pszMapName, "h9_st_", 6))
		Monsters.add("monsters/zombie");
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
	MSHost_SoundsThink();
	if (gpGlobals->time > CSoundEnt::m_gSoundEnt.m_TimeLastThink + 0.3f)
		CSoundEnt::m_gSoundEnt.Think();
}

void MSHost_MapEnd()
{
	if (!s_MapStarted)
		return;
	s_MapStarted = false;
	MSHost_ClientScriptsEnd();
	MSHost_SoundsMapEnd();
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		MSHost_PlayerLeft(INDEXENT(i));
	MSGlobals::EndMap();
}

// A monster: Classic's CMSMonster on an entity of the host's. Its script decides the rest (model, size, health).
// While the map precaches, it only precaches and is removed (Classic's CMSMonster::Spawn does that).
CMSMonster *MSHost_SpawnMonster(msstring_ref ScriptName, const Vector &Origin, const Vector &Angles)
{
	if (g_fInPrecache)
	{
		bool Known = false;
		for (int i = 0; i < (int)s_Loaded.size() && !Known; i++)
			Known = !stricmp(s_Loaded[i].c_str(), ScriptName);
		if (!Known)
			s_Loaded.push_back(ScriptName);
	}
	edict_t *pEdict = MSHost_GameEntity();
	if (!pEdict)
		return NULL;
	pEdict->v.origin = Origin;
	pEdict->v.angles = Angles;
	CMSMonster *pMonster = new CMSMonster;
	MSHost_Bind(pEdict, pMonster);
	int Serial = pEdict->serialnumber;
	pMonster->Spawn(ScriptName);
	// Removed: precache only, or its script is missing. Spawn's SUB_Remove is REMOVE_ENTITY, which Xash does at once: the edict is
	// freed (its flags cleared, its serial number moved on) and pMonster deleted with it (MSHost_EntityFreed), so pMonster is not read
	if (pEdict->free || pEdict->serialnumber != Serial || FBitSet(pEdict->v.flags, FL_KILLME))
		return NULL;
	return pMonster;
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
