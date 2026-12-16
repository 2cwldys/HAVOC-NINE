// msscript: Apollo RP's salesmen, alive (arp_h9_salesmen, a cvar of ARP_NPCs; this file only reads it). Each NPC of Apollo RP (classname arp_npc) that wears a player
// model and is no bank, ATM, recruiter or terminal gets a body of msscript's (scripts/h9/salesman.script) where he stands. The NPC itself stays: it keeps the shop, the
// menu, the plaque and the voice, hidden and passable, and goes wherever the body goes, so that whatever of Apollo RP's asks where he is finds the body. The link, which
// ARP_Core reads (H9_SalesmanShop): the body's noise1 is ms_arp; the NPC's iuser2 is the body's entity, -1 while he is dead (the shop is closed and he says nothing), 0
// when he is no living salesman.
//
// He keeps to his shop. He stands at his place facing the way Apollo RP set him, and now and then takes a few steps about it and comes back. A player who comes near
// (SM_NEAR) is looked at until he goes (SM_GONE). A blow, a hostile monster (the mark of botfoes.cpp) or a shot near him sends him running away from it; once it has
// been quiet for SM_CALM seconds he walks back. Too far from his place (SM_FAR) or stuck on the way, he is put back there while nobody sees him go or come, or at once
// when that has not been so for SM_FORCE seconds. When ARP_NPCs moves its NPC (arp_h9_npcmove) his place moves with it.
// Killed, he is back after arp_h9_salesmen_respawn seconds, a third more or less (450: five to ten minutes), one time in two in another model of arp_h9_salesmen_models when his own is of that
// list. Apollo RP hears who killed him (arp_h9_salesman_killed: ARP_H9Wanted, five stars in a town). arp_h9_salesmen 0 gives Apollo RP its NPCs back as they were.
// With Apollo RP's guards there (arp_h9_guards 1), it hears who hurt him too, once in SM_TELL seconds: arp_h9_salesman_hurt <npc> <player> (ARP_H9Guards: a neutral
// post's guards near him take the player for their foe, a trader's personal guard).
//
// The server's console: msscript_salesmen lists them.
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

extern void (*g_pfnMSSalesmanDied)(CMSMonster *pMonster, entvars_t *pevAttacker); // msmonsterserver.cpp
extern DLL_GLOBAL bool g_fInPrecache;

#define SM_SCRIPT "h9/salesman"
#define SM_MARK "ms_arp"
#define SM_TELL 1.0f // arp_h9_salesman_hurt: once in this long for a salesman
#define SM_LOOK_EVERY 2.0f	 // seconds between looks for Apollo RP's NPCs
#define SM_TICK 0.1f		 // between two steps of each salesman
#define SM_FEAR_EVERY 0.3f	 // between two looks for what he fears
#define SM_MID 36.0f		 // a player model's origin over its feet, as Apollo RP's NPCs stand
#define SM_NEAR 160.0f		 // a player this near is looked at
#define SM_GONE 220.0f		 // until he is this far
#define SM_TURN 25.0f		 // degrees he turns in a step
#define SM_FEAR_MONSTER 400.0f
#define SM_FEAR_SHOT 600.0f
#define SM_CALM 6.0f		 // seconds without anything to fear before he goes back
#define SM_FLEE 320.0f		 // how far he runs at a time
#define SM_STROLL 128.0f	 // how far from his place a stroll goes
#define SM_STROLL_MIN 20.0f // seconds at his place before a stroll
#define SM_STROLL_MAX 45.0f
#define SM_STAY_MIN 3.0f	 // seconds he stays where a stroll took him
#define SM_STAY_MAX 7.0f
#define SM_HOME 20.0f		 // within this he is at his place
#define SM_FAR 640.0f		 // further than this he is put back
#define SM_STUCK 8.0f		 // seconds without getting nearer on his way back
#define SM_FORCE 30.0f		 // seconds he waits to be put back unseen
#define SM_UNSEEN 1500.0f	 // a player further than this does not see him
#define SM_NEWLOOK 50		 // percent of returns in another model

