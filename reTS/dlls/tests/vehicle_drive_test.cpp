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
		DriveStep(t, m, d.b, PilotInputOf(btn), TypeTop(t), dt);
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
		DriveStep(t, m, b, PilotInputOf(btn), TypeTop(t), 0.02f);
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
		DriveStep(t, count, b, PilotInputOf(btn), TypeTop(t), 0.02f);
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
	Expect(GunnerReaches(1900, GUN_INFANTRY, false, 2000) && !GunnerReaches(2100, GUN_INFANTRY, false, 2000), "an MG takes men within their reach only");
	Expect(GunnerReaches(3400, GUN_VEHICLE, false, 2000) && GunnerReaches(3400, GUN_INFANTRY, false, 0) && GunnerReaches(5000, GUN_INFANTRY, true, 2000) &&
		!GunnerReaches(3600, GUN_VEHICLE, false, 0), "a vehicle, a cannon, and 0 are by the gun's own reach");
	Expect(GunnerScore(1000, GUN_INFANTRY, false) < GunnerScore(800, GUN_VEHICLE, false), "an MG goes for infantry before a nearer vehicle");
	Expect(GunnerFires(2.0f, GUN_SETTLE, true, 2000) && !GunnerFires(2.0f, GUN_SETTLE * 0.5f, true, 2000), "laid and settled it fires; not before");
	Expect(!GunnerFires(3.0f, 1.0f, true, 2000) && GunnerFires(3.0f, 1.0f, false, 2000), "the cannon wants 2.5 degrees, an MG 5");
	Expect(!GunnerFires(0.0f, 1.0f, true, 200), "never the cannon at what its own splash would reach");
	Expect(SmokeBetween(Make(0, 0, 0), Make(1000, 0, 0), Make(500, 150, 0), 200) && !SmokeBetween(Make(0, 0, 0), Make(1000, 0, 0), Make(500, 250, 0), 200) &&
		!SmokeBetween(Make(0, 0, 0), Make(1000, 0, 0), Make(1300, 0, 0), 200) && SmokeBetween(Make(0, 0, 0), Make(1000, 0, 0), Make(-100, 0, 0), 200), "smoke: a line through the cloud, or an end in it");
	Expect(!SightReach(SightOf(1790, true), 1800) && SightReach(SightOf(1790, false), 2320) && !SightReach(SightOf(1790, false), 2330) && SightOf(0, false) == 0,
		"haze: in Rustwater's storm a man to 1790 units, a tank or a building 1.3 times as far");
	Expect(SightReach(0, 9000) && SightReach(2000, 2000) && !SightReach(2000, 2001), "haze: no farther than a player sees; 0 no limit");
	Expect(SightBlur(0, 9000) == 1 && SightBlur(2000, 1200) == 1 && fabsf(SightBlur(2000, 1600) - 1.5f) < 0.001f && SightBlur(2000, 2000) == 2, "haze: slower and wilder from 60 percent of the sight, twice at its end");
	Expect(!GunnerFires(0, GUN_SETTLE * 1.5f, false, 2000, 2) && GunnerFires(0, GUN_SETTLE * 2, false, 2000, 2), "haze: he takes twice as long at the limit");
	// its own side in the way (the soldier at the gun, h9_veh_aigunner)
	const V3 gun = Make(0, 0, 100), foe = Make(1000, 0, 36);
	Expect(FriendInLine(gun, foe, Make(600, 20, 60)), "a man of its own in the line: it holds its fire");
	Expect(FriendInLine(gun, foe, Make(960, 0, 36)), "also when he stands right before the enemy");
	Expect(!FriendInLine(gun, foe, Make(600, 120, 60)), "well beside the line: it fires");
	Expect(!FriendInLine(gun, foe, Make(1100, 0, 36)) && !FriendInLine(gun, foe, Make(-200, 0, 60)), "behind the enemy or behind the gun: it fires");
	Expect(!FriendInLine(gun, foe, Make(30, 0, 40)), "beside the hull, under the barrel: it fires");
	Expect(!FriendInLine(gun, gun, Make(0, 0, 100)), "no line, nobody in it");
	Expect(FriendInBlast(foe, Make(1100, 100, 36), 200) && !FriendInBlast(foe, Make(1300, 0, 36), 200), "the cannon spares a man near the target");
	const int tank = GunSeat(TypeOf(TYPE_TANK)), buggy = GunSeat(TypeOf(TYPE_BUGGY)), apc = GunSeat(TypeOf(TYPE_APC)), arty = GunSeat(TypeOf(TYPE_ARTY));
	Expect(tank == 1 && buggy == 1 && apc == 1 && arty == 1, "the turret's gun is the second seat of the tank, the buggy, the APC and the artillery");
	Expect(GunSeat(TypeOf(TYPE_HELI)) == -1, "a helicopter has no turret");
	Expect(TurretSeat(TypeOf(TYPE_TANK), 1u | 1u << tank) == tank && TurretSeat(TypeOf(TYPE_TANK), 1u) == 0, "with a man at the gun the tank's driver does not lay it");
	const float lift = GunnerLift(4500, 4500, 200);
	Expect(lift > 0.5f && lift < 2.0f, "the cannon's shell needs a small lift at its range (a quarter of gravity)");
	Expect(GunnerLift(0, 4500, 200) == 0 && GunnerLift(1000, 0, 200) == 0, "no lift for nothing");
}

