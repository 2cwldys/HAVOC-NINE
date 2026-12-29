// Golden cases for bot_objective.h. No game and no HL SDK needed.
//   cl /nologo /std:c++17 /EHsc /W4 /I<rcbot dlls folder> test_bot_objective.cpp
#include "bot_objective.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace objplan;

static int g_fail = 0;
static int g_checks = 0;

#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fail++; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static int oid(Kind k, int n) { return static_cast<int>(k) * 256 + n; }

static Obj point(int n, int owner, float x, float y, float z = 0.0f, int in1 = 0, int in2 = 0, int state = ST_QUIET, bool pathable = true)
{
	Obj o;
	o.id = oid(K_POINT, n);
	o.kind = K_POINT;
	o.number = n;
	o.owner = owner;
	o.x = x;
	o.y = y;
	o.z = z;
	o.radius = 384.0f;
	o.reach = 128.0f;
	o.state = state;
	o.nIn[1] = in1;
	o.nIn[2] = in2;
	o.pathable = pathable;
	return o;
}

static Obj zone(int n, int owner, float x, float y, float z = 0.0f, int in1 = 0, int in2 = 0, int state = ST_QUIET, bool pathable = true)
{
	Obj o = point(n, owner, x, y, z, in1, in2, state, pathable);
	o.id = oid(K_ZONE, n);
	o.kind = K_ZONE;
	o.radius = 128.0f;
	o.reach = 96.0f;
	return o;
}

static Obj uplink(float x, float y, int state = ST_HOME, int carrierSlot = 0, int carrierSide = 0)
{
	Obj o;
	o.id = oid(K_UPLINK, 1);
	o.kind = K_UPLINK;
	o.number = 1;
	o.x = x;
	o.y = y;
	o.state = state;
	o.carrierSlot = carrierSlot;
	o.carrierSide = carrierSide;
	return o;
}

static Obj flag(int side, float x, float y, int state = ST_HOME, int carrierSlot = 0, int carrierSide = 0)
{
	Obj o;
	o.id = oid(K_FLAG, side);
	o.kind = K_FLAG;
	o.number = side;
	o.owner = side;
	o.x = x;
	o.y = y;
	o.state = state;
	o.carrierSlot = carrierSlot;
	o.carrierSide = carrierSide;
	o.padX = x;
	o.padY = y;
	return o;
}

static std::vector<Bot> bots(int side, std::vector<float> xs, float y = 0.0f, int first = 1)
{
	std::vector<Bot> v;
	int slot = first;

	for (float x : xs)
	{
		Bot b;
		b.slot = slot++;
		b.side = side;
		b.x = x;
		b.y = y;
		b.z = 36.0f;
		v.push_back(b);
	}

	return v;
}

static std::vector<Bot> cat(std::vector<Bot> a, const std::vector<Bot>& b)
{
	a.insert(a.end(), b.begin(), b.end());
	return a;
}

static Params noFree()
{
	Params p;
	p.freePct = 0;
	p.maxNew = 99;
	return p;
}

static std::vector<Assign> run(Mode m, const std::vector<Obj>& objs, const std::vector<Bot>& bs, const Params& p)
{
	std::vector<Assign> out(bs.size());
	plan(m, objs.data(), static_cast<int>(objs.size()), bs.data(), static_cast<int>(bs.size()), p, out.data());
	return out;
}

static int countRole(const std::vector<Assign>& out, Role r)
{
	int n = 0;

	for (const Assign& a : out)
		n += (a.role == r) ? 1 : 0;

	return n;
}

static int countRoleObj(const std::vector<Assign>& out, Role r, int obj)
{
	int n = 0;

	for (const Assign& a : out)
		n += (a.role == r && a.obj == obj) ? 1 : 0;

	return n;
}

// the position of the bot with this slot in the array
static int at(const std::vector<Bot>& bs, int slot)
{
	for (size_t i = 0; i < bs.size(); i++)
	{
		if (bs[i].slot == slot)
			return static_cast<int>(i);
	}

	return -1;
}

