// msscript: implants' rules (implants.h; design/implants.md, section 8). Ours. Every number the owner tunes is in the tables
// and constants at the top of this file. Host-free: the harness and the plugin share it.
#include "inc_weapondefs.h"
#include "Global.h"
#include "MSItemDefs.h"
#include "MSCharacter.h"
#include "inventory.h"
#include "rolls.h"
#include "implants.h"
#include <math.h>
#include <stdio.h>
#include <string>

//
// The numbers
//
// Capacity by the character's level (CBasePlayer::SkillAvg, the level the inventory's title shows): 10 + level / 2 to start
// with, a table so that it can follow H9's level curve once play-tested. A level past the table's end has its last entry
static const int s_Capacity[] = {
	10, 10, 11, 11, 12, 12, 13, 13, 14, 14, // levels 0 to 9
	15, 15, 16, 16, 17, 17, 18, 18, 19, 19, // 10 to 19
	20, 20, 21, 21, 22, 22, 23, 23, 24, 24, // 20 to 29
	25, 25, 26, 26, 27, 27, 28, 28, 29, 29, // 30 to 39
	30, 30, 31, 31, 32, 32, 33, 33, 34, 34, // 40 to 49
	35,										// 50 and up
};
#define MSIMP_LEVELS (int)(sizeof(s_Capacity) / sizeof(s_Capacity[0]))
// What a rolled copy's tier takes off its cost: Worn, Sound, Fine, Prized, Singular
static const int s_TierCost[MSTIERS] = {0, 0, -1, -1, -2};
// The neural load
const float MSIMP_DRAIN = 4.0f;			   // points a second it drains
const float MSIMP_DRAIN_DELAY = 2.0f;	   // seconds after the last use before it starts to drain
const float MSIMP_STUN = 3.0f;			   // an overload: seconds of stun
const float MSIMP_LOCK = 8.0f;			   // seconds every active is locked
const float MSIMP_AFTER = 50.0f;		   // the load it drops to
const float MSIMP_OVERLOAD_DAMAGE = 15.0f; // health it takes, past the shield
const float MSIMP_GLITCH = 75.0f;		   // above this the HUD warns (MSImp's flag 2)

//
// The slots
//
static const char *s_SlotIds[MSIMP_SLOTS] = {"os", "optics", "arms", "legs", "nervous", "circulatory", "skeleton"};
static const char *s_SlotNames[MSIMP_SLOTS] = {"operating system", "optics", "arms", "legs", "nervous system", "circulatory system", "skeleton"};

int MSImplant_SlotById(const char *pszId)
{
	for (int s = 0; pszId && s < MSIMP_SLOTS; s++)
		if (!stricmp(pszId, s_SlotIds[s]))
			return s;
	return -1;
}
const char *MSImplant_SlotId(int Slot) { return Slot >= 0 && Slot < MSIMP_SLOTS ? s_SlotIds[Slot] : ""; }
const char *MSImplant_SlotName(int Slot) { return Slot >= 0 && Slot < MSIMP_SLOTS ? s_SlotNames[Slot] : ""; }

//
// Capacity and cost
//
int MSImplant_Capacity(int Level)
{
	if (Level < 0)
		Level = 0;
	return s_Capacity[Level < MSIMP_LEVELS ? Level : MSIMP_LEVELS - 1];
}
int MSImplant_TierCost(int Cost, int Tier)
{
	if (Tier >= 0 && Tier < MSTIERS)
		Cost += s_TierCost[Tier];
	return Cost < 1 ? 1 : Cost;
}
int MSImplant_Cost(const msitemkind_t *pKind, unsigned Roll)
{
	if (!pKind)
		return 0;
	return MSImplant_TierCost(pKind->ImplantCost, MSRoll_Tier(Roll));
}
float MSImplant_Load(const msitemkind_t *pKind, unsigned Roll)
{
	if (!pKind)
		return 0;
	float Less = MSRoll_Stat(pKind, Roll, MSRSTAT_LOAD); // 0 to 0.2
	return pKind->ImplantLoad * (1.0f - (Less < 0.9f ? Less : 0.9f));
}
float MSImplant_Duration(const msitemkind_t *pKind, unsigned Roll)
{
	if (!pKind)
		return 0;
	return pKind->ImplantDuration * (1.0f + MSRoll_Stat(pKind, Roll, MSRSTAT_DURATION));
}
float MSImplant_SmartLockTime(const msitemkind_t *pKind, unsigned Roll)
{
	float Quicker = pKind ? MSRoll_Stat(pKind, Roll, MSRSTAT_LOCK) * 2.0f : 0; // 0 to 0.4
	return MSSMART_LOCK_TIME * (1.0f - (Quicker < 0.6f ? Quicker : 0.6f));
}
float MSImplant_SmartScale(const msitemkind_t *pKind, unsigned Roll)
{
	float More = pKind ? MSRoll_Stat(pKind, Roll, MSRSTAT_BEND) * 1.5f : 0; // 0 to 0.3
	float Scale = MSSMART_SCALE + More;
	return Scale < 1.0f ? Scale : 1.0f;
}
msstring MSImplant_KindText(const msitemkind_t *pKind)
{
	if (!pKind || pKind->ImplantSlot < 0)
		return "";
	char sz[160];
	_snprintf(sz, sizeof(sz) - 1, "Fits the %s slot and takes %d capacity.", MSImplant_SlotName(pKind->ImplantSlot), pKind->ImplantCost);
	sz[sizeof(sz) - 1] = 0;
	std::string Text = sz;
	if (pKind->ImplantActive)
	{
		_snprintf(sz, sizeof(sz) - 1, " Adds %.0f%% neural load and rests %.0f s.", pKind->ImplantLoad, pKind->ImplantCooldown);
		sz[sizeof(sz) - 1] = 0;
		Text += sz;
	}
	return Text.c_str();
}

