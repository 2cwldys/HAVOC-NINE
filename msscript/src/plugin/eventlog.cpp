// msscript: the event log. Classic's HUD has a log of events at the bottom left (the blows dealt and taken, what is picked up, the
// skills raised); in TS those lines were chat, and the plugin's own words (pickups, the strike's objectives) were in the middle of
// the screen. H9's client draws a log of its own in TS's strips (reTS/cl_dll/ms/eventlog.cpp): a game that says _mslog 1 or more in
// its userinfo gets these lines as the user message MSLog (below), any other game as before (an unknown user message drops an old
// TS client).
//  - Classic's SendEventMsg, SendInfoMsg and the scripts' messages (msworld.cpp) come here through g_pfnMSEventLine;
//  - the plugin's centre prints call MSEventLog_Notice: the log, or the middle of the screen as before; an urgent one (a wave, a
//    boss, everyone fallen) in the middle of the screen as well;
//  - the player's own hits on monsters by TS's weapons (tsgame.cpp), which skip Classic's DoDamage and its "You attack" line:
//    summed for each target over HIT_WINDOW, so that automatic fire makes one line a second, told at once before a killing blow.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "eventlog.h"
#include "hitline.h"
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

CBaseEntity *MSHost_Entity(int idx);
const char *MSDamageWord(const char *pszType); // msworld.cpp: Classic's damage type as the player reads it (lightning: shock)
extern bool (*g_pfnMSEventLine)(edict_t *pEdict, int Kind, const char *pszText); // msworld.cpp

#define LOG_PROTOCOL 1	 // _mslog at least this: the client reads MSLog
#define LOG_TEXT_MAX 180 // a line's most characters (a user message holds 192 bytes)
#define HIT_WINDOW 1.0f	 // seconds a target's hits are summed over
#define HIT_TARGETS 4	 // targets summed at once for one player (a fifth tells the oldest at once)

// The message (the client's eventlog_calc.h reads it)
enum
{
	LOG_MSG_LINE = 1,  // byte kind, string text
	LOG_MSG_CLEAR = 2, // nothing: the log empties
};

static int s_MsgLog;

bool MSEventLog_Supported(edict_t *pEdict)
{
	if (s_MsgLog <= 0 || !pEdict || pEdict->free || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_mslog") : "";
	return psz && atoi(psz) >= LOG_PROTOCOL;
}

// The text without its trailing line breaks and spaces, cut to LOG_TEXT_MAX
static void Trim(const char *pszText, char *Out, int Size)
{
	strncpy(Out, pszText ? pszText : "", Size - 1);
	Out[Size - 1] = 0;
	int n = (int)strlen(Out);
	while (n > 0 && (Out[n - 1] == '\n' || Out[n - 1] == '\r' || Out[n - 1] == ' '))
		Out[--n] = 0;
}

// To the log when this game draws it; false when it does not (the caller says it its old way)
static bool Line(edict_t *pEdict, int Kind, const char *pszText)
{
	if (!MSEventLog_Supported(pEdict))
		return false;
	char Text[LOG_TEXT_MAX + 1];
	Trim(pszText, Text, sizeof(Text));
	if (!Text[0])
		return true;
	if (Kind < MSLOG_NORMAL || Kind > MSLOG_OBJECTIVE)
		Kind = MSLOG_NORMAL;
	MESSAGE_BEGIN(MSG_ONE, s_MsgLog, NULL, pEdict);
	WRITE_BYTE(LOG_MSG_LINE);
	WRITE_BYTE(Kind);
	WRITE_STRING(Text);
	MESSAGE_END();
	return true;
}

void MSEventLog_Send(edict_t *pEdict, int Kind, const char *pszText)
{
	if (!pEdict || FBitSet(pEdict->v.flags, FL_FAKECLIENT) || !pszText || !pszText[0])
		return;
	if (!Line(pEdict, Kind, pszText))
		ClientPrint(&pEdict->v, HUD_PRINTTALK, pszText);
}

static void Centre(edict_t *pEdict, const char *pszText)
{
	char Text[LOG_TEXT_MAX + 1];
	Trim(pszText, Text, sizeof(Text));
	if (Text[0])
		CLIENT_PRINTF(pEdict, print_center, UTIL_VarArgs("%s\n", Text));
}

void MSEventLog_Notice(edict_t *pEdict, int Kind, const char *pszText, bool Urgent)
{
	if (!pEdict || FBitSet(pEdict->v.flags, FL_FAKECLIENT) || !pszText || !pszText[0])
		return;
	if (!Line(pEdict, Kind, pszText) || Urgent)
		Centre(pEdict, pszText);
}

//
// The player's hits on monsters, summed
//
struct hitsum_t
{
	void *pMonster; // 0: a free slot
	int Hits, Misses;
	int Crits; // the hits that were critical (hitmath.h)
	float Damage;
	float First; // when the first came
	char Type[16];
	char Name[64]; // "a Robot Grunt", kept: the monster may be gone when the line is told
};
struct hitplayer_t
{
	void *pBound;
	hitsum_t Sums[HIT_TARGETS];
};
static hitplayer_t s_Hit[MAXPLAYERS + 1];

static hitplayer_t *HitPlayer(CBasePlayer *pPlayer)
{
	if (!pPlayer)
		return NULL;
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > MAXPLAYERS || idx > gpGlobals->maxClients)
		return NULL;
	hitplayer_t &H = s_Hit[idx];
	if (H.pBound != (void *)pPlayer)
	{
		memset(&H, 0, sizeof(H));
		H.pBound = pPlayer;
	}
	return &H;
}

