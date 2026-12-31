// The katana's directional fight without a game: common/h9_blade.h.
#include "h9_blade.h"

using namespace h9blade;

static int s_checks, s_bad;
#define CHECK(x) do { s_checks++; if (!(x)) { s_bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static const Numbers N = {0.15f, 0.2f, 0.6f};
static const float DT = 0.01f;

static Input In(bool attack, bool guard, int wish = 0, bool toss = false)
{
	Input in = {attack, guard, toss, true, true, wish, DT};
	return in;
}

// the same input for some seconds; how often each event came
struct Seen { int n[EVENT_THROW + 1]; };
static Seen Run(State& s, const Input& in, float seconds)
{
	Seen e = {};
	for (int i = 0; i < (int)(seconds / in.dt + 0.5f); i++)
		e.n[Step(s, in, N)]++;
	return e;
}

static void Cuts()
{
	State s = Fresh();
	Input press = In(true, false, DIR_OVER);
	CHECK(Step(s, press, N) == EVENT_RAISE && s.phase == PHASE_CHARGE && s.dir == DIR_OVER && s.chosen);
	Run(s, press, 0.08f);
	CHECK(Step(s, In(false, false), N) == EVENT_RELEASE && !s.charged && DamageScale(s, 0.3f, 1.6f) == 0.3f);
	Seen e = Run(s, In(false, false), 0.5f);
	CHECK(e.n[EVENT_LAND] == 1 && s.phase == PHASE_IDLE); // once

	float last = 0.3f;
	for (float held = 0.25f; held < 1.2f; held += 0.05f) // it grows from 0.3, to 1.6 and no further
	{
		s = Fresh();
		Run(s, In(true, false), held);
		Step(s, In(false, false), N);
		const float d = DamageScale(s, 0.3f, 1.6f);
		CHECK(s.charged && d >= last - 0.001f && d <= 1.6001f);
		last = d;
	}
	CHECK(fabsf(last - 1.6f) < 0.001f);

	s = Fresh(); // held for ever: never lets go by itself
	CHECK(Run(s, In(true, false), 30.0f).n[EVENT_LAND] == 0 && s.phase == PHASE_CHARGE);

	s = Fresh(); // left and right in turn with no flick
	int before = 0;
	for (int i = 0; i < 6; i++)
	{
		Step(s, In(true, false), N);
		CHECK((s.dir == DIR_LEFT || s.dir == DIR_RIGHT) && s.dir != before && !s.chosen);
		before = s.dir;
		Run(s, In(false, false), 0.4f);
	}

	s = Fresh(); // the flick may come a moment after the press, not later
	Step(s, In(true, false), N);
	Run(s, In(true, false), 0.05f);
	Step(s, In(true, false, DIR_THRUST), N);
	CHECK(s.dir == DIR_THRUST);
	Run(s, In(true, false), 0.3f);
	Step(s, In(true, false, DIR_LEFT), N);
	CHECK(s.dir == DIR_THRUST);

	s = Fresh(); // not while he may not
	Input no = In(true, false);
	no.canCut = false;
	CHECK(Run(s, no, 1.0f).n[EVENT_RAISE] == 0);
}

