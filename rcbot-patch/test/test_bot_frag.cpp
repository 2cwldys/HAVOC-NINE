// Golden cases for bot_frag.h (CHANGE 39). No game and no HL SDK needed.
//   cl /nologo /std:c++17 /EHsc /W4 /I<rcbot dlls folder> test_bot_frag.cpp
#include "bot_frag.h"

#include <cmath>
#include <cstdio>

static int g_fail = 0;
static int g_checks = 0;

#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fail++; std::printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

// A world of one floor, a wall across x (its face towards the thrower) from the floor up to wallTop, and nothing else.
struct World
{
	float floor = 0.0f, wallX = 1.0e9f, wallTop = 0.0f;

	frag::Hit operator()(const frag::Vec& a, const frag::Vec& b) const
	{
		frag::Hit h;

		h.end = b;

		if (b.z < floor && a.z >= floor)
		{
			h.free = (a.z - floor) / (a.z - b.z);
			h.normal = { 0.0f, 0.0f, 1.0f };
		}

		if (a.x <= wallX && b.x > wallX)
		{
			const float f = (wallX - a.x) / (b.x - a.x);

			if (f < h.free && a.z + (b.z - a.z) * f < wallTop)
			{
				h.free = f;
				h.normal = { -1.0f, 0.0f, 0.0f };
			}
		}

		h.end = a + (b - a) * h.free;
		return h;
	}
};

// The same throw as the engine and TS step it, frame by frame, written out again from sv_phys.c (SV_Physics_Toss, SV_ClipVelocity) and
// ts_grenades.cpp (BounceTouch), apart from bot_frag.h: where it is after three seconds.
static frag::Vec engine(frag::Vec at, frag::Vec v, const World& w, const float ft)
{
	bool ground = false;
	const float g = 800.0f;
	const auto push = [&](const frag::Vec& move)
	{
		frag::Hit h = w(at, at + move);

		if (h.free < 1.0f)
			at = h.end + h.normal * 0.03125f;
		else
			at = h.end;

		if (h.free < 1.0f && ground)
		{
			v = v * 0.8f;

			if (v.length() < 32.0f)
				v = {};
		}

		return h;
	};

	for (float t = 0.0f; t < 3.0f; t += ft)
	{
		if (v.z > 0.0f)
			ground = false;

		if (ground && v.length() == 0.0f)
			break;

		v.z -= 0.75f * g * ft;

		const frag::Hit h = push(v * ft);

		if (h.free >= 1.0f)
			continue;

		v = v - h.normal * (v.dot(h.normal) * 1.2f);

		if (h.normal.z > 0.7f)
		{
			if (v.z < g * ft)
			{
				ground = true;
				v.z = 0.0f;
			}

			if (v.dot(v) < 900.0f)
				v = {};
			else
				push(v * ((1.0f - h.free) * ft * 0.9f));
		}
	}

	return at;
}

