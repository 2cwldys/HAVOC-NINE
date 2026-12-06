// ---- MS boss bar: the rules alone (bossbar_calc.h), with no engine ---------------------------------------------------------------
//   cmake --build <dir> --target bossbar_test --config Release, then run bossbar_test
#include "bossbar_calc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace msboss;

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

static bool Near(float a, float b, float eps = 0.5f)
{
	return fabsf(a - b) <= eps;
}

// A message as msscript's strike.cpp writes it: byte op, short thousandths, byte phase, string name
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
	void String(const char* s)
	{
		do
			b[n++] = (unsigned char)*s;
		while (*s++);
	}
};

static Writer Show(int health, int phase, const char* name)
{
	Writer w;
	w.Byte(OP_SHOW);
	w.Short(health);
	w.Byte(phase);
	w.String(name);
	return w;
}

static void TestDecode()
{
	State s;
	s.Clear();
	Writer w = Show(1000, 0, "Heavy Work Mech");
	CHECK(Decode(w.b, w.n, 10.0f, s));
	CHECK(s.shown && s.health == 1000 && s.phase == 0 && !strcmp(s.name, "Heavy Work Mech"));
	CHECK(Near(TrailAt(s, 10.0f), 1000));
	CHECK(Visible(s, 10.0f) && Visible(s, 21.0f) && !Visible(s, 23.0f)); // stale after 12 s without a message

	// a hit: the trail holds at the old top, then slides to the health
	w = Show(700, 2, "Heavy Work Mech");
	CHECK(Decode(w.b, w.n, 11.0f, s));
	CHECK(s.health == 700 && s.phase == 2);
	CHECK(Near(TrailAt(s, 11.0f), 1000));
	CHECK(Near(TrailAt(s, 11.0f + TRAIL_HOLD), 1000));
	CHECK(Near(TrailAt(s, 11.0f + TRAIL_HOLD + 0.25f), 1000 - 0.25f * TRAIL_SPEED));
	CHECK(Near(TrailAt(s, 13.0f), 700)); // never under the health

	// a second hit while the trail slides: it starts from where the trail stands
	const float mid = TrailAt(s, 11.0f + TRAIL_HOLD + 0.1f);
	w = Show(600, 2, "Heavy Work Mech");
	CHECK(Decode(w.b, w.n, 11.0f + TRAIL_HOLD + 0.1f, s));
	CHECK(Near(TrailAt(s, 11.0f + TRAIL_HOLD + 0.1f), mid));

	// health back (the fight reset): no trail
	w = Show(1000, 0, "Heavy Work Mech");
	CHECK(Decode(w.b, w.n, 20.0f, s));
	CHECK(Near(TrailAt(s, 20.0f), 1000));

	// another boss: no trail from the last one
	w = Show(300, 0, "Heavy Work Mech");
	CHECK(Decode(w.b, w.n, 21.0f, s));
	w = Show(1000, 0, "Spider");
	CHECK(Decode(w.b, w.n, 21.0f, s));
	CHECK(!strcmp(s.name, "Spider") && Near(TrailAt(s, 21.0f), 1000));

	// HIDE clears
	Writer h;
	h.Byte(OP_HIDE);
	CHECK(Decode(h.b, h.n, 22.0f, s));
	CHECK(!s.shown && !Visible(s, 22.0f));

	// out of range numbers are kept in range; a name's control characters become spaces
	w = Show(5000, 1, "A\x01" "B");
	CHECK(Decode(w.b, w.n, 30.0f, s));
	CHECK(s.health == 1000 && !strcmp(s.name, "A B"));
	w = Show(-5, 1, "A");
	CHECK(Decode(w.b, w.n, 31.0f, s) && s.health == 0);

	// a long name is cut
	char longName[100];
	memset(longName, 'x', sizeof(longName) - 1);
	longName[sizeof(longName) - 1] = 0;
	w = Show(500, 0, longName);
	CHECK(Decode(w.b, w.n, 32.0f, s) && (int)strlen(s.name) == NAME_LETTERS - 1);
}

static void TestBad()
{
	State s;
	s.Clear();
	Writer w = Show(800, 0, "Mech");
	CHECK(Decode(w.b, w.n, 1.0f, s));
	State before = s;
	// cut short: no name's zero
	CHECK(!Decode(w.b, w.n - 1, 2.0f, s));
	CHECK(!memcmp(&before, &s, sizeof(s)));
	// too short for the numbers
	CHECK(!Decode(w.b, 3, 2.0f, s));
	// an unknown op
	unsigned char bad[4] = {9, 0, 0, 0};
	CHECK(!Decode(bad, 4, 2.0f, s));
	// nothing, or too much
	CHECK(!Decode(NULL, 0, 2.0f, s));
	CHECK(!Decode(w.b, MSG_MAX + 1, 2.0f, s));
	CHECK(!memcmp(&before, &s, sizeof(s)));
}

static void TestWords()
{
	CHECK(Percent(1000) == 100);
	CHECK(Percent(999) == 100);
	CHECK(Percent(991) == 100);
	CHECK(Percent(990) == 99);
	CHECK(Percent(1) == 1); // any health left never reads 0
	CHECK(Percent(0) == 0);
}

static void TestLayout()
{
	const int sizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1920, 1080}, {2560, 1440}, {320, 240}};
	for (const auto& sz : sizes)
	{
		Box name, bar;
		Layout(sz[0], sz[1], name, bar);
		CHECK(bar.w <= BAR_W_MAX && bar.w > 0);
		CHECK(bar.w >= BAR_W_MIN || bar.w == sz[0] - 32);
		CHECK(bar.x >= 16 && bar.R() <= sz[0] - 16); // on the screen
		CHECK(abs((bar.x + bar.R()) - sz[0]) <= 1);	 // centred
		CHECK(name.B() <= bar.y);					 // the name above the bar
		CHECK(bar.B() < sz[1] / 2 && bar.B() <= 100); // at the top
		CHECK(FillWidth(bar, 1000) == bar.w - 4 && FillWidth(bar, 0) == 0);
		CHECK(abs(FillWidth(bar, 500) - (bar.w - 4) / 2) <= 1);
	}
}

int main()
{
	TestDecode();
	TestBad();
	TestWords();
	TestLayout();
	printf("bossbar_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
