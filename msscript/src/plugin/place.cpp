// msscript: an admin places monsters, and a player in noclip is not seen. On adventure, roleplay and survival maps; the
// placing also on other maps that have mutants.
//
//   msscript_monster_place <monster> [<player index>]   one monster on the spot that player looks at (default: the first
//                              player). <monster>: its script, or words of its name ("toxic crawler", "shambler");
//                              "mutant" is the adventure maps' Mutant. Without one: the monsters this map has loaded
//   msscript_noclip_hide 0|1   (default 1) a living player in noclip is not drawn for anybody else, no shot hits him and no
//                              look finds his name, and monsters and bots leave him alone. 0: he is seen as ever
//
// A server command: the console, rcon and whoever hosts the game give it. ARP_Commands has the same command for ARP's admins
// in the game, and names the admin here: the answer then goes to his console too.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

const msstringlist &MSHost_Loaded(); // world.cpp: the monsters the map's start loaded

#define PLACE_REACH 2048.0f
#define PLACE_DROP 1024.0f
#define PLACE_OFF 48.0f	// from a wall he looks at
#define PLACE_OVER 4.0f // a monster's origin is at its feet

static cvar_t s_Hide = {"msscript_noclip_hide", "1", 0};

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

static void Cmd_Place()
{
	char szName[96], szLine[192]; // the arguments do not outlive another command
	_snprintf(szName, sizeof(szName) - 1, "%s", CMD_ARGC() > 1 ? CMD_ARGV(1) : "");
	szName[sizeof(szName) - 1] = 0;
	int idx = CMD_ARGC() > 2 ? atoi(CMD_ARGV(2)) : 0;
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
	const char *pszScript = Find(szName);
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
}

//
// Noclip
//
static bool s_Hidden[MAXPLAYERS + 1], s_HadNoTarget[MAXPLAYERS + 1];

void MSPlace_MapStart() { memset(s_Hidden, 0, sizeof(s_Hidden)); }

// Every frame: what is not drawn (EF_NODRAW) is sent to nobody else, with its weapon and its light, and the faction marks and
// RCBot go by it as well; what is not solid is found by no shot and no look
void MSPlace_Think()
{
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
}
