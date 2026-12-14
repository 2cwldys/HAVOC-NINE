// msscript: implants (design/implants.md, section 8 is the protocol). Ours. The rules with no engine: the body's slots, the
// capacity a level gives, what a rolled copy costs, and the neural load (gain, drain, overload). Host-free: the harness and
// the plugin share it. What the plugin adds in TS (the commands, the doctor, the messages, the overload's effects on the
// player) is src/plugin/implants.cpp; the effects themselves are the effects' own files (src/plugin/implants_fx.h).
//
// An implant is an item (inventory.h MSITEM_IMPLANT, read from its script's IMPLANT_* constants). It is installed while its
// cell's state has MSSTATE_INSTALLED, so what is installed is in the cells themselves: the slot an installed implant fills is
// its kind's IMPLANT_SLOT, and moving or tidying the cells never loses it. One installed implant a slot.
#pragma once

// The body's slots, in the order IMPLANT_SLOT names them and the window shows them
enum
{
	MSIMP_SLOT_OS,			// "os": the operating system (Sandevistan, Berserk, a hacking deck)
	MSIMP_SLOT_OPTICS,		// "optics"
	MSIMP_SLOT_ARMS,		// "arms"
	MSIMP_SLOT_LEGS,		// "legs"
	MSIMP_SLOT_NERVOUS,		// "nervous"
	MSIMP_SLOT_CIRCULATORY, // "circulatory"
	MSIMP_SLOT_SKELETON,	// "skeleton"
	MSIMP_SLOTS
};
#define MSIMP_ACTIVES 2 // actives with a key (ms_implant use 1, use 2): the first two installed, in slot order

int MSImplant_SlotById(const char *pszId); // "optics": 1; -1 for a word that is no slot
const char *MSImplant_SlotId(int Slot);	   // "optics"
const char *MSImplant_SlotName(int Slot);  // as the player reads it: "optics", "nervous system"

// Capacity: the points a character's level gives (a table at the top of implants.cpp: 10 + level / 2 to start with)
int MSImplant_Capacity(int Level);
// What a copy takes of it: the kind's IMPLANT_COST lowered by its tier (Worn 0, Sound 0, Fine -1, Prized -1, Singular -2), never
// under 1. Tier -1: a plain copy, the kind's own cost
int MSImplant_TierCost(int Cost, int Tier);
struct msitemkind_t;
int MSImplant_Cost(const msitemkind_t *pKind, unsigned Roll);
// What a use of a rolled copy does: its IMPLANT_LOAD less the roll's load stat, its IMPLANT_DURATION more by its duration stat
// (rolls.h MSRSTAT_LOAD, MSRSTAT_DURATION); a plain copy the kind's own numbers
float MSImplant_Load(const msitemkind_t *pKind, unsigned Roll);
float MSImplant_Duration(const msitemkind_t *pKind, unsigned Roll);
// The sentence the item's description ends with: "Fits the optics slot and takes 3 capacity." and an active's load and wait
msstring MSImplant_KindText(const msitemkind_t *pKind);
// The Smart Link (src/plugin/smartlink.cpp): the seconds a lock takes to build and the part of a gun's damage a bent shot keeps. A
// plain copy MSSMART_LOCK_TIME and MSSMART_SCALE; a roll's lock stat (twice its bonus) shortens the first and its bend stat (one and
// a half times) raises the second
#define MSSMART_LOCK_TIME 0.3f
#define MSSMART_SCALE 0.6f
float MSImplant_SmartLockTime(const msitemkind_t *pKind, unsigned Roll);
float MSImplant_SmartScale(const msitemkind_t *pKind, unsigned Roll);

// The neural load, 0 to 100: a use adds the implant's load; it drains MSIMP_DRAIN a second from MSIMP_DRAIN_DELAY after the last
// use. Reaching 100 overloads: the player is stunned MSIMP_STUN seconds, takes MSIMP_OVERLOAD_DAMAGE past the shield, every
// active is locked MSIMP_LOCK seconds, and the load drops to MSIMP_AFTER and drains. The numbers are at the top of implants.cpp
struct msimpload_t
{
	float Load;
	float LastUse;		// when the load last rose (the drain waits for MSIMP_DRAIN_DELAY after it)
	float StepTime;		// the load is as it was at this time
	float StunUntil;	// overloaded: stunned until
	float LockedUntil;	// and the actives locked until
	int Overloads;		// how many times, for the console's status
};
extern const float MSIMP_DRAIN, MSIMP_DRAIN_DELAY, MSIMP_STUN, MSIMP_LOCK, MSIMP_AFTER, MSIMP_OVERLOAD_DAMAGE, MSIMP_GLITCH;
void MSImpLoad_Reset(msimpload_t &L, float Now);
void MSImpLoad_Step(msimpload_t &L, float Now);				 // the drain, up to the time Now
bool MSImpLoad_Add(msimpload_t &L, float Amount, float Now); // a use: true when it overloaded (the overload is already applied)
void MSImpLoad_Overload(msimpload_t &L, float Now);			 // an overload now (the console's load 100 too)
bool MSImpLoad_Locked(const msimpload_t &L, float Now);		 // the actives are locked
bool MSImpLoad_Stunned(const msimpload_t &L, float Now);

// The rules' checks, a line each (the harness's --selftest, test/hitmath.mjs; msscript_implant test on a server)
void MSImplant_SelfTest(void (*Check)(bool Ok, const char *pszWhat));