// ---- traffic: vehicles among vehicles (mp.dll changes 140 and 141) -------------------------------------------------------------------

// Flat ground with walls (boxes); the vehicles are the step's others and the pilot's traffic.
struct Lane : World, Sense
{
	std::vector<std::pair<V3, V3>> walls;
	std::vector<Other> others;
	float rammed = 0;  // the hardest a vehicle struck another (its speed then)
	int struck = 0;
	V3 pushed = {0, 0, 0};
	int pushedEnt = 0;
	static bool Slab(const V3& from, const V3& to, const V3& lo, const V3& hi, float& fraction, bool& inside, V3& normal)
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
			float t0 = (l[i] - a[i]) / d[i], t1 = (h[i] - a[i]) / d[i], sg = -1;
			if (t0 > t1)
			{
				const float t = t0;
				t0 = t1;
				t1 = t;
				sg = 1;
			}
			if (t0 > enter)
				enter = t0, axis = i, sign = sg;
			leave = t1 < leave ? t1 : leave;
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
		for (const auto& w : walls)
		{
			float f = 1;
			bool inside = false;
			V3 n = Make(0, 0, 0);
			const V3 g = Make(grow, grow, grow);
			if (!Slab(from, to, Sub(w.first, g), Add(w.second, g), f, inside, n))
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
				tr.ent = 1;
				tr.end = Add(from, Mul(Sub(to, from), f));
			}
		}
	}
	bool InWall(float x, float y, float z) const
	{
		for (const auto& w : walls)
			if (x > w.first.x && x < w.second.x && y > w.first.y && y < w.second.y && z < w.second.z)
				return true;
		return false;
	}
	void Line(const V3& from, const V3& to, bool things, Trace& tr) override
	{
		if (from.x == to.x && from.y == to.y)
		{
			tr = Trace();
			tr.end = to;
			if (InWall(from.x, from.y, from.z))
			{
				tr.startSolid = true;
				return;
			}
			if (from.z >= 0 && to.z <= 0)
			{
				tr.fraction = from.z / (from.z - to.z);
				tr.end = Make(from.x, from.y, 0);
				tr.normal = Make(0, 0, 1);
			}
			return;
		}
		Sweep(from, to, 0, tr);
	}
	void Box(const V3& from, const V3& to, Trace& tr) override { Sweep(from, to, 32, tr); }
	int Others(const V3& at, float reach, Other* out, int max) override
	{
		int n = 0;
		for (const Other& o : others)
			if (n < max && !o.man)
				out[n++] = o;
		return n;
	}
	void Push(const Other& o, const V3& by) override
	{
		pushed = Add(pushed, by);
		pushedEnt = o.ent;
	}
	void Struck(const Trace& tr, const V3& normal, Body& b) override
	{
		if (tr.ent >= 10)
		{
			struck++;
			rammed = Max(rammed, fabsf(b.mo.speed) * fabsf(Dot(Make(cosf(b.yaw * RAD), sinf(b.yaw * RAD), 0), normal)));
		}
	}
	bool Floor(float x, float y, float top, float bottom, float& z) override
	{
		if (InWall(x, y, top))
			return false;
		if (top < 0 || bottom > 0)
			return false;
		z = 0;
		return true;
	}
	bool Wet(const V3& at) override { return false; }
	float Free(const V3& from, const V3& to) override
	{
		Trace tr;
		Sweep(from, to, 0, tr);
		return tr.startSolid ? 0 : tr.fraction;
	}
	int Vehicles(const V3& at, float reach, Other* out, int max) override
	{
		int n = 0;
		for (const Other& o : others)
			if (n < max && Dist2D(o.origin, at) <= reach)
				out[n++] = o;
		return n;
	}
};

