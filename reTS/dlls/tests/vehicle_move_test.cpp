/***
*  vehicle_move_test.cpp -- a Strategy vehicle's movement and its driver's prediction with no game (h9_vehicle_move.h, which the
*  server's h9_vehicle.cpp and the client's h9_vehicle_pred.cpp both run).
*
*  A made-up map (a floor, a ramp, a pit, walls) answers the traces. Checked: the same commands give the same body, bit for bit,
*  through the server's kind of map and the client's (determinism), for the tank, the APC and the truck, into walls, up the ramp and
*  off the ledge; the driver's client moves at once and is never corrected while the two agree, whatever the wait; a shove, a lost
*  command and a refused one are corrected from the server's word with the later commands stepped again, and what is shown eases
*  and never jumps; a teleport is shown at once; a long command's halves; the tag's wrap; a stale word; the wire's packing; the
*  keys; another's vehicle read back evenly from uneven packets; the turret on its layer's screen.
*
*    cmake --build <dir> --target vehicle_move_test --config Release, then run vehicle_move_test
*
*  It prints each check that fails and ends with "PASS" or "FAIL" and the count, which it also returns.
***/
#include "../h9_vehicle_move.h"

#include <stdio.h>
#include <string.h>
#include <vector>

using namespace h9veh;

static int g_checks = 0, g_failed = 0;

static void Expect(bool ok, const char* what)
{
	g_checks++;
	if (!ok)
	{
		g_failed++;
		printf("  WRONG: %s\n", what);
	}
}

// ---- the map -----------------------------------------------------------------------------------------------------------------------

struct Wall
{
	V3 lo, hi;
};

// A floor at 0, a ramp up along +x from x 2000 to 2600 (to 240 high) with a deck after it that ends in a ledge at x 3400, a pit
// (no ground) for y under -3000, and walls. `counts` makes it the server's kind: its callbacks are counted, and it may shove.
struct Map : World
{
	std::vector<Wall> walls;
	std::vector<Other> others; // other vehicles and wrecks, met hull against hull (the map's traces leave them out, as the server's do)
	// enemy sentries (mp.dll change 161): 32 x 32 x 52; `dead` a bit each; the client's kind only hears of an end from the server
	std::vector<V3> sentries;
	std::vector<Other> bags; // enemy sandbag lines (mp.dll change 167), ent 16 and up: hulls among the Others, `dead` as the sentries
	unsigned dead = 0, passed = 0;
	int ran = 0;
	bool client = false;
	int lines = 0, boxes = 0, struck = 0, bumped = 0, landed = 0, cleared = 0, pushes = 0;
	V3 pushed = {0, 0, 0}; // what it pressed the others along, all told
	int struckEnt = 0;     // whose the last thing struck was
	float shove = 0; // added to the speed at the next Clear (another vehicle's ram, which no client foresees)

	Map()
	{
		walls.push_back({Make(-200, 900, -10), Make(4000, 1000, 400)});   // a long wall along x, north
		walls.push_back({Make(1200, -1000, -10), Make(1300, -200, 400)}); // a short one across
		walls.push_back({Make(-900, -900, -10), Make(-800, 1000, 400)});  // west
	}
	static float Ground(float x, float y, bool& any)
	{
		any = y > -3000;
		if (x < 2000)
			return 0;
		if (x < 2600)
			return (x - 2000) * 0.4f;
		if (x < 3400)
			return 240;
		return 0;
	}
	static bool Slab(const V3& from, const V3& to, const V3& lo, const V3& hi, float& fraction, V3& normal, bool& inside)
	{
		const float a[3] = {from.x, from.y, from.z}, d[3] = {to.x - from.x, to.y - from.y, to.z - from.z};
		const float l[3] = {lo.x, lo.y, lo.z}, h[3] = {hi.x, hi.y, hi.z};
		float enter = -1, leave = 2;
		int axis = -1;
		float sign = 0;
		inside = true;
		for (int i = 0; i < 3; i++)
		{
			if (a[i] < l[i] || a[i] > h[i])
				inside = false;
			if (fabsf(d[i]) < 1e-9f)
			{
				if (a[i] < l[i] || a[i] > h[i])
					return false;
				continue;
			}
			float t0 = (l[i] - a[i]) / d[i], t1 = (h[i] - a[i]) / d[i];
			float s = -1;
			if (t0 > t1)
			{
				const float t = t0;
				t0 = t1;
				t1 = t;
				s = 1;
			}
			if (t0 > enter)
				enter = t0, axis = i, sign = s;
			if (t1 < leave)
				leave = t1;
		}
		if (inside)
			return true;
		if (enter > leave || enter < 0 || enter > 1 || axis < 0)
			return false;
		fraction = enter;
		normal = Make(axis == 0 ? sign : 0, axis == 1 ? sign : 0, axis == 2 ? sign : 0);
		return true;
	}
	void Sweep(const V3& from, const V3& to, float grow, Trace& tr)
	{
		tr = Trace();
		tr.end = to;
		for (size_t i = 0; i < walls.size() + sentries.size(); i++)
		{
			float f = 1;
			V3 n = Make(0, 0, 0);
			bool inside = false;
			const V3 g = Make(grow, grow, grow);
			const int s = (int)i - (int)walls.size();
			if (s >= 0 && ((dead | passed) >> s & 1))
				continue;
			const Wall w = s >= 0 ? Wall{Add(sentries[s], Make(-16, -16, 0)), Add(sentries[s], Make(16, 16, 52))} : walls[i];
			if (!Slab(from, to, Sub(w.lo, g), Add(w.hi, g), f, n, inside))
				continue;
			if (inside)
			{
				tr.startSolid = true;
				continue;
			}
			if (f < tr.fraction)
			{
				tr.fraction = f;
				tr.normal = n;
				tr.ent = (int)i + 1;
				tr.end = Add(from, Mul(Sub(to, from), f));
			}
		}
	}
	void Line(const V3& from, const V3& to, bool things, Trace& tr) override
	{
		lines++;
		if (!things && from.x == to.x && from.y == to.y)
		{
			// straight down onto the ground (the walls are the map's too: any other line meets them, whatever it asks for)
			tr = Trace();
			tr.end = to;
			bool any;
			const float g = Ground(from.x, from.y, any);
			if (!any)
				return;
			if (from.z < g)
			{
				tr.startSolid = true;
				return;
			}
			if (to.z <= g)
			{
				tr.fraction = (from.z - g) / (from.z - to.z);
				tr.end = Make(from.x, from.y, g);
				tr.normal = Make(0, 0, 1);
			}
			return;
		}
		Sweep(from, to, 0, tr);
	}
	void Box(const V3& from, const V3& to, Trace& tr) override
	{
		boxes++;
		Sweep(from, to, 32, tr);
	}
	int Others(const V3& at, float reach, Other* out, int max) override
	{
		int n = 0;
		for (const Other& o : others)
			if (n < max && sqrtf((o.origin.x - at.x) * (o.origin.x - at.x) + (o.origin.y - at.y) * (o.origin.y - at.y)) <= reach + sqrtf(o.halfLength * o.halfLength + o.halfWidth * o.halfWidth))
				out[n++] = o;
		for (const Other& o : bags)
			if (n < max && !(dead >> o.ent & 1) && Len(Sub(o.origin, at)) <= reach + 160)
				out[n++] = o;
		return n;
	}
	int Sentries(const V3& at, float reach, Other* out, int max) override
	{
		int n = 0;
		for (size_t i = 0; i < sentries.size() && n < max; i++)
			if (!(dead >> i & 1) && Len(Sub(sentries[i], at)) <= reach + 32)
				SentryOther(sentries[i], Make(-16, -16, 0), Make(16, 16, 52), (int)i, out[n++]);
		for (const Other& o : bags)
			if (n < max && !(dead >> o.ent & 1) && Len(Sub(o.origin, at)) <= reach + 160)
				out[n] = o, out[n++].bags = true;
		return n;
	}
	void PassSentry(const Other& o) override { passed |= 1u << o.ent; }
	void PassedAll() override { passed = 0; }
	void RunOver(const Other& o, float speed) override
	{
		if (client)
			return;
		dead |= 1u << o.ent;
		ran++;
	}
	bool SentryStays() override { return !client; }
	void Push(const Other& o, const V3& by) override
	{
		pushes++;
		pushed = Add(pushed, by);
	}
	void Clear(const Body& b, float dt) override { cleared++; }
	void Struck(const Trace& tr, const V3& normal, Body& b) override
	{
		struck++;
		struckEnt = tr.ent;
	}
	void Bumped(const Trace& tr, float lost) override { bumped++; }
	void Landed(float hit) override { landed++; }
};

// the server's map: it may shove the body before a step, as another vehicle's ram does
struct ServerMap : Map
{
	Body* body = nullptr;
};

static bool Bits(const Body& a, const Body& b)
{
	return memcmp(&a.origin, &b.origin, sizeof(V3)) == 0 && a.yaw == b.yaw && a.pitch == b.pitch && a.roll == b.roll && a.toPitch == b.toPitch &&
		a.toRoll == b.toRoll && a.mo.speed == b.mo.speed && a.mo.steer == b.mo.steer && a.mo.yawRate == b.mo.yawRate && a.fall == b.fall &&
		memcmp(a.ground, b.ground, sizeof(a.ground)) == 0 && a.grounded == b.grounded;
}

// a driver's keys by the command's number: everything a drive has in it
static int Keys(int i, int seed)
{
	const int phase = ((i + seed * 37) / 90) % 12;
	switch (phase)
	{
	case 0: case 1: case 2: return BTN_FORWARD;
	case 3: return BTN_FORWARD | BTN_MOVELEFT;
	case 4: return BTN_FORWARD | BTN_MOVERIGHT;
	case 5: return BTN_FORWARD;
	case 6: return BTN_JUMP;
	case 7: return BTN_BACK | BTN_MOVELEFT;
	case 8: return BTN_MOVERIGHT;
	case 9: return 0;
	case 10: return BTN_FORWARD | BTN_MOVELEFT;
	default: return BTN_FORWARD;
	}
}
static int Msec(int i) { return 4 + (i * 7) % 13; } // 4..16 ms: a client at 60 to 250 frames a second

