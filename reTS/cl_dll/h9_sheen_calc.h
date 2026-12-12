// ---- H9 rarity sheen: the rules alone, with no engine (tested by tests/sheen_test.cpp) -------------------------------------------
// What the server says each player holds (msscript's sheen.cpp, in the user message MSSlots, op 3) and when the pass of light runs
// along it. h9_sheen.cpp is the engine's part; the light itself is drawn by the renderer (gl_studio.c, R_StudioSheenAdd).
//
// The message: byte 3; byte flags (1: the whole list: every player not in it holds nothing rolled); byte n tiers; n x {byte r, g, b};
// byte count; count x {byte player, byte what}. what: 0 nothing rolled; else the tier + 1 in the low 4 bits (msscript's tiers: 1 Worn,
// 2 Sound, 3 Fine, 4 Prized, 5 Singular), the wear in the high 4 (0 as new, 15 broken).
//
// The pass: every Period seconds (by the tier, longer the more worn) the band runs along the weapon in Duration seconds, from before
// its one end to past the other, fading in and out; Strength by the tier, fainter the more worn. Each player's passes start at his own
// time (Seed), so a crowd does not flash together.
#pragma once

#include <math.h>
#include <string.h>

namespace h9sheen
{
const int OP = 3;
const int PROTOCOL = 2;	   // _msslots: a game that reads op 3 (and MSSlots' own ops 1 and 2)
const int MAX_PLAYERS = 129; // indexes 1..128
const int TIERS = 8;
const float DURATION = 1.1f; // seconds the band takes along the weapon
const float MAGIC = 9219.0f; // gl_studio.c's H9_SHEEN_MAGIC, in curstate.fuser4

struct Rgb
{
	int r, g, b;
};

// msscript's own colours (rolls.cpp g_MSTiers), until a server sends its own
inline Rgb DefaultColour(int tier)
{
	static const Rgb c[5] = {{160, 160, 160}, {60, 220, 60}, {60, 120, 255}, {170, 60, 230}, {255, 200, 40}};
	return c[tier < 0 ? 0 : (tier > 4 ? 4 : tier)];
}

struct State
{
	unsigned char what[MAX_PLAYERS];
	int tiers;		 // colours the server sent, 0: the defaults
	Rgb colour[TIERS];
	void Clear()
	{
		memset(what, 0, sizeof(what));
		tiers = 0;
	}
	// a player's tier (0 Worn .. ), -1: nothing rolled in his hands
	int Tier(int player) const
	{
		return player > 0 && player < MAX_PLAYERS && what[player] ? (what[player] & 15) - 1 : -1;
	}
	int Wear(int player) const
	{
		return player > 0 && player < MAX_PLAYERS ? what[player] >> 4 : 0;
	}
	Rgb Colour(int tier) const
	{
		return tier >= 0 && tier < tiers ? colour[tier] : DefaultColour(tier);
	}
};

// The message's bytes into the state. False (and the state untouched) when it is not one this client reads
inline bool Decode(const unsigned char* p, int size, State& s)
{
	if (!p || size < 4 || p[0] != OP)
		return false;
	const int flags = p[1], ntiers = p[2];
	int i = 3 + ntiers * 3;
	if (i >= size)
		return false;
	const int count = p[i++];
	if (i + count * 2 > size)
		return false;
	if (flags & 1)
		memset(s.what, 0, sizeof(s.what));
	if (ntiers > 0)
	{
		s.tiers = ntiers < TIERS ? ntiers : TIERS;
		for (int t = 0; t < s.tiers; t++)
			s.colour[t] = Rgb{p[3 + t * 3], p[4 + t * 3], p[5 + t * 3]};
	}
	for (int k = 0; k < count; k++, i += 2)
		if (p[i] > 0 && p[i] < MAX_PLAYERS)
			s.what[p[i]] = p[i + 1];
	return true;
}

// The seconds between two passes, by the tier and the wear
inline float Period(int tier, int wear)
{
	static const float base[5] = {16.0f, 12.0f, 9.5f, 7.5f, 6.0f};
	const float w = (wear < 0 ? 0 : (wear > 15 ? 15 : wear)) / 15.0f;
	return base[tier < 0 ? 0 : (tier > 4 ? 4 : tier)] * (1.0f + 0.8f * w);
}

// The strength at the band's middle at full, by the tier and the wear, times the player's scale (cl_h9_rarity_sheen)
inline float Strength(int tier, int wear, float scale)
{
	static const float base[5] = {0.30f, 0.45f, 0.60f, 0.75f, 0.90f};
	const float w = (wear < 0 ? 0 : (wear > 15 ? 15 : wear)) / 15.0f;
	float s = base[tier < 0 ? 0 : (tier > 4 ? 4 : tier)] * (1.0f - 0.6f * w) * scale;
	return s < 0 ? 0 : (s > 1.5f ? 1.5f : s);
}

// The pass at this time: true while it runs, with its strength now (faded in and out) and the band's place along the weapon
// (-0.25 to 1.25: it comes in from before one end and leaves past the other)
inline bool PassAt(int tier, int wear, double time, int seed, float scale, float& strength, float& pos)
{
	strength = pos = 0;
	if (tier < 0 || scale <= 0)
		return false;
	const double period = Period(tier, wear);
	double at = fmod(time + seed * 0.618034 * period, period);
	if (at < 0)
		at += period;
	if (at >= DURATION)
		return false;
	const float x = (float)(at / DURATION);
	strength = Strength(tier, wear, scale) * sinf(3.14159265f * x);
	pos = -0.25f + 1.5f * x;
	return strength > 0.001f;
}
} // namespace h9sheen
