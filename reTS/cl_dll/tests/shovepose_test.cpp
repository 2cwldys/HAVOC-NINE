/*
shovepose_test.cpp -- the shove and the press (h9_shovepose_calc.h, their rows H9CA_SHOVE and H9CA_PRESS in h9_ctxanim_table.h)
on model files as they are on disk

  shovepose_test player <folder>   every .mdl under it as a player model: both arms, the spine and the legs found, and for the
                                   shove and the press the sweep out from 0 to 1 and back with the hands empty, the right one
                                   holding something and akimbo (a gun in each), from the model's first frame and with the held
                                   arms out ahead, facing two ways; then each run in frames over what the hand may be doing when
                                   it comes (nothing, the wrist, the throw, each implant gesture), that staying up, going down
                                   or coming up under it
  shovepose_test view <folder>     every v_*.mdl under it: the sweep out and back as the game poses it, as one with no left
                                   arm, and akimbo, and the runs as above
    A model with no arm to push with is listed, not a failure; one with no spine and legs found pushes with its arms alone.
    Failures, at any step: a bone that is no rotation; a bone that is no longer as far from its parent as it was (a stretched
    or broken arm); a bone that moves and is not in an arm that moves (all may move when the body drives, the shove's alone); a
    bone that jumps from one step to the next; a pose at 0, or back at 0, that is not the model's own; a pose that is not the
    same turned with the model; the body leaning more than kLeanMost; a foot that slides; a bone gone through the floor (below
    the lowest bone it started from). At the peak: a palm not out in front of the chest (the shove's nearly straight), facing
    forward, the fingers up; a held hand turned less than kTiltLeast or more than kTiltMost by the shove, or turned at all by the
    press; a held hand not gone forward enough (akimbo kAheadBoth); the two palms crossed; the press moving both arms, or
    reaching as far as the shove; the shove leaning less than kLeanLeast with a spine and legs. First person, at the peak: the
    shove's left hand less than kViewReach further from the eye or more than kViewRise higher; the shove's weapon less than
    kViewAhead forward, or lower than it was; akimbo either gun less than kViewAheadBoth forward (the press: the left less than
    kViewPoke, the right moved); the press's weapon moving more than kViewStill; the press's hand reaching as far as the shove's. In the runs: a jump from
    one frame to the next, the first and the last of the pulse included, and a shove or a press that does not take its time
    (0.55 to 0.65 s, 0.30 to 0.40 s). Exit code 1.

  shovepose_test pose player <model> <bones> <p> <hold 0|1|2> <out 0|1> <bones out> [press]
  shovepose_test pose view <model> <bones> <p> <bones out> [press] [akimbo]
  shovepose_test run <player|view> <model> <bones> <under kind> <mode 0|1|2> <t> <hold> <bones out> [press] [akimbo]
    One pose of one model, for a picture: bones is n x 3 x 4 floats (the world with the player facing +x, or the view model's
    space), out come the posed ones. hold: 0 empty, 1 the right hand, 2 akimbo. out: 1 on the way out (the wind-up), 0 back.
    "run": t seconds into a pulse that came over the animation under (mode 0 it stays up, 1 it goes down, 2 it comes up).
*/

#include "h9_ctxanim_table.h"
#include "h9_implantpose_table.h"
#include "h9_shovepose_calc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <filesystem>

using namespace h9ca;
namespace fs = std::filesystem;

static bool Load(const fs::path& p, std::vector<unsigned char>& d)
{
	FILE* f = fopen(p.string().c_str(), "rb");
	if (f == nullptr)
		return false;
	fseek(f, 0, SEEK_END);
	d.resize((size_t)ftell(f));
	fseek(f, 0, SEEK_SET);
	const bool ok = d.empty() || fread(d.data(), 1, d.size(), f) == d.size();
	fclose(f);
	return ok && d.size() > 244 && 0 == memcmp(d.data(), "IDST", 4);
}

static bool IsRotation(const Bone& b)
{
	for (int i = 0; i < 3; i++)
		for (int j = i; j < 3; j++)
		{
			const float d = b[0][i] * b[0][j] + b[1][i] * b[1][j] + b[2][i] * b[2][j];
			if (!(fabsf(d - (i == j ? 1.0f : 0.0f)) < 0.01f))
				return false;
		}
	return true;
}

static bool IsFolded(const Bone& b)
{
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			if (b[i][j] != 0.0f)
				return false;
	return true;
}

static float RotGap(const Mat& a, const Mat& b)
{
	float g = 0.0f;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			g = fmaxf(g, fabsf(a.m[i][j] - b.m[i][j]));
	return g;
}

static const int kSteps = 200;
static const float kJump = 1.5f;     // units a bone may go in one step, 1/200 of the way
static const float kStretch = 0.02f; // a bone's distance to its parent kept to this share (and 0.05 units)
static const float kTurned = 0.05f;  // a turn matches its copy to this much of each part of the rotation, and 0.1 units
static const float kAim = 0.01f;     // a held hand's turn kept to this much of each part of the rotation (about half a degree)

