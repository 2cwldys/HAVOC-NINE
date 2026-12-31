// H9: the katana in its owner's own view while it is fought with by directions (common/h9_blade.h), with no engine: where the blade is
// held at any moment (Motion) and the two arms brought to it (ViewBlade). h9_blade_hud.cpp plays it, tests/bladepose_test.cpp tries it
// on the game's models and writes the pictures of it.
//
// v_katana.mdl's own three slashes are one and the same swing, so no direction can be seen in them, and an animation played from a file
// starts where the last one did not end. Here the blade has a place and a turn worked out for every frame from the fight's own state:
// each move starts from wherever the last one left the blade, and a cut grows while it is held. The model is the one TS has: the
// player's own hands, sleeves and blade stay (h9_hands.cpp, h9_ownweapons.cpp), and a model without a bone "katana" keeps its own slashes.
//
// SPACE: the view model's own: the eye the origin, x forward, y left, z up. The picture is about 12 wide and 9 high each way at x 12.
#pragma once

#include "h9_blade.h"
#include "h9_bonenames.h"
#include "h9_ctxanim_pose.h"

namespace h9bp
{
using namespace h9ca;
using h9blade::DIR_COUNT;

struct Grip // where the blade is: its hilt (the bone katana), the way to the tip, the way the edge faces
{
	Vec at;
	Mat turn; // columns: to the tip, the back of the blade, their cross
};

struct Key
{
	float at[3], tip[3], edge[3];
};

inline Grip Hold(const Key& k)
{
	Grip g;
	g.at = V(k.at);
	g.turn = Frame(V(k.tip), V(k.edge) * -1.0f);
	return g;
}

inline Grip Mix(const Grip& a, const Grip& b, float t)
{
	Grip g;
	t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
	g.at = a.at + (b.at - a.at) * t;
	g.turn = Mix(a.turn, b.turn, t);
	return g;
}

// Raised, half way through the cut (where it lands) and at its end; the way it is drawn further back as it is held; the guard
struct Move
{
	Key raise, mid, end;
	float back[3]; // the hilt's way at a full charge
	Key guard;
};

inline const Move& Of(int dir)
{
	static const Move s_moves[DIR_COUNT] = {
		{},
		// from the left: over the left shoulder, flat across, out at the right
		{{{12.0f, 4.5f, -4.0f}, {0.10f, 0.50f, 0.86f}, {0.75f, -0.60f, 0.2f}}, {{16.0f, -0.5f, -6.0f}, {0.90f, 0.10f, 0.42f}, {0.25f, -0.70f, -0.70f}},
			{{13.0f, -9.0f, -6.0f}, {0.66f, -0.70f, 0.26f}, {0.1f, -0.35f, -0.95f}}, {-1.2f, 1.4f, 0.8f},
			{{13.5f, 7.0f, -6.0f}, {0.22f, -0.30f, 0.93f}, {0.5f, 0.86f, 0.0f}}},
		// from the right
		{{{12.0f, -7.0f, -3.0f}, {0.05f, -0.52f, 0.85f}, {0.8f, 0.55f, 0.2f}}, {{16.0f, -1.5f, -6.0f}, {0.90f, -0.10f, 0.42f}, {0.25f, 0.75f, -0.65f}},
			{{13.0f, 7.0f, -6.5f}, {0.62f, 0.74f, 0.26f}, {-0.1f, 0.45f, -0.9f}}, {-1.0f, -0.6f, 0.6f},
			{{14.0f, -9.5f, -5.0f}, {0.22f, 0.36f, 0.91f}, {0.5f, -0.86f, 0.0f}}},
		// from above
		{{{12.0f, -2.0f, 3.0f}, {-0.30f, 0.22f, 0.93f}, {0.95f, 0.0f, 0.3f}}, {{16.0f, -1.5f, -5.0f}, {0.86f, 0.05f, 0.50f}, {0.5f, 0.0f, -0.86f}},
			{{13.5f, -1.5f, -9.0f}, {0.98f, 0.08f, 0.08f}, {0.0f, 0.0f, -1.0f}}, {-1.0f, 0.0f, 1.2f},
			{{14.0f, -8.0f, 4.4f}, {0.12f, 0.99f, 0.06f}, {0.3f, 0.0f, 0.95f}}},
		// the thrust: at the hip, the tip on him
		{{{9.5f, -6.0f, -4.6f}, {0.95f, 0.22f, 0.20f}, {0.2f, 0.0f, -1.0f}}, {{19.0f, -2.5f, -5.0f}, {0.96f, 0.10f, 0.24f}, {0.24f, 0.0f, -0.96f}},
			{{16.0f, -3.5f, -5.2f}, {0.96f, 0.12f, 0.24f}, {0.24f, 0.0f, -0.96f}}, {-1.8f, -0.4f, 0.0f},
			{{14.5f, -7.5f, -5.4f}, {0.15f, 0.98f, 0.06f}, {0.55f, 0.0f, -0.83f}}},
	};
	return s_moves[h9blade::IsDir(dir) ? dir : (int)h9blade::DIR_RIGHT];
}

// A knife's guard, in one hand: shorter, so nearer the middle
inline const Key& SmallGuard(int dir)
{
	static const Key s_keys[DIR_COUNT] = {{},
		{{14.0f, 3.5f, -5.6f}, {0.20f, -0.16f, 0.97f}, {0.5f, 0.86f, 0.0f}},
		{{14.0f, -8.5f, -5.0f}, {0.22f, 0.22f, 0.95f}, {0.5f, -0.86f, 0.0f}},
		{{14.0f, -5.5f, 1.8f}, {0.12f, 0.98f, 0.14f}, {0.3f, 0.0f, 0.95f}},
		{{14.0f, -5.5f, -5.6f}, {0.15f, 0.98f, 0.06f}, {0.55f, 0.0f, -0.83f}}};
	return s_keys[h9blade::IsDir(dir) ? dir : (int)h9blade::DIR_RIGHT];
}

// The way of a cut: 0 raised, 0.5 where it lands, 1 at its end, one curve through the three
inline Grip Along(int dir, float u, float drawn)
{
	const Move& m = Of(dir);
	Grip a = Hold(m.raise);
	const Grip b = Hold(m.mid), c = Hold(m.end);
	a.at = a.at + V(m.back) * drawn;
	const float x = u * 2.0f, y = u * 2.0f - 1.0f;
	Grip g;
	// u may be outside a half: the line through its two ends goes on
	const Vec p = a.at + (b.at - a.at) * x, q = b.at + (c.at - b.at) * y;
	g.at = p + (q - p) * u;
	struct L
	{
		static Mat Go(const Mat& a, const Mat& b, float t) // Mix, that goes on past its ends
		{
			if (t < 0.0f)
				return a * T(Mix(a, b, -t)) * a;
			if (t > 1.0f)
				return b * (T(a) * Mix(a, b, t - 1.0f));
			return Mix(a, b, t);
		}
	};
	g.turn = Mix(L::Go(a.turn, b.turn, x), L::Go(b.turn, c.turn, y), u);
	return g;
}

// ---- in time ---------------------------------------------------------------------------------------------------------------

const float kRaise = 0.20f;   // seconds until the blade is up
const float kGuardUp = 0.13f;
const float kFollow = 0.20f;  // from where it lands to the end of its way
const float kRest = 0.38f;    // and back to where TS holds it
const float kKnock = 0.30f;   // a stopped cut, or a guard that was hit

enum Stage
{
	STAGE_NONE = 0, // the model's own animation
	STAGE_RAISE,
	STAGE_STRIKE,
	STAGE_FOLLOW,
	STAGE_GUARD,
	STAGE_BOUNCE,   // the cut was stopped: the blade is thrown back
	STAGE_REST
};

struct Motion
{
	int stage, dir;
	bool one;     // a knife, in one hand
	float t;      // seconds in the stage
	float drawn;  // how far it is drawn back, 0..1
	float weight; // of this pose against the model's own, 0..1
	float breath, knock;
	Grip now, from; // where the blade is, and where it was as the stage began
	float fromWeight;

