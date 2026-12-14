// ---- MS implant meters: the rules alone (implanthud_calc.h), with no engine --------------------------------------------------------
//   cmake --build <dir> --target implanthud_test --config Release, then run implanthud_test
#include "implanthud_calc.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

using namespace msimp;

static int s_fail = 0, s_pass = 0;
#define CHECK(c)                                                \
	do                                                          \
	{                                                           \
		if (c)                                                  \
			s_pass++;                                           \
		else                                                    \
		{                                                       \
			s_fail++;                                           \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
		}                                                       \
	} while (0)

static bool Near(float a, float b, float eps = 0.01f)
{
	return fabsf(a - b) <= eps;
}

// A message as implants.md section 8 lays it out
struct Writer
{
	unsigned char b[256];
	int n = 0;
	void Byte(int v) { b[n++] = (unsigned char)v; }
	void Short(int v)
	{
		b[n++] = (unsigned char)(v & 0xff);
		b[n++] = (unsigned char)((v >> 8) & 0xff);
	}
	void Str(const char* s)
	{
		while (*s)
			b[n++] = (unsigned char)*s++;
		b[n++] = 0;
	}
	void MeterOf(int slot, const char* name, int flags, int left, int total, int active)
	{
		Byte(slot);
		Str(name);
		Byte(flags);
		Short(left);
		Short(total);
		Short(active);
	}
};

static Writer Show(int load, int flags, int overload, int n)
{
	Writer w;
	w.Byte(OP_SHOW);
	w.Byte(load);
	w.Byte(flags);
	w.Short(overload);
	w.Byte(n);
	if (n > 0)
		w.MeterOf(0, "Sandevistan", FLAG_ACTIVE, 300, 300, 40); // just used: 30 s cooldown, its effect 4 s
	if (n > 1)
		w.MeterOf(1, "Scanner", FLAG_READY, 0, 120, 0);
	return w;
}

static void TestDecode()
{
	State s;
	s.Clear();
	Writer w = Show(40, 0, 0, 2);
	CHECK(Decode(w.b, w.n, 10.0f, s) == OP_SHOW);
	CHECK(s.shown && s.load == 40 && s.loadFlags == 0 && s.n == 2 && Near(s.at, 10.0f));
	CHECK(s.m[0].slot == 0 && !strcmp(s.m[0].name, "Sandevistan") && s.m[0].flags == FLAG_ACTIVE);
	CHECK(Near(s.m[0].left, 30.0f) && Near(s.m[0].total, 30.0f) && Near(s.m[0].active, 4.0f));
	CHECK(s.m[1].slot == 1 && !strcmp(s.m[1].name, "Scanner") && s.m[1].flags == FLAG_READY && Near(s.m[1].total, 12.0f));

	// no actives: the bar alone
	Writer z = Show(0, 0, 0, 0);
	CHECK(Decode(z.b, z.n, 11.0f, s) == OP_SHOW && s.shown && s.n == 0);

	// HIDE clears
	Writer h;
	h.Byte(OP_HIDE);
	CHECK(Decode(h.b, h.n, 12.0f, s) == OP_HIDE && !s.shown && s.n == 0);

	// bad ones change nothing
	CHECK(Decode(w.b, w.n, 13.0f, s) == OP_SHOW);
	const State before = s;
	for (int cut = 1; cut < w.n; cut++)
	{
		State t = before;
		CHECK(Decode(w.b, cut, 14.0f, t) == OP_BAD);
		CHECK(!memcmp(&t, &before, sizeof(t)));
	}
	Writer three = Show(10, 0, 0, 2);
	three.b[5] = 3; // n: three meters
	CHECK(Decode(three.b, three.n, 14.0f, s) == OP_BAD && s.n == 2);
	Writer slot = Show(10, 0, 0, 1);
	slot.b[6] = 7; // a slot past the seven
	CHECK(Decode(slot.b, slot.n, 14.0f, s) == OP_BAD);
	Writer op;
	op.Byte(9);
	CHECK(Decode(op.b, op.n, 14.0f, s) == OP_BAD);
	CHECK(Decode(nullptr, 0, 14.0f, s) == OP_BAD);
	unsigned char big[MSG_MAX + 1] = {OP_HIDE};
	CHECK(Decode(big, sizeof(big), 14.0f, s) == OP_BAD && s.shown);

	// a load past 100 is 100; a long name is cut, never run past
	Writer l;
	l.Byte(OP_SHOW);
	l.Byte(250);
	l.Byte(0);
	l.Short(0);
	l.Byte(1);
	l.MeterOf(6, "An implant with a name far too long for a meter", 0, 0, 0, 0);
	CHECK(Decode(l.b, l.n, 15.0f, s) == OP_SHOW && s.load == 100 && strlen(s.m[0].name) == NAME_LEN - 1 && s.m[0].slot == 6);
	// a string that never ends
	Writer e;
	e.Byte(OP_SHOW);
	e.Byte(1);
	e.Byte(0);
	e.Short(0);
	e.Byte(1);
	e.Byte(0);
	e.Byte('A');
	e.Byte('B');
	CHECK(Decode(e.b, e.n, 16.0f, s) == OP_BAD && s.load == 100);
	// a byte that is not printable is a "?"
	Writer q;
	q.Byte(OP_SHOW);
	q.Byte(1);
	q.Byte(0);
	q.Short(0);
	q.Byte(1);
	q.Byte(2);
	q.Byte('X');
	q.Byte(0x9f);
	q.Byte(0);
	q.Byte(0);
	q.Short(0);
	q.Short(0);
	q.Short(0);
	CHECK(Decode(q.b, q.n, 16.0f, s) == OP_SHOW && !strcmp(s.m[0].name, "X?"));
}

