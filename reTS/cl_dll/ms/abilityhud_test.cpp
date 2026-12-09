// ---- MS ability meters: the rules alone (abilityhud_calc.h), with no engine ---------------------------------------------------------
//   cmake --build <dir> --target abilityhud_test --config Release, then run abilityhud_test
#include "abilityhud_calc.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

using namespace msabil;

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

// A message as msscript's abilities.cpp writes it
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
	void MeterOf(int flags, int left, int total, int charge, int active)
	{
		Byte(flags);
		Short(left);
		Short(total);
		Byte(charge);
		Short(active);
	}
};

static Writer Show(int cls)
{
	Writer w;
	w.Byte(OP_SHOW);
	w.Byte(cls);
	w.MeterOf(0, 60, 120, 0, 0);			 // grenade: 6 of 12 s left
	w.MeterOf(FLAG_ACTIVE, 250, 250, 0, 60); // class: just used, its effect 6 s
	w.MeterOf(0, 0, 0, 45, 0);				 // super: 45%
	return w;
}

static void TestDecode()
{
	State s;
	s.Clear();
	Writer w = Show(1);
	CHECK(w.n == 26);
	CHECK(Decode(w.b, w.n, 10.0f, s));
	CHECK(s.shown && s.cls == 1 && Near(s.at, 10.0f));
	CHECK(Near(s.m[M_GRENADE].left, 6.0f) && Near(s.m[M_GRENADE].total, 12.0f));
	CHECK(s.m[M_CLASS].flags == FLAG_ACTIVE && Near(s.m[M_CLASS].active, 6.0f));
	CHECK(s.m[M_SUPER].charge == 45 && Near(s.m[M_SUPER].total, 0));

	// cut short: refused, the state as it was
	State before = s;
	CHECK(!Decode(w.b, w.n - 1, 11.0f, s));
	CHECK(s.shown && Near(s.at, 10.0f) && s.cls == before.cls);
	// a class this client does not know, an op it does not know, nothing, too much
	Writer bad = Show(3);
	CHECK(!Decode(bad.b, bad.n, 11.0f, s));
	unsigned char op9[1] = {9};
	CHECK(!Decode(op9, 1, 11.0f, s));
	CHECK(!Decode(w.b, 0, 11.0f, s));
	CHECK(!Decode(w.b, MSG_MAX + 1, 11.0f, s));
	CHECK(!Decode(nullptr, 5, 11.0f, s));
	CHECK(s.shown);
	// a charge past 100 and a negative time are held in bounds
	Writer odd;
	odd.Byte(OP_SHOW);
	odd.Byte(0);
	odd.MeterOf(0, -5, 100, 0, -1);
	odd.MeterOf(0, 0, 100, 0, 0);
	odd.MeterOf(0, 0, 0, 250, 0);
	CHECK(Decode(odd.b, odd.n, 1.0f, s));
	CHECK(Near(s.m[0].left, 0) && Near(s.m[0].active, 0) && s.m[2].charge == 100);
	// hide
	unsigned char hide[1] = {OP_HIDE};
	CHECK(Decode(hide, 1, 12.0f, s));
	CHECK(!s.shown);
}

static void TestView()
{
	State s;
	s.Clear();
	View v0 = ViewOf(s, M_GRENADE, 5.0f);
	CHECK(!v0.ready && Near(v0.fill, 0)); // nothing shown: nothing to say
	Writer w = Show(2);
	CHECK(Decode(w.b, w.n, 100.0f, s));
	// the grenade: half full when it came, filling with the client's clock, ready after 6 s
	View g = ViewOf(s, M_GRENADE, 100.0f);
	CHECK(!g.ready && Near(g.fill, 0.5f) && g.seconds == 6);
	g = ViewOf(s, M_GRENADE, 103.0f);
	CHECK(!g.ready && Near(g.fill, 0.75f) && g.seconds == 3);
	g = ViewOf(s, M_GRENADE, 105.5f);
	CHECK(!g.ready && g.seconds == 1);
	g = ViewOf(s, M_GRENADE, 106.0f);
	CHECK(g.ready && Near(g.fill, 1) && g.seconds == 0);
	g = ViewOf(s, M_GRENADE, 90.0f); // a clock before the message (a new map): as when it came
	CHECK(Near(g.fill, 0.5f));
	// the class ability: empty, its effect running for 6 s
	View c = ViewOf(s, M_CLASS, 100.0f);
	CHECK(!c.ready && Near(c.fill, 0) && c.active && Near(c.activeLeft, 6) && Near(c.activeFrac, 1));
	c = ViewOf(s, M_CLASS, 103.0f);
	CHECK(c.active && Near(c.activeFrac, 0.5f) && Near(c.fill, 0.12f));
	c = ViewOf(s, M_CLASS, 106.5f);
	CHECK(!c.active && Near(c.activeLeft, 0) && Near(c.activeFrac, 0));
	// the super: its charge, never filled by the clock
	View su = ViewOf(s, M_SUPER, 100.0f);
	CHECK(!su.ready && su.percent == 45 && Near(su.fill, 0.45f));
	su = ViewOf(s, M_SUPER, 500.0f);
	CHECK(!su.ready && Near(su.fill, 0.45f));
	// ready and blocked as the server says
	Writer r;
	r.Byte(OP_SHOW);
	r.Byte(0);
	r.MeterOf(FLAG_READY | FLAG_BLOCKED, 0, 120, 0, 0);
	r.MeterOf(FLAG_READY, 0, 250, 0, 0);
	r.MeterOf(FLAG_READY, 0, 0, 100, 0);
	CHECK(Decode(r.b, r.n, 0, s));
	CHECK(ViewOf(s, M_GRENADE, 0).blocked && ViewOf(s, M_GRENADE, 0).ready);
	CHECK(ViewOf(s, M_SUPER, 0).ready && Near(ViewOf(s, M_SUPER, 0).fill, 1));
	CHECK(!ViewOf(s, 7, 0).ready);
}