enum
{
	SM_AT_HOME = 0,
	SM_STROLLING,
	SM_STAYING,
	SM_GOING_HOME,
	SM_FACING,
	SM_FLEEING,
	SM_DEAD
};
static const char *s_StateName[] = {"at his place", "strolling", "staying", "going back", "looking at a player", "running away", "dead"};

struct salesman_t
{
	int Npc;		  // Apollo RP's NPC, its entity
	int Serial;		  // and its edict's serial number
	EHANDLE Body;	  // the body of msscript's
	Vector Home;	  // where Apollo RP has him: the NPC's origin, SM_MID over the floor
	float Yaw;		  // the way he faces there
	Vector Put;		  // where the NPC was put last
	std::string Model; // the model Apollo RP gave him
	std::string Wears; // the one he wears now
	int State;
	float Until;	  // the end of a stay, the next stroll, the end of the fear, the return from death
	float Since;	  // when he last got nearer to his place on the way back, or set out on a stroll
	float Best;		  // the nearest he has been to it on the way
	float Away;		  // since when he waits to be put back unseen; 0: he does not
	float Health;	  // at the last step
	int Face;		  // the player he looks at
	float Told;		  // when Apollo RP last heard who hurt him
};
static std::vector<salesman_t> s_Men;
static std::vector<std::string> s_Looks; // the models of arp_h9_salesmen_models that this map has precached
static std::vector<Vector> s_Hostile, s_Shots;
static float s_NextLook, s_NextTick, s_NextFear;
static bool s_Was;
static string_t s_Mark;

static float CvarNum(const char *pszName, float Default)
{
	cvar_t *pCvar = CVAR_GET_POINTER(pszName);
	return pCvar ? pCvar->value : Default;
}

static const char *CvarText(const char *pszName)
{
	cvar_t *pCvar = CVAR_GET_POINTER(pszName);
	return pCvar && pCvar->string ? pCvar->string : "";
}

static bool On()
{
	return MSHost_MapStarted() && CvarNum("arp_h9_salesmen", 0) != 0;
}

static bool Has(const char *pszText, const char *pszWord)
{
	std::string Text = pszText ? pszText : "", Word = pszWord;
	for (size_t i = 0; i < Text.size(); i++)
		Text[i] = (char)tolower((unsigned char)Text[i]);
	for (size_t i = 0; i < Word.size(); i++)
		Word[i] = (char)tolower((unsigned char)Word[i]);
	return Text.find(Word) != std::string::npos;
}

// arp_h9_salesmen_models, its names one by one
static std::vector<std::string> ListedModels()
{
	std::vector<std::string> List;
	std::string Now;
	for (const char *p = CvarText("arp_h9_salesmen_models");; p++)
	{
		if (!*p || *p == ';' || *p == ',' || *p == ' ')
		{
			if (!Now.empty())
				List.push_back(Now);
			Now.clear();
			if (!*p)
				break;
		}
		else
			Now += *p;
	}
	return List;
}

static bool Listed(const std::string &Model)
{
	std::vector<std::string> List = ListedModels();
	for (size_t i = 0; i < List.size(); i++)
		if (!stricmp(List[i].c_str(), Model.c_str()))
			return true;
	return false;
}

static void AddLook(const std::string &Model)
{
	for (size_t i = 0; i < s_Looks.size(); i++)
		if (!stricmp(s_Looks[i].c_str(), Model.c_str()))
			return;
	s_Looks.push_back(Model);
}

static edict_t *NpcOf(const salesman_t &S)
{
	edict_t *pEdict = INDEXENT(S.Npc);
	if (!pEdict || pEdict->free || pEdict->serialnumber != S.Serial || !pEdict->v.classname || strcmp(STRING(pEdict->v.classname), "arp_npc"))
		return NULL;
	return pEdict;
}