	void Clear() { *this = Motion(); }
	void Go(int s)
	{
		stage = s;
		t = 0.0f;
		from = now;
		fromWeight = weight;
	}

	void Stopped() // his cut met a blade
	{
		if (stage == STAGE_STRIKE || stage == STAGE_FOLLOW || stage == STAGE_RAISE)
			Go(STAGE_BOUNCE);
	}
	void Struck() { knock = 1.0f; } // a cut met his guard

	void Step(const h9blade::State& s, const h9blade::Numbers& n, float dt);
};

inline float Out(float x) // fast, then slow
{
	x = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
	return 1.0f - (1.0f - x) * (1.0f - x);
}

inline void Motion::Step(const h9blade::State& s, const h9blade::Numbers& n, float dt)
{
	using namespace h9blade;
	t += dt;
	breath += dt;
	knock *= expf(-dt * 11.0f);
	if (s.phase == PHASE_CHARGE)
	{
		if (stage != STAGE_RAISE || dir != s.dir)
		{
			dir = s.dir;
			drawn = 0.0f;
			Go(STAGE_RAISE);
		}
	}
	else if (s.phase == PHASE_STRIKE)
	{
		if (stage != STAGE_STRIKE && stage != STAGE_BOUNCE)
		{
			dir = s.dir;
			Go(STAGE_STRIKE);
			t = s.t < n.strike ? s.t : n.strike;
		}
	}
	else if (s.phase == PHASE_GUARD)
	{
		if (stage != STAGE_GUARD || dir != s.dir)
		{
			dir = s.dir;
			Go(STAGE_GUARD);
		}
	}
	else if (stage == STAGE_STRIKE)
		Go(STAGE_FOLLOW);
	else if (stage == STAGE_RAISE || stage == STAGE_GUARD || (stage == STAGE_FOLLOW && t >= kFollow) || (stage == STAGE_BOUNCE && t >= kKnock))
		Go(STAGE_REST);
	if (stage == STAGE_REST && t >= kRest)
		stage = STAGE_NONE, weight = 0.0f;
	if (stage == STAGE_NONE)
		return;

	const float strike = n.strike > 0.02f ? n.strike : 0.02f;
	Grip want = from;
	float k = 1.0f; // how much of "want" is reached, from where it was
	weight = 1.0f;
	switch (stage)
	{
	case STAGE_RAISE:
	{
		const float over = n.full > kRaise ? (t - kRaise) / (n.full - kRaise) : 1.0f;
		drawn = Ease(over);
		want = Along(dir, 0.0f, drawn);
		k = Out(t / kRaise);
		weight = fromWeight + (1.0f - fromWeight) * k;
		break;
	}
	case STAGE_STRIKE:
	{
		const float x = t < strike ? t / strike : 1.0f;
		want = Along(dir, 0.5f * x * (0.35f + 0.65f * x), drawn);
		k = Ease(x * 1.6f);
		weight = fromWeight + (1.0f - fromWeight) * k;
		break;
	}
	case STAGE_FOLLOW:
		want = Along(dir, 0.5f + 0.5f * Out(t / kFollow), drawn);
		k = Ease(t / (kFollow * 0.4f));
		break;
	case STAGE_GUARD:
		want = Hold(one ? SmallGuard(dir) : Of(dir).guard);
		k = Out(t / kGuardUp);
		weight = fromWeight + (1.0f - fromWeight) * k;
		break;
	case STAGE_BOUNCE: // back the way it came, a little past where it was raised, and the hands with it
	{
		want = Along(dir, 0.12f, 0.0f);
		want.at = want.at + V(-1.5f, 0.0f, 0.6f);
		k = Out(t / (kKnock * 0.7f));
		break;
	}
	case STAGE_REST:
		weight = fromWeight * (1.0f - Ease(t / kRest));
		break;
	}
	now = stage == STAGE_REST ? from : Mix(from, want, fromWeight <= 0.0f ? 1.0f : k);
	if (stage != STAGE_RAISE && stage != STAGE_GUARD)
		return;
	// held: he breathes, and his arms tremble a little once the blade is as far back as it goes
	const float tremble = stage == STAGE_RAISE && drawn >= 1.0f ? 0.05f : 0.0f;
	now.at = now.at + V(-1.6f * knock, 0.12f * sinf(breath * 1.1f) + tremble * sinf(breath * 31.0f), 0.2f * sinf(breath * 1.9f) + tremble * sinf(breath * 37.0f) - 0.5f * knock);
	now.turn = Turn(V(1, 0, 0), 0.012f * sinf(breath * 1.3f)) * Turn(V(0, 1, 0), 0.014f * sinf(breath * 1.9f) - 0.16f * knock) * now.turn;
}

// ---- the arms --------------------------------------------------------------------------------------------------------------

struct ViewBlade
{
	bool ok;
	int n, blade, hand[2], fore[2]; // right, left
	int hands; // that hold it: 1 or 2
	unsigned char under[2][kMaxBones], onBlade[kMaxBones];
	Mat handTurn[2]; // the hands from the blade, as the model's own idle has them
	Vec handAt[2];

