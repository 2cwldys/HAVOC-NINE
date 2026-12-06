// ---- MS shield bar: the rules alone (shieldbar_calc.h), with no engine -------------------------------------------------------------
//   cmake --build <dir> --target shieldbar_test --config Release, then run shieldbar_test
#include "shieldbar_calc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace msshield;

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

// A message as msscript's shield.cpp writes it: byte op, short points, short most, byte flags, short rate, short tenths of wait
struct Writer
{
	unsigned char b[64];
	int n = 0;
	void Byte(int v) { b[n++] = (unsigned char)v; }
	void Short(int v)
	{
		b[n++] = (unsigned char)(v & 0xff);
		b[n++] = (unsigned char)((v >> 8) & 0xff);
	}
};

static Writer Show(int points, int max, int flags, int rate, int waitTenths)
{
	Writer w;
	w.Byte(OP_SHOW);
	w.Short(points);
	w.Short(max);
	w.Byte(flags);
	w.Short(rate);
	w.Short(waitTenths);
	return w;
}

static void TestDecode()
{
	State s;
	s.Clear();
	Writer w = Show(100, 100, 0, 40, 0);
	CHECK(w.n == MSG_SHOW_SIZE);
	CHECK(Decode(w.b, w.n, 10.0f, s));
	CHECK(s.shown && s.points == 100 && s.max == 100 && s.rate == 40 && Near(s.wait, 0));
	CHECK(Near(ValueAt(s, 10.0f), 100) && Near(ValueAt(s, 50.0f), 100)); // full stays full
	CHECK(!Recharging(s, 11.0f) && !Broken(s, 11.0f));
	CHECK(s.hitAt == 0 && s.breakAt == 0);
	CHECK(Visible(s, 10.0f) && Visible(s, 21.0f) && !Visible(s, 23.0f)); // stale after 12 s without a message

	// a hit: 40 points left, back in 4 s: a hit flash, no break, nothing back before the wait is over
	w = Show(40, 100, 0, 40, 40);
	CHECK(Decode(w.b, w.n, 11.0f, s));
	CHECK(s.hitAt == 11.0f && s.breakAt == 0);
	CHECK(Near(ValueAt(s, 14.9f), 40) && !Recharging(s, 14.9f));
	// then back at 40 a second on the client's own clock, full 1.5 s later and no further
	CHECK(Recharging(s, 15.5f) && Near(ValueAt(s, 15.5f), 60));
	CHECK(Near(ValueAt(s, 16.5f), 100) && !Recharging(s, 16.6f) && Near(ValueAt(s, 30.0f), 100));

	// the break: emptied, flagged; the flash comes once, at the message
	w = Show(0, 100, FLAG_BROKEN, 40, 40);
	CHECK(Decode(w.b, w.n, 20.0f, s));
	CHECK(s.breakAt == 20.0f && s.hitAt == 20.0f);
	CHECK(Broken(s, 20.0f) && Broken(s, 23.9f) && !Recharging(s, 23.9f));
	w = Show(0, 100, FLAG_BROKEN, 40, 30); // the keep-alive of the same break: no second flash
	CHECK(Decode(w.b, w.n, 21.0f, s));
	CHECK(s.breakAt == 20.0f);
	// coming back: the server's message, no hit (the client's count was at 0 too)
	w = Show(0, 100, FLAG_RECHARGING, 40, 0);
	CHECK(Decode(w.b, w.n, 24.0f, s));
	CHECK(Recharging(s, 24.0f) && !Broken(s, 24.1f) && s.hitAt == 20.0f);
	CHECK(Near(ValueAt(s, 25.0f), 40));

	// the server a little behind the client's own recharge: not a hit
	w = Show(38, 100, FLAG_RECHARGING, 40, 0);
	CHECK(Decode(w.b, w.n, 25.0f, s));
	CHECK(s.hitAt == 20.0f);

	// HIDE clears
	Writer h;
	h.Byte(OP_HIDE);
	CHECK(Decode(h.b, h.n, 26.0f, s));
	CHECK(!s.shown && !Visible(s, 26.0f) && ValueAt(s, 26.0f) == 0);

	// a first message that says broken (a player who joins mid-break) flashes; numbers out of range are kept in range
	w = Show(500, 150, FLAG_BROKEN, -3, -5);
	CHECK(Decode(w.b, w.n, 30.0f, s));
	CHECK(s.points == 150 && s.max == 150 && s.rate == 0 && Near(s.wait, 0));
	w = Show(10, 0, 0, 10, 0);
	CHECK(Decode(w.b, w.n, 31.0f, s) && s.max == 1 && s.points == 1);
}

