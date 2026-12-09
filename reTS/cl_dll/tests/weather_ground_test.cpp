// What lies on the ground, the client's arithmetic without a game (h9_weather_ground_calc.h): how much is covered, the steps, how long a print lasts.
#include "../h9_weather_ground_calc.h"

#include <stdio.h>

using namespace wxground;

static int bad = 0;
static void Check(const char* what, bool ok)
{
	printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
	bad += !ok;
}

static float Life(float falling, float temp, bool match)
{
	Print p;
	p.deep = 1;
	float t = 0;
	for (; p.Shows(match) > 0 && t < 2000; t += 0.02f)
		p.Age(0.02f, falling, temp, match);
	return t;
}

int main()
{
	float white[5], pud[5], last = -1, lastp = -1;
	bool more = true, morep = true;
	for (int i = 0; i < 5; i++)
	{
		const float v = i * 0.25f;
		int n = 0, p = 0, all = 0;
		for (float y = -6000; y < 6000; y += 37)
			for (float x = -6000; x < 6000; x += 37, all++)
			{
				n += SnowAt(x, y, v) > 0.5f;
				p += PuddleAt(x, y, v);
			}
		white[i] = 100.0f * n / all;
		pud[i] = 100.0f * p / all;
		printf("  lying %.2f: snow covers %.1f%%, puddles %.1f%%\n", v, white[i], pud[i]);
		more = more && white[i] >= last;
		morep = morep && pud[i] >= lastp;
		last = white[i];
		lastp = pud[i];
	}
	Check("no snow lies at 0, all is white at 1", white[0] == 0 && white[4] > 99.9f);
	Check("more snow covers more", more);
	Check("no puddles up to a quarter, 5 to 35% of the ground at 1", pud[0] == 0 && pud[1] == 0 && pud[4] > 5 && pud[4] < 35);
	Check("more water, more puddles", morep);

	Walker w;
	Step s;
	int steps = 0, left = 0;
	float t = 10;
	for (int i = 0; i <= 600; i++, t += 0.01f) // 6 seconds at 250 units a second
		if (w.Go(V3(i * 2.5f, 0, 36), t, 1, s))
		{
			steps++;
			left += s.left;
			if (fabsf(s.yaw) > 0.01f || fabsf(fabsf(s.from.y) - 4.5f) > 0.01f || (s.from.y > 0) != s.left || fabsf(s.speed - 250) > 5)
				bad++;
		}
	printf("  %d steps over 1500 units, %d left\n", steps, left);
	Check("a step every 36 units, left and right in turn, beside his way", steps >= 40 && steps <= 42 && left >= steps / 2 && left <= steps / 2 + 1 && bad == 0);
	Check("no step where he appears somewhere else", !w.Go(V3(5000, 0, 36), t, 1, s) && !w.Go(V3(5030, 0, 36), t + 0.01f, 1, s));
	steps = 0;
	for (int i = 0; i < 500; i++)
		steps += w.Go(V3(5030, 0, 36), t + 0.02f + i * 0.01f, 1, s);
	Check("no steps of one who stands", steps == 0);

	const float still = Life(0, -5, false), blizzard = Life(1, -5, false), light = Life(0.3f, -2, false), thaw = Life(0, 6, false), match = Life(0, -5, true);
	printf("  a print lasts %.0f s in frost, %.0f s in light snow, %.0f s in a blizzard, %.0f s at 6 degrees, %.0f s in a match\n", still, light, blizzard, thaw, match);
	Check("it fills faster the more falls", blizzard < 45 && light > blizzard && still > light && still <= 601);
	Check("it melts", thaw < still);
	Check("in a match 12 seconds", match > 11.5f && match < 12.1f);

	float v = 0;
	for (int i = 0; i < 4500; i++)
		v = Follow(v, 0.5f, 0.01f);
	Check("half of it in 45 seconds, and it stays there", fabsf(v - 0.5f) < 0.01f && Follow(0.5f, 0.5f, 1) == 0.5f && Follow(1, 0, 9) < 0.91f);
	printf(bad ? "FAILED\n" : "ALL PASSED\n");
	return bad != 0;
}
