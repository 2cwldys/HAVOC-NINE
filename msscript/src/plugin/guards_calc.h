// msscript: the rules of the soldiers (guards.cpp) that need no engine: whom Apollo RP lists as a side's foes, which of them a
// soldier takes, when a guard gives up a chase, where the soldiers of a post stand, and which model list a side's soldier
// wears; for the faction soldiers, the count of the living that msscript_soldiers_alive gives and where msscript_soldier puts
// them. Checked by selftest.h (msharness --selftest, msscript_crit test).
#pragma once

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MSGUARD_LOST 6.0f // seconds a foe it took may be out of its sight before another one is taken in his place

// arp_h9_guard_foes, "side:id,id,id;side:id,...": the entities listed for this side, at most Max of them, into pOut. Spaces
// anywhere are let be; a part that is not "number:numbers" is passed over; a side named twice has both lists
static inline int MSGuard_Foes(const char *pszText, int Side, int *pOut, int Max)
{
	int n = 0;
	const char *p = pszText;
	while (p && *p && n < Max)
	{
		while (*p == ' ' || *p == ';')
			p++;
		if (!*p)
			break;
		char *pEnd = NULL;
		long Of = strtol(p, &pEnd, 10);
		const char *q = pEnd;
		while (*q == ' ')
			q++;
		bool Ours = pEnd != p && *q == ':' && Of == Side;
		p = *q == ':' ? q + 1 : q;
		while (*p && *p != ';')
		{
			while (*p == ' ' || *p == ',')
				p++;
			if (!*p || *p == ';')
				break;
			long Id = strtol(p, &pEnd, 10);
			if (pEnd == p)
			{
				while (*p && *p != ',' && *p != ';')
					p++;
				continue;
			}
			p = pEnd;
			if (Ours && Id > 0 && n < Max)
			{
				bool Known = false;
				for (int i = 0; i < n && !Known; i++)
					Known = pOut[i] == (int)Id;
				if (!Known)
					pOut[n++] = (int)Id;
			}
		}
	}
	return n;
}

// SOLDIERS AT WAR (Strategy, msscript_soldier_wars): side S's list names an entity whose side (TeamOf: its team field) is T, another
// side above 0, so S and T are at war, and the soldiers of each are the other's foes as its players are. Wars once seen are kept
// (the caller keeps them for the map). pWars holds pairs (the lower side, the higher) at [2 i] and [2 i + 1], n of them; the new
// ones are added, at most Max pairs. Returns the pairs now
static inline int MSGuard_Wars(const char *pszText, int (*TeamOf)(int Id, void *pCtx), void *pCtx, int *pWars, int n, int Max)
{
	const char *p = pszText;
	while (p && *p)
	{
		while (*p == ' ' || *p == ';')
			p++;
		if (!*p)
			break;
		char *pEnd = NULL;
		long Of = strtol(p, &pEnd, 10);
		const char *q = pEnd;
		while (*q == ' ')
			q++;
		bool Side = pEnd != p && *q == ':' && Of > 0;
		p = *q == ':' ? q + 1 : q;
		while (*p && *p != ';')
		{
			while (*p == ' ' || *p == ',')
				p++;
			if (!*p || *p == ';')
				break;
			long Id = strtol(p, &pEnd, 10);
			if (pEnd == p)
			{
				while (*p && *p != ',' && *p != ';')
					p++;
				continue;
			}
			p = pEnd;
			int T = Side && Id > 0 ? TeamOf((int)Id, pCtx) : 0;
			if (T <= 0 || T == (int)Of)
				continue;
			int a = (int)Of < T ? (int)Of : T, b = (int)Of < T ? T : (int)Of;
			bool Known = false;
			for (int i = 0; i < n && !Known; i++)
				Known = pWars[2 * i] == a && pWars[2 * i + 1] == b;
			if (!Known && n < Max)
			{
				pWars[2 * n] = a;
				pWars[2 * n + 1] = b;
				n++;
			}
		}
	}
	return n;
}

