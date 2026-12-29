// msscript: the game's gore (reTS, dlls/h9_gore.cpp) told of the adventure's monsters.
//
// The game decides by one rule for players, bots and monsters what a killing blow takes off. Here it is given what a monster's hit
// really does (after the weapon's bonus, the skills, a critical hit, the difficulty and the monster's takedmg), where, and what the
// monster bleeds. With a game library that has no gore, or the original TS, nothing happens.
//
// What a monster bleeds: a mutant is a monster with "mutant" in its script's name or in its own (a human's own does not count). One with
// toxic, acid or poison in either name bleeds green, and so does one whose script says "blood green" (a mutant that changes between fire
// and poison says it with the poison); every other mutant bleeds yellow, whatever its script says.
// A mech has mech in its script's name or in its own (monsters/boss_mech, the Spider Mech; not a mechanic, nor a human by its own name): the
// game is told nothing of it, so nothing comes off and nothing bleeds.
// A droid has droid, robo or _bot in either name: oil. The game takes parts off a machine of human shape
// more often (h9_gore_droid).
// For all others it is read from the script: "blood red|green|none", and a machine is what electricity harms more than other damage and
// poison not at all (takedmg lightning over 1, takedmg poison 0), unless it bleeds green or its race is demon: it gives sparks and oil.
// The small puff where a mutant or a machine is hit has the same colour, oil the palette's black. The engine's own puff takes its colour from the palette, which has no green:
// a game that shows the gore draws a green one itself, every other game gets the palette's yellow.
//
// For a script's writer, both optional, as setvar or const in the monster's script:
//   NPC_GORE        a number, times every chance that something comes off this monster: 0 never, 2 twice as often
//   NPC_GORE_BLOOD  red, green, yellow, oil or none, in place of all that
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Script.h"
#include "Global.h"
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

extern void *MSPlugin_GameFunction();
extern DLL_GLOBAL short g_sModelIndexBloodDrop, g_sModelIndexBloodSpray; // host/weapons_classic.cpp

// reTS dlls/h9_gore.h
#define H9GORE_API_VERSION 1
struct h9gore_victim_t
{
	edict_t *ent;
	float maxHealth, chance;
	int blood;
};
struct h9gore_api_t
{
	int version;
	int (*On)();
	void (*Blow)(const h9gore_victim_t *victim, edict_t *attacker, edict_t *inflictor, const float *point, const float *dir, int hitgroup, float damage, int bits);
	void (*Died)(const h9gore_victim_t *victim);
	void (*Spray)(const h9gore_victim_t *victim, const float *point, const float *dir, float damage);
	void (*Blast)(const float *at, float damage, float inner, float outer);
};
enum
{
	GORE_RED,
	GORE_GREEN,
	GORE_OIL,
	GORE_NONE,
	GORE_YELLOW,
	GORE_MECH // not the game's: it is never told
};

static const h9gore_api_t *Game()
{
	static bool s_Asked;
	static const h9gore_api_t *s_pGame;
	if (s_Asked)
		return s_pGame;
#ifdef _WIN32
	void *pAddress = MSPlugin_GameFunction();
	HMODULE hModule = NULL;
	if (!pAddress)
		return NULL;
	s_Asked = true;
	if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)pAddress, &hModule))
	{
		typedef const h9gore_api_t *(*getinterface_f)(int);
		getinterface_f pfn = (getinterface_f)GetProcAddress(hModule, "H9Gore_GetInterface");
		s_pGame = pfn ? pfn(H9GORE_API_VERSION) : NULL;
	}
	ALERT(at_console, "msscript: the game's gore: %s\n", s_pGame ? "found" : "this game library has none");
#endif
	return s_pGame;
}

// A script's variable, or NULL: a name that no script has set comes back as it is
static const char *ScriptVar(CMSMonster *pMonster, const char *pszName)
{
	const char *pszValue = pMonster->GetFirstScriptVar(pszName);
	return pszValue && pszValue[0] && strcmp(pszValue, pszName) ? pszValue : NULL;
}

// Whether a word is in a name, in any case; pszWord in small letters
static bool HasWord(const char *pszName, const char *pszWord)
{
	for (; pszName && *pszName; pszName++)
	{
		int i = 0;
		while (pszWord[i] && tolower((unsigned char)pszName[i]) == pszWord[i])
			i++;
		if (!pszWord[i])
			return true;
	}
	return false;
}

