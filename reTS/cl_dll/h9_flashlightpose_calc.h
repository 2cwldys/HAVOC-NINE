// H9: how another player holds the ARP Flashlight (weapon 46), with no engine (tested by tests/flashlightpose_test.cpp). No player
// model has an animation for it: the server plays the one-handed ones, and the client, drawing a player who holds it, turns his
// arms over whatever the model is doing. The legs, the body, crouching, running and jumping stay the model's own.
//
// THE MODEL is read once (Rig::Read): both arms found by their shape (h9_ctxanim_pose.h, PlayerArm::Read; the right one with
// right), so no bone's name matters and the Italian biped (Bip01 DX Braccio superiore ...) and the English one (Bip01 R UpperArm,
// with its twist and helper bones) are found alike. The right hand's own axes come from its mesh: the way to the knuckles is the
// forearm's at rest, the hand's width (the widest way square to that) runs from the thumb to the little finger, the thumb's side
// told by the thumb's bone, and the back of the hand is square to both. The head's middle and size come from the head's vertices,
// the feet are the lowest bones on each side. THE FIST'S MIDDLE, where the torch goes through, is the middle of the box round the
// hand's own vertices (the hand bone, the thumb and the fingers), with the fingers curled as the hold curls them: so the torch is in
// the closed fist on every model, not under its palm (the hand's length and width gave a guess before, kFistAlong and kFistPalm,
// still used for a hand with no vertices of its own).
//
// EVERYTHING IS SOLVED IN THE WORLD. The torch's frame is wanted first: the fist beside the head, over the shoulder (kSide units right
// of the head's middle, kAbove over it, kAhead forward), turned about the head with a part of the look (kPitchShare); the lens
// along the look, the back of the hand up, rolled kRoll out (and further as the lens points up, kRollUp: the forearm
// then comes from further out). The hand is turned to that through its own axes, the wrist put where
// that leaves the fist, the elbow placed where the forearm best lines up with the hand (out and down: the police overhand hold),
// and the two bones solved to it. The wrist is held to kBendMost and kTwistMost from the hand's rest on the forearm and the
// fingers to kCurlMost; the torch's frame given back is the one the hand really has. The bones turned are the upper arm, the
// forearm, the hand and the fingers' chains; every other bone under the shoulder (a twist bone, a helper, the thumb) keeps its
// place on its parent, so no part of the mesh is left behind.
//
// THE OTHER ARM hangs by the side, a little bent, the hand relaxed, swinging against the legs: forward as the right foot is (the
// feet's places along the body give the stride). Standing or crouched it rests low by the side, a little forward.
//
// THE SWING (the smack with the torch, the left button) is a short curve of time (Swing): the torch tips back and the fist rises
// (the wind-up), then it chops forward and down past the aim, holds a moment and comes back. kSwingTime seconds in all.
#pragma once

#include "h9_ctxanim_pose.h"

