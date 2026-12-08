// msscript: mutants in the dark corners of a roleplay map, and in every other game mode as enemies of both teams. Now and
// then one turns up at a spot a player may walk to, never where a living player sees it come, and a few at a time at the
// most. Not on an adv_ map, whose monsters are its own (strike.cpp). world.cpp's MSHost_Lurkers says which maps have them.
//
// A map's dark spots are in addons/msscript/mutants/<map>.txt, which export-map/darkspots.mjs writes from the light on
// the map's floors: "spot <x> <y> <z> [big]", a standing player's origin; "big" has room for the widest mutants. A
// roleplay map without the file has none of them. Any other map without it learns its spots as it is played: the floor
// players and bots have stood on, LEARN_APART from each other and LEARN_START from where players start.
//
//   msscript_mutants <n>            how many may be alive at once, 0 to 16 (default 3); 0: none come, and those here go
//   msscript_mutants_spot <n>       how many of those alive may have come at one spot (default 1); 0: no limit. One that dies or
//                                   goes makes room at its spot
//   msscript_mutants_every <s>      the seconds between two of them, on average (default 240)
//   msscript_mutants_all 0|1        (default 1) 0: on roleplay maps only. Read as a map starts
//   msscript_mutants_show           the spots, the mutants alive and when the next one is due
//   msscript_mutants_now            the next one is due at once (a test)
//   msscript_mutants_clear          those alive go (ts_matchmode, as a round starts)
//
// One comes only within reach of a living player (LURK_NEAR to LURK_FAR away). It goes again when no living player has been
// within LURK_LEAVE of it, or has seen it, for LURK_ALONE seconds, so an empty district does not fill the count.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);
void *MSHost_Private(edict_t *pent);
bool MSProbe_Bots(); // monprobe.cpp: bots count as players, in a test

#define LURK_SPOTS 128
#define LURK_MAX 16
#define LURK_NEAR 600.0f
#define LURK_FAR 2400.0f
#define LURK_LEAVE 3000.0f
#define LURK_ALONE 120.0f
#define LURK_RETRY 15.0f // no spot would do: looked at again this much later
#define LURK_FEET 32.0f	 // a monster's origin is at its feet, a spot's 36 units over the floor
#define LEARN_APART 256.0f
#define LEARN_START 512.0f
#define LEARN_STARTS 256
#define LEARN_ROOM 56.0f // a wide mutant's middle fits this far each way too (darkspots.mjs, BIG_ROOM)

static cvar_t s_Most = {"msscript_mutants", "3", FCVAR_SERVER};
static cvar_t s_PerSpot = {"msscript_mutants_spot", "1", 0};
static cvar_t s_Every = {"msscript_mutants_every", "240", 0};
static cvar_t s_All = {"msscript_mutants_all", "1", FCVAR_SERVER};

// How often each comes against the others, in a city (a roleplay map) and on any other map, 0: never there; the wide and tall
// ones only at a big spot. One that comes on other maps must be in world.cpp's MSHOST_MUTANTS, in cities in MSHOST_MONSTERS
struct lurkkind_t
{
	const char *Script;
	int City, Other;
	bool Big;
};
static const lurkkind_t s_Kinds[] = {
	{"monsters/leaper_mutant", 12, 12, false},
	{"monsters/crawler_mutant", 10, 10, false},
	{"monsters/stealth_mutant", 8, 8, false},
	{"monsters/zombie", 6, 0, false}, // the adventure maps' Mutant
	{"monsters/burner_mutant", 0, 6, false},
	{"monsters/crawler_mutant_toxic", 4, 4, false},
	{"monsters/shambler_mutant", 4, 4, false},
	{"monsters/stealth_mutant_toxic", 2, 2, false},
	{"monsters/revenant_mutant", 0, 4, true},
	{"monsters/brute_mutant", 0, 4, true},
	{"monsters/brute_mutant_toxic", 0, 2, true},
	{"monsters/ravager_mutant_acid", 0, 2, true},
	{"monsters/ravager_mutant_alpha", 0, 1, true},
};
#define LURK_KINDS ((int)(sizeof(s_Kinds) / sizeof(s_Kinds[0])))

struct lurkspot_t
{
	Vector Origin;
	bool Big;
};
static lurkspot_t s_Spots[LURK_SPOTS];
static int s_nSpots;