// ---- determinism -------------------------------------------------------------------------------------------------------------------

static void TestSameStep()
{
	const V3 starts[4] = {Make(0, 0, 0), Make(1500, 300, 0), Make(600, -600, 0), Make(3000, 0, 240)};
	const float yaws[4] = {0, 0, 200, 0};
	for (int type = TYPE_NONE + 1; type < TYPE_COUNT; type++)
	{
		if (TypeOf(type).drive == DRIVE_AIR)
			continue; // the helicopter: h9_heli_move.h flies it (heli_test.cpp)
		const Type& t = TypeOf(type);
		const float top = TypeTop(t);
		for (int run = 0; run < 4; run++)
		{
			ServerMap server;
			Map client;
			Body a, b;
			Place(t, server, a, starts[run], yaws[run]);
			Place(t, client, b, starts[run], yaws[run]);
			bool same = Bits(a, b), moved = false, tilted = false, fell = false, landed = false, through = false;
			float far = 0;
			for (int i = 0; i < 6000 && same; i++)
			{
				// run 3 drives straight off the ledge first; run 1 straight at the ramp (a fast vehicle, the buggy, would turn off before it)
				const Input in = InputOf((run == 3 && i < 1200) || (run == 1 && i < 300) ? BTN_FORWARD : Keys(i, run + type), true, false);
				const float dt = Msec(i) * 0.001f;
				DriveStep(t, server, a, in, top, dt);
				DriveStep(t, client, b, in, top, dt);
				same = Bits(a, b);
				moved = moved || fabsf(a.mo.speed) > 100;
				tilted = tilted || fabsf(a.pitch) > 5;
				fell = fell || a.fall < -50;
				landed = landed || (fell && a.grounded && a.origin.z < 1 && a.origin.x > 3400);
				// its middle and the four ends of its watched flanks (nine tenths of its width, 8 short of each end), a unit's grace
				for (int k = 0; k < 5; k++)
				{
					const float fx = k == 4 ? 0 : (k < 2 ? t.length / 2 - 8 : 8 - t.length / 2), fy = k == 4 ? 0 : (k % 2 ? 1.0f : -1.0f) * t.width / 2 * 0.9f;
					const float c = cosf(a.yaw * RAD), s = sinf(a.yaw * RAD);
					const float px = a.origin.x + fx * c - fy * s, py = a.origin.y + fx * s + fy * c;
					for (const Wall& wall : server.walls)
						through = through || (px > wall.lo.x + 1 && px < wall.hi.x - 1 && py > wall.lo.y + 1 && py < wall.hi.y - 1);
				}
				far = Max(far, Len(Sub(a.origin, starts[run])));
			}
			char what[200];
			snprintf(what, sizeof(what), "%s, run %d: the server's step and the client's give the same body, bit for bit, 6000 commands", t.title, run);
			Expect(same, what);
			snprintf(what, sizeof(what), "%s, run %d: and it drove (%.0f units from its start)", t.title, run, far);
			Expect(moved && far > 300, what);
			if (run == 1)
			{
				snprintf(what, sizeof(what), "%s: up the ramp it pitched", t.title);
				Expect(tilted, what);
			}
			if (run == 3)
			{
				snprintf(what, sizeof(what), "%s: off the ledge it fell, and landed on the floor", t.title);
				Expect(fell && landed && server.landed > 0, what);
			}
			if (run == 0)
			{
				snprintf(what, sizeof(what), "%s: the server's map was asked to clear its path at every step, and heard what it struck", t.title);
				Expect(server.cleared == 6000 && server.struck > 0 && server.bumped == server.struck, what);
			}
			Expect(!through, "no wall was driven through, by its middle or by a corner");
		}
	}
	// a step of no time is no step
	Map m;
	Body b, was;
	Place(TypeOf(TYPE_TANK), m, b, Make(0, 0, 0), 90);
	was = b;
	DriveStep(TypeOf(TYPE_TANK), m, b, InputOf(BTN_FORWARD, true, false), 400, 0);
	Expect(Bits(b, was), "a step of no time changes nothing");
	Expect(fabsf(b.yaw - 90) < 0.001f && b.grounded && b.origin.z == 0, "a body put down stands on the floor at its heading");
}

static void TestWalls()
{
	const Type& t = TypeOf(TYPE_TANK);
	Map m;
	Body b;
	Place(t, m, b, Make(0, 400, 0), 90); // nose to the north wall, 500 away
	for (int i = 0; i < 600; i++)
		DriveStep(t, m, b, InputOf(BTN_FORWARD, true, false), TypeTop(t), 0.01f);
	Expect(b.origin.y + t.length / 2 <= 900 + 6 && b.origin.y + t.length / 2 > 900 - 40, "head on it stops with its nose at the wall");
	Expect(fabsf(b.mo.speed) < 30, "and has lost its speed");
	// at a slant it slides along
	Place(t, m, b, Make(0, 500, 0), 30);
	for (int i = 0; i < 500; i++)
		DriveStep(t, m, b, InputOf(BTN_FORWARD, true, false), TypeTop(t), 0.01f);
	Expect(b.origin.x > 400 && b.origin.y < 900, "met at a slant it slides along the wall and stays this side of it");
	// a turn that would swing a corner into the wall does not happen
	Place(t, m, b, Make(0, 900 - t.width / 2 - 6, 0), 0); // alongside the wall, a hand's width off
	const float yaw = b.yaw;
	for (int i = 0; i < 100; i++)
		DriveStep(t, m, b, InputOf(BTN_MOVELEFT, true, false), TypeTop(t), 0.01f);
	Expect(fabsf(AngleDiff(b.yaw, yaw)) < 6, "alongside a wall the pivot toward it is refused");
	for (int i = 0; i < 100; i++)
		DriveStep(t, m, b, InputOf(BTN_MOVERIGHT, true, false), TypeTop(t), 0.01f);
	Expect(fabsf(AngleDiff(b.yaw, yaw)) < 6, "and so is the pivot away (its tail would swing into it)");
	Place(t, m, b, Make(0, 400, 0), 0);
	for (int i = 0; i < 100; i++)
		DriveStep(t, m, b, InputOf(BTN_MOVELEFT, true, false), TypeTop(t), 0.01f);
	Expect(AngleDiff(b.yaw, 0) > 40, "in the open it pivots");
	// a graze: three degrees into the wall, for ten seconds. It never sinks in, and it keeps going.
	for (int type = TYPE_NONE + 1; type < TYPE_COUNT; type++)
	{
		if (TypeOf(type).drive == DRIVE_AIR)
			continue; // the helicopter: h9_heli_move.h flies it (heli_test.cpp)
		const Type& v = TypeOf(type);
		Place(v, m, b, Make(0, 900 - v.width / 2 - 40, 0), 3);
		float nearest = 1e9f;
		for (int i = 0; i < 1000; i++)
		{
			DriveStep(v, m, b, InputOf(BTN_FORWARD, true, false), TypeTop(v), 0.01f);
			if (b.origin.x < 3800)
				nearest = b.origin.y < nearest ? nearest : nearest, nearest = 900 - b.origin.y < nearest ? 900 - b.origin.y : nearest;
		}
		char what[160];
		snprintf(what, sizeof(what), "%s: grazing a wall at three degrees it never sinks into it (its middle no nearer than %.1f)", v.title, nearest);
		Expect(nearest > v.width / 2 - 12, what);
		snprintf(what, sizeof(what), "%s: and slides on along it at speed (%.0f, at x %.0f)", v.title, b.mo.speed, b.origin.x);
		Expect(b.origin.x > 1500 && b.mo.speed > TypeTop(v) * 0.5f, what);
	}
	// what a wall takes does not depend on how long the driver's commands are: 250 frames a second against 50
	float left[2];
	for (int k = 0; k < 2; k++)
	{
		const float dt = k ? 0.004f : 0.02f;
		Place(t, m, b, Make(0, 900 - t.width / 2 - 30, 0), 20);
		b.mo.speed = 400;
		for (float time = 0; time < 1.0f; time += dt)
			DriveStep(t, m, b, InputOf(BTN_FORWARD, true, false), TypeTop(t), dt);
		left[k] = b.mo.speed;
	}
	char what[160];
	snprintf(what, sizeof(what), "into a wall at twenty degrees for a second, the speed left is the same at 50 and at 250 commands a second (%.0f, %.0f)", left[0], left[1]);
	Expect(fabsf(left[0] - left[1]) < 25, what);
}

// ---- up surfaces: a map of brushes, solid to every trace as the engine's is (mp.dll change 143) ------------------------------------

// A convex brush: the points with n.p <= d for each of its planes.
struct Brush
{
	std::vector<std::pair<V3, float>> planes;
};
static Brush BoxBrush(const V3& lo, const V3& hi)
{
	Brush b;
	b.planes = {{Make(1, 0, 0), hi.x}, {Make(-1, 0, 0), -lo.x}, {Make(0, 1, 0), hi.y}, {Make(0, -1, 0), -lo.y}, {Make(0, 0, 1), hi.z}, {Make(0, 0, -1), -lo.z}};
	return b;
}
// a ramp along +x from x0 (at z 0) to x1, rising `k` a unit, `w` either side of y 0
static Brush RampBrush(float x0, float x1, float k, float w)
{
	Brush b;
	const float l = sqrtf(1 + k * k);
	b.planes = {{Make(-k / l, 0, 1 / l), -k * x0 / l}, {Make(1, 0, 0), x1}, {Make(0, 0, -1), 1}, {Make(0, 1, 0), w}, {Make(0, -1, 0), w}, {Make(-1, 0, 0), -x0}};
	return b;
}