static void TestBad()
{
	State s;
	s.Clear();
	Writer w = Show(50, 100, 0, 40, 10);
	CHECK(Decode(w.b, w.n, 1.0f, s));
	State before = s;
	CHECK(!Decode(w.b, w.n - 1, 2.0f, s)); // cut short
	unsigned char bad[MSG_SHOW_SIZE] = {9};
	CHECK(!Decode(bad, sizeof(bad), 2.0f, s)); // an unknown op
	CHECK(!Decode(NULL, 0, 2.0f, s));
	CHECK(!Decode(w.b, MSG_MAX + 1, 2.0f, s));
	CHECK(!memcmp(&before, &s, sizeof(s)));
}

static void TestFlashes()
{
	State s;
	s.Clear();
	Writer w = Show(100, 100, 0, 40, 0);
	Decode(w.b, w.n, 1.0f, s);
	const int hr = 150, hg = 175, hb = 255; // TS's HUD colour by default
	Colour f = FrameColour(s, 1.0f, hr, hg, hb);
	CHECK(f.r == hr && f.g == hg && f.b == hb && f.a == 0x1e); // the plain frame
	Colour c = FillColour(s, 1.0f);
	CHECK(c.r == SHIELD.r && c.g == SHIELD.g && c.b == SHIELD.b && c.a == SHIELD.a);

	// a hit: the fill goes white and fades back within HIT_FLASH
	w = Show(60, 100, 0, 40, 40);
	Decode(w.b, w.n, 2.0f, s);
	CHECK(Near(HitFlash(s, 2.0f), 1, 0.01f));
	c = FillColour(s, 2.0f);
	CHECK(c.r == 255 && c.g == 255 && c.b == 255 && c.a >= 0xf0);
	CHECK(HitFlash(s, 2.0f + HIT_FLASH) == 0 && FillColour(s, 2.0f + HIT_FLASH).r == SHIELD.r);

	// the break: the frame flashes red, then stays red (fainter) while broken
	w = Show(0, 100, FLAG_BROKEN, 40, 40);
	Decode(w.b, w.n, 3.0f, s);
	f = FrameColour(s, 3.0f, hr, hg, hb);
	CHECK(f.r == BROKEN_RED.r && f.g == BROKEN_RED.g && f.b == BROKEN_RED.b && f.a == 0x1e + 0x30 + 0x90);
	CHECK(Near(BreakFlash(s, 3.0f + BREAK_FLASH / 2), 0.5f, 0.01f));
	f = FrameColour(s, 3.0f + BREAK_FLASH, hr, hg, hb);
	CHECK(f.r == BROKEN_RED.r && f.a == 0x1e + 0x30);
	CHECK(BreakFlash(s, 2.9f) == 0); // never before it

	// coming back: the frame back to the HUD colour, the fill throbs between its bounds
	f = FrameColour(s, 7.5f, hr, hg, hb);
	CHECK(f.r == hr && f.a == 0x1e);
	float lo = 1, hi = 0;
	for (float t = 7.0f; t < 7.0f + PULSE_PERIOD; t += 0.01f)
	{
		const float p = Pulse(s, t);
		lo = p < lo ? p : lo;
		hi = p > hi ? p : hi;
		c = FillColour(s, t);
		CHECK(c.a >= 0x80 && c.a <= 0xff);
	}
	CHECK(lo < 0.05f && hi > 0.95f);
	CHECK(Pulse(s, 20.0f) == 0); // full again: no pulse
}

