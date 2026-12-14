// msscript: the Smart Link's lock rule, with no engine (src/plugin/smartlink.cpp feeds it; selftest.h runs its checks). Ours.
//
// A player holding a smart gun with the Smart Link installed has up to MSSL_MAX locks on monsters. Each tick the plugin lists the
// monsters near the crosshair (Dot: the cosine of the angle between the view and the way to the monster's middle, Seen: the
// line of sight is clear) and Step does the rest:
//  - a lock is kept while its monster is listed, seen and inside the keep cone (wider than the cone a lock starts in, so a lock
//    does not flicker at the edge); a monster that died, left the cone or went out of sight loses its lock at once
//  - one lock builds at a time, on the listed monster nearest the crosshair that is seen, inside the start cone and not locked yet;
//    it keeps building on the same monster while it stays so, however near another is, and starts over when it stops being so
//  - a lock that has built for LockTime seconds is a lock, and the next one starts from the next tick
#pragma once

#define MSSL_MAX 3
#define MSSL_RANGE 1800.0f	  // units a monster may be at
#define MSSL_START_DOT 0.9659f // cos 15 degrees: a lock starts inside this cone
#define MSSL_KEEP_DOT 0.7071f  // cos 45 degrees: and is kept inside this one (wide: a smart gun's recoil climbs)
#define MSSL_GRACE 1.0f		  // seconds a lock holds out of sight or out of the keep cone before it goes
#define MSSL_TICK 0.1f		  // seconds between looks (10 Hz)

struct msslcand_t
{
	unsigned Key; // the monster, never 0 (the plugin's entity number with a part of its private data's address, so a new monster in a freed slot is another)
	float Dot;
	bool Seen;
};
struct mssmartset_t
{
	int Count;
	unsigned Lock[MSSL_MAX];
	float LostAt[MSSL_MAX]; // when the lock lost sight or the keep cone, 0 while it holds
	unsigned Build;		// the monster a lock builds on, 0 for none
	float BuildStart;
};
enum
{
	MSSL_LOCKS_CHANGED = 1, // the list of locks is not what it was (a lock made or dropped)
	MSSL_BUILD_CHANGED = 2, // a lock started building, or stopped
};

static inline const msslcand_t *MSSmart_Find(const msslcand_t *C, int n, unsigned Key)
{
	for (int i = 0; i < n; i++)
		if (C[i].Key == Key)
			return &C[i];
	return NULL;
}
static inline bool MSSmart_Locked(const mssmartset_t &S, unsigned Key)
{
	for (int i = 0; i < S.Count; i++)
		if (S.Lock[i] == Key)
			return true;
	return false;
}

// One look at time Now, with the seconds a lock takes. Returns the MSSL_*_CHANGED bits
static inline int MSSmart_Step(mssmartset_t &S, float Now, float LockTime, const msslcand_t *C, int n)
{
	int Changed = 0;
	// the locks that still hold
	int Kept = 0;
	for (int i = 0; i < S.Count; i++)
	{
		const msslcand_t *c = MSSmart_Find(C, n, S.Lock[i]);
		if (!c)
			continue; // dead or gone: dropped at once
		float Lost = 0;
		if (!c->Seen || c->Dot < MSSL_KEEP_DOT)
		{
			Lost = S.LostAt[i] > 0 ? S.LostAt[i] : (Now > 0 ? Now : 0.0001f);
			if (Now - Lost >= MSSL_GRACE - 0.001f)
				continue;
		}
		S.LostAt[Kept] = Lost;
		S.Lock[Kept++] = S.Lock[i];
	}
	if (Kept != S.Count)
	{
		S.Count = Kept;
		Changed |= MSSL_LOCKS_CHANGED;
	}
	// the lock being built: kept while it can be, else the nearest the crosshair
	unsigned Want = 0;
	const msslcand_t *b = S.Build ? MSSmart_Find(C, n, S.Build) : NULL;
	if (S.Count < MSSL_MAX)
	{
		if (b && b->Seen && b->Dot >= MSSL_START_DOT && !MSSmart_Locked(S, b->Key))
			Want = b->Key;
		else
		{
			float Best = MSSL_START_DOT;
			for (int i = 0; i < n; i++)
				if (C[i].Seen && C[i].Dot >= Best && !MSSmart_Locked(S, C[i].Key))
				{
					Best = C[i].Dot;
					Want = C[i].Key;
				}
		}
	}
	if (Want != S.Build)
	{
		S.Build = Want;
		S.BuildStart = Now;
		Changed |= MSSL_BUILD_CHANGED;
	}
	if (S.Build && Now - S.BuildStart >= LockTime - 0.001f)
	{
		S.LostAt[S.Count] = 0;
		S.Lock[S.Count++] = S.Build;
		S.Build = 0;
		Changed |= MSSL_LOCKS_CHANGED | MSSL_BUILD_CHANGED;
	}
	return Changed;
}
// How far the lock being built has come, 0 to 1
static inline float MSSmart_Progress(const mssmartset_t &S, float Now, float LockTime)
{
	if (!S.Build || LockTime <= 0)
		return 0;
	float p = (Now - S.BuildStart) / LockTime;
	return p < 0 ? 0 : (p > 1 ? 1 : p);
}