// Whether the soldiers of two sides are at war (MSGuard_Wars's pairs); a side is never at war with itself
static inline bool MSGuard_AtWar(const int *pWars, int n, int a, int b)
{
	if (a == b || a <= 0 || b <= 0)
		return false;
	if (a > b)
	{
		int t = a;
		a = b;
		b = t;
	}
	for (int i = 0; i < n; i++)
		if (pWars[2 * i] == a && pWars[2 * i + 1] == b)
			return true;
	return false;
}

// A guard gives up when it is farther than Chase from its post; a hunter has no post (Chase 0)
static inline bool MSGuard_TooFar(float FromPost, float Chase)
{
	return Chase > 0 && FromPost > Chase;
}

struct msguardfoe_t
{
	int Index;		// the foe's entity
	float Dist;		// from the soldier
	float FromPost; // from the soldier's post (a hunter: 0)
	bool Visible;	// the soldier has a clear line to him
};

// Which foe a soldier takes, 0: none. The one it has (Current) it keeps while he is listed, within Range and a half, and seen or
// out of sight for less than MSGUARD_LOST seconds (LostFor). Else the nearest it sees within Range. A guard on its way back from
// a chase it gave up (Returning) takes only a foe who stands within Chase of its post
static inline int MSGuard_Pick(const msguardfoe_t *pFoes, int n, int Current, float LostFor, float Range, float Chase, bool Returning)
{
	for (int i = 0; i < n && Current; i++)
		if (pFoes[i].Index == Current && pFoes[i].Dist <= Range * 1.5f && (pFoes[i].Visible || LostFor < MSGUARD_LOST) &&
			!(Returning && MSGuard_TooFar(pFoes[i].FromPost, Chase)))
			return Current;
	int Best = 0;
	float Near = Range;
	for (int i = 0; i < n; i++)
	{
		const msguardfoe_t &F = pFoes[i];
		if (!F.Visible || F.Dist > Near || (Returning && MSGuard_TooFar(F.FromPost, Chase)))
			continue;
		Near = F.Dist;
		Best = F.Index;
	}
	return Best;
}

// MSGuard_Pick with its looks (the traces) taken only where they decide: the foe it has first, then the others nearest first until
// one is seen. Look(i, pCtx) is asked for pFoes[i] and its answer put in pFoes[i].Visible; a foe not looked at keeps Visible false.
// MaxLooks: at most so many looks at the others (0: no limit). With no limit the pick is MSGuard_Pick's, the same foe for the same
// sights: of two foes as near, the later in the list, as MSGuard_Pick takes it. n at most 256
static inline int MSGuard_PickNear(msguardfoe_t *pFoes, int n, int Current, float LostFor, float Range, float Chase, bool Returning,
								   bool (*Look)(int i, void *pCtx), void *pCtx, int MaxLooks)
{
	n = n < 0 ? 0 : n > 256 ? 256 : n;
	for (int i = 0; i < n && Current; i++)
		if (pFoes[i].Index == Current)
		{
			pFoes[i].Visible = Look(i, pCtx);
			if (pFoes[i].Dist <= Range * 1.5f && (pFoes[i].Visible || LostFor < MSGUARD_LOST) && !(Returning && MSGuard_TooFar(pFoes[i].FromPost, Chase)))
				return Current;
		}
	// the others within the range, nearest first (as near: the later first)
	int Order[256], m = 0;
	for (int i = 0; i < n; i++)
	{
		const msguardfoe_t &F = pFoes[i];
		if (F.Index == Current || F.Dist > Range || (Returning && MSGuard_TooFar(F.FromPost, Chase)))
			continue;
		int k = m++;
		while (k > 0 && pFoes[Order[k - 1]].Dist >= F.Dist)
		{
			Order[k] = Order[k - 1];
			k--;
		}
		Order[k] = i;
	}
	for (int k = 0, Looks = 0; k < m && (MaxLooks <= 0 || Looks < MaxLooks); k++, Looks++)
		if ((pFoes[Order[k]].Visible = Look(Order[k], pCtx)))
			return pFoes[Order[k]].Index;
	return 0;
}

