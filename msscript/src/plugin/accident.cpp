// msscript: a stray blow at somebody peaceful (arp_h9_accident, a cvar of Apollo RP's ARP_H9Wanted; this file only reads it). A player's first light blow at a
// citizen, a trader or a guard who is not his foe does nothing: no harm, nobody fights him or runs from him for it, no bounty, and ARP_H9Wanted tells him
// (arp_h9_accident_told <player> <npc>). His next one at the same within ACC_AGAIN seconds counts, and all after it (accident_calc.h). An explosion counts at
// once, and so does more than arp_h9_accident_most damage. Monsters are no people: nothing of this is theirs.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "mshost.h"
#include "accident_calc.h"

bool MSGuards_Fights(CMSMonster *pMonster, int idx); // guards.cpp

struct accident_t
{
	EHANDLE Body;
	msaccident_t Rule;
};
static const int AC_KEPT = 8; // the last people he struck
static accident_t s_Struck[MAXPLAYERS + 1][AC_KEPT];

static float CvarNum(const char *pszName, float Default)
{
	cvar_t *pCvar = CVAR_GET_POINTER(pszName);
	return pCvar ? pCvar->value : Default;
}

void MSAccident_NewMap()
{
	for (auto &Of : s_Struck)
		for (accident_t &A : Of)
			A = accident_t();
}

bool MSAccident_LetBe(CMSMonster *pMonster, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
{
	if (!pMonster || !pevAttacker || !pevAttacker->pContainingEntity || !pMonster->pev->noise1 || (bitsDamageType & DMG_BLAST) || CvarNum("arp_h9_accident", 0) == 0 ||
		flDamage > CvarNum("arp_h9_accident_most", 60) || MSHost_Strategy())
		return false;
	const int idx = ENTINDEX(pevAttacker->pContainingEntity);
	if (idx < 1 || idx > MAXPLAYERS || idx > gpGlobals->maxClients || !FBitSet(pevAttacker->flags, FL_CLIENT) || FBitSet(pevAttacker->flags, FL_FAKECLIENT))
		return false;
	const char *pszMark = STRING(pMonster->pev->noise1);
	if (strcmp(pszMark, "ms_civ") && strcmp(pszMark, "ms_arp") && strcmp(pszMark, "ms_guard"))
		return false;
	if (MSGuards_Fights(pMonster, idx))
		return false;

	accident_t *pAt = &s_Struck[idx][0];
	for (accident_t &A : s_Struck[idx])
	{
		if ((CBaseEntity *)A.Body == pMonster)
		{
			pAt = &A;
			break;
		}
		if ((CBaseEntity *)pAt->Body && (!(CBaseEntity *)A.Body || A.Rule.At < pAt->Rule.At))
			pAt = &A; // a free place, else the one struck longest ago
	}
	if ((CBaseEntity *)pAt->Body != pMonster)
	{
		*pAt = accident_t();
		pAt->Body = pMonster;
	}
	bool First = false;
	const bool LetBe = MSAccident_LetBe(pAt->Rule, gpGlobals->time, First);
	if (First)
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_accident_told %d %d\n", idx, pMonster->entindex()));
	return LetBe;
}
