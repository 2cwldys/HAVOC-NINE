// H9 weather, what lies on the ground: where the renderer shows snow and puddles, and the prints of feet in the snow. No engine in it
// (h9_weather_ground.inl asks the engine and draws; tests/weather_ground_test.cpp runs this).
//
// The renderer (xash3d-fwgs/ref/gl: gl_nrground.h, gl_h9water.c) makes the pattern of both from the place on the map alone; the same sums here say where
// a foot comes down in snow or in a puddle. A change there belongs here too.
#pragma once

#include "h9_weather_calc.h"

namespace wxground
{
using namespace wx;

inline float Fract(float x) { return x - floorf(x); }

inline float Hash2(float x, float y)
{
	float px = Fract(x * 0.1031f), py = Fract(y * 0.1030f);
	const float d = px * (py + 33.33f) + py * (px + 33.33f);
	px += d;
	py += d;
	return Fract((px + py) * px);
}

inline float Noise2(float x, float y)
{
	const float ix = floorf(x), iy = floorf(y);
	float fx = x - ix, fy = y - iy;
	fx = fx * fx * (3.0f - 2.0f * fx);
	fy = fy * fy * (3.0f - 2.0f * fy);
	return Lerp(Lerp(Hash2(ix, iy), Hash2(ix + 1, iy), fx), Lerp(Hash2(ix, iy + 1), Hash2(ix + 1, iy + 1), fx), fy);
}

// How white the ground is here, 0 to 1, with `snow` lying: NR_GROUND_SURFACE on level ground in the open.
inline float SnowAt(float x, float y, float snow)
{
	const float gx = 0.8f * x - 0.6f * y, gy = 0.6f * x + 0.8f * y;
	const float grain = 0.5f * Noise2(gx * 0.019f, gy * 0.019f) + 0.28f * Noise2(x * 0.083f, y * 0.083f) + 0.22f * Noise2(gx * 0.31f, gy * 0.31f);
	return Clamp((snow * 1.4f - ((grain - 0.5f) * 1.8f + 0.5f)) * 3.2f, 0.0f, 1.0f) * fminf(snow * 10.0f, 1.0f);
}

inline float Fbm(float x, float y)
{
	float v = 0, a = 0.5f;
	for (int o = 0; o < 4; o++)
	{
		v += a * Noise2(x, y);
		x = x * 2.03f + 17.1f;
		y = y * 2.03f + 9.2f;
		a *= 0.5f;
	}
	return v;
}

// A puddle of the weather's here, with `water` lying: Pud_Field and Pud_Threshold.
inline bool PuddleAt(float x, float y, float water)
{
	if (water <= 0.25f)
		return false;
	const float px = x * 0.0052f, py = y * 0.0052f;
	const float qx = px + 0.7f * Fbm(px * 0.5f + 3.0f, py * 0.5f + 1.0f), qy = py + 0.7f * Fbm(px * 0.5f + 7.0f, py * 0.5f + 5.0f);
	return Fbm(qx * 1.3f, qy * 1.3f) > Lerp(0.74f, 0.58f, (water - 0.25f) / 0.75f) + 0.0175f;
}

// What the renderer is told. In a match less of both: the ground stays near the map's own look, and nobody is harder to see on it.
const float MATCH_LYING_SNOW = 0.5f;
const float MATCH_LYING_WATER = 0.6f;

// The amounts follow the messages evenly (they come a minute apart): from nothing to all of it in 90 seconds.
inline float Follow(float now, float to, float dt) { return now < to ? fminf(to, now + dt / 90.0f) : fmaxf(to, now - dt / 90.0f); }

// ---- walkers ------------------------------------------------------------------------------------------------------------------------------------------

struct Step
{
	V3 from;          // over the place, to look down from
	float down = 0;   // ... this far
	float yaw = 0;    // the way he goes, radians
	float size = 1;   // a person 1
	bool paw = false; // no shoe
	bool left = false;
	bool own = false;
	float speed = 0;
};

struct Walker
{
	int index = 0;
	float seen = -100;
	V3 last;       // where he was
	float gone = 0; // since his last step
	bool left = false;

	// Once a frame with where he is now: true when a foot comes down, `s` with its place, way, side and speed.
	bool Go(const V3& at, float time, float size, Step& s)
	{
		const float dt = time - seen;
		const V3 d(at.x - last.x, at.y - last.y, 0);
		const float len = d.Len();
		seen = time;
		last = at;
		if (dt <= 0 || dt > 0.5f || len > 100.0f + 1000.0f * dt) // first seen, or somewhere else at once
		{
			gone = 0;
			return false;
		}
		gone += len;
		const float stride = 36.0f * size;
		if (len < 0.01f || gone < stride)
			return false;
		gone = fmodf(gone, stride);
		left = !left;
		const float side = (left ? 4.5f : -4.5f) * size;
		s.from = V3(at.x - d.y / len * side, at.y + d.x / len * side, at.z);
		s.yaw = atan2f(d.y, d.x);
		s.speed = len / dt;
		s.size = size;
		s.left = left;
		return true;
	}
};

// ---- prints ----------------------------------------------------------------------------------------------------------------------------------------------

const float MATCH_PRINT = 12.0f; // seconds a print lives in a match

struct Print
{
	V3 pos, ahead, side; // the middle on the ground; half its length and half its width
	float deep = 0;      // what is left of it, 0 gone
	float age = 0;
	bool paw = false;

	// Snow that falls fills it (a blizzard in 40 seconds, light snow in some minutes), warm air melts it, and in ten minutes it is gone anyway.
	void Age(float dt, float falling, float temp, bool match)
	{
		if (deep <= 0)
			return;
		age += dt;
		deep -= dt * (1.0f / 600.0f + falling * falling / 40.0f + falling / 300.0f + Clamp(temp, 0.0f, 10.0f) / 1500.0f);
		if (match && age >= MATCH_PRINT)
			deep = 0;
	}
	float Shows(bool match) const
	{
		return deep <= 0 ? 0.0f : Clamp(deep * 1.6f, 0.0f, 1.0f) * (match ? Clamp((MATCH_PRINT - age) / 4.0f, 0.0f, 1.0f) : 1.0f);
	}
};

} // namespace wxground
