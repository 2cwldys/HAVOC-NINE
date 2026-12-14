// ---- H9 implant effects: the rules alone (h9_implantfx_calc.h), with no engine ------------------------------------------------------
//   cmake --build <dir> --target implantfx_test --config Release, then run implantfx_test
#include "../h9_implantfx_calc.h"

#include <math.h>
#include <stdio.h>

using namespace h9ifx;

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

// MSImpGhost as the server writes it: byte effect, byte entindex, byte on, short tenths
static int Ghost5(unsigned char* b, int effect, int ent, int on, int tenths)
{
	b[0] = (unsigned char)effect;
	b[1] = (unsigned char)ent;
	b[2] = (unsigned char)on;
	b[3] = (unsigned char)(tenths & 0xff);
	b[4] = (unsigned char)((tenths >> 8) & 0xff);
	return 5;
}

static void TestDecode()
{
	unsigned char b[8];
	Ghost g;
	int n = Ghost5(b, 1, 7, 1, 85);
	CHECK(DecodeGhost(b, n, g));
	CHECK(g.effect == 1 && g.ent == 7 && g.on && Near(g.seconds, 8.5f));
	n = Ghost5(b, 1, 128, 0, 0);
	CHECK(DecodeGhost(b, n, g) && g.ent == 128 && !g.on && g.seconds == 0.0f);

	// refused, and g left as it was
	g.ent = 99;
	n = Ghost5(b, 1, 7, 1, 10);
	CHECK(!DecodeGhost(b, n - 1, g) && g.ent == 99); // short
	CHECK(!DecodeGhost(b, n + 1, g) && g.ent == 99); // long
	CHECK(!DecodeGhost(nullptr, 5, g));
	Ghost5(b, 0, 7, 1, 10);
	CHECK(!DecodeGhost(b, 5, g)); // no effect
	Ghost5(b, 2, 7, 1, 10);
	CHECK(DecodeGhost(b, 5, g) && g.effect == FX_KERENZIKOV && g.ent == 7); // Kerenzikov's
	g.ent = 99;
	Ghost5(b, 3, 7, 1, 10);
	CHECK(!DecodeGhost(b, 5, g)); // an effect this client does not know
	Ghost5(b, 1, 0, 1, 10);
	CHECK(!DecodeGhost(b, 5, g)); // entindex 0, the world
	Ghost5(b, 1, 129, 1, 10);
	CHECK(!DecodeGhost(b, 5, g)); // past the last player
	CHECK(g.ent == 99);

	// a negative or huge time
	Ghost5(b, 1, 3, 1, -20);
	CHECK(DecodeGhost(b, 5, g) && g.seconds == 0.0f);
	Ghost5(b, 1, 3, 1, 30000);
	CHECK(DecodeGhost(b, 5, g) && g.seconds == LONGEST);
}