// ---------------------------------------------------------------------------------------------------------------- assault
static void assaultCases()
{
	{   // no objectives, mode none: nobody
		auto out = run(MODE_ASSAULT, {}, bots(1, { 0, 100, 200 }), noFree());
		CHECK(countRole(out, R_NONE) == 3);
		out = run(MODE_NONE, { point(1, 0, 0, 0) }, bots(1, { 0, 100 }), noFree());
		CHECK(countRole(out, R_NONE) == 2);
	}
	{   // a neutral point takes two: the two nearest
		auto bs = bots(1, { 0, 50, 100, 150 });
		auto out = run(MODE_ASSAULT, { point(1, 0, 1000, 0) }, bs, noFree());
		CHECK(countRole(out, R_TAKE) == 2);
		CHECK(out[at(bs, 3)].role == R_TAKE && out[at(bs, 4)].role == R_TAKE);
	}
	{   // the other side's point takes three
		auto out = run(MODE_ASSAULT, { point(1, 2, 1000, 0) }, bots(1, { 0, 50, 100, 150, 200 }), noFree());
		CHECK(countRole(out, R_TAKE) == 3);
	}
	{   // a held point being worn down is retaken before a neutral one
		auto bs = bots(1, { 90 });
		auto out = run(MODE_ASSAULT, { point(1, 1, 0, 0, 0, 0, 1, ST_TAKEN), point(2, 0, 100, 0) }, bs, noFree());
		CHECK(out[0].role == R_RETAKE && out[0].obj == oid(K_POINT, 1));
	}
	{   // the cap on one point
		Params p = noFree();
		p.perObj = 2;
		auto out = run(MODE_ASSAULT, { point(1, 2, 5000, 0) }, bots(1, std::vector<float>(8, 0.0f)), p);
		CHECK(countRole(out, R_TAKE) == 2);
	}
	{   // the free share is kept: 25% of 8
		Params p;
		p.maxNew = 99;
		auto out = run(MODE_ASSAULT, { point(1, 2, 0, 0), point(2, 2, 500, 0), point(3, 0, 1000, 0) }, bots(1, std::vector<float>(8, 0.0f)), p);
		CHECK(countRole(out, R_NONE) >= 2);
	}
	{   // a side of three keeps nobody free
		Params p;
		p.maxNew = 99;
		auto out = run(MODE_ASSAULT, { point(1, 0, 5000, 0) }, bots(1, { 0, 10, 20 }), p);
		CHECK(countRole(out, R_TAKE) == 2);
	}
	{   // a point no waypoint leads to is skipped
		auto out = run(MODE_ASSAULT, { point(1, 0, 0, 0, 0, 0, 0, ST_QUIET, false), point(2, 0, 500, 0) }, bots(1, { 0, 10 }), noFree());
		for (const Assign& a : out)
			CHECK(a.role == R_NONE || a.obj == oid(K_POINT, 2));
	}
	{   // quiet held points are guarded only at the front: three held, one open, one guard at the nearest
		std::vector<Obj> objs = { point(1, 1, 0, 0), point(2, 1, 1000, 0), point(3, 1, 2000, 0), point(4, 0, 3000, 0) };
		auto out = run(MODE_ASSAULT, objs, bots(1, std::vector<float>(10, 2000.0f)), noFree());
		CHECK(countRole(out, R_HOLD) == 1);
		CHECK(countRoleObj(out, R_HOLD, oid(K_POINT, 3)) == 1);
	}
	{   // the sides are independent
		std::vector<Obj> objs = { point(1, 0, 0, 0) };
		auto both = run(MODE_ASSAULT, objs, cat(bots(1, { 0, 10 }), bots(2, { 0, 10, 20 }, 0.0f, 10)), noFree());
		auto one = run(MODE_ASSAULT, objs, bots(1, { 0, 10 }), noFree());
		CHECK(both[0].role == one[0].role && both[1].role == one[1].role);
		CHECK(countRole(both, R_TAKE) == 4);
	}
	{   // bots that cannot be planned get nothing
		auto bs = bots(1, { 0, 10, 20 });
		for (Bot& b : bs)
			b.planOk = false;
		auto out = run(MODE_ASSAULT, { point(1, 0, 0, 0) }, bs, noFree());
		CHECK(countRole(out, R_NONE) == 3);
	}
	{   // a bot with an enemy keeps its post and counts toward it
		auto bs = bots(1, { 0, 10, 20, 30 });
		bs[0].busy = true;
		bs[0].curObj = oid(K_POINT, 1);
		bs[0].curRole = R_TAKE;
		auto out = run(MODE_ASSAULT, { point(1, 0, 5000, 0) }, bs, noFree());
		CHECK(out[0].role == R_TAKE);
		CHECK(countRole(out, R_TAKE) == 2);
	}
	{   // a post is kept against a nearly as good one
		auto bs = bots(1, { 1040 });
		bs[0].curObj = oid(K_POINT, 2);
		bs[0].curRole = R_TAKE;
		auto out = run(MODE_ASSAULT, { point(1, 0, 1000, 0), point(2, 0, 1100, 0) }, bs, noFree());
		CHECK(out[0].obj == oid(K_POINT, 2));
	}
	{   // the change limit holds the rest back, told to wait and not to roam
		Params p;
		p.freePct = 0;
		p.perObj = 4;
		p.maxNew = 3;
		auto out = run(MODE_ASSAULT, { point(1, 0, 0, 0), point(2, 0, 1000, 0), point(3, 0, 2000, 0) }, bots(1, std::vector<float>(6, 0.0f)), p);
		CHECK(countRole(out, R_NONE) == 3);
		int later = 0;
		for (const Assign& a : out)
			later += a.later ? 1 : 0;
		CHECK(later == 3);
	}
	{   // each side has its own limit on changes
		Params p;
		p.freePct = 0;
		p.perObj = 4;
		p.maxNew = 1;
		auto out = run(MODE_ASSAULT, { point(1, 0, 0, 0), point(2, 0, 1000, 0) }, cat(bots(1, { 0, 10, 20 }), bots(2, { 0, 10, 20 }, 0.0f, 10)), p);
		int a = 0;
		int b = 0;
		for (size_t i = 0; i < out.size(); i++)
		{
			if (out[i].role != R_NONE)
				(i < 3 ? a : b)++;
		}
		CHECK(a == 1 && b == 1);
	}
	{   // nobody waits when there is nothing to do
		Params p;
		p.freePct = 0;
		p.maxNew = 0;
		auto out = run(MODE_ASSAULT, { point(1, 1, 0, 0) }, bots(1, { 0, 0, 0 }), p);
		for (const Assign& a : out)
			CHECK(!a.later);
	}
	{   // players of the side that are no bot of the plan lower the ask; the plan's own bots in the point do not
		auto bs = bots(1, { 5000, 5010, 5020, 5030 });
		auto out = run(MODE_ASSAULT, { point(1, 0, 0, 0, 0, 1, 0) }, bs, noFree());
		CHECK(countRole(out, R_TAKE) == 1);                  // one human inside: asks for 2 - 1
		bs = bots(1, { 0, 5010, 5020, 5030 });               // the first bot stands in the point and is that one inside
		out = run(MODE_ASSAULT, { point(1, 0, 0, 0, 0, 1, 0) }, bs, noFree());
		CHECK(countRole(out, R_TAKE) == 2);                  // the bot inside counts toward the post, and stays on it
		CHECK(out[0].role == R_TAKE);
	}
	{   // a point nearly taken needs no more bots than are in it
		auto bs = bots(1, { 0, 5010, 5020, 5030 });
		Obj p = point(1, 0, 0, 0, 0, 1, 0, ST_TAKEN);
		p.taker = 1;
		p.progress = 0.9f;
		auto out = run(MODE_ASSAULT, { p }, bs, noFree());
		CHECK(countRole(out, R_TAKE) == 1 && out[0].role == R_TAKE);
		p.progress = 0.3f;                                   // far from done: it asks for the usual two
		out = run(MODE_ASSAULT, { p }, bs, noFree());
		CHECK(countRole(out, R_TAKE) == 2);
	}
	{   // for side 2 the progress runs the other way: -0.9 is nearly taken
		auto bs = bots(2, { 0, 5010, 5020, 5030 });
		Obj p = point(1, 0, 0, 0, 0, 0, 1, ST_TAKEN);
		p.taker = 2;
		p.progress = -0.9f;
		auto out = run(MODE_ASSAULT, { p }, bs, noFree());
		CHECK(countRole(out, R_TAKE) == 1);
	}
	{   // a contested point draws one more bot than a neutral one with the same bots inside
		auto bs = bots(1, { 5000, 5010, 5020, 5030, 5040 });
		auto quiet = run(MODE_ASSAULT, { point(1, 0, 0, 0) }, bs, noFree());
		auto fight = run(MODE_ASSAULT, { point(1, 0, 0, 0, 0, 0, 1, ST_CONTESTED) }, bs, noFree());
		CHECK(countRole(quiet, R_TAKE) == 2 && countRole(fight, R_TAKE) == 3);
	}
	{   // the further a held point is worn down, the sooner it is retaken: the nearly lost one wins against a near neutral one
		auto bs = bots(1, { 600 });
		Obj worn = point(1, 1, 0, 0, 0, 0, 1, ST_TAKEN);
		worn.taker = 2;
		worn.progress = 0.1f;
		auto out = run(MODE_ASSAULT, { worn, point(2, 0, 600, 0) }, bs, noFree());
		CHECK(out[0].role == R_RETAKE);
	}
	{   // deterministic and free of the order of the bots
		std::vector<Obj> objs = { point(1, 0, 0, 0), point(2, 2, 900, 0) };
		auto bs = bots(1, { 0, 100, 200, 300, 400, 500, 600, 700 });
		Params p;
		p.seed = 7;
		p.maxNew = 99;
		auto a = run(MODE_ASSAULT, objs, bs, p);
		std::vector<Bot> rev(bs.rbegin(), bs.rend());
		auto b = run(MODE_ASSAULT, objs, rev, p);
		bool same = true;
		for (const Bot& bot : bs)
		{
			const Assign& x = a[at(bs, bot.slot)];
			const Assign& y = b[at(rev, bot.slot)];
			same = same && x.role == y.role && x.obj == y.obj;
		}
		CHECK(same);
	}
	{   // a pair the bot gave up is skipped
		Blocked blk[1] = { { 1, oid(K_POINT, 1) } };
		Params p = noFree();
		p.blocked = blk;
		p.nBlocked = 1;
		auto out = run(MODE_ASSAULT, { point(1, 0, 0, 0), point(2, 0, 5000, 0) }, bots(1, { 0 }), p);
		CHECK(out[0].obj == oid(K_POINT, 2));
	}
}

// ---------------------------------------------------------------------------------------------------------------- uplink
static std::vector<Obj> zones3(int o1 = 0, int o2 = 0, int o3 = 0)
{
	return { zone(1, o1, 1000, 0), zone(2, o2, 2000, 0), zone(3, o3, 3000, 0) };
}

static std::vector<Obj> join(std::vector<Obj> a, Obj b)
{
	a.push_back(b);
	return a;
}