// Whether a soldier tells Apollo RP again that this attacker hurt him: once in Every seconds (time going back is a new map)
static inline bool MSGuard_MayTell(float Now, float Last, float Every)
{
	return Last <= 0 || Now < Last || Now - Last >= Every;
}

// Where the soldiers of a post stand, from its point and the way it faces: the first on it, the second and third at either side,
// the fourth behind the first. Out[0], Out[1]: the x and y to add
#define MSGUARD_APART 48.0f
static inline void MSGuard_SlotOffset(int Slot, float Yaw, float *Out)
{
	static const float s_Forward[4] = {0, 0, 0, -1}, s_Left[4] = {0, -1, 1, 0};
	Slot = Slot < 0 ? 0 : Slot > 3 ? 3 : Slot;
	float Rad = Yaw * 3.14159265f / 180.0f, C = (float)cos(Rad), S = (float)sin(Rad);
	Out[0] = MSGUARD_APART * (s_Forward[Slot] * C - s_Left[Slot] * S);
	Out[1] = MSGUARD_APART * (s_Forward[Slot] * S + s_Left[Slot] * C);
}

// The list of models a side's soldier wears when the model asked for was not precached: 0 the Middle Sea Republic's
// (arp_h9_models_msr), 1 the Insurrection's (_ins), 2 the Proletarians' (_pro), which a player-made faction (100 and over)
// wears too; -1: none
static inline int MSGuard_SideList(int Side)
{
	return Side == 1 ? 0 : Side == 2 ? 1 : Side == 3 || Side >= 100 ? 2 : -1;
}

// msscript_soldiers_alive, "side:count;side:count": how many faction soldiers of each side live, from the side of each (in any
// order), the sides from the lowest; "" for none. What does not fit in Size is left out, a whole "side:count" at a time
static inline void MSGuard_AliveText(const int *pSides, int n, char *pOut, int Size)
{
	int Len = 0, Last = -2147483647 - 1;
	if (Size > 0)
		pOut[0] = 0;
	for (;;)
	{
		int Side = 0, Count = 0;
		bool Found = false;
		for (int i = 0; i < n; i++)
			if (pSides[i] > Last && (!Found || pSides[i] < Side))
			{
				Side = pSides[i];
				Found = true;
			}
		if (!Found)
			return;
		for (int i = 0; i < n; i++)
			Count += pSides[i] == Side;
		Last = Side;
		char Part[32];
		int k = snprintf(Part, sizeof(Part), "%s%d:%d", Len ? ";" : "", Side, Count);
		if (k <= 0 || Len + k >= Size)
			return;
		memcpy(pOut + Len, Part, k + 1);
		Len += k;
	}
}

// How many of a side msscript_soldiers_alive says live, 0: none
static inline int MSGuard_AliveOf(const char *pszText, int Side)
{
	for (const char *p = pszText; p && *p;)
	{
		char *pEnd = NULL;
		long Of = strtol(p, &pEnd, 10);
		if (pEnd != p && *pEnd == ':')
		{
			long Count = strtol(pEnd + 1, &pEnd, 10);
			if (Of == Side)
				return (int)Count;
		}
		p = strchr(p, ';');
		p = p ? p + 1 : NULL;
	}
	return 0;
}

// Where msscript_soldier puts the i-th of its soldiers about its point: the first on it, the next six on a ring MSGUARD_RING
// round it, one in every sixth of the circle. Out[0], Out[1]: the x and y to add
#define MSGUARD_RING 56.0f
static inline void MSGuard_FreeOffset(int i, float *Out)
{
	if (i <= 0)
	{
		Out[0] = Out[1] = 0;
		return;
	}
	float Rad = ((i - 1) % 6) * 60.0f * 3.14159265f / 180.0f;
	Out[0] = MSGUARD_RING * (float)cos(Rad);
	Out[1] = MSGUARD_RING * (float)sin(Rad);
}