static const float kOut[2] = {0.62f, 0.50f};   // a palm's wrist at least this many arm lengths ahead of its shoulder, out (shove, press)
static const float kStraight = 0.85f;          // the shove's at least this far from it (the arm nearly straight)
static const float kAhead[2] = {0.30f, 0.12f}; // what is held goes at least this many arm lengths forward
static const float kAheadOut[2] = {0.25f, 0.05f}; //   an arm already straight out ahead (aiming) by the body alone
static const float kAheadBoth[2] = {0.45f, 0.20f};    // akimbo: each gun in the shove, the left one in the press
static const float kAheadBothOut[2] = {0.32f, 0.10f}; //   the arms already straight out ahead
static const float kTiltLeast = 10.0f, kTiltMost = 30.0f; // degrees a held hand is turned at the shove's peak
// first person
static const float kViewReach = 1.0f;   // units the shove's left hand goes further from the eye than it was, at least
static const float kViewRise = 6.0f;    //   and at most this much higher than where it comes into the picture (its row's rise), or was
static const float kViewAhead = 4.0f;   // units the shove's weapon goes forward, at least, and never lower than it was
static const float kViewAheadBoth = 7.0f; // akimbo: each gun in the shove
static const float kViewPoke = 3.0f;    //   the left gun in the press (the right one stays)
static const float kViewStill = 1.5f;   // units the press's weapon moves at most
static const float kFrame = 0.001f;            // seconds a frame, for a run over another animation
static const float kTime[2][2] = {{0.55f, 0.65f}, {0.30f, 0.40f}};
static const float kLeanLeast = 8.0f;          // the shove's lean at its peak, degrees (a model with a spine and legs found)
static const float kFoot = 0.05f;              // units a foot may move
static const float kFloor = 0.5f;              // units a bone may go below the lowest of the pose it started from
static const char* const kHoldName[3] = {"empty-handed", "holding", "akimbo"};

static const int kPulse[2] = {H9CA_SHOVE, H9CA_PRESS};
static const Kind& Row(int pulse) { return kKinds[kPulse[pulse]]; }
static const Kind& RowOf(int kind) { return h9ip::IsKind(kind) ? h9ip::kRows[h9ip::GestureOf(kind)].kind : kKinds[kind]; }

// the animations a pulse may come over: none, the wrist, the throw, each implant gesture
static int Unders(int* u)
{
	int n = 0;
	u[n++] = H9CA_NONE;
	u[n++] = H9CA_WRIST;
	u[n++] = H9CA_THROW;
	for (int g = 1; g < h9ip::GESTURE_COUNT; g++)
		u[n++] = h9ip::KindOf(g);
	return n;
}
static const char* NameOf(int kind) { return kind == H9CA_NONE ? "nothing" : RowOf(kind).name; }

// the model's first frame turned by yaw degrees about the origin
static void Turned(const Skeleton& s, float yaw, Bone* b)
{
	const Mat r = Turn(V(0, 0, 1), yaw * kDeg);
	for (int i = 0; i < s.n; i++)
		Set(b[i], r * Rot(s.idle[i]), r * Org(s.idle[i]));
}

// a pose of a left arm held out ahead at the shoulder, as aiming a gun
static PlayerPose Aim()
{
	PlayerPose a = {};
	a.wrist[0] = 0.93f;
	a.wrist[1] = -0.12f;
	a.wrist[2] = 0.05f;
	a.elbow[1] = 0.5f;
	a.elbow[2] = -1.0f;
	return a;
}

// The bones a pulse may move: the arms that move (with their clavicles), and all of it when the body drives
static bool MayMove(const h9sh::Rig& r, int done, int i)
{
	for (int side = 0; side < 2; side++)
		if ((done & (1 << side)) != 0 && (r.Arm(side).subUpper[i] != 0 || (r.clavicle[side] >= 0 && r.subClavicle[side][i] != 0)))
			return true;
	return (done & 4) != 0;
}

// the model's first frame, with aim the held arms out ahead; then all turned by yaw degrees about the origin
static void Start(const Skeleton& s, const h9sh::Rig& r, float yaw, int hold, bool aim, Bone* in)
{
	Turned(s, 0.0f, in);
	Vec glow;
	if (aim && hold != h9sh::HOLD_NONE && r.right.ok)
		r.right.Apply(h9sh::Mirror(Aim()), 1.0f, 0.0f, in, glow);
	if (aim && hold == h9sh::HOLD_BOTH && r.left.ok)
		r.left.Apply(Aim(), 1.0f, 0.0f, in, glow);
	const Mat t = Turn(V(0, 0, 1), yaw * kDeg);
	for (int i = 0; i < s.n; i++)
		Set(in[i], t * Rot(in[i]), t * Org(in[i]));
}

