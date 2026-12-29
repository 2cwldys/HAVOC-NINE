// msscript: the interpreter's monsters inside TS's game.
//
// Each monster's edict carries a real TS object, an info_target (reTS: CPointEntity), so that everything TS does
// with what it hits (its bullets, blades, kung fu and thrown knives all call pHit->TraceAttack) lands on an
// object TS knows. That class's TraceAttack, TakeDamage and Killed are hooked in its vtable: for the interpreter's
// monsters, the hit is handed to Classic's damage (CMSMonster::TraceAttack with a damage_t, its TakeDamage); any
// other entity of that class goes on to TS's own function. The other way, a monster's hit on a TS player goes to
// TS's CBasePlayer::TakeDamage through the player's own vtable, so armor, death and scoring stay TS's.
//
// The slots are HAVOC 9's AMXX gamedata (addons/amxmodx/data/gamedata/common.games/virtual.games/ts/):
// offsets-rets.txt when the game's library exports ReTS_GetInterface, offsets-common.txt otherwise.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Script.h"
#include "Global.h"
#include "Stats/Stats.h"
#include "Stats/statdefs.h"
#include "shielding.h" // combat shielding
typedef int (*bladeon_f)();
typedef void (*bladeweight_f)(edict_t *pPlayer, float flTimes);
void MSEquip_SetBlade(bladeon_f pfnOn, bladeweight_f pfnWeight); // equip.cpp

void *MSPlugin_PatchSlot(void **pVTable, int Slot, void *pNew);
bool MSPlugin_ModuleIsReTS(const void *pAddress);
void *MSPlugin_ModuleFunction(const void *pAddress, const char *pszName);
void *MSHost_Private(edict_t *pent);
float MSEquip_Protection(CBasePlayer *pPlayer);
int MSEquip_HitSkill(CBasePlayer *pPlayer, int bitsDamageType);
void MSEquip_HitDamage(CBasePlayer *pPlayer, int bitsDamageType, float &flDamage);
bool MSEquip_CritRoll(CBasePlayer *pPlayer, int Skill, int bitsDamageType); // critical hits (equip.cpp, hitmath.h)
bool MSScanner_CritRoll(CBasePlayer *pBy, CBaseEntity *pVictim); // the Scanner Eye's extra chance on a marked target (implants_basic.cpp)
void MSEquip_CritLanded(CBasePlayer *pPlayer);
const char *MSEquip_HitElement(CBasePlayer *pPlayer, int bitsDamageType); // the weapon's element (Shock: lightning...)
float MSClassFx_DamageTaken(CBasePlayer *pPlayer);
float MSAbility_DamageTaken(CBasePlayer *pPlayer);										  // abilities.cpp: the Heavy's barrier
float MSAbility_HitDamage(CBasePlayer *pPlayer, CBaseEntity *pVictim, int bitsDamageType); // the Recon's precise shot
void MSAbility_Dealt(CBasePlayer *pPlayer, float flDealt);								  // the super's charge
float MSShield_Absorb(CBasePlayer *pPlayer, float Damage);								  // shield.h: what is left for the health
float MSDifficulty_DamageToPlayer();													  // difficulty.cpp: msscript_difficulty
float MSDifficulty_HitOnMonster(CMSMonster *pMonster);
void MSGore_Hit(CMSMonster *pMonster, entvars_t *pevInflictor, entvars_t *pevAttacker, TraceResult *ptr, const Vector *pDir, float flDamage, int bitsDamageType); // gore.cpp
#include "eventlog.h" // MSHitLog_: the player's own hits, told in the event log
#include "hitmath.h"  // CRIT_WEAPON_MULT

struct tsslots_t
{
	int TraceAttack, TakeDamage, Killed;
};
static const tsslots_t s_SlotsReTS = {21, 22, 24};	   // offsets-rets.txt: traceattack, takedamage, killed
static const tsslots_t s_SlotsOriginal = {19, 20, 22}; // offsets-common.txt
static tsslots_t s_Slots;
static bool s_Hooked;

// A vector passed by value as TS passes it (three floats on the stack)
struct tsvec_t
{
	float x, y, z;
};

