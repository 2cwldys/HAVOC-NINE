// H9 weather, what gathers on people and creatures: how much snow and water is on a body. No engine in it (h9_weather_body.inl asks the engine and draws;
// tests/weather_ground_test.cpp runs this).
#pragma once

#include "h9_weather_calc.h"

namespace wxbody
{
using namespace wx;

// What falls where the body is, and how it moves.
struct Around
{
	bool open = false;        // the sky is over it
	float snow = 0, rain = 0; // 0 to 1
	float sand = 0;           // a sandstorm, 0 to 1
	float temp = 0;           // degrees Celsius outside
	float speed = 0;          // units a second
};

// Towards gain / (gain + loss), by e in 1 / (gain + loss) seconds: right for a frame and for a minute out of sight.
inline float Near(float now, float gain, float loss, float dt)
{
	const float k = gain + loss;
	return k <= 0 ? now : gain / k + (now - gain / k) * expf(-k * dt);
}

struct Cover
{
	float snow = 0, water = 0, sand = 0; // 0 to 1

	static float Gain(const Around& a) { return a.open ? a.snow * 0.045f : 0.0f; }
	static float Shake(const Around& a) { return 0.015f * Smooth(20, 120, a.speed) + 0.22f * Smooth(120, 300, a.speed); }
	// Indoors it is gone in half a minute; outside only warm air and rain take it.
	static float Melt(const Around& a) { return a.open ? Clamp(a.temp, 0, 10) * 0.004f + a.rain * 0.12f : 0.09f; }

	// dt seconds of this. Returns how much snow fell off by moving.
	float Go(float dt, const Around& a)
	{
		if (dt <= 0)
			return 0;
		const float was = snow, shake = Shake(a), melt = Melt(a);
		snow = Near(snow, Gain(a), shake + melt, dt);
		const float lost = 0.5f * (was + snow) * dt;
		water = Clamp(Near(water, a.open ? a.rain * 0.16f : 0.0f, (a.open ? 0.012f : 0.025f) + 0.01f * Smooth(120, 300, a.speed), dt) + fminf(lost * melt, was) * 0.5f, 0, 1);
		// sand: settles in a sandstorm out in the open, shaken off by moving as snow is, washed off by rain, slowly gone indoors
		sand = Clamp(Near(sand, a.open ? a.sand * 0.035f : 0.0f, shake + (a.open ? 0.004f + a.rain * 0.3f : 0.02f), dt), 0, 1);
		return fminf(lost * shake, 1.0f);
	}

	// A jump, a landing, a blow: a part of it at once. Returns how much.
	float Jolt(float part)
	{
		const float off = snow * part;
		snow -= off;
		sand -= sand * part;
		return off;
	}

	// How the renderer takes it (gl_nrground.c, R_BodyCover).
	// snow + 256 * water + 65536 * sand, each a whole number up to 255 (a float holds every whole number to 2^24)
	float Pack(float most) const
	{
		return floorf(Clamp(snow * most, 0, 1) * 255.0f + 0.5f) + 256.0f * floorf(Clamp(water, 0, 1) * 255.0f + 0.5f) +
			   65536.0f * floorf(Clamp(sand * most, 0, 1) * 255.0f + 0.5f);
	}
};

// One body as this game sees it.
struct Body
{
	int index = 0;
	const void* model = nullptr;
	float seen = -100;
	V3 at;
	float speed = 0, rise = 0;
	bool known = false;   // whether it is open has been asked
	float asked = -100;
	float inside = 0;     // seconds under a roof
	Around around;        // open is kept from one question to the next
	Cover cover;
	float flakes = 0, drops = 0; // owed
	float drawn = -100;
	bool dead = false;

	void Clear()
	{
		cover = Cover();
		speed = rise = flakes = drops = 0;
		inside = 100;
	}

	// Where it is now, with the air's snow, rain and temp in `around`: what falls off is owed in `flakes`. A place it cannot have walked to is another life.
	void Go(const V3& to, float time)
	{
		const float dt = time - seen;
		const V3 d = to - at;
		const bool first = seen < 0;
		seen = time;
		at = to;
		if (first || dt < 0 || d.Len() > 120.0f + 1000.0f * dt)
		{
			Clear();
			known = !first && known;
			asked = -100;
			return;
		}
		if (dt <= 0)
			return;
		float off = 0;
		if (dt < 0.5f)
		{
			const float k = 1.0f - expf(-dt * 8.0f), up = d.z / dt;
			speed += (V3(d.x, d.y, 0).Len() / dt - speed) * k;
			const float before = rise;
			rise += (up - rise) * (1.0f - expf(-dt * 25.0f));
			if ((before < 110 && rise >= 110) || (before < -110 && rise >= -110)) // off the ground, and back on it
				off += cover.Jolt(0.3f);
		}
		else
		{
			speed = 60;
			rise = 0;
		}
		around.speed = speed;
		off += cover.Go(fminf(dt, 120.0f), around);
		inside = around.open ? 0.0f : inside + dt;
		if (dt < 0.5f)
			flakes = fminf(flakes + off * 70.0f, 24.0f);
	}

	// Whether the sky is over it. The first answer about somebody who was there before: half of what he would have by now.
	void Answer(bool open, float time)
	{
		around.open = open;
		if (!known)
		{
			around.speed = 60;
			Cover c;
			c.Go(60, around);
			cover.snow = c.snow * 0.5f;
			cover.water = c.water * 0.5f;
		}
		known = true;
		asked = time;
	}
};

const float MATCH_MOST = 0.7f; // in a match less of the snow on people shows

} // namespace wxbody