// how far the upper body leans from where it was, degrees (forward more than 0)
static float LeanOf(const h9sh::Rig& r, const Bone* in, const Bone* b, const Vec& fwd)
{
	const int neck = r.left.ok ? r.left.neck : r.right.neck;
	if (r.pivot < 0 || neck < 0)
		return 0.0f;
	const Vec a = Unit(Org(in[neck]) - Org(in[r.pivot])), c = Unit(Org(b[neck]) - Org(b[r.pivot]));
	const float angle = acosf(fmaxf(-1.0f, fminf(1.0f, Dot(a, c)))) / kDeg;
	return Dot(c - a, fwd) >= 0.0f ? angle : -angle;
}

// One pose's checks that hold at any step: rotations, lengths, what moves, the lean, the feet, the floor
static std::string Sound(const Skeleton& s, const h9sh::Rig& r, int kind, int done, const Bone* in, const Bone* b, const Vec& fwd, float p)
{
	char text[220];
	if (kind == H9CA_PRESS && (done & 4) != 0)
		return "the press moves the body";
	float floor = 1e9f;
	for (int i = 0; i < s.n; i++)
		floor = fminf(floor, Org(in[i]).z);
	for (int i = 0; i < s.n; i++)
	{
		if (!IsRotation(b[i]))
		{
			snprintf(text, sizeof(text), "bone %d is no rotation at %.3f", i, p);
			return text;
		}
		const int pa = s.parent[i];
		if (pa >= 0)
		{
			const float rest = Len(Org(in[i]) - Org(in[pa])), now = Len(Org(b[i]) - Org(b[pa]));
			if (fabsf(now - rest) > fmaxf(0.05f, kStretch * rest))
			{
				snprintf(text, sizeof(text), "bone %d is %.2f units from its parent, not %.2f, at %.3f", i, now, rest, p);
				return text;
			}
		}
		if (!MayMove(r, done, i) && 0 != memcmp(b[i], in[i], sizeof(Bone)))
		{
			snprintf(text, sizeof(text), "bone %d moves and is in no arm that moves, at %.3f", i, p);
			return text;
		}
		if (Org(b[i]).z < floor - kFloor)
		{
			snprintf(text, sizeof(text), "bone %d goes %.2f units through the floor at %.3f", i, floor - Org(b[i]).z, p);
			return text;
		}
	}
	const float lean = LeanOf(r, in, b, fwd);
	if (fabsf(lean) > h9sh::kLeanMost)
	{
		snprintf(text, sizeof(text), "the body leans %.1f degrees at %.3f", lean, p);
		return text;
	}
	for (int k = 0; k < r.legs; k++)
	{
		const int c = r.leg[k].c;
		if (Len(Org(b[c]) - Org(in[c])) > kFoot || RotGap(Rot(b[c]), Rot(in[c])) > kTurned)
		{
			snprintf(text, sizeof(text), "foot %d slides %.2f units at %.3f", c, Len(Org(b[c]) - Org(in[c])), p);
			return text;
		}
	}
	return std::string();
}

// The pulse from 0 out to 1 and back to 0, in steps: each step sound and no jump; the same turned with the model; and at the peak
// the hands where they should be
static float AngleOf(const Mat& m)
{
	const float c = (m.m[0][0] + m.m[1][1] + m.m[2][2] - 1.0f) * 0.5f;
	return acosf(fmaxf(-1.0f, fminf(1.0f, c))) / kDeg;
}

