// gore_test rules: the blood that lies and what feet, the weather, hits and bodies do with it (h9_gore_blood.h, h9_gore_wade.h,
// h9_gore_stain.h), in a room with no game: a floor at z 0, water past x 1000, a rain puddle round (0, 400), the sky over y > 300.
#pragma once

#include "../h9_gore_stain.h"

#include <memory>

// a BloodShow of its own for a check, on the heap (a few of them on the stack would overflow it)
#define SHOW(name) std::unique_ptr<h9gore::BloodShow> name##Own(new h9gore::BloodShow()); h9gore::BloodShow& name = *name##Own

namespace bloodchecks
{
using namespace h9gore;

struct Floor : Host
{
	int ripples = 0, sounds = 0;
	bool Trace(V3 a, V3 b, V3& at, V3& n) override
	{
		if (!(a.z >= 0 && b.z < 0))
			return false;
		const float t = a.z / (a.z - b.z);
		at = Add(a, Mul(Sub(b, a), t));
		n = Vec(0, 0, 1);
		hitEnt = 0;
		return true;
	}
	void Sound(int, V3, float, int) override { sounds++; }
	void Sparks(V3) override {}
	V3 Light(V3) override { return Vec(1, 1, 1); }
	V3 Where(int) override { return Vec(0, 0, 0); }
	bool Sky(V3 at) override { return at.y > 300; }
	bool Puddle(V3 at) override { return fabsf(at.x) < 40 && fabsf(at.y - 400) < 40; }
	bool InWater(V3 at) override { return at.x > 1000; }
	void Ripple(V3, float, float) override { ripples++; }
};

// a walk from `from` to `to` at `speed` units a second, 60 frames a second
inline void WalkLine(BloodShow& b, int key, V3 from, V3 to, float speed, bool crouch = false)
{
	const float len = Len(Sub(to, from));
	const int n = (int)(len / speed * 60.0f) + 1;
	for (int i = 0; i <= n; i++)
	{
		b.now += 1.0f / 60.0f;
		b.Step(1.0f / 60.0f);
		b.Walk(key, Add(from, Mul(Sub(to, from), (float)i / n)), 1.0f, crouch);
	}
}

inline void Run()
{
	Floor room;
	// ---- stepping in a pool
	{
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 100;
		b.PoolUnder(7, Vec(0, 0, 20), BLOOD_RED, 40, false);
		for (int i = 0; i < 600; i++) // ten seconds: it has grown, and is still wet
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			b.PoolUnder(7, Vec(0, 0, 20), BLOOD_RED, 40, false);
		}
		CHECK(b.Count(2) == 1);
		WalkLine(b, 3, Vec(-60, 0, 1), Vec(0, 0, 1), 150);
		CHECK(b.StepsOf(3) == FEET_STEPS);
		CHECK(room.sounds > 0);
		WalkLine(b, 3, Vec(0, 0, 1), Vec(950, 0, 1), 150);
		CHECK(b.StepsOf(3) == 0);
		const int prints = b.Count(5);
		CHECK(prints >= FEET_STEPS - 2 && prints <= FEET_STEPS);

		// another player whose solid is 0 on this client walks all the same: bloody boots from the pool, then blood prints; a corpse and a monster
		// that is not solid do not walk
		CHECK(BodyAlive(true, 0, false, false) && BodyAlive(true, 3, false, false) && !BodyAlive(true, 0, true, false) && !BodyAlive(true, 3, true, false));
		CHECK(BodyAlive(false, 3, false, true) && !BodyAlive(false, 0, false, true) && !BodyAlive(false, 3, false, false) && !BodyAlive(false, 3, true, true));
		const int before = b.Count(5);
		if (BodyAlive(true, 0, false, false))
			WalkLine(b, 12, Vec(-60, 0, 1), Vec(0, 0, 1), 150);
		CHECK(b.StepsOf(12) == FEET_STEPS);
		if (BodyAlive(true, 0, true, false))
			WalkLine(b, 13, Vec(-60, 0, 1), Vec(0, 0, 1), 150);
		CHECK(b.StepsOf(13) == 0);
		WalkLine(b, 12, Vec(0, 0, 1), Vec(950, 0, 1), 150);
		CHECK(b.Count(5) > before);

		// a vehicle worn as a player model goes through the pool and on: no print of a foot (h9_feet_calc.h)
		const int walked = b.Count(5);
		b.GiveSteps(14, FEET_STEPS, BLOOD_RED);
		for (int i = 0; i <= 300; i++)
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			b.Walk(14, Vec(100.0f + 3.0f * i, 50, 1), 1.0f, false, false, false);
		}
		CHECK(b.StepsOf(14) < FEET_STEPS && b.Count(5) <= walked);

