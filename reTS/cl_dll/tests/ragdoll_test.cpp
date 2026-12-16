// Runs the ragdolls' solver (cl_dll/h9_ragdoll_solve.h) with no game, on a skeleton made here in the shape of a Biped's and against a
// floor (and a wall) of its own:
//   ragdoll_test                            the rig, the start, the fall, the bones' lengths, the joints, the same twice, the leash, a cut,
//                                           a body killed in the air, a body that lies untouched (it does not turn), hits that would set it
//                                           spinning, the steps of a slow frame, the drawing between steps, a body thrown with its entity
//                                           (it goes limp), shots put on the body as it is drawn, a death animation that leads the body
//                                           to its end and hands it over with no jump, one that starts again (lying, and half way), the
//                                           same on a body that lost an arm and a leg, one led into a wall, and how far a body that lay
//                                           goes when shot; and that as it is drawn no bone comes off its parent (a stretched neck)
//   ragdoll_test models <folder or .mdl>    every .mdl under them: whether a ragdoll can be on it, and its fall from its rest pose (and
//                                           that it does not turn on the spot once it has fallen); the last line is N of M
// The exit code is the number of failed checks.
#include "../h9_ragdoll_solve.h"

#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace h9rag;

static int g_failed = 0, g_checked = 0;
#define CHECK(what) \
	do \
	{ \
		g_checked++; \
		if (!(what)) \
		{ \
			g_failed++; \
			printf("FAILED line %d: %s\n", __LINE__, #what); \
		} \
	} while (0)

// ---- a skeleton of 26 bones, 72 high, standing on z 0, facing x, its left y -------------------------------------------------------------

static const struct
{
	int parent;
	float x, y, z;
} BONES[] = {{-1, 0, 0, 38}, {0, 0, 0, 38}, {1, 0, 0, 44}, {2, 0, 0, 50}, {3, 0, 0, 56}, {4, 0, 0, 62}, {5, 0, 0, 65}, {6, 0, 0, 72}, // root .. head top
	{5, 0, 2, 62}, {8, 0, 7, 61}, {9, 1, 8, 49}, {10, 3, 8, 38}, {11, 4, 8, 34},                                                    // left arm
	{5, 0, -2, 62}, {13, 0, -7, 61}, {14, 1, -8, 49}, {15, 3, -8, 38}, {16, 4, -8, 34},                                             // right arm
	{1, 0, 4, 37}, {18, 1, 4, 20}, {19, 0, 4, 3}, {20, 5, 4, 0},                                                                    // left leg
	{1, 0, -4, 37}, {22, 1, -4, 20}, {23, 0, -4, 3}, {24, 5, -4, 0}};                                                               // right leg
static const int NB = sizeof(BONES) / sizeof(BONES[0]);

static void MakeSkel(Skel& s)
{
	memset(&s, 0, sizeof(s));
	s.numbones = NB;
	for (int i = 0; i < NB; i++)
	{
		s.parent[i] = (short)BONES[i].parent;
		s.rest[i] = Columns(Vec(1, 0, 0), Vec(0, 1, 0), Vec(0, 0, 1), Vec(BONES[i].x, BONES[i].y, BONES[i].z));
	}
	for (int p = 0; p < h9gore::PART_N; p++)
		s.cut[p][0] = s.cut[p][1] = s.cut[p][2] = -1;
	s.cut[h9gore::PART_HEAD][h9gore::LEVEL_NEAR] = 6;
	s.cut[h9gore::PART_ARML][h9gore::LEVEL_NEAR] = 9, s.cut[h9gore::PART_ARML][h9gore::LEVEL_FAR] = 10;
	s.cut[h9gore::PART_ARMR][h9gore::LEVEL_NEAR] = 14, s.cut[h9gore::PART_ARMR][h9gore::LEVEL_FAR] = 15;
	s.cut[h9gore::PART_LEGL][h9gore::LEVEL_NEAR] = 18, s.cut[h9gore::PART_LEGL][h9gore::LEVEL_FAR] = 19;
	s.cut[h9gore::PART_LEGR][h9gore::LEVEL_NEAR] = 22, s.cut[h9gore::PART_LEGR][h9gore::LEVEL_FAR] = 23;
	s.pelvis = 1;
	s.neck = 5;
	s.height = 72;
}

// the skeleton's bones turned by turn about the root and moved by move
static void Posed(const Skel& s, const Mat& turn, V3 move, Mat* out)
{
	for (int i = 0; i < s.numbones; i++)
	{
		out[i] = Concat(turn, s.rest[i]);
		out[i].m[0][3] += move.x, out[i].m[1][3] += move.y, out[i].m[2][3] += move.z;
	}
}

// ---- the world: a floor at z 0, and a wall at x WALL when there is one ------------------------------------------------------------------

static float g_wall = 1e9f;
static int g_traces = 0;

static bool World(V3 a, V3 b, V3& at, V3& n)
{
	g_traces++;
	float best = 2.0f;
	if (a.z >= 0.0f && b.z < 0.0f)
	{
		best = a.z / (a.z - b.z);
		n = Vec(0, 0, 1);
	}
	if (a.x <= g_wall && b.x > g_wall)
	{
		const float t = (g_wall - a.x) / (b.x - a.x);
		if (t < best)
		{
			best = t;
			n = Vec(-1, 0, 0);
		}
	}
	if (best > 1.0f)
		return false;
	at = Add(a, Mul(Sub(b, a), best));
	return true;
}

static bool Finite(const Body& b)
{
	for (int i = 0; i < P_N; i++)
		if (!(fabsf(b.pos[i].x) < 1e6f && fabsf(b.pos[i].y) < 1e6f && fabsf(b.pos[i].z) < 1e6f))
			return false;
	return true;
}

// how far past its limits each joint is now (radians), the most of them
static float PastLimits(const Body& b)
{
	Mat f[S_N];
	Frames(b, b.pos, f);
	float worst = 0.0f;
	const auto cone = [&](int k, float most) {
		const PieceOf& d = PIECES[k];
		if (!b.on[d.a] || !b.on[d.b])
			return;
		const V3 axis = Unit(Turn(f[d.up], b.limitAxis[k])), dir = Unit(Sub(b.pos[d.b], b.pos[d.a]));
		const float a = acosf(Clamp(Dot(axis, dir), -1, 1)) - most;
		worst = a > worst ? a : worst;
	};
	cone(S_HEAD, b.coneMost[S_HEAD]);
	cone(S_UPPERARM_L, b.coneMost[S_UPPERARM_L]);
	cone(S_UPPERARM_R, b.coneMost[S_UPPERARM_R]);
	cone(S_THIGH_L, b.coneMost[S_THIGH_L]);
	cone(S_THIGH_R, b.coneMost[S_THIGH_R]);
	for (int k = S_FOREARM_L; k < S_N; k++)
	{
		if (k == S_THIGH_L || k == S_THIGH_R)
			continue;
		const PieceOf& d = PIECES[k];
		const int top = PIECES[d.up].a;
		const V3 h = Unit(Turn(f[d.up], b.hinge[k])), u = Unit(Sub(b.pos[d.a], b.pos[top]));
		const V3 v = Unit(Sub(b.pos[d.b], b.pos[d.a]));
		const float off = fabsf(asinf(Clamp(Dot(v, h), -1, 1))); // out of the hinge's plane
		float lo, hi;
		BendRange(b, k, lo, hi);
		const float bend = BendOf(u, Unit(Sub(v, Mul(h, Dot(v, h)))), h);
		const float past = bend < lo ? lo - bend : (bend > hi ? bend - hi : 0.0f);
		worst = off > worst ? off : worst;
		worst = past > worst ? past : worst;
	}
	V3 axis;
	const float spine = AngleOf(Concat(Concat(Inverse(Turning(f[S_PELVIS])), Turning(f[S_CHEST])), Inverse(b.spine)), axis) - b.spineMost;
	return spine > worst ? spine : worst;
}

// how far the bones' lengths and the trunk's shape are from the start, the most of them, as a share
static float Stretched(const Body& b)
{
	float worst = 0.0f;
	for (int k = 0; k < LINK_N; k++)
	{
		if (!b.on[LINKS[k][0]] || !b.on[LINKS[k][1]])
			continue;
		const float s = fabsf(Len(Sub(b.pos[LINKS[k][1]], b.pos[LINKS[k][0]])) - b.length[k]) / b.length[k];
		worst = s > worst ? s : worst;
	}
	const auto shape = [&](const signed char* idx, const V3* local) {
		for (int i = 0; i < 4; i++)
			for (int j = i + 1; j < 4; j++)
			{
				const float want = Len(Sub(local[j], local[i])), got = Len(Sub(b.pos[idx[j]], b.pos[idx[i]]));
				const float s = fabsf(got - want) / want;
				worst = s > worst ? s : worst;
			}
	};
	shape(LOWER, b.lower);
	shape(UPPER, b.upper);
	return worst;
}

static float Across(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }

// how far a bone of the body as it is drawn now is from its parent bone against the rest pose, the most of them: a neck drawn
// stretched (its head off its neck), a shoulder or a hip pulled out of the trunk. Every piece is drawn on its own frame, so nothing
// else holds the skeleton together as it is drawn
static float Gap(const Body& b, const Rig& r, const Skel& s)
{
	Mat bones[h9gore::MAXBONES];
	Drawn(b, r, bones);
	float worst = 0.0f;
	for (int i = 0; i < s.numbones; i++)
	{
		const int p = s.parent[i];
		if (p < 0)
			continue;
		const float want = Len(Sub(Col(s.rest[i], 3), Col(s.rest[p], 3))), got = Len(Sub(Col(bones[i], 3), Col(bones[p], 3)));
		worst = fmaxf(worst, fabsf(got - want));
	}
	return worst;
}
static float g_gap = 0.0f, g_stretch = 0.0f; // the most Gap and Stretched while an animation led (PlayAnim)

// ---- the checks --------------------------------------------------------------------------------------------------------------------

static void TheRig(const Skel& s, const Rig& r)
{
	CHECK(r.ok);
	CHECK(r.bone[P_PELVIS] == 1 && r.bone[P_SPINE] == 3 && r.bone[P_NECK] == 5 && r.bone[P_HEAD] == 6);
	CHECK(r.bone[P_SHOULDER_L] == 9 && r.bone[P_ELBOW_L] == 10 && r.bone[P_WRIST_L] == 11 && r.bone[P_WRIST_R] == 16);
	CHECK(r.bone[P_HIP_L] == 18 && r.bone[P_KNEE_L] == 19 && r.bone[P_ANKLE_L] == 20 && r.bone[P_ANKLE_R] == 24);
	CHECK(fabsf(r.offset[P_HEAD].z - 0.06f * 72.0f) < 0.01f); // up the trunk from the head's bone
	CHECK(r.piece[0] == S_PELVIS && r.piece[2] == S_PELVIS && r.piece[3] == S_CHEST && r.piece[8] == S_CHEST && r.piece[7] == S_HEAD);
	CHECK(r.piece[9] == S_UPPERARM_L && r.piece[12] == S_FOREARM_L && r.piece[17] == S_FOREARM_R && r.piece[21] == S_CALF_L && r.piece[22] == S_THIGH_R);
	CHECK(r.forward == 1.0f);
	// the same model with its left and right the other way: the toes say so
	Skel m = s;
	for (int i = 0; i < NB; i++)
		m.rest[i].m[0][3] = -m.rest[i].m[0][3];
	Rig mr;
	CHECK(BuildRig(m, mr) && mr.forward == -1.0f);
	Skel none = s;
	none.cut[h9gore::PART_LEGR][h9gore::LEVEL_FAR] = -1;
	CHECK(!BuildRig(none, mr));
	none = s;
	none.pelvis = none.neck;
	CHECK(!BuildRig(none, mr));
}

static void TheStart(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES], back[h9gore::MAXBONES];
	Posed(s, About(Unit(Vec(0.3f, 1, 0.2f)), 0.7f, Vec(0, 0, 38)), Vec(10, -5, 30), bones);
	Body b;
	Seed(b, r, bones, NB, nullptr, Vec(10, -5, 66), World);
	Pose(b, r, back);
	float worst = 0;
	for (int i = 0; i < NB; i++)
		for (int k = 0; k < 3; k++)
			for (int c = 0; c < 4; c++)
				worst = fmaxf(worst, fabsf(back[i].m[k][c] - bones[i].m[k][c]));
	printf("start: the pose drawn back from the points is off by %.6f at most\n", worst);
	CHECK(worst < 1e-3f);
	CHECK(PastLimits(b) < 1e-3f && Stretched(b) < 1e-4f);
}

