// How the army guns move in the hands (h9_gunmotion.h), without the engine.
#include "../h9_bonenames.h"
#include "../h9_gunmotion.h"

#include <stdio.h>

using namespace h9motion;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}

// a turn of 180 degrees a second for a second, `rate` frames a second
static float Turn(float rate, float aimed)
{
	State s;
	Shown o;
	for (int i = 0; i < (int)rate; i++)
		o = Step(s, 1 / rate, 180 / rate, 0, 0, 0, true, aimed, 1);
	return o.yaw;
}

// a landing at `speed`: the deepest it goes, and what is left of it after a second
static float Land(float rate, float speed, float aimed, float& rest)
{
	State s;
	Step(s, 1 / rate, 0, 0, 0, -speed, false, aimed, 1);
	float low = 0;
	Shown o;
	for (int i = 0; i < (int)rate; i++)
	{
		o = Step(s, 1 / rate, 0, 0, 0, 0, true, aimed, 1);
		low = fminf(low, o.up);
	}
	rest = fabsf(o.up) + fabsf(o.pitch);
	return low;
}

int main()
{
	const float t = Turn(100, 0);
	Expect(t < -0.8f && t > -kMaxYaw, "the gun trails a turn to the left by a degree or so");
	Expect(fabsf(Turn(30, 0) - t) < 0.08f && fabsf(Turn(300, 0) - t) < 0.08f, "the same at any frame rate");
	Expect(fabsf(Turn(100, 1)) < 0.2f, "aimed it all but stays on the target");
	State s;
	Shown o;
	for (int i = 0; i < 100; i++)
		o = Step(s, 0.01f, 30, 30, 0, 0, true, 0, 1);
	Expect(fabsf(o.yaw) <= kMaxYaw && fabsf(o.pitch) <= kMaxPitch, "the wildest turn is bounded");
	for (int i = 0; i < 100; i++)
		o = Step(s, 0.01f, 0, 0, 0, 0, true, 0, 1);
	Expect(fabsf(o.yaw) < 0.01f && fabsf(o.pitch) < 0.01f, "and it comes to rest");
	State j;
	o = Step(j, 0.01f, 170, 0, 0, 0, true, 0, 1);
	Expect(o.yaw == 0, "a spawn or a teleport is no turn");

	State w;
	for (int i = 0; i < 100; i++)
		o = Step(w, 0.01f, 0, 0, 300, 0, true, 0, 1);
	Expect(o.roll > 1 && o.roll <= kLean && o.right < 0 && o.right >= -kShift, "it leans into a step to the right");

	float rest;
	const float jump = Land(100, 270, 0, rest);
	Expect(jump < -0.15f && jump > -0.5f && rest < 0.01f, "a jump's landing is a small dip, gone in a second");
	const float hard = Land(100, 2000, 0, rest);
	Expect(hard < jump && hard > -1.1f && rest < 0.02f, "the hardest is a unit at most");
	Expect(Land(100, 80, 0, rest) == 0, "a step down is none");
	Expect(fabsf(Land(40, 600, 0, rest) - Land(250, 600, 0, rest)) < 0.06f, "the same at any frame rate");
	Expect(Land(100, 600, 1, rest) > -0.15f, "aimed hardly any");

	State z;
	for (int i = 0; i < 50; i++)
		o = Step(z, 0.01f, 5, 5, 300, 0, i != 20, 0, 0);
	Expect(o.yaw == 0 && o.pitch == 0 && o.roll == 0 && o.right == 0 && o.up == 0, "off, nothing moves");
	const State before = z;
	Step(z, 0, 5, 5, 300, 0, true, 0, 1);
	Expect(z.yaw == before.yaw && z.dip == before.dip, "nor while the game is paused");
	Expect(Bob(0, 1) == 1 && Bob(1, 0) == 1 && Bob(1, 1) == kAimedBob, "the bob is TS's from the hip, or with this off");
	char n[32];
	Expect(h9bones::English("Bip01 DX Mano", n, sizeof(n)) && 0 == strcmp(n, "Bip01 R Hand"), "the hand a gun hangs on");
	Expect(h9bones::English("Bip01 SX Braccio superiore", n, sizeof(n)) && 0 == strcmp(n, "Bip01 L UpperArm"), "an arm");
	Expect(!h9bones::English("Bip01", n, sizeof(n)) && !h9bones::English("Box04", n, sizeof(n)), "a bone with one name keeps it");
	printf("gunmotion_test: %d checks, %d bad; a turn of 180 a second %.2f degrees, a jump %.2f units, the hardest landing %.2f\n", s_checks, s_bad, t, jump, hard);
	return s_bad ? 1 : 0;
}
