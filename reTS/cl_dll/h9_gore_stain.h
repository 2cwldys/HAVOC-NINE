// H9 gore: blood on a body's model, without the engine. A few stains a body (MAX_STAINS), each on one of its bones: where a hit went in, and
// where a splash from somebody shot, cut or burst near it landed, on the side facing him. A hit there again grows the stain; blood of another
// kind blends the stain toward the newest. A stain is wet and glossy at first and dries darker and matte, as BloodColour does (oil stays
// glossy), runs slowly down from where it is, fades out over POOL_LIFE on the living, is washed off by rain over a few minutes and at once by
// water. A body on the ground keeps its blood for as long as it lies there: a player's body takes over what was on the player when it is
// first seen (as it takes his holes), and only the living player is clean again when he comes back.
//
// h9_gore.cpp keeps one BodyStains for each of the nearest bodies and hands them to the new renderer (H9_BloodModel, h9_nr_bloodmodels);
// cl_dll/tests/gore_test.cpp checks the rules. ASCII only.
#pragma once

#include "h9_gore_blood.h"

namespace h9gore
{
const int MAX_STAINS = 6;
const float STAIN_LIFE = POOL_LIFE; // the stain is gone by then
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
	// what shows of it now: on the living it fades out over STAIN_LIFE; a body keeps it (keep). The rain and water take it either way
	float Shows(float now, float life, bool keep = false) const
	{
		if (!On())
			return 0.0f;
		const float l = STAIN_LIFE * life, age = now - hit;
		return Clamp01(amount - wash) * (keep ? 1.0f : 1.0f - Smooth01(0.6f * l, l, age));
	}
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

	// Blood of this kind on bone `bone` at `local` (the bone's space), this much (0 to 1) and this wide. False when it is no blood that stains.
	bool Bleed(int bone, V3 local, int blood, float amount, float radius, float now)
	{
		if (blood == BLOOD_NONE || bone < 0 || amount <= 0)
			return false;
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
			use->radius = fminf(use->radius + radius * 0.25f, 14.0f);
			use->local = Add(Mul(use->local, 0.8f), Mul(local, 0.2f));
			use->wash = 0;
			use->hit = now;
			return true;
		}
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
		use->radius = fminf(radius, 14.0f);
		use->born = use->hit = now;
		use->fresh = fresh;
		use->old = old;
		use->oil = blood == BLOOD_OIL;
		return true;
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

// How much blood a splash puts on somebody `dist` units from where it happened: none past `reach`, more the closer
inline float SplashOn(float dist, float reach) { return dist >= reach ? 0.0f : 0.55f * (1.0f - dist / reach) * (1.0f - dist / reach) + 0.05f; }
} // namespace h9gore
