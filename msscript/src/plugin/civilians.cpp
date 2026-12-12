// msscript: citizens on foot, on a roleplay map (arp_h9_civilians, a cvar of Apollo RP's ARP_H9Guards; this file only reads it). As many bodies
// of scripts/h9/civilian.script as it says walk the map's roam spots (configs\tsrp_roamspots_<map>.cfg, the Proletarian roambots' own), in the
// Proletarians' models (arp_h9_models_pro, the ones guards.cpp precached). Each walks to a spot not far off, stays there a while and goes on; two
// that meet while one stands stop, face each other and talk a while. A blow, a hostile monster (botfoes.cpp's mark) or a shot near one sends it
// running away, as the salesmen run (salesmen.cpp); once it has been quiet for CV_CALM seconds it walks on. One that is stuck where nobody sees
// it is put at another spot. They come where nobody sees them, and one that falls is made up later at another spot.
// arp_h9_npc_footing 1: no spot in water is used, a walk goes along the map's net of points (lurkers.h) where it has one, and a step
// into water or off a ledge is refused (guards.cpp's footing, for every citizen and soldier). arp_h9_npc_spread 1: a new one comes in
// the town with the fewest citizens (a town: the district names of the spots file before their last _<number>), in a district of it
// picked first so that a big one does not draw them all, and it walks the spots of its own town only.
// Hurting one makes the Proletarians' soldiers angry with the player (arp_h9_guard_hurt 3 <player>); killing one is told as arp_h9_civilian_killed
// <x> <y> <z> <killer>, which ARP_H9Wanted takes as a Proletarian bot's death: the town holder's bounty, and an innocent's strike for its own members
// (ARP_H9Ranks). They drop nothing (pickups.cpp asks MSGuards_IsSoldier, which knows this script).
// Body marks: noise1 ms_civ.
//
// The server's console: msscript_civilians lists them.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "mshost.h"
#undef vector
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include <string>
#include <vector>
#include "lurkers.h"

extern DLL_GLOBAL bool g_fInPrecache;
std::string MSGuards_Model(int Side); // guards.cpp: a precached model of the side's list
bool MSGuards_Wet(const Vector &At);	// guards.cpp: a body standing there (a standing player's origin) would wade too deep

#define CV_SCRIPT "h9/civilian"
#define CV_MARK "ms_civ"
#define CV_MOST 32
#define CV_TICK 0.25f		 // between two steps of each citizen
#define CV_ADD_EVERY 2.0f	 // between two new citizens
#define CV_MID 36.0f		 // a player model's origin over its feet
#define CV_SPOTS "addons/amxmodx/configs/tsrp_roamspots_%s.cfg"
#define CV_NEAR_SPOT 200.0f // a walk goes to a spot this far at least
#define CV_FAR_SPOT 900.0f	 // and at most
#define CV_ARRIVE 48.0f
#define CV_STAY_MIN 3.0f	 // seconds it stands at a spot
#define CV_STAY_MAX 10.0f
#define CV_TALK_REACH 150.0f // two this near talk
#define CV_TALK_MIN 6.0f
#define CV_TALK_MAX 14.0f
#define CV_TALK_AGAIN 40.0f // seconds before a citizen talks again
#define CV_STUCK 10.0f		 // seconds without getting nearer: another spot
#define CV_LOST 30.0f		 // seconds stuck: put at another spot while nobody sees
#define CV_FEAR_MONSTER 400.0f
#define CV_FEAR_SHOT 600.0f
#define CV_FLEE 320.0f
#define CV_CALM 6.0f
#define CV_TURN 25.0f
#define CV_COME_FAR 500.0f	 // a new one comes no nearer than this to any player
#define CV_TELL 3.0f		 // arp_h9_guard_hurt at most once in this long for an attacker
#define CV_PATH 48			 // the points of a way along the net

enum
{
	CV_WALKING = 0,
	CV_STAYING,
	CV_TALKING,
	CV_FLEEING,
};

struct civilian_t
{
	EHANDLE Body;
	int State;
	Vector Dest;
	float Until, Since, Best, Health, TalkedAt, StuckAt;
	int Partner; // the index in s_Civ of the one it talks to, -1: none
	int LastBy;	 // the last player who hurt it
	float ToldAt;
	bool Remove;
	int Town;			 // its town (s_Towns), -1: none
	short Path[CV_PATH]; // its way to Dest along the net (arp_h9_npc_footing), nPath points, AtPath the next
	int nPath, AtPath;
};