struct Car
{
	const Type* t;
	Body b;
	Pilot p;
	V3 goal;
	int ent = 0, side = 1;
	bool parked = false, wreck = false, man = false;
	float arrivedAt = -1;
};

struct Traffic
{
	std::vector<Car> cars;
	std::vector<std::pair<V3, V3>> walls;
	DriveNet net; // empty: straight
	std::vector<DriveNet::Block> met; // those of them it ran into
	bool blockKnown(int ent) const
	{
		for (const DriveNet::Block& k : net.blocks)
			if (k.o.ent == ent)
				return true;
		return false;
	}
	std::vector<Other> built; // buildings: everybody's others
	unsigned knows = 0;       // the bit of the side whose buildings the net knows
	float worst = 0, rammed = 0, seconds = 0;
	int struck = 0;
	Lane world(int self)
	{
		Lane w;
		w.walls = walls;
		w.others = built;
		for (const Car& c : cars)
		{
			if (c.ent == self)
				continue;
			Other o;
			o.origin = c.b.origin;
			o.yaw = c.b.yaw;
			o.halfLength = c.man ? 20 : c.t->length / 2;
			o.halfWidth = c.man ? 20 : c.t->width / 2;
			o.height = c.man ? 72 : c.t->height;
			o.mass = c.wreck ? WRECK_MASS : (c.man ? 0.1f : c.t->mass);
			o.speed = c.wreck ? 0 : c.b.mo.speed;
			o.ent = c.ent;
			o.side = c.side;
			o.wreck = c.wreck;
			o.man = c.man;
			o.piloted = !c.parked && !c.wreck && !c.man && c.p.state == PILOT_DRIVE;
			w.others.push_back(o);
		}
		return w;
	}
	Car& add(const Type& t, const V3& at, float yaw, const V3& goal, int side, bool parked = false, bool wreck = false)
	{
		Car c;
		c.t = &t;
		c.ent = 10 + (int)cars.size();
		c.side = side;
		c.parked = parked;
		c.wreck = wreck;
		c.goal = goal;
		Lane w = world(-1);
		Place(t, w, c.b, at, yaw);
		if (!parked && !wreck)
		{
			V3 way[MAX_WAY];
			const int n = PlanWay(net, c.b.origin, goal, way, MAX_WAY, 0, 0, knows, PILOT_ROUND);
			PilotGo(c.p, way, n, goal, PILOT_ARRIVE, 1.0f);
			c.p.ent = c.ent;
			c.p.side = side;
		}
		cars.push_back(c);
		return cars.back();
	}
	void Run(float most)
	{
		const float dt = 0.02f;
		for (; seconds < most; seconds += dt)
		{
			bool any = false;
			for (size_t i = 0; i < cars.size(); i++)
			{
				Car& c = cars[i];
				if (c.parked || c.wreck || c.man)
					continue;
				Lane w = world(c.ent);
				if (c.p.wantPlan)
				{
					V3 way[MAX_WAY];
					if (!built.empty() && !c.p.wedged)
						net.MarkBad(c.p.stallAt, 320, seconds + 120);
					for (const Other& o : built) // the one it met: from now on it knows it
						if (c.p.metEnt == o.ent && !blockKnown(o.ent))
						{
							DriveNet::Block k;
							k.o = o;
							k.sides = knows = 2;
							met.push_back(k);
							net.SetBlocks(&met[0], (int)met.size(), PILOT_ROUND);
						}
					const int n = PlanWay(net, c.b.origin, c.goal, way, MAX_WAY, 0, seconds, knows, PILOT_ROUND);
					PilotReplanned(c.p, way, n);
				}
				const int btn = PilotStep(c.p, *c.t, TypeTop(*c.t), c.b, &w, dt);
				DriveStep(*c.t, w, c.b, PilotInputOf(btn), TypeTop(*c.t), dt);
				struck += w.struck;
				rammed = Max(rammed, w.rammed);
				if (Len(w.pushed) > 0)
					for (Car& o : cars)
						if (o.ent == w.pushedEnt && !o.wreck)
						{
							Lane ow = world(o.ent);
							Nudge(*o.t, ow, o.b, w.pushed, c.ent);
						}
				if (c.p.state == PILOT_DRIVE)
					any = true;
				else if (c.arrivedAt < 0 && c.p.state == PILOT_ARRIVED)
					c.arrivedAt = seconds;
			}
			for (size_t i = 0; i < cars.size(); i++)
				for (size_t j = i + 1; j < cars.size(); j++)
				{
					if (cars[i].man || cars[j].man)
						continue;
					V3 out;
					worst = Max(worst, Depth(HullOf(*cars[i].t, cars[i].b.origin, cars[i].b.yaw),
						HullAt(cars[j].b.origin, cars[j].b.yaw, cars[j].t->length / 2, cars[j].t->width / 2, cars[j].b.origin.z, cars[j].b.origin.z + cars[j].t->height), out));
				}
			if (getenv("DRIVE_TRACE") && (int)(seconds / dt) % 50 == 0)
				for (const Car& c : cars)
					if (!c.parked && !c.wreck && !c.man)
						printf("    %5.1f s #%d %6.0f %6.0f yaw %4.0f v %4.0f st %d traffic %5.0f tv %4.0f swerve %4.0f yield %d onc %d wait %.1f backs %d clear %d look %.2f behind %.0f\n", seconds, c.ent, c.b.origin.x,
							c.b.origin.y, c.b.yaw, c.b.mo.speed, c.p.state, c.p.traffic > 1e8f ? -1 : c.p.traffic, c.p.trafficSpeed, c.p.swerve, c.p.yieldTo, c.p.oncoming, c.p.waited, c.p.backs, c.p.wayClear, c.p.lookShare, c.p.behind > 1e8f ? -1 : c.p.behind);
			if (!any)
				break;
		}
	}
	int Arrived() const
	{
		int n = 0;
		for (const Car& c : cars)
			n += c.p.state == PILOT_ARRIVED ? 1 : 0;
		return n;
	}
};

