// msscript: the first slice's plain implants (msscript/design/implants.md, 2 and 8): the Scanner Eye and Subdermal Plating.
//
// The Scanner Eye (an active, items/implant_scanner.script, IMPLANT_EFFECT scanner). A use marks the enemies in sight: monsters
// that are hostile to players (the way botfoes.cpp tells) and enemy players (the rule of sandevistan.cpp, its cvar
// msscript_sandevistan_players). It keeps marking whoever comes into sight while it runs, and a mark lasts until the effect ends
// (the implant's duration, MSImplant_Duration), or the mark's target dies. A mark is
//  - a thin cyan glow shell on a monster, as the Recon's burst has its orange one (abilities.cpp), its own look given back
//    after; a monster that already wears a shell or a render mode keeps it, and no player gets a shell (the shield's glow and
//    the barrier have theirs);
//  - a bracket and a card on the client, for a game that says _msimp 1 (reTS/cl_dll/ms/scancard.cpp): the user message MSScan to
//    the user alone, a list of the marked in front of the user with their names and health, resent four times a second. A game
//    that does not read it is sent nothing. The client draws the bracket through walls (a glow shell cannot be seen through them);
//  - a small crit bonus: a hit of the user's on a marked target gets one more roll at SCAN_CRIT_PERCENT (MSScanner_CritRoll,
//    called by tsgame.cpp after the weapon's own roll), a roll of its own for each hit, so a shotgun's pellets each have it.
// It ends on time, when the user dies or leaves, when an overload stuns him, and at the map's end.
//
// Subdermal Plating (a passive, IMPLANT_EFFECT plating): while it is installed, the adventure shield holds more. The shield's most
// is the class's (shieldcore.cpp) and the plating adds PLATING_SHIELD of it, and the copy's rolled shield stat more
// (rolls.h MSRSTAT_SHIELD, a fraction as the other stats are). The recharge keeps its full time, so it runs faster in points.
// Taking it out takes the bonus away and cuts the points to the new most. MSImplant_PassiveSpeed makes the move PLATING_SPEED of
// itself (implants.cpp multiplies the passives' parts).
// A new life is a new shield (shield.cpp Update sets it up at the class's own most); the next tick puts the plating back.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/Races.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "../character/implants.h"
#include "../character/shield.h"
#include "implants_fx.h"
#include "eventlog.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "mshost.h"

CBaseEntity *MSHost_Entity(int idx);
bool MSImplant_ClientReads(edict_t *pEdict); // implants.cpp

// The numbers, first guesses for play-testing
#define SCAN_SECONDS 10.0f		// when the item names no IMPLANT_DURATION
#define SCAN_RANGE 2000.0f		// units a target may be at to be marked
#define SCAN_CONE 0.25f			// the dot of the view's forward and the way to the target: about 75 degrees either side
#define SCAN_LOOK 0.25f			// how often the sight is looked through, and the client told
#define SCAN_MAX 24				// marks a user holds at the most
#define SCAN_MSG_BUDGET 170		// bytes of MSScan's list (a user message holds 192)
#define SCAN_NAME 20			// letters of a name sent
#define SCAN_CRIT_PERCENT 10.0f // the extra chance a hit on a marked target has to crit
#define SCAN_SHELL_AMT 10		// the shell's thickness
#define PLATING_SHIELD 0.30f	// the shield's most is this part more (the Heavy's 150 becomes 195), before the rolled stat
#define PLATING_SPEED 0.95f		// the move speed

#define SCAN_PROTOCOL_OP_SHOW 1
#define SCAN_PROTOCOL_OP_HIDE 2

struct scanmark_t
{
	edict_t *pEdict;
	void *pPrivate; // the entity as it was marked: a new one in the edict is somebody else
	float MaxHp;
	bool Shell; // our shell is on it
	int SavedFx, SavedAmt, SavedMode;
	Vector SavedColor;
};
struct scan_t
{
	bool On;
	float Ends, Next;
	int UserId;
	int Count;
	scanmark_t Mark[SCAN_MAX];
};
static scan_t s_Scan[MAXPLAYERS + 1];
static int s_MsgScan;