static void TestCarried()
{
	State s;
	s.Clear();
	Writer w;
	w.Byte(OP_SHOW);
	w.Byte(NO_CLASS);
	w.MeterOf(FLAG_COUNTED, 60, 120, 3, 0);
	w.MeterOf(0, 0, 0, 0, 0);
	w.MeterOf(0, 0, 0, 0, 0);
	CHECK(Decode(w.b, w.n, 10.0f, s) && s.cls == NO_CLASS);
	View v = ViewOf(s, M_GRENADE, 10.0f);
	CHECK(!v.ready && v.count == 3 && v.seconds == 6 && Near(v.fill, 0.5f));
	v = ViewOf(s, M_GRENADE, 17.0f);
	CHECK(v.ready && v.count == 3);
	// the last one is gone: never ready, however long it waits
	Writer e;
	e.Byte(OP_SHOW);
	e.Byte(NO_CLASS);
	e.MeterOf(FLAG_COUNTED, 60, 120, 0, 0);
	e.MeterOf(0, 0, 0, 0, 0);
	e.MeterOf(0, 0, 0, 0, 0);
	CHECK(Decode(e.b, e.n, 10.0f, s));
	v = ViewOf(s, M_GRENADE, 30.0f);
	CHECK(!v.ready && v.count == 0 && v.seconds == 0 && Near(v.fill, 0));
	CHECK(Drawn(NO_CLASS, M_GRENADE) && !Drawn(NO_CLASS, M_CLASS) && !Drawn(NO_CLASS, M_SUPER) && Drawn(0, M_SUPER));
	CHECK(Place(NO_CLASS, M_GRENADE) == 1 && Place(2, M_SUPER) == 2);
	// a class's grenade without a count, as a server of protocol 1 sends it
	Writer c = Show(0);
	CHECK(Decode(c.b, c.n, 0, s) && ViewOf(s, M_GRENADE, 0).count == -1);
}

static void TestNames()
{
	CHECK(!strcmp(Name(0, M_GRENADE), "Grenade") && !strcmp(Name(2, M_GRENADE), "Grenade"));
	CHECK(!strcmp(Name(0, M_CLASS), "Barrier") && !strcmp(Name(1, M_CLASS), "Burst") && !strcmp(Name(2, M_CLASS), "Station"));
	CHECK(!strcmp(Name(0, M_SUPER), "Shockwave") && !strcmp(Name(1, M_SUPER), "Precise shot") && !strcmp(Name(2, M_SUPER), "Pulse"));
	CHECK(!strcmp(Name(5, M_CLASS), ""));
	CHECK(!strcmp(Command(M_GRENADE), "ms_ability grenade") && !strcmp(Command(M_CLASS), "ms_ability class") && !strcmp(Command(M_SUPER), "ms_ability super"));
	char k[16];
	KeyLabel("j", k, sizeof(k));
	CHECK(!strcmp(k, "J"));
	KeyLabel("MWHEELDOWN", k, sizeof(k));
	CHECK(!strcmp(k, "MWHEELD"));
	KeyLabel(nullptr, k, sizeof(k));
	CHECK(!strcmp(k, ""));
	KeyLabel("<NOT BOUND>", k, sizeof(k));
	CHECK(!strcmp(k, ""));
	KeyLabel("mouse4", k, 3);
	CHECK(!strcmp(k, "MO"));
}

