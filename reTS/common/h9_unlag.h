// ---- H9 Strategy: where somebody was a moment ago ------------------------------------------------------------------------------------------------
// The engine puts the PLAYERS back where a shooter saw them while his shot is traced, by his ping; whoever is no player (AI soldiers, mutants, zone
// defenders, vehicles) it leaves where he is by then. This is the track of one such thing and the questions put to it; dlls/h9_unlag.cpp keeps the
// tracks and moves the things. The shooter's game says what moment of the server's clock its last picture showed (Moment, the command's
// impact_position[1], which only a helicopter's pilot uses besides), so nothing is guessed from the ping.
// No engine in here; tested by cl_dll/tests/unlag_test.cpp.
#pragma once

#include <math.h>

namespace h9unlag
{
const int kKeys = 64;
const float kApart = 0.012f; // seconds between two keys that are kept
const float kRest = 0.15f;   // a thing unmoved this long stood still until its next key
const float kJump = 200.0f;  // units between two keys: it was put there, it did not go

struct Key
{
	float t;
	float o[3], a[3]; // origin, angles
};

// The last places, the oldest overwritten. A key is a CHANGE of place: an AI soldier steps ten times a second, a vehicle each frame.
struct Track
{
	Key k[kKeys];
	int n = 0;    // keys held
	int head = 0; // where the next goes
	float seen = 0;

	const Key& Back(int i) const { return k[(head - 1 - i + 2 * kKeys) % kKeys]; } // 0 the newest
};

inline void Push(Track& r, float t, const float* o, const float* a)
{
	Key& k = r.k[r.head];
	k.t = t;
	for (int i = 0; i < 3; i++)
		k.o[i] = o[i], k.a[i] = a[i];
	r.head = (r.head + 1) % kKeys;
	if (r.n < kKeys)
		r.n++;
}

// It is at `o` at time `now` (called each frame); if that is a new place it came there at `t`, a little before.
inline void Record(Track& r, float now, float t, const float* o, const float* a)
{
	if (r.n > 0 && now < r.Back(0).t)
		r.n = r.head = 0; // a clock begun anew
	r.seen = now;
	if (r.n == 0)
	{
		Push(r, t, o, a);
		return;
	}
	const Key was = r.Back(0);
	bool moved = false;
	for (int i = 0; i < 3; i++)
		moved = moved || o[i] != was.o[i] || a[i] != was.a[i];
	if (!moved)
		return;
	if (t <= was.t)
		t = now;
	if (t - was.t > kRest)
		Push(r, t - 0.1f, was.o, was.a); // it stood there until a step ago
	else if (r.n > 1 && was.t - r.Back(1).t < kApart)
		r.head = (r.head - 1 + kKeys) % kKeys, r.n--; // too near the one before: this one in its place
	Push(r, t, o, a);
}

inline float Turn(float from, float to, float f)
{
	float d = to - from;
	d -= 360.0f * floorf((d + 180.0f) / 360.0f);
	return from + d * f;
}

// Where it was at `t`: between the two keys about it, or with `hold` at the earlier one (it is drawn where its last word put it).
// Before the first key: the first. False with no track.
inline bool At(const Track& r, float t, bool hold, float* o, float* a)
{
	if (r.n == 0)
		return false;
	int i = 0;
	while (i < r.n - 1 && r.Back(i).t > t)
		i++;
	const Key& from = r.Back(i);
	const Key& to = i > 0 ? r.Back(i - 1) : from;
	float f = i > 0 && !hold && to.t > from.t ? (t - from.t) / (to.t - from.t) : 0.0f;
	f = f < 0 ? 0 : f > 1 ? 1 : f;
	float jump = 0;
	for (int j = 0; j < 3; j++)
		jump += (to.o[j] - from.o[j]) * (to.o[j] - from.o[j]);
	if (jump > kJump * kJump)
		f = f < 0.5f ? 0.0f : 1.0f;
	for (int j = 0; j < 3; j++)
	{
		o[j] = from.o[j] + (to.o[j] - from.o[j]) * f;
		a[j] = Turn(from.a[j], to.a[j], f);
	}
	return true;
}

// How a client draws somebody (Xash and StudioModelRenderer::StudioSetUpTransform): one that walks by steps GLIDES from his last place to this one
// over the time of a step; a PLAYER is where he was ex_interp ago; a VEHICLE too, with bounds of its own (h9_vehicle_view.cpp); anything else STANDS
// where the last word put it.
enum Drawn { GLIDES, STANDS, PLAYER, VEHICLE };

// How long before the moment of the picture he was where the picture shows him. `lerp`: the shooter's own (the command's lerp_msec, seconds).
inline float Late(Drawn drawn, float lerp)
{
	const float least = drawn == VEHICLE ? 0.03f : 0.0f;
	return drawn == GLIDES ? 0.1f : drawn == STANDS ? 0.0f : lerp < least ? least : lerp > 0.1f ? 0.1f : lerp;
}

// The moment of the server's clock his picture showed, as the command carries it: whole numbers from -1 down, four seconds round. 0: nothing said.
// Below 0, for a helicopter's pilot has his look in that field and it is above (h9_heli_move.h LookOfCmd).
const int kRound = 4000;
inline float ToCmd(float clock) { return -1.0f - (float)((long long)(clock * 1000.0f + 0.5f) % kRound); }

// How long ago that was at `clock`, never less than nothing nor more than `cap`. False when nothing was said.
inline bool Ago(float cmd, float clock, float cap, float& ago)
{
	const int said = (int)(-cmd + 0.5f) - 1;
	if (said < 0 || said >= kRound)
		return false;
	int ms = (int)((long long)(clock * 1000.0f + 0.5f) % kRound) - said;
	if (ms < 0)
		ms += kRound;
	if (ms > kRound * 7 / 8)
		ms = 0; // his clock runs a little before the server's
	ago = ms * 0.001f;
	if (ago > cap)
		ago = cap;
	return true;
}

// Whether a ball of radius `r` at `at` touches the way from `src` along the unit `dir`, `length` long.
inline bool Near(const float* src, const float* dir, float length, const float* at, float r)
{
	float along = 0, d2 = 0;
	for (int i = 0; i < 3; i++)
		along += (at[i] - src[i]) * dir[i];
	along = along < 0 ? 0 : along > length ? length : along;
	for (int i = 0; i < 3; i++)
	{
		const float d = at[i] - src[i] - dir[i] * along;
		d2 += d * d;
	}
	return d2 <= r * r;
}
}