static void TestLayout()
{
	const int sizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1920, 1080}, {2560, 1440}, {320, 240}};
	for (const auto& sz : sizes)
		for (int team = 0; team < 2; team++)
		{
			Box bar, health, teamBox;
			Layout(sz[0], sz[1], team != 0, bar);
			TSBoxes(sz[1], team != 0, health, teamBox);
			CHECK(bar.x == health.x && bar.w == health.w); // as wide as TS's health box, in line with it
			CHECK(bar.B() <= health.y && health.y - bar.B() <= GAP + (team ? TEAM_H : 0)); // just above it
			CHECK(!Overlap(bar, health) && !Overlap(bar, teamBox));
			CHECK(bar.y >= 0 && bar.R() <= sz[0]); // on the screen
			CHECK(FillWidth(bar, 100, 100) == bar.w - 2 && FillWidth(bar, 0, 100) == 0);
			CHECK(abs(FillWidth(bar, 50, 100) - (bar.w - 2) / 2) <= 1);
			CHECK(FillWidth(bar, 0.2f, 150) == 1); // any shield left shows
			CHECK(FillWidth(bar, 500, 150) == bar.w - 2);
		}
}

// The class's most health in a byte after the message (a server from the cues on); an older server's message still reads
static void TestHealthByte()
{
	State s;
	s.Clear();
	Writer w = Show(100, 150, 0, 75, 0);
	CHECK(Decode(w.b, w.n, 1.0f, s) && s.maxHealth == 0 && MaxHealth(s) == 100); // an older server: 100
	w.Byte(150);
	CHECK(w.n == MSG_SHOW_SIZE_HEALTH && MSG_SHOW_SIZE_HEALTH <= MSG_MAX);
	CHECK(Decode(w.b, w.n, 2.0f, s) && s.maxHealth == 150 && MaxHealth(s) == 150 && s.points == 100);
	Writer h;
	h.Byte(OP_HIDE);
	CHECK(Decode(h.b, h.n, 3.0f, s) && s.maxHealth == 0);
}