static std::string Sweep(const Skeleton& s, const h9sh::Rig& r, int pulse, int hold, bool aim, float yaw, float* leanAt, float* reach)
{
	static Bone in[kMaxBones], was[kMaxBones], b[kMaxBones], b0[kMaxBones], peak[kMaxBones];
	const size_t bytes = sizeof(Bone) * s.n;
	const int kind = kPulse[pulse];
	char text[220];
	Start(s, r, yaw, hold, aim, in);
	memcpy(b, in, bytes);
	if (h9sh::Pose(kind, r, Row(pulse).player, 0.0f, true, yaw, hold, b) != 0 || 0 != memcmp(b, in, bytes))
		return "moves at 0";
	const Mat turn = Turn(V(0, 0, 1), yaw * kDeg);
	const Vec fwd = h9sh::Forward(yaw), up = V(0, 0, 1);
	memcpy(was, in, bytes);
	int done = 0, peakDone = 0;
	for (int step = 1; step <= 2 * kSteps; step++)
	{
		const bool out = step <= kSteps;
		const float p = out ? (float)step / kSteps : (float)(2 * kSteps - step) / kSteps;
		memcpy(b, in, bytes);
		done = h9sh::Pose(kind, r, Row(pulse).player, p, out, yaw, hold, b);
		if (p > 0.0f && (done & 3) == 0)
			return "does nothing";
		const std::string why = Sound(s, r, kind, done, in, b, fwd, p);
		if (!why.empty())
			return why + (out ? " (out)" : " (back)");
		for (int i = 0; i < s.n; i++)
		{
			const float d = Len(Org(b[i]) - Org(was[i]));
			if (d > kJump)
			{
				snprintf(text, sizeof(text), "bone %d jumps %.2f units at %.3f %s", i, d, p, out ? "out" : "back");
				return text;
			}
		}
		// the same pose facing the other way is this one turned
		if (yaw != 0.0f && (step % 20) == 0)
		{
			Start(s, r, 0.0f, hold, aim, b0);
			h9sh::Pose(kind, r, Row(pulse).player, p, out, 0.0f, hold, b0);
			for (int i = 0; i < s.n; i++)
				if (RotGap(turn * Rot(b0[i]), Rot(b[i])) > kTurned || Len(turn * Org(b0[i]) - Org(b[i])) > 0.1f)
				{
					snprintf(text, sizeof(text), "bone %d is not the same turned %.0f degrees, at %.3f", i, yaw, p);
					return text;
				}
		}
		if (step == kSteps)
		{
			memcpy(peak, b, bytes);
			peakDone = done;
		}
		memcpy(was, b, bytes);
	}
	if (0 != memcmp(b, in, bytes))
		return "not back where it was at 0";
	*leanAt = LeanOf(r, in, peak, fwd);
	*reach = 0.0f;
	for (int a = 0; a < 2; a++)
		if ((peakDone & (1 << a)) != 0)
			*reach = fmaxf(*reach, Len(Org(peak[r.Arm(a).hand]) - Org(in[r.Arm(a).hand])));

	// out: each palm well ahead of its shoulder (the shove's arm nearly straight), facing forward with the fingers up; what is held
	// gone forward, keeping its aim
	for (int a = 0; a < 2; a++)
	{
		const PlayerArm& arm = r.Arm(a);
		if ((peakDone & (1 << a)) == 0)
			continue;
		const Vec S = Org(peak[arm.upper]), W = Org(peak[arm.hand]);
		const float len = Len(Org(in[arm.fore]) - Org(in[arm.upper])) + Len(Org(in[arm.hand]) - Org(in[arm.fore]));
		const char* side = a == 0 ? "left" : "right";
		const bool held = hold == h9sh::HOLD_BOTH || (a == 1 && hold == h9sh::HOLD_RIGHT);
		if (held)
		{
			// the shove turns it a little at the peak (the heel of the hand drives), the press never
			const float turned = AngleOf(Rot(peak[arm.hand]) * T(Rot(in[arm.hand])));
			if (kind == H9CA_SHOVE ? (turned < kTiltLeast || turned > kTiltMost) : RotGap(Rot(peak[arm.hand]), Rot(in[arm.hand])) > kAim)
			{
				snprintf(text, sizeof(text), "the %s hand that holds something is turned %.1f degrees at the peak", side, turned);
				return text;
			}
			const float ahead = Dot(W - Org(in[arm.hand]), fwd) / len;
			const float* least = hold == h9sh::HOLD_BOTH ? (aim ? kAheadBothOut : kAheadBoth) : (aim ? kAheadOut : kAhead);
			if (ahead < least[pulse])
			{
				snprintf(text, sizeof(text), "the %s hand that holds something goes only %.2f arm lengths forward (%.1f units)", side, ahead, ahead * len);
				return text;
			}
			continue;
		}
		const float out = Dot(W - S, fwd) / len, reach = Len(W - S) / len;
		const Vec back = Rot(peak[arm.hand]) * arm.back, tips = Rot(peak[arm.hand]) * arm.along;
		if (out < kOut[pulse] || (kind == H9CA_SHOVE && reach < kStraight) || Dot(back, fwd) > -0.2f || Dot(tips, up) < 0.1f)
		{
			snprintf(text, sizeof(text), "the %s palm is not pushed out (wrist %.2f arm lengths ahead, %.2f from the shoulder, its back %.2f forward, the fingers %.2f up)",
				side, out, reach, Dot(back, fwd), Dot(tips, up));
			return text;
		}
	}
	if ((peakDone & 3) == 3 && hold == h9sh::HOLD_NONE && kind == H9CA_SHOVE)
	{
		const Vec L = Org(peak[r.left.hand]), R = Org(peak[r.right.hand]);
		const Vec leftWay = h9sh::LeftOf(yaw);
		const float apart = Dot(L - R, leftWay), shoulders = Dot(Org(peak[r.left.upper]) - Org(peak[r.right.upper]), leftWay);
		if (apart < 0.4f * shoulders)
		{
			snprintf(text, sizeof(text), "the hands are crossed or together (%.1f units apart, the shoulders %.1f)", apart, shoulders);
			return text;
		}
	}
	if (kind == H9CA_PRESS && (peakDone & 3) == 3)
		return "the press moves both arms";
	if (kind == H9CA_SHOVE && r.legs == 2 && *leanAt < kLeanLeast)
	{
		snprintf(text, sizeof(text), "the body leans only %.1f degrees at the peak", *leanAt);
		return text;
	}
	return std::string();
}

