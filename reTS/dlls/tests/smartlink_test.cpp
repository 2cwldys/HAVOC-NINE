// ---- The smart guns' bend rule alone (h9_smartlink_calc.h), with no engine ------------------------------------------------------
//   cmake --build <dir> --target smartlink_test --config Release, then run smartlink_test
#include "../h9_smartlink_calc.h"

#include <math.h>
#include <stdio.h>

using namespace h9smart;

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

static bool Near(float a, float b, float eps = 1e-3f) { return fabsf(a - b) <= eps; }
static float AngleDeg(const float *a, const float *b) { return acosf(Dot(a, b) / (Len(a) * Len(b))) * 57.29578f; }

static void TestMiddle()
{
	const float origin[3] = {100, 200, 0}, mins[3] = {-16, -16, 0}, maxs[3] = {16, 16, 72};
	float m[3];
	Middle(origin, mins, maxs, m);
	CHECK(Near(m[0], 100) && Near(m[1], 200) && Near(m[2], 36));
	const float c[3] = {0, 0, 0}, cmins[3] = {-16, -16, -36}, cmaxs[3] = {16, 16, 36};
	Middle(c, cmins, cmaxs, m); // a box centred on its origin
	CHECK(Near(m[0], 0) && Near(m[1], 0) && Near(m[2], 0));
}

static void TestPick()
{
	const float src[3] = {0, 0, 0}, dir[3] = {1, 0, 0};
	const float mids[3][3] = {{1000, 300, 0}, {1000, 100, 0}, {1000, -200, 0}};
	const bool all[3] = {true, true, true};
	CHECK(Pick(src, dir, mids, all, 3) == 1);       // the smallest angle wins
	const bool second[3] = {true, false, true};
	CHECK(Pick(src, dir, mids, second, 3) == 2);    // a dead lock is skipped: -200 is nearer than 300
	const bool none[3] = {false, false, false};
	CHECK(Pick(src, dir, mids, none, 3) == -1);
	CHECK(Pick(src, dir, mids, nullptr, 3) == 1);   // no alive list: all of them
	CHECK(Pick(src, dir, mids, all, 0) == -1);      // no locks
	const float longDir[3] = {5, 0, 0};
	CHECK(Pick(src, longDir, mids, all, 3) == 1);   // the length of dir does not matter (spread is added to it)
	const float zero[3] = {0, 0, 0};
	CHECK(Pick(src, zero, mids, all, 3) == -1);
	// the angle limit: behind the shooter, or past H9SMART_MAX_DEG, is never bent to
	const float behind[1][3] = {{-1000, 0, 0}};
	CHECK(Pick(src, dir, behind, nullptr, 1) == -1);
	const float at59[1][3] = {{1000, 1000 * tanf(59.0f * 0.017453293f), 0}};
	const float at61[1][3] = {{1000, 1000 * tanf(61.0f * 0.017453293f), 0}};
	CHECK(Pick(src, dir, at59, nullptr, 1) == 0);
	CHECK(Pick(src, dir, at61, nullptr, 1) == -1);
	CHECK(Pick(src, dir, at61, nullptr, 1, 70.0f) == 0);
	// a lock at the source itself has no direction
	const float atSrc[1][3] = {{0, 0, 0}};
	CHECK(Pick(src, dir, atSrc, nullptr, 1) == -1);
	// distance does not matter, only the angle: a far one on the line beats a near one off it
	const float farNear[2][3] = {{100, 30, 0}, {5000, 10, 0}};
	CHECK(Pick(src, dir, farNear, nullptr, 2) == 1);
	// from another source and in 3D
	const float src2[3] = {10, 10, 10}, up[3] = {0, 0, 1};
	const float mids2[2][3] = {{10, 60, 500}, {10, 10, -500}};
	CHECK(Pick(src2, up, mids2, nullptr, 2) == 0);
}

static void TestAim()
{
	const float src[3] = {0, 0, 0}, mid[3] = {300, 400, 0};
	float a[3];
	CHECK(Aim(src, mid, a));
	CHECK(Near(a[0], 0.6f) && Near(a[1], 0.8f) && Near(a[2], 0.0f));
	CHECK(Near(Len(a), 1.0f));
	CHECK(!Aim(src, src, a));
}

static void TestScale()
{
	CHECK(Near(Scale(0.6f), 0.6f));
	CHECK(Near(Scale(0.0f), H9SMART_DEFAULT_SCALE));
	CHECK(Near(Scale(-1.0f), H9SMART_DEFAULT_SCALE));
	CHECK(Near(Scale(2.0f), 1.0f));
	CHECK(Near(Scale(1.0f), 1.0f));
	CHECK(Near(Scale(0.25f), 0.25f));
	CHECK(Near(Scale(NAN), H9SMART_DEFAULT_SCALE)); // not a number: the default, never NaN damage
}