static void TestFx()
{
	State s;
	s.Clear();
	Writer w = Show(40, 0, 0, 2);
	Decode(w.b, w.n, 1.0f, s);
	Writer f;
	f.Byte(OP_FX);
	f.Byte(FX_SANDEVISTAN);
	f.Byte(1);
	f.Byte(20);
	f.Short(45);
	Fx fx;
	memset(&fx, 0, sizeof(fx));
	CHECK(Decode(f.b, f.n, 2.0f, s, &fx) == OP_FX);
	CHECK(fx.effect == FX_SANDEVISTAN && fx.on && fx.rate == 20 && Near(fx.seconds, 4.5f));
	CHECK(s.shown && s.n == 2 && s.load == 40 && Near(s.at, 1.0f)); // the meters are left alone
	CHECK(Decode(f.b, f.n, 2.0f, s) == OP_FX); // no one to tell: still read
	CHECK(Decode(f.b, f.n - 1, 2.0f, s, &fx) == OP_BAD);
	f.b[3] = 250; // a rate past 100
	CHECK(Decode(f.b, f.n, 2.0f, s, &fx) == OP_FX && fx.rate == 100);
}

static void TestViews()
{
	State s;
	s.Clear();
	Writer w = Show(40, 0, 0, 2);
	Decode(w.b, w.n, 100.0f, s);
	View v = ViewOf(s, 0, 100.0f);
	CHECK(v.drawn && !v.ready && v.active && Near(v.activeFrac, 1.0f) && v.seconds == 30 && Near(v.fill, 0.0f));
	v = ViewOf(s, 0, 102.0f);
	CHECK(v.active && Near(v.activeFrac, 0.5f) && v.seconds == 28);
	v = ViewOf(s, 0, 115.0f);
	CHECK(!v.active && Near(v.fill, 0.5f) && v.seconds == 15);
	v = ViewOf(s, 0, 131.0f);
	CHECK(v.ready && Near(v.fill, 1.0f) && v.seconds == 0);
	v = ViewOf(s, 1, 100.0f);
	CHECK(v.ready && Near(v.fill, 1.0f));
	v = ViewOf(s, 0, 90.0f); // a clock that went back: as when it came
	CHECK(v.seconds == 30);
	CHECK(!ViewOf(s, 2, 100.0f).drawn && !ViewOf(s, -1, 100.0f).drawn);
	// blocked: never ready
	Writer b = Show(40, 0, 0, 1);
	b.b[6 + 1 + 12] = FLAG_BLOCKED; // slot, "Sandevistan\0" (12), then flags
	Decode(b.b, b.n, 0.0f, s);
	v = ViewOf(s, 0, 100.0f);
	CHECK(v.blocked && !v.ready);

	// the load bar
	Decode(w.b, w.n, 100.0f, s);
	LoadView l = LoadOf(s, 100.0f);
	CHECK(l.drawn && Near(l.fill, 0.4f) && !l.red && !l.overload);
	Writer hi = Show(76, 0, 0, 1);
	Decode(hi.b, hi.n, 100.0f, s);
	CHECK(LoadOf(s, 100.0f).red);
	Writer at75 = Show(75, 0, 0, 1);
	Decode(at75.b, at75.n, 100.0f, s);
	CHECK(!LoadOf(s, 100.0f).red);
	Writer flag = Show(70, LOAD_HIGH, 0, 1);
	Decode(flag.b, flag.n, 100.0f, s);
	CHECK(LoadOf(s, 100.0f).red);
	Writer over = Show(100, LOAD_OVERLOAD | LOAD_HIGH, 30, 1);
	Decode(over.b, over.n, 200.0f, s);
	l = LoadOf(s, 200.0f);
	CHECK(l.overload && l.red && l.seconds == 3 && Near(l.fill, 1.0f));
	l = LoadOf(s, 201.5f);
	CHECK(l.overload && l.seconds == 2);
	l = LoadOf(s, 203.1f);
	CHECK(!l.overload && l.seconds == 0);
	Writer none = Show(0, 0, 0, 0);
	Decode(none.b, none.n, 1.0f, s);
	CHECK(!LoadOf(s, 1.0f).drawn); // passive implants alone: nothing to show
	s.Clear();
	CHECK(!LoadOf(s, 1.0f).drawn);

	char t[32];
	OverloadText(3, t, sizeof(t));
	CHECK(!strcmp(t, "OVERLOAD 3"));
	CHECK(FlashOn(0.0f) && !FlashOn(0.13f) && FlashOn(0.26f));
	CHECK(!strcmp(Command(0), "ms_implant use 1") && !strcmp(Command(1), "ms_implant use 2") && !Command(2)[0]);
}

