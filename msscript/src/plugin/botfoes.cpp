// msscript: the monsters RCBot's bots fight. Each living monster that is an enemy of players carries the text "ms_hostile" in
// its noise3, a field only the server has and the game does not use on these entities; a friendly one does not, and neither
// does anything that is not a monster of ours (Apollo RP's shopkeepers). The patched RCBot (rcbot-patch, CHANGE 16) takes a
// marked monster for an enemy, on every map with msscript's monsters; the monsters go for bots as they do for players.
// One that cannot be seen or hurt is not marked: the Game Master, the scripts' hidden helper, never is.
//
// Every monster also has its name in its noise2, for the game's own line about a player it killed (reTS,
// multiplay_gamerules.cpp): its netname is the scripts' own.
//
//   msscript_botfight 0|1     (default 1) 0: nothing is marked, and the bots leave the monsters alone
//   msscript_hostiles         how many are marked now: written here, read by the bots, not a setting
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/Races.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);

static cvar_t s_Fight = {"msscript_botfight", "1", FCVAR_SERVER};
static cvar_t s_Count = {"msscript_hostiles", "0", 0};
static string_t s_Mark;
static float s_Next;

// The engine's copy of a monster's name, one for all monsters of that name: the engine keeps each until the map ends
#define FOE_NAMES 64
static string_t s_Names[FOE_NAMES];
static int s_nNames;
static string_t NameOf(CMSMonster *pMonster)
{
	const char *pszName = pMonster->DisplayName();
	if (!pszName || !*pszName)
		return 0;
	for (int i = 0; i < s_nNames; i++)
		if (!strcmp(STRING(s_Names[i]), pszName))
			return s_Names[i];
	if (s_nNames >= FOE_NAMES)
		return 0;
	return s_Names[s_nNames++] = ALLOC_STRING(pszName);
}

void MSBotFoes_MapStart()
{
	s_nNames = 0;
	s_Mark = ALLOC_STRING("ms_hostile");
	s_Next = 0;
	CVAR_SET_FLOAT(s_Count.name, 0);
}

void MSBotFoes_Think()
{
	if (!s_Mark || gpGlobals->time < s_Next)
		return;
	s_Next = gpGlobals->time + 0.5f;
	CBaseEntity *pPlayer = NULL; // any player in play: every one is of the same race to a monster
	for (int i = 1; i <= gpGlobals->maxClients && !pPlayer; i++)
		if ((pPlayer = MSHost_Entity(i)) && (!pPlayer->IsPlayer() || MSHost_OutOfPlay(pPlayer->pev)))
			pPlayer = NULL;
	bool On = pPlayer && CVAR_GET_FLOAT(s_Fight.name) != 0;
	int Marked = 0;
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && i < MSHOST_MAX_ENTS; i++)
	{
		CBaseEntity *pEnt = MSHost_Entity(i);
		if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || pEnt->IsStructure() || INDEXENT(i)->free)
			continue;
		CMSMonster *pMonster = (CMSMonster *)pEnt;
		bool Target = pMonster->IsAlive() && pMonster->pev->takedamage != DAMAGE_NO && !FBitSet(pMonster->pev->flags, FL_GODMODE) && !FBitSet(pMonster->pev->effects, EF_NODRAW);
		bool Hostile = On && Target && pMonster->IRelationship(pPlayer) < RELATIONSHIP_NO;
		pMonster->pev->noise3 = Hostile ? s_Mark : 0;
		pMonster->pev->noise2 = NameOf(pMonster);
		Marked += Hostile;
	}
	if ((int)CVAR_GET_FLOAT(s_Count.name) != Marked)
		CVAR_SET_FLOAT(s_Count.name, Marked);
}

void MSBotFoes_Register()
{
	CVAR_REGISTER(&s_Fight);
	CVAR_REGISTER(&s_Count);
}