static CMSMonster *BodyOf(salesman_t &S)
{
	CBaseEntity *pEnt = S.Body;
	if (!pEnt || !pEnt->IsMSMonster() || !pEnt->IsAlive() || pEnt->pev->deadflag != DEAD_NO || FBitSet(pEnt->pev->flags, FL_KILLME))
		return NULL;
	return (CMSMonster *)pEnt;
}

// an NPC of Apollo RP's that becomes a living salesman: one who wears a player model, is solid (the invisible terminals are not) and sells
static bool Fit(edict_t *pEdict)
{
	const char *pszModel = pEdict->v.model ? STRING(pEdict->v.model) : "";
	const char *pszHandler = pEdict->v.noise ? STRING(pEdict->v.noise) : "";
	if (strnicmp(pszModel, "models/player/", 14) || Has(pszModel, "invisible") || pEdict->v.solid == SOLID_NOT || pEdict->v.iuser2)
		return false;
	return !Has(pszHandler, "bank") && !Has(pszHandler, "atm") && !Has(pszHandler, "recruit") && !Has(pszHandler, "terminal");
}

static bool Sees(const Vector &From, const Vector &To, edict_t *pIgnore)
{
	TraceResult tr;
	UTIL_TraceLine(From, To, ignore_monsters, pIgnore, &tr);
	return tr.flFraction >= 1.0f;
}

static edict_t *LivePlayer(int idx)
{
	edict_t *pEdict = INDEXENT(idx);
	if (!pEdict || pEdict->free || !FBitSet(pEdict->v.flags, FL_CLIENT) || pEdict->v.health <= 0 || pEdict->v.deadflag != DEAD_NO || MSHost_OutOfPlay(&pEdict->v))
		return NULL;
	return pEdict;
}