// HOW WELL A STRATEGY SOLDIER SHOOTS AT A PERSON (docs\STRATEGY.txt 14.6). Everywhere else, and at another soldier, a mutant, a building
// or a vehicle, a round hits by soldier.script's SHOT_ACCURACY (60), as it always did.
#define MSGUARD_SHOT_NEAR 300.0f  // units: the best chance to hit, up to here
#define MSGUARD_SHOT_FAR 1600.0f  // the least from here on (soldier.script's SHOT_RANGE)
#define MSGUARD_AS_BEFORE 60	  // SHOT_ACCURACY
struct msguardaim_t
{
	float Near, Far;		   // percent of the rounds that hit a person at MSGUARD_SHOT_NEAR and MSGUARD_SHOT_FAR; Near < 0: as before
	float ReactMin, ReactMax;  // seconds from seeing a person to the first round
	float Steady;			   // seconds on the same person until it aims its best
	int Crowd;				   // so many shoot at one person their best, the others half as well (0: all)
	float Damage;			   // times arp_h9_guard_damage, on a person
};

// st_soldier_skill: 1 easy, 2 the middle, 3 as Apollo RP's soldiers shoot
static inline msguardaim_t MSGuard_AimSkill(int Skill)
{
	static const msguardaim_t s_Skill[3] = {
		{43, 14, 0.5f, 0.9f, 2.5f, 3, 0.75f},
		{50, 20, 0.3f, 0.6f, 1.5f, 5, 0.8f},
		{-1, -1, 0, 0, 0, 0, 1.0f},
	};
	return s_Skill[Skill <= 1 ? 0 : Skill == 2 ? 1 : 2];
}

// Percent of the rounds that hit. Speed: the person's, units a second; Air: off the ground (a jump, a dive) or sliding; Low: crouched or
// prone; OnIt: seconds it has had this person in sight; Before: soldiers that shoot at the same person ahead of it
static inline float MSGuard_AimPercent(const msguardaim_t &A, float Dist, float Speed, bool Air, bool Low, float OnIt, int Before)
{
	if (A.Near < 0)
		return MSGUARD_AS_BEFORE;
	float k = (Dist - MSGUARD_SHOT_NEAR) / (MSGUARD_SHOT_FAR - MSGUARD_SHOT_NEAR);
	k = k < 0 ? 0 : k > 1 ? 1 : k;
	float P = A.Near + (A.Far - A.Near) * k;
	if (Air)
		P *= 0.5f;
	else if (Speed > 150)
		P *= 0.6f;
	else if (Speed < 10)
		P *= 1.15f;
	if (Low)
		P *= 0.85f;
	if (A.Steady > 0 && OnIt < A.Steady)
		P *= 0.5f + 0.5f * (OnIt < 0 ? 0 : OnIt) / A.Steady; // the first burst goes wide
	if (A.Crowd > 0 && Before >= A.Crowd)
		P *= 0.5f;
	return P < 1 ? 1 : P > 95 ? 95 : P;
}

// THROUGH HAZE (docs\WEATHER.txt, src\include\h9_ai_sight.inc: the same sums). Sight: h9_ai_sight, how far a player can make out a man
// right now, 0 no limit
#define MSGUARD_SIGHT_NEAR 0.6f // from this share of it on a soldier is slower and wilder, up to twice at the limit
static inline bool MSGuard_InHaze(float Sight, float Dist) { return Sight > 0 && Dist > Sight; }
static inline float MSGuard_HazeBlur(float Sight, float Dist)
{
	if (Sight <= 0)
		return 1;
	float k = (Dist - Sight * MSGUARD_SIGHT_NEAR) / (Sight * (1 - MSGUARD_SIGHT_NEAR));
	return k < 0 ? 1.0f : k > 1 ? 2.0f : 1.0f + k;
}

