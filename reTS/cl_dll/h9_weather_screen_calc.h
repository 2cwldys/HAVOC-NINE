// H9 weather, what lands on the lens of the view while it is out in the weather: the arithmetic alone, no engine (h9_weather_screen.inl draws it,
// tests/weather_calc_test.cpp runs this). A place on the screen is in screen heights from the top left: y 0 to 1, x 0 to the aspect.
//
// Water on a lens is clear: it is seen only by what it does to the picture behind it. Rain lands as beads of every size from a fine mist to a few
// larger ones, at random, seldom in the middle of the view; a bead that lands on another merges with it; one grown heavy enough holds a moment,
// then runs the way gravity pulls across the lens (straight down when the view is level, hardly at all when it looks up), in jerks, taking up the
// beads in its way and leaving a faint wet streak and now and then a droplet. Turning the view pushes the heavy ones the other way. Heavy rain
// blurs the whole view a little. Snow lands as small soft flakes that sit, then melt into beads. Sand is a warm haze that dulls the picture and
// builds up and clears slowly, with fine grains at the edges that turning the view wipes away. Acid rain is rain tinted faintly green that leaves
// a slight etched blur where a bead sat.
#pragma once

#include "h9_weather_calc.h"

namespace wxscreen
{

using wx::Clamp;
using wx::Lerp;
using wx::Smooth;

const int MAX_LENS = 220;        // all on the lens at once
const int TRAIL = 10;            // the places a running bead has passed
const float RUN_R = 0.0085f;     // a bead this big runs
const float RUN_FASTEST = 0.55f; // screen heights a second
const float TRAIL_STEP = 0.018f; // a new trail place every so far
const float TRAIL_LIFE = 1.8f;   // seconds a wet streak shows
const float ETCH_LIFE = 10.0f;   // seconds acid rain's etched blur shows
const float HAZE_MOST = 0.22f;   // the sand's haze at its thickest, as alpha
const float MIDDLE = 0.12f;      // nothing lands this near the middle of the view (screen heights) ...
const float MIDDLE_SOFT = 0.30f; // ... and less than elsewhere up to here
const float BLUR_MOST = 0.5f;    // the whole view's blur in the hardest rain

enum Kind
{
	BEAD,  // water: rain, or a flake melted
	FLAKE, // snow, before it has melted
	GRIT,  // sand
	ETCH   // what acid rain leaves where a bead sat
};

struct Lens
{
	int kind = BEAD;
	float x = 0, y = 0, r = 0;    // the middle and the radius, in screen heights
	float born = -100, life = 0;  // seconds
	float hold = -1;              // a bead: seconds after it was born that it may run; below 0, not yet. A flake: 1 once its water is left
	float vx = 0, vy = 0;         // screen heights a second: a running bead, grit in flight
	float seed = 0;               // 0 to 1: its own look and wobble
	float squash = 1;             // a bead's width to its height: no two alike
	bool acid = false;
	bool running = false;
	float tx[TRAIL] = {}, ty[TRAIL] = {}, tt[TRAIL] = {}; // a running bead's trail: places and when it was there
	int tn = 0;
	float since = 0;              // a running bead: how far it has run since its last trail place
};

// How much more lands when the view is turned up to the sky, and less when it looks down: `fwdZ` is the view's forward height, -1 to 1.
inline float Look(float fwdZ) { return Lerp(0.12f, 1.9f, Smooth(-0.6f, 0.85f, fwdZ)); }

// So many a second at cl_h9_weather_screen 1. `into`: how far the view faces into the wind, -1 to 1, times how strong it is (0 to 1).
inline float RainRate(float rain, float fwdZ, float into) { return rain > 0.02f ? 9.0f * rain * (1.0f + 0.5f * Smooth(0.6f, 1.0f, rain)) * Look(fwdZ) * (1.0f + 0.6f * Clamp(into, 0.0f, 1.0f)) : 0.0f; }
inline float SnowRate(float snow, float fwdZ, float into) { return snow > 0.02f ? 2.2f * snow * Look(fwdZ) * (1.0f + 0.9f * Clamp(into, 0.0f, 1.0f)) : 0.0f; }
inline float GritRate(float sand, float into) { return sand > 0.02f ? 14.0f * sand * (0.3f + 0.7f * Smooth(-0.3f, 0.8f, into)) : 0.0f; }

// How likely something that would land at (x, y) does: none in the middle of the view, less near it. `edges`: grit, that keeps to the edges.
inline float Keep(float x, float y, float aspect, bool edges = false)
{
	const float dx = x - aspect * 0.5f, dy = y - 0.5f, d = sqrtf(dx * dx + dy * dy);
	return edges ? Smooth(0.28f, 0.5f, d) : Smooth(MIDDLE, MIDDLE_SOFT, d);
}

// A bead's radius as it lands, `rnd` 0 to 1: most of them a fine mist, a few larger, larger in harder rain.
inline float BeadRadius(float rain, float rnd) { return Lerp(0.0011f, 0.0032f + 0.0058f * Clamp(rain, 0.0f, 1.0f), rnd * rnd * rnd); }

// The sand's haze it is going to, as alpha; `out` how far the eye is out under the sky. It goes there slowly: HazeStep.
inline float HazeTarget(float sand, float out) { return HAZE_MOST * Smooth(0.0f, 0.9f, sand) * Clamp(out, 0.0f, 1.0f); }
inline float HazeStep(float now, float target, float dt) { return now + (target - now) * Clamp(dt * (target > now ? 0.14f : 0.3f), 0.0f, 1.0f); }

// How much the whole view is blurred by the water on the lens: only in heavy rain, and only out in it.
inline float Blur(float rain, float out) { return BLUR_MOST * Smooth(0.55f, 1.0f, rain) * Clamp(out, 0.0f, 1.0f); }

// A small lens turns the picture behind it over and bends it: how far from its middle the picture is taken for a point at `rho` of its radius
// (0 the middle, 1 the edge), in its radii; below 0 is the other side. Magnified a little in the middle, squeezed towards the edge.
inline float Bend(float rho) { return -(0.75f * rho + 1.1f * rho * rho * rho); }

// Which way gravity pulls across the lens and how hard (0 to 1): `rightZ`, `upZ` the heights of the view's right and up. Level: straight down, 1.
inline void Gravity(float rightZ, float upZ, float& gx, float& gy)
{
	gx = -rightZ;
	gy = upZ;
}

// Two beads that touch become one, holding the water of both, where the bigger was.
inline void Merge(Lens& into, const Lens& other)
{
	const float a = into.r * into.r, b = other.r * other.r, w = b / (a + b + 1e-9f);
	into.x = Lerp(into.x, other.x, w * 0.5f);
	into.y = Lerp(into.y, other.y, w * 0.5f);
	into.r = sqrtf(a + b);
	into.acid = into.acid || other.acid;
}

inline bool Touch(const Lens& a, const Lens& b)
{
	const float dx = a.x - b.x, dy = a.y - b.y, rr = (a.r + b.r) * 0.85f;
	return dx * dx + dy * dy < rr * rr;
}

// 0 to 1: how much of it shows `now`. In fast, out over the last part.
inline float Alpha(const Lens& l, float now)
{
	if (l.life <= 0)
		return 0;
	const float t = (now - l.born) / l.life;
	if (t < 0 || t >= 1)
		return 0;
	const float in = l.kind == GRIT ? 0.08f : l.kind == ETCH ? 0.15f : 0.02f, out = l.kind == GRIT ? 0.5f : l.kind == ETCH ? 0.4f : 0.65f;
	return Smooth(0.0f, in, t) * (1.0f - Smooth(out, 1.0f, t));
}

// A flake: 0 still a flake, 1 melted into a bead.
inline float Melt(const Lens& l, float now) { return l.kind == FLAKE && l.life > 0 ? Smooth(0.4f, 0.8f, (now - l.born) / l.life) : 0.0f; }

// A trail place's wetness, 0 to 1.
inline float TrailAt(float age) { return age < 0 ? 0.0f : 1.0f - Smooth(0.0f, TRAIL_LIFE, age); }

// Whether it has run its course.
inline bool Gone(const Lens& l, float now, float aspect)
{
	return l.life <= 0 || now < l.born || now - l.born >= l.life || l.y - l.r > 1.05f || l.y + l.r < -0.05f || l.x + l.r < -0.05f || l.x - l.r > aspect + 0.05f ||
		l.r < 0.0008f;
}

// One step of `dt` seconds with gravity (gx, gy) across the lens and the view's turn (swayX, swayY, screen heights a second for a bead of RUN_R:
// the heavy beads lag, grit is wiped). Returns 1 the moment a bead begins to run, 2 when it leaves a droplet behind at its place before the step.
inline int Step(Lens& l, float now, float dt, float gx, float gy, float swayX, float swayY)
{
	if (l.kind == GRIT)
	{
		const float drag = expf(-3.0f * dt);
		l.vx *= drag;
		l.vy *= drag;
		l.x += (l.vx + swayX * 4.0f) * dt;
		l.y += (l.vy + swayY * 4.0f) * dt;
		if (fabsf(swayX) + fabsf(swayY) > 0.05f)
			l.life = fminf(l.life, (now - l.born) + 0.4f); // a quick turn wipes it off
		return 0;
	}
	if (l.kind != BEAD)
		return 0;
	const float heavy = Clamp(l.r / RUN_R, 0.0f, 1.5f), g = sqrtf(gx * gx + gy * gy);
	l.x += swayX * heavy * heavy * dt;
	l.y += swayY * heavy * heavy * dt;
	int said = 0;
	if (!l.running)
	{
		if (l.r < RUN_R || g < 0.25f)
			return 0;
		if (l.hold < 0)
			l.hold = (now - l.born) + 0.3f + 1.4f * l.seed;
		if (now - l.born < l.hold)
			return 0;
		l.running = true;
		l.vx = l.vy = 0;
		l.tn = 0;
		l.since = TRAIL_STEP;
		l.life = fmaxf(l.life, (now - l.born) + 6.0f);
		said = 1;
	}
	// faster as it goes and the heavier it is, in jerks as it wets the glass ahead; its way wanders; it loses water as it runs
	const float jerk = 0.4f + 0.6f * fmaxf(0.0f, sinf((now - l.born) * (5.0f + 7.0f * l.seed) + l.seed * 6.2831853f));
	const float most = RUN_FASTEST * Clamp(l.r / (RUN_R * 1.4f), 0.35f, 1.0f) * Clamp(g, 0.0f, 1.0f);
	const float ux = g > 0.001f ? gx / g : 0.0f, uy = g > 0.001f ? gy / g : 1.0f;
	float speed = sqrtf(l.vx * l.vx + l.vy * l.vy);
	speed = fminf(speed + dt * g * (0.25f + 30.0f * l.r) * jerk, most);
	const float age = now - l.born;
	const float wander = 0.22f * sinf(age * 1.9f + l.seed * 11.0f) + 0.12f * sinf(age * 4.7f + l.seed * 23.0f);
	l.vx = (ux - uy * wander) * speed;
	l.vy = (uy + ux * wander) * speed;
	const float px = l.x, py = l.y;
	l.x += l.vx * dt * jerk;
	l.y += l.vy * dt * jerk;
	l.r = fmaxf(l.r - dt * 0.0007f, 0.0f);
	l.since += speed * dt * jerk;
	if (l.since >= TRAIL_STEP)
	{
		l.since = 0;
		if (l.tn < TRAIL)
			l.tn++;
		for (int i = l.tn - 1; i > 0; i--)
		{
			l.tx[i] = l.tx[i - 1];
			l.ty[i] = l.ty[i - 1];
			l.tt[i] = l.tt[i - 1];
		}
		l.tx[0] = px;
		l.ty[0] = py;
		l.tt[0] = now;
		if (said == 0 && fmodf(l.seed * 7.0f + now * 3.1f, 1.0f) < 0.15f)
			said = 2;
	}
	if (l.r < RUN_R * 0.55f)
		l.running = false; // too little water left to go on: it stays where it is
	return said;
}

} // namespace wxscreen