static bool s_Learn;  // no file: the spots are learned
static int s_Oldest;  // the table is full: the next one takes this one's place
static Vector s_Starts[LEARN_STARTS];
static int s_nStarts; // -1: not looked for yet (the map's entities come after its start)

struct lurker_t
{
	edict_t *pEdict;
	void *pMonster; // to tell a freed and reused edict from ours
	float LastCompany;
	int Spot; // where it came: into s_Spots
};
static lurker_t s_Live[LURK_MAX];
static float s_NextAt, s_NextThink;

static int Most() { return max(0, min(LURK_MAX, (int)CVAR_GET_FLOAT(s_Most.name))); }
static float Wait() { return max(10.0f, CVAR_GET_FLOAT(s_Every.name)) * RANDOM_FLOAT(0.5f, 1.5f); }

void MSLurk_MapStart(const char *pszMap)
{
	s_nSpots = 0;
	memset(s_Live, 0, sizeof(s_Live));
	s_NextThink = 0;
	s_NextAt = gpGlobals->time + Wait();
	s_Learn = false;
	s_Oldest = 0;
	s_nStarts = -1;
	if (!MSHost_Lurkers())
		return;
	char cPath[128];
	_snprintf(cPath, sizeof(cPath) - 1, "addons/msscript/mutants/%s.txt", pszMap);
	cPath[sizeof(cPath) - 1] = 0;
	int Size = 0;
	byte *pFile = g_engfuncs.pfnLoadFileForMe(cPath, &Size);
	if (!pFile)
	{
		s_Learn = MSHost_Mode() != MSMODE_RP;
		return;
	}
	const char *p = (const char *)pFile, *End = p + Size;
	while (p < End && s_nSpots < LURK_SPOTS)
	{
		char Line[128];
		int n = 0;
		for (; p < End && *p != '\n'; p++)
			if (n < (int)sizeof(Line) - 1 && *p != '\r')
				Line[n++] = *p;
		Line[n] = 0;
		p++;
		float x, y, z;
		char Room[8] = "";
		if (sscanf(Line, "spot %f %f %f %7s", &x, &y, &z, Room) < 3)
			continue;
		s_Spots[s_nSpots].Origin = Vector(x, y, z);
		s_Spots[s_nSpots++].Big = !stricmp(Room, "big");
	}
	g_engfuncs.pfnFreeFile(pFile);
	ALERT(at_console, "msscript: %d dark spots for mutants on %s\n", s_nSpots, pszMap);
}

// A living player in play, bots too
static CBasePlayer *Anyone(int idx)
{
	CBaseEntity *pEnt = idx >= 1 && idx <= gpGlobals->maxClients ? MSHost_Entity(idx) : NULL;
	if (!pEnt || !pEnt->IsPlayer())
		return NULL;
	entvars_t *pev = pEnt->pev;
	return pev->health > 0 && pev->deadflag == DEAD_NO && !MSHost_OutOfPlay(pev) ? (CBasePlayer *)pEnt : NULL;
}
// A person, or a bot in a test: whom the mutants come for
static CBasePlayer *Someone(int idx)
{
	CBasePlayer *pPlayer = Anyone(idx);
	return pPlayer && (!FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) || MSProbe_Bots()) ? pPlayer : NULL;
}

static bool Roomy(const Vector &At)
{
	static const int s_Side[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	for (int i = 0; i < 5; i++)
	{
		Vector Mid = At + Vector(s_Side[i][0] * LEARN_ROOM, s_Side[i][1] * LEARN_ROOM, 0);
		TraceResult tr;
		UTIL_TraceHull(Mid, Mid, ignore_monsters, large_hull, NULL, &tr);
		if (tr.fStartSolid || tr.fAllSolid)
			return false;
	}
	return true;
}
static bool Close(const Vector &At, const Vector &To, float Reach) { return (At - To).Length() < Reach; }

// The floor each living player stands on, of the world itself: not of a lift, a door or a ship
static void Learn()
{
	if (s_nStarts < 0)
	{
		s_nStarts = 0;
		static const char *s_Classes[] = {"info_player_start", "info_player_deathmatch", "info_player_team1", "info_player_team2", "info_player_team3", "info_player_team4"};
		for (int c = 0; c < 6; c++)
			for (edict_t *p = FIND_ENTITY_BY_CLASSNAME(NULL, s_Classes[c]); !FNullEnt(p) && s_nStarts < LEARN_STARTS; p = FIND_ENTITY_BY_CLASSNAME(p, s_Classes[c]))
				s_Starts[s_nStarts++] = p->v.origin;
	}
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBasePlayer *pPlayer = Anyone(i);
		if (!pPlayer)
			continue;
		entvars_t *pev = pPlayer->pev;
		if (!FBitSet(pev->flags, FL_ONGROUND) || FBitSet(pev->flags, FL_DUCKING) || pev->waterlevel || pev->movetype != MOVETYPE_WALK || (pev->groundentity && ENTINDEX(pev->groundentity)))
			continue;
		Vector At = pev->origin;
		bool Taken = false;
		for (int k = 0; k < s_nSpots && !Taken; k++)
			Taken = Close(At, s_Spots[k].Origin, LEARN_APART);
		for (int k = 0; k < s_nStarts && !Taken; k++)
			Taken = Close(At, s_Starts[k], LEARN_START);
		if (Taken)
			continue;
		lurkspot_t &S = s_Spots[s_nSpots < LURK_SPOTS ? s_nSpots++ : s_Oldest++ % LURK_SPOTS];
		S.Origin = At;
		S.Big = Roomy(At);
	}
}

