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
		const int r = rounds(g, 1200.0f);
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
	// walls and hulls: near with a gun, as far as it sees with a loaded launcher
	is(fight::worthRounds(600.0f, false) && fight::worthRounds(1200.0f, false), "a wall near by");
	is(!fight::worthRounds(1201.0f, false) && !fight::worthRounds(3500.0f, false), "none far off with a gun");
	is(fight::worthRounds(3500.0f, true), "a rocket goes farther");
	is(fight::beyondReach(54, 4230.0f) && fight::beyondReach(54, 3323.0f), "a rifleman lets go of a man 4230 off");
	is(!fight::beyondReach(54, 2600.0f) && !fight::beyondReach(54, 2900.0f), "not at the edge of the reach");
	is(!fight::beyondReach(18, 4230.0f), "a sniper keeps him");
	// the aim: on him before a shot, and as fast at 12 frames a second as at 100
	is(fight::settleWithin(16.0f, 1000.0f) > 0.9f && fight::settleWithin(16.0f, 1000.0f) < 1.2f, "a man at 1000 units: a degree");
	is(fight::settleWithin(fight::HEAD_HALF, 1000.0f) < 0.6f, "a head over a wall: half a degree");
	is(fight::steadies(0.0f) > 1.1f && fight::steadies(1.0f) < 0.8f && fight::steadies(60.0f) > 0.4f, "its hand gets steadier, never quite still");
	{
		fight::Halt h;
		is(!h.step(false, false, 10.0f) && h.step(true, false, 10.1f) && h.step(true, false, 12.0f), "it stands to fire");
		is(!h.step(true, false, 12.6f) && !h.step(true, false, 13.5f) && h.step(true, false, 14.0f), "goes on a little, stands again");
		is(h.step(true, true, 14.5f) && h.step(true, false, 15.0f) && !h.step(true, false, 15.2f), "hit: it goes on sooner");
		is(!h.step(false, false, 20.0f) && h.step(true, false, 20.1f) && !h.step(false, false, 20.2f), "nobody there any more: it goes on at once");
		is(h.step(true, false, 1.0f), "a new map's clock");
	}
	is(fight::settleWithin(16.0f, 40.0f) == fight::SETTLE_WIDEST && fight::settleWithin(16.0f, 8000.0f) == fight::SETTLE_LEAST, "within bounds");
	for (const float d : { 2.0f, 7.5f, 12.0f })
	{
		float slow = 100.0f, fast = 100.0f;
		for (int i = 0; i < 5; i++)
			slow -= slow / fight::turnDivisor(d, 0.08f);
		for (int i = 0; i < 40; i++)
			fast -= fast / fight::turnDivisor(d, 0.01f);
		is(std::fabs(slow - fast) < 0.1f, "the same after 0.4 s, whatever the frame");
		is(std::fabs(fight::turnDivisor(d, 0.01f) - d) < 0.01f, "unchanged at 100 frames a second");
	}
	is(fight::turnDivisor(1.0f, 0.05f) == 1.0f && fight::turnDivisor(12.0f, 5.0f) >= 1.0f, "never past him");
	// how far a gun fights: shotgun, submachine gun, rifle, sniper's rifle
	is(fight::reachOf(63) < fight::reachOf(56) && fight::reachOf(57) < fight::reachOf(54) && fight::reachOf(55) < fight::reachOf(60), "each farther than the last");
	is(fight::reachOf(62) == fight::reachOf(22) && fight::reachOf(58) == fight::reachOf(32) && fight::reachOf(61) == fight::reachOf(18), "Strategy's own as TS's of their kind");
	for (int t = 0; t < 64; t++)
		is(fight::reachOf(t) > 768.0f, "bursts begin within every gun's reach");
	for (const fight::Gun& g : fight::GUNS)
	{
		// an army gun's burst gets shorter with the distance and never opens far beyond a man's width; the others' stays as long as their kick lets it
		is(fight::rounds(g, 800.0f) >= fight::rounds(g, 1500.0f) && fight::rounds(g, 1500.0f) >= fight::rounds(g, 2500.0f), "farther, shorter");
		is(fight::rounds(g, 2500.0f) >= fight::BURST_LEAST, "two at the least");
		if (g.grow <= 0.0f)
			is(fight::rounds(g, 2500.0f) == fight::rounds(g), "as before");
		else
			is(fight::opened(g, fight::rounds(g, 2000.0f)) > 0.0f && fight::opened(g, 40) <= fight::SPREAD_MOST, "it opens, and not for ever");
	}
	is(std::fabs(3.5f + fight::opened(*fight::gunOf(54), 4) * 1000.0f) < 45.0f && fight::rounds(*fight::gunOf(54), 1000.0f) <= 5, "the Halcyon at 1000");
	{
		// room between the men of a squad
		fight::Apart a;
		const float near_[][2] = { { 0.0f, 0.0f }, { 100.0f, 0.0f } };
		is(!a.step(near_, 0, 0.0f, 0.0f, 1), "alone");
		is(!a.step(near_, 1, 130.0f, 0.0f, 1), "room enough");
		is(a.step(near_, 1, 0.0f, 100.0f, 1) && std::fabs(a.yaw - 90.0f) < 0.1f, "straight away from him");
		is(a.step(near_, 1, 0.0f, 150.0f, 1) && !a.step(near_, 1, 0.0f, 161.0f, 1) && !a.step(near_, 1, 0.0f, 150.0f, 1), "until there is a little more");
		is(a.step(near_, 2, 60.0f, 0.0f, 1) && std::fabs(std::fabs(a.yaw) - 180.0f) < 0.1f, "from the nearest of two");
		fight::Apart b, c;
		is(b.step(near_, 1, 0.0f, 0.0f, 2) && c.step(near_, 1, 0.0f, 0.0f, 3) && b.yaw != c.yaw, "two on one spot part");
	}
	std::printf("%d checks, %d failed\n", n, bad);
	return bad;
}
#ifdef PROGRAM
int main() { return run() != 0; }
#endif