static void TestLayout()
{
	const int sizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1366, 768}, {1920, 1080}, {2560, 1440}};
	for (const auto& sz : sizes)
	{
		const int sw = sz[0], sh = sz[1];
		Box b[METERS];
		Layout(sw, sh, b);
		// TS's own boxes: the left column (team, health, free slots, credits) and the ammo column's lowest four rows
		const Box left[] = {{8, sh - 0x44, 0x7f, 0x13}, {8, sh - 0x30, 0x7f, 0x27}, {0x88, sh - 0x1c, 0x7f, 0x13}, {0x88, sh - 0x30, 0x7f, 0x13}};
		const Box ammo = {sw - 0x88, sh - 88, 0x80, 80};
		for (int i = 0; i < METERS; i++)
		{
			CHECK(b[i].x >= 0 && b[i].R() <= sw && b[i].y >= 0 && b[i].B() <= sh);
			CHECK(b[i].w >= BAR_W_MIN && b[i].w <= BAR_W_MAX && b[i].h == BAR_H);
			for (const Box& l : left)
				CHECK(!Overlap(b[i], l));
			CHECK(!Overlap(b[i], ammo));
			if (i > 0)
				CHECK(b[i].x == b[i - 1].R() + GAP && b[i].y == b[i - 1].y);
		}
		// in the middle
		CHECK(abs((b[0].x + b[2].R()) / 2 - sw / 2) <= 1);
	}
	Box b[METERS];
	Layout(1920, 1080, b);
	CHECK(b[0].w == BAR_W_MAX && b[0].y == 1080 - 0x1c);
	Layout(640, 480, b);
	CHECK(b[0].y == 480 - 0x58);
}

static void TestBinds()
{
	CHECK(ConfigBindsKey("bind \"j\" \"+jump\"\n", "j"));
	CHECK(ConfigBindsKey("bind j +jump", "J"));
	CHECK(ConfigBindsKey("unbindall\nbind \"J\" \"say hi; say there\"\r\n", "j"));
	CHECK(!ConfigBindsKey("bind \"jj\" \"x\"\n", "j"));
	CHECK(!ConfigBindsKey("bind \"j\" \"x\"\nunbind j\n", "j"));
	CHECK(!ConfigBindsKey("bind \"j\" \"x\"\nunbindall\n", "j"));
	CHECK(!ConfigBindsKey("// bind \"j\" \"x\"\n", "j"));
	CHECK(!ConfigBindsKey("bind \"k\" \"bind j x\"\n", "j")); // a bind inside a quoted command is the command's, not this line's
	CHECK(!ConfigBindsKey("bind \"j\"\n", "j"));			  // only asks what j does
	CHECK(!ConfigBindsKey("bind \"j\" \"\"\n", "j"));		  // bound to nothing
	CHECK(ConfigBindsKey("echo hi; bind j x // a note\n", "j"));
	CHECK(!ConfigBindsKey("", "j"));
	CHECK(!ConfigBindsKey(nullptr, "j"));
	CHECK(ConfigBindsKey("bind \"n\" \"x\"", "n")); // no line end at the end of the file

	// TS's stock config (H9XASH/ts/config.stock.cfg) leaves the three free
	const char* stock = "unbindall\nbind \"b\" \"buy\"\nbind \"e\" \"+use\"\nbind \"g\" \"useitems\"\nbind \"h\" \"impulse 201\"\n"
						"bind \"i\" \"cl_h9_inventory\"\nbind \"k\" \"+voicerecord\"\nbind \"q\" \"+alt1\"\nbind \"z\" \"usepowerup\"\n";
	for (int i = 0; i < METERS; i++)
		CHECK(!ConfigBindsKey(stock, DefaultKey(i)));
	int out[METERS];
	bool none[METERS] = {false, false, false};
	const char* one[] = {stock};
	CHECK(PlanBinds(one, 1, none, out) == 3 && out[0] == 0 && out[1] == 1 && out[2] == 2);
	// a key the player uses is never taken, nor a command the player already has a key for
	const char* mine[] = {stock, "bind \"l\" \"+klook\"\n"};
	bool has[METERS] = {false, false, true};
	CHECK(PlanBinds(mine, 2, has, out) == 1 && out[0] == M_GRENADE);
	// a later config's unbind frees it again only in that config: an earlier one that binds it still counts
	const char* later[] = {"bind j x\n", "unbind j\n"};
	CHECK(PlanBinds(later, 2, none, out) == 2 && out[0] == M_CLASS);
	char line[64];
	BindLine(M_SUPER, line, sizeof(line));
	CHECK(!strcmp(line, "bind \"n\" \"ms_ability super\"\n"));
}

int main()
{
	TestDecode();
	TestView();
	TestCarried();
	TestNames();
	TestLayout();
	TestBinds();
	printf("abilityhud_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
