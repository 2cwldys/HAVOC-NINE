// msscript: the Smart Link (msscript/design/smartweapons.md; the item is items/implant_smartlink.script, IMPLANT_EFFECT smartlink,
// a passive of the arms slot). Ours.
//
// While a player holds a smart gun (TS weapon ids 43 and 44, TSW_SMARTPISTOL and TSW_SMARTSMG in equip.cpp) and has the Smart Link
// installed, the monsters round the crosshair lock one by one: a cone of 15 degrees, no key, a clear line of sight (the middle of the
// monster as the scanner looks, implants_basic.cpp), MSSMART_LOCK_TIME seconds a lock (a rolled copy's lock stat shortens it), three
// locks at most, never a player. A lock is let go when the monster dies, or a second after it leaves the cone (45 degrees to keep
// it) or goes out of sight. The rule itself is smartlink_calc.h, host-free and checked by the harness.
//
// Ten looks a second. Each change of the locks is told to
//  - the game library, reTS rets_api v12 SetSmartLocks(player, n, targets, scale): its smart guns bend a shot that would miss to the
//    nearest lock, for scale of the damage (MSSMART_SCALE 0.6 for a plain copy, a rolled copy's bend stat raises it). Only when the
//    interface is version 12 or later; an older game library has no smart guns
//  - the client, the user message MSSmart, to a game that says _msimp 1 (as MSImp and MSScan; any other is sent nothing):
//        MSSmart op 1 SHOW: byte n locks (0 to 3), byte scale in percent, byte the seconds a lock takes in hundredths,
//                           short entity of the lock being built (0 none), byte how far it has come in percent,
//                           n times short entity of a lock
//        MSSmart op 2 HIDE: nothing (the locks are cleared: the gun was put away, the player died or left, the implant came out)
//    SHOW is sent on every change and once a second while anything is locked or building; the client draws the brackets
//    (reTS/cl_dll/ms/smartlock.cpp) and hands the locks to its own fire core (H9Smart_SetClientLocks).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/Races.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "../character/implants.h"
#include "implants_fx.h"
#include "rets_api.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "mshost.h"
#include "smartlink_calc.h"

CBaseEntity *MSHost_Entity(int idx);
bool MSImplant_ClientReads(edict_t *pEdict); // implants.cpp
const rets_interface_t *MSPlugin_ReTS();

#define TSW_SMARTPISTOL 43 // as equip.cpp: HAVOC 9's smart guns
#define TSW_SMARTSMG 44
#define SMART_NEED_VERSION 12
#define SMART_RESEND 1.0f // seconds between messages while nothing changes
#define SMART_CANDIDATES 24

#define SMART_OP_SHOW 1
#define SMART_OP_HIDE 2

struct smartplayer_t
{
	const msitemkind_t *pKind; // the installed Smart Link, NULL for none
	unsigned Roll;
	int UserId;
	bool Active;		 // the locks are in force: the gun is in hand, the player alive
	mssmartset_t Set;
	float NextLook;
	float NextSend;
	float LockTime, Scale;
};
static smartplayer_t s_Link[MAXPLAYERS + 1];
static int s_MsgSmart;

static int Slots() { return min(gpGlobals->maxClients, MAXPLAYERS); }
static edict_t *PlayerEdict(int idx)
{
	if (idx < 1 || idx > Slots())
		return NULL;
	edict_t *pEdict = INDEXENT(idx);
	return (pEdict && !pEdict->free && pEdict->pvPrivateData && FBitSet(pEdict->v.flags, FL_CLIENT)) ? pEdict : NULL;
}
static bool Alive(edict_t *pEdict) { return pEdict->v.deadflag == DEAD_NO && pEdict->v.health > 0 && !pEdict->v.iuser1; }

// A monster's key for the rule: its entity number and a part of its private data's address, so a new monster in the same slot is another
static unsigned KeyOf(edict_t *pEdict)
{
	return (unsigned)ENTINDEX(pEdict) | ((unsigned)(((size_t)pEdict->pvPrivateData >> 6) & 0x7FFF) << 16);
}
static edict_t *EdictOf(unsigned Key)
{
	int idx = (int)(Key & 0xFFFF);
	edict_t *pEdict = idx > Slots() && idx < gpGlobals->maxEntities ? INDEXENT(idx) : NULL;
	return pEdict && !pEdict->free && pEdict->pvPrivateData && KeyOf(pEdict) == Key ? pEdict : NULL;
}