struct Brushes : World
{
	std::vector<Brush> brushes;
	int struck = 0;
	void Clip(const V3& a, const V3& b, float grow, Trace& tr)
	{
		tr = Trace();
		tr.end = b;
		for (size_t k = 0; k < brushes.size(); k++)
		{
			float enter = -1, leave = 1;
			V3 n = Make(0, 0, 0);
			bool out = false, startOut = false;
			for (const auto& pl : brushes[k].planes)
			{
				const V3& pn = pl.first;
				const float d = pl.second + grow * (fabsf(pn.x) + fabsf(pn.y) + fabsf(pn.z));
				const float da = Dot(pn, a) - d, db = Dot(pn, b) - d;
				if (da > 0)
					startOut = true;
				if (da > 0 && db >= 0)
				{
					out = true;
					break;
				}
				if (da <= 0 && db <= 0)
					continue;
				if (da > 0)
				{
					const float t = (da - 0.03125f) / (da - db);
					if (t > enter)
						enter = t, n = pn;
				}
				else
				{
					const float t = da / (da - db);
					if (t < leave)
						leave = t;
				}
			}
			if (out)
				continue;
			if (!startOut)
			{
				tr.startSolid = true;
				continue;
			}
			if (enter < leave && enter >= -0.001f && enter < tr.fraction)
			{
				tr.fraction = enter < 0 ? 0 : enter;
				tr.normal = n;
				tr.ent = 0;
				tr.end = Add(a, Mul(Sub(b, a), tr.fraction));
			}
		}
	}
	void Line(const V3& from, const V3& to, bool things, Trace& tr) override { Clip(from, to, 0, tr); }
	void Box(const V3& from, const V3& to, Trace& tr) override { Clip(from, to, 32, tr); }
	void Struck(const Trace& tr, const V3& normal, Body& b) override { struck++; }
	// whether a point is inside any brush
	bool In(const V3& p) const
	{
		for (const Brush& br : brushes)
		{
			bool in = true;
			for (const auto& pl : br.planes)
				if (Dot(pl.first, p) - pl.second > -1.0f)
					in = false;
			if (in)
				return true;
		}
		return false;
	}
};

static void TestSurfaces()
{
	char what[220];
	for (int type = TYPE_NONE + 1; type < TYPE_COUNT; type++)
	{
		const Type& t = TypeOf(type);
		if (t.drive == DRIVE_AIR)
			continue;
		Brushes m;
		// the ground in two brushes that meet at x 300 (a seam), a curb, a ramp up to a deck, a wall on the deck
		m.brushes.push_back(BoxBrush(Make(-4000, -3000, -64), Make(300, 3000, 0)));
		m.brushes.push_back(BoxBrush(Make(300, -3000, -64), Make(8000, 3000, 0)));
		const float curb = t.maxStep - 6;
		m.brushes.push_back(BoxBrush(Make(700, -1000, 0), Make(740, 1000, curb)));
		m.brushes.push_back(RampBrush(1400, 2000, 0.4f, 1000));
		m.brushes.push_back(BoxBrush(Make(2000, -1000, -1), Make(3400, 1000, 240)));
		m.brushes.push_back(BoxBrush(Make(3200, -1000, 240), Make(3300, 1000, 600)));
		Body b;
		Place(t, m, b, Make(0, 0, 0), 0);
		const float top = TypeTop(t);
		float atSeam = 0, leastOverSeam = 1e9f, atCurb = 0, leastOverCurb = 1e9f, highest = -1e9f, deckX = 0;
		bool in = false;
		for (int i = 0; i < 1600; i++)
		{
			DriveStep(t, m, b, InputOf(BTN_FORWARD, true, false), top, 0.01f);
			const float nose = b.origin.x + t.length / 2;
			if (nose < 300)
				atSeam = b.mo.speed;
			else if (b.origin.x < 300 + t.length)
				leastOverSeam = fminf(leastOverSeam, b.mo.speed);
			if (nose < 700)
				atCurb = b.mo.speed;
			else if (b.origin.x < 740 + t.length)
				leastOverCurb = fminf(leastOverCurb, b.mo.speed);
			highest = Max(highest, b.origin.z);
			if (b.origin.z > 235)
				deckX = Max(deckX, b.origin.x);
			// the four ends of its flanks a little over the ground and its middle: never inside a brush
			const float c = cosf(b.yaw * RAD), sn = sinf(b.yaw * RAD);
			for (int k = 0; k < 4; k++)
			{
				const float fx = (k < 2 ? 1 : -1) * (t.length / 2 - 4), fy = (k % 2 ? 1 : -1) * (t.width / 2 - 4);
				const float up = (fx * sinf(b.pitch * RAD));
				in = in || m.In(Make(b.origin.x + fx * c - fy * sn, b.origin.y + fx * sn + fy * c, b.origin.z + up + t.height * 0.6f));
			}
		}
		snprintf(what, sizeof(what), "%s: over a seam between two brushes it keeps its speed (%.0f, at worst %.0f)", t.title, atSeam, leastOverSeam);
		Expect(leastOverSeam > atSeam * 0.9f, what);
		snprintf(what, sizeof(what), "%s: over a curb %.0f high (its step %.0f) it goes on (%.0f, at worst %.0f)", t.title, curb, t.maxStep, atCurb, leastOverCurb);
		Expect(leastOverCurb > atCurb * 0.5f && leastOverCurb > 40, what);
		snprintf(what, sizeof(what), "%s: up a ramp of 22 degrees onto the deck (highest %.0f, on the deck to x %.0f)", t.title, highest, deckX);
		Expect(highest > 235 && deckX > 2300, what);
		snprintf(what, sizeof(what), "%s: and the wall on the deck still stops it, its nose at the wall (%.0f), nothing of it in a brush", t.title, b.origin.x + t.length / 2);
		Expect(b.origin.x + t.length / 2 <= 3200 + 6 && b.origin.x + t.length / 2 > 3200 - 60 && !in, what);
	}
}

// ---- vehicle against vehicle (mp.dll change 140, client.dll item 260) --------------------------------------------------------------

static Other AsOther(const Type& t, const Body& b, int ent, bool wreck = false)
{
	Other o;
	o.origin = b.origin;
	o.yaw = b.yaw;
	o.halfLength = t.length / 2;
	o.halfWidth = t.width / 2;
	o.height = t.height;
	o.mass = wreck ? WRECK_MASS : t.mass;
	o.speed = wreck ? 0 : b.mo.speed;
	o.ent = ent;
	o.wreck = wreck;
	return o;
}

// How deep two hulls are in each other (0 apart), and the gap between them when they are apart (the widest parting along any of the
// four directions; negative when they are in each other).
static float Overlap(const Type& ta, const Body& a, const Type& tb, const Body& b)
{
	V3 out;
	return Depth(HullOf(ta, a.origin, a.yaw), HullOf(AsOther(tb, b, 0)), out);
}
static float Gap(const Type& ta, const Body& a, const Type& tb, const Body& b)
{
	const Hull h = HullOf(ta, a.origin, a.yaw), o = HullOf(AsOther(tb, b, 0));
	float ax[4][2];
	Axes(h, o, ax);
	float gap = -1e9f;
	for (int k = 0; k < 4; k++)
	{
		const float d = (o.x - h.x) * ax[k][0] + (o.y - h.y) * ax[k][1];
		gap = Max(gap, fabsf(d) - Reach(h, ax[k][0], ax[k][1]) - Reach(o, ax[k][0], ax[k][1]));
	}
	return gap;
}

// Two vehicles, each stepped through its own map that has the other in it, each push carried out on the other as the server does
// (Nudge); `bStill` keeps the second where it is but for the pushes (parked, or a wreck: then never pushed).
struct Two
{
	const Type& ta;
	const Type& tb;
	Map wa, wb;
	Body a, b;
	bool bWreck = false, bStill = false;
	float worst = 0;
	float firstGap = 1e9f; // the gap when the first struck it
	Two(const Type& t1, const Type& t2, const V3& at1, float yaw1, const V3& at2, float yaw2) : ta(t1), tb(t2)
	{
		Place(ta, wa, a, at1, yaw1);
		Place(tb, wb, b, at2, yaw2);
	}
	void Step(int keysA, int keysB, float dt)
	{
		wa.others.assign(1, AsOther(tb, b, 2, bWreck));
		const V3 before = wa.pushed;
		const int struck = wa.struck;
		DriveStep(ta, wa, a, InputOf(keysA, true, false), TypeTop(ta), dt);
		if (wa.struck > struck && firstGap > 1e8f)
			firstGap = Gap(ta, a, tb, b);
		const V3 by = Sub(wa.pushed, before);
		if (Len(by) > 0 && !bWreck)
		{
			wb.others.assign(1, AsOther(ta, a, 1));
			Nudge(tb, wb, b, by, 1);
		}
		if (!bStill && !bWreck)
		{
			wb.others.assign(1, AsOther(ta, a, 1));
			const V3 was = wb.pushed;
			DriveStep(tb, wb, b, InputOf(keysB, true, false), TypeTop(tb), dt);
			const V3 back = Sub(wb.pushed, was);
			if (Len(back) > 0)
			{
				wa.others.assign(1, AsOther(tb, b, 2));
				Nudge(ta, wa, a, back, 2);
			}
		}
		worst = Max(worst, Overlap(ta, a, tb, b));
	}
};

