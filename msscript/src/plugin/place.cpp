// msscript: an admin places monsters, and a player in noclip is not seen. On adventure, roleplay and survival maps; the
// placing also on other maps that have mutants.
//
//   msscript_monster_place <monster> [<player index>]   one monster on the spot that player looks at (default: the first
//                              player). <monster>: its script, or words of its name ("toxic crawler", "shambler");
//                              "mutant" is the adventure maps' Mutant. Without one: the monsters this map has loaded
//   msscript_monster_pack <monster> [<how many>] [<player index>]   the same for a pack (default 4, at most PACK_MOST): the first
//                              where he looks; "heavy": heavy mutants of every type and strain, mixed, the others round it wherever there is floor and room
//   msscript_noclip_hide 0|1   (default 1) a living player in noclip is not drawn for anybody else, no shot hits him and no
//                              look finds his name, and monsters and bots leave him alone. 0: he is seen as ever
//
// A server command: the console, rcon and whoever hosts the game give it. ARP_Commands has the same command for ARP's admins
// in the game, and names the admin here: the answer then goes to his console too.
//
// MONSTERS AT A POINT, for a plugin (Strategy's neutral zone defenders, docs/STRATEGY.txt 12.5):
//   msscript_monster_at <monster> <x> <y> <z> [tag] [leash]   one monster on the floor under the point (within AT_DROP below it,
//                              or on it; no room there: up to AT_ASIDE beside it), facing a random way. <monster> as msscript_monster_place names it: only one this map
//                              loaded as it started (a mutant on any map with mutants). tag: a word of up to 23 letters, digits,
//                              _ or - (default "at") by which its kind are counted and sent off; leash: how far from the point it
//                              chases (0, the default: as far as its own AI goes). Past the leash it drops its fight, stops its AI
//                              for AT_BACK seconds and walks back. It fights whom its race fights: a mutant every player and bot of
//                              both teams, and the soldiers. Its body: noise1 ms_placed, iuser3 the tag's number (atoi: 0 for a
//                              tag that is no number). At most AT_MAX alive at once (the roaming mutants are not counted)
//   msscript_monster_at_end <tag|*>   those of the tag (*: all) go once nobody sees them, at the latest AT_LEAVE seconds on
//   msscript_monsters_alive    a cvar: "tag:count;tag:count", the living ones not sent off, once a second, the tags in the order
//                              they were first used; "" for none
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include <string>

const msstringlist &MSHost_Loaded(); // world.cpp: the monsters the map's start loaded

#define PLACE_REACH 2048.0f
#define PLACE_DROP 1024.0f
#define PLACE_OFF 48.0f	// from a wall he looks at
#define PACK_MOST 8
#define PACK_APART 90.0f // from one of a pack to the next
#define PLACE_OVER 4.0f // a monster's origin is at its feet

static cvar_t s_Hide = {"msscript_noclip_hide", "1", 0};

#define AT_MAX 48	   // MONSTERS AT A POINT alive at once
#define AT_DROP 512.0f // the floor under the point is looked for this far down
#define AT_ASIDE 192.0f // no room at the point: its monster stands up to this far beside it
#define AT_BACK 4.0f   // seconds its AI is stopped while it walks back from past its leash
#define AT_LEAVE 30.0f // seconds one sent off may still be seen
static cvar_t s_AtAlive = {"msscript_monsters_alive", "", 0};
struct placed_t
{
	EHANDLE Body;
	char Tag[24];
	Vector Home;
	float Leash;
	float Back;	 // until when it walks back (its AI stopped), 0: it does not
	float Leave; // sent off: by when it goes at the latest, 0: not sent off
};
static placed_t s_At[AT_MAX];
static float s_AtNext;
static string_t s_AtMark;
bool MSLurk_InSight(const Vector &Feet, bool Back); // lurkers.cpp

static void Say(edict_t *pTo, const char *pszText)
{
	SERVER_PRINT(pszText);
	if (pTo)
		g_engfuncs.pfnClientPrintf(pTo, print_console, pszText);
}