static int Slots() { return min(gpGlobals->maxClients, MAXPLAYERS); }

static edict_t *PlayerEdict(int idx)
{
	if (idx < 1 || idx > Slots())
		return NULL;
	edict_t *pEdict = INDEXENT(idx);
	return (pEdict && !pEdict->free && pEdict->pvPrivateData && FBitSet(pEdict->v.flags, FL_CLIENT)) ? pEdict : NULL;
}
static bool Alive(edict_t *pEdict) { return pEdict->v.deadflag == DEAD_NO && pEdict->v.health > 0 && !pEdict->v.iuser1; }

//
// The scanner
//
static bool PlayersEnemies(edict_t *pUser, edict_t *pOther)
{
	int Mode = (int)CVAR_GET_FLOAT("msscript_sandevistan_players");
	if (Mode <= 0)
		return false;
	if (Mode >= 2)
		return true;
	if (!gpGlobals->teamplay)
		return false;
	char *pA = g_engfuncs.pfnGetInfoKeyBuffer(pUser), *pB = g_engfuncs.pfnGetInfoKeyBuffer(pOther);
	const char *pszA = pA ? g_engfuncs.pfnInfoKeyValue(pA, "team") : "", *pszB = pB ? g_engfuncs.pfnInfoKeyValue(pB, "team") : "";
	return pszA && pszB && *pszA && *pszB && stricmp(pszA, pszB) != 0;
}

static bool IsMarked(const scan_t &S, edict_t *pEdict)
{
	for (int i = 0; i < S.Count; i++)
		if (S.Mark[i].pEdict == pEdict && S.Mark[i].pPrivate == pEdict->pvPrivateData)
			return true;
	return false;
}

static void ShellOff(scanmark_t &m)
{
	if (m.Shell && m.pEdict && !m.pEdict->free && m.pEdict->pvPrivateData == m.pPrivate && m.pEdict->v.renderfx == kRenderFxGlowShell)
	{
		m.pEdict->v.renderfx = m.SavedFx; // its own look back, unless its script has given it another meanwhile
		m.pEdict->v.renderamt = m.SavedAmt;
		m.pEdict->v.rendermode = m.SavedMode;
		m.pEdict->v.rendercolor = m.SavedColor;
	}
	m.Shell = false;
}

static void AddMark(scan_t &S, edict_t *pEdict, bool Monster)
{
	if (S.Count >= SCAN_MAX || IsMarked(S, pEdict))
		return;
	scanmark_t &m = S.Mark[S.Count++];
	memset(&m, 0, sizeof(m));
	m.pEdict = pEdict;
	m.pPrivate = pEdict->pvPrivateData;
	m.MaxHp = max(pEdict->v.max_health, pEdict->v.health);
	entvars_t *pev = &pEdict->v;
	if (Monster && pev->renderfx == kRenderFxNone && pev->rendermode == kRenderNormal)
	{
		m.SavedFx = pev->renderfx;
		m.SavedAmt = (int)pev->renderamt;
		m.SavedMode = pev->rendermode;
		m.SavedColor = pev->rendercolor;
		pev->renderfx = kRenderFxGlowShell;
		pev->rendercolor = Vector(0, 200, 255);
		pev->renderamt = SCAN_SHELL_AMT;
		m.Shell = true;
	}
}

static void DropMark(scan_t &S, int i)
{
	ShellOff(S.Mark[i]);
	S.Mark[i] = S.Mark[--S.Count];
}

static bool Sees(edict_t *pUser, const Vector &Eye, const Vector &Forward, edict_t *pTarget)
{
	Vector Middle = pTarget->v.origin + (pTarget->v.mins + pTarget->v.maxs) * 0.5f;
	Vector To = Middle - Eye;
	float Dist = To.Length();
	if (Dist > SCAN_RANGE || Dist < 1.0f || DotProduct(To * (1.0f / Dist), Forward) < SCAN_CONE)
		return false;
	TraceResult tr;
	UTIL_TraceLine(Eye, Middle, ignore_monsters, ignore_glass, pUser, &tr);
	return tr.flFraction >= 1.0f;
}