static std::vector<civilian_t> s_Civ;
static std::vector<Vector> s_Spots, s_Hostile, s_Shots;
// Each spot's town; the towns' names; each town's spots, and each district's (Town, the town it is in)
static std::vector<int> s_SpotTown;
static std::vector<std::string> s_Towns;
static std::vector<std::vector<int> > s_TownSpots;
struct district_t
{
	std::string Name;
	int Town;
	std::vector<int> Spots;
};
static std::vector<district_t> s_Districts;
static bool s_Ready;
static float s_NextTick, s_NextAdd;
static string_t s_Mark, s_Name; // its mark, and its name for Apollo RP's plaque (ARP_Core H9_PlaqueCitizen): made again on each map

static float CvarNum(const char *pszName, float Default)
{
	cvar_t *pCvar = CVAR_GET_POINTER(pszName);
	return pCvar ? pCvar->value : Default;
}

static bool Sees(const Vector &From, const Vector &To, edict_t *pIgnore)
{
	TraceResult tr;
	UTIL_TraceLine(From, To, ignore_monsters, pIgnore, &tr);
	return tr.flFraction >= 1.0f;
}

static edict_t *LivePlayer(int idx)
{
	edict_t *pEdict = idx >= 1 && idx <= gpGlobals->maxClients ? INDEXENT(idx) : NULL;
	if (!pEdict || pEdict->free || !FBitSet(pEdict->v.flags, FL_CLIENT) || pEdict->v.health <= 0 || pEdict->v.deadflag != DEAD_NO || MSHost_OutOfPlay(&pEdict->v))
		return NULL;
	return pEdict;
}

// A person sees the place, or stands near it
static bool Seen(const Vector &At)
{
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		if (edict_t *pPlayer = LivePlayer(i))
			if (!FBitSet(pPlayer->v.flags, FL_FAKECLIENT) && (pPlayer->v.origin - At).Length() < 300.0f)
				return true;
	return MSLurk_InSight(At - Vector(0, 0, CV_MID), false);
}

static bool Free(const Vector &At)
{
	TraceResult tr;
	UTIL_TraceHull(At, At + Vector(0, 0, 1), dont_ignore_monsters, human_hull, NULL, &tr);
	return !tr.fStartSolid && !tr.fAllSolid;
}

static CMSMonster *BodyOf(civilian_t &C)
{
	CBaseEntity *pEnt = C.Body;
	if (!pEnt || !pEnt->IsMSMonster() || !pEnt->IsAlive() || pEnt->pev->deadflag != DEAD_NO || FBitSet(pEnt->pev->flags, FL_KILLME))
		return NULL;
	return (CMSMonster *)pEnt;
}

static void Walk(CMSMonster *pBody, const Vector &To, bool Run)
{
	pBody->m_MoveAnim = Run ? "run2" : "walk2";
	pBody->m_MoveDest.Origin = To;
	pBody->m_MoveDest.Proximity = 16.0f;
	pBody->m_MoveDest.MoveTarget = (CBaseEntity *)NULL;
	pBody->m_Wandering = false;
	pBody->SetConditions(MONSTER_HASMOVEDEST);
	pBody->m_Activity = ACT_WALK;
}

static bool Walking(CMSMonster *pBody) { return pBody->HasConditions(MONSTER_HASMOVEDEST) != 0; }

static void Halt(CMSMonster *pBody)
{
	if (Walking(pBody))
		pBody->StopWalking();
}

static void TurnTo(CMSMonster *pBody, float Yaw)
{
	float Diff = UTIL_AngleDiff(Yaw, pBody->pev->angles.y);
	Diff = Diff > CV_TURN ? CV_TURN : Diff < -CV_TURN ? -CV_TURN : Diff;
	pBody->pev->angles.y = UTIL_AngleMod(pBody->pev->angles.y + Diff);
	pBody->pev->ideal_yaw = Yaw;
}

// The map's roam spots: "roamspot <name> <x> <y> <z>", where a standing player's origin would be
static bool Footing() { return CvarNum("arp_h9_npc_footing", 0) != 0; }
static bool Spread() { return CvarNum("arp_h9_npc_spread", 0) != 0; }