// a player sees this place, or stands near it
static bool Seen(const Vector &At)
{
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		if (edict_t *pPlayer = LivePlayer(i))
		{
			float Far = (pPlayer->v.origin - At).Length();
			if (Far < 300.0f || (Far < SM_UNSEEN && Sees(pPlayer->v.origin + pPlayer->v.view_ofs, At, pPlayer)))
				return true;
		}
	return false;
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

static bool Walking(CMSMonster *pBody)
{
	return pBody->HasConditions(MONSTER_HASMOVEDEST) != 0;
}

static void Halt(CMSMonster *pBody)
{
	if (Walking(pBody))
		pBody->StopWalking();
}

static void TurnTo(CMSMonster *pBody, float Yaw)
{
	float Diff = UTIL_AngleDiff(Yaw, pBody->pev->angles.y);
	if (Diff > SM_TURN)
		Diff = SM_TURN;
	else if (Diff < -SM_TURN)
		Diff = -SM_TURN;
	pBody->pev->angles.y = UTIL_AngleMod(pBody->pev->angles.y + Diff);
	pBody->pev->ideal_yaw = Yaw;
}

// The NPC goes where the body is; Put says where, so that a move of ARP_NPCs is told from ours
static void Follow(salesman_t &S, edict_t *pNpc, const Vector &At, float Yaw)
{
	SET_ORIGIN(pNpc, At);
	pNpc->v.angles = Vector(0, Yaw, 0);
	S.Put = At;
}

// The body wears the NPC's model, raised as a player model's origin asks (quests.cpp, StandOn)
static void Dress(salesman_t &S, CMSMonster *pBody, edict_t *pNpc)
{
	SET_MODEL(pBody->edict(), S.Wears.c_str());
	UTIL_SetSize(pBody->pev, Vector(-16, -16, -SM_MID), Vector(16, 16, SM_MID));
	if (stricmp(STRING(pNpc->v.model), S.Wears.c_str()))
		SET_MODEL(pNpc, S.Wears.c_str());
	UTIL_SetSize(&pNpc->v, Vector(-16, -16, -SM_MID), Vector(16, 16, SM_MID));
}

// Whether his place is free to put him at: no living player or monster stands in it. The world does not count: Apollo RP stood its NPC
// there, often against his counter or a wall, and the first body came there without a look (a hull trace that touched the counter kept a
// dead salesman away for good). Nor does a dead body, his own on the floor among them
static bool HomeFree(const salesman_t &S, edict_t *pIgnore)
{
	CBaseEntity *pList[32];
	int Count = UTIL_EntitiesInBox(pList, 32, S.Home + Vector(-16, -16, -SM_MID), S.Home + Vector(16, 16, SM_MID), FL_CLIENT | FL_MONSTER);
	for (int i = 0; i < Count; i++)
		if (pList[i] && pList[i]->edict() != pIgnore && pList[i]->IsAlive() && pList[i]->pev->solid != SOLID_NOT && !FBitSet(pList[i]->pev->effects, EF_NODRAW))
			return false;
	return true;
}

void MSBeam_Arrive(CBaseEntity *pEnt); // charwindow.cpp: the transporter's light as an NPC arrives
static bool Spawn(salesman_t &S, edict_t *pNpc)
{
	CMSMonster *pBody = MSHost_SpawnMonster(SM_SCRIPT, S.Home - Vector(0, 0, SM_MID), Vector(0, S.Yaw, 0));
	if (!pBody)
	{
		ALERT(at_console, "msscript: the salesmen have no script %s\n", SM_SCRIPT);
		return false;
	}
	Dress(S, pBody, pNpc);
	UTIL_SetOrigin(pBody->pev, S.Home);
	pBody->pev->angles = Vector(0, S.Yaw, 0);
	pBody->m_DisplayName = pNpc->v.noise1 ? STRING(pNpc->v.noise1) : "Salesman";
	pBody->m_IdleAnim = "standard_idle";
	pBody->m_MoveAnim = "walk2";
	pBody->pev->noise1 = s_Mark;
	S.Body = pBody;
	S.Health = pBody->pev->health;
	S.State = SM_AT_HOME;
	S.Until = gpGlobals->time + RANDOM_FLOAT(SM_STROLL_MIN, SM_STROLL_MAX);
	S.Away = 0;
	S.Face = 0;
	S.Told = 0;
	SetBits(pNpc->v.effects, EF_NODRAW);
	pNpc->v.solid = SOLID_NOT;
	pNpc->v.iuser2 = pBody->entindex();
	Follow(S, pNpc, S.Home, S.Yaw);
	MSBeam_Arrive(pBody);
	return true;
}

// Apollo RP has its NPC back as it made it
static void Release(salesman_t &S)
{
	if (CBaseEntity *pBody = S.Body)
	{
		pBody->pev->noise1 = 0;
		UTIL_Remove(pBody);
	}
	S.Body = NULL;
	if (edict_t *pNpc = NpcOf(S))
	{
		if (stricmp(STRING(pNpc->v.model), S.Model.c_str()))
			SET_MODEL(pNpc, S.Model.c_str());
		UTIL_SetSize(&pNpc->v, Vector(-16, -16, -SM_MID), Vector(16, 16, SM_MID));
		ClearBits(pNpc->v.effects, EF_NODRAW);
		pNpc->v.solid = SOLID_BBOX;
		pNpc->v.iuser2 = 0;
		pNpc->v.angles = Vector(0, S.Yaw, 0);
		SET_ORIGIN(pNpc, S.Home);
	}
}

static void Died(salesman_t &S, int Killer)
{
	if (CBaseEntity *pBody = S.Body)
		pBody->pev->noise1 = 0; // his body on the floor is not taken for him
	S.Body = NULL;
	S.State = SM_DEAD;
	S.Until = gpGlobals->time + max(CvarNum("arp_h9_salesmen_respawn", 450), 5.0f) * RANDOM_FLOAT(2.0f / 3.0f, 4.0f / 3.0f);
	if (edict_t *pNpc = NpcOf(S))
	{
		pNpc->v.iuser2 = -1;
		Follow(S, pNpc, S.Home, S.Yaw);
	}
	SERVER_COMMAND(UTIL_VarArgs("arp_h9_salesman_killed %d %d\n", S.Npc, Killer));
}

// msmonsterserver.cpp, as a monster dies: one of them, and whose blow it was (a grenade's or a rocket's thrower)
static void MonsterDied(CMSMonster *pMonster, entvars_t *pevAttacker)
{
	for (size_t i = 0; i < s_Men.size(); i++)
	{
		if ((CBaseEntity *)s_Men[i].Body != pMonster)
			continue;
		int Killer = 0;
		if (pevAttacker)
		{
			edict_t *pBy = ENT(pevAttacker);
			if (!FBitSet(pBy->v.flags, FL_CLIENT) && pBy->v.owner)
				pBy = pBy->v.owner;
			if (FBitSet(pBy->v.flags, FL_CLIENT))
				Killer = ENTINDEX(pBy);
		}
		Died(s_Men[i], Killer);
		return;
	}
}

static void PutBack(salesman_t &S, CMSMonster *pBody, bool Now)
{
	float Time = gpGlobals->time;
	if (!Now && (Seen(pBody->pev->origin) || Seen(S.Home)))
	{
		if (!S.Away)
			S.Away = Time;
		if (Time - S.Away < SM_FORCE)
			return;
	}
	if (!HomeFree(S, pBody->edict()))
		return;
	Halt(pBody);
	UTIL_SetOrigin(pBody->pev, S.Home);
	pBody->pev->angles = Vector(0, S.Yaw, 0);
	S.State = SM_AT_HOME;
	S.Until = Time + RANDOM_FLOAT(SM_STROLL_MIN, SM_STROLL_MAX);
	S.Away = 0;
}

static void GoHome(salesman_t &S, CMSMonster *pBody)
{
	S.State = SM_GOING_HOME;
	S.Since = gpGlobals->time;
	S.Best = (pBody->pev->origin - S.Home).Length();
	Walk(pBody, S.Home, false);
}

// somewhere about his place that he can walk to and that has a floor
static bool StrollTo(const salesman_t &S, CMSMonster *pBody, Vector &To)
{
	for (int Try = 0; Try < 8; Try++)
	{
		float Yaw = RANDOM_FLOAT(0, 360), Far = RANDOM_FLOAT(48, SM_STROLL);
		Vector Dir(cos(Yaw * M_PI / 180), sin(Yaw * M_PI / 180), 0);
		Vector End = S.Home + Dir * Far;
		TraceResult tr, Floor;
		UTIL_TraceHull(S.Home, End, dont_ignore_monsters, human_hull, pBody->edict(), &tr);
		if (tr.fStartSolid || tr.flFraction < 1.0f)
			continue;
		UTIL_TraceLine(End, End - Vector(0, 0, SM_MID + 24), ignore_monsters, pBody->edict(), &Floor);
		if (Floor.flFraction >= 1.0f)
			continue;
		To = End;
		return true;
	}
	return false;
}

// away from what he fears, the open way most like it; false: there is no room to run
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
		UTIL_TraceHull(pBody->pev->origin, pBody->pev->origin + Dir * SM_FLEE, dont_ignore_monsters, human_hull, pBody->edict(), &tr);
		if (tr.fStartSolid)
			continue;
		float Far = SM_FLEE * tr.flFraction * 0.9f;
		Vector End = pBody->pev->origin + Dir * Far;
		UTIL_TraceLine(End, End - Vector(0, 0, SM_MID + 24), ignore_monsters, pBody->edict(), &Floor);
		if (Floor.flFraction >= 1.0f || Far <= Best)
			continue;
		Best = Far;
		To = End;
		if (Far >= SM_FLEE * 0.8f)
			break;
	}
	return Best >= 48.0f;
}