// what the hand does under a pulse, as h9_ctxanim.cpp's Step runs it
struct Base
{
	int kind;
	bool up;
	float p;
};
static void BaseStep(Base& h, float dt)
{
	if (h.kind == H9CA_NONE)
		return;
	const Kind& k = RowOf(h.kind);
	h.p += h.up ? dt / k.up : -dt / k.down;
	if (h.p >= 1.0f)
		h.p = 1.0f;
	if (h.p <= 0.0f)
	{
		h.p = 0.0f;
		if (!h.up)
			h.kind = H9CA_NONE;
	}
}
// how the hand under goes on: 0 it stays up (a menu still open), 1 it goes down as the pulse starts, 2 it is coming up
static const char* const kMode[3] = {"stays up", "goes down", "comes up"};
static Base BaseAt(int under, int mode)
{
	Base h = {under, mode != 1, mode == 2 ? 0.3f : 1.0f};
	return h;
}

// One frame of a run, as the game poses it: what the hand does first (on the left arm), the pulse over it
static void RunPose(const Skeleton& s, const h9sh::Rig& r, const PlayerArm& arm, const ViewArm& va, bool view, bool akimbo, const Base& h, const h9sh::Pulse& u,
	int hold, const Bone* in, Bone* o)
{
	memcpy(o, in, sizeof(Bone) * s.n);
	Vec glow;
	if (h.kind != H9CA_NONE && h.p > 0.0f)
	{
		const int g = h9ip::GestureOf(h.kind);
		if (view)
		{
			if (va.Apply(RowOf(h.kind).view, h.p, o, glow) && g != h9ip::GESTURE_NONE)
				h9ip::View(va, g, o);
		}
		else if (h.kind != H9CA_THROW && arm.Apply(RowOf(h.kind).player, Ease(h.p), 0.0f, o, glow))
			h9ip::Player(arm, g, Ease(h.p) * (1.0f - h9sh::Hides(u)), o); // as h9_ctxanim.cpp: a pulse opens the gesture's hand
	}
	if (u.kind == H9CA_NONE || u.p <= 0.0f)
		return;
	if (!view)
		h9sh::Pose(u.kind, r, kKinds[u.kind].player, u.p, u.up, 0.0f, hold, o);
	else
		h9sh::PoseView(u.kind, va, kKinds[u.kind].view, u.p, u.up, akimbo, s.n, o);
}

// A pulse that comes while another animation (under) is up, run in frames as the game runs it (h9sh::Step), and on until the hand
// under has settled. No bone may jump from one frame to the next, the first and the last frames of the pulse included. view: on the
// view model (whose left arm changes its pose out of sight at kSwap).
static std::string Over(const Skeleton& s, const h9sh::Rig& r, const PlayerArm& arm, const ViewArm& va, bool view, bool akimbo, int pulse, int under, int mode,
	int hold, float* total)
{
	static Bone in[kMaxBones], was[kMaxBones], b[kMaxBones];
	char text[220];
	memcpy(in, s.idle, sizeof(Bone) * s.n);
	Base h = BaseAt(under, mode);
	h9sh::Pulse u = {H9CA_NONE, false, 0.0f, 0.0f};
	RunPose(s, r, arm, va, view, akimbo, h, u, hold, in, was);
	float t = 0.0f;
	*total = 0.0f;
	for (int frame = 0; frame < 4000; frame++)
	{
		const float pWas = u.p, hWas = h.p;
		const bool on = h9sh::Step(u, frame == 0 ? kPulse[pulse] : (int)H9CA_NONE, kFrame, RowOf);
		BaseStep(h, kFrame);
		t += kFrame;
		if (on && u.kind == H9CA_NONE && *total == 0.0f)
			*total = t;
		if (!on && (h.kind == H9CA_NONE || h.p >= 1.0f))
			break;
		RunPose(s, r, arm, va, view, akimbo, h, u, hold, in, b);
		const bool swap = view && va.ok && ((pWas < kSwap) != (u.p < kSwap) || (hWas < kSwap) != (h.p < kSwap));
		for (int i = 0; i < s.n; i++)
		{
			const float d = Len(Org(b[i]) - Org(was[i]));
			if (d > kJump && !(swap && va.sub[i] != 0))
			{
				snprintf(text, sizeof(text), "%s over %s (%s): bone %d jumps %.2f units at %.3f s (it at %.2f%s, under at %.2f)", Row(pulse).name, NameOf(under),
					kMode[mode], i, d, t, u.p, u.up ? " out" : " back", h.p);
				return text;
			}
		}
		memcpy(was, b, sizeof(Bone) * s.n);
	}
	if (*total < kTime[pulse][0] || *total > kTime[pulse][1])
	{
		snprintf(text, sizeof(text), "%s over %s takes %.3f s", Row(pulse).name, NameOf(under), *total);
		return text;
	}
	return std::string();
}

