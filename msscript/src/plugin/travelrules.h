// msscript: the rules of the exits (travel.cpp) that need no engine: what a vote comes to, and where the light of an exit
// stands. Checked by selftest.h (msharness --selftest, msscript_crit test).
#pragma once

#include <math.h>

enum mstravelvote_e
{
	MSTRAVEL_OPEN = 0, // it is still being asked
	MSTRAVEL_GO = 1,
	MSTRAVEL_STAY = 2,
};

// The yes votes it takes of that many votes: Share percent of them, rounded up, and at least one
static inline int MSTravel_Needed(int Votes, float Share)
{
	Share = Share < 1 ? 1 : Share > 100 ? 100 : Share;
	int n = (int)ceil(Votes * Share / 100.0f - 0.0001f);
	return n < 1 ? 1 : n > Votes && Votes > 0 ? Votes : n;
}

// Voters: the players who may answer now. Before the time is over it is settled only when the answers still missing could
// not change it. At the end whoever has not answered does not count
static inline int MSTravel_Vote(int Voters, int Yes, int No, float Share, bool Over)
{
	if (Yes + No > Voters)
		Voters = Yes + No;
	if (!Voters)
		return MSTRAVEL_STAY;
	if (Yes >= MSTravel_Needed(Voters, Share))
		return MSTRAVEL_GO;
	if (Voters - No < MSTravel_Needed(Voters, Share))
		return MSTRAVEL_STAY;
	if (!Over)
		return MSTRAVEL_OPEN;
	return Yes && Yes >= MSTravel_Needed(Yes + No, Share) ? MSTRAVEL_GO : MSTRAVEL_STAY;
}

// The light of an exit: a row of upright columns along the longer side of its floor
#define MSTRAVEL_COLUMNS 5
#define MSTRAVEL_SPRITE_W 128.0f
#define MSTRAVEL_SPRITE_H 256.0f
struct mstravellight_t
{
	int Count;
	float Scale;
	float At[MSTRAVEL_COLUMNS][3];
};
static inline void MSTravel_Light(const float *Mins, const float *Maxs, mstravellight_t &L)
{
	float W = Maxs[0] - Mins[0], D = Maxs[1] - Mins[1], H = Maxs[2] - Mins[2];
	int Axis = W >= D ? 0 : 1;
	float Long = Axis ? D : W;
	L.Scale = H / MSTRAVEL_SPRITE_H;
	L.Scale = L.Scale < 0.3f ? 0.3f : L.Scale > 1.5f ? 1.5f : L.Scale;
	L.Count = (int)ceil(Long / (MSTRAVEL_SPRITE_W * L.Scale * 0.6f));
	L.Count = L.Count < 1 ? 1 : L.Count > MSTRAVEL_COLUMNS ? MSTRAVEL_COLUMNS : L.Count;
	for (int i = 0; i < L.Count; i++)
	{
		L.At[i][0] = (Mins[0] + Maxs[0]) / 2;
		L.At[i][1] = (Mins[1] + Maxs[1]) / 2;
		L.At[i][Axis] = Mins[Axis] + Long * (i + 0.5f) / L.Count;
		L.At[i][2] = Mins[2] + MSTRAVEL_SPRITE_H * L.Scale / 2;
	}
}

// Whether the middle of a player's hull is in an exit's box: the hull reaches 36 units up and down from it
static inline bool MSTravel_Inside(const float *Mins, const float *Maxs, const float *P, float Margin)
{
	return P[0] >= Mins[0] - Margin && P[0] <= Maxs[0] + Margin && P[1] >= Mins[1] - Margin && P[1] <= Maxs[1] + Margin &&
		   P[2] >= Mins[2] - Margin - 36 && P[2] <= Maxs[2] + Margin + 36;
}

static inline void MSTravel_SelfTest(void (*Check)(bool Ok, const char *pszWhat))
{
	Check(MSTravel_Needed(1, 60) == 1 && MSTravel_Needed(2, 60) == 2 && MSTravel_Needed(3, 60) == 2 && MSTravel_Needed(5, 60) == 3, "an exit's vote: 60% of 1, 2, 3 and 5 votes is 1, 2, 2 and 3");
	Check(MSTravel_Needed(4, 100) == 4 && MSTravel_Needed(4, 0) == 1 && MSTravel_Needed(4, 50) == 2 && MSTravel_Needed(4, 500) == 4, "an exit's vote: 100%, 0%, 50% and 500% of 4 votes is 4, 1, 2 and 4");
	Check(MSTravel_Vote(3, 1, 0, 60, false) == MSTRAVEL_OPEN, "an exit's vote: one yes of three is still open");
	Check(MSTravel_Vote(3, 2, 0, 60, false) == MSTRAVEL_GO, "an exit's vote: two yes of three goes at once");
	Check(MSTravel_Vote(3, 1, 1, 60, false) == MSTRAVEL_OPEN, "an exit's vote: one each of three waits for the third");
	Check(MSTravel_Vote(3, 1, 2, 60, false) == MSTRAVEL_STAY, "an exit's vote: two no of three ends it at once");
	Check(MSTravel_Vote(2, 1, 0, 60, true) == MSTRAVEL_GO, "an exit's vote: at the end a player without an answer does not count");
	Check(MSTravel_Vote(3, 1, 1, 60, true) == MSTRAVEL_STAY, "an exit's vote: one each at the end stays");
	Check(MSTravel_Vote(3, 0, 0, 60, true) == MSTRAVEL_STAY, "an exit's vote: no answer at all stays");
	Check(MSTravel_Vote(0, 0, 0, 60, false) == MSTRAVEL_STAY, "an exit's vote: everybody has left");

	mstravellight_t L;
	float Mins[3] = {0, 0, 0}, Door[3] = {16, 128, 128}, Hall[3] = {2000, 64, 64};
	MSTravel_Light(Mins, Door, L);
	Check(L.Count == 4 && L.At[0][0] == 8 && L.At[0][1] == 16 && L.At[3][1] == 112 && L.At[0][2] == 64, "an exit's light: a doorway has four columns across it, on its floor");
	MSTravel_Light(Mins, Hall, L);
	Check(L.Count == MSTRAVEL_COLUMNS && L.At[0][0] == 200 && L.At[4][0] == 1800, "an exit's light: never more than five columns, spread over a long one");
	float In[3] = {8, 64, 36}, Above[3] = {8, 64, 170}, Beside[3] = {40, 64, 36};
	Check(MSTravel_Inside(Mins, Door, In, 0) && !MSTravel_Inside(Mins, Door, Above, 0) && !MSTravel_Inside(Mins, Door, Beside, 0) && MSTravel_Inside(Mins, Door, Beside, 32), "an exit's box: in it, over it, beside it, and within the margin");
}
