// ---- H9 Spice rage: the rules alone (h9_rage_calc.h), with no engine --------------------------------------------------------------------
//   cmake --build <dir> --target rage_test --config Release, then run rage_test
#include "../h9_rage_calc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

using namespace h9rage;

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

// H9Rage as the server writes it: byte op, byte strength, short tenths
static int Msg4(unsigned char* b, int op, int strength, int tenths)
{
	b[0] = (unsigned char)op;
	b[1] = (unsigned char)strength;
	b[2] = (unsigned char)(tenths & 0xff);
	b[3] = (unsigned char)((tenths >> 8) & 0xff);
	return 4;
}

static void TestDecode()
{
	unsigned char b[8];
	Msg m;
	CHECK(Decode(b, Msg4(b, OP_DOSE, 70, 1200), m));
	CHECK(m.op == OP_DOSE && m.strength == 70 && Near(m.seconds, 120.0f));
	CHECK(Decode(b, Msg4(b, OP_FIT, 255, 9), m) && m.op == OP_FIT && m.strength == 255 && Near(m.seconds, 0.9f));
	CHECK(Decode(b, Msg4(b, OP_CLEAR, 0, 0), m) && m.op == OP_CLEAR);
	// a negative length reads as none
	CHECK(Decode(b, Msg4(b, OP_END, 0, -5), m) && m.seconds == 0.0f);

	// refused, and m left as it was
	m.op = 9;
	CHECK(!Decode(b, 3, m) && m.op == 9);
	CHECK(!Decode(b, 5, m) && m.op == 9);
	CHECK(!Decode(b, Msg4(b, 4, 0, 0), m) && m.op == 9);
	CHECK(!Decode(nullptr, 4, m) && m.op == 9);
}

static void TestDose()
{
	Rage r;
	CHECK(Level(r, 10.0f) == 0.0f && !Showing(r, 10.0f) && Alpha(r, 10.0f, 1.0f) == 0);

	// it builds in over BUILD seconds, no jump at the start
	Dose(r, 10.0f, 120.0f, 70);
	CHECK(Level(r, 10.0f) == 0.0f);
	CHECK(Level(r, 10.0f + BUILD * 0.5f) > 0.3f && Level(r, 10.0f + BUILD * 0.5f) < 0.7f);
	CHECK(Near(Level(r, 10.0f + BUILD), 1.0f));
	CHECK(Level(r, 10.0f + 0.5f) < Level(r, 10.0f + 1.0f));

	// it holds while the dose lasts, throbbing between 1 - THROB and 1 of its strength
	int lo = 255, hi = 0;
	for (float t = 20.0f; t < 25.0f; t += 0.05f)
	{
		const int a = Alpha(r, t, 1.0f);
		lo = a < lo ? a : lo;
		hi = a > hi ? a : hi;
	}
	CHECK(hi <= 70 && hi >= 68);
	CHECK(lo >= (int)(70 * (1.0f - THROB)) - 1 && lo < hi);
	CHECK(Near(Level(r, 129.9f), 1.0f));

	// it fades out after the dose, over FADE seconds, and is gone
	CHECK(Level(r, 130.0f + FADE * 0.5f) > 0.3f && Level(r, 130.0f + FADE * 0.5f) < 0.7f);
	CHECK(Level(r, 130.0f + FADE + 0.01f) == 0.0f && !Showing(r, 130.0f + FADE + 0.01f));

	// the cvar: 0 off, a half is half, more than 1 is 1
	CHECK(Alpha(r, 50.0f, 0.0f) == 0);
	CHECK(Alpha(r, 50.0f, 2.0f) == Alpha(r, 50.0f, 1.0f));
	CHECK(abs(Alpha(r, 50.0f, 0.5f) * 2 - Alpha(r, 50.0f, 1.0f)) <= 1);

	// never stronger than MOST, whatever the server says
	Rage s;
	Dose(s, 0.0f, 60.0f, 255);
	CHECK(Alpha(s, 30.0f, 1.0f) <= MOST && s.peak == (float)MOST);
	// never held longer than LONGEST
	Dose(s, 0.0f, 99999.0f, 60);
	CHECK(s.until == LONGEST);
}

static void TestRenewAndEnd()
{
	Rage r;
	// a dose taken again while one holds: the time is longer and nothing builds in again
	Dose(r, 0.0f, 20.0f, 70);
	Dose(r, 10.0f, 20.0f, 70);
	CHECK(r.start == 0.0f && r.until == 30.0f);
	CHECK(Near(Level(r, 25.0f), 1.0f));

	// the end comes early: it fades from now, and from what had come in when it was cut short while building
	Rage e;
	Dose(e, 0.0f, 60.0f, 70);
	End(e, 1.0f, 0.0f);
	const float at = Level(e, 1.0f);
	CHECK(at > 0.0f && at < 1.0f);
	CHECK(Level(e, 1.5f) < at);
	CHECK(Level(e, 1.0f + FADE + 0.01f) == 0.0f);
	// an end once it has faded changes nothing
	End(e, 100.0f, 2.0f);
	CHECK(Level(e, 100.0f) == 0.0f && !Showing(e, 100.0f));

	// a dose while it fades builds in again from what shows, with no jump
	Rage f;
	Dose(f, 0.0f, 10.0f, 70);
	const float mid = Level(f, 10.0f + FADE * 0.5f);
	Dose(f, 10.0f + FADE * 0.5f, 30.0f, 70);
	CHECK(fabsf(Level(f, 10.0f + FADE * 0.5f) - mid) < 0.06f);
	CHECK(Near(Level(f, 10.0f + FADE * 0.5f + BUILD), 1.0f));

	// a clock that went back (a new map) shows nothing; Clear clears
	Rage g;
	Dose(g, 10.0f, 30.0f, 70);
	CHECK(Level(g, 5.0f) == 0.0f && !Showing(g, 5.0f));
	f.Clear();
	CHECK(!Showing(f, 15.0f));
}

static void TestFit()
{
	Rage r;
	Fit(r, 5.0f, 1.2f, 110);
	CHECK(Showing(r, 5.01f));
	CHECK(Alpha(r, 5.0f, 1.0f) == 110);
	CHECK(!Showing(r, 6.21f) && Alpha(r, 6.21f, 1.0f) == 0);
	// it flickers: on and nearly off within its length, and weaker towards the end
	int on = 0, off = 0;
	for (float t = 5.0f; t < 6.2f; t += 0.01f)
	{
		const int a = Alpha(r, t, 1.0f);
		if (a > 40)
			on++;
		else
			off++;
	}
	CHECK(on > 10 && off > 10);
	// a fit over a haze: the stronger of the two
	Dose(r, 0.0f, 60.0f, 30);
	CHECK(Alpha(r, 5.0f, 1.0f) == 110);
	CHECK(Alpha(r, 7.0f, 1.0f) <= 30 && Alpha(r, 7.0f, 1.0f) > 20);
	// a fit is never longer than FIT_LONGEST
	Fit(r, 0.0f, 50.0f, 90);
	CHECK(r.fitLen == FIT_LONGEST);
	// the CLEAR op clears both
	Msg m;
	m.op = OP_CLEAR;
	m.strength = 0;
	m.seconds = 0.0f;
	Apply(r, m, 1.0f);
	CHECK(!Showing(r, 1.0f));
}

int main()
{
	TestDecode();
	TestDose();
	TestRenewAndEnd();
	TestFit();
	printf("rage_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