static const char *Short(const char *pszScript) { return !strnicmp(pszScript, "monsters/", 9) ? pszScript + 9 : pszScript; }

// Every word that was typed is in the script's name
static bool Fits(const char *pszScript, const char *pszTyped)
{
	char szName[96], szWord[32];
	_snprintf(szName, sizeof(szName) - 1, "%s", Short(pszScript));
	szName[sizeof(szName) - 1] = 0;
	strlwr(szName);
	bool Any = false;
	while (*pszTyped)
	{
		int n = 0;
		for (; *pszTyped && *pszTyped != ' ' && *pszTyped != '_'; pszTyped++)
			if (n < (int)sizeof(szWord) - 1)
				szWord[n++] = (char)tolower((unsigned char)*pszTyped);
		szWord[n] = 0;
		if (*pszTyped)
			pszTyped++;
		if (!n)
			continue;
		if (!strstr(szName, szWord))
			return false;
		Any = true;
	}
	return Any;
}

// The script by its own name, else the shortest name that has the words
static const char *Find(const char *pszTyped)
{
	const msstringlist &List = MSHost_Loaded();
	const char *pszBest = NULL;
	pszTyped = Short(pszTyped);
	if (!stricmp(pszTyped, "mutant"))
		pszTyped = "zombie";
	for (int i = 0; i < (int)List.size(); i++)
	{
		const char *pszName = List[i].c_str();
		if (!stricmp(Short(pszName), pszTyped))
			return pszName;
		if (Fits(pszName, pszTyped) && (!pszBest || strlen(pszName) < strlen(pszBest)))
			pszBest = pszName;
	}
	return pszBest;
}

static void ShowList(edict_t *pTo)
{
	const msstringlist &List = MSHost_Loaded();
	char szLine[128];
	Say(pTo, "usage: msscript_monster_place <monster>   puts it where you look. This map has:\n");
	for (int i = 0; i < (int)List.size(); i++)
	{
		_snprintf(szLine, sizeof(szLine) - 1, "  %s\n", Short(List[i].c_str()));
		szLine[sizeof(szLine) - 1] = 0;
		Say(pTo, szLine);
	}
}

const char *MSLurk_HeavyMate(bool Room, int &Guns, bool Hive); // lurkers.cpp