static inline void MSSmart_SelfTest(void (*Check)(bool Ok, const char *pszWhat))
{
	msslcand_t C[5];
	for (int i = 0; i < 5; i++)
	{
		C[i].Key = 10 + i;
		C[i].Dot = 0.99f - i * 0.002f;
		C[i].Seen = true;
	}
	mssmartset_t S;
	memset(&S, 0, sizeof(S));
	// one monster, 0.3 s
	int R = MSSmart_Step(S, 0.0f, 0.3f, C, 1);
	Check(S.Build == 10 && S.Count == 0 && (R & MSSL_BUILD_CHANGED) && !(R & MSSL_LOCKS_CHANGED), "smartlink: a monster in the cone starts a lock");
	R = MSSmart_Step(S, 0.1f, 0.3f, C, 1);
	Check(R == 0 && S.Count == 0 && fabs(MSSmart_Progress(S, 0.1f, 0.3f) - 1.0f / 3.0f) < 0.01f, "smartlink: a third of the way after 0.1 s, nothing sent");
	R = MSSmart_Step(S, 0.2f, 0.3f, C, 1);
	Check(S.Count == 0, "smartlink: no lock at 0.2 s");
	R = MSSmart_Step(S, 0.3f, 0.3f, C, 1);
	Check(S.Count == 1 && S.Lock[0] == 10 && S.Build == 0 && (R & MSSL_LOCKS_CHANGED), "smartlink: locked at 0.3 s");
	// three at most, the nearest the crosshair first
	memset(&S, 0, sizeof(S));
	float T = 0;
	for (int k = 0; k < 20; k++, T += 0.1f)
		MSSmart_Step(S, T, 0.3f, C, 5);
	Check(S.Count == 3 && S.Lock[0] == 10 && S.Lock[1] == 11 && S.Lock[2] == 12 && S.Build == 0, "smartlink: three locks at most, nearest the crosshair first");
	// one that dies or goes out of sight is dropped at once, the rest stay
	C[1].Seen = false;
	R = MSSmart_Step(S, T, 0.3f, C, 5);
	Check(S.Count == 3 && MSSmart_Locked(S, 11), "smartlink: a lock out of sight holds a moment");
	T += 1.0f;
	R = MSSmart_Step(S, T, 0.3f, C, 5);
	Check(S.Count == 2 && S.Lock[0] == 10 && S.Lock[1] == 12 && (R & MSSL_LOCKS_CHANGED), "smartlink: a lock out of sight a second is dropped");
	Check(S.Build == 13, "smartlink: and the room it leaves starts another lock");
	C[1].Seen = true;
	// a lock inside the keep cone but outside the start cone holds; outside the keep cone it goes
	C[0].Dot = 0.8f;
	MSSmart_Step(S, T + 0.1f, 0.3f, C, 5);
	Check(MSSmart_Locked(S, 10), "smartlink: a lock holds between the start and the keep cone");
	C[0].Dot = 0.6f;
	MSSmart_Step(S, T + 0.2f, 0.3f, C, 5);
	Check(MSSmart_Locked(S, 10), "smartlink: a lock just outside the keep cone holds a moment");
	C[0].Dot = 0.99f;
	MSSmart_Step(S, T + 0.5f, 0.3f, C, 5);
	C[0].Dot = 0.6f;
	MSSmart_Step(S, T + 0.6f, 0.3f, C, 5);
	MSSmart_Step(S, T + 1.4f, 0.3f, C, 5);
	Check(MSSmart_Locked(S, 10), "smartlink: back in the cone, the moment starts over");
	MSSmart_Step(S, T + 1.7f, 0.3f, C, 5);
	Check(!MSSmart_Locked(S, 10), "smartlink: a lock out of the keep cone a second is dropped");
	T += 1.7f;
	// a dead monster (not listed)
	bool Had = MSSmart_Locked(S, 12);
	MSSmart_Step(S, T + 0.1f, 0.3f, C + 3, 2);
	Check(Had && !MSSmart_Locked(S, 12), "smartlink: a monster no longer listed loses its lock");
	// nothing in the cone, or not seen, builds nothing
	memset(&S, 0, sizeof(S));
	msslcand_t Out[2] = {{20, 0.9f, true}, {21, 0.999f, false}};
	R = MSSmart_Step(S, 0, 0.3f, Out, 2);
	Check(R == 0 && S.Build == 0 && S.Count == 0, "smartlink: outside the cone or out of sight builds nothing");
	// a lock in progress keeps its monster though another is nearer; it starts over when the monster leaves
	memset(&S, 0, sizeof(S));
	msslcand_t Two[2] = {{30, 0.98f, true}, {31, 0.97f, true}};
	MSSmart_Step(S, 0, 0.3f, Two, 2);
	Two[1].Dot = 0.999f;
	MSSmart_Step(S, 0.1f, 0.3f, Two, 2);
	Check(S.Build == 30 && S.BuildStart == 0, "smartlink: a lock being built stays on its monster");
	Two[0].Dot = 0.5f;
	MSSmart_Step(S, 0.2f, 0.3f, Two, 2);
	Check(S.Build == 31 && S.BuildStart == 0.2f && S.Count == 0, "smartlink: it starts over on the next when its monster leaves");
	// a quicker roll locks sooner
	memset(&S, 0, sizeof(S));
	MSSmart_Step(S, 0, 0.18f, Two + 1, 1);
	MSSmart_Step(S, 0.1f, 0.18f, Two + 1, 1);
	MSSmart_Step(S, 0.2f, 0.18f, Two + 1, 1);
	Check(S.Count == 1, "smartlink: a shorter lock time locks sooner");
}
