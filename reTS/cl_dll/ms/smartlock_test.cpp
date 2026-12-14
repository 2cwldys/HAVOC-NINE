// ---- MS smart lock: the rules alone (smartlock_calc.h), with no engine --------------------------------------------------------------
//   cmake --build <dir> --target smartlock_test --config Release, then run smartlock_test
#include "smartlock_calc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace mssmart;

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

// A message as msscript's smartlink.cpp writes it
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
};
static Writer Show(int nLocks, int scale, int lockHundredths, int build, int progress, const int* ents)
{
	Writer w;
	w.Byte(OP_SHOW);
	w.Byte(nLocks);
	w.Byte(scale);
	w.Byte(lockHundredths);
	w.Short(build);
	w.Byte(progress);
	for (int i = 0; i < nLocks; i++)
		w.Short(ents[i]);
	return w;
}

static void TestDecode()
{
	State s;
	s.Clear();
	const int ents[2] = {77, 300};
	Writer w = Show(2, 60, 30, 412, 40, ents);
	CHECK(Decode(w.b, w.n, 10.0f, s));
	CHECK(s.shown && s.count == 2 && s.lock[0] == 77 && s.lock[1] == 300 && s.build == 412);
	CHECK(s.scalePct == 60 && fabsf(s.lockTime - 0.30f) < 0.001f && fabsf(s.progress - 0.40f) < 0.001f && s.at == 10.0f);
	// no locks, none building: valid, and draws nothing
	Writer e = Show(0, 60, 30, 0, 0, NULL);
	CHECK(Decode(e.b, e.n, 11.0f, s) && s.count == 0 && s.build == 0 && !Visible(s, 11.0f));
	// a lock only
	const int one[1] = {5};
	Writer o = Show(1, 90, 18, 0, 0, one);
	CHECK(Decode(o.b, o.n, 12.0f, s) && s.count == 1 && s.scalePct == 90 && Visible(s, 12.0f));
	// HIDE clears
	unsigned char hide[1] = {OP_HIDE};
	CHECK(Decode(hide, 1, 13.0f, s) && !s.shown && s.count == 0 && !Visible(s, 13.0f));
}

static void TestBad()
{
	State s;
	s.Clear();
	const int ents[3] = {1, 2, 3};
	Writer w = Show(3, 60, 30, 0, 0, ents);
	CHECK(Decode(w.b, w.n, 1.0f, s) && s.count == 3);
	State before = s;
	CHECK(!Decode(w.b, w.n - 1, 2.0f, s));	   // a short message
	CHECK(!Decode(w.b, w.n + 1, 2.0f, s));	   // a long one
	Writer four = Show(3, 60, 30, 0, 0, ents); // four locks in a three-lock message
	four.b[1] = 4;
	CHECK(!Decode(four.b, four.n, 2.0f, s));
	Writer zero = Show(1, 60, 0, 0, 0, ents); // a lock time of nothing
	CHECK(!Decode(zero.b, zero.n, 2.0f, s));
	unsigned char op[8] = {9, 0, 0, 30, 0, 0, 0, 0};
	CHECK(!Decode(op, 8, 2.0f, s));			// an op it does not know
	CHECK(!Decode(NULL, 8, 2.0f, s) && !Decode(w.b, 0, 2.0f, s) && !Decode(w.b, 500, 2.0f, s));
	CHECK(memcmp(&before, &s, sizeof(s)) == 0); // a bad message leaves the state as it was
	unsigned char longHide[2] = {OP_HIDE, 0};
	CHECK(!Decode(longHide, 2, 2.0f, s));
	// the percents are held
	Writer big = Show(0, 250, 30, 9, 250, NULL);
	CHECK(Decode(big.b, big.n, 3.0f, s) && s.scalePct == 100 && s.progress == 1.0f);
}

static void TestProgress()
{
	State s;
	s.Clear();
	Writer w = Show(0, 60, 30, 8, 0, NULL); // a lock starts building at 10.0, takes 0.3 s
	Decode(w.b, w.n, 10.0f, s);
	CHECK(BuildProgress(s, 10.0f) == 0.0f);
	CHECK(fabsf(BuildProgress(s, 10.15f) - 0.5f) < 0.01f);
	CHECK(BuildProgress(s, 10.3f) == 1.0f && BuildProgress(s, 12.0f) == 1.0f); // never past 1
	CHECK(BuildProgress(s, 9.0f) == 0.0f);									   // a clock that went back
	Writer h = Show(0, 60, 30, 8, 50, NULL);								   // resent half way: carries on from there
	Decode(h.b, h.n, 20.0f, s);
	CHECK(fabsf(BuildProgress(s, 20.0f) - 0.5f) < 0.01f && fabsf(BuildProgress(s, 20.075f) - 0.75f) < 0.01f);
	Writer none = Show(0, 60, 30, 0, 50, NULL);
	Decode(none.b, none.n, 21.0f, s);
	CHECK(BuildProgress(s, 21.1f) == 0.0f); // none building
}

static void TestStale()
{
	State s;
	s.Clear();
	const int one[1] = {5};
	Writer w = Show(1, 60, 30, 0, 0, one);
	Decode(w.b, w.n, 100.0f, s);
	CHECK(Visible(s, 100.0f) && Visible(s, 102.9f));
	CHECK(!Visible(s, 103.0f) && !Visible(s, 200.0f)); // the server went quiet
	CHECK(!Visible(s, 90.0f));						   // a clock that went far back
}

static void TestLook()
{
	const int sizes[] = {240, 480, 600, 768, 1080, 1440};
	for (int h : sizes)
	{
		const int near = BracketSize(300, h), far = BracketSize(5000, h);
		CHECK(near >= far);
		CHECK(far >= (int)(12.0f * h / 480.0f) && near <= (int)(60.0f * h / 480.0f));
		CHECK(GrowingSide(near, 0.0f) > GrowingSide(near, 0.5f) && GrowingSide(near, 0.5f) > GrowingSide(near, 1.0f)); // it closes in
		CHECK(GrowingSide(near, 1.0f) == near);																		  // and ends at the locked size
		CHECK(GrowingSide(near, -1.0f) == GrowingSide(near, 0.0f) && GrowingSide(near, 5.0f) == near);
	}
	CHECK(BuildAlpha(0.0f) < BuildAlpha(0.5f) && BuildAlpha(0.5f) < BuildAlpha(1.0f) && BuildAlpha(1.0f) <= LOCKED_ALPHA && BuildAlpha(0.0f) > 0);
	int r, g, b, r2, g2, b2;
	BuildColour(r, g, b);
	LockColour(r2, g2, b2);
	CHECK(r2 > g2 && r2 > b2 && g > b && (g != g2 || r != r2)); // red for a lock, amber for the lock being built
}

int main()
{
	TestDecode();
	TestBad();
	TestProgress();
	TestStale();
	TestLook();
	printf("smartlock_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
