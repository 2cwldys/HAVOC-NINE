// H9: the first-person body's legs put on the view model's kick (h9_body.cpp, h9_body_retarget.h)
//
// Plain vector and matrix arithmetic, no engine types, so it can be tested on its own (tests/body_retarget_test.cpp).
// Everything is in the view's space: x forward, y left, z up, origin at the eyes; a rotation is a bone's axes as columns.
//
// H9Rt_Solve poses a player model's hips and legs from a view model's legs (v_melee's, which hang under a body: a bone
// with two children that each run down a chain of three bones: thigh, calf, foot):
// - the hips are put where the view model's hips are, turned as its hips are (its hip axis, the direction up to its
//   body bone);
// - each leg is reached for the view model's foot: the player's own bone lengths, the hip joint on the player's hips,
//   the knee on the side the view model's knee is, the reach scaled by the ratio of the legs' lengths so a leg the view
//   model holds straight is straight;
// - each bone's rotation is made from where it points and which way the knee bends (a frame of two directions) taken
//   against the same frame in the player's rest pose, so the bone keeps its own twist;
// - the foot keeps the view model's ankle: how it has turned from its idle pose against its calf is carried over.
// Bones under the hips that are not the three of a leg (the spine, the toes) are put on them with the local transforms
// they have in the pose the body is drawn in.
#pragma once

#include <math.h>

struct H9V3
{
	float x, y, z;
};

struct H9M3
{
	float m[3][3]; // m[row][column]
};