// The sounds' cues: a crackle at a hit at most every CRACKLE_GAP, a hum as it starts to come back, a click when full
static void TestCues()
{
	State s;
	Cues c;
	s.Clear();
	c.Clear();
	CHECK(StepCues(s, c, 1.0f) == 0); // nothing shown
	Writer w = Show(100, 100, 0, 40, 0);
	Decode(w.b, w.n, 1.0f, s);
	CHECK(StepCues(s, c, 1.0f) == 0); // the first message: full, nothing to say
	CHECK(StepCues(s, c, 1.1f) == 0);

	// a hit: one crackle, then nothing until the next hit
	w = Show(80, 100, 0, 40, 40);
	Decode(w.b, w.n, 2.0f, s);
	CHECK(StepCues(s, c, 2.0f) == CUE_CRACKLE);
	CHECK(StepCues(s, c, 2.01f) == 0);
	// another 0.1 s later: within the gap, dropped (never played late)
	w = Show(70, 100, 0, 40, 40);
	Decode(w.b, w.n, 2.1f, s);
	CHECK(StepCues(s, c, 2.1f) == 0);
	CHECK(StepCues(s, c, 2.4f) == 0);
	// automatic fire: a hit every 0.1 s for 2 s (the server's fastest), at most 4 crackles a second
	int crackles = 0, points = 100;
	s.Clear();
	c.Clear();
	w = Show(points, 100, 0, 40, 0);
	Decode(w.b, w.n, 10.0f, s);
	StepCues(s, c, 10.0f);
	for (int i = 1; i <= 20; i++)
	{
		const float now = 10.0f + i * 0.1f;
		points -= 4;
		w = Show(points, 100, 0, 40, 40);
		Decode(w.b, w.n, now, s);
		for (float t = now; t < now + 0.1f - 0.001f; t += 0.016f)
			crackles += (StepCues(s, c, t) & CUE_CRACKLE) ? 1 : 0;
	}
	CHECK(crackles >= 6 && crackles <= 8);

	// the recharge: the hum once as it starts on the client's clock (4 s after the last hit), the click once when full
	s.Clear();
	c.Clear();
	w = Show(100, 100, 0, 40, 0);
	Decode(w.b, w.n, 20.0f, s);
	StepCues(s, c, 20.0f);
	w = Show(60, 100, 0, 40, 40);
	Decode(w.b, w.n, 21.0f, s);
	CHECK(StepCues(s, c, 21.0f) == CUE_CRACKLE);
	int hums = 0, fulls = 0;
	float humAt = 0, fullAt = 0;
	for (float t = 21.01f; t < 30.0f; t += 0.016f)
	{
		const int q = StepCues(s, c, t);
		if (q & CUE_HUM)
			hums++, humAt = t;
		if (q & CUE_FULL)
			fulls++, fullAt = t;
		CHECK(!(q & CUE_CRACKLE));
	}
	CHECK(hums == 1 && humAt >= 25.0f && humAt < 25.05f);
	CHECK(fulls == 1 && fullAt >= 26.0f && fullAt < 26.05f); // 40 points at 40 a second
	// the server's own recharging message on the way: no second hum
	s.Clear();
	c.Clear();
	w = Show(100, 100, 0, 40, 0);
	Decode(w.b, w.n, 40.0f, s);
	StepCues(s, c, 40.0f);
	w = Show(0, 100, FLAG_BROKEN, 40, 40);
	Decode(w.b, w.n, 41.0f, s);
	StepCues(s, c, 41.0f);
	hums = 0;
	for (float t = 41.01f; t < 45.5f; t += 0.016f)
	{
		if (t >= 45.0f && t < 45.02f)
		{
			w = Show(0, 100, FLAG_RECHARGING, 40, 0);
			Decode(w.b, w.n, t, s);
		}
		hums += (StepCues(s, c, t) & CUE_HUM) ? 1 : 0;
	}
	CHECK(hums == 1);
	// dead and back (HIDE, then a full SHOW): nothing; a new map's clock: the gap starts afresh
	Writer h;
	h.Byte(OP_HIDE);
	Decode(h.b, h.n, 50.0f, s);
	CHECK(StepCues(s, c, 50.0f) == 0);
	w = Show(100, 100, 0, 40, 0);
	Decode(w.b, w.n, 51.0f, s);
	CHECK(StepCues(s, c, 51.0f) == 0 && StepCues(s, c, 52.0f) == 0);
	c.crackleAt = 60.0f;
	w = Show(50, 100, 0, 40, 40);
	Decode(w.b, w.n, 2.0f, s);
	CHECK(StepCues(s, c, 2.0f) == CUE_CRACKLE);
}