static void uplinkCases()
{
	{   // the free uplink is fetched by the two nearest
		auto bs = bots(1, { 500, 100, 300, 50 });
		auto out = run(MODE_UPLINK, join(zones3(), uplink(0, 0)), bs, noFree());
		CHECK(countRole(out, R_FETCH) == 2);
		CHECK(out[at(bs, 2)].role == R_FETCH && out[at(bs, 4)].role == R_FETCH);
	}
	{   // the rest are left to fight: the zones are not guarded
		auto out = run(MODE_UPLINK, join(zones3(1, 1, 0), uplink(0, 0)), bots(1, { 0, 0, 0, 0, 0 }), noFree());
		CHECK(countRole(out, R_FETCH) == 2);
		CHECK(countRole(out, R_HOLD) == 0);
	}
	{   // a dropped uplink that flies home in a second is not walked to
		Obj up = uplink(0, 0, ST_DROPPED);
		up.left = 1.0f;
		auto out = run(MODE_UPLINK, join(zones3(), up), bots(1, { 0, 10, 20 }), noFree());
		CHECK(countRole(out, R_FETCH) == 0);
		up.left = 12.0f;
		out = run(MODE_UPLINK, join(zones3(), up), bots(1, { 0, 10, 20 }), noFree());
		CHECK(countRole(out, R_FETCH) == 2);
	}
	{   // a bot carrier goes for the cheapest zone with nobody against it; three escort and one clears that zone
		std::vector<Obj> zs = { zone(1, 0, 500, 0, 0, 0, 2), zone(2, 0, 1500, 0), zone(3, 1, 100, 0) };
		Obj up = uplink(0, 0, ST_CARRIED, 1, 1);
		auto bs = bots(1, { 0, 40, 80, 120, 160 });
		bs[0].carryingObj = up.id;
		auto out = run(MODE_UPLINK, join(zs, up), bs, noFree());
		CHECK(out[0].role == R_CARRY && out[0].target == oid(K_ZONE, 2));    // zone 1 has two against, zone 3 is ours
		CHECK(countRole(out, R_ESCORT) == 3);
		CHECK(countRoleObj(out, R_CLEAR, oid(K_ZONE, 2)) == 1);
	}
	{   // a carrier keeps its zone against one a little better, and leaves it when it fills with enemies
		std::vector<Obj> zs = { zone(1, 0, 1000, 0), zone(2, 0, 1100, 0) };
		Obj up = uplink(0, 0, ST_CARRIED, 1, 1);
		Bot b;
		b.slot = 1;
		b.side = 1;
		b.z = 36.0f;
		b.carryingObj = up.id;
		b.curObj = up.id;
		b.curRole = R_CARRY;
		b.curTarget = oid(K_ZONE, 2);
		std::vector<Bot> one = { b };
		auto out = run(MODE_UPLINK, join(zs, up), one, noFree());
		CHECK(out[0].target == oid(K_ZONE, 2));
		one[0].curTarget = oid(K_ZONE, 1);
		zs[0].nIn[2] = 3;
		out = run(MODE_UPLINK, join(zs, up), one, noFree());
		CHECK(out[0].target == oid(K_ZONE, 2));
	}
	{   // a zone the plugin says the carrier is denied in costs more
		std::vector<Obj> zs = { zone(1, 0, 1000, 0, 0, 0, 0, ST_CONTESTED), zone(2, 0, 1200, 0) };
		Obj up = uplink(0, 0, ST_CARRIED, 1, 1);
		Bot b;
		b.slot = 1;
		b.side = 1;
		b.z = 36.0f;
		b.carryingObj = up.id;
		std::vector<Bot> one = { b };
		auto out = run(MODE_UPLINK, join(zs, up), one, noFree());
		CHECK(out[0].target == oid(K_ZONE, 2));
	}
	{   // a carrier is never freed
		Obj up = uplink(0, 0, ST_CARRIED, 3, 1);
		auto bs = bots(1, std::vector<float>(8, 0.0f));
		bs[2].carryingObj = up.id;
		Params p;
		p.freePct = 90;
		p.maxNew = 99;
		auto out = run(MODE_UPLINK, join(zones3(), up), bs, p);
		CHECK(out[2].role == R_CARRY);
	}
	{   // a human carrier is escorted, and no zone is cleared for him
		Obj up = uplink(50, 0, ST_CARRIED, 20, 1);
		auto out = run(MODE_UPLINK, join(zones3(), up), bots(1, { 0, 40, 80, 120, 160 }), noFree());
		CHECK(countRole(out, R_ESCORT) == 3);
		CHECK(countRole(out, R_CLEAR) == 0);
	}
	{   // the other side's carrier is hunted
		Obj up = uplink(1500, 0, ST_CARRIED, 20, 2);
		auto out = run(MODE_UPLINK, join(zones3(1, 1, 0), up), bots(1, { 0, 100, 200, 300, 400, 500 }), noFree());
		CHECK(countRole(out, R_HUNT) == 3);
		CHECK(countRole(out, R_HOLD) == 0);
	}
	{   // no uplink: no orders; both sides get plans
		auto out = run(MODE_UPLINK, zones3(), bots(1, { 0, 10, 20 }), noFree());
		CHECK(countRole(out, R_NONE) == 3);
		out = run(MODE_UPLINK, join(zones3(), uplink(0, 0)), cat(bots(1, { 0, 10, 20 }), bots(2, { 0, 10, 20 }, 0.0f, 10)), noFree());
		int a = 0;
		int b = 0;
		for (size_t i = 0; i < out.size(); i++)
		{
			if (out[i].role == R_FETCH)
				(i < 3 ? a : b)++;
		}
		CHECK(a == 2 && b == 2);
	}
}

// ---------------------------------------------------------------------------------------------------------------- flags
static std::vector<Obj> flagsBase(int s1 = ST_HOME, int s2 = ST_HOME, int c1Slot = 0, int c1Side = 0, int c2Slot = 0, int c2Side = 0)
{
	return { flag(1, 0, 1500, s1, c1Slot, c1Side), flag(2, 0, -1500, s2, c2Slot, c2Side) };
}

static void flagCases()
{
	{   // attack and defence at the start
		auto out = run(MODE_CTF, flagsBase(), bots(1, std::vector<float>(6, 0.0f), 1400.0f), noFree());
		CHECK(countRoleObj(out, R_FETCH, oid(K_FLAG, 2)) == 2);
		CHECK(countRoleObj(out, R_GUARD, oid(K_FLAG, 1)) == 2);
	}
	{   // a dropped enemy flag is fetched
		auto out = run(MODE_CTF, flagsBase(ST_HOME, ST_DROPPED), bots(1, std::vector<float>(5, 0.0f), 100.0f), noFree());
		CHECK(countRole(out, R_FETCH) == 2);
	}
	{   // a dropped enemy flag about to fly home is not
		auto objs = flagsBase(ST_HOME, ST_DROPPED);
		objs[1].left = 1.5f;
		auto out = run(MODE_CTF, objs, bots(1, std::vector<float>(5, 0.0f), 100.0f), noFree());
		CHECK(countRole(out, R_FETCH) == 0);
	}
	{   // our dropped flag is returned by the nearest
		auto objs = flagsBase(ST_DROPPED);
		objs[0].y = 300.0f;
		auto bs = cat(cat(bots(1, { 0 }, 1000.0f, 1), bots(1, { 0 }, 400.0f, 2)), bots(1, { 0 }, -800.0f, 3));
		auto out = run(MODE_CTF, objs, bs, noFree());
		CHECK(countRole(out, R_RETURN) == 1 && out[at(bs, 2)].role == R_RETURN);
	}
	{   // the other side carries ours: three hunt
		auto objs = flagsBase(ST_CARRIED, ST_HOME, 20, 2);
		objs[0].y = 0.0f;
		auto out = run(MODE_CTF, objs, bots(1, { 0, 10, 20, 30, 40, 50 }, -100.0f), noFree());
		CHECK(countRole(out, R_HUNT) == 3);
	}
	{   // our carrier carries; two escort
		auto objs = flagsBase(ST_HOME, ST_CARRIED, 0, 0, 1, 1);
		objs[1].y = 0.0f;
		auto bs = bots(1, { 0, 10, 20, 30, 40, 50 }, -50.0f);
		bs[0].carryingObj = objs[1].id;
		auto out = run(MODE_CTF, objs, bs, noFree());
		CHECK(out[0].role == R_CARRY && out[0].obj == oid(K_FLAG, 2));
		CHECK(countRole(out, R_ESCORT) == 2);
	}
	{   // the free share never frees a fetcher
		auto bs = bots(1, std::vector<float>(4, 0.0f), 100.0f);
		bs[0].curObj = oid(K_FLAG, 2);
		bs[0].curRole = R_FETCH;
		Params p;
		p.freePct = 75;
		p.maxNew = 99;
		auto out = run(MODE_CTF, flagsBase(ST_HOME, ST_DROPPED), bs, p);
		CHECK(out[0].role == R_FETCH);
	}
}