static void TestRun()
{
	Run r;
	r.Clear();
	CHECK(Envelope(r, 10.0f) == 0.0f && !Alive(r, 10.0f));

	Start(r, 10.0f, 5.0f, 30);
	CHECK(r.rate == 30 && Near(r.end, 15.0f));
	CHECK(Envelope(r, 10.0f) == 0.0f);					   // eases in from nothing
	CHECK(Envelope(r, 10.0f + EASE_IN * 0.5f) > 0.3f);	   // half way in
	CHECK(Envelope(r, 10.0f + EASE_IN * 0.5f) < 0.7f);
	CHECK(Near(Envelope(r, 12.0f), 1.0f));				   // full
	CHECK(Near(Envelope(r, 15.0f + EASE_OUT * 0.5f), 0.5f)); // half way out
	CHECK(Envelope(r, 15.0f + EASE_OUT) == 0.0f);		   // gone
	CHECK(Alive(r, 15.2f) && !Alive(r, 15.0f + EASE_OUT + 0.01f));
	CHECK(Envelope(r, 9.0f) == 0.0f); // a clock that went back (a new map)

	// it never jumps: small steps change it little, in and out
	float prev = 0.0f, worst = 0.0f;
	for (float t = 9.9f; t < 16.0f; t += 0.01f)
	{
		const float e = Envelope(r, t);
		worst = fmaxf(worst, fabsf(e - prev));
		prev = e;
	}
	CHECK(worst < 0.08f);

	// a second FX on while it runs: the same start, a new end and rate
	Start(r, 12.0f, 4.0f, 50);
	CHECK(Near(r.start, 10.0f) && Near(r.end, 16.0f) && r.rate == 50);
	// FX off: ends now and eases out
	Stop(r, 13.0f);
	CHECK(Near(r.end, 13.0f) && Near(Envelope(r, 13.0f), 1.0f) && Envelope(r, 13.0f + EASE_OUT) == 0.0f);
	// a stop after it ended changes nothing
	Stop(r, 20.0f);
	CHECK(Near(r.end, 13.0f));

	// stopped while it came in: it goes out from where it was, no jump up
	Start(r, 30.0f, 5.0f, 30);
	Stop(r, 30.1f);
	const float at = Envelope(r, 30.1f);
	CHECK(at > 0.0f && at < 1.0f);
	CHECK(Envelope(r, 30.15f) <= at + 1e-4f);
	CHECK(Envelope(r, 30.1f + EASE_OUT) == 0.0f);

	// after it ended, a new run eases in again
	Start(r, 40.0f, 2.0f, 30);
	CHECK(Near(r.start, 40.0f) && Envelope(r, 40.0f) == 0.0f);

	// the numbers held: a rate out of range, a time too long
	Start(r, 50.0f, 500.0f, 0);
	CHECK(r.rate == 1 && Near(r.end - 50.0f, LONGEST));
	Start(r, 200.0f, 1.0f, 250);
	CHECK(r.rate == 100);
}

static void TestSound()
{
	// the world's factor: 1 without a run, the rate at full strength, never under SLOWEST
	CHECK(WorldSlow(0.0f, 30) == 1.0f);
	CHECK(Near(WorldSlow(1.0f, 30), 0.3f));
	CHECK(Near(WorldSlow(0.5f, 30), 0.65f));
	CHECK(Near(WorldSlow(1.0f, 1), SLOWEST));
	CHECK(Near(WorldSlow(1.0f, 100), 1.0f));

	// whose sounds: never the user's; the world and monsters always; players only of another team
	const int me = 3;
	CHECK(!Slows(3, me, true, 1, 1));
	CHECK(Slows(0, me, false, 1, 0));  // the world (an impact)
	CHECK(Slows(40, me, false, 1, 0)); // a monster
	CHECK(!Slows(5, me, true, 1, 1));  // a teammate
	CHECK(!Slows(5, me, true, 0, 0));  // no teams (the adventure's co-op)
	CHECK(!Slows(5, me, true, 1, 0));
	CHECK(Slows(5, me, true, 1, 2)); // an enemy player
	CHECK(Slows(0, 0, false, 0, 0)); // no local player yet: the world is still the world

	// TS's own factor is kept, and the Sandevistan's comes on top of it
	CHECK(SoundSlow(1.0f, 0.3f, false) == 1.0f);
	CHECK(Near(SoundSlow(1.0f, 0.3f, true), 0.3f));
	CHECK(Near(SoundSlow(0.35f, 1.0f, true), 0.35f));
	CHECK(Near(SoundSlow(0.1f, 0.15f, true), 0.05f)); // a floor
	// the gunshot's pitch as ev_ts.cpp works it out: 400 normal, lower under the run
	const int normal = 100 + (int)(300.0f * SoundSlow(1.0f, WorldSlow(0.0f, 30), true));
	const int slowed = 100 + (int)(300.0f * SoundSlow(1.0f, WorldSlow(1.0f, 30), true));
	CHECK(normal == 400 && slowed >= 189 && slowed <= 190); // 300 x 0.3 in floats may land just under 90
}

