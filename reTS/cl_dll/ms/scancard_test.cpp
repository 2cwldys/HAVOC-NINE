// ---- MS scan card: the rules alone (scancard_calc.h), with no engine -------------------------------------------------------------
//   cmake --build <dir> --target scancard_test --config Release, then run scancard_test
#include "scancard_calc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace msscan;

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

// A message as msscript's implants_basic.cpp writes it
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

static void TestDecode()
{
	State s;
	s.Clear();
	Writer w;
	w.Byte(OP_SHOW);
	w.Short(100); // 10 s
	w.Byte(2);
	w.Short(41);
	w.Byte(80);
	w.String("Goblin");
	w.Short(300);
	w.Byte(255); // out of range, kept at 100
	w.String("Troll\x01" "Chief");
	CHECK(Decode(w.b, w.n, 5.0f, s));
	CHECK(s.shown && s.count == 2 && s.t[0].index == 41 && s.t[0].health == 80 && !strcmp(s.t[0].name, "Goblin"));
	CHECK(s.t[1].index == 300 && s.t[1].health == 100 && !strcmp(s.t[1].name, "Troll Chief"));
	CHECK(fabsf(s.ends - 15.0f) < 0.01f);
	CHECK(Visible(s, 5.0f) && Visible(s, 6.5f) && !Visible(s, 7.5f)); // stale after STALE s without a message
	CHECK(Visible(s, 5.0f));

	// a message that carries no target shows nothing
	Writer e;
	e.Byte(OP_SHOW);
	e.Short(50);
	e.Byte(0);
	CHECK(Decode(e.b, e.n, 6.0f, s));
	CHECK(s.shown && s.count == 0 && !Visible(s, 6.0f));

	// HIDE clears
	CHECK(Decode(w.b, w.n, 7.0f, s));
	Writer h;
	h.Byte(OP_HIDE);
	CHECK(Decode(h.b, h.n, 8.0f, s));
	CHECK(!s.shown && s.count == 0 && !Visible(s, 8.0f));

	// a long name is cut
	Writer l;
	l.Byte(OP_SHOW);
	l.Short(50);
	l.Byte(1);
	l.Short(7);
	l.Byte(50);
	for (int i = 0; i < 60; i++)
		l.Byte('x');
	l.Byte(0);
	CHECK(Decode(l.b, l.n, 9.0f, s) && (int)strlen(s.t[0].name) == NAME_LETTERS - 1);
}

static void TestBad()
{
	State s;
	s.Clear();
	Writer w;
	w.Byte(OP_SHOW);
	w.Short(100);
	w.Byte(1);
	w.Short(41);
	w.Byte(80);
	w.String("Goblin");
	CHECK(Decode(w.b, w.n, 1.0f, s));
	const State before = s;
	CHECK(!Decode(NULL, 5, 2.0f, s) && !Decode(w.b, 0, 2.0f, s) && !Decode(w.b, MSG_MAX + 1, 2.0f, s));
	CHECK(!Decode(w.b, w.n - 1, 2.0f, s)); // the name's zero cut off
	CHECK(!Decode(w.b, 3, 2.0f, s));	   // under the header
	unsigned char bad[] = {9, 0, 0, 0};	   // an op that is not ours
	CHECK(!Decode(bad, 4, 2.0f, s));
	unsigned char many[] = {OP_SHOW, 10, 0, MAX_TARGETS + 1};
	CHECK(!Decode(many, 4, 2.0f, s));
	unsigned char lies[] = {OP_SHOW, 10, 0, 3, 1, 0, 50, 'a', 0}; // three targets promised, one sent
	CHECK(!Decode(lies, sizeof(lies), 2.0f, s));
	CHECK(s.count == before.count && s.t[0].index == 41); // untouched by every refusal
}

static void TestStrength()
{
	State s;
	s.Clear();
	Writer w;
	w.Byte(OP_SHOW);
	w.Short(30); // 3 s
	w.Byte(1);
	w.Short(5);
	w.Byte(50);
	w.String("A");
	CHECK(Decode(w.b, w.n, 10.0f, s));
	CHECK(Strength(s, 10.0f) == 1.0f && Strength(s, 11.9f) == 1.0f);
	Writer w2;
	w2.Byte(OP_SHOW);
	w2.Short(10); // the server resends: 1 s left at 12.0
	w2.Byte(1);
	w2.Short(5);
	w2.Byte(50);
	w2.String("A");
	CHECK(Decode(w2.b, w2.n, 12.0f, s));
	CHECK(Strength(s, 12.0f) == 1.0f && fabsf(Strength(s, 12.5f) - 0.5f) < 0.01f);
	CHECK(Strength(s, 13.0f) == 0.0f && Strength(s, 20.0f) == 0.0f);
}

static void TestPick()
{
	State s;
	s.Clear();
	s.shown = true;
	s.count = 3;
	float sx[3] = {500, 330, 100}, sy[3] = {300, 242, 100};
	bool ok[3] = {true, true, true};
	// a 640x480 screen, crosshair at (320, 240), radius 0.12 * 480 = 57.6
	CHECK(Pick(s, sx, sy, ok, 320, 240, 480) == 1);
	ok[1] = false; // behind the view: not chosen
	CHECK(Pick(s, sx, sy, ok, 320, 240, 480) == -1);
	ok[1] = true;
	sx[1] = 400; // too far from the crosshair
	CHECK(Pick(s, sx, sy, ok, 320, 240, 480) == -1);
	sx[2] = 315;
	sy[2] = 238; // nearer than another
	sx[1] = 330;
	sy[1] = 242;
	CHECK(Pick(s, sx, sy, ok, 320, 240, 480) == 2);
}

static void TestLayout()
{
	const int sizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1920, 1080}, {2560, 1440}, {320, 240}};
	for (const auto& sz : sizes)
	{
		const int cw = sz[0] / 6, ch = sz[1] / 12;
		const Box b = CardBox(sz[0], sz[1], cw, ch);
		CHECK(b.w == cw && b.h == ch);
		CHECK(b.x >= 8 && b.R() <= sz[0] - 8 && b.y >= 8 && b.B() <= sz[1] - 8); // on the screen
		CHECK(b.x > sz[0] / 2 || cw > sz[0] / 2 - 16);							   // to the right of the crosshair
		CHECK(abs((b.y + b.h / 2) - sz[1] / 2) <= sz[1] / 10);					   // about the crosshair's height
		const int s1 = BracketSize(300, sz[1]), s2 = BracketSize(3000, sz[1]);
		CHECK(s1 >= s2 && s2 >= (int)(10.0f * sz[1] / 480.0f) && s1 <= (int)(56.0f * sz[1] / 480.0f)); // nearer is larger, both held
	}
	CHECK(FillWidth(100, 100) == 100 && FillWidth(100, 0) == 0 && FillWidth(100, 50) == 50 && FillWidth(100, 1) == 1 && FillWidth(0, 50) == 0);
	int r, g, b;
	HealthColour(100, r, g, b);
	CHECK(g > r);
	HealthColour(45, r, g, b);
	CHECK(r > 200 && g > 200);
	HealthColour(10, r, g, b);
	CHECK(r > g);
}

int main()
{
	TestDecode();
	TestBad();
	TestStrength();
	TestPick();
	TestLayout();
	printf("scancard_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
