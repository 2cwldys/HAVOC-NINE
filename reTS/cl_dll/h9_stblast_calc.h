// H9 Strategy: what a blast looks like, the arithmetic (no engine; tests/stblast_test.cpp). docs\STRATEGY.txt 10.2k.
//
// TS's smoke is additive: 48 puffs in one place, each of which ADDS up to 6 of 255 to what is behind it, for two to eight seconds. On a dark
// floor that is grey smoke. On Rustwater's pale one it is a white light nobody sees through. Here the smoke covers what is behind it instead, a
// little, and the fire is over sooner. A bigger blast is wider, not denser, and blasts close together share one cloud.
#pragma once

#include <math.h>

namespace h9blast
{
inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

const float NEAR_UNITS = 320.0f, NEAR_SECONDS = 1.5f; // blasts this close and this soon after each other share their smoke and fire

struct Look
{
	int fire;         // puffs of fire
	float fireSize;   // half of one, units
	float fireRate;   // its ten frames, a second (and up to 6 more)
	float glint;      // the flash's half size
	int smoke;        // puffs of smoke
	float scale;      // one's full size, times the sprite's 64 units
	float alpha;      // what its middle hides at most
	float spread;     // how far from the blast they stand, units
	float life, rise; // seconds, units a second
};

// mag: the blast's damage (a frag 110, a light rocket and a tank's shell 200 to 500); before: how many others were near it just now
inline Look LookOf(float mag, int before)
{
	const float s = Clamp(sqrtf(mag / 110.0f), 0.75f, 1.6f), share = 1.0f / (1.0f + 0.8f * (float)(before < 0 ? 0 : before));
	Look l;
	l.fire = (int)(3.0f + 4.0f * share + 0.5f);
	l.fireSize = 55.0f * s;
	l.fireRate = 30.0f;
	l.glint = 180.0f * s * (0.5f + 0.5f * share);
	l.smoke = (int)(3.0f + 5.0f * share + 0.5f);
	l.scale = 1.15f * s;
	l.alpha = 0.25f * (0.25f + 0.75f * share);
	l.spread = 46.0f * s;
	l.life = 1.7f;
	l.rise = 26.0f;
	return l;
}

// where the smoke's i-th puff of n begins, from the blast; turn: any angle, so that no two blasts are alike
inline void PuffAt(const Look& l, int i, float turn, float out[3])
{
	const float a = turn + 2.39996f * (float)i, r = l.spread * sqrtf(((float)i + 0.5f) / (float)l.smoke);
	out[0] = cosf(a) * r, out[1] = sinf(a) * r;
	out[2] = l.spread * (0.35f + 0.9f * (float)((i * 5) % l.smoke) / (float)l.smoke);
}
} // namespace h9blast