// A spot a body may be put at or walk to: with arp_h9_npc_footing none in water
static bool Usable(int Spot) { return !Footing() || !MSGuards_Wet(s_Spots[Spot]); }

// A district's town: its name before the last _<number> ("al_3": al), else the whole name
static std::string TownOfDistrict(const std::string &Name)
{
	size_t Cut = Name.rfind('_');
	if (Cut == std::string::npos || Cut == 0 || Cut + 1 >= Name.size())
		return Name;
	for (size_t i = Cut + 1; i < Name.size(); i++)
		if (Name[i] < '0' || Name[i] > '9')
			return Name;
	return Name.substr(0, Cut);
}

static int DistrictOf(const std::string &Name)
{
	for (size_t d = 0; d < s_Districts.size(); d++)
		if (s_Districts[d].Name == Name)
			return (int)d;
	district_t D;
	D.Name = Name;
	std::string Town = TownOfDistrict(Name);
	D.Town = -1;
	for (size_t t = 0; t < s_Towns.size() && D.Town < 0; t++)
		if (s_Towns[t] == Town)
			D.Town = (int)t;
	if (D.Town < 0)
	{
		D.Town = (int)s_Towns.size();
		s_Towns.push_back(Town);
		s_TownSpots.push_back(std::vector<int>());
	}
	s_Districts.push_back(D);
	return (int)s_Districts.size() - 1;
}

static void LoadSpots()
{
	s_Spots.clear();
	s_SpotTown.clear();
	s_Towns.clear();
	s_TownSpots.clear();
	s_Districts.clear();
	int Size = 0;
	byte *pFile = LOAD_FILE_FOR_ME(UTIL_VarArgs(CV_SPOTS, STRING(gpGlobals->mapname)), &Size);
	if (!pFile)
		return;
	std::string Text((const char *)pFile, Size);
	FREE_FILE(pFile);
	size_t At = 0;
	while (At < Text.size())
	{
		size_t End = Text.find('\n', At);
		if (End == std::string::npos)
			End = Text.size();
		std::string Line = Text.substr(At, End - At);
		At = End + 1;
		if (Line.compare(0, 9, "roamspot ") != 0)
			continue;
		char Name[64];
		float x, y, z;
		if (sscanf(Line.c_str() + 9, "%63s %f %f %f", Name, &x, &y, &z) == 4)
		{
			int d = DistrictOf(Name), Spot = (int)s_Spots.size();
			s_Spots.push_back(Vector(x, y, z));
			s_SpotTown.push_back(s_Districts[d].Town);
			s_Districts[d].Spots.push_back(Spot);
			s_TownSpots[s_Districts[d].Town].push_back(Spot);
		}
	}
}

// The town with the fewest citizens, ties broken at random; -1: the spots have no towns
static int EmptiestTown()
{
	if (s_Towns.empty())
		return -1;
	std::vector<int> Count(s_Towns.size(), 0);
	for (size_t i = 0; i < s_Civ.size(); i++)
		if (!s_Civ[i].Remove && s_Civ[i].Town >= 0 && s_Civ[i].Town < (int)Count.size())
			Count[s_Civ[i].Town]++;
	int n = (int)s_Towns.size(), Start = RANDOM_LONG(0, n - 1), Best = -1;
	for (int k = 0; k < n; k++)
	{
		int t = (Start + k) % n;
		if (!s_TownSpots[t].empty() && (Best < 0 || Count[t] < Count[Best]))
			Best = t;
	}
	return Best;
}

// A spot of the town, in a district of it picked first; -1: none
static int SpotOfTown(int Town)
{
	std::vector<int> In;
	for (size_t d = 0; d < s_Districts.size(); d++)
		if (s_Districts[d].Town == Town && !s_Districts[d].Spots.empty())
			In.push_back((int)d);
	if (In.empty())
		return -1;
	const std::vector<int> &Spots = s_Districts[In[RANDOM_LONG(0, (int)In.size() - 1)]].Spots;
	return Spots[RANDOM_LONG(0, (int)Spots.size() - 1)];
}

// The spots a walk may go to: with arp_h9_npc_spread those of its town, else all (NULL)
static const std::vector<int> *WalkSpots(int Town)
{
	return Spread() && Town >= 0 && Town < (int)s_TownSpots.size() && !s_TownSpots[Town].empty() ? &s_TownSpots[Town] : NULL;
}

