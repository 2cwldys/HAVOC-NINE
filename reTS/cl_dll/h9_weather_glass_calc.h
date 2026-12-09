// H9 weather, panes of glass: what lies on each, when it counts as broken, what falls then and what comes in through the hole. No engine in it
// (h9_weather_glass.inl asks the engine and draws; tests/weather_ground_test.cpp runs this).
#pragma once

#include "h9_weather_calc.h"

namespace wxglass
{
using namespace wx;

// The sand that lies: nobody sends it, so each game makes it from the sandstorm it sees. A storm covers in about a minute, rain washes it away, else it goes
// slowly.
inline float SandLies(float now, float sand, float rain, float dt)
{
	const float gain = sand * 0.022f, loss = 0.0022f + 0.04f * rain, k = gain + loss;
	return gain / k + (now - gain / k) * expf(-k * dt);
}

const float GONE = 0.15f;    // seconds a pane is missing in plain view before it counts as broken
const float GATHER = 90.0f;  // seconds of weather until a new pane has as much on it as the rest of the map
const int MAX_PIECES = 40;   // out of one pane

struct Pane
{
	int index = 0;            // the entity's; 0: this place is free
	const void* model = nullptr;
	V3 lo, hi;                // in the world
	float seen = -100;        // the time it was last there
	float missing = 0;        // seconds it has been missing in plain view
	float told = -100;        // the time the game said it shattered
	bool broken = false;
	float share = 1;          // how much of what lies on the map is on it
	bool known = false, open = false; // whether the sky is over it, or beside it
	float flat = 0;           // seen from above, so much of its box is glass that lies or leans, 0 to 1
	float floor = 0;          // under it, once it is broken

	V3 Middle() const { return (lo + hi) * 0.5f; }
	// What falls stays on it. An upright pane does not, nor a glass front round a corner, which is all one brush.
	bool Lies() const { return flat >= 0.5f; }
	float Area() const { return (hi.x - lo.x) * (hi.y - lo.y) * flat; }

	// It is there, dt seconds after the last look, with so much falling (0 to 1). True: it has come back, a whole roof again and clean.
	bool Here(float time, float dt, float falls)
	{
		const bool back = broken;
		if (back)
		{
			broken = false;
			share = 0;
		}
		else
			share = fminf(1.0f, share + dt * falls / GATHER);
		missing = 0;
		seen = time;
		return back;
	}

	// It is not there though it would be seen. True: from now on it is broken.
	bool Missing(float time, float dt)
	{
		missing += dt;
		if (broken || (missing < GONE && time - told > 2.0f))
			return false;
		broken = true;
		return true;
	}

	// For the renderer (gl_nrground.c, R_PaneCover), which finds for each point of it whether the sky is there.
	float Pack(float snow, float water, float sand) const
	{
		if (broken)
			return 0;
		const float k[3] = {snow, water, sand};
		float v = 0, by = 1;
		for (int i = 0; i < 3; i++, by *= 256.0f)
			v += by * floorf(Clamp(k[i] * share, 0, 1) * 255.0f + 0.5f);
		return v;
	}

	// How many pieces fall when it breaks with so much of something on it, 0 to 1.
	int Pieces(float lying) const
	{
		const float on = open ? Clamp(lying * share, 0, 1) : 0.0f;
		if (on < 0.03f)
			return 0;
		const float n = Lies() ? on * (4.0f + Area() * (14.0f / 4096.0f)) : on * 5.0f;
		return (int)fminf(n + 0.5f, (float)MAX_PIECES);
	}
};

// What comes in through a hole, where the columns of the rain are too coarse for it. `thick` is how many there are in a cubic unit of air outside.
const float RAIN_THICK = 3.0e-6f, SNOW_THICK = 7.0e-6f, SAND_THICK = 6.0e-6f;
const float RAIN_SPEED = 1000, SNOW_SPEED = 75, SAND_SPEED = 150;

inline int InHole(const Pane& p, float thick, float amount)
{
	const float high = p.lo.z - p.floor;
	return high < 8.0f || !p.Lies() ? 0 : (int)Clamp(p.Area() * fminf(high, 600.0f) * thick * amount + 0.5f, 0, 48);
}

// The place of the i-th of them now: each falls from the hole to the floor, then begins again at another place of it. From the time alone, nothing is kept.
inline V3 DropInHole(const Pane& p, int i, double t, float speed, uint32_t seed)
{
	const float high = fminf(p.lo.z - p.floor, 600.0f);
	const uint32_t h = Hash(seed, (uint32_t)i, (uint32_t)p.index);
	const double turn = t * speed * (0.85f + 0.3f * (h & 255) / 255.0f) / high + (h >> 8 & 1023) / 1023.0;
	const double n = floor(turn);
	const uint32_t r = Hash(h, (uint32_t)(int64_t)n, 1);
	return V3(Lerp(p.lo.x, p.hi.x, (r & 4095) / 4095.0f), Lerp(p.lo.y, p.hi.y, (r >> 12 & 4095) / 4095.0f), p.lo.z - (float)(turn - n) * high);
}

} // namespace wxglass