const char *MSGunWord(const char *pszType, bool Gun); // msworld.cpp: a gun's pierce named "ballistic" in the hit log (the knife's stays pierce)

// TS's member functions, called and replaced as __fastcall with an unused second register: the same stack and
// "this" (in ecx) as __thiscall
typedef void(__fastcall *TraceAttack_f)(void *pThis, void *, entvars_t *pevAttacker, float flDamage, tsvec_t vecDir, TraceResult *ptr, int bitsDamageType);
typedef bool(__fastcall *TakeDamage_f)(void *pThis, void *, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType);
typedef void(__fastcall *Killed_f)(void *pThis, void *, entvars_t *pevAttacker, int iGib);
static TraceAttack_f s_TraceAttack;
static TakeDamage_f s_TakeDamage;
static Killed_f s_Killed;

// The TS object's entvars: CBaseEntity's first member, after the vtable
static entvars_t *TSPev(void *pThis) { return *(entvars_t **)((char *)pThis + sizeof(void *)); }

// The interpreter's monster on the edict of a TS object, or NULL when the object is an ordinary TS entity
static CMSMonster *OurMonster(void *pThis)
{
	entvars_t *pev = TSPev(pThis);
	if (!pev || !pev->pContainingEntity)
		return NULL;
	CBaseEntity *pEnt = (CBaseEntity *)MSHost_Private(pev->pContainingEntity);
	return (pEnt && pEnt->IsMSMonster() && !pEnt->IsPlayer()) ? (CMSMonster *)pEnt : NULL;
}

// Classic's names for kinds of damage, from TS's damage bits (monster scripts weigh hits by them: takedmg)
static const char *DamageTypeName(int bits)
{
	if (bits & DMG_BULLET)
		return "pierce";
	if (bits & DMG_SLASH)
		return "slash";
	if (bits & DMG_CLUB)
		return "blunt";
	if (bits & (DMG_BURN | DMG_SLOWBURN))
		return "fire";
	if (bits & DMG_BLAST)
		return "blunt";
	return "generic";
}

bool MSAccident_LetBe(CMSMonster *pMonster, entvars_t *pevAttacker, float flDamage, int bitsDamageType); // accident.cpp

// The kind of damage of a hit on one of ours: the element of the player's weapon that dealt it (MSEquip_HitElement:
// the Laser Rifle's lightning, the Mech rocket's fire), else TS's bits' (DamageTypeName)
static const char *HitType(CBaseEntity *pOurs, int bits)
{
	const char *pszElement = pOurs && pOurs->IsPlayer() ? MSEquip_HitElement((CBasePlayer *)pOurs, bits) : NULL;
	return pszElement ? pszElement : DamageTypeName(bits);
}

// The skill a TS weapon teaches when no wielded item says (MSEquip_HitSkill decides first: a gun item's class, a melee
// item's skill, kung fu's Martial Arts, a gun's class by its TS weapon), by the kind of damage TS reports: a bullet of no known
// gun trains Primaries, TS's knife slash (its only DMG_SLASH) Small Arms, a blunt blow Martial Arts. Explosions teach nothing
// (they come by TakeDamage, without a blow).
static int SkillOfTSDamage(int bits)
{
	if (bits & DMG_BULLET)
		return SKILL_PRIMARIES;
	if (bits & DMG_SLASH)
		return SKILL_SMALLARMS;
	if (bits & DMG_CLUB)
		return SKILL_MARTIALARTS;
	return -1;
}

// What Classic's DoDamage keeps of a player's blow on a monster (weapons_classic.cpp, "Store XP for Attack"): the
// damage done, by skill and part of the skill; the monster shares experience out by it when it dies (CMSMonster::Killed)
static void RecordExperience(CMSMonster *pVictim, CBaseEntity *pAttacker, int ExpStat, float flDamage)
{
	if (!pAttacker || !pAttacker->IsPlayer() || flDamage <= 0 || ExpStat < 0 || ExpStat >= SKILL_MAX_ATTACK)
		return;
	CBasePlayer *pPlayer = (CBasePlayer *)pAttacker;
	int idx = pPlayer->entindex() - 1;
	if (idx < 0 || idx >= (signed)pVictim->m_PlayerDamage.size())
		return;
	CStat *pStat = pPlayer->FindStat(ExpStat);
	int ExpProp = pStat ? RANDOM_LONG(0, pStat->m_SubStats.size() - 1) : 0;
	pVictim->m_PlayerDamage[idx].dmgInTotal += flDamage;
	if (ExpProp >= 0 && ExpProp < STATPROP_ALL_TOTAL)
		pVictim->m_PlayerDamage[idx].dmg[ExpStat][ExpProp] += flDamage;
}

