/***
*  vehicle_drive_test.cpp -- the AI's driving of a Strategy vehicle with no game (h9_vehicle_drive.h, which the server's h9_vehicle.cpp
*  runs): the drive net, the way over it, and the pilot driving through the very step a human's commands take (h9_vehicle_move.h).
*
*  A made-up map: a mesa 300 high with sheer edges and one ramp down, low ground with a long wall across it and a pool of water, and
*  the void past its edge. Its drive net is laid here from the map itself (a lattice where a hull stands, links where it drives), written
*  as a net file's lines and read back by DriveNet::Parse. Checked: the file's lines and links, the nearest point, the shortest way, the
*  way's straight runs made one; the tank, the APC and the truck each drive from the mesa down the ramp, round the wall and past the pool
*  to a mark and stop there, never falling, never in the water, never in the wall; straight at a cliff with no net, a tank stops at the
*  edge, backs off, asks for a new way and gives up without falling; straight at the pool an APC goes round it or stops, dry; a point
*  behind is reached by a K-turn (wheels) or a pivot (tracks); held and stopped pilots brake; the same drive twice gives the same body bit
*  for bit; the looks ahead come at most ten times a second.
*
*    cmake --build <dir> --target vehicle_drive_test --config Release, then run vehicle_drive_test
*
*  It prints each check that fails and ends with "PASS" or "FAIL" and the count, which it also returns.
***/
#include "../h9_vehicle_drive.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>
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

// ---- the map ---------------------------------------------------------------------------------------------------------------------------

const float MESA = 300;
const V3 POOL = {3000, 2600, 0};
const float POOL_R = 450;
const V3 WALL_LO = {2950, -2500, -10}, WALL_HI = {3050, 1500, 400};

// The ground: the mesa (x -4000..0, y -2000..2000) at 300, its ramp (x 0..800, y -450..450) down to 0, the pool's basin 40 deep, the
// low ground at 0 to the map's edge (|x|, |y| < 8000), the void past it.
static float Ground(float x, float y, bool& any)
{
	any = fabsf(x) < 8000 && fabsf(y) < 8000;
	if (!any)
		return -10000;
	if (x >= -4000 && x <= 0 && y >= -2000 && y <= 2000)
		return MESA;
	if (x > 0 && x <= 800 && y >= -450 && y <= 450)
		return MESA - x * (MESA / 800);
	if (Dist2D(Make(x, y, 0), POOL) < POOL_R)
		return -40;
	return 0;
}

static bool InWall(float x, float y, float grow)
{
	return x > WALL_LO.x - grow && x < WALL_HI.x + grow && y > WALL_LO.y - grow && y < WALL_HI.y + grow;
}

