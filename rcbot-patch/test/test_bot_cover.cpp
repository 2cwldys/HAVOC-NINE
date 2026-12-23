// Suppressing fire and low cover (bot_cover.h). cl /std:c++17 /EHsc /LD test_bot_cover.cpp /link /EXPORT:run, called from python (no exe), or as a
// program with /DPROGRAM.
#include "bot_cover.h"
#include <cstdio>
using namespace cover;
static int n, bad;
static void is(bool ok, const char* what) { n++; if (!ok) { bad++; std::printf("FAILED: %s\n", what); } }
static Fire good() { Fire f; f.dist = 900; f.lostFor = 0.6f; f.clip = 20; f.reserve = 60; f.mates = 2; f.clear = true; return f; }
extern "C" int run()
{
	is(start(good()), "a man lost a moment ago, mates about, a clear line");
	{ Fire f = good(); f.mates = 0; is(!start(f) && mayStart(f), "nobody to help: no waste"); }
	{ Fire f = good(); f.clear = false; is(!start(f) && !goOn(f), "his own people in the line, or a wall"); }
	{ Fire f = good(); f.lostFor = 0.1f; is(!start(f), "not at once"); f.lostFor = 4.5f; is(!start(f), "nor long after"); }
	{ Fire f = good(); f.dist = 250; is(!start(f), "too near"); f.dist = 2100; is(!start(f), "too far"); }
	{ Fire f = good(); f.clip = 7; is(!start(f), "clip"); f.clip = 20; f.reserve = 10; is(!start(f), "rounds kept"); f.reserve = 60; f.reloading = true; is(!start(f) && !goOn(f), "loading"); }
	{ Fire f = good(); f.others = 2; is(!start(f), "two are at it"); f.others = 1; is(start(f), "one is"); f.sinceMine = 3; is(!start(f), "a pause between"); }
	int on = 0;
	for (int i = 0; i < 260; i++) on += burst(i * 0.01f);
	is(on > 140 && on < 190 && burst(0) && !burst(0.6f) && burst(0.95f) && !burst(-1), "bursts");

	Sees low; low.low = low.enemy = true; low.dist = 800;
	{
		Hold h; float t = 50; int up = 0, down = 0; float left = 0;
		for (; t < 70; t += LOOK_EVERY) { const Stance s = h.step(low, t); if (s == UP) up++; if (s == DOWN) down++; if (s == NONE && !left) left = t; }
		is(up > down && down > 4, "more up than down"); is(left > 56.5f && left < 57.5f, "seven seconds, then its order");
	}
	{
		Hold h; h.step(low, 50); is(h.stance == UP, "up first"); Sees s = low; s.hit = true; is(h.step(s, 50.2f) == DOWN, "hit: down");
		Sees blind; blind.dist = 800; is(h.step(blind, 50.4f) == DOWN && h.step(blind, 51.4f) == UP, "and up again");
		is(h.step(blind, 52.0f) == UP && h.step(blind, 53.0f) == NONE, "nobody there: it is over"); is(h.step(low, 54) == NONE && h.step(low, 63) == UP, "not again at once");
	}
	{ Hold h; Sees s = low; s.loading = true; is(h.step(s, 50) == DOWN && h.step(s, 51.8f) == DOWN, "loading: down for longer"); }
	{ Hold h; Sees s = low; s.dist = 200; is(h.step(s, 50) == NONE, "too near"); s = low; s.low = false; is(h.step(s, 50) == NONE, "no cover"); s = low; s.runs = true; is(h.step(s, 50) == NONE, "runs"); h.step(low, 50); is(h.step(s, 50.2f) == NONE, "and leaves it for that"); }
	{ Hold h; h.step(low, 900); h.end(905); is(h.step(low, 3) == UP, "a new map's clock"); }

	is(std::fabs(turn(350, 10, 5) - 355) < 0.01f && std::fabs(turn(10, 350, 90) + 10) < 0.01f && std::fabs(turn(0, 180, 30)) > 29, "turning the short way");
	for (int a = -180; a < 180; a += 15) for (int b = -180; b < 180; b += 15)
	{
		const float k = 3.14159265f / 180; float f = 200, s = -90;
		auto wx = [&](float yaw) { return f * std::cos(yaw * k) + s * std::sin(yaw * k); }; auto wy = [&](float yaw) { return f * std::sin(yaw * k) - s * std::cos(yaw * k); };
		const float x = wx((float)a), y = wy((float)a); keepWay((float)a, (float)b, f, s);
		is(std::fabs(wx((float)b) - x) < 0.1f && std::fabs(wy((float)b) - y) < 0.1f, "the way is kept");
	}
	std::printf("%d checks, %d failed\n", n, bad); std::fflush(stdout);
	return bad;
}
#ifdef PROGRAM
int main() { return run(); }
#endif
