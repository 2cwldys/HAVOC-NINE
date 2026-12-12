// msscript: the adventure's classes, from HAVOC 9's own setting (its match mode's tsm_classN lines,
// H9XASH/presets/ts_matchmode.*.cfg): one table, so the balance is one file's numbers (classes.cpp). Host-free: the harness
// and the plugin share it; what the numbers do in TS is the plugin's (src/plugin/classplay.cpp).
#pragma once

enum
{
	MSCLASS_NONE = -1,
	MSCLASS_HEAVY,
	MSCLASS_RECON,
	MSCLASS_ENGINEER,
	MSCLASSES
};

#define MSCLASS_LOOKS 12 // the most armour looks a class has a model for
#define MSCLASS_KIT 6	  // the most items a new character of the class starts with, and the NULL that ends them

// One armour look of a class: the ARMOR_LOOK an armour's script names, and the player model it gives the class
struct msclasslook_t
{
	const char *Look, *Model;
};

struct msclass_t
{
	const char *Id;	  // as saved in the character (lower case, never renamed: old saves name it)
	const char *Name; // as shown
	const char *Desc; // one line for the creation window
	// What the class changes, all server-side and on adventure maps only (classplay.cpp)
	float MaxHealth;	  // health at each life's start, and the most any heal gives back
	float DamageTaken;	  // a monster's blow is multiplied by this, after the armour's part
	float Speed;		  // TS's move speed for the loadout (GetSpeedBySlots) is multiplied by this
	float GunDamage;	  // a bullet's damage on a monster is multiplied by this
	float RegenDelay;	  // seconds unhurt before the class's own regeneration begins (0: none)
	float RegenPerSecond; // health a second it then gives back
	float AuraRadius;	  // living players this close to a living one of the class are healed (0: none)
	float AuraPerSecond;  // health a second the aura gives each of them, the class's player too
	// The class's abilities, a later task: the grenade, the class ability and the super each named by an id the
	// abilities' code will look up. Empty until then
	const char *Grenade, *Ability, *Super;
	// How it looks, as Classic's and the genre's: by the armour worn, never chosen. Each a models/player/<name>/<name>.mdl
	// present in HAVOC 9's game
	const char *Bare;					// nothing worn
	const char *Armoured;				// armour whose ARMOR_LOOK the class has no model for (or that names none)
	msclasslook_t Looks[MSCLASS_LOOKS]; // an ARMOR_LOOK's model; {NULL} ends it
	const char *Kit[MSCLASS_KIT];		// item scripts given to a new character and equipped (or worn); NULL ends it
};
extern const msclass_t g_MSClasses[MSCLASSES];

// Whether characters have classes (the plugin's cvar msscript_classes, off by default; the harness has them). Off: every
// character is a plain one (MSCLASS_NONE everywhere) with the look of its gender; a class a character was saved with
// stays in its save and counts again once they are on
extern bool g_MSClassesOn;
int MSClass_ById(const char *pszId); // MSCLASS_NONE when none is called that
#define MSCLASS_BASES 2 // the plain models a gender has: male proletarian_healthy, proletarian; female prole_fem, prole_bfem
const char *MSClass_PlainModel(int Gender, int Base = 0); // a plain character's player model, by gender_e and base look (0 or 1)
const char *const *MSClass_Kit(int Class);		  // a class's starting items, or a plain character's; NULL ends them
// The class a character carries: kept as one of its quests (h9_class), which Classic's character file already saves
// and an older save simply lacks
struct quest_t;
template <class T> class mslist;
int MSClass_FromQuests(mslist<quest_t> &Quests);
class CBasePlayer;
int MSClass_Of(CBasePlayer *pPlayer);
const char *MSClass_Model(CBasePlayer *pPlayer); // the class's model for the armour worn; classes off: the plain one; else ""
void MSClass_Set(CBasePlayer *pPlayer, int Class);
// The base look chosen as the character was made (MSClass_PlainModel's Base): a quest (H9BASE); a character made before the choice has none, 0
int MSClass_BaseFromQuests(mslist<quest_t> &Quests);
int MSClass_BaseOf(CBasePlayer *pPlayer);
void MSClass_SetBase(CBasePlayer *pPlayer, int Base);
// Whether the character's weapon slots were filled from its class kit (equip.cpp MSEquip_FillKit), once
bool MSClass_KitDone(CBasePlayer *pPlayer);
void MSClass_SetKitDone(CBasePlayer *pPlayer, bool Done = true);
