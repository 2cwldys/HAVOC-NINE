// H9: the shove and the press (h9_shovemod) on a player model and on a view model, with no engine (tested by
// tests/shovepose_test.cpp). Their rows in the table are H9CA_SHOVE and H9CA_PRESS (h9_ctxanim_table.h); h9_ctxanim.cpp runs
// one once, out and back, when the plugin's event says someone shoved, or used a lift button or a door.
//
// THE PULSE. Each player has one (Pulse), over whatever his hand is doing: that goes on as ever under it (the wrist stays up
// while a menu is open, or goes down when it closes), and the pulse is posed over that pose each frame. h9_ctxanim_pose.h mixes
// from the pose it is given, so the pulse starts from the arm as it is and ends where the hand is by then, with no jump. Out in
// the row's "up" seconds, held out kHold (kPressHold) seconds, back in its "down" seconds. A pulse that comes while one is on is
// let go.
//
// THE SHOVE puts the body into it (Shape). The first kWindShare of the way out is a wind-up: the chest back a little and the hands
// drawn in to it (kWind). Then the drive: the hips forward and down (the legs bent to keep each foot where it was, Hips), the
// upper body leaning kLean forward about the lowest bone of the spine with the head on it (Lean), the shoulders rolled forward on
// their clavicles (Shoulder), and the arms out: each empty hand nearly straight out at the chest, the back of the hand to the face
// and the hand bent back, so the palm faces forward (the left as the row says, the right its mirror); a hand that holds something
// (a gun, a knife, the flashlight) pushes that forward instead, kJab arm lengths ahead of where it was, keeping its way in the
// world, so what it holds keeps its aim, turned a little at the peak (Push), and the left palm then goes a little further out beside it. The way back is the
// drive undone, with no wind-up.
// AKIMBO (a gun in each hand, HOLD_BOTH): no palm opens; both arms push their guns forward, both keeping their aim.
//
// THE PRESS (a lift button or a door used, or a knock) is lighter: one hand out a little and back with a hint of the shoulder, no
// body. The right palm when that hand is empty, else the left; akimbo the left gun nudged forward. The other arm stays.
//
// The arms and the legs are found by their shape (h9_ctxanim_pose.h, PlayerArm::Read, the right arm with right; a long clavicle
// allowed, as the held flashlight's; a leg is a chain of three going down from the bone the spine starts on). A model with one arm
// that can be found pushes with that one; one with none (a Mech, a claw) does nothing.
//
// THE VIEW MODEL (PoseView). The left arm is the row's own (ViewArm): the shove's palm drives straight out from low in the middle of
// the picture, the press's is lower and goes half as far. The shove's weapon is punched forward and up a touch, drawn back a little in
// the wind-up, and turned as the held hand is (ViewPunch); the press's stays nearly still. Akimbo both guns are punched, each turned
// about its own hand; the press pokes the left one (ViewNudge). A view model with no left arm has its weapon punched alone.
//
// THE HELD HAND turns a little in the shove (kHeldUp, kHeldOut), as a palm that opens toward what it pushes while the fingers keep the
// grip, and is back on its aim as the shove ends; akimbo the two turn as mirrors. The press never turns it.
#pragma once

#include "h9_ctxanim_kinds.h"
#include "h9_ctxanim_pose.h"