	void Read(const File& f);
	// The model's own bones (its space) as its animation has them, brought to the blade's place
	void Apply(const Grip& g, float weight, Bone* b) const;
};

inline void ViewBlade::Read(const File& f)
{
	ok = false;
	static Skeleton s;
	if (!s.Read(f))
		return;
	n = s.n;
	blade = -1;
	const int names = f.I(144);
	for (int i = 0; i < n && blade < 0; i++)
		if (0 == strncmp((const char*)f.p + names + i * 112, "katana", 32) || 0 == strncmp((const char*)f.p + names + i * 112, "knife", 32)) // msscript's machete and baton
			blade = i;
	if (blade < 0 || s.parent[blade] < 0 || s.parent[s.parent[blade]] < 0)
		return;
	hand[0] = s.parent[blade];
	fore[0] = s.parent[hand[0]];
	hand[1] = -1;
	for (int i = 0; i < n; i++)
	{
		int chains = 0;
		for (int k = i + 1; k < n; k++)
			if (s.parent[k] == i)
				chains += s.ChainOf3(k);
		if (i != hand[0] && chains >= 4 && s.parent[i] >= 0)
			hand[1] = i;
	}
	if (hand[1] < 0)
		return;
	fore[1] = s.parent[hand[1]];
	s.Mark(blade, onBlade);
	const Mat inv = T(Rot(s.idle[blade]));
	for (int h = 0; h < 2; h++)
	{
		s.Mark(fore[h], under[h]);
		handTurn[h] = inv * Rot(s.idle[hand[h]]);
		handAt[h] = inv * (Org(s.idle[hand[h]]) - Org(s.idle[blade]));
	}
	hands = Len(handAt[1]) < 10.0f ? 2 : 1;
	ok = true;
}

inline void ViewBlade::Apply(const Grip& g, float weight, Bone* b) const
{
	if (!ok || weight <= 0.0f)
		return;
	static const float s_elbow[2][3] = {{-4.0f, -11.0f, -12.0f}, {-4.0f, 11.0f, -12.0f}}; // where the elbows are drawn to, behind and under the eye
	const float grip = 0.5f, roll = 1.25f; // the middle of the hilt over the bone; how far a hand turns round it to spare the wrist
	Grip was;
	was.at = Org(b[blade]);
	was.turn = Rot(b[blade]);
	const Grip to = Mix(was, g, weight);
	static Bone old[kMaxBones];
	memcpy(old, b, sizeof(Bone) * n);
	for (int h = 0; h < hands; h++)
	{
		// the hand on the hilt, as its animation has it going over to the grip of the idle
		const Mat oh = Rot(old[hand[h]]), inv = T(was.turn);
		const Vec ow = Org(old[hand[h]]), arm = Org(old[fore[h]]);
		Mat turn = to.turn * Mix(inv * oh, handTurn[h], weight);
		const Vec animAt = inv * (ow - was.at);
		Vec wrist = to.at + to.turn * (animAt + (handAt[h] - animAt) * weight);
		const float lower = Len(ow - arm);
		Vec e = V(s_elbow[h]); // it goes along with a hand that reaches over to the other side: no arm across the face
		e.y += h == 0 ? 1.6f * fmaxf(wrist.y - 4.0f, 0.0f) : 1.6f * fminf(wrist.y + 4.0f, 0.0f);
		const Vec target = arm + (e - arm) * weight;
		Vec hung = turn * (T(oh) * (arm - ow)); // the forearm as that hand would carry it
		const Vec axis = Col(to.turn, 0), way = target - wrist;
		const Vec p = Unit(hung - axis * Dot(hung, axis)), q = Unit(way - axis * Dot(way, axis));
		const Mat round = Turn(axis, roll * weight * Dot(axis, Cross(p, q))); // the sine of the angle between them: no side to jump over to
		const Vec middle = to.at + to.turn * V(0.0f, grip, 0.0f);
		turn = round * turn;
		wrist = middle + round * (wrist - middle);
		hung = round * hung;
		// the forearm turned the shortest way to its elbow: the wrist keeps the twist its own animation gave it
		const Vec elbow = wrist + Unit(target - wrist) * lower;
		const Mat fturn = Arc(hung, elbow - wrist) * turn * T(oh) * Rot(old[fore[h]]);
		for (int i = 0; i < n; i++)
			if (under[h][i] != 0 && onBlade[i] == 0 && i != fore[h])
				Set(b[i], turn * T(oh) * Rot(old[i]), wrist + turn * (T(oh) * (Org(old[i]) - ow)));
		Set(b[fore[h]], fturn, elbow);
	}
	for (int i = 0; i < n; i++)
		if (onBlade[i] != 0)
			Set(b[i], to.turn * T(was.turn) * Rot(old[i]), to.at + to.turn * (T(was.turn) * (Org(old[i]) - was.at)));
}

// ---- on the player's model, for the others ----------------------------------------------------------------------------------
//
// The raised blade and the guard are held for as long as they last, which TS has no animation for; the cut itself is TS's own (katana1 from
// the right, katana2 from the left, katana_air from above), into which this lets go. p_katana.mdl hangs on the bone "Bip01 DX Mano", so the
// right hand is put where it holds the blade right, and the left one where TS's katana_idle has it on the hilt. Only a model with TS's own
// skeleton is posed: the weapon hangs on no other.

struct BodyKey
{
	float hand[3], tip[3], edge[3]; // the right wrist from between the shoulders, forward, left and up, for an arm of 21.7 units
	float elbow[2][3];              // which way each elbow points, right and left
};

inline const BodyKey& BodyOf(int dir, bool guard)
{
	// Fitted by tests/bladepose_test.cpp fit: clear of the head and the body, no elbow behind the back, no wrist past what a wrist does; the sleeves clear of
	// the head's skin while he looks up and down and while his run leans him
	static const BodyKey s_keys[2][DIR_COUNT] = {
		{{},
			{{10.15f, 0.62f, -3.21f}, {-0.34f, 0.42f, 0.84f}, {0.85f, 0.53f, 0.02f}, {{-0.90f, -0.39f, 0.20f}, {-0.64f, 0.73f, -0.25f}}},
			{{6.62f, -10.08f, -0.02f}, {-0.42f, -0.34f, 0.84f}, {0.80f, 0.29f, -0.53f}, {{-0.95f, 0.28f, -0.14f}, {0.62f, -0.34f, -0.70f}}},
			{{10.09f, -10.68f, 5.95f}, {-0.55f, 0.07f, 0.84f}, {0.76f, -0.32f, 0.57f}, {{0.44f, -0.70f, -0.56f}, {0.66f, 0.67f, -0.33f}}},
			{{5.20f, -8.07f, -4.25f}, {0.94f, 0.23f, 0.24f}, {-0.33f, -0.37f, -0.87f}, {{-0.42f, -0.87f, -0.25f}, {-0.16f, 0.11f, -0.98f}}}},
		{{},
			{{10.23f, 0.81f, -2.77f}, {0.09f, 0.05f, 0.99f}, {0.56f, 0.68f, 0.48f}, {{-0.49f, -0.87f, -0.09f}, {-0.56f, 0.71f, 0.42f}}},
			{{11.79f, -10.57f, -3.62f}, {0.19f, 0.15f, 0.97f}, {0.92f, 0.22f, 0.33f}, {{-0.91f, 0.33f, 0.23f}, {-0.03f, 0.10f, -0.99f}}},
			{{10.29f, -8.55f, 7.51f}, {0.15f, 0.98f, 0.13f}, {0.89f, 0.32f, -0.34f}, {{0.59f, -0.81f, -0.02f}, {-0.09f, -0.32f, -0.94f}}},
			{{12.19f, -4.72f, -4.13f}, {0.36f, 0.91f, 0.22f}, {0.36f, 0.27f, -0.89f}, {{-0.79f, -0.53f, 0.31f}, {-0.28f, 0.93f, 0.25f}}}}};
	return s_keys[guard ? 1 : 0][h9blade::IsDir(dir) ? dir : (int)h9blade::DIR_RIGHT];
}

// A knife's: TS holds it in the left hand (p_knife.mdl hangs on "Bip01 SX Mano"), and the right one does what its animation has it do.
// `hand` and the second elbow are the left arm's.
inline const BodyKey& SmallBodyOf(int dir)
{
	static const BodyKey s_small[DIR_COUNT] = {{},
		{{12.00f, 9.01f, -3.99f}, {0.18f, -0.10f, 0.98f}, {-0.88f, -0.33f, -0.35f}, {{0.38f, -0.33f, 0.86f}, {-0.11f, 0.51f, -0.86f}}},
		{{13.00f, -4.00f, -4.00f}, {0.18f, 0.10f, 0.98f}, {-0.65f, 0.54f, -0.54f}, {{0.19f, 0.61f, 0.77f}, {-0.10f, 0.51f, -0.86f}}},
		{{14.03f, 5.21f, 9.17f}, {0.18f, -0.98f, 0.08f}, {-0.85f, 0.53f, -0.04f}, {{-0.68f, -0.58f, -0.46f}, {-0.46f, 0.61f, -0.65f}}},
		{{12.99f, 5.01f, -8.01f}, {0.20f, -0.98f, 0.05f}, {-0.30f, 0.95f, 0.13f}, {{-0.08f, 0.81f, 0.58f}, {-0.11f, 0.51f, -0.85f}}}};
	return s_small[h9blade::IsDir(dir) ? dir : (int)h9blade::DIR_RIGHT];
}

// The cuts TS has no animation for, and those let go in the air, where its only one would take the whole body over: the thrust, a held one from
// above, and all in a jump but the quick one from above. [0] is where it lands, [1] the end of its way; it starts from the raised blade
inline const BodyKey& SwingOf(int dir, int end)
{
	static const BodyKey s_swing[DIR_COUNT][2] = {{},
		{{{17.0f, -4.0f, -5.0f}, {0.97f, 0.10f, 0.22f}, {0.10f, -0.99f, 0.0f}, {{-0.25f, -0.70f, -0.67f}, {0.05f, 0.60f, -0.80f}}},
			{{11.5f, -13.0f, -8.0f}, {0.42f, -0.90f, 0.05f}, {-0.90f, -0.42f, -0.10f}, {{-0.60f, -0.60f, -0.50f}, {0.30f, 0.30f, -0.90f}}}},
		{{{17.0f, -4.0f, -5.0f}, {0.97f, -0.10f, 0.22f}, {0.10f, 0.99f, 0.0f}, {{-0.10f, -0.70f, -0.70f}, {-0.10f, 0.70f, -0.70f}}},
			{{13.0f, 2.0f, -8.0f}, {0.42f, 0.90f, 0.05f}, {-0.90f, 0.42f, -0.10f}, {{0.10f, -0.60f, -0.80f}, {-0.50f, 0.70f, -0.50f}}}},
		{{{17.0f, -5.0f, -1.0f}, {0.94f, 0.06f, 0.34f}, {0.34f, 0.0f, -0.94f}, {{-0.10f, -0.70f, -0.70f}, {-0.05f, 0.75f, -0.65f}}},
			{{13.5f, -4.5f, -12.0f}, {0.90f, 0.06f, -0.43f}, {-0.43f, 0.0f, -0.90f}, {{-0.50f, -0.80f, -0.30f}, {-0.40f, 0.85f, -0.30f}}}},
		{{{19.5f, -4.0f, -3.0f}, {0.99f, 0.10f, 0.06f}, {0.06f, 0.0f, -1.0f}, {{-0.20f, -0.75f, -0.60f}, {0.0f, 0.60f, -0.80f}}},
			{{17.5f, -4.5f, -4.0f}, {0.99f, 0.10f, 0.08f}, {0.08f, 0.0f, -1.0f}, {{-0.30f, -0.75f, -0.60f}, {0.0f, 0.60f, -0.80f}}}}};
	return s_swing[h9blade::IsDir(dir) ? dir : (int)h9blade::DIR_RIGHT][end];
}

const float kSwingLands = 0.15f, kSwingEnds = 0.34f, kSwingGoes = 0.44f; // seconds from letting go: he is hit, the end of its way, the arms let go

const float kBodyUp = 0.16f, kBodyDown = 0.14f; // seconds until the arms are there, and until they let go

struct BodyMotion // one player's
{
	int pose; // H9CA_BLADE_*, 0 none
	bool one; // a knife: `now` is the left hand
	float q, t, knock;
	Grip now, from; // the right hand, turned as the player looks, the arm 21.7 units
	Vec elbow[2], elbowFrom[2];
	int cut;   // the direction of a cut under way, 0 none
	float cutT;