// what he fears, once for them all: the hostile monsters, and the players who shoot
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

static bool Afraid(salesman_t &S, CMSMonster *pBody, Vector &From)
{
	Vector Eyes = pBody->pev->origin + Vector(0, 0, 28);
	bool Hurt = pBody->pev->health < S.Health - 0.5f;
	S.Health = pBody->pev->health;
	if (Hurt)
	{
		edict_t *pBy = pBody->pev->dmg_inflictor;
		From = pBy && !pBy->free ? pBy->v.origin : pBody->pev->origin + Vector(RANDOM_FLOAT(-1, 1), RANDOM_FLOAT(-1, 1), 0);
		// the player whose blow it was (a grenade's or a rocket's thrower), for Apollo RP's guards
		if (pBy && !pBy->free && !FBitSet(pBy->v.flags, FL_CLIENT) && pBy->v.owner)
			pBy = pBy->v.owner;
		if (pBy && !pBy->free && FBitSet(pBy->v.flags, FL_CLIENT) && CvarNum("arp_h9_guards", 0) != 0 && gpGlobals->time >= S.Told + SM_TELL)
		{
			S.Told = gpGlobals->time;
			SERVER_COMMAND(UTIL_VarArgs("arp_h9_salesman_hurt %d %d\n", S.Npc, ENTINDEX(pBy)));
		}
		return true;
	}
	for (size_t i = 0; i < s_Hostile.size(); i++)
		if ((s_Hostile[i] - pBody->pev->origin).Length() < SM_FEAR_MONSTER && Sees(Eyes, s_Hostile[i], pBody->edict()))
		{
			From = s_Hostile[i];
			return true;
		}
	for (size_t i = 0; i < s_Shots.size(); i++)
		if ((s_Shots[i] - pBody->pev->origin).Length() < SM_FEAR_SHOT && Sees(Eyes, s_Shots[i], pBody->edict()))
		{
			From = s_Shots[i];
			return true;
		}
	return false;
}