		// he dies (or comes back): his bloody boots are forgotten, and walking on leaves no more blood prints
		SHOW(d2);
		d2.host = &room;
		d2.Clear();
		d2.now = 100;
		d2.PoolUnder(7, Vec(0, 0, 20), BLOOD_RED, 40, false);
		for (int i = 0; i < 600; i++)
		{
			d2.now += 1.0f / 60;
			d2.Step(1.0f / 60);
			d2.PoolUnder(7, Vec(0, 0, 20), BLOOD_RED, 40, false);
		}
		WalkLine(d2, 9, Vec(-60, 0, 1), Vec(0, 0, 1), 150);
		CHECK(d2.StepsOf(9) == FEET_STEPS);
		d2.Forget(9);
		CHECK(d2.StepsOf(9) == 0);
		const int kept = d2.Count(5);
		WalkLine(d2, 9, Vec(100, 0, 1), Vec(400, 0, 1), 150); // on, away from the pool
		CHECK(d2.Count(5) == kept && d2.StepsOf(9) == 0);

		// prints alternate feet and fade
		SHOW(c);
		c.host = &room;
		c.Clear();
		c.now = 10;
		c.GiveSteps(4, FEET_STEPS, BLOOD_RED);
		WalkLine(c, 4, Vec(-500, -100, 1), Vec(500, -100, 1), 150);
		int n = 0, alternate = 0, fading = 0;
		bool lastLeft = false;
		float lastStrength = 2;
		c.EachWet([&](int, V3, V3, V3, float) {});
		for (int k = 0; k < MAX_PRINTS; k++)
		{
			const Print* q = c.PrintAt(k);
			if (q == nullptr || q->strength <= 0 || q->smear)
				continue;
			if (n > 0)
			{
				alternate += q->left != lastLeft;
				fading += q->strength < lastStrength;
			}
			lastLeft = q->left;
			lastStrength = q->strength;
			n++;
		}
		CHECK(n == FEET_STEPS);
		CHECK(alternate == n - 1);
		CHECK(fading == n - 1);
		// the list never grows past its length
		for (int r = 0; r < 20; r++)
		{
			c.GiveSteps(4, FEET_STEPS, BLOOD_RED);
			WalkLine(c, 4, Vec(-500, (float)r * 10, 1), Vec(500, (float)r * 10, 1), 300);
		}
		CHECK(c.Count(5) <= MAX_PRINTS && c.Count(5) > MAX_PRINTS / 2);
	}
	// a monster: no player's index, its own blood, a big body, its speed from where it is frame to frame; a crawler smears
	{
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 100;
		b.PoolUnder(512, Vec(0, 0, 20), BLOOD_GREEN, 48, false);
		for (int i = 0; i < 600; i++)
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			b.PoolUnder(512, Vec(0, 0, 20), BLOOD_GREEN, 48, false);
		}
		for (int i = 0; i <= 120; i++) // a mutant twice a man's size through it and on
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			b.Walk(700, Vec(-60.0f + i * 7.0f, 0, 1), 2.0f, false);
		}
		const Print* first = nullptr;
		int prints = 0;
		for (int k = 0; k < MAX_PRINTS; k++)
			if (b.PrintAt(k)->strength > 0 && !b.PrintAt(k)->smear)
			{
				prints++;
				first = first ? first : b.PrintAt(k);
			}
		CHECK(prints > 0 && prints <= 900 / (int)(STRIDE * 2.0f) + 1);
		CHECK(first != nullptr && first->blood == BLOOD_GREEN && first->size == 2.0f);
		SHOW(c);
		c.host = &room;
		c.Clear();
		c.now = 10;
		c.GiveSteps(701, FEET_STEPS, BLOOD_YELLOW);
		for (int i = 0; i <= 200; i++)
		{
			c.now += 1.0f / 60;
			c.Step(1.0f / 60);
			c.Walk(701, Vec(i * 3.0f, 50, 1), 1.0f, false, true);
		}
		CHECK(c.Count(5) == 0 && c.StepsOf(701) < FEET_STEPS);
		int smears = 0;
		for (int k = 0; k < MAX_PRINTS; k++)
			smears += c.PrintAt(k)->strength > 0 && c.PrintAt(k)->smear && c.PrintAt(k)->blood == BLOOD_YELLOW;
		CHECK(smears > 0);
	}
	// a dry pool gives none
	{
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 100;
		b.PoolUnder(7, Vec(0, 0, 20), BLOOD_RED, 40, true); // it lay before: dry already
		for (int i = 0; i < 60 * 40; i++)
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			b.PoolUnder(7, Vec(0, 0, 20), BLOOD_RED, 40, true);
		}
		CHECK(b.Count(2) == 1);
		WalkLine(b, 3, Vec(-60, 0, 1), Vec(60, 0, 1), 150);
		CHECK(b.StepsOf(3) == 0 && b.Count(5) == 0);
	}
	// a clean rain puddle rinses half of what is left at each step in it
	{
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 10;
		b.weather.water = 1;
		b.GiveSteps(5, FEET_STEPS, BLOOD_RED);
		WalkLine(b, 5, Vec(-30, 400, 1), Vec(30, 400, 1), 120);
		CHECK(b.StepsOf(5) < FEET_STEPS / 2);
		CHECK(Rinse(FEET_STEPS) == FEET_STEPS / 2 && Rinse(1) == 0);
	}
	// ---- the weather
	{
		Weather in, rain, snow, sand, acid;
		rain.open = snow.open = sand.open = acid.open = true;
		rain.rain = 1;
		snow.snow = 1;
		sand.sand = 1;
		acid.rain = acid.acid = 1;
		in.rain = 1; // rain, but a roof over it
		CHECK(DrySpeed(in) == 1.0f && WashSpeed(in) == 1.0f && Gloss(in) == 1.0f);
		CHECK(DrySpeed(rain) < 1.0f && WashSpeed(rain) > 1.0f);      // rain keeps it wet and washes it out sooner
		CHECK(WashSpeed(acid) > WashSpeed(rain));                     // acid rain sooner still
		CHECK(GroundOf(snow) == GROUND_SNOW && Gloss(snow) < 0.5f && WashSpeed(snow) < 1.0f && DrySpeed(snow) > 1.0f); // matte, kept, soaked in
		CHECK(GroundOf(sand) == GROUND_SAND && Gloss(sand) < 0.5f && DrySpeed(sand) > DrySpeed(snow));                 // matte, a short wet phase
		// a pool under the rain goes sooner than one under a roof; one in the snow later
		float gone[3];
		for (int k = 0; k < 3; k++)
		{
			SHOW(b);
			b.host = &room;
			b.Clear();
			b.liquid = true;
			b.now = 10;
			if (k == 1)
				b.weather.rain = 1;
			if (k == 2)
				b.weather.snow = 1;
			const V3 at = Vec(-200, k == 0 ? 0.0f : 600.0f, 20);
			b.PoolUnder(9, at, BLOOD_RED, 30, false);
			gone[k] = 0;
			for (int i = 0; i < 60 * 200 && gone[k] == 0; i++)
			{
				b.now += 1.0f / 60;
				b.Step(1.0f / 60);
				if (b.Count(2) == 0)
					gone[k] = b.now;
			}
		}
		CHECK(gone[1] > 0 && gone[1] < gone[0] && gone[2] > gone[0]);
		// a pool a rain puddle touches is diluted
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.liquid = true;
		b.weather.water = 1;
		b.weather.rain = 0.5f;
		b.now = 10;
		b.PoolUnder(9, Vec(0, 420, 20), BLOOD_RED, 30, false);
		for (int i = 0; i < 60 * 10; i++)
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
		}
		float dilute = 0, gloss = 0;
		b.EachLiquid([&](const BloodShow::Liquid& q) { dilute = q.dilute, gloss = q.gloss; });
		CHECK(dilute > 0.2f && gloss == 1.0f);
		// the rain rings a pool under the sky, and not one under a roof
		for (int k = 0; k < 2; k++)
		{
			Floor here;
			SHOW(r);
			r.host = &here;
			r.Clear();
			r.liquid = true;
			r.weather.rain = 1;
			r.now = 10;
			r.PoolUnder(12, Vec(-300, k == 0 ? 600.0f : 0.0f, 20), BLOOD_RED, 30, false);
			for (int i = 0; i < 60 * 5; i++)
			{
				r.now += 1.0f / 60;
				r.Step(1.0f / 60);
			}
			CHECK(k == 0 ? here.ripples > 5 : here.ripples == 0);
		}
	}
	// ---- water: a cloud, not a pool
	{
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 10;
		b.Through(Vec(1100, 0, 40), Vec(1, 0, 0), 90, BLOOD_RED, 5, false);
		CHECK(b.Count(6) > 0 && b.Count(0) == 0 && b.Count(3) == b.Count(6));
		b.PoolUnder(11, Vec(1100, 0, 10), BLOOD_RED, 30, false);
		for (int i = 0; i < 120; i++)
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			b.PoolUnder(11, Vec(1100, 0, 10), BLOOD_RED, 30, false);
		}
		int liquids = 0;
		b.EachLiquid([&](const BloodShow::Liquid&) { liquids++; });
		CHECK(liquids == 0 && b.Count(6) > 2);
	}
	// ---- the existing gore makes more blood
	{
		// a cut: the body's pool and a smaller one where the limb lies
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 10;
		b.PoolUnder(2, Vec(0, 0, 10), BLOOD_RED, 27, false);
		b.LimbPool(1, Vec(60, 30, 5), BLOOD_RED, 11);
		CHECK(b.Count(2) == 2);
		// a burst head: small pools round it, then one pool
		SHOW(h);
		h.host = &room;
		h.Clear();
		h.now = 10;
		h.BurstPools(2, Vec(0, 30, 10), BLOOD_RED, 77);
		CHECK(h.Count(2) == 3);
		for (int i = 0; i < 60 * 12; i++)
		{
			h.now += 1.0f / 60;
			h.Step(1.0f / 60);
			if (i > 30)
				h.PoolUnder(2, Vec(0, 10, 10), BLOOD_RED, 40, false);
		}
		CHECK(h.Count(2) == 1);
		// big fresh spatter on the floor is a puddle you can step in; small spatter is not
		SHOW(s);
		s.host = &room;
		s.Clear();
		s.now = 10;
		CHECK(s.Splash(Vec(0, 0, 0), Vec(0, 0, 1), Vec(1, 0, 0), 9.0f, BLOOD_RED, 3, false));
		CHECK(s.Splash(Vec(0, 200, 0), Vec(0, 0, 1), Vec(1, 0, 0), 3.0f, BLOOD_RED, 3, false));
		WalkLine(s, 6, Vec(-40, 200, 1), Vec(40, 200, 1), 150);
		CHECK(s.StepsOf(6) == 0);
		WalkLine(s, 6, Vec(-40, 0, 1), Vec(0, 0, 1), 150);
		CHECK(s.StepsOf(6) == SPLAT_STEPS);
	}
	// ---- the pool under a body that died: there on the death frame, under the trunk, spreading fast and then slowly
	{
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 50;
		const float size = DeathPoolSize(1.0f, 0, 1);
		CHECK(size >= 40.0f && size <= 55.0f);                                       // a man shot dead: 80 to 110 across in the end
		CHECK(b.BodyPool(21, Vec(5, 0, 44), BLOOD_RED, size, false, 96.0f));         // the trunk still high in the death animation
		V3 mid;
		const float r0 = b.PoolRadius(21, &mid);
		CHECK(r0 >= 12.0f && fabsf(mid.z) < 1.0f);                                   // a puddle at once, on the floor
		// the body falls back 30 units in its first second; the young pool follows it
		float r1 = 0, r5 = 0, r20 = 0;
		for (int i = 1; i <= 60 * 20; i++)
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			const float t = i / 60.0f;
			b.BodyPool(21, Vec(5.0f - 30.0f * Clamp01(t), 0, 44.0f - 30.0f * Clamp01(t)), BLOOD_RED, size, false, 96.0f);
			if (i == 60)
				r1 = b.PoolRadius(21);
			if (i == 300)
				r5 = b.PoolRadius(21);
		}
		r20 = b.PoolRadius(21, &mid);
		CHECK(r1 >= 20.0f && r1 < r5 && r5 < r20);
		CHECK(r5 >= 36.0f && r20 * 2.0f >= 80.0f && r20 * 2.0f <= 110.0f);
		CHECK(fabsf(mid.x - (-25.0f)) < 7.0f);                                       // where the body lies
		CHECK(b.Count(2) == 1);
		// more of a body gone, more wounds, a bigger body: a bigger pool; a monster twice a man's size twice as big
		CHECK(DeathPoolSize(1, 1, 1) > size && DeathPoolSize(1, 0, 4) > size && DeathPoolSize(1, 2, 1) > DeathPoolSize(1, 1, 1));
		CHECK(fabsf(DeathPoolSize(2.0f, 0, 1) - 2.0f * size) < 0.01f && DeathPoolSize(9.0f, 0, 1) == DeathPoolSize(2.2f, 0, 1) && DeathPoolSize(0.1f, 0, 1) == DeathPoolSize(0.5f, 0, 1));
		// a body in the air has none yet; a pool that lay before is its full size at once
		SHOW(c);
		c.host = &room;
		c.Clear();
		c.now = 10;
		CHECK(!c.BodyPool(22, Vec(0, 0, 300), BLOOD_RED, size, false, 96.0f) && c.PoolRadius(22) == 0.0f);
		CHECK(c.BodyPool(23, Vec(0, 200, 30), BLOOD_GREEN, size, true, 96.0f) && c.PoolRadius(23) > size * 0.99f);
		CHECK(PoolGrowth(0) == POOL_START && PoolGrowth(1) > 0.45f && PoolGrowth(5) > 0.85f && PoolGrowth(20) > 0.99f);
	}
	// ---- one player who died twice: each of his bodies has a pool of its own, which stays where it is and only grows
	for (float apart : {30.0f, 60.0f, 100.0f, 150.0f, 400.0f})
	{
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 50;
		const float size = DeathPoolSize(1.0f, 0, 1);
		const V3 at[2] = {Vec(0, 0, 20), Vec(0, apart, 20)};
		int wrong = 0;
		float was[2] = {0, 0};
		for (int i = 0; i < 60 * 9; i++)
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			for (int k = 0; k < (i < 60 ? 1 : 2); k++) // the second death a second later
				b.BodyPool(3, at[k], BLOOD_RED, size, false, 96.0f, 200 + k);
			for (int k = 0; k < (i < 60 ? 1 : 2) && apart > 48; k++)
			{
				float r = 0;
				b.EachLiquid([&](const BloodShow::Liquid& q) {
					if (Len(Sub(Vec(q.at.x, q.at.y, 0), Vec(at[k].x, at[k].y, 0))) < 3)
						r = fmaxf(r, q.rad[0]);
				});
				wrong += r <= 0 || r < was[k] - 0.01f;
				was[k] = r;
			}
		}
		CHECK(wrong == 0);
		CHECK(b.Count(2) == (apart > 48 ? 2 : 1));
	}
	// and the player's own body, then the one he leaves there: the same pool
	{
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 50;
		for (int i = 0; i < 300; i++)
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			b.BodyPool(3, Vec(0, 0, 20), BLOOD_RED, 45, false, 96.0f, i < 120 ? 3 : 201);
		}
		CHECK(b.Count(2) == 1);
	}
	// a limb that lies in a body's pool: that takes its puddle in once and does not swell from it frame after frame
	{
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 50;
		float alone = 0;
		for (int k = 0; k < 2; k++)
		{
			b.Clear();
			b.now = 50;
			int most = 0;
			for (int i = 0; i < 60 * 12; i++)
			{
				b.now += 1.0f / 60;
				b.BodyPool(3, Vec(0, 0, 20), BLOOD_RED, 45, false, 96.0f, 201);
				if (k == 1)
					b.LimbPool(1, Vec(12, 0, 2), BLOOD_RED, 9.0f);
				b.Step(1.0f / 60);
				most = b.Count(2) > most ? b.Count(2) : most;
			}
			CHECK(most == 1);
			if (k == 0)
				alone = b.PoolRadius(3);
			else
				CHECK(b.PoolRadius(3) < alone + 6.0f);
		}
		b.LimbPool(2, Vec(300, 0, 2), BLOOD_RED, 9.0f); // away from any it has its own
		CHECK(b.Count(2) == 2);
	}
	// more bodies in sight than there are pools: those that have one keep it
	{
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 50;
		int shrank = 0;
		float was[80] = {0};
		for (int i = 0; i < 60 * 4; i++)
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			for (int k = 0; k < 80; k++)
				b.BodyPool(100 + k, Vec(-450.0f + 100.0f * (k % 10), -350.0f + 100.0f * (k / 10), 20), BLOOD_RED, 45, false, 96.0f, 100 + k);
			for (int k = 0; k < 80; k++)
			{
				const float r1 = b.PoolRadius(100 + k);
				shrank += r1 < was[k] - 0.01f;
				was[k] = r1;
			}
		}
		CHECK(shrank == 0);
		CHECK(b.Count(2) >= 60);
	}
	// ---- prints stay long, and the rain takes them sooner
	{
		for (int k = 0; k < 2; k++)
		{
			SHOW(b);
			b.host = &room;
			b.Clear();
			b.now = 10;
			b.GiveSteps(4, FEET_STEPS, BLOOD_RED);
			const float y = k == 0 ? 0.0f : 600.0f; // under a roof, or out in the rain
			b.weather.rain = k == 0 ? 0.0f : 1.0f;
			WalkLine(b, 4, Vec(0, y, 1), Vec(900, y, 1), 150);
			const int laid = b.Count(5);
			CHECK(laid >= FEET_STEPS - 2 && laid <= FEET_STEPS && laid >= 20);
			for (int i = 0; i < (int)(MARK_LIFE * 1.5f); i++) // well past a splash's life
			{
				b.now += 1.0f;
				b.Step(1.0f);
			}
			CHECK(k == 0 ? b.Count(5) == laid : b.Count(5) == 0);
		}
		CHECK(PrintStrength(1) > 0.4f && PrintStrength(FEET_STEPS) > PrintStrength(1));
	}
	// ---- spurts and trails
	{
		CHECK(SpurtStrength(10) < SpurtStrength(100) && SpurtStrength(1000) == 1.0f && SpurtStrength(255) <= 1.0f);
		CHECK(SpurtPulses(20) == 1 && SpurtPulses(90) == 2 && SpurtPulses(255) == 3);
		int drops[2];
		for (int k = 0; k < 2; k++)
		{
			SHOW(b);
			b.host = &room;
			b.Clear();
			b.now = 10;
			b.Spurt(Vec(0, 0, 40), Vec(-1, 0, 0), Vec(1, 0, 0), k == 0 ? 15.0f : 200.0f, BLOOD_RED, 4);
			for (int i = 0; i < 70; i++) // the pulses come within about a second
			{
				b.now += 1.0f / 60;
				b.Step(1.0f / 60);
			}
			drops[k] = 0;
			for (int i = 0; i < 60 * 3; i++)
			{
				b.now += 1.0f / 60;
				b.Step(1.0f / 60);
			}
			drops[k] = b.Count(0);
		}
		CHECK(drops[0] > 0 && drops[1] > drops[0] && drops[1] < 40);
		CHECK(DripGap(0, 300) == 0 && DripGap(0.8f, 0) > DripGap(0.8f, 250) && DripGap(1.0f, 1000) >= 0.12f);
		int trail[2];
		for (int k = 0; k < 2; k++)
		{
			SHOW(b);
			b.host = &room;
			b.Clear();
			b.now = 10;
			for (int i = 0; i < 60 * 6; i++)
			{
				b.now += 1.0f / 60;
				b.Step(1.0f / 60);
				const float x = k == 0 ? 0.0f : i * 250.0f / 60.0f;
				b.Trail(8, Vec(x, 0, 36), Vec(x, 0, 0), Vec(k == 0 ? 0.0f : 250.0f, 0, 0), 0.8f, BLOOD_RED);
			}
			trail[k] = b.Count(0) + b.Count(3);
		}
		CHECK(trail[0] > 0 && trail[1] > trail[0]);
	}
	// ---- a wounded body bleeds for DRIP_SECONDS after its last hit and no longer, at full health and badly hurt (the server's drips,
	// which once dripped for as long as he stayed hurt: for good, as health never comes back in TS); healed, it stops at once
	{
		const float stains = 2.0f; // blood on him from the fight: its own 150 s
		for (int low = 0; low < 2; low++)
			for (int heal = 0; heal < 2; heal++)
			{
				BleedClock clock;
				clock.Hit(10.0f);
				float nextTrail = 0, nextBody = 0;
				int early = 0, late = 0, after = 0, afterHeal = 0;
				for (float t = 10.0f; t < 10.0f + 120.0f; t += 1.0f / 60)
				{
					if (heal == 1 && t >= 15.0f && clock.hit >= 0)
						clock.Healed();
					const float left = clock.Left(t), hurt = BleedHurt(low == 1, stains, left);
					int drops = 0;
					const float gap = DripGap(hurt, 0.0f); // standing (Trail)
					if (gap > 0 && t >= nextTrail)
						nextTrail = t + gap, drops++;
					const float body = low == 1 ? BadlyHurtGap(left, 0.5f) : 0.0f; // the badly hurt drip from his body
					if (body > 0 && t >= nextBody)
						nextBody = t + body, drops++;
					if (t < 15.0f)
						early += drops;
					else if (t >= 10.0f + DRIP_SECONDS * 0.6f && t < 10.0f + DRIP_SECONDS)
						late += drops;
					if (t >= 10.0f + DRIP_SECONDS)
						after += drops;
					if (heal == 1 && t >= 15.0f)
						afterHeal += drops;
				}
				if (heal == 0)
				{
					CHECK(early >= 4);                 // he bleeds after the hit
					CHECK(late > 0 && late < early * 2); // fading: as many drops in its last ten seconds as in its first five, at most twice
				}
				CHECK(after == 0);               // and not past DRIP_SECONDS, badly hurt or not
				CHECK(heal == 0 || afterHeal == 0); // healed: none from then
			}
		BleedClock clock;
		CHECK(clock.Left(5.0f) == 0.0f); // never hit: no bleeding
		clock.Hit(10.0f);
		CHECK(clock.Left(10.0f) == 1.0f && clock.Left(10.0f + DRIP_SECONDS) == 0.0f && clock.Left(5.0f) == 0.0f); // a hit after now: a new map
		clock.Hit(40.0f);
		CHECK(clock.Left(41.0f) > 0.9f); // a new hit starts it again
		CHECK(BleedHurt(true, 0, 1) == 0.75f && BleedHurt(false, 0, 1) == 0.0f && BleedHurt(true, 4, 0) == 0.0f);
		CHECK(DripGap(0.05f, 0) > DripGap(0.5f, 0) * 4); // a fading body drips seldom
		// and the trail itself: none left in the air a few seconds after DRIP_SECONDS
		SHOW(b);
		b.host = &room;
		b.Clear();
		b.now = 10;
		clock.Hit(10.0f);
		for (int i = 0; i < 60 * 40; i++)
		{
			b.now += 1.0f / 60;
			b.Step(1.0f / 60);
			b.Trail(8, Vec(0, 0, 36), Vec(0, 0, 0), Vec(0, 0, 0), BleedHurt(true, stains, clock.Left(b.now)), BLOOD_RED);
		}
		CHECK(b.Count(3) == 0); // no drop in the air
		printf("bleeding: stops %.0f s after the last hit, at once when healed\n", DRIP_SECONDS);
	}
	// ---- every switch stops its own part, and cl_h9_gore 0 all of them
	{
		SHOW(b);
		b.host = &room;
		Switch(b, 2, true, true, true, true, true);
		CHECK(b.spurts && b.trails && b.footprints && b.wade && b.liquid);
		Switch(b, 2, false, true, true, true, true);
		b.Clear();
		b.now = 10;
		b.Spurt(Vec(0, 0, 40), Vec(-1, 0, 0), Vec(1, 0, 0), 200, BLOOD_RED, 4);
		CHECK(b.Count(3) == 0);
		Switch(b, 2, true, false, true, true, true);
		for (int i = 0; i < 120; i++)
			b.now += 1.0f / 60, b.Trail(8, Vec(0, 0, 36), Vec(0, 0, 0), Vec(250, 0, 0), 1.0f, BLOOD_RED);
		CHECK(b.Count(3) == 0);
		Switch(b, 2, true, true, false, true, true);
		b.GiveSteps(4, FEET_STEPS, BLOOD_RED);
		WalkLine(b, 4, Vec(-300, -100, 1), Vec(300, -100, 1), 150);
		CHECK(b.Count(5) == 0);
		Switch(b, 2, true, true, true, false, true);
		CHECK(!b.liquid && !b.footprints);
		b.PoolUnder(1, Vec(0, 0, 20), BLOOD_RED, 40, false);
		WalkLine(b, 6, Vec(-60, 0, 1), Vec(60, 0, 1), 150);
		CHECK(b.StepsOf(6) == 0);
		Switch(b, 0, true, true, true, true, true);
		CHECK(!b.spurts && !b.trails && !b.footprints && !b.wade && !b.liquid);
	}
	// ---- blood on bodies
	{
		BodyStains p;
		p.key = 3;
		const float t0 = 50;
		CHECK(p.Bleed(4, Vec(1, 2, 3), BLOOD_RED, 0.3f, 6, t0));
		const float one = p.Shows(0, t0, 1) + p.Shows(1, t0, 1) + p.Shows(2, t0, 1);
		CHECK(p.Bleed(4, Vec(2, 2, 3), BLOOD_RED, 0.3f, 6, t0 + 1));
		CHECK(p.Total(t0 + 1, 1) > one);                             // the same place again: more
		int used = 0;
		for (const Stain& s : p.s)
			used += s.On();
		CHECK(used == 1);
		const Stain& s = p.s[0];
		CHECK(s.Wet(t0 + 1) > 0.9f && s.Wet(t0 + 90) < 0.1f);         // wet, then dry
		V3 c0 = s.Colour(t0 + 1), c1 = s.Colour(t0 + 120);
		CHECK(c1.x < c0.x);                                           // darker as it dries
		CHECK(p.Total(t0 + 1 + STAIN_LIFE, STAIN_LIFE) == 0.0f);      // faded out on the living
		CHECK(!p.Bleed(4, Vec(0, 0, 0), BLOOD_NONE, 0.5f, 6, t0));      // nothing bleeds out of a bloodless body
		// rain washes it off over a few minutes, water at once
		BodyStains r = p, w = p;
		for (int i = 0; i < 60 * 200; i++)
			r.Step(1.0f / 60, t0 + 1, 1, 1.0f, false);
		CHECK(r.Total(t0 + 1, 1) == 0.0f);
		for (int i = 0; i < 60; i++)
			w.Step(1.0f / 60, t0 + 1, 1, 0.0f, true);
		CHECK(w.Total(t0 + 1, 1) == 0.0f);
		// a droid's is oil, an alien's splash on a man is green, blended toward the newest
		BodyStains d;
		d.Bleed(2, Vec(0, 0, 0), BLOOD_OIL, 0.5f, 6, t0);
		const Stain& o = d.s[0];
		CHECK(o.oil && Len(Sub(o.Colour(t0), BloodColour(BLOOD_OIL, 0, false))) < 1e-4f && o.Wet(t0 + 200) >= 0.6f);
		BodyStains m;
		m.Bleed(5, Vec(0, 0, 0), BLOOD_RED, 0.2f, 6, t0);
		m.Bleed(5, Vec(0, 0, 0), BLOOD_GREEN, 0.6f, 6, t0 + 1);
		const Stain& g = m.s[0];
		CHECK(g.Colour(t0 + 1).y > g.Colour(t0 + 1).x);              // green now
		CHECK(SplashOn(10, 96) > SplashOn(60, 96) && SplashOn(100, 96) == 0.0f);
		CHECK(SplashOn(40, 80) > 0.3f); // someone a step away from a hit gets a stain you can see
		// a player's body keeps what was on him; the player who comes back is clean
		BodyStains corpse;
		corpse.TakeFrom(p);
		p.Clear();
		CHECK(p.Total(t0 + 1, 1) == 0.0f && corpse.Total(t0 + 1, 1) > 0.0f);
		CHECK(corpse.Total(t0 + 1 + STAIN_LIFE * 4, 1) > 0.0f);     // kept for as long as the body lies
		// an NPC's body is the NPC: it keeps its blood once dead
		BodyStains npc;
		npc.Bleed(1, Vec(0, 0, 0), BLOOD_GREEN, 0.5f, 6, t0);
		npc.body = true;
		CHECK(npc.Total(t0 + 600, 1) > 0.0f);

		// cl_h9_gore_stains: 150 s by default, fading only in its last fifth; 0 keeps it till it is washed off or he dies
		StainRules rules;
		CHECK(rules.seconds == 150.0f && STAIN_SECONDS == 150.0f && rules.cover == 35.0f && rules.body && rules.splash && rules.hands);
		BodyStains lasting;
		lasting.Bleed(3, Vec(0, 0, 0), BLOOD_RED, 0.7f, 5, t0);
		const float life = StainLife(rules, 1.0f);
		CHECK(lasting.Total(t0 + 0.75f * life, life) > 0.69f);      // all of it three quarters of the way
		CHECK(lasting.Total(t0 + 120, life) > 0.3f);                 // still seen at two minutes
		CHECK(lasting.Total(t0 + 151, life) == 0.0f);                // gone after its 150 s
		StainRules five = rules;
		five.seconds = 300;
		CHECK(lasting.Total(t0 + 240, StainLife(five, 1.0f)) > 0.5f); // at 300 s, seen at four minutes
		StainRules ever = rules;
		ever.seconds = 0;
		CHECK(StainLife(ever, 1.0f) == 0.0f && lasting.Total(t0 + 3600, StainLife(ever, 1.0f)) > 0.69f); // 0: for ever
		CHECK(StainLife(rules, 0.5f) == 75.0f);                      // cl_h9_gore_dm on a deathmatch map
		BodyStains rained = lasting, dunked = lasting, respawned = lasting;
		for (int i = 0; i < 60 * 200; i++)
			rained.Step(1.0f / 60, t0 + 1, StainLife(ever, 1.0f), 1.0f, false);
		for (int i = 0; i < 60; i++)
			dunked.Step(1.0f / 60, t0 + 1, StainLife(ever, 1.0f), 0.0f, true);
		respawned.Clear();
		CHECK(rained.Total(t0 + 1, 0) == 0.0f && dunked.Total(t0 + 1, 0) == 0.0f && respawned.Total(t0 + 1, 0) == 0.0f); // rain, water, respawn

		// splash sized: one hit stays a patch round its point; many hits never cover more than the cap of a bone's part
		BodyStains single;
		single.Bleed(2, Vec(4, 0, 0), BLOOD_RED, 0.9f, 20.0f, t0, CoverShare(rules.cover));
		int on1 = 0;
		for (const Stain& u : single.s)
			on1 += u.On();
		CHECK(on1 == 1 && single.s[0].radius <= STAIN_MAX_R && single.Cover(2) < 0.2f);
		BodyStains many;
		for (int i = 0; i < 80; i++)
		{
			const float a = i * 2.39996f, r = 2.0f + (i % 7) * 2.0f;
			many.Bleed(2, Vec(cosf(a) * r, sinf(a) * r, (i % 5) * 3.0f - 6.0f), BLOOD_RED, 0.8f, 6.0f, t0 + i * 0.5f, CoverShare(rules.cover));
		}
		CHECK(many.Cover(2) <= CoverShare(rules.cover) + 1e-3f && many.Cover(2) > 0.1f);
		StainRules tight = rules;
		tight.cover = 10;
		BodyStains few;
		for (int i = 0; i < 40; i++)
			few.Bleed(2, Vec((float)(i % 6) * 9.0f, 0, 0), BLOOD_RED, 0.8f, 6.0f, t0, CoverShare(tight.cover));
		CHECK(few.Cover(2) <= 0.10f + 1e-3f);

		// a player in his death sequence is still solid, so still walked and given his bloody boots; lying, all of him is within the boots'
		// height, and the renderer coloured the whole body. Only a body that stands has boots.
		{
			const float feet = 0, boots = 1.0f, tall = 1.0f;
			float standing = 0, lying = 0, lyingFixed = 0;
			int n = 0;
			for (float z = 0; z <= 72.0f; z += 2.0f, n++)
				standing += BootMask(z - feet, BootsOn(boots, 70.0f, 72.0f), tall); // bones up to 70 over the feet
			for (float z = 0; z <= 14.0f; z += 2.0f)
			{
				lying += BootMask(z - feet, boots, tall);                           // as it was: the whole lying body
				lyingFixed += BootMask(z - feet, BootsOn(boots, 14.0f, 72.0f), tall);
			}
			CHECK(lying / 8.0f > 0.9f);                // the bug: nearly all of a lying body was blood
			CHECK(lyingFixed == 0.0f);                 // now none on a body that lies
			CHECK(standing / n < 0.3f && standing > 0); // a standing man's boots: his feet and shins only
			CHECK(BootsOn(boots, 40.0f, 36.0f) == boots); // crouched: still standing
		}

		// each setting at 0 stops its part
		StainRules off = rules;
		off.body = false;
		CHECK(!HitStains(off) && !SplashStains(off) && !HandStains(off));          // cl_h9_gore_bodyblood 0: none at all
		off = rules;
		off.splash = false;
		CHECK(HitStains(off) && !SplashStains(off) && HandStains(off));            // cl_h9_gore_splash 0: none on bystanders
		off = rules;
		off.hands = false;
		CHECK(HitStains(off) && SplashStains(off) && !HandStains(off));            // cl_h9_gore_hands 0: none on your hands
		CHECK(CoverShare(0) == 0.05f && CoverShare(35) == 0.35f);                   // cl_h9_gore_stains_cover 0: the least, a twentieth
	}
}
} // namespace bloodchecks
