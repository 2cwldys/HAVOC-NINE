// The way round buildings of CHANGE 63 (bot_detour.h). cl /std:c++17 /EHsc /DPROGRAM /I ..\src test_bot_detour.cpp
#include "bot_detour.h"
#include <cstdio>

using namespace detour;
static int n, bad;
static void is(bool ok, const char* what) { n++; if (!ok) { bad++; std::printf("FAILED: %s\n", what); } }

static Box box(float x0, float y0, float x1, float y1, float z0 = 0.0f, float z1 = 200.0f)
{
	Box b;
	b.lo[0] = x0; b.lo[1] = y0; b.lo[2] = z0;
	b.hi[0] = x1; b.hi[1] = y1; b.hi[2] = z1;
	return b;
}

// walks 10 units at a time as the bot does; the length of the walk, or -1 when it touches a box or does not get there
static float walk(const Box* b, int m, Spot at, const Spot& to, float near = 6.0f)
{
	float gone = 0.0f;
	for (int i = 0; i < 2000; i++)
	{
		if (apart(at, to) <= near)
			return gone;
		Spot next;
		int c;
		way(b, m, at, to, nullptr, 0, next, c);
		const float d = apart(at, next);
		if (d < 0.01f)
			return apart(at, to) <= near ? gone : -1.0f;
		const float s = d < 10.0f ? d : 10.0f;
		at.x += (next.x - at.x) / d * s;
		at.y += (next.y - at.y) / d * s;
		gone += s;
		for (int j = 0; j < m; j++)
			if (within(b[j], at, 15.0f))
				return -1.0f;
	}
	return -1.0f;
}

extern "C" int run()
{
	n = bad = 0;
	Spot out;
	int c;
	const Box one[1] = { box(-100, -100, 100, 100) };
	is(way(one, 1, { -500, 300 }, { 500, 300 }, nullptr, 0, out, c) && c == -1 && out.x == 500.0f, "nothing between: straight on");
	is(way(one, 1, { -500, 0 }, { 500, 20 }, nullptr, 0, out, c) && c >= 0, "a building between: a corner first");
	is(std::fabs(out.y - 130.0f) < 0.1f && out.x < 0.0f, "the near corner of the shorter side");
	const int shut[2] = { 3, 2 };
	is(way(one, 1, { -500, 0 }, { 500, 20 }, shut, 2, out, c) && out.y < 0.0f, "that side shut: the other");
	float g = walk(one, 1, { -500, 0 }, { 500, 20 });
	is(g > 1000.0f && g < 1100.0f, "he comes there by a short way");
	is(walk(one, 1, { -116, 0 }, { 500, 0 }) > 0.0f, "one who stands against its wall gets off it and round");
	is(walk(one, 1, { -500, 0 }, { 0, 0 }, 125.0f) > 0.0f, "the building itself is the goal: up to its wall");
	// two with a gap no man fits through, and with one he does
	const Box two[2] = { box(-100, -300, 100, -10), box(-100, 10, 100, 300) };
	is(walk(two, 2, { -500, 0 }, { 500, 0 }) > 1100.0f, "a gap of 20: round both");
	const Box gap[2] = { box(-100, -300, 100, -40), box(-100, 40, 100, 300) };
	g = walk(gap, 2, { -500, 0 }, { 500, 0 });
	is(g > 0.0f && g < 1010.0f, "a gap of 80: through it");
	// a yard open on the far side
	const Box yard[3] = { box(-300, -300, -260, 300), box(-300, 260, 300, 300), box(-300, -300, 300, -260) };
	is(walk(yard, 3, { -600, 0 }, { 0, 0 }) > 900.0f, "into a yard by its open side");
	is(walk(yard, 3, { 0, 0 }, { -600, 0 }) > 900.0f, "and out of it");
	const Box shutin[4] = { yard[0], yard[1], yard[2], box(260, -300, 300, 300) };
	is(!way(shutin, 4, { 0, 0 }, { -600, 0 }, nullptr, 0, out, c) && out.x == -600.0f, "walled in: no way, straight on");
	is(stands(box(0, 0, 1, 1, 0, 48), 0.0f) && !stands(box(0, 0, 1, 1, 0, 16), 0.0f) && !stands(box(0, 0, 1, 1, 90, 200), 0.0f), "a step up and a roof are no hindrance");
	// many at random: he never walks into one, and comes there
	unsigned r = 7;
	const auto rnd = [&r](int most) { r = r * 1103515245u + 12345u; return static_cast<int>((r >> 16) % static_cast<unsigned>(most)); };
	for (int k = 0; k < 300; k++)
	{
		Box b[12];
		int m = 0;
		for (int i = 0; i < 12; i++)
		{
			const float x = static_cast<float>(rnd(1200) - 600), y = static_cast<float>(rnd(1200) - 600);
			Box q = box(x, y, x + 60 + rnd(200), y + 60 + rnd(200));
			b[m++] = q;
		}
		is(walk(b, m, { -900, 0 }, { 950, 30 }) > 0.0f, "through a random base");
	}
	is(pathHelps(2700, 8500) && pathHelps(300, 300), "far off, the path to the nearest waypoint helps");
	is(!pathHelps(2700, 2700) && !pathHelps(2700, 1200), "past it, it would lead him back");
	{
		// a corner he could not get past: the other way round, for eight seconds (CHANGE 64)
		State s;
		const Box b[1] = { box(-100, -300, 100, 200) };
		const Spot from = { -400, 0 }, to = { 400, 0 };
		Spot a, c;
		int k = -1;

		way(b, 1, from, to, nullptr, 0, a, k);
		is(k >= 0 && apart(a, corner(b[0], k)) < 0.01f && a.y > 0.0f && !isShut(s, a, 100.0f), "the short way first");
		s.until = 100.2f;
		detour::shut(s, a, 100.0f);
		is(s.until == 0.0f && isShut(s, a, 100.1f) && isShut(s, a, 107.9f) && !isShut(s, a, 108.1f) && !isShut(s, a, 5.0f), "shut for eight seconds, not on a new map");
		const int no = k;
		way(b, 1, from, to, &no, 1, c, k);
		is(k >= 0 && c.y < 0.0f && !isShut(s, c, 100.1f), "then the other way");
		for (int i = 1; i <= SHUT_MOST; i++)
			detour::shut(s, { 1000.0f * i, 0.0f }, 100.0f + i);
		is(!isShut(s, a, 105.0f) && isShut(s, { 1000.0f, 0.0f }, 105.0f), "the oldest makes room");
	}
	std::printf("detour: %d checks, %d failed\n", n, bad);
	return bad;
}

#ifdef PROGRAM
int main() { return run(); }
#endif
