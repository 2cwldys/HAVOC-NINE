// Golden cases for bot_air.h (CHANGE 43), against the game library's own tables and sums (reTS/dlls/h9_vehicle_calc.h). No game, no HL SDK.
//   cl /nologo /std:c++17 /EHsc /W4 /I<rcbot dlls folder> /I<repo>\reTS\dlls test_bot_air.cpp
#include <cmath>
#include <cstdio>
#include <cstring>

#include "h9_vehicle_calc.h"
#include "bot_air.h"

static int g_fail = 0;
static int g_checks = 0;

#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fail++; if (g_fail < 30) std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static h9veh::V3 V(const air::Vec& v) { return h9veh::Make(v.x, v.y, v.z); }
static air::Vec A(const h9veh::V3& v) { return { v.x, v.y, v.z }; }
static bool Same(const air::Vec& a, const h9veh::V3& b, const float by = 0.02f) { return air::len(a - A(b)) <= by; }

static unsigned g_seed = 12345;
static float Rnd(const float lo, const float hi)
{
	g_seed = g_seed * 1664525u + 1013904223u;
	return lo + (hi - lo) * static_cast<float>(g_seed >> 8) / 16777215.0f;
}

// What the game does with a gunner's look in one think, over and over until the gun stands still: the aim it ends with. `floorZ` is all there is
// besides a ball of 16 round `ball`.
struct Scene
{
	air::Vec ball;
	float radius = 16.0f, floorZ = -1.0e9f;

	air::Vec operator()(const air::Vec& from, const air::Vec& to) const
	{
		const air::Vec d = to - from;
		float share = 1.0f;

		if (d.z < 0.0f && from.z + d.z < floorZ)
			share = (floorZ - from.z) / d.z;

		const air::Vec o = from - ball;
		const float a = air::dot(d, d), b = air::dot(o, d), c = air::dot(o, o) - radius * radius, q = b * b - a * c;

		if (q > 0.0f && (-b - std::sqrt(q)) / a > 0.0f)
			share = std::fmin(share, (-b - std::sqrt(q)) / a);
		return from + d * share;
	}
};

static h9veh::Turret GameAim(const h9veh::Type& t, const h9veh::Swivel& w, const air::Hull& h, const air::Vec& look, const Scene& scene, h9veh::Turret aim)
{
	using namespace h9veh;
	const Mat rot = Rotation(h.pitch, h.yaw, h.roll);
	const V3 at0 = V(h.at);

	for (int i = 0; i < 40; i++)
	{
		const V3 pivot = Add(at0, Apply(rot, SwivelAt(t, w, w.pivot, aim, 0)));
		const Turret sight = SightOf(t, w, aim, ApplyInverse(rot, V(look)), 0);
		const V3 eye = Add(at0, Apply(rot, SwivelEye(t, w, 0, sight)));
		const V3 at = AimPoint(eye, V(look), pivot, false, SWIVEL_NEAR, 8192, [&](V3 a, V3 b) { return V(scene(A(a), A(b))); });

		SwivelStep(w, aim, SwivelWant(w, t.seats[w.seat], ApplyInverse(rot, Sub(at, pivot)), 0), 0.02f);
	}

	return aim;
}