static void TestScreen()
{
	CHECK(Level(-1.0f) == 0.0f && Level(0.5f) == 0.5f && Level(3.0f) == 1.0f);
	CHECK(TintAlpha(0.0f, 1.0f) == 0);
	CHECK(TintAlpha(1.0f, 0.0f) == 0); // cl_h9_implantfx 0: off
	CHECK(TintAlpha(1.0f, 1.0f) == (int)(TINT_ALPHA + 0.5f));
	CHECK(TintAlpha(1.0f, 0.5f) < TintAlpha(1.0f, 1.0f) && TintAlpha(1.0f, 0.5f) > 0);

	Layer l[TRAIL_LAYERS];
	CHECK(Trail(0.0f, 1.0f, 1.0f, l) == 0);
	CHECK(Trail(1.0f, 0.0f, 1.0f, l) == 0);
	CHECK(Trail(1.0f, 1.0f, 1.0f, l) == TRAIL_LAYERS);
	bool ok = true;
	for (int i = 0; i < TRAIL_LAYERS; i++)
	{
		ok = ok && l[i].zoom > 1.0f && l[i].zoom < 1.1f && l[i].alpha > 0.0f && l[i].alpha <= 0.5f && l[i].inset > 0.0f && l[i].inset < 1.0f;
		if (i > 0)
			ok = ok && l[i].alpha < l[i - 1].alpha;
	}
	CHECK(ok);
	Layer half[TRAIL_LAYERS];
	Trail(1.0f, 0.5f, 1.0f, half);
	CHECK(half[0].alpha < l[0].alpha && half[0].zoom < l[0].zoom);

	// the copy's coordinates: the middle stays, a corner samples toward the middle (pushed out); v is up
	float u, v;
	TrailUV(960, 540, 1920, 1080, 1.05f, u, v);
	CHECK(Near(u, 0.5f) && Near(v, 0.5f));
	TrailUV(0, 0, 1920, 1080, 1.05f, u, v);
	CHECK(u > 0.0f && u < 0.05f && v < 1.0f && v > 0.95f);
	TrailUV(1920, 1080, 1920, 1080, 1.0f, u, v);
	CHECK(Near(u, 1.0f) && Near(v, 0.0f));
}

static void TestGhosts()
{
	static Trailers s;
	s.Clear();
	CHECK(!Trailing(s, 4, 0.0f));
	Ghost g = {1, 4, true, 2.0f};
	Apply(s, g, 10.0f);
	CHECK(Trailing(s, 4, 11.0f) && !Trailing(s, 4, 12.5f) && !Trailing(s, 5, 11.0f));
	CHECK(!Trailing(s, 0, 11.0f) && !Trailing(s, MAX_ENTS, 11.0f));
	// lengthened while it runs, the last afterimage kept
	s.t[4].last = 10.5f;
	g.seconds = 3.0f;
	Apply(s, g, 11.0f);
	CHECK(Near(s.t[4].until, 14.0f) && Near(s.t[4].last, 10.5f));
	// off
	g.on = false;
	Apply(s, g, 12.0f);
	CHECK(!Trailing(s, 4, 12.0f));
	// on again later: a new trail, the first afterimage at once
	g.on = true;
	g.seconds = 1.0f;
	Apply(s, g, 20.0f);
	CHECK(Trailing(s, 4, 20.5f) && s.t[4].last < 0.0f);
	// on with no time is off
	g.seconds = 0.0f;
	Apply(s, g, 20.5f);
	CHECK(!Trailing(s, 4, 20.5f));

	// when one is due
	CHECK(GhostDue(5.0f, -1.0f, 0.0f));						   // the first at once
	CHECK(!GhostDue(5.05f, 5.0f, 100.0f));					   // never sooner than GHOST_EVERY
	CHECK(GhostDue(5.0f + GHOST_EVERY + 0.001f, 5.0f, GHOST_MOVE)); // moving
	CHECK(!GhostDue(5.0f + GHOST_EVERY + 0.001f, 5.0f, 1.0f)); // standing
	CHECK(GhostDue(5.0f + GHOST_STILL + 0.001f, 5.0f, 0.0f));	   // standing, but a while
	CHECK(GhostDue(4.0f, 5.0f, 0.0f));						   // the clock went back
	// a runner over two seconds: a few a second, as asked
	int n = 0;
	float last = -1.0f, x = 0.0f, at = 0.0f;
	for (float t = 0.0f; t < 2.0f; t += 1.0f / 60.0f)
	{
		x += 300.0f / 60.0f;
		if (GhostDue(t, last, fabsf(x - at)))
		{
			n++;
			last = t;
			at = x;
		}
	}
	CHECK(n >= 10 && n <= 18);

	// the fade
	CHECK(GhostFade(0.0f) == 1.0f && GhostFade(GHOST_LIFE) == 0.0f && GhostFade(GHOST_LIFE * 2.0f) == 0.0f);
	CHECK(GhostFade(GHOST_LIFE * 0.5f) < 0.5f && GhostFade(GHOST_LIFE * 0.5f) > 0.0f);
	CHECK(Near(GHOST_LIFE, 0.4f));
	int r, gg, b;
	GhostColor(1, 1.0f, r, gg, b);
	CHECK(r == TINT_R && gg == TINT_G && b == TINT_B && gg > r && gg > b); // green
	GhostColor(1, 0.0f, r, gg, b);
	CHECK(r == 0 && gg == 0 && b == 0);
	GhostColor(FX_KERENZIKOV, 1.0f, r, gg, b);
	CHECK(r == KTINT_R && gg == KTINT_G && b == KTINT_B && r > gg && gg > b); // amber
	GhostColor(FX_KERENZIKOV, 0.0f, r, gg, b);
	CHECK(r == 0 && gg == 0 && b == 0);
	GhostColor(99, 1.0f, r, gg, b);
	CHECK(r == TINT_R && gg == TINT_G && b == TINT_B); // an unknown effect reads as the green
	Run kr;
	kr.Clear();
	CHECK(kr.effect == FX_SANDEVISTAN);
	Start(kr, 5.0f, 1.5f, 40, FX_KERENZIKOV);
	CHECK(kr.effect == FX_KERENZIKOV && kr.rate == 40 && Near(kr.end, 6.5f));
	Start(kr, 20.0f, 1.0f, 40, 77);
	CHECK(kr.effect == FX_SANDEVISTAN); // an unknown id is never kept
}