	void Swing(int dir)
	{
		const BodyKey& k = BodyOf(dir, false);
		if (q < 0.3f) // a quick one: the blade was hardly up
		{
			now.at = V(k.hand);
			now.turn = Frame(V(k.tip), V(k.edge));
			elbow[0] = Unit(V(k.elbow[0]));
			elbow[1] = Unit(V(k.elbow[1]));
		}
		one = false;
		from = now;
		elbowFrom[0] = elbow[0];
		elbowFrom[1] = elbow[1];
		cut = dir;
		cutT = 0.0f;
	}

	void Step(int dir, bool guard, float dt) // dir 0: none
	{
		const int want = dir == 0 ? 0 : dir + (guard ? DIR_COUNT : 0);
		knock *= expf(-dt * 11.0f);
		if (want != 0 || cutT > kSwingGoes)
			cut = 0;
		if (cut != 0)
		{
			pose = 0;
			cutT += dt;
			q += dt / 0.06f;
			q = q > 1.0f ? 1.0f : q;
			const bool past = cutT > kSwingLands;
			const BodyKey &a = SwingOf(cut, 0), &z = SwingOf(cut, past ? 1 : 0);
			const float u = past ? (cutT - kSwingLands) / (kSwingEnds - kSwingLands) : cutT / kSwingLands, w = u < 1.0f ? u : 1.0f;
			const float e = past ? 1.0f - (1.0f - w) * (1.0f - w) : w * w * (2.0f - w); // gathers speed, and spends it past him
			Grip ga, gz;
			ga.at = V(a.hand), ga.turn = Frame(V(a.tip), V(a.edge));
			gz.at = V(z.hand), gz.turn = Frame(V(z.tip), V(z.edge));
			now = past ? Mix(ga, gz, e) : Mix(from, ga, e);
			for (int h = 0; h < 2; h++)
				elbow[h] = (past ? Unit(V(a.elbow[h])) : elbowFrom[h]) * (1.0f - e) + Unit(V(z.elbow[h])) * e;
			return;
		}
		if (want != pose && want != 0)
		{
			from = now;
			elbowFrom[0] = elbow[0];
			elbowFrom[1] = elbow[1];
			t = q <= 0.0f ? kBodyUp : 0.0f; // from nothing: the arms come up by q alone
		}
		pose = want;
		t += dt;
		q += pose != 0 ? dt / kBodyUp : -dt / kBodyDown;
		q = q < 0.0f ? 0.0f : (q > 1.0f ? 1.0f : q);
		if (pose == 0)
			return;
		const BodyKey& k = one ? SmallBodyOf(dir) : BodyOf(dir, guard);
		Grip g;
		g.at = V(k.hand);
		g.turn = Frame(V(k.tip), V(k.edge));
		const float e = Ease(t / kBodyUp);
		now = Mix(from, g, e);
		for (int h = 0; h < 2; h++)
			elbow[h] = elbowFrom[h] * (1.0f - e) + Unit(V(k.elbow[h])) * e;
	}
	void Struck() { knock = 1.0f; }
};

struct PlayerBlade
{
	bool ok;
	int n, upper[2], fore[2], hand[2]; // right, left
	unsigned char subUpper[2][kMaxBones], subFore[2][kMaxBones], subHand[2][kMaxBones];