static void TestHulls()
{
	const Type& tank = TypeOf(TYPE_TANK);
	const Type& truck = TypeOf(TYPE_TRUCK);
	const Type& apc = TypeOf(TYPE_APC);
	const float dt = 0.01f;
	char what[200];
	// head on: a tank and a truck drive at each other
	{
		Two two(tank, truck, Make(0, 0, 0), 0, Make(700, 0, 0), 180);
		for (int i = 0; i < 300; i++)
			two.Step(BTN_FORWARD, BTN_FORWARD, dt);
		snprintf(what, sizeof(what), "head on: the two hulls never sink into each other (deepest %.2f)", two.worst);
		Expect(two.worst < 1.5f, what);
		snprintf(what, sizeof(what), "head on: they meet nose to nose, at the hulls themselves (gap %.1f when they struck)", two.firstGap);
		Expect(two.firstGap < 6.0f && two.firstGap > -1.5f && two.wa.struckEnt == 2, what);
		snprintf(what, sizeof(what), "head on: the heavy tank presses the light truck back more than the truck presses it (%.0f against %.0f)",
			Len(two.wa.pushed), Len(two.wb.pushed));
		Expect(two.wa.pushes > 0 && Len(two.wa.pushed) > Len(two.wb.pushed), what);
		// then the tank backs, pivots and drives on past: nothing wedged
		for (int i = 0; i < 100; i++)
			two.Step(BTN_BACK, BTN_JUMP, dt);
		for (int i = 0; i < 120; i++)
			two.Step(BTN_MOVELEFT, BTN_JUMP, dt);
		float most = 0;
		for (int i = 0; i < 800; i++)
		{
			two.Step(BTN_FORWARD | (i > 150 && i < 260 ? BTN_MOVERIGHT : 0), BTN_JUMP, dt);
			most = Max(most, two.a.origin.x - two.b.origin.x);
		}
		snprintf(what, sizeof(what), "head on: the tank backs, turns and drives on past the truck (%.0f past it), never in it (%.2f)", most, two.worst);
		Expect(most > 150 && two.worst < 1.5f, what);
	}
	// a side swipe: a tank and an APC pass each other converging, and slide along
	{
		Two two(tank, apc, Make(0, 0, 0), 0, Make(900, 150, 0), 182);
		for (int i = 0; i < 400; i++)
			two.Step(BTN_FORWARD, BTN_FORWARD, dt);
		snprintf(what, sizeof(what), "side swipe: the hulls never sink into each other (deepest %.2f)", two.worst);
		Expect(two.worst < 1.5f, what);
		snprintf(what, sizeof(what), "side swipe: they slide along and past each other (tank at %.0f, APC at %.0f) at speed (%.0f, %.0f)", two.a.origin.x,
			two.b.origin.x, two.a.mo.speed, two.b.mo.speed);
		Expect(two.a.origin.x > two.b.origin.x + 200 && two.a.mo.speed > TypeTop(tank) * 0.4f && two.b.mo.speed > TypeTop(apc) * 0.4f, what);
	}
	// a truck parked across the way at 45 degrees: the tank stops at its hull, not at the box square to the map that holds it
	{
		Two two(tank, truck, Make(0, 0, 0), 0, Make(700, 0, 0), 45);
		two.bStill = true;
		for (int i = 0; i < 300; i++)
			two.Step(BTN_FORWARD, 0, dt);
		snprintf(what, sizeof(what), "a truck parked at a slant: struck at its hull (gap %.1f), never sunk into (%.2f), and pressed on by the heavier tank",
			two.firstGap, two.worst);
		Expect(two.firstGap < 6.0f && two.firstGap > -1.5f && two.worst < 1.5f && two.wa.pushes > 0, what);
	}
	// a wreck met at a slant: slid along, never pushed, never entered
	{
		Two two(tank, apc, Make(650, 60, 0), 12, Make(900, 260, 0), 0);
		two.bWreck = true;
		const V3 wreck = two.b.origin;
		for (int i = 0; i < 500; i++)
			two.Step(BTN_FORWARD, 0, dt);
		snprintf(what, sizeof(what), "a wreck met at a slant: slid along it (to x %.0f), never pressed (%d), never sunk into (%.2f)", two.a.origin.x,
			two.wa.pushes, two.worst);
		Expect(two.a.origin.x > 1300 && two.wa.pushes == 0 && two.worst < 1.5f && Len(Sub(two.b.origin, wreck)) < 0.001f && two.wa.struckEnt == 2, what);
	}
	// two hulls found in each other (a shove, a correction) part, each its share, in a fraction of a second, and stay parted
	{
		Two two(tank, tank, Make(0, 0, 0), 0, Make(0, 150, 0), 20);
		const float was = Overlap(tank, two.a, tank, two.b);
		for (int i = 0; i < 100; i++)
			two.Step(BTN_JUMP, BTN_JUMP, dt);
		const float now = Overlap(tank, two.a, tank, two.b);
		snprintf(what, sizeof(what), "two tanks put in each other (%.0f deep) part within a second (%.2f), each moving its share (%.0f, %.0f)", was, now,
			Len(two.a.origin), Len(Sub(two.b.origin, Make(0, 150, 0))));
		Expect(was > 20 && now < 0.5f && Len(two.a.origin) > 5 && Len(Sub(two.b.origin, Make(0, 150, 0))) > 5, what);
		// a tank in a wreck moves out of it alone
		Two in(tank, truck, Make(0, 0, 0), 0, Make(100, 120, 0), 30);
		in.bWreck = true;
		const V3 wreck = in.b.origin;
		for (int i = 0; i < 200; i++)
			in.Step(BTN_JUMP, 0, dt);
		snprintf(what, sizeof(what), "a tank put in a wreck moves out of it alone (%.2f left), the wreck stays", Overlap(tank, in.a, truck, in.b));
		Expect(Overlap(tank, in.a, truck, in.b) < 0.5f && Len(Sub(in.b.origin, wreck)) < 0.001f, what);
	}
	// alongside another, a hand's width off: the pivot toward it is refused; backed clear, it turns
	{
		Two two(tank, tank, Make(0, 0, 0), 0, Make(0, tank.width + 5, 0), 0);
		two.bStill = true;
		for (int i = 0; i < 100; i++)
			two.Step(BTN_MOVELEFT, 0, dt);
		snprintf(what, sizeof(what), "alongside another tank the pivot toward it is refused (turned %.1f), nothing entered (%.2f)", AngleDiff(two.a.yaw, 0),
			two.worst);
		Expect(fabsf(AngleDiff(two.a.yaw, 0)) < 6 && two.worst < 1.5f, what);
		for (int i = 0; i < 150; i++)
			two.Step(BTN_BACK, 0, dt);
		for (int i = 0; i < 100; i++)
			two.Step(BTN_MOVELEFT, 0, dt);
		snprintf(what, sizeof(what), "backed clear of it, it pivots (turned %.1f)", AngleDiff(two.a.yaw, 0));
		Expect(AngleDiff(two.a.yaw, 0) > 30 && two.worst < 1.5f, what);
	}
	// the same drive among parked vehicles is the same body, bit for bit, on the server's kind of map and the client's
	{
		ServerMap server;
		Map client;
		Body sa, cb;
		Place(apc, server, sa, Make(0, 0, 0), 0);
		Place(apc, client, cb, Make(0, 0, 0), 0);
		Body parked[3];
		const V3 at[3] = {Make(600, 50, 0), Make(300, -500, 0), Make(-400, 300, 0)};
		for (int k = 0; k < 3; k++)
		{
			Place(truck, server, parked[k], at[k], 30.0f + k * 50);
			server.others.push_back(AsOther(truck, parked[k], 10 + k, k == 2));
		}
		client.others = server.others;
		bool same = true;
		int hits = 0;
		for (int i = 0; i < 3000 && same; i++)
		{
			const Input in = InputOf(Keys(i, 5), true, false);
			const float step = Msec(i) * 0.001f;
			DriveStep(apc, server, sa, in, TypeTop(apc), step);
			DriveStep(apc, client, cb, in, TypeTop(apc), step);
			same = Bits(sa, cb);
			hits = server.struck;
		}
		snprintf(what, sizeof(what), "among parked vehicles the server's step and the client's give the same body, bit for bit (%d strikes)", hits);
		Expect(same && hits > 0, what);
	}
}

// The map's set pieces (mp.dll change 144): a wreck stood by the map is a hull to the step, not a model it drives through.
static void TestProps()
{
	// a slab 24 high across the way: the tank (it climbs 28) drives over it, the APC (22) is stopped (mp.dll change 148)
	{
		const char* slab = "models/h9/strategy/st_slab_a.mdl";
		const int types[2] = {TYPE_TANK, TYPE_APC};
		for (int k = 0; k < 2; k++)
		{
			const Type& t = TypeOf(types[k]);
			Map m;
			Other o;
			const float flat[3] = {0, 90, 0};
			PropOther(slab, Make(800, 0, 0), flat, 9, o);
			m.others.push_back(o);
			Body b;
			Place(t, m, b, Make(0, 0, 0), 0);
			float highest = 0;
			for (int i = 0; i < 700; i++)
			{
				DriveStep(t, m, b, InputOf(BTN_FORWARD, true, false), TypeTop(t), 0.01f);
				highest = Max(highest, b.origin.z);
			}
			char what[200];
			if (k == 0)
				snprintf(what, sizeof(what), "a tank drives over a slab 24 high, a kerb to its tracks (on it at %.0f, past it to x %.0f)", highest, b.origin.x);
			else
				snprintf(what, sizeof(what), "an APC (it climbs 22) is stopped by it (at x %.0f)", b.origin.x);
			Expect(k == 0 ? (highest > 20 && b.origin.x > 1100) : (b.origin.x < 800 && m.struck > 0), what);
		}
	}
	// a building turned 45 degrees is its footprint, not the fatter box square to the map round it (mp.dll change 148)
	{
		const Type& t = TypeOf(TYPE_TANK);
		Map m;
		Other o;
		const float turned[3] = {0, 45, 0}, foot[3] = {64, 64, 100};
		Expect(BuildingOther(Make(700, 0, 0), turned, foot, 9, o) && o.wreck && fabsf(o.halfLength - 64) < 0.01f, "a building is a hull of its footprint at its yaw");
		m.others.push_back(o);
		Body b;
		Place(t, m, b, Make(0, 0, 0), 0);
		for (int i = 0; i < 400; i++)
			DriveStep(t, m, b, InputOf(BTN_FORWARD, true, false), TypeTop(t), 0.01f);
		// its corner points at the tank: the hull meets it at 700 - 64 x 1.414 = 609.5, the box square to the map at 636 - 91 = 609.5 too,
		// but off the corner's line the box stands out by up to 27: the tank, 85 to each side, stops at the corner itself
		const float nose = b.origin.x + t.length / 2;
		char what[160];
		snprintf(what, sizeof(what), "a tank driven at a building turned 45 degrees stops at its corner (nose at %.0f), never in it", nose);
		V3 out;
		Expect(nose > 700 - 91 - 6 && Depth(HullOf(t, b.origin, b.yaw), HullOf(o), out) < 1.5f, what);
	}
	char what[200];
	Other o;
	const float upright[3] = {0, 30, 0}, side[3] = {0, 120, 90};
	Expect(PropOther("models/h9/strategy/st_tank_wreck.mdl", Make(100, 200, 0), upright, 5, o) && fabsf(o.halfLength - 196) < 0.01f &&
			   fabsf(o.halfWidth - 92) < 0.01f && fabsf(o.yaw - 30) < 0.01f && o.wreck && o.mass >= WRECK_MASS && o.origin.z < 0 && o.height >= 112,
		"a tank wreck stood by the map is a hull of its model's size at its yaw, a wreck nothing pushes");
	Expect(PropOther("models/h9/strategy/st_apc_wreck.mdl", Make(0, 0, 76), side, 6, o) && fabsf(o.halfWidth - 54) < 0.01f && fabsf(o.origin.z - (76 - 76 - 8)) < 0.5f,
		"one on its side: its height is its width across, from the ground the map lifted it off");
	Expect(PropOther("models/h9/strategy/st_hedgehog.mdl", Make(0, 0, 0), upright, 7, o), "a tank trap is a hull to the vehicles");
	Expect(!PropOther("models/h9/strategy/st_tank.mdl", Make(0, 0, 0), upright, 8, o) && !PropOther("models/h9/strategy/st_tank_wreck.mdl.x", Make(0, 0, 0), upright, 8, o),
		"nothing else is (a vehicle is met as a vehicle; a name must be the whole name)");
	// a tank driven at a girder lying across its way at a slant, and at a tank wreck: stopped at them, never through
	const Type& tank = TypeOf(TYPE_TANK);
	const char* models[2] = {"models/h9/strategy/st_girder.mdl", "models/h9/strategy/st_tank_wreck.mdl"};
	for (int k = 0; k < 2; k++)
	{
		Map m;
		const float ang[3] = {0, 70, 0};
		PropOther(models[k], Make(700, 0, 0), ang, 9, o);
		m.others.push_back(o);
		Body b;
		Place(tank, m, b, Make(0, 0, 0), 0);
		float deepest = 0;
		for (int i = 0; i < 400; i++)
		{
			DriveStep(tank, m, b, InputOf(BTN_FORWARD, true, false), TypeTop(tank), 0.01f);
			V3 out;
			deepest = Max(deepest, Depth(HullOf(tank, b.origin, b.yaw), HullOf(o), out));
		}
		snprintf(what, sizeof(what), "driven at %s across its way: stopped at it (struck %d, at %.0f), never in it (%.2f), never pushing it (%d)", models[k] + 19,
			m.struck, b.origin.x, deepest, m.pushes);
		Expect(m.struck > 0 && m.struckEnt == 9 && deepest < 1.5f && m.pushes == 0 && b.origin.x < 700, what);
	}
}