static inline H9V3 H9v(float x, float y, float z)
{
	H9V3 r = {x, y, z};
	return r;
}
static inline H9V3 H9add(H9V3 a, H9V3 b) { return H9v(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline H9V3 H9sub(H9V3 a, H9V3 b) { return H9v(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline H9V3 H9mul(H9V3 a, float s) { return H9v(a.x * s, a.y * s, a.z * s); }
static inline float H9dot(H9V3 a, H9V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline H9V3 H9cross(H9V3 a, H9V3 b) { return H9v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float H9len(H9V3 a) { return sqrtf(H9dot(a, a)); }
static inline H9V3 H9unit(H9V3 a)
{
	const float l = H9len(a);
	return l > 1e-9f ? H9mul(a, 1.0f / l) : a;
}

static inline H9V3 H9col(const H9M3& a, int c) { return H9v(a.m[0][c], a.m[1][c], a.m[2][c]); }

static inline H9M3 H9mat(H9V3 c0, H9V3 c1, H9V3 c2)
{
	H9M3 r;
	r.m[0][0] = c0.x; r.m[1][0] = c0.y; r.m[2][0] = c0.z;
	r.m[0][1] = c1.x; r.m[1][1] = c1.y; r.m[2][1] = c1.z;
	r.m[0][2] = c2.x; r.m[1][2] = c2.y; r.m[2][2] = c2.z;
	return r;
}

static inline H9M3 H9mulMM(const H9M3& a, const H9M3& b) // a * b
{
	H9M3 r;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
	return r;
}

static inline H9M3 H9mulTM(const H9M3& a, const H9M3& b) // a^T * b
{
	H9M3 r;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			r.m[i][j] = a.m[0][i] * b.m[0][j] + a.m[1][i] * b.m[1][j] + a.m[2][i] * b.m[2][j];
	return r;
}

static inline H9M3 H9mulMT(const H9M3& a, const H9M3& b) // a * b^T
{
	H9M3 r;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			r.m[i][j] = a.m[i][0] * b.m[j][0] + a.m[i][1] * b.m[j][1] + a.m[i][2] * b.m[j][2];
	return r;
}

static inline H9V3 H9mulMV(const H9M3& a, H9V3 v) // a * v
{
	return H9v(a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z, a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z,
		a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z);
}

static inline H9V3 H9mulTV(const H9M3& a, H9V3 v) // a^T * v
{
	return H9v(a.m[0][0] * v.x + a.m[1][0] * v.y + a.m[2][0] * v.z, a.m[0][1] * v.x + a.m[1][1] * v.y + a.m[2][1] * v.z,
		a.m[0][2] * v.x + a.m[1][2] * v.y + a.m[2][2] * v.z);
}

// a frame from a direction p and a second direction h: p, h made square to p, and their cross product, as columns
static inline H9M3 H9frame(H9V3 p, H9V3 h)
{
	const H9V3 e1 = H9unit(p);
	H9V3 e2 = H9sub(h, H9mul(e1, H9dot(h, e1)));
	if (H9len(e2) < 1e-6f)
	{
		const H9V3 alt = fabsf(e1.y) < 0.9f ? H9v(0, 1, 0) : H9v(1, 0, 0);
		e2 = H9sub(alt, H9mul(e1, H9dot(alt, e1)));
	}
	e2 = H9unit(e2);
	return H9mat(e1, e2, H9cross(e1, e2));
}

#define H9RT_MAXBONES 128

// the view model's legs this frame (view space) and from its idle pose
struct H9RtVm
{
	H9V3 fork;      // its hips
	H9V3 body;      // the bone over them, the direction up
	bool hasBody;
	H9V3 pos[2][3]; // left leg, right leg: thigh, calf, foot joints
	H9M3 foot[2];   // the feet's rotations
	H9V3 idleKnee[2], idleAnkle[2];
	H9M3 idleFoot[2];
};

// the player model: bones with their parents (a parent has a lower index), the rest pose's world transforms (its own
// space: the pose is turned a quarter from the way the model animates, so its left is not y), the hips (pelvis), the
// first bone of the spine, and the legs left then right; restLeft is the rest pose's left (left thigh minus right)
struct H9RtPlayer
{
	H9V3 restLeft;
	int n;
	int parent[H9RT_MAXBONES];
	H9M3 restR[H9RT_MAXBONES];
	H9V3 restP[H9RT_MAXBONES];
	int pelvis, spine0;
	int leg[2][3];
};

// curR/curP: the pose the body is in now, in the view's space; outR/outP: every bone under the hips set (done[i]); the
// others are left as they were. With sweep the legs are not reached for the view model's feet: they keep the pose
// the body is in (its own sequence's, a crouch kick's) against the hips, which are put as above.
static inline void H9Rt_Solve(const H9RtPlayer& pl, const H9RtVm& vm, const H9M3* curR, const H9V3* curP, H9M3* outR,
	H9V3* outP, bool* done, bool sweep)
{
	const H9V3 LEFT = H9v(0, 1, 0);
	H9M3 locR[H9RT_MAXBONES];
	H9V3 locP[H9RT_MAXBONES];
	H9M3 legR[H9RT_MAXBONES];
	bool isLeg[H9RT_MAXBONES];
	bool inSub[H9RT_MAXBONES];
	int i;

	for (i = 0; i < pl.n; i++)
	{
		const int p = pl.parent[i];
		isLeg[i] = false;
		inSub[i] = false;
		done[i] = false;
		if (p >= 0)
		{
			locR[i] = H9mulTM(curR[p], curR[i]);
			locP[i] = H9mulTV(curR[p], H9sub(curP[i], curP[p]));
		}
		else
		{
			locR[i] = curR[i];
			locP[i] = curP[i];
		}
	}

	// the hips: where the view model's are, turned as they are
	const H9V3 upT = vm.hasBody ? H9unit(H9sub(vm.body, vm.fork)) : H9v(0, 0, 1);
	const H9V3 leftT = H9unit(H9sub(vm.pos[0][0], vm.pos[1][0]));
	const H9M3 Ct = H9frame(leftT, upT);
	const H9V3 upR = H9unit(H9sub(pl.restP[pl.spine0], pl.restP[pl.pelvis]));
	const H9V3 leftR = H9unit(H9sub(pl.restP[pl.leg[0][0]], pl.restP[pl.leg[1][0]]));
	const H9M3 Cr = H9frame(leftR, upR);
	const H9M3 pelvisR = H9mulMM(H9mulMT(Ct, Cr), pl.restR[pl.pelvis]);

	// the legs
	for (int L = 0; L < 2; L++)
	{
		if (sweep)
			break;
		const int b0 = pl.leg[L][0], b1 = pl.leg[L][1], b2 = pl.leg[L][2];
		const H9V3 T = vm.pos[L][0], K = vm.pos[L][1], A = vm.pos[L][2];
		const H9V3 hip = H9add(vm.fork, H9mulMV(pelvisR, locP[b0]));
		const float l1 = H9len(locP[b1]), l2 = H9len(locP[b2]);
		const float vmLength = H9len(H9sub(K, T)) + H9len(H9sub(A, K));
		const float ratio = vmLength > 1e-3f ? (l1 + l2) / vmLength : 1.0f;
		const H9V3 to = H9sub(A, hip);
		const float d = H9len(to) * ratio;
		const H9V3 dirT = H9unit(to);
		float dd = d;
		const float lo = fabsf(l1 - l2) + 0.5f, hi = l1 + l2 - 0.01f;
		if (dd < lo)
			dd = lo;
		if (dd > hi)
			dd = hi;
		const float a = (l1 * l1 - l2 * l2 + dd * dd) / (2.0f * dd);
		const float hgt = sqrtf(l1 * l1 - a * a > 0.0f ? l1 * l1 - a * a : 0.0f);
		H9V3 pole = H9sub(H9sub(K, hip), H9mul(dirT, H9dot(H9sub(K, hip), dirT)));
		if (H9len(pole) < 1e-3f)
			pole = H9sub(H9v(1, 0, 0), H9mul(dirT, dirT.x));
		pole = H9unit(pole);
		const H9V3 knee = H9add(H9add(hip, H9mul(dirT, a)), H9mul(pole, hgt));
		const H9V3 foot = H9add(hip, H9mul(dirT, dd));
		const H9V3 d1 = H9unit(H9sub(knee, hip)), d2 = H9unit(H9sub(foot, knee));
		const H9V3 cr = H9cross(d1, d2);
		const H9V3 h = H9len(cr) > 0.15f ? H9unit(cr) : LEFT;

		const H9V3 pr1 = H9unit(H9sub(pl.restP[b1], pl.restP[b0]));
		const H9V3 pr2 = H9unit(H9sub(pl.restP[b2], pl.restP[b1]));
		const H9M3 Cr1 = H9frame(pr1, pl.restLeft), Cr2 = H9frame(pr2, pl.restLeft);
		const H9M3 Ct1 = H9frame(d1, h), Ct2 = H9frame(d2, h);
		legR[b0] = H9mulMM(H9mulMT(Ct1, Cr1), pl.restR[b0]);
		legR[b1] = H9mulMM(H9mulMT(Ct2, Cr2), pl.restR[b1]);

		// the foot: the view model's ankle, turned from its idle pose against its calf, on the player's calf
		const H9V3 vd1 = H9unit(H9sub(K, T)), vd2 = H9unit(H9sub(A, K));
		const H9V3 vcr = H9cross(vd1, vd2);
		const H9V3 vh = H9len(vcr) > 0.15f ? H9unit(vcr) : LEFT;
		const H9M3 CvRef = H9frame(H9unit(H9sub(vm.idleAnkle[L], vm.idleKnee[L])), LEFT);
		const H9M3 aRef = H9mulTM(CvRef, vm.idleFoot[L]);
		const H9M3 CvNow = H9frame(vd2, vh);
		const H9M3 aNow = H9mulTM(CvNow, vm.foot[L]);
		const H9M3 delta = H9mulMT(aNow, aRef);
		const H9M3 aPlayerRef = H9mulTM(Cr2, pl.restR[b2]);
		legR[b2] = H9mulMM(Ct2, H9mulMM(delta, aPlayerRef));
		isLeg[b0] = isLeg[b1] = isLeg[b2] = true;
	}

	// everything under the hips
	for (i = 0; i < pl.n; i++)
	{
		const int p = pl.parent[i];
		if (i == pl.pelvis)
		{
			outR[i] = pelvisR;
			outP[i] = vm.fork;
			inSub[i] = true;
			continue;
		}
		if (p < 0 || !inSub[p])
			continue;
		inSub[i] = true;
		outP[i] = H9add(outP[p], H9mulMV(outR[p], locP[i]));
		outR[i] = isLeg[i] ? legR[i] : H9mulMM(outR[p], locR[i]);
	}
	for (i = 0; i < pl.n; i++)
		done[i] = inSub[i];
}