// standing on the floor, pushed backwards at the chest: falls, lies, keeps its bones and joints, stays near its entity
static void TheFall(const Skel& s, const Rig& r, Body& b, int& steps, float& worstPast, float& worstStretch, float& worstLeash)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 0, 1), 0, Vec(0, 0, 0)), Vec(0, 0, 0.5f), bones);
	const V3 origin = Vec(0, 0, 36);
	Seed(b, r, bones, NB, nullptr, origin, World);
	Push(b, b.pos[P_NECK], Vec(-160, 30, 0), 30);
	worstPast = worstStretch = worstLeash = 0;
	for (steps = 0; steps < 900 && !b.settled; steps++)
	{
		Step(b, r, 1.0f / 50.0f, origin, World); // a frame longer than a step: what is owed is stepped next time
		worstPast = fmaxf(worstPast, PastLimits(b));
		worstStretch = fmaxf(worstStretch, Stretched(b));
		worstLeash = fmaxf(worstLeash, Across(b.pos[P_PELVIS], Add(origin, b.leash)));
	}
}

static void Falls(const Skel& s, const Rig& r)
{
	Body b;
	int steps;
	float past, stretch, leash;
	g_traces = 0;
	TheFall(s, r, b, steps, past, stretch, leash);
	float low = 1e9f, high = -1e9f;
	for (int i = 0; i < P_N; i++)
	{
		low = fminf(low, b.pos[i].z - r.radius[i]);
		high = fmaxf(high, b.pos[i].z);
	}
	printf("fall: settled after %d frames (%.2f s simulated), %d traces; pelvis at z %.1f, lowest point %.2f under its radius, highest z %.1f\n", steps,
		b.time, g_traces, b.pos[P_PELVIS].z, -low, high);
	printf("fall: on the way joints at most %.3f rad past their limits, bones and trunk at most %.2f%% stretched, pelvis at most %.1f from home\n",
		past, stretch * 100.0f, leash);
	printf("fall: at rest joints %.3f rad past their limits, bones and trunk %.2f%% stretched\n", PastLimits(b), Stretched(b) * 100.0f);
	CHECK(Finite(b));
	CHECK(b.settled && b.time <= SETTLE + 1.0f);
	CHECK(b.pos[P_PELVIS].z < 16.0f); // it lies
	CHECK(low > -1.0f);              // and not in the floor
	CHECK(high < 30.0f);
	CHECK(PastLimits(b) < 0.05f && Stretched(b) < 0.02f);
	CHECK(stretch < 0.2f); // the moment it lands (the shortest bone, the neck's, is 5 long)
	CHECK(past < 0.25f);
	CHECK(leash <= LEASH + 3.0f);

	// the same start, the same rest
	Body again;
	int steps2;
	TheFall(s, r, again, steps2, past, stretch, leash);
	CHECK(steps2 == steps && memcmp(again.pos, b.pos, sizeof(b.pos)) == 0);

	// once it lies, a step costs nothing
	g_traces = 0;
	Step(b, r, 1.0f, Vec(0, 0, 36), World);
	CHECK(g_traces == 0);
}