// ---- the wire, the keys, the tag ---------------------------------------------------------------------------------------------------

// A track shot off (8.22): slow and to the bare side, neither: it stands; the driver's client steps the same.
static void TestTracks()
{
	const Type& t = TypeOf(TYPE_TANK);
	Map m;
	auto drive = [&](int tracks, int buttons, float seconds) {
		Body b;
		Place(t, m, b, Make(0, 0, 0), 0);
		for (float s = 0; s < seconds; s += 0.02f)
			DriveStep(t, m, b, InputOf(buttons, true, false, false, tracks), 465, 0.02f);
		return b;
	};
	const Body whole = drive(0, BTN_FORWARD, 4), left = drive(TRACK_LEFT, BTN_FORWARD, 4), right = drive(TRACK_RIGHT, BTN_FORWARD, 4), none = drive(3, BTN_FORWARD | BTN_MOVELEFT, 4);
	Expect(left.mo.speed > 60 && left.mo.speed < 0.4f * 465 && whole.mo.speed > 1.5f * left.mo.speed, "one track: it crawls");
	Expect(AngleDiff(left.yaw, 0) > 10 && AngleDiff(right.yaw, 0) < -10, "it goes round to the bare side");
	Expect(none.mo.speed == 0 && none.mo.yawRate == 0 && Len(none.origin) < 1, "both off: it stands and does not turn");
	Body held = drive(TRACK_LEFT, BTN_FORWARD | BTN_MOVERIGHT, 4);
	Expect(AngleDiff(held.yaw, 0) < 10, "its driver can hold it straight");
	Expect(fabsf(TrackStruck(t, Health(), Make(0, 1, 0), Make(0, 60, 20), false) - TRACK_LEFT) < 0.5f && TrackStruck(t, Health(), Make(0, -1, 0), Make(0, -60, 20), false) == TRACK_RIGHT, "a hit low on a bare side");
	Expect(TrackStruck(t, Health(), Make(0, 1, 0), Make(0, 60, 70), false) == 0 && TrackStruck(t, Health(), Make(1, 0, 0), Make(90, 0, 20), false) == 0 && TrackStruck(t, Health(), Make(0, 1, 0), Make(0, 60, 20), true) == 0, "not one high up, from ahead or a bullet");
	Expect(TrackStruck(t, Health(), Make(0.1f, 0, -1), Make(10, -40, 0), false) == TRACK_RIGHT, "a mine under the right one");
	Health armoured = Health();
	armoured.armour[FACE_LEFT] = 5;
	Expect(TrackStruck(t, armoured, Make(0, 1, 0), Make(0, 60, 20), false) == 0 && TrackStruck(TypeOf(TYPE_APC), Health(), Make(0, 1, 0), Make(0, 60, 20), false) == 0, "not under armour, not a wheeled one");
	Body u;
	float top = 0;
	bool deployed = false, stalled = false;
	int tracks = 0;
	Unpack(Pack(9, left, 465, false, true, TRACK_RIGHT), u, top, deployed, &stalled, &tracks);
	Expect(stalled && tracks == TRACK_RIGHT, "the wire carries it (WIRE_TRACKS)");
	Predictor p;
	p.Server(0, left, 465, false, false, TRACK_LEFT);
	Body same = left;
	for (int i = 1; i <= 50; i++)
	{
		p.Run(t, m, i, 20, BTN_FORWARD);
		DriveStep(t, m, same, InputOf(BTN_FORWARD, true, false, false, TRACK_LEFT), 465, 0.02f);
	}
	Expect(Same(p.Now(), same), "the driver's client steps the same");
}

// The engine out (8.9.2, 8.9.5): the wire says so, the step drives nothing, and the driver's client follows.
static void TestEngineOut()
{
	const Type& t = TypeOf(TYPE_TANK);
	Map m;
	Body b;
	Place(t, m, b, Make(0, 0, 0), 0);
	b.mo.speed = 200;
	Body s = b;
	DriveStep(t, m, b, InputOf(BTN_FORWARD, true, false, false), 465, 0.05f);
	DriveStep(t, m, s, InputOf(BTN_FORWARD, true, false, true), 465, 0.05f);
	Expect(b.mo.speed > 200 && s.mo.speed < 200 && s.mo.speed > 150, "the engine out: W drives nothing, it rolls on");
	Expect(InputOf(BTN_FORWARD, true, false, true).stalled && !InputOf(BTN_FORWARD, true, false).stalled, "InputOf carries it, off unless asked");
	Body u;
	float top = 0;
	bool deployed = true, stalled = false;
	Unpack(Pack(9, b, 465, false, true), u, top, deployed, &stalled);
	Expect(stalled && !deployed, "the wire carries it (WIRE_STALLED)");
	Unpack(Pack(9, b, 465, false), u, top, deployed, &stalled);
	Expect(!stalled, "and not when it is not");
	// the driver's client: the server's word that its engine is out holds his own steps too
	Predictor p;
	Body base = b;
	p.Server(0, base, 465, false, true);
	Map cm;
	p.Reconcile(t, cm);
	const float before = p.Now().mo.speed;
	p.Run(t, cm, TagNext(0), 50, BTN_FORWARD);
	Expect(p.Now().mo.speed < before, "his client, told the engine is out, does not drive it on W either");
}

static void TestWire()
{
	Body b;
	b.origin = Make(1234.567f, -4321.25f, 96.03125f);
	b.yaw = 271.337f;
	b.pitch = 12.3456f;
	b.roll = -7.891f;
	b.toPitch = 14.0f;
	b.toRoll = -8.5f;
	b.mo.speed = -123.456f;
	b.mo.steer = 29.99f;
	b.fall = -812.3f;
	b.ground[0] = 100, b.ground[1] = 99.5f, b.ground[2] = 60.2f, b.ground[3] = 130.9f;
	b.grounded = false;
	const Wire w = Pack(4711, b, 465.25f, true);
	Body back;
	float top = 0;
	bool deployed = false;
	Unpack(w, back, top, deployed);
	Expect(w.tag == 4711 && Same(b, back) && !back.grounded, "a body comes off the wire the same");
	Expect(back.origin.x == b.origin.x && back.origin.z == b.origin.z && back.yaw == b.yaw && back.mo.speed == b.mo.speed, "its place, heading and speed whole");
	Expect(fabsf(top - 465.25f) < 0.07f && deployed, "with the top speed and the deployed flag");
	Expect(fabsf(back.ground[2] - 60.2f) < 0.07f && fabsf(back.toPitch - 14.0f) < 0.006f && fabsf(back.fall - b.fall) < 0.13f, "and the ground, the tilt it eases to and the fall, rounded");
	Body other = b;
	other.origin.x += 0.5f;
	Expect(!Same(b, other), "half a unit apart is not the same");
	other = b;
	other.yaw += 0.1f;
	Expect(!Same(b, other), "nor a tenth of a degree");
	other = b;
	other.yaw = Mod360(b.yaw + 360.0f);
	Expect(Same(b, other), "a whole turn round is");
	Expect(ToShort(1e9f) == 32767 && ToShort(-1e9f) == -32767 && ToShort(2.5f) == 3 && ToShort(-2.5f) == -3, "a short is kept within a short, rounded");

	Input in = InputOf(BTN_FORWARD | BTN_MOVELEFT, true, false);
	Expect(in.push == 1 && in.turn == 1 && !in.brake, "W and A: ahead and left");
	in = InputOf(BTN_BACK | BTN_MOVERIGHT | BTN_JUMP, true, false);
	Expect(in.push == -1 && in.turn == -1 && in.brake, "S, D and jump: back, right, braked");
	in = InputOf(BTN_FORWARD | BTN_BACK | BTN_MOVELEFT | BTN_MOVERIGHT, true, false);
	Expect(in.push == 0 && in.turn == 0, "both ways at once is neither");
	in = InputOf(BTN_FORWARD, false, false);
	Expect(in.push == 1 && in.brake, "with nobody at the wheel it brakes");
	in = InputOf(BTN_FORWARD | BTN_MOVELEFT, true, true);
	Expect(in.push == 0 && in.turn == 0 && in.brake, "deployed it stands");

	Expect(TagNext(0) == 1 && TagNext(1) == 2 && TagNext(TAG_MAX) == 1, "the tags run 1 to 32767 and round");
	Expect(TagAhead(5, 3) == 2 && TagAhead(2, TAG_MAX - 1) == 3 && TagAhead(7, 7) == 0, "how far one is after another, across the wrap");
	bool ok = true;
	for (int tag = 1; tag <= TAG_MAX; tag++)
	{
		// delta.lst sends the field as 16 signed bits of eighths
		const int sent = (int)(TagToCmd(tag) * 8.0f);
		ok = ok && sent == tag && sent <= 32767 && TagOfCmd(sent / 8.0f) == tag;
	}
	Expect(ok, "every tag crosses the command's field (16 bits of eighths) whole");
	Expect(TagOfCmd(0) == 0 && TagOfCmd(-3.0f) == 0 && TagOfCmd(5000.0f) == 0, "nothing, and what no tag is, read as no tag");
}