static int Players(const char* folder)
{
	int models = 0, with = 0, both = 0, body = 0, bad = 0;
	float leanLeast = 1e9f, leanMost = -1e9f;
	std::vector<unsigned char> d;
	static Skeleton s;
	static h9sh::Rig r;
	static PlayerArm arm;
	static ViewArm none;
	int unders[16];
	const int nUnders = Unders(unders);
	for (const auto& e : fs::recursive_directory_iterator(folder))
	{
		if (!e.is_regular_file() || e.path().extension() != ".mdl" || !Load(e.path(), d))
			continue;
		const File f = {d.data(), (int)d.size()};
		if (f.I(204) == 0)
			continue; // the textures or the sequences of another file
		models++;
		if (!s.Read(f))
		{
			printf("%s: cannot be read\n", e.path().string().c_str());
			continue;
		}
		r.Read(f);
		arm.Read(f);
		if (!r.ok)
		{
			printf("%s: no arm to push with\n", e.path().string().c_str());
			continue;
		}
		with++;
		if (r.left.ok && r.right.ok)
			both++;
		else
			printf("%s: one arm (the %s)\n", e.path().string().c_str(), r.left.ok ? "left" : "right");
		if (r.legs == 2)
			body++;
		else
			printf("%s: no spine and legs found, the arms alone\n", e.path().string().c_str());
		float reach[2][3][2][2] = {};
		for (int pulse = 0; pulse < 2; pulse++)
			for (int hold = 0; hold < 3; hold++)
			{
				for (int aim = 0; aim < 2; aim++)
					for (int y = 0; y < 2; y++)
					{
						float lean = 0.0f;
						const std::string why = Sweep(s, r, pulse, hold, aim != 0, y == 0 ? 0.0f : 137.0f, &lean, &reach[pulse][hold][aim][y]);
						if (!why.empty())
						{
							bad++;
							printf("%s: FAIL %s %s%s, facing %d: %s\n", e.path().string().c_str(), Row(pulse).name, kHoldName[hold], aim ? ", the arms out" : "",
								y == 0 ? 0 : 137, why.c_str());
						}
						else if (pulse == 0 && r.legs == 2)
						{
							leanLeast = fminf(leanLeast, lean);
							leanMost = fmaxf(leanMost, lean);
						}
					}
				for (int k = 0; k < nUnders; k++)
					for (int mode = 0; mode < (unders[k] == H9CA_NONE ? 1 : 3); mode++)
					{
						if (hold != h9sh::HOLD_NONE && unders[k] != H9CA_NONE && unders[k] != H9CA_WRIST)
							continue; // the others under a held weapon as the wrist
						float total = 0.0f;
						const std::string why = Over(s, r, arm, none, false, false, pulse, unders[k], mode, hold, &total);
						if (!why.empty())
						{
							bad++;
							printf("%s: FAIL %s: %s\n", e.path().string().c_str(), kHoldName[hold], why.c_str());
						}
					}
			}
		// the press reaches less far than the shove
		for (int hold = 0; hold < 3; hold++)
			for (int aim = 0; aim < 2; aim++)
				if (reach[1][hold][aim][0] >= reach[0][hold][aim][0])
				{
					bad++;
					printf("%s: FAIL %s%s: the press's hand goes %.1f units, the shove's only %.1f\n", e.path().string().c_str(), kHoldName[hold],
						aim ? ", the arms out" : "", reach[1][hold][aim][0], reach[0][hold][aim][0]);
				}
	}
	printf("%d models, %d with an arm to push with (%d with both, %d with the body), the shove's lean %.1f to %.1f degrees, %d failures\n", models, with, both,
		body, leanLeast, leanMost, bad);
	return bad != 0 || with == 0 ? 1 : 0;
}

