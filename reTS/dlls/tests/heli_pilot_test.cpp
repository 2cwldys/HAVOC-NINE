/***
*  heli_pilot_test.cpp -- the AI pilot of a Strategy helicopter with no game (h9_heli_pilot.h over h9_heli_move.h, as the server runs
*  them). docs/STRATEGY.txt 8.11.8.
*
*  A made-up map of a floor, blocks (hills, towers, walls, buildings, a pad) and water. Checked: base to zone over a ridge and past a tower,
*  landed whole on ground that is flat, dry and free; a wall higher than the ceiling flown round; nowhere to land; home to the pad, which
*  another machine still stands on; the circle and its runs with the nose on the target; two that meet; hold; the fence; boxed in.
*
*    cmake --build <dir> --target heli_pilot_test --config Release, then run heli_pilot_test (heli_pilot_test log: where they are, twice a second)
*
*  It prints each check that fails and ends with "PASS" or "FAIL" and the count, which it also returns.
***/
#include "../h9_heli_pilot.h"

#include <stdio.h>
#include <string.h>
#include <vector>

namespace h9heli
{

static int g_checks = 0, g_failed = 0;
static bool g_log = false;

static void Expect(bool ok, const char* where, const char* what, float is = 0)
{
	g_checks++;
	if (!ok)
	{
		g_failed++;
		printf("  WRONG: %s: %s (%.1f)\n", where, what, is);
	}
}

struct Block
{
	V3 lo, hi;
};

struct Map : World, FlySense
{
	std::vector<Block> blocks, water;
	std::vector<Other> others;
	std::vector<V3> men;
	int lines = 0;

