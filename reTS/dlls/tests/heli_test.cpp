/***
*  heli_test.cpp -- a Strategy helicopter's flight and its pilot's prediction with no game (h9_heli_move.h, which the server's
*  h9_heli_server.h and the client's h9_heli_pred.cpp both run). docs/STRATEGY.txt 8.11.
*
*  A made-up map (a floor, a slope, blocks: a wall, a roof to land on, a tower) answers the traces; the whole of it can stand anywhere
*  (the far corner of a +/-30,720 map). Checked: the hover holds; every key does what it says, without overshoot; the ground
*  cushion; the limits (a slow rotor, the ceiling, its own downwash, a hard bank); what a crash costs and when it is the end; the
*  same commands give the same body bit for bit, and nearly the same flight at any frame rate; the pilot's client is never
*  corrected while the two agree, at the origin and at the map's far corner, and a shove, a lost command and a teleport are
*  corrected and eased; the wire and the look; how evenly anyone else sees it from its packets.
*
*    cmake --build <dir> --target heli_test --config Release, then run heli_test
*    heli_test csv <file>     a flight's telemetry (the plot of tools/strategy/heli_plot.py)
*    heli_test measure        the numbers of the decision report: CPU a step, bytes a second, errors at +/-30,000
*
*  It prints each check that fails and ends with "PASS" or "FAIL" and the count, which it also returns.
*
*  By hand: cl /EHsc /O2 /Oy- heli_test.cpp, with the /Oy- (the project gives it to mp.dll, client.dll and this test). A bare 32 bit "cl /O2"
*  of MSVC 19.44 mixes up three registers in FlyPart's last velocity line (it adds up.x * vs + up.y * vu where lft.x * vs + up.x * vu is
*  written): the machine hardly answers W and 33 checks are wrong. A fault of the compiler, read in its listing (/FAs), not of this code:
*  /Od, /O1, /fp:strict and /Oy- are all right, and the checks pass on the code of h9_vehicle.cpp and h9_heli_pred.cpp as the DLLs' own
*  settings compile it (their .obj linked before this one's, link /FORCE). Do that again when the compiler or its settings change.
***/
#include "../h9_heli_move.h"

#include <chrono>
#include <stdio.h>
#include <string.h>
#include <vector>

// inside h9heli, so that its Body, Input, Wire and Predictor are the ones meant (h9_vehicle_move.h has its own)
namespace h9heli
{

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

struct Block
{
	V3 lo, hi;
};

// A floor at 0; a slope up along +y from y 6000 (one in four); blocks: a long wall across +x at x 5000, a roof 400 high to land on at
// x -3000, a thin tower at y -4000. Everything is `base` away from the origin. A trace stops 1/32 short of what it meets, as the
// engine's does.
struct Map : World
{
	V3 base = {0, 0, 0};
	std::vector<Block> blocks;
	std::vector<h9veh::Other> others; // ground vehicles and wrecks, met hull against hull (mp.dll change 140)
	int lines = 0, boxes = 0;
	float steep = 0.25f; // the slope

