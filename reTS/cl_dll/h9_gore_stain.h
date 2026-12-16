// H9 gore: blood on a body's model, without the engine. A few stains a body (MAX_STAINS), each on one of its bones: where a hit went in, and
// where a splash from somebody shot, cut or burst near it landed, on the side facing him. A hit there again grows the stain; blood of another
// kind blends the stain toward the newest. A stain is wet and glossy at first and dries darker and matte, as BloodColour does (oil stays
// glossy), runs slowly down from where it is, lasts cl_h9_gore_stains seconds on the living (150; 0 until washed off or death) and fades only in
// the last fifth of that, is washed off by rain over a few minutes and at once by water. Each is splash sized, a few inches across and ragged
// (the renderer's grain), and the blood on one bone never covers more than cl_h9_gore_stains_cover percent of it (StainCover), so the model's
// own texture shows through after many hits. A body on the ground keeps its blood for as long as it lies there: a player's body takes over what was on the player when it is
// first seen (as it takes his holes), and only the living player is clean again when he comes back.
//
// h9_gore.cpp keeps one BodyStains for each of the nearest bodies and hands them to the new renderer (H9_BloodModel, h9_nr_bloodmodels);
// cl_dll/tests/gore_test.cpp checks the rules. ASCII only.
#pragma once

#include "h9_gore_blood.h"

namespace h9gore
{
const int MAX_STAINS = 6;
const float STAIN_SECONDS = 150.0f; // cl_h9_gore_stains' default: how long blood stays on the living
const float STAIN_LIFE = STAIN_SECONDS;
const float STAIN_MAX_R = 7.0f;     // a stain's radius at most: a splash, a few inches, not a limb
const float REGION_AREA = 420.0f;   // the area of one bone's part of a man's model, square units (about a side of his chest)
const float SPATTER_FILL = 0.55f;   // of a stain's circle, what the ragged spatter covers
const float STAIN_COVER = 35.0f;    // cl_h9_gore_stains_cover's default, percent

// The player's own settings for blood on bodies (h9_gore.cpp reads them each frame; all off under cl_h9_gore 0)
struct StainRules
{
	bool body = true;              // cl_h9_gore_bodyblood: blood on bodies at all, both renderers
	float seconds = STAIN_SECONDS; // cl_h9_gore_stains: how long it lasts on the living; 0 until washed off or death
	float cover = STAIN_COVER;     // cl_h9_gore_stains_cover: the most of a bone's part it may cover, percent
	bool splash = true;            // cl_h9_gore_splash: blood from others' wounds, gibs and lost limbs on bystanders
	bool hands = true;             // cl_h9_gore_hands: on your own first-person hands
};
inline bool HitStains(const StainRules& r) { return r.body; }
inline bool SplashStains(const StainRules& r) { return r.body && r.splash; }
inline bool HandStains(const StainRules& r) { return r.body && r.hands; }
// how long a stain lasts on the living, seconds: 0 for ever (till washed off or death); `share` cl_h9_gore_dm's on a deathmatch map
inline float StainLife(const StainRules& r, float share) { return r.seconds <= 0 ? 0.0f : r.seconds * share; }
// the share of a bone's part a cap of `percent` allows, 0.05 to 1
inline float CoverShare(float percent) { return Clamp01((percent < 5.0f ? 5.0f : percent) / 100.0f); }
const float STAIN_RAIN = 150.0f;    // seconds of full rain that wash a full stain off
const float STAIN_RUN = 18.0f;      // units a stain runs down at most

struct Stain
{
	int bone = -1;    // -1: none
	V3 local;         // the middle, in the bone's own space
	float amount = 0; // 0 to 1
	float radius = 0;
	float born = 0, hit = 0; // when it came, and when it was last added to
	float wash = 0;   // what the rain has taken
	V3 fresh, old;    // its colours wet and dry (BloodColour's, blended between kinds)
	bool oil = false;

