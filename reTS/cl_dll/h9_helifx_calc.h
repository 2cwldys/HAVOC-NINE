// ---- H9 Strategy: what a helicopter's damage and its flight look and sound like: the arithmetic (h9_helifx.cpp), no engine ----
#pragma once
#include <cmath>

namespace h9helifx
{
inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// How hard the rotor works: 0 at a hover or coming down, 1 climbing well or at full speed.
inline float Load(float speed, float climb) { return Clamp(Clamp(speed / 1100.0f, 0, 1) * 0.7f + Clamp(climb / 320.0f, 0, 1) * 0.6f, 0, 1); }

struct Voice
{
	float vol;
	int pitch;
};
// The blades (the server starts and stops this loop by the same base, h9_heli_server.h AirSounds). deep: the gunship's
inline Voice Blades(float rotor, float load, bool inside, bool deep)
{
	Voice v;
	v.vol = Clamp((0.25f + 0.75f * rotor) * (0.70f + 0.30f * load), 0.2f, 1.0f) * (inside ? 0.55f : 1.0f);
	v.pitch = (int)((deep ? 42 : 45) + 60 * rotor + 8 * load + 0.5f);
	return v;
}
// The turbine: it leads on the ground and at a slow rotor, the blades cover it in the air
inline Voice Turbine(float rotor, float load, bool inside, bool deep)
{
	Voice v;
	v.vol = Clamp(rotor * 3.0f, 0, 1) * (0.62f - 0.34f * Clamp(rotor * 0.6f + load * 0.4f, 0, 1)) * (inside ? 0.8f : 1.0f);
	v.pitch = (int)((deep ? 58 : 66) + 42 * rotor + 5 * load + 0.5f);
	return v;
}
const float BLADES_ATTN = 0.28f, TURBINE_ATTN = 0.5f, ROUGH_ATTN = 0.4f; // a ground vehicle's is 0.8

// The smoke of one place. level: 1 under two thirds of its health, 2 under a third
struct Smoke
{
	float gap;            // seconds between two puffs
	float scale, alpha, life, rise;
	unsigned char rgb[3];
};
inline Smoke SmokeOf(int level, bool burning, float speed)
{
	Smoke s;
	const float fast = Clamp(speed / 900.0f, 0, 1);
	if (level < 2)
		s = {0.15f, 0.55f, 0.20f, 1.5f, 26, {172, 172, 170}};
	else if (!burning)
		s = {0.10f, 0.85f, 0.36f, 2.3f, 30, {74, 73, 72}};
	else
		s = {0.085f, 1.05f, 0.46f, 2.6f, 36, {34, 33, 32}};
	s.gap *= 1.0f - 0.45f * fast; // a trail, not a row of dots
	return s;
}
} // namespace h9helifx