// A person: by his race, or in a player's model (the soldiers of a faction and the citizens say no race of their own)
static bool IsPerson(CMSMonster *pMonster)
{
	static const char *const Races[] = {"human", "hguard", "beloved"};
	for (int i = 0; i < ARRAYSIZE(Races); i++)
		if (!stricmp(pMonster->m_Race, Races[i]))
			return true;
	return pMonster->pev->model && HasWord(STRING(pMonster->pev->model), "models/player/");
}

// What its script's NPC_GORE_BLOOD or its being a mutant, a mech or a droid says, or -1
static int SetBlood(CMSMonster *pMonster)
{
	if (const char *pszBlood = ScriptVar(pMonster, "NPC_GORE_BLOOD"))
	{
		static const char *const Names[] = {"red", "green", "oil", "none", "yellow"}; // in the order of GORE_
		for (int i = 0; i < ARRAYSIZE(Names); i++)
			if (!stricmp(pszBlood, Names[i]))
				return i;
	}
	const char *pszScript = pMonster->m_ScriptName.c_str(), *pszName = pMonster->DisplayName();
	if (!HasWord(pszScript, "mutant") && (!HasWord(pszName, "mutant") || !stricmp(pMonster->m_Race, "human")))
	{
		if ((HasWord(pszScript, "mech") && !HasWord(pszScript, "mechanic")) || (HasWord(pszName, "mech") && !HasWord(pszName, "mechanic") && stricmp(pMonster->m_Race, "human")))
			return GORE_MECH;
		if (HasWord(pszScript, "droid") || HasWord(pszScript, "robo") || HasWord(pszScript, "_bot") || HasWord(pszName, "droid") || HasWord(pszName, "robo"))
			return GORE_OIL;
		// a script that says no colour leaves 0, which is neither red nor none and counted as green: a person's is red
		return pMonster->BloodColor() == 0 && IsPerson(pMonster) ? GORE_RED : -1;
	}
	static const char *const Toxic[] = {"toxic", "acid", "poison"};
	for (int i = 0; i < ARRAYSIZE(Toxic); i++)
		if (HasWord(pszScript, Toxic[i]) || HasWord(pszName, Toxic[i]))
			return GORE_GREEN;
	return pMonster->BloodColor() == BLOOD_COLOR_GREEN ? GORE_GREEN : GORE_YELLOW;
}

static int BloodOf(CMSMonster *pMonster)
{
	const int Set = SetBlood(pMonster);
	if (Set >= 0)
		return Set;
	const int Colour = pMonster->BloodColor();
	const bool Green = Colour != DONT_BLEED && Colour != BLOOD_COLOR_RED;
	if (!Green && pMonster->TakeDmgFactor("lightning") > pMonster->TakeDmgFactor(NULL) && pMonster->TakeDmgFactor("poison") <= 0 && stricmp(pMonster->m_Race, "demon"))
		return GORE_OIL;
	return Green ? GORE_GREEN : (Colour == DONT_BLEED ? GORE_NONE : GORE_RED);
}

static h9gore_victim_t Victim(CMSMonster *pMonster)
{
	const char *pszChance = ScriptVar(pMonster, "NPC_GORE");
	const float Chance = pszChance ? (float)atof(pszChance) : 1.0f;
	h9gore_victim_t v = {pMonster->edict(), (float)pMonster->MaxHP(), Chance > 0 ? Chance : 0.0f, BloodOf(pMonster)};
	return v;
}

// A hit that is about to be taken: flDamage is what it does. ptr and pDir NULL when no trace landed (a blast, an ability's burst)
void MSGore_Hit(CMSMonster *pMonster, entvars_t *pevInflictor, entvars_t *pevAttacker, TraceResult *ptr, const Vector *pDir, float flDamage, int bitsDamageType)
{
	const h9gore_api_t *pGame = Game();
	if (!pGame || !pGame->On() || !pMonster || flDamage <= 0)
		return;
	const h9gore_victim_t v = Victim(pMonster);
	if (v.blood == GORE_MECH)
		return;
	const float Point[3] = {ptr ? ptr->vecEndPos.x : 0, ptr ? ptr->vecEndPos.y : 0, ptr ? ptr->vecEndPos.z : 0};
	const float Dir[3] = {pDir ? pDir->x : 0, pDir ? pDir->y : 0, pDir ? pDir->z : 0};
	pGame->Blow(&v, pevAttacker ? pevAttacker->pContainingEntity : NULL, pevInflictor ? pevInflictor->pContainingEntity : NULL, ptr ? Point : NULL, pDir ? Dir : NULL,
		ptr ? ptr->iHitgroup : 0, flDamage, bitsDamageType);
}

