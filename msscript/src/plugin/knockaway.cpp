// msscript: a mutant's blow may knock the weapon out of a player's hands. Only a blow of its own body counts: not what it
// throws or spits, not a blast, not poison or fire that goes on burning. The bare hands, the briefcase and a Mech's weapons
// stay. The weapon flies away from the mutant and lies on the ground as one that a melee blow took (it glows for its owner): on
// Apollo RP's maps anybody may take it, on adventure maps it is its owner's and comes back by itself (equip.cpp).
//
//   msscript_knockaway <percent>       (default 2) the chance of each blow that lands; 0: never
//   msscript_knockaway_gap <seconds>   (default 60) a player loses a weapon this way at most once in that time
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h"
#include "shielding.h"

edict_t *MSEquip_KnockAway(CBasePlayer *pPlayer); // equip.cpp
extern void (*g_pfnMSPlayerStruck)(CBasePlayer *pPlayer, CBaseEntity *pAttacker, damage_t &Damage); // host/msworld.cpp

static cvar_t s_Chance = {"msscript_knockaway", "2", FCVAR_SERVER};
static cvar_t s_Gap = {"msscript_knockaway_gap", "60", FCVAR_SERVER};
static float s_Last[MAXPLAYERS + 1];

// The mutants are the monsters whose script is one (monsters/<name>_mutant..., and monsters/zombie, the Mutant)
static bool IsMutant(CMSMonster *pMonster)
{
	const char *pszScript = pMonster->m_ScriptName.c_str();
	return pszScript && (strstr(pszScript, "_mutant") || !strcmp(pszScript, "monsters/zombie"));
}

static bool IsMelee(CBaseEntity *pAttacker, damage_t &Damage)
{
	if (Damage.pInflictor && Damage.pInflictor != pAttacker)
		return false; // thrown or spat
	if (Damage.flRange <= 0 || Damage.flAOERange > 0 || FBitSet(Damage.iDamageType, DMG_DIRECT))
		return false; // a bullet, a blast, or harm that goes on
	static const char *const Kinds[] = {"slash", "blunt", "pierce", "generic"};
	for (int i = 0; i < ARRAYSIZE(Kinds); i++)
		if (!stricmp(Damage.sDamageType.c_str(), Kinds[i]))
			return true;
	return false;
}

static void Struck(CBasePlayer *pPlayer, CBaseEntity *pAttacker, damage_t &Damage)
{
	float Chance = CVAR_GET_FLOAT(s_Chance.name);
	int idx = pPlayer->entindex();
	if (Chance <= 0 || !Damage.AttackHit || Damage.flDamage <= 0 || !pAttacker || pAttacker->IsPlayer() || !pAttacker->IsMSMonster() || idx < 1 || idx > MAXPLAYERS)
		return;
	if (MSShielding_Took(pPlayer, pAttacker))
		return; // his combat shielding took the blow: it never came to his hands
	if (!IsMutant((CMSMonster *)pAttacker) || !IsMelee(pAttacker, Damage) || pPlayer->pev->health <= 0 || pPlayer->pev->deadflag != DEAD_NO)
		return;
	if (s_Last[idx] > gpGlobals->time) // a new map's clock
		s_Last[idx] = 0;
	if (s_Last[idx] > 0 && gpGlobals->time < s_Last[idx] + CVAR_GET_FLOAT(s_Gap.name))
		return;
	if (RANDOM_FLOAT(0, 100) >= Chance)
		return;
	edict_t *pGun = MSEquip_KnockAway(pPlayer);
	if (!pGun)
		return;
	s_Last[idx] = gpGlobals->time;
	Vector Away = pPlayer->pev->origin - pAttacker->pev->origin;
	Away.z = 0;
	Away = Away.Length() > 1 ? Away.Normalize() : Vector(1, 0, 0);
	Vector Side(-Away.y, Away.x, 0);
	pGun->v.velocity = Away * RANDOM_FLOAT(90, 150) + Side * RANDOM_FLOAT(-110, 110) + Vector(0, 0, RANDOM_FLOAT(120, 180));
	ALERT(at_console, "msscript: %s knocks the weapon out of %s's hands\n", pAttacker->DisplayName(), STRING(pPlayer->pev->netname));
	pPlayer->SendEventMsg(HUDEVENT_ATTACKED, UTIL_VarArgs("%s knocks the weapon out of your hands!", pAttacker->DisplayName()));
}

void MSKnock_Register() // plugin.cpp
{
	CVAR_REGISTER(&s_Chance);
	CVAR_REGISTER(&s_Gap);
	g_pfnMSPlayerStruck = Struck;
}
