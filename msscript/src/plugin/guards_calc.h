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

static inline void MSGuard_SelfTest(void (*Check)(bool Ok, const char *pszWhat))
{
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