int main()
{
	CHECK(std::fabs(frag::elevation(0.0f) - 10.0f) < 0.001f);
	CHECK(std::fabs(frag::elevation(-45.0f) - 60.0f) < 0.001f);
	CHECK(std::fabs(frag::elevation(45.0f) + 30.0f) < 0.001f);
	CHECK(frag::force(-45.0f) == 750.0f);
	CHECK(std::fabs(frag::force(0.0f) - 700.0f) < 0.001f);

	// the bot's flight against the engine's, frame by frame: level, down from a height, off a wall, thrown on the run
	int nFlights = 0;
	float worst = 0.0f;

	for (const float ft : { 0.01f, 1.0f / 60.0f, 1.0f / 30.0f })
	{
		for (float pitch = 40.0f; pitch >= -60.0f; pitch -= 5.0f)
		{
			for (const float floor : { -60.0f, -250.0f })
			{
				for (const float wall : { 1.0e9f, 500.0f })
				{
					for (const float run : { 0.0f, 300.0f, -200.0f })
					{
						const World w{ floor, wall, floor + 400.0f };
						const frag::Vec speed = frag::leaves(pitch, 0.0f, { run, run * 0.5f, 0.0f });
						float rest = 0.0f;
						const frag::Vec mine = frag::flight({}, speed, 800.0f, ft, rest, w), theirs = engine({}, speed, w, ft);
						const float off = (mine - theirs).length();

						worst = std::fmax(worst, off);
						nFlights++;
						CHECK(off < 65.0f);   // of the 300 that hurt in full
						CHECK(rest > 0.0f && rest <= 3.0f);
					}
				}
			}
		}
	}

	std::printf("%d flights, at most %.0f units from the engine's\n", nFlights, worst);

	// the throw it picks: near the place whichever way the thrower runs, and it goes off there in the engine's own steps too
	const auto anywhere = [](const frag::Vec&) { return true; };
	int nThrows = 0, nAsked = 0;

	for (float d = 350.0f; d <= 900.0f; d += 50.0f)
	{
		for (const float up : { -300.0f, -60.0f })
		{
			for (const float run : { 0.0f, 250.0f, -250.0f })
			{
				for (const float across : { 0.0f, 250.0f })
				{
					const World w{ up, 1.0e9f, 0.0f };
					const frag::Vec vRun{ run, across, 0.0f }, place{ d, 0.0f, up };
					frag::Throw t;

					nAsked++;

					if (!frag::best({}, place, vRun, 800.0f, 1.0f / 60.0f, t, w, anywhere))
						continue;

					nThrows++;
					CHECK(t.off <= frag::MISS_MOST);
					CHECK((engine({}, frag::leaves(t.pitch, t.yaw, vRun), w, 1.0f / 60.0f) - place).length() < frag::MISS_MOST + 60.0f);
				}
			}
		}
	}

	std::printf("%d of %d places reached\n", nThrows, nAsked);
	CHECK(nThrows > nAsked * 3 / 4);

	// over a wall as high as a man onto the place behind it, and nowhere where good() says no
	{
		const World w{ -60.0f, 450.0f, 40.0f };
		frag::Throw t;

		CHECK(frag::best({}, { 600.0f, 0.0f, -60.0f }, {}, 800.0f, 1.0f / 60.0f, t, w, anywhere) && t.burst.x > 450.0f);
		CHECK(!frag::best({}, { 600.0f, 0.0f, -60.0f }, {}, 800.0f, 1.0f / 60.0f, t, w, [](const frag::Vec&) { return false; }));
	}

	// too far, and a thrower who goes across too fast
	{
		frag::Throw t;
		float yaw = 0.0f;

		CHECK(!frag::best({}, { 2500.0f, 0.0f, -60.0f }, {}, 800.0f, 1.0f / 60.0f, t, World{ -60.0f, 1.0e9f, 0.0f }, anywhere));
		CHECK(!frag::lead(0.0f, 0.0f, { 0.0f, 690.0f, 0.0f }, yaw));
		CHECK(frag::lead(0.0f, 90.0f, { 200.0f, 0.0f, 0.0f }, yaw) && yaw > 90.0f);
	}

	CHECK(frag::damage(0.0f) == 110.0f && frag::damage(300.0f) == 110.0f && frag::damage(1024.0f) == 0.0f);

	frag::Look l;

	CHECK(frag::decide(l) == frag::NO_NONE);
	l.own = true;
	l.dist = 600.0f;
	CHECK(frag::decide(l) == frag::NO_LOST);
	l.seen = true;
	l.seenFor = 2.0f;
	CHECK(frag::decide(l) == frag::NO_ALONE);
	l.group = 2;
	CHECK(frag::decide(l) == frag::YES_GROUP);
	l.speed = 200.0f;
	CHECK(frag::decide(l) == frag::NO_MOVES);
	l.speed = 100.0f;
	l.seenFor = 0.2f;
	CHECK(!frag::yes(frag::decide(l)));
	l.seenFor = 2.0f;
	l.friends = true;
	CHECK(frag::decide(l) == frag::NO_FRIENDS);
	l.friends = false;
	l.dist = 299.0f;
	l.screened = true;
	CHECK(frag::decide(l) == frag::NO_DIST);
	l.dist = 901.0f;
	CHECK(frag::decide(l) == frag::NO_DIST);
	l.dist = 400.0f;
	CHECK(frag::decide(l) == frag::YES_GROUP);
	l.screened = false;
	CHECK(frag::decide(l) == frag::NO_BARE);
	l.dist = 600.0f;
	l.sinceMine = 3.0f;
	CHECK(frag::decide(l) == frag::NO_AGAIN);
	l.sinceMine = 60.0f;
	l.sinceSide = 2.0f;
	CHECK(frag::decide(l) == frag::NO_AGAIN);
	l.sinceSide = 60.0f;
	l.seen = false;
	l.group = 1;
	l.lostFor = 1.5f;
	CHECK(frag::decide(l) == frag::YES_COVER);
	l.lostFor = 0.3f;
	CHECK(frag::decide(l) == frag::NO_LOST);
	l.lostFor = 4.1f;
	CHECK(frag::decide(l) == frag::NO_LOST);

	frag::State s;

	s.lastThrow = 500.0f;
	s.target = 7;
	s.fixClocks(20.0f);   // a new map: the clock starts again
	CHECK(s.lastThrow == frag::LONG_AGO && s.target == 0);

	std::printf("%d checks, %d failed\n", g_checks, g_fail);
	return g_fail != 0;
}
