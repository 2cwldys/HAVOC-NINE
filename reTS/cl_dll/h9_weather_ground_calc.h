// H9 weather, what lies on the ground: where the renderer shows snow and puddles, and the prints of feet in the snow. No engine in it
// (h9_weather_ground.inl asks the engine and draws; tests/weather_ground_test.cpp runs this). The prints of feet: in snow, in sand, and wet ones from
// boots that stepped in a puddle (acid rain's a little green); their shape and smear are the bloody prints' (h9_gore_wade.h).
//
// The renderer (xash3d-fwgs/ref/gl: gl_nrground.h, gl_h9water.c) makes the pattern of both from the place on the map alone; the same sums here say where
// a foot comes down in snow or in a puddle. A change there belongs here too.
#pragma once

#include "h9_gore_wade.h" // PrintLength: one shape of print for blood, snow, sand and water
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

// How sandy the ground is here, 0 to 1, with `sand` and `snow` lying: the renderer's sand, its own grain turned (gndGrain(vPos.yx + 311)), where no snow is.
inline float SandAt(float x, float y, float sand, float snow)
{
	return SnowAt(y + 311.0f, x + 311.0f, sand) * 0.85f * (1.0f - SnowAt(x, y, snow));
}

// What the renderer is told. In a match less of both: the ground stays near the map's own look, and nobody is harder to see on it.
const float MATCH_LYING_SNOW = 0.5f;
const float MATCH_LYING_WATER = 0.6f;

// The amounts follow the messages evenly (they come a minute apart): from nothing to all of it in 90 seconds.
inline float Follow(float now, float to, float dt) { return now < to ? fminf(to, now + dt / 90.0f) : fmaxf(to, now - dt / 90.0f); }

// ---- walkers ------------------------------------------------------------------------------------------------------------------------------------------

struct Step
{
	int who = -1;     // the walker's place in the list
	int ent = 0;      // his entity
	bool crouch = false;
	bool landing = false; // down from a jump or a fall
	V3 from;          // over the place, to look down from
	float down = 0;   // ... this far
	float yaw = 0;    // the way he goes, radians
	float size = 1;   // a person 1
	bool paw = false; // no shoe
	bool left = false;
	bool own = false;
	bool soles = true; // false: the model has no feet, a vehicle worn as a player model (h9_feet_calc.h): no print
	float speed = 0;
	bool hasPrev = false;
	V3 prev;          // where the foot before this one came down: a puddle between the two wets the boots too
};

struct Walker
{
	int index = 0;
	float seen = -100;
	V3 last;       // where he was
	float gone = 0; // since his last step
	bool left = false;
	int wet = 0;    // wet steps left, from a puddle
	float acid = 0; // how much of that water was acid rain's
	float lastZ = 0, falling = -100; // the height last seen; when he last came down fast
	V3 foot;           // where the last foot came down
	bool haveFoot = false;

	// Once a frame with where he is now: true when a foot comes down, `s` with its place, way, side and speed.
	bool Go(const V3& at, float time, float size, Step& s)
	{
		const float dt = time - seen;
		const V3 d(at.x - last.x, at.y - last.y, 0);
		const float len = d.Len();
		seen = time;
		last = at;
		const float dz = at.z - lastZ;
		lastZ = at.z;
		if (dt <= 0 || dt > 0.5f || len > 100.0f + 1000.0f * dt) // first seen, or somewhere else at once
		{
			gone = 0;
			return false;
		}
		gone += len;
		// coming down fast, then not: he has landed, and the foot comes down at once
		bool landing = false;
		if (dz < -250.0f * dt && dz > -1000.0f * dt)
			falling = time;
		else if (fabsf(dz) < 60.0f * dt && time - falling < 0.3f)
		{
			falling = -100;
			landing = true;
		}
		const float stride = 36.0f * size;
		if (!landing && (len < 0.01f || gone < stride))
			return false;
		s.landing = landing;
		gone = fmodf(gone, stride);
		left = !left;
		const float side = (left ? 4.5f : -4.5f) * size, l = len > 0.01f ? len : 1.0f;
		s.from = len > 0.01f ? V3(at.x - d.y / l * side, at.y + d.x / l * side, at.z) : at;
		s.yaw = len > 0.01f ? atan2f(d.y, d.x) : 0.0f;
		s.speed = len / dt;
		s.size = size;
		s.left = left;
		s.hasPrev = haveFoot;
		s.prev = foot;
		foot = s.from;
		haveFoot = true;
		return true;
	}
};