// Marks the enemies the user sees now
static void Look(int idx)
{
	scan_t &S = s_Scan[idx];
	edict_t *pUser = INDEXENT(idx);
	UTIL_MakeVectors(pUser->v.v_angle);
	Vector Eye = pUser->v.origin + pUser->v.view_ofs, Forward = gpGlobals->v_forward;
	for (int i = 1; i < gpGlobals->maxEntities && i < MSHOST_MAX_ENTS && S.Count < SCAN_MAX; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (!pEdict || pEdict->free || !pEdict->pvPrivateData || i == idx || IsMarked(S, pEdict))
			continue;
		if (i <= Slots())
		{
			if (PlayerEdict(i) && Alive(pEdict) && !MSHost_OutOfPlay(&pEdict->v) && PlayersEnemies(pUser, pEdict) && Sees(pUser, Eye, Forward, pEdict))
				AddMark(S, pEdict, false);
			continue;
		}
		CBaseEntity *pEnt = MSHost_Entity(i);
		if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || pEnt->IsStructure() || !pEnt->IsAlive())
			continue;
		CMSMonster *pMonster = (CMSMonster *)pEnt;
		CBaseEntity *pUserEnt = MSHost_Entity(idx);
		if (pMonster->pev->takedamage == DAMAGE_NO || FBitSet(pMonster->pev->effects, EF_NODRAW) || !pUserEnt || pMonster->IRelationship(pUserEnt) >= RELATIONSHIP_NO)
			continue;
		if (Sees(pUser, Eye, Forward, pEdict))
			AddMark(S, pEdict, true);
	}
}

// The marks that died or left are let go
static void Prune(scan_t &S)
{
	for (int i = S.Count - 1; i >= 0; i--)
	{
		scanmark_t &m = S.Mark[i];
		bool Gone = !m.pEdict || m.pEdict->free || m.pEdict->pvPrivateData != m.pPrivate;
		if (!Gone)
		{
			int idx = ENTINDEX(m.pEdict);
			if (idx >= 1 && idx <= Slots())
				Gone = !PlayerEdict(idx) || !Alive(m.pEdict);
			else
			{
				CBaseEntity *pEnt = MSHost_Entity(idx);
				Gone = !pEnt || !pEnt->IsAlive();
			}
		}
		if (Gone)
			DropMark(S, i);
	}
}

static const char *CleanName(edict_t *pEdict, char *pszOut, int Size)
{
	CBaseEntity *pEnt = MSHost_Entity(ENTINDEX(pEdict));
	const char *pszName = ENTINDEX(pEdict) <= Slots() ? STRING(pEdict->v.netname) : (pEnt ? pEnt->DisplayName() : "");
	int n = 0;
	for (const char *c = pszName; c && *c && n < Size - 1; c++)
		pszOut[n++] = ((unsigned char)*c >= 32 && (unsigned char)*c < 127) ? *c : ' ';
	pszOut[n] = 0;
	return pszOut;
}