// ---- the driver's client and the server --------------------------------------------------------------------------------------------

// A server, a client and the wait between them. The client makes a command a frame; the server gets it `up` frames later and steps;
// its word about the last command it stepped reaches the client `down` frames after that.
struct Link
{
	const Type& t;
	float top;
	ServerMap serverMap;
	Map clientMap;
	Body server;
	Predictor pred;
	int up, down;
	struct Sent
	{
		int frame, tag, ms, parts, buttons;
	};
	struct Word
	{
		int frame;
		Wire w;
		unsigned dead; // the sentries gone, as the same packet has it
	};
	std::vector<Sent> toServer;
	std::vector<Word> toClient;
	int frame = 0, serverTag = 0;
	int dropTag = -1;       // a command the server never gets
	bool deployed = false;
	float worstStep = 0;    // the farthest the shown place went in one frame beyond what its speed allows
	Shown last;
	bool haveLast = false;

	Link(int type, int up_, int down_, V3 at, float yaw) : t(TypeOf(type)), top(WireTop(TypeTop(TypeOf(type)))), up(up_), down(down_)
	{
		Place(t, serverMap, server, at, yaw);
		serverMap.body = &server;
		clientMap.client = true;
		Say();
	}
	void Say() { toClient.push_back({frame + down, Pack(serverTag, server, top, deployed), serverMap.dead}); }
	// he has just sat down: a moment with no key, in which the server's first word arrives
	void Seated()
	{
		for (int i = 0; i < 100; i++)
			Frame(0, 10);
	}
	// one frame: the client's command with these keys, `ms` long (run in `parts` halves when the engine splits it)
	void Frame(int buttons, int ms, int parts = 1)
	{
		frame++;
		// the server: the commands that have arrived, then its word
		bool stepped = false;
		while (!toServer.empty() && toServer.front().frame <= frame)
		{
			const Sent s = toServer.front();
			toServer.erase(toServer.begin());
			if (s.tag == dropTag)
				continue;
			if (serverMap.shove != 0)
			{
				server.mo.speed += serverMap.shove;
				serverMap.shove = 0;
			}
			for (int i = 0; i < s.parts; i++)
				DriveStep(t, serverMap, server, InputOf(s.buttons, true, deployed), top, s.ms * 0.001f);
			serverTag = s.tag;
			stepped = true;
		}
		if (stepped || frame % 10 == 0)
			Say();
		// the client: the server's words that have arrived, then its own command at once
		while (!toClient.empty() && toClient.front().frame <= frame)
		{
			Body b;
			float wtop;
			bool wdep;
			Unpack(toClient.front().w, b, wtop, wdep);
			pred.Server(toClient.front().w.tag, b, wtop, wdep);
			clientMap.dead = toClient.front().dead;
			pred.Reconcile(t, clientMap);
			toClient.erase(toClient.begin());
		}
		const int tag = pred.NextTag();
		for (int i = 0; i < parts; i++)
			pred.Run(t, clientMap, tag, ms, buttons);
		toServer.push_back({frame + up, tag, ms, parts, buttons});
		const float dt = ms * parts * 0.001f;
		pred.Ease(dt);
		const Shown s = pred.Show();
		if (haveLast && pred.Based())
		{
			// over the ground: no farther than its speed (the faster of the two frames'), with a little for the correction's easing
			const float allowed = Max(fabsf(s.speed), fabsf(last.speed)) * dt * 1.02f + 0.05f;
			const float went = Len(Make(s.origin.x - last.origin.x, s.origin.y - last.origin.y, 0));
			worstStep = Max(worstStep, went - allowed);
		}
		last = s;
		haveLast = pred.Based();
	}
};

static void TestPrediction()
{
	// no wait, a little, a lot: while the two agree the client is never corrected
	const int waits[4][2] = {{0, 0}, {3, 3}, {12, 9}, {40, 35}};
	for (int type = TYPE_NONE + 1; type < TYPE_COUNT; type++)
	{
		if (TypeOf(type).drive == DRIVE_AIR)
			continue; // the helicopter: h9_heli_move.h flies it (heli_test.cpp)
		for (int k = 0; k < 4; k++)
		{
			Link l(type, waits[k][0], waits[k][1], Make(0, 0, 0), 0);
			for (int i = 0; i < 100; i++)
				l.Frame(0, 10); // seated: the server's first word arrives
			const V3 start = l.pred.Now().origin;
			const V3 serverStart = l.server.origin;
			// the first frame of W: his own screen moves at once, whatever the wait
			l.Frame(BTN_FORWARD, 10);
			l.Frame(BTN_FORWARD, 10);
			char what[200];
			snprintf(what, sizeof(what), "%s, %d frames up and %d down: W moves the vehicle on his screen in the same frame", l.t.title, waits[k][0], waits[k][1]);
			Expect(l.pred.Now().mo.speed > 0 && l.pred.Now().origin.x > start.x, what);
			if (waits[k][0] > 2)
			{
				snprintf(what, sizeof(what), "%s, %d up: while the server has not yet heard of it", l.t.title, waits[k][0]);
				Expect(l.server.mo.speed == 0 && l.server.origin.x == serverStart.x, what);
			}
			for (int i = 0; i < 3000; i++)
				l.Frame(Keys(i, type), Msec(i));
			snprintf(what, sizeof(what), "%s, %d up %d down: 3000 commands into walls and round, and the server never had to correct it (%d)", l.t.title,
				waits[k][0], waits[k][1], l.pred.Corrections());
			Expect(l.pred.Corrections() == 0 && l.pred.Runs() > 3000, what);
			snprintf(what, sizeof(what), "%s, %d up: it waits on as many commands as the way there and back takes (%d)", l.t.title, waits[k][0], l.pred.Waiting());
			Expect(l.pred.Waiting() >= waits[k][0] + waits[k][1] - 1 && l.pred.Waiting() <= waits[k][0] + waits[k][1] + 1, what);
			// let go and let the wait run out: the two are one
			for (int i = 0; i < 400; i++)
				l.Frame(0, 10);
			snprintf(what, sizeof(what), "%s, %d up: at rest the client's body is the server's", l.t.title, waits[k][0]);
			Expect(Same(l.pred.Now(), l.server) && l.pred.Now().mo.speed == 0, what);
			snprintf(what, sizeof(what), "%s, %d up: what was shown never went farther in a frame than its speed (%.3f over)", l.t.title, waits[k][0], l.worstStep);
			Expect(l.worstStep < 0.05f, what);
		}
	}
}

// Enemy sentries in the way (mp.dll change 161, client.dll item 341): who goes through one, what it costs, and that the driver's client
// goes through it at once and is never corrected, though it hears of the sentry's end a wait later.
static void TestSentries()
{
	const struct { int type; float speed; bool through; } rows[] = {
		{TYPE_TANK, 110, true}, {TYPE_TANK, 90, false}, {TYPE_TANK, 400, true}, {TYPE_TRUCK, 220, true}, {TYPE_TRUCK, 180, false},
		{TYPE_APC, 400, true}, {TYPE_APC, 150, false}, {TYPE_BUGGY, 600, false}, {TYPE_BUGGY, 150, false},
	};
	for (const auto& r : rows)
		for (float across = -60; across <= 60; across += 20)
		{
			const Type& t = TypeOf(r.type);
			Map m;
			const float front = t.length / 2;
			m.sentries.push_back(Make(front + 60, across, 0));
			Body b;
			Place(t, m, b, Make(0, 0, 0), 0);
			b.mo.speed = r.speed;
			if (fabsf(across) > t.width / 2 + 10)
				continue;
			float least = r.speed;
			for (int i = 0; i < 200 && b.origin.x < 60 + front + t.length; i++)
			{
				b.mo.speed = b.mo.speed > 0 && m.ran == 0 ? r.speed : b.mo.speed; // held until it meets it
				DriveStep(t, m, b, InputOf(BTN_FORWARD, true, false), WireTop(TypeTop(t)), 0.01f);
				if (b.mo.speed < least)
					least = b.mo.speed;
				if (!r.through && m.struck)
					break;
			}
			char what[128];
			snprintf(what, sizeof(what), "%s at %.0f, sentry %.0f across: %s", t.title, r.speed, across, r.through ? "goes through" : "does not go through");
			Expect(r.through ? m.ran == 1 && m.struck == 0 && b.origin.x > 100 : m.ran == 0, what);
			if (r.through)
				Expect(fabsf(least - r.speed * SentryKeep(t.mass)) < 12, "it costs its share of the speed, once");
		}
	// the driver's client, two sentries one behind the other and one at a corner, over a wait
	for (int type : {TYPE_TANK, TYPE_TRUCK, TYPE_APC})
		for (int wait = 0; wait <= 12; wait += 4)
		{
			Link k(type, wait, wait, Make(-300, 300, 0), 0);
			for (Map* m : {(Map*)&k.serverMap, &k.clientMap})
			{
				m->sentries.push_back(Make(500, 310, 0));
				m->sentries.push_back(Make(1100, 280, 0));
				m->sentries.push_back(Make(1500, 300 + TypeOf(type).width / 2, 0));
			}
			k.Seated();
			const int was = k.pred.Corrections();
			for (int i = 0; i < 900 && k.server.origin.x < 1900; i++)
				k.Frame(BTN_FORWARD, Msec(i));
			for (int i = 0; i < 60; i++)
				k.Frame(0, 10);
			char what[128];
			snprintf(what, sizeof(what), "%s, wait %d: %d run over, %d corrections, at x %.0f", TypeOf(type).title, wait, k.serverMap.ran, k.pred.Corrections() - was, k.server.origin.x);
			Expect(k.serverMap.ran >= 2 && k.pred.Corrections() == was, what);
		}
}