// ---------------------------------------------------------------------------------------------------------------- validity
static void validityCases()
{
	Obj open = point(1, 2, 0, 0);
	Obj mine = point(2, 1, 0, 0);
	CHECK(roleValid(&open, R_TAKE, 1, 1));
	CHECK(!roleValid(&mine, R_TAKE, 1, 1));
	CHECK(roleValid(&mine, R_HOLD, 1, 1));
	CHECK(!roleValid(&mine, R_RETAKE, 1, 1));         // quiet and empty
	mine.nIn[2] = 1;
	CHECK(roleValid(&mine, R_RETAKE, 1, 1));
	mine.nIn[2] = 0;
	mine.state = ST_TAKEN;
	mine.taker = 1;                                    // its own side building it back up: no threat
	CHECK(!roleValid(&mine, R_RETAKE, 1, 1));
	mine.taker = 2;
	CHECK(roleValid(&mine, R_RETAKE, 1, 1));
	Obj up = uplink(0, 0, ST_CARRIED, 5, 2);
	CHECK(roleValid(&up, R_HUNT, 1, 1));
	CHECK(!roleValid(&up, R_FETCH, 1, 1));
	CHECK(!roleValid(&up, R_ESCORT, 1, 1));
	CHECK(!roleValid(nullptr, R_TAKE, 1, 1));
	Obj f = flag(1, 0, 0, ST_DROPPED);
	CHECK(roleValid(&f, R_RETURN, 1, 1));
	CHECK(roleValid(&f, R_FETCH, 2, 1));
	CHECK(!roleValid(&f, R_FETCH, 1, 1));
	CHECK(!roleValid(&f, R_GUARD, 1, 1));              // it is not at home
	f.left = 1.0f;
	CHECK(!roleValid(&f, R_RETURN, 1, 1));              // it flies home first
}

// ---------------------------------------------------------------------------------------------------------------- strategy (CHANGE 29)
static Obj szone(int n, int owner, float x, float y, int mayTake = 3, int defenders = 0)
{
	Obj o = point(n, owner, x, y);
	o.radius = 1408.0f;
	o.reach = 192.0f;
	o.mayTake = mayTake;
	o.defenders = defenders;
	return o;
}

static Obj building(int index, int owner, int bkind, int bstate, float x, float y, bool hurt = false)
{
	Obj o;
	o.id = BUILDING_ID_BASE + index;
	o.kind = K_BUILDING;
	o.number = index;
	o.owner = owner;
	o.x = x;
	o.y = y;
	o.radius = 100.0f;
	o.reach = 72.0f;
	o.bkind = bkind;
	o.bstate = bstate;
	o.hurt = hurt;
	return o;
}

static void strategyCases()
{
	{   // a zone whose iuser4 lacks the side is not taken by it; the other side may
		std::vector<Obj> objs = { szone(1, 0, 3000, 0, 2) };
		auto out = run(MODE_STRATEGY, objs, bots(1, { 0, 10, 20 }), noFree());
		CHECK(countRole(out, R_TAKE) == 0);
		out = run(MODE_STRATEGY, objs, bots(2, { 0, 10, 20 }), noFree());
		CHECK(countRole(out, R_TAKE) == 2);
	}
	{   // the same zone in Assault: iuser4 is not read there (mayTake stays 3), nothing changes
		auto out = run(MODE_ASSAULT, { point(1, 0, 3000, 0) }, bots(1, { 0, 10, 20 }), noFree());
		CHECK(countRole(out, R_TAKE) == 2);
	}
	{   // a neutral zone with defenders alive: cleared by a group (one more than its defenders, at least 3, at most the cap)
		std::vector<Obj> objs = { szone(1, 1, 0, 0), szone(2, 0, 3000, 0, 0, 3) };
		auto out = run(MODE_STRATEGY, objs, bots(1, std::vector<float>(6, 0.0f)), noFree());
		CHECK(countRoleObj(out, R_CLEAR, oid(K_POINT, 2)) == 4);
		CHECK(countRole(out, R_TAKE) == 0);
	}
	{   // too few bots to go together: nobody walks into the defenders
		std::vector<Obj> objs = { szone(1, 1, 0, 0), szone(2, 0, 3000, 0, 0, 5) };
		auto out = run(MODE_STRATEGY, objs, bots(1, { 0, 10 }), noFree());
		CHECK(countRole(out, R_CLEAR) == 0);
	}
	{   // of two defended zones the one nearer the side's own is cleared first
		std::vector<Obj> objs = { szone(1, 1, 0, 0), szone(2, 0, 9000, 0, 0, 2), szone(3, 0, 3000, 0, 0, 2) };
		auto out = run(MODE_STRATEGY, objs, bots(1, std::vector<float>(5, 0.0f)), noFree());
		CHECK(countRoleObj(out, R_CLEAR, oid(K_POINT, 3)) == 3);
		CHECK(countRoleObj(out, R_CLEAR, oid(K_POINT, 2)) == 0);
	}
	{   // the posts scale with the side: 64 bots, a neutral zone wants 2 x 4, and the cap on one zone is 4 x 4
		auto bs = bots(1, std::vector<float>(64, 0.0f));
		auto out = run(MODE_STRATEGY, { szone(1, 0, 3000, 0) }, bs, noFree());
		CHECK(countRole(out, R_TAKE) == 8);
		out = run(MODE_STRATEGY, { szone(1, 2, 3000, 0) }, bs, noFree());
		CHECK(countRole(out, R_TAKE) == 12);
		CHECK(strategyScale(16) == 1 && strategyScale(32) == 2 && strategyScale(64) == 4);
	}
	{   // the free share is kept in Strategy too
		Params p;
		p.maxNew = 99;
		auto out = run(MODE_STRATEGY, { szone(1, 2, 0, 0), szone(2, 0, 500, 0), szone(3, 0, 1000, 0) }, bots(1, std::vector<float>(8, 0.0f)), p);
		CHECK(countRole(out, R_NONE) >= 2);
	}
	{   // the other side's truck draws three attackers, its barracks two
		std::vector<Obj> objs = { szone(1, 1, 0, 0), building(100, 2, BK_TRUCK, BS_DONE, 6000, 0), building(101, 2, BK_BARRACKS, BS_DONE, 5000, 0) };
		auto out = run(MODE_STRATEGY, objs, bots(1, std::vector<float>(10, 0.0f)), noFree());
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 100) == 3);
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 101) == 2);
	}
	{   // of three enemy barracks the two nearest the side's zones are attacked; a wreck is nobody's target
		std::vector<Obj> objs = { szone(1, 1, 0, 0), building(101, 2, BK_BARRACKS, BS_DONE, 9000, 0), building(102, 2, BK_BARRACKS, BS_DONE, 2000, 0),
			building(103, 2, BK_BARRACKS, BS_FRAME, 4000, 0), building(104, 2, BK_BARRACKS, BS_WRECK, 1000, 0) };
		auto out = run(MODE_STRATEGY, objs, bots(1, std::vector<float>(12, 0.0f)), noFree());
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 102) == 2);
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 103) == 2);
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 101) == 0);
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 104) == 0);
	}
	{   // a frame of the side: a couple of builders, never more; the other side's bots do not build it
		std::vector<Obj> objs = { szone(1, 1, 0, 0), building(100, 1, BK_REFINERY, BS_FRAME, 500, 0) };
		auto out = run(MODE_STRATEGY, objs, bots(1, std::vector<float>(10, 0.0f)), noFree());
		CHECK(countRoleObj(out, R_BUILD, BUILDING_ID_BASE + 100) == 2);
		out = run(MODE_STRATEGY, objs, bots(2, std::vector<float>(10, 0.0f)), noFree());
		CHECK(countRole(out, R_BUILD) == 0);
	}
	{   // five frames and one side of 20: the barracks and the refinery are built first, two frames at once
		std::vector<Obj> objs = { szone(1, 1, 0, 0), building(100, 1, BK_SANDBAGS, BS_FRAME, 100, 0), building(101, 1, BK_ARMORY, BS_FRAME, 200, 0),
			building(102, 1, BK_BARRACKS, BS_FRAME, 3000, 0), building(103, 1, BK_REFINERY, BS_FRAME, 2500, 0), building(104, 1, BK_LAB, BS_FRAME, 300, 0) };
		auto out = run(MODE_STRATEGY, objs, bots(1, std::vector<float>(20, 0.0f)), noFree());
		CHECK(countRole(out, R_BUILD) == 4);
		CHECK(countRoleObj(out, R_BUILD, BUILDING_ID_BASE + 102) == 2);
		CHECK(countRoleObj(out, R_BUILD, BUILDING_ID_BASE + 103) == 2);
	}
	{   // a building of the side that is being hurt is defended (the truck by three); one that is not, by nobody
		std::vector<Obj> objs = { szone(1, 1, 0, 0), building(100, 1, BK_TRUCK, BS_DONE, 500, 0, true), building(101, 1, BK_ARMORY, BS_DONE, 600, 0, false) };
		auto out = run(MODE_STRATEGY, objs, bots(1, std::vector<float>(10, 0.0f)), noFree());
		CHECK(countRoleObj(out, R_DEFEND, BUILDING_ID_BASE + 100) == 3);
		CHECK(countRoleObj(out, R_DEFEND, BUILDING_ID_BASE + 101) == 0);
	}
	{   // the posts' validity
		Obj z = szone(1, 0, 0, 0, 2);
		CHECK(!roleValid(&z, R_TAKE, 1, 1));
		CHECK(roleValid(&z, R_TAKE, 2, 1));
		Obj f = building(100, 1, BK_BARRACKS, BS_FRAME, 0, 0);
		CHECK(roleValid(&f, R_BUILD, 1, 1));
		CHECK(!roleValid(&f, R_BUILD, 2, 1));
		CHECK(roleValid(&f, R_ATTACK, 2, 1));
		CHECK(!roleValid(&f, R_ATTACK, 1, 1));
		f.bstate = BS_DONE;
		CHECK(!roleValid(&f, R_BUILD, 1, 1));
		CHECK(!roleValid(&f, R_DEFEND, 1, 1));
		f.hurt = true;
		CHECK(roleValid(&f, R_DEFEND, 1, 1));
		f.bstate = BS_WRECK;
		CHECK(!roleValid(&f, R_ATTACK, 2, 1));
	}
	{   // a big Strategy plan of 128 bots, 9 zones and 40 buildings stays within the planner's arrays
		std::vector<Obj> objs;
		for (int i = 1; i <= 9; i++)
			objs.push_back(szone(i, i <= 2 ? 1 : (i >= 8 ? 2 : 0), static_cast<float>(i * 3000), 0.0f, 3, (i > 2 && i < 8) ? 3 : 0));
		for (int i = 0; i < 40; i++)
			objs.push_back(building(200 + i, 1 + i % 2, 1 + i % 10, i % 3 == 0 ? BS_FRAME : BS_DONE, static_cast<float>(i * 500), 800.0f, i % 4 == 0));
		std::vector<Bot> bs = cat(bots(1, std::vector<float>(64, 100.0f)), bots(2, std::vector<float>(64, 27000.0f), 0.0f, 65));
		Params p;
		auto out = run(MODE_STRATEGY, objs, bs, p);
		int given = 0;
		for (const Assign& a : out)
			given += a.role != R_NONE ? 1 : 0;
		CHECK(given > 0 && given <= 96);
	}
}

