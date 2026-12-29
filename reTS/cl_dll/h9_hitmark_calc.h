// ---- H9 Strategy: the hit marker, its rules and its shape ------------------------------------------------------------------------------
// No engine, tested by tests/hitmark_test.cpp. The server says what a shot of this player's did (H9StNote op 17: one byte, see Parse); the
// marker is a few strokes about the aim point: four ticks for a man, longer and gold for his head, four corner brackets for a machine, short
// grey ticks for a hit the armour shrugged off, and red and larger for the last hit. The kinds differ in shape as well as in colour.
#pragma once

#include <math.h>

namespace h9hit
{
const int OP_HITMARK = 17;
enum { NONE = 0, DULL = 1, ARMOUR = 2, HIT = 3, HEAD = 4, KILL = 8 }; // KILL is a flag on the others

struct Mark
{
	int kind = NONE; // with KILL
	int force = 0;   // 0 to 3
	float at = -100;
};

inline bool Parse(int byte, Mark& m)
{
	const int base = byte & 7;
	if (byte < 0 || byte > 63 || base < DULL || base > HEAD)
		return false;
	m.kind = byte & 15;
	m.force = (byte >> 4) & 3;
	return true;
}

inline float Life(int kind) { return (kind & KILL) ? 0.55f : ((kind & 7) == DULL ? 0.18f : 0.26f); }

// A hit that comes while the last marker shows takes its place, but not a kill's in its first moment.
inline bool Replaces(const Mark& old, int kind, float now)
{
	const float age = now - old.at;
	return !(old.kind & KILL) || (kind & KILL) || age < 0 || age > 0.30f;
}

struct Look
{
	float gap, len, width; // pixels at 1080 lines
	int r, g, b;
	float alpha;
};

// The marker `age` seconds after the hit: it opens a little at once and closes to its place, holds, and fades.
inline Look LookOf(int kind, int force, float age)
{
	Look l = {7, 9, 2.0f, 255, 255, 255, 0};
	const float life = Life(kind);
	if (kind == NONE || age < 0 || age >= life)
		return l;
	const float push = age < 0.08f ? 1.0f - age / 0.08f : 0.0f;
	switch (kind & 7)
	{
	case DULL: l.len = 5, l.width = 1.6f, l.r = 168, l.g = 172, l.b = 178; break;
	case ARMOUR: l.gap = 11, l.len = 7, l.r = 255, l.g = 178, l.b = 84; break;
	case HEAD: l.len = 13, l.r = 255, l.g = 214, l.b = 92; break;
	default: break;
	}
	if (kind & KILL)
	{
		l.gap += (kind & 7) == ARMOUR ? 6.0f : 2.0f, l.len += 5, l.width = 3.0f;
		l.r = 255, l.g = (kind & 7) == HEAD ? 120 : 64, l.b = 52;
	}
	l.gap += push * (3.0f + 1.5f * force);
	const float u = age / life;
	l.alpha = u < 0.5f ? 1.0f : 1.0f - (u - 0.5f) / 0.5f;
	if ((kind & 7) == DULL && !(kind & KILL))
		l.alpha *= 0.75f;
	return l;
}

// The strokes about (0, 0): x0, y0, x1, y1 each. Returns how many (at most 8).
const int STROKES = 8;
inline int StrokesOf(int kind, const Look& l, float out[STROKES][4])
{
	int n = 0;
	static const float side[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
	for (const float* s : side)
	{
		if ((kind & 7) == ARMOUR) // a corner: its two arms point toward the other corners
		{
			const float x = s[0] * l.gap, y = s[1] * l.gap;
			const float a[4] = {x, y, x - s[0] * l.len, y}, b[4] = {x, y, x, y - s[1] * l.len};
			for (int i = 0; i < 4; i++)
				out[n][i] = a[i], out[n + 1][i] = b[i];
			n += 2;
			continue;
		}
		const float k = 0.70710678f, a = l.gap * k, b = (l.gap + l.len) * k;
		out[n][0] = s[0] * a, out[n][1] = s[1] * a, out[n][2] = s[0] * b, out[n][3] = s[1] * b;
		n++;
	}
	return n;
}

// The sound of a hit: which, how loud (of 1) and how long after the last of its kind it may play again. An automatic's hits are a light
// tick each; the kill's is played whatever came before it.
struct Snd
{
	const char* file;
	float volume, gap;
};
inline Snd SoundOf(int kind)
{
	if (kind & KILL)
		return {"h9/strategy/hit_kill.wav", 0.75f, 0.0f};
	switch (kind & 7)
	{
	case HEAD: return {"h9/strategy/hit_head.wav", 0.55f, 0.05f};
	case ARMOUR: return {"h9/strategy/hit_metal.wav", 0.7f, 0.08f};
	case DULL: return {"h9/strategy/hit_dull.wav", 0.6f, 0.15f};
	default: return {"h9/strategy/hit_body.wav", 0.7f, 0.05f};
	}
}
} // namespace h9hit
