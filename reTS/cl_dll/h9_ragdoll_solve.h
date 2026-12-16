// H9 ragdolls: a dead body that falls, slumps and comes to rest as a body does, without the engine. h9_ragdoll.cpp has the engine's
// side (when a body starts, its trace, where it is drawn); cl_dll/tests/ragdoll_test.cpp tests it on its own.
//
// A body is sixteen points on its skeleton, found by the skeleton's shape (h9gore::Skel, dlls/h9_gore_parts.h): the pelvis, a bone of
// the spine, the neck, the middle of the head, and each side's shoulder, elbow, wrist, hip, knee and ankle. They move as points with a
// weight of their own (Verlet: where a point was and where it is are its speed), in steps of a fixed length, so the same start comes to
// the same rest on any machine at any frame rate. In every step:
//   the bones    a limb's points and the head's keep their distances (the bones' lengths);
//   the trunk    the hips, the pelvis and the spine keep their shape, and so do the spine, the neck and the shoulders: each turns as a
//                whole, its frame made from two directions (up the trunk, and across it from the right side to the left). Between the
//                two the chest turns at most SPINE_TURN from how it was against the pelvis at the start;
//   the joints   the head, an upper arm and a thigh stay in a cone round the way they pointed at the start, against the trunk; an elbow
//                and a knee bend about their axis at the start, one way only, from straight to BEND_MOST;
//   the entity   the trunk is drawn towards the entity it is drawn on (the server's body: searched and looted where it lies), so that
//                the pelvis stays within LEASH across the ground of where it began against it, and from LEASH_DOWN under its origin to
//                LEASH_UP over it. Only the trunk is drawn: arms, legs and head hang on it and swing as it is pulled;
//   the world    every point is traced from where it was to where it is going before the rest is worked out, and kept its radius
//                off what it strikes while it is; traced again if the rest moved it off its way; and rubs on what it lies on;
//   the turning  the body's turning on the spot (about the upright) dies away (ANG_DAMP, more for each point that lies on something),
//                so a body that lies does not turn round and a hit does not set it spinning.
// What the bones, the joints and the world put right gives a point no more speed than it had (MORE_SPEED at most besides, none after
// SETTLE seconds). Once no point has gone STILL_MOVE in STILL_STEPS steps (a point that only shakes in place does not count) it lies as it
// is and costs nothing; after SETTLE seconds its speed dies fast (SETTLE_DAMP), so it
// comes to rest soon, and after LAST seconds it lies as it is wherever it is. A point cut off (Cut) moves no more, and the bones
// that hung on it go with the piece above.
//
// The death animation leads while it plays (Lead, SetTarget): every step each point is drawn LEAD of the way to where the animation has
// it (and given the animation's speed), the trunk's shape, the joints and the leash wait, the world and the bones' lengths do not: the
// body plays its animation, kept out of walls and floors, nudged by hits. When the animation is over (Release) the body takes over
// from the pose and the speeds the animation left it in: the joints' limits and the leash are taken from that pose, and the
// animation's hold fades out over LEAD_OUT seconds (the cones and the chest's turn widened as far as it left them, the elbows' and
// knees' bends and the trunk's shape from that pose). An animation that starts again (TS's bullet dance) after the body was released,
// or that jumps back while it plays, leads by its motion alone (Dance): every point is pushed along the way the animation moves it, up
// to the animation's speed (at most DANCE_MOST), DANCE of the way in a step; its pose never pulls the body, so the body stays limp and
// dances where it lies and never springs back into the animation's stiff pose; its trunk's shape, joints and leash hold all through.
//
// A frame steps a body at most MOST_STEPS times; time owed beyond that is dropped (a slow frame makes the body slower, never the next
// frame slower). It is drawn between its last two steps (Drawn), by how much of the next step the time owed already is.
//
// Every bone of the model goes with one piece of the body (the trunk's two halves, the head, the upper arms, forearms, thighs and
// calves) as it was against that piece at the start. A piece turns from its start by the least turn that points it where its points now
// are, against the piece above it, so a bone keeps the twist it had in the death pose; it is drawn hung at its joint on the piece above
// (Hang), so that no piece comes away from the one above it as it is drawn.
#pragma once

#include "../dlls/h9_gore_parts.h"