// One sum told to its player and the slot freed: "You hit the Robot Grunt 6 times for 41 shock damage, 2 of them critical."
// (hitline.h; the type in the player's word, MSDamageWord)
static void Tell(int idx, hitsum_t &S)
{
	if (S.pMonster && (S.Hits || S.Misses))
	{
		CBaseEntity *pEnt = MSHost_Entity(idx);
		if (pEnt && pEnt->IsPlayer() && (void *)pEnt == s_Hit[idx].pBound)
		{
			char Text[LOG_TEXT_MAX + 1];
			MSHitLine(S.Name, S.Hits, S.Misses, S.Crits, S.Damage, MSDamageWord(S.Type), Text, sizeof(Text));
			MSEventLog_Send(pEnt->edict(), MSLOG_ATTACK, Text);
		}
	}
	memset(&S, 0, sizeof(S));
}

static hitsum_t *Sum(CBasePlayer *pPlayer, CMSMonster *pMonster)
{
	hitplayer_t *H = HitPlayer(pPlayer);
	if (!H || !pMonster || FBitSet(pPlayer->pev->flags, FL_FAKECLIENT))
		return NULL;
	int idx = pPlayer->entindex();
	hitsum_t *pFree = NULL, *pOldest = NULL;
	for (int i = 0; i < HIT_TARGETS; i++)
	{
		hitsum_t &S = H->Sums[i];
		if (S.pMonster == (void *)pMonster)
			return &S;
		if (!S.pMonster && !pFree)
			pFree = &S;
		if (S.pMonster && (!pOldest || S.First < pOldest->First))
			pOldest = &S;
	}
	if (!pFree)
	{
		Tell(idx, *pOldest);
		pFree = pOldest;
	}
	pFree->pMonster = pMonster;
	pFree->First = gpGlobals->time;
	strncpy(pFree->Name, SPEECH::NPCName(pMonster), sizeof(pFree->Name) - 1);
	pFree->Name[sizeof(pFree->Name) - 1] = 0;
	return pFree;
}

void MSHitLog_Hit(CBasePlayer *pPlayer, CMSMonster *pMonster, float Dealt, const char *pszType, bool Crit)
{
	if (Dealt <= 0)
		return;
	// Apollo RP's cloaking device (ARP_H9Cloak), known by its look, ends when its wearer hurts somebody
	if (pPlayer && pPlayer->pev->rendermode == kRenderTransTexture && pPlayer->pev->rendercolor == Vector(40, 120, 255))
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_cloak_end %d\n", pPlayer->entindex()));
	hitsum_t *S = Sum(pPlayer, pMonster);
	if (!S)
		return;
	// the damage's type as Classic names it ("pierce", "lightning", or "ballistic" for a gun's pierce: MSGunWord), told in the
	// player's word; none when the blows were of more than one kind
	const char *Type = pszType ? pszType : "";
	if (!S->Hits && !S->Misses)
		strncpy(S->Type, Type, sizeof(S->Type) - 1);
	else if (strcmp(S->Type, Type))
		S->Type[0] = 0;
	S->Hits++;
	if (Crit)
		S->Crits++;
	S->Damage += Dealt;
}

void MSHitLog_Miss(CBasePlayer *pPlayer, CMSMonster *pMonster)
{
	hitsum_t *S = Sum(pPlayer, pMonster);
	if (S)
		S->Misses++;
}

void MSHitLog_Flush(CMSMonster *pMonster)
{
	for (int idx = 1; idx <= MAXPLAYERS && idx <= gpGlobals->maxClients; idx++)
		for (int i = 0; i < HIT_TARGETS; i++)
			if (s_Hit[idx].Sums[i].pMonster == (void *)pMonster)
				Tell(idx, s_Hit[idx].Sums[i]);
}

//
// The plugin's calls (plugin.cpp)
//
void MSEventLog_MapStart()
{
	s_MsgLog = REG_USER_MSG("MSLog", -1);
	memset(s_Hit, 0, sizeof(s_Hit));
	g_pfnMSEventLine = Line;
}

void MSEventLog_Think()
{
	float Now = gpGlobals->time;
	for (int idx = 1; idx <= MAXPLAYERS && idx <= gpGlobals->maxClients; idx++)
		for (int i = 0; i < HIT_TARGETS; i++)
		{
			hitsum_t &S = s_Hit[idx].Sums[i];
			if (S.pMonster && (Now >= S.First + HIT_WINDOW || Now < S.First))
				Tell(idx, S);
		}
}