// ---------------------------------------------------------------------------------------------------------------- orders (CHANGE 30)
static Obj lzone(int n, int owner, float x, float y, int links, int defenders = 0)
{
	Obj o = szone(n, owner, x, y, owner == 0 && defenders > 0 ? 0 : 3, defenders);
	o.links = links;
	return o;
}

static Order order(int slot, int side, int kind, int serial, float x = 0.0f, float y = 0.0f, float radius = 0.0f, float leash = 0.0f)
{
	Order o;
	o.slot = slot;
	o.side = side;
	o.kind = kind;
	o.serial = serial;
	o.x = x;
	o.y = y;
	o.radius = radius;
	o.leash = leash;
	return o;
}

static void blockerCases()
{	// STRATEGY.txt 12.2: an enemy building that keeps the side out of a zone is attacked, a barricade too; one that does not is left
	Obj tower = building(1, 2, BK_TOWER, BS_DONE, 3000, 0);
	Obj wall = building(2, 2, BK_SANDBAGS, BS_DONE, 3200, 0);
	Obj far_ = building(3, 2, BK_REFINERY, BS_DONE, 9000, 0);
	tower.zblock = 1;
	wall.zblock = 1;
	auto out = run(MODE_STRATEGY, { lzone(1, 1, 0, 0, 3), tower, wall, far_ }, bots(1, std::vector<float>(8, 0.0f)), noFree());
	CHECK(countRoleObj(out, R_ATTACK, tower.id) > 0);
	CHECK(countRoleObj(out, R_ATTACK, wall.id) > 0);
	CHECK(countRoleObj(out, R_ATTACK, far_.id) == 0);
}