// ---- prints ----------------------------------------------------------------------------------------------------------------------------------------------

const float MATCH_PRINT = 12.0f; // seconds a print lives in a match
const int WET_STEPS = 10;        // wet steps a puddle gives
const float WET_DRY = 60.0f;     // seconds a wet print takes to dry at 15 degrees and under; in heat less

enum Kind
{
	PRINT_SNOW = 0,
	PRINT_SAND = 1,
	PRINT_WET = 2
};

// What a foot does where it comes down: presses snow or sand, steps into a puddle (wet boots, no print), or with wet boots leaves a wet print. open: the
// sky is over the place; snow, sand, water: what lies (h9_weather_ground.inl's s_lie*); wet: the walker's wet steps.
enum Foot
{
	FOOT_NONE = -1,
	FOOT_SNOW = PRINT_SNOW,
	FOOT_SAND = PRINT_SAND,
	FOOT_WET = PRINT_WET,
	FOOT_PUDDLE = 3
};
inline int FootAt(float x, float y, bool open, float snow, float sand, float water, int wet)
{
	if (open && SnowAt(x, y, snow) > 0.5f)
		return FOOT_SNOW;
	if (open && PuddleAt(x, y, water * (1.0f - snow)))
		return FOOT_PUDDLE;
	if (open && SandAt(x, y, sand, snow) > 0.5f)
		return FOOT_SAND;
	return wet > 0 ? FOOT_WET : FOOT_NONE;
}

// FootAt for a foot that has size and a way behind it: a puddle is a spot, and one smaller than a stride (36 units) lay between two steps and was never stepped in.
// So the places a foot's width round it and the way since the last foot count too (px, py: where that was; `across`: there was one).
inline int FootAcross(float x, float y, bool across, float px, float py, bool open, float snow, float sand, float water, int wet)
{
	const int foot = FootAt(x, y, open, snow, sand, water, wet);
	if (!open || foot == FOOT_PUDDLE || foot == FOOT_SNOW)
		return foot;
	const float w = water * (1.0f - snow);
	if (w <= 0.25f)
		return foot; // no puddles lie at all
	static const float R = 5.0f; // half a boot's width and more
	if (PuddleAt(x + R, y, w) || PuddleAt(x - R, y, w) || PuddleAt(x, y + R, w) || PuddleAt(x, y - R, w))
		return FOOT_PUDDLE;
	if (across)
		for (int i = 1; i <= 5; i++)
		{
			const float t = (float)i / 6.0f;
			if (PuddleAt(px + (x - px) * t, py + (y - py) * t, w))
				return FOOT_PUDDLE;
		}
	return foot;
}

// How strong a wet print is by the wet steps left when it was made: the first the strongest, the last still seen.
inline float WetStrength(int left) { return Clamp((float)left / WET_STEPS, 0.0f, 1.0f) * 0.55f + 0.45f; }

// A wet print where the rain falls on it is on ground that is wet already: it shows less, but plainly (it was 0.15 once, and 21928 of 33000 prints in a
// real game's rain were too faint to draw).
inline float UnderRain(bool open, float rain) { return open ? 1.0f - 0.4f * Clamp(rain * 2.0f, 0.0f, 1.0f) : 1.0f; }