	void Read(const File& f)
	{
		ok = false;
		static Skeleton s;
		if (!s.Read(f))
			return;
		n = s.n;
		static const char* const names[2][3] = {{"Bip01 DX Braccio superiore", "Bip01 DX Avambraccio", "Bip01 DX Mano"},
			{"Bip01 SX Braccio superiore", "Bip01 SX Avambraccio", "Bip01 SX Mano"}};
		for (int h = 0; h < 2; h++)
		{
			int* const to[3] = {&upper[h], &fore[h], &hand[h]};
			unsigned char* const sub[3] = {subUpper[h], subFore[h], subHand[h]};
			for (int j = 0; j < 3; j++)
				*to[j] = Named(f, names[h][j]);
			if (hand[h] < 0)
			{
				// a body with English names (MGS_Guard, Opfor, "soldier"): its left forearm is "Bip01 L Arm" in most, so what lies between is it
				char other[32];
				hand[h] = h9bones::English(names[h][2], other, sizeof(other)) ? Named(f, other) : -1;
				upper[h] = h9bones::English(names[h][0], other, sizeof(other)) ? Named(f, other) : -1;
				fore[h] = hand[h] >= 0 ? s.parent[hand[h]] : -1;
			}
			for (int j = 0; j < 3; j++)
			{
				if (*to[j] < 0)
					return;
				s.Mark(*to[j], sub[j]);
			}
			if (s.parent[hand[h]] != fore[h] || s.parent[fore[h]] != upper[h])
				return;
		}
		ok = true;
	}