// the nearest player in reach whom he can see, 0: none
static int Visitor(CMSMonster *pBody, float Reach)
{
	int Best = 0;
	float Near = Reach;
	Vector Eyes = pBody->pev->origin + Vector(0, 0, 28);
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		if (edict_t *pPlayer = LivePlayer(i))
		{
			float Far = (pPlayer->v.origin - pBody->pev->origin).Length();
			if (Far < Near && Sees(Eyes, pPlayer->v.origin + pPlayer->v.view_ofs, pBody->edict()))
			{
				Near = Far;
				Best = i;
			}
		}
	return Best;
}

static void Step(salesman_t &S, edict_t *pNpc)
{
	float Time = gpGlobals->time;
	CMSMonster *pBody = BodyOf(S);

	// ARP_NPCs moved its NPC (arp_h9_npcmove): his place is there now
	if ((pNpc->v.origin - S.Put).Length() > 2.0f)
	{
		S.Home = pNpc->v.origin;
		S.Yaw = pNpc->v.angles.y;
		S.Put = S.Home;
		if (pBody)
			PutBack(S, pBody, true);
	}
	// another plugin gave the NPC another model
	const char *pszModel = pNpc->v.model ? STRING(pNpc->v.model) : "";
	if (*pszModel && stricmp(pszModel, S.Wears.c_str()))
	{
		S.Model = S.Wears = pszModel;
		if (pBody)
			Dress(S, pBody, pNpc);
	}

	if (!pBody)
	{
		if (S.State != SM_DEAD)
			Died(S, 0);
		else if (Time >= S.Until)
		{
			if (Seen(S.Home) && Time < S.Until + SM_FORCE)
				return;
			if (!HomeFree(S, NULL))
				return;
			S.Wears = S.Model;
			if (!s_Looks.empty() && Listed(S.Model) && RANDOM_LONG(0, 99) < SM_NEWLOOK)
				S.Wears = s_Looks[RANDOM_LONG(0, (int)s_Looks.size() - 1)];
			if (!Spawn(S, pNpc))
				S.Until = Time + 60.0f;
		}
		return;
	}

	float FromHome = (pBody->pev->origin - S.Home).Length();
	Vector Threat;
	if (Afraid(S, pBody, Threat))
	{
		Vector To;
		if (S.State != SM_FLEEING || !Walking(pBody))
		{
			if (FleeFrom(pBody, Threat, To))
				Walk(pBody, To, true);
			else
				Halt(pBody);
		}
		S.State = SM_FLEEING;
		S.Until = Time + SM_CALM;
	}
	else if (S.State == SM_FLEEING)
	{
		if (Time >= S.Until)
			GoHome(S, pBody);
	}
	else
	{
		int Near = Visitor(pBody, S.State == SM_FACING ? SM_GONE : SM_NEAR);
		if (Near)
		{
			if (S.State != SM_FACING)
				Halt(pBody);
			S.State = SM_FACING;
			S.Face = Near;
			edict_t *pPlayer = INDEXENT(Near);
			TurnTo(pBody, UTIL_VecToYaw(pPlayer->v.origin - pBody->pev->origin));
		}
		else if (S.State == SM_FACING)
		{
			S.Face = 0;
			if (FromHome > SM_HOME)
				GoHome(S, pBody);
			else
			{
				S.State = SM_AT_HOME;
				S.Until = Time + RANDOM_FLOAT(SM_STROLL_MIN, SM_STROLL_MAX);
			}
		}
		else if (S.State == SM_AT_HOME)
		{
			Vector To;
			if (FromHome > SM_HOME)
				GoHome(S, pBody);
			else if (Time >= S.Until)
			{
				if (StrollTo(S, pBody, To))
				{
					Walk(pBody, To, false);
					S.State = SM_STROLLING;
					S.Since = Time;
				}
				else
					S.Until = Time + RANDOM_FLOAT(SM_STROLL_MIN, SM_STROLL_MAX);
			}
			else
				TurnTo(pBody, S.Yaw);
		}
		else if (S.State == SM_STROLLING)
		{
			if (!Walking(pBody))
			{
				S.State = SM_STAYING;
				S.Until = Time + RANDOM_FLOAT(SM_STAY_MIN, SM_STAY_MAX);
			}
			else if (Time - S.Since > SM_STUCK)
				GoHome(S, pBody);
		}
		else if (S.State == SM_STAYING)
		{
			if (Time >= S.Until)
				GoHome(S, pBody);
		}
		else if (S.State == SM_GOING_HOME)
		{
			if (FromHome <= SM_HOME)
			{
				Halt(pBody);
				S.State = SM_AT_HOME;
				S.Until = Time + RANDOM_FLOAT(SM_STROLL_MIN, SM_STROLL_MAX);
			}
			else
			{
				if (!Walking(pBody))
					Walk(pBody, S.Home, false);
				if (FromHome < S.Best - 16.0f)
				{
					S.Best = FromHome;
					S.Since = Time;
				}
				else if (Time - S.Since > SM_STUCK)
					PutBack(S, pBody, false);
			}
		}
	}
	if (S.State != SM_FLEEING && FromHome > SM_FAR)
		PutBack(S, pBody, false);
	else if (S.State == SM_AT_HOME || S.State == SM_FACING)
		S.Away = 0;

	Follow(S, pNpc, pBody->pev->origin, pBody->pev->angles.y);
}

