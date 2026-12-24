// The two rules of CHANGE 56 (bot_fight.h): bursts, live frags. cl /std:c++17 /EHsc /LD /I ..\src test_bot_fight.cpp /link
// /EXPORT:run, called from python (no exe), or as a program with /DPROGRAM.
#include "bot_fight.h"
#include "bot_frag.h"
#include <cstdio>

using namespace fight;
static int n, bad;
static void is(bool ok, const char* what) { n++; if (!ok) { bad++; std::printf("FAILED: %s\n", what); } }

extern "C" int run()
{
	n = bad = 0;
	// bursts: near, or with a gun that is no automatic, the trigger is held as ever
	{
		Burst b;
		is(b.hold(13, 30, 700.0f, 1.0f) && b.hold(13, 2, 700.0f, 1.1f), "near: held");
		for (int t : { 0, 1, 9, 11, 17, 18, 24, 25, 27, 34, 38, 41, 43, 44, 45, 49, 53 }) { Burst q; for (int c = 30; c > 0; c--) is(q.hold(t, c, 2000.0f, 1.0f + (30 - c) * 0.1f), "no burst gun: held"); }
		for (int t : { 3, 5, 6, 7, 13, 15, 16, 19, 23, 32, 37, 39, 40, 42 }) is(gunOf(t) != nullptr, "an automatic");
	}
	for (const Gun& g : GUNS)
	{
		const int r = rounds(g);
		const float p = pause(g, r);
		is(r >= BURST_LEAST && r <= BURST_MOST && p >= PAUSE_LEAST && p < 1.0f, "a burst and a pause of a sensible length");
		// fired as the game fires: the clip runs down while held; 4 s of it
		Burst b;
		int clip = 30, inBurst = 0, most = 0, fired = 0;
		float next = 0.0f, letGo = -1.0f, shortest = 9.0f;
		for (float t = 10.0f; t < 14.0f && clip > 0; t += 0.02f)
		{
			if (b.hold(g.type, clip, 1200.0f, t))
			{
				if (letGo > 0.0f) { shortest = std::min(shortest, t - letGo); letGo = -1.0f; inBurst = 0; }
				if (t >= next) { clip--; fired++; inBurst++; next = t + g.rate; most = std::max(most, inBurst); }
			}
			else if (letGo < 0.0f)
				letGo = t;
		}
		is(most <= r + 1, "no longer than the burst");
		is(fired > r, "it goes on after the pause");
		is(shortest > p - 0.05f, "the pause is kept");
	}
	{
		Burst b;
		float t = 1.0f;
		b.hold(13, 30, 1500.0f, t);
		is(!b.hold(13, 28, 1500.0f, t + 0.2f), "two rounds of the AK, then let go");
		is(b.hold(13, 30, 1500.0f, t + 0.25f), "reloaded: a new burst");
		is(b.hold(5, 12, 1500.0f, t + 0.3f), "another gun: a new burst");
		b.hold(5, 10, 1500.0f, t + 0.35f);
		is(b.hold(5, 10, 1500.0f, 0.1f), "a new map's clock");
	}

	// frags
	is(flee(300.0f, 2.0f, true) && !flee(300.0f, 2.0f, false) && !flee(DANGER + 1.0f, 2.0f, true) && !flee(100.0f, 0.1f, true), "near, open and in time");
	is(worth(260.0f, 400.0f, false, true) < 0.0f && worth(20.0f, 400.0f, true, true) < 0.0f, "not over an edge, not into a wall");
	is(worth(100.0f, 200.0f, true, true) > worth(260.0f, 700.0f, true, false), "behind something before far");
	is(worth(260.0f, 700.0f, true, false) > worth(260.0f, 500.0f, true, false), "else the farther");
	{
		// one lying on the floor at z 0 stays; one in the air with a second left goes off on the way
		const auto floor = [](const frag::Vec& a, const frag::Vec& b) { frag::Hit h; h.end = b; if (b.z < 0.0f) { h.free = a.z <= 0.0f ? 0.0f : a.z / (a.z - b.z); h.end = a + (b - a) * h.free; h.normal = { 0, 0, 1 }; } return h; };
		float rest;
		const frag::Vec full = frag::flight({ 0, 0, 60 }, { 500, 0, 300 }, 800.0f, 0.02f, rest, floor);
		const frag::Vec half = frag::flight({ 0, 0, 60 }, { 500, 0, 300 }, 800.0f, 0.02f, rest, floor, 0.4f);
		is(half.x > 190.0f && half.x < 210.0f && half.z > 60.0f, "0.4 s left: on its way");
		is(full.x > 500.0f && full.z < 5.0f, "the whole fuse: on the floor");
	}
	std::printf("%d checks, %d failed\n", n, bad);
	return bad;
}
#ifdef PROGRAM
int main() { return run() != 0; }
#endif