static void Guards()
{
	for (int cut = DIR_LEFT; cut < DIR_COUNT; cut++)
		for (int guard = DIR_LEFT; guard < DIR_COUNT; guard++)
		{
			const bool want = (cut == DIR_LEFT && guard == DIR_RIGHT) || (cut == DIR_RIGHT && guard == DIR_LEFT) ||
				(cut == guard && (cut == DIR_OVER || cut == DIR_THRUST));
			CHECK(GuardStops(guard, cut) == want);
		}
	CHECK(!GuardStops(DIR_NONE, DIR_NONE));
	// h9_blade_mirror: left and right are one, above and below are one, and neither pair stops the other
	for (int guard = DIR_NONE; guard < DIR_COUNT; guard++)
		for (int cut = DIR_LEFT; cut < DIR_COUNT; cut++)
			CHECK(GuardStops(guard, cut, true) == (guard != DIR_NONE && (guard <= DIR_RIGHT) == (cut <= DIR_RIGHT)));
	CHECK(!GuardStops(DIR_NONE, DIR_NONE, true));
	for (int guard = DIR_NONE; guard < DIR_COUNT; guard++)
		CHECK(SweepStops(guard) == (guard == DIR_LEFT || guard == DIR_RIGHT));

	State s = Fresh();
	CHECK(Step(s, In(false, true, DIR_LEFT), N) == EVENT_GUARD && s.dir == DIR_LEFT);
	CHECK(Run(s, In(false, true), 5.0f).n[EVENT_NONE] == 500 && s.phase == PHASE_GUARD && s.t > 4.9f); // it stays up
	CHECK(Step(s, In(false, true, DIR_OVER), N) == EVENT_TURN && s.dir == DIR_OVER && s.t > 4.9f);      // turned, not raised anew
	CHECK(Run(s, In(true, true), 1.0f).n[EVENT_RAISE] == 0);                                            // no cut with the guard up
	CHECK(Step(s, In(false, false), N) == EVENT_LOWER && s.phase == PHASE_IDLE);

	s = Fresh(); // a feint does no cut
	Run(s, In(true, false), 0.4f);
	CHECK(Step(s, In(true, true), N) == EVENT_FEINT && s.phase == PHASE_GUARD);
	CHECK(Run(s, In(false, true), 1.0f).n[EVENT_LAND] == 0);

	s = Fresh(); // the throw needs the guard
	CHECK(Step(s, In(false, false, 0, true), N) == EVENT_NONE);
	Step(s, In(false, true), N);
	CHECK(Step(s, In(false, true, 0, true), N) == EVENT_THROW && s.phase == PHASE_IDLE);

	s = Fresh(); // a stunt takes the guard down
	Step(s, In(false, true), N);
	Input stunt = In(false, true);
	stunt.canGuard = false;
	CHECK(Step(s, stunt, N) == EVENT_LOWER);
	CHECK(Step(s, stunt, N) == EVENT_NONE);

	for (int yaw = -180; yaw <= 180; yaw += 15) // 120 degrees: 60 to each side
		for (int off = -180; off < 180; off += 10)
		{
			const float a = (yaw + off) * 0.017453293f;
			CHECK(InFront((float)yaw, cosf(a) * 50, sinf(a) * 50, 120.0f) == (abs(off) <= 60));
			CHECK(InFront((float)yaw, cosf(a) * 50, sinf(a) * 50, 180.0f) == (abs(off) <= 90)); // h9_blade_arc_duel
		}
}

static void Refused()
{
	for (int d = DIR_LEFT; d < DIR_COUNT; d++)
	{
		State s = Fresh();
		s.refused = d;
		Step(s, In(true, false, d), N);
		CHECK(s.dir != d && IsDir(s.dir));
		Run(s, In(false, false), 0.5f);
		CHECK(s.refused == DIR_NONE);
		Step(s, In(true, false, d), N); // the one after that may
		CHECK(s.dir == d);
	}
}

static void Clashes()
{
	// two cuts let go "gap" seconds apart: the one that lands first finds the other on its way when the gap is under the strike time
	for (int gap = 0; gap <= 30; gap++)
	{
		State a = Fresh(), b = Fresh();
		Step(a, In(true, false), N);
		Step(b, In(true, false), N);
		bool met = false, landed = false;
		for (int i = 0; i < 100 && !landed; i++)
		{
			const int eb = Step(b, In(i < gap, false), N), ea = Step(a, In(false, false), N);
			if (ea == EVENT_LAND)
			{
				landed = true;
				met = b.phase == PHASE_STRIKE || eb == EVENT_LAND;
			}
		}
		CHECK(landed && (gap == 15 || met == (gap < 15)));
	}
	float me, him;
	ClashTimes(0, 0, me, him);
	CHECK(me == him);
	ClashTimes(100, 0, me, him);
	CHECK(me < him);
	ClashTimes(0, 100, me, him);
	CHECK(me > him);
	for (int i = 0; i <= 100; i += 5)
		for (int j = 0; j <= 100; j += 5)
		{
			float x, y, p, q;
			ClashTimes(i, j, x, y);
			ClashTimes(j, i, p, q);
			CHECK(x == q && y == p); // it does not matter who is asked
		}
}