static Other BagLine(int k, float x, float y, float yaw)
{
	const float angles[3] = {0, yaw, 0}, foot[3] = {64, 18, 44};
	Other o;
	BuildingOther(Make(x, y, 0), angles, foot, 16 + k, o);
	return o;
}
// Enemy sandbag lines in the way (mp.dll change 167): a tank's alone, square on, at a slant and by a corner; and no correction for the driver
static void TestSandbags()
{
	const struct { int type; float speed; bool through; } rows[] = {{TYPE_TANK, 110, true}, {TYPE_TANK, 90, false}, {TYPE_TANK, 400, true}, {TYPE_TRUCK, 400, false}, {TYPE_APC, 400, false}, {TYPE_BUGGY, 600, false}};
	for (const auto& r : rows)
		for (float yaw : {90.0f, 60.0f, 20.0f})
			for (float across : {0.0f, 50.0f})
			{
				const Type& t = TypeOf(r.type);
				Map m;
				m.bags.push_back(BagLine(0, t.length / 2 + 110, across, yaw));
				Body b;
				Place(t, m, b, Make(0, 0, 0), 0);
				b.mo.speed = r.speed;
				float least = r.speed;
				for (int i = 0; i < 300 && b.origin.x < t.length + 300; i++)
				{
					b.mo.speed = m.ran == 0 && m.struck == 0 ? r.speed : b.mo.speed;
					DriveStep(t, m, b, InputOf(BTN_FORWARD, true, false), WireTop(TypeTop(t)), 0.01f);
					if (b.mo.speed < least)
						least = b.mo.speed;
					if (!r.through && m.struck)
						break;
				}
				char what[128];
				snprintf(what, sizeof(what), "%s at %.0f, sandbags at %.0f degrees, %.0f across: %s (ran %d struck %d x %.0f)", t.title, r.speed, yaw, across, r.through ? "goes through" : "is stopped", m.ran, m.struck, b.origin.x);
				Expect(r.through ? m.ran == 1 && m.struck == 0 && b.origin.x > t.length : m.ran == 0 && m.struck > 0, what);
				if (r.through)
					Expect(fabsf(least - r.speed * SentryKeep(t.mass)) < 12, "it costs its share of the speed, once");
			}
	for (int wait = 0; wait <= 24; wait += 4)
	{
		Link k(TYPE_TANK, wait, wait, Make(-300, 300, 0), 0);
		for (Map* m : {(Map*)&k.serverMap, &k.clientMap})
		{
			m->bags.push_back(BagLine(0, 500, 310, 90));
			m->bags.push_back(BagLine(1, 1100, 280, 40));
			m->bags.push_back(BagLine(2, 1500, 300 + TypeOf(TYPE_TANK).width / 2, 75));
		}
		k.Seated();
		const int was = k.pred.Corrections();
		for (int i = 0; i < 900 && k.server.origin.x < 1900; i++)
			k.Frame(BTN_FORWARD, Msec(i));
		for (int i = 0; i < 60; i++)
			k.Frame(0, 10);
		char what[128];
		snprintf(what, sizeof(what), "a tank over sandbags, wait %d: %d run over, %d corrections, at x %.0f", wait, k.serverMap.ran, k.pred.Corrections() - was, k.server.origin.x);
		Expect(k.serverMap.ran >= 2 && k.pred.Corrections() == was, what);
	}
}

static void TestReconcile()
{
	// another vehicle rams it: the server's body is shoved, which no client foresees
	{
		Link l(TYPE_TANK, 6, 6, Make(0, 0, 0), 0);
		l.Seated();
		for (int i = 0; i < 300; i++)
			l.Frame(BTN_FORWARD, 10);
		Expect(l.pred.Corrections() == 0 && l.pred.Now().mo.speed > 200, "under way, agreed");
		l.serverMap.shove = -260;
		int frames = 0;
		while (l.pred.Corrections() == 0 && frames < 100)
			l.Frame(BTN_FORWARD, 10), frames++;
		char what[160];
		snprintf(what, sizeof(what), "a shove on the server is corrected when its word arrives, the way there and back later (%d frames, %d)", frames, l.pred.Corrections());
		Expect(l.pred.Corrections() == 1 && frames >= 6 && frames <= 14, what);
		// the body is the server's word with the commands since stepped again: where the server will be once it has run them
		const Body corrected = l.pred.Now();
		const Shown shown = l.pred.Show();
		const float apart = Len(Sub(corrected.origin, shown.origin));
		Expect(apart > 5, "the corrected body is some way from what was shown");
		// the same commands on the server give the corrected body: step the client's queue through
		for (int i = 0; i < 40; i++)
			l.Frame(BTN_FORWARD, 10);
		Expect(l.pred.Corrections() == 1, "one shove, one correction: after it the two agree again");
		for (int i = 0; i < 300; i++)
			l.Frame(0, 10);
		Expect(Same(l.pred.Now(), l.server), "and they come to rest as one");
		Expect(Len(Sub(l.pred.Show().origin, l.pred.Now().origin)) < 0.01f, "with nothing left of the correction in what is shown");
		Expect(l.worstStep < 0.05f, "through all of it the shown place never went farther in a frame than its speed");
	}
	// the easing: a tenth of a second halves it and more, half a second ends it
	{
		const Type& t = TypeOf(TYPE_APC);
		Map m;
		Predictor p;
		Body b;
		Place(t, m, b, Make(0, 0, 0), 0);
		p.Server(0, b, TypeTop(t), false);
		p.Reconcile(t, m);
		Expect(p.Based() && Bits(p.Now(), b) && p.Corrections() == 0, "the server's first word is where it starts, with nothing to ease");
		Body moved = b;
		moved.origin = Make(40, 30, 0);
		moved.yaw = 20;
		p.Server(0, moved, TypeTop(t), false);
		Expect(p.Reconcile(t, m) && p.Corrections() == 1, "a word that differs is a correction");
		Expect(Len(Sub(p.Show().origin, b.origin)) < 0.001f && fabsf(AngleDiff(p.Show().yaw, 0)) < 0.001f, "shown, it has not moved yet");
		Expect(Bits(p.Now(), moved), "the body is the server's at once");
		p.Ease(0.1f);
		const float left = Len(Sub(p.Show().origin, moved.origin));
		Expect(left > 10 && left < 25, "a tenth of a second on, most of the way");
		for (int i = 0; i < 50; i++)
			p.Ease(0.01f);
		Expect(Len(Sub(p.Show().origin, moved.origin)) < 0.2f && fabsf(AngleDiff(p.Show().yaw, 20)) < 0.1f, "half a second on, there");
		// a teleport is not eased
		Body far = moved;
		far.origin = Make(5000, 0, 0);
		p.Server(0, far, TypeTop(t), false);
		p.Reconcile(t, m);
		Expect(Len(Sub(p.Show().origin, far.origin)) < 0.001f, "a teleport is shown at once");
		p.Ease(0);
		p.Ease(-1);
		Expect(Len(Sub(p.Show().origin, far.origin)) < 0.001f, "no time, or time backwards, eases nothing");
	}
	// a command the server never gets
	{
		Link l(TYPE_TRUCK, 5, 5, Make(0, 0, 0), 0);
		l.Seated();
		for (int i = 0; i < 200; i++)
			l.Frame(BTN_FORWARD | (i > 100 ? BTN_MOVELEFT : 0), 12);
		l.dropTag = l.toServer.back().tag;
		for (int i = 0; i < 100; i++)
			l.Frame(BTN_FORWARD | BTN_MOVELEFT, 12);
		Expect(l.pred.Corrections() >= 1 && l.pred.Corrections() <= 2, "a lost command is corrected");
		for (int i = 0; i < 400; i++)
			l.Frame(0, 12);
		Expect(Same(l.pred.Now(), l.server), "and the two end as one");
		Expect(l.worstStep < 0.05f, "with no jump shown");
	}
	// the server holds it (deployed) while the client still drives: its word says so, and the client stands too
	{
		Link l(TYPE_APC, 4, 4, Make(0, 0, 0), 0);
		l.Seated();
		for (int i = 0; i < 150; i++)
			l.Frame(BTN_FORWARD, 10);
		l.deployed = true;
		l.server.mo.speed = 0;
		for (int i = 0; i < 200; i++)
			l.Frame(BTN_FORWARD, 10);
		Expect(l.pred.Deployed() && l.pred.Now().mo.speed == 0 && Same(l.pred.Now(), l.server), "deployed by the server, it stands on his screen too");
		const int corrections = l.pred.Corrections();
		for (int i = 0; i < 100; i++)
			l.Frame(BTN_FORWARD, 10);
		Expect(l.pred.Corrections() == corrections, "and is not corrected again while it stands");
		Expect(l.worstStep < 0.05f, "with no jump shown");
	}
	// a long command runs in halves, on both
	{
		Link l(TYPE_TANK, 3, 3, Make(0, 0, 0), 0);
		for (int i = 0; i < 20; i++)
			l.Frame(0, 10);
		for (int i = 0; i < 300; i++)
			l.Frame(Keys(i, 5), i % 7 == 0 ? 40 : 15, i % 7 == 0 ? 2 : (i % 31 == 0 ? 4 : 1));
		Expect(l.pred.Corrections() == 0, "commands run in halves are the same commands on both");
		// and after a shove the halves are stepped again as halves
		l.serverMap.shove = 150;
		for (int i = 0; i < 200; i++)
			l.Frame(BTN_FORWARD, i % 5 == 0 ? 30 : 15, i % 5 == 0 ? 2 : 1);
		Expect(l.pred.Corrections() == 1, "a correction steps the halves again as they were");
		for (int i = 0; i < 300; i++)
			l.Frame(0, 10);
		Expect(Same(l.pred.Now(), l.server), "and ends as one");
	}
	// the tag's wrap
	{
		Link l(TYPE_TRUCK, 7, 7, Make(0, 0, 0), 0);
		for (int i = 0; i < TAG_MAX - 150; i++)
			l.pred.NextTag();
		for (int i = 0; i < 20; i++)
			l.Frame(0, 10);
		for (int i = 0; i < 400; i++)
			l.Frame(Keys(i, 2), 10);
		Expect(l.pred.Corrections() == 0 && l.serverTag < 400, "across the tag's wrap nothing is corrected");
		l.serverMap.shove = 200;
		for (int i = 0; i < 400; i++)
			l.Frame(0, 10);
		Expect(l.pred.Corrections() == 1 && Same(l.pred.Now(), l.server), "and a correction there works as anywhere");
	}
	// a stale word, a word for a tag it never had, a wait longer than the ring
	{
		const Type& t = TypeOf(TYPE_TANK);
		Map m;
		Predictor p;
		Body b;
		Place(t, m, b, Make(0, 0, 0), 0);
		p.Server(0, b, 465, false);
		std::vector<Body> after(1, b);
		for (int i = 1; i <= 50; i++)
		{
			const int tag = p.NextTag();
			p.Run(t, m, tag, 10, BTN_FORWARD);
			after.push_back(p.Now());
		}
		p.Server(30, after[30], 465, false);
		Expect(!p.Reconcile(t, m), "the server's word for command 30 is what it had");
		Body wrong = after[20];
		wrong.origin.y += 50;
		p.Server(20, wrong, 465, false);
		Expect(!p.Reconcile(t, m) && Bits(p.Now(), after[50]), "a word older than one already taken is left alone");
		Expect(p.Waiting() == 20, "it waits on the commands after 30");
		// a word for a newer command with another body: the later ones are stepped again from it
		Body shifted = after[40];
		shifted.origin.y += 10;
		p.Server(40, shifted, 465, false);
		Expect(p.Reconcile(t, m), "a differing word for command 40 corrects");
		Expect(fabsf(p.Now().origin.y - (after[50].origin.y + 10)) < 0.01f && fabsf(p.Now().origin.x - after[50].origin.x) < 0.01f,
			"the ten commands after it stepped again from the server's body");
		// a tag from nowhere near: the server's body as it is, and the next command goes on from it
		Body elsewhere = b;
		elsewhere.origin = Make(100, 100, 0);
		p.Server(9000, elsewhere, 465, false);
		Expect(p.Reconcile(t, m) && Bits(p.Now(), elsewhere), "a word for a tag it never had: the server's body as it is");
		p.Run(t, m, p.NextTag(), 10, BTN_FORWARD);
		Expect(p.Now().mo.speed > 0 && p.Now().origin.y == 100, "and it drives on from there");
		// nothing before the server's first word
		Predictor q;
		q.Run(t, m, q.NextTag(), 10, BTN_FORWARD);
		Expect(!q.Based() && q.Runs() == 0, "before the server's first word nothing is predicted");
		q.Server(0, b, 465, false);
		q.Run(t, m, q.NextTag(), 10, BTN_FORWARD);
		Expect(q.Based() && q.Runs() == 1 && q.Now().mo.speed > 0, "from it on, at once");
		const int tag = q.NextTag();
		q.Reset();
		Expect(!q.Based() && q.NextTag() == TagNext(tag), "a new seat starts clean, and the tags go on");
		q.Run(t, m, 0, 10, BTN_FORWARD);
		q.Run(t, m, 5, 0, BTN_FORWARD);
		Expect(q.Runs() == 0, "a command with no tag or no time is not run");
	}
}