// A spot to walk to from here: CV_NEAR_SPOT to CV_FAR_SPOT off, else any other
static bool NextSpot(const Vector &From, Vector &To, int Town)
{
	if (s_Spots.empty())
		return false;
	const std::vector<int> *pIn = WalkSpots(Town);
	int n = pIn ? (int)pIn->size() : (int)s_Spots.size();
	for (int Try = 0; Try < 12; Try++)
	{
		int i = RANDOM_LONG(0, n - 1);
		i = pIn ? (*pIn)[i] : i;
		const Vector &S = s_Spots[i];
		float Far = (S - From).Length();
		if (Far >= CV_NEAR_SPOT && Far <= CV_FAR_SPOT && Usable(i))
		{
			To = S;
			return true;
		}
	}
	int i = RANDOM_LONG(0, n - 1);
	i = pIn ? (*pIn)[i] : i;
	To = s_Spots[i];
	return (To - From).Length() > CV_ARRIVE && Usable(i);
}

// A spot nobody sees and no player is near, where one fits; false: none now
// With arp_h9_npc_spread, in the town with the fewest citizens (Town: the one it is in)
static bool HiddenSpot(Vector &At, int &Town)
{
	int Want = Spread() ? EmptiestTown() : -1;
	for (int Try = 0; Try < 16 && !s_Spots.empty(); Try++)
	{
		int Spot = Want >= 0 ? SpotOfTown(Want) : RANDOM_LONG(0, (int)s_Spots.size() - 1);
		if (Spot < 0)
			break;
		const Vector &S = s_Spots[Spot];
		bool Near = false;
		for (int i = 1; i <= gpGlobals->maxClients && !Near; i++)
			if (edict_t *pPlayer = LivePlayer(i))
				Near = (pPlayer->v.origin - S).Length() < CV_COME_FAR;
		if (Near || !Usable(Spot) || !Free(S) || Seen(S))
			continue;
		At = S;
		Town = s_SpotTown[Spot];
		return true;
	}
	return false;
}

// guards.cpp's patrols: a spot inside the box, Near to Far from From where one is, else any in it; false: none
bool MSCivilians_SpotIn(const Vector &Min, const Vector &Max, const Vector &From, float Near, float Far, Vector &To)
{
	std::vector<int> In;
	for (size_t i = 0; i < s_Spots.size(); i++)
	{
		const Vector &S = s_Spots[i];
		if (S.x >= Min.x && S.y >= Min.y && S.z >= Min.z && S.x <= Max.x && S.y <= Max.y && S.z <= Max.z && Usable((int)i))
			In.push_back((int)i);
	}
	if (In.empty())
		return false;
	for (int Try = 0; Try < 16; Try++)
	{
		const Vector &S = s_Spots[In[RANDOM_LONG(0, (int)In.size() - 1)]];
		float Off = (S - From).Length();
		if (Off >= Near && Off <= Far)
		{
			To = S;
			return true;
		}
	}
	To = s_Spots[In[RANDOM_LONG(0, (int)In.size() - 1)]];
	return true;
}

// Its walk to Dest: along the net's way with arp_h9_npc_footing where the map has a net, else straight
static void WalkOn(civilian_t &C, CMSMonster *pBody)
{
	C.nPath = C.AtPath = 0;
	if (Footing() && MSLurk_Points())
	{
		float Way = 1e9f;
		C.nPath = MSLurk_Path(pBody->pev->origin, C.Dest, C.Path, CV_PATH, Way);
	}
	Walk(pBody, MSLurk_WayPoint(pBody->pev->origin, C.Dest, C.Path, C.nPath, C.AtPath), false);
}

static void SetOff(civilian_t &C, CMSMonster *pBody)
{
	Vector To;
	C.State = CV_WALKING;
	C.Partner = -1;
	C.Since = gpGlobals->time;
	C.Best = 1e9f;
	C.nPath = C.AtPath = 0;
	if (NextSpot(pBody->pev->origin, To, C.Town))
	{
		C.Dest = To;
		WalkOn(C, pBody);
	}
	else
	{
		C.State = CV_STAYING;
		C.Until = gpGlobals->time + RANDOM_FLOAT(CV_STAY_MIN, CV_STAY_MAX);
	}
}