namespace h9rag
{
using h9gore::About;
using h9gore::Add;
using h9gore::AnyAcross;
using h9gore::Apply;
using h9gore::Col;
using h9gore::Concat;
using h9gore::Cross;
using h9gore::Dot;
using h9gore::Inverse;
using h9gore::Len;
using h9gore::Mat;
using h9gore::Mul;
using h9gore::Skel;
using h9gore::Sub;
using h9gore::Turn;
using h9gore::Unit;
using h9gore::V3;
using h9gore::Vec;

const float STEP = 1.0f / 60.0f;
const float GRAVITY = 800.0f;
const float SETTLE = 4.0f;                                // seconds of falling, then it slows down
const float SETTLE_DAMP = 0.9f;                           // what is left of the speed every step after that
const float LAST = 12.0f;                                 // seconds, then it lies as it is
const float LEASH = 28.0f, LEASH_UP = 24.0f, LEASH_DOWN = 72.0f;
const float DAMP = 0.985f;                                // of the speed, every step: 0.4 of it is left after a second
const float FRICTION = 0.8f;                              // a point that lies on something loses as much of its speed along it as
                                                          // it was pushed out of it in the step, times this
const float MOST_SPEED = 1200.0f;
const float SPINE_TURN = 0.6109f;                         // 35 degrees
const float HEAD_CONE = 0.7854f;                          // 45
const float ARM_CONE = 1.5708f;                           // 90
const float THIGH_CONE = 1.0472f;                         // 60
const float BEND_MOST = 2.618f;                           // 150
const float JOINT_GIVE = 0.5f;                            // of what a joint is out of its limits, put right in each pass
const float MORE_SPEED = 12.0f;                           // a point ends a step no faster than it began it, or than this, and what it fell
const float ANG_DAMP = 0.02f;                             // of the turning as a whole, taken off every step
const float ANG_DAMP_LYING = 0.2f;                        // and besides, times the share of the points that lie on something
const int MOST_STEPS = 3;                                 // a frame's at most
const float LEAD = 0.85f;                                 // of the way to the animation's pose, every step, while it plays
const float LEAD_IN = 0.1f, LEAD_OUT = 0.2f;              // seconds for the animation to take the lead, and to give it up
const float DANCE = 0.5f, DANCE_MOST = 160.0f;             // a dance's push: of the way to the animation's speed in a step, and its most
const float TARGET_AHEAD = 0.1f;                          // the animation's pose is carried on at its speed for at most this long
const int ITERATIONS = 8;
const int STILL_STEPS = 30;                               // a body lies still when no point has gone STILL_MOVE in this many steps
const float STILL_MOVE = 3.0f;
const float HIT_MOST = 220.0f;                            // the most speed a hit on a body gives the point it hits (h9_ragdoll.cpp)
const float DEATH_MOST = 400.0f;                          // and a killing blow

enum Point
{
	P_PELVIS = 0,
	P_SPINE,
	P_NECK,
	P_HEAD,
	P_SHOULDER_L,
	P_SHOULDER_R,
	P_ELBOW_L,
	P_ELBOW_R,
	P_WRIST_L,
	P_WRIST_R,
	P_HIP_L,
	P_HIP_R,
	P_KNEE_L,
	P_KNEE_R,
	P_ANKLE_L,
	P_ANKLE_R,
	P_N
};

enum Piece
{
	S_PELVIS = 0, // the hips, the pelvis and the spine; with every bone no other piece has
	S_CHEST,      // the spine, the neck and the shoulders
	S_HEAD,
	S_UPPERARM_L,
	S_UPPERARM_R,
	S_FOREARM_L,
	S_FOREARM_R,
	S_THIGH_L,
	S_THIGH_R,
	S_CALF_L,
	S_CALF_R,
	S_N
};

// a piece under another: the piece above, and the two points its way runs between
struct PieceOf
{
	signed char up, a, b;
};
static const PieceOf PIECES[S_N] = {{-1, P_PELVIS, P_SPINE}, {-1, P_SPINE, P_NECK}, {S_CHEST, P_NECK, P_HEAD}, {S_CHEST, P_SHOULDER_L, P_ELBOW_L},
	{S_CHEST, P_SHOULDER_R, P_ELBOW_R}, {S_UPPERARM_L, P_ELBOW_L, P_WRIST_L}, {S_UPPERARM_R, P_ELBOW_R, P_WRIST_R}, {S_PELVIS, P_HIP_L, P_KNEE_L},
	{S_PELVIS, P_HIP_R, P_KNEE_R}, {S_THIGH_L, P_KNEE_L, P_ANKLE_L}, {S_THIGH_R, P_KNEE_R, P_ANKLE_R}};

const int LINK_N = 9;
static const signed char LINKS[LINK_N][2] = {{P_NECK, P_HEAD}, {P_SHOULDER_L, P_ELBOW_L}, {P_ELBOW_L, P_WRIST_L}, {P_SHOULDER_R, P_ELBOW_R},
	{P_ELBOW_R, P_WRIST_R}, {P_HIP_L, P_KNEE_L}, {P_KNEE_L, P_ANKLE_L}, {P_HIP_R, P_KNEE_R}, {P_KNEE_R, P_ANKLE_R}};

static const signed char LOWER[4] = {P_PELVIS, P_HIP_L, P_HIP_R, P_SPINE};
static const signed char UPPER[4] = {P_SPINE, P_NECK, P_SHOULDER_L, P_SHOULDER_R};
// what turns with the chest when the spine has turned too far, and what goes the other way
static const signed char ABOVE_SPINE[9] = {P_NECK, P_HEAD, P_SHOULDER_L, P_SHOULDER_R, P_ELBOW_L, P_ELBOW_R, P_WRIST_L, P_WRIST_R, -1};
static const signed char BELOW_SPINE[8] = {P_PELVIS, P_HIP_L, P_HIP_R, P_KNEE_L, P_KNEE_R, P_ANKLE_L, P_ANKLE_R, -1};
static const signed char LOWER_N[5] = {P_PELVIS, P_HIP_L, P_HIP_R, P_SPINE, -1};
static const signed char UPPER_N[5] = {P_SPINE, P_NECK, P_SHOULDER_L, P_SHOULDER_R, -1};
// what the entity draws: the trunk
static const signed char TRUNK[8] = {P_PELVIS, P_SPINE, P_HIP_L, P_HIP_R, P_NECK, P_SHOULDER_L, P_SHOULDER_R, -1};

// What a model's skeleton gives a body: the bone each point is on and where on it, and the piece each bone goes with
struct Rig
{
	bool ok;
	int numbones;
	float height;
	short bone[P_N];    // -1: the model has none (a head)
	V3 offset[P_N];     // in that bone's space
	float radius[P_N];
	float weight[P_N];  // one over the point's mass
	signed char piece[h9gore::MAXBONES];
	float forward;      // 1, or -1 where the model's left and right are the other way round
};

struct Body
{
	int numbones;
	V3 pos[P_N], old[P_N];
	V3 prev[P_N];       // where the points were before the last step: the body is drawn between the two
	bool on[P_N];       // false: cut off, or none on the model
	bool touch[P_N];    // it strikes or lies on something in this step: a point on it and its normal
	V3 groundAt[P_N], groundN[P_N];
	float length[LINK_N];
	V3 lower[4], upper[4]; // the trunk's two halves: their points about their middle (by weight), in their frames at the start
	Mat lowerTurn, upperTurn; // and how each half is turned from then
	Mat start[S_N];     // every piece at the start
	V3 axis[S_N];       // a piece's way at the start, in the frame of the piece above it
	V3 limitAxis[S_N];  // the middle of a head's, an upper arm's or a thigh's cone, in the same frame (the start's)
	float coneMost[S_N]; // and how wide the cone is: HEAD_CONE, ARM_CONE, THIGH_CONE, or wider where a death animation left the limb
	float spineMost;    // how far the chest may turn from the start against the pelvis: SPINE_TURN, or more after an animation
	V3 hinge[S_N];      // a forearm's or a calf's: the elbow's or the knee's axis, in the upper arm's or the thigh's frame
	float bend[S_N];    // and how far it was bent at the start
	Mat spine;          // the chest against the pelvis at the start
	V3 leash;           // the pelvis against the entity's origin at the start, across the ground
	Mat rel[h9gore::MAXBONES]; // every bone in its piece's frame
	float owed, time;
	int still;          // steps since the points were where they are in rest
	V3 rest[P_N];
	bool settled;
	// the death animation: its pose (points), how fast they moved, and how long ago it was told; whether it plays, and its hold now
	V3 target[P_N], targetVel[P_N];
	float targetTime, targetAge;
	bool hasTarget, playing;
	bool rebase; // the joints' limits are to be taken from the pose at the next step (Release)
	bool dance;  // an animation that leads now leads by its motion alone (Dance)
	float lead;
};

inline V3 Mid(V3 a, V3 b) { return Mul(Add(a, b), 0.5f); }
inline V3 Back(const Mat& m, V3 v) { return Vec(Dot(Col(m, 0), v), Dot(Col(m, 1), v), Dot(Col(m, 2), v)); } // into the frame's space
inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

inline Mat Columns(V3 a, V3 b, V3 c, V3 at)
{
	Mat o = {{{a.x, b.x, c.x, at.x}, {a.y, b.y, c.y, at.y}, {a.z, b.z, c.z, at.z}}};
	return o;
}

inline Mat Turning(const Mat& m)
{
	Mat o = m;
	o.m[0][3] = o.m[1][3] = o.m[2][3] = 0;
	return o;
}

// a frame from a direction p and a second direction h: p, h made square to p, and their cross product, as columns
inline Mat Frame(V3 p, V3 h, V3 at)
{
	const V3 e1 = Unit(p);
	V3 e2 = Sub(h, Mul(e1, Dot(h, e1)));
	if (Len(e2) < 1e-4f)
	{
		const V3 alt = fabsf(e1.y) < 0.9f ? Vec(0, 1, 0) : Vec(1, 0, 0);
		e2 = Sub(alt, Mul(e1, Dot(alt, e1)));
	}
	e2 = Unit(e2);
	return Columns(e1, e2, Cross(e1, e2), at);
}

// the least turn that takes the unit direction a to the unit direction b
inline Mat LeastTurn(V3 a, V3 b)
{
	const V3 v = Cross(a, b);
	const float c = Dot(a, b);
	if (c < -0.9999f)
		return About(AnyAcross(a), 3.14159265f, Vec(0, 0, 0));
	const float k = 1.0f / (1.0f + c);
	Mat o = {{{c + k * v.x * v.x, k * v.x * v.y - v.z, k * v.x * v.z + v.y, 0}, {k * v.x * v.y + v.z, c + k * v.y * v.y, k * v.y * v.z - v.x, 0},
		{k * v.x * v.z - v.y, k * v.y * v.z + v.x, c + k * v.z * v.z, 0}}};
	return o;
}

// how far a turn turns (radians), and about what
inline float AngleOf(const Mat& d, V3& axis)
{
	const float c = Clamp((d.m[0][0] + d.m[1][1] + d.m[2][2] - 1.0f) * 0.5f, -1.0f, 1.0f);
	axis = Vec(d.m[2][1] - d.m[1][2], d.m[0][2] - d.m[2][0], d.m[1][0] - d.m[0][1]);
	const float l = Len(axis);
	axis = l > 1e-6f ? Mul(axis, 1.0f / l) : Vec(0, 0, 1);
	return acosf(c);
}

inline Mat LowerFrame(const V3* p) { return Frame(Sub(p[P_SPINE], Mid(p[P_HIP_L], p[P_HIP_R])), Sub(p[P_HIP_L], p[P_HIP_R]), p[P_PELVIS]); }
inline Mat UpperFrame(const V3* p)
{
	return Frame(Sub(Mid(p[P_SHOULDER_L], p[P_SHOULDER_R]), p[P_SPINE]), Sub(p[P_SHOULDER_L], p[P_SHOULDER_R]), p[P_SPINE]);
}

// the way a frame faces: the model's x, from up (its first column) and left (its second)
inline V3 Forward(const Mat& f, float sign) { return Mul(Cross(Col(f, 1), Col(f, 0)), sign); }

// ---- the rig ---------------------------------------------------------------------------------------------------------------------------

// false when the skeleton is not a human's: it needs a pelvis, a neck, two arms and two legs (a head it may lack)
inline bool BuildRig(const Skel& s, Rig& r)
{
	memset(&r, 0, sizeof(r));
	for (int i = 0; i < P_N; i++)
		r.bone[i] = -1;
	r.forward = 1.0f;
	const int n = s.numbones;
	if (n <= 0 || n > h9gore::MAXBONES || s.pelvis < 0 || s.neck < 0 || s.pelvis == s.neck || s.height <= 1.0f)
		return false;
	for (int p = h9gore::PART_ARML; p < h9gore::PART_N; p++)
		if (s.cut[p][h9gore::LEVEL_NEAR] < 0 || s.cut[p][h9gore::LEVEL_FAR] < 0)
			return false;
	r.numbones = n;
	r.height = s.height;

	int depth[h9gore::MAXBONES];
	for (int i = 0; i < n; i++)
		depth[i] = 1;
	for (int i = n - 1; i >= 0; i--)
		if (s.parent[i] >= 0)
			depth[s.parent[i]] = depth[s.parent[i]] > depth[i] + 1 ? depth[s.parent[i]] : depth[i] + 1;
	const auto deepest = [&](int b) {
		int best = -1;
		for (int k = b + 1; k < n; k++)
			if (s.parent[k] == b && (best < 0 || depth[k] > depth[best]))
				best = k;
		return best;
	};
	const auto origin = [&](int b) { return Col(s.rest[b], 3); };
	const auto place = [&](int pt, int bone, V3 where) {
		r.bone[pt] = (short)bone;
		r.offset[pt] = Apply(Inverse(s.rest[bone]), where);
	};
	const auto restOf = [&](int pt) { return Apply(s.rest[r.bone[pt]], r.offset[pt]); };

	place(P_PELVIS, s.pelvis, origin(s.pelvis));
	place(P_NECK, s.neck, origin(s.neck));

	// the spine: of the bones above the neck that are not above the pelvis, the one nearest half way up
	const float middle = 0.5f * (origin(s.pelvis).z + origin(s.neck).z);
	int spine = -1;
	for (int a = s.parent[s.neck]; a >= 0 && !s.Under(s.pelvis, a); a = s.parent[a])
		if (a != s.pelvis && (spine < 0 || fabsf(origin(a).z - middle) < fabsf(origin(spine).z - middle)))
			spine = a;
	if (spine >= 0)
		place(P_SPINE, spine, origin(spine));
	else
		place(P_SPINE, s.pelvis, Mid(origin(s.pelvis), origin(s.neck)));

	// the head: the middle of it, up the trunk from its bone (the bones under it may be a helmet's or a hat's, pointing anywhere)
	const int head = s.cut[h9gore::PART_HEAD][h9gore::LEVEL_NEAR];
	if (head >= 0)
		place(P_HEAD, head, Add(origin(head), Mul(Unit(Sub(origin(s.neck), origin(s.pelvis))), 0.06f * s.height)));

	// an arm or a leg: its two long bones' joints, and the end of the second (the bone under it, or as far again)
	const auto limb = [&](int part, int pNear, int pFar, int pEnd) {
		const int a = s.cut[part][h9gore::LEVEL_NEAR], b = s.cut[part][h9gore::LEVEL_FAR], c = deepest(b);
		place(pNear, a, origin(a));
		place(pFar, b, origin(b));
		if (c >= 0 && Len(Sub(origin(c), origin(b))) > 0.03f * s.height)
			place(pEnd, c, origin(c));
		else
			place(pEnd, b, Add(origin(b), Sub(origin(b), origin(a))));
	};
	limb(h9gore::PART_ARML, P_SHOULDER_L, P_ELBOW_L, P_WRIST_L);
	limb(h9gore::PART_ARMR, P_SHOULDER_R, P_ELBOW_R, P_WRIST_R);
	limb(h9gore::PART_LEGL, P_HIP_L, P_KNEE_L, P_ANKLE_L);
	limb(h9gore::PART_LEGR, P_HIP_R, P_KNEE_R, P_ANKLE_R);

	// each bone goes with the piece of the nearest bone above it (itself too) that begins a piece
	short root[S_N];
	for (int k = 0; k < S_N; k++)
		root[k] = -1;
	root[S_CHEST] = (short)(spine >= 0 ? spine : s.neck);
	root[S_HEAD] = (short)head;
	root[S_UPPERARM_L] = s.cut[h9gore::PART_ARML][h9gore::LEVEL_NEAR];
	root[S_UPPERARM_R] = s.cut[h9gore::PART_ARMR][h9gore::LEVEL_NEAR];
	root[S_FOREARM_L] = s.cut[h9gore::PART_ARML][h9gore::LEVEL_FAR];
	root[S_FOREARM_R] = s.cut[h9gore::PART_ARMR][h9gore::LEVEL_FAR];
	root[S_THIGH_L] = s.cut[h9gore::PART_LEGL][h9gore::LEVEL_NEAR];
	root[S_THIGH_R] = s.cut[h9gore::PART_LEGR][h9gore::LEVEL_NEAR];
	root[S_CALF_L] = s.cut[h9gore::PART_LEGL][h9gore::LEVEL_FAR];
	root[S_CALF_R] = s.cut[h9gore::PART_LEGR][h9gore::LEVEL_FAR];
	for (int i = 0; i < n; i++)
	{
		r.piece[i] = S_PELVIS;
		for (int a = i, found = -1; a >= 0 && found < 0; a = s.parent[a])
			for (int k = 1; k < S_N && found < 0; k++)
				if (root[k] == a)
					r.piece[i] = (signed char)(found = k);
	}

	// which way it faces: the toes point forward; with no toes the left is the model's own
	V3 toes = Vec(0, 0, 0);
	for (int pt = P_ANKLE_L; pt <= P_ANKLE_R; pt++)
	{
		const int foot = r.bone[pt], toe = Len(r.offset[pt]) < 0.01f ? deepest(foot) : -1;
		if (toe >= 0)
			toes = Add(toes, Sub(origin(toe), origin(foot)));
	}
	const V3 restUp = Sub(restOf(P_SPINE), Mid(restOf(P_HIP_L), restOf(P_HIP_R))), restLeft = Sub(restOf(P_HIP_L), restOf(P_HIP_R));
	if (Len(toes) > 0.5f && Dot(toes, Cross(restLeft, restUp)) < 0.0f)
		r.forward = -1.0f;

	static const float RADIUS[P_N] = {5.5f, 5.5f, 5, 5, 4.5f, 4.5f, 3, 3, 2.5f, 2.5f, 5, 5, 3.5f, 3.5f, 3, 3}; // a back lies flat
	static const float MASS[P_N] = {3, 3, 2, 1.5f, 1.5f, 1.5f, 1, 1, 0.6f, 0.6f, 1.5f, 1.5f, 1.2f, 1.2f, 0.8f, 0.8f};
	const float scale = Clamp(s.height / 72.0f, 0.5f, 2.5f);
	for (int i = 0; i < P_N; i++)
	{
		r.radius[i] = RADIUS[i] * scale;
		r.weight[i] = 1.0f / MASS[i];
	}
	r.ok = true;
	return true;
}

// where the points are on a model drawn with these bones
inline void Points(const Rig& r, const Mat* bones, V3* out)
{
	for (int i = 0; i < P_N; i++)
		out[i] = r.bone[i] >= 0 ? Apply(bones[r.bone[i]], r.offset[i]) : (i == P_HEAD && r.bone[P_NECK] >= 0 ? Apply(bones[r.bone[P_NECK]], r.offset[P_NECK]) : Vec(0, 0, 0));
}

// ---- the pieces ------------------------------------------------------------------------------------------------------------------------

// every piece's frame where the points are now
inline void Frames(const Body& b, const V3* p, Mat* f)
{
	f[S_PELVIS] = LowerFrame(p);
	f[S_CHEST] = UpperFrame(p);
	for (int k = S_HEAD; k < S_N; k++)
	{
		const PieceOf& d = PIECES[k];
		const Mat& up = f[d.up];
		if (!b.on[d.a] || !b.on[d.b])
		{
			f[k] = Concat(up, Concat(Inverse(b.start[d.up]), b.start[k]));
			continue;
		}
		f[k] = Concat(Turning(up), LeastTurn(b.axis[k], Unit(Back(up, Sub(p[d.b], p[d.a])))));
		f[k].m[0][3] = p[d.a].x, f[k].m[1][3] = p[d.a].y, f[k].m[2][3] = p[d.a].z;
	}
}

// The pieces as they are drawn: each hangs at its joint on the piece above as that one is drawn (the chest on the pelvis at the waist),
// turned to point where its own points are. The points stray from the trunk's shape a little where a wall holds one while the death
// animation leads (the trunk's shape waits then); a piece drawn from its own point would come away from the piece above it, and the
// mesh between them stretch (a long neck, a hip or a waist pulled out)
inline void Hang(const Body& b, const V3* p, Mat* f)
{
	const auto joint = [&](int up, int k) { return Apply(f[up], Apply(Inverse(b.start[up]), Col(b.start[k], 3))); };
	const V3 waist = joint(S_PELVIS, S_CHEST);
	f[S_CHEST].m[0][3] = waist.x, f[S_CHEST].m[1][3] = waist.y, f[S_CHEST].m[2][3] = waist.z;
	for (int k = S_HEAD; k < S_N; k++)
	{
		const PieceOf& d = PIECES[k];
		const Mat& up = f[d.up];
		if (!b.on[d.a] || !b.on[d.b])
		{
			f[k] = Concat(up, Concat(Inverse(b.start[d.up]), b.start[k]));
			continue;
		}
		const V3 at = joint(d.up, k), way = Sub(p[d.b], at);
		f[k] = Concat(Turning(up), LeastTurn(b.axis[k], Unit(Back(up, Len(way) > 1e-3f ? way : Sub(p[d.b], p[d.a])))));
		f[k].m[0][3] = at.x, f[k].m[1][3] = at.y, f[k].m[2][3] = at.z;
	}
}

// the signed bend of a forearm or a calf about the axis h, from the direction u of the bone above to d
inline float BendOf(V3 u, V3 d, V3 h) { return atan2f(Dot(Cross(u, d), h), Dot(u, d)); }

// the bones as the body has them now, in the world
inline void Pose(const Body& b, const Rig& r, Mat* bones)
{
	Mat f[S_N];
	Frames(b, b.pos, f);
	Hang(b, b.pos, f);
	for (int i = 0; i < b.numbones && i < r.numbones; i++)
		bones[i] = Concat(f[r.piece[i]], b.rel[i]);
}

// how far the body is drawn from where it was before its last step to where it is now: the share of the next step owed already
inline float DrawnShare(const Body& b) { return b.settled ? 1.0f : Clamp(b.owed / STEP, 0.0f, 1.0f); }

// the bones as the body is drawn now: between its last two steps
inline void Drawn(const Body& b, const Rig& r, Mat* bones)
{
	const float t = DrawnShare(b);
	V3 p[P_N];
	for (int i = 0; i < P_N; i++)
		p[i] = Add(b.prev[i], Mul(Sub(b.pos[i], b.prev[i]), t));
	Mat f[S_N];
	Frames(b, p, f);
	Hang(b, p, f);
	for (int i = 0; i < b.numbones && i < r.numbones; i++)
		bones[i] = Concat(f[r.piece[i]], b.rel[i]);
}

inline V3 Middle(const Body& b)
{
	V3 sum = Vec(0, 0, 0);
	int n = 0;
	for (int i = 0; i < P_N; i++)
		if (b.on[i])
		{
			sum = Add(sum, b.pos[i]);
			n++;
		}
	return n > 0 ? Mul(sum, 1.0f / n) : sum;
}

// the middle of a half of the trunk, by the points' weights
inline V3 HalfMiddle(const Body& b, const Rig& r, const signed char* idx)
{
	V3 c = Vec(0, 0, 0);
	float all = 0.0f;
	for (int i = 0; i < 4; i++)
	{
		c = Add(c, Mul(b.pos[idx[i]], 1.0f / r.weight[idx[i]]));
		all += 1.0f / r.weight[idx[i]];
	}
	return Mul(c, 1.0f / all);
}

static const signed char CONES[5] = {S_HEAD, S_UPPERARM_L, S_UPPERARM_R, S_THIGH_L, S_THIGH_R};

inline float ConeOf(int k) { return k == S_HEAD ? HEAD_CONE : (k == S_UPPERARM_L || k == S_UPPERARM_R ? ARM_CONE : THIGH_CONE); }

// The joints' limits and the trunk's shape from the points as they are, the pieces' frames f made from them. At the start: the cones'
// middles and the chest against the pelvis. After a death animation (start false) those stay, and a cone or the chest's turn is widened
// as far as the animation left it, so the pose it left is within them and nothing is pulled back at the hand-over. Both times: the
// elbows' and knees' axes and bends, and the two halves of the trunk
inline void Limits(Body& b, const Rig& r, const Mat* f, bool start)
{
	if (start)
	{
		for (int k = S_HEAD; k < S_N; k++)
		{
			const PieceOf& d = PIECES[k];
			b.limitAxis[k] = b.on[d.a] && b.on[d.b] ? Unit(Back(f[d.up], Sub(b.pos[d.b], b.pos[d.a]))) : b.axis[k];
		}
		for (int c = 0; c < 5; c++)
			b.coneMost[CONES[c]] = ConeOf(CONES[c]);
		b.spine = Concat(Inverse(Turning(f[S_PELVIS])), Turning(f[S_CHEST]));
		b.spineMost = SPINE_TURN;
	}
	else
	{
		for (int c = 0; c < 5; c++)
		{
			const int k = CONES[c];
			const PieceOf& d = PIECES[k];
			if (!b.on[d.a] || !b.on[d.b])
				continue;
			const float a = acosf(Clamp(Dot(Unit(Turn(f[d.up], b.limitAxis[k])), Unit(Sub(b.pos[d.b], b.pos[d.a]))), -1.0f, 1.0f));
			b.coneMost[k] = a + 0.1f > ConeOf(k) ? (a + 0.1f < 3.0f ? a + 0.1f : 3.0f) : ConeOf(k);
		}
		V3 axis;
		const float a = AngleOf(Concat(Concat(Inverse(Turning(f[S_PELVIS])), Turning(f[S_CHEST])), Inverse(b.spine)), axis);
		b.spineMost = a + 0.05f > SPINE_TURN ? a + 0.05f : SPINE_TURN;
	}

	// an elbow bends to the front of the chest, a knee to the back of the pelvis, where the start says nothing (a limb held straight)
	for (int k = S_FOREARM_L; k < S_N; k++)
	{
		if (k == S_THIGH_L || k == S_THIGH_R)
			continue;
		const PieceOf& d = PIECES[k];
		const int top = PIECES[d.up].a;
		const V3 u = Unit(Sub(b.pos[d.a], b.pos[top])), v = Unit(Sub(b.pos[d.b], b.pos[d.a]));
		const bool arm = k == S_FOREARM_L || k == S_FOREARM_R;
		const V3 front = arm ? Forward(f[S_CHEST], r.forward) : Mul(Forward(f[S_PELVIS], r.forward), -1.0f);
		V3 usual = Cross(u, front);
		if (Len(usual) < 0.2f)
			usual = Cross(u, Col(f[arm ? S_CHEST : S_PELVIS], 0));
		usual = Unit(usual);
		// the bend it has, where there is one that is clear or goes the usual way
		const V3 has = Cross(u, v);
		const V3 h = Len(has) > 0.2f || (Len(has) > 0.03f && Dot(has, usual) > 0.0f) ? Unit(has) : usual;
		b.hinge[k] = Back(f[d.up], h);
		b.bend[k] = BendOf(u, v, h);
	}

	const V3 c = HalfMiddle(b, r, LOWER), e = HalfMiddle(b, r, UPPER);
	for (int i = 0; i < 4; i++)
	{
		b.lower[i] = Back(f[S_PELVIS], Sub(b.pos[LOWER[i]], c));
		b.upper[i] = Back(f[S_CHEST], Sub(b.pos[UPPER[i]], e));
	}
	b.lowerTurn = Turning(f[S_PELVIS]);
	b.upperTurn = Turning(f[S_CHEST]);
}

// ---- the start -------------------------------------------------------------------------------------------------------------------------

// A point that is on the far side of a wall from the origin (the entity's) is put on this side of it. trace as in Step
template <typename Trace>
inline void PushOut(Body& b, const Rig& r, V3 origin, Trace trace)
{
	for (int i = 0; i < P_N; i++)
	{
		V3 at, n;
		if (b.on[i] && trace(origin, b.pos[i], at, n))
		{
			const V3 back = Sub(origin, at);
			const float room = Len(back);
			const V3 to = Add(at, Mul(Unit(back), room < r.radius[i] ? room * 0.5f : r.radius[i]));
			b.old[i] = Add(b.old[i], Sub(to, b.pos[i]));
			b.pos[i] = to;
		}
	}
	memcpy(b.prev, b.pos, sizeof(b.prev));
}

// A body out of a model drawn with these bones (in the world), its points moving at vel (none: still). origin: the entity's. A point
// that is on the far side of a wall from the origin is put on this side of it (PushOut). trace as in Step
template <typename Trace>
inline void Seed(Body& b, const Rig& r, const Mat* bones, int numbones, const V3* vel, V3 origin, Trace trace)
{
	memset(&b, 0, sizeof(b));
	b.numbones = numbones < r.numbones ? numbones : r.numbones;
	Points(r, bones, b.pos);
	for (int i = 0; i < P_N; i++)
	{
		b.on[i] = r.bone[i] >= 0;
		b.old[i] = vel != nullptr ? Sub(b.pos[i], Mul(vel[i], STEP)) : b.pos[i];
	}

	Mat f[S_N];
	f[S_PELVIS] = LowerFrame(b.pos);
	f[S_CHEST] = UpperFrame(b.pos);
	for (int k = S_HEAD; k < S_N; k++)
	{
		const PieceOf& d = PIECES[k];
		f[k] = Turning(f[d.up]);
		f[k].m[0][3] = b.pos[d.a].x, f[k].m[1][3] = b.pos[d.a].y, f[k].m[2][3] = b.pos[d.a].z;
		b.axis[k] = b.on[d.a] && b.on[d.b] ? Unit(Back(f[d.up], Sub(b.pos[d.b], b.pos[d.a]))) : Vec(1, 0, 0);
	}
	for (int k = 0; k < S_N; k++)
		b.start[k] = f[k];
	for (int i = 0; i < LINK_N; i++)
		b.length[i] = Len(Sub(b.pos[LINKS[i][1]], b.pos[LINKS[i][0]]));
	Limits(b, r, f, true);
	for (int i = 0; i < b.numbones; i++)
		b.rel[i] = Concat(Inverse(f[r.piece[i]]), bones[i]);
	b.leash = Sub(b.pos[P_PELVIS], origin);
	b.leash.z = 0;
	PushOut(b, r, origin, trace);
}

// ---- what happens to it ----------------------------------------------------------------------------------------------------------------

// a hit: the point nearest to at is given the speed vel, the others within reach of at less of it by how far they are
inline void Push(Body& b, V3 at, V3 vel, float reach)
{
	int nearest = -1;
	for (int i = 0; i < P_N; i++)
		if (b.on[i] && (nearest < 0 || Len(Sub(b.pos[i], at)) < Len(Sub(b.pos[nearest], at))))
			nearest = i;
	for (int i = 0; i < P_N; i++)
	{
		if (!b.on[i])
			continue;
		const float w = i == nearest ? 1.0f : Clamp(1.0f - Len(Sub(b.pos[i], at)) / reach, 0.0f, 1.0f);
		b.old[i] = Sub(b.old[i], Mul(vel, w * STEP));
	}
}

// the whole body given the speed vel (a blast)
inline void PushAll(Body& b, V3 vel)
{
	for (int i = 0; i < P_N; i++)
		if (b.on[i])
			b.old[i] = Sub(b.old[i], Mul(vel, STEP));
}

// The bones a shot can strike: the limbs' and the head's, and the trunk's
const int BONE_N = LINK_N + 6;
static const signed char BONES_HIT[BONE_N][2] = {{P_NECK, P_HEAD}, {P_SHOULDER_L, P_ELBOW_L}, {P_ELBOW_L, P_WRIST_L}, {P_SHOULDER_R, P_ELBOW_R},
	{P_ELBOW_R, P_WRIST_R}, {P_HIP_L, P_KNEE_L}, {P_KNEE_L, P_ANKLE_L}, {P_HIP_R, P_KNEE_R}, {P_KNEE_R, P_ANKLE_R}, {P_PELVIS, P_SPINE},
	{P_SPINE, P_NECK}, {P_SHOULDER_L, P_SHOULDER_R}, {P_HIP_L, P_HIP_R}, {P_SPINE, P_SHOULDER_L}, {P_SPINE, P_SHOULDER_R}};

// Where the line through at along the unit direction dir (a shot the server says struck the body) strikes the body as it is drawn: the
// place on the line nearest to the bone it passes nearest to, when it passes within that bone's thickness and slack of it; and the
// point of the body nearest to that place. False: the line misses the body
inline bool HitOn(const Body& b, V3 at, V3 dir, const float* radius, float slack, V3& hit, int& point)
{
	float best = 1e9f;
	const float t0 = DrawnShare(b);
	V3 p[P_N];
	for (int i = 0; i < P_N; i++)
		p[i] = Add(b.prev[i], Mul(Sub(b.pos[i], b.prev[i]), t0));
	for (int k = 0; k < BONE_N; k++)
	{
		const int i = BONES_HIT[k][0], j = BONES_HIT[k][1];
		if (!b.on[i] || !b.on[j])
			continue;
		// the nearest approach of the line and the bone (from p[i], s along it 0..1)
		const V3 u = Sub(p[j], p[i]), w = Sub(p[i], at);
		const float uu = Dot(u, u), ud = Dot(u, dir), uw = Dot(u, w), dw = Dot(dir, w);
		const float den = uu - ud * ud;
		float s = den > 1e-6f ? (ud * dw - uw) / den : 0.0f;
		s = Clamp(s, 0.0f, 1.0f);
		const V3 on = Add(p[i], Mul(u, s));
		const float t = Dot(Sub(on, at), dir);
		const V3 line = Add(at, Mul(dir, t));
		const float thick = radius[i] + (radius[j] - radius[i]) * s;
		const float gap = Len(Sub(on, line)) - thick;
		if (gap < best)
		{
			best = gap;
			hit = line;
			point = s < 0.5f ? i : j;
		}
	}
	return best <= slack;
}

// The death animation's pose now (points), at the time now (seconds): its speed is worked out from the last one told
inline void SetTarget(Body& b, const V3* points, float now)
{
	const float dt = now - b.targetTime;
	if (b.hasTarget && dt < 0.001f && dt > -0.001f)
		return; // the same frame, drawn again (a shadow, a mirror)
	for (int i = 0; i < P_N; i++)
	{
		b.targetVel[i] = b.hasTarget && dt > 0.001f && dt < 0.25f ? Mul(Sub(points[i], b.target[i]), 1.0f / dt) : Vec(0, 0, 0);
		const float speed = Len(b.targetVel[i]);
		if (speed > MOST_SPEED)
			b.targetVel[i] = Mul(b.targetVel[i], MOST_SPEED / speed);
		b.target[i] = points[i];
	}
	b.targetTime = now;
	b.targetAge = 0.0f;
	b.hasTarget = true;
}

// a body that lay still moves again, for a second and a half at least
inline void Wake(Body& b)
{
	b.settled = false;
	b.still = 0;
	b.time = b.time > SETTLE - 1.5f ? SETTLE - 1.5f : b.time;
}

// The death animation jumped back while it played (a new one over it): from now on it leads by its motion alone
inline void Dance(Body& b)
{
	b.dance = true;
	b.targetTime = -1.0f; // the jump is no speed
}

// The death animation plays (again): it takes the lead
inline void Lead(Body& b)
{
	if (b.playing)
		return;
	b.playing = true;
	b.settled = false;
	b.still = 0;
}

// The death animation is over: the body is its own from the pose and the speeds it left (the joints' limits and the leash from that
// pose; origin: the entity's), and its time starts again
inline void Release(Body& b, V3 origin)
{
	if (!b.playing)
		return;
	b.playing = false;
	if (b.hasTarget)
		for (int i = 0; i < P_N; i++)
			if (b.on[i])
				b.old[i] = Sub(b.pos[i], Mul(b.targetVel[i], STEP));
	b.leash = Sub(b.pos[P_PELVIS], origin);
	b.leash.z = 0;
	b.rebase = true;
	b.dance = true; // a death animation that plays again from here is a dance
	b.time = 0.0f;
	b.settled = false;
	b.still = 0;
}

// a part that came off (h9gore's Part and Level): its points move no more. False when nothing changed
inline bool Cut(Body& b, int part, int level)
{
	if (level == 0)
		return false;
	int a = -1, c = -1;
	switch (part)
	{
	case h9gore::PART_HEAD: a = P_HEAD; break;
	case h9gore::PART_ARML: a = level == h9gore::LEVEL_FAR ? P_WRIST_L : P_ELBOW_L, c = P_WRIST_L; break;
	case h9gore::PART_ARMR: a = level == h9gore::LEVEL_FAR ? P_WRIST_R : P_ELBOW_R, c = P_WRIST_R; break;
	case h9gore::PART_LEGL: a = level == h9gore::LEVEL_FAR ? P_ANKLE_L : P_KNEE_L, c = P_ANKLE_L; break;
	case h9gore::PART_LEGR: a = level == h9gore::LEVEL_FAR ? P_ANKLE_R : P_KNEE_R, c = P_ANKLE_R; break;
	default: return false;
	}
	const bool was = b.on[a] || (c >= 0 && b.on[c]);
	b.on[a] = false;
	if (c >= 0)
		b.on[c] = false;
	return was;
}

// ---- a step ----------------------------------------------------------------------------------------------------------------------------

// Keeps the points of one half of the trunk in their shape (shape matching): turned as the half turns best to fit where they are now
// (the turn found by Mueller's iterations from the last one), about their middle by weight. Nothing of the half is pushed or turned as a
// whole by it
inline void KeepShape(Body& b, const Rig& r, const signed char* idx, const V3* local, Mat& turn)
{
	const V3 c = HalfMiddle(b, r, idx);
	V3 a[3] = {Vec(0, 0, 0), Vec(0, 0, 0), Vec(0, 0, 0)}; // the columns of the sum of weight * (point - middle) * local
	for (int i = 0; i < 4; i++)
	{
		const V3 d = Mul(Sub(b.pos[idx[i]], c), 1.0f / r.weight[idx[i]]);
		a[0] = Add(a[0], Mul(d, local[i].x));
		a[1] = Add(a[1], Mul(d, local[i].y));
		a[2] = Add(a[2], Mul(d, local[i].z));
	}
	for (int it = 0; it < 8; it++)
	{
		V3 w = Vec(0, 0, 0);
		float dot = 0.0f;
		for (int k = 0; k < 3; k++)
		{
			w = Add(w, Cross(Col(turn, k), a[k]));
			dot += Dot(Col(turn, k), a[k]);
		}
		w = Mul(w, 1.0f / (fabsf(dot) + 1e-9f));
		const float angle = Len(w);
		if (angle < 1e-6f)
			break;
		turn = Concat(About(Mul(w, 1.0f / angle), angle, Vec(0, 0, 0)), turn);
		turn = Frame(Col(turn, 0), Col(turn, 1), Vec(0, 0, 0));
	}
	for (int i = 0; i < 4; i++)
	{
		const V3 goal = Add(c, Turn(turn, local[i]));
		b.pos[idx[i]] = Add(b.pos[idx[i]], Mul(Sub(goal, b.pos[idx[i]]), 0.9f));
	}
}

// A joint put right: the points in turn (up to -1) turned by angle about the axis through the joint, and the points in back the other
// way, each side by the other side's share of their weight
inline void TurnSome(Body& b, const Rig& r, V3 axis, float angle, V3 joint, const signed char* turn, const signed char* back)
{
	float mt = 0.0f, mb = 0.0f;
	for (int i = 0; turn[i] >= 0; i++)
		mt += b.on[turn[i]] ? 1.0f / r.weight[turn[i]] : 0.0f;
	for (int i = 0; back[i] >= 0; i++)
		mb += b.on[back[i]] ? 1.0f / r.weight[back[i]] : 0.0f;
	if (mt + mb <= 0.0f)
		return;
	const Mat t = About(axis, angle * mb / (mt + mb), joint), o = About(axis, -angle * mt / (mt + mb), joint);
	for (int i = 0; turn[i] >= 0; i++)
		if (b.on[turn[i]])
			b.pos[turn[i]] = Apply(t, b.pos[turn[i]]);
	for (int i = 0; back[i] >= 0; i++)
		if (b.on[back[i]])
			b.pos[back[i]] = Apply(o, b.pos[back[i]]);
}

// the points in turn (up to -1) turned about the joint, towards the way to the first being within most of axis
inline void Cone(Body& b, const Rig& r, int joint, const signed char* turn, const signed char* back, V3 axis, float most)
{
	if (!b.on[joint] || !b.on[turn[0]])
		return;
	const V3 d = Sub(b.pos[turn[0]], b.pos[joint]);
	const float l = Len(d);
	if (l < 1e-4f)
		return;
	const float angle = acosf(Clamp(Dot(Mul(d, 1.0f / l), axis), -1.0f, 1.0f));
	if (angle <= most)
		return;
	V3 n = Cross(d, axis);
	n = Len(n) < 1e-5f ? AnyAcross(axis) : Unit(n);
	TurnSome(b, r, n, (angle - most) * JOINT_GIVE, b.pos[joint], turn, back);
}

// how far an elbow or a knee (piece k) may bend: from straight to BEND_MOST, and as far as it was bent at the start
inline void BendRange(const Body& b, int k, float& lo, float& hi)
{
	lo = b.bend[k] < 0.0f ? b.bend[k] : 0.0f;
	hi = b.bend[k] > BEND_MOST ? b.bend[k] : BEND_MOST;
}

// The length of a limb from its top to its end when its joint is bent so far, its bones' lengths l1 and l2
inline float Reach(float l1, float l2, float bend) { return sqrtf(Clamp(l1 * l1 + l2 * l2 + 2.0f * l1 * l2 * cosf(bend), 0.0f, 1e12f)); }

// An elbow or a knee (piece k, the forearm or the calf): the limb's top and end kept as far apart as the joint's range allows, then the
// joint put where its two bones' lengths put it, bent about its axis the way it bends. The joint moves one way and the top and the end
// the other, by their weights, so that nothing is pushed as a whole (a leg on the floor straightens up, it does not push its foot in).
inline void Hinge(Body& b, const Rig& r, const Mat& up, int k)
{
	const PieceOf& d = PIECES[k];
	const int top = PIECES[d.up].a, mid = d.a, end = d.b;
	if (!b.on[top] || !b.on[mid] || !b.on[end])
		return;
	const int link = k == S_FOREARM_L ? 1 : (k == S_FOREARM_R ? 3 : (k == S_CALF_L ? 5 : 7));
	const float l1 = b.length[link], l2 = b.length[link + 1];
	float lo, hi;
	BendRange(b, k, lo, hi);
	const float wt = r.weight[top], wm = r.weight[mid], we = r.weight[end];

	// the reach
	V3 span = Sub(b.pos[end], b.pos[top]);
	float dist = Len(span);
	if (dist < 1e-4f)
		return;
	const float want = Clamp(dist, Reach(l1, l2, hi), Reach(l1, l2, lo));
	if (want != dist)
	{
		const V3 fix = Mul(span, (dist - want) / (dist * (wt + we)) * JOINT_GIVE);
		b.pos[top] = Add(b.pos[top], Mul(fix, wt));
		b.pos[end] = Sub(b.pos[end], Mul(fix, we));
		span = Sub(b.pos[end], b.pos[top]);
		dist = Len(span);
	}

	// the joint
	const V3 h = Unit(Turn(up, b.hinge[k])), along = Mul(span, 1.0f / dist);
	V3 side = Cross(h, along);
	if (Len(side) < 0.1f)
		return;
	side = Unit(side);
	const float x = (l1 * l1 - l2 * l2 + dist * dist) / (2.0f * dist), y = sqrtf(Clamp(l1 * l1 - x * x, 0.0f, 1e12f));
	const V3 place = Sub(Add(b.pos[top], Mul(along, x)), Mul(side, y));
	const V3 move = Mul(Sub(place, b.pos[mid]), JOINT_GIVE);
	const float all = 1.0f / wt + 1.0f / wm + 1.0f / we, ends = (1.0f / wm) / all;
	b.pos[mid] = Add(b.pos[mid], Mul(move, 1.0f - ends));
	b.pos[top] = Sub(b.pos[top], Mul(move, ends));
	b.pos[end] = Sub(b.pos[end], Mul(move, ends));
}

inline void Joints(Body& b, const Rig& r)
{
	Mat f[S_N];
	Frames(b, b.pos, f);
	// the spine: the chest turned too far from how it was against the pelvis is turned back, with all on it
	V3 axis;
	const Mat now = Concat(Inverse(Turning(f[S_PELVIS])), Turning(f[S_CHEST]));
	const float angle = AngleOf(Concat(now, Inverse(b.spine)), axis);
	if (angle > b.spineMost)
	{
		TurnSome(b, r, Unit(Turn(f[S_PELVIS], axis)), (b.spineMost - angle) * JOINT_GIVE, b.pos[P_SPINE], ABOVE_SPINE, BELOW_SPINE);
		Frames(b, b.pos, f);
	}
	static const signed char HEAD[2] = {P_HEAD, -1}, ARM_L[3] = {P_ELBOW_L, P_WRIST_L, -1}, ARM_R[3] = {P_ELBOW_R, P_WRIST_R, -1},
							 LEG_L[3] = {P_KNEE_L, P_ANKLE_L, -1}, LEG_R[3] = {P_KNEE_R, P_ANKLE_R, -1};
	Cone(b, r, P_NECK, HEAD, UPPER_N, Unit(Turn(f[S_CHEST], b.limitAxis[S_HEAD])), b.coneMost[S_HEAD]);
	Cone(b, r, P_SHOULDER_L, ARM_L, UPPER_N, Unit(Turn(f[S_CHEST], b.limitAxis[S_UPPERARM_L])), b.coneMost[S_UPPERARM_L]);
	Cone(b, r, P_SHOULDER_R, ARM_R, UPPER_N, Unit(Turn(f[S_CHEST], b.limitAxis[S_UPPERARM_R])), b.coneMost[S_UPPERARM_R]);
	Cone(b, r, P_HIP_L, LEG_L, LOWER_N, Unit(Turn(f[S_PELVIS], b.limitAxis[S_THIGH_L])), b.coneMost[S_THIGH_L]);
	Cone(b, r, P_HIP_R, LEG_R, LOWER_N, Unit(Turn(f[S_PELVIS], b.limitAxis[S_THIGH_R])), b.coneMost[S_THIGH_R]);
	Frames(b, b.pos, f);
	Hinge(b, r, f[S_UPPERARM_L], S_FOREARM_L);
	Hinge(b, r, f[S_UPPERARM_R], S_FOREARM_R);
	Hinge(b, r, f[S_THIGH_L], S_CALF_L);
	Hinge(b, r, f[S_THIGH_R], S_CALF_R);
}

// where a point that goes from a to b strikes the world, its radius rad ahead (or lies on a floor under b); false: nowhere
template <typename Trace>
inline bool Strikes(Trace& trace, V3 a, V3 b, float rad, V3& at, V3& n)
{
	const V3 go = Sub(b, a);
	const float l = Len(go);
	if (l > 0.01f && trace(a, Add(b, Mul(go, rad / l)), at, n))
		return true;
	return trace(b, Sub(b, Vec(0, 0, rad + 0.5f)), at, n) && n.z > 0.5f;
}

// How fast the body turns as a whole about the upright (radians a step), about its middle by weight: from the points' speeds (where they
// are less where they were). Only the turn about the upright: a fall turns the body about a level axis, and gravity never turns it on
// the spot
inline bool Spin(const Body& b, const Rig& r, V3& middle, float& omega)
{
	V3 c = Vec(0, 0, 0), v = Vec(0, 0, 0);
	float all = 0.0f;
	for (int i = 0; i < P_N; i++)
		if (b.on[i])
		{
			const float m = 1.0f / r.weight[i];
			c = Add(c, Mul(b.pos[i], m));
			v = Add(v, Mul(Sub(b.pos[i], b.old[i]), m));
			all += m;
		}
	if (all <= 0.0f)
		return false;
	c = Mul(c, 1.0f / all);
	v = Mul(v, 1.0f / all);
	float l = 0.0f, in = 0.0f;
	for (int i = 0; i < P_N; i++)
		if (b.on[i])
		{
			const float m = 1.0f / r.weight[i];
			const V3 d = Sub(b.pos[i], c), u = Sub(Sub(b.pos[i], b.old[i]), v);
			l += m * (d.x * u.y - d.y * u.x);
			in += m * (d.x * d.x + d.y * d.y);
		}
	if (in < 1.0f)
		return false;
	middle = c;
	omega = l / in;
	return true;
}

template <typename Trace>
inline void StepOnce(Body& b, const Rig& r, V3 origin, Trace& trace)
{
	V3 was[P_N], meant[P_N];
	float speed[P_N], pressed[P_N];
	const float most = MOST_SPEED * STEP;
	const float floor = b.time >= SETTLE ? 0.0f : MORE_SPEED * STEP;
	memcpy(b.prev, b.pos, sizeof(b.prev));
	for (int i = 0; i < P_N; i++)
	{
		was[i] = meant[i] = b.pos[i];
		speed[i] = pressed[i] = 0.0f;
		b.touch[i] = false;
		if (!b.on[i])
			continue;
		V3 v = Mul(Sub(b.pos[i], b.old[i]), b.time >= SETTLE ? SETTLE_DAMP : DAMP);
		speed[i] = Len(v);
		if (speed[i] > most)
			v = Mul(v, most / speed[i]);
		speed[i] = (speed[i] > floor ? (speed[i] > most ? most : speed[i]) : floor) + GRAVITY * STEP * STEP;
		b.old[i] = b.pos[i];
		b.pos[i] = meant[i] = Add(Add(b.pos[i], v), Vec(0, 0, -GRAVITY * STEP * STEP));
		// what it will strike on the way: the bones and the joints are worked out with it in the way
		b.touch[i] = Strikes(trace, was[i], b.pos[i], r.radius[i], b.groundAt[i], b.groundN[i]);
	}
	// the death animation's hold: in LEAD_IN while it plays, out in LEAD_OUT when it is over
	const float leadTo = b.playing && b.hasTarget ? LEAD : 0.0f;
	b.lead = leadTo > b.lead ? fminf(leadTo, b.lead + LEAD * STEP / LEAD_IN) : fmaxf(leadTo, b.lead - LEAD * STEP / LEAD_OUT);
	float allow[P_N];
	for (int i = 0; i < P_N; i++)
		allow[i] = 0.0f;
	if (b.lead > 0.0f && b.hasTarget && b.dance)
	{
		for (int i = 0; i < P_N; i++)
		{
			if (!b.on[i])
				continue;
			V3 want = Mul(b.targetVel[i], STEP);
			float wl = Len(want);
			if (wl > DANCE_MOST * STEP)
				want = Mul(want, DANCE_MOST * STEP / wl), wl = DANCE_MOST * STEP;
			if (wl > 1e-4f)
			{
				const V3 u = Mul(want, 1.0f / wl);
				const float along = Dot(Sub(b.pos[i], b.old[i]), u);
				if (along < wl)
					b.old[i] = Sub(b.old[i], Mul(u, (wl - along) * DANCE * b.lead / LEAD));
			}
			allow[i] = Len(Sub(b.pos[i], b.old[i]));
		}
		b.targetAge += STEP;
	}
	else if (b.lead > 0.0f && b.hasTarget)
	{
		const float ahead = b.targetAge < TARGET_AHEAD ? b.targetAge : TARGET_AHEAD;
		for (int i = 0; i < P_N; i++)
		{
			if (!b.on[i])
				continue;
			const V3 goal = Add(b.target[i], Mul(b.targetVel[i], ahead)), want = Mul(b.targetVel[i], STEP);
			const V3 v = Sub(b.pos[i], b.old[i]);
			b.pos[i] = Add(b.pos[i], Mul(Sub(goal, b.pos[i]), b.lead));
			const V3 v2 = Add(v, Mul(Sub(want, v), b.lead));
			b.old[i] = Sub(b.pos[i], v2);
			allow[i] = Len(v2) + b.lead * Len(Sub(goal, meant[i]));
		}
		b.targetAge += STEP;
	}
	if (b.rebase && !b.playing)
	{
		// the animation is over: the pose it left is the one the joints keep near, as the start's was
		Mat f[S_N];
		Frames(b, b.pos, f);
		Limits(b, r, f, false);
		b.rebase = false;
	}
	// a dance pushes the points by the animation's motion alone and holds none of them to its pose: the body keeps its own shape, its
	// joints and its leash through it, or the points of the trunk drift apart (the head off the neck)
	const bool led = b.playing && b.lead > 0.0f && !b.dance;
	const V3 home = Add(origin, b.leash);
	V3 pulled = Vec(0, 0, 0); // how far the entity drew the trunk in this step
	for (int it = 0; it < ITERATIONS; it++)
	{
		for (int k = 0; k < LINK_N; k++)
		{
			const int i = LINKS[k][0], j = LINKS[k][1];
			if (!b.on[i] || !b.on[j])
				continue;
			const V3 d = Sub(b.pos[j], b.pos[i]);
			const float l = Len(d), wi = r.weight[i], wj = r.weight[j];
			if (l < 1e-5f)
				continue;
			const V3 fix = Mul(d, (l - b.length[k]) / (l * (wi + wj)));
			b.pos[i] = Add(b.pos[i], Mul(fix, wi));
			b.pos[j] = Sub(b.pos[j], Mul(fix, wj));
		}
		if (!led) // while the animation leads, its pose is the trunk's shape, the joints and where the body is
		{
			KeepShape(b, r, LOWER, b.lower, b.lowerTurn);
			KeepShape(b, r, UPPER, b.upper, b.upperTurn);
			Joints(b, r);
		}
		// the leash: the trunk is drawn back towards where the entity has it; the limbs hang on it
		const V3 off = Sub(b.pos[P_PELVIS], home);
		V3 move = Vec(0, 0, 0);
		const float across = sqrtf(off.x * off.x + off.y * off.y);
		if (across > LEASH)
		{
			move.x = -off.x * (1.0f - LEASH / across);
			move.y = -off.y * (1.0f - LEASH / across);
		}
		if (off.z > LEASH_UP)
			move.z = LEASH_UP - off.z;
		else if (off.z < -LEASH_DOWN)
			move.z = -LEASH_DOWN - off.z;
		if (Dot(move, move) > 0.0f && !led)
		{
			move = Mul(move, 0.5f);
			pulled = Add(pulled, move);
			for (int i = 0; TRUNK[i] >= 0; i++)
				if (b.on[TRUNK[i]])
					b.pos[TRUNK[i]] = Add(b.pos[TRUNK[i]], move);
		}
		for (int i = 0; i < P_N; i++)
			if (b.on[i] && b.touch[i])
			{
				const float depth = Dot(Sub(b.pos[i], b.groundAt[i]), b.groundN[i]);
				if (depth < r.radius[i])
				{
					b.pos[i] = Add(b.pos[i], Mul(b.groundN[i], r.radius[i] - depth));
					pressed[i] += r.radius[i] - depth;
				}
			}
	}
	// the trunk keeps none of its speed away from where the entity has it
	const float drawn = Len(pulled);
	if (drawn > 0.0f)
	{
		const V3 inward = Mul(pulled, 1.0f / drawn);
		for (int i = 0; TRUNK[i] >= 0; i++)
		{
			const int p = TRUNK[i];
			if (!b.on[p])
				continue;
			const V3 v = Sub(b.pos[p], b.old[p]);
			const float away = Dot(v, inward);
			if (away < 0.0f)
				b.old[p] = Add(b.old[p], Mul(inward, away));
		}
	}

	// the turning on the spot dies away, the more the more of the body lies on something (before the rubbing, which has the last word on
	// what lies)
	int lying = 0, count = 0;
	for (int i = 0; i < P_N; i++)
		if (b.on[i])
		{
			count++;
			lying += b.touch[i] ? 1 : 0;
		}
	V3 c;
	float w;
	if (count > 0 && Spin(b, r, c, w))
	{
		const float k = Clamp(ANG_DAMP + ANG_DAMP_LYING * (float)lying / (float)count, 0.0f, 1.0f) * w;
		for (int i = 0; i < P_N; i++)
			if (b.on[i])
			{
				const V3 d = Sub(b.pos[i], c);
				b.old[i] = Add(b.old[i], Vec(-d.y * k, d.x * k, 0.0f));
			}
	}

	// the world again, for a point the bones, the joints or the leash moved off its way
	float moved = 0.0f;
	for (int i = 0; i < P_N; i++)
	{
		if (!b.on[i])
			continue;
		const float rad = r.radius[i];
		V3 at, n;
		if (Len(Sub(b.pos[i], meant[i])) > 0.1f && Strikes(trace, was[i], b.pos[i], rad, at, n))
		{
			const float depth = Dot(Sub(b.pos[i], at), n);
			if (depth < rad)
			{
				b.pos[i] = Add(b.pos[i], Mul(n, rad - depth));
				pressed[i] += rad - depth;
			}
			V3 back, none;
			if (trace(was[i], b.pos[i], back, none)) // a corner: it does not go through its other wall
				b.pos[i] = was[i];
			b.touch[i] = true;
			b.groundAt[i] = at;
			b.groundN[i] = n;
		}
		if (b.touch[i])
		{
			// it stays on what it touches, and rubs along it
			const V3 g = b.groundN[i];
			V3 v = Sub(b.pos[i], b.old[i]);
			v = Sub(v, Mul(g, Dot(v, g)));
			const float along = Len(v), rub = FRICTION * pressed[i];
			b.old[i] = Sub(b.pos[i], along > rub ? Mul(v, 1.0f - rub / along) : Vec(0, 0, 0));
		}
		// what the bones, the joints and the world put right is not a push of its own; what the entity drew is
		const V3 v = Sub(b.pos[i], b.old[i]);
		const float fast = Len(v), keep = (speed[i] > allow[i] ? speed[i] : allow[i]) + drawn;
		if (fast > keep)
			b.old[i] = Sub(b.pos[i], Mul(v, keep / fast));
	}

	b.time += STEP;
	if (++b.still >= STILL_STEPS)
	{
		for (int i = 0; i < P_N; i++)
		{
			if (!b.on[i])
				continue;
			const float m = Len(Sub(b.pos[i], b.rest[i]));
			moved = m > moved ? m : moved;
		}
		memcpy(b.rest, b.pos, sizeof(b.rest));
		b.still = 0;
	}
	else
		moved = STILL_MOVE;
	if (!b.playing && b.lead <= 0.0f && (b.time >= LAST || (moved < STILL_MOVE && b.time > 0.5f)))
	{
		b.settled = true;
		memcpy(b.prev, b.pos, sizeof(b.prev));
	}
}

// trace(from, to, at, normal): true when something is in the way. origin: the entity's now. At most `most` steps; what is owed beyond
// them is dropped
template <typename Trace>
inline void Step(Body& b, const Rig& r, float seconds, V3 origin, Trace trace, int most = MOST_STEPS)
{
	if (b.settled)
	{
		b.owed = 0;
		return;
	}
	b.owed += seconds;
	for (int n = 0; b.owed >= STEP && n < most && !b.settled; n++)
	{
		b.owed -= STEP;
		StepOnce(b, r, origin, trace);
	}
	if (b.owed >= STEP)
		b.owed = STEP * 0.999f;
	if (b.settled)
		b.owed = 0;
}

// The box a model is checked against the view by, under a ragdoll. The engine's check puts the eight corners of the model's box (mins..
// maxs, its sequence's in it) through the draw's matrix (drawn) and checks the box round them. out: a matrix with no turn that puts those
// corners on the corners of a box holding both that box and the ragdoll's (lo..hi), so the check can only see more than either alone.
// false: the model's box is flat on an axis, and no such matrix is
inline bool ViewMatrix(V3 mins, V3 maxs, const Mat& drawn, V3 lo, V3 hi, Mat& out)
{
	const float mn[3] = {mins.x, mins.y, mins.z}, mx[3] = {maxs.x, maxs.y, maxs.z};
	float a[3] = {lo.x, lo.y, lo.z}, b[3] = {hi.x, hi.y, hi.z};
	for (int i = 0; i < 8; i++)
	{
		const float c[3] = {(i & 1) ? mn[0] : mx[0], (i & 2) ? mn[1] : mx[1], (i & 4) ? mn[2] : mx[2]};
		for (int k = 0; k < 3; k++)
		{
			const float w = drawn.m[k][0] * c[0] + drawn.m[k][1] * c[1] + drawn.m[k][2] * c[2] + drawn.m[k][3];
			a[k] = w < a[k] ? w : a[k];
			b[k] = w > b[k] ? w : b[k];
		}
	}
	for (int k = 0; k < 3; k++)
	{
		const float size = mx[k] - mn[k];
		if (!(size > 0.01f) || !(b[k] >= a[k]))
			return false;
		const float s = (b[k] - a[k]) / size;
		for (int j = 0; j < 3; j++)
			out.m[k][j] = j == k ? s : 0.0f;
		out.m[k][3] = a[k] - s * mn[k];
	}
	return true;
}
} // namespace h9rag
