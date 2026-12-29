// H9 Strategy: the people in a vehicle's seats, with no engine (tested by tests/vehcrew_test.cpp). A seated player is hidden by the
// server (dlls/h9_vehicle.cpp); each client draws his player model in his seat instead (h9_vehcrew.cpp), and no player model has an
// animation for it, so the whole body is posed here: the model's first frame stood upright on its pelvis, the pelvis put on the seat,
// the legs bent to the floor, the arms to what the hands hold.
//
// WHERE EVERYTHING IS (Places): the seats, the guns' grips, the sticks and the steering wheels as the vehicles' models have them, each
// in the space of the vehicle's bone it moves with. They are the artist's numbers, export-weapons/strategy/vehicles/<vehicle>/source/
// rig.json, key "crew_points" (made by lib/crew.py; tools/strategy/vehcrew.test.mjs compares the two). A seat inside a closed hull has
// no row: nobody is drawn there. The bones are taken as the vehicle was drawn, so a gunner turns with his ring, his hands with his gun.
//
// THE MODEL is read once (CrewRig::Read): the arms, the hands and the head as the flashlight's hold finds them (h9_flashlightpose_calc.h),
// the legs by their shape: from the lowest bone of each side up to where both meet, the pelvis.
//
// THE POSE (PoseCrew): the back leans a little (kLeanSit, kLeanStand), a man whose arm would not reach what he holds is moved toward it
// (never stretched), the knees go up and out sitting, forward standing. A hand on a handle has its palm to the other hand and its thumb
// up; on a steering wheel both hold the rim at nine and three o'clock, turned with the wheels up to kWheelMost; a hand with nothing to
// hold rests on its thigh.
#pragma once

#include "h9_flashlightpose_calc.h"
#include "../dlls/h9_vehicle_models.h"