//
// The neural load
//
void MSImpLoad_Reset(msimpload_t &L, float Now)
{
	memset(&L, 0, sizeof(L));
	L.StepTime = Now;
	L.LastUse = Now - MSIMP_DRAIN_DELAY;
}
void MSImpLoad_Step(msimpload_t &L, float Now)
{
	if (Now < L.StepTime) // a new map's clock
		L.StepTime = Now, L.LastUse = Now - MSIMP_DRAIN_DELAY, L.StunUntil = L.LockedUntil = 0;
	float From = L.StepTime > L.LastUse + MSIMP_DRAIN_DELAY ? L.StepTime : L.LastUse + MSIMP_DRAIN_DELAY;
	if (Now > From)
		L.Load -= (Now - From) * MSIMP_DRAIN;
	if (L.Load < 0)
		L.Load = 0;
	L.StepTime = Now;
}
void MSImpLoad_Overload(msimpload_t &L, float Now)
{
	L.Load = MSIMP_AFTER;
	L.LastUse = Now;
	L.StepTime = Now;
	L.StunUntil = Now + MSIMP_STUN;
	L.LockedUntil = Now + MSIMP_LOCK;
	L.Overloads++;
}
bool MSImpLoad_Add(msimpload_t &L, float Amount, float Now)
{
	MSImpLoad_Step(L, Now);
	if (Amount <= 0)
		return false;
	L.Load += Amount;
	L.LastUse = Now;
	if (L.Load < 100.0f - 0.001f)
		return false;
	MSImpLoad_Overload(L, Now);
	return true;
}
bool MSImpLoad_Locked(const msimpload_t &L, float Now) { return Now < L.LockedUntil; }
bool MSImpLoad_Stunned(const msimpload_t &L, float Now) { return Now < L.StunUntil; }

