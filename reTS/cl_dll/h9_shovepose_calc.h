// H9: the shove (h9_shovemod) on a player model and on a view model, with no engine (tested by tests/shovepose_test.cpp). Its
// row in the table is H9CA_SHOVE (h9_ctxanim_table.h); h9_ctxanim.cpp runs it once, out and back, when the plugin's event says
// someone shoved.
//
// THE PLAYER MODEL. Both arms are found by their shape (h9_ctxanim_pose.h, PlayerArm::Read, the right one with right; a long
// clavicle allowed, as the held flashlight's). The left arm is posed as the row says: the wrist out at the chest, the back of
// the hand to the face and the hand bent back, so the palm faces forward. The right arm does the mirror of that when the hand is
// empty. When it holds something (a gun, a knife, the flashlight) it is pushed forward with it instead (Jab): the wrist kJab
// arm lengths forward, the elbow on the side it bent to, and the hand keeps its way in the world, so what it holds goes straight
// out with it. A model with one arm that can be found pushes with that one; one with none (a Mech, a claw) does nothing.
//
// THE VIEW MODEL. The left arm is the row's own (ViewArm). A view model with no left arm to raise has the weapon pushed forward
// alone (ViewJab), as the row's weapon is pushed.
#pragma once

#include "h9_ctxanim_pose.h"

namespace h9sh
{
using namespace h9ca;

const float kJab = 0.30f; // arm lengths the hand that holds something goes forward with it

struct Rig
{
	bool ok; // an arm to push with
	PlayerArm left, right;

	void Read(const File& f)
	{
		left.Read(f, false, true);
		right.Read(f, true, true);
		if (left.ok && right.ok && left.upper == right.upper)
			right.ok = false; // one arm, found twice
		ok = left.ok || right.ok;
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

// The hand that holds something pushed forward by jab arm lengths, mixed by q; the hand keeps its way in the world. The bones are
// in the world with the model's yaw in degrees. True when it moved.
inline bool Jab(const PlayerArm& a, float jab, float q, float yawDegrees, Bone* b)
{
	if (!a.ok || q <= 0.0f)
		return false;
	const float yaw = yawDegrees * kDeg;
	const Vec fwd = V(cosf(yaw), sinf(yaw), 0);
	const Vec S = Org(b[a.upper]), E = Org(b[a.fore]), H = Org(b[a.hand]);
	const float l1 = Len(E - S), l2 = Len(H - E), arm = l1 + l2, now = Len(H - S);
	if (l1 < 0.1f || l2 < 0.1f || now < 0.01f)
		return false;

	// the wrist, and the elbow on the side it bends to now; never pulled in or out by the limits (at 0 it is where it was)
	Vec d = H + fwd * (jab * arm * q) - S;
	float reach = Len(d);
	const float lo = fminf(fabsf(l1 - l2) * 1.02f + 0.01f, now), hi = fmaxf(arm * 0.995f, now);
	reach = reach < lo ? lo : (reach > hi ? hi : reach);
	d = Unit(d);
	const Vec G = S + d * reach;
	const Vec hu = Unit(H - S);
	Vec was = (E - S) - hu * Dot(E - S, hu);
	if (Len(was) < 0.05f)
		was = V(0, 0, -1); // a straight arm bends down
	Vec to = was - d * Dot(was, d);
	to = Len(to) > 1e-4f ? Unit(to) : Unit(Cross(d, V(-fwd.y, fwd.x, 0)));
	const float at = (reach * reach + l1 * l1 - l2 * l2) / (2.0f * reach);
	const Vec E2 = S + d * at + to * sqrtf(fmaxf(l1 * l1 - at * at, 0.0f));

	const Mat handWas = Rot(b[a.hand]);
	const Mat turn = Arc(E - S, E2 - S);
	for (int i = 0; i < a.n; i++)
		if (a.subUpper[i] != 0)
			Set(b[i], turn * Rot(b[i]), S + turn * (Org(b[i]) - S));
	const Vec F = Org(b[a.fore]);
	const Mat bend = Arc(Org(b[a.hand]) - F, G - F);
	for (int i = 0; i < a.n; i++)
		if (a.subFore[i] != 0)
			Set(b[i], bend * Rot(b[i]), F + bend * (Org(b[i]) - F));
	const Vec W = Org(b[a.hand]);
	const Mat undo = handWas * T(Rot(b[a.hand]));
	for (int i = 0; i < a.n; i++)
		if (a.subHand[i] != 0)
			Set(b[i], undo * Rot(b[i]), W + undo * (Org(b[i]) - W));
	return true;
}

// Both arms of a player model, mixed by q: bit 1 the left pushed, bit 2 the right. holds: the right hand has something in it.
inline int Apply(const Rig& r, const PlayerPose& pose, float q, float yawDegrees, bool holds, Bone* b)
{
	int done = 0;
	Vec glow;
	if (r.left.ok && r.left.Apply(pose, q, yawDegrees, b, glow))
		done |= 1;
	if (r.right.ok && (holds ? Jab(r.right, kJab, q, yawDegrees, b) : r.right.Apply(Mirror(pose), q, yawDegrees, b, glow)))
		done |= 2;
	return done;
}

// A view model with no left arm to raise: the whole of it pushed as the row pushes the weapon, out and back with p. The bones are
// in the view model's own space.
inline void ViewJab(const ViewPose& pose, float p, Bone* b, int n)
{
	if (p <= 0.0f)
		return;
	const float g = Ease(p / kAside);
	const Mat aside = Turn(V(0, 0, 1), pose.asideYaw * kDeg * g) * Turn(V(0, 1, 0), pose.asidePitch * kDeg * g);
	const Vec move = V(pose.asideMove) * g;
	for (int i = 0; i < n; i++)
		Set(b[i], aside * Rot(b[i]), aside * Org(b[i]) + move);
}
} // namespace h9sh