// TS hits something: when it is one of ours, the hit is Classic's, as if a player's weapon had struck it
static void __fastcall Hook_TraceAttack(void *pThis, void *, entvars_t *pevAttacker, float flDamage, tsvec_t vecDir, TraceResult *ptr, int bitsDamageType)
{
	CMSMonster *pMonster = OurMonster(pThis);
	if (!pMonster)
	{
		s_TraceAttack(pThis, NULL, pevAttacker, flDamage, vecDir, ptr, bitsDamageType);
		return;
	}
	if (!pMonster->IsAlive() || !pMonster->pev->takedamage || flDamage <= 0)
		return;
	if (MSAccident_LetBe(pMonster, pevAttacker, flDamage, bitsDamageType)) // a stray blow at somebody peaceful (accident.cpp)
		return;

	Vector Dir(vecDir.x, vecDir.y, vecDir.z);
	CBaseEntity *pAttacker = pevAttacker ? CBaseEntity::Instance(pevAttacker) : NULL; // the TS player's stand-in

	// struck with a wielded item's stand-in: the item's damage by the character's skill (equip.cpp; TS has decided the hit,
	// so none misses)
	CBaseEntity *pOurs = pevAttacker && pevAttacker->pContainingEntity ? (CBaseEntity *)MSHost_Private(pevAttacker->pContainingEntity) : NULL;
	CBasePlayer *pBy = pOurs && pOurs->IsPlayer() ? (CBasePlayer *)pOurs : NULL;
	float TSDamage = flDamage;
	if (pBy)
	{
		MSEquip_HitDamage(pBy, bitsDamageType, flDamage);
		flDamage *= MSAbility_HitDamage(pBy, pMonster, bitsDamageType);
	}
	flDamage *= MSDifficulty_HitOnMonster(pMonster); // the monster's health by the difficulty (difficulty.cpp)
	// the skill this blow teaches: kung fu's, or the wielded item's when it was fired or struck with it; else the TS weapon's kind
	int ItemSkill = pBy ? MSEquip_HitSkill(pBy, bitsDamageType) : -1;
	int ExpStat = ItemSkill >= 0 ? ItemSkill : SkillOfTSDamage(bitsDamageType);
	// a critical hit, by that skill (hitmath.h): before the monster's takedmg weighs the element, so a crit Shock hit on a
	// robot is 1.5 x 1.5. An explosion (DMG_BLAST) teaches nothing and never crits
	bool Crit = pBy && MSEquip_CritRoll(pBy, ExpStat, bitsDamageType);
	if (!Crit && pBy && ExpStat >= 0 && !(bitsDamageType & DMG_BLAST))
		Crit = MSScanner_CritRoll(pBy, pMonster); // the Scanner Eye: marked targets crit a little more
	if (Crit)
		flDamage *= CRIT_WEAPON_MULT;

	damage_t Damage;
	Damage.pAttacker = Damage.pInflictor = pAttacker;
	Damage.vecEnd = ptr->vecEndPos;
	Damage.vecSrc = ptr->vecEndPos - Dir * 32;
	Damage.flOriginalDamage = Damage.flDamage = flDamage;
	Damage.iDamageType = bitsDamageType;
	Damage.sDamageType = HitType(pOurs, bitsDamageType); // its element: CMSMonster::TraceAttack weighs it by takedmg
	Damage.iHitGroup = ptr->iHitgroup;
	Damage.AccuracyRoll = 100; // TS has already decided the hit: no parry takes it back
	Damage.flHitPercentage = 100;
	Damage.AttackHit = true;
	Damage.outTraceResult = *ptr;
	Damage.ExpStat = ExpStat;
	Damage.ExpProp = -1;							  // a part of it at random, as Classic's DoDamage chooses
	g_vecAttackDir = Dir;

	ClearMultiDamage();
	float flDealt = pMonster->TraceAttack(Damage);
	RecordExperience(pMonster, pAttacker, Damage.ExpStat, flDealt);
	if (pBy)
	{
		MSAbility_Dealt(pBy, flDealt);
		if (flDealt > 0)
			MSEquip_CritLanded(pBy); // the roll settled by the first of its hits that got through: a crit heard, or the chance built up
		// the player's line in the event log, summed with the next hits; told now when this blow kills, before the death's own line
		MSHitLog_Hit(pBy, pMonster, flDealt, MSGunWord(Damage.sDamageType.c_str(), (bitsDamageType & DMG_BULLET) != 0), Crit);
		if (flDealt >= pMonster->pev->health)
			MSHitLog_Flush(pMonster);
	}
	float HPBefore = pMonster->pev->health;
	MSGore_Hit(pMonster, pevAttacker, pevAttacker, ptr, &Dir, flDealt, bitsDamageType);
	ApplyMultiDamage(pevAttacker, pevAttacker);
	ALERT(at_console, "msscript: %s hit by %s for %.0f (TS's %.0f, %s%s): hp %.0f -> %.0f\n", pMonster->DisplayName(), pevAttacker ? STRING(pevAttacker->netname) : "?", flDamage, TSDamage,
		Damage.sDamageType.c_str(), Crit ? ", critical" : "", HPBefore, pMonster->pev->health);
}