	bool On() const { return bone >= 0 && amount > 0.0f; }
	// how wet it is: oil stays glossy
	float Wet(float now) const { return oil ? fmaxf(Wetness((now - hit) * 0.6f), 0.6f) : Wetness((now - hit) * 0.6f); }
	// what shows of it now: on the living it lasts `life` seconds (StainLife; 0 for ever) and fades only in the last fifth; a body keeps it (keep).
	// The rain and water take it either way
	float Shows(float now, float life, bool keep = false) const
	{
		if (!On())
			return 0.0f;
		const float age = now - hit;
		return Clamp01(amount - wash) * (keep || life <= 0 ? 1.0f : 1.0f - Smooth01(0.8f * life, life, age));
	}
	// the area its spatter covers, square units
	float Area() const { return On() ? 3.14159f * radius * radius * Clamp01(amount - wash) * SPATTER_FILL : 0.0f; }
	V3 Colour(float now) const
	{
		const float dry = (now - hit) * 0.6f, k = oil ? 0.0f : (dry < 8.0f ? 0.0f : (dry > 60.0f ? 1.0f : (dry - 8.0f) / 52.0f));
		return Add(Mul(fresh, 1.0f - k), Mul(old, k));
	}
	// how far it has run down from where it was, in units
	float Run(float now) const { return STAIN_RUN * Clamp01(amount) * Smooth01(0.0f, 20.0f, now - born) * (oil ? 0.4f : 1.0f); }
};

struct BodyStains
{
	int key = 0; // the entity; 0 free
	float seen = -100;
	bool body = false; // a body on the ground: it keeps its blood while it lies
	Stain s[MAX_STAINS];

	void Clear()
	{
		for (Stain& t : s)
			t = Stain();
		body = false;
	}
	// a player's body seen for the first time: what was on him, kept from now on
	void TakeFrom(const BodyStains& player)
	{
		for (int i = 0; i < MAX_STAINS; i++)
			s[i] = player.s[i];
		body = true;
	}
	float Shows(int i, float now, float life) const { return s[i].Shows(now, life, body); }
	// the share of bone `bone`'s part the blood on it covers, leaving out stain `skip`
	float Cover(int bone, const Stain* skip = nullptr) const
	{
		float a = 0;
		for (const Stain& t : s)
			if (&t != skip && t.On() && t.bone == bone)
				a += t.Area();
		return a / REGION_AREA;
	}
	bool Any(float now, float life) const
	{
		for (int i = 0; i < MAX_STAINS; i++)
			if (Shows(i, now, life) > 0.01f)
				return true;
		return false;
	}
	float Total(float now, float life) const
	{
		float n = 0;
		for (int i = 0; i < MAX_STAINS; i++)
			n += Shows(i, now, life);
		return n;
	}