static void Arcs()
{
	float y, p, y0, p0;
	ArcPoint(DIR_LEFT, 0, y0, p0);
	ArcPoint(DIR_LEFT, ARC - 1, y, p);
	CHECK(y0 > 20 && y < -20);
	ArcPoint(DIR_RIGHT, 0, y0, p0);
	CHECK(y0 < -20);
	ArcPoint(DIR_OVER, 0, y0, p0);
	ArcPoint(DIR_OVER, ARC - 1, y, p);
	CHECK(p0 < -20 && p > 10 && y == 0);
	for (int i = 0; i < ARC; i++)
	{
		ArcPoint(DIR_THRUST, i, y, p);
		CHECK(y == 0 && p == 0);
	}
}

static void Wire()
{
	for (int ph = 0; ph < PHASE_COUNT; ph++)
		for (int d = 0; d < DIR_COUNT; d++)
			for (int k = 0; k < 4; k++)
				for (int r = 0; r < DIR_COUNT; r++)
				{
					State s = {ph, d, (k & 1) != 0, (k & 2) != 0, 37 * k % 101, r, DIR_RIGHT, 0.5f};
					int a, b, c;
					float f;
					Pack(s, a, b, c, f);
					CHECK(a >= 0 && a < 512 && b >= 0 && b < 512 && c >= 0 && c < 512); // ten bits with a sign
					const State q = Unpack(a, b, c, f);
					CHECK(q.phase == s.phase && q.dir == s.dir && q.chosen == s.chosen && q.charged == s.charged && q.charge == s.charge &&
						q.refused == s.refused && q.side == s.side && q.t == s.t);
				}
	CHECK(Unpack(-1, 0, 0, 0).phase == PHASE_IDLE && Unpack(7, 0, 0, 0).phase == PHASE_IDLE && Unpack(511, 511, 511, -3).t >= 0);
	char key[32];
	WriteKey(key, sizeof(key), N);
	Numbers n;
	CHECK(ReadKey(key, n) && fabsf(n.strike - N.strike) < 0.0006f && fabsf(n.quick - N.quick) < 0.0006f && fabsf(n.full - N.full) < 0.0006f);
	n.marks = false;
	WriteKey(key, sizeof(key), n);
	n.marks = true;
	CHECK(ReadKey(key, n) && !n.marks && ReadKey("150,200,600", n) && n.marks);
	// the stamina: back faster at a walk, not at all at a run; a key without it is as before
	CHECK(ReadKey("150,200,600,1,0", n) && n.walk == 1.0f && n.run == 1.0f && Refill(n, 300, 270) == 1.0f);
	n.walk = 2.0f;
	n.run = 0.0f;
	char longest[40];
	WriteKey(longest, sizeof(longest), n);
	Numbers m;
	CHECK(ReadKey(longest, m) && m.walk == 2.0f && m.run == 0.0f && m.strike == n.strike);
	CHECK(Refill(m, 0, 270) == 2.0f && Refill(m, 81, 270) == 2.0f && Refill(m, 135, 270) == 2.0f && Refill(m, 189, 270) == 0.0f && Refill(m, 270, 270) == 0.0f && Refill(m, 270, 0) == 0.0f);
	// and a little more for whoever backs up, at a walk and at a run; to a side, forward or standing none
	CHECK(Refill(m, 81, 270, -81) == 2.5f && Refill(m, 270, 270, -270) == 0.5f && Refill(m, 81, 270, 81) == 2.0f && Refill(m, 81, 270, -30) == 2.0f && Refill(m, 5, 270, -5) == 2.0f);
	CHECK(ReadKey("150,200,600,1,0", m) && Refill(m, 81, 270, -81) == 1.0f);
	n.strike = 1.0f, n.quick = 2.0f, n.full = 5.0f, n.walk = n.run = 10.0f;
	WriteKey(longest, sizeof(longest), n);
	CHECK(ReadKey(longest, m) && m.run == 10.0f && m.full == 5.0f && !m.either);
	n.either = true;
	WriteKey(longest, sizeof(longest), n);
	CHECK(ReadKey(longest, m) && m.either && m.run == 10.0f);
	n.walk = n.run = 1.0f;
	WriteKey(longest, sizeof(longest), n);
	CHECK(ReadKey(longest, m) && m.either && m.walk == 1.0f && m.run == 1.0f);
	// held too long: as hard as it gets until then, down to a quick cut a second later
	n = N;
	n.tires = 1.5f;
	WriteKey(longest, sizeof(longest), n);
	CHECK(ReadKey(longest, m) && m.tires == 1.5f && !m.either && m.walk == 1.0f && m.bound == n.bound);
	CHECK(ChargeAt(0.1f, m) == 0.0f && ChargeAt(0.2f, m) == 0.0f && fabsf(ChargeAt(0.3f, m) - 0.25f) < 0.01f && fabsf(ChargeAt(0.4f, m) - 0.5f) < 0.01f && ChargeAt(0.6f, m) == 1.0f && ChargeAt(1.5f, m) == 1.0f && fabsf(ChargeAt(2.0f, m) - 0.5f) < 0.01f && ChargeAt(2.5f, m) == 0.0f);
	CHECK(ChargeAt(9.0f, N) == 1.0f);
	const float holds[] = {0.1f, 0.4f, 1.0f, 2.0f, 3.0f};
	const bool charged[] = {false, true, true, true, false};
	for (int i = 0; i < 5; i++)
	{
		State s = Fresh();
		Input in = {true, false, false, true, true, 0, 0.0f};
		Step(s, in, m);
		in.dt = holds[i];
		Step(s, in, m);
		CHECK(Tires(s, m) == (holds[i] > 1.5f) && !Tires(s, N));
		in.attack = false, in.dt = 0.0f;
		CHECK(Step(s, in, m) == EVENT_RELEASE && s.charged == charged[i] && s.charge == (int)(ChargeAt(holds[i], m) * 100.0f));
	}
	n.strike = 1.0f, n.quick = 2.0f, n.full = 5.0f, n.walk = n.run = 10.0f, n.either = true, n.tires = 10.0f, n.bound = true;
	WriteKey(longest, sizeof(longest), n);
	CHECK(strlen(longest) < sizeof(longest) - 1 && ReadKey(longest, m) && m.tires == 10.0f && m.either && m.run == 10.0f);
	CHECK(!ReadKey("", n) && !ReadKey(nullptr, n) && !ReadKey("x", n) && !ReadKey("1,2", n) && !ReadKey("-1,2,3", n));
}