namespace h9fl
{
using namespace h9ca;

const float kSide = 11.0f;       // units the fist is right of the head's middle (beside it, over the shoulder), at the least kHeadGap past the head's own size
const float kHeadGap = 5.0f;
const float kSideMost = 13.0f;   //   and no further out than this
const float kAbove = 3.0f;       // units over the head's middle (just over the eyes)
const float kAhead = 1.0f;       // units forward
const float kPitchShare = 0.8f;  // how much of the look up or down the fist's place turns by, about the head (so the wrist bends least)
const float kPitchMost = 70.0f;  // degrees: the look no further up or down than this
const float kLensUp = 70.0f, kLensDown = 75.0f; // degrees the lens may point up and down, the swing with the look
const float kRoll = 40.0f;       // degrees the back of the hand is rolled out from up (the palm down and a little in)
const float kRollUp = 1.0f;      //   and more for each degree the lens points up (the forearm then comes from further out)
const float kRollMost = 110.0f;  //   to no more than this (the palm in, a little up)
const float kFistAlong = 0.45f;  // a hand with no vertices of its own: the fist's middle from the wrist, this much of the hand's length to the knuckles
const float kFistPalm = 0.22f;   //   and this much toward the palm
const float kFistReach = 1.4f;   // the fist's box: the hand's vertices no further than this many of its lengths from the wrist
const float kCurl[3] = {75.0f, 85.0f, 55.0f}; // the fingers' three joints closed round the torch, degrees
const float kCurlMost = 100.0f;  // no joint of a finger further than this
const float kBendMost = 60.0f;   // the wrist bent no further than this from the hand's rest on the forearm, degrees
const float kTwistMost = 80.0f;  //   nor twisted further than this
const float kSwingTime = 0.5f;   // seconds, the whole smack
const int kPoleTries = 7;        // the elbow tried turned this many steps either way when the hand cannot be turned as wanted
const float kPoleStep = 25.0f;   //   of this many degrees
const float kPoleGain = 1.0f;    //   and another way taken only when it is this many degrees nearer
const float kReachMost = 0.78f;  // the shoulder to the wrist at most this share of the arm's length (standing it is 0.75 at most)
const float kReachLeast = 0.36f; // ... and at least this share
const float kHang[3] = {0.08f, 0.10f, -0.88f}; // the other wrist from its shoulder: forward, out, up, in arm lengths
const float kStride = 0.30f;     // arm lengths it swings forward for a stride of one leg's length
const float kRelax = 15.0f;      // the other hand's fingers, degrees at each joint
// p_flashlight.mdl: the tail cap and the lens from the fist, its girth. The fist holds the barrel just behind the head (models.mjs
// P_GRIP: 4 units nearer the lens than the knurl's middle), the lens out of the little finger's side, the long body back past the thumb
const float kTorchBack = 7.55f, kTorchFront = 5.7f, kTorchRadius = 1.25f;

// The swing at t seconds from its start: how far the torch tips down (degrees, the wind-up is less than 0) and how far the fist
// moves, forward and up, in units. Keys at 0 (the hold), 0.12 (wound up), 0.22 (the hit), 0.3 (held), kSwingTime (the hold).
struct SwingAt
{
	float tip, forward, up;
};
inline SwingAt Swing(float t)
{
	static const float key[5][4] = {
		{0.00f, 0.0f, 0.0f, 0.0f},
		{0.12f, -40.0f, -2.0f, 2.5f},
		{0.22f, 60.0f, 5.0f, -5.0f},
		{0.30f, 55.0f, 4.5f, -4.5f},
		{kSwingTime, 0.0f, 0.0f, 0.0f},
	};
	SwingAt s = {0.0f, 0.0f, 0.0f};
	if (!(t > 0.0f) || t >= kSwingTime)
		return s;
	int k = 0;
	while (k < 3 && t > key[k + 1][0])
		k++;
	const float e = Ease((t - key[k][0]) / (key[k + 1][0] - key[k][0]));
	s.tip = key[k][1] + (key[k + 1][1] - key[k][1]) * e;
	s.forward = key[k][2] + (key[k + 1][2] - key[k][2]) * e;
	s.up = key[k][3] + (key[k + 1][3] - key[k][3]) * e;
	return s;
}

// The torch in the world: where the fist's middle is, the lens's way, and the back of the hand (square to the lens's way).
struct Torch
{
	Vec at, lens, back;
};

// The torch's frame as a bone (x the lens, z the back of the hand), at its place.
inline void TorchBone(const Torch& t, Bone& b)
{
	const Vec x = Unit(t.lens), z = Unit(t.back - x * Dot(t.back, x));
	Set(b, Cols(x, Cross(z, x), z), t.at);
}

// The fist's place and the torch's way wanted, for a body turned yawDegrees, looking lookUpDegrees up (less than 0 down), the
// head's middle at head and `size` from there to its furthest vertex, t seconds into a swing (any t outside it: none).
inline Torch Want(const Vec& head, float size, float yawDegrees, float lookUpDegrees, float t)
{
	const float yaw = yawDegrees * kDeg;
	const float pitch = fmaxf(-kPitchMost, fminf(kPitchMost, lookUpDegrees)) * kDeg;
	const Vec fwd = V(cosf(yaw), sinf(yaw), 0), left = V(-sinf(yaw), cosf(yaw), 0), up = V(0, 0, 1);
	const SwingAt s = Swing(t);
	const float side = fminf(kSideMost, fmaxf(kSide, size + kHeadGap));
	// the place, turned with the look about the line through the head from side to side (up is a turn about -left)
	const Vec rest = fwd * (kAhead + s.forward) - left * side + up * (kAbove + s.up);
	Torch r;
	r.at = head + Turn(left, -pitch * kPitchShare) * rest;
	// the lens: the look tipped by the swing, never past kLensUp up (the wind-up looking far up) nor kLensDown down
	const float elevation = fmaxf(-kLensDown, fminf(kLensUp, pitch / kDeg - s.tip));
	r.lens = Turn(left, -elevation * kDeg) * fwd;
	// the back of the hand: up square to the lens (the lens crossed with his left), rolled out about the lens
	const Vec top = Unit(Cross(r.lens, left));
	r.back = Unit(Turn(r.lens, fminf(kRollMost, kRoll + kRollUp * fmaxf(0.0f, elevation)) * kDeg) * top);
	return r;
}

// What is read of a player model.
struct Rig
{
	bool ok;     // the right arm found (the hold can be made)
	bool leftOk; // the other arm found
	PlayerArm right, left;
	int n, parent[kMaxBones];
	Vec along, back, pinky; // the right hand in its bone's space: to the knuckles, its back, to the little finger
	Vec fist;               // the fist's middle in the hand bone's space (where the torch goes through)
	int head;               // the head's bone (-1 none), its middle in that bone's space, and its furthest vertex from there
	Vec headMid;
	float headSize;
	int footLeft, footRight; // the lowest bone each side (-1 none)
	float legLen;

