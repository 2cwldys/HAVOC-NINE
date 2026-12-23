// Golden cases for bot_ground.h (CHANGE 46, 47), against the game library's own tables and sums (reTS/dlls/h9_vehicle_calc.h). No game, no HL SDK.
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

	// ---- every design's guns are the game's, on every type a bot lays: what attack and attack2 fire, from where, how it flies, whose ammunition ----
	int designs = 0;
	for (int type = 1; type <= 4; type++)
		for (int n = 0; n < 10 * 10 * 10; n++)
		{
			const int raw[3] = { n % 10, n / 10 % 10, n / 100 };
			int m[3];
			bool arty = false;
			for (int i = 0; i < 3; i++)
			{
				m[i] = raw[i] == 9 ? MOUNT_OWN : raw[i];
				arty = arty || m[i] == h9veh::WP_ARTY;
			}
			Type t;
			if (arty || !MountWeapons(t, type, m))
				continue;   // the howitzer goes on the artillery alone
			designs++;
			const int packed = MountsPacked(m);
			CHECK(packed != 0);
			for (int seat = 1; seat < (type == TYPE_TANK ? 3 : 2); seat++)
			{
				const ground::Gun& g = *ground::gunOf(type, seat == 2);
				const ground::Fit f = ground::fitOf(g, packed, 5.5f);
				int w[2];
				SeatWeapons(t, 1u << seat, seat, w);
				CHECK(f.n == (w[0] >= 0) + (w[1] >= 0));
				for (int i = 0; i < f.n; i++)
				{
					const Weapon& x = t.weapons[w[i]];
					const ground::Shot& s = f.gun[i];
					CHECK(s.index == w[i] && Same(s.muzzle, x.muzzle) && s.shell() == (x.kind == WPN_CANNON) && s.guided == x.guided);
					if (s.shell())
						CHECK(std::fabs(s.fall - x.gravity * 800) < 0.1f && s.blast == x.radius && s.every == (HeavyCannon(x) ? 5.5f : x.interval) &&
							std::fabs(s.speed / x.speed - (x.salvo > 1 ? 1 + 0.09f * (x.salvo - 1) / 2 : 1)) < 0.001f);
				}
			}
		}
	for (int type = 1; type <= 4; type++)   // no design: the type's own
		for (int seat = 1; seat < (type == TYPE_TANK ? 3 : 2); seat++)
		{
			const Type& t = TypeOf(type);
			const ground::Fit f = ground::fitOf(*ground::gunOf(type, seat == 2), 0, 5.5f);
			int w[2];
			SeatWeapons(t, 1u << seat, seat, w);
			CHECK(f.n == (w[0] >= 0) + (w[1] >= 0));
			for (int i = 0; i < f.n; i++)
				CHECK(f.gun[i].index == w[i] && Same(f.gun[i].muzzle, t.weapons[w[i]].muzzle) && f.gun[i].shell() == (t.weapons[w[i]].kind == WPN_CANNON));
		}
	std::printf("%d designs\n", designs);

	// ---- a designed gun at a target that moves, from a vehicle that moves: the gun laid where the bot wants it, the shell flown as the game flies it ----
	{
		const int wps[] = { h9veh::WP_GL, h9veh::WP_LCANNON, h9veh::WP_MISSILE, h9veh::WP_ROCKETS };
		const char* names[] = { "grenades", "light cannon", "missile", "rockets" };
		for (int k = 0; k < 4; k++)
		{
			const Weapon x = DesignWeapon(wps[k], ON_GUN, TypeOf(TYPE_APC).weapons[0].muzzle);
			float with = 0, before = 0;
			int shots = 0, far = 0;
			for (int n = 0; n < 400; n++)
			{
				const ground::Shot s = ground::shotOf(wps[k], 5.5f);
				const float a0 = Rnd(0, 360) * RAD, r0 = Rnd(500, k == 0 ? 3300.0f : (k == 3 ? 3000.0f : 4500.0f)), a1 = Rnd(0, 360) * RAD, walks = Rnd(0, 350), a2 = Rnd(0, 360) * RAD, drives = Rnd(0, 350);
				const Vec from = { 0, 0, 107 }, at0 = { std::cos(a0) * r0, std::sin(a0) * r0, Rnd(20, 200) };
				const Vec moves = { std::cos(a1) * walks, std::sin(a1) * walks, 0 }, own = { std::cos(a2) * drives, std::sin(a2) * drives, 0 };
				float flight = 0;
				const Vec aim = s.guided ? at0 : ground::leadShell(from, at0, moves, own, 0, flight, s.speed, s.fall);
				if (flight < 0)
				{
					far++;
					CHECK(k == 0 && r0 > 1900);   // only the grenade launcher, only far off
					continue;
				}
				for (int old = 0; old < 2; old++)
				{
					float f0;
					const Vec aim2 = old ? ground::leadShell(from, at0, moves, own, 0, f0) : aim;   // as if it had the tank's cannon: CHANGE 46
					Vec p = from, v = air::unit(aim2 - from) * (x.speed * (x.salvo > 1 ? 1.135f : 1.0f)) + own;
					float best = 1.0e9f;
					for (float now = 0; now < 7; now += 0.002f)
					{
						const Vec there = at0 + moves * now;
						best = std::fmin(best, air::len(p - there));
						v.z -= 800.0f * x.gravity * 0.002f;
						if (s.guided && !old && air::len(there - p) > 96)   // CH9VehShell::Fly, the gun kept on the target
						{
							const float speed = air::len(v), angle = std::acos(Clamp(air::dot(air::unit(v), air::unit(there - p)), -1, 1));
							if (angle > 0.001f && angle < 1.6f)
								v = air::unit(air::unit(v) + (air::unit(there - p) - air::unit(v)) * Clamp(1.6f * 0.002f / angle, 0, 1)) * speed;
						}
						p = p + v * 0.002f;
					}
					(old ? before : with) += best;
					if (!old)
						CHECK(best < x.radius * 0.5f);
				}
				shots++;
			}
			std::printf("%s: mean miss %.0f units, as the tank's cannon %.0f; %d of 400 too far\n", names[k], with / shots, before / shots, far);
			CHECK(shots > 200 && with <= before + 1);
		}
		float flight;
		ground::leadShell({ 0, 0, 100 }, { 3700, 0, 100 }, {}, {}, 0, flight, 1600, 720);
		CHECK(flight < 0);
		ground::leadShell({ 0, 0, 100 }, { 3500, 0, 100 }, {}, {}, 0, flight, 1600, 720);
		CHECK(flight > 0);
		// a grenade launcher on the tank's mount goes up 20 degrees: near targets, no far ones; on the APC's farther
		const air::Hull h = {};
		const ground::Shot gl = [] { ground::Shot s = ground::shotOf(ground::WP_GL, 5.5f); s.muzzle = { 225, 0, 81 }; return s; }();
		CHECK(ground::shotReaches(*ground::gunOf(1, false), gl, h, { 1800, 0, 50 }, {}, 0, 0.5f) && !ground::shotReaches(*ground::gunOf(1, false), gl, h, { 3000, 0, 50 }, {}, 0, 0.5f));
		CHECK(ground::shotReaches(*ground::gunOf(2, false), gl, h, { 3000, 0, 50 }, {}, 0, 0.5f));
	}

	// ---- which of two guns: all pairs, a minute each ----
	{
		const auto minute = [](const int a, const int b, const bool men, int out[2])
		{
			ground::Fit f;
			f.n = 2;
			f.gun[0] = ground::shotOf(a, 5.5f), f.gun[1] = ground::shotOf(b, 5.5f);
			const bool use[2] = { true, true };
			float last[2] = {}, fly[2] = {}, ready[2] = {};
			out[0] = out[1] = 0;
			for (int i = 1; i <= 3000; i++)
			{
				const float now = i * 0.02f;
				const int g = ground::next(f, use, men, now, last, fly);
				for (int k = 0; k < 2; k++)
					if (ground::leads(f.gun[k], now, last[k], fly[k]))
						CHECK(g == k);   // nobody leaves a missile in the air
				if (f.gun[g].shell() && ground::shellShot(now, last[g], f.gun[g].every))
					last[g] = now, fly[g] = 1.5f;
				if (now >= ready[g])
					out[g]++, ready[g] = now + f.gun[g].every;
			}
		};
		int o[2];
		minute(ground::WP_CANNON, ground::WP_MG, false, o);
		CHECK(o[0] >= 10 && o[1] == 0);
		minute(ground::WP_CANNON, ground::WP_MG, true, o);
		CHECK(o[0] >= 10 && o[1] > 350);
		std::printf("a minute at men, cannon and coaxial gun: %d shells, %d rounds\n", o[0], o[1]);
		minute(ground::WP_MG, ground::WP_MISSILE, false, o);
		CHECK(o[0] == 0 && o[1] >= 11);
		minute(ground::WP_GL, ground::WP_MISSILE, false, o);
		CHECK(o[0] >= 20 && o[1] >= 10);
		minute(ground::WP_LCANNON, ground::WP_GL, false, o);
		CHECK(o[0] >= 24 && o[1] >= 20);
		minute(ground::WP_GL, ground::WP_MG, true, o);
		CHECK(o[0] >= 45);
		minute(ground::WP_MG, ground::WP_HMG, true, o);
		CHECK(o[0] > 500);   // and the other button with it
		ground::Fit f;
		f.n = 2, f.gun[0] = ground::shotOf(ground::WP_CANNON, 5.5f), f.gun[1] = ground::shotOf(ground::WP_MG, 5.5f);
		const bool noShells[2] = { false, true }, none[2] = { false, false };
		const float zero[2] = {};
		CHECK(ground::next(f, noShells, false, 5, zero, zero) == 1 && ground::next(f, none, false, 5, zero, zero) == -1);
		CHECK(ground::forArmour(f, none) == false && ground::rangeOf(f, noShells) == 3500.0f);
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
		const Vec aim = ground::leadShell(from, to, {}, {}, 0, flight), top = ground::arcAt(from, to, flight, 0.5f), v = air::unit(aim - from) * ground::SHELL_SPEED;
		const float s = flight / 2;
		CHECK(air::len(from + v * s + Vec{ 0, 0, -0.5f * ground::SHELL_FALL * s * s } - top) < 10.0f);
	}

	std::printf("%d checks, %d failed\n", g_checks, g_fail);
	return g_fail != 0;
}
