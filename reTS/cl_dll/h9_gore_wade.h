// H9 gore: what feet do with a pool of blood, and what the weather does with blood that lies, without the engine.
//
//   stepping in   a player, a monster or an NPC whose feet pass over a pool that is still wet (inside its own outline) gets "bloody
//                 feet": FEET_STEPS steps in that pool's blood. Every STRIDE units walked lays a print, the left and the right foot in
//                 turn, each fainter than the last, until the steps run out. Walking through a clean rain puddle rinses half of what is
//                 left. A dry pool gives nothing.
//   prints        their own list of fixed length (MAX_PRINTS), so they never push out a splash. Running smears them longer, crouching
//                 leaves them neat. They dry darker and stay PRINT_LIFE (longer than a splash); rain washes them out sooner.
//   the weather   (only where the sky is over the blood) rain keeps a stain wet but washes it away sooner, acid rain sooner still;
//                 snow soaks it in: matte, kept longer, and covered by the snow that falls; sand soaks it in too: dark, matte, a short
//                 wet phase.
//
// h9_gore_blood.h keeps the pools, the feet and the prints and asks these rules; cl_dll/tests/gore_test.cpp checks them. ASCII only.
#pragma once

#include "h9_gore_fly.h"

namespace h9gore
{
const int FEET_STEPS = 22;          // the steps a fresh pool gives
const float STRIDE = 36.0f;         // units walked between two prints
const float FRESH = 0.3f;           // a pool wetter than this is fresh
const int MAX_PRINTS = 384, MAX_FEET = 128;
const float PRINT_WET = 4.0f;       // seconds a print is wet and glossy (the new renderer)
const float RUN_SPEED = 190.0f;     // faster: a smeared, longer print
const float CROUCH_SPEED = 110.0f;  // slower, or crouched: a neat one
const float FOOT_LONG = 6.0f, FOOT_WIDE = 2.6f; // half the size of a print of a grown man's boot

inline float Clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline float Smooth01(float a, float b, float x)
{
	const float t = Clamp01((x - a) / (b - a));
	return t * t * (3 - 2 * t);
}

// The weather over one place, 0 to 1 each, as h9_weather.cpp has it now. open: the sky is over it; puddle: a rain puddle lies there.
struct Weather
{
	float rain = 0, snow = 0, sand = 0, water = 0, acid = 0; // falling rain, lying snow, sand and water, the acid in the rain
	float snowing = 0;                                       // falling snow
	bool open = false, puddle = false;
};

enum Ground
{
	GROUND_PLAIN = 0,
	GROUND_SNOW = 1,
	GROUND_SAND = 2
};

// what the blood lies on: snow or sand lies only under the sky
inline int GroundOf(const Weather& w)
{
	if (!w.open)
		return GROUND_PLAIN;
	if (w.snow > 0.3f && w.snow >= w.sand)
		return GROUND_SNOW;
	return w.sand > 0.3f ? GROUND_SAND : GROUND_PLAIN;
}

// How fast a stain dries: 1 is BloodColour's own clock, as on a floor indoors. Rain keeps it wet; snow and sand soak it in.
inline float DrySpeed(const Weather& w)
{
	if (!w.open)
		return 1.0f;
	float k = 1.0f - 0.6f * Clamp01(w.rain);
	const int g = GroundOf(w);
	if (g == GROUND_SNOW)
		k *= 1.0f + 1.5f * Clamp01(w.snow);
	else if (g == GROUND_SAND)
		k *= 1.0f + 3.0f * Clamp01(w.sand);
	return k;
}

// How fast its time runs out: 1 as indoors. Rain washes it away, acid rain faster; snow keeps it longer.
inline float WashSpeed(const Weather& w)
{
	if (!w.open)
		return 1.0f;
	float k = 1.0f + 1.5f * Clamp01(w.rain) * (1.0f + Clamp01(w.acid));
	if (GroundOf(w) == GROUND_SNOW)
		k /= 1.0f + 0.8f * Clamp01(w.snow);
	return k;
}

// How glossy it is when wet, of a pool's on a floor indoors: snow and sand take the gloss.
inline float Gloss(const Weather& w)
{
	switch (GroundOf(w))
	{
	case GROUND_SNOW: return 1.0f - 0.8f * Clamp01(w.snow);
	case GROUND_SAND: return 1.0f - 0.75f * Clamp01(w.sand);
	default: return 1.0f;
	}
}

// How wet a stain is from its dry clock (seconds as BloodColour counts them): 1 fresh, 0 a dull dry stain.
inline float Wetness(float dry) { return 1.0f - Smooth01(8.0f, 40.0f, dry); }

inline bool Fresh(float wet) { return wet > FRESH; }

// The steps feet get from a pool this wet, on top of what they have.
inline int StepsFrom(float wet, int have)
{
	const int got = Fresh(wet) ? FEET_STEPS : 0;
	return got > have ? got : have;
}

// The steps big fresh spatter on the floor gives: a few
const int SPLAT_STEPS = 5;
inline int SplatSteps(int have) { return have > SPLAT_STEPS ? have : SPLAT_STEPS; }

// a clean rain puddle under a foot: half of what is left is rinsed off
inline int Rinse(int steps) { return steps / 2; }

// What a print shows of the blood, by the steps left when it was made: the first is the strongest, the last the faintest, still clear.
inline float PrintStrength(int stepsLeft) { return Clamp01((float)stepsLeft / FEET_STEPS) * 0.55f + 0.42f; }

// How long a print is, and how much it is smeared, at this speed (crouching: neat)
inline float PrintLength(float speed, bool crouch)
{
	if (crouch || speed < CROUCH_SPEED)
		return 0.95f;
	return speed > RUN_SPEED ? 1.0f + 0.45f * Clamp01((speed - RUN_SPEED) / 160.0f) + 0.1f : 1.0f;
}

// The radius of a pool's outline the way a (unit, in its plane) points: between the 16 reaches round it, each at most `r`.
inline float OutlineAt(const float* reach, int points, float r, float angle)
{
	const float twoPi = 6.2831853f;
	float a = angle / twoPi * points;
	a -= floorf(a / points) * points;
	const int i = (int)a % points, k = (i + 1) % points;
	const float f = a - floorf(a);
	const float ri = reach[i] < r ? reach[i] : r, rk = reach[k] < r ? reach[k] : r;
	return ri + (rk - ri) * f;
}

// Is `at` over the pool round `centre` (normal n, its picture's right u), inside its outline of radius r? A foot counts up to `above` over it.
inline bool InOutline(V3 at, V3 centre, V3 n, V3 u, const float* reach, int points, float r, float above)
{
	const V3 d = Sub(at, centre);
	const float h = Dot(d, n);
	if (h < -4.0f || h > above)
		return false;
	const V3 flat = Sub(d, Mul(n, h)), v = Cross(n, u);
	const float x = Dot(flat, u), y = Dot(flat, v), dist = sqrtf(x * x + y * y);
	if (dist < 1.0f)
		return r > 1.0f;
	return dist <= OutlineAt(reach, points, r, atan2f(y, x));
}

// One foot coming down, from Feet::Go
struct Footfall
{
	V3 at;      // under the foot, over the floor
	float yaw;  // the way he goes, radians
	float speed;
	bool left;
};

// A walker's feet: where he was, how far he has gone since his last step, and the blood on them
struct Feet
{
	int key = 0; // the entity
	float seen = -100;
	V3 last = {0, 0, 0};
	float gone = 0;
	bool left = false;
	int steps = 0;               // bloody steps left
	unsigned char blood = 0;
	float dry = 0;               // the blood's dry clock when it was picked up
	bool inPool = false;
	float sound = -100;          // the last squelch
	V3 smear = {0, 0, 0};        // where the last smear in a pool was laid
	float ripple = -100;         // the last ring sent
	V3 rippleAt = {0, 0, 0};
	bool puddle = false;         // in a rain puddle at the last step
	float nextDrip = 0;          // a wounded body's next drop (BloodShow::Trail)
	V3 trail = {0, 0, 0};        // where its last smear on the floor ended