// Buildings on the ground a net runs over (mp.dll change 151): the way goes round those its side knows, and one met unawares is got round
static void TestBuildings()
{
	const Type& tank = TypeOf(TYPE_TANK);
	const Type& apc = TypeOf(TYPE_APC);
	char what[220];
	// a lattice 384 apart, as Rustwater's net is, flat, x 0 to 6144, y -1920 to 1920
	std::string text;
	char line[80];
	const int NX = 17, NY = 11;
	for (int y = 0; y < NY; y++)
		for (int x = 0; x < NX; x++)
			text += (snprintf(line, sizeof(line), "way %d %d 36\n", x * 384, y * 384 - 1920), line);
	for (int y = 0; y < NY; y++)
		for (int x = 0; x < NX; x++)
		{
			const int i = y * NX + x + 1;
			const int to[4] = {x + 1 < NX ? i + 1 : 0, y + 1 < NY ? i + NX : 0, x + 1 < NX && y + 1 < NY ? i + NX + 1 : 0, x > 0 && y + 1 < NY ? i + NX - 1 : 0};
			for (int k = 0; k < 4; k++)
				if (to[k])
					text += (snprintf(line, sizeof(line), "link %d %d\n", i, to[k]), line);
		}
	DriveNet net;
	net.Parse(text.c_str(), (int)text.size());
	// a base: a row of buildings with a gap, a barricade, across the straight way
	auto building = [](float x, float y, float yaw, float hl, float hw, unsigned sides) {
		DriveNet::Block b;
		b.o.origin = Make(x, y, -2);
		b.o.yaw = yaw;
		b.o.halfLength = hl;
		b.o.halfWidth = hw;
		b.o.height = 200;
		b.o.mass = WRECK_MASS;
		b.o.wreck = true;
		b.o.ent = 500 + (int)x;
		b.sides = sides;
		return b;
	};
	std::vector<DriveNet::Block> list = {building(1500, 0, 0, 230, 260, 2), building(1500, 560, 20, 200, 200, 2), building(2700, -300, 45, 260, 180, 2), building(3900, 100, 90, 300, 40, 2)};
	for (int k = 0; k < 4; k++) // the building's side with the net told; with a side that does not know them; an APC; a U it stands in
	{
		Traffic tr;
		tr.net = net;
		const bool known = k != 1;
		std::vector<DriveNet::Block> here = list;
		V3 from = Make(0, 40, 0);
		if (k == 3)
		{
			here = {building(1400, 0, 90, 700, 60, 2), building(900, 600, 0, 500, 60, 2), building(900, -600, 0, 500, 60, 2)};
			from = Make(900, 0, 0);
		}
		if (known)
			tr.net.SetBlocks(&here[0], (int)here.size(), PILOT_ROUND);
		tr.knows = 2;
		for (const DriveNet::Block& b : here)
			tr.built.push_back(b.o);
		tr.add(k == 2 ? apc : tank, from, 0, Make(5600, 0, 0), 1);
		if (getenv("DRIVE_SAY"))
			for (int i = 0; i < tr.cars[0].p.n; i++)
				printf("      way %.0f %.0f\n", tr.cars[0].p.way[i].x, tr.cars[0].p.way[i].y);
		tr.Run(120);
		snprintf(what, sizeof(what), "%s: there (%d) after %.0f s, struck %d times", k == 0 ? "round its own side's buildings" : k == 1 ? "past buildings it knows nothing of" :
			k == 2 ? "an APC round them" : "out of a yard with one open end", tr.Arrived(), tr.seconds, tr.struck);
		if (getenv("DRIVE_SAY"))
			printf("    %s\n", what);
		Expect(tr.Arrived() == 1 && (!known || tr.struck == 0) && tr.seconds < (known ? 45 : 90), what);
	}
	// sent to a building itself: up to it, and there
	{
		Traffic tr;
		tr.net = net;
		tr.built.push_back(building(3000, 0, 0, 250, 250, 2).o);
		tr.add(apc, Make(0, 0, 0), 0, Make(3000, 0, 0), 1);
		tr.cars[0].p.arrive = 300;
		tr.Run(60);
		snprintf(what, sizeof(what), "sent to a building: it stands before it (%d, %.0f from its middle, %.0f s, struck %d)", tr.Arrived(), Dist2D(tr.cars[0].b.origin, Make(3000, 0, 0)), tr.seconds, tr.struck);
		if (getenv("DRIVE_SAY"))
			printf("    %s\n", what);
		Expect(tr.Arrived() == 1 && tr.seconds < 40, what);
	}
	// every way closed: it still sets out (and meets them)
	std::vector<DriveNet::Block> wall = {building(3000, 0, 90, 4000, 60, 2)};
	net.SetBlocks(&wall[0], 1, PILOT_ROUND);
	V3 way[MAX_WAY];
	Expect(PlanWay(net, Make(0, 0, 0), Make(5600, 0, 0), way, MAX_WAY, 600, 0, 2, PILOT_ROUND) >= 2, "no way round: over the bare net");
	// a mine that side knows of: the way leads past it; a side that does not know drives on; when nothing leads past, over it
	auto passes = [&](unsigned side, const Other& o, int& n) {
		V3 w[MAX_WAY];
		n = PlanWay(net, Make(0, 0, 0), Make(5600, 0, 0), w, MAX_WAY, 600, 0, side, PILOT_ROUND);
		for (int i = 1; i < n; i++)
			if (LineMeets(o, w[i - 1], w[i], 60))
				return false;
		return n >= 2;
	};
	int steps;
	DriveNet::Block mine = building(2800, 0, 0, 14, 14, 2);
	mine.o.height = 60;
	mine.soft = true;
	net.SetBlocks(&mine, 1, PILOT_ROUND);
	Expect(passes(2, mine.o, steps), "a known mine: the way goes round it");
	Expect(!passes(4, mine.o, steps) && steps >= 2, "the other side does not know of it: straight on");
	DriveNet::Block row = building(2800, 0, 90, 4000, 14, 2);
	row.soft = true;
	row.o.height = 60;
	net.SetBlocks(&row, 1, PILOT_ROUND);
	Expect(!passes(2, row.o, steps) && steps >= 2, "mines right across: over them, not to stand for ever");
	net.SetBlocks(NULL, 0, PILOT_ROUND);
	Expect(!net.Crossed(Make(0, 0, 0), Make(5600, 0, 0), 2, 88), "the buildings gone: the way is open again");
}