namespace h9crew
{
using namespace h9ca;

const float kLeanSit = -6.0f, kLeanStand = 7.0f; // degrees the back leans forward
const float kTwistMost = 65.0f;  // degrees his chest turns after a gun his seat does not turn with; the hips take this much of it:
const float kTwistHips = 0.3f;
const float kLeanMost = 32.0f;   //   and a gunner on his feet this much more, either way, to suit his arms
const float kReachMost = 0.94f;  // of the arm's length: a wrist further from its shoulder than this moves the man
const float kReachLeast = 0.34f; // ... and nearer than this: he is moved back
const float kMoveMost = 14.0f;   // units he is moved at most
const float kAnkle = 4.0f;       // the ankle over the sole
const float kFeetApart = 5.0f;   // each foot from the middle
const float kAboutMost = 75.0f;  // degrees a fist turns about its handle to suit its forearm
const float kWheelMost = 50.0f;  // degrees the hands turn with a steering wheel
const float kCollective[3] = {0.53f, 0, 0.85f}; // a helicopter's second lever, leaning ahead
const float kRestCurl[3] = {20.0f, 25.0f, 20.0f};

enum { HOLD_NONE = 0, HOLD_GRIPS, HOLD_WHEEL, HOLD_STICK };
enum { SIT = 0, STAND };

struct Place
{
	const char* vehicle;  // the vehicle's model has this in its name
	int seat;             // the seat's number (dlls/h9_vehicle_calc.h Type::seats)
	const char* bone;     // the bone the seat is on
	int pose;
	float hip[3], foot[3]; // in that bone's space: the pelvis; between the soles, on the floor
	float face;            // degrees he faces to the left of the bone's x
	int hold;
	const char* holdBone;  // what he holds, in this bone's space
	float left[3], right[3], axis[3]; // HOLD_GRIPS: each hand's handle, its way (the thumb's end last)
	                                   // HOLD_NONE on his feet: where each hand rests, in the seat's bone.
	                                   // HOLD_STICK: right the stick, left the collective beside the seat (0 0 0: none)
	                                   // HOLD_WHEEL: left the wheel's middle, axis its normal toward him, right[0] its radius
	float reach;           // drawn no further away than this many units
	float lean = kLeanSit; // degrees his back leans forward
	float leanDown = 0;    //   and for each degree his gun points down
	float feet[2] = {kFeetApart, -kFeetApart}; // the left foot and the right, to the left of `foot`
	float splay = 0.14f;   // how far his knees go apart, sitting
};

const float kFar = 8000.0f, kNear = 2200.0f; // a gunner in the open is seen as far as the vehicle itself is of interest; a man in a cabin nearer

inline const Place* Places(int& n)
{
	static const Place p[] = {
#if H9_HATCH_MODELS
		{"st_tower", 0, "turret", STAND, {-16, 0, 39.2f}, {-15.5f, 0, 0}, 0, HOLD_GRIPS, "gun", {-4, 3.2f, 1.4f}, {-4, -3.2f, 1.4f}, {0, 0, 1}, kFar, 12, 0.1f}, // the MG Tower's
		{"st_atgun", 0, "turret", SIT, {-23.5f, 21, 17.6f}, {-3.5f, 21, 0}, 0, HOLD_GRIPS, "gun", {-9.5f, 24.4f, -3.5f}, {-9.5f, 17.6f, -3.5f}, {0, 0, 1}, kFar, 8, 0.1f, {5.5f, -4.5f}, 0.24f}, // the Anti-Tank Gun's
		{"st_truck", 1, "turret", STAND, {-11.5f, 0, 2}, {-11, 0, -37}, 0, HOLD_GRIPS, "gun", {1.6f, 3.2f, 0.2f}, {1.6f, -3.2f, 0.2f}, {0, 0, 1}, kFar, 12, 0.1f},
		{"st_apc", 1, "turret", STAND, {-12.4f, 0, 11}, {-12, 0, -28}, 0, HOLD_GRIPS, "gun", {-1.4f, 3.2f, 0.2f}, {-1.4f, -3.2f, 0.2f}, {0, 0, 1}, kFar, 12, 0.1f},
		{"st_buggy", 0, "hull", SIT, {4, 16, -1}, {35, 16, -11.3f}, 0, HOLD_WHEEL, "hull", {25, 16, 17.5f}, {6.7f, 0, 0}, {-0.741f, 0, 0.671f}, kFar, -4},
		{"st_buggy", 2, "hull", SIT, {4, -16, -1}, {35, -16, -11.3f}, 0, HOLD_NONE, "", {0, 0, 0}, {0, 0, 0}, {0, 0, 1}, kFar, -4},
		{"st_buggy", 1, "turret", STAND, {-9.2f, 0, 5}, {-8.8f, 0, -34}, 0, HOLD_GRIPS, "gun", {-3.55f, 3, -0.2f}, {-3.55f, -3, -0.2f}, {0, 0, 1}, kFar, 12, 0.1f},
		{"st_tank", 2, "cmd_ring", STAND, {-3.3f, 0, -1}, {-3, 0, -40}, 0, HOLD_GRIPS, "cmd_gun", {-2.8f, 3.2f, 0}, {-2.8f, -3.2f, 0}, {0, 0, 1}, kFar, 12, 0.1f},
		{"st_arty", 1, "turret", STAND, {-1, 25, 41.6f}, {-0.5f, 25, 3}, 0, HOLD_NONE, "", {11.5f, 30, 50.1f}, {11.5f, 20, 50.1f}, {0, 0, 1}, kFar, 4},
		{"st_heli", 0, "hull", SIT, {68, 14.5f, 43}, {89, 14.5f, 25.5f}, 0, HOLD_STICK, "hull", {71, 25, 47.6f}, {81.8f, 14.5f, 48.4f}, {-0.1f, 0, 1}, kNear, -4, 0, {3, -5}},
		{"st_heli", 1, "hull", SIT, {68, -14.5f, 43}, {89, -14.5f, 25.5f}, 0, HOLD_STICK, "hull", {71, -4, 47.6f}, {81.8f, -14.5f, 48.4f}, {-0.1f, 0, 1}, kNear, -4, 0, {5, -3}},
		{"st_heli", 2, "door_l_yaw", SIT, {0, -16.5f, -11}, {0, 3, -27.3f}, 90, HOLD_GRIPS, "door_l_pitch", {-3.2f, 0, 3}, {3.2f, 0, 3}, {0, 0, 1}, kFar, 12, 0.1f, {7, -7}, 0.42f},
		{"st_heli", 3, "door_r_yaw", SIT, {0, 16.5f, -11}, {0, -3, -27.3f}, -90, HOLD_GRIPS, "door_r_pitch", {3.2f, 0, 3}, {-3.2f, 0, 3}, {0, 0, 1}, kFar, 12, 0.1f, {7, -7}, 0.42f},
		{"st_heli", 4, "hull", SIT, {-26, 15, 43}, {-3, 15, 25.5f}, 0, HOLD_NONE, "", {0, 0, 0}, {0, 0, 0}, {0, 0, 1}, kNear, -4},
		{"st_heli", 5, "hull", SIT, {-26, -15, 43}, {-4, -15, 25.5f}, 0, HOLD_NONE, "", {0, 0, 0}, {0, 0, 0}, {0, 0, 1}, kNear, 6},
#else
		{"st_truck", 1, "turret", STAND, {-13, 0, -5}, {-13, 0, -41}, 0, HOLD_GRIPS, "gun", {-9.6f, 3.4f, 0.2f}, {-9.6f, -3.4f, 0.2f}, {0, 0, 1}, kFar, kLeanStand},
		{"st_buggy", 0, "hull", SIT, {1, 16, -2}, {33, 16, -11.3f}, 0, HOLD_WHEEL, "hull", {25, 16, 17.5f}, {6.7f, 0, 0}, {-0.741f, 0, 0.671f}, kFar},
		{"st_buggy", 2, "hull", SIT, {1, -16, -2}, {33, -16, -11.3f}, 0, HOLD_NONE, "", {0, 0, 0}, {0, 0, 0}, {0, 0, 1}, kFar},
		{"st_buggy", 1, "turret", STAND, {-9.5f, 0, -1}, {-8, 0, -34}, 0, HOLD_GRIPS, "gun", {-11.8f, 2.4f, -0.65f}, {-11.8f, -2.4f, -0.65f}, {0, 0, 1}, kFar, kLeanStand},
#endif
		{"st_truck", 3, "hull", SIT, {20, -30, 14}, {45, -30, 10}, 0, HOLD_NONE, "", {0, 0, 0}, {0, 0, 0}, {0, 0, 1}, kNear},
		{"st_supply", 0, "hull", SIT, {144, 28, 40}, {168, 28, 21}, 0, HOLD_WHEEL, "hull", {167, 28, 53}, {9.1f, 0, 0}, {-0.622f, 0, 0.783f}, kNear, -4},
		{"st_supply", 1, "hull", SIT, {144, -28, 40}, {168, -28, 21}, 0, HOLD_NONE, "", {0, 0, 0}, {0, 0, 0}, {0, 0, 1}, kNear, -4},
		{"st_vtol", 0, "hull", SIT, {43, 0, 58}, {66, 0, 40}, 0, HOLD_STICK, "hull", {48.8f, 11.4f, 61.5f}, {56.8f, 0, 62.4f}, {-0.1f, 0, 1}, kNear, -4, 0, {4, -4}},
		{"st_vtol", 1, "hull", SIT, {87, 0, 45}, {110, 0, 27}, 0, HOLD_STICK, "hull", {92.8f, 11.4f, 48.5f}, {100.8f, 0, 49.4f}, {-0.1f, 0, 1}, kNear, -4, 0, {4, -4}},
		{"st_gunship", 0, "hull", SIT, {69, 17, 43}, {94, 17, 25}, 0, HOLD_STICK, "hull", {72, 28, 47.6f}, {82.8f, 17, 48.4f}, {-0.1f, 0, 1}, kNear, -4},
		{"st_gunship", 1, "hull", SIT, {69, -17, 43}, {94, -17, 25}, 0, HOLD_STICK, "hull", {72, -6, 47.6f}, {82.8f, -17, 48.4f}, {-0.1f, 0, 1}, kNear, -4},
		{"st_gunship", 2, "door_l_yaw", SIT, {0, -16.5f, -11}, {0, 3.5f, -27.7f}, 90, HOLD_GRIPS, "door_l_pitch", {-3.6f, 0, 3.1f}, {3.6f, 0, 3.1f}, {0, 0, 1}, kFar, 12, 0.1f, {7, -7}, 0.42f},
		{"st_gunship", 3, "door_r_yaw", SIT, {0, 16.5f, -11}, {0, -3.5f, -27.7f}, -90, HOLD_GRIPS, "door_r_pitch", {3.6f, 0, 3.1f}, {-3.6f, 0, 3.1f}, {0, 0, 1}, kFar, 12, 0.1f, {7, -7}, 0.42f},
		{"st_gunship", 4, "hull", SIT, {-49, 15, 43}, {-24, 15, 25}, 0, HOLD_NONE, "", {0, 0, 0}, {0, 0, 0}, {0, 0, 1}, kNear, -4},
		{"st_gunship", 5, "hull", SIT, {-49, -15, 43}, {-24, -15, 25}, 0, HOLD_NONE, "", {0, 0, 0}, {0, 0, 0}, {0, 0, 1}, kNear, 6},
	};
	n = (int)(sizeof(p) / sizeof(p[0]));
	return p;
}

struct CrewRig
{
	bool ok;             // the legs and the right arm found: he can be posed
	h9fl::Rig arms;
	int n, pelvis;
	int leg[2][3];       // left, right: thigh, calf, foot
	unsigned char subLeg[2][kMaxBones];
	unsigned char lower[kMaxBones]; // the pelvis, what it hangs on and the legs: what does not turn with the chest
	Bone base[kMaxBones]; // the first frame: the pelvis at the origin, upright, facing +x
	Vec lFist;           // the left fist's middle in its hand's bone
	Vec lPinky;