static void orderCases()
{
	{   // the defended zone the links join to the side is cleared, though another is nearer the side's own
		std::vector<Obj> objs = { lzone(1, 1, 0, 0, 3), lzone(2, 0, 9000, 0, 1, 2), lzone(3, 0, 3000, 0, 2, 2) };
		auto out = run(MODE_STRATEGY, objs, bots(1, std::vector<float>(5, 0.0f)), noFree());
		CHECK(countRoleObj(out, R_CLEAR, oid(K_POINT, 2)) == 3);
		CHECK(countRoleObj(out, R_CLEAR, oid(K_POINT, 3)) == 0);
		// and the other side clears the one joined to it
		out = run(MODE_STRATEGY, { lzone(1, 2, 0, 0, 3), objs[1], objs[2] }, bots(2, std::vector<float>(5, 0.0f)), noFree());
		CHECK(countRoleObj(out, R_CLEAR, oid(K_POINT, 3)) == 3);
		CHECK(countRoleObj(out, R_CLEAR, oid(K_POINT, 2)) == 0);
	}
	{   // a defended zone no link joins to the side: nobody walks into it
		std::vector<Obj> objs = { lzone(1, 1, 0, 0, 1), lzone(2, 0, 3000, 0, 2, 2) };
		auto out = run(MODE_STRATEGY, objs, bots(1, std::vector<float>(6, 0.0f)), noFree());
		CHECK(countRole(out, R_CLEAR) == 0);
	}
	{   // no zone publishes links (an st_zones before them, every vuser2 0): the nearest are cleared, as before
		std::vector<Obj> objs = { lzone(1, 1, 0, 0, 0), lzone(2, 0, 9000, 0, 0, 2), lzone(3, 0, 3000, 0, 0, 2) };
		auto out = run(MODE_STRATEGY, objs, bots(1, std::vector<float>(5, 0.0f)), noFree());
		CHECK(countRoleObj(out, R_CLEAR, oid(K_POINT, 3)) == 3);
	}
	{   // a commanded bot is no bot of the plan: given nothing, and the zone draws another in its place
		std::vector<Bot> bs = bots(1, { 0, 10, 20, 30 });
		bs[0].commanded = true;
		auto out = run(MODE_STRATEGY, { szone(1, 0, 3000, 0) }, bs, noFree());
		CHECK(out[0].role == R_NONE);
		CHECK(countRole(out, R_TAKE) == 2);
		bs[1].commanded = true;
		bs[2].commanded = true;
		out = run(MODE_STRATEGY, { szone(1, 0, 3000, 0) }, bs, noFree());
		CHECK(countRole(out, R_TAKE) == 1);
		CHECK(out[0].role == R_NONE && out[1].role == R_NONE && out[2].role == R_NONE);
	}
	{   // a commanded bot standing in a zone counts there as a player does: one bot fewer is sent
		std::vector<Bot> bs = bots(1, { 3000, 0, 10, 20 });
		std::vector<Obj> objs = { szone(1, 0, 3000, 0) };
		objs[0].nIn[1] = 1;
		bs[0].commanded = true;
		auto out = run(MODE_STRATEGY, objs, bs, noFree());
		CHECK(countRole(out, R_TAKE) == 1);
		CHECK(out[0].role == R_NONE);
	}
	{   // the free quarter is a quarter of the bots of the plan, not of the commanded ones too
		std::vector<Bot> bs = bots(1, std::vector<float>(8, 0.0f));
		for (int i = 0; i < 4; i++)
			bs[i].commanded = true;
		Params p;
		p.maxNew = 99;
		auto out = run(MODE_STRATEGY, { szone(1, 0, 500, 0), szone(2, 0, 900, 0), szone(3, 0, 1300, 0) }, bs, p);
		CHECK(countRole(out, R_NONE) == 4 + 1);
	}
	{   // the order a bot plays: its own slot and side, playable, the newest
		std::vector<Order> os = { order(3, 1, O_MOVE, 5), order(3, 1, O_DEFEND, 9), order(3, 2, O_HOLD, 12), order(4, 1, O_ATTACKMOVE, 20),
			order(3, 1, O_BOARD, 30) };
		const Order* o = orderFor(os.data(), static_cast<int>(os.size()), 3, 1);
		CHECK(o != nullptr && o->kind == O_DEFEND && o->serial == 9);
		CHECK(orderFor(os.data(), static_cast<int>(os.size()), 3, 2) != nullptr && orderFor(os.data(), static_cast<int>(os.size()), 3, 2)->kind == O_HOLD);
		CHECK(orderFor(os.data(), static_cast<int>(os.size()), 5, 1) == nullptr);
		CHECK(orderFor(os.data(), static_cast<int>(os.size()), 3, 0) == nullptr);
		CHECK(orderFor(nullptr, 0, 3, 1) == nullptr);
		std::vector<Order> later = { order(7, 2, O_BOARD, 1), order(7, 2, O_UNLOAD, 2), order(7, 2, O_BUILD, 3), order(7, 2, O_RELEASE, 4), order(7, 2, 99, 5) };
		CHECK(orderFor(later.data(), static_cast<int>(later.size()), 7, 2) == nullptr);
		CHECK(orderPlayable(O_MOVE) && orderPlayable(O_FOLLOW) && !orderPlayable(O_NONE) && !orderPlayable(O_BOARD) && !orderPlayable(O_RELEASE));
	}
	{   // how each order is played
		OrderShape s = orderShape(order(1, 1, O_MOVE, 1));
		CHECK(s.hold && !s.track && s.quiet && s.leash < 0.0f && s.here == ORDER_REACH * 0.75f);
		CHECK(!orderSeeksFight(s, false, false));
		CHECK(orderSeeksFight(s, false, true));
		CHECK(orderSeeksFight(s, true, false));
		CHECK(!orderMayChase(s, 10.0f));
		s = orderShape(order(1, 1, O_ATTACKMOVE, 1, 0, 0, 1408.0f));
		CHECK(s.hold && !s.quiet && s.leash == 0.0f && s.here == 1408.0f * ORDER_ZONE_SHARE);
		CHECK(orderSeeksFight(s, false, false) && orderMayChase(s, 99999.0f));
		s = orderShape(order(1, 1, O_CAPTURE, 1, 0, 0, 100.0f));
		CHECK(s.here == ORDER_REACH);
		s = orderShape(order(1, 1, O_DEFEND, 1));
		CHECK(s.leash == ORDER_LEASH && orderMayChase(s, 600.0f) && !orderMayChase(s, 601.0f));
		s = orderShape(order(1, 1, O_DEFEND, 1, 0, 0, 0, 250.0f));
		CHECK(s.leash == 250.0f && !orderMayChase(s, 300.0f));
		s = orderShape(order(1, 1, O_DEFEND, 1, 0, 0, 1408.0f));
		CHECK(s.leash == 1408.0f);
		s = orderShape(order(1, 1, O_HOLD, 1));
		CHECK(s.hold && s.leash < 0.0f && !orderMayChase(s, 0.0f) && orderSeeksFight(s, false, false));
		s = orderShape(order(1, 1, O_ATTACK, 1));
		CHECK(s.hold && s.face && !s.quiet);
		s = orderShape(order(1, 1, O_FOLLOW, 1));
		CHECK(!s.hold && s.track && s.here == ORDER_FOLLOW_NEAR && ORDER_FOLLOW_FAR > ORDER_FOLLOW_NEAR);
		CHECK(orderMayChase(s, 5000.0f));
		CHECK(!followPathStale(299.0f, 100.0f) && followPathStale(301.0f, 100.0f));
		CHECK(!followPathStale(600.0f, 2000.0f) && followPathStale(4300.0f, 300.0f));   // far off a little is nothing; gone by him: it is
		// off the waypoints: bot 7 of the log, 975 from its place, went to one 2492 from it
		CHECK(!offWaypointHelps(true, false, 975.0f, 2492.0f) && offWaypointHelps(true, true, 975.0f, 2492.0f));
		CHECK(offWaypointHelps(false, false, 975.0f, 2492.0f));      // any other order: as before
		CHECK(offWaypointHelps(true, false, 975.0f, 400.0f) && offWaypointHelps(true, false, 975.0f, 1125.0f) && !offWaypointHelps(true, false, 975.0f, 1126.0f));
		{   // a path that leads away: dropped once past 600, then past 1800, then never, and afresh at its place or once that is elsewhere
			Away a;
			float t = 0.0f;
			int cuts = 0;
			for (int i = 0; i < 6; i++) cuts += a.look(100.0f, true, 1000.0f, 0.0f, 0.0f, t += 0.25f);
			CHECK(cuts == 0);
			CHECK(a.look(100.0f, true, 1700.0f, 0.0f, 0.0f, t += 0.25f) && a.straight && a.drops == 1);
			CHECK(!a.look(-80.0f, false, 1500.0f, 0.0f, 0.0f, t += 4.0f) && a.straight);     // straight on, and nearer
			CHECK(!a.look(0.0f, false, 1500.0f, 0.0f, 0.0f, t += 5.1f) && !a.straight);      // nowhere: a path
			for (int i = 0; i < 18; i++) cuts += a.look(100.0f, true, 1500.0f, 0.0f, 0.0f, t += 0.25f);
			CHECK(cuts == 0 && a.look(100.0f, true, 1500.0f, 0.0f, 0.0f, t += 0.25f) && a.drops == 2);
			a.nowhere();
			for (int i = 0; i < 200; i++) cuts += a.look(100.0f, true, 1500.0f, 0.0f, 0.0f, t += 0.25f);
			CHECK(cuts == 0);                                                                // round a big building: no loop
			a.look(0.0f, true, 1500.0f, 1501.0f, 0.0f, t += 0.25f);
			CHECK(a.drops == 0);
			Away b;
			for (int i = 0; i < 400; i++) cuts += b.look(i % 2 ? 100.0f : -100.0f, true, 900.0f, 0.0f, 0.0f, t += 0.25f);
			CHECK(cuts == 0);                                                                // to and fro is not away
		}
		Order own = order(1, 1, O_FOLLOW, 1);
		own.radius = 1.0f;
		CHECK(orderMayChase(orderShape(own), ORDER_SPOT_LEASH) && !orderMayChase(orderShape(own), ORDER_SPOT_LEASH + 1.0f));
	}
	{   // a follower with a place of its own, and whom its leader shoots at (CHANGE 65)
		Order o = order(1, 1, O_FOLLOW, 1);
		CHECK(!orderHasSpot(o) && orderHelps(o) == 0);
		o.radius = 1.0f;
		o.leash = 57.0f;
		CHECK(orderHasSpot(o) && orderHelps(o) == 57 && ORDER_SPOT_FAR > ORDER_SPOT_NEAR);
		o.kind = O_DEFEND;
		CHECK(!orderHasSpot(o) && orderHelps(o) == 0);   // a defender's radius and leash stay what they were
	}
	{   // in every other mode the links are not read: a zone keeps 3, and Assault's plan is as it was
		Obj o;
		CHECK(o.links == 3);
		Bot b;
		CHECK(!b.commanded);
	}
}

