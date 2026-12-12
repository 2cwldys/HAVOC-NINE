// H9 weather, what lands on the player's own screen while he stands out in it: the arithmetic alone, no engine (h9_weather_screen.inl draws it,
// tests/weather_calc_test.cpp runs this). Rain leaves drops that sit, then the bigger ones run down and leave a trail; snow lands as flakes that melt
// into drops; sand hits as grit that is blown across. A place on the screen is in screen heights from the top left: y 0 to 1, x 0 to the aspect.
#pragma once

#include "h9_weather_calc.h"

namespace wxscreen
{

using wx::Clamp;
using wx::Lerp;
using wx::Smooth;

const int MAX_LENS = 160; // all on the screen at once
const float RUN_FASTEST = 0.55f; // a running drop, screen heights a second
const float HAZE_MOST = 0.24f;   // the sand's veil over the whole screen at its thickest, as alpha

enum Kind
{
	DROP,  // rain, or a flake melted
	FLAKE, // snow, before it melts
	GRIT   // sand
};

struct Lens
{
	int kind = DROP;
	float x = 0, y = 0, r = 0;      // the middle, and the radius, in screen heights
	float born = -100, life = 0;    // seconds
	float hold = -1;                // a drop: seconds it sits before it runs; below 0 it never runs
	float vx = 0, vy = 0;           // screen heights a second: a drop while it runs, grit while it flies
	float trail = 0;                // a running drop: the height it began to run from
	float seed = 0;                 // 0 to 1: its own wobble and picture
	bool acid = false;              // acid rain: green, and it fizzes as it runs
};

// How much more lands when the view is turned up to the sky, and less when it looks down: `fwdZ` is the view's forward height, -1 to 1.
inline float Look(float fwdZ) { return Lerp(0.12f, 1.9f, Smooth(-0.6f, 0.85f, fwdZ)); }

// So many a second. `into`: how far the view faces into the wind, -1 to 1, times how strong it is (0 to 1).
inline float RainRate(float rain, float fwdZ, float into) { return rain > 0.02f ? 6.5f * rain * Look(fwdZ) * (1.0f + 0.6f * Clamp(into, 0.0f, 1.0f)) : 0.0f; }
inline float SnowRate(float snow, float fwdZ, float into) { return snow > 0.02f ? 3.5f * snow * Look(fwdZ) * (1.0f + 0.9f * Clamp(into, 0.0f, 1.0f)) : 0.0f; }
inline float GritRate(float sand, float into) { return sand > 0.02f ? 55.0f * sand * (0.3f + 0.7f * Smooth(-0.3f, 0.8f, into)) : 0.0f; }

// The sand's veil, as alpha 0 to 1; `out` how far the eye is out under the sky.
inline float Haze(float sand, float out) { return HAZE_MOST * Smooth(0.0f, 0.9f, sand) * Clamp(out, 0.0f, 1.0f); }

// A drop's radius for rain this hard, `rnd` 0 to 1: a mist of small ones in a drizzle, big ones in a storm.
inline float DropRadius(float rain, float rnd) { return Lerp(0.005f, 0.019f, Clamp(rain, 0.0f, 1.0f)) * Lerp(0.6f, 1.35f, rnd); }

// Whether a drop of this radius runs down, and after how long: `rnd` 0 to 1. Below 0: it stays where it fell until it is gone.
inline float HoldFor(float r, float rnd) { return r > 0.011f && rnd < 0.65f ? Lerp(0.3f, 2.6f, rnd / 0.65f) : -1.0f; }

// 0 to 1: how much of it shows, `now` seconds; in fast, out over the last third, a running drop not before it is off the screen.
inline float Alpha(const Lens& l, float now)
{
	if (l.life <= 0)
		return 0;
	const float t = (now - l.born) / l.life;
	if (t < 0 || t >= 1)
		return 0;
	return Smooth(0.0f, l.kind == GRIT ? 0.1f : 0.03f, t) * (1.0f - Smooth(l.kind == GRIT ? 0.4f : 0.66f, 1.0f, t));
}

// A flake: 0 still a flake, 1 melted into a drop.
inline float Melt(const Lens& l, float now) { return l.kind == FLAKE && l.life > 0 ? Smooth(0.35f, 0.75f, (now - l.born) / l.life) : 0.0f; }

// Whether it has run its course.
inline bool Gone(const Lens& l, float now, float aspect)
{
	return l.life <= 0 || now < l.born || now - l.born >= l.life || l.y - l.r > 1.02f || l.x + l.r < -0.02f || l.x - l.r > aspect + 0.02f || l.r < 0.0015f;
}

// One step of `dt` seconds. Returns true the moment a drop begins to run.
inline bool Step(Lens& l, float now, float dt)
{
	if (l.kind == GRIT)
	{
		l.x += l.vx * dt;
		l.y += l.vy * dt;
		return false;
	}
	if (l.hold < 0 || now - l.born < l.hold)
		return false;
	const bool began = l.vy <= 0;
	if (began)
	{
		l.trail = l.y;
		l.vy = 0.02f;
		l.life = fmaxf(l.life, (now - l.born) + 8.0f); // it lives until it has run off the screen or dried away
	}
	// faster as it goes and the bigger it is, in little jerks as it gathers what lies in its way; it loses water as it runs
	const float jerk = 0.55f + 0.45f * sinf((now - l.born) * (7.0f + 5.0f * l.seed) + l.seed * 6.2831853f);
	l.vy = fminf(l.vy + dt * (0.35f + 18.0f * l.r) * jerk, RUN_FASTEST * Clamp(l.r / 0.015f, 0.4f, 1.0f));
	l.y += l.vy * dt * jerk;
	l.x += sinf((now - l.born) * 1.3f + l.seed * 9.0f) * 0.004f * dt;
	l.r = fmaxf(l.r - dt * 0.0012f, 0.0f);
	return began;
}

} // namespace wxscreen