static const rets_interface_t *ReTS()
{
	const rets_interface_t *p = MSPlugin_ReTS();
	return p && p->version >= SMART_NEED_VERSION && p->SetSmartLocks && p->GetActiveWeapon ? p : NULL;
}

// A smart gun in hand
static bool HoldsSmartGun(edict_t *pEdict)
{
	const rets_interface_t *pReTS = ReTS();
	if (!pReTS)
		return false;
	int Weapon = pReTS->GetActiveWeapon(pEdict);
	return Weapon == TSW_SMARTPISTOL || Weapon == TSW_SMARTSMG;
}

// A monster the Smart Link may lock: alive, hurtable, drawn, and an enemy of the player's (the scanner's test, implants_basic.cpp).
// Players are never listed
static bool Lockable(int idx, int i)
{
	edict_t *pEdict = INDEXENT(i);
	if (!pEdict || pEdict->free || !pEdict->pvPrivateData || i == idx || i <= Slots())
		return false;
	CBaseEntity *pEnt = MSHost_Entity(i);
	if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || pEnt->IsStructure() || !pEnt->IsAlive())
		return false;
	CMSMonster *pMonster = (CMSMonster *)pEnt;
	CBaseEntity *pUserEnt = MSHost_Entity(idx);
	if (pMonster->pev->takedamage == DAMAGE_NO || FBitSet(pMonster->pev->effects, EF_NODRAW) || !pUserEnt || pMonster->IRelationship(pUserEnt) >= RELATIONSHIP_NO)
		return false;
	return true;
}

// The monsters near the crosshair, with where they stand to it and whether the line to their middle is clear
static int Candidates(int idx, msslcand_t *C)
{
	edict_t *pUser = INDEXENT(idx);
	UTIL_MakeVectors(pUser->v.v_angle);
	Vector Eye = pUser->v.origin + pUser->v.view_ofs, Forward = gpGlobals->v_forward;
	int n = 0;
	for (int i = Slots() + 1; i < gpGlobals->maxEntities && i < MSHOST_MAX_ENTS && n < SMART_CANDIDATES; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (!pEdict || pEdict->free || !pEdict->pvPrivateData)
			continue;
		Vector Middle = pEdict->v.origin + (pEdict->v.mins + pEdict->v.maxs) * 0.5f;
		Vector To = Middle - Eye;
		float Dist = To.Length();
		if (Dist > MSSL_RANGE || Dist < 1.0f)
			continue;
		float Dot = DotProduct(To * (1.0f / Dist), Forward);
		if (Dot < MSSL_KEEP_DOT || !Lockable(idx, i))
			continue;
		TraceResult tr;
		UTIL_TraceLine(Eye, Middle, ignore_monsters, ignore_glass, pUser, &tr);
		C[n].Key = KeyOf(pEdict);
		C[n].Dot = Dot;
		C[n].Seen = tr.flFraction >= 1.0f;
		n++;
	}
	return n;
}

// What the game library is told: the locks, as edicts
static void PushLocks(int idx, smartplayer_t &L)
{
	const rets_interface_t *pReTS = ReTS();
	edict_t *pUser = PlayerEdict(idx);
	if (!pReTS || !pUser)
		return;
	edict_t *Targets[MSSL_MAX];
	int n = 0;
	for (int i = 0; i < L.Set.Count; i++)
		if (edict_t *pEdict = EdictOf(L.Set.Lock[i]))
			Targets[n++] = pEdict;
	pReTS->SetSmartLocks(pUser, n, n ? Targets : NULL, L.Scale);
}

