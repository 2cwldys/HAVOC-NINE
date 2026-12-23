// The flash at a vehicle gun's muzzle (h9_vehflash_calc.h), without the engine.
#include "h9_vehflash_calc.h"

#include <stdio.h>

using namespace h9flash;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}
static float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

int main()
{
	for (int k = 0; k < KINDS; k++)
	{
		const Size& z = SizeOf(k);
		Expect(z.life >= 0.04f && z.life <= 0.2f, "a flash is over in a moment");
		Expect(z.ball > 0 && z.glow > z.ball && z.jet > z.jetWide, "its parts have a size");
		Expect((z.side > 0) == (z.sideWide > 0), "a brake has both");
	}
	Expect(SizeOf(MG).ball < SizeOf(LIGHT).ball && SizeOf(LIGHT).jet < SizeOf(CANNON).jet && SizeOf(CANNON).jet < SizeOf(HOWITZER).jet, "a larger gun, a larger flash");
	Expect(SizeOf(MG).puffs == 0 && SizeOf(MG).light == 0, "an MG lays no smoke and no light");
	Expect(SizeOf(-1).ball == SizeOf(MG).ball && SizeOf(99).ball == SizeOf(MG).ball, "an unknown kind is the smallest");
	Expect(Bright(0) == 1 && Bright(0.3f) == 1 && Bright(1) == 0 && Bright(-0.1f) == 0 && Bright(0.7f) > 0 && Bright(0.7f) < 1, "at once at its brightest, then out");
	Expect(Grown(0) > 0.5f && Grown(0.2f) > 0.99f && Grown(2) < 1.01f, "the tongue is out in a fifth of its time");
	const float dirs[4][3] = {{1, 0, 0}, {0, 0.6f, 0.8f}, {-0.7071f, 0.7071f, 0}, {0, 0, 1}};
	for (const float* d : dirs)
	{
		float r[3], a[3], b[3], w[3];
		RightOf(d, r);
		Expect(fabsf(Dot(r, r) - 1) < 0.001f && fabsf(Dot(r, d)) < 0.001f && r[2] == 0, "right is level and across the barrel");
		SideWay(d, r, 1, a), SideWay(d, r, -1, b);
		Expect(fabsf(Dot(a, a) - 1) < 0.001f && Dot(a, r) > 0.9f && Dot(b, r) < -0.9f && Dot(a, d) < 0 && Dot(b, d) < 0, "the brake's flames go to both sides and a little back");
		const float eye[3] = {-300 * d[0] + 40 * r[0], -300 * d[1] + 40 * r[1], -300 * d[2] + 40};
		Expect(Across(d, eye, 20, w) && fabsf(Dot(w, d)) < 0.01f && fabsf(Dot(w, eye)) < 0.5f && fabsf(Dot(w, w) - 400) < 0.5f, "a tongue shows its broad side");
		const float along[3] = {d[0] * 500, d[1] * 500, d[2] * 500};
		Expect(!Across(d, along, 20, w), "seen end on there is none: the ball is what shows");
	}
	const float r0[3] = {0, 0, 0}; // (the right of +x is -y: Quake's axes)
	float r[3];
	RightOf(dirs[0], r);
	Expect(r0[0] == 0 && r[1] == -1, "right of ahead is -y");
	printf("%s: %d checks, %d failed\n", s_bad ? "FAIL" : "PASS", s_checks, s_bad);
	return s_bad ? 1 : 0;
}