// A blast of the plugin's own, before its blows: where it is, which they do not say, and the bodies on the ground near it
void MSGore_Blast(const Vector &At, float flDamage, float flInner, float flOuter)
{
	const h9gore_api_t *pGame = Game();
	const float Point[3] = {At.x, At.y, At.z};
	if (pGame && pGame->On())
		pGame->Blast(Point, flDamage, flInner, flOuter);
}

// As it dies (CMSMonster::Killed, once)
void MSGore_Died(CMSMonster *pMonster)
{
	const h9gore_api_t *pGame = Game();
	if (!pGame || !pGame->On() || !pMonster)
		return;
	const h9gore_victim_t v = Victim(pMonster);
	if (v.blood != GORE_MECH)
		pGame->Died(&v);
}

// The puff of a hit on a living monster whose blood is set above, or that is a machine; false: the engine's, in the script's colour
static bool Bleed(CMSMonster *pMonster, damage_t &Damage)
{
	const h9gore_api_t *pGame = Game();
	if (!pGame || !pGame->On() || pMonster->IsPlayer())
		return false;
	int Blood = SetBlood(pMonster);
	if (Blood < 0 && BloodOf(pMonster) == GORE_OIL)
		Blood = GORE_OIL;
	if (Blood < 0)
		return false;
	const Vector At = Damage.outTraceResult.vecEndPos;
	if (Blood == GORE_RED || Blood == GORE_YELLOW)
		SpawnBlood(At, Blood == GORE_RED ? BLOOD_COLOR_RED : BLOOD_COLOR_YELLOW, Damage.flDamage);
	if (Blood == GORE_OIL)
		SpawnBlood(At, 0, Damage.flDamage); // the palette's first colours: black to dark grey
	if (Blood != GORE_GREEN || !UTIL_ShouldShowBlood(BLOOD_COLOR_GREEN))
		return true;
	// a player's hit is told to the game as it lands (MSGore_Hit), and the green comes with that
	if (!Damage.pAttacker || !Damage.pAttacker->IsPlayer())
	{
		const h9gore_victim_t v = Victim(pMonster);
		const Vector Dir = (Damage.vecEnd - Damage.vecSrc).Normalize();
		const float Point[3] = {At.x, At.y, At.z}, Way[3] = {Dir.x, Dir.y, Dir.z};
		pGame->Spray(&v, Point, Way, Damage.flDamage);
	}
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (!pEdict || pEdict->free || !pEdict->pvPrivateData || (pEdict->v.flags & FL_FAKECLIENT) || !(pEdict->v.flags & FL_CLIENT) || (pEdict->v.origin - At).Length() > 2048)
			continue;
		const char *pszGore = H9UInfo_Get(g_engfuncs.pfnGetInfoKeyBuffer(pEdict), "_h9gore");
		if (pszGore && pszGore[0] >= '1')
			continue;
		MESSAGE_BEGIN(MSG_ONE_UNRELIABLE, SVC_TEMPENTITY, NULL, pEdict);
		WRITE_BYTE(TE_BLOODSPRITE);
		WRITE_COORD(At.x);
		WRITE_COORD(At.y);
		WRITE_COORD(At.z);
		WRITE_SHORT(g_sModelIndexBloodSpray);
		WRITE_SHORT(g_sModelIndexBloodDrop);
		WRITE_BYTE(BLOOD_COLOR_GREEN);
		WRITE_BYTE(min(max(3, (int)Damage.flDamage / 5), 16)); // as UTIL_BloodDrips
		MESSAGE_END();
	}
	return true;
}

extern bool (*g_pfnMSBleed)(CMSMonster *pMonster, damage_t &Damage); // msmonsterserver.cpp
static const bool s_Bleed = (g_pfnMSBleed = Bleed, true);