//
// The checks
//
void MSImplant_SelfTest(void (*Check)(bool Ok, const char *pszWhat))
{
	char What[256];
#define MSIMP_NUM(got, want, text)                                                          \
	do                                                                                      \
	{                                                                                       \
		float g_ = (float)(got), w_ = (float)(want);                                        \
		_snprintf(What, sizeof(What) - 1, "implants: %s: %.3f (want %.3f)", text, g_, w_); \
		What[sizeof(What) - 1] = 0;                                                         \
		Check(fabs(g_ - w_) < 0.01f, What);                                                 \
	} while (0)

	// the slots, in section 8's order
	MSIMP_NUM(MSImplant_SlotById("os"), 0, "slot os");
	MSIMP_NUM(MSImplant_SlotById("optics"), 1, "slot optics");
	MSIMP_NUM(MSImplant_SlotById("Skeleton"), 6, "slot skeleton, any case");
	MSIMP_NUM(MSImplant_SlotById("tail"), -1, "no such slot");
	MSIMP_NUM(MSImplant_SlotById(NULL), -1, "no slot named");
	Check(!strcmp(MSImplant_SlotName(MSIMP_SLOT_NERVOUS), "nervous system"), "implants: the nervous slot's name");

	// capacity: 10 + level / 2
	MSIMP_NUM(MSImplant_Capacity(0), 10, "capacity at level 0");
	MSIMP_NUM(MSImplant_Capacity(1), 10, "capacity at level 1");
	MSIMP_NUM(MSImplant_Capacity(7), 13, "capacity at level 7");
	MSIMP_NUM(MSImplant_Capacity(20), 20, "capacity at level 20");
	MSIMP_NUM(MSImplant_Capacity(-3), 10, "capacity under level 0");
	MSIMP_NUM(MSImplant_Capacity(500), 35, "capacity past the table");
	bool Rising = true;
	for (int l = 1; l < 80; l++)
		Rising = Rising && MSImplant_Capacity(l) >= MSImplant_Capacity(l - 1) && MSImplant_Capacity(l) == 10 + (l < 50 ? l : 50) / 2;
	Check(Rising, "implants: capacity is 10 + level / 2 at every level up to 50, never falling");

	// a copy's cost by tier
	MSIMP_NUM(MSImplant_TierCost(6, -1), 6, "cost 6, plain");
	MSIMP_NUM(MSImplant_TierCost(6, MSTIER_WORN), 6, "cost 6, Worn");
	MSIMP_NUM(MSImplant_TierCost(6, MSTIER_SOUND), 6, "cost 6, Sound");
	MSIMP_NUM(MSImplant_TierCost(6, MSTIER_FINE), 5, "cost 6, Fine");
	MSIMP_NUM(MSImplant_TierCost(6, MSTIER_PRIZED), 5, "cost 6, Prized");
	MSIMP_NUM(MSImplant_TierCost(6, MSTIER_SINGULAR), 4, "cost 6, Singular");
	MSIMP_NUM(MSImplant_TierCost(2, MSTIER_SINGULAR), 1, "cost 2, Singular: never under 1");
	MSIMP_NUM(MSImplant_TierCost(1, MSTIER_FINE), 1, "cost 1, Fine: never under 1");

	// a kind's numbers and a roll's
	msitemkind_t Kind;
	Kind.Type = MSITEM_IMPLANT;
	Kind.Stack = 1;
	Kind.ImplantSlot = MSIMP_SLOT_OS;
	Kind.ImplantCost = 6;
	Kind.ImplantActive = true;
	Kind.ImplantEffect = "sandevistan";
	Kind.ImplantLoad = 45;
	Kind.ImplantCooldown = 30;
	Kind.ImplantDuration = 4;
	Kind.Name = "Test Core";
	Kind.Desc = "";
	MSRoll_ReadKind(&Kind, "", "", "", 0);
	Check(MSRoll_Rollable(&Kind), "implants: an implant that does not stack is rolled");
	Check(Kind.RollStat[0] == MSRSTAT_DURATION && Kind.RollStat[1] == MSRSTAT_LOAD && !Kind.RollStat[2] && !Kind.RollPerks, "implants: an active rolls duration and load by default, no perk");
	MSIMP_NUM(MSImplant_Load(&Kind, 0), 45, "a plain copy's load");
	MSIMP_NUM(MSImplant_Duration(&Kind, 0), 4, "a plain copy's duration");
	MSIMP_NUM(MSImplant_Cost(&Kind, 0), 6, "a plain copy's cost");
	msroll_t r;
	memset(&r, 0, sizeof(r));
	r.Tier = MSTIER_SINGULAR;
	r.Version = 1;
	r.Stat[0] = r.Stat[1] = 15; // the most
	unsigned Best = MSRoll_Pack(r);
	MSIMP_NUM(MSImplant_Cost(&Kind, Best), 4, "a Singular copy's cost");
	MSIMP_NUM(MSImplant_Duration(&Kind, Best), 4 * (1 + g_MSTiers[MSTIER_SINGULAR].StatBonus), "a Singular copy's duration, the most");
	MSIMP_NUM(MSImplant_Load(&Kind, Best), 45 * (1 - g_MSTiers[MSTIER_SINGULAR].StatBonus), "a Singular copy's load, the least");
	Check(MSImplant_Load(&Kind, Best) < 45 && MSImplant_Duration(&Kind, Best) > 4, "implants: a better roll lasts longer and loads less");
	msstring Text = MSImplant_KindText(&Kind);
	Check(!strcmp(Text.c_str(), "Fits the operating system slot and takes 6 capacity. Adds 45% neural load and rests 30 s."), "implants: the description's sentence");
	Check(!strstr(Text.c_str(), ":"), "implants: the description's sentence has no colon");
	msitemkind_t Plate = Kind;
	Plate.ImplantActive = false;
	Plate.ImplantLoad = Plate.ImplantCooldown = Plate.ImplantDuration = 0;
	MSRoll_ReadKind(&Plate, "shield", "", "", 0);
	Check(Plate.RollStat[0] == MSRSTAT_SHIELD && !Plate.RollStat[1], "implants: a passive's ROLL_STATS shield");
	MSRoll_ReadKind(&Plate, "none", "", "", 0);
	Check(!MSRoll_Rollable(&Plate), "implants: ROLL_STATS none, never rolled");
	Check(MSState_Installed(&Kind, MSSTATE_INSTALLED) && !MSState_Installed(&Kind, 0), "implants: bit 0 is installed");
	msitemkind_t Gun = Kind;
	Gun.Type = MSITEM_WEAPON;
	Check(!MSState_Installed(&Gun, MSSTATE_INSTALLED), "implants: a gun's bit 0 is its silencer, never installed");
	// the Smart Link's rolled numbers
	msitemkind_t Link = Kind;
	Link.ImplantSlot = MSIMP_SLOT_ARMS;
	Link.ImplantCost = 3;
	Link.ImplantActive = false;
	Link.ImplantLoad = Link.ImplantCooldown = Link.ImplantDuration = 0;
	Link.ImplantEffect = "smartlink";
	MSRoll_ReadKind(&Link, "lock;bend", "", "", 0);
	Check(Link.RollStat[0] == MSRSTAT_LOCK && Link.RollStat[1] == MSRSTAT_BEND && !Link.RollStat[2], "implants: the Smart Link's ROLL_STATS lock;bend");
	MSIMP_NUM(MSImplant_SmartLockTime(&Link, 0), 0.3f, "a plain Smart Link's lock time");
	MSIMP_NUM(MSImplant_SmartScale(&Link, 0), 0.6f, "a plain Smart Link's bent shot");
	r.Stat[0] = r.Stat[1] = 15;
	MSIMP_NUM(MSImplant_SmartLockTime(&Link, MSRoll_Pack(r)), 0.3f * (1 - 2 * g_MSTiers[MSTIER_SINGULAR].StatBonus), "a Singular Smart Link's lock time, the least");
	MSIMP_NUM(MSImplant_SmartScale(&Link, MSRoll_Pack(r)), 0.6f + 1.5f * g_MSTiers[MSTIER_SINGULAR].StatBonus, "a Singular Smart Link's bent shot, the most");
	Check(MSImplant_SmartLockTime(&Link, MSRoll_Pack(r)) < 0.3f && MSImplant_SmartScale(&Link, MSRoll_Pack(r)) > 0.6f && MSImplant_SmartScale(&Link, MSRoll_Pack(r)) <= 1.0f, "implants: a better Smart Link locks quicker and bends harder, never over a full hit");
	Check(!strcmp(MSState_Text(&Kind, MSSTATE_INSTALLED).c_str(), "Installed. ") && !MSState_Text(&Kind, 0).len(), "implants: the state's words");

	// the neural load
	msimpload_t L;
	MSImpLoad_Reset(L, 100);
	Check(!MSImpLoad_Add(L, 45, 100), "implants: a use of 45 does not overload");
	MSIMP_NUM(L.Load, 45, "the load after one use");
	MSImpLoad_Step(L, 101.5f);
	MSIMP_NUM(L.Load, 45, "no drain for 2 s after a use");
	MSImpLoad_Step(L, 103);
	MSIMP_NUM(L.Load, 41, "then 4 a second");
	MSImpLoad_Step(L, 105);
	MSIMP_NUM(L.Load, 33, "and on");
	Check(!MSImpLoad_Add(L, 45, 105), "implants: 33 + 45 does not overload");
	MSIMP_NUM(L.Load, 78, "the load after a second use");
	MSImpLoad_Step(L, 106);
	MSIMP_NUM(L.Load, 78, "a new use starts the 2 s again");
	Check(MSImpLoad_Add(L, 45, 106), "implants: 78 + 45 overloads");
	MSIMP_NUM(L.Load, MSIMP_AFTER, "the load after an overload");
	Check(MSImpLoad_Locked(L, 106) && MSImpLoad_Stunned(L, 106), "implants: an overload stuns and locks");
	Check(!MSImpLoad_Stunned(L, 106 + MSIMP_STUN + 0.01f) && MSImpLoad_Locked(L, 106 + MSIMP_STUN + 0.01f), "implants: the stun ends before the lock");
	Check(!MSImpLoad_Locked(L, 106 + MSIMP_LOCK + 0.01f), "implants: the lock ends");
	MSImpLoad_Step(L, 106 + MSIMP_DRAIN_DELAY + 5);
	MSIMP_NUM(L.Load, MSIMP_AFTER - 5 * MSIMP_DRAIN, "after an overload it drains again");
	MSImpLoad_Step(L, 200);
	MSIMP_NUM(L.Load, 0, "never under 0");
	MSImpLoad_Reset(L, 10);
	Check(MSImpLoad_Add(L, 100, 10), "implants: a use that reaches 100 exactly overloads");
	MSImpLoad_Reset(L, 10);
	Check(!MSImpLoad_Add(L, 0, 10) && L.Load == 0, "implants: a passive's use adds nothing");
	MSImpLoad_Reset(L, 50);
	MSImpLoad_Add(L, 40, 50);
	MSImpLoad_Step(L, 3); // a new map: the clock went back
	MSIMP_NUM(L.Load, 40, "a clock that went back keeps the load");
	MSImpLoad_Step(L, 6);
	MSIMP_NUM(L.Load, 28, "and drains from there at once");
#undef MSIMP_NUM
}
