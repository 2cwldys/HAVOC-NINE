// The army guns' muzzle flash on the screen (common/h9_gunflash.h), without the engine.
#include "../../common/h9_gunflash.h"

#include <stdio.h>

using namespace h9flash;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}

int main()
{
	for (int big = 0; big < 2; big++)
		for (float off = 0; off < 0.5f; off += 0.01f)
			for (float vary = -1; vary <= 1; vary += 0.5f)
			{
				const float hip = Width(big != 0, off, 0, vary), aimed = Width(big != 0, off, 1, vary), half = Width(big != 0, off, 0.5f, vary);
				Expect(hip <= (big ? kBig : kRifle) * (1 + kVary) + 1e-5f && hip >= kLeast, "between the least and the most");
				Expect(hip <= kLeast || hip / 2 < off, "from the hip it does not reach the crosshair");
				Expect(aimed <= hip && aimed <= half && half <= hip && aimed > 0, "aimed it is no wider");
			}
	Expect(fabsf(Width(false, 1, 0, 0) - 0.20f) < 1e-5f && fabsf(Width(true, 1, 1, 0) - 0.14f) < 1e-5f, "the sizes asked for");
	for (float ahead = 10; ahead < 60; ahead += 5)
		for (float fov = 60; fov <= 110; fov += 10)
		{
			const float t = TanHalf(fov), s = Scale(0.2f, ahead, t);
			Expect(fabsf(s * kSprite * kLit / (2 * ahead * t) - 0.2f) < 1e-4f, "the same on the screen at any distance and view");
		}
	Expect(Light(0) == 1 && Light(1) < 1, "fainter aimed");
	printf("%d checks, %d failed\n", s_checks, s_bad);
	return s_bad != 0;
}