// How far the nearest living player is, and whether one has a clear line to the body standing there, whichever way they look
static float Nearest(const Vector &Feet, bool &Seen)
{
	float Best = 1e9f;
	Seen = false;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBasePlayer *pPlayer = Someone(i);
		if (!pPlayer)
			continue;
		Vector Eyes = pPlayer->pev->origin + pPlayer->pev->view_ofs;
		Best = min(Best, (float)(Feet - pPlayer->pev->origin).Length());
		for (int h = 0; h < 3 && !Seen; h++)
		{
			TraceResult tr;
			UTIL_TraceLine(Eyes, Feet + Vector(0, 0, 8 + h * 32), ignore_monsters, pPlayer->edict(), &tr);
			Seen = tr.flFraction >= 1.0f;
		}
	}
	return Best;
}

static CMSMonster *Living(const lurker_t &L)
{
	if (!L.pEdict || L.pEdict->free || MSHost_Private(L.pEdict) != L.pMonster)
		return NULL;
	CBaseEntity *pNow = MSHost_Entity(ENTINDEX(L.pEdict));
	if (!pNow || (void *)pNow != L.pMonster || !pNow->IsMSMonster() || !pNow->IsAlive())
		return NULL;
	return (CMSMonster *)pNow;
}

static int Weight(const lurkkind_t &K, bool Big)
{
	return K.Big && !Big ? 0 : MSHost_Mode() == MSMODE_RP ? K.City : K.Other;
}
static const char *PickKind(bool Big)
{
	int Sum = 0;
	for (int i = 0; i < LURK_KINDS; i++)
		Sum += Weight(s_Kinds[i], Big);
	int Roll = RANDOM_LONG(1, Sum);
	for (int i = 0; i < LURK_KINDS; i++)
	{
		int W = Weight(s_Kinds[i], Big);
		if (W && (Roll -= W) <= 0)
			return s_Kinds[i].Script;
	}
	return s_Kinds[0].Script;
}

// The living ones that came at this spot
static int AtSpot(int Spot)
{
	int n = 0;
	for (int i = 0; i < LURK_MAX; i++)
		if (s_Live[i].pEdict && s_Live[i].Spot == Spot && Living(s_Live[i]))
			n++;
	return n;
}