	explicit Map(V3 at = Make(0, 0, 0)) : base(at)
	{
		blocks.push_back({Make(5000, -3000, 0), Make(5100, 3000, 1500)});
		blocks.push_back({Make(-3400, -400, 0), Make(-2600, 400, 400)});
		blocks.push_back({Make(-60, -4060, 0), Make(60, -3940, 900)});
	}
	// a segment against the half-space under a plane n.p = d (grown by `grow` along n): the entry
	static bool Plane(const V3& from, const V3& to, const V3& n, float d, float& fraction, bool& inside)
	{
		const float a = Dot(from, n) - d, b = Dot(to, n) - d;
		inside = a < 0;
		if (inside || b >= 0 || a - b < 1e-9f)
			return false;
		fraction = a / (a - b);
		return true;
	}
	static bool Slab(const V3& from, const V3& to, const V3& lo, const V3& hi, float& fraction, V3& normal, bool& inside)
	{
		const float a[3] = {from.x, from.y, from.z}, d[3] = {to.x - from.x, to.y - from.y, to.z - from.z};
		const float l[3] = {lo.x, lo.y, lo.z}, h[3] = {hi.x, hi.y, hi.z};
		float enter = -1, leave = 2, sign = 0;
		int axis = -1;
		inside = true;
		for (int i = 0; i < 3; i++)
		{
			if (a[i] <= l[i] || a[i] >= h[i])
				inside = false;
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
	void Sweep(const V3& fromWorld, const V3& toWorld, float grow, Trace& tr)
	{
		const V3 from = Sub(fromWorld, base), to = Sub(toWorld, base);
		tr = Trace();
		float best = 1;
		V3 normal = Make(0, 0, 0);
		int ent = 0;
		float f;
		bool inside;
		// the floor, and the slope (its plane counts only beyond y 6000, where it is above the floor)
		if (Plane(from, to, Make(0, 0, 1), grow, f, inside))
			best = f, normal = Make(0, 0, 1);
		else if (inside)
			tr.startSolid = true;
		const V3 sn = Norm(Make(0, -steep, 1));
		const float sd = Dot(Make(0, 6000, 0), sn) + grow * (fabsf(sn.y) + fabsf(sn.z));
		if (Plane(from, to, sn, sd, f, inside))
		{
			const V3 at = Add(from, Mul(Sub(to, from), f));
			if (at.y > 6000 - grow && f < best)
				best = f, normal = sn;
		}
		else if (inside && from.y > 6000)
			tr.startSolid = true;
		for (size_t i = 0; i < blocks.size(); i++)
		{
			V3 n = Make(0, 0, 0);
			const V3 g = Make(grow, grow, grow);
			if (!Slab(from, to, Sub(blocks[i].lo, g), Add(blocks[i].hi, g), f, n, inside))
				continue;
			if (inside)
			{
				tr.startSolid = true;
				continue;
			}
			if (f < best)
				best = f, normal = n, ent = (int)i + 1;
		}
		const float length = Len(Sub(to, from));
		if (best < 1 && length > 0)
			best = Max(0, best - 0.03125f / length);
		tr.fraction = best;
		tr.normal = normal;
		tr.ent = ent;
		tr.end = Add(fromWorld, Mul(Sub(toWorld, fromWorld), best));
	}
	void Line(const V3& from, const V3& to, bool things, Trace& tr) override
	{
		lines++;
		Sweep(from, to, 0, tr);
	}
	void Box(const V3& from, const V3& to, Trace& tr) override
	{
		boxes++;
		Sweep(from, to, 32, tr);
	}
	int Others(const V3& at, float reach, h9veh::Other* out, int max) override
	{
		int n = 0;
		for (const h9veh::Other& o : others)
			if (n < max)
				out[n++] = o;
		return n;
	}
};

static bool Bits(const Body& a, const Body& b)
{
	const Wire x = Pack(0, a, Env()), y = Pack(0, b, Env());
	return memcmp(x.f, y.f, sizeof(x.f)) == 0 && x.flags == y.flags;
}

static const Spec& S = SpecOf();

// ---- flying by a script --------------------------------------------------------------------------------------------------------------

struct Pilot
{
	Map* map;
	Body b;
	Env env;
	Events all;
	float t = 0;
	int ms = 10;
	explicit Pilot(Map* m, V3 at = Make(0, 0, 0), float yaw = 0) : map(m)
	{
		env.ceiling += m->base.z;
		Place(S, *map, b, Add(m->base, at), yaw);
	}
	// flies `seconds` with these keys, looking along `look` degrees (negative: no look)
	void Fly(float seconds, int buttons, float look = -1, bool pilot = true)
	{
		const int n = (int)(seconds * 1000 / ms + 0.5f);
		for (int i = 0; i < n; i++)
		{
			Events ev;
			FlyStep(S, env, *map, b, InputOf(buttons, look < 0 ? 0 : LookOfYaw(look), pilot), ms * 0.001f, ev);
			all.Add(ev);
			t += ms * 0.001f;
		}
	}
	float Height() const { return b.origin.z - map->base.z; }
	// in a steady hover `height` up, at once
	void Hover(float height)
	{
		b = Body();
		b.origin = Add(map->base, Make(0, 0, height));
		b.rotor = 1;
		b.collective = S.hoverCollective;
		b.engine = true;
		b.grounded = false;
	}
	// up to `height` and steady there
	void TakeOff(float height)
	{
		Fly(S.spoolUp + 0.2f, 0);
		for (int i = 0; i < 4000 && Height() < height; i++)
			Fly(0.01f, BTN_JUMP, b.yaw);
		Fly(3, 0, b.yaw);
	}
};

static void TestHover()
{
	printf("hover\n");
	Map map;
	Pilot p(&map);
	Expect(p.b.grounded, "it is put down on its skids");
	Expect(fabsf(p.Height()) < 0.1f, "at the floor");
	p.Fly(2, BTN_JUMP);
	Expect(p.b.grounded && p.Height() < 0.2f, "a rotor at half speed lifts nothing");
	p.Fly(2.5f, BTN_JUMP);
	Expect(!p.b.grounded && p.Height() > 5, "at full speed it lifts off");
	while (p.Height() < 600)
		p.Fly(0.05f, BTN_JUMP, 0);
	Expect(fabsf(p.b.vel.z - S.climb) < 25, "it climbs at the type's climb");
	p.Fly(3, 0, 0);
	const float held = p.Height();
	float lo = held, hi = held, tilt = 0, drift = 0;
	const V3 at = p.b.origin;
	for (int i = 0; i < 600; i++)
	{
		p.Fly(0.1f, 0, 0);
		lo = p.Height() < lo ? p.Height() : lo;
		hi = p.Height() > hi ? p.Height() : hi;
		tilt = Max(tilt, Max(fabsf(p.b.pitch), fabsf(p.b.roll)));
		drift = Max(drift, Len(Sub(p.b.origin, at)));
	}
	printf("  a minute's hover: height %.2f..%.2f, tilt %.4f, drift %.3f, collective %.3f\n", lo, hi, tilt, drift, p.b.collective);
	Expect(hi - lo < 1.0f, "a minute's hover keeps its height within a unit");
	Expect(tilt < 0.01f && drift < 1.0f, "level and in place");
	Expect(fabsf(p.b.collective - S.hoverCollective) < 0.01f, "at the hover's collective");
	Expect(p.all.landed < 30 && p.all.struck == 0 && p.all.tips == 0, "nothing was struck");
}

static void TestKeys()
{
	printf("keys\n");
	Map map;
	Pilot p(&map, Make(-28000, -12000, 0));
	p.TakeOff(800);
	const float h0 = p.Height();
	// W: nose down, no overshoot, forward, height kept
	float least = 0, lowest = h0, highest = h0;
	float at3 = 0;
	for (int i = 0; i < 1200; i++)
	{
		p.Fly(0.01f, BTN_FORWARD, 0);
		least = p.b.pitch < least ? p.b.pitch : least;
		lowest = p.Height() < lowest ? p.Height() : lowest;
		highest = p.Height() > highest ? p.Height() : highest;
		if (i == 299)
			at3 = p.b.vel.x;
	}
	const float top = p.b.vel.x;
	printf("  W: pitch %.2f (least %.2f), 3 s %.0f, 12 s %.0f units a second, height %.1f..%.1f from %.1f\n", p.b.pitch, least, at3, top, lowest, highest, h0);
	Expect(fabsf(p.b.pitch + S.tiltForward) < 0.2f, "W leans the nose down by the type's tilt");
	Expect(least > -S.tiltForward - 0.3f, "without overshoot");
	Expect(top > 1000 && top < 1350, "its top speed is 1000 to 1350");
	// the gunship's Spec: the same keys, a tenth quicker and steady with them
	{
		const Spec& g = SpecOf(TYPE_GUNSHIP);
		Pilot q(&map);
		q.Hover(800);
		for (int i = 0; i < 3000; i++)
		{
			Events ev;
			FlyStep(g, q.env, map, q.b, InputOf(BTN_FORWARD, LookOfYaw(0), true), 0.01f, ev);
		}
		const float fast = Len(q.b.vel);
		printf("  the gunship's top speed %.0f\n", fast);
		Expect(fast > top * 1.04f && fast < top * 1.25f, "the gunship is a little quicker");
		for (int i = 0; i < 600; i++)
		{
			Events ev;
			FlyStep(g, q.env, map, q.b, InputOf(0, LookOfYaw(0), true), 0.01f, ev);
		}
		Expect(Len(q.b.vel) < 30 && !q.b.grounded, "keys let go, it stops and hovers");
	}
	Expect(at3 > 550, "three seconds reach 550");
	Expect(h0 - lowest < 30 && highest - h0 < 30, "the height holds within 30 through the dash");
	Expect(fabsf(p.b.vel.y) < 1, "straight");
	// let go: it brakes itself to a hover
	p.Fly(6, 0, 0);
	printf("  let go, 6 s later: %.1f units a second, pitch %.2f\n", Len(p.b.vel), p.b.pitch);
	Expect(Len(p.b.vel) < 60, "six seconds after letting go it is nearly stopped");
	p.Fly(6, 0, 0);
	Expect(Len(p.b.vel) < 8 && fabsf(p.b.pitch) < 1, "and then hovers level");
	// S, A, D
	p.Fly(3, BTN_BACK, 0);
	Expect(p.b.vel.x < -200 && p.b.pitch > S.tiltBack - 1, "S flies it backwards, nose up");
	p.Fly(10, 0, 0);
	p.Fly(3, BTN_MOVELEFT, 0);
	Expect(p.b.vel.y > 200 && p.b.roll < -S.tiltSide + 1.5f, "A slides it left, left side down");
	p.Fly(10, 0, 0);
	p.Fly(3, BTN_MOVERIGHT, 0);
	Expect(p.b.vel.y < -200 && p.b.roll > S.tiltSide - 1.5f, "D slides it right");
	p.Fly(10, 0, 0);
	// the look: the nose follows, no faster than the type's rate, and stops on it
	float fastest = 0, past = 0;
	for (int i = 0; i < 400; i++)
	{
		p.Fly(0.01f, 0, 135);
		fastest = Max(fastest, fabsf(p.b.yawRate));
		past = Max(past, AngleDiff(p.b.yaw, 135));
	}
	printf("  look 135: yaw %.2f, fastest %.1f degrees a second, past it by %.3f\n", p.b.yaw, fastest, past);
	Expect(fabsf(AngleDiff(p.b.yaw, 135)) < 0.5f, "the nose turns to where he looks");
	Expect(fastest < S.yawRate * 1.02f && fastest > S.yawRate * 0.8f, "at the type's rate");
	Expect(past < 0.05f, "and does not swing past");
	p.Fly(0.5f, 0, 350);
	Expect(AngleDiff(p.b.yaw, 135) < -20 && AngleDiff(p.b.yaw, 135) > -90, "it turns the short way round");
	p.Fly(3, 0, 350);
	// jump and duck
	p.Fly(4, 0, 0);
	p.Fly(3, BTN_JUMP, 0);
	Expect(fabsf(p.b.vel.z - S.climb) < 25, "jump climbs");
	p.Fly(3, BTN_DUCK, 0);
	Expect(fabsf(p.b.vel.z + S.sink) < 25, "duck sinks");
	p.Fly(2, BTN_JUMP | BTN_DUCK, 0);
	Expect(fabsf(p.b.vel.z) < 20, "both: neither");
	// a turn at speed: it banks into it and the flight follows the nose
	p.Fly(6, BTN_FORWARD, 0);
	float bank = 0;
	for (int i = 0; i < 300; i++)
	{
		p.Fly(0.01f, BTN_FORWARD, 90);
		bank = p.b.roll < bank ? p.b.roll : bank;
	}
	p.Fly(3, BTN_FORWARD, 90);
	printf("  a left turn at speed: banked %.1f, then flying %.0f, %.0f\n", bank, p.b.vel.x, p.b.vel.y);
	Expect(bank < -5, "a left turn at speed banks it left");
	Expect(p.b.vel.y > 800 && fabsf(p.b.vel.x) < 200, "and the flight comes round to the nose");
	Expect(p.all.struck == 0 && p.all.tips == 0, "nothing was struck");
}

// The VTOL gunship's Spec (8.11.9): it hovers as they do, its fans lean and its wings carry it as it gathers speed.
static void TestVtol()
{
	printf("the VTOL's tilting fans:\n");
	Map map;
	const Spec& v = SpecOf(TYPE_VTOL);
	const Spec& g = SpecOf(TYPE_GUNSHIP);
	auto fly = [&](const Spec& s, Pilot& q, float seconds, int keys, float& low, float& high) {
		low = high = q.b.origin.z;
		for (int i = 0; i < (int)(seconds * 100); i++)
		{
			Events ev;
			FlyStep(s, q.env, map, q.b, InputOf(keys, LookOfYaw(0), true), 0.01f, ev);
			low = fminf(low, q.b.origin.z), high = fmaxf(high, q.b.origin.z);
		}
	};
	float low, high;
	Pilot a(&map), b(&map);
	a.Hover(800), b.Hover(800);
	a.b.origin.y = b.b.origin.y = -12000;
	fly(v, a, 3, 0, low, high);
	Expect(Len(a.b.vel) < 5 && TiltOf(v, a.b.pitch, 0) < 1, "no key: it hangs on its fans, upright");
	const float h0 = a.b.origin.z;
	float half = 0;
	for (int i = 0; i < 12; i++)
	{
		fly(v, a, 1, BTN_FORWARD, low, high);
		fly(g, b, 1, BTN_FORWARD, low, high);
		if (i < 8)
			printf("  %d s: %.0f (gunship %.0f), nose %.1f, fans %.0f, height %+.0f\n", i + 1, a.b.vel.x, b.b.vel.x, a.b.pitch, TiltOf(v, a.b.pitch, SpeedAhead(a.b)), a.b.origin.z - h0);
		Expect(fabsf(a.b.origin.z - h0) < 40, "the height holds through the change from hover to flight");
		if (i == 2)
			half = a.b.vel.x;
	}
	printf("  top %.0f, the gunship's %.0f\n", a.b.vel.x, b.b.vel.x);
	Expect(half > 500, "three seconds reach 500");
	Expect(a.b.vel.x > b.b.vel.x * 1.15f && a.b.vel.x < b.b.vel.x * 1.45f, "clearly quicker than the gunship, not twice");
	Expect(TiltOf(v, a.b.pitch, SpeedAhead(a.b)) > 40 && a.b.pitch > -13, "the fans pull ahead while the body lies level");
	fly(v, a, 6, 0, low, high);
	Expect(Len(a.b.vel) < 60 && fabsf(a.b.origin.z - h0) < 60, "let go, it stops within six seconds, its height kept");
	fly(v, a, 4, 0, low, high);
	fly(v, a, 5, BTN_MOVELEFT, low, high);
	const float side = a.b.vel.y;
	fly(v, a, 8, 0, low, high);
	fly(v, a, 5, BTN_BACK, low, high);
	printf("  aside %.0f, back %.0f\n", side, a.b.vel.x);
	Expect(side > 200 && side < 700 && a.b.vel.x < -150, "aside and back it goes slowly");
	fly(v, a, 8, 0, low, high);
	const float z = a.b.origin.z;
	fly(v, a, 3, BTN_JUMP, low, high);
	Expect(a.b.origin.z > z + 900, "jump climbs");
	fly(v, a, 6, BTN_FORWARD, low, high);
	const float zf = a.b.origin.z;
	fly(v, a, 2, BTN_FORWARD | BTN_DUCK, low, high);
	printf("  duck at speed: %.0f in 2 s\n", zf - a.b.origin.z);
	Expect(zf - a.b.origin.z > 300, "duck takes it down at speed too: the wings let go");
	Expect(TiltOf(S, -20, 900) == 0, "a helicopter's disc does not lean");
}

static void TestCushion()
{
	printf("ground cushion\n");
	Map map;
	Body b;
	Env env;
	const V3 up = Make(0, 0, 1);
	Expect(fabsf(AirLift(S, env, b, up, -1) - 1) < 1e-6f, "no ground near: plain lift");
	Expect(fabsf(AirLift(S, env, b, up, 0) - (1 + S.cushionGain)) < 1e-6f, "on the ground: the whole cushion");
	Expect(AirLift(S, env, b, up, 150) > 1.04f && AirLift(S, env, b, up, 150) < 1.08f, "half way up: a quarter of it");
	Expect(fabsf(AirLift(S, env, b, up, S.cushionHeight) - 1) < 1e-6f, "none at its top");
	// a hover in the cushion needs less collective
	Pilot low(&map), high(&map);
	low.Hover(40);
	low.Fly(5, 0, 0);
	Expect(fabsf(low.Height() - 40) < 15 && !low.b.grounded, "a hover 40 up stays there");
	high.TakeOff(800);
	printf("  hover collective at %.0f: %.3f, at %.0f: %.3f\n", low.Height(), low.b.collective, high.Height(), high.b.collective);
	Expect(low.b.collective < high.b.collective * 0.9f, "a hover near the ground needs a tenth less collective");
	// duck held all the way down: the cushion slows the last of it and it lands unhurt
	Pilot p(&map);
	p.TakeOff(900);
	p.all = Events();
	float fastest = 0;
	for (int i = 0; i < 2000 && !p.b.grounded; i++)
	{
		p.Fly(0.01f, BTN_DUCK, 0);
		fastest = Max(fastest, -p.b.vel.z);
	}
	bool fatal;
	printf("  duck held from 900: sank at %.0f, touched down at %.0f\n", fastest, p.all.landed);
	Expect(p.b.grounded, "it lands");
	Expect(p.all.landed < fastest - 15, "the cushion slows the touchdown");
	Expect(DamageOf(S, p.all, fatal) == 0 && !fatal, "duck held all the way down lands unhurt");
	p.Fly(3, 0, 0);
	printf("  three seconds on: grounded %d, speed %.3f, collective %.4f, height %.2f\n", p.b.grounded, Len(p.b.vel), p.b.collective, p.Height());
	Expect(p.b.grounded && Len(p.b.vel) < 0.01f && p.b.collective < 0.01f, "and stays down, blades flat");
	p.Fly(1, BTN_FORWARD | BTN_MOVELEFT, 90);
	Expect(p.b.grounded && fabsf(p.b.pitch) < 0.1f && fabsf(p.b.yaw) < 0.01f, "on its skids the keys and the look move nothing");
	// on the roof and on the slope
	Pilot r(&map, Make(-3000, 0, 1200));
	Expect(!r.b.grounded, "put in the air it is in the air");
	r.Fly(S.spoolUp + 1, 0, 0, true);
	Pilot roof(&map, Make(-3000, 0, 430));
	Expect(roof.b.grounded && fabsf(roof.Height() - 400) < 0.2f, "put over the roof it stands on the roof");
	Pilot slope(&map, Make(0, 7000, 300));
	slope.Fly(3, 0, -1, false);
	printf("  on the slope: pitch %.2f roll %.2f, height %.1f\n", slope.b.pitch, slope.b.roll, slope.Height());
	Expect(slope.b.grounded, "it stands on a slope of one in four");
	Expect(fabsf(slope.b.roll - 14.04f) < 1.0f && fabsf(slope.b.pitch) < 0.5f, "tilted as the slope (left side up, 14 degrees)");
	const V3 was = slope.b.origin;
	slope.Fly(5, 0, -1, false);
	Expect(Len(Sub(slope.b.origin, was)) < 1, "and does not slide down it");
	// from a hover, crouch held, whichever way the nose points: down on its skids near where it came down, no slide
	for (int i = 0; i < 24; i++)
	{
		map.steep = i < 8 ? 0.25f : (i < 16 ? 0.384f : 0.5f); // 14, 21 and 27 degrees
		Pilot down(&map, Make(0, 7000, 900));
		down.Hover(900);
		down.b.origin = Add(map.base, Make(0, 7000, 900));
		down.b.yaw = i * 45.0f;
		const V3 from = down.b.origin;
		down.Fly(6, BTN_DUCK, down.b.yaw);
		const V3 off = Sub(down.b.origin, from);
		const float slid = Len(Make(off.x, off.y, 0));
		const float still = Len(down.b.vel);
		printf("  from a hover to a slope of %.2f, nose at %3d: %s, %.0f from above it, %.0f a second\n", map.steep, i % 8 * 45, down.b.grounded ? "down" : "NOT DOWN", slid, still);
		Expect(down.b.grounded && still < 5 && slid < 120, "landed on the slope from a hover it stands where it came down");
	}
	map.steep = 0.25f;
}

// A dip in the ground (its sides rise one in four and one in twelve): the ground under the middle and the ground its box stands on are tilted
// differently, so taking the ground's tilt, or a pilot's first lean, may not turn the middle's box into it: nothing held it then, and it fell
// through the map (2026-12-29, h9_st_rustwater)
struct Dip : Map
{
	float steep, flat;
	Dip(float a, float b) : steep(a), flat(b) { blocks.clear(); }
	void Sides(const V3& from, const V3& to, float grow, Trace& tr)
	{
		tr = Trace();
		float best = 1;
		const V3 side[2] = {Norm(Make(-steep, 0, 1)), Norm(Make(flat, 0, 1))};
		for (const V3& n : side)
		{
			float f;
			bool inside;
			if (Plane(from, to, n, grow * (fabsf(n.x) + fabsf(n.z)), f, inside))
			{
				if (f < best)
					best = f, tr.normal = n;
			}
			else if (inside)
				tr.startSolid = true;
		}
		const float length = Len(Sub(to, from));
		if (best < 1 && length > 0)
			best = Max(0, best - 0.03125f / length);
		tr.fraction = best;
		tr.end = Add(from, Mul(Sub(to, from), best));
	}
	void Line(const V3& from, const V3& to, bool, Trace& tr) override { Sides(from, to, 0, tr); }
	void Box(const V3& from, const V3& to, Trace& tr) override { Sides(from, to, 32, tr); }
};

static void TestSinking()
{
	printf("the ground holds it\n");
	static const float sides[4][2] = {{0, 0}, {0.25f, 0.0833f}, {0.0833f, 0.25f}, {0.5f, 0.03f}};
	static const int keys[6] = {0, BTN_FORWARD, BTN_BACK, BTN_MOVELEFT, BTN_MOVERIGHT, BTN_FORWARD | BTN_MOVELEFT};
	int sunk = 0, stuck = 0;
	float worst = 0;
	for (const auto& side : sides)
		for (int x = -30; x <= 30; x += 6)
			for (int yaw = 0; yaw < 360; yaw += 90)
				for (int key : keys)
				{
					Dip map(side[0], side[1]);
					Pilot p(&map, Make((float)x, 0, 20), (float)yaw);
					float low = 0;
					auto Watch = [&](float seconds, int buttons, bool pilot) {
						for (float t = 0; t < seconds; t += 0.1f)
						{
							p.Fly(0.1f, buttons, -1, pilot);
							const float at = p.b.origin.x, ground = Max(at * side[0], -at * side[1]);
							low = fminf(low, p.b.origin.z - ground);
						}
					};
					Watch(2, 0, false);            // it stands, nobody aboard
					Watch(1, key, true);           // a pilot, the keys before the rotor turns
					Watch(5, key | BTN_JUMP, true); // and up
					if (low < -12)
						sunk++;
					if (p.b.origin.z < 100)
						stuck++;
					worst = fminf(worst, low);
				}
	printf("  lowest under the ground %.1f; %d sank, %d did not get up\n", worst, sunk, stuck);
	Expect(sunk == 0, "it never sinks into the ground it stands on");
	Expect(stuck == 0, "and it takes off from there");
	// put down in the ground (a spot a little under it): lifted out
	Dip flat(0, 0);
	Pilot low(&flat, Make(0, 0, -60));
	Expect(low.b.grounded && fabsf(low.b.origin.z) < 0.2f, "put down in the ground it is lifted onto it");
}

static void TestLimits()
{
	printf("limits\n");
	Map map;
	Expect(RotorLift(S, 0.5f) == 0 && RotorLift(S, S.liftFrom) == 0 && RotorLift(S, 1) == 1, "the rotor lifts from liftFrom to full speed");
	Expect(fabsf(RotorLift(S, 0.8f) - 0.5f) < 1e-5f, "half way: half");
	// the ceiling
	Pilot p(&map);
	p.env.ceiling = 1500;
	p.TakeOff(1000);
	p.Fly(40, BTN_JUMP, 0);
	printf("  ceiling 1500: forty seconds of jump reach %.0f, still climbing %.1f\n", p.Height(), p.b.vel.z);
	Expect(p.Height() > 1500 && p.Height() < 1500 + S.ceilingFade, "it tops out inside the ceiling's fade");
	Expect(fabsf(p.b.vel.z) < 5 && p.b.collective > 0.99f, "with the collective all the way up");
	// a full load needs more collective and climbs no faster
	Pilot full(&map);
	full.env.load = 1;
	full.TakeOff(800);
	Expect(fabsf(full.b.collective - S.hoverCollective * (1 + S.loadShare)) < 0.01f, "a full load hovers on more collective");
	// its own downwash: dropped straight down fast it loses lift; with airspeed it does not
	Body b;
	b.vel = Make(0, 0, -700);
	Env env;
	const float sinking = AirLift(S, env, b, Make(0, 0, 1), -1);
	b.vel = Make(400, 0, -700);
	const float flying = AirLift(S, env, b, Make(0, 0, 1), -1);
	printf("  sinking 700: lift x%.2f straight down, x%.2f with 400 of airspeed\n", sinking, flying);
	Expect(sinking < 0.7f && flying > 1.0f, "sinking in its own downwash costs lift; airspeed clears it");
	// the engine stops at 3000: it comes down, slowly at first, and is wrecked
	Pilot q(&map);
	q.TakeOff(3000);
	q.all = Events();
	q.Fly(2, 0, -1, false);
	const float early = -q.b.vel.z;
	for (int i = 0; i < 3000 && !q.b.grounded; i++)
		q.Fly(0.01f, 0, -1, false);
	bool fatal;
	const float cost = DamageOf(S, q.all, fatal);
	printf("  nobody at the stick from 3000: sinking %.0f after 2 s, down at %.0f (damage %.0f%s)\n", early, q.all.landed, cost, fatal ? ", destroyed" : "");
	Expect(early < 500, "two seconds on it still sinks slowly");
	Expect(q.all.landed > S.landSafe && cost > 150 && !fatal, "it windmills down: a hard landing that hurts, not the end");
	// the engine out with a pilot aboard (stalled, overheated): he still steers it down
	{
		Pilot e(&map, Make(-28000, -12000, 0));
		e.TakeOff(3000);
		e.all = Events();
		const V3 from = e.b.origin;
		for (int i = 0; i < 4000 && !e.b.grounded; i++)
		{
			Events ev;
			// W while high, hands off under 900, and one pull of jump just over the ground
			const int keys = e.Height() > 900 ? BTN_FORWARD : (e.Height() < 330 ? BTN_JUMP : 0);
			FlyStep(S, e.env, map, e.b, InputOf(keys, LookOfYaw(0), true, false), 0.01f, ev);
			e.all.Add(ev);
		}
		bool dead;
		const float hurt = DamageOf(S, e.all, dead);
		printf("  engine out with a pilot from 3000: glided %.0f ahead, down at %.0f (damage %.0f)\n", e.b.origin.x - from.x, e.all.landed, hurt);
		Expect(e.b.origin.x - from.x > 1500 && !dead, "engine out with a pilot: he glides it ahead and it is no wreck");
		Expect(e.all.landed < 380 && hurt < 150, "a pull of jump just over the ground cushions it");
	}
	// a hard bank costs height only past what the collective has in hand
	Pilot r(&map, Make(-28000, -12000, 0));
	r.TakeOff(1500);
	const float h0 = r.Height();
	r.Fly(8, BTN_FORWARD | BTN_MOVELEFT, 0);
	printf("  W and A held 8 s: height %.1f from %.1f, collective %.2f\n", r.Height(), h0, r.b.collective);
	Expect(fabsf(r.Height() - h0) < 40, "W and A together still hold the height (the lift is there)");
	Expect(r.b.collective > S.hoverCollective + 0.08f, "on more collective");
}

static void TestCrash()
{
	printf("crashes\n");
	bool fatal;
	Events e;
	e.landed = S.landSafe - 1;
	Expect(DamageOf(S, e, fatal) == 0 && !fatal, "a landing under landSafe costs nothing");
	e.landed = S.landSafe + 100;
	Expect(fabsf(DamageOf(S, e, fatal) - 100 * S.landScale) < 0.01f && !fatal, "over it: by the speed over");
	e.landed = S.landFatal;
	DamageOf(S, e, fatal);
	Expect(fatal, "at landFatal it is destroyed");
	e = Events();
	e.struck = S.hitSafe;
	Expect(DamageOf(S, e, fatal) == 0 && !fatal, "a bump under hitSafe costs nothing");
	e.struck = 400;
	Expect(fabsf(DamageOf(S, e, fatal) - (400 - S.hitSafe) * S.hitScale) < 0.01f && !fatal, "a wall at 400: by the speed over");
	e.struck = S.hitFatal;
	DamageOf(S, e, fatal);
	Expect(fatal, "at hitFatal it is destroyed");
	e = Events();
	e.tips = 0.5f;
	Expect(fabsf(DamageOf(S, e, fatal) - 0.5f * S.tipDamage) < 0.01f, "half a second of a tip in the map");

	Map map;
	// into the wall at full speed
	Pilot p(&map, Make(0, 0, 0));
	p.TakeOff(700);
	p.all = Events();
	float before = 0;
	for (int i = 0; i < 3000 && p.all.struck == 0; i++)
	{
		before = p.b.vel.x;
		p.Fly(0.01f, BTN_FORWARD, 0);
	}
	DamageOf(S, p.all, fatal);
	printf("  into the wall at %.0f: struck %.0f%s; after it %.0f\n", before, p.all.struck, fatal ? ", destroyed" : "", p.b.vel.x);
	Expect(p.all.struck > S.hitFatal && fatal, "the wall at full speed is the end");
	Expect(p.b.vel.x < 0 && p.b.origin.x < 5000 - 32 - 130 + 1, "it is stopped by the wall, its nose never in it");
	// creeping up to the wall: the tips touch first, it is shoved back and hurt a little, never through
	Pilot c(&map, Make(4000, 0, 0));
	c.TakeOff(700);
	c.all = Events();
	float nearest = 0;
	for (int i = 0; i < 1200 && c.all.tips < 0.3f; i++)
	{
		c.Fly(0.05f, i % 4 == 0 ? BTN_FORWARD : 0, 0);
		nearest = Max(nearest, c.b.origin.x);
	}
	printf("  nudged at the wall: nearest %.0f (wall 5000), tips %.2f s, struck %.0f\n", nearest, c.all.tips, c.all.struck);
	Expect(c.all.tips > 0, "nudged up to a wall its tips strike");
	Expect(nearest < 5000 - 130, "and it never enters the wall");
	// a wreck (its rotor stopped for good) dropped from 4000: the end
	Pilot d(&map, Make(0, 3000, 4000));
	for (int i = 0; i < 3000 && !d.b.grounded; i++)
	{
		d.b.rotor = 0;
		d.Fly(0.01f, 0, -1, false);
	}
	DamageOf(S, d.all, fatal);
	printf("  dropped from 4000, rotor stopped: down at %.0f%s\n", d.all.landed, fatal ? ", destroyed" : "");
	Expect(fatal, "a fall from 4000 with a stopped rotor is the end");
	// a fast run-on landing scrapes
	Pilot s(&map, Make(-20000, -9000, 0));
	s.TakeOff(200);
	s.Fly(6, BTN_FORWARD, 0);
	s.all = Events();
	for (int i = 0; i < 2000 && !s.b.grounded; i++)
	{
		s.Fly(0.01f, BTN_FORWARD | BTN_DUCK, 0);
	}
	const float on = Len(s.b.vel);
	s.Fly(6, 0, 0);
	const float cost = DamageOf(S, s.all, fatal);
	printf("  put down at %.0f over the ground: scraped for %.0f damage, stopped %s\n", on, cost, Len(s.b.vel) < 1 ? "yes" : "no");
	Expect(s.all.scraped > 0 && cost > 50, "a landing at speed scrapes the skids");
	Expect(Len(s.b.vel) < 1 && s.b.grounded, "and it comes to a stand");
	// upside down onto the ground is no landing
	Body b;
	Place(S, map, b, Make(0, 2000, 100), 0);
	b.grounded = false;
	b.origin.z = 200;
	b.roll = 120;
	b.vel = Make(0, 0, -250);
	Events ev;
	for (int i = 0; i < 100 && ev.struck == 0 && ev.landed == 0; i++)
		FlyStep(S, Env(), map, b, InputOf(0, 0, false), 0.01f, ev);
	Expect(ev.struck > 200 && ev.landed == 0, "on its side the ground is a wall, not a landing");
}

// Found by flying it on h9_st_rustwater: coming down with duck held, its middle beside a roof's edge and its nose over the roof, the
// nose's box met the roof at the full sink (the flare looked only under the middle) and that was charged as a wall struck: 550 of
// its 1,050, and it hung there on its nose, neither landed nor flying. Now the assist flies by the lowest of its boxes, and a body
// that comes down level on its belly stands there.
// A parked truck and a tank: it comes down on the truck's roof and stands there, and flown low into the tank it is stopped at its
// hull; before, its boxes met only the map, and it flew through every vehicle (mp.dll change 140, client.dll item 260).
static void TestVehicles()
{
	printf("vehicles\n");
	Map map;
	const Type& truck = TypeOf(TYPE_TRUCK);
	const Type& tank = TypeOf(TYPE_TANK);
	h9veh::Other o;
	o.origin = Add(map.base, Make(0, 3000, 0));
	o.yaw = 0;
	o.halfLength = truck.length / 2;
	o.halfWidth = truck.width / 2;
	o.height = truck.height;
	o.mass = truck.mass;
	o.ent = 7;
	map.others.push_back(o);
	o.origin = Add(map.base, Make(1500, -2000, 0));
	o.yaw = 30;
	o.halfLength = tank.length / 2;
	o.halfWidth = tank.width / 2;
	o.height = tank.height;
	o.mass = tank.mass;
	o.ent = 8;
	map.others.push_back(o);
	Pilot p(&map);
	p.Hover(600);
	p.b.origin = Add(map.base, Make(0, 3000, 600));
	p.Fly(2, 0, 0);
	p.all = Events();
	for (int i = 0; i < 1200 && !p.b.grounded; i++)
		p.Fly(0.01f, BTN_DUCK, 0);
	p.Fly(2, 0, 0);
	printf("  down onto the truck: %s at %.1f, landed at %.0f, struck %.0f\n", p.b.grounded ? "down" : "NOT down", p.Height(), p.all.landed, p.all.struck);
	Expect(p.b.grounded && fabsf(p.Height() - truck.height) < 2, "it comes down on a truck's roof and stands there, not through it");
	Expect(p.all.struck == 0, "and that is a landing, not a wall struck");
	Expect(p.all.landed > 0 && p.all.landed < S.landSafe, "slowed by the flare over the roof (it saw only the map's ground, and came down at the full sink)");
	// low and level into the tank's flank
	Pilot q(&map);
	q.Hover(60);
	q.b.origin = Add(map.base, Make(1500, -2600, 60));
	q.Fly(1, 0, 90);
	q.all = Events();
	float deepest = 0;
	for (int i = 0; i < 600; i++)
	{
		q.Fly(0.01f, BTN_FORWARD, 90);
		const Hull cabin = HullAt(q.b.origin, q.b.yaw, TypeOf(TYPE_HELI).length / 2, TypeOf(TYPE_HELI).width / 2, q.b.origin.z, q.b.origin.z + TypeOf(TYPE_HELI).height * 0.75f);
		V3 out;
		deepest = Max(deepest, Depth(cabin, HullOf(map.others[1]), out));
	}
	printf("  low into the tank: struck %.0f, at %.0f %.0f, deepest %.2f\n", q.all.struck, q.b.origin.x - map.base.x, q.b.origin.y - map.base.y, deepest);
	Expect(q.all.struck > 0 && q.all.ent == 8 && deepest < 1.5f, "flown low into a tank it strikes its hull and never enters it");
}

static void TestLedge()
{
	printf("a roof's edge\n");
	Map map;
	bool fatal;
	// heading east over the roof's west edge (x -3400, 400 high): the middle 60 outside it, its box clear; the nose's box over it
	Pilot p(&map);
	p.Hover(1500);
	p.b.origin = Add(map.base, Make(-3460, 0, 1500));
	p.Fly(2, 0, 0);
	p.all = Events();
	float sink = 0;
	for (int i = 0; i < 900 && !p.b.grounded; i++)
	{
		p.Fly(0.01f, BTN_DUCK, 0);
		sink = Max(sink, -p.b.vel.z);
	}
	printf("  duck held, the nose over the roof: sank at %.0f, met it at %.0f (struck %.0f), damage %.0f, at %.1f, %s\n", sink, p.all.landed, p.all.struck,
		DamageOf(S, p.all, fatal), p.Height(), p.b.grounded ? "down" : "NOT down");
	Expect(p.b.grounded && fabsf(p.Height() - 382) < 1, "it comes down on the roof's edge and stands there (its nose's box on the roof)");
	Expect(p.all.struck == 0 && p.all.landed > 0 && p.all.landed < S.landSafe, "that is a landing, slowed by the flare, not a wall struck");
	Expect(DamageOf(S, p.all, fatal) == 0 && !fatal, "and costs nothing");
	p.Fly(3, 0, 0);
	Expect(p.b.grounded && p.b.collective < 0.01f && Len(p.b.vel) < 0.01f, "it stays down there, blades flat");
	p.Fly(2, BTN_FORWARD, 90);
	Expect(p.b.grounded && fabsf(p.b.pitch) < 0.1f && fabsf(p.b.yaw) < 0.01f, "the keys and the look move nothing while it stands");
	p.Fly(2, BTN_JUMP, 0);
	Expect(!p.b.grounded && p.Height() > 400, "jump lifts it off again");
	// nose down onto the same edge is no landing: the nose has struck
	Body b;
	b.origin = Add(map.base, Make(-3460, 0, 520));
	b.rotor = 1;
	b.grounded = false;
	b.pitch = -20;
	b.vel = Make(0, 0, -250);
	Events ev;
	for (int i = 0; i < 200 && ev.struck == 0 && ev.landed == 0; i++)
		FlyStep(S, Env(), map, b, InputOf(0, 0, false), 0.005f, ev);
	printf("  nose down 20 degrees onto the edge: struck %.0f, landed %.0f\n", ev.struck, ev.landed);
	Expect(ev.struck > 150 && ev.landed == 0, "a nose that comes down first has struck, as before");
	// and with the whole body over the roof nothing changed: the skids land it
	Pilot q(&map);
	q.Hover(1500);
	q.b.origin = Add(map.base, Make(-3000, 0, 1500));
	q.Fly(2, 0, 0);
	q.all = Events();
	for (int i = 0; i < 900 && !q.b.grounded; i++)
		q.Fly(0.01f, BTN_DUCK, 0);
	Expect(q.b.grounded && fabsf(q.Height() - 400) < 1 && q.all.struck == 0 && DamageOf(S, q.all, fatal) == 0, "over the roof's middle it lands on its skids, unhurt");
}

// the keys and the look by the command's number: a whole flight
static void Script(int i, int seed, bool low, int& buttons, int& look)
{
	const int phase = ((i + seed * 53) / 140) % 16;
	static const int keys[16] = {BTN_JUMP, BTN_JUMP | BTN_FORWARD, BTN_FORWARD, BTN_FORWARD | BTN_MOVELEFT, BTN_FORWARD, 0, BTN_BACK | BTN_DUCK,
		BTN_MOVERIGHT, BTN_FORWARD | BTN_JUMP, BTN_FORWARD, BTN_DUCK, BTN_FORWARD | BTN_MOVERIGHT, 0, BTN_MOVELEFT | BTN_JUMP, BTN_FORWARD, BTN_BACK};
	buttons = keys[phase];
	if (low) // under 500 over the floor he pulls up, as a pilot would
		buttons = (buttons | BTN_JUMP) & ~BTN_DUCK;
	const float yaw = (float)(((i + seed * 11) / 310) * 67 % 360) + 20.0f * sinf(i * 0.013f);
	look = LookOfYaw(yaw);
}
static int Msec(int i, int seed)
{
	static const int a[4][8] = {{4, 4, 4, 4, 4, 4, 4, 4}, {10, 10, 10, 10, 10, 10, 10, 10}, {16, 17, 17, 16, 17, 17, 16, 17}, {7, 12, 33, 5, 50, 9, 14, 21}};
	return a[seed & 3][i & 7];
}

static void TestSame()
{
	printf("the same step everywhere\n");
	for (int seed = 0; seed < 4; seed++)
	{
		Map server, client;
		Body a, b;
		Place(S, server, a, Make(0, 0, 0), 30);
		Place(S, client, b, Make(0, 0, 0), 30);
		bool same = true;
		Events ea, eb;
		for (int i = 0; i < 8000; i++)
		{
			int buttons, look;
			Script(i, seed, a.origin.z < 500, buttons, look);
			const float dt = Msec(i, seed) * 0.001f;
			FlyStep(S, Env(), server, a, InputOf(buttons, look, true), dt, ea);
			FlyStep(S, Env(), client, b, InputOf(buttons, look, true), dt, eb);
			same = same && Bits(a, b);
		}
		Expect(same, "the same commands give the same body, bit for bit");
		Expect(Len(Sub(a.origin, Make(0, 0, 0))) > 500, "(and it went somewhere)");
	}
	// the same twenty seconds at any frame rate: nearly the same flight
	const int rates[6] = {4, 8, 10, 16, 33, 50};
	V3 end[6];
	float speed[6];
	for (int r = 0; r < 6; r++)
	{
		Map map;
		Pilot p(&map);
		p.ms = rates[r];
		p.b.rotor = 1;
		p.Fly(3, BTN_JUMP, 0);
		p.Fly(5, BTN_FORWARD, 0);
		p.Fly(4, BTN_FORWARD | BTN_MOVELEFT, 60);
		p.Fly(4, BTN_JUMP, 60);
		p.Fly(4, BTN_BACK | BTN_DUCK, 200);
		end[r] = p.b.origin;
		speed[r] = Len(p.b.vel);
		printf("  %2d ms a command: ends at %.0f %.0f %.0f, flying %.0f\n", rates[r], end[r].x, end[r].y, end[r].z, speed[r]);
	}
	float apart = 0;
	for (int r = 1; r < 6; r++)
		apart = Max(apart, Len(Sub(end[r], end[0])));
	printf("  farthest apart after 20 s and %.0f units flown: %.1f\n", Len(end[0]), apart);
	Expect(apart < 0.03f * Len(end[0]), "from 250 to 20 frames a second the same flight ends within 3% of its length");
}

// ---- the pilot's client against the server -------------------------------------------------------------------------------------------

struct Net
{
	Map server, client;
	Body body;       // the server's
	Env env;
	Predictor pred;
	struct Sent
	{
		int tag, ms, buttons, look;
		float at;
	};
	std::vector<Sent> up;      // commands on their way
	struct Word
	{
		int tag;
		Body b;
		float at;
	};
	std::vector<Word> down;
	float now = 0, lastWord = -1, ping = 0.08f;
	int stepped = 0, tag = 0;
	float worstJump = 0; // the most what is shown moved in a frame beyond the flight's own speed
	Shown last;
	float lastSpeed = 0;
	bool have = false;
	int lose = -1;   // a command number that never arrives

	explicit Net(V3 base = Make(0, 0, 0)) : server(base), client(base)
	{
		env.ceiling += base.z;
		// in a hover, 1,500 up
		Place(S, server, body, Add(base, Make(0, 0, 1500)), 0);
		body.rotor = 1;
		body.collective = S.hoverCollective;
		body.engine = true;
		pred.Server(0, body, env);
	}
	void Frame(int i, int ms, int buttons, int look)
	{
		now += ms * 0.001f;
		// the client: this command, at once
		const int t = pred.NextTag();
		pred.Run(S, client, t, ms, buttons, look);
		pred.Ease(ms * 0.001f);
		if (i != lose)
			up.push_back({t, ms, buttons, look, now + ping / 2});
		// the server: the commands that have arrived, then its word twenty times a second
		while (!up.empty() && up.front().at <= now)
		{
			Events ev;
			FlyStep(S, env, server, body, InputOf(up.front().buttons, up.front().look, true), up.front().ms * 0.001f, ev);
			tag = up.front().tag;
			up.erase(up.begin());
			stepped++;
		}
		if (now >= lastWord + 0.05f)
		{
			lastWord = now;
			// through the wire
			Body b;
			Env e;
			Unpack(Pack(tag, body, env), b, e);
			down.push_back({tag, b, now + ping / 2});
		}
		while (!down.empty() && down.front().at <= now)
		{
			pred.Server(down.front().tag, down.front().b, env);
			down.erase(down.begin());
		}
		const Shown s = pred.Show();
		if (have)
		{
			const float moved = Len(Sub(s.origin, last.origin));
			const float own = (Max(Len(pred.Now().vel), lastSpeed) + 60) * ms * 0.001f; // (a bump takes speed off within the step)
			worstJump = Max(worstJump, moved - own);
		}
		lastSpeed = Len(pred.Now().vel);
		last = s;
		have = true;
	}
};

static void TestPredict(V3 base, const char* where)
{
	printf("prediction %s\n", where);
	for (int seed = 0; seed < 4; seed++)
	{
		Net n(base);
		n.ping = seed == 2 ? 0.25f : 0.08f;
		for (int i = 0; i < 9000; i++)
		{
			int buttons, look;
			Script(i, seed, n.body.origin.z - base.z < 500, buttons, look);
			n.Frame(i, Msec(i, seed), buttons, look);
		}
		if (seed == 0)
			printf("  %d commands, ping %.0f ms: %d corrections, %d waiting, flown %.0f units\n", n.pred.Runs(), n.ping * 1000,
				n.pred.Corrections(), n.pred.Waiting(), Len(Sub(n.body.origin, base)));
		Expect(n.pred.Corrections() == 0, "while the two agree the client is never corrected");
		Expect(n.pred.Based() && n.pred.Waiting() > 0, "(and it was predicting ahead of the server)");
		Expect(n.worstJump < 0.5f, "what is shown moves evenly");
	}
	// a shove no client foresees (a blast, another vehicle): corrected from the server's word, eased, never a jump
	{
		Net n(base);
		for (int i = 0; i < 3000; i++)
		{
			int buttons, look;
			Script(i, 1, n.body.origin.z - base.z < 500, buttons, look);
			if (i == 2000)
				n.body.vel = Add(n.body.vel, Make(150, -90, 60));
			n.Frame(i, 10, buttons, look);
		}
		printf("  a shove of 185 units a second: %d corrections, the last moved it %.2f, shown moved at most %.2f beyond its flight\n",
			n.pred.Corrections(), n.pred.LastError(), n.worstJump);
		Expect(n.pred.Corrections() >= 1 && n.pred.Corrections() <= 3, "a shove is corrected, once or little more");
		Expect(n.worstJump < 6.0f, "and what is shown eases over, it does not jump");
		Expect(Len(Sub(n.pred.Show().origin, n.pred.Now().origin)) < 0.05f, "by the end nothing of it is left");
		Net m(base);
		m.lose = 1500;
		for (int i = 0; i < 3000; i++)
		{
			int buttons, look;
			Script(i, 1, n.body.origin.z - base.z < 500, buttons, look);
			m.Frame(i, 10, buttons, look);
		}
		printf("  a lost command: %d corrections, the last moved it %.3f\n", m.pred.Corrections(), m.pred.LastError());
		Expect(m.pred.Corrections() >= 1 && m.pred.Corrections() <= 3 && m.worstJump < 3.0f, "a lost command is corrected and eased");
		Net t(base);
		for (int i = 0; i < 1500; i++)
		{
			int buttons, look;
			Script(i, 1, n.body.origin.z - base.z < 500, buttons, look);
			if (i == 1000)
				t.body.origin = Add(t.body.origin, Make(3000, 0, 500));
			t.Frame(i, 10, buttons, look);
		}
		Expect(Len(Sub(t.pred.Show().origin, t.body.origin)) < 400, "a teleport is shown at once");
	}
}

static void TestWire()
{
	printf("the wire and the look\n");
	Body b;
	b.origin = Make(30123.456f, -30719.99f, 4011.125f);
	b.vel = Make(-1234.5f, 0.001f, 77.7f);
	b.yaw = 359.99f, b.pitch = -27.001f, b.roll = 13.37f;
	b.yawRate = 115, b.pitchRate = -3.3f, b.rollRate = 0.01f;
	b.collective = 0.6123f, b.rotor = 0.999f;
	b.grounded = false, b.engine = true;
	Env env, e2;
	env.ceiling = 6200, env.load = 0.5f;
	Body c;
	Unpack(Pack(77, b, env), c, e2);
	Expect(Bits(b, c) && c.engine && !c.grounded, "the body crosses the wire to the bit");
	Expect(e2.ceiling == 6200 && fabsf(e2.load - 0.5f) < 0.003f, "with the ceiling and the load");
	const Env on = EnvOnWire(env);
	Expect(on.load == e2.load && on.ceiling == e2.ceiling, "the server steps with what the wire carries");
	// the look through the command's field (sixteen bits of eighths, as delta.lst sends it)
	bool all = true;
	for (int look = 1; look <= LOOK_MAX; look++)
	{
		const float field = LookToCmd(look);
		const int sent = (int)(field * 8.0f); // the engine's own rounding of a DT_FLOAT
		all = all && sent >= -32768 && sent <= 32767 && LookOfCmd(sent / 8.0f) == look;
	}
	Expect(all, "every look crosses the command's field whole");
	Expect(LookOfCmd(0) == 0 && LookOfYaw(0) == 1 && LookOfYaw(359.999f) >= LOOK_MAX - 1 && LookOfYaw(720.5f) == LookOfYaw(0.5f), "0 is no look; the circle is 1 to LOOK_MAX");
	float worst = 0;
	for (int i = 0; i < 3600; i++)
		worst = Max(worst, fabsf(AngleDiff(YawOfLook(LookOfYaw(i * 0.1f)), i * 0.1f)));
	Expect(worst < 0.012f, "a look is within 0.012 of a degree of the view");
	const Input none = InputOf(BTN_FORWARD | BTN_JUMP, 5, false);
	Expect(none.ahead == 0 && none.up == 0 && !none.engine, "with nobody at the stick nothing is asked");
	const Input in = InputOf(BTN_FORWARD | BTN_MOVERIGHT | BTN_DUCK, 9, true);
	Expect(in.ahead == 1 && in.left == -1 && in.up == -1 && in.look == 9 && in.engine, "the keys");
}

// anyone else: the entity's place and angles as the packets carry them (eighths of a unit, sixteen-bit angles), read back by Track
struct Others
{
	float worst = 0, mean = 0, step = 0;
};
static Others Watch(V3 base, float rate, float late)
{
	Map map(base);
	Pilot p(&map);
	p.ms = 4;
	p.b.rotor = 1;
	Track track;
	std::vector<V3> truth; // every 4 ms
	std::vector<float> times;
	Others o;
	double next = 0;
	int n = 0;
	V3 shownLast = Make(0, 0, 0);
	bool have = false;
	for (int i = 0; i < 7500; i++)
	{
		int buttons, look;
		Script(i / 3, 2, p.Height() < 500, buttons, look);
		p.Fly(0.004f, buttons, YawOfLook(look));
		truth.push_back(p.b.origin);
		times.push_back(p.t);
		if (p.t >= next)
		{
			next += 1.0 / rate;
			const V3 q = Make(floorf(p.b.origin.x * 8) / 8, floorf(p.b.origin.y * 8) / 8, floorf(p.b.origin.z * 8) / 8);
			const float a[3] = {floorf(p.b.pitch * 65536 / 360) * 360 / 65536, floorf(p.b.yaw * 65536 / 360) * 360 / 65536, floorf(p.b.roll * 65536 / 360) * 360 / 65536};
			track.Put(p.t, q, a);
		}
		if (p.t < 2)
			continue;
		V3 at;
		float angles[3];
		if (!track.Read(p.t - late, at, angles))
			continue;
		// against where it truly was `late` ago
		const int back = (int)(late / 0.004f + 0.5f);
		const V3 was = truth[truth.size() - 1 - back];
		const float err = Len(Sub(at, was));
		o.worst = Max(o.worst, err);
		o.mean += err;
		n++;
		if (have)
			o.step = Max(o.step, fabsf(Len(Sub(at, shownLast)) - Len(Sub(truth[truth.size() - 1 - back], truth[truth.size() - 2 - back]))));
		shownLast = at;
		have = true;
	}
	o.mean = n ? o.mean / n : 0;
	return o;
}

static void TestFence()
{
	printf("the map's fence, and the men it meets\n");
	Map map;
	Pilot p(&map);
	p.env.fence[2] = 4000;
	p.Hover(1500);
	float hardest = 0, most = 0;
	for (int i = 0; i < 3000; i++)
	{
		const float was = p.b.vel.x;
		p.Fly(0.01f, BTN_FORWARD, 0);
		hardest = Max(hardest, (was - p.b.vel.x) / 0.01f);
		most = Max(most, p.b.origin.x);
	}
	printf("  half a minute of W at a fence 4,000 off: %.0f at most, %.0f units a second squared at the hardest\n", most, hardest);
	Expect(most <= 4000 && p.b.origin.x > 3900 && p.all.struck == 0 && p.all.fenced, "it stops at the fence, unhurt");
	Expect(hardest < 1000, "and gently");
	Expect(fabsf(p.Height() - 1500) < 80, "at its height");
	p.Fly(3, BTN_BACK, 0);
	Expect(p.b.origin.x < 3700, "it flies away from it freely");
	p.b.origin.x = 4600, p.b.vel = Make(0, 0, 0);
	p.Fly(8, 0, 0);
	Expect(p.b.origin.x < 4100, "one past it is brought back");
	Env env, on;
	env.fence[0] = -27600, env.fence[3] = 27601;
	on = EnvOnWire(env);
	Expect(on.fence[0] == -27600 && on.fence[3] == 27601 && on.fence[1] == -FENCE_NONE && on.fence[2] == FENCE_NONE, "the fence crosses the wire");

	Body b;
	b.rotor = 1;
	Expect(Touches(S, b, Make(200, 0, 0), 72) == 0, "a man walks upright under the turning rotor of one that stands");
	Expect(Touches(S, b, Make(200, 0, 100), 72) == 2, "one on a rise beside it is in the rotor");
	Expect(Touches(S, b, Make(270, 0, 100), 72) == 0, "not past its tips");
	b.pitch = -20;
	Expect(Touches(S, b, Make(210, 0, 0), 72) == 2, "a nose down sweeps the rotor through a man ahead");
	b.pitch = 0, b.rotor = 0;
	Expect(Touches(S, b, Make(200, 0, 100), 72) == 0, "a stopped rotor does nothing");
	Expect(Touches(S, b, Make(40, 20, -60), 72) == 1 && Touches(S, b, Make(40, 20, -80), 72) == 0 && Touches(S, b, Make(40, 100, 0), 72) == 0, "the hull meets who is under it");
}

static void TestOthers()
{
	printf("anyone else's view\n");
	const Others near = Watch(Make(0, 0, 0), 20, 0.1f);
	const Others far = Watch(Make(30000, -30000, 2000), 20, 0.1f);
	printf("  20 packets a second, drawn 0.1 s late: off by %.2f at worst (%.2f mean) at the origin, %.2f (%.2f) at 30,000\n", near.worst, near.mean,
		far.worst, far.mean);
	Expect(near.worst < 12 && far.worst < 12, "between its packets it is drawn within 12 units of where it was");
	Expect(fabsf(far.worst - near.worst) < 1.0f, "the same at the map's far corner");
	Expect(far.step < 2.5f, "and moves evenly (no more than 2.5 units of a frame's step is not its own)");
}

static void TestFar()
{
	printf("far from the origin\n");
	// the same flight at the origin and at the far corner: the floats there are coarser (1/512 of a unit), so they part a little
	const V3 base = Make(30000, -30000, 2000);
	Map a, b(base);
	Pilot p(&a), q(&b);
	p.Hover(1500);
	q.Hover(1500);
	float apart = 0, flown = 0;
	for (int i = 0; i < 12000; i++)
	{
		int buttons, look;
		Script(i, 3, p.Height() < 500, buttons, look);
		const V3 was = p.b.origin;
		p.ms = q.ms = Msec(i, 1);
		p.Fly(p.ms * 0.001f, buttons, YawOfLook(look));
		q.Fly(q.ms * 0.001f, buttons, YawOfLook(look));
		flown += Len(Sub(p.b.origin, was));
		apart = Max(apart, Len(Sub(Sub(q.b.origin, base), p.b.origin)));
	}
	printf("  two minutes, %.0f units flown: the flight at 30,000 parts from the one at the origin by %.2f units at most\n", flown, apart);
	Expect(p.all.landed == 0 && p.all.struck == 0 && q.all.landed == 0 && q.all.struck == 0, "(neither struck anything: the flights alone are compared)");
	Expect(apart < 0.002f * flown, "the far corner's flight stays within a five-hundredth of the way flown");
	// a hover there is as still as at the origin
	Pilot h(&b);
	h.TakeOff(600);
	const V3 at = h.b.origin;
	float drift = 0;
	for (int i = 0; i < 600; i++)
	{
		h.Fly(0.1f, 0, 0);
		drift = Max(drift, Len(Sub(h.b.origin, at)));
	}
	printf("  a minute's hover at 30,000: drift %.3f\n", drift);
	Expect(drift < 1.0f, "a minute's hover at the far corner stays within a unit");
}

// ---- telemetry and measures ----------------------------------------------------------------------------------------------------------

static int Csv(const char* file)
{
	FILE* f = fopen(file, "w");
	if (!f)
		return 1;
	Map map;
	Pilot p(&map);
	fprintf(f, "t,x,y,z,vx,vy,vz,yaw,pitch,roll,collective,rotor,grounded,keys,look,landed,struck\n");
	struct Leg
	{
		float seconds;
		int buttons;
		float look;
		bool pilot;
	};
	// take off, dash, bank round, climb, brake to a hover, a turn, come down with duck held; up again, then nobody at the stick
	const Leg legs[] = {{4.5f, BTN_JUMP, 0, true}, {2.5f, BTN_JUMP, 0, true}, {5, BTN_FORWARD, 0, true}, {7, BTN_FORWARD, 100, true},
		{3, BTN_FORWARD | BTN_JUMP, 180, true}, {5, 0, 180, true}, {4, BTN_FORWARD, 215, true}, {6, 0, 215, true}, {7, BTN_DUCK, 215, true},
		{3, 0, 215, true}, {9, BTN_JUMP, 0, true}, {4, BTN_FORWARD, 0, true}, {12, 0, -1, false}};
	for (const Leg& leg : legs)
	{
		const int n = (int)(leg.seconds * 100 + 0.5f);
		for (int i = 0; i < n; i++)
		{
			Events ev;
			const Input in = InputOf(leg.buttons, leg.look < 0 ? 0 : LookOfYaw(leg.look), leg.pilot);
			FlyStep(S, p.env, map, p.b, in, 0.01f, ev);
			p.t += 0.01f;
			fprintf(f, "%.2f,%.2f,%.2f,%.2f,%.1f,%.1f,%.1f,%.2f,%.2f,%.2f,%.3f,%.3f,%d,%d,%.0f,%.0f,%.0f\n", p.t, p.b.origin.x, p.b.origin.y,
				p.b.origin.z, p.b.vel.x, p.b.vel.y, p.b.vel.z, p.b.yaw, p.b.pitch, p.b.roll, p.b.collective, p.b.rotor, p.b.grounded ? 1 : 0,
				leg.pilot ? leg.buttons : -1, leg.look, ev.landed, ev.struck);
		}
	}
	fclose(f);
	return 0;
}

static int Measure()
{
	// CPU: the step alone on the made-up map (its traces are a few planes and boxes: the engine's own are the larger part there)
	{
		Map map;
		Pilot p(&map);
		p.b.rotor = 1;
		p.Fly(4, BTN_JUMP, 0);
		const int n = 2000000;
		const auto t0 = std::chrono::steady_clock::now();
		for (int i = 0; i < n; i++)
		{
			int buttons, look;
			Script(i / 4, 0, p.Height() < 500, buttons, look);
			Events ev;
			FlyStep(S, p.env, map, p.b, InputOf(buttons, look, true), 0.01f, ev);
		}
		const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
		printf("cpu: %.3f microseconds a step (10 ms commands), %.1f box and %.1f line traces a step\n", sec / n * 1e6, (double)map.boxes / n,
			(double)map.lines / n);
		printf("cpu: a pilot at 100 commands a second: %.4f%% of one core for the step's own arithmetic\n", sec / n * 100 * 100);
	}
	// bytes: H9HeliSt to the pilot; the entity to everyone who sees it (delta.lst: 53 fields, a bit each; a 13 bit number, 4 bits of
	// flags; origin 19 bits x 3, angles 16 bits x 3), counted over a real flight at each update rate
	{
		printf("net: H9HeliSt %d bytes + 3 of header, 20 a second in flight: %.2f kB a second to the pilot alone\n", WIRE_BYTES, (WIRE_BYTES + 3) * 20 / 1000.0);
		printf("net: a pilot's command carries the tag and the look: at most 34 bits more, at 100 commands a second %.2f kB a second up\n", 34 * 100 / 8 / 1000.0);
		const float rates[4] = {20, 30, 60, 100};
		for (float rate : rates)
		{
			Map map;
			Pilot p(&map);
			p.ms = 5;
			p.b.rotor = 1;
			double next = 0;
			long bits = 0;
			int updates = 0, sent = 0;
			int last[6] = {0, 0, 0, 0, 0, 0};
			const int n = 24000; // two minutes
			for (int i = 0; i < n; i++)
			{
				int buttons, look;
				Script(i / 2, 1, p.Height() < 500, buttons, look);
				p.Fly(0.005f, buttons, YawOfLook(look));
				if (p.t < next)
					continue;
				next += 1.0 / rate;
				updates++;
				const int now[6] = {(int)(p.b.origin.x * 8), (int)(p.b.origin.y * 8), (int)(p.b.origin.z * 8), (int)(Mod360(p.b.pitch) * 65536 / 360),
					(int)(p.b.yaw * 65536 / 360), (int)(Mod360(p.b.roll) * 65536 / 360)};
				int changed = 0;
				for (int k = 0; k < 6; k++)
					if (now[k] != last[k])
						changed += k < 3 ? 19 : 16;
				for (int k = 0; k < 6; k++)
					last[k] = now[k];
				if (changed)
					bits += 13 + 4 + 53 + changed, sent++;
			}
			printf("net: %3.0f updates a second: %.2f kB a second a client that sees it (%.1f bytes an update, %d of %d updates carried it)\n", rate,
				bits / 8.0 / 120.0 / 1000.0, sent ? bits / 8.0 / sent : 0, sent, updates);
		}
	}
	// the far corner
	{
		const V3 base = Make(30000, -30000, 2000);
		Net n(base);
		for (int i = 0; i < 30000; i++)
		{
			int buttons, look;
			Script(i, 0, n.body.origin.z - base.z < 500, buttons, look);
			n.Frame(i, Msec(i, 1), buttons, look);
		}
		printf("far: five minutes of prediction at 30,000 -30,000 2,000: %d corrections in %d commands, the client %.4f units from the server's body"
			" for the same command\n", n.pred.Corrections(), n.pred.Runs(), n.pred.LastError());
		const Others o20 = Watch(base, 20, 0.1f), o60 = Watch(base, 60, 0.048f), o100 = Watch(base, 100, 0.032f);
		printf("far: anyone else, 20 a second 0.1 s late: %.2f worst %.2f mean; 60 a second 0.048 late: %.2f / %.2f; 100 a second 0.032 late: %.2f / %.2f units\n",
			o20.worst, o20.mean, o60.worst, o60.mean, o100.worst, o100.mean);
		printf("far: a float's step at 30,000 is %.5f units; the entity's place goes in eighths (0.125) and its angles in %.4f degrees\n",
			nextafterf(30000.0f, 40000.0f) - 30000.0f, 360.0 / 65536);
	}
	return 0;
}

int RunTests(int argc, char** argv)
{
	if (argc >= 3 && 0 == strcmp(argv[1], "csv"))
		return Csv(argv[2]);
	if (argc >= 2 && 0 == strcmp(argv[1], "measure"))
		return Measure();
	TestHover();
	TestKeys();
	TestVtol();
	TestCushion();
	TestSinking();
	TestLimits();
	TestCrash();
	TestLedge();
	TestVehicles();
	TestSame();
	TestPredict(Make(0, 0, 0), "at the origin");
	TestPredict(Make(30000, -30000, 2000), "at 30,000 -30,000 2,000");
	TestWire();
	TestFence();
	TestOthers();
	TestFar();
	printf("%s: %d checks, %d wrong\n", g_failed ? "FAIL" : "PASS", g_checks, g_failed);
	return g_failed;
}

} // namespace h9heli

int main(int argc, char** argv)
{
	return h9heli::RunTests(argc, argv);
}