	bool Read(const File& f);
};

inline bool CrewRig::Read(const File& f)
{
	ok = false;
	static Skeleton s;
	arms.Read(f);
	if (!arms.ok || !s.Read(f) || arms.footLeft < 0 || arms.footRight < 0)
		return false;
	n = s.n;
	// from each lowest bone up to the first bone the other one is under too
	unsigned char up[kMaxBones] = {};
	for (int b = arms.footRight; b >= 0; b = s.parent[b])
		up[b] = 1;
	pelvis = arms.footLeft;
	while (pelvis >= 0 && up[pelvis] == 0)
		pelvis = s.parent[pelvis];
	if (pelvis < 0)
		return false;
	const int low[2] = {arms.footLeft, arms.footRight};
	for (int k = 0; k < 2; k++)
	{
		int chain[kMaxBones], c = 0;
		for (int b = low[k]; b != pelvis && b >= 0; b = s.parent[b])
			chain[c++] = b;
		// down from the pelvis: the thigh is the first bone with a long way to the next, then the calf, then the foot
		int got = 0;
		for (int i = c - 1; i >= 1 && got < 2; i--)
			if (Len(Org(s.idle[chain[i]]) - Org(s.idle[chain[i - 1]])) > 5.0f)
			{
				leg[k][got++] = chain[i];
				if (got == 2)
					leg[k][2] = chain[i - 1];
			}
		if (got < 2 || s.parent[leg[k][1]] != leg[k][0] || s.parent[leg[k][2]] != leg[k][1])
			return false;
		s.Mark(leg[k][0], subLeg[k]);
	}
	for (int i = 0; i < n; i++)
		lower[i] = subLeg[0][i] != 0 || subLeg[1][i] != 0;
	for (int b = pelvis; b >= 0; b = s.parent[b])
		lower[b] = 1;
	// upright on the pelvis, its left thigh to the left
	const Vec at = Org(s.idle[pelvis]);
	Vec across = Org(s.idle[leg[0][0]]) - Org(s.idle[leg[1][0]]);
	across.z = 0;
	if (Len(across) < 0.5f)
		return false;
	const Vec neck = Org(s.idle[arms.right.neck]) - at;
	const Mat turn = Arc(across, V(0, 1, 0));
	const Mat right = Arc(turn * neck, V(0, 0, 1)) * turn;
	const Mat legs = turn;
	for (int i = 0; i < n; i++)
	{
		const Mat& m = subLeg[0][i] != 0 || subLeg[1][i] != 0 ? legs : right;
		Set(base[i], m * Rot(s.idle[i]), m * (Org(s.idle[i]) - at));
	}
	const PlayerArm& la = arms.left;
	if (arms.leftOk)
	{
		lPinky = la.side;
		const Vec& r = arms.fist;
		lFist = la.along * Dot(r, arms.along) + la.back * Dot(r, arms.back) + la.side * Dot(r, arms.pinky);
	}
	ok = true;
	return true;
}

// Two bones bent so that the third stands at `to`, the joint toward pole; the third keeps the turn given. What hangs on them follows.
inline void PoseLeg(const CrewRig& rig, int k, const Vec& to, const Vec& pole0, const Mat& foot, Bone* b)
{
	const int* l = rig.leg[k];
	const Vec S = Org(b[l[0]]), E = Org(b[l[1]]), H = Org(b[l[2]]);
	const float l1 = Len(E - S), l2 = Len(H - E);
	Vec d = to - S;
	float reach = fmaxf(fabsf(l1 - l2) + 0.5f, fminf((l1 + l2) * 0.995f, Len(d)));
	d = Unit(d);
	const Vec G = S + d * reach;
	Vec pole = pole0 - d * Dot(pole0, d);
	pole = Len(pole) > 1e-3f ? Unit(pole) : Unit(Cross(d, V(0, 1, 0)));
	const float at = (reach * reach + l1 * l1 - l2 * l2) / (2.0f * reach);
	const Vec E2 = S + d * at + pole * sqrtf(fmaxf(l1 * l1 - at * at, 0.0f));
	static Bone was[kMaxBones];
	memcpy(was, b, sizeof(Bone) * rig.n);
	// the thigh keeps its front (the knee's way) toward the pole
	const Vec front0 = Unit(E - (S + H) * 0.5f);
	(void)front0;
	Mat turn[3];
	turn[0] = Arc(E - S, E2 - S);
	turn[1] = Arc(turn[0] * (H - E), G - E2) * turn[0];
	turn[2] = foot * T(Rot(was[l[2]]));
	static unsigned char of[kMaxBones];
	for (int i = 0; i < rig.n; i++)
	{
		if (rig.subLeg[k][i] == 0)
			continue;
		const int p = rig.arms.parent[i];
		of[i] = i == l[0] ? 0 : i == l[1] ? 1 : i == l[2] ? 2 : of[p];
		const Vec o = i == l[0] ? S : i == l[1] ? E2 : i == l[2] ? G : Org(b[p]) + turn[of[p]] * (Org(was[i]) - Org(was[p]));
		Set(b[i], turn[of[i]] * Rot(was[i]), o);
	}
}

struct Hand
{
	bool on;        // it holds something (else it rests on the thigh)
	Vec at;         // where the fist's middle goes
	Mat turn;       // the hand bone's turn
	const float* curl;
};

// A hand's turn: its knuckles along kn, its little finger toward pinky.
inline Mat HandTurn(const CrewRig& rig, bool left, Vec kn, Vec pinky)
{
	pinky = Unit(pinky);
	kn = Unit(kn - pinky * Dot(kn, pinky));
	const Vec back = left ? Cross(kn, pinky) : Cross(pinky, kn);
	if (left)
		return Cols(kn, back, pinky) * T(Cols(rig.arms.left.along, rig.arms.left.back, rig.lPinky));
	return Cols(kn, back, pinky) * T(Cols(rig.arms.along, rig.arms.back, rig.arms.pinky));
}

// The man himself, who looks from `eye`: along ahead with `up` over him when his gun carries his eye (`gun`), else as he sits. His head is
// drawn to a point, and his neck and shoulders stand behind and under the eye, out of the way of his own hands on the gun.
struct OwnEye
{
	Vec eye, ahead, up;
	bool gun;
};
const float kOwnBack = 3.0f, kOwnDown = 7.0f;

// Where the two hands really came to, for the test.
struct Posed
{
	Vec want[2], got[2]; // left, right
	bool on[2];
	float moved;         // how far he was moved toward what he holds
};

// A man in a seat: `seat` and `held` the vehicle's bones the place names, as drawn (held may be the same); steer the front wheels' angle
// in degrees (to the left). Out his bones in the world.
inline bool PoseCrew(const CrewRig& rig, const Place& p, const Bone& seat, const Bone& held, float steer, Bone* b, Posed* out = nullptr, const OwnEye* own = nullptr)
{
	if (!rig.ok)
		return false;
	const Mat face = Turn(V(0, 0, 1), p.face * kDeg);
	const Mat R = Rot(seat) * face;
	const Vec leftW = Col(R, 1), up = Col(R, 2);
	const Vec floor = Rot(seat) * V(p.foot) + Org(seat);
	Vec hip = Rot(seat) * V(p.hip) + Org(seat);
	float lean = p.lean;
	if (p.leanDown > 0)
		lean += p.leanDown * fmaxf(0.0f, -asinf(fmaxf(-1.0f, fminf(1.0f, Dot(Rot(held) * (face * V(1, 0, 0)), up)))) / kDeg);
	const float lean0 = lean;
	// a gun that turns by itself: his chest follows it, his hips a little
	float twist = 0;
	if (p.hold == HOLD_GRIPS)
	{
		const Vec aim = T(R) * (Rot(held) * (face * V(1, 0, 0)));
		if (aim.x * aim.x + aim.y * aim.y > 0.01f)
			twist = fmaxf(-kTwistMost, fminf(kTwistMost, atan2f(aim.y, aim.x) / kDeg));
	}
	const Mat chest = R * Turn(V(0, 0, 1), twist * kDeg), hips = R * Turn(V(0, 0, 1), twist * kTwistHips * kDeg);
	const Vec fwd = Col(chest, 0), leftC = Col(chest, 1), seatF = Col(R, 0);
	Mat body = chest * Turn(V(0, 1, 0), lean * kDeg);

	Hand hand[2] = {}; // left, right
	const Mat H = Rot(held);
	if (p.hold == HOLD_GRIPS || p.hold == HOLD_STICK)
	{
		const Vec ahead = H * (face * V(1, 0, 0));
		for (int k = p.hold == HOLD_STICK && Len(V(p.left)) == 0.0f ? 1 : 0; k < 2; k++)
		{
			const Vec axis = H * Unit(p.hold == HOLD_STICK && k == 0 ? V(kCollective) : V(p.axis));
			hand[k].on = true;
			hand[k].at = H * V(k == 0 ? p.left : p.right) + Org(held);
			hand[k].turn = HandTurn(rig, k == 0, ahead, axis * -1.0f);
			hand[k].curl = h9fl::kCurl;
		}
	}
	else if (p.hold == HOLD_WHEEL)
	{
		const Vec n = H * Unit(V(p.axis)), mid = H * V(p.left) + Org(held);
		const Mat w = Turn(n, fmaxf(-kWheelMost, fminf(kWheelMost, steer)) * kDeg);
		const Vec across = w * Unit(leftW - n * Dot(leftW, n)), top = Cross(across, n) * -1.0f;
		const Vec rimUp = Dot(top, up) >= 0.0f ? top : top * -1.0f;
		for (int k = 0; k < 2; k++)
		{
			hand[k].on = true;
			hand[k].at = mid + across * (k == 0 ? p.right[0] : -p.right[0]);
			hand[k].turn = HandTurn(rig, k == 0, n * -1.0f, rimUp * -1.0f);
			hand[k].curl = h9fl::kCurl;
		}
	}

	const PlayerArm* const arm[2] = {&rig.arms.left, &rig.arms.right};
	const bool has[2] = {rig.arms.leftOk, true};
	const Vec fist[2] = {rig.lFist, rig.arms.fist};
	// moved toward what he holds until both wrists are within reach
	const Vec start = hip;
	for (int pass = 0; pass < 12; pass++)
	{
		Vec move = V(0, 0, 0);
		for (int k = 0; k < 2; k++)
		{
			if (!hand[k].on || !has[k])
				continue;
			const PlayerArm& a = *arm[k];
			const Vec shoulder = body * Org(rig.base[a.upper]) + hip;
			const float length = Len(Org(rig.base[a.fore]) - Org(rig.base[a.upper])) + Len(Org(rig.base[a.hand]) - Org(rig.base[a.fore]));
			const Vec to = hand[k].at - hand[k].turn * fist[k] - shoulder;
			const float over = Len(to) - length * kReachMost;
			const float near = length * kReachLeast - Len(to);
			if (over > 0.0f)
				move = move + Unit(to) * over;
			else if (near > 0.0f && p.hold == HOLD_GRIPS) // a raised gun's grips come down to his chest: he leans back
				move = move - fwd * near;
		}
		if (Len(move) < 0.05f)
			break;
		// standing at a gun his hips stay in the hatch: he leans to it, or back from it, from the waist, and only the rest moves him
		if (p.pose != SIT && p.hold == HOLD_GRIPS)
		{
			const float tall = fmaxf(8.0f, (Org(rig.base[rig.arms.right.upper])).z), ahead = Dot(move, fwd);
			const float to = fmaxf(lean0 - kLeanMost, fminf(lean0 + kLeanMost, lean + ahead * 0.7f / tall / kDeg));
			move = move - fwd * ((to - lean) * kDeg * tall / 0.7f);
			lean = to;
			body = chest * Turn(V(0, 1, 0), lean * kDeg);
		}
		hip = hip + move * 0.7f;
		const Vec moved = hip - start;
		if (Len(moved) > kMoveMost)
			hip = start + Unit(moved) * kMoveMost;
	}
	const Mat seated = hips * Turn(V(0, 1, 0), lean * kDeg);
	for (int i = 0; i < rig.n; i++)
	{
		const Mat& m = rig.lower[i] != 0 ? seated : body;
		Set(b[i], m * Rot(rig.base[i]), m * Org(rig.base[i]) + hip);
	}
	if (own != nullptr && rig.arms.head >= 0)
	{
		if (own->gun) // he tips with the gun, all of him, so that nothing of him comes before his eye at any height of it
		{
			const Mat tip = Arc(up, own->up);
			for (int i = 0; i < rig.n; i++)
				Set(b[i], tip * Rot(b[i]), tip * (Org(b[i]) - hip) + hip);
		}
		const Vec ahead = own->gun ? own->ahead : seatF, over = own->gun ? own->up : up, neck = Org(b[rig.arms.head]) - own->eye;
		Vec away = ahead * (own->gun ? -kOwnBack - Dot(neck, ahead) : -fmaxf(Dot(neck, ahead) + kOwnBack, 0.0f)) - over * fmaxf(Dot(neck, over) + kOwnDown, 0.0f);
		for (int pass = 0; pass < 12; pass++) // and no farther than his arms reach
			for (int k = 0; k < 2; k++)
			{
				if (!hand[k].on || !has[k])
					continue;
				const Vec to = hand[k].at - hand[k].turn * fist[k] - Org(b[arm[k]->upper]) - away;
				const float length = Len(Org(rig.base[arm[k]->fore]) - Org(rig.base[arm[k]->upper])) + Len(Org(rig.base[arm[k]->hand]) - Org(rig.base[arm[k]->fore]));
				away = away + Unit(to) * fmaxf(Len(to) - length * kReachMost, 0.0f);
			}
		for (int i = 0; i < rig.n; i++)
			if (own->gun || rig.lower[i] == 0)
				Set(b[i], Rot(b[i]), Org(b[i]) + away);
	}

	// the legs to the floor
	for (int k = 0; k < 2; k++)
	{
		const float side = k == 0 ? 1.0f : -1.0f;
		const Vec ankle = floor + leftW * p.feet[k] + up * kAnkle;
		const Vec pole = p.pose == SIT ? up * 0.85f + seatF * 0.55f + leftW * (side * p.splay) : seatF + leftW * (side * 0.25f);
		PoseLeg(rig, k, ankle, pole, R * Rot(rig.base[rig.leg[k][2]]), b);
	}

	// the arms
	for (int k = 0; k < 2; k++)
	{
		if (!has[k])
			continue;
		const float side = k == 0 ? 1.0f : -1.0f;
		const PlayerArm& a = *arm[k];
		if (!hand[k].on)
		{
			// flat on the thigh, a little behind the knee; standing, on the rim before him
			const Vec thigh = Org(b[rig.leg[k][0]]), knee = Org(b[rig.leg[k][1]]);
			const Vec along = Unit(knee - thigh);
			hand[k].at = p.pose == SIT ? thigh + (knee - thigh) * 0.72f + up * 5.0f : Rot(seat) * V(k == 0 ? p.left : p.right) + Org(seat);
			const Vec kn = p.pose == SIT ? along + leftW * (-0.35f * side) : fwd - leftW * (0.35f * side);
			hand[k].turn = HandTurn(rig, k == 0, kn, leftW * side);
			hand[k].curl = kRestCurl;
		}
		const Vec handBack = k == 0 ? a.back : rig.arms.back;
		// a hand at rest: its elbow out to the side on a rim, near the ribs on a thigh
		const Vec pole = own != nullptr && own->gun ? own->up * -1.0f + leftC * (side * 0.8f) - own->ahead * 0.2f
			: hand[k].on ? up * -1.0f + leftC * (side * 0.8f) - fwd * 0.2f
			: p.pose == SIT ? up * -1.0f + leftC * (side * 0.3f) - fwd * 0.4f : leftC * side - fwd * 0.3f - up * 0.15f;
		// a wrist past its limit leaves the hand turned less than wanted: the wrist is placed again for the turn it has, so the fist
		// stays on the handle and only its slant gives
		// (a fist may turn about its handle: its knuckles go the forearm's way, no more than kAboutMost from straight ahead)
		Mat used = hand[k].turn;
		Vec wrist;
		const Vec handle = hand[k].turn * (k == 0 ? rig.lPinky : rig.arms.pinky), ahead = hand[k].turn * (k == 0 ? a.along : rig.arms.along);
		for (int pass = 0; pass < 12; pass++)
		{
			if (hand[k].on && pass > 0 && pass < 6)
			{
				Vec f = Org(b[a.hand]) - Org(b[a.fore]);
				f = f - handle * Dot(f, handle);
				if (Len(f) > 1.0f)
				{
					const float turn = atan2f(Dot(Cross(ahead, f), handle), Dot(ahead, f));
					const Vec kn = Turn(handle, fmaxf(-kAboutMost * kDeg, fminf(kAboutMost * kDeg, turn))) * ahead;
					hand[k].turn = HandTurn(rig, k == 0, kn, handle);
				}
			}
			h9fl::PoseArm(a, rig.arms.parent, handBack, hand[k].at - used * fist[k], pole, hand[k].turn * handBack, &hand[k].turn, hand[k].curl, b, used, wrist);
			if (pass >= 3 && Len(wrist + used * fist[k] - hand[k].at) < 0.15f)
				break;
		}
		if (out != nullptr)
		{
			out->on[k] = p.hold == HOLD_STICK ? k == 1 || Len(V(p.left)) > 0.0f : p.hold != HOLD_NONE;
			out->want[k] = hand[k].at;
			out->got[k] = wrist + used * fist[k];
		}
	}

	// the head looks where he aims: level with what he holds
	if (rig.arms.head >= 0)
	{
		const Vec at = Org(b[rig.arms.head]);
		const Vec look = p.hold == HOLD_GRIPS ? H * (face * V(1, 0, 0)) : fwd;
		const Mat turn = Mix(Cols(V(1, 0, 0), V(0, 1, 0), V(0, 0, 1)), Arc(Col(body, 0), look), 0.8f);
		for (int i = 0; i < rig.n; i++)
			if (rig.arms.right.subHead[i] != 0)
				Set(b[i], turn * Rot(b[i]), turn * (Org(b[i]) - at) + at);
	}
	if (own != nullptr && rig.arms.head >= 0)
	{
		const Vec at = Org(b[rig.arms.head]);
		for (int i = 0; i < rig.n; i++)
			if (rig.arms.right.subHead[i] != 0)
				Set(b[i], Cols(V(0, 0, 0), V(0, 0, 0), V(0, 0, 0)), at);
	}
	if (out != nullptr)
		out->moved = Len(hip - start);
	return true;
}
} // namespace h9crew