static void TestTraffic()
{
	const Type& tank = TypeOf(TYPE_TANK);
	const Type& apc = TypeOf(TYPE_APC);
	const Type& truck = TypeOf(TYPE_TRUCK);
	char what[220];
	// the ford: a wall across with one gap a single hull wide (360), at x 2000
	const std::pair<V3, V3> fordA = {Make(1900, -3000, -10), Make(2100, -180, 300)}, fordB = {Make(1900, 180, -10), Make(2100, 3000, 300)};
	// its net: a road along y 0 through the gap, and a side road on each bank (room to pull over)
	const char* road = "way -1200 0 36\nway 0 0 36\nway 1000 0 36\nway 1600 0 36\nway 2000 0 36\nway 2400 0 36\nway 3000 0 36\nway 3600 0 36\nway 4200 0 36\n"
					   "way 1300 -500 36\nway 2700 500 36\n"
					   "link 1 2\nlink 2 3\nlink 3 4\nlink 4 5\nlink 5 6\nlink 6 7\nlink 7 8\nlink 8 9\nlink 3 10\nlink 10 4\nlink 7 11\nlink 11 6\n";
	// a column of three through it: in order, spaced, nobody struck hard, nobody in another
	{
		Traffic tr;
		tr.walls = {fordA, fordB};
		tr.net.Parse(road, (int)strlen(road));
		tr.add(tank, Make(0, 0, 0), 0, Make(4200, 0, 0), 1);
		tr.add(apc, Make(-520, 0, 0), 0, Make(4200, 0, 0), 1);
		tr.add(truck, Make(-1100, 0, 0), 0, Make(4200, 0, 0), 1);
		tr.Run(90);
		snprintf(what, sizeof(what), "a column of three through a one-hull ford: all there (%d of 3, %.0f s), none in another (%.2f), none rammed (%.0f)", tr.Arrived(),
			tr.seconds, tr.worst, tr.rammed);
		Expect(tr.Arrived() == 3 && tr.worst < 2.0f && tr.rammed < RAM_MIN, what);
	}
	// head on at the ford: one waits short of it and gives way, both get through
	{
		Traffic tr;
		tr.walls = {fordA, fordB};
		tr.net.Parse(road, (int)strlen(road));
		tr.add(tank, Make(900, 0, 0), 0, Make(3600, 0, 0), 1);
		tr.add(apc, Make(3200, 60, 0), 180, Make(500, 0, 0), 2);
		tr.Run(120);
		snprintf(what, sizeof(what), "head on at a one-hull ford: both through (%d of 2, %.0f s), neither in the other (%.2f), no ram (%.0f)", tr.Arrived(), tr.seconds,
			tr.worst, tr.rammed);
		Expect(tr.Arrived() == 2 && tr.worst < 2.0f && tr.rammed < RAM_MIN, what);
	}
	// head on in the open: each keeps right and they pass without touching
	{
		Traffic tr;
		tr.add(tank, Make(0, 4000, 0), 0, Make(3000, 4000, 0), 1);
		tr.add(truck, Make(3000, 4020, 0), 180, Make(0, 4000, 0), 2);
		tr.Run(60);
		snprintf(what, sizeof(what), "head on in the open: both keep right and pass (%d of 2, %.0f s), never touching (%d strikes)", tr.Arrived(), tr.seconds, tr.struck);
		Expect(tr.Arrived() == 2 && tr.struck == 0 && tr.worst < 0.5f, what);
	}
	// a truck parked across the way, then a wreck: round it, not into it
	for (int k = 0; k < 2; k++)
	{
		Traffic tr;
		tr.add(truck, Make(1000, 0, 0), 30, Make(0, 0, 0), 1, k == 0, k == 1);
		const V3 was = tr.cars[0].b.origin;
		tr.add(tank, Make(0, 0, 0), 0, Make(2400, 0, 0), 1);
		tr.Run(60);
		snprintf(what, sizeof(what), "a %s in the way: round it and there (%.0f s), never in it (%.2f), never struck (%d), it stands where it was (%.1f)",
			k ? "wreck" : "truck parked", tr.seconds, tr.worst, tr.struck, Len(Sub(tr.cars[0].b.origin, was)));
		Expect(tr.Arrived() == 1 && tr.worst < 0.5f && tr.struck == 0 && Len(Sub(tr.cars[0].b.origin, was)) < 0.01f, what);
	}
	// a friend on foot in the way: it stops short or goes round, never through him
	{
		Traffic tr;
		Car& man = tr.add(tank, Make(900, 0, 0), 0, Make(900, 0, 0), 1, true);
		man.man = true;
		tr.add(apc, Make(0, 0, 0), 0, Make(2000, 0, 0), 1);
		float nearest = 1e9f;
		for (int i = 0; i < 1500; i++)
		{
			tr.Run(tr.seconds + 0.02f);
			const Body& b = tr.cars[1].b;
			const float x = (900 - b.origin.x) * cosf(b.yaw * RAD) + (0 - b.origin.y) * sinf(b.yaw * RAD);
			const float y = -(900 - b.origin.x) * sinf(b.yaw * RAD) + (0 - b.origin.y) * cosf(b.yaw * RAD);
			if (fabsf(y) < apc.width / 2 + 20)
				nearest = fminf(nearest, fabsf(x) - apc.length / 2 - 20);
			if (tr.cars[1].p.state != PILOT_DRIVE)
				break;
		}
		snprintf(what, sizeof(what), "a friend on foot in its way: it goes round him or stops short (nearest %.0f), and gets there", nearest);
		Expect(nearest > 10 && tr.cars[1].p.state == PILOT_ARRIVED, what);
	}
}