// thrown hard sideways: the leash keeps the pelvis near the entity, which does not move
static void Leash(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 1, 0), -1.5708f, Vec(0, 0, 38)), Vec(0, 0, -31), bones); // on its back
	const V3 origin = Vec(0, 0, 36);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	PushAll(b, Vec(0, 900, 300));
	float most = 0;
	for (int i = 0; i < 300 && !b.settled; i++)
	{
		Step(b, r, STEP, origin, World);
		most = fmaxf(most, Across(b.pos[P_PELVIS], Add(origin, b.leash)));
	}
	const float last = Across(b.pos[P_PELVIS], Add(origin, b.leash));
	printf("leash: thrown at 900 across, the pelvis went %.1f from home at most and lies %.1f from it\n", most, last);
	CHECK(Finite(b));
	CHECK(last <= LEASH + 2.0f);
	CHECK(most <= LEASH + 12.0f);
}

// pushed about again and again, against a wall: the joints hold
static void Shaken(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 0, 1), 0.4f, Vec(0, 0, 0)), Vec(0, 0, 0.5f), bones);
	const V3 origin = Vec(0, 0, 36);
	g_wall = 30.0f;
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	unsigned int dice = 12345;
	const auto f = [&]() {
		dice = dice * 1664525u + 1013904223u;
		return (float)(dice >> 8) / 16777216.0f * 2.0f - 1.0f;
	};
	float past = 0, stretch = 0, pastAfter = 0, stretchAfter = 0;
	for (int i = 0; i < 240; i++)
	{
		if (i % 20 == 0)
		{
			pastAfter = fmaxf(pastAfter, PastLimits(b)); // a third of a second after the last push
			stretchAfter = fmaxf(stretchAfter, Stretched(b));
			const int at = (int)((f() * 0.5f + 0.5f) * P_N) % P_N;
			Push(b, b.pos[at], Vec(f() * 400, f() * 400, f() * 300), 15);
			Wake(b);
		}
		Step(b, r, STEP, origin, World);
		past = fmaxf(past, PastLimits(b));
		stretch = fmaxf(stretch, Stretched(b));
		for (int k = 0; k < P_N; k++)
			CHECK(b.pos[k].x <= g_wall + 0.01f);
	}
	printf("shaken: right after a push joints at most %.3f rad past their limits, bones and trunk at most %.2f%% stretched\n", past,
		stretch * 100.0f);
	printf("shaken: a third of a second after one at most %.3f rad and %.2f%%\n", pastAfter, stretchAfter * 100.0f);
	for (int i = 0; i < 300 && !b.settled; i++)
	{
		Step(b, r, STEP, origin, World);
		for (int k = 0; k < P_N; k++)
			CHECK(b.pos[k].x <= g_wall + 0.01f);
	}
	printf("shaken: at rest joints %.3f rad past their limits, bones and trunk %.2f%% stretched\n", PastLimits(b), Stretched(b) * 100.0f);
	CHECK(Finite(b) && b.settled);
	CHECK(PastLimits(b) < 0.05f && Stretched(b) < 0.02f);
	g_wall = 1e9f;
}

