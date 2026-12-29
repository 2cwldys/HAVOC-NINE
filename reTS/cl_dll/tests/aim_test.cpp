// Aiming with Strategy's guns (common/h9_aim.h), without the engine. The fight's side of the numbers is tools/strategy/gun_handling.test.mjs.
#include "../../common/h9_aim.h"

#include <math.h>
#include <stdio.h>

using namespace h9aim;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}

int main()
{
	Expect((IU3_BITS & ~31) == 0 && (IU3_BITS & 24) == 0 && (IU3_CAN | IU3_ON) == IU3_BITS, "the bits fit the five that travel and leave the MG42's alone");
	Expect(!Of(0).aims && !Of(kFirst - 1).aims && !Of(kFirst + kCount).aims && !Of(-1).aims, "no other weapon aims");
	const Gun& tube = Of(kLauncher);
	Expect(tube.aims && !tube.stance && Cone(tube, 0, 300, 1) == 0 && Cone(tube, 0, 300, 0) == 0 && Kick(tube, 6, 1) == 6 && BotCone(tube, 0, 300, 1) == 0, "the launcher aims, and a rocket flies as it did");
	Expect(tube.zoom >= 1.1f && tube.zoom <= 1.3f && fabsf(tube.left) < 8 && fabsf(tube.up) < 4 && fabsf(tube.ahead) <= 3 && tube.calm < 0.9f, "and is moved a little");
	Expect(!Of(40).aims && !Of(42).aims, "its neighbours do not");
	Expect(!Of(60).aims && !Of(61).aims, "the sniper rifles have scopes");
	int aim = 0;
	for (int w = kFirst; w < kFirst + kCount; w++)
	{
		const Gun& g = Of(w);
		if (!g.aims)
		{
			Expect(Cone(g, 0.01f, 300, 1) == 0.01f && Growth(g, 0.01f, 1) == 0.01f && Kick(g, 1, 1) == 1, "a gun that does not aim is left as it is");
			Expect(BotCone(g, 0.01f, 300, 1) == 0.01f && g.calm == 0, "nor is a bot's");
			continue;
		}
		aim++;
		const float base = 0.01f;
		Expect(Cone(g, base, 0, 0) == base && Cone(g, base, kStill, 0) == base, "standing, from the hip: the gun's own cone");
		float was = 0;
		for (float s = 0; s <= 400; s += 5)
		{
			const float hip = Cone(g, base, s, 0), aimed = Cone(g, base, s, 1), half = Cone(g, base, s, 0.5f);
			Expect(hip >= was, "faster is never truer");
			Expect(aimed < hip && half < hip && half > aimed && aimed > 0, "aimed is truer at any speed, half aimed between");
			was = hip;
		}
		Expect(Cone(g, base, kRun, 0) > base + 0.003f, "running costs");
		Expect(Growth(g, 1, 1) <= 1 && Kick(g, 1, 1) < 1 && Growth(g, 1, 0) == 1 && Kick(g, 1, 0) == 1, "the kick and the growth");
		Expect(BotCone(g, base, 0, 1) == base && BotCone(g, base, 300, 0) == base && BotCone(g, base, 300, 5) == Cone(g, base, 300, 0), "a bot has a man's cone from the hip, or none of it");
		Expect(fabsf(BotCone(g, base, 300, 0.5f) - base - g.run * 0.5f) < 0.00001f, "or half");
		Expect(g.calm >= 0 && g.calm < 0.9f, "a shot is always seen a little");
		Expect(g.zoom >= 1.1f && g.zoom <= 1.3f, "a mild zoom");
		Expect(fabsf(g.left) < 8 && fabsf(g.up) < 4 && fabsf(g.ahead) <= 3, "the gun is moved a little");
	}
	Expect(aim == 8, "eight aim");

	Expect(Wants(true, false, 0, 300) && !Wants(false, false, 0, 0) && !Wants(true, true, 0, 0), "held, and not in a reload");
	Expect(!Wants(true, false, 0x10, 0) && !Wants(true, false, 0x800, 0) && !Wants(true, false, 0x10000, 0) && !Wants(true, false, 0x40000, 0), "not in a stunt");
	Expect(!Wants(true, false, 0x20, 200) && Wants(true, false, 0x20, 10), "lying down yes, sliding no");
	Expect(Wants(true, false, 0x400000 | 0x4, 0), "the bits that are no stunt do not count");

	Expect(Settled(false, 0) == 0 && Settled(true, kSettle) == 0 && Settled(true, 0) == 1 && Settled(true, -1) == 1 && fabsf(Settled(true, kSettle / 2) - 0.5f) < 0.001f, "it settles");
	Expect(Moving(kRun * kWalk) < 0.5f, "aiming he walks, and that costs less than half a run");

	printf("aim_test: %d checks, %d bad\n", s_checks, s_bad);
	return s_bad ? 1 : 0;
}