int main()
{
	using namespace h9veh;

	// ---- the table is the game's ----
	static_assert(static_cast<int>(air::TYPE_HELI) == static_cast<int>(h9veh::TYPE_HELI) && static_cast<int>(air::TYPE_GUNSHIP) == static_cast<int>(h9veh::TYPE_GUNSHIP) && static_cast<int>(air::TYPE_VTOL) == static_cast<int>(h9veh::TYPE_VTOL));

	int nGuns = 0;

	for (const int type : { static_cast<int>(h9veh::TYPE_HELI), static_cast<int>(h9veh::TYPE_GUNSHIP), static_cast<int>(h9veh::TYPE_VTOL) })
	{
		const Type& t = TypeOf(type);

		for (int seat = 0; seat < MAX_VEH_SEATS; seat++)
		{
			const air::Gun* g = air::gunOf(type, seat + 1);
			const bool armed = seat < t.nSeats && t.seats[seat].weapon >= 0;

			CHECK((g != nullptr) == armed);

			if (!g || !armed)
				continue;

			const Seat& s = t.seats[seat];
			const Weapon& wpn = t.weapons[s.weapon];
			const Swivel* w = SwivelOf(type, seat);

			nGuns++;
			CHECK(g->weapon == s.weapon && g->load == wpn.ammo && Same(g->eye, s.eye) && Same(g->muzzle, wpn.muzzle));
			CHECK((g->kind == air::GUN_PODS || g->kind == air::GUN_NOSE) == (wpn.kind == WPN_CANNON) && (g->kind == air::GUN_PODS) == (wpn.salvo > 1));

			if (g->kind == air::GUN_NOSE)
				CHECK(air::NOSE_SPEED == wpn.speed && std::fabs(air::NOSE_FALL - wpn.gravity * 800.0f) < 0.01f && air::NOSE_CLEAR > wpn.radius && air::NOSE_NEAREST > 2 * wpn.radius);

			if (w)
			{
				CHECK(g->face == w->face && Same(g->pivot, w->pivot) && Same(g->pivot, Make(w->ring.x, w->ring.y, w->pivot.z)) && g->yawMost == w->yawMost);
				CHECK(g->low == std::fmax(s.pitchMin, w->pitchLo) && g->high == std::fmin(s.pitchMax, w->pitchHi));
				CHECK(g->yawEnd == w->yawHi && -g->yawEnd == w->yawLo && g->pitchLo == w->pitchLo && g->pitchHi == w->pitchHi);
				CHECK(w->yawAt >= 0 ? g->yawByte == w->yawAt && w->pitchAt == w->yawAt + 1 : g->yawByte == -1);
				CHECK(g->eyeTurns == (w->yawAt >= 0));

				for (int y = 0; y < 256; y += 5)
				{
					const Turret r = SwivelRead(*w, y, 255 - y);
					const air::Aim n = air::aimNow(*g, y, 255 - y);
					CHECK(std::fabs(r.yaw - n.yaw) < 0.01f && std::fabs(r.pitch - n.pitch) < 0.01f);
				}
			}
			else
			{
				CHECK(g->yawByte == -2 && g->yawMost == s.yawMax && g->low == s.pitchMin && g->high == s.pitchMax && g->face == 0.0f);
				CHECK(air::ROCKET_SPEED == wpn.speed && std::fabs(air::ROCKET_FALL - wpn.gravity * 800.0f) < 0.01f);
				CHECK(air::PODS_CLEAR > wpn.radius && air::PODS_NEAREST > 2 * wpn.radius);
			}
		}
	}

	CHECK(nGuns == 8);
	CHECK(air::gunOf(air::TYPE_VTOL, 3) == nullptr);
	for (int type = 1; type < TYPE_COUNT; type++)
		CHECK(!HasRow(type) || air::flies(type) == (TypeOf(type).drive == DRIVE_AIR));
	CHECK(air::gunOf(1, 2) == nullptr && air::gunOf(air::TYPE_HELI, 2) == nullptr && air::gunOf(air::TYPE_HELI, 1) == nullptr && air::gunOf(air::TYPE_HELI, 5) == nullptr);

	for (int type = 1; type < TYPE_COUNT; type++)
	{
		if (HasRow(type))
			CHECK((air::vehicleClass(type) == air::T_LIGHT) == (TypeOf(type).bulletScale >= 0.5f));
	}

	// ---- the sums are the game's, however the machine hangs ----
	for (int n = 0; n < 4000; n++)
	{
		const air::Hull h = { { Rnd(-3000, 3000), Rnd(-3000, 3000), Rnd(200, 1500) }, Rnd(-35, 35), Rnd(-180, 180), Rnd(-40, 40) };
		const Mat rot = Rotation(h.pitch, h.yaw, h.roll);
		const air::Vec v = { Rnd(-200, 200), Rnd(-200, 200), Rnd(-200, 200) };

		CHECK(Same(air::dirWorld(h, v), Apply(rot, V(v)), 0.05f));
		CHECK(Same(air::dirHull(h, v), ApplyInverse(rot, V(v)), 0.05f));
	}

	// ---- a target in the arc is hit by the gun as the game lays it; one outside is never called in the arc ----
	int nIn = 0, nOut = 0, nLaid = 0;
	float worst = 0.0f;

	for (int n = 0; n < 6000; n++)
	{
		const int type = n % 8 == 6 ? h9veh::TYPE_VTOL : n & 1 ? h9veh::TYPE_HELI : h9veh::TYPE_GUNSHIP, seat = type == h9veh::TYPE_VTOL || (n % 3 == 0 && !(n & 1)) ? 1 : 2 + (n / 2) % 2;
		const Type& t = TypeOf(type);
		const Swivel& w = *SwivelOf(type, seat);
		const air::Gun& g = *air::gunOf(type, seat + 1);
		const air::Hull h = { { 0, 0, Rnd(300, 1200) }, Rnd(-30, 30), Rnd(-180, 180), Rnd(-35, 35) };
		const float a = Rnd(0, 360) * RAD, r = Rnd(250, 2400);
		const air::Vec at = { std::cos(a) * r, std::sin(a) * r, Rnd(30, 900) };
		const air::Aim want = air::aimAt(g, h, at);
		const Mat rot = Rotation(h.pitch, h.yaw, h.roll);
		const V3 dir = ApplyInverse(rot, Sub(V(at), Add(V(h.at), Apply(rot, w.pivot))));
		float yaw, pitch;

		DirAngles(dir, yaw, pitch);

		const Turret held = SwivelWant(w, t.seats[seat], dir, 0);
		const bool in = air::inArc(g, want, 0.0f);

		CHECK(in == (std::fabs(AngleDiff(held.yaw + w.face, yaw)) < 0.01f && std::fabs(held.pitch - pitch) < 0.01f));

		if (!in)
		{
			nOut++;
			continue;
		}

		nIn++;

		// the target as the bot leads it: sometimes there (a ball it looks at), sometimes a place in the open air before it
		Scene scene;

		scene.floorZ = 0.0f;
		scene.ball = n % 4 < 2 ? at : at + air::Vec{ 0, 0, 5000 };

		air::Aim now;
		Turret aim;
		air::Vec look;

		for (int k = 0; k < 6; k++)   // the bot looks, the gun follows, his eye with it
		{
			const air::Vec eye = air::toWorld(h, g.eyeTurns ? air::onGun(g, g.eye, now) : g.eye);

			look = air::lookFor(eye, air::toWorld(h, g.pivot), at, scene);
			aim = GameAim(t, w, h, look, scene, aim);
			now = { aim.yaw, aim.pitch };
		}

		// how far the gun's line passes from the target
		const air::Vec muzzle = air::toWorld(h, air::onGun(g, g.muzzle, now));
		const air::Vec way = air::dirWorld(h, air::gunWay(g, now)), off = at - muzzle;
		const float miss = air::len(off - way * air::dot(off, way));

		CHECK(Same(muzzle, Add(V(h.at), Apply(rot, SwivelAt(t, w, t.weapons[t.seats[seat].weapon].muzzle, aim, 0))), 0.05f));
		CHECK(Same(way, Apply(rot, SwivelDir(w, aim, 0)), 0.001f));

		if (air::laid(now, want, air::len(at - air::toWorld(h, g.pivot)), 16.0f))
		{
			nLaid++;
			worst = std::fmax(worst, miss);
			CHECK(miss < 16.0f + air::len(off) * 0.02f + 8.0f);
		}
	}

	std::printf("in the arc %d, outside %d; the gun came to bear on %d, worst miss %.0f units\n", nIn, nOut, nLaid, worst);
	CHECK(nIn > 800 && nOut > 2000 && nLaid > nIn * 95 / 100);

	// ---- a door gun's line never comes back over its own cabin ----
	for (const int type : { static_cast<int>(h9veh::TYPE_HELI), static_cast<int>(h9veh::TYPE_GUNSHIP) })
	{
		for (int seat = 3; seat <= 4; seat++)
		{
			const air::Gun& g = *air::gunOf(type, seat);

			for (float y = -g.yawMost; y <= g.yawMost; y += 4)
			{
				for (float p = g.low; p <= g.high; p += 5)
				{
					const air::Vec m = air::onGun(g, g.muzzle, { y, p }), d = air::gunWay(g, { y, p });
					const float side = g.face > 0 ? 1.0f : -1.0f;
					CHECK(m.y * side > 40.0f && d.y * side > 0.0f);
				}
			}
		}
	}

	// ---- the lead ----
	{
		// a round: both have moved by the time it leaves
		const air::Vec shot = air::leadShot({ 1000, 0, 0 }, { 0, 200, 0 }, { 0, 1000, 0 }, 0.02f);
		CHECK(std::fabs(shot.y + 16.0f) < 0.01f && shot.x == 1000.0f);

		// a salvo from a machine that flies, at something that drives: flown out by the game's own rule it meets it
		for (int n = 0; n < 500; n++)
		{
			const air::Vec from = { 0, 0, 700 }, own = { Rnd(-300, 1000), Rnd(-300, 300), Rnd(-100, 100) }, moves = { Rnd(-350, 350), Rnd(-350, 350), 0 };
			const air::Vec at = { Rnd(900, 3000), Rnd(-400, 400), 50 };
			float flight = 0.0f;
			const air::Vec aim = air::leadRocket(from, at, moves, own, 0.02f, flight), way = air::unit(aim - from);
			air::Vec p = from + own * 0.02f, v = way * air::ROCKET_SPEED + own;
			float best = 1.0e9f;

			for (float s = 0.0f; s < 3.0f; s += 0.002f)
			{
				best = std::fmin(best, air::len(p - (at + moves * (0.02f + s))));
				v.z -= air::ROCKET_FALL * 0.002f;
				p = p + v * 0.002f;
			}

			CHECK(best < 12.0f && flight > 0.2f && flight < 2.5f);
		}
	}

	// ---- the VTOL's nose cannon: its shells too meet what drives, and what flies ----
	for (int n = 0; n < 500; n++)
	{
		const air::Vec from = { 0, 0, 700 }, own = { Rnd(-300, 1400), Rnd(-300, 300), Rnd(-100, 100) }, moves = { Rnd(-900, 900), Rnd(-900, 900), Rnd(-100, 100) };
		const air::Vec at = { Rnd(500, 3300), Rnd(-900, 900), Rnd(50, 1200) };
		float flight = 0.0f;
		const air::Vec aim = air::leadNose(from, at, moves, own, 0.02f, flight);
		air::Vec p = from + own * 0.02f, v = A(AlongSight(V(air::unit(aim - from)), V(own), air::NOSE_SPEED)) * air::NOSE_SPEED + own;
		float best = 1.0e9f;

		for (float s = 0.0f; s < 2.0f; s += 0.001f)
		{
			best = std::fmin(best, air::len(p - (at + moves * (0.02f + s))));
			v.z -= air::NOSE_FALL * 0.001f;
			p = p + v * 0.001f;
		}

		CHECK(best < 12.0f && flight > 0.05f && flight < 1.5f);
	}

	// ---- how fast it moves, from where it was ----
	{
		air::Track t;

		for (int i = 0; i <= 100; i++)   // frames of 0.01, the machine moves every other one
			air::track(t, 7, { static_cast<float>(i / 2) * 20.0f, 0, 0 }, 10.0f + i * 0.01f);
		CHECK(std::fabs(t.moves.x - 1000.0f) < 120.0f);
		air::track(t, 8, { 5, 5, 5 }, 11.1f);
		CHECK(t.moves.x == 0.0f);                        // another one: from nothing
		air::track(t, 8, { 5005, 5, 5 }, 11.3f);
		CHECK(t.moves.x == 0.0f);                        // put elsewhere
		air::track(t, 8, { 5005, 5, 5 }, 2.0f);
		CHECK(t.since == 2.0f);                          // a new map's clock
	}

	// ---- what is worth a round ----
	CHECK(air::worth(air::GUN_DOOR, air::T_MAN, 10, 300, 1) && air::worth(air::GUN_DOOR, air::T_LIGHT, 10, 300, 1));
	CHECK(!air::worth(air::GUN_DOOR, air::T_ARMOUR, 300, 300, 1) && !air::worth(air::GUN_DOOR, air::T_BUILDING, 300, 300, 1));
	CHECK(air::worth(air::GUN_CHIN, air::T_ARMOUR, 200, 300, 1) && !air::worth(air::GUN_CHIN, air::T_ARMOUR, 150, 300, 1));
	CHECK(air::worth(air::GUN_PODS, air::T_ARMOUR, 8, 24, 1) && air::worth(air::GUN_PODS, air::T_BUILDING, 8, 24, 1));
	CHECK(!air::worth(air::GUN_PODS, air::T_MAN, 24, 24, 2) && air::worth(air::GUN_PODS, air::T_MAN, 24, 24, 3));
	CHECK(!air::worth(air::GUN_DOOR, air::T_MAN, 0, 300, 1) && !air::worth(air::GUN_PODS, air::T_ARMOUR, 0, 24, 1));
	CHECK(air::score(air::GUN_DOOR, air::T_MAN, 1000) < air::score(air::GUN_DOOR, air::T_LIGHT, 1000));
	CHECK(air::score(air::GUN_PODS, air::T_ARMOUR, 1000) < air::score(air::GUN_PODS, air::T_BUILDING, 1000));
	CHECK(air::worth(air::GUN_NOSE, air::T_MAN, 1, 150, 1) && air::worth(air::GUN_NOSE, air::T_ARMOUR, 1, 150, 1) && air::worth(air::GUN_NOSE, air::T_BUILDING, 1, 150, 1) && !air::worth(air::GUN_NOSE, air::T_MAN, 0, 150, 1));
	CHECK(!air::mayFire(5.0f, 0.0f) && !air::mayFire(5.0f, 4.9f) && air::mayFire(5.0f, 4.6f));

	std::printf("%d checks, %d failed\n", g_checks, g_fail);
	return g_fail != 0;
}