// The box a body is checked against the view by (ViewMatrix): the model's box put through the matrix it gives is a box with no turn that
// holds both the box the draw's own matrix gives and the ragdoll's, and nothing more; a flat box gives none
static void ViewBox()
{
	const V3 mins = Vec(-16, -16, -36), maxs = Vec(16, 16, 36);
	const Mat drawn = About(Vec(0, 0, 1), 0.6f, Vec(0, 0, 0));
	Mat move = drawn;
	move.m[0][3] += 500.0f, move.m[1][3] -= 200.0f, move.m[2][3] += 40.0f;
	const V3 lo = Vec(520.0f, -230.0f, -10.0f), hi = Vec(590.0f, -190.0f, 12.0f); // the ragdoll's: lying, off to one side
	Mat out;
	CHECK(ViewMatrix(mins, maxs, move, lo, hi, out));
	V3 a = Vec(1e9f, 1e9f, 1e9f), b = Vec(-1e9f, -1e9f, -1e9f), da = a, db = b;
	for (int i = 0; i < 8; i++)
	{
		const V3 c = Vec((i & 1) ? mins.x : maxs.x, (i & 2) ? mins.y : maxs.y, (i & 4) ? mins.z : maxs.z);
		const V3 w = Apply(out, c), d = Apply(move, c);
		a = Vec(fminf(a.x, w.x), fminf(a.y, w.y), fminf(a.z, w.z));
		b = Vec(fmaxf(b.x, w.x), fmaxf(b.y, w.y), fmaxf(b.z, w.z));
		da = Vec(fminf(da.x, d.x), fminf(da.y, d.y), fminf(da.z, d.z));
		db = Vec(fmaxf(db.x, d.x), fmaxf(db.y, d.y), fmaxf(db.z, d.z));
	}
	const float e = 0.01f;
	// it holds the draw's own box and the ragdoll's
	CHECK(a.x <= da.x + e && a.y <= da.y + e && a.z <= da.z + e && b.x >= db.x - e && b.y >= db.y - e && b.z >= db.z - e);
	CHECK(a.x <= lo.x + e && a.y <= lo.y + e && a.z <= lo.z + e && b.x >= hi.x - e && b.y >= hi.y - e && b.z >= hi.z - e);
	// and is exactly the box round both
	CHECK(fabsf(a.x - fminf(da.x, lo.x)) < e && fabsf(a.y - fminf(da.y, lo.y)) < e && fabsf(a.z - fminf(da.z, lo.z)) < e);
	CHECK(fabsf(b.x - fmaxf(db.x, hi.x)) < e && fabsf(b.y - fmaxf(db.y, hi.y)) < e && fabsf(b.z - fmaxf(db.z, hi.z)) < e);
	// no turn
	CHECK(out.m[0][1] == 0.0f && out.m[0][2] == 0.0f && out.m[1][0] == 0.0f && out.m[1][2] == 0.0f && out.m[2][0] == 0.0f && out.m[2][1] == 0.0f);
	// a ragdoll inside the draw's own box changes nothing of it
	CHECK(ViewMatrix(mins, maxs, move, Vec(495, -205, 30), Vec(505, -195, 50), out));
	for (int i = 0; i < 8; i++)
	{
		const V3 c = Vec((i & 1) ? mins.x : maxs.x, (i & 2) ? mins.y : maxs.y, (i & 4) ? mins.z : maxs.z);
		const V3 w = Apply(out, c);
		CHECK(w.x >= da.x - e && w.x <= db.x + e && w.y >= da.y - e && w.y <= db.y + e && w.z >= da.z - e && w.z <= db.z + e);
	}
	// a flat box: none
	CHECK(!ViewMatrix(Vec(-16, -16, 0), Vec(16, 16, 0), move, lo, hi, out));
}

// a body that lay dead (on its back) and is shot: how far its points go from where they lay. The server takes the hits on a body by
// its death pose, so this is how far the two can be apart
static void Mismatch(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 1, 0), -1.5708f, Vec(0, 0, 38)), Vec(0, 0, -31), bones);
	const V3 origin = Vec(0, 0, 36);
	static const int AT[4] = {P_WRIST_L, P_ANKLE_R, P_HEAD, P_PELVIS};
	static const char* const NAMES[P_N] = {"pelvis", "spine", "neck", "head", "shoulder L", "shoulder R", "elbow L", "elbow R", "wrist L", "wrist R",
		"hip L", "hip R", "knee L", "knee R", "ankle L", "ankle R"};
	float worst[P_N] = {};
	for (int k = 0; k < 4; k++)
		for (int dir = 0; dir < 4; dir++)
		{
			Body b;
			Seed(b, r, bones, NB, nullptr, origin, World);
			V3 lay[P_N];
			memcpy(lay, b.pos, sizeof(lay));
			for (int settle = 0; settle < 240 && !b.settled; settle++)
				Step(b, r, STEP, origin, World);
			memcpy(lay, b.pos, sizeof(lay));
			Body hit = b;
			const float a = dir * 1.5708f;
			Push(hit, hit.pos[AT[k]], Vec(cosf(a) * HIT_MOST, sinf(a) * HIT_MOST, 40.0f), 20); // the most a hit on a body gives
			Wake(hit);
			for (int i = 0; i < 300 && !hit.settled; i++)
				Step(hit, r, STEP, origin, World);
			for (int i = 0; i < P_N; i++)
				worst[i] = fmaxf(worst[i], Len(Sub(hit.pos[i], lay[i])));
		}
	printf("a body shot where it lay (wrist, ankle, head, pelvis; four ways), the most each point went:\n");
	for (int i = 0; i < P_N; i++)
		printf("  %-10s %5.1f\n", NAMES[i], worst[i]);
}

// killed in the air in a dive, moving across at 300 and up at 100: the server's body flies on as a thrown thing does (TS's TOSS) and lands
// where the hull's middle is 36 over the floor. The ragdoll flies with it, lands near it and lies there
static void Flies(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 1, 0), 1.2f, Vec(0, 0, 38)), Vec(0, 0, 90), bones); // a dive: leaning forward, the feet 90 over the floor
	V3 origin = Vec(0, 0, 126);
	const V3 throwAt = Vec(300, 0, 100);
	V3 vel[P_N];
	for (int i = 0; i < P_N; i++)
		vel[i] = throwAt;
	Body b;
	Seed(b, r, bones, NB, vel, origin, World);
	V3 serverVel = throwAt;
	float worst = 0, highest = 0;
	int i = 0;
	for (; i < 400 && !b.settled; i++)
	{
		// the server's body: falls, and stops where it lands
		if (origin.z > 36.0f)
		{
			serverVel.z -= GRAVITY * STEP;
			origin = Add(origin, Mul(serverVel, STEP));
			if (origin.z <= 36.0f)
				origin.z = 36.0f, serverVel = Vec(0, 0, 0);
		}
		Step(b, r, STEP, origin, World);
		worst = fmaxf(worst, Across(b.pos[P_PELVIS], Add(origin, b.leash)));
		highest = fmaxf(highest, b.pos[P_PELVIS].z);
	}
	float low = 1e9f;
	for (int k = 0; k < P_N; k++)
		low = fminf(low, b.pos[k].z - r.radius[k]);
	const float last = Across(b.pos[P_PELVIS], Add(origin, b.leash));
	printf("air: the server's body landed at x %.0f; the ragdoll's pelvis rose to z %.1f, lies at x %.1f z %.1f, %.1f from it across (at most %.1f on "
		   "the way), settled after %.2f s\n",
		origin.x, highest, b.pos[P_PELVIS].x, b.pos[P_PELVIS].z, last, worst, b.time);
	CHECK(Finite(b) && b.settled);
	CHECK(origin.z == 36.0f && origin.x > 100.0f); // the server's body did fly
	CHECK(last <= LEASH + 2.0f);
	CHECK(worst <= 32.0f);
	CHECK(b.pos[P_PELVIS].z < 16.0f && low > -1.0f);
	CHECK(PastLimits(b) < 0.05f && Stretched(b) < 0.02f);
}