	void Read(const File& f);
};

inline bool Apply(const Rig& rig, float yawDegrees, float lookUpDegrees, float t, Bone* b, Torch& out, Torch* wanted = nullptr);

inline void Rig::Read(const File& f)
{
	ok = leftOk = false;
	static Skeleton s;
	if (!s.Read(f))
		return;
	n = s.n;
	memcpy(parent, s.parent, sizeof(parent));
	right.Read(f, true, true);
	left.Read(f, false, true);
	leftOk = left.ok;
	if (!right.ok)
		return;

	// the right hand's axes from its mesh at rest
	const Mat rh = Rot(s.rest[right.hand]);
	const Vec W = Org(s.rest[right.hand]), d = Unit(W - Org(s.rest[right.fore]));
	const Vec e1 = Col(Frame(d, fabsf(d.x) < 0.9f ? V(1, 0, 0) : V(0, 1, 0)), 1), e2 = Cross(d, e1);
	float xx = 0, yy = 0, xy = 0, mx = 0, my = 0;
	int count = 0;
	EachModel(f, [&](int o) {
		const int nv = f.I(o + 80), vi = f.I(o + 84), va = f.I(o + 88);
		for (int k = 0; k < nv; k++)
		{
			const int b = f.p[vi + k];
			if (b >= n || right.subHand[b] == 0)
				continue;
			const Vec v = Rot(s.rest[b]) * f.V3(va + k * 12) + Org(s.rest[b]) - W;
			const float x = Dot(v, e1), y = Dot(v, e2);
			mx += x, my += y, xx += x * x, yy += y * y, xy += x * y, count++;
		}
	});
	Vec pinkyWorld = rh * (right.side * -1.0f); // (the hand's bones' own guess, kept when the mesh tells nothing)
	if (count >= 6)
	{
		mx /= count, my /= count;
		xx = xx / count - mx * mx, yy = yy / count - my * my, xy = xy / count - mx * my;
		const float wide = 0.5f * atan2f(2.0f * xy, xx - yy);
		Vec w = e1 * cosf(wide) + e2 * sinf(wide);
		const Vec thumb = right.thumbLen > 0 ? Org(s.rest[right.thumbBone[0]]) - W : V(0, 0, 0);
		if (right.thumbLen > 0 && fabsf(Dot(thumb, w)) > 0.1f)
			w = Dot(thumb, w) > 0.0f ? w * -1.0f : w; // the little finger is across from the thumb
		else if (Dot(w, pinkyWorld) < 0.0f)
			w = w * -1.0f;
		pinkyWorld = w;
	}
	pinkyWorld = Unit(pinkyWorld - d * Dot(pinkyWorld, d));
	along = T(rh) * d;
	pinky = T(rh) * pinkyWorld;
	back = T(rh) * Cross(pinkyWorld, d); // a right hand: the back is the little finger's way crossed with the knuckles'

	// the head: the middle of its vertices' box, in its bone, and the furthest of them from there
	head = right.head;
	headMid = V(0, 0, 0);
	headSize = 0.0f;
	if (head >= 0)
	{
		Vec lo = V(1e9f, 1e9f, 1e9f), hi = V(-1e9f, -1e9f, -1e9f);
		std::vector<Vec> pts;
		EachModel(f, [&](int o) {
			const int nv = f.I(o + 80), vi = f.I(o + 84), va = f.I(o + 88);
			for (int k = 0; k < nv; k++)
			{
				const int b = f.p[vi + k];
				if (b >= n || right.subHead[b] == 0)
					continue;
				const Vec v = Rot(s.rest[b]) * f.V3(va + k * 12) + Org(s.rest[b]);
				pts.push_back(v);
				lo = V(fminf(lo.x, v.x), fminf(lo.y, v.y), fminf(lo.z, v.z));
				hi = V(fmaxf(hi.x, v.x), fmaxf(hi.y, v.y), fmaxf(hi.z, v.z));
			}
		});
		if (!pts.empty())
		{
			const Vec mid = (lo + hi) * 0.5f;
			for (size_t i = 0; i < pts.size(); i++)
				headSize = fmaxf(headSize, Len(pts[i] - mid));
			headMid = T(Rot(s.rest[head])) * (mid - Org(s.rest[head]));
		}
	}

	// the feet: the lowest bone on each side of the root in the first frame (facing +x), not of an arm or the head
	footLeft = footRight = -1;
	const float rootY = s.idle[0][1][3];
	for (int i = 1; i < n; i++)
	{
		if (right.subUpper[i] != 0 || (leftOk && left.subUpper[i] != 0) || right.subHead[i] != 0)
			continue;
		const float y = s.idle[i][1][3] - rootY, z = s.idle[i][2][3];
		if (fabsf(y) < 0.5f)
			continue;
		int& foot = y > 0.0f ? footLeft : footRight;
		if (foot < 0 || z < s.idle[foot][2][3])
			foot = i;
	}
	legLen = footLeft >= 0 ? fmaxf(1.0f, s.idle[0][2][3] - s.idle[footLeft][2][3]) : 36.0f;
	ok = true;

	// the fist's middle: the hold made once on the first frame with the bones' guess, and the box round the hand's vertices then
	// (the fingers curled as every hold curls them, so the box in the hand's space is the same in every hold)
	fist = along * (kFistAlong * right.handLen) - back * (kFistPalm * right.handLen);
	static Bone held[kMaxBones];
	memcpy(held, s.idle, sizeof(Bone) * n);
	Torch t;
	if (!Apply(*this, 0.0f, 0.0f, -1.0f, held, t))
		return;
	const Mat back2 = T(Rot(held[right.hand]));
	const Vec at = Org(held[right.hand]), across = Cross(back, pinky);
	Vec lo = V(1e9f, 1e9f, 1e9f), hi = V(-1e9f, -1e9f, -1e9f);
	int inFist = 0;
	EachModel(f, [&](int o) {
		const int nv = f.I(o + 80), vi = f.I(o + 84), va = f.I(o + 88);
		for (int k = 0; k < nv; k++)
		{
			const int bone = f.p[vi + k];
			if (bone >= n || right.subHand[bone] == 0)
				continue;
			const Vec h = back2 * (Rot(held[bone]) * f.V3(va + k * 12) + Org(held[bone]) - at);
			if (Len(h) > kFistReach * right.handLen)
				continue; // no part of the fist: a plate, a blade or a shield the model hangs on the hand
			const Vec v = V(Dot(h, pinky), Dot(h, across), Dot(h, back)); // in the torch's axes (x the lens, z the back of the hand)
			lo = V(fminf(lo.x, v.x), fminf(lo.y, v.y), fminf(lo.z, v.z));
			hi = V(fmaxf(hi.x, v.x), fmaxf(hi.y, v.y), fmaxf(hi.z, v.z));
			inFist++;
		}
	});
	if (inFist >= 6)
	{
		const Vec mid = (lo + hi) * 0.5f;
		fist = pinky * mid.x + across * mid.y + back * mid.z;
	}
}

// The wrist's bend and twist (degrees) of a hand turned rh on a forearm turned rf, from the hand's rest on it (handInFore); axis
// is the forearm's way to the wrist in its own space. Limit turns the hand as near as may be within kBendMost and kTwistMost.
struct Wrist
{
	float bend, twist;
};
inline Wrist WristOf(const Mat& rf, const Mat& rh, const Mat& handInFore, const Vec& axis)
{
	const Mat dev = T(rf) * rh * T(handInFore);
	const Vec a = Unit(axis), v = dev * a;
	Wrist w;
	w.bend = atan2f(Len(Cross(a, v)), Dot(a, v)) / kDeg;
	const Mat tw = T(Arc(a, v)) * dev;
	const Vec u = Unit(Cross(a, fabsf(a.x) < 0.9f ? V(1, 0, 0) : V(0, 1, 0))), tu = tw * u;
	w.twist = atan2f(Dot(Cross(u, tu), a), Dot(u, tu)) / kDeg;
	return w;
}
inline Mat Limit(const Mat& rf, const Mat& rh, const Mat& handInFore, const Vec& axis)
{
	const Wrist w = WristOf(rf, rh, handInFore, axis);
	if (w.bend <= kBendMost && fabsf(w.twist) <= kTwistMost)
		return rh;
	const Mat dev = T(rf) * rh * T(handInFore);
	const Vec a = Unit(axis), v = dev * a;
	const Vec bendAxis = Len(Cross(a, v)) > 1e-5f ? Cross(a, v) : Cross(a, fabsf(a.x) < 0.9f ? V(1, 0, 0) : V(0, 1, 0));
	const float bend = fminf(w.bend, kBendMost), twist = fmaxf(-kTwistMost, fminf(kTwistMost, w.twist));
	return rf * (Turn(bendAxis, bend * kDeg) * Turn(a, twist * kDeg)) * handInFore;
}

// One arm moved: the wrist brought toward G0 with the elbow toward pole (a world direction from the shoulder), the forearm's back
// toward foreBack (the hand's back, handBack in the hand's bone, carried onto the forearm as it rests there); the hand turned rhWanted, or with none resting on the forearm as at rest; its fingers curled by curl (each
// joint, degrees). Every other bone under the shoulder keeps its place on its parent. Out the hand's turn used and the wrist.
inline bool PoseArm(const PlayerArm& arm, const int* parent, const Vec& handBack, const Vec& G0, const Vec& pole0, const Vec& foreBack, const Mat* rhWanted,
	const float* curl, Bone* b, Mat& rhOut, Vec& wristOut)
{
	const Vec S = Org(b[arm.upper]), E = Org(b[arm.fore]), H = Org(b[arm.hand]);
	const float l1 = Len(E - S), l2 = Len(H - E), length = l1 + l2;
	if (l1 < 0.1f || l2 < 0.1f)
		return false;
	Vec d = G0 - S;
	float reach = Len(d);
	const float shortest = fabsf(l1 - l2) * 1.02f + 0.01f;
	reach = reach < shortest ? shortest : (reach > length * 0.995f ? length * 0.995f : reach);
	d = Unit(d);
	const Vec G = S + d * reach;
	Vec pole = pole0 - d * Dot(pole0, d);
	pole = Len(pole) > 1e-3f ? Unit(pole) : Unit(Cross(d, V(0, 0, 1)));
	const float at = (reach * reach + l1 * l1 - l2 * l2) / (2.0f * reach);
	const Vec E2 = S + d * at + pole * sqrtf(fmaxf(l1 * l1 - at * at, 0.0f));

	static Bone was[kMaxBones];
	static Mat rot[kMaxBones];
	static unsigned char set[kMaxBones];
	memcpy(was, b, sizeof(Bone) * arm.n);
	memset(set, 0, arm.n);
	// the upper arm turned to the elbow; the forearm to the wrist, its back to foreBack (its way to the hand measured in this
	// pose, so a forearm with twist bones or helpers on it is turned by the same rule)
	rot[arm.upper] = Arc(E - S, E2 - S) * Rot(was[arm.upper]);
	set[arm.upper] = 1;
	const Vec toHand = T(Rot(was[arm.fore])) * (H - E);
	rot[arm.fore] = Frame(G - E2, foreBack) * T(Frame(toHand, arm.handInFore * handBack));
	set[arm.fore] = 1;
	const Mat rh = Limit(rot[arm.fore], rhWanted != nullptr ? *rhWanted : rot[arm.fore] * arm.handInFore, arm.handInFore, toHand);
	rot[arm.hand] = rh;
	set[arm.hand] = 1;
	if (!arm.soft && curl != nullptr)
	{
		const Vec axis = rh * arm.side;
		for (int i = 0; i < arm.fingers; i++)
		{
			float a = 0.0f;
			for (int j = 0; j < arm.fingerLen[i]; j++)
			{
				const int x = arm.finger[i][j];
				a += fmaxf(0.0f, fminf(kCurlMost, curl[j < 2 ? j : 2]));
				rot[x] = Turn(axis, a * kDeg) * rh * arm.restFromHand[x];
				set[x] = 1;
			}
		}
	}
	// down the arm in order: a bone turned takes its new turn, any other its old one on its parent; each keeps its place on it
	for (int i = 0; i < arm.n; i++)
	{
		if (arm.subUpper[i] == 0)
			continue;
		const int p = parent[i];
		if (i == arm.upper || p < 0 || arm.subUpper[p] == 0)
		{
			Set(b[i], set[i] != 0 ? rot[i] : Rot(was[i]), Org(was[i]));
			continue;
		}
		const Mat back = T(Rot(was[p]));
		const Vec o = Rot(b[p]) * (back * (Org(was[i]) - Org(was[p]))) + Org(b[p]);
		Set(b[i], set[i] != 0 ? rot[i] : Rot(b[p]) * back * Rot(was[i]), o);
	}
	rhOut = rh;
	wristOut = Org(b[arm.hand]);
	return true;
}

// The head's middle in the world.
inline Vec HeadAt(const Rig& rig, const Bone* b)
{
	if (rig.head < 0)
		return Org(b[rig.right.neck]) + V(0, 0, 6);
	return Rot(b[rig.head]) * rig.headMid + Org(b[rig.head]);
}

// The other arm hanging, swinging against the legs (Apply does it; apart for the test).
inline bool Hang(const Rig& rig, float yawDegrees, Bone* b)
{
	if (!rig.leftOk)
		return false;
	const float yaw = yawDegrees * kDeg;
	const Vec fwd = V(cosf(yaw), sinf(yaw), 0), left = V(-sinf(yaw), cosf(yaw), 0), up = V(0, 0, 1);
	const PlayerArm& la = rig.left;
	const Vec S = Org(b[la.upper]);
	const float length = Len(Org(b[la.fore]) - S) + Len(Org(b[la.hand]) - Org(b[la.fore]));
	float stride = 0.0f;
	if (rig.footLeft >= 0 && rig.footRight >= 0)
		stride = fmaxf(-1.0f, fminf(1.0f, Dot(Org(b[rig.footRight]) - Org(b[rig.footLeft]), fwd) / rig.legLen));
	const Vec G0 = S + (fwd * (kHang[0] + kStride * stride) + left * kHang[1] + up * kHang[2]) * length;
	const float relax[3] = {kRelax, kRelax, kRelax};
	Mat rh;
	Vec w;
	return PoseArm(la, rig.parent, la.back, G0, fwd * -1.0f + left * 0.3f, left, nullptr, relax, b, rh, w);
}

// The arms of bones in the world posed: the right one holding the torch, the other hanging. Out the torch where the fist really
// is, and the torch wanted. False, nothing changed, when the right arm was not found.
inline bool Apply(const Rig& rig, float yawDegrees, float lookUpDegrees, float t, Bone* b, Torch& out, Torch* wanted)
{
	if (!rig.ok)
		return false;
	const PlayerArm& arm = rig.right;
	Hang(rig, yawDegrees, b); // (its shoulder is no part of the right arm: the order does not matter)

	// the torch wanted; the hand turned to it through its own axes; the wrist where that leaves the fist; the elbow where the
	// forearm lines up with the hand (behind the wrist along the knuckles' way)
	const Torch want = Want(HeadAt(rig, b), rig.headSize, yawDegrees, lookUpDegrees, t);
	const Vec& fist = rig.fist; // in the hand bone
	const float l2 = Len(Org(b[arm.hand]) - Org(b[arm.fore]));
	const Vec kn = Cross(want.back, want.lens);
	const Mat rh = Cols(kn, want.back, want.lens) * T(Cols(rig.along, rig.back, rig.pinky));
	Vec G0 = want.at - rh * fist;
	// a shoulder the body's own pose has left low (the tuck of a jump) cannot reach the fist with the elbow bent: the arm would be
	// straight up, and no wrist turns the hand back down from there. The fist comes nearer the shoulder instead (the torch a little lower)
	{
		const Vec reach = G0 - Org(b[arm.upper]);
		const float most = kReachMost * (Len(Org(b[arm.fore]) - Org(b[arm.upper])) + l2), now = Len(reach);
		const float least = kReachLeast * most / kReachMost;
		if (now > most)
			G0 = Org(b[arm.upper]) + reach * (most / now);
		else if (now < least && now > 0.01f) // a shoulder as high as the head (big shoulder plates): the elbow folded flat, so the fist goes out
			G0 = Org(b[arm.upper]) + reach * (least / now);
	}
	Vec pole = (G0 - kn * l2) - Org(b[arm.upper]);
	// where the body's own pose leaves the shoulder so the elbow cannot go there (a jump, a lean), the elbow is tried turned about the
	// line from the shoulder to the wrist, kPoleTries ways either side, and the way that leaves the hand nearest the turn wanted kept
	// (the first, the straight one, unless another is kPoleGain degrees better: no flicker between two)
	{
		static Bone trial[kMaxBones];
		const Vec axis = G0 - Org(b[arm.upper]);
		float best = 1e9f;
		Vec bestPole = pole;
		for (int k = 0; k <= 2 * kPoleTries; k++)
		{
			const float turn = (k == 0 ? 0.0f : (k <= kPoleTries ? (float)k : -(float)(k - kPoleTries))) * kPoleStep;
			const Vec p = Turn(axis, turn * kDeg) * pole;
			memcpy(trial, b, sizeof(Bone) * rig.n);
			Mat u;
			Vec w;
			if (!PoseArm(arm, rig.parent, rig.back, G0, p, want.back, &rh, nullptr, trial, u, w))
				return false;
			const float off = fmaxf(atan2f(Len(Cross(u * rig.pinky, want.lens)), Dot(u * rig.pinky, want.lens)),
								  atan2f(Len(Cross(u * rig.back, want.back)), Dot(u * rig.back, want.back))) / kDeg + fabsf(turn) * 0.02f;
			if (k == 0 ? true : off < best - kPoleGain)
			{
				best = off;
				bestPole = p;
			}
			if (k == 0 && off < 0.5f)
				break; // reached as wanted: nothing to try
		}
		pole = bestPole;
	}
	Mat used;
	Vec wrist;
	if (!PoseArm(arm, rig.parent, rig.back, G0, pole, want.back, &rh, kCurl, b, used, wrist))
		return false;
	out.at = wrist + used * fist;
	out.lens = used * rig.pinky;
	out.back = used * rig.back;
	if (wanted != nullptr)
		*wanted = want;
	return true;
}

// THE TORCH GOES WITH THE HAND AS DRAWN. Apply gives the torch where the fist is when the hold is made; what is drawn after it
// may still move the arm (a dying player's ragdoll, the gore's folds of what is gone). So the torch's bone is kept in the hand
// bone's own frame (Hold), and the weapon model's bone is made from the hand bone the player was drawn with (Place).
struct Held
{
	int hand; // the hand's bone (-1: nothing held)
	Bone rel; // the torch's bone in the hand bone's frame
};

inline void InHand(const Bone& hand, const Bone& torch, Bone& rel)
{
	const Mat back = T(Rot(hand));
	Set(rel, back * Rot(torch), back * (Org(torch) - Org(hand)));
}

inline void FromHand(const Bone& hand, const Bone& rel, Bone& torch)
{
	Set(torch, Rot(hand) * Rot(rel), Rot(hand) * Org(rel) + Org(hand));
}

// After Apply: the torch in the posed right hand.
inline Held Hold(const Rig& rig, const Bone* b, const Torch& torch)
{
	Held h;
	h.hand = rig.right.hand;
	Bone tb;
	TorchBone(torch, tb);
	InHand(b[h.hand], tb, h.rel);
	return h;
}

// The weapon model's bone from the bones the player was drawn with. False with nothing held.
inline bool Place(const Held& h, const Bone* drawn, int numBones, Bone& out)
{
	if (h.hand < 0 || h.hand >= numBones)
		return false;
	FromHand(drawn[h.hand], h.rel, out);
	return true;
}
} // namespace h9fl