// MSScan op 1: short tenths of a second left, byte count, then each: short entity index, byte health percent, string name
static void Send(int idx, bool Show)
{
	scan_t &S = s_Scan[idx];
	edict_t *pUser = PlayerEdict(idx);
	if (s_MsgScan <= 0 || !pUser || !MSImplant_ClientReads(pUser))
		return;
	if (!Show)
	{
		MESSAGE_BEGIN(MSG_ONE, s_MsgScan, NULL, pUser);
		WRITE_BYTE(SCAN_PROTOCOL_OP_HIDE);
		MESSAGE_END();
		return;
	}
	// the nearest to the middle of the view first, so a full list drops the ones at its edges
	UTIL_MakeVectors(pUser->v.v_angle);
	Vector Eye = pUser->v.origin + pUser->v.view_ofs, Forward = gpGlobals->v_forward;
	float Score[SCAN_MAX];
	int Order[SCAN_MAX];
	for (int i = 0; i < S.Count; i++)
	{
		Vector To = S.Mark[i].pEdict->v.origin - Eye;
		float Len = max(1.0f, To.Length());
		Score[i] = DotProduct(To * (1.0f / Len), Forward);
		Order[i] = i;
	}
	for (int a = 0; a < S.Count; a++)
		for (int b = a + 1; b < S.Count; b++)
			if (Score[Order[b]] > Score[Order[a]])
			{
				int t = Order[a];
				Order[a] = Order[b];
				Order[b] = t;
			}
	char Names[SCAN_MAX][SCAN_NAME + 1];
	int Pick[SCAN_MAX], n = 0, Bytes = 3;
	for (int k = 0; k < S.Count; k++)
	{
		scanmark_t &m = S.Mark[Order[k]];
		CleanName(m.pEdict, Names[n], SCAN_NAME + 1);
		int Need = 4 + (int)strlen(Names[n]) + 1;
		if (Bytes + Need > SCAN_MSG_BUDGET)
			break;
		Bytes += Need;
		Pick[n++] = Order[k];
	}
	float Left = max(0.0f, S.Ends - gpGlobals->time);
	MESSAGE_BEGIN(MSG_ONE, s_MsgScan, NULL, pUser);
	WRITE_BYTE(SCAN_PROTOCOL_OP_SHOW);
	WRITE_SHORT((int)min(30000.0f, Left * 10 + 0.5f));
	WRITE_BYTE(n);
	for (int k = 0; k < n; k++)
	{
		scanmark_t &m = S.Mark[Pick[k]];
		float Max = max(1.0f, max(m.MaxHp, m.pEdict->v.health));
		m.MaxHp = Max;
		WRITE_SHORT(ENTINDEX(m.pEdict));
		WRITE_BYTE(max(0, min(100, (int)(m.pEdict->v.health * 100.0f / Max + 0.5f))));
		WRITE_STRING(Names[k]);
	}
	MESSAGE_END();
}

enum
{
	END_TIME,
	END_DEATH,
	END_LEFT,
	END_MAP,
	END_OVERLOAD
};

static void Stop(int idx, int Why)
{
	scan_t &S = s_Scan[idx];
	if (!S.On)
		return;
	S.On = false;
	for (int i = 0; i < S.Count; i++)
		if (Why != END_MAP)
			ShellOff(S.Mark[i]);
	S.Count = 0;
	if (Why != END_LEFT && Why != END_MAP)
	{
		Send(idx, false);
		CBaseEntity *pEnt = MSHost_Entity(idx);
		if (Why != END_TIME && pEnt && pEnt->IsPlayer())
			MSImplant_EffectEnded((CBasePlayer *)pEnt, "scanner");
	}
}

bool MSScanner_Use(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, msstring &Why)
{
	if (!pPlayer || !pPlayer->pev)
	{
		Why = "No such player.";
		return false;
	}
	int idx = ENTINDEX(pPlayer->edict());
	edict_t *pEdict = PlayerEdict(idx);
	if (!pEdict || !Alive(pEdict) || MSHost_OutOfPlay(&pEdict->v))
	{
		Why = "The Scanner Eye cannot run while you are down.";
		return false;
	}
	scan_t &S = s_Scan[idx];
	if (S.On)
	{
		Why = "The Scanner Eye is already running.";
		return false;
	}
	float Seconds = MSImplant_Duration(pKind, Roll);
	if (Seconds <= 0)
		Seconds = SCAN_SECONDS;
	memset(&S, 0, sizeof(S));
	S.On = true;
	S.Ends = gpGlobals->time + Seconds;
	S.UserId = GETPLAYERUSERID(pEdict);
	Look(idx);
	S.Next = gpGlobals->time + SCAN_LOOK;
	Send(idx, true);
	if (S.Count > 0)
		MSEventLog_Notice(pEdict, MSLOG_BLUE, S.Count == 1 ? "The Scanner Eye marks 1 enemy." : UTIL_VarArgs("The Scanner Eye marks %d enemies.", S.Count));
	else
		MSEventLog_Notice(pEdict, MSLOG_BLUE, "The Scanner Eye finds no enemy in sight. It keeps looking.");
	return true;
}