static void Cuts(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 0, 1), 0, Vec(0, 0, 0)), Vec(0, 0, 0.5f), bones);
	Body b;
	Seed(b, r, bones, NB, nullptr, Vec(0, 0, 36), World);
	Push(b, b.pos[P_NECK], Vec(120, 0, 0), 30);
	CHECK(Cut(b, h9gore::PART_ARML, h9gore::LEVEL_NEAR) && !Cut(b, h9gore::PART_ARML, h9gore::LEVEL_NEAR));
	CHECK(Cut(b, h9gore::PART_HEAD, h9gore::HEAD_BURST));
	CHECK(Cut(b, h9gore::PART_LEGR, h9gore::LEVEL_FAR));
	CHECK(!b.on[P_ELBOW_L] && !b.on[P_WRIST_L] && !b.on[P_HEAD] && b.on[P_KNEE_R] && !b.on[P_ANKLE_R] && b.on[P_SHOULDER_L]);
	const V3 wrist = b.pos[P_WRIST_L];
	for (int i = 0; i < 300 && !b.settled; i++)
		Step(b, r, STEP, Vec(0, 0, 36), World);
	CHECK(Finite(b) && b.settled);
	CHECK(memcmp(&wrist, &b.pos[P_WRIST_L], sizeof(wrist)) == 0);
	Mat out[h9gore::MAXBONES];
	Pose(b, r, out);
	bool ok = true;
	for (int i = 0; i < NB; i++)
		for (int k = 0; k < 3; k++)
			for (int c = 0; c < 4; c++)
				ok = ok && fabsf(out[i].m[k][c]) < 1e6f;
	CHECK(ok);
	// the bones of the arm that came off go with the chest: the hand is as far from the shoulder's bone as at the start
	CHECK(fabsf(Len(Sub(Col(out[11], 3), Col(out[9], 3))) - Len(Sub(Col(bones[11], 3), Col(bones[9], 3)))) < 0.01f);
}

// the way the trunk faces across the ground (radians)
static float Facing(const Body& b)
{
	const Mat f = LowerFrame(b.pos);
	const V3 up = Col(f, 0); // along the spine: across the ground for a body that lies
	return atan2f(up.y, up.x);
}

static float TurnedBy(float a, float b)
{
	float d = b - a;
	while (d > 3.14159265f)
		d -= 6.2831853f;
	while (d < -3.14159265f)
		d += 6.2831853f;
	return fabsf(d);
}

// a body that lies on its back and is not touched does not turn or creep, however long it is stepped
static void LiesStill(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 1, 0), -1.5708f, Vec(0, 0, 38)), Vec(0, 0, -31), bones);
	const V3 origin = Vec(0, 0, 36);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	for (int i = 0; i < 600 && !b.settled; i++)
		Step(b, r, STEP, origin, World);
	const float face = Facing(b);
	const V3 pelvis = b.pos[P_PELVIS];
	float turned = 0, crept = 0;
	for (int round = 0; round < 6; round++)
	{
		Wake(b);
		for (int i = 0; i < 120; i++)
		{
			Step(b, r, STEP, origin, World);
			turned = fmaxf(turned, TurnedBy(face, Facing(b)));
			crept = fmaxf(crept, Len(Sub(b.pos[P_PELVIS], pelvis)));
		}
	}
	printf("still: a body woken six times and not touched turned %.2f degrees and crept %.2f units at most\n", turned * 57.2958f, crept);
	CHECK(Finite(b));
	CHECK(turned < 0.035f); // 2 degrees
	CHECK(crept < 1.5f);
}

// a body that lies and is hit at a hand, a foot or the head across: it may turn while the hit lasts, not after
static void NoSpin(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 1, 0), -1.5708f, Vec(0, 0, 38)), Vec(0, 0, -31), bones);
	const V3 origin = Vec(0, 0, 36);
	static const int AT[3] = {P_WRIST_L, P_ANKLE_R, P_HEAD};
	float worstLate = 0, worstTotal = 0, worstRest = 0;
	for (int k = 0; k < 3; k++)
		for (int side = -1; side <= 1; side += 2)
		{
			Body b;
			Seed(b, r, bones, NB, nullptr, origin, World);
			for (int i = 0; i < 600 && !b.settled; i++)
				Step(b, r, STEP, origin, World);
			const float face = Facing(b);
			Push(b, b.pos[AT[k]], Vec(0, side * DEATH_MOST, 30.0f), 20);
			Wake(b);
			float late = 0, last = Facing(b);
			for (int i = 0; i < 240; i++)
			{
				Step(b, r, STEP, origin, World);
				const float now = Facing(b);
				if (i >= 60) // a second after the hit: how fast it still turns (degrees a second)
					late = fmaxf(late, TurnedBy(last, now) / STEP * 57.2958f);
				last = now;
			}
			for (int i = 0; i < 600 && !b.settled; i++)
				Step(b, r, STEP, origin, World);
			worstLate = fmaxf(worstLate, late);
			worstTotal = fmaxf(worstTotal, TurnedBy(face, Facing(b)) * 57.2958f);
			worstRest = fmaxf(worstRest, b.settled ? 0.0f : 1.0f);
		}
	printf("spin: hit across at %.0f, a second later the body turned at most %.1f degrees a second; in all it turned %.1f degrees at most\n",
		DEATH_MOST, worstLate, worstTotal);
	CHECK(worstLate < 20.0f);
	CHECK(worstTotal < 120.0f);
	CHECK(worstRest == 0.0f);
}

// a slow frame: at most MOST_STEPS steps, the rest dropped, never owed to the next frame
static void StepsCap(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 0, 1), 0, Vec(0, 0, 0)), Vec(0, 0, 0.5f), bones);
	const V3 origin = Vec(0, 0, 36);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	Step(b, r, 0.5f, origin, World);
	const float first = b.time;
	Step(b, r, 0.001f, origin, World);
	printf("cap: a frame of half a second stepped %.4f s, and the next frame of a millisecond %.4f s more\n", first, b.time - first);
	CHECK(fabsf(first - MOST_STEPS * STEP) < 1e-4f);
	CHECK(b.time - first < STEP * 1.5f);
	CHECK(b.owed < STEP);
}