static void timing()
{
	// 128 bots, 30 objectives: nothing near a frame's budget
	std::vector<Obj> objs;
	for (int i = 1; i <= 24; i++)
		objs.push_back(point(i, i % 3, static_cast<float>(i * 400), static_cast<float>((i % 5) * 300)));
	std::vector<Bot> bs = cat(bots(1, std::vector<float>(64, 100.0f)), bots(2, std::vector<float>(64, 9000.0f), 0.0f, 65));
	Params p;
	std::vector<Assign> out(bs.size());
	int sum = 0;

	for (int i = 0; i < 100; i++)
	{
		plan(MODE_ASSAULT, objs.data(), static_cast<int>(objs.size()), bs.data(), static_cast<int>(bs.size()), p, out.data());
		sum += countRole(out, R_TAKE);
	}

	CHECK(sum > 0);
}

// CHANGE 31: Strategy's vehicle seats
static void vehicleCases()
{
	CHECK(vehSeats(VT_TANK) == 3 && vehSeats(VT_APC) == 8 && vehSeats(VT_TRUCK) == 4 && vehSeats(VT_NONE) == 0);
	CHECK(vehSeatRole(VT_TANK, 1) == SR_DRIVER);
	CHECK(vehSeatRole(VT_TANK, 2) == SR_GUNNER);
	CHECK(vehSeatRole(VT_TANK, 3) == SR_GUN);
	CHECK(vehSeatRole(VT_APC, 2) == SR_GUNNER);
	CHECK(vehSeatRole(VT_APC, 5) == SR_PASSENGER);
	CHECK(vehSeatRole(VT_TRUCK, 4) == SR_PASSENGER);
	CHECK(vehSeatRole(VT_TRUCK, 5) == SR_NONE);
	CHECK(vehSeatRole(VT_TANK, 0) == SR_NONE);
	CHECK(vehSeatFires(SR_GUNNER) && vehSeatFires(SR_GUN) && !vehSeatFires(SR_PASSENGER) && !vehSeatFires(SR_DRIVER));
	// CHANGE 32: a bot at the wheel of a tank whose gunner's seat is empty is its gunner; any other driver fires nothing
	CHECK(vehRoleNow(VT_TANK, 1, false) == SR_GUNNER);
	CHECK(vehRoleNow(VT_TANK, 1, true) == SR_DRIVER);
	CHECK(vehRoleNow(VT_APC, 1, false) == SR_DRIVER && vehRoleNow(VT_TRUCK, 1, false) == SR_DRIVER);
	CHECK(vehRoleNow(VT_TANK, 2, false) == SR_GUNNER && vehRoleNow(VT_TANK, 3, true) == SR_GUN && vehRoleNow(VT_APC, 5, false) == SR_PASSENGER);
	CHECK(vehRange(VT_TANK, vehRoleNow(VT_TANK, 1, false)) == VEH_CANNON_RANGE);
	// the buggy's gunner is a gunner with an MG; the artillery's lays on marks
	CHECK(vehSeats(VT_BUGGY) == 3 && vehSeats(VT_ARTY) == 2);
	CHECK(vehSeatRole(VT_BUGGY, 1) == SR_DRIVER && vehSeatRole(VT_BUGGY, 2) == SR_GUNNER && vehSeatRole(VT_BUGGY, 3) == SR_PASSENGER);
	CHECK(vehSeatRole(VT_ARTY, 2) == SR_ARTY && !vehSeatFires(SR_ARTY));
	CHECK(vehRange(VT_BUGGY, SR_GUNNER) == VEH_MG_RANGE && vehRoleNow(VT_BUGGY, 1, false) == SR_DRIVER);
	constexpr int SLOT0 = 1 << 16;   // the gunner's target is the mark in slot 0
	CHECK(vehArtyFires(8, 1, SLOT0, true) && !vehArtyFires(8, 0, SLOT0, true) && !vehArtyFires(0, 3, SLOT0, true) && !vehArtyFires(8 | 4, 2, SLOT0, true) && !vehArtyFires(8 | 16, 2, SLOT0, true));
	CHECK(!vehArtyFires(8, 1, 0, true) && !vehArtyFires(8, 3, 0xFFFF, true) && !vehArtyFires(8, 3, 3 << 20, true) && vehArtyFires(8, 3, 8 << 16, true));   // CHANGE 40: his own aim is no target
	CHECK(vehArtyFires(8, 1, 0, false) && !vehArtyFires(8, 0, SLOT0, false) && !vehArtyFires(0, 3, 0, false));   // no designator plugin: any mark, as before
	// CHANGE 33: a vehicle is an enemy only of the other side's bots, standing and taking damage: never its own side's (the owner's
	// playtest: "my same team rcbots attack my own vehicles"), never nobody's, never for a bot of no side, never a wreck
	CHECK(vehIsEnemy(1, 2, false, true) && vehIsEnemy(2, 1, false, true));
	CHECK(!vehIsEnemy(1, 1, false, true) && !vehIsEnemy(2, 2, false, true));
	CHECK(!vehIsEnemy(1, 0, false, true) && !vehIsEnemy(0, 2, false, true) && !vehIsEnemy(3, 2, false, true));
	CHECK(!vehIsEnemy(1, 2, true, true) && !vehIsEnemy(1, 2, false, false));
	CHECK(vehRange(VT_TANK, SR_GUNNER) == VEH_CANNON_RANGE);
	CHECK(vehRange(VT_TANK, SR_GUN) == VEH_MG_RANGE);
	CHECK(vehRange(VT_APC, SR_GUNNER) == VEH_MG_RANGE);
	// the tank's cannon takes a tank at 2000 before a man at 1500; an MG the man at 1500 before a truck at 1000
	CHECK(vehTargetScore(2000.0f, VTK_VEHICLE, VT_TANK, SR_GUNNER) < vehTargetScore(1500.0f, VTK_INFANTRY, VT_TANK, SR_GUNNER));
	CHECK(vehTargetScore(1500.0f, VTK_INFANTRY, VT_APC, SR_GUNNER) < vehTargetScore(1000.0f, VTK_VEHICLE, VT_APC, SR_GUNNER));
	CHECK(vehTargetScore(800.0f, VTK_BUILDING, VT_TANK, SR_GUNNER) < vehTargetScore(800.0f, VTK_INFANTRY, VT_TANK, SR_GUNNER));
	// it fires once it has aimed VEH_SETTLE at one target
	CHECK(!vehMayFire(10.0f, 0.0f));
	CHECK(!vehMayFire(10.5f, 10.0f));
	CHECK(vehMayFire(10.0f + VEH_SETTLE, 10.0f));
	CHECK(vehUseSecond(VT_TANK, SR_GUNNER, VTK_INFANTRY));
	CHECK(!vehUseSecond(VT_TANK, SR_GUNNER, VTK_VEHICLE));
	CHECK(!vehUseSecond(VT_APC, SR_GUNNER, VTK_INFANTRY));
	// the factory and the depot are buildings of the plan; the truck stays kind 1
	CHECK(BK_LAST == 20 && BK_FACTORY == 13 && BK_DEPOT == 14 && !isBarricade(BK_FACTORY));
	{
		std::vector<Obj> objs = { szone(1, 1, 0, 0), building(100, 1, BK_FACTORY, BS_FRAME, 600, 0) };
		std::vector<Bot> bs = bots(1, std::vector<float>(8, 100.0f));
		Params p;
		std::vector<Assign> out(bs.size());
		plan(MODE_STRATEGY, objs.data(), static_cast<int>(objs.size()), bs.data(), static_cast<int>(bs.size()), p, out.data());
		CHECK(countRole(out, R_BUILD) > 0);
	}
}