void MSBeam_Arrive(CBaseEntity *pEnt); // charwindow.cpp: the transporter's light as an NPC arrives
static bool Spawn(civilian_t &C, const Vector &At)
{
	CMSMonster *pBody = MSHost_SpawnMonster(CV_SCRIPT, At - Vector(0, 0, CV_MID), Vector(0, RANDOM_FLOAT(0, 360), 0));
	if (!pBody)
		return false;
	std::string Model = MSGuards_Model(3);
	SET_MODEL(pBody->edict(), STRING(ALLOC_STRING(Model.c_str())));
	UTIL_SetSize(pBody->pev, Vector(-16, -16, -CV_MID), Vector(16, 16, CV_MID));
	UTIL_SetOrigin(pBody->pev, At);
	pBody->m_IdleAnim = "standard_idle";
	pBody->m_MoveAnim = "walk2";
	pBody->pev->noise1 = s_Mark;
	pBody->pev->netname = s_Name;
	pBody->pev->team = 3;
	pBody->pev->max_health = max((float)pBody->MaxHP(), pBody->pev->health);
	pBody->pev->blending[0] = 128;
	C.Body = pBody;
	C.Health = pBody->pev->health;
	C.TalkedAt = gpGlobals->time - CV_TALK_AGAIN * RANDOM_FLOAT(0, 1);
	C.LastBy = 0;
	C.ToldAt = 0;
	C.Remove = false;
	SetOff(C, pBody);
	MSBeam_Arrive(pBody);
	return true;
}

// What they fear, once for them all: the hostile monsters and the players who shoot
static void LookForFear()
{
	s_Hostile.clear();
	s_Shots.clear();
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		if (edict_t *pPlayer = LivePlayer(i))
			if (FBitSet(pPlayer->v.button, IN_ATTACK))
				s_Shots.push_back(pPlayer->v.origin);
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (!pEdict || pEdict->free || !pEdict->v.noise3 || pEdict->v.health <= 0 || pEdict->v.deadflag != DEAD_NO)
			continue;
		if (!strcmp(STRING(pEdict->v.noise3), "ms_hostile"))
			s_Hostile.push_back(pEdict->v.origin);
	}
}

static bool Afraid(civilian_t &C, CMSMonster *pBody, Vector &From)
{
	Vector Eyes = pBody->pev->origin + Vector(0, 0, 28);
	bool Hurt = pBody->pev->health < C.Health - 0.5f;
	C.Health = pBody->pev->health;
	if (Hurt)
	{
		edict_t *pBy = pBody->pev->dmg_inflictor;
		From = pBy && !pBy->free ? pBy->v.origin : pBody->pev->origin + Vector(RANDOM_FLOAT(-1, 1), RANDOM_FLOAT(-1, 1), 0);
		// who it was: Apollo RP hears of the blow
		CBaseEntity *pStruck = pBody->RetrieveEntity(ENT_LASTSTRUCK);
		edict_t *pWho = pStruck ? pStruck->edict() : NULL;
		if (pWho && !FBitSet(pWho->v.flags, FL_CLIENT) && pWho->v.owner)
			pWho = pWho->v.owner;
		int idx = pWho ? ENTINDEX(pWho) : 0;
		if (idx >= 1 && idx <= gpGlobals->maxClients && FBitSet(pWho->v.flags, FL_CLIENT))
		{
			C.LastBy = idx;
			if (gpGlobals->time - C.ToldAt >= CV_TELL)
			{
				C.ToldAt = gpGlobals->time;
				SERVER_COMMAND(UTIL_VarArgs("arp_h9_guard_hurt 3 %d\n", idx));
			}
		}
		return true;
	}
	for (size_t i = 0; i < s_Hostile.size(); i++)
		if ((s_Hostile[i] - pBody->pev->origin).Length() < CV_FEAR_MONSTER && Sees(Eyes, s_Hostile[i], pBody->edict()))
		{
			From = s_Hostile[i];
			return true;
		}
	for (size_t i = 0; i < s_Shots.size(); i++)
		if ((s_Shots[i] - pBody->pev->origin).Length() < CV_FEAR_SHOT && Sees(Eyes, s_Shots[i], pBody->edict()))
		{
			From = s_Shots[i];
			return true;
		}
	return false;
}