static void TestCurve()
{
	const float start[3] = {0, 0, 0}, dir[3] = {2, 0, 0}, hit[3] = {800, 600, 0};
	float c[3], p[3];
	Control(start, dir, hit, c);
	CHECK(Near(c[0], 500) && Near(c[1], 0) && Near(c[2], 0)); // on the first line, half the distance (1000 / 2) out
	Curve(start, c, hit, 0.0f, p);
	CHECK(Near(p[0], 0) && Near(p[1], 0) && Near(p[2], 0));
	Curve(start, c, hit, 1.0f, p);
	CHECK(Near(p[0], 800) && Near(p[1], 600) && Near(p[2], 0));
	Curve(start, c, hit, 0.5f, p);
	CHECK(Near(p[0], 0.25f * 0 + 0.5f * 500 + 0.25f * 800) && Near(p[1], 0.25f * 600));
	// it leaves along the shot's first line: the first piece points along dir
	Curve(start, c, hit, 0.01f, p);
	CHECK(AngleDeg(p, dir) < 1.0f);
	// a zero dir: the control point is halfway along the straight line
	const float zero[3] = {0, 0, 0};
	Control(start, zero, hit, c);
	CHECK(Near(c[0], 400) && Near(c[1], 300));
}

static void TestTurn()
{
	// a small angle is turned all the way, keeping the length
	float d[3] = {10, 0, 0};
	const float want[3] = {100, 5, 0};
	Turn(d, want, 0.5f);
	CHECK(Near(Len(d), 10.0f) && Near(d[1] / d[0], 0.05f, 1e-4f)); // along want (100, 5)
	// a large angle by at most maxRad
	float e[3] = {0, 3, 0};
	const float side[3] = {1, 0, 0};
	Turn(e, side, 10.0f * 0.017453293f);
	CHECK(Near(Len(e), 3.0f));
	const float y[3] = {0, 1, 0};
	CHECK(Near(AngleDeg(e, y), 10.0f, 0.01f));
	CHECK(Near(AngleDeg(e, side), 80.0f, 0.01f));
	// straight behind: still turns by maxRad, in some plane
	float f[3] = {1, 0, 0};
	const float back[3] = {-1, 0, 0};
	Turn(f, back, 30.0f * 0.017453293f);
	const float x[3] = {1, 0, 0};
	CHECK(Near(Len(f), 1.0f) && Near(AngleDeg(f, x), 30.0f, 0.05f));
	// nothing for a zero vector or no turn
	float g[3] = {1, 2, 3};
	const float z[3] = {0, 0, 0};
	Turn(g, z, 1.0f);
	CHECK(g[0] == 1 && g[1] == 2 && g[2] == 3);
	Turn(g, side, 0.0f);
	CHECK(g[0] == 1 && g[1] == 2 && g[2] == 3);
	// TurnFor: by distance
	CHECK(Near(TurnFor(100.0f), 100.0f * H9SMART_TURN_DEG_PER_UNIT * 0.017453293f));
	CHECK(TurnFor(0.0f) == 0.0f && TurnFor(-5.0f) == 0.0f);
}

// A homing round, stepped as the server and the client step it: it reaches a target 45 degrees off within its travel, and the
// same in steps of 10 units and of 40 units (the server's steps and the client's frames differ)
static float Fly(float stepUnits, float *closest)
{
	float pos[3] = {0, 0, 0}, dir[3] = {1, 0, 0};
	const float target[3] = {600, 600, 0};
	float travelled = 0.0f;
	*closest = 1e9f;
	while (travelled < 4000.0f)
	{
		const float want[3] = {target[0] - pos[0], target[1] - pos[1], target[2] - pos[2]};
		const float dist = Len(want);
		if (dist < *closest)
			*closest = dist;
		if (dist <= stepUnits + 16.0f)
			return travelled;
		Turn(dir, want, TurnFor(stepUnits * Len(dir)));
		for (int i = 0; i < 3; i++)
			pos[i] += dir[i] * stepUnits;
		travelled += stepUnits;
	}
	return -1.0f;
}

static void TestHoming()
{
	float c10, c40;
	const float t10 = Fly(10.0f, &c10), t40 = Fly(40.0f, &c40);
	CHECK(t10 > 0.0f && t40 > 0.0f);
	CHECK(t10 < 1000.0f && t40 < 1000.0f); // a little more than the straight 849
	CHECK(fabsf(t10 - t40) < 80.0f);        // the two steppings land alike
}

static void TestReached()
{
	const float src[3] = {0, 0, 0}, mid[3] = {500, 0, 36}, mins[3] = {-16, -16, -36}, maxs[3] = {16, 16, 36};
	const float atBox[3] = {470, 0, 36};   // stopped on the box's face
	const float wall[3] = {200, 0, 14};    // stopped by a wall well before it
	const float past[3] = {8000, 0, 576};  // nothing in the way (the lock not solid to the trace)
	CHECK(Reached(src, atBox, mid, mins, maxs));
	CHECK(!Reached(src, wall, mid, mins, maxs));
	CHECK(Reached(src, past, mid, mins, maxs));
}

int main()
{
	TestMiddle();
	TestPick();
	TestAim();
	TestScale();
	TestCurve();
	TestTurn();
	TestHoming();
	TestReached();
	printf("smartlink_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
