// What a standing bot saw a moment ago (bot_sight.h). cl /std:c++17 /EHsc /LD test_bot_sight.cpp /link /EXPORT:run, called from python (no exe), or
// as a program with /DPROGRAM.
#include "bot_sight.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
using namespace sight;
static int n, bad;
static void is(bool ok, const char* what) { n++; if (!ok) { bad++; std::printf("FAILED: %s\n", what); } }
extern "C" int run()
{
	{
		Place p; float a[3] = { 100, 200, 30 };
		const std::uint16_t first = p.is(a, 5);
		is(first != 0, "somebody's"); is(p.is(a, 5) == first, "stands");
		a[0] += 5; is(p.is(a, 5) == first, "a small step"); a[0] += 5; const std::uint16_t second = p.is(a, 5); is(second != first, "small steps add up");
		is(p.is(a, 6) != second, "another in its place");
		Place w; w.number = 65535; float far1[3] = { 900, 0, 0 }; is(w.is(far1, 0) == 1, "never nobody's number");
		Place none; float zero[3] = {}; is(none.is(zero, 0) == 1, "at the map's middle too");
	}
	{
		Seen s; is(!s.knows(0, 0, 0, 0) && !s.knows(1, 1, 5, 0), "nothing yet");
		for (unsigned who = 0; who < 300; who++) for (unsigned t : { 0u, 1000u, 65530u, 200000u })
		{
			s.keep(3, 4, t, true);
			is(s.knows(3, 4, t, who) && s.knows(3, 4, t + KEEP - 1, who), "kept three seconds, over the counter's end too");
			is(!s.knows(3, 4, t + KEEP + SPREAD, who), "five at most");
			is(!s.knows(2, 4, t, who) && !s.knows(3, 5, t, who), "he moved, or it did");
		}
		s.keep(3, 4, 10, false); is(s.knows(3, 4, 11, 0) && !s.yes, "what he did not see is kept as well");
	}
	{
		// against the plain question: does any point of the way lie in the box
		std::srand(7);
		int near_ = 0, far_ = 0;
		for (int i = 0; i < 20000; i++)
		{
			float a[3], b[3], lo[3], hi[3]; bool in = false;
			for (int k = 0; k < 3; k++) { a[k] = float(std::rand() % 2000 - 1000); b[k] = float(std::rand() % 2000 - 1000); lo[k] = float(std::rand() % 1800 - 1000); hi[k] = lo[k] + 20 + std::rand() % 200; }
			for (int t = 0; t <= 200 && !in; t++) { in = true; for (int k = 0; k < 3; k++) { const float p = a[k] + (b[k] - a[k]) * t / 200; in = in && p >= lo[k] && p <= hi[k]; } }
			const bool r = reaches(a, b, lo, hi);
			if (in) { near_++; is(r, "a way through the box reaches it"); } else if (!r) far_++;
		}
		is(near_ > 50 && far_ > 5000, "both kinds came up");
	}
	{
		is(byBoxes(1.0f, false, false, false) == SEEN && byBoxes(0.4f, true, false, false) == SEEN && byBoxes(0.4f, true, true, false) == SEEN, "nothing between, or the thing itself, a building too");
		is(byBoxes(0.4f, false, true, false) == HIDDEN, "a wall before it");
		is(byBoxes(0.4f, false, false, false) == ASK_BONES, "a man before it: his bones tell");
		for (int k = 0; k < 8; k++) is(byBoxes((k & 1) != 0 ? 1.0f : 0.2f, (k & 2) != 0, (k & 4) != 0, true) == ASK_BONES, "inside something: as before");
	}
	std::printf("%d checks, %d failed\n", n, bad);
	return bad ? -bad : n;
}
#ifdef PROGRAM
int main() { return run() < 0; }
#endif
