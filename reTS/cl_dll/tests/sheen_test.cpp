// ---- H9 rarity sheen: the rules alone (h9_sheen_calc.h), with no engine -----------------------------------------------------------
//   cmake --build <dir> --target sheen_test --config Release, then run sheen_test
#include "../h9_sheen_calc.h"

#include <stdio.h>

using namespace h9sheen;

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

static unsigned char What(int tier, int wear)
{
	return (unsigned char)((tier + 1) | (wear << 4));
}

int main()
{
	State s;
	s.Clear();
	CHECK(s.Tier(1) == -1);
	CHECK(s.Tier(0) == -1 && s.Tier(200) == -1);

	// a whole list with the tiers' colours: players 3 (Fine, wear 2) and 64 (Singular, new)
	{
		const unsigned char m[] = {3, 1, 5, 160, 160, 160, 60, 220, 60, 60, 120, 255, 170, 60, 230, 255, 200, 40, 2, 3, What(2, 2), 64, What(4, 0)};
		CHECK(Decode(m, sizeof(m), s));
		CHECK(s.Tier(3) == 2 && s.Wear(3) == 2);
		CHECK(s.Tier(64) == 4 && s.Wear(64) == 0);
		CHECK(s.Tier(4) == -1);
		CHECK(s.tiers == 5);
		const Rgb c = s.Colour(4);
		CHECK(c.r == 255 && c.g == 200 && c.b == 40);
	}
	// a change: 3 holds nothing now, 7 a Worn one worn to 15; 64 is kept
	{
		const unsigned char m[] = {3, 0, 0, 2, 3, 0, 7, What(0, 15)};
		CHECK(Decode(m, sizeof(m), s));
		CHECK(s.Tier(3) == -1);
		CHECK(s.Tier(7) == 0 && s.Wear(7) == 15);
		CHECK(s.Tier(64) == 4);
		CHECK(s.tiers == 5); // no tiers in it: the ones sent stay
	}
	// a whole list that is empty: nobody holds anything
	{
		const unsigned char m[] = {3, 1, 0, 0};
		CHECK(Decode(m, sizeof(m), s));
		CHECK(s.Tier(7) == -1 && s.Tier(64) == -1);
	}
	// refused: another op, cut short, a count past the end; the state stays as it was
	{
		const unsigned char set[] = {3, 0, 0, 1, 9, What(1, 0)};
		CHECK(Decode(set, sizeof(set), s));
		const unsigned char other[] = {1, 0, 0, 1, 9, 0};
		CHECK(!Decode(other, sizeof(other), s));
		const unsigned char cut[] = {3, 0, 2, 1, 2, 3};
		CHECK(!Decode(cut, sizeof(cut), s));
		const unsigned char past[] = {3, 1, 0, 3, 9, 0};
		CHECK(!Decode(past, sizeof(past), s));
		CHECK(!Decode(nullptr, 4, s));
		CHECK(s.Tier(9) == 1);
		// a player number out of range is passed over
		const unsigned char far[] = {3, 0, 0, 2, 0, What(1, 0), 200, What(1, 0)};
		CHECK(Decode(far, sizeof(far), s));
		CHECK(s.Tier(9) == 1);
	}
	// without colours from the server: msscript's own
	{
		State d;
		d.Clear();
		CHECK(d.Colour(2).b == 255 && d.Colour(1).g == 220 && d.Colour(9).r == 255);
	}

	// the timing: rarer and fainter the more worn; the higher tiers more often and stronger
	CHECK(Period(4, 0) < Period(0, 0));
	CHECK(Period(2, 15) > Period(2, 0));
	CHECK(Strength(4, 0, 1) > Strength(0, 0, 1));
	CHECK(Strength(2, 15, 1) < Strength(2, 0, 1));
	CHECK(Strength(2, 0, 0) == 0);
	CHECK(Strength(4, 0, 3) <= 1.5f);

	// one pass: it runs for DURATION in every Period, fades in and out, and the band goes from before one end to past the other
	{
		float st, pos;
		int runs = 0, starts = 0;
		bool was = false;
		float firstPos = 9, lastPos = -9, peak = 0;
		const double period = Period(1, 3);
		for (double t = 0; t < period * 3; t += 0.01)
		{
			const bool on = PassAt(1, 3, t, 5, 1.0f, st, pos);
			if (on)
			{
				runs++;
				if (!was)
					starts++;
				if (starts == 2)
				{
					if (firstPos > 8)
						firstPos = pos;
					lastPos = pos;
					if (st > peak)
						peak = st;
				}
				CHECK(st > 0 && st <= Strength(1, 3, 1.0f) + 1e-4f);
			}
			was = on;
		}
		CHECK(starts == 3);
		CHECK(runs > 3 * (int)(DURATION / 0.01) - 10 && runs <= 3 * (int)(DURATION / 0.01) + 6);
		CHECK(firstPos < 0 && lastPos > 1);
		CHECK(peak > 0.95f * Strength(1, 3, 1.0f));
		CHECK(!PassAt(-1, 0, 0.5, 5, 1.0f, st, pos));
		CHECK(!PassAt(2, 0, 0.5, 5, 0.0f, st, pos));
	}
	// two players do not pass together
	{
		float a, b, p;
		int both = 0, any = 0;
		for (double t = 0; t < 60; t += 0.05)
		{
			const bool x = PassAt(2, 0, t, 1, 1.0f, a, p), y = PassAt(2, 0, t, 2, 1.0f, b, p);
			both += x && y;
			any += x || y;
		}
		CHECK(any > 0 && both < any / 4);
	}

	printf("sheen_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