// Away from what it fears, the open way most like it; false: no room to run
static bool FleeFrom(CMSMonster *pBody, const Vector &From, Vector &To)
{
	Vector Away = pBody->pev->origin - From;
	Away.z = 0;
	float Base = Away.Length() > 1 ? UTIL_VecToYaw(Away) : RANDOM_FLOAT(0, 360), Best = 0;
	static const float Turns[] = {0, 40, -40, 80, -80, 120, -120};
	for (int t = 0; t < 7; t++)
	{
		float Yaw = Base + Turns[t];
		Vector Dir(cos(Yaw * M_PI / 180), sin(Yaw * M_PI / 180), 0);
		TraceResult tr, Floor;
		UTIL_TraceHull(pBody->pev->origin, pBody->pev->origin + Dir * CV_FLEE, dont_ignore_monsters, human_hull, pBody->edict(), &tr);
		if (tr.fStartSolid)
			continue;
		float Far = CV_FLEE * tr.flFraction * 0.9f;
		Vector End = pBody->pev->origin + Dir * Far;
		UTIL_TraceLine(End, End - Vector(0, 0, CV_MID + 24), ignore_monsters, pBody->edict(), &Floor);
		if (Floor.flFraction >= 1.0f || Far <= Best)
			continue;
		Best = Far;
		To = End;
		if (Far >= CV_FLEE * 0.8f)
			break;
	}
	return Best >= 48.0f;
}

// Another citizen near and in sight, standing or walking, free to talk: its index, -1: none
static int TalkTo(int Me, CMSMonster *pBody)
{
	for (size_t i = 0; i < s_Civ.size(); i++)
	{
		civilian_t &O = s_Civ[i];
		if ((int)i == Me || O.Remove || O.State == CV_FLEEING || O.State == CV_TALKING || gpGlobals->time - O.TalkedAt < CV_TALK_AGAIN)
			continue;
		CMSMonster *pOther = BodyOf(O);
		if (!pOther || (pOther->pev->origin - pBody->pev->origin).Length() > CV_TALK_REACH)
			continue;
		if (Sees(pBody->pev->origin + Vector(0, 0, 28), pOther->pev->origin + Vector(0, 0, 28), pBody->edict()))
			return (int)i;
	}
	return -1;
}

// Its death is a player's only when his was the killing blow (the last that struck it, or what he threw): a citizen he grazed
// once and something else killed later is not his
static void Died(civilian_t &C)
{
	C.Remove = true;
	CBaseEntity *pEnt = C.Body;
	int Killer = 0;
	if (pEnt && pEnt->IsMSMonster())
	{
		CBaseEntity *pStruck = ((CMSMonster *)pEnt)->RetrieveEntity(ENT_LASTSTRUCK);
		edict_t *pWho = pStruck ? pStruck->edict() : NULL;
		if (pWho && !FBitSet(pWho->v.flags, FL_CLIENT) && pWho->v.owner)
			pWho = pWho->v.owner;
		int idx = pWho ? ENTINDEX(pWho) : 0;
		if (idx >= 1 && idx <= gpGlobals->maxClients && FBitSet(pWho->v.flags, FL_CLIENT))
			Killer = idx;
	}
	if (pEnt && Killer && LivePlayer(Killer))
	{
		Vector At = pEnt->pev->origin;
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_civilian_killed %.0f %.0f %.0f %d\n", At.x, At.y, At.z, Killer));
	}
	if (pEnt)
		pEnt->pev->noise1 = 0; // its body on the floor is nobody's citizen
}