// drawn between its steps: at 144 frames a second the drawn pelvis moves evenly, not in jumps of a step
static void Smooth(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES], drawn[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 0, 1), 0, Vec(0, 0, 0)), Vec(0, 0, 0.5f), bones);
	const V3 origin = Vec(0, 0, 36);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	Push(b, b.pos[P_NECK], Vec(-160, 30, 0), 30);
	const float frame = 1.0f / 144.0f;
	V3 last = Vec(0, 0, 0);
	float worstRatio = 0, leastBetween = 1e9f, lastStep = 0;
	int frames = 0, between = 0;
	for (int i = 0; i < 144 && !b.settled; i++)
	{
		const V3 before = b.pos[P_PELVIS];
		const float t0 = b.time;
		Step(b, r, frame, origin, World);
		Drawn(b, r, drawn);
		const V3 now = Col(drawn[1], 3);
		const float went = Len(Sub(now, last));
		if (b.time > t0)
			lastStep = Len(Sub(b.pos[P_PELVIS], before));
		if (i > 0 && lastStep > 0.2f)
		{
			if (b.time > t0)
			{
				// a frame that stepped: the drawn pelvis moved about a frame's share of the step, not the whole of it
				worstRatio = fmaxf(worstRatio, went / lastStep);
				frames++;
			}
			else
			{
				// a frame that did not: it moved all the same
				leastBetween = fminf(leastBetween, went / lastStep);
				between++;
			}
		}
		last = now;
	}
	printf("smooth: at 144 frames a second the drawn pelvis moves %.2f of a step at most in a frame that steps, %.2f at least in one that does "
		   "not (%d and %d frames)\n",
		worstRatio, leastBetween, frames, between);
	CHECK(frames > 10 && between > 10);
	CHECK(worstRatio < 0.85f);
	CHECK(leastBetween > 0.15f);
	// at rest it is drawn where it lies
	for (int i = 0; i < 900 && !b.settled; i++)
		Step(b, r, STEP, origin, World);
	Drawn(b, r, drawn);
	Mat lies[h9gore::MAXBONES];
	Pose(b, r, lies);
	CHECK(memcmp(drawn, lies, sizeof(Mat) * NB) == 0);
}

// killed while the entity is thrown hard: the trunk goes with it and the limbs swing, the body does not keep its pose as a whole
static void Limp(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 0, 1), 0, Vec(0, 0, 0)), Vec(0, 0, 0.5f), bones);
	V3 origin = Vec(0, 0, 36);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	V3 rel[P_N];
	for (int i = 0; i < P_N; i++)
		rel[i] = Sub(b.pos[i], b.pos[P_PELVIS]);
	V3 vel = Vec(-450, 0, 180); // TS throws a dying player at most 500 back, and up at 180 with half the gravity
	float changed = 0;
	for (int i = 0; i < 90; i++)
	{
		if (origin.z >= 36.0f)
		{
			vel.z -= 400.0f * STEP;
			origin = Add(origin, Mul(vel, STEP));
			if (origin.z < 36.0f)
				origin.z = 36.0f, vel = Vec(0, 0, 0);
		}
		Step(b, r, STEP, origin, World);
		for (int k = 0; k < P_N; k++)
			changed = fmaxf(changed, Len(Sub(Sub(b.pos[k], b.pos[P_PELVIS]), rel[k])));
	}
	for (int i = 0; i < 600 && !b.settled; i++)
		Step(b, r, STEP, origin, World);
	const float last = Across(b.pos[P_PELVIS], Add(origin, b.leash));
	printf("limp: thrown with the entity, a point moved %.1f against the pelvis at most; lies %.1f from home, pelvis z %.1f\n", changed, last,
		b.pos[P_PELVIS].z);
	CHECK(Finite(b) && b.settled);
	CHECK(changed > 15.0f);
	CHECK(last <= LEASH + 2.0f);
	CHECK(b.pos[P_PELVIS].z < 16.0f);
}

// a shot the server says struck the body is put on the body as it is drawn; a line that passes it is not
static void Hits(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 1, 0), -1.5708f, Vec(0, 0, 38)), Vec(0, 0, -31), bones);
	const V3 origin = Vec(0, 0, 36);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	for (int i = 0; i < 600 && !b.settled; i++)
		Step(b, r, STEP, origin, World);
	V3 hit;
	int point = -1;
	// straight down through the left wrist, from a place on the line far above it
	const V3 wrist = b.pos[P_WRIST_L];
	CHECK(HitOn(b, Add(wrist, Vec(0, 0, 50)), Vec(0, 0, -1), r.radius, 3.0f, hit, point));
	CHECK(point == P_WRIST_L || point == P_ELBOW_L);
	CHECK(Across(hit, wrist) < 0.5f);
	// along the ground through the head, given by a place on the line beside the body
	const V3 head = b.pos[P_HEAD];
	CHECK(HitOn(b, Add(head, Vec(0, 40, 0)), Vec(0, -1, 0), r.radius, 3.0f, hit, point));
	CHECK(point == P_HEAD || point == P_NECK);
	// 30 over the body, level: a miss
	CHECK(!HitOn(b, Add(b.pos[P_SPINE], Vec(0, 0, 30)), Vec(1, 0, 0), r.radius, 3.0f, hit, point));
	// beside it, down into the floor: a miss
	CHECK(!HitOn(b, Add(b.pos[P_PELVIS], Vec(0, 40, 20)), Vec(0, 0, -1), r.radius, 3.0f, hit, point));
}

// ---- the death animation leads -------------------------------------------------------------------------------------------------------------

// A death animation of the test's own: the body tips backwards about its feet, from from to to (radians) over seconds, its left arm
// swinging up as it goes; the pose at time t (clamped to its end)
static void AnimAt(const Skel& s, const Rig& r, float from, float to, float seconds, float t, V3* points, Mat* bones)
{
	const float k = Clamp(t / seconds, 0.0f, 1.0f);
	Posed(s, About(Vec(0, 1, 0), -(from + (to - from) * k), Vec(0, 0, 1)), Vec(0, 0, 0.5f), bones);
	const Mat arm = About(Unit(Col(bones[9], 1)), -1.2f * k, Col(bones[9], 3)); // about the left shoulder
	for (int i = 9; i <= 12; i++)
		bones[i] = Concat(arm, bones[i]);
	Points(r, bones, points);
}

// The animation plays to its end with the body led (frames of a 100th of a second); then released. Returns how far a point was from
// the animation's at most while it led (after its first tenth of a second), and the most a point went in the frame before the release
// and in the one after it
static void PlayAnim(Body& b, const Skel& s, const Rig& r, float from, float to, float seconds, V3 origin, float& off, float& before, float& after)
{
	Mat bones[h9gore::MAXBONES];
	V3 pts[P_N];
	const float frame = 0.01f;
	off = before = after = 0;
	Lead(b);
	V3 last[P_N];
	memcpy(last, b.pos, sizeof(last));
	for (float t = 0; t <= seconds + 1e-4f; t += frame)
	{
		AnimAt(s, r, from, to, seconds, t, pts, bones);
		SetTarget(b, pts, t);
		Step(b, r, frame, origin, World);
		g_gap = fmaxf(g_gap, Gap(b, r, s));
		g_stretch = fmaxf(g_stretch, Stretched(b));
		if (t > 0.1f)
			for (int i = 0; i < P_N; i++)
				if (b.on[i])
					off = fmaxf(off, Len(Sub(b.pos[i], pts[i])));
		if (t > seconds - frame * 1.5f)
			for (int i = 0; i < P_N; i++)
				before = fmaxf(before, Len(Sub(b.pos[i], last[i])));
		memcpy(last, b.pos, sizeof(last));
	}
	Release(b, origin);
	Step(b, r, frame, origin, World);
	g_gap = fmaxf(g_gap, Gap(b, r, s));
	for (int i = 0; i < P_N; i++)
		after = fmaxf(after, Len(Sub(b.pos[i], last[i])));
}