static void Flicks()
{
	const struct { float x, y; int dir; } rows[] = {{1, 0.2f, DIR_LEFT}, {-1, 0.2f, DIR_RIGHT}, {0.1f, 1, DIR_OVER}, {0.1f, -1, DIR_THRUST}};
	for (int fps = 30; fps <= 300; fps *= 3)
		for (const auto& r : rows)
		{
			Flick f = {};
			int d = 0;
			for (int i = 0; i < fps / 20 + 1; i++) // 100 degrees a second for a twentieth
				d = FlickStep(f, r.x * 100.0f / fps, r.y * 100.0f / fps, 1.0f / fps);
			CHECK(d == r.dir);
			for (int i = 0; i < fps; i++)
				d = FlickStep(f, 0, 0, 1.0f / fps);
			CHECK(d == DIR_NONE); // forgotten
			for (int i = 0; i < fps; i++)
				d = FlickStep(f, r.x * 5.0f / fps, r.y * 5.0f / fps, 1.0f / fps);
			CHECK(d == DIR_NONE); // aiming slowly is no flick
		}
	// A guard turned by a flick stays when the aim comes back, and turns when a flick the other way is meant
	for (int fps = 30; fps <= 300; fps *= 3)
	{
		Flick f = {};
		int d = 0;
		for (int i = 0; i < fps / 10; i++)
			d = FlickStep(f, 100.0f / fps, 0, 1.0f / fps, FLICK_TURN, true);
		CHECK(d == DIR_LEFT);
		for (int i = 0; i < fps / 10; i++)
		{
			d = FlickStep(f, -80.0f / fps, 0, 1.0f / fps, FLICK_TURN, true);
			CHECK(d != DIR_RIGHT);
		}
		for (int i = 0; i < fps / 5; i++)
			d = FlickStep(f, -100.0f / fps, 0, 1.0f / fps, FLICK_TURN, true);
		CHECK(d == DIR_RIGHT);
	}
	CHECK(KeysDir(true, false, true, false) == DIR_LEFT && KeysDir(false, true, false, false) == DIR_RIGHT);
	CHECK(KeysDir(false, false, true, false) == DIR_OVER && KeysDir(true, true, false, true) == DIR_THRUST && KeysDir(false, false, false, false) == DIR_NONE);
}

int main()
{
	Cuts();
	Guards();
	Refused();
	Clashes();
	Arcs();
	Wire();
	Flicks();
	printf("%d checks, %d failed\n", s_checks, s_bad);
	return s_bad != 0;
}