// Damage that skips TraceAttack (TS's grenades and explosions: RadiusDamage)
static bool __fastcall Hook_TakeDamage(void *pThis, void *, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
{
	CMSMonster *pMonster = OurMonster(pThis);
	if (!pMonster)
		return s_TakeDamage(pThis, NULL, pevInflictor, pevAttacker, flDamage, bitsDamageType);
	if (!pMonster->IsAlive() || !pMonster->pev->takedamage)
		return false;
	if (MSAccident_LetBe(pMonster, pevAttacker, flDamage, bitsDamageType))
		return false;
	flDamage *= MSDifficulty_HitOnMonster(pMonster); // the monster's health by the difficulty (difficulty.cpp)
	// its kind, weighed by the monster's takedmg as a blow's is (Classic's TakeDamage does not weigh it: TraceAttack does)
	CBaseEntity *pOurs = pevAttacker && pevAttacker->pContainingEntity ? (CBaseEntity *)MSHost_Private(pevAttacker->pContainingEntity) : NULL;
	const char *pszType = HitType(pOurs, bitsDamageType);
	flDamage *= pMonster->TakeDmgFactor(pszType);
	ALERT(at_console, "msscript: %s takes %.0f of TS's damage (bits %d, %s)\n", pMonster->DisplayName(), flDamage, bitsDamageType, pszType);
	// a player's grenade or explosion: the player's line in the event log, as a hit (summed; told now when it kills)
	if (pOurs && pOurs->IsPlayer() && flDamage > 0)
	{
		MSHitLog_Hit((CBasePlayer *)pOurs, pMonster, flDamage < pMonster->pev->health ? flDamage : pMonster->pev->health, pszType);
		if (flDamage >= pMonster->pev->health)
			MSHitLog_Flush(pMonster);
	}
	MSGore_Hit(pMonster, pevInflictor, pevAttacker, NULL, NULL, flDamage, bitsDamageType);
	return pMonster->TakeDamage(pevInflictor, pevAttacker, flDamage, bitsDamageType) != 0;
}

// A test (msscript_element hit): a TS hit on one of ours as TS deals it, through the TS object's own TraceAttack (the
// hook above, with all it weighs: the weapon in hand, its element, takedmg). False when the monster is none of ours
bool MSTSGame_TestHit(edict_t *pMonster, edict_t *pAttacker, float flDamage, int bitsDamageType)
{
	if (!s_Hooked || !pMonster || !pMonster->pvPrivateData || !pAttacker || !OurMonster(pMonster->pvPrivateData))
		return false;
	TraceAttack_f pfnTraceAttack = (TraceAttack_f)(*(void ***)pMonster->pvPrivateData)[s_Slots.TraceAttack];
	Vector Dir = (pMonster->v.origin - pAttacker->v.origin).Normalize();
	tsvec_t vecDir = {Dir.x, Dir.y, Dir.z};
	TraceResult tr;
	memset(&tr, 0, sizeof(tr));
	tr.flFraction = 0.5f;
	tr.vecEndPos = pMonster->v.origin;
	tr.pHit = pMonster;
	tr.iHitgroup = 0;
	pfnTraceAttack(pMonster->pvPrivateData, NULL, &pAttacker->v, flDamage, vecDir, &tr, bitsDamageType);
	return true;
}

// Damage the plugin deals by itself on one of ours (an ability's blast, a perk's burst: abilities.cpp, equip.cpp), as a
// hit of Classic's type pszType: the monster's takedmg weighs it (CMSMonster::TakeDmgFactor), the player's hit log tells
// it (told now when it kills, before the death's own line), and the monster takes it (its TakeDamage: no blow, so no
// parry and no script's game_damaged). The damage weighed
float MSHost_TypedDamage(CBasePlayer *pBy, CMSMonster *pMonster, float flDamage, int bitsDamageType, const char *pszType)
{
	if (!pMonster || !pMonster->IsAlive() || !pMonster->pev->takedamage)
		return 0;
	float Factor = pMonster->TakeDmgFactor(pszType);
	float Dmg = flDamage * Factor, HPBefore = pMonster->pev->health;
	if (pBy && Dmg > 0)
	{
		MSHitLog_Hit(pBy, pMonster, Dmg < HPBefore ? Dmg : HPBefore, pszType);
		if (Dmg >= HPBefore)
			MSHitLog_Flush(pMonster);
	}
	MSGore_Hit(pMonster, pBy ? pBy->pev : NULL, pBy ? pBy->pev : NULL, NULL, NULL, Dmg, bitsDamageType);
	pMonster->TakeDamage(pBy ? pBy->pev : NULL, pBy ? pBy->pev : NULL, Dmg, bitsDamageType);
	ALERT(at_console, "msscript: %s takes %.0f %s (%.0f x %.2f) from %s: hp %.0f -> %.0f\n", pMonster->DisplayName(), Dmg, pszType ? pszType : "generic", flDamage,
		Factor, pBy ? STRING(pBy->pev->netname) : "?", HPBefore, pMonster->pev->health);
	return Dmg;
}

// TS never kills one of ours itself (that would remove the edict under the monster): Classic's monster dies its own way
static void __fastcall Hook_Killed(void *pThis, void *, entvars_t *pevAttacker, int iGib)
{
	CMSMonster *pMonster = OurMonster(pThis);
	if (!pMonster)
		s_Killed(pThis, NULL, pevAttacker, iGib);
}

static void HookClass(void *pObject)
{
	void **pVTable = *(void ***)pObject;
	s_Slots = MSPlugin_ModuleIsReTS(pVTable) ? s_SlotsReTS : s_SlotsOriginal;
	s_TraceAttack = (TraceAttack_f)MSPlugin_PatchSlot(pVTable, s_Slots.TraceAttack, (void *)&Hook_TraceAttack);
	s_TakeDamage = (TakeDamage_f)MSPlugin_PatchSlot(pVTable, s_Slots.TakeDamage, (void *)&Hook_TakeDamage);
	s_Killed = (Killed_f)MSPlugin_PatchSlot(pVTable, s_Slots.Killed, (void *)&Hook_Killed);
	s_Hooked = s_TraceAttack && s_TakeDamage && s_Killed;
	// combat shielding (host/shielding.cpp): the game's library counts its points (reTS dlls/h9_shielding.cpp); one without it has no such functions
	MSShielding_SetReader((shieldabsorb_f)MSPlugin_ModuleFunction(pVTable, "H9Shielding_Absorb"), (shieldpoints_f)MSPlugin_ModuleFunction(pVTable, "H9Shielding_Points"));
	// the katana's guard and the clubs' and machetes' stamina (reTS dlls/h9_blade.cpp)
	MSBlade_SetReader((bladestops_f)MSPlugin_ModuleFunction(pVTable, "H9Blade_Leaves"));
	MSEquip_SetBlade((bladeon_f)MSPlugin_ModuleFunction(pVTable, "H9Blade_On"), (bladeweight_f)MSPlugin_ModuleFunction(pVTable, "H9Blade_Weight"));
	ALERT(at_console, "msscript: TS's info_target hooked (%s slots %d %d %d)%s%s\n", s_Slots.TraceAttack == s_SlotsReTS.TraceAttack ? "reTS" : "original TS",
		s_Slots.TraceAttack, s_Slots.TakeDamage, s_Slots.Killed, s_Hooked ? "" : ": FAILED", MSPlugin_ModuleFunction(pVTable, "H9Blade_Leaves") ? ", katana guard" : "");
}

// The TS object each monster's edict was given, to tell a freed and reused edict from ours
static void *s_TSObject[MSHOST_MAX_ENTS];

edict_t *MSHost_GameEntity()
{
	edict_t *pEdict = CREATE_NAMED_ENTITY(ALLOC_STRING("info_target"));
	if (FNullEnt(pEdict) || !pEdict->pvPrivateData)
		return NULL;
	if (!s_Hooked)
		HookClass(pEdict->pvPrivateData);
	int idx = ENTINDEX(pEdict);
	if (idx > 0 && idx < MSHOST_MAX_ENTS)
		s_TSObject[idx] = pEdict->pvPrivateData;
	return pEdict;
}

// A thing of the game's that monsters go for (structures.cpp): its stand-in goes when the engine frees the edict, and what a
// monster does to it is the game's object's own TakeDamage
void MSPlugin_Adopt(edict_t *pEdict)
{
	s_TSObject[ENTINDEX(pEdict)] = pEdict->pvPrivateData;
}
int MSPlugin_ObjectTakeDamage(edict_t *pEdict, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
{
	if (!s_Hooked || !pEdict || !pEdict->pvPrivateData || flDamage <= 0)
		return 0;
	TakeDamage_f pfnTakeDamage = (TakeDamage_f)(*(void ***)pEdict->pvPrivateData)[s_Slots.TakeDamage];
	float HPBefore = pEdict->v.health;
	if (!pevInflictor)
		pevInflictor = pevAttacker;
	bool Took = pfnTakeDamage(pEdict->pvPrivateData, NULL, pevInflictor, pevAttacker, flDamage, bitsDamageType);
	CBaseEntity *pAttacker = pevAttacker ? (CBaseEntity *)MSHost_Private(pevAttacker->pContainingEntity) : NULL;
	ALERT(at_console, "msscript: %s hits a turret for %.0f: hp %.0f -> %.0f\n", pAttacker ? pAttacker->DisplayName() : "?", flDamage, HPBefore, pEdict->v.health);
	return Took ? 1 : 0;
}

// The interpreter's monsters whose edicts the engine has freed (or freed and given to something else) lose their objects
void MSPlugin_CheckFreed(bool All)
{
	for (int i = gpGlobals->maxClients + 1; i < MSHOST_MAX_ENTS && i < gpGlobals->maxEntities; i++)
	{
		if (!s_TSObject[i])
			continue;
		edict_t *pEdict = INDEXENT(i);
		if (All || !pEdict || pEdict->free || pEdict->pvPrivateData != s_TSObject[i])
		{
			s_TSObject[i] = NULL;
			if (pEdict)
				MSHost_EntityFreed(pEdict);
		}
	}
}
void MSPlugin_EdictFreed(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx <= gpGlobals->maxClients || idx >= MSHOST_MAX_ENTS || !s_TSObject[idx])
		return;
	s_TSObject[idx] = NULL;
	MSHost_EntityFreed(pEdict);
}

// A monster hits a TS player: TS's own CBasePlayer::TakeDamage, in the player's vtable
// What one player does to another: without the cuts that are meant for a monster's blow
int MSHost_PlayerHurt(edict_t *pPlayer, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
{
	if (!s_Hooked || !pPlayer || !pPlayer->pvPrivateData)
		return 0;
	void **pVTable = *(void ***)pPlayer->pvPrivateData;
	TakeDamage_f pfnTakeDamage = (TakeDamage_f)pVTable[s_Slots.TakeDamage];
	return pfnTakeDamage(pPlayer->pvPrivateData, NULL, pevInflictor, pevAttacker, flDamage, bitsDamageType) ? 1 : 0;
}

// Whether a blow is a player's or a bot's: he struck it, or what he owns did (a grenade, a turret)
static bool ByPlayer(entvars_t *pevAttacker)
{
	if (!pevAttacker || !pevAttacker->pContainingEntity)
		return false;
	edict_t *pWho = pevAttacker->pContainingEntity;
	if (ENTINDEX(pWho) > gpGlobals->maxClients && pevAttacker->owner)
		pWho = pevAttacker->owner;
	int idx = ENTINDEX(pWho);
	return idx >= 1 && idx <= gpGlobals->maxClients;
}

// The server's h9_pvp_plain (reTS game.cpp, default 1): a player's or a bot's blow on a player is TS's own. A game library without it counts as 1
static bool PvpPlain()
{
	cvar_t *pCvar = CVAR_GET_POINTER("h9_pvp_plain");
	return !pCvar || pCvar->value != 0;
}

int MSHost_PlayerTakeDamage(edict_t *pPlayer, entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
{
	if (!s_Hooked || !pPlayer || !pPlayer->pvPrivateData)
		return 0;
	void **pVTable = *(void ***)pPlayer->pvPrivateData;
	TakeDamage_f pfnTakeDamage = (TakeDamage_f)pVTable[s_Slots.TakeDamage];
	// a player's or a bot's blow goes to TS as it is: the cuts below are for a monster's (TS's TakeDamage still gives the combat shielding its part)
	if (ByPlayer(pevAttacker) && PvpPlain())
		return pfnTakeDamage(pPlayer->pvPrivateData, NULL, pevInflictor, pevAttacker, flDamage, bitsDamageType) ? 1 : 0;
	// the character's armour takes its part of a monster's blow first (src/plugin/equip.cpp)
	CBaseEntity *pVictim = (CBaseEntity *)MSHost_Private(pPlayer);
	flDamage *= MSDifficulty_DamageToPlayer(); // the difficulty's part first (difficulty.cpp), then the cuts below
	// combat shielding stands before all of them. Something is left only when the blow broke it, so TS's TakeDamage finds none on
	if (flDamage > 0)
	{
		flDamage = MSShielding_Take(pPlayer, pevInflictor, pevAttacker, flDamage, bitsDamageType);
		if (flDamage <= 0)
			return 1;
	}
	float Protection = pVictim && pVictim->IsPlayer() && MSHost_Adventure() ? MSEquip_Protection((CBasePlayer *)pVictim) : 0;
	flDamage *= 1 - Protection;
	// then the class's part (classplay.cpp: the Heavy's)
	if (pVictim && pVictim->IsPlayer())
	{
		flDamage *= MSClassFx_DamageTaken((CBasePlayer *)pVictim);
		flDamage *= MSAbility_DamageTaken((CBasePlayer *)pVictim);
	}
	// last the shield (shield.cpp): only what goes past it reaches TS; a blow it takes whole never does
	float flBlow = flDamage;
	if (pVictim && pVictim->IsPlayer())
		flDamage = MSShield_Absorb((CBasePlayer *)pVictim, flDamage);
	if (flBlow > 0 && flDamage <= 0)
	{
		ALERT(at_console, "msscript: %s's shield takes %.0f\n", STRING(pPlayer->v.netname), flBlow);
		return 1;
	}
	float HPBefore = pPlayer->v.health;
	bool Took = pfnTakeDamage(pPlayer->pvPrivateData, NULL, pevInflictor, pevAttacker, flDamage, bitsDamageType);
	CBaseEntity *pAttacker = pevAttacker ? (CBaseEntity *)MSHost_Private(pevAttacker->pContainingEntity) : NULL;
	ALERT(at_console, "msscript: %s hits %s for %.0f%s: hp %.0f -> %.0f%s\n", pAttacker ? pAttacker->DisplayName() : "?", STRING(pPlayer->v.netname), flDamage,
		Protection > 0 ? UTIL_VarArgs(" (armour %.0f%%)", Protection * 100) : "", HPBefore, pPlayer->v.health, Took ? "" : " (TS refused it)");
	return Took ? 1 : 0;
}