// the body follows the death animation to its last frame, then falls limp from where it left it, with no jump at the hand-over
static void Led(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	V3 pts[P_N];
	const V3 origin = Vec(0, 0, 36);
	AnimAt(s, r, 0.0f, 0.8f, 0.9f, 0.0f, pts, bones);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	float off, before, after;
	g_gap = 0.0f;
	PlayAnim(b, s, r, 0.0f, 0.8f, 0.9f, origin, off, before, after);
	CHECK(g_gap < 0.05f);
	const float pelvisAtEnd = b.pos[P_PELVIS].z;
	for (int i = 0; i < 900 && !b.settled; i++)
		Step(b, r, STEP, origin, World);
	printf("led: a point was %.2f from the animation at most while it led; a step went %.2f before the hand-over and %.2f after it; the pelvis "
		   "fell from z %.1f to %.1f, at rest after %.2f s\n",
		off, before, after, pelvisAtEnd, b.pos[P_PELVIS].z, b.time);
	CHECK(Finite(b) && b.settled);
	CHECK(off < 4.0f);
	CHECK(after < before * 1.5f + 1.0f); // no jump: the body goes on at the animation's speed
	CHECK(pelvisAtEnd > 20.0f && b.pos[P_PELVIS].z < 16.0f); // it fell the rest of the way itself
	CHECK(PastLimits(b) < 0.05f && Stretched(b) < 0.02f);
}

// a body that lies is led again by an animation that starts again (TS's bullet dance: normal_die from standing): it is posed by it
// for a moment, then lies again; it does not spin
static void LedAgain(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 1, 0), -1.5708f, Vec(0, 0, 38)), Vec(0, 0, -31), bones); // on its back
	const V3 origin = Vec(0, 0, 36);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	for (int i = 0; i < 600 && !b.settled; i++)
		Step(b, r, STEP, origin, World);
	float off, before, after;
	g_gap = 0.0f;
	PlayAnim(b, s, r, 0.0f, 0.6f, 0.5f, origin, off, before, after);
	CHECK(g_gap < 0.05f); // led up off the floor that holds it: the head stays on the neck as it is drawn (it was 2.9 off)
	const float raised = b.pos[P_NECK].z;
	float last = Facing(b), late = 0;
	for (int i = 0; i < 900 && !b.settled; i++)
	{
		Step(b, r, STEP, origin, World);
		const float now = Facing(b);
		if (b.time > 1.5f)
			late = fmaxf(late, TurnedBy(last, now) / STEP * 57.2958f);
		last = now;
	}
	printf("again: led again, the neck rose to z %.1f; then it lay again at z %.1f after %.2f s, turning %.1f degrees a second at most after "
		   "1.5 s\n",
		raised, b.pos[P_NECK].z, b.time, late);
	CHECK(Finite(b) && b.settled);
	CHECK(raised > 40.0f);
	CHECK(b.pos[P_PELVIS].z < 16.0f);
	CHECK(late < 20.0f);
}

// the same, as the game has it: the body lay after its own death animation (Release) or was first seen lying, so the animation that
// starts again is a dance (Dance): it moves the body by its motion, it never stands it up into its pose
static void Danced(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	Posed(s, About(Vec(0, 1, 0), -1.5708f, Vec(0, 0, 38)), Vec(0, 0, -31), bones);
	const V3 origin = Vec(0, 0, 36);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	for (int i = 0; i < 600 && !b.settled; i++)
		Step(b, r, STEP, origin, World);
	V3 lay[P_N];
	memcpy(lay, b.pos, sizeof(lay));
	b.dance = true;
	float off, before, after;
	g_gap = g_stretch = 0.0f;
	PlayAnim(b, s, r, 0.0f, 0.6f, 0.5f, origin, off, before, after);
	printf("danced: as it danced the trunk was %.1f%% out of its shape and a bone drawn %.2f off its parent at most\n", g_stretch * 100.0f, g_gap);
	CHECK(g_stretch < 0.05f); // a dance holds no point to the animation's pose: the trunk keeps its own shape (it drifted 80% apart)
	CHECK(g_gap < 0.05f);     // and the head stays on the neck (it was drawn 8 off it)
	float moved = 0;
	for (int i = 0; i < P_N; i++)
		moved = fmaxf(moved, Len(Sub(b.pos[i], lay[i])));
	const float raised = b.pos[P_NECK].z;
	for (int i = 0; i < 900 && !b.settled; i++)
		Step(b, r, STEP, origin, World);
	printf("danced: a point moved %.1f with the dance, the neck at z %.1f (led fully it rises over 40); it lay again after %.2f s\n", moved, raised, b.time);
	CHECK(Finite(b) && b.settled);
	CHECK(moved > 1.0f && raised < 30.0f);
	CHECK(b.pos[P_PELVIS].z < 16.0f && PastLimits(b) < 0.05f && Stretched(b) < 0.02f);
}

// the body falls forward into a wall as its death animation leads it: the wall holds what strikes it and the rest goes on with the
// animation, and as it is drawn it holds together (no neck drawn stretched)
static void LedIntoWall(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	V3 pts[P_N];
	const V3 origin = Vec(0, 0, 36);
	AnimAt(s, r, 0.0f, -0.8f, 0.9f, 0.0f, pts, bones);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	g_wall = 25.0f;
	float off, before, after;
	g_gap = 0.0f;
	PlayAnim(b, s, r, 0.0f, -0.8f, 0.9f, origin, off, before, after);
	printf("wall: led into a wall, a point was held %.1f from the animation; a bone drawn %.2f off its parent at most\n", off, g_gap);
	CHECK(Finite(b) && off > 10.0f); // the wall held the head
	CHECK(g_gap < 0.05f);            // and it stays on the neck as it is drawn (it was 3.6 off)
	g_wall = 1e9f;
}