static void TestFrame()
{
	// one frame: 0
	CHECK(FrozenFrame(100.0f, 0.0f, 1.0f, 30.0f, 1, true, 5.0f) == 0.0f);
	// not moving on (framerate 0): the frame as it was
	CHECK(Near(FrozenFrame(128.0f, 0.0f, 0.0f, 30.0f, 31, true, 5.0f), 128.0f));
	// 31 frames at 30 fps, from frame 0, a third of a second later: frame 10 of 30, 256 x 10 / 30
	CHECK(Near(FrozenFrame(0.0f, 1.0f, 1.0f, 30.0f, 31, true, 1.0f + 1.0f / 3.0f), 256.0f * 10.0f / 30.0f, 0.1f));
	// looping wraps; not looping stops at the end
	CHECK(Near(FrozenFrame(0.0f, 1.0f, 1.0f, 30.0f, 31, true, 1.0f + 40.0f / 30.0f), 256.0f * 10.0f / 30.0f, 0.1f));
	CHECK(FrozenFrame(0.0f, 1.0f, 1.0f, 30.0f, 31, false, 1.0f + 40.0f / 30.0f) > 255.0f);
	CHECK(FrozenFrame(0.0f, 1.0f, 1.0f, 30.0f, 31, false, 1.0f + 40.0f / 30.0f) < 256.0f);
	// before its animtime: the frame as it was
	CHECK(Near(FrozenFrame(64.0f, 9.0f, 1.0f, 30.0f, 31, true, 5.0f), 64.0f));
	// a framerate backwards still lands in 0..255
	const float f = FrozenFrame(10.0f, 0.0f, -1.0f, 30.0f, 31, true, 0.5f);
	CHECK(f >= 0.0f && f < 256.0f);
}

static void TestArgsParse()
{
	float s;
	int r;
	TestArgs(nullptr, nullptr, s, r);
	CHECK(Near(s, 5.0f) && r == 30);
	TestArgs("8", "25", s, r);
	CHECK(Near(s, 8.0f) && r == 25);
	TestArgs("-3", "0", s, r);
	CHECK(Near(s, 0.1f) && r == 5);
	TestArgs("abc", "500", s, r);
	CHECK(Near(s, 0.1f) && r == 100);
	TestArgs("1000", "", s, r);
	CHECK(Near(s, LONGEST) && r == 30);
}

int main()
{
	TestDecode();
	TestRun();
	TestSound();
	TestScreen();
	TestGhosts();
	TestFrame();
	TestArgsParse();
	printf("implantfx_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