	// Once a frame with where he is now; true when a foot comes down. size: 1 a man
	bool Go(V3 at, float time, float size, Footfall& f)
	{
		const float dt = time - seen;
		const V3 d = Vec(at.x - last.x, at.y - last.y, 0);
		const float len = Len(d);
		seen = time;
		last = at;
		if (dt <= 0 || dt > 0.5f || len > 100.0f + 1000.0f * dt) // first seen, or somewhere else at once
		{
			gone = 0;
			return false;
		}
		gone += len;
		const float stride = STRIDE * size;
		if (len < 0.01f || gone < stride)
			return false;
		gone = fmodf(gone, stride);
		left = !left;
		const float side = (left ? 4.5f : -4.5f) * size;
		f.at = Vec(at.x - d.y / len * side, at.y + d.x / len * side, at.z);
		f.yaw = atan2f(d.y, d.x);
		f.speed = len / dt;
		f.left = left;
		return true;
	}
};

// A print of a bloody foot on the floor, or a smear through a pool
struct Print
{
	V3 at, n, fwd;   // the middle, the floor's normal, the way the toes point
	float born = 0;
	float strength = 0; // 0 gone
	float length = 1;   // 1 a neat print
	float dry = 0;      // the blood's dry clock when it was laid
	float wash = 0;     // life the rain has taken
	float size = 1;     // 1 a man's foot
	V3 light;
	unsigned char blood = 0;
	bool left = false, smear = false;
	bool open = false;  // the sky over it, when it was laid while something fell
};

// Whether a body walks (steps in pools, leaves prints, bleeds as it goes): a player that is not a corpse, a monster that steps and is solid. A player's own
// `solid` says nothing here (a client may hold 0 for another player, and his death is the corpse the studio renderer draws instead: `corpse`); a monster's
// death is its solid going (BodyDied), so that it is asked.
inline bool BodyAlive(bool player, int solid, bool corpse, bool steps)
{
	return !corpse && (player || (solid != 0 && steps));
}

// How big a splash a foot makes in a puddle of rain or a pool of blood, 0 to 1: crouch-walking almost none, a walk a light one, a run more and
// higher, a landing from a jump the most (h9_weather_ground.inl, BloodShow::Walk; cl_h9_splashes).
inline float SplashStrength(float speed, bool crouch, bool landing)
{
	if (landing)
		return 1.0f;
	const float k = 0.15f + 0.6f * Clamp01((speed - 60.0f) / 200.0f);
	return crouch || speed < CROUCH_SPEED ? k * 0.25f : k;
}
// The droplets of such a splash
inline int SplashDrops(float k) { return (int)(k * 8.0f + 0.5f); }

// The rings a body sends through a pool while it is in it (the water's Water_Body, for blood): 0 none, else a ring of that height
inline float WakeRing(float speed, float sinceLast, float movedSince)
{
	if (speed > 15.0f)
		return movedSince >= 10.0f || sinceLast > 0.12f ? (speed / 160.0f < 0.25f ? 0.25f : (speed / 160.0f > 1.8f ? 1.8f : speed / 160.0f)) * 0.6f : 0.0f;
	return sinceLast > 0.9f ? 0.18f : 0.0f;
}
// ---- a hit's spurt, and a wounded body that moves (cl_h9_gore_spurts, cl_h9_gore_trails)

// How strong the spurt from an entry wound is for a hit of this force (the message's 0..255): small, and capped
inline float SpurtStrength(float force) { return Clamp01(0.4f + force / 150.0f); }
// how many pulses a hit gives: a heavy one 2 or 3 weaker ones over about a second, like an artery; never a fountain
inline int SpurtPulses(float force) { return force >= 120.0f ? 3 : (force >= 70.0f ? 2 : 1); }
const float PULSE_GAP = 0.33f;

// The seconds between two drops from a wounded body: none unhurt (0), more the worse hurt and the faster it moves; a body that is
// hardly hurt any more (under a quarter) drips seldom, up to eight times as seldom
inline float DripGap(float hurt, float speed)
{
	if (hurt <= 0.0f)
		return 0.0f;
	const float seldom = hurt < 0.25f ? fminf(0.25f / hurt, 8.0f) : 1.0f;
	const float g = (1.25f - 0.65f * Clamp01(hurt)) * seldom / (1.0f + (speed > 0 ? speed : 0) / 110.0f);
	return g < 0.12f ? 0.12f : g;
}

// How long a living body bleeds: from its last hit (or from when it was first seen badly hurt, the server's drips) its drips and its
// trail fade and stop after DRIP_SECONDS, at any health; a new hit starts them again, and healing (his health going up, or the
// server's drips gone) stops them at once. Once they ran for as long as he stayed hurt, and a player's health never comes back by
// itself in TS: he dripped for good. The blood on his body (its stains) keeps its own life and no longer drips past this
const float DRIP_SECONDS = 25.0f;
struct BleedClock
{
	float hit = -1.0f; // when; below 0: not since he was healed (or never)
	void Hit(float now) { hit = now; }
	void Healed() { hit = -1.0f; }
	// how much of the bleeding is left: 1 at the hit, 0 at DRIP_SECONDS after it and after (and none for a hit after now: the clock
	// started again, a new map)
	float Left(float now) const { return hit < 0.0f || now < hit ? 0.0f : Clamp01(1.0f - (now - hit) / DRIP_SECONDS); }
};
// how hurt a living body is for its drips and trail (Trail): badly hurt (the server's drips) or bloody (the stains' total), by what
// is left of its bleeding
inline float BleedHurt(bool drips, float stains, float left)
{
	return left <= 0.0f ? 0.0f : fmaxf(drips ? 0.75f : 0.0f, fminf(0.5f, stains * 0.25f)) * left;
}
// the seconds to a badly hurt player's next drop from his body (its gap at random, 0 to 1): seldom as his bleeding fades; 0, none
inline float BadlyHurtGap(float left, float random) { return left <= 0.0f ? 0.0f : (0.35f + 0.75f * Clamp01(random)) / fmaxf(left, 0.1f); }
const float TRAIL_HURT = 0.7f; // this hurt and moving: a thin smeared trail as well
} // namespace h9gore
