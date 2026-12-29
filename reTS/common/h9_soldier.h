// H9 Strategy: how infantry moves on a Strategy map (st_move; docs/STRATEGY.txt 10.6), as the game library, the client's prediction and
// pm_shared all work it out. No engine in here: plain functions of what is given, tested by cl_dll/tests/soldier_test.cpp.
//
//   TS's stunts are not there. He runs slower than TS's men; IN_RUN held (+speed) and forward he sprints, as long as his breath lasts, and
//   then he neither fires nor aims. +alt1 lays him down in the way he moves; +alt1, jump or crouch gets him up again.
//   Crouched a gun is steadier than standing, lying steadier still, as long as he hardly moves.
//
// HOW IT TRAVELS. The numbers: the server's, in the physinfo key "smv" (Tune), which the movement reads on both sides. What he does: the
// movement's own, predicted: SPRINT beside TS's stunt bits in iuser4, lying is TS's own pair of bits there, the breath he has spent is
// fuser2 and the clock of lying down and getting up is fuser3 (both widened in delta.lst for the player's own data).
#pragma once

#include <math.h>
#include <stdio.h>

namespace h9move
{
const char* const kKey = "smv";

enum { SPRINT = 0x1000000 };              // iuser4: he sprints. Not a word of h9_gore_parts.h, whatever stands beside it
enum { LYING = 0x24 };                    // iuser4: TSSTUNT_PRONE | TSSTUNT_SLIDE, lying where a dive ended
enum { STAGGER = 0x40001 };               // iuser4: TSSTUNT_STOP | TSSTUNT_ROLL, held or rolling: he can neither sprint nor lie down

const float kDown = 0.45f;                // seconds from his feet to the ground, in which he slides out and cannot fire
const float kUp = 0.35f;                  // and back to a crouch
const float kRaise = 0.25f;               // the gun comes up, after a sprint and after either of the two
const float kFresh = 0.2f;                // the share of his breath he needs to begin a sprint
const float kStillMost = 20.0f, kMoving = 110.0f; // units a second: up to the first the stance counts in full, from the second not at all

struct Tune
{
	bool on = false;          // TS's stunts are off
	float run = 0, sprint = 0; // units a second, of a man of class speed 1.00; run 0: his speed is what it was (a Mech), and he neither sprints nor lies down
	float tire = 7, rest = 8; // seconds: a full breath, and to get it back
	float crawl = 60;         // units a second
	float pause = 1;          // seconds from getting up until he can lie down again
	float crouched = 1, lying = 1; // times the cone, the kick and what a round adds
	bool OnFoot() const { return on && run > 0; }
};

inline float Clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

inline void Write(const Tune& t, char* out, int cap)
{
	if (!t.on)
		snprintf(out, cap, "0");
	else if (t.run <= 0)
		snprintf(out, cap, "1");
	else
		snprintf(out, cap, "%d/%d/%d/%d/%d/%d/%d/%d", (int)(Clamp(t.run, 50, 2000) + 0.5f), (int)(Clamp(t.sprint, 50, 2000) + 0.5f), (int)(Clamp(t.tire, 0, 99) * 10 + 0.5f),
			(int)(Clamp(t.rest, 0.1f, 99) * 10 + 0.5f), (int)(Clamp(t.crawl, 0, 500) + 0.5f), (int)(Clamp(t.pause, 0, 7) * 10 + 0.5f),
			(int)(Clamp(t.crouched, 0.1f, 2) * 100 + 0.5f), (int)(Clamp(t.lying, 0.1f, 2) * 100 + 0.5f));
}

inline Tune Read(const char* key)
{
	Tune t;
	int v[8] = {};
	const int n = key ? sscanf(key, "%d/%d/%d/%d/%d/%d/%d/%d", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) : 0;
	t.on = n >= 1 && v[0] > 0;
	if (n < 8)
		return t;
	t.run = (float)v[0], t.sprint = (float)v[1], t.tire = v[2] * 0.1f, t.rest = v[3] * 0.1f, t.crawl = (float)v[4], t.pause = v[5] * 0.1f;
	t.crouched = v[6] * 0.01f, t.lying = v[7] * 0.01f;
	return t;
}

// ---- the sprint -----------------------------------------------------------------------------------------------------------------------

struct Keys
{
	bool run;              // the key
	bool hands;            // attack or attack2 held: the gun comes first
	float forward, side;   // what the movement keys ask for
	bool low;              // ducked or on the way down to it, lying, getting up
	bool held;             // on a ladder, in water to the chest, under a parachute, behind a mounted gun, staggered
};

// `spent`: the share of his breath that is gone, 0 to 1. Whoever ran out of it begins again only with kFresh of it back.
inline bool Sprints(const Tune& t, const Keys& k, bool was, float spent)
{
	return t.OnFoot() && t.tire > 0 && t.sprint > t.run && k.run && !k.hands && !k.low && !k.held && k.forward > 0 && fabsf(k.side) <= k.forward * 1.01f
		&& spent < (was ? 1.0f : 1.0f - kFresh);
}

inline float Breath(const Tune& t, float spent, bool sprints, float dt)
{
	return Clamp(spent + (sprints ? dt / (t.tire > 0.1f ? t.tire : 0.1f) : -dt / (t.rest > 0.1f ? t.rest : 0.1f)), 0, 1);
}

// Units a second for a man of class speed 1.00. clock > 0 and lying: on the way down, he slides and does not walk.
inline float Speed(const Tune& t, bool sprints, bool lying, float clock) { return lying ? (clock > 0 ? 0 : t.crawl) : sprints ? t.sprint : t.run; }

// ---- lying down and getting up --------------------------------------------------------------------------------------------------------

// One clock does for all: lying it is what is left of kDown; not lying what is left of the pause until he can lie down again, whose first
// kUp seconds he is still getting up.
struct Lie
{
	bool lying = false;
	float clock = 0;
};
// The clock runs in whole milliseconds on both sides. It crosses the net as `ms + a quarter` cut to a whole number (delta.lst), so the
// client goes on from the server's very number: at 40 or 100 frames a second the end of getting up falls on a command to the millisecond, and
// a clock a hair off on one side stood him up a command early there.
inline float Grid(float s) { return s > 0 ? floorf(s * 1000 + 0.5f) * 0.001f : 0; }
inline float Wire(float s) { const float ms = s > 0 ? floorf(s * 1000 + 0.5f) : 0; return ms > 0 ? (ms + 0.25f) * 0.001f : 0; }
inline float PauseOf(const Tune& t) { return t.pause > kUp + 0.05f ? t.pause : kUp + 0.05f; }
inline bool GettingUp(const Tune& t, bool lying, float clock) { return !lying && Grid(clock) > PauseOf(t) - kUp + 0.0005f; }

struct Ask
{
	bool key;      // +alt1 pressed now
	bool up;       // jump or crouch pressed now
	bool ground;   // he stands on something
	bool can;      // nothing of Keys::held
	bool falls;    // the ground went from under him and he falls
};

enum Turn { NOTHING, DOWN, UP };
inline Turn Step(const Tune& t, Lie& l, const Ask& a, float dt)
{
	l.clock = Grid(l.clock - dt);
	if (l.lying)
	{
		if (!t.OnFoot() || !a.can || a.falls || (l.clock <= 0 && (a.key || a.up)))
		{
			l.lying = false;
			l.clock = PauseOf(t);
			return UP;
		}
		return NOTHING;
	}
	if (t.OnFoot() && a.key && a.ground && a.can && l.clock <= 0)
	{
		l.lying = true;
		l.clock = kDown;
		return DOWN;
	}
	return NOTHING;
}

// Whether his hands are taken: no round, no aim. The gun is up kRaise after the last moment of it.
inline bool HandsBusy(const Tune& t, int stunt, float clock)
{
	if (!t.OnFoot())
		return false;
	const bool lying = (stunt & LYING) == LYING;
	return (stunt & SPRINT) != 0 || (lying && clock > 0) || GettingUp(t, lying, clock);
}

// ---- the stance and the gun ----------------------------------------------------------------------------------------------------------

// Times the cone, the kick and what each round adds to the cone.
inline float Steady(const Tune& t, bool ducked, int stunt, float speed)
{
	if (!t.OnFoot())
		return 1;
	const float full = (stunt & LYING) == LYING ? t.lying : ducked ? t.crouched : 1;
	return full + (1 - full) * Clamp((speed - kStillMost) / (kMoving - kStillMost), 0, 1);
}
} // namespace h9move
