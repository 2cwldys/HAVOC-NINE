// msscript: combat shielding, as the monsters and their scripts meet it (shielding.h).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "shielding.h"

static shieldabsorb_f s_pfnAbsorb;
static shieldpoints_f s_pfnPoints;
void MSShielding_SetReader(shieldabsorb_f pfnAbsorb, shieldpoints_f pfnPoints)
{
	s_pfnAbsorb = pfnAbsorb;
	s_pfnPoints = pfnPoints;
}

static bladestops_f s_pfnStops;
void MSBlade_SetReader(bladestops_f pfnStops) { s_pfnStops = pfnStops; }
static float (*s_pfnShare)(CBaseEntity *pPlayer);
void MSBlade_SetSkill(float (*pfnShare)(CBaseEntity *pPlayer)) { s_pfnShare = pfnShare; }

bool MSBlow_IsMelee(CBaseEntity *pAttacker, damage_t &Damage)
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

bool MSBlade_Stops(CBaseEntity *pVictim, CBaseEntity *pAttacker, float &flDamage)
{
	if (!s_pfnStops || !pVictim || !pAttacker || !pVictim->IsPlayer() || pAttacker->IsPlayer() || flDamage <= 0)
		return false;
	float Share = s_pfnShare ? s_pfnShare(pVictim) : 1.0f; // of its weight on his stamina, not of what gets through
	float Left = s_pfnStops(pVictim->edict(), pAttacker->edict(), flDamage * Share);
	flDamage = Left / Share;
	return Left <= 0;
}

// The last blow at each player that was taken whole, and whose it was
struct shieldblow_t
{
	float Time;
	edict_t *pAttacker, *pInflictor;
};
static shieldblow_t s_Blow[129]; // by player (TS takes up to 128)

static int PlayerIndex(CBaseEntity *pEntity)
{
	int idx = pEntity && pEntity->IsPlayer() ? pEntity->entindex() : 0;
	return idx > 0 && idx < ARRAYSIZE(s_Blow) ? idx : 0;
}

bool MSShielding_On(CBaseEntity *pEntity)
{
	return s_pfnPoints && PlayerIndex(pEntity) && s_pfnPoints(pEntity->edict()) > 0;
}

float MSShielding_Take(edict_t *pPlayer, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
{
	int idx = ENTINDEX(pPlayer);
	if (!s_pfnAbsorb || flDamage <= 0 || idx < 1 || idx >= ARRAYSIZE(s_Blow))
		return flDamage;
	shieldblow_t &Blow = s_Blow[idx];
	Blow.pAttacker = Blow.pInflictor = NULL;
	float flLeft = s_pfnAbsorb(pPlayer, pevInflictor, pevAttacker, flDamage, bitsDamageType);
	if (flLeft > 0)
		return flLeft;
	Blow.Time = gpGlobals->time;
	Blow.pAttacker = pevAttacker ? pevAttacker->pContainingEntity : NULL;
	Blow.pInflictor = pevInflictor ? pevInflictor->pContainingEntity : NULL;
	ALERT(at_console, "msscript: %s's combat shielding takes %.0f\n", STRING(pPlayer->v.netname), flDamage);
	return 0;
}

bool MSShielding_Took(CBaseEntity *pVictim, CBaseEntity *pBy)
{
	int idx = PlayerIndex(pVictim);
	if (!idx || !pBy)
		return false;
	shieldblow_t &Blow = s_Blow[idx];
	return Blow.Time == gpGlobals->time && (Blow.pAttacker == pBy->edict() || Blow.pInflictor == pBy->edict());
}

float MSShielding_Loss(CBaseEntity *pVictim, CBaseEntity *pBy, float flLoss)
{
	if (flLoss <= 0 || !MSShielding_On(pVictim))
		return flLoss;
	entvars_t *pevBy = pBy ? pBy->pev : VARS(INDEXENT(0));
	return MSShielding_Take(pVictim->edict(), pevBy, pevBy, flLoss, DMG_GENERIC);
}

// None left at all is a death the script asks for, not damage
float MSShielding_Health(CBaseEntity *pVictim, float flWanted)
{
	float flHas = pVictim->pev->health;
	if (flWanted <= 0 || flWanted >= flHas)
		return flWanted;
	return flHas - MSShielding_Loss(pVictim, NULL, flHas - flWanted);
}