// A VEHICLE'S SMOKE (reTS h9_vehicle.cpp, "h9_veh_act decoy"): for 6 s a cloud round a ground vehicle, that hides whatever is in it or behind it
#define MSGUARD_CLOUD 210.0f // its radius, about the middle of the vehicle
static inline bool MSGuard_ThroughCloud(const float *From, const float *To, const float *Cloud)
{
	float D[3], C[3], DD = 0, CD = 0;
	for (int k = 0; k < 3; k++)
	{
		D[k] = To[k] - From[k];
		C[k] = Cloud[k] - From[k];
		DD += D[k] * D[k];
		CD += C[k] * D[k];
	}
	float t = DD > 0 ? CD / DD : 0, Off = 0;
	t = t < 0 ? 0 : t > 1 ? 1 : t;
	for (int k = 0; k < 3; k++)
		Off += (C[k] - D[k] * t) * (C[k] - D[k] * t);
	return Off <= MSGUARD_CLOUD * MSGUARD_CLOUD;
}

static inline void MSGuard_SelfTest(void (*Check)(bool Ok, const char *pszWhat))
{
	msguardaim_t E = MSGuard_AimSkill(1), As = MSGuard_AimSkill(3);
	{
		const float O[3] = {0, 0, 0}, F[3] = {1000, 0, 0}, Mid[3] = {500, 100, 50}, Side[3] = {500, 220, 0}, Past[3] = {1300, 0, 0}, At[3] = {1100, 0, 0};
		Check(MSGuard_ThroughCloud(O, F, Mid) && !MSGuard_ThroughCloud(O, F, Side) && !MSGuard_ThroughCloud(O, F, Past) && MSGuard_ThroughCloud(O, F, At) && MSGuard_ThroughCloud(O, F, O),
			  "guard smoke: what is behind the cloud or in it is hidden, what is beside it or before it is not");
	}
	Check(!MSGuard_InHaze(0, 9999) && !MSGuard_InHaze(1500, 1500) && MSGuard_InHaze(1500, 1501), "guard haze: nothing past the sight, 0 no limit");
	Check(MSGuard_HazeBlur(0, 9999) == 1 && MSGuard_HazeBlur(1500, 800) == 1 && fabs(MSGuard_HazeBlur(1500, 1200) - 1.5f) < 0.01f && MSGuard_HazeBlur(1500, 1600) == 2,
		  "guard haze: twice as slow and wild at the limit");
	Check(MSGuard_AimPercent(As, 100, 0, false, false, 0, 9) == 60 && MSGuard_AimPercent(As, 1600, 400, true, true, 0, 9) == 60, "guard aim: skill 3 hits 60 of 100 whatever happens");
	Check(fabs(MSGuard_AimPercent(E, 200, 100, false, false, 5, 0) - 43) < 0.01f && fabs(MSGuard_AimPercent(E, 1600, 100, false, false, 5, 0) - 14) < 0.01f, "guard aim: 43 near, 14 far");
	Check(fabs(MSGuard_AimPercent(E, 200, 300, false, false, 5, 0) - 25.8f) < 0.01f && fabs(MSGuard_AimPercent(E, 200, 300, true, false, 5, 0) - 21.5f) < 0.01f, "guard aim: a runner x0.6, one in the air x0.5");
	Check(MSGuard_AimPercent(E, 800, 0, false, false, 5, 0) > MSGuard_AimPercent(E, 800, 100, false, false, 5, 0) &&
			  MSGuard_AimPercent(E, 800, 0, false, true, 5, 0) < MSGuard_AimPercent(E, 800, 0, false, false, 5, 0), "guard aim: better at one who stands still, worse at one who crouches");
	Check(fabs(MSGuard_AimPercent(E, 200, 100, false, false, 0, 0) - 21.5f) < 0.01f && fabs(MSGuard_AimPercent(E, 200, 100, false, false, 3, 0) - 43) < 0.01f, "guard aim: half as good at first, its best after 2.5 s");
	Check(MSGuard_AimPercent(E, 200, 100, false, false, 5, 2) == MSGuard_AimPercent(E, 200, 100, false, false, 5, 0) &&
			  fabs(MSGuard_AimPercent(E, 200, 100, false, false, 5, 3) - 21.5f) < 0.01f, "guard aim: the fourth on one person hits half as often");

	int Ids[8];
	int n = MSGuard_Foes("1:3,5,7;2:4;101:9,10", 1, Ids, 8);
	Check(n == 3 && Ids[0] == 3 && Ids[1] == 5 && Ids[2] == 7, "guard foes: side 1 of three sides lists 3, 5 and 7");
	n = MSGuard_Foes("1:3,5,7;2:4;101:9,10", 101, Ids, 8);
	Check(n == 2 && Ids[0] == 9 && Ids[1] == 10, "guard foes: a player-made faction's side (101) lists 9 and 10");
	Check(MSGuard_Foes("1:3,5,7;2:4", 3, Ids, 8) == 0, "guard foes: a side not named lists nobody");
	Check(MSGuard_Foes("", 1, Ids, 8) == 0 && MSGuard_Foes(NULL, 1, Ids, 8) == 0, "guard foes: an empty or missing cvar lists nobody");
	n = MSGuard_Foes(" 2 : 4 , 6 ; 1:x,8;bad;2:6,12", 2, Ids, 8);
	Check(n == 3 && Ids[0] == 4 && Ids[1] == 6 && Ids[2] == 12, "guard foes: spaces, a side named twice, a word in a list and a part without a side");
	n = MSGuard_Foes("1:8", 1, Ids, 8);
	Check(n == 1 && Ids[0] == 8, "guard foes: one side with one foe");
	n = MSGuard_Foes("1:1,2,3,4,5", 1, Ids, 3);
	Check(n == 3 && Ids[2] == 3, "guard foes: no more than the room given");
	Check(MSGuard_Foes("1:0,-4;1:", 1, Ids, 8) == 0, "guard foes: no entity 0 or under, an empty list");
	Check(MSGuard_Foes("12:5", 1, Ids, 8) == 0 && MSGuard_Foes("1:5", 12, Ids, 8) == 0, "guard foes: side 1 is not side 12");

	Check(!MSGuard_TooFar(800, 900) && MSGuard_TooFar(901, 900), "guard chase: 800 of 900 goes on, 901 gives up");
	Check(!MSGuard_TooFar(5000, 0), "guard chase: a hunter (no post) never gives up for the distance");

	msguardfoe_t F[3] = {{4, 700, 300, true}, {6, 400, 1100, true}, {9, 300, 200, false}};
	Check(MSGuard_Pick(F, 3, 0, 0, 1200, 900, false) == 6, "guard pick: the nearest foe it sees");
	Check(MSGuard_Pick(F, 3, 0, 0, 1200, 900, true) == 4, "guard pick: on the way back, only a foe within the chase of the post");
	Check(MSGuard_Pick(F, 3, 0, 0, 350, 900, false) == 0, "guard pick: nobody it sees within the range");
	Check(MSGuard_Pick(F, 3, 9, 2, 1200, 900, false) == 9, "guard pick: it keeps its foe out of sight for 2 s");
	Check(MSGuard_Pick(F, 3, 9, MSGUARD_LOST + 1, 1200, 900, false) == 6, "guard pick: a foe lost too long gives way to the nearest it sees");
	Check(MSGuard_Pick(F, 3, 4, 0, 1200, 900, false) == 4, "guard pick: it keeps its foe while a nearer one is in sight");
	Check(MSGuard_Pick(F, 3, 7, 0, 1200, 900, false) == 6, "guard pick: a foe no longer listed is dropped");
	F[0].Dist = 1900;
	Check(MSGuard_Pick(F, 3, 4, 0, 1200, 900, false) == 6, "guard pick: a foe beyond a range and a half is dropped");
	Check(MSGuard_Pick(F, 0, 4, 0, 1200, 900, false) == 0, "guard pick: an empty list");

	{
		// the lazy pick against the whole one: the same foe for the same sights, and as few looks as decide it
		struct seen_t
		{
			bool Sees[8];
			int Looks;
			static bool Look(int i, void *pCtx)
			{
				seen_t *p = (seen_t *)pCtx;
				p->Looks++;
				return p->Sees[i];
			}
		};
		unsigned Seed = 12345;
		bool Same = true;
		for (int Round = 0; Round < 400 && Same; Round++)
		{
			msguardfoe_t A[8], B[8];
			seen_t Seen;
			Seen.Looks = 0;
			int n = 1 + (int)((Seed = Seed * 1103515245u + 12345u) >> 16) % 8;
			for (int i = 0; i < n; i++)
			{
				A[i].Index = 1 + i;
				A[i].Dist = (float)(((Seed = Seed * 1103515245u + 12345u) >> 16) % 8) * 250.0f; // ties on purpose
				A[i].FromPost = (float)(((Seed = Seed * 1103515245u + 12345u) >> 16) % 6) * 300.0f;
				Seen.Sees[i] = ((Seed = Seed * 1103515245u + 12345u) >> 16) % 3 != 0;
				A[i].Visible = Seen.Sees[i];
				B[i] = A[i];
				B[i].Visible = false;
			}
			int Current = (int)((Seed = Seed * 1103515245u + 12345u) >> 16) % (n + 2); // n + 1: not listed
			float Lost = (float)(((Seed = Seed * 1103515245u + 12345u) >> 16) % 10);
			bool Ret = ((Seed = Seed * 1103515245u + 12345u) >> 16) % 2 != 0;
			Same = MSGuard_Pick(A, n, Current, Lost, 1200, 900, Ret) == MSGuard_PickNear(B, n, Current, Lost, 1200, 900, Ret, seen_t::Look, &Seen, 0);
		}
		Check(Same, "guard pick near: the same foe as the whole pick, 400 random lists (ties, a foe kept, the way back)");
		msguardfoe_t G[4] = {{4, 700, 0, false}, {6, 400, 0, false}, {9, 300, 0, false}, {11, 1300, 0, false}};
		seen_t S2;
		S2.Looks = 0;
		S2.Sees[0] = true, S2.Sees[1] = true, S2.Sees[2] = false, S2.Sees[3] = true;
		Check(MSGuard_PickNear(G, 4, 0, 0, 1200, 900, false, seen_t::Look, &S2, 0) == 6 && S2.Looks == 2,
			  "guard pick near: the nearest is hidden, the next one is taken after two looks; one out of range is not looked at");
		S2.Looks = 0;
		Check(MSGuard_PickNear(G, 4, 0, 0, 1200, 900, false, seen_t::Look, &S2, 1) == 0 && S2.Looks == 1, "guard pick near: one look allowed, the nearest hidden: none this time");
	}
	{
		struct team_t
		{
			static int Of(int Id, void *pCtx) { return Id >= 1 && Id <= 9 ? ((const int *)pCtx)[Id] : 0; }
		};
		int Teams[10] = {0, 1, 1, 2, 2, 0, 1, 2, 99, 3}; // the team field of entities 1 to 9
		int W[16], nW = MSGuard_Wars("1:3,4;2:1,2,6;99:1,2,3,4", team_t::Of, Teams, W, 0, 8);
		Check(nW == 3 && MSGuard_AtWar(W, nW, 1, 2) && MSGuard_AtWar(W, nW, 2, 1) && MSGuard_AtWar(W, nW, 99, 1) && MSGuard_AtWar(W, nW, 2, 99),
			  "soldier wars: Strategy's list puts 1 and 2 at war, and the neutral 99 with both");
		Check(!MSGuard_AtWar(W, nW, 1, 1) && !MSGuard_AtWar(W, nW, 99, 99) && !MSGuard_AtWar(W, nW, 1, 3) && !MSGuard_AtWar(W, nW, 0, 1),
			  "soldier wars: no side with itself, none not listed, no side 0");
		nW = MSGuard_Wars("1:5", team_t::Of, Teams, W, nW, 8);
		Check(nW == 3, "soldier wars: an entity of no side teaches nothing, and the wars seen are kept");
		nW = MSGuard_Wars("3:1;x:9;2:7", team_t::Of, Teams, W, nW, 8);
		Check(nW == 4 && MSGuard_AtWar(W, nW, 1, 3) && !MSGuard_AtWar(W, nW, 2, 3), "soldier wars: a new war is added; a part without a side and a side's own man teach nothing");
		Check(MSGuard_Wars("1:3;2:1;99:1", team_t::Of, Teams, W, 0, 1) == 1, "soldier wars: no more pairs than the room given");
		Check(MSGuard_Wars("", team_t::Of, Teams, W, 0, 8) == 0 && MSGuard_Wars(NULL, team_t::Of, Teams, W, 0, 8) == 0, "soldier wars: an empty or missing list");
	}
	Check(MSGuard_MayTell(10, 0, 3) && !MSGuard_MayTell(12, 10, 3) && MSGuard_MayTell(13, 10, 3) && MSGuard_MayTell(5, 10, 3), "guard hurt: once in 3 s, and again on a new map");

	float O[2];
	MSGuard_SlotOffset(0, 90, O);
	Check(fabs(O[0]) < 0.01f && fabs(O[1]) < 0.01f, "guard post: the first soldier stands on the point");
	MSGuard_SlotOffset(1, 0, O);
	Check(fabs(O[0]) < 0.01f && fabs(O[1] + MSGUARD_APART) < 0.01f, "guard post: facing east the second stands south of it (his right)");
	MSGuard_SlotOffset(2, 0, O);
	Check(fabs(O[0]) < 0.01f && fabs(O[1] - MSGUARD_APART) < 0.01f, "guard post: facing east the third stands north of it");
	MSGuard_SlotOffset(3, 90, O);
	Check(fabs(O[0]) < 0.01f && fabs(O[1] + MSGUARD_APART) < 0.01f, "guard post: facing north the fourth stands south of it (behind)");

	Check(MSGuard_SideList(1) == 0 && MSGuard_SideList(2) == 1 && MSGuard_SideList(3) == 2 && MSGuard_SideList(104) == 2 && MSGuard_SideList(0) == -1 && MSGuard_SideList(7) == -1,
		  "guard models: MSR, Insurrection, Proletarians, a player-made faction (the Proletarians'), none");

	char Alive[64];
	int Sides[6] = {2, 101, 1, 2, 101, 2};
	MSGuard_AliveText(Sides, 6, Alive, sizeof(Alive));
	Check(!strcmp(Alive, "1:1;2:3;101:2"), "faction alive: three sides counted, from the lowest");
	MSGuard_AliveText(Sides, 0, Alive, sizeof(Alive));
	Check(!strcmp(Alive, ""), "faction alive: nobody is an empty text");
	MSGuard_AliveText(Sides, 6, Alive, 9);
	Check(!strcmp(Alive, "1:1;2:3"), "faction alive: what does not fit is left out whole");
	Check(MSGuard_AliveOf("1:1;2:3;101:2", 2) == 3 && MSGuard_AliveOf("1:1;2:3;101:2", 101) == 2 && MSGuard_AliveOf("1:1;2:3;101:2", 3) == 0,
		  "faction alive: read back, a side not named is 0");
	Check(MSGuard_AliveOf("", 1) == 0 && MSGuard_AliveOf(NULL, 1) == 0 && MSGuard_AliveOf("x;1:4", 1) == 4, "faction alive: empty, missing, a part without a side");
	MSGuard_FreeOffset(0, O);
	Check(fabs(O[0]) < 0.01f && fabs(O[1]) < 0.01f, "faction group: the first stands on the point");
	MSGuard_FreeOffset(1, O);
	Check(fabs(O[0] - MSGUARD_RING) < 0.01f && fabs(O[1]) < 0.01f, "faction group: the second stands east of it");
	MSGuard_FreeOffset(4, O);
	Check(fabs(O[0] + MSGUARD_RING) < 0.01f && fabs(O[1]) < 0.01f, "faction group: the fifth stands west of it");
	MSGuard_FreeOffset(7, O);
	Check(fabs(O[0] - MSGUARD_RING) < 0.01f && fabs(O[1]) < 0.01f, "faction group: the eighth comes round to the second's place");
}