// the animation starts again half way through (a new normal_die while dying): the body is led back by it at once, then to its end
static void Restarted(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	V3 pts[P_N];
	const V3 origin = Vec(0, 0, 36);
	AnimAt(s, r, 0.0f, 0.8f, 0.9f, 0.0f, pts, bones);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	Lead(b);
	const float frame = 0.01f;
	float clock = 0, off = 0, halfway = 0;
	for (int part = 0; part < 2; part++)
		for (float t = 0; t <= (part == 0 ? 0.45f : 0.9f) + 1e-4f; t += frame, clock += frame)
		{
			AnimAt(s, r, 0.0f, 0.8f, 0.9f, t, pts, bones);
			SetTarget(b, pts, clock);
			Step(b, r, frame, origin, World);
			if (part == 0)
				halfway = b.pos[P_NECK].z;
			else if (t > 0.1f)
				for (int i = 0; i < P_N; i++)
					off = fmaxf(off, Len(Sub(b.pos[i], pts[i])));
		}
	Release(b, origin);
	for (int i = 0; i < 900 && !b.settled; i++)
		Step(b, r, STEP, origin, World);
	printf("restarted: half way the neck was at z %.1f; after the restart a point was %.2f from the animation at most; at rest after %.2f s\n", halfway,
		off, b.time);
	CHECK(off < 4.0f);
	CHECK(Finite(b) && b.settled && b.pos[P_PELVIS].z < 16.0f);
}

// the same with an arm and a leg cut off: nothing flies apart, it comes to rest and does not spin
static void LedCut(const Skel& s, const Rig& r)
{
	Mat bones[h9gore::MAXBONES];
	V3 pts[P_N];
	const V3 origin = Vec(0, 0, 36);
	AnimAt(s, r, 0.0f, 0.8f, 0.9f, 0.0f, pts, bones);
	Body b;
	Seed(b, r, bones, NB, nullptr, origin, World);
	Cut(b, h9gore::PART_ARML, h9gore::LEVEL_NEAR);
	Cut(b, h9gore::PART_LEGR, h9gore::LEVEL_FAR);
	float off, before, after;
	PlayAnim(b, s, r, 0.0f, 0.8f, 0.9f, origin, off, before, after);
	float last = Facing(b), late = 0;
	for (int i = 0; i < 900 && !b.settled; i++)
	{
		Step(b, r, STEP, origin, World);
		const float now = Facing(b);
		if (b.time > 1.5f)
			late = fmaxf(late, TurnedBy(last, now) / STEP * 57.2958f);
		last = now;
	}
	printf("led cut: %.2f from the animation at most, at rest after %.2f s, turning %.1f degrees a second at most after 1.5 s\n", off, b.time, late);
	CHECK(Finite(b) && b.settled);
	CHECK(off < 4.0f);
	CHECK(late < 20.0f);
	CHECK(Stretched(b) < 0.02f);
}

// ---- model files -------------------------------------------------------------------------------------------------------------------------

static bool ReadWhole(const std::string& path, std::vector<unsigned char>& out)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (f == nullptr)
		return false;
	fseek(f, 0, SEEK_END);
	const long len = ftell(f);
	fseek(f, 0, SEEK_SET);
	out.resize(len > 0 ? len : 0);
	const bool ok = len > 0 && fread(out.data(), 1, len, f) == (size_t)len;
	fclose(f);
	return ok;
}

static int Models(int argc, char** argv)
{
	std::vector<std::string> files;
	for (int i = 2; i < argc; i++)
	{
		std::error_code ec;
		if (std::filesystem::is_directory(argv[i], ec))
		{
			for (auto& e : std::filesystem::recursive_directory_iterator(argv[i], ec))
			{
				std::string p = e.path().string(), low = p;
				std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return (char)tolower(c); });
				if (low.size() > 4 && low.compare(low.size() - 4, 4, ".mdl") == 0 && low.find("t.mdl", low.size() - 5) == std::string::npos)
					files.push_back(p);
			}
		}
		else
			files.push_back(argv[i]);
	}
	std::sort(files.begin(), files.end());
	int ok = 0, all = 0;
	for (const std::string& f : files)
	{
		std::vector<unsigned char> data;
		if (!ReadWhole(f, data) || data.size() < 4 || memcmp(data.data(), "IDST", 4) != 0)
			continue;
		all++;
		std::unique_ptr<Skel> s(new Skel);
		Rig r;
		if (!h9gore::BuildSkel(data.data(), (int)data.size(), *s) || !BuildRig(*s, r))
		{
			printf("  none  %s\n", f.c_str());
			continue;
		}
		// its rest pose, standing on the floor, falls
		float low = 1e9f;
		for (int i = 0; i < s->numbones; i++)
			low = fminf(low, s->rest[i].m[2][3]);
		Mat bones[h9gore::MAXBONES];
		Posed(*s, About(Vec(0, 0, 1), 0, Vec(0, 0, 0)), Vec(0, 0, 2.0f - low), bones);
		std::unique_ptr<Body> b(new Body);
		const V3 origin = Vec(bones[s->pelvis].m[0][3], bones[s->pelvis].m[1][3], s->height * 0.5f);
		Seed(*b, r, bones, s->numbones, nullptr, origin, World);
		Push(*b, b->pos[P_NECK], Vec(-120, 20, 0), 30);
		float last = Facing(*b), turning = 0;
		for (int i = 0; i < 900 && !b->settled; i++)
		{
			Step(*b, r, STEP, origin, World);
			const float now = Facing(*b);
			if (b->time > 1.5f) // how fast it turns on the spot once it has fallen (degrees a second)
				turning = fmaxf(turning, TurnedBy(last, now) / STEP * 57.2958f);
			last = now;
		}
		const bool fine = Finite(*b) && b->settled && Stretched(*b) < 0.03f && PastLimits(*b) < 0.1f && turning < 30.0f;
		ok += fine ? 1 : 0;
		printf("  %s  %s  (%d bones, %.0f high, %s; at rest after %.2f s, stretched %.1f%%, past limits %.3f, turning %.1f deg/s)\n", fine ? "fine" : "BAD ",
			f.c_str(), s->numbones, s->height, r.forward > 0 ? "left as it says" : "left the other way", b->time, Stretched(*b) * 100.0f, PastLimits(*b), turning);
	}
	printf("%d of %d model files carry a ragdoll\n", ok, all);
	return 0;
}

int main(int argc, char** argv)
{
	if (argc >= 2 && strcmp(argv[1], "models") == 0)
		return Models(argc, argv);
	Skel s;
	MakeSkel(s);
	Rig r;
	BuildRig(s, r);
	TheRig(s, r);
	TheStart(s, r);
	Falls(s, r);
	Leash(s, r);
	Shaken(s, r);
	Flies(s, r);
	Cuts(s, r);
	LiesStill(s, r);
	NoSpin(s, r);
	StepsCap(s, r);
	Smooth(s, r);
	Limp(s, r);
	Hits(s, r);
	Led(s, r);
	LedAgain(s, r);
	Danced(s, r);
	LedIntoWall(s, r);
	Restarted(s, r);
	LedCut(s, r);
	Mismatch(s, r);
	ViewBox();
	printf("%d of %d checks passed\n", g_checked - g_failed, g_checked);
	return g_failed;
}