// ---- another's vehicle, and the turret ---------------------------------------------------------------------------------------------

static void TestTrack()
{
	Track tr;
	V3 o;
	float a[3];
	Expect(!tr.Read(1.0, o, a), "nothing arrived, nothing to draw");
	// a vehicle at 400 a second turning 40 degrees a second, its packets at uneven times
	const double times[10] = {1.000, 1.021, 1.035, 1.062, 1.080, 1.095, 1.121, 1.140, 1.158, 1.181};
	double shownAt = 0;
	float worst = 0;
	int reads = 0;
	int next = 0;
	for (double now = 1.0; now < 1.25; now += 0.004)
	{
		while (next < 10 && times[next] <= now)
		{
			const float ang[3] = {0, (float)(350 + (times[next] - 1.0) * 40 * 3), 0}; // through 360
			tr.Put(times[next], Make((float)((times[next] - 1.0) * 400), 0, 0), ang);
			tr.Put(times[next], Make(999, 999, 999), ang); // the same packet again adds nothing
			next++;
		}
		shownAt = now - 0.06;
		if (shownAt < times[0] || shownAt > times[next - 1] || !tr.Read(shownAt, o, a))
			continue;
		reads++;
		worst = Max(worst, fabsf(o.x - (float)((shownAt - 1.0) * 400)));
		worst = Max(worst, fabsf(AngleDiff(a[1], (float)(350 + (shownAt - 1.0) * 120))) * 10);
	}
	Expect(reads > 30 && worst < 0.01f, "read back a little late, it is where it was at that time, evenly, whatever the packets' beat");
	tr.Read(0.5, o, a);
	Expect(fabsf(o.x - (float)((times[0] - 1.0) * 400)) < 0.01f, "before all it keeps: the oldest");
	tr.Read(9.0, o, a);
	Expect(fabsf(o.x - (float)((times[9] - 1.0) * 400)) < 0.01f, "after all it has: the newest, held");
	const float zero[3] = {0, 0, 0};
	tr.Put(1.2, Make(5000, 0, 0), zero);
	tr.Read(1.19, o, a);
	Expect(tr.n == 1 && o.x == 5000, "a teleport starts over: nothing is drawn in between");
	tr.Put(0.5, Make(5000, 0, 0), zero);
	Expect(tr.n == 1 && tr.Newest() == 0.5, "so does time gone backwards (a new map)");
	// a host's own game has a packet for every frame of his: a tenth of a second back is among those it keeps
	tr.Reset();
	for (int i = 0; i < 100; i++)
		tr.Put(2.0 + i * 0.004, Make(i * 1.6f, 0, 0), zero);
	tr.Read(2.0 + 99 * 0.004 - 0.1, o, a);
	Expect(fabsf(o.x - 74 * 1.6f) < 0.01f, "250 packets a second: still a tenth of a second behind");
	tr.Read(2.0, o, a);
	Expect(tr.n == TRACK_KEEP && fabsf(o.x - (100 - TRACK_KEEP) * 1.6f) < 0.01f, "the oldest give way");
}

static void TestTurret()
{
	const Type& t = TypeOf(TYPE_TANK);
	Turret shown, server;
	// he looks 90 degrees left: on his screen the turret starts at once, at its rate; the server's starts 150 ms later
	float worstApart = 0;
	bool early = false;
	for (int i = 0; i < 400; i++)
	{
		const float dt = 0.01f;
		if (i >= 15)
			TurretStep(server, 90, 10, t.traverse, t.elevate, t.gunMin, t.gunMax, dt);
		TurretFollow(t, shown, server, 90, 10, dt);
		if (i == 10)
			early = shown.yaw > 3 && server.yaw == 0;
		worstApart = Max(worstApart, fabsf(AngleDiff(shown.yaw, server.yaw)));
	}
	Expect(early, "on its layer's screen the turret turns at once");
	Expect(fabsf(shown.yaw - 90) < 0.01f && fabsf(shown.pitch - 10) < 0.01f && fabsf(server.yaw - 90) < 0.01f, "and both arrive at the aim");
	Expect(worstApart <= t.traverse * 0.15f + 0.5f, "a ping apart on the way, no more");
	// the server's turret is held (the gun's limit differs, a hit): the shown one stays within its slack of it
	Turret stuck;
	stuck.yaw = 10;
	shown = stuck;
	for (int i = 0; i < 500; i++)
		TurretFollow(t, shown, stuck, 170, 0, 0.01f);
	Expect(fabsf(AngleDiff(shown.yaw, 10)) <= t.traverse * 0.3f + 3 + 0.01f && shown.yaw > 10, "it never parts from the server's by more than its slack");
	shown.yaw = -170;
	stuck.yaw = 175;
	TurretFollow(t, shown, stuck, -170, 0, 0.01f);
	Expect(fabsf(AngleDiff(shown.yaw, -170)) < 0.01f, "across the back (180) the two are near, and nothing is pulled");
	for (int type = TYPE_NONE + 1; type < TYPE_COUNT; type++)
	{
		if (TypeOf(type).drive == DRIVE_AIR)
			continue; // the helicopter: h9_heli_move.h flies it (heli_test.cpp)
		Turret s, v;
		for (int i = 0; i < 1000; i++)
			TurretFollow(TypeOf(type), s, v, 0, 80, 0.01f);
		Expect(s.pitch <= TypeOf(type).gunMax + 0.001f && s.pitch <= v.pitch + TypeOf(type).elevate * 0.3f + 2 + 0.001f, "the gun shown keeps to its limit and its slack");
	}
}

int main()
{
	TestSameStep();
	TestWalls();
	TestHulls();
	TestSurfaces();
	TestProps();
	TestWire();
	TestEngineOut();
	TestTracks();
	TestPrediction();
	TestReconcile();
	TestSentries();
	TestSandbags();
	TestTrack();
	TestTurret();
	printf("%s: %d checks, %d failed\n", g_failed ? "FAIL" : "PASS", g_checks, g_failed);
	return g_failed;
}