static void LookForNpcs()
{
	for (size_t i = 0; i < s_Men.size(); i++)
		if (!NpcOf(s_Men[i]))
		{
			if (CBaseEntity *pBody = s_Men[i].Body)
				UTIL_Remove(pBody);
			s_Men.erase(s_Men.begin() + i);
			i--;
		}
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (!pEdict || pEdict->free || !pEdict->v.classname || strcmp(STRING(pEdict->v.classname), "arp_npc"))
			continue;
		bool Known = false;
		for (size_t m = 0; m < s_Men.size() && !Known; m++)
			Known = s_Men[m].Npc == i;
		if (Known || !Fit(pEdict))
			continue;
		salesman_t S;
		S.Npc = i;
		S.Serial = pEdict->serialnumber;
		S.Home = S.Put = pEdict->v.origin;
		S.Yaw = pEdict->v.angles.y;
		S.Model = S.Wears = STRING(pEdict->v.model);
		S.State = SM_AT_HOME;
		S.Until = S.Since = S.Best = S.Away = S.Health = S.Told = 0;
		S.Face = 0;
		if (Listed(S.Model))
			AddLook(S.Model); // Apollo RP precached it for its NPC
		if (Spawn(S, pEdict))
			s_Men.push_back(S);
	}
}

static void ReleaseAll()
{
	for (size_t i = 0; i < s_Men.size(); i++)
		Release(s_Men[i]);
	s_Men.clear();
}