	// The bones in the world; yaw: the way he looks, degrees
	bool Apply(const BodyMotion& m, float yaw, Bone* b) const;

private:
	int Named(const File& f, const char* name) const
	{
		for (int i = 0; i < n; i++)
			if (0 == strncmp((const char*)f.p + f.I(144) + i * 112, name, 32))
				return i;
		return -1;
	}
	void Arm(int h, const Vec& to, const Mat& turn, const Vec& elbow, float q, Bone* b) const;
};

inline void PlayerBlade::Arm(int h, const Vec& to, const Mat& turn, const Vec& elbow, float q, Bone* b) const
{
	const Vec S = Org(b[upper[h]]), E = Org(b[fore[h]]), H = Org(b[hand[h]]);
	const float l1 = Len(E - S), l2 = Len(H - E), arm = l1 + l2;
	if (l1 < 0.1f || l2 < 0.1f)
		return;
	Vec d = H + (to - H) * q - S;
	const float shortest = fabsf(l1 - l2) * 1.02f + 0.01f, reach = fmaxf(shortest, fminf(Len(d), arm * 0.995f));
	d = Unit(d);
	const Vec G = S + d * reach;
	const Vec pole = Unit(elbow), hs = Unit(H - S);
	Vec was = (E - S) - hs * Dot(E - S, hs);
	was = Len(was) > 0.2f ? Unit(was) : pole;
	Vec side = was * (1.0f - q) + pole * q;
	side = Unit(side - d * Dot(side, d));
	const float at = (reach * reach + l1 * l1 - l2 * l2) / (2.0f * reach);
	const Vec E2 = S + d * at + side * sqrtf(fmaxf(l1 * l1 - at * at, 0.0f));

	const Mat handWas = Rot(b[hand[h]]);
	const Mat hturn = Mix(handWas, turn, q);
	const Mat t1 = Arc(E - S, E2 - S);
	for (int i = 0; i < n; i++)
		if (subUpper[h][i] != 0)
			Set(b[i], t1 * Rot(b[i]), S + t1 * (Org(b[i]) - S));
	const Vec H1 = Org(b[hand[h]]);
	Mat t2 = Arc(H1 - E2, G - E2);
	// half of the hand's own twist about the forearm goes to the forearm, as in an arm
	const Vec axis = Unit(G - E2);
	const Mat left = hturn * T(t2 * Rot(b[hand[h]]));
	const Vec probe = Unit(Cross(axis, fabsf(axis.z) < 0.9f ? V(0, 0, 1) : V(1, 0, 0))), moved = left * probe;
	const Vec flat = moved - axis * Dot(moved, axis);
	if (Len(flat) > 0.05f)
	{
		const float a = atan2f(Dot(axis, Cross(probe, flat)), Dot(probe, flat));
		t2 = Turn(axis, 0.5f * sinf(a)) * t2; // no side to jump over to at a half turn
	}
	for (int i = 0; i < n; i++)
		if (subFore[h][i] != 0 && subHand[h][i] == 0)
			Set(b[i], t2 * Rot(b[i]), E2 + t2 * (Org(b[i]) - E2));
	const Mat t3 = hturn * T(Rot(b[hand[h]]));
	for (int i = 0; i < n; i++)
		if (subHand[h][i] != 0)
			Set(b[i], t3 * Rot(b[i]), G + t3 * (Org(b[i]) - H1));
}

inline bool PlayerBlade::Apply(const BodyMotion& m, float yaw, Bone* b) const
{
	if (!ok || m.q <= 0.0f)
		return false;
	const float q = Ease(m.q), a = yaw * kDeg;
	const Mat body = Cols(V(cosf(a), sinf(a), 0), V(-sinf(a), cosf(a), 0), V(0, 0, 1));
	const Vec S = Org(b[upper[0]]), E = Org(b[fore[0]]), H = Org(b[hand[0]]);
	const float scale = (Len(E - S) + Len(H - E)) / 21.72f;
	const Vec chest = (S + Org(b[upper[1]])) * 0.5f;
	// the blade in the right hand's space: the tip along its z, the edge along its x (p_katana.mdl); the left hand on the hilt (katana_idle)
	static const Mat s_blade = Frame(V(0.0f, -0.10f, 1.0f), V(1.0f, 0.0f, 0.0f));
	static const Mat s_left = {{{-0.506f, -0.837f, -0.208f}, {-0.862f, 0.501f, 0.078f}, {0.039f, 0.218f, -0.975f}}};
	const Vec leftAt = V(4.37f, 3.03f, -4.39f);
	Grip g = m.now;
	g.at = g.at + V(-1.8f * m.knock, 0.0f, -0.6f * m.knock);
	g.turn = Turn(V(0, 1, 0), -0.2f * m.knock) * g.turn;
	if (m.one)
	{
		// p_knife.mdl and p_sealknife.mdl in the left hand's space: the tip, and the flat of the blade across the edge
		static const Mat s_knife = Frame(V(0.507f, 0.241f, -0.828f), V(-0.862f, 0.140f, -0.487f));
		Arm(1, chest + (body * g.at) * scale, body * g.turn * T(s_knife), body * m.elbow[1], q, b);
		return true;
	}
	Arm(0, chest + (body * g.at) * scale, body * g.turn * T(s_blade), body * m.elbow[0], q, b);
	const Mat r = Rot(b[hand[0]]);
	Mat l = r * s_left;
	l = Frame(Col(l, 0), Col(l, 1)); // a rotation again, after the rounded numbers above
	Arm(1, Org(b[hand[0]]) + (r * leftAt) * scale, l, body * m.elbow[1], q, b);
	return true;
}
}