// This player is on his feet and alive, and leaves prints: not dead, not a spectator (free-look and chase cameras move the "player"), on the ground, not in water.
inline bool OnFoot(int health, int spectating, int onground, int waterlevel) { return health > 0 && spectating == 0 && onground != 0 && waterlevel < 1; }
// Alive and not spectating, whatever his feet: when this is false everything of his feet is forgotten (wet boots, where he was, the step that waits)
inline bool Lives(int health, int spectating) { return health > 0 && spectating == 0; }
// A walker not seen for this long (out of view, dead, away) starts clean when he is seen again: a respawn is not the same boots
inline bool Gone(float now, float seen) { return now - seen > 1.0f || seen > now; }

// Whether a body drawn by the studio renderer walks (prints, splashes). A player's `solid` is no sign here (a dead player is drawn as a body, renderfx
// kRenderFxDeadPlayer: `deadBody`); a dead monster or a body that lies does not move, and a step needs motion anyway.
inline bool BodyWalks(bool player, int solid, bool deadBody, bool noDraw, bool steps)
{
	(void)solid;
	return !noDraw && (player ? !deadBody : steps);
}

struct Print
{
	V3 pos, ahead, side; // the middle on the ground; half its length and half its width
	float deep = 0;      // what is left of it, 0 gone
	float age = 0;
	bool paw = false;
	int kind = PRINT_SNOW;
	float strength = 1;  // a wet print's, by the steps left
	float acid = 0;      // a wet print's water, as acid as the rain it came from
	bool open = false;   // the sky over it

	// Snow: snow that falls fills it (a blizzard in 40 seconds, light snow in some minutes), warm air melts it, and in ten minutes it is gone anyway.
	// Sand: the wind smooths it away, a sandstorm in half a minute, still air in five minutes. Wet: dries in about a minute, faster in heat.
	// wind: units a second; flying: the sand in the air, 0 to 1.
	void Age(float dt, float falling, float temp, bool match, float wind = 0, float flying = 0)
	{
		if (deep <= 0)
			return;
		age += dt;
		if (kind == PRINT_SAND)
			deep -= dt * (1.0f / 300.0f + Clamp(wind / 320.0f, 0.0f, 1.5f) / 120.0f + flying / 30.0f);
		else if (kind == PRINT_WET)
			deep -= dt / (WET_DRY / (1.0f + Clamp(temp - 15.0f, 0.0f, 30.0f) / 15.0f));
		else
			deep -= dt * (1.0f / 600.0f + falling * falling / 40.0f + falling / 300.0f + Clamp(temp, 0.0f, 10.0f) / 1500.0f);
		if (match && age >= MATCH_PRINT)
			deep = 0;
	}
	float Shows(bool match) const
	{
		if (deep <= 0)
			return 0.0f;
		const float k = kind == PRINT_WET ? Clamp(deep * 1.25f, 0.0f, 1.0f) * strength : Clamp(deep * 1.6f, 0.0f, 1.0f);
		return k * (match ? Clamp((MATCH_PRINT - age) / 4.0f, 0.0f, 1.0f) : 1.0f);
	}
};

// The print a foot leaves for `foot` (FootAt): blood has the place while the boots are bloody (h9_gore's prints), and none with cl_h9_footprints 0.
// -1: none.
inline int PrintFor(int foot, bool bloody, bool on)
{
	if (!on || bloody || foot == FOOT_NONE || foot == FOOT_PUDDLE)
		return -1;
	return foot;
}

// The droplets a foot throws where it comes down: only in a puddle, none with cl_h9_splashes 0. k: h9gore::SplashStrength.
inline int SplashFor(int foot, float k, bool on) { return on && foot == FOOT_PUDDLE ? h9gore::SplashDrops(k) : 0; }

// A wet print's colour, 0 to 1: dark water, a little yellow-green as far as it was acid rain's.
inline void WetColour(float acid, float c[3])
{
	const float dark[3] = {0.07f, 0.07f, 0.08f}, green[3] = {0.24f, 0.29f, 0.05f};
	for (int k = 0; k < 3; k++)
		c[k] = Lerp(dark[k], green[k], 0.6f * Clamp(acid, 0.0f, 1.0f));
}

// Where the next print goes in a list of `most`: the oldest place, so the list never grows.
inline int NextPrint(int& next, int most) { return next++ % most; }

} // namespace wxground