	// Blood of this kind on bone `bone` at `local` (the bone's space), this much (0 to 1) and this wide (at most STAIN_MAX_R). False when it is no
	// blood that stains, or the bone's part is as covered as `cover` (a share, CoverShare) lets it be. `used`: the radius it got.
	bool Bleed(int bone, V3 local, int blood, float amount, float radius, float now, float cover = 1.0f, float* used = nullptr)
	{
		if (blood == BLOOD_NONE || bone < 0 || amount <= 0)
			return false;
		radius = fminf(radius, STAIN_MAX_R);
		Stain* use = nullptr;
		for (Stain& t : s)
			if (t.On() && t.bone == bone && Len(Sub(t.local, local)) < t.radius + 4.0f)
			{
				use = &t;
				break;
			}
		const V3 fresh = BloodColour(blood, 0, false), old = BloodColour(blood, 60, false);
		if (use != nullptr)
		{
			// the same place again: more of it, a little wider, toward the newest kind
			const float k = Clamp01(amount / (use->amount + amount));
			use->fresh = Add(Mul(use->fresh, 1.0f - k), Mul(fresh, k));
			use->old = Add(Mul(use->old, 1.0f - k), Mul(old, k));
			use->oil = blood == BLOOD_OIL || (use->oil && k < 0.5f);
			use->amount = Clamp01(use->amount + amount);
			use->radius = fminf(use->radius + radius * 0.25f, STAIN_MAX_R);
			use->local = Add(Mul(use->local, 0.8f), Mul(local, 0.2f));
			use->wash = 0;
			use->hit = now;
			Fit(*use, cover);
			if (used != nullptr)
				*used = use->radius;
			return true;
		}
		// a new one: as big as the cover left on this bone allows, none when it is full
		const float room = cover * REGION_AREA - Cover(bone) * REGION_AREA;
		if (room < 3.14159f * 1.5f * 1.5f * SPATTER_FILL * Clamp01(amount))
			return false;
		use = &s[0];
		for (Stain& t : s)
		{
			if (!t.On())
			{
				use = &t; // the first free one
				break;
			}
			if (t.amount - t.wash < use->amount - use->wash)
				use = &t;
		}
		*use = Stain();
		use->bone = bone;
		use->local = local;
		use->amount = Clamp01(amount);
		use->radius = radius;
		use->born = use->hit = now;
		use->fresh = fresh;
		use->old = old;
		use->oil = blood == BLOOD_OIL;
		Fit(*use, cover);
		if (used != nullptr)
			*used = use->radius;
		return true;
	}

	// a stain made no bigger than the cover left on its bone allows
	void Fit(Stain& t, float cover)
	{
		const float room = cover * REGION_AREA - Cover(t.bone, &t) * REGION_AREA, k = Clamp01(t.amount - t.wash) * SPATTER_FILL * 3.14159f;
		if (k > 0 && t.Area() > room)
			t.radius = room > 0 ? fmaxf(sqrtf(room / k), 0.0f) : 0.0f;
		if (t.radius < 1.0f)
			t = Stain();
	}

	// a frame: rain on him under the open sky washes the stains off over a few minutes; in water they go at once; gone when faded out
	void Step(float dt, float now, float life, float rain, bool inWater)
	{
		for (Stain& t : s)
		{
			if (!t.On())
				continue;
			if (inWater)
				t.wash += dt * 2.0f;
			else if (rain > 0)
				t.wash += dt * Clamp01(rain) / STAIN_RAIN;
			if (t.Shows(now, life, body) <= 0.0f && now - t.hit > 0.5f)
				t = Stain();
		}
	}
};

// The blood on boots that stepped in a pool (h9_nr_bloodmodels' uBlB): the renderer colours every part of the model from the feet up to
// (6 + 12 * boots) * tall over them. A player in his death sequence is still solid (the body lingers: player.cpp) and so still "alive" here, with
// his feet where a standing man's would be; lying there, all of him is within that height, and the whole body turned red. Boots only on a body
// that stands: its highest bone at least half its standing height over its feet. boots 0 to 1; top: the highest bone over the feet; height: the
// standing (or crouching) height.
inline float BootsOn(float boots, float top, float height) { return top >= 0.5f * height ? boots : 0.0f; }

// What the renderer makes of them at `over` units over the feet (gndBlood's boots without its grain): 0 none, 1 all blood.
inline float BootMask(float over, float boots, float tall)
{
	if (boots <= 0.0f || over < -6.0f)
		return 0.0f;
	const float high = (6.0f + 12.0f * boots) * tall, h = over / (high > 1.0f ? high : 1.0f);
	return Clamp01((1.0f - h) * 2.5f) * boots;
}

// How much blood a splash puts on somebody `dist` units from where it happened: none past `reach`, more the closer
inline float SplashOn(float dist, float reach) { return dist >= reach ? 0.0f : 0.75f * powf(1.0f - dist / reach, 1.5f) + 0.12f; }
} // namespace h9gore