static void TestLayout()
{
	const int sizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 1024}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
	for (const auto& sz : sizes)
	{
		const int sw = sz[0], sh = sz[1];
		Box ab[msabil::METERS];
		msabil::Layout(sw, sh, ab);
		const Places p = Layout(sw, sh);
		for (int i = 0; i < METERS; i++)
		{
			const Box& m = p.meter[i];
			// the ability meters' size, on the screen, over none of the ability meters
			CHECK(m.w == ab[0].w && m.h == ab[0].h);
			CHECK(m.x >= 0 && m.R() <= sw && m.y >= 0 && m.B() <= sh);
			for (int k = 0; k < msabil::METERS; k++)
				CHECK(!msabil::Overlap(m, ab[k]));
			if (i > 0)
				CHECK(m.x == p.meter[i - 1].R() + msabil::GAP && m.y == p.meter[0].y);
			// the load bar is over them, the ability meters are not under it
			CHECK(p.load.B() <= m.y && p.load.x <= m.x && p.load.R() >= m.R());
		}
		for (int k = 0; k < msabil::METERS; k++)
			CHECK(!msabil::Overlap(p.load, ab[k]) && !msabil::Overlap(p.all, ab[k]));
		CHECK(p.load.h == LOAD_H && p.all.y == p.load.y && p.all.B() == p.meter[0].B());
		if (p.beside)
		{
			// on the ability row, after its last meter, before TS's ammo column
			CHECK(p.meter[0].y == ab[0].y && p.meter[0].x == ab[msabil::METERS - 1].R() + msabil::GAP);
			CHECK(p.meter[METERS - 1].R() <= sw - msabil::RIGHT_W - 8);
		}
		else
		{
			// the row over it, at its right end
			CHECK(p.meter[0].B() + msabil::GAP == ab[0].y && p.meter[METERS - 1].R() == ab[msabil::METERS - 1].R());
		}
	}
	// a wide screen has them beside, an 800 wide one over the row
	CHECK(Layout(1920, 1080).beside);
	CHECK(Layout(1280, 720).beside);
	CHECK(!Layout(800, 600).beside);
}

static void TestBinds()
{
	CHECK(!strcmp(DefaultKey(0), "MOUSE4") && !strcmp(DefaultKey(1), "MOUSE5"));
	char line[96];
	BindLine(1, line, sizeof(line));
	CHECK(!strcmp(line, "bind \"MOUSE5\" \"ms_implant use 2\"\n"));
	int out[METERS];
	const bool none[METERS] = {false, false};
	const char* free1[] = {"bind \"j\" \"x\"\n"};
	CHECK(PlanBinds(free1, 1, none, out) == 2 && out[0] == 0 && out[1] == 1);
	const bool first[METERS] = {true, false};
	CHECK(PlanBinds(free1, 1, first, out) == 1 && out[0] == 1);
	const char* taken[] = {"bind \"mouse4\" \"+attack2\"\n"}; // a config that holds MOUSE4: only MOUSE5 is given
	CHECK(PlanBinds(taken, 1, none, out) == 1 && out[0] == 1);
	const char* undone[] = {"bind \"MOUSE4\" \"x\"\nunbindall\n"};
	CHECK(PlanBinds(undone, 1, none, out) == 2);
}

int main()
{
	TestDecode();
	TestFx();
	TestViews();
	TestLayout();
	TestBinds();
	printf("implanthud_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
