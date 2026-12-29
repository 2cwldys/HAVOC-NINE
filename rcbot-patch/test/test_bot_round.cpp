// The way round a building (bot_round.h). cl /std:c++17 /EHsc /LD test_bot_round.cpp /link /EXPORT:main, called from python (no exe), or as a program.
#include "bot_round.h"
#include <cstdio>
using namespace around;
static int n, bad;
static void is(const bool ok, const char* what) { n++; if (!ok) { bad++; std::printf("FAILED: %s\n", what); } }

// A man who walks 8 units a step and is held at the wall as the game holds him (each axis for itself): steps until he is there, -1 never.
static int walk(const Box& b, P at, const P to, const unsigned shut, const bool plain, float* tour = nullptr)
{
	const Box wall = b.Out(BODY);
	float far = 0;
	for (int i = 0; i < 1000; i++)
	{
		if (len(at, to) < 10)
		{
			if (tour) *tour = far;
			return i;
		}
		P go = to; int c = -1;
		if (!plain) next(b, at, to, shut, go, c);
		const float l = len(at, go), s = l > 8 ? 8 / l : 1;
		P x = { at.x + (go.x - at.x) * s, at.y }; if (wall.Has(x)) x.x = at.x;
		P y = { x.x, at.y + (go.y - at.y) * s }; if (wall.Has(y)) y.y = at.y;
		far += len(at, y);
		at = y;
	}
	return -1;
}

int main(int, char**)
{
	const Box b = { -128, -96, 128, 96 };
	P o; int c;
	is(!next(b, { -300, 0 }, { -200, 0 }, 0, o, c), "nothing in the way");
	is(!next(b, { -300, 0 }, { 0, 0 }, 0, o, c), "to the thing itself");
	is(!next(b, { -300, 0 }, { -140, 0 }, 0, o, c), "to its wall");
	is(next(b, { -300, 10 }, { 300, 10 }, 0, o, c) && c == 3 && o.y > 96 + BODY, "round the nearer side");
	is(next(b, { -300, 10 }, { 300, 10 }, 1u << 3, o, c) && c == 0, "that corner shut: the other side");
	is(next(b, { -300, 10 }, { 300, 10 }, 15, o, c) && c == 3, "all shut: as if none");
	is(walk(b, { -144.5f, 0 }, { 300, 0 }, 0, true) < 0, "without it he stands at the wall");
	int never = 0, longer = 0;
	for (int a = 0; a < 360; a += 5)
		for (int e = 0; e < 360; e += 5)
			for (int near = 0; near < 2; near++)
			{
				// from the wall itself, or from further off, to any place round it
				const float ra = a * 0.0174533f, re = e * 0.0174533f;
				P at = { std::cos(ra) * 400, std::sin(ra) * 400 };
				if (near)
				{
					const float k = std::fmin((128 + 16.5f) / std::fmax(std::fabs(std::cos(ra)), 0.001f), (96 + 16.5f) / std::fmax(std::fabs(std::sin(ra)), 0.001f));
					at = { std::cos(ra) * k, std::sin(ra) * k };
				}
				const P to = { std::cos(re) * 380, std::sin(re) * 380 };
				float t = 0;
				if (walk(b, at, to, 0, false, &t) < 0) never++;
				else if (t > len(at, to) * 1.9f + 260) longer++;
			}
	is(never == 0, "from everywhere to everywhere he gets there");
	is(longer == 0, "and no silly detour");
	is(walk(b, { -144.5f, 0 }, { 300, 0 }, 1u << 3, false) > 0 && walk(b, { -144.5f, 0 }, { 300, 0 }, 1u, false) > 0, "one corner shut");
	is(gap(b, { -148, 0 }) == 20 && gap(b, { 0, 0 }) == 0, "gap");
	std::printf("%d checks, %d failed\n", n, bad);
	return bad;
}
