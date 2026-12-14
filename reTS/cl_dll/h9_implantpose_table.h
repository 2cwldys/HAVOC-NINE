// H9: the left hand's gestures when an implant is used (h9_implantpose.cpp), as rows of the contextual animations' table: the same
// arm, the same poses (h9_ctxanim_pose.h), so they run on the view model's own left arm in first person and on the player model's
// in third person exactly as the wrist and the quick throw do. What a row adds to a Kind: how long it is wanted up, each finger
// curled on its own (two fingers out, a flat palm, a fist), and the forearm turned about itself on a player model (the ctxanim
// pose always turns the back of the hand to the face). tests/implantpose_test.cpp runs them on the game's models and writes a
// pose out for a picture.
#pragma once

#include "h9_ctxanim_table.h"
#include "h9_implantpose_calc.h" // GESTURE_*

namespace h9ip
{
using namespace h9ca;

// The contextual animations' number of a gesture: above the 15 that travel in playerclass, so it is never sent nor read from
// the server, and h9_ctxanim.cpp tells it from its own rows by this alone.
const int KIND_BASE = 16;
inline int KindOf(int gesture) { return gesture > GESTURE_NONE && gesture < GESTURE_COUNT ? KIND_BASE + gesture : 0; }
inline int GestureOf(int kind) { return kind > KIND_BASE && kind < KIND_BASE + GESTURE_COUNT ? kind - KIND_BASE : GESTURE_NONE; }
inline bool IsKind(int kind) { return GestureOf(kind) != GESTURE_NONE; }

struct Row
{
	Kind kind;
	float want;             // seconds it is wanted up; it then goes down in kind.down (up to about 0.6 s in all)
	float viewCurl[4][3];   // first person: each finger, the index to the little one, its three joints in degrees
	float playerCurl[4][3]; // third person, a hand with finger bones (the kind's player curl is the default these replace)
	float twist;            // third person: the forearm and hand turned about the forearm, degrees
};

// the thumb as the wrist's fist has it, and laid along the side of an open hand
#define H9IP_THUMB_FIST {{0.75f, -0.45f, -0.45f}, {0.45f, 0.35f, -0.85f}, {0.10f, 0.90f, -0.45f}}
#define H9IP_THUMB_OPEN {{0.55f, -0.80f, -0.20f}, {0.80f, -0.60f, -0.05f}, {0.90f, -0.45f, 0.0f}}
#define H9IP_CURL_FIST {72, 98, 62}
#define H9IP_CURL_FLAT {4, 6, 4}

static const Row kRows[GESTURE_COUNT] = {
	{},
	{
		// the temple: the hand comes up at the left of the picture, the index and middle finger out and pointing up and in at
		// the side of the head, the ring and little finger and the thumb folded; the weapon dips a little
		{
			"temple", 0.17f, 0.22f,
			{
				{12.0f, 7.5f, -3.0f}, {-0.35f, -0.45f, 0.82f}, {0.10f, 0.95f, 0.30f}, -15.0f, H9IP_CURL_FIST,
				H9IP_THUMB_FIST,
				{4, 11, -26}, {7, 12, -24},
				{-0.4f, -0.5f, -1.2f}, 4, -3,
			},
			{
				{0.12f, 0.08f, 0.40f}, {0.20f, 1.0f, 0.30f}, 50, H9IP_CURL_FIST, 120, H9IP_THUMB_FIST,
				-4, -8,
			},
			{0, 0, 0}, 0.0f, 0.0f, false,
			nullptr, nullptr, 0.0f, 0.0f, 1.0f,
		},
		0.38f,
		{{4, 6, 4}, {6, 8, 4}, H9IP_CURL_FIST, H9IP_CURL_FIST},
		{{0, 5, 5}, {0, 5, 5}, H9IP_CURL_FIST, H9IP_CURL_FIST},
		180.0f,
	},
	{
		// the palm: the forearm forward and up at the left, the hand bent back with the palm to the front, the fingers together
		{
			"palm", 0.16f, 0.22f,
			{
				{16.0f, 5.0f, -4.5f}, {0.80f, -0.15f, 0.58f}, {-0.60f, 0.0f, 0.80f}, -55.0f, H9IP_CURL_FLAT,
				H9IP_THUMB_OPEN,
				{4, 11, -26}, {9, 12, -24},
				{-0.3f, -0.6f, -1.0f}, 4, -4,
			},
			{
				{0.80f, 0.20f, 0.10f}, {-0.10f, 0.70f, -0.70f}, -70, H9IP_CURL_FLAT, 0, H9IP_THUMB_OPEN,
				0, 0,
			},
			{0, 0, 0}, 0.0f, 0.0f, false,
			nullptr, nullptr, 0.0f, 0.0f, 1.0f,
		},
		0.34f,
		{H9IP_CURL_FLAT, H9IP_CURL_FLAT, H9IP_CURL_FLAT, H9IP_CURL_FLAT},
		{H9IP_CURL_FLAT, H9IP_CURL_FLAT, H9IP_CURL_FLAT, H9IP_CURL_FLAT},
		0.0f,
	},
	{
		// the fist: the forearm upright at the lower left, the fist clenched hard with the knuckles up and to the eye
		{
			"fist", 0.15f, 0.22f,
			{
				{13.0f, 5.5f, -4.2f}, {0.30f, -0.25f, 0.92f}, {-0.90f, 0.20f, 0.30f}, 15.0f, {80, 105, 70},
				H9IP_THUMB_FIST,
				{4, 11, -26}, {8, 12, -24},
				{-0.3f, -0.4f, -1.0f}, 3, -3,
			},
			{
				{0.45f, 0.05f, 0.04f}, {0.30f, 0.60f, -0.70f}, 15, {80, 105, 70}, 245, H9IP_THUMB_FIST,
				-6, 0,
			},
			{0, 0, 0}, 0.0f, 0.0f, false,
			nullptr, nullptr, 0.0f, 0.0f, 1.0f,
		},
		0.36f,
		{{80, 105, 70}, {80, 105, 70}, {80, 105, 70}, {80, 105, 70}},
		{{80, 105, 70}, {80, 105, 70}, {80, 105, 70}, {80, 105, 70}},
		0.0f,
	},
	{
		// the chest: the hand pressed flat to the middle of the chest, low in the picture, the fingers pointing right
		{
			"chest", 0.18f, 0.24f,
			{
				{9.0f, 4.5f, -4.3f}, {0.10f, -0.97f, -0.15f}, {0.35f, 0.0f, 0.94f}, 10.0f, H9IP_CURL_FLAT,
				H9IP_THUMB_OPEN,
				{4, 11, -26}, {6, 10, -26},
				{-0.4f, -0.4f, -1.2f}, 4, -3,
			},
			{
				{0.16f, -0.18f, -0.26f}, {0.0f, 0.90f, -0.40f}, 0, H9IP_CURL_FLAT, 20, H9IP_THUMB_OPEN,
				8, -4,
			},
			{0, 0, 0}, 0.0f, 0.0f, false,
			nullptr, nullptr, 0.0f, 0.0f, 1.0f,
		},
		0.40f,
		{H9IP_CURL_FLAT, H9IP_CURL_FLAT, H9IP_CURL_FLAT, H9IP_CURL_FLAT},
		{{10, 10, 5}, {10, 10, 5}, {10, 10, 5}, {10, 10, 5}},
		180.0f,
	},
};

#undef H9IP_THUMB_FIST
#undef H9IP_THUMB_OPEN
#undef H9IP_CURL_FIST
#undef H9IP_CURL_FLAT

// ---- what a row adds to the ctxanim pose, after ViewArm::Apply and PlayerArm::Apply -------------------------------------------

// First person, the view model's own space, the arm just posed and showing (p past kSwap): each finger curled on its own.
inline void View(const ViewArm& a, int gesture, Bone* b)
{
	if (!a.ok || gesture <= GESTURE_NONE || gesture >= GESTURE_COUNT)
		return;
	const Row& r = kRows[gesture];
	const Mat palm = Rot(b[a.hand]) * a.handFrame;
	const Vec side = Col(palm, 1);
	for (int i = 0; i < a.fingers; i++)
	{
		const float* curl = r.viewCurl[i < 4 ? i : 3];
		float t = 0.0f;
		for (int j = 0; j < 3; j++)
		{
			const int x = a.finger[i][j], from = j > 0 ? a.finger[i][j - 1] : a.hand;
			t += curl[j];
			Set(b[x], Turn(side, t * kDeg) * palm * T(a.loc[x]), Rot(b[from]) * a.off[x] + Org(b[from]));
		}
	}
}
// Third person, the bones in the world just posed by PlayerArm::Apply at q: the forearm and hand turned about the forearm, and
// (a hand with finger bones) each finger curled on its own, mixed by q as the pose is. A hand without finger bones closes by
// the kind's fist alone (FistBegin).
inline void Player(const PlayerArm& a, int gesture, float q, Bone* b)
{
	if (!a.ok || q <= 0.0f || gesture <= GESTURE_NONE || gesture >= GESTURE_COUNT)
		return;
	const Row& r = kRows[gesture];
	if (r.twist != 0.0f)
	{
		const Vec e = Org(b[a.fore]);
		const Mat t = Turn(Org(b[a.hand]) - e, r.twist * kDeg * q);
		for (int i = 0; i < a.n; i++)
			if (i == a.fore || a.subHand[i] != 0)
				Set(b[i], t * Rot(b[i]), e + t * (Org(b[i]) - e));
	}
	if (a.soft || a.thumb < 0)
		return;
	// the fingers in order from the thumb: the index first
	int order[6];
	for (int i = 0; i < a.fingers && i < 6; i++)
	{
		int at = i;
		const float d = Len(Org(b[a.finger[i][0]]) - Org(b[a.thumbBone[0]]));
		for (; at > 0 && Len(Org(b[a.finger[order[at - 1]][0]]) - Org(b[a.thumbBone[0]])) > d; at--)
			order[at] = order[at - 1];
		order[at] = i;
	}
	const Mat rh = Rot(b[a.hand]);
	const Vec axis = Col(rh * Cols(a.along, a.side, a.back), 1);
	for (int k = 0; k < a.fingers && k < 6; k++)
	{
		const int i = order[k];
		const float* curl = r.playerCurl[k < 4 ? k : 3];
		float t = 0.0f;
		for (int j = 0; j < a.fingerLen[i]; j++)
		{
			const int x = a.finger[i][j], from = j > 0 ? a.finger[i][j - 1] : a.hand;
			t += curl[j < 2 ? j : 2];
			const Vec o = Rot(b[from]) * a.off[x] + Org(b[from]);
			Set(b[x], Mix(Rot(b[x]), Turn(axis, t * kDeg) * rh * a.restFromHand[x], q), o);
		}
	}
}
} // namespace h9ip
