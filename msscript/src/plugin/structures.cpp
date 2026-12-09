// msscript: the turrets of a match (ts_matchmode's .turret) as monsters see them. Each standing turret has a stand-in here, as a
// player has: monsters see it, go for it and strike it, whichever side it belongs to, and what they do to it goes to the game's
// own object, where ts_matchmode counts the turret's health. The turret itself is the game's: it thinks and is touched there.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/Races.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

void *MSHost_Private(edict_t *pent);
void MSHost_Bind(edict_t *pEdict, CBaseEntity *pEnt);
void MSPlugin_Adopt(edict_t *pEdict); // tsgame.cpp: the stand-in goes when the game's object does
int MSPlugin_ObjectTakeDamage(edict_t *pEdict, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType);

// No members of its own: it is deleted as the CMSMonster it is (MSHost_EntityFreed)
class CMSStructure : public CMSMonster
{
public:
	bool IsStructure() { return true; }
	const char *DisplayName() { return "turret"; }
	BOOL IsAlive() { return pev && pev->takedamage != DAMAGE_NO && pev->health > 0; } // a wreck takes no damage
	int BloodColor() { return DONT_BLEED; }
	float TraceAttack(damage_t &Damage)
	{
		if (!IsAlive() || Damage.flDamage <= 0)
			return 0;
		AddMultiDamage(Damage.pAttacker ? Damage.pAttacker->pev : NULL, this, Damage.flDamage, Damage.iDamageType);
		return Damage.flDamage;
	}
	int TakeDamage(entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
	{
		return MSPlugin_ObjectTakeDamage(edict(), pevInflictor, pevAttacker, flDamage, bitsDamageType);
	}
	void Killed(entvars_t *pevAttacker, int iGib) {}
};

static float s_Next;
void MSStructures_MapStart() { s_Next = 0; }
void MSStructures_Think()
{
	if (!MSHost_Lurkers() || gpGlobals->time < s_Next)
		return;
	s_Next = gpGlobals->time + 0.5f;
	for (edict_t *p = FIND_ENTITY_BY_TARGETNAME(NULL, "tsm_turret"); !FNullEnt(p); p = FIND_ENTITY_BY_TARGETNAME(p, "tsm_turret"))
	{
		if (MSHost_Private(p) || !p->pvPrivateData || p->v.takedamage == DAMAGE_NO || ENTINDEX(p) >= MSHOST_MAX_ENTS)
			continue;
		CMSStructure *pTurret = new CMSStructure;
		MSHost_Bind(p, pTurret);
		MSPlugin_Adopt(p);
		strncpy(pTurret->m_Race, RACE_HUMAN, sizeof(pTurret->m_Race) - 1); // the players' race: whoever fights them fights it
		pTurret->m_Width = p->v.size.x;
		pTurret->m_Height = p->v.size.z;
	}
}