// CHANGE 48: how many sides fight. Two is the default and what every case above ran with; here three and four.
static void sideCases()
{
	CHECK(g_sides == 2);
	CHECK(isSide(1) && isSide(2) && !isSide(0) && !isSide(3) && !isSide(99));
	CHECK(isFoe(1, 2) && isFoe(2, 1) && !isFoe(1, 1) && !isFoe(1, 0) && !isFoe(0, 1) && !isFoe(1, 3) && !isFoe(1, 99));
	CHECK(sideBit(1) == 1 && sideBit(2) == 2 && sideBit(3) == 0 && sideBit(0) == 0 && sideBits() == 3);

	{   // a third side is nobody while two fight: no post for its bot, nothing of it attacked
		std::vector<Obj> objs = { szone(1, 1, 0, 0), building(100, 3, BK_BARRACKS, BS_DONE, 500, 0) };
		auto out = run(MODE_STRATEGY, objs, cat(bots(3, { 0, 10 }), bots(1, { 0, 10, 20 }, 0.0f, 10)), noFree());
		CHECK(out[0].role == R_NONE && out[1].role == R_NONE);
		CHECK(countRole(out, R_ATTACK) == 0);
		CHECK(!vehIsEnemy(1, 3, false, true));
	}

	setSides(0);
	CHECK(g_sides == 2);   // no such cvar
	setSides(9);
	CHECK(g_sides == SIDES_MOST);
	CHECK(sideBit(3) == 4 && sideBit(4) == 8 && sideBits() == 15 && !isSide(5) && !isSide(99));

	for (int a = 1; a <= 4; a++)
	{
		for (int b = 0; b <= 5; b++)
			CHECK(vehIsEnemy(a, b, false, true) == (b >= 1 && b <= 4 && b != a));
	}

	{   // a zone side 3 may move is taken by side 3 alone; one it may not is not
		std::vector<Obj> objs = { szone(1, 0, 1000, 0, 4), szone(2, 0, 1000, 500, 8) };
		auto out = run(MODE_STRATEGY, objs, cat(cat(bots(1, { 0, 10 }), bots(3, { 0, 10 }, 0.0f, 10)), bots(4, { 0, 10 }, 0.0f, 20)), noFree());
		CHECK(out[0].role == R_NONE && out[1].role == R_NONE);
		CHECK(out[2].role == R_TAKE && out[2].obj == oid(K_POINT, 1) && out[3].role == R_TAKE && out[3].obj == oid(K_POINT, 1));
		CHECK(out[4].role == R_TAKE && out[4].obj == oid(K_POINT, 2) && out[5].role == R_TAKE && out[5].obj == oid(K_POINT, 2));
	}

	{   // whose hold: side 3 holds it at 0.6; side 4 wears it down; every other side is a foe in it
		Obj o = szone(1, 3, 0, 0, 15);
		o.holder = 3;
		o.progress = 0.6f;
		CHECK(holdOf(o, 3) == 0.6f && holdOf(o, 1) == -0.6f && holdOf(o, 4) == -0.6f);
		CHECK(!underAttack(o, 3));
		o.state = ST_TAKEN;
		o.taker = 4;
		CHECK(underAttack(o, 3) && roleValid(&o, R_RETAKE, 3, 1) && !roleValid(&o, R_RETAKE, 4, 1));
		o.state = ST_QUIET;
		o.taker = 0;
		o.nIn[1] = 1;
		o.nIn[2] = 2;
		o.nIn[4] = 1;
		CHECK(foesIn(o, 3) == 4 && foesIn(o, 1) == 3 && underAttack(o, 3));
	}

	{   // two command trucks to go for: the one nearest the side's zones gets the bots, the other none
		std::vector<Obj> objs = { szone(1, 1, 0, 0), building(100, 2, BK_TRUCK, BS_DONE, 4000, 0), building(101, 4, BK_TRUCK, BS_DONE, 1500, 0) };
		auto out = run(MODE_STRATEGY, objs, bots(1, { 0, 10, 20, 30, 40, 50 }), noFree());
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 101) == 3);
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 100) == 0);
	}

	{   // a side with nobody on it is out (CHANGE 53): the nearer truck and barracks are left, but what bars a zone is not
		std::vector<Obj> objs = { szone(1, 1, 0, 0), building(100, 2, BK_TRUCK, BS_DONE, 4000, 0), building(101, 4, BK_TRUCK, BS_DONE, 1500, 0),
			building(102, 4, BK_BARRACKS, BS_DONE, 1500, 200), building(103, 4, BK_BARRACKS, BS_DONE, 1500, 400) };
		objs[4].zblock = 1;
		setOut(8);
		auto out = run(MODE_STRATEGY, objs, bots(1, { 0, 10, 20, 30, 40, 50 }), noFree());
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 100) == 3);
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 101) == 0 && countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 102) == 0);
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 103) >= 1);
		CHECK(!roleValid(&objs[2], R_ATTACK, 1, 1) && roleValid(&objs[1], R_ATTACK, 1, 1) && roleValid(&objs[4], R_ATTACK, 1, 1));
		setSides(2);
		setOut(3);
		CHECK(g_out == 0 && !isOut(1) && !isOut(2));   // never with two sides
		setSides(4);
	}

	{   // what keeps side 3 out of a zone is attacked by side 3
		std::vector<Obj> objs = { szone(1, 3, 0, 0), building(100, 2, BK_ARMORY, BS_DONE, 900, 0), building(101, 2, BK_LAB, BS_DONE, 900, 300) };
		objs[1].zblock = 4;
		objs[2].zblock = 1;
		auto out = run(MODE_STRATEGY, objs, bots(3, { 0, 10, 20, 30 }), noFree());
		CHECK(countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 100) >= 1 && countRoleObj(out, R_ATTACK, BUILDING_ID_BASE + 101) == 0);
	}

	{   // four sides with ten bots each: every side gets posts, none in or for what is its own the wrong way round
		std::vector<Obj> objs;
		std::vector<Bot> bs;

		for (int s = 1; s <= 4; s++)
		{
			const float x = (s & 1) ? -3000.0f : 3000.0f;
			const float y = s <= 2 ? -3000.0f : 3000.0f;
			objs.push_back(szone(s, s, x, y, 15 & ~(1 << (s - 1))));
			objs.push_back(building(100 + s, s, BK_TRUCK, BS_DONE, x * 1.1f, y));
			objs.push_back(building(110 + s, s, BK_BARRACKS, BS_DONE, x, y * 1.1f, s == 4));
			std::vector<Bot> own = bots(s, std::vector<float>(10, x), y, s * 20);
			bs = cat(bs, own);
		}

		objs.push_back(szone(5, 0, 0, 0, 15));
		auto out = run(MODE_STRATEGY, objs, bs, noFree());
		int given[5] = {};

		for (size_t i = 0; i < bs.size(); i++)
		{
			if (out[i].role == R_NONE)
				continue;

			given[bs[i].side]++;

			for (const Obj& o : objs)
			{
				if (o.id != out[i].obj)
					continue;

				CHECK(roleValid(&o, out[i].role, bs[i].side, bs[i].slot));
				CHECK((out[i].role == R_ATTACK) == (o.kind == K_BUILDING && o.owner != bs[i].side));
			}
		}

		for (int s = 1; s <= 4; s++)
			CHECK(given[s] >= 5);

		CHECK(countRole(out, R_DEFEND) > 0);
	}

	{   // the order of a side-4 commander
		Order o;
		o.slot = 7;
		o.side = 4;
		o.kind = O_MOVE;
		o.serial = 1;
		CHECK(orderFor(&o, 1, 7, 4) == &o && orderFor(&o, 1, 7, 3) == nullptr);
		setSides(3);
		CHECK(orderFor(&o, 1, 7, 4) == nullptr);
	}

	setSides(2);
	CHECK(g_sides == 2);
}

int main()
{
	assaultCases();
	uplinkCases();
	flagCases();
	validityCases();
	strategyCases();
	orderCases();
	blockerCases();
	vehicleCases();
	sideCases();
	timing();
	std::printf("%d checks, %d failed\n", g_checks, g_fail);
	return g_fail == 0 ? 0 : 1;
}