// The extra crit roll for a hit of this player's on this entity (tsgame.cpp): true when the target is marked by him and the roll hits
bool MSScanner_CritRoll(CBasePlayer *pBy, CBaseEntity *pVictim)
{
	if (!pBy || !pVictim || !pVictim->edict())
		return false;
	int idx = ENTINDEX(pBy->edict());
	if (idx < 1 || idx > Slots() || !s_Scan[idx].On || !IsMarked(s_Scan[idx], pVictim->edict()))
		return false;
	return RANDOM_FLOAT(0, 100) < SCAN_CRIT_PERCENT;
}

// Every frame (plugin.cpp's StartFrame)
void MSScanner_Think()
{
	for (int idx = 1; idx <= Slots(); idx++)
	{
		scan_t &S = s_Scan[idx];
		if (!S.On)
			continue;
		edict_t *pEdict = PlayerEdict(idx);
		CBaseEntity *pEnt = MSHost_Entity(idx);
		if (!pEdict || GETPLAYERUSERID(pEdict) != S.UserId)
			Stop(idx, END_LEFT);
		else if (!Alive(pEdict))
			Stop(idx, END_DEATH);
		else if (gpGlobals->time >= S.Ends)
			Stop(idx, END_TIME);
		else if (pEnt && pEnt->IsPlayer() && MSImplant_Stunned((CBasePlayer *)pEnt))
			Stop(idx, END_OVERLOAD);
		else if (gpGlobals->time >= S.Next)
		{
			S.Next = gpGlobals->time + SCAN_LOOK;
			Prune(S);
			Look(idx);
			Send(idx, true);
		}
	}
}

void MSScanner_MapStart() { s_MsgScan = REG_USER_MSG("MSScan", -1); }
void MSScanner_MapEnd()
{
	for (int idx = 1; idx <= MAXPLAYERS; idx++)
		Stop(idx, END_MAP);
	memset(s_Scan, 0, sizeof(s_Scan));
}

//
// Passives
//
static bool IsPlating(const msitemkind_t *pKind) { return pKind && !stricmp(const_cast<msitemkind_t *>(pKind)->ImplantEffect.c_str(), "plating"); }

// The plating's part of the shield's most for this copy
static float PlatingPart(const msitemkind_t *pKind, unsigned Roll) { return PLATING_SHIELD + max(0.0f, MSRoll_Stat(pKind, Roll, MSRSTAT_SHIELD)); }

// Brings the shield's most to the class's plus the plating's (On), or to the class's alone
static void PlatingSet(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, bool On)
{
	msshield_t *S = MSShield_Of(pPlayer);
	if (!S || S->Class == -2) // none now (dead, not an adventure map), or not set up yet: the next tick
		return;
	msshieldnums_t N = MSShield_NumsWith(S->Class, S->Recovery);
	float Want = On ? N.Max * PlatingPart(pKind, Roll) : 0.0f;
	float Have = S->Max - N.Max;
	if (fabs(Have - Want) >= 0.5f)
	{
		bool Full = S->Points >= S->Max - 0.01f;
		S->Max = N.Max + Want;
		if (Want > Have && Full)
		{
			S->Points = S->Max; // it was full: the new plates are full
			S->Recharging = false;
		}
		else if (S->Points > S->Max)
			S->Points = S->Max;
	}
	S->Rate = N.FullTime > 0 ? S->Max / N.FullTime : S->Max; // the full time stays the class's
}

void MSImplant_Passive(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, int Event)
{
	if (pPlayer && MSKerenzikov_Passive(pPlayer, pKind, Roll, Event)) // sandevistan.cpp: Kerenzikov and the reflex tuner
		return;
	if (MSSmartLink_Passive(pPlayer, pKind, Roll, Event)) // smartlink.cpp: the Smart Link
		return;
	if (!pPlayer || !IsPlating(pKind))
		return;
	PlatingSet(pPlayer, pKind, Roll, Event != MSIMP_PASSIVE_OFF);
}

float MSImplant_PassiveSpeed(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll)
{
	return IsPlating(pKind) ? PLATING_SPEED : 1.0f;
}