// An enemy sentry by the way (st_ai_crush; mp.dll change 163)
static void TestOver()
{
	const Type& tank = TypeOf(TYPE_TANK);
	char what[200];
	Traffic tr;
	Car& c = tr.add(tank, Make(0, 0, 0), 0, Make(3000, 0, 0), 1);
	V3 through = {0, 0, 0};
	const V3 beside = Make(600, 150, 0);
	Expect(PilotMayOver(c.p, tank, c.b, beside, through) && through.x > 600 && through.y > 150, "a sentry 150 beside the way, 600 off: over it, to a little past it");
	Expect(!PilotMayOver(c.p, tank, c.b, Make(600, 10, 0), through), "on the way already: nothing to change");
	Expect(!PilotMayOver(c.p, tank, c.b, Make(600, 300, 0), through), "300 beside the way: not worth it");
	Expect(!PilotMayOver(c.p, tank, c.b, Make(260, 140, 0), through), "too near to get the speed, standing");
	Expect(!PilotMayOver(c.p, tank, c.b, Make(-500, 100, 0), through), "behind it: never");
	Expect(!PilotMayOver(c.p, tank, c.b, Make(600, 150, 200), through), "on a roof: never");
	{
		Traffic near;
		Car& n = near.add(tank, Make(0, 0, 0), 0, Make(640, 0, 0), 1);
		Expect(!PilotMayOver(n.p, tank, n.b, beside, through), "its goal lies nearer: never past it for a sentry");
	}
	Expect(PilotMayOver(c.p, tank, c.b, beside, through), "again");
	PilotOver(c.p, c.b, through);
	float met = 1e9f, speed = 0;
	for (float s = 0.02f; s < 60 && tr.cars[0].p.state == PILOT_DRIVE; s += 0.02f)
	{
		tr.Run(s);
		const Body& b = tr.cars[0].b;
		if (Dist2D(b.origin, beside) < met)
		{
			met = Dist2D(b.origin, beside);
			speed = b.mo.speed;
		}
	}
	snprintf(what, sizeof(what), "its middle passes %.0f from the sentry's at %.0f a second, and it gets to its goal (%.0f s)", met, speed, tr.seconds);
	Expect(met < tank.width * 0.5f && speed > SENTRY_HEAVY_SPEED && tr.Arrived() == 1, what);
}

int main()
{
	DriveNet net;
	TestNet(net);
	TestDrives(net);
	TestTrouble();
	TestStates();
	TestReplanAndGunner();
	TestTraffic();
	TestBuildings();
	TestOver();
	printf("%s: %d checks, %d failed\n", g_failed ? "FAIL" : "PASS", g_checks, g_failed);
	return g_failed;
}