// a view model: the pulse out from 0 to 1 and back (h9sh::PoseView). how: 0 as it is (its left arm), 1 the weapon alone (as one
// with no left arm), 2 akimbo. reach: units the left hand goes further from the eye (how 0)
static std::string ViewSweep(const Skeleton& s, const ViewArm& va, int pulse, int how, float* reach)
{
	static Bone was[kMaxBones], b[kMaxBones], peak[kMaxBones];
	static const ViewArm none = {};
	const ViewArm& a = how == 1 ? none : va;
	const int kind = kPulse[pulse];
	const size_t bytes = sizeof(Bone) * s.n;
	char text[160];
	memcpy(was, s.idle, bytes);
	for (int step = 0; step <= 2 * kSteps; step++)
	{
		const bool out = step <= kSteps;
		const float p = out ? (float)step / kSteps : (float)(2 * kSteps - step) / kSteps, pWas = out ? (float)(step - 1) / kSteps : (float)(2 * kSteps - step + 1) / kSteps;
		memcpy(b, s.idle, bytes);
		h9sh::PoseView(kind, a, Row(pulse).view, p, out, how == 2, s.n, b);
		if (p == 0.0f && 0 != memcmp(b, s.idle, bytes))
			return out ? "moves at 0" : "not back where it was at 0";
		const bool swap = a.ok && how == 0 && step > 0 && (pWas < kSwap) != (p < kSwap); // the left arm changes out of sight
		for (int i = 0; i < s.n; i++)
		{
			if (!IsRotation(b[i]) && !(a.ok && va.sub[i] != 0 && IsFolded(b[i])))
			{
				snprintf(text, sizeof(text), "bone %d is no rotation at %.3f", i, p);
				return text;
			}
			const float d = Len(Org(b[i]) - Org(was[i]));
			if (step > 0 && !(swap && va.sub[i] != 0) && d > kJump)
			{
				snprintf(text, sizeof(text), "bone %d jumps %.2f units at %.3f %s", i, d, p, out ? "out" : "back");
				return text;
			}
		}
		if (step == kSteps)
			memcpy(peak, b, bytes);
		memcpy(was, b, bytes);
	}

	// at the peak: the left hand out ahead, not up; the weapon forward and not lower (the press's nearly still); akimbo both guns
	*reach = 0.0f;
	if (how == 0)
	{
		const Vec h0 = Org(s.idle[va.hand]), h1 = Org(peak[va.hand]);
		*reach = h1.x - h0.x;
		const float from = fmaxf(h0.z, Row(pulse).view.rise[2]);
		if ((kind == H9CA_SHOVE && *reach < kViewReach) || h1.z - from > kViewRise)
		{
			snprintf(text, sizeof(text), "the left hand goes %.1f units further and %.1f up", h1.x - h0.x, h1.z - from);
			return text;
		}
	}
	const unsigned char* group = a.ok ? va.sub : nullptr;
	const Vec w = h9sh::Middle(group, false, s.n, peak) - h9sh::Middle(group, false, s.n, s.idle);
	if (how == 2)
	{
		const Vec l = h9sh::Middle(va.sub, true, s.n, peak) - h9sh::Middle(va.sub, true, s.n, s.idle);
		const bool ok = kind == H9CA_SHOVE ? (l.x >= kViewAheadBoth && w.x >= kViewAheadBoth) : (l.x >= kViewPoke && Len(w) < 0.01f);
		if (!ok || l.z < -0.05f || w.z < -0.05f)
		{
			snprintf(text, sizeof(text), "the left gun goes %.1f forward %.1f up, the right %.1f forward %.1f up", l.x, l.z, w.x, w.z);
			return text;
		}
		return std::string();
	}
	if ((kind == H9CA_SHOVE ? w.x < kViewAhead : Len(w) > kViewStill) || w.z < -0.05f)
	{
		snprintf(text, sizeof(text), "the weapon goes %.1f forward, %.1f up", w.x, w.z);
		return text;
	}
	return std::string();
}

static int Views(const char* folder)
{
	int models = 0, arms = 0, bad = 0;
	std::vector<unsigned char> d;
	static Skeleton s;
	static ViewArm va;
	static h9sh::Rig none;
	static PlayerArm noArm;
	static const char* const kHow[3] = {"the left arm", "the weapon alone", "akimbo"};
	float reach[2][3] = {};
	int unders[16];
	const int nUnders = Unders(unders);
	for (const auto& e : fs::recursive_directory_iterator(folder))
	{
		const std::string name = e.path().filename().string();
		if (!e.is_regular_file() || e.path().extension() != ".mdl" || 0 != name.compare(0, 2, "v_") || !Load(e.path(), d))
			continue;
		const File f = {d.data(), (int)d.size()};
		if (f.I(204) == 0)
			continue;
		models++;
		if (!s.Read(f))
		{
			printf("%s: cannot be read\n", e.path().string().c_str());
			continue;
		}
		va.Read(f);
		if (va.ok)
			arms++;
		else
			printf("%s: no left arm, the weapon pushed alone\n", e.path().string().c_str());
		std::string why;
		for (int pulse = 0; pulse < 2 && why.empty(); pulse++)
		{
			for (int how = va.ok ? 0 : 1; how < (va.ok ? 3 : 2) && why.empty(); how++)
			{
				why = ViewSweep(s, va, pulse, how, &reach[pulse][how]);
				if (!why.empty())
					why = std::string(Row(pulse).name) + ", " + kHow[how] + ": " + why;
			}
			if (pulse == 1 && why.empty() && va.ok && reach[1][0] >= reach[0][0])
			{
				char text[96];
				snprintf(text, sizeof(text), "the press's hand goes %.1f units further, the shove's only %.1f", reach[1][0], reach[0][0]);
				why = text;
			}
			for (int k = 0; k < nUnders && why.empty(); k++)
				for (int mode = 0; mode < (unders[k] == H9CA_NONE ? 1 : 3) && why.empty(); mode++)
					for (int akimbo = 0; akimbo < 2 && why.empty(); akimbo++)
					{
						float total = 0.0f;
						if (va.ok || unders[k] == H9CA_NONE)
							why = Over(s, none, noArm, va, true, akimbo != 0, pulse, unders[k], mode, h9sh::HOLD_RIGHT, &total);
					}
		}
		if (!why.empty())
		{
			bad++;
			printf("%s: FAIL %s\n", e.path().string().c_str(), why.c_str());
		}
	}
	printf("%d view models, %d with a left arm to push with, %d failures\n", models, arms, bad);
	return bad != 0 || models == 0 ? 1 : 0;
}