static void Step(int Me)
{
	civilian_t &C = s_Civ[Me];
	float Time = gpGlobals->time;
	CMSMonster *pBody = BodyOf(C);
	if (!pBody)
	{
		Died(C);
		return;
	}
	Vector Threat;
	if (Afraid(C, pBody, Threat))
	{
		if (C.Partner >= 0 && C.Partner < (int)s_Civ.size() && s_Civ[C.Partner].Partner == Me)
		{
			s_Civ[C.Partner].Partner = -1;
			s_Civ[C.Partner].Until = Time; // the other one ends the talk too
		}
		C.Partner = -1;
		Vector To;
		if (C.State != CV_FLEEING || !Walking(pBody))
		{
			if (FleeFrom(pBody, Threat, To))
				Walk(pBody, To, true);
			else
				Halt(pBody);
		}
		C.State = CV_FLEEING;
		C.Until = Time + CV_CALM;
		return;
	}
	switch (C.State)
	{
	case CV_FLEEING:
		if (Time >= C.Until)
			SetOff(C, pBody);
		break;
	case CV_WALKING:
	{
		float Far = (pBody->pev->origin - C.Dest).Length();
		bool OnWay = C.AtPath < C.nPath; // points of its way still ahead
		if (Far < CV_ARRIVE || (!Walking(pBody) && !OnWay))
		{
			Halt(pBody);
			C.State = CV_STAYING;
			C.Until = Time + RANDOM_FLOAT(CV_STAY_MIN, CV_STAY_MAX);
			break;
		}
		if (OnWay)
		{
			Vector Next = MSLurk_WayPoint(pBody->pev->origin, C.Dest, C.Path, C.nPath, C.AtPath);
			if (C.AtPath >= C.nPath && C.nPath >= CV_PATH) // a long way: the next stretch of it
			{
				WalkOn(C, pBody);
				Next = pBody->m_MoveDest.Origin;
			}
			if (!Walking(pBody) || (pBody->m_MoveDest.Origin - Next).Length() > 1.0f)
				Walk(pBody, Next, false);
		}
		if (Far < C.Best - 16.0f)
		{
			C.Best = Far;
			C.Since = Time;
			C.StuckAt = 0;
		}
		else if (Time - C.Since > CV_STUCK)
		{
			// stuck: another spot; stuck long, put at another spot where nobody sees
			if (!C.StuckAt)
				C.StuckAt = Time;
			Vector At;
			if (Time - C.StuckAt > CV_LOST && !Seen(pBody->pev->origin) && HiddenSpot(At, C.Town))
			{
				UTIL_SetOrigin(pBody->pev, At);
				C.StuckAt = 0;
			}
			SetOff(C, pBody);
		}
		break;
	}
	case CV_STAYING:
	{
		int Other = Time - C.TalkedAt >= CV_TALK_AGAIN ? TalkTo(Me, pBody) : -1;
		if (Other >= 0)
		{
			civilian_t &O = s_Civ[Other];
			CMSMonster *pOther = BodyOf(O);
			float Long = RANDOM_FLOAT(CV_TALK_MIN, CV_TALK_MAX);
			C.State = O.State = CV_TALKING;
			C.Partner = Other;
			O.Partner = Me;
			C.Until = O.Until = Time + Long;
			C.TalkedAt = O.TalkedAt = Time + Long;
			Halt(pBody);
			if (pOther)
				Halt(pOther);
			break;
		}
		if (Time >= C.Until)
			SetOff(C, pBody);
		break;
	}
	case CV_TALKING:
	{
		CMSMonster *pOther = C.Partner >= 0 && C.Partner < (int)s_Civ.size() ? BodyOf(s_Civ[C.Partner]) : NULL;
		if (!pOther || Time >= C.Until)
		{
			SetOff(C, pBody);
			break;
		}
		TurnTo(pBody, UTIL_VecToYaw(pOther->pev->origin - pBody->pev->origin));
		break;
	}
	}
}

static void RemoveAll()
{
	for (size_t i = 0; i < s_Civ.size(); i++)
		if (CBaseEntity *pBody = s_Civ[i].Body)
		{
			pBody->pev->noise1 = 0;
			UTIL_Remove(pBody);
		}
	s_Civ.clear();
}

void MSCivilians_MapStart()
{
	s_Civ.clear();
	s_Ready = false;
	s_NextTick = s_NextAdd = 0;
	s_Mark = ALLOC_STRING(CV_MARK);
	s_Name = ALLOC_STRING("Citizen");
	s_Spots.clear();
	if (!MSHost_RoleplayMapName(STRING(gpGlobals->mapname)))
		return;
	LoadSpots(); // guards.cpp's patrols walk them too
	if (CvarNum("arp_h9_civilians", 1) == 0 || s_Spots.empty())
		return;
	g_fInPrecache = true;
	MSHost_SpawnMonster(CV_SCRIPT, g_vecZero, g_vecZero);
	g_fInPrecache = false;
	s_Ready = true;
}

void MSCivilians_MapEnd()
{
	s_Civ.clear();
	s_Ready = false;
}