// One mutant, at a spot picked by chance among those that will do now
static bool Come(lurker_t &L)
{
	int PerSpot = (int)CVAR_GET_FLOAT(s_PerSpot.name);
	int Order[LURK_SPOTS];
	for (int i = 0; i < s_nSpots; i++)
		Order[i] = i;
	for (int i = 0; i < s_nSpots; i++)
	{
		int j = RANDOM_LONG(i, s_nSpots - 1), k = Order[j];
		Order[j] = Order[i];
		Order[i] = k;
		const lurkspot_t &S = s_Spots[k];
		if (PerSpot > 0 && AtSpot(k) >= PerSpot)
			continue;
		Vector Feet = S.Origin - Vector(0, 0, LURK_FEET);
		bool Seen;
		float Dist = Nearest(Feet, Seen);
		if (Seen || Dist < LURK_NEAR || Dist > LURK_FAR)
			continue;
		CBaseEntity *pList[4]; // nobody and nothing stands there
		if (UTIL_EntitiesInBox(pList, 4, Feet - Vector(48, 48, 8), Feet + Vector(48, 48, 96), FL_MONSTER | FL_CLIENT))
			continue;
		const char *pszKind = PickKind(S.Big);
		CMSMonster *pMonster = MSHost_SpawnMonster(pszKind, Feet, Vector(0, RANDOM_FLOAT(0, 360), 0));
		if (!pMonster)
		{
			ALERT(at_console, "msscript: %s did not come (a script missing, or not precached: ms_dynamicnpc)\n", pszKind);
			return false;
		}
		edict_t *pEdict = pMonster->edict();
		DROP_TO_FLOOR(pEdict);
		TraceResult tr;
		TRACE_MONSTER_HULL(pEdict, pEdict->v.origin, pEdict->v.origin, ignore_monsters, pEdict, &tr);
		if (tr.fStartSolid || tr.fAllSolid) // too narrow for this one
		{
			UTIL_Remove(pMonster);
			continue;
		}
		L.pEdict = pEdict;
		L.pMonster = pMonster;
		L.LastCompany = gpGlobals->time;
		L.Spot = k;
		ALERT(at_console, "msscript: %s lurks at %.0f %.0f %.0f, %.0f units from the nearest player\n", pMonster->DisplayName(), pEdict->v.origin.x, pEdict->v.origin.y,
			  pEdict->v.origin.z, Dist);
		return true;
	}
	return false;
}

void MSLurk_Think()
{
	if ((!s_nSpots && !s_Learn) || gpGlobals->time < s_NextThink)
		return;
	s_NextThink = gpGlobals->time + 1.0f;
	if (s_Learn)
		Learn();
	int Cap = Most(), Alive = 0, Free = -1;
	for (int i = 0; i < LURK_MAX; i++)
	{
		lurker_t &L = s_Live[i];
		CMSMonster *pMonster = Living(L);
		if (pMonster)
		{
			bool Seen;
			float Dist = Nearest(pMonster->pev->origin, Seen);
			if (Seen || Dist <= LURK_LEAVE)
				L.LastCompany = gpGlobals->time;
			if (Cap && gpGlobals->time - L.LastCompany < LURK_ALONE)
			{
				Alive++;
				continue;
			}
			UTIL_Remove(pMonster);
		}
		L.pEdict = NULL;
		L.pMonster = NULL;
		if (Free < 0)
			Free = i;
	}
	if (!Cap || gpGlobals->time < s_NextAt)
		return;
	if (Alive >= Cap || Free < 0) // the wait starts again once there is room
		s_NextAt = gpGlobals->time + Wait();
	else
		s_NextAt = gpGlobals->time + (Come(s_Live[Free]) ? Wait() : LURK_RETRY);
}

static void Cmd_Show()
{
	SERVER_PRINT(UTIL_VarArgs("msscript_mutants %d, one every %.0f s on average: %d %s spots on %s, the next one due in %.0f s\n", Most(), CVAR_GET_FLOAT(s_Every.name), s_nSpots,
							  s_Learn ? "learned" : "dark", STRING(gpGlobals->mapname), max(0.0f, s_NextAt - gpGlobals->time)));
	for (int i = 0; i < LURK_MAX; i++)
		if (CMSMonster *pMonster = Living(s_Live[i]))
			SERVER_PRINT(UTIL_VarArgs("  #%d %s, hp %.0f, at %.0f %.0f %.0f, came at spot %d\n", pMonster->entindex(), pMonster->DisplayName(), pMonster->pev->health, pMonster->pev->origin.x,
									  pMonster->pev->origin.y, pMonster->pev->origin.z, s_Live[i].Spot + 1));
}
static void Cmd_Now() { s_NextAt = 0; }
static void Cmd_Clear()
{
	for (int i = 0; i < LURK_MAX; i++)
	{
		if (CMSMonster *pMonster = Living(s_Live[i]))
			UTIL_Remove(pMonster);
		s_Live[i].pEdict = NULL;
		s_Live[i].pMonster = NULL;
	}
}

void MSLurk_Register()
{
	CVAR_REGISTER(&s_Most);
	CVAR_REGISTER(&s_PerSpot);
	CVAR_REGISTER(&s_Every);
	CVAR_REGISTER(&s_All);
	REG_SVR_COMMAND("msscript_mutants_show", Cmd_Show);
	REG_SVR_COMMAND("msscript_mutants_now", Cmd_Now);
	REG_SVR_COMMAND("msscript_mutants_clear", Cmd_Clear);
}