static void Cmd_Place()
{
	char szName[96], szLine[192]; // the arguments do not outlive another command
	_snprintf(szName, sizeof(szName) - 1, "%s", CMD_ARGC() > 1 ? CMD_ARGV(1) : "");
	szName[sizeof(szName) - 1] = 0;
	const bool Pack = !stricmp(CMD_ARGV(0), "msscript_monster_pack");
	const int nIndex = Pack ? 3 : 2, Many = !Pack ? 1 : CMD_ARGC() > 2 ? max(1, min(PACK_MOST, atoi(CMD_ARGV(2)))) : 4;
	int idx = CMD_ARGC() > nIndex ? atoi(CMD_ARGV(nIndex)) : 0;
	edict_t *pTo = NULL;
	for (int i = idx ? idx : 1; i >= 1 && i <= gpGlobals->maxClients && !pTo; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (pEdict && !pEdict->free && pEdict->pvPrivateData && FBitSet(pEdict->v.flags, FL_CLIENT))
			pTo = pEdict;
		if (idx)
			break;
	}
	if (!pTo || !MSHost_MapStarted())
	{
		SERVER_PRINT("msscript_monster_place: no such player in the game\n");
		return;
	}
	edict_t *pTell = idx ? pTo : NULL;
	if (!MSHost_Loaded().size())
	{
		Say(pTell, "msscript_monster_place: this map has loaded no monsters\n");
		return;
	}
	if (!szName[0] || !stricmp(szName, "list"))
	{
		ShowList(pTell);
		return;
	}
	const bool Mixed = Pack && !stricmp(szName, "heavy"); // the heavy mutants, of every type and strain
	int Guns = 0;
	const char *pszScript = Find(Mixed ? MSLurk_HeavyMate(true, Guns, !stricmp(STRING(gpGlobals->mapname), "h9_tsrp_hive")) : szName);
	if (!pszScript)
	{
		_snprintf(szLine, sizeof(szLine) - 1, "msscript_monster_place: no monster \"%s\" on this map\n", szName);
		szLine[sizeof(szLine) - 1] = 0;
		Say(pTell, szLine);
		ShowList(pTell);
		return;
	}

	// what he looks at; from a wall a step back, and down to the floor
	UTIL_MakeVectors(pTo->v.v_angle);
	Vector Eyes = pTo->v.origin + pTo->v.view_ofs;
	TraceResult tr;
	UTIL_TraceLine(Eyes, Eyes + gpGlobals->v_forward * PLACE_REACH, ignore_monsters, pTo, &tr);
	Vector Spot = tr.vecEndPos;
	if (tr.flFraction < 1.0f && tr.vecPlaneNormal.z < 0.7f)
		Spot = Spot + tr.vecPlaneNormal * PLACE_OFF;
	UTIL_TraceLine(Spot + Vector(0, 0, 8), Spot - Vector(0, 0, PLACE_DROP), ignore_monsters, pTo, &tr);
	if (tr.fAllSolid || tr.fStartSolid || tr.flFraction >= 1.0f)
	{
		Say(pTell, "msscript_monster_place: there is no floor where you look\n");
		return;
	}
	Spot = tr.vecEndPos + Vector(0, 0, PLACE_OVER);
	Vector Middle = Spot + Vector(0, 0, 36);
	UTIL_TraceHull(Middle, Middle, dont_ignore_monsters, human_hull, pTo, &tr);
	if (tr.fAllSolid || tr.fStartSolid)
	{
		Say(pTell, "msscript_monster_place: there is no room where you look\n");
		return;
	}

	CMSMonster *pMonster = MSHost_SpawnMonster(pszScript, Spot, Vector(0, UTIL_VecToYaw(Eyes - Spot), 0));
	if (pMonster)
		_snprintf(szLine, sizeof(szLine) - 1, "%s placed at %.0f %.0f %.0f (#%d, %.0f hp)\n", pMonster->DisplayName(), Spot.x, Spot.y, Spot.z, pMonster->entindex(), pMonster->pev->health);
	else
		_snprintf(szLine, sizeof(szLine) - 1, "msscript_monster_place: %s did not come\n", pszScript);
	szLine[sizeof(szLine) - 1] = 0;
	Say(pTell, szLine);
	if (!pMonster)
		return;

	// the rest of a pack: two rings round the first
	const Vector First = Spot + Vector(0, 0, 36);
	int Came = 1;
	for (int i = 0; i < 24 && Came < Many; i++)
	{
		const bool Outer = i >= 8;
		const float Turn = (Outer ? (i - 8) * 22.5f : i * 45.0f) * (M_PI / 180), Away = PACK_APART * (Outer ? 2 : 1) * 1.1f;
		Vector To = First + Vector(cos(Turn) * Away, sin(Turn) * Away, 0);
		UTIL_TraceLine(First, To, ignore_monsters, pTo, &tr);
		if (tr.flFraction < 1.0f)
			continue;
		UTIL_TraceLine(To, To - Vector(0, 0, 160), ignore_monsters, pTo, &tr);
		if (tr.fAllSolid || tr.fStartSolid || tr.flFraction >= 1.0f)
			continue;
		To = tr.vecEndPos + Vector(0, 0, PLACE_OVER);
		UTIL_TraceHull(To + Vector(0, 0, 36), To + Vector(0, 0, 36), dont_ignore_monsters, human_hull, NULL, &tr);
		if (tr.fAllSolid || tr.fStartSolid)
			continue;
		if (Mixed)
		{
			const char *pszMate = Find(MSLurk_HeavyMate(true, Guns, !stricmp(STRING(gpGlobals->mapname), "h9_tsrp_hive")));
			pszScript = pszMate ? pszMate : pszScript;
		}
		if (MSHost_SpawnMonster(pszScript, To, Vector(0, UTIL_VecToYaw(Eyes - To), 0)))
			Came++;
	}
	if (Pack)
	{
		_snprintf(szLine, sizeof(szLine) - 1, "msscript_monster_pack: %d of %d came\n", Came, Many);
		szLine[sizeof(szLine) - 1] = 0;
		Say(pTell, szLine);
	}
}