void MSSalesmen_Think()
{
	bool Now = On();
	if (!Now)
	{
		if (s_Was)
			ReleaseAll();
		s_Was = false;
		return;
	}
	s_Was = true;
	float Time = gpGlobals->time;
	if (Time >= s_NextLook)
	{
		s_NextLook = Time + SM_LOOK_EVERY;
		LookForNpcs();
	}
	if (Time < s_NextTick || s_Men.empty())
		return;
	s_NextTick = Time + SM_TICK;
	if (Time >= s_NextFear)
	{
		s_NextFear = Time + SM_FEAR_EVERY;
		LookForFear();
	}
	else
	{
		s_Hostile.clear();
		s_Shots.clear();
	}
	for (size_t i = 0; i < s_Men.size(); i++)
		if (edict_t *pNpc = NpcOf(s_Men[i]))
			Step(s_Men[i], pNpc);
}

// while the engine takes precaches: his script, and the models of arp_h9_salesmen_models that are there (the value of the map before, or of server.cfg)
void MSSalesmen_MapStart()
{
	s_Men.clear();
	s_Looks.clear();
	s_NextLook = s_NextTick = s_NextFear = 0;
	s_Was = false;
	s_Mark = ALLOC_STRING(SM_MARK);
	g_pfnMSSalesmanDied = MonsterDied;
	if (!MSHost_RoleplayMapName(STRING(gpGlobals->mapname)) && CvarNum("arp_h9_salesmen", 0) == 0)
		return;
	g_fInPrecache = true;
	MSHost_SpawnMonster(SM_SCRIPT, g_vecZero, g_vecZero);
	g_fInPrecache = false;
	std::vector<std::string> List = ListedModels();
	for (size_t i = 0; i < List.size(); i++)
	{
		int Size = 0;
		byte *pFile = LOAD_FILE_FOR_ME((char *)List[i].c_str(), &Size);
		if (!pFile)
			continue;
		FREE_FILE(pFile);
		PRECACHE_MODEL((char *)STRING(ALLOC_STRING(List[i].c_str())));
		AddLook(List[i]);
	}
}

void MSSalesmen_MapEnd()
{
	s_Men.clear();
	s_Looks.clear();
	s_Was = false;
}

static void Cmd_Salesmen()
{
	SERVER_PRINT(UTIL_VarArgs("living salesmen: %s, %d of them, %d other models\n", On() ? "on" : "off", (int)s_Men.size(), (int)s_Looks.size()));
	for (size_t i = 0; i < s_Men.size(); i++)
	{
		salesman_t &S = s_Men[i];
		edict_t *pNpc = NpcOf(S);
		CMSMonster *pBody = BodyOf(S);
		const char *pszName = pNpc && pNpc->v.noise1 ? STRING(pNpc->v.noise1) : "?";
		if (pBody)
			SERVER_PRINT(UTIL_VarArgs("  %s (npc %d, body %d): %s, %.0f from his place, %s\n", pszName, S.Npc, pBody->entindex(), s_StateName[S.State], (pBody->pev->origin - S.Home).Length(), S.Wears.c_str()));
		else
			SERVER_PRINT(UTIL_VarArgs("  %s (npc %d): dead, back in %.0f s\n", pszName, S.Npc, max(S.Until - gpGlobals->time, 0.0f)));
	}
}

void MSSalesmen_Register()
{
	REG_SVR_COMMAND("msscript_salesmen", Cmd_Salesmen);
	g_pfnMSSalesmanDied = MonsterDied;
}