void MSCivilians_Think()
{
	float Time = gpGlobals->time;
	if (!s_Ready || !MSHost_MapStarted() || Time < s_NextTick)
		return;
	s_NextTick = Time + CV_TICK;
	int Want = (int)CvarNum("arp_h9_civilians", 0);
	Want = Want < 0 ? 0 : Want > CV_MOST ? CV_MOST : Want;
	if (!Want)
	{
		if (!s_Civ.empty())
			RemoveAll();
		return;
	}
	LookForFear();
	for (size_t i = 0; i < s_Civ.size(); i++)
		if (!s_Civ[i].Remove)
			Step((int)i);
	// the fallen go; a talk with one of them ends (the indexes move)
	for (size_t i = 0; i < s_Civ.size(); i++)
		if (s_Civ[i].Remove)
		{
			for (size_t k = 0; k < s_Civ.size(); k++)
			{
				if (s_Civ[k].Partner == (int)i)
					s_Civ[k].Partner = -1;
				else if (s_Civ[k].Partner > (int)i)
					s_Civ[k].Partner--;
			}
			s_Civ.erase(s_Civ.begin() + i);
			i--;
		}
	// too many (the cvar went down): those nobody sees go
	for (size_t i = 0; (int)s_Civ.size() > Want && i < s_Civ.size(); i++)
	{
		CMSMonster *pBody = BodyOf(s_Civ[i]);
		if (pBody && Seen(pBody->pev->origin))
			continue;
		s_Civ[i].Remove = true;
		if (pBody)
		{
			pBody->pev->noise1 = 0;
			UTIL_Remove(pBody);
		}
	}
	if ((int)s_Civ.size() < Want && Time >= s_NextAdd)
	{
		s_NextAdd = Time + CV_ADD_EVERY;
		Vector At;
		civilian_t C;
		C.Partner = -1;
		C.State = CV_STAYING;
		C.Until = C.Since = C.Best = C.Health = C.TalkedAt = C.StuckAt = C.ToldAt = 0;
		C.LastBy = 0;
		C.Remove = false;
		C.Town = -1;
		C.nPath = C.AtPath = 0;
		if (HiddenSpot(At, C.Town) && Spawn(C, At))
			s_Civ.push_back(C);
	}
}

// pickups.cpp: a citizen drops nothing
bool MSCivilians_Is(CMSMonster *pMonster)
{
	if (!pMonster)
		return false;
	if (pMonster->pev->noise1 && !strcmp(STRING(pMonster->pev->noise1), CV_MARK))
		return true;
	std::string Name = pMonster->m_ScriptName.c_str();
	for (size_t i = 0; i < Name.size(); i++)
		if (Name[i] == '\\')
			Name[i] = '/';
	return !stricmp(Name.c_str(), CV_SCRIPT);
}

static void Cmd_List()
{
	static const char *s_State[] = {"walking", "staying", "talking", "fleeing"};
	SERVER_PRINT(UTIL_VarArgs("msscript: %d citizens (arp_h9_civilians %g), %d roam spots%s\n", (int)s_Civ.size(), CvarNum("arp_h9_civilians", 0),
							  (int)s_Spots.size(), s_Ready ? "" : " (none on this map)"));
	for (size_t t = 0; t < s_Towns.size(); t++)
	{
		int n = 0;
		for (size_t i = 0; i < s_Civ.size(); i++)
			n += !s_Civ[i].Remove && s_Civ[i].Town == (int)t;
		SERVER_PRINT(UTIL_VarArgs("  town %s: %d spots, %d citizens\n", s_Towns[t].c_str(), (int)s_TownSpots[t].size(), n));
	}
	for (size_t i = 0; i < s_Civ.size(); i++)
	{
		CMSMonster *pBody = BodyOf(s_Civ[i]);
		if (!pBody)
			continue;
		Vector O = pBody->pev->origin;
		SERVER_PRINT(UTIL_VarArgs("  #%d %s at %.0f %.0f %.0f, hp %.0f%s\n", pBody->entindex(), s_State[s_Civ[i].State & 3], O.x, O.y, O.z,
								  pBody->pev->health, s_Civ[i].Partner >= 0 ? ", with another" : ""));
	}
}

void MSCivilians_Register()
{
	REG_SVR_COMMAND("msscript_civilians", Cmd_List);
}