// MONSTERS AT A POINT (above)
static CMSMonster *AtBody(placed_t &P)
{
	CBaseEntity *pEnt = P.Body;
	if (!pEnt || !pEnt->IsMSMonster() || !pEnt->IsAlive() || pEnt->pev->deadflag != DEAD_NO || FBitSet(pEnt->pev->flags, FL_KILLME))
		return NULL;
	return (CMSMonster *)pEnt;
}

static bool TagWord(const char *psz)
{
	size_t n = strlen(psz);
	if (!n || n > 23)
		return false;
	for (; *psz; psz++)
		if (!isalnum((unsigned char)*psz) && *psz != '_' && *psz != '-')
			return false;
	return true;
}

static void Cmd_At()
{
	if (CMD_ARGC() < 5)
	{
		SERVER_PRINT("msscript_monster_at <monster> <x> <y> <z> [tag] [leash]\n");
		return;
	}
	char szName[96], szTag[24] = "at";
	_snprintf(szName, sizeof(szName) - 1, "%s", CMD_ARGV(1));
	szName[sizeof(szName) - 1] = 0;
	Vector At(atof(CMD_ARGV(2)), atof(CMD_ARGV(3)), atof(CMD_ARGV(4)));
	if (CMD_ARGC() >= 6)
	{
		if (!TagWord(CMD_ARGV(5)))
		{
			SERVER_PRINT("msscript_monster_at: a tag is a word of up to 23 letters, digits, _ or -\n");
			return;
		}
		strcpy(szTag, CMD_ARGV(5));
	}
	float Leash = CMD_ARGC() >= 7 ? max(0.0f, (float)atof(CMD_ARGV(6))) : 0.0f;
	if (!MSHost_MapStarted())
		return;
	const char *pszScript = Find(szName);
	if (!pszScript)
	{
		SERVER_PRINT(UTIL_VarArgs("msscript_monster_at: no monster \"%s\" was loaded on this map (msscript_monster_place list)\n", szName));
		return;
	}
	int Free = -1;
	for (int i = 0; i < AT_MAX && Free < 0; i++)
		if (!AtBody(s_At[i]))
			Free = i;
	if (Free < 0)
	{
		SERVER_PRINT(UTIL_VarArgs("msscript_monster_at: %d are alive already, the most\n", AT_MAX));
		return;
	}
	TraceResult tr;
	UTIL_TraceLine(At + Vector(0, 0, 64), At - Vector(0, 0, AT_DROP), ignore_monsters, NULL, &tr);
	Vector Spot = !tr.fStartSolid && tr.flFraction < 1.0f ? tr.vecEndPos + Vector(0, 0, PLACE_OVER) : At;
	CMSMonster *pMonster = MSHost_SpawnMonster(pszScript, Spot, Vector(0, RANDOM_FLOAT(0, 360), 0));
	if (!pMonster)
	{
		SERVER_PRINT(UTIL_VarArgs("msscript_monster_at: %s did not come\n", pszScript));
		return;
	}
	edict_t *pEdict = pMonster->edict();
	TRACE_MONSTER_HULL(pEdict, pEdict->v.origin, pEdict->v.origin, ignore_monsters, pEdict, &tr);
	// no room for it there: the nearest floor with room, up to AT_ASIDE away and with nothing between
	for (int k = 0; k < 16 && (tr.fStartSolid || tr.fAllSolid); k++)
	{
		float Yaw = (k % 8) * (M_PI / 4), Far = k < 8 ? AT_ASIDE / 2 : AT_ASIDE;
		Vector Try = Spot + Vector(cos(Yaw) * Far, sin(Yaw) * Far, 64);
		TraceResult Way, Floor;
		UTIL_TraceLine(Spot + Vector(0, 0, 64), Try, ignore_monsters, NULL, &Way);
		if (Way.fStartSolid || Way.flFraction < 1.0f)
			continue;
		UTIL_TraceLine(Try, Try - Vector(0, 0, 192), ignore_monsters, NULL, &Floor);
		if (Floor.fStartSolid || Floor.flFraction >= 1.0f)
			continue;
		UTIL_SetOrigin(pMonster->pev, Floor.vecEndPos + Vector(0, 0, PLACE_OVER));
		TRACE_MONSTER_HULL(pEdict, pEdict->v.origin, pEdict->v.origin, ignore_monsters, pEdict, &tr);
	}
	if (tr.fStartSolid || tr.fAllSolid)
	{
		UTIL_Remove(pMonster);
		SERVER_PRINT(UTIL_VarArgs("msscript_monster_at: no room for %s at %.0f %.0f %.0f\n", pszScript, Spot.x, Spot.y, Spot.z));
		return;
	}
	if (!s_AtMark)
		s_AtMark = ALLOC_STRING("ms_placed");
	pMonster->pev->noise1 = s_AtMark;
	pMonster->pev->iuser3 = atoi(szTag);
	placed_t &P = s_At[Free];
	P.Body = pMonster;
	strcpy(P.Tag, szTag);
	P.Home = pEdict->v.origin;
	P.Leash = Leash;
	P.Back = P.Leave = 0;
	if (Leash > 0) // its own AI's way home, when it has no fight (base_monster_shared, NPC_RETURN_HOME)
	{
		pMonster->SetScriptVar("NPC_HOME_LOC", VecToString(P.Home));
		pMonster->SetScriptVar("NPC_RETURN_HOME", "1");
	}
	ALERT(at_console, "msscript: %s (#%d, tag %s) at %.0f %.0f %.0f\n", pMonster->DisplayName(), pMonster->entindex(), P.Tag, P.Home.x, P.Home.y, P.Home.z);
}