static bool ReadBones(const char* file, int n, Bone* b)
{
	FILE* in = fopen(file, "rb");
	if (in == nullptr)
		return false;
	const bool ok = fread(b, sizeof(Bone), n, in) == (size_t)n;
	fclose(in);
	return ok;
}

static bool WriteBones(const char* file, int n, const Bone* b)
{
	FILE* out = fopen(file, "wb");
	if (out == nullptr)
		return false;
	const bool ok = fwrite(b, sizeof(Bone), n, out) == (size_t)n;
	fclose(out);
	return ok;
}

static bool Has(char** a, int n, int from, const char* word)
{
	for (int i = from; i < n; i++)
		if (0 == strcmp(a[i], word))
			return true;
	return false;
}

// pose player <model> <bones> <p> <hold> <out 0|1> <bones out> [press]; pose view <model> <bones> <p> <bones out> [press] [akimbo]
static int Pose(char** a, int n)
{
	const bool view = 0 == strcmp(a[0], "view");
	if (n < (view ? 5 : 7))
		return 2;
	std::vector<unsigned char> d;
	if (!Load(a[1], d))
		return 1;
	const File f = {d.data(), (int)d.size()};
	static Skeleton s;
	static Bone b[kMaxBones];
	if (!s.Read(f) || !ReadBones(a[2], s.n, b))
		return 1;
	const float p = (float)atof(a[3]);
	const bool press = Has(a, n, view ? 5 : 7, "press");
	const Kind& k = kKinds[press ? H9CA_PRESS : H9CA_SHOVE];
	if (view)
	{
		static ViewArm va;
		va.Read(f);
		const bool akimbo = Has(a, n, 5, "akimbo");
		h9sh::PoseView(press ? H9CA_PRESS : H9CA_SHOVE, va, k.view, p, true, akimbo, s.n, b);
	}
	else
	{
		static h9sh::Rig r;
		r.Read(f);
		h9sh::Pose(press ? H9CA_PRESS : H9CA_SHOVE, r, k.player, p, atoi(a[5]) != 0, 0.0f, atoi(a[4]), b);
	}
	return WriteBones(a[view ? 4 : 6], s.n, b) ? 0 : 1;
}

// run <player|view> <model> <bones> <under kind> <mode 0|1|2> <t> <hold> <bones out> [press] [akimbo]: t seconds into a pulse that
// came over under (mode: it stays up, goes down, comes up), as the game poses it
static int RunAt(char** a, int n)
{
	if (n < 8)
		return 2;
	const bool view = 0 == strcmp(a[0], "view");
	std::vector<unsigned char> d;
	if (!Load(a[1], d))
		return 1;
	const File f = {d.data(), (int)d.size()};
	static Skeleton s;
	static Bone in[kMaxBones], b[kMaxBones];
	static h9sh::Rig r;
	static PlayerArm arm;
	static ViewArm va;
	if (!s.Read(f) || !ReadBones(a[2], s.n, in))
		return 1;
	if (view)
		va.Read(f);
	else
	{
		r.Read(f);
		arm.Read(f);
	}
	const int under = atoi(a[3]), mode = atoi(a[4]), hold = atoi(a[6]);
	const float t = (float)atof(a[5]);
	Base h = BaseAt(under, mode);
	h9sh::Pulse u = {H9CA_NONE, false, 0.0f, 0.0f};
	const int kind = Has(a, n, 8, "press") ? H9CA_PRESS : H9CA_SHOVE;
	for (int frame = 0; (frame + 0.5f) * kFrame < t; frame++)
	{
		h9sh::Step(u, frame == 0 ? kind : (int)H9CA_NONE, kFrame, RowOf);
		BaseStep(h, kFrame);
	}
	RunPose(s, r, arm, va, view, Has(a, n, 8, "akimbo"), h, u, hold, in, b);
	return WriteBones(a[7], s.n, b) ? 0 : 1;
}

int main(int argc, char** argv)
{
	if (argc == 3 && 0 == strcmp(argv[1], "player"))
		return Players(argv[2]);
	if (argc == 3 && 0 == strcmp(argv[1], "view"))
		return Views(argv[2]);
	if (argc >= 7 && 0 == strcmp(argv[1], "pose"))
		return Pose(argv + 2, argc - 2);
	if (argc >= 10 && 0 == strcmp(argv[1], "run"))
		return RunAt(argv + 2, argc - 2);
	printf("shovepose_test player <folder> | view <folder> | pose player <model> <bones> <p> <hold> <out> <bones out> [press]"
		" | pose view <model> <bones> <p> <bones out> [press] [akimbo] | run <player|view> <model> <bones> <under> <mode> <t> <hold> <bones out> [press] [akimbo]\n");
	return 2;
}