static void SendHide(int idx)
{
	edict_t *pUser = PlayerEdict(idx);
	if (s_MsgSmart <= 0 || !pUser || !MSImplant_ClientReads(pUser))
		return;
	MESSAGE_BEGIN(MSG_ONE, s_MsgSmart, NULL, pUser);
	WRITE_BYTE(SMART_OP_HIDE);
	MESSAGE_END();
}
static void SendShow(int idx, smartplayer_t &L)
{
	edict_t *pUser = PlayerEdict(idx);
	if (s_MsgSmart <= 0 || !pUser || !MSImplant_ClientReads(pUser))
		return;
	edict_t *Locks[MSSL_MAX];
	int n = 0;
	for (int i = 0; i < L.Set.Count; i++)
		if (edict_t *pEdict = EdictOf(L.Set.Lock[i]))
			Locks[n++] = pEdict;
	edict_t *pBuild = L.Set.Build ? EdictOf(L.Set.Build) : NULL;
	float Now = gpGlobals->time;
	MESSAGE_BEGIN(MSG_ONE, s_MsgSmart, NULL, pUser);
	WRITE_BYTE(SMART_OP_SHOW);
	WRITE_BYTE(n);
	WRITE_BYTE(max(0, min(255, (int)(L.Scale * 100.0f + 0.5f))));
	WRITE_BYTE(max(1, min(255, (int)(L.LockTime * 100.0f + 0.5f))));
	WRITE_SHORT(pBuild ? ENTINDEX(pBuild) : 0);
	WRITE_BYTE(pBuild ? (int)(MSSmart_Progress(L.Set, Now, L.LockTime) * 100.0f + 0.5f) : 0);
	for (int i = 0; i < n; i++)
		WRITE_SHORT(ENTINDEX(Locks[i]));
	MESSAGE_END();
	L.NextSend = Now + SMART_RESEND;
}

// The locks end: the game library and the client are told, the rule starts over
static void Clear(int idx, bool Tell)
{
	smartplayer_t &L = s_Link[idx];
	bool Had = L.Active;
	memset(&L.Set, 0, sizeof(L.Set));
	L.Active = false;
	L.NextLook = 0;
	if (Had && Tell)
	{
		PushLocks(idx, L);
		SendHide(idx);
	}
}

// A passive installed implant (implants_basic.cpp's MSImplant_Passive hands them over): true when it is the Smart Link
bool MSSmartLink_Passive(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, int Event)
{
	if (!pKind || stricmp(const_cast<msitemkind_t *>(pKind)->ImplantEffect.c_str(), "smartlink"))
		return false;
	if (!pPlayer || !pPlayer->edict())
		return true;
	int idx = ENTINDEX(pPlayer->edict());
	if (idx < 1 || idx > Slots())
		return true;
	smartplayer_t &L = s_Link[idx];
	if (Event == MSIMP_PASSIVE_OFF)
	{
		Clear(idx, true);
		memset(&L, 0, sizeof(L));
		return true;
	}
	if (L.pKind != pKind || L.Roll != Roll || L.UserId != GETPLAYERUSERID(pPlayer->edict()))
	{
		Clear(idx, true);
		memset(&L, 0, sizeof(L));
		L.pKind = pKind;
		L.Roll = Roll;
		L.UserId = GETPLAYERUSERID(pPlayer->edict());
		L.LockTime = MSImplant_SmartLockTime(pKind, Roll);
		L.Scale = MSImplant_SmartScale(pKind, Roll);
	}
	return true;
}

// Every frame (plugin.cpp's StartFrame)
void MSSmartLink_Think()
{
	float Now = gpGlobals->time;
	for (int idx = 1; idx <= Slots(); idx++)
	{
		smartplayer_t &L = s_Link[idx];
		if (!L.pKind)
			continue;
		edict_t *pEdict = PlayerEdict(idx);
		if (!pEdict || GETPLAYERUSERID(pEdict) != L.UserId)
		{
			memset(&L, 0, sizeof(L)); // gone: the game library clears a leaver's locks itself
			continue;
		}
		if (!Alive(pEdict) || MSHost_OutOfPlay(&pEdict->v) || !HoldsSmartGun(pEdict))
		{
			if (L.Active)
				Clear(idx, true);
			continue;
		}
		if (Now < L.NextLook && L.NextLook < Now + 1.0f)
		{
			if (Now >= L.NextSend && (L.Set.Count > 0 || L.Set.Build))
				SendShow(idx, L); // the client's stale timer
			continue;
		}
		L.NextLook = Now + MSSL_TICK;
		L.Active = true;
		msslcand_t C[SMART_CANDIDATES];
		int n = Candidates(idx, C);
		int Changed = MSSmart_Step(L.Set, Now, L.LockTime, C, n);
		if (Changed & MSSL_LOCKS_CHANGED)
			PushLocks(idx, L);
		if (Changed)
			SendShow(idx, L);
		else if (Now >= L.NextSend && (L.Set.Count > 0 || L.Set.Build))
			SendShow(idx, L);
	}
}

void MSSmartLink_MapStart()
{
	s_MsgSmart = REG_USER_MSG("MSSmart", -1);
	memset(s_Link, 0, sizeof(s_Link));
}
void MSSmartLink_MapEnd()
{
	memset(s_Link, 0, sizeof(s_Link));
}