static void Cmd_AtEnd()
{
	const char *pszTag = CMD_ARGC() >= 2 ? CMD_ARGV(1) : "";
	if (!*pszTag)
	{
		SERVER_PRINT("msscript_monster_at_end <tag|*>\n");
		return;
	}
	for (int i = 0; i < AT_MAX; i++)
		if (AtBody(s_At[i]) && !s_At[i].Leave && (!strcmp(pszTag, "*") || !strcmp(pszTag, s_At[i].Tag)))
			s_At[i].Leave = gpGlobals->time + AT_LEAVE;
}

// Once a second: its leash, those sent off, and msscript_monsters_alive
static void AtThink()
{
	float Time = gpGlobals->time;
	if (Time < s_AtNext)
		return;
	s_AtNext = Time + 1.0f;
	std::string Text, Tags[AT_MAX];
	int Counts[AT_MAX], nTags = 0;
	for (int i = 0; i < AT_MAX; i++)
	{
		placed_t &P = s_At[i];
		CMSMonster *pMonster = AtBody(P);
		if (!pMonster)
		{
			P.Body = NULL;
			continue;
		}
		if (P.Leave)
		{
			if (Time >= P.Leave || !MSLurk_InSight(pMonster->pev->origin, false))
			{
				UTIL_Remove(pMonster);
				P.Body = NULL;
			}
			continue;
		}
		if (P.Leash > 0 && (pMonster->pev->origin - P.Home).Length() > P.Leash && Time >= P.Back)
		{
			// past its leash: it drops its fight, its AI stops a moment (keeping no target), and it walks back
			msstringlist Params;
			Params.add("h9_leash");
			pMonster->CallScriptEvent("npcatk_clear_targets", &Params);
			msstringlist Wait;
			Wait.add(UTIL_VarArgs("%.1f", AT_BACK));
			pMonster->CallScriptEvent("npcatk_suspend_ai", &Wait);
			pMonster->m_MoveDest.Origin = P.Home;
			pMonster->m_MoveDest.Proximity = 32.0f;
			pMonster->m_MoveDest.MoveTarget = (CBaseEntity *)NULL;
			pMonster->SetConditions(MONSTER_HASMOVEDEST);
			pMonster->m_Activity = ACT_WALK;
			P.Back = Time + AT_BACK;
		}
		int k = 0;
		while (k < nTags && Tags[k] != P.Tag)
			k++;
		if (k == nTags)
		{
			Tags[nTags] = P.Tag;
			Counts[nTags++] = 0;
		}
		Counts[k]++;
	}
	for (int k = 0; k < nTags; k++)
		Text += std::string(k ? ";" : "") + Tags[k] + ":" + UTIL_VarArgs("%d", Counts[k]);
	if (strcmp(CVAR_GET_STRING(s_AtAlive.name), Text.c_str()))
		CVAR_SET_STRING(s_AtAlive.name, Text.c_str());
}

