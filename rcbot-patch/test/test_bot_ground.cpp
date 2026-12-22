// Golden cases for bot_ground.h (CHANGE 46), against the game library's own tables and sums (reTS/dlls/h9_vehicle_calc.h). No game, no HL SDK.
//   cl /nologo /std:c++17 /EHsc /W4 /I<rcbot dlls folder> /I<repo>\reTS\dlls test_bot_ground.cpp
#include <cmath>
#include <cstdio>

#include "h9_vehicle_calc.h"
#include "bot_ground.h"

static int g_fail = 0;
static int g_checks = 0;

#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fail++; if (g_fail < 30) std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

using air::Vec;
static h9veh::V3 V(const Vec& v) { return h9veh::Make(v.x, v.y, v.z); }
static Vec A(const h9veh::V3& v) { return { v.x, v.y, v.z }; }
static bool Same(const Vec& a, const h9veh::V3& b, const float by = 0.05f) { return air::len(a - A(b)) <= by; }

static unsigned g_seed = 777;
static float Rnd(const float lo, const float hi)
{
	g_seed = g_seed * 1664525u + 1013904223u;
	return lo + (hi - lo) * static_cast<float>(g_seed >> 8) / 16777215.0f;
}

static unsigned char Byte(const float v, const float lo, const float hi)
{
	const float s = (v - lo) / (hi - lo);
	return static_cast<unsigned char>((s < 0 ? 0 : (s > 1 ? 1 : s)) * 255.0f);
}