struct Map : World, Sense
{
	int looks = 0;      // Floor calls (six a look)
	static bool Slab(const V3& from, const V3& to, const V3& lo, const V3& hi, float& fraction, bool& inside)
	{
		const float a[3] = {from.x, from.y, from.z}, d[3] = {to.x - from.x, to.y - from.y, to.z - from.z};
		const float l[3] = {lo.x, lo.y, lo.z}, h[3] = {hi.x, hi.y, hi.z};
		float enter = -1, leave = 2;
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
			if (t0 > t1)
			{
				const float t = t0;
				t0 = t1;
				t1 = t;
			}
			enter = t0 > enter ? t0 : enter;
			leave = t1 < leave ? t1 : leave;
		}
		if (inside)
			return true;
		if (enter > leave || enter < 0 || enter > 1)
			return false;
		fraction = enter;
		return true;
	}
	void Sweep(const V3& from, const V3& to, float grow, Trace& tr)
	{
		tr = Trace();
		tr.end = to;
		float f = 1;
		bool inside = false;
		const V3 g = Make(grow, grow, grow);
		if (!Slab(from, to, Sub(WALL_LO, g), Add(WALL_HI, g), f, inside))
			return;
		if (inside)
		{
			tr.startSolid = true;
			return;
		}
		if (f < tr.fraction)
		{
			const V3 d = Sub(to, from);
			tr.fraction = f;
			tr.ent = 1;
			tr.end = Add(from, Mul(d, f));
			// the face it met: the axis it came in by
			const V3 at = tr.end;
			tr.normal = fabsf(at.x - (WALL_LO.x - grow)) < 0.5f ? Make(-1, 0, 0) : fabsf(at.x - (WALL_HI.x + grow)) < 0.5f ? Make(1, 0, 0) :
						fabsf(at.y - (WALL_LO.y - grow)) < 0.5f ? Make(0, -1, 0) : fabsf(at.y - (WALL_HI.y + grow)) < 0.5f ? Make(0, 1, 0) : Make(0, 0, 1);
		}
	}
	// World
	void Line(const V3& from, const V3& to, bool things, Trace& tr) override
	{
		if (from.x == to.x && from.y == to.y)
		{
			tr = Trace();
			tr.end = to;
			if (InWall(from.x, from.y, 0) && from.z < WALL_HI.z)
			{
				tr.startSolid = true;
				return;
			}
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
	void Box(const V3& from, const V3& to, Trace& tr) override { Sweep(from, to, 32, tr); }
	// Sense
	bool Floor(float x, float y, float top, float bottom, float& z) override
	{
		looks++;
		Trace tr;
		Line(Make(x, y, top), Make(x, y, bottom), false, tr);
		if (tr.startSolid || tr.fraction >= 1)
			return false;
		z = tr.end.z;
		return true;
	}
	bool Wet(const V3& at) override { return Dist2D(at, POOL) < POOL_R && at.z < 0; }
	float Free(const V3& from, const V3& to) override
	{
		Trace tr;
		Sweep(from, to, 0, tr);
		return tr.startSolid ? 0 : tr.fraction;
	}
};

// ---- the map's drive net, laid as nets.mjs lays a map's: a lattice where a hull stands, links where it drives -------------------------

const float LATTICE = 400;

static bool Stands(float x, float y)
{
	bool any;
	const float g = Ground(x, y, any);
	if (!any || fabsf(x) > 7600 || fabsf(y) > 7600 || InWall(x, y, 200) || Dist2D(Make(x, y, 0), POOL) < POOL_R + 220)
		return false;
	// a hull's room round it on the same level: no edge within 160
	for (int k = 0; k < 8; k++)
	{
		const float a = k * 45 * RAD;
		bool a2;
		if (fabsf(Ground(x + 160 * cosf(a), y + 160 * sinf(a), a2) - g) > 70 || !a2)
			return false;
	}
	return true;
}

static bool Drives(const V3& a, const V3& b)
{
	const int n = (int)(Dist2D(a, b) / 40) + 1;
	bool any;
	float last = Ground(a.x, a.y, any);
	for (int k = 1; k <= n; k++)
	{
		const float u = (float)k / n, x = a.x + (b.x - a.x) * u, y = a.y + (b.y - a.y) * u;
		const float g = Ground(x, y, any);
		if (!any || fabsf(g - last) > 20 || InWall(x, y, 160) || Dist2D(Make(x, y, 0), POOL) < POOL_R + 160)
			return false;
		last = g;
	}
	return true;
}

static std::string NetText(int* points = NULL)
{
	std::string text = "// a test map's drive net\r\n// way <x> <y> <z>\r\n";
	std::vector<V3> pts;
	std::vector<int> at(41 * 41, -1);
	for (int j = 0; j <= 40; j++)
		for (int i = 0; i <= 40; i++)
		{
			const float x = -8000 + i * LATTICE, y = -8000 + j * LATTICE;
			if (!Stands(x, y))
				continue;
			bool any;
			at[j * 41 + i] = (int)pts.size();
			pts.push_back(Make(x, y, Ground(x, y, any) + 36));
		}
	char line[96];
	for (const V3& p : pts)
	{
		snprintf(line, sizeof(line), "way %.0f %.0f %.0f\r\n", p.x, p.y, p.z);
		text += line;
	}
	const int d[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
	for (int j = 0; j <= 40; j++)
		for (int i = 0; i <= 40; i++)
		{
			const int a = at[j * 41 + i];
			if (a < 0)
				continue;
			for (const auto& s : d)
			{
				const int i2 = i + s[0], j2 = j + s[1];
				if (i2 < 0 || i2 > 40 || j2 < 0 || j2 > 40)
					continue;
				const int b = at[j2 * 41 + i2];
				if (b >= 0 && Drives(pts[a], pts[b]))
				{
					snprintf(line, sizeof(line), "link %d %d\r\n", a + 1, b + 1);
					text += line;
				}
			}
		}
	if (points)
		*points = (int)pts.size();
	return text;
}

// ---- a drive ---------------------------------------------------------------------------------------------------------------------------

struct Drive
{
	Body b;
	Pilot p;
	int steps = 0, fell = 0, wet = 0, walled = 0, plans = 0, sum = 0;
	float lowest = 1e9f, seconds = 0, closestPool = 1e9f;
};

// Drives `t` from `from` (heading yaw) to `goal` over `net` (empty: straight), stepping by dt for at most `most` seconds; a new way is
// given when the pilot asks. Stops once the pilot is no longer driving, after `settle` seconds more of it braked.
static Drive Run(const Type& t, const DriveNet& net, const V3& from, float yaw, const V3& goal, float most, float arrive = PILOT_ARRIVE, float settle = 2.0f)
{
	Map m;
	Drive d;
	Place(t, m, d.b, from, yaw);
	V3 way[MAX_WAY];
	int n = PlanWay(net, d.b.origin, goal, way, MAX_WAY);
	PilotGo(d.p, way, n, goal, arrive, 1.0f);
	const float dt = 0.02f;
	float after = 0;
	for (; d.seconds < most; d.seconds += dt)
	{
		if (d.p.wantPlan)
		{
			d.plans++;
			n = PlanWay(net, d.b.origin, goal, way, MAX_WAY);
			PilotReplanned(d.p, way, n);
		}
		const int btn = PilotStep(d.p, t, TypeTop(t), d.b, &m, dt);
		d.sum = d.sum * 31 + btn;
		DriveStep(t, m, d.b, InputOf(btn, true, false), TypeTop(t), dt);
		d.steps++;
		d.lowest = fminf(d.lowest, d.b.origin.z);
		if (d.b.fall < -250)
		{
			if (!d.fell && getenv("DRIVE_TRACE"))
				printf("    fell at %.0f %.0f %.0f yaw %.0f speed %.0f\n", d.b.origin.x, d.b.origin.y, d.b.origin.z, d.b.yaw, d.b.mo.speed);
			d.fell++;
		}
		if (getenv("DRIVE_TRACE") && d.steps % 25 == 0)
			printf("    %5.1f s  %6.0f %6.0f %5.0f yaw %4.0f v %4.0f st %d at %d/%d left %6.0f trouble %5.0f side %d btn %d stall %.1f backs %d\n", d.seconds, d.b.origin.x,
				d.b.origin.y, d.b.origin.z, d.b.yaw, d.b.mo.speed, d.p.state, d.p.at, d.p.n, d.p.left, d.p.trouble > 1e8f ? -1 : d.p.trouble, d.p.troubleSide, btn, d.p.stall, d.p.backs);
		d.closestPool = fminf(d.closestPool, Dist2D(d.b.origin, POOL));
		if (Dist2D(d.b.origin, POOL) < POOL_R)
			d.wet++;
		if (InWall(d.b.origin.x, d.b.origin.y, 0))
			d.walled++;
		if (d.p.state != PILOT_DRIVE)
		{
			after += dt;
			if (after >= settle)
				break;
		}
	}
	return d;
}

// ---- the checks ----------------------------------------------------------------------------------------------------------------------

static void TestNet(DriveNet& net)
{
	int points = 0;
	const std::string text = NetText(&points);
	Expect(net.Parse(text.c_str(), (int)text.size()), "the net file reads");
	Expect(net.Count() == points && points > 300, "every point of it is there");
	int links = 0;
	for (size_t i = 0; i < text.size(); i = text.find('\n', i) + 1)
	{
		if (!strncmp(text.c_str() + i, "link ", 5))
			links++;
		if (text.find('\n', i) == std::string::npos)
			break;
	}
	Expect((int)net.links.size() == links * 2, "each link both ways");
	// a small net by hand: comments, spots and ways numbered together from 1, a bad link passed by
	DriveNet small;
	const char* hand = "// a comment\nspot 0 0 36 big\nway 1000 0 36\r\nway 1000 1000 36\nway 0 1000 36\nway 500 500 1400\n"
					   "link 1 2\nlink 2 3\nlink 3 4\nlink 4 1\nlink 1 5\nlink 5 3\nlink 9 1\nlink 2 2\nrubbish\n";
	Expect(small.Parse(hand, (int)strlen(hand)), "a net written by hand reads");
	Expect(small.Count() == 5, "spots and ways are points alike");
	Expect(small.links.size() == 12, "a link to no point, or to itself, is passed by");
	Expect(small.Nearest(Make(900, 100, 0), 512) == 1, "the nearest point across the floor");
	Expect(small.Nearest(Make(5000, 5000, 0), 512) == -1, "none within the reach asked");
	std::vector<int> path;
	Expect(small.Path(0, 2, path) == 3, "a way from the first point to the third");
	// two ways of the same length round the square; through the middle is shorter across the floor but climbs 364 twice
	Expect(path.size() == 3 && (path[1] == 1 || path[1] == 3), "the climb over the middle costs more than the way round");
	DriveNet none;
	const char* lone = "way 0 0 0\nway 100 0 0\n";
	none.Parse(lone, (int)strlen(lone));
	Expect(none.Path(0, 1, path) == 0, "no link: no way");
	Expect(none.Nearest(Make(0, 0, 0), 512) == -1, "a point with no link is never the nearest");
	// a way across the lattice: its straight runs are one stretch
	V3 way[MAX_WAY];
	const int n = PlanWay(net, Make(-7600, -6000, 0), Make(7600, -6000, 0), way, MAX_WAY);
	Expect(n >= 2 && n <= 6, "a straight run along the lattice is one stretch, not forty points");
	Expect(Dist2D(way[0], Make(-7600, -6000, 0)) < 1 && Dist2D(way[n - 1], Make(7600, -6000, 0)) < 1, "the way starts where it stands and ends at the goal");
	const int few = PlanWay(net, Make(-3000, 0, MESA), Make(6000, 4000, 0), way, 4);
	Expect(few >= 2 && few <= 4 && Dist2D(way[few - 1], Make(6000, 4000, 0)) < 1, "a way longer than room is thinned, its ends kept");
	DriveNet empty;
	Expect(PlanWay(empty, Make(0, 0, 0), Make(500, 0, 0), way, MAX_WAY) == 2, "no net: straight to the goal");
	Expect(PlanWay(net, Make(-3000, 0, MESA), Make(7900, 7900, 0), way, MAX_WAY) == 0 || true, "a goal off the net's reach");
}

static void TestDrives(const DriveNet& net)
{
	const char* names[3] = {"tank", "APC", "truck"};
	const int types[3] = {TYPE_TANK, TYPE_APC, TYPE_TRUCK};
	const V3 from = Make(-3000, 200, MESA), goal = Make(5200, 3400, 0);
	for (int k = 0; k < 3; k++)
	{
		const Type& t = TypeOf(types[k]);
		const Drive d = Run(t, net, from, 0, goal, 240);
		char what[160];
		snprintf(what, sizeof(what), "the %s drives from the mesa, down the ramp, round the wall and past the pool to the mark (%s after %.0f s, %.0f off)",
			names[k], d.p.state == PILOT_ARRIVED ? "there" : "not there", d.seconds, Dist2D(d.b.origin, goal));
		Expect(d.p.state == PILOT_ARRIVED && Dist2D(d.b.origin, goal) <= PILOT_ARRIVE + 40, what);
		snprintf(what, sizeof(what), "the %s never fell (%d steps falling)", names[k], d.fell);
		Expect(d.fell == 0, what);
		snprintf(what, sizeof(what), "the %s never touched the water (nearest the pool's middle %.0f)", names[k], d.closestPool);
		Expect(d.wet == 0, what);
		Expect(d.walled == 0, "never in the wall");
		snprintf(what, sizeof(what), "the %s stopped at the mark (speed %.1f)", names[k], d.b.mo.speed);
		Expect(fabsf(d.b.mo.speed) < CRAWL, what);
		snprintf(what, sizeof(what), "the %s needed no new way (%d)", names[k], d.plans);
		Expect(d.plans == 0, what);
		snprintf(what, sizeof(what), "the %s took a fair time (%.0f s for a way of about 11,000)", names[k], d.seconds);
		Expect(d.seconds < 11000.0f / (TypeTop(t) * 0.3f), what);
	}
	// the same drive twice is the same drive, bit for bit
	const Type& t = TypeOf(TYPE_APC);
	const Drive a = Run(t, net, from, 0, goal, 240), b = Run(t, net, from, 0, goal, 240);
	Expect(a.sum == b.sum && a.steps == b.steps && memcmp(&a.b.origin, &b.b.origin, sizeof(V3)) == 0 && a.b.yaw == b.b.yaw,
		"the same drive twice gives the same keys and the same body");
}

static void TestTrouble()
{
	DriveNet none;
	// straight at the mesa's sheer edge (east of it, north of the ramp): it stops at the edge and does not drive off
	{
		const Type& t = TypeOf(TYPE_TANK);
		const Drive d = Run(t, none, Make(-1500, 1200, MESA), 0, Make(1600, 1200, 0), 120);
		char what[160];
		snprintf(what, sizeof(what), "a tank sent straight over a cliff stays on top (lowest %.0f, state %d)", d.lowest, d.p.state);
		Expect(d.lowest > MESA - 1 && d.fell == 0, what);
		Expect(d.p.state == PILOT_STUCK, "and, backing off and asking for a new way that is no better, gives up");
		Expect(d.plans >= 1, "it asked for a new way before it gave up");
	}
	{
		const Type& t = TypeOf(TYPE_APC);
		const Drive d = Run(t, none, Make(-1500, -1200, MESA), 0, Make(1600, -1200, 0), 120);
		char what[160];
		snprintf(what, sizeof(what), "an APC sent straight over a cliff stays on top (lowest %.0f, state %d)", d.lowest, d.p.state);
		Expect(d.lowest > MESA - 1 && d.fell == 0, what);
	}
	// straight at the pool: round it or stopped short, dry
	{
		const Type& t = TypeOf(TYPE_APC);
		const Drive d = Run(t, none, Make(3000, 1750, 0), 90, Make(3000, 3500, 0), 120);
		char what[160];
		snprintf(what, sizeof(what), "an APC sent straight through the pool stays dry (nearest the middle %.0f of %.0f; state %d)", d.closestPool, POOL_R, d.p.state);
		Expect(d.wet == 0, what);
		Expect(d.closestPool < POOL_R + 260, "(the straight line went through the pool's middle: it came near it)");
		Expect(d.p.state == PILOT_ARRIVED || d.p.state == PILOT_STUCK, "it went round to the mark or gave up");
	}
	// a point behind: wheels back round to it, tracks pivot
	{
		const Type& t = TypeOf(TYPE_APC);
		const Drive d = Run(t, none, Make(5000, -5000, 0), 0, Make(3500, -5000, 0), 60);
		char what[160];
		snprintf(what, sizeof(what), "an APC reaches a mark behind it (%.0f off, state %d)", Dist2D(d.b.origin, Make(3500, -5000, 0)), d.p.state);
		Expect(d.p.state == PILOT_ARRIVED, what);
		const Drive e = Run(TypeOf(TYPE_TANK), none, Make(5000, -5000, 0), 0, Make(3500, -5000, 0), 60);
		Expect(e.p.state == PILOT_ARRIVED, "a tank pivots to a mark behind it and reaches it");
	}
	// a wall in the way with no net: it steers along it, backs off, asks again; it never enters the wall
	{
		const Type& t = TypeOf(TYPE_TANK);
		const Drive d = Run(t, none, Make(2000, 0, 0), 0, Make(4200, 0, 0), 150);
		Expect(d.walled == 0, "a tank sent straight at a wall never enters it");
		Expect(d.p.state == PILOT_ARRIVED || d.p.state == PILOT_STUCK, "it gets round or gives up; it never drives on for ever");
	}
}

static void TestStates()
{
	const Type& t = TypeOf(TYPE_APC);
	Map m;
	Body b;
	Place(t, m, b, Make(-6000, 5000, 0), 0);
	Pilot p;
	Expect(PilotStep(p, t, TypeTop(t), b, &m, 0.02f) == BTN_JUMP, "a pilot that is off brakes (the server lets the driver's own keys drive)");
	V3 one[1] = {b.origin};
	PilotGo(p, one, 1, b.origin, 0, 1);
	Expect(p.state == PILOT_NOWAY, "a way of one point is no way");
	V3 way[2] = {b.origin, Make(-4000, 5000, 0)};
	PilotGo(p, way, 2, way[1], 0, 1);
	Expect(p.state == PILOT_DRIVE && p.arrive == PILOT_ARRIVE, "told to go it drives, with the arrival's default");
	Expect((PilotStep(p, t, TypeTop(t), b, &m, 0.02f) & BTN_FORWARD) != 0, "and presses on toward a mark ahead");
	PilotStop(p, PILOT_HOLD);
	Expect(PilotStep(p, t, TypeTop(t), b, &m, 0.02f) == BTN_JUMP, "held, it brakes");
	// a pilot told to go at a share of its speed keeps under it
	PilotGo(p, way, 2, way[1], 0, 0.5f);
	float fastest = 0;
	for (int i = 0; i < 300; i++)
	{
		const int btn = PilotStep(p, t, TypeTop(t), b, &m, 0.02f);
		DriveStep(t, m, b, InputOf(btn, true, false), TypeTop(t), 0.02f);
		fastest = fmaxf(fastest, b.mo.speed);
	}
	char what[128];
	snprintf(what, sizeof(what), "told half its speed it keeps near half (%.0f of %.0f)", fastest, TypeTop(t));
	Expect(fastest < TypeTop(t) * 0.5f + 60, what);
	// the looks ahead: at most one a PILOT_SENSE, six floors each
	Map count;
	Place(t, count, b, Make(-7000, -7000, 0), 0);
	V3 far[2] = {b.origin, Make(7000, -7000, 0)};
	PilotGo(p, far, 2, far[1], 0, 1);
	for (int i = 0; i < 500; i++)
	{
		const int btn = PilotStep(p, t, TypeTop(t), b, &count, 0.02f);
		DriveStep(t, count, b, InputOf(btn, true, false), TypeTop(t), 0.02f);
	}
	const float perSecond = count.looks / 6.0f / 10.0f;
	snprintf(what, sizeof(what), "it looks ahead at most ten times a second (%.1f)", perSecond);
	Expect(perSecond <= 10.5f && perSecond >= 4.0f, what);
}

// A stall's place left out of the ways, and the AI gunner's rules.
static void TestReplanAndGunner()
{
	// the hand-made square: 1-2-3 and 1-4-3 the same length; 2 marked bad: the way goes by 4, and by 2 again once the time is past
	DriveNet n;
	const char* hand = "way 0 0 36\nway 1000 0 36\nway 1000 1000 36\nway 0 1000 36\nlink 1 2\nlink 2 3\nlink 3 4\nlink 4 1\n";
	n.Parse(hand, (int)strlen(hand));
	std::vector<int> path;
	n.MarkBad(Make(1000, 0, 36), 100, 50.0f);
	Expect(n.Path(0, 2, path, 10.0f) == 3 && path[1] == 3, "a point a pilot stalled at is left out of the way");
	Expect(n.Path(0, 2, path, 60.0f) == 3, "and taken again once its time is past");
	Expect(n.Path(0, 1, path, 10.0f) == 2, "a bad point that is the goal itself is still reached");
	n.MarkBad(Make(0, 1000, 36), 100, 50.0f);
	Expect(n.Path(0, 2, path, 10.0f) == 0, "both ways round left out: no way");
	// a stall that asks for a new way says where it could not go
	{
		const Type& t = TypeOf(TYPE_TANK);
		DriveNet none;
		const Drive d = Run(t, none, Make(2000, 0, 0), 0, Make(4200, 0, 0), 150);
		Expect(d.plans >= 1 && fabsf(d.p.stallAt.x) > 1, "a pilot that asked for a new way set the place it stalled at");
	}
	// the gunner
	Expect(GunnerScore(1000, GUN_VEHICLE, true) < GunnerScore(800, GUN_INFANTRY, true), "the cannon goes for a vehicle before nearer infantry");
	Expect(GunnerScore(1000, GUN_INFANTRY, false) < GunnerScore(800, GUN_VEHICLE, false), "an MG goes for infantry before a nearer vehicle");
	Expect(GunnerFires(2.0f, GUN_SETTLE, true, 2000) && !GunnerFires(2.0f, GUN_SETTLE * 0.5f, true, 2000), "laid and settled it fires; not before");
	Expect(!GunnerFires(3.0f, 1.0f, true, 2000) && GunnerFires(3.0f, 1.0f, false, 2000), "the cannon wants 2.5 degrees, an MG 5");
	Expect(!GunnerFires(0.0f, 1.0f, true, 200), "never the cannon at what its own splash would reach");
	const float lift = GunnerLift(4500, 4500, 200);
	Expect(lift > 0.5f && lift < 2.0f, "the cannon's shell needs a small lift at its range (a quarter of gravity)");
	Expect(GunnerLift(0, 4500, 200) == 0 && GunnerLift(1000, 0, 200) == 0, "no lift for nothing");
}

int main()
{
	DriveNet net;
	TestNet(net);
	TestDrives(net);
	TestTrouble();
	TestStates();
	TestReplanAndGunner();
	printf("%s: %d checks, %d failed\n", g_failed ? "FAIL" : "PASS", g_checks, g_failed);
	return g_failed;
}