//
// Noclip
//
static bool s_Hidden[MAXPLAYERS + 1], s_HadNoTarget[MAXPLAYERS + 1];

void MSPlace_MapStart()
{
	memset(s_Hidden, 0, sizeof(s_Hidden));
	for (int i = 0; i < AT_MAX; i++)
		s_At[i].Body = NULL;
	s_AtNext = 0;
	s_AtMark = 0; // the engine's strings go with the map
	CVAR_SET_STRING(s_AtAlive.name, "");
}

// Every frame: what is not drawn (EF_NODRAW) is sent to nobody else, with its weapon and its light, and the faction marks and
// RCBot go by it as well; what is not solid is found by no shot and no look
void MSPlace_Think()
{
	AtThink(); // MONSTERS AT A POINT
	const bool On = MSHost_Adventure() && CVAR_GET_FLOAT(s_Hide.name) != 0;
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAXPLAYERS; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (!pEdict || pEdict->free || !pEdict->pvPrivateData || !FBitSet(pEdict->v.flags, FL_CLIENT))
		{
			s_Hidden[i] = false;
			continue;
		}
		entvars_t &v = pEdict->v;
		if (On && v.movetype == MOVETYPE_NOCLIP && v.deadflag == DEAD_NO && v.health > 0 && !v.iuser1 && !FBitSet(v.flags, FL_SPECTATOR | FL_PROXY))
		{
			if (!s_Hidden[i])
			{
				s_Hidden[i] = true;
				s_HadNoTarget[i] = FBitSet(v.flags, FL_NOTARGET) != 0;
				g_engfuncs.pfnClientPrintf(pEdict, print_console, "Nobody sees you while you are in noclip.\n");
			}
			SetBits(v.effects, EF_NODRAW);
			SetBits(v.flags, FL_NOTARGET);
			v.solid = SOLID_NOT;
		}
		else if (s_Hidden[i])
		{
			s_Hidden[i] = false;
			ClearBits(v.effects, EF_NODRAW);
			if (!s_HadNoTarget[i])
				ClearBits(v.flags, FL_NOTARGET);
			if (v.movetype == MOVETYPE_WALK && v.solid == SOLID_NOT)
				v.solid = SOLID_SLIDEBOX;
		}
	}
}

void MSPlace_Register()
{
	CVAR_REGISTER(&s_Hide);
	REG_SVR_COMMAND("msscript_monster_place", Cmd_Place);
	REG_SVR_COMMAND("msscript_monster_pack", Cmd_Place);
	REG_SVR_COMMAND("msscript_monster_at", Cmd_At);
	REG_SVR_COMMAND("msscript_monster_at_end", Cmd_AtEnd);
	CVAR_REGISTER(&s_AtAlive);
}