int main()
{
	using namespace h9veh;
	int guns = 0;

	// ---- the table is the game's: every armed seat of a ground vehicle that lays what it sees ----
	for (int type = 1; type < TYPE_COUNT; type++)
	{
		if (!HasRow(type) || TypeOf(type).indirect || type == TYPE_HELI || type == TYPE_GUNSHIP)
			continue;
		const Type& t = TypeOf(type);
		int turretSeat = -1;
		for (int s = 0; s < t.nSeats; s++)
		{
			if (t.seats[s].turret)
				turretSeat = s;
			CHECK((ground::gunOf(type, true) != nullptr && s == 2) == (t.seats[s].weapon >= 0));
		}
		const ground::Gun* g = ground::gunOf(type, false);
		CHECK((g != nullptr) == (turretSeat >= 0 && t.nWeapons > 0));
		if (g && turretSeat >= 0)
		{
			guns++;
			CHECK(Same(g->turret, t.turretPivot) && Same(g->ring, t.turretPivot) && Same(g->pin, t.gunPivot) && Same(g->muzzle, t.weapons[0].muzzle));
			CHECK(Same(g->eye, t.seats[turretSeat].eye) && g->eyeTips == (t.seats[turretSeat].eyeOn == ON_GUN) && t.weapons[0].on == ON_GUN);
			CHECK(g->low == t.gunMin && g->high == t.gunMax && g->cabArc == t.cabArc && g->yawByte == 0);
			if (t.cabArc > 0)
				CHECK(g->cabFrom == t.cabFrom && g->cabMin == t.cabMin);
			CHECK(g->cannon == (t.weapons[0].kind == WPN_CANNON));
			if (g->cannon)
			{
				CHECK(t.weapons[0].speed == ground::SHELL_SPEED && std::fabs(t.weapons[0].gravity * 800.0f - ground::SHELL_FALL) < 0.01f && t.weapons[0].radius == ground::SHELL_BLAST);
				CHECK(t.weapons[0].interval > ground::COAX_TURN && t.weapons[0].interval < ground::SHELL_TURN);
			}
		}
		if (const ground::Gun* c = ground::gunOf(type, true))
		{
			const Swivel* w = SwivelOf(type, 2);
			guns++;
			CHECK(w && w->on == ON_TURRET && Same(c->ring, w->ring) && Same(c->pin, w->pivot) && w->face == 0 && w->yawMost == 180 && c->yawByte == w->yawAt && w->pitchAt == w->yawAt + 1);
			CHECK(Same(c->muzzle, t.weapons[t.seats[2].weapon].muzzle) && Same(c->eye, t.seats[2].eye) && c->low == w->pitchLo && c->high == w->pitchHi && c->low == t.seats[2].pitchMin && c->high == t.seats[2].pitchMax);
		}
	}
	CHECK(guns == 5);

	// ---- the points and the ways are the game's, for every aim ----
	for (int n = 0; n < 3000; n++)
	{
		const int type = 1 + n % 4;
		const Type& t = TypeOf(type);
		const Turret tu = { Rnd(-180, 180), Rnd(t.gunMin, t.gunMax) };
		const air::Aim a = { tu.yaw, tu.pitch };
		const ground::Gun& g = *ground::gunOf(type, false);
		CHECK(Same(ground::onGun(g, g.muzzle, a, tu.yaw), Mounted(t, ON_GUN, t.weapons[0].muzzle, tu.yaw, tu.pitch)));
		CHECK(Same(ground::eyeOf(g, a, tu.yaw), SeatEye(t, 1, tu.yaw, tu.pitch)));
		CHECK(Same(ground::pivotOf(g, a, tu.yaw), TurnYaw(t.gunPivot, t.turretPivot, tu.yaw)));
		CHECK(Same(ground::gunWay(g, a, tu.yaw), GunDir(tu.yaw, tu.pitch), 0.001f));
		CHECK(ground::reaches(g, a, -1.0f) == !GunPast(t, tu.yaw, tu.yaw, tu.pitch));
		if (type == TYPE_TANK)
		{
			const ground::Gun& c = *ground::gunOf(1, true);
			const Swivel& w = *SwivelOf(TYPE_TANK, 2);
			const Turret sw = { Rnd(-180, 180), Rnd(-25, 60) };
			const air::Aim b = { sw.yaw, sw.pitch };
			CHECK(Same(ground::onGun(c, c.muzzle, b, tu.yaw), SwivelAt(t, w, t.weapons[2].muzzle, sw, tu.yaw)));
			CHECK(Same(ground::eyeOf(c, b, tu.yaw), SwivelEye(t, w, tu.yaw, sw)) && Same(ground::pivotOf(c, b, tu.yaw), SwivelAt(t, w, w.pivot, sw, tu.yaw)));
			CHECK(Same(ground::gunWay(c, b, tu.yaw), SwivelDir(w, sw, tu.yaw), 0.001f));
			const Turret r = SwivelRead(w, n % 256, 255 - n % 256);
			const air::Aim q = ground::aimNow(c, n % 256, 255 - n % 256);
			CHECK(std::fabs(r.yaw - q.yaw) < 0.01f && std::fabs(r.pitch - q.pitch) < 0.01f);
		}
	}

	// ---- drive and fire: a target that moves, seen from a vehicle that moves; the bot looks, the game lays the gun, the bot fires ----
	// `lead` false is what the bot did before: it looks at the middle of the target, and fires after 0.8 s whatever the gun does.
	float missed[2][2] = {};
	int shots[2][2] = {}, silent = 0, runs = 0;
	for (int n = 0; n < 1200; n++)
	{
		const int type = 1 + n % 4;
		const bool commander = type == TYPE_TANK && n % 8 >= 4, shell = type == TYPE_TANK && !commander;
		const Type& t = TypeOf(type);
		const ground::Gun& g = *ground::gunOf(type, commander);
		const Swivel* w = commander ? SwivelOf(TYPE_TANK, 2) : nullptr;
		const float a0 = Rnd(0, 360) * RAD, r0 = Rnd(700, shell ? 4500.0f : 2800.0f), heading = Rnd(-180, 180), drives = Rnd(0, 350);
		const float walks = shell ? Rnd(100, 600) : Rnd(80, 320), way0 = Rnd(0, 360) * RAD;
		const Vec at0 = { std::cos(a0) * r0, std::sin(a0) * r0, Rnd(20, 160) }, moves = { std::cos(way0) * walks, std::sin(way0) * walks, 0 };
		const Vec own = { std::cos(heading * RAD) * drives, std::sin(heading * RAD) * drives, 0 };
		for (int lead = 0; lead < 2; lead++)
		{
			Turret tu, sw;
			bool fired = false;
			float laid = 0;
			for (int i = 0; i < 400 && !fired; i++)
			{
				const float dt = 0.02f, now = i * dt;
				const air::Hull h = { own * now, 0, heading, 0 };
				const Vec at = at0 + moves * now;
				const Mat rot = Rotation(h.pitch, h.yaw, h.roll);
				// the bot, from what the vehicle publishes
				const unsigned char yb = Byte(tu.yaw, -180, 180), pb = Byte(tu.pitch, t.gunMin, t.gunMax);
				const float turret = -180.0f + yb * 360.0f / 255.0f;
				const air::Aim nowAim = commander ? ground::aimNow(g, Byte(sw.yaw, -180, 180), Byte(sw.pitch, -25, 60)) : ground::aimNow(g, yb, pb);
				const Vec eye = air::toWorld(h, ground::eyeOf(g, nowAim, turret)), pivot = air::toWorld(h, ground::pivotOf(g, nowAim, turret));
				const Vec muzzleB = air::toWorld(h, ground::onGun(g, g.muzzle, nowAim, turret));
				float flight = 0;
				const Vec aim = !lead ? at : (shell ? ground::leadShell(muzzleB, at, moves, own, dt, flight) : air::leadShot(at, moves, own, dt));
				const auto open = [&](const Vec& from, const Vec& to) { const Vec d = to - from; const float f = d.z < 0 && from.z + d.z < 0 ? from.z / -d.z : 1.0f; return from + d * f; };
				const Vec look = lead ? air::lookFor(eye, pivot, aim, open, commander ? air::NEAREST : 0.0f) : air::unit(at - eye);
				const air::Aim want = ground::aimAt(g, h, aim, nowAim, turret);
				const float half = shell ? 75.0f : 16.0f;
				const bool points = ground::reaches(g, want, -1.0f) && air::laid(nowAim, want, air::len(aim - pivot), shell ? half * 0.6f : half);
				laid = !points ? 0.0f : (laid <= 0 ? now + 0.0001f : laid);
				const bool fire = now >= 0.8f && (!lead || (points && (!shell || now - laid >= ground::SHELL_STEADY)));
				// the game: CH9Vehicle::Aim and AimSeats one frame on
				const air::Hull h1 = { own * (now + dt), 0, heading, 0 };
				if (commander)
				{
					const V3 piv = Add(V(h1.at), Apply(rot, SwivelAt(t, *w, w->pivot, sw, tu.yaw)));
					const Turret sight = SightOf(t, *w, sw, ApplyInverse(rot, V(look)), tu.yaw);
					const V3 e = Add(V(h1.at), Apply(rot, SwivelEye(t, *w, tu.yaw, sight)));
					const V3 p = AimPoint(e, V(look), piv, false, SWIVEL_NEAR, 8192, [&](V3 a, V3 b) { return V(open(A(a), A(b))); });
					SwivelStep(*w, sw, SwivelWant(*w, t.seats[2], ApplyInverse(rot, Sub(p, piv)), tu.yaw), dt);
				}
				else
				{
					const V3 piv = Add(V(h1.at), Apply(rot, TurnYaw(t.gunPivot, t.turretPivot, tu.yaw)));
					const Turret sight = SightOf(t, 1, tu, ApplyInverse(rot, V(look)));
					const V3 e = Add(V(h1.at), Apply(rot, SeatEye(t, 1, sight.yaw, sight.pitch)));
					const V3 p = AimPoint(e, V(look), piv, false, 0, 8192, [&](V3 a, V3 b) { return V(open(A(a), A(b))); });
					float wy, wp;
					DirAngles(ApplyInverse(rot, Sub(p, piv)), wy, wp);
					TurretStepOf(t, tu, wy, wp, dt);
				}
				if (!fire)
					continue;
				fired = true;
				const Vec muzzle = A(Add(V(h1.at), Apply(rot, commander ? SwivelAt(t, *w, t.weapons[2].muzzle, sw, tu.yaw) : Mounted(t, ON_GUN, t.weapons[0].muzzle, tu.yaw, tu.pitch))));
				const Vec dir = A(Apply(rot, commander ? SwivelDir(*w, sw, tu.yaw) : GunDir(tu.yaw, tu.pitch)));
				const Vec there = at0 + moves * (now + dt);
				float best = 1.0e9f;
				if (shell)
				{
					Vec p = muzzle, v = dir * t.weapons[0].speed + own;
					for (float s = 0; s < 2.0f; s += 0.001f)
					{
						best = std::fmin(best, air::len(p - (there + moves * s)));
						v.z -= 800.0f * t.weapons[0].gravity * 0.001f;
						p = p + v * 0.001f;
					}
				}
				else
				{
					const Vec off = there - muzzle;
					best = air::len(off - dir * air::dot(off, dir));
				}
				missed[lead][shell] += best;
				shots[lead][shell]++;
				if (lead)
					CHECK(best < half + air::len(there - muzzle) * 0.02f + 12.0f);
			}
			if (lead)
			{
				runs++;
				silent += !fired;
			}
		}
	}
	std::printf("a moving target from a moving vehicle, mean miss: shells %.0f units (before %.0f), bullets %.0f (before %.0f); %d of %d never came to bear in 8 s\n",
		missed[1][1] / shots[1][1], missed[0][1] / shots[0][1], missed[1][0] / shots[1][0], missed[0][0] / shots[0][0], silent, runs);
	CHECK(missed[1][1] / shots[1][1] < missed[0][1] / shots[0][1] * 0.5f && missed[1][0] / shots[1][0] < missed[0][0] / shots[0][0] && silent * 20 < runs);

	// ---- the shell's arc passes where its own people are looked for ----
	{
		const Vec from = { 0, 0, 80 }, to = { 4000, 500, 60 };
		float flight;
		const Vec aim = ground::leadShell(from, to, {}, {}, 0, flight), top = ground::arcTop(from, to, flight), v = air::unit(aim - from) * ground::SHELL_SPEED;
		const float s = flight / 2;
		CHECK(air::len(from + v * s + Vec{ 0, 0, -0.5f * ground::SHELL_FALL * s * s } - top) < 10.0f);
	}

	// ---- cannon and coaxial gun take turns at men; the cannon alone at the rest ----
	{
		const ground::Gun &tank = *ground::gunOf(1, false), &apc = *ground::gunOf(2, false);
		CHECK(!ground::shellNext(apc, true, 5, 0) && !ground::shellNext(apc, false, 5, 0) && ground::shellNext(tank, false, 5, 4.9f));
		float last = 0, ready = 0;
		int shells = 0, coax = 0;
		for (int i = 1; i <= 3000; i++)
		{
			const float now = i * 0.02f;
			if (ground::shellNext(tank, true, now, last))
			{
				if (ground::shellShot(now, last))
					last = now;
				if (now >= ready)
					shells++, ready = now + 3.0f;
			}
			else
				coax++;
		}
		CHECK(shells >= 17 && coax > 1800);   // a minute: a shell every 3.2 s or so, the coaxial gun two thirds of the time
		std::printf("a minute at men: %d shells, the coaxial gun %d%% of the time\n", shells, coax / 30);
	}

	std::printf("%d checks, %d failed\n", g_checks, g_fail);
	return g_fail != 0;
}