// The edges: the break's flash and the low-health warning, and where their bands lie
static void TestEdges()
{
	State s;
	s.Clear();
	Writer w = Show(100, 100, 0, 40, 0);
	Decode(w.b, w.n, 1.0f, s);
	CHECK(EdgeFlash(s, 1.0f) == 0);
	w = Show(0, 100, FLAG_BROKEN, 40, 40);
	Decode(w.b, w.n, 2.0f, s);
	CHECK(Near(EdgeFlash(s, 2.0f), 1, 0.001f));
	CHECK(EdgeFlash(s, 1.99f) == 0 && EdgeFlash(s, 2.0f + EDGE_FLASH + 0.001f) == 0);
	float last = 2;
	bool falls = true;
	for (float t = 2.0f; t < 2.0f + EDGE_FLASH; t += 0.01f)
	{
		const float f = EdgeFlash(s, t);
		falls = falls && f <= last && f >= 0;
		last = f;
	}
	CHECK(falls && EdgeFlash(s, 2.15f) < 0.3f); // quick: under a third by half its time
	CHECK(EDGE_FLASH >= 0.2f && EDGE_FLASH <= 0.4f);

	// low health: only while the shield is empty, under 30% of the most (the server's, else 100)
	CHECK(LowHealth(s, 25, 3.0f) > 0);
	CHECK(LowHealth(s, 35, 3.0f) == 0 && LowHealth(s, 0, 3.0f) == 0);
	w = Show(0, 100, FLAG_BROKEN, 40, 40);
	w.Byte(150); // the Heavy
	Decode(w.b, w.n, 3.0f, s);
	CHECK(LowHealth(s, 40, 3.0f) > 0 && LowHealth(s, 45, 3.0f) == 0 && LowHealth(s, 44, 3.0f) > 0);
	CHECK(ValueAt(s, 6.9f) <= 0 && LowHealth(s, 25, 6.9f) > 0);
	CHECK(ValueAt(s, 7.5f) > 0 && LowHealth(s, 25, 7.5f) == 0); // the shield back on the client's clock: no warning
	float lo = 2, hi = -1;
	for (float t = 3.0f; t < 3.0f + LOW_HEALTH_PERIOD; t += 0.01f)
	{
		const float v = LowHealth(s, 20, t);
		lo = v < lo ? v : lo;
		hi = v > hi ? v : hi;
	}
	CHECK(lo >= 0.29f && lo < 0.35f && hi > 0.95f && hi <= 1.0f); // slow pulse, never fully gone
	CHECK(LOW_HEALTH_PERIOD >= 1.0f);
	s.Clear();
	CHECK(LowHealth(s, 10, 3.0f) == 0); // no shield shown (not an adventure map)

	// the bands: inside the screen, never overlapping, the middle of the screen untouched, strongest at the edge
	const int sizes[][2] = {{640, 480}, {800, 600}, {1280, 720}, {1920, 1080}, {2560, 1440}, {320, 240}};
	for (const auto& sz : sizes)
	{
		const int sw = sz[0], sh = sz[1];
		Box all[EDGE_BANDS * 4];
		int n = 0;
		for (int i = 0; i < EDGE_BANDS; i++)
		{
			Box b[4];
			CHECK(EdgeBand(sw, sh, i, b));
			for (const Box& r : b)
			{
				CHECK(r.x >= 0 && r.y >= 0 && r.R() <= sw && r.B() <= sh && r.w > 0 && r.h > 0);
				all[n++] = r;
			}
		}
		bool apart = true;
		for (int i = 0; i < n; i++)
			for (int j = i + 1; j < n; j++)
				apart = apart && !Overlap(all[i], all[j]);
		CHECK(apart);
		const int depth = EDGE_BANDS * EdgeThickness(sw, sh);
		const int side = sw < sh ? sw : sh;
		CHECK(depth * 8 <= side); // the frame stays at the edges
		Box middle = {depth, depth, sw - 2 * depth, sh - 2 * depth};
		bool clear = true;
		for (int i = 0; i < n; i++)
			clear = clear && !Overlap(all[i], middle);
		CHECK(clear);
		Box none[4];
		CHECK(!EdgeBand(sw, sh, EDGE_BANDS, none) && !EdgeBand(sw, sh, -1, none));
	}
	CHECK(EdgeAlpha(EDGE_BREAK.a, 1, 0) == EDGE_BREAK.a && EdgeAlpha(EDGE_BREAK.a, 0, 0) == 0);
	for (int i = 1; i < EDGE_BANDS; i++)
		CHECK(EdgeAlpha(0x78, 1, i) < EdgeAlpha(0x78, 1, i - 1));
	CHECK(EdgeAlpha(0x78, 1, EDGE_BANDS) == 0);
	CHECK(EDGE_BREAK.b >= EDGE_BREAK.r && EDGE_BREAK.a < 0x80); // blue-white, never a white-out
}

int main()
{
	TestDecode();
	TestBad();
	TestFlashes();
	TestLayout();
	TestHealthByte();
	TestCues();
	TestEdges();
	printf("shieldbar_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