namespace h9sh
{
using namespace h9ca;

const float kJab = 0.45f;          // arm lengths a hand that holds something goes forward with it, in a shove
const float kJabBoth = 0.70f;      //   akimbo, each gun
const float kDraw = 0.10f;         //   and back in the wind-up
const float kShoulderHeld = 1.6f;  //   the shoulder of an arm that holds something rolled forward (its arm is out already)
const float kHeldUp = 16.0f;       //   the held hand turned at the peak, so the heel of the hand drives: the muzzle up, degrees
const float kHeldOut = 9.0f;       //   and rolled outward (the right hand's top to the right, the left's to the left)
const float kPressJab = 0.18f;     // in a press: the left gun akimbo
const float kPressJabBoth = 0.35f;
const float kPressShoulderBoth = 1.8f;
const float kLean = 14.0f;         // degrees the upper body leans forward, out (the shove)
const float kWindLean = 4.0f;      //   and back in the wind-up
const float kLeanMost = 16.0f;     // (the test's limit, either way)
const float kShoulder = 0.5f;      // the shoulders rolled forward on their clavicles: this much of the clavicle's length
const float kWindShoulder = 0.2f;  //   back in the wind-up
const float kPressShoulder = 0.2f; //   the press's hand's
const float kHipForward = 0.05f;   // leg lengths the hips go forward and down, out
const float kHipDown = 0.06f;
const float kHeldAside = 0.12f;    // arm lengths the left palm goes further out when the right hand holds something
const float kWindShare = 0.44f;    // the share of the way out that is the wind-up
const float kHold = 0.12f;         // seconds the hands stay out (the shove: 0.20 out, 0.12 held, 0.28 back, 0.60 in all)
const float kPressHold = 0.06f;    //   the press's hand (0.11 out, 0.06 held, 0.18 back, 0.35 in all)

// the hands drawn in to the chest in the wind-up (the left arm's; the right does its mirror)
const PlayerPose kWind = {
	{0.38f, -0.10f, -0.32f}, {0.0f, 0.5f, -1.0f}, -30.0f, {8, 10, 6}, 0.0f,
	{{0.55f, -0.80f, -0.20f}, {0.75f, -0.65f, -0.10f}, {0.85f, -0.50f, 0.0f}}, 0.0f, 0.0f,
};

inline bool IsPulse(int kind) { return kind == H9CA_SHOVE || kind == H9CA_PRESS; }

// what the hands hold
enum Hold
{
	HOLD_NONE,  // nothing (kung fu)
	HOLD_RIGHT, // something in the right hand (a gun, a knife, the flashlight; a rifle's left hand on it is free)
	HOLD_BOTH,  // a gun in each (akimbo)
};

// a chain of three bones (a leg) and what hangs on each
struct Limb
{
	int a, b, c; // the upper bone, the lower, the end (the foot)
	unsigned char subA[kMaxBones], subB[kMaxBones], subC[kMaxBones];
};

struct Rig
{
	bool ok; // an arm to push with
	PlayerArm left, right;
	int n;
	int pivot;                      // the lowest bone of the spine, which the upper body leans about (-1 none)
	unsigned char upper[kMaxBones]; // it and every bone on it
	int clavicle[2];                // each arm's clavicle, left and right (-1 none)
	unsigned char subClavicle[2][kMaxBones];
	int root;                       // the top of the skeleton, which is moved for the hips (-1: no hips, the legs not found)
	unsigned char all[kMaxBones];   // it and every bone on it
	int legs;
	Limb leg[2];
	float legLen;

	const PlayerArm& Arm(int side) const { return side == 0 ? left : right; }

