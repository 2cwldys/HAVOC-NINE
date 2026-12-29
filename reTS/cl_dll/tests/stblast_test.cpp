// What a blast looks like in Strategy (h9_stblast_calc.h), without the engine: a man behind it can be made out half a second after.
#include "../h9_stblast_calc.h"
#include "../h9_vehdust_calc.h"

#include <stdio.h>
#include <vector>

using namespace h9blast;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what, float v)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s (%.2f)\n", what, v);
}

// the least that is seen through the smoke of `blasts` in one place, `gap` seconds apart, `t` seconds after the last: over the whole cloud
static float Through(float mag, int blasts, float gap, float t)
{
	struct P { float x, z, half, hides; };
	std::vector<P> all;
	for (int b = 0; b < blasts; b++)
	{
		const Look l = LookOf(mag, b);
		const float age = t + gap * (float)(blasts - 1 - b), u = age / l.life;
		if (u >= 1)
			continue;
		for (int i = 0; i < l.smoke; i++)
		{
			float at[3];
			PuffAt(l, i, 1.7f * (float)b, at);
			all.push_back({at[0], at[2], 32.0f * l.scale * h9dust::Grown(u), l.alpha * h9dust::Seen(u)});
		}
	}
	float least = 1;
	for (float x = -150; x <= 150; x += 5)
		for (float z = -40; z <= 220; z += 5)
		{
			float seen = 1;
			for (const P& p : all)
			{
				const float r = sqrtf((x - p.x) * (x - p.x) + (z - p.z) * (z - p.z)) / p.half;
				seen *= 1 - p.hides * (r < 0.55f ? 0.72f : 0.72f * h9blast::Clamp((0.85f - r) / 0.3f, 0, 1)); // st_smoke.spr, measured
			}
			least = seen < least ? seen : least;
		}
	return least;
}

int main()
{
	for (float mag : {110.0f, 200.0f, 350.0f, 500.0f})
	{
		const float one = Through(mag, 1, 0, 0.5f), four = Through(mag, 4, 0.15f, 0.5f), late = Through(mag, 4, 0.15f, 1.5f);
		printf("%3.0f: seen through one %.2f, four together %.2f, a second later %.2f\n", mag, one, four, late);
		Expect(one > 0.45f, "a man behind one blast after half a second", one);
		Expect(one < 0.85f, "there is smoke", one);
		Expect(four > 0.3f, "a man behind four together", four);
		Expect(late > 0.8f, "nearly gone a second later", late);
		const Look l = LookOf(mag, 0);
		Expect(10.0f / l.fireRate < 0.4f, "the fire is short", 10.0f / l.fireRate);
	}
	Expect(LookOf(500, 0).fireSize < 100, "a big blast's fire does not fill the street", LookOf(500, 0).fireSize);
	Expect(LookOf(110, 50).smoke >= 3 && LookOf(110, 50).fire >= 3, "each of many still shows", 0);
	printf("%d checks, %d wrong\n", s_checks, s_bad);
	return s_bad != 0;
}