	static bool Slab(const V3& from, const V3& to, const V3& lo, const V3& hi, float& fraction, V3& normal, bool& inside)
	{
		const float a[3] = {from.x, from.y, from.z}, d[3] = {to.x - from.x, to.y - from.y, to.z - from.z};
		const float l[3] = {lo.x, lo.y, lo.z}, h[3] = {hi.x, hi.y, hi.z};
		float enter = -1, leave = 2, sign = 0;
		int axis = -1;
		inside = true;
		for (int i = 0; i < 3; i++)
			if (a[i] <= l[i] || a[i] >= h[i])
				inside = false;
		if (inside)
			return true;
		for (int i = 0; i < 3; i++)
		{
			if (fabsf(d[i]) < 1e-9f)
			{
				if (a[i] <= l[i] || a[i] >= h[i])
					return false;
				continue;
			}
			float t0 = (l[i] - a[i]) / d[i], t1 = (h[i] - a[i]) / d[i], s = -1;
			if (t0 > t1)
			{
				const float t = t0;
				t0 = t1, t1 = t, s = 1;
			}
			if (t0 > enter)
				enter = t0, axis = i, sign = s;
			if (t1 < leave)
				leave = t1;
		}
		if (enter > leave || enter < 0 || enter > 1 || axis < 0)
			return false;
		fraction = enter;
		normal = Make(axis == 0 ? sign : 0, axis == 1 ? sign : 0, axis == 2 ? sign : 0);
		return true;
	}
	void Sweep(const V3& from, const V3& to, float grow, Trace& tr)
	{
		tr = Trace();
		float best = 1;
		V3 normal = Make(0, 0, 0);
		if (from.z < grow)
			tr.startSolid = true;
		else if (to.z < grow && from.z - to.z > 1e-6f)
			best = (from.z - grow) / (from.z - to.z), normal = Make(0, 0, 1);
		for (const Block& b : blocks)
		{
			V3 n = Make(0, 0, 0);
			const V3 g = Make(grow, grow, grow);
			float f = 1;
			bool inside = false;
			if (!Slab(from, to, Sub(b.lo, g), Add(b.hi, g), f, n, inside))
				continue;
			if (inside)
				tr.startSolid = true;
			else if (f < best)
				best = f, normal = n;
		}
		const float length = Len(Sub(to, from));
		if (best < 1 && length > 0)
			best = Max(0, best - 0.03125f / length);
		tr.fraction = best;
		tr.normal = normal;
		tr.end = Add(from, Mul(Sub(to, from), best));
	}
	void Line(const V3& from, const V3& to, bool things, Trace& tr) override { lines++, Sweep(from, to, 0, tr); }
	void Box(const V3& from, const V3& to, Trace& tr) override { Sweep(from, to, 32, tr); }
	int Others(const V3& at, float reach, Other* out, int max) override
	{
		int n = 0;
		for (const Other& o : others)
			if (n < max && FlyDist(o.origin, at) < reach + o.halfLength && fabsf(o.origin.z - at.z) <= 512)
				out[n++] = o;
		return n;
	}
	World& Ways() override { return *this; }
	bool Wet(const V3& at) override
	{
		for (const Block& b : water)
			if (at.x > b.lo.x && at.x < b.hi.x && at.y > b.lo.y && at.y < b.hi.y && at.z < b.hi.z)
				return true;
		return false;
	}
	bool Men(const V3& at, float reach) override
	{
		for (const V3& m : men)
			if (FlyDist(m, at) < reach && fabsf(m.z - at.z) < 100)
				return true;
		return false;
	}
	// the highest of the map under a disc (for the checks, not his own look)
	float TopUnder(const V3& at, float r)
	{
		float top = 0;
		for (const Block& b : blocks)
			if (at.x > b.lo.x - r && at.x < b.hi.x + r && at.y > b.lo.y - r && at.y < b.hi.y + r)
				top = Max(top, b.hi.z);
		return top;
	}
	void Add4(float x0, float y0, float x1, float y1, float z) { blocks.push_back({Make(x0, y0, -10), Make(x1, y1, z)}); }
};

struct Flyer
{
	Map* map;
	const Spec& s;
	Body b;
	Env env;
	FlyPilot p;
	Events all;
	const char* name;
	float t = 0, dt = 0.02f, low = 1e9f, high = -1e9f, damage = 0, said = -1;
	bool fatal = false, rockets = false;
	Flyer(Map* m, const char* n, V3 at, float yaw, int type = h9veh::TYPE_HELI) : map(m), s(SpecOf(type)), name(n)
	{
		env.ceiling = 2700;
		Place(s, *map, b, at, yaw);
		p.ent = 101;
		p.state = h9veh::PILOT_HOLD;
	}
	Other AsOther()
	{
		Other o;
		o.origin = b.origin;
		o.yaw = b.yaw;
		o.halfLength = 160, o.halfWidth = 60, o.height = 150, o.mass = 4, o.ent = p.ent, o.side = 1;
		return o;
	}
	void Step()
	{
		FlyPilotStep(p, s, env, b, *map, rockets, dt);
		Events ev;
		FlyStep(s, env, *map, b, InputOf(p.buttons, LookOfYaw(p.look), true), dt, ev);
		bool dead = false;
		damage += DamageOf(s, ev, dead);
		fatal |= dead;
		all.Add(ev);
		t += dt;
		high = Max(high, b.origin.z);
		if (!b.grounded && p.stage != FLYS_DOWN && p.stage != FLYS_CLIMB && p.stage != FLYS_GROUND)
			low = Min2(low, b.origin.z - map->TopUnder(b.origin, s.rotorRadius * 0.7f));
		if (g_log && t >= said + 0.5f)
		{
			said = t;
			static const char* stages[] = {"ground", "climb", "way", "spot", "over", "down", "round", "run", "hover"};
			printf("%-14s %6.1f at %6.0f %6.0f %5.0f v %5.0f %5.0f %5.0f yaw %4.0f state %d %-6s left %5.0f top %5.0f vmost %4.0f bend %4.0f %s%s%s\n", name, t, b.origin.x, b.origin.y, b.origin.z, b.vel.x,
				b.vel.y, b.vel.z, b.yaw, p.state, stages[p.stage], p.left, p.top, p.vmost, p.clock < p.bendUntil ? p.bend : 0, p.blocked ? "BLOCKED " : "", p.wait ? "WAIT " : "", p.lid ? "LID" : "");
		}
	}
	void Run(float most)
	{
		for (const float end = t + most; t < end && p.state == h9veh::PILOT_DRIVE;)
			Step();
	}
	void Keep(float seconds)
	{
		for (const float end = t + seconds; t < end;)
			Step();
	}
	void Whole()
	{
		Expect(damage <= 0 && !fatal, name, "he breaks nothing", damage);
		Expect(all.tips <= 0, name, "no rotor tip in the map", all.tips);
	}
};

static float Speed(const Body& b) { return Len(b.vel); }

// base to zone over a ridge, past a tower, land, back to the pad
static void TestTrip(int type, float dt, const char* name)
{
	Map map;
	for (int i = 0; i < 6; i++) // a ridge in steps, up to 1,200
		map.Add4(3000 + i * 200.0f, -6000, 5400 - i * 200.0f, 6000, 200.0f * (i + 1));
	map.Add4(7000, -90, 7180, 90, 1700);  // a tower on the straight way
	map.Add4(-240, -240, 240, 240, 8);    // the pad
	Flyer f(&map, name, Make(0, 0, 9), 0, type);
	f.dt = dt;
	const V3 zone = Make(10000, 300, 0);
	FlyTo(f.p, FLY_LAND, zone, 0, 1, 900, false, f.b.grounded);
	f.Run(90);
	Expect(f.p.state == h9veh::PILOT_ARRIVED && f.b.grounded, name, "landed at the zone", f.t);
	Expect(FlyDist(f.b.origin, zone) < 1000, name, "near the zone", FlyDist(f.b.origin, zone));
	Expect(f.low > 120, name, "over everything on the way", f.low);
	Expect(f.high < f.env.ceiling + 400, name, "under the ceiling", f.high);
	Expect(f.t < 60, name, "in good time", f.t);
	const float there = f.t;
	f.Keep(4);
	Expect(f.b.grounded && Speed(f.b) < 1, name, "he stays on the ground until told", Speed(f.b));
	FlyTo(f.p, FLY_LAND, Make(0, 0, 8), 0, 1, 0, false, f.b.grounded);
	f.Run(90);
	Expect(f.p.state == h9veh::PILOT_ARRIVED && f.b.grounded, name, "landed on the pad", f.t);
	Expect(FlyDist(f.b.origin, Make(0, 0, 0)) < 80, name, "in its middle", FlyDist(f.b.origin, Make(0, 0, 0)));
	f.Whole();
	printf("%s: there in %.0f s, back in %.0f s, lowest %.0f over the map, highest %.0f, %.0f lines a second\n", name, there, f.t - there - 4, f.low, f.high, map.lines / f.t);
}

static void TestDetour()
{
	Map map;
	map.Add4(3000, -2500, 3300, 1500, 6000); // higher than anyone flies
	Flyer f(&map, "round a wall", Make(0, 0, 1), 90);
	FlyTo(f.p, FLY_LAND, Make(6500, 0, 0), 0, 1, 600, false, true);
	f.Run(120);
	Expect(f.p.state == h9veh::PILOT_ARRIVED && f.b.grounded, f.name, "landed behind it", f.b.origin.x);
	f.Whole();
}

static void TestSpot()
{
	Map map;
	map.water.push_back({Make(4400, -900, -10), Make(5600, 100, 12)});
	for (int i = 0; i < 12; i++) // rubble where he is sent
		map.Add4(4700 + (i % 4) * 170.0f, 150 + (i / 4) * 190.0f, 4760 + (i % 4) * 170.0f, 210 + (i / 4) * 190.0f, 60.0f + i * 5);
	map.men.push_back(Make(4200, 300, 0));
	Flyer f(&map, "a landing place", Make(0, 0, 1), 0);
	FlyTo(f.p, FLY_LAND, Make(5000, 200, 0), 0, 1, 1200, false, true);
	f.Run(90);
	Expect(f.p.state == h9veh::PILOT_ARRIVED && f.b.grounded, f.name, "landed", f.t);
	Expect(!map.Wet(Add(f.b.origin, Make(0, 0, 2))), f.name, "not in the water");
	Expect(map.TopUnder(f.b.origin, 200) < 1, f.name, "not in the rubble", map.TopUnder(f.b.origin, 200));
	Expect(!map.Men(f.b.origin, 180), f.name, "not on a man");
	f.Whole();

	Map lake;
	lake.water.push_back({Make(2000, -5000, -10), Make(9000, 5000, 12)});
	Flyer g(&lake, "nowhere to land", Make(0, 0, 1), 0);
	FlyTo(g.p, FLY_LAND, Make(5000, 0, 0), 0, 1, 900, false, true);
	g.Run(90);
	Expect(g.p.state == h9veh::PILOT_NOWAY && !g.b.grounded, g.name, "he says so", (float)g.p.state);
	g.Keep(8);
	Expect(Speed(g.b) < 40 && g.b.origin.z > 100, g.name, "and hovers", Speed(g.b));
	g.Whole();
}

static void TestPadTaken()
{
	Map map;
	map.Add4(-240, -240, 240, 240, 8);
	Other o;
	o.origin = Make(0, 0, 8), o.halfLength = 160, o.halfWidth = 60, o.height = 150, o.mass = 4, o.ent = 55, o.side = 1;
	map.others.push_back(o);
	Flyer f(&map, "the pad is taken", Make(4000, 0, 1), 180);
	FlyTo(f.p, FLY_LAND, Make(0, 0, 8), 0, 1, 0, false, true);
	f.Run(60);
	Expect(f.p.state == h9veh::PILOT_DRIVE && !f.b.grounded && FlyDist(f.b.origin, o.origin) > 300 && FlyDist(f.b.origin, o.origin) < 1600, f.name, "he waits beside it", FlyDist(f.b.origin, o.origin));
	map.others.clear();
	f.Run(40);
	Expect(f.p.state == h9veh::PILOT_ARRIVED && FlyDist(f.b.origin, o.origin) < 80, f.name, "and lands when it is free", FlyDist(f.b.origin, o.origin));
	f.Whole();
}

static void TestCircle(int type, const char* name)
{
	Map map;
	map.Add4(4900, 1500, 5100, 1700, 900); // a tower beside the target
	Flyer f(&map, name, Make(0, 0, 1), 0, type);
	f.rockets = true;
	const V3 at = Make(5000, 0, 0);
	FlyTo(f.p, FLY_CIRCLE, at, 0, 1, 0, true, true);
	f.Keep(25);
	float least = 1e9f, most = 0, nose = 0, slow = 0, lowest = 1e9f;
	for (int i = 0; i < 90 * 50; i++)
	{
		f.Step();
		const float d = FlyDist(f.b.origin, at);
		least = Min2(least, d), most = Max(most, d), lowest = Min2(lowest, f.b.origin.z);
		if (f.p.stage == FLYS_RUN && fabsf(AngleDiff(h9veh::Bearing(f.b.origin, at), f.b.yaw)) < 6)
			nose += f.dt;
		if (sqrtf(f.b.vel.x * f.b.vel.x + f.b.vel.y * f.b.vel.y) < 80)
			slow += f.dt;
	}
	Expect(f.p.state == h9veh::PILOT_DRIVE, name, "he goes on", (float)f.p.state);
	Expect(least > 350 && most < 2600, name, "round it, not over it nor away", least);
	Expect(f.p.runs >= 4, name, "runs", (float)f.p.runs);
	Expect(nose > 2.0f * f.p.runs * 0.8f, name, "two seconds a run with the nose on it", nose / Max(1, (float)f.p.runs));
	Expect(slow < 12, name, "never standing over the enemy", slow);
	Expect(lowest > 350, name, "not low", lowest);
	f.Whole();
	printf("%s: %.0f to %.0f from it, %d runs, nose on it %.1f s a run, slow %.1f s of 90\n", name, least, most, f.p.runs, nose / Max(1, (float)f.p.runs), slow);
	FlyStop(f.p, h9veh::PILOT_HOLD);
	f.Keep(8);
	const V3 stood = f.b.origin;
	f.Keep(10);
	Expect(Speed(f.b) < 40 && Len(Sub(f.b.origin, stood)) < 150, name, "hold is a hover", Len(Sub(f.b.origin, stood)));
}

static void TestTwo()
{
	Map map;
	Flyer a(&map, "two, the first", Make(0, 0, 1), 0), b(&map, "two, the second", Make(9000, 60, 1), 180);
	a.p.ent = 201, b.p.ent = 202;
	FlyTo(a.p, FLY_LAND, Make(9000, 60, 0), 0, 1, 900, false, true);
	FlyTo(b.p, FLY_LAND, Make(0, 0, 0), 0, 1, 900, false, true);
	float least = 1e9f;
	for (int i = 0; i < 80 * 50; i++)
	{
		map.others = {b.AsOther()};
		a.Step();
		map.others = {a.AsOther()};
		b.Step();
		const float flat = FlyDist(a.b.origin, b.b.origin), up = fabsf(a.b.origin.z - b.b.origin.z);
		least = Min2(least, Max(flat - 460, up - 170)); // rotor to rotor, or one over the other
	}
	Expect(least > 0, "two that meet", "they keep clear", least);
	Expect(a.p.state == h9veh::PILOT_ARRIVED && b.p.state == h9veh::PILOT_ARRIVED && a.b.grounded && b.b.grounded, "two that meet", "both land", (float)a.p.state);
	a.Whole();
	b.Whole();
}

// a hundred towns nobody laid out: the pilot has to come down whole somewhere near, in every one
static void TestTowns()
{
	unsigned seed = 7;
	auto R = [&seed](float lo, float hi) { seed = seed * 1103515245u + 12345u; return lo + (hi - lo) * ((seed >> 16) & 32767) / 32767.0f; };
	int landed = 0, whole = 0, gone = 0;
	float worst = 1e9f;
	for (int town = 0; town < 100; town++)
	{
		Map map;
		for (int i = 0; i < 70; i++)
		{
			const float x = R(-8000, 8000), y = R(-8000, 8000), w = R(60, 700), l = R(60, 700), h = R(60, i % 7 ? 900.0f : 2300.0f);
			if (fabsf(x) < 900 && fabsf(y) < 900)
				continue;
			map.Add4(x - w / 2, y - l / 2, x + w / 2, y + l / 2, h);
		}
		Flyer f(&map, "towns", Make(0, 0, 1), R(0, 360), town % 3 == 1 ? h9veh::TYPE_GUNSHIP : (town % 3 == 2 ? h9veh::TYPE_VTOL : h9veh::TYPE_HELI));
		const float a = R(0, 6.28f), r = R(3000, 7500);
		FlyTo(f.p, FLY_LAND, Make(cosf(a) * r, sinf(a) * r, 0), 0, 1, 1200, false, true);
		f.Run(120);
		landed += f.p.state == h9veh::PILOT_ARRIVED && f.b.grounded;
		whole += f.damage < 40 && !f.fatal;
		gone += f.fatal || f.damage > 600;
		worst = Min2(worst, f.low);
		if (g_log && (f.damage > 0 || f.p.state != h9veh::PILOT_ARRIVED))
			printf("town %d: state %d damage %.0f low %.0f at %.0f %.0f %.0f\n", town, f.p.state, f.damage, f.low, f.b.origin.x, f.b.origin.y, f.b.origin.z);
	}
	printf("towns: %d of 100 landed, %d whole, %d lost, nearest roof %.0f\n", landed, whole, gone, worst);
	Expect(landed >= 95, "towns", "he lands", (float)landed);
	Expect(whole >= 97 && gone == 0, "towns", "whole", (float)whole);
}

static void TestEdges()
{
	Map map;
	Flyer f(&map, "the fence", Make(0, 0, 1), 0);
	f.env.fence[2] = 5000;
	FlyTo(f.p, FLY_GO, Make(9000, 0, 0), 0, 1, 0, false, true);
	f.Run(60);
	Expect(f.p.state == h9veh::PILOT_ARRIVED && f.b.origin.x < 5000 && f.b.origin.x > 4000, f.name, "he stops before it", f.b.origin.x);
	f.Whole();

	Map box;
	box.Add4(-3000, -3000, 3000, -2500, 6000), box.Add4(-3000, 2500, 3000, 3000, 6000), box.Add4(2500, -3000, 3000, 3000, 6000), box.Add4(-3000, -3000, -2500, 3000, 6000);
	Flyer g(&box, "boxed in", Make(0, 0, 1), 0);
	FlyTo(g.p, FLY_LAND, Make(8000, 0, 0), 0, 1, 600, false, true);
	g.Run(150);
	Expect(g.p.state == h9veh::PILOT_STUCK && !g.b.grounded, g.name, "he gives up", (float)g.p.state);
	g.Whole();
}

} // namespace h9heli

int main(int argc, char** argv)
{
	using namespace h9heli;
	g_log = argc > 1 && !strcmp(argv[1], "log");
	TestTrip(h9veh::TYPE_HELI, 0.02f, "transport trip");
	TestTrip(h9veh::TYPE_GUNSHIP, 0.02f, "gunship trip");
	TestTrip(h9veh::TYPE_VTOL, 0.02f, "VTOL trip");
	TestTrip(h9veh::TYPE_HELI, 0.05f, "trip at 20 Hz");
	TestDetour();
	TestSpot();
	TestPadTaken();
	TestCircle(h9veh::TYPE_GUNSHIP, "gunship circle");
	TestCircle(h9veh::TYPE_VTOL, "VTOL circle");
	TestCircle(h9veh::TYPE_HELI, "transport circle");
	TestTwo();
	TestTowns();
	TestEdges();
	printf("%s: %d of %d checks\n", g_failed ? "FAIL" : "PASS", g_checks - g_failed, g_checks);
	return g_failed;
}