	void Read(const File& f)
	{
		left.Read(f, false, true);
		right.Read(f, true, true);
		if (left.ok && right.ok && left.upper == right.upper)
			right.ok = false; // one arm, found twice
		ok = left.ok || right.ok;
		pivot = clavicle[0] = clavicle[1] = root = -1;
		legs = 0;
		legLen = 0.0f;
		n = 0;
		if (!ok)
			return;
		static Skeleton s;
		if (!s.Read(f))
			return;
		n = s.n;
		const PlayerArm& a = left.ok ? left : right;
		static unsigned char arms[kMaxBones], sub[kMaxBones];
		memset(arms, 0, sizeof(arms));
		for (int side = 0; side < 2; side++)
		{
			const PlayerArm& arm = Arm(side);
			if (!arm.ok)
				continue;
			if (s.parent[arm.upper] >= 0 && s.parent[arm.upper] != arm.neck)
			{
				clavicle[side] = s.parent[arm.upper];
				s.Mark(clavicle[side], subClavicle[side]);
			}
			s.Mark(clavicle[side] >= 0 ? clavicle[side] : arm.upper, sub);
			for (int i = 0; i < n; i++)
				arms[i] |= sub[i];
		}
		// down from the neck to the bone two legs hang from (the pelvis): a leg is a chain of three or more going down, not an arm
		for (int b = a.neck; b >= 0 && s.parent[b] >= 0 && pivot < 0; b = s.parent[b])
		{
			// the two that go down the furthest (a cape or a coat's tails hanging there too go down less)
			const int x = s.parent[b];
			int found[2] = {-1, -1};
			float drop[2] = {0.0f, 0.0f};
			for (int k = x + 1; k < n; k++)
			{
				if (s.parent[k] != x || k == b || arms[k] != 0 || s.depth[k] < 3)
					continue;
				const int knee = s.Deepest(k), foot = knee >= 0 ? s.Deepest(knee) : -1;
				const float d = foot >= 0 ? s.idle[k][2][3] - s.idle[foot][2][3] : 0.0f;
				if (d < 5.0f)
					continue;
				const int at = d > drop[0] ? 0 : (d > drop[1] ? 1 : 2);
				if (at == 0)
				{
					found[1] = found[0];
					drop[1] = drop[0];
				}
				if (at < 2)
				{
					found[at] = k;
					drop[at] = d;
				}
			}
			if (found[1] < 0)
				continue;
			pivot = b;
			s.Mark(pivot, upper);
			for (int j = 0; j < 2; j++)
			{
				Limb& l = leg[j];
				l.a = found[j];
				l.b = s.Deepest(l.a);
				l.c = s.Deepest(l.b);
				s.Mark(l.a, l.subA);
				s.Mark(l.b, l.subB);
				s.Mark(l.c, l.subC);
				legLen += Len(Org(s.idle[l.b]) - Org(s.idle[l.a])) + Len(Org(s.idle[l.c]) - Org(s.idle[l.b]));
			}
			legs = 2;
			legLen *= 0.5f;
			root = x;
			while (s.parent[root] >= 0)
				root = s.parent[root];
			s.Mark(root, all);
		}
	}
};

// the left arm's pose for the right one: across the middle, the thumb on the hand's other side
inline PlayerPose Mirror(const PlayerPose& p)
{
	PlayerPose m = p;
	m.wrist[1] = -p.wrist[1];
	m.elbow[1] = -p.elbow[1];
	for (int j = 0; j < 3; j++)
		m.thumb[j][1] = -p.thumb[j][1];
	m.look = -p.look;
	return m;
}

// between two poses, part t of the way from a to b
inline PlayerPose Lerp(const PlayerPose& a, const PlayerPose& b, float t)
{
	PlayerPose m = a;
	const float* fa = &a.wrist[0];
	const float* fb = &b.wrist[0];
	float* fm = &m.wrist[0];
	for (size_t i = 0; i < sizeof(PlayerPose) / sizeof(float); i++)
		fm[i] = fa[i] + (fb[i] - fa[i]) * t;
	return m;
}

// The bones under b turned by t about c
inline void TurnAbout(const unsigned char* sub, int n, const Mat& t, const Vec& c, Bone* b)
{
	for (int i = 0; i < n; i++)
		if (sub[i] != 0)
			Set(b[i], t * Rot(b[i]), c + t * (Org(b[i]) - c));
}

inline Vec Forward(float yawDegrees) { return V(cosf(yawDegrees * kDeg), sinf(yawDegrees * kDeg), 0); }
inline Vec LeftOf(float yawDegrees) { return V(-sinf(yawDegrees * kDeg), cosf(yawDegrees * kDeg), 0); }

// A chain of three brought to put its end at want with the turn turn (in the world): the elbow or knee on the side it bends to
// (bend for a straight one). Never pulled in or out by the limits: with the end where it is nothing moves.
inline void Solve(int n, int a, int b, int c, const unsigned char* subA, const unsigned char* subB, const unsigned char* subC,
	const Vec& want, const Mat& turn, const Vec& bend, Bone* bones)
{
	const Vec S = Org(bones[a]), E = Org(bones[b]), H = Org(bones[c]);
	const float l1 = Len(E - S), l2 = Len(H - E), whole = l1 + l2;
	if (l1 < 0.1f || l2 < 0.1f || Len(want - S) < 0.01f)
		return;
	Vec d = want - S;
	float reach = Len(d);
	const float now = Len(H - S), lo = fminf(fabsf(l1 - l2) * 1.02f + 0.01f, now), hi = fmaxf(whole * 0.995f, now);
	reach = reach < lo ? lo : (reach > hi ? hi : reach);
	d = Unit(d);
	const Vec G = S + d * reach;
	// the side the middle joint is to now, a little toward bend so that one nearly straight goes the same way each time
	const Vec hu = Unit(H - S);
	const Vec lean = bend - hu * Dot(bend, hu);
	Vec was = (E - S) - hu * Dot(E - S, hu);
	if (Len(lean) > 1e-4f)
		was = was + Unit(lean) * (0.02f * l1);
	if (Len(was) < 1e-4f)
		was = bend;
	Vec to = was - d * Dot(was, d);
	to = Len(to) > 1e-4f ? Unit(to) : Unit(Cross(d, Cross(bend, d)));
	const float at = (reach * reach + l1 * l1 - l2 * l2) / (2.0f * reach);
	const Vec E2 = S + d * at + to * sqrtf(fmaxf(l1 * l1 - at * at, 0.0f));
	TurnAbout(subA, n, Arc(E - S, E2 - S), S, bones);
	const Vec F = Org(bones[b]);
	TurnAbout(subB, n, Arc(Org(bones[c]) - F, G - F), F, bones);
	TurnAbout(subC, n, turn * T(Rot(bones[c])), Org(bones[c]), bones);
}

// Where a held hand is wanted: jab arm lengths ahead of where it is; and its turn now, turned by tilt (0 to 1) of the shove's turn
// (side 0 the left hand, 1 the right): the muzzle up and rolled outward, as a palm that drives with the heel of the hand
struct Want
{
	Vec at;
	Mat turn;
};
inline Want WantOf(const PlayerArm& a, float jab, float yawDegrees, const Bone* b, int side = 1, float tilt = 0.0f)
{
	const float arm = Len(Org(b[a.fore]) - Org(b[a.upper])) + Len(Org(b[a.hand]) - Org(b[a.fore]));
	const Mat t = Turn(Forward(yawDegrees), (side == 1 ? kHeldOut : -kHeldOut) * kDeg * tilt) * Turn(LeftOf(yawDegrees), -kHeldUp * kDeg * tilt);
	Want w = {Org(b[a.hand]) + Forward(yawDegrees) * (jab * arm), t * Rot(b[a.hand])};
	return w;
}

// A held arm's hand (side 0 the left, 1 the right) brought to w. True when it moved.
inline bool Push(const Rig& r, int side, const Want& w, Bone* b)
{
	const PlayerArm& a = r.Arm(side);
	if (!a.ok)
		return false;
	Solve(a.n, a.upper, a.fore, a.hand, a.subUpper, a.subFore, a.subHand, w.at, w.turn, V(0, 0, -1), b);
	return true;
}

// The shoulder of an arm rolled forward on its clavicle by amount of its length (back when less than 0)
inline void Shoulder(const Rig& r, int side, float amount, float yawDegrees, Bone* b)
{
	const int c = r.clavicle[side];
	const PlayerArm& a = r.Arm(side);
	if (c < 0 || !a.ok || amount == 0.0f)
		return;
	const Vec C = Org(b[c]), S0 = Org(b[a.upper]);
	const float len = Len(S0 - C);
	if (len > 0.5f)
		TurnAbout(r.subClavicle[side], a.n, Arc(S0 - C, S0 - C + Forward(yawDegrees) * (amount * len)), C, b);
}

// The upper body leaned forward by degrees (back when less than 0)
inline void Lean(const Rig& r, float degrees, float yawDegrees, Bone* b)
{
	if (r.pivot >= 0 && degrees != 0.0f)
		TurnAbout(r.upper, r.n, Turn(LeftOf(yawDegrees), degrees * kDeg), Org(b[r.pivot]), b);
}

// The hips forward and down by amount (0 to 1) of kHipForward and kHipDown, each foot kept where it was by bending its leg. Where a
// foot cannot stay (a leg already straight), less of it. True when they moved.
inline bool Hips(const Rig& r, float amount, float yawDegrees, Bone* b)
{
	if (r.legs != 2 || r.root < 0 || amount <= 0.0f)
		return false;
	static Bone was[kMaxBones];
	memcpy(was, b, sizeof(Bone) * r.n);
	const Vec fwd = Forward(yawDegrees);
	for (float part = 1.0f; part > 0.1f; part *= 0.5f)
	{
		const Vec move = (fwd * kHipForward - V(0, 0, kHipDown)) * (r.legLen * amount * part);
		for (int i = 0; i < r.n; i++)
			if (r.all[i] != 0)
				Set(b[i], Rot(b[i]), Org(b[i]) + move);
		bool kept = true;
		for (int k = 0; k < 2; k++)
		{
			const Limb& l = r.leg[k];
			Solve(r.n, l.a, l.b, l.c, l.subA, l.subB, l.subC, Org(was[l.c]), Rot(was[l.c]), fwd, b);
			kept = kept && Len(Org(b[l.c]) - Org(was[l.c])) < 0.02f;
		}
		if (kept)
			return true;
		memcpy(b, was, sizeof(Bone) * r.n);
	}
	return false;
}

// How far a pulse is at p, out or on its way back: the wind-up and the drive, each 0 to 1
struct Shape
{
	float wind, drive;
};
inline Shape ShapeOf(int kind, float p, bool out)
{
	Shape s = {0.0f, Ease(p)};
	if (kind == H9CA_SHOVE && out)
	{
		s.drive = Ease((p - kWindShare) / (1.0f - kWindShare));
		s.wind = Ease(p / kWindShare) * (1.0f - s.drive);
	}
	return s;
}

// The shove on a player model at p (out: on its way out): bit 1 the left arm moved, bit 2 the right, bit 4 the body
inline int Shove(const Rig& r, const PlayerPose& pose, float p, bool out, float yawDegrees, int hold, Bone* b)
{
	if (!r.ok || p <= 0.0f)
		return 0;
	const Shape s = ShapeOf(H9CA_SHOVE, p, out);
	int done = 0;
	Vec glow;
	// where the held hands are wanted, from where they are before anything moves
	const bool held[2] = {hold == HOLD_BOTH && r.left.ok, hold != HOLD_NONE && r.right.ok};
	Want w[2];
	for (int side = 0; side < 2; side++)
		if (held[side])
			w[side] = WantOf(r.Arm(side), (hold == HOLD_BOTH ? kJabBoth : kJab) * s.drive - kDraw * s.wind, yawDegrees, b, side, s.drive);
	// the body
	if (Hips(r, s.drive, yawDegrees, b))
		done |= 4;
	if (r.pivot >= 0)
	{
		Lean(r, kLean * s.drive - kWindLean * s.wind, yawDegrees, b);
		done |= 4;
	}
	// the arms
	PlayerPose lp = pose, lw = kWind;
	if (hold == HOLD_RIGHT)
	{
		lp.wrist[1] += kHeldAside;
		lw.wrist[1] += kHeldAside;
	}
	for (int side = 0; side < 2; side++)
	{
		const PlayerArm& a = r.Arm(side);
		if (!a.ok)
			continue;
		Shoulder(r, side, (held[side] ? kShoulderHeld : kShoulder) * s.drive - kWindShoulder * s.wind, yawDegrees, b);
		if (held[side])
			Push(r, side, w[side], b);
		else
		{
			// one pose from the wind-up's to the drive's, so the arm is mixed from where it was once: past the wind-up it is all
			// the pose's
			const float amount = fminf(1.0f, s.wind + s.drive), t = s.wind + s.drive > 0.0f ? s.drive / (s.wind + s.drive) : 1.0f;
			a.Apply(Lerp(side == 0 ? lw : Mirror(kWind), side == 0 ? lp : Mirror(pose), t), amount, yawDegrees, b, glow);
		}
		done |= 1 << side;
	}
	return done;
}

// The press at p: one hand (bit 1 the left, bit 2 the right); the right palm when it is empty, else the left palm; akimbo the left
// gun nudged forward. A hint of that shoulder. The rest stays.
inline int Press(const Rig& r, const PlayerPose& pose, float p, float yawDegrees, int hold, Bone* b)
{
	if (!r.ok || p <= 0.0f)
		return 0;
	const float q = Ease(p);
	Vec glow;
	const int side = hold == HOLD_NONE && r.right.ok ? 1 : 0;
	const PlayerArm& a = r.Arm(side);
	if (!a.ok)
		return 0;
	const Want w = WantOf(a, (hold == HOLD_BOTH ? kPressJabBoth : kPressJab) * q, yawDegrees, b);
	Shoulder(r, side, (hold == HOLD_BOTH ? kPressShoulderBoth : kPressShoulder) * q, yawDegrees, b);
	if (hold == HOLD_BOTH)
		Push(r, side, w, b);
	else
		a.Apply(side == 1 ? Mirror(pose) : pose, q, yawDegrees, b, glow);
	return 1 << side;
}

// A pulse's pose on a player model (Shove or Press)
inline int Pose(int kind, const Rig& r, const PlayerPose& pose, float p, bool out, float yawDegrees, int hold, Bone* b)
{
	return kind == H9CA_PRESS ? Press(r, pose, p, yawDegrees, hold, b) : Shove(r, pose, p, out, yawDegrees, hold, b);
}

// ---- the view model (its own space: x forward, y left, z up, the eye the origin) ----------------------------------------------

const float kViewMove[3] = {7.0f, 0.0f, 1.2f};        // the weapon punched forward and up a touch at the shove's peak
const float kViewMoveBoth[3] = {10.0f, 0.0f, 1.0f};   //   akimbo, each gun
const float kViewPull = 0.3f;                         //   drawn back this much of it in the wind-up
const float kViewUp = 14.0f, kViewOut = 8.0f;         //   turned, as the held hand on a player model (kHeldUp, kHeldOut)
const float kViewNudge[3] = {5.0f, 0.0f, 0.3f};       // the akimbo press: the left gun poked forward

// where the bones of a group are on average (group nullptr: all; in: the bones marked, else the others)
inline Vec Middle(const unsigned char* group, bool in, int n, const Bone* b)
{
	Vec c = V(0, 0, 0);
	int k = 0;
	for (int i = 0; i < n; i++)
		if (group == nullptr || (group[i] != 0) == in)
		{
			c = c + Org(b[i]);
			k++;
		}
	return k > 0 ? c * (1.0f / k) : c;
}

// A weapon punched by the shove's shape s: move at the peak (back kViewPull of it in the wind-up), turned about pivot, the muzzle up and
// rolled outward (left: the left hand's gun). The bones of a group as Middle's.
inline void ViewPunch(const unsigned char* group, bool in, int n, const Vec& pivot, const Vec& move, bool left, const Shape& s, Bone* b)
{
	const Mat t = Turn(V(1, 0, 0), (left ? -kViewOut : kViewOut) * kDeg * s.drive) * Turn(V(0, 1, 0), -kViewUp * kDeg * s.drive);
	const Vec m = move * (s.drive - kViewPull * s.wind);
	for (int i = 0; i < n; i++)
		if (group == nullptr || (group[i] != 0) == in)
			Set(b[i], t * Rot(b[i]), pivot + t * (Org(b[i]) - pivot) + m);
}

// The press on an akimbo view model: the left arm and its gun alone poked forward, keeping the aim
inline void ViewNudge(const ViewArm& va, float p, Bone* b)
{
	if (!va.ok || p <= 0.0f)
		return;
	const Vec move = V(kViewNudge) * Ease(p);
	for (int i = 0; i < va.n; i++)
		if (va.sub[i] != 0)
			Set(b[i], Rot(b[i]), Org(b[i]) + move);
}

// A pulse on a view model at p (out: on its way out), over the pose it is in: the left arm as the row has it (va.Apply: the shove's
// arm drives out from low in the middle, the press's is lower and shorter, the press's weapon nearly still), and the shove's weapon
// punched (ViewPunch). Akimbo: the shove punches both guns, each turned about its own hand, the press pokes the left one. A model
// with no left arm (va not ok) has its weapon punched alone. n: the model's bones.
inline void PoseView(int kind, const ViewArm& va, const ViewPose& pose, float p, bool out, bool akimbo, int n, Bone* b)
{
	if (p <= 0.0f)
		return;
	const Shape s = ShapeOf(kind, p, out);
	if (akimbo && va.ok)
	{
		if (kind == H9CA_PRESS)
			ViewNudge(va, p, b);
		else
		{
			ViewPunch(va.sub, true, n, Org(b[va.hand]), V(kViewMoveBoth), true, s, b);
			ViewPunch(va.sub, false, n, Middle(va.sub, false, n, b), V(kViewMoveBoth), false, s, b);
		}
		return;
	}
	if (!va.ok)
	{
		if (kind == H9CA_SHOVE)
			ViewPunch(nullptr, true, n, Middle(nullptr, true, n, b), V(kViewMove), false, s, b);
		else
		{
			const Vec m = V(pose.asideMove) * Ease(p);
			for (int i = 0; i < n; i++)
				Set(b[i], Rot(b[i]), Org(b[i]) + m);
		}
		return;
	}
	Vec at;
	va.Apply(pose, p, b, at);
	if (kind == H9CA_SHOVE)
		ViewPunch(va.sub, false, n, Middle(va.sub, false, n, b), V(kViewMove), false, s, b);
}

// ---- the time --------------------------------------------------------------------------------------------------------------------

struct Pulse
{
	int kind;   // H9CA_SHOVE, H9CA_PRESS, or H9CA_NONE for none
	bool up;    // on its way out
	float p;    // 0 down, 1 out
	float hold; // seconds it has been out
};

// One frame of a pulse: start the one whose event has come (H9CA_NONE for none); rowOf(kind) its row of the table (its up and down
// seconds). One that comes while a pulse is on is let go. False when there is no pulse.
template <class RowOf>
bool Step(Pulse& s, int start, float dt, RowOf rowOf)
{
	if (start != H9CA_NONE && s.kind == H9CA_NONE)
	{
		s.kind = start;
		s.up = true;
		s.p = 0.0f;
		s.hold = 0.0f;
	}
	if (s.kind == H9CA_NONE)
		return false;
	if (s.up)
	{
		s.p += dt / rowOf(s.kind).up;
		if (s.p >= 1.0f)
		{
			s.p = 1.0f;
			s.hold += dt;
			if (s.hold >= (s.kind == H9CA_PRESS ? kPressHold : kHold))
				s.up = false;
		}
	}
	else
	{
		s.p -= dt / rowOf(s.kind).down;
		if (s.p <= 0.0f)
		{
			s.kind = H9CA_NONE;
			s.p = 0.0f;
		}
	}
	return true;
}

// How much a pulse hides the hand's light (the wrist's glow), and opens its fist and an implant gesture's turned forearm: all of it
// soon after it starts, before the arm has moved much, so the gesture's turn never makes the arm's own turn go the long way round
inline float Hides(const Pulse& s) { return s.kind == H9CA_NONE ? 0.0f : Ease(s.p * 6.0f); }
} // namespace h9sh
