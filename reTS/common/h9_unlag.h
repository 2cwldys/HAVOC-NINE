// ---- H9 Strategy: where a shooter's picture had somebody -----------------------------------------------------------------------------------------
// The engine's lag compensation knows players alone, goes by the ping, and guesses. This does not guess: the shooter's game says what moment of the
// server's clock its last picture showed (ToCmd, the command's impact_position[1], which only a helicopter's pilot uses besides) and how old its news
// were then (NewsToCmd, impact_position[2], which only the seats use besides: packets come late, and its clock runs on), the server keeps what it
// sent of everybody and when (Track), and Shown draws the picture again by the rules of the client: StudioSetUpTransform for whoever walks
// by steps, the engine's history of places for a player, h9veh::Track for a vehicle.
// No engine in here; tested by cl_dll/tests/unlag_test.cpp. dlls/h9_unlag.cpp keeps the tracks and moves the things.
#pragma once

#include <math.h>

namespace h9unlag
{
const int kKeys = 96;
const int kViewers = 128;
const float kApart = 0.008f; // seconds between two keys that are kept: a key for every frame of a server of 100, whoever's packet went in it
const float kJump = 100.0f;  // units between two packets: the engine takes it for a teleport (sv_maxvelocity 2000 / 20) and draws nothing between
const float kVehJump = 400.0f; // the same of a vehicle (h9veh::TRACK_JUMP)
const float kGone = 0.5f;    // not sent for so long before the picture: he was not in it

struct Key
{
	float t;    // the time the client draws it by: the entity's animtime; a vehicle's is the packet's
	float sent; // the server's clock in the packet
	float o[3], a[3]; // origin, angles
	unsigned who[kViewers / 32]; // whose packets had it: with another cl_updaterate he passed over a soldier's step that others got, and drew from the one before

	bool Told(int viewer) const { return (who[viewer / 32] >> (viewer % 32) & 1) != 0; }
};

// What was sent of one thing, the oldest overwritten.
struct Track
{
	Key k[kKeys];
	int n = 0;      // keys held
	int head = 0;   // where the next goes
	float seen = 0; // the last packet it was in, whether or not that was a new key
	float told[kViewers] = {}; // the last of each viewer's

	const Key& Back(int i) const { return k[(head - 1 - i + 2 * kKeys) % kKeys]; } // 0 the newest
	Key& Last() { return k[(head - 1 + kKeys) % kKeys]; }
};

// The last key was in `viewer`'s packet of the clock `sent` too.
inline void Tell(Track& r, float sent, int viewer)
{
	r.Last().who[viewer / 32] |= 1u << (viewer % 32);
	r.told[viewer] = sent;
}

// `viewer`'s packet of the clock `sent` has it at `o`, by the time `t`. As in the client, a state with the time of the one before is no new place.
inline bool Record(Track& r, float sent, float t, const float* o, const float* a, int viewer = 0)
{
	if (r.n > 0 && sent < r.seen - 1)
		r.n = r.head = 0; // a clock begun anew
	if (r.n == 0)
		for (float& f : r.told)
			f = -1000;
	r.seen = sent;
	if (r.n > 0 && t < r.Back(0).t + 0.0015f)
	{
		Tell(r, sent, viewer);
		return false;
	}
	const bool near = r.n > 1 && r.Back(0).t - r.Back(1).t < kApart;
	if (near)
		r.head = (r.head - 1 + kKeys) % kKeys, r.n--; // too near the one before: this one in its place, for those who got that one too
	Key& k = r.k[r.head];
	if (!near)
		for (unsigned& w : k.who)
			w = 0;
	k.t = t;
	k.sent = sent;
	for (int i = 0; i < 3; i++)
		k.o[i] = o[i], k.a[i] = a[i];
	r.head = (r.head + 1) % kKeys;
	if (r.n < kKeys)
		r.n++;
	Tell(r, sent, viewer);
	return true;
}

inline float Turn(float from, float to, float f)
{
	float d = to - from;
	d -= 360.0f * floorf((d + 180.0f) / 360.0f);
	return from + d * f;
}

// How a client draws somebody: one that walks by steps GLIDES from his last place to this one over the time between the two, and past it until the
// next comes; or STANDS where the last word put him and only turns so; a PLAYER is where he was ex_interp ago; a VEHICLE too, with bounds of its own.
enum Drawn { GLIDES, STANDS, PLAYER, VEHICLE };

inline float Late(Drawn drawn, float lerp)
{
	const float least = drawn == VEHICLE ? 0.03f : 0.0f;
	return drawn == GLIDES || drawn == STANDS ? 0.0f : lerp < least ? least : lerp > 0.1f ? 0.1f : lerp;
}

// Where the picture of the moment `m` had it, drawn by the packets up to the clock `news`. `lerp`: the shooter's ex_interp (the command's lerp_msec,
// seconds). `viewer`: whose picture; by what was in his packets alone. False: it was not in the picture.
inline bool Shown(const Track& r, Drawn drawn, float m, float news, float lerp, float* o, float* a, int viewer = 0)
{
	if (r.n == 0 || m - r.told[viewer] > kGone)
		return false;
	// the key he got before the i-th; i itself where there is none
	auto older = [&r, viewer](int i) {
		for (int j = i + 1; j < r.n; j++)
			if (r.Back(j).Told(viewer))
				return j;
		return i;
	};
	int i = older(-1);
	if (i < 0)
		return false;
	for (int j; r.Back(i).sent > news + 0.003f && (j = older(i)) != i;) // (the command has both in whole milliseconds)
		i = j;
	const float jump = drawn == VEHICLE ? kVehJump : kJump;
	// the key before the i-th; the i-th itself where there is none or it was put here from afar
	auto before = [&r, jump, older](int i) -> const Key& {
		const Key &k = r.Back(i), &p = r.Back(older(i));
		const float x = k.o[0] - p.o[0], y = k.o[1] - p.o[1], z = k.o[2] - p.o[2];
		return x * x + y * y + z * z > jump * jump ? k : p;
	};
	const Key *to = &r.Back(i), *from = &before(i);
	float f;
	if (drawn == GLIDES || drawn == STANDS)
	{
		// he sets out from the place before as the client's clock passes the time of the last one, and is there a step's time later
		f = m < to->t + 1 && to->t > from->t ? (m - to->t) / (to->t - from->t) : 0;
		f = f < -2 ? -2 : f > 3 ? 3 : f;
	}
	else
	{
		const float t = m - Late(drawn, lerp);
		while (from != to && t <= from->t)
		{
			const Key* const next = &before(i = older(i));
			to = from;
			from = next;
		}
		f = to->t > from->t ? (t - from->t) / (to->t - from->t) : 1;
		const float most = drawn == PLAYER ? 1.2f : 1.0f; // the engine carries a player on for a fifth of the way
		f = f < 0 ? 0 : f > most ? most : f;
	}
	for (int j = 0; j < 3; j++)
	{
		o[j] = drawn == STANDS ? to->o[j] : from->o[j] + (to->o[j] - from->o[j]) * f;
		a[j] = Turn(from->a[j], to->a[j], f);
	}
	return true;
}

// The moment of the server's clock his picture showed, as the command carries it: whole numbers from -1 down, four seconds round. 0: nothing said.
// Below 0, for a helicopter's pilot has his look in that field and it is above (h9_heli_move.h LookOfCmd).
const int kRound = 4000;
inline float ToCmd(float clock) { return -1.0f - (float)((long long)(clock * 1000.0f + 0.5f) % kRound); }

// How long ago that was at `clock`, never more than `cap`; below 0 when the server's clock has not come to the packet's end yet. False: nothing said.
inline bool Ago(float cmd, float clock, float cap, float& ago)
{
	const int said = (int)(-cmd + 0.5f) - 1;
	if (said < 0 || said >= kRound)
		return false;
	int ms = (int)((long long)(clock * 1000.0f + 0.5f) % kRound) - said;
	if (ms < 0)
		ms += kRound;
	if (ms > kRound * 7 / 8)
		ms -= kRound; // his clock runs a little before the server's
	ago = ms * 0.001f;
	if (ago > cap)
		ago = cap;
	return true;
}

// How old his newest packet was in that picture, below 0 when his clock had not come to it yet; whole milliseconds, below 0 as a field, for the seats'
// aim is above (h9_vehicle_calc.h AimToCmd).
inline float NewsToCmd(float age) { return -1000.0f - floorf((age < -0.5f ? -0.5f : age > 1 ? 1 : age) * 1000.0f + 0.5f); }
inline float NewsOfCmd(float field) { return field <= -500 && field >= -2000 ? (-field - 1000.0f) * 0.001f : 0; }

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
