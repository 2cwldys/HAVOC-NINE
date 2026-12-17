/*
flashlightpose_test.cpp -- how another player holds the ARP Flashlight (h9_flashlightpose_calc.h)

  flashlightpose_test                   the swing's curve and the place and way of the torch wanted, with no model
  flashlightpose_test player <folder>   every .mdl under it as a player model, in its first frame: looking from 60 down to 60 up,
    and through the whole swing at 60 down, level and 60 up:
      every bone a rotation, every bone of an arm at its own distance from its parent, nothing but the arms moved, no bone
      jumping from one step to the next;
      the hand as the torch wants it (its little finger along the lens, its back the back wanted) within kAimSlack degrees (kAimSlackSwing in the swing);
      both wrists within kBendMost and kTwistMost of the hand's rest on the forearm;
      looking level, the fist 9 to 14 units right of the head's middle (beside it, over the shoulder) and 2 to 6 over it;
      the torch (from its tail cap to its lens, kTorchRadius thick) clear of every vertex of the head;
      the torch through the closed fist, looking level: the middle of the box round the hand's vertices as posed (the hand bone,
      the thumb and the fingers) within kFistOff of the torch's axis across it and of the grip along it, and the hand's vertices'
      mean within kFistMean of the axis;
      the weapon model's bone as the client makes it (Hold after the pose, Place from the bones the player is drawn with) on the
      torch the pose gives, and still in the fist when the arm is moved after the hold (as a ragdoll or the gore's folds move it);
      the whole hold turned with the model: the bones turned 137 degrees and posed at that yaw give the same hold, turned.
    A model with no right arm found is listed, not a failure. Exit code 1 on a failure.
  flashlightpose_test pose <model> <bones> <yaw> <look up> <t> <bones out>
    One pose of one model, for a picture or a check of other animations: bones is n x 3 x 4 floats in the world; out come the
    posed ones, the torch's bone (3 x 4) after them, and 12 floats of how it went: the head's clearance from the torch, the
    right wrist's bend and twist, how far the hand is from the turn wanted (degrees), the fist right of and over the head's
    middle, the left wrist's bend and twist, and the head's bone.
  flashlightpose_test info <model> ...  what is read of each model, the fist's middle in the hand with it
*/

#include "h9_flashlightpose_calc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <filesystem>

using namespace h9fl;
namespace fs = std::filesystem;

static const float kAimSlack = 6.0f; // degrees the hand may be from the turn wanted (looking far up, the wrist meets kBendMost)
static const float kAimSlackSwing = 9.0f; // ... in the swing's fast middle (0.15 to 0.2 s: under five frames), looking far up

static const float kFistOff = 1.0f;  // units the middle of the fist's box may be from the torch's axis, and from the grip along it
static const float kFistMean = 2.0f; // units the mean of the hand's vertices may be from the axis (a dense knuckle, a cuff or a thumb pulls it)

static int s_failed = 0;
static void Expect(bool ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL %s\n", what);
		s_failed++;
	}
}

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

static float Degrees(const Vec& a, const Vec& b) { return atan2f(Len(Cross(a, b)), Dot(a, b)) / kDeg; }

// A bone carried by a turn r and a move o (in the world).
static void Carry(const Mat& r, const Vec& o, const Bone& in, Bone& out) { Set(out, r * Rot(in), r * Org(in) + o); }

// How far apart two bones are: their places (units) and their axes (the largest difference of a matrix entry).
static float Apart(const Bone& a, const Bone& b)
{
	float most = Len(Org(a) - Org(b));
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			most = fmaxf(most, fabsf(a[i][j] - b[i][j]) * 10.0f);
	return most;
}

static void Rules()
{
	// the swing: nothing before, at its start or after; wound back first, then the hit past the aim; no jump on the way
	Expect(Swing(-0.1f).tip == 0.0f && Swing(0.0f).tip == 0.0f && Swing(kSwingTime).tip == 0.0f && Swing(5.0f).tip == 0.0f, "the swing is nothing outside its time");
	Expect(Swing(0.12f).tip < -30.0f && Swing(0.12f).up > 0.0f, "the swing winds up first: the torch back, the fist up");
	Expect(Swing(0.22f).tip > 50.0f && Swing(0.22f).forward > 2.0f && Swing(0.22f).up < 0.0f, "the hit: the torch down past the aim, the fist forward and down");
	float most = 0.0f;
	for (float t = 0.0f; t < kSwingTime + 0.01f; t += 0.001f)
		most = fmaxf(most, fabsf(Swing(t + 0.001f).tip - Swing(t).tip));
	Expect(most < 2.0f, "the swing never jumps (under 2 degrees a millisecond)");
	Expect(kCurl[0] <= kCurlMost && kCurl[1] <= kCurlMost && kCurl[2] <= kCurlMost && kRelax <= kCurlMost, "the fingers' curls are within kCurlMost");

	// the place: the head's middle at the origin, 6 units to its furthest vertex, facing +x
	const Torch level = Want(V(0, 0, 0), 6.0f, 0.0f, 0.0f, -1.0f);
	Expect(fabsf(level.lens.x - 1.0f) < 1e-4f, "looking level, the lens points where he looks");
	Expect(level.at.y <= -11.0f && level.at.y >= -13.0f && level.at.z >= 2.0f && level.at.z <= 4.0f && level.at.x > 0.0f,
		"the fist is 11 to 13 right of the head (beside it, over the shoulder), 2 to 4 over its middle, a little forward");
	Expect(fabsf(Dot(level.back, level.lens)) < 1e-4f && level.back.z > 0.6f && level.back.y < -0.5f, "the back of the hand is up, rolled out");
	Expect(Want(V(0, 0, 0), 20.0f, 0.0f, 0.0f, -1.0f).at.y >= -kSideMost - 1e-3f, "a big head still keeps the fist within kSideMost");
	const Torch upward = Want(V(0, 0, 0), 6.0f, 0.0f, 45.0f, -1.0f), down = Want(V(0, 0, 0), 6.0f, 0.0f, -45.0f, -1.0f);
	Expect(fabsf(upward.lens.z - sinf(45.0f * kDeg)) < 1e-3f && fabsf(down.lens.z + sinf(45.0f * kDeg)) < 1e-3f, "the lens follows the look up and down");
	Expect(upward.at.z > level.at.z && down.at.z < level.at.z, "the fist rises looking up, sinks looking down");
	Expect(fabsf(Want(V(0, 0, 0), 6.0f, 0.0f, 89.0f, -1.0f).lens.z - sinf(kPitchMost * kDeg)) < 1e-3f, "no further up than kPitchMost");
	const Torch turned = Want(V(0, 0, 0), 6.0f, 90.0f, 0.0f, -1.0f);
	Expect(fabsf(turned.lens.y - 1.0f) < 1e-4f && turned.at.x > 8.0f, "turned to +y, the lens points +y and the fist is out to his right (+x)");
	const Torch hit = Want(V(0, 0, 0), 6.0f, 0.0f, 0.0f, 0.22f);
	Expect(hit.lens.z < -0.8f && hit.at.x > level.at.x && fabsf(hit.at.y - level.at.y) < 1e-3f, "at the hit the lens points down in front, the fist as far out");
	// the torch kept in the hand's frame comes back where it was, and goes with the hand when the hand moves
	{
		Bone hand, torch, rel, back, moved, carried, want;
		Set(hand, Turn(Unit(V(0.2f, -0.5f, 0.8f)), 1.1f), V(10.0f, -4.0f, 52.0f));
		TorchBone(Want(V(0, 0, 60), 6.0f, 30.0f, 10.0f, -1.0f), torch);
		InHand(hand, torch, rel);
		FromHand(hand, rel, back);
		Expect(Apart(back, torch) < 1e-3f, "the torch in the hand's frame and back is where it was");
		const Mat turn = Turn(Unit(V(0.3f, 0.2f, 0.9f)), 0.7f);
		const Vec move = V(-7.0f, 12.0f, -30.0f);
		Carry(turn, move, hand, moved);
		Carry(turn, move, torch, want);
		FromHand(moved, rel, carried);
		Expect(Apart(carried, want) < 1e-3f, "the torch goes with the hand when the hand is moved after the hold");
	}
	printf("rules: %s\n", s_failed ? "FAILED" : "ok");
}

// The head's vertices in the world, for the bones b.
static void HeadPoints(const File& f, const Rig& rig, const Bone* b, std::vector<Vec>& out)
{
	out.clear();
	EachModel(f, [&](int o) {
		const int nv = f.I(o + 80), vi = f.I(o + 84), va = f.I(o + 88);
		for (int k = 0; k < nv; k++)
		{
			const int bone = f.p[vi + k];
			if (bone < rig.n && rig.right.subHead[bone] != 0)
				out.push_back(Rot(b[bone]) * f.V3(va + k * 12) + Org(b[bone]));
		}
	});
}

// How far the torch's skin is from the nearest of the points (less than 0: through them).
static float Clearance(const Torch& t, const std::vector<Vec>& pts)
{
	const Vec u = Unit(t.lens), a = t.at - u * kTorchBack;
	float best = 1e9f;
	for (size_t i = 0; i < pts.size(); i++)
	{
		const float s = fmaxf(0.0f, fminf(kTorchBack + kTorchFront, Dot(pts[i] - a, u)));
		best = fminf(best, Len(pts[i] - (a + u * s)));
	}
	return best - kTorchRadius;
}

struct Report
{
	float clear, bend, twist, aim, side, above, bendLeft, twistLeft;
};

// One pose: the bones posed in b; out how it went.
static bool PoseOnce(const File& f, const Rig& rig, float yaw, float look, float t, Bone* b, Torch& torch, Report& r)
{
	Torch want;
	if (!Apply(rig, yaw, look, t, b, torch, &want))
		return false;
	std::vector<Vec> head;
	HeadPoints(f, rig, b, head);
	r.clear = head.empty() ? 99.0f : Clearance(torch, head);
	const PlayerArm& a = rig.right;
	const Wrist w = WristOf(Rot(b[a.fore]), Rot(b[a.hand]), a.handInFore, T(Rot(b[a.fore])) * (Org(b[a.hand]) - Org(b[a.fore])));
	r.bend = w.bend;
	r.twist = w.twist;
	r.aim = fmaxf(Degrees(torch.lens, want.lens), Degrees(torch.back, want.back));
	const float y = yaw * kDeg;
	const Vec left = V(-sinf(y), cosf(y), 0), mid = HeadAt(rig, b);
	r.side = -Dot(torch.at - mid, left);
	r.above = torch.at.z - mid.z;
	r.bendLeft = r.twistLeft = 0.0f;
	if (rig.leftOk)
	{
		const PlayerArm& l = rig.left;
		const Wrist wl = WristOf(Rot(b[l.fore]), Rot(b[l.hand]), l.handInFore, T(Rot(b[l.fore])) * (Org(b[l.hand]) - Org(b[l.fore])));
		r.bendLeft = wl.bend;
		r.twistLeft = wl.twist;
	}
	return true;
}

// The weapon model's bone as the client makes it, for a player posed in b (the torch the pose gave): Hold after the pose, Place
// from the bones he is drawn with. It must be the torch's own bone; with his arm moved after the hold (the whole arm carried,
// as a ragdoll or the gore's folds move it) it must still be in the fist; and the same model turned 137 degrees and posed at
// that yaw must hold it the same, turned. "" when all is well, else what is wrong.
static std::string ClientPath(const File& f, const Skeleton& s, const Rig& rig, const Bone* b, const Torch& torch, float look)
{
	static Bone drawn[kMaxBones], turned[kMaxBones];
	char text[200];
	Bone tb, placed;
	TorchBone(torch, tb);
	const Held h = Hold(rig, b, torch);
	if (!Place(h, b, s.n, placed) || Apart(placed, tb) > 1e-3f)
		return "the weapon model's bone is not the torch the pose gave";
	// the arm (every bone under the right shoulder) carried after the hold
	const Mat turn = Turn(Unit(V(0.4f, -0.3f, 0.86f)), 0.5f);
	const Vec pivot = Org(b[rig.right.upper]), move = pivot - turn * pivot + V(1.0f, -2.0f, 3.0f);
	memcpy(drawn, b, sizeof(Bone) * s.n);
	for (int i = 0; i < s.n; i++)
		if (rig.right.subUpper[i] != 0)
			Carry(turn, move, b[i], drawn[i]);
	Bone want;
	Carry(turn, move, tb, want);
	if (!Place(h, drawn, s.n, placed) || Apart(placed, want) > 1e-3f)
	{
		snprintf(text, sizeof(text), "the torch stays behind when the arm moves after the hold (%.3f apart)", Apart(placed, want));
		return text;
	}
	// the hold turned with the model
	const float yaw = 137.0f;
	const Mat spin = Turn(V(0, 0, 1), yaw * kDeg);
	for (int i = 0; i < s.n; i++)
		Carry(spin, V(0, 0, 0), s.idle[i], turned[i]);
	Torch t2;
	Report r2;
	if (!PoseOnce(f, rig, yaw, look, -1.0f, turned, t2, r2))
		return "the arm does not pose turned 137 degrees";
	Bone tb2, wantTurned;
	TorchBone(t2, tb2);
	Carry(spin, V(0, 0, 0), tb, wantTurned);
	if (Apart(tb2, wantTurned) > 0.01f)
	{
		snprintf(text, sizeof(text), "turned 137 degrees the hold is not the same hold turned (%.3f apart)", Apart(tb2, wantTurned));
		return text;
	}
	return "";
}

// How the torch sits in the fist as posed: the middle of the box round the hand's vertices (the hand bone and every bone under it,
// within kFistReach of the hand's lengths from the wrist)
// in the torch's frame, across the axis (across) and along it (along), and their mean across. False with no such vertices.
static bool FistOnTorch(const File& f, const Rig& rig, const Bone* b, const Torch& torch, float& across, float& along, float& mean)
{
	Bone tb;
	TorchBone(torch, tb);
	const Mat back = T(Rot(tb));
	const Vec at = Org(tb);
	Vec lo = V(1e9f, 1e9f, 1e9f), hi = V(-1e9f, -1e9f, -1e9f), sum = V(0, 0, 0);
	int count = 0;
	EachModel(f, [&](int o) {
		const int nv = f.I(o + 80), vi = f.I(o + 84), va = f.I(o + 88);
		for (int k = 0; k < nv; k++)
		{
			const int bone = f.p[vi + k];
			if (bone >= rig.n || rig.right.subHand[bone] == 0)
				continue;
			const Vec w = Rot(b[bone]) * f.V3(va + k * 12) + Org(b[bone]);
			if (Len(w - Org(b[rig.right.hand])) > kFistReach * rig.right.handLen)
				continue; // a plate or a blade hung on the hand, no part of the fist (as the client reads it)
			const Vec v = back * (w - at);
			lo = V(fminf(lo.x, v.x), fminf(lo.y, v.y), fminf(lo.z, v.z));
			hi = V(fmaxf(hi.x, v.x), fmaxf(hi.y, v.y), fmaxf(hi.z, v.z));
			sum = sum + v;
			count++;
		}
	});
	if (count == 0)
		return false;
	const Vec mid = (lo + hi) * 0.5f, m = sum * (1.0f / count);
	across = sqrtf(mid.y * mid.y + mid.z * mid.z);
	along = fabsf(mid.x);
	mean = sqrtf(m.y * m.y + m.z * m.z);
	return true;
}

static const float kJump = 3.0f; // units a bone may go in one step of the sweep (5 ms of the swing, 2 degrees of the look)

static int Check(const char* folder)
{
	int models = 0, with = 0, bad = 0;
	std::vector<unsigned char> d;
	static Rig rig;
	static Skeleton s;
	static Bone b[kMaxBones], was[kMaxBones];
	float worstClear = 1e9f, worstAim = 0.0f, worstBend = 0.0f, worstTwist = 0.0f, worstAcross = 0.0f, worstAlong = 0.0f, worstMean = 0.0f;
	for (const auto& e : fs::recursive_directory_iterator(folder))
	{
		if (!e.is_regular_file() || e.path().extension() != ".mdl" || !Load(e.path(), d))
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
		rig.Read(f);
		if (!rig.ok)
		{
			printf("%s: no right arm found\n", e.path().string().c_str());
			continue;
		}
		with++;
		std::string why;
		// the look swept down to up with no swing, then the swing at three looks
		for (int pass = 0; pass < 4 && why.empty(); pass++)
		{
			const int steps = pass == 0 ? 60 : (int)(kSwingTime / 0.005f) + 2;
			bool first = true;
			for (int k = 0; k <= steps && why.empty(); k++)
			{
				const float look = pass == 0 ? -60.0f + 2.0f * k : (pass - 2) * 60.0f;
				const float t = pass == 0 ? -1.0f : k * 0.005f;
				memcpy(b, s.idle, sizeof(Bone) * s.n);
				Torch torch;
				Report r;
				char text[200];
				if (!PoseOnce(f, rig, 0.0f, look, t, b, torch, r))
				{
					why = "the arm does not pose";
					break;
				}
				if (pass == 0 && k == 30)
				{
					why = ClientPath(f, s, rig, b, torch, look);
					float across, along, mean;
					if (why.empty() && FistOnTorch(f, rig, b, torch, across, along, mean))
					{
						worstAcross = fmaxf(worstAcross, across);
						worstAlong = fmaxf(worstAlong, along);
						worstMean = fmaxf(worstMean, mean);
						if (across > kFistOff || along > kFistOff || mean > kFistMean)
							snprintf(text, sizeof(text), "the torch is not through the fist: its middle %.2f from the axis and %.2f along it, the hand's mean %.2f from the axis", across, along, mean), why = text;
					}
				}
				for (int i = 0; i < s.n && why.empty(); i++)
				{
					const bool arm = rig.right.subUpper[i] != 0 || (rig.leftOk && rig.left.subUpper[i] != 0);
					const int p = s.parent[i];
					if (!IsRotation(b[i]))
						snprintf(text, sizeof(text), "bone %d is no rotation (look %.0f, t %.3f)", i, look, t), why = text;
					else if (!arm && 0 != memcmp(b[i], s.idle[i], sizeof(Bone)))
						snprintf(text, sizeof(text), "bone %d, of no arm, moved", i), why = text;
					else if (arm && p >= 0 && fabsf(Len(Org(b[i]) - Org(b[p])) - Len(Org(s.idle[i]) - Org(s.idle[p]))) > 0.05f)
						snprintf(text, sizeof(text), "bone %d left its parent (look %.0f, t %.3f)", i, look, t), why = text;
					else if (!first && Len(Org(b[i]) - Org(was[i])) > kJump)
						snprintf(text, sizeof(text), "bone %d jumps %.2f units (look %.0f, t %.3f)", i, Len(Org(b[i]) - Org(was[i])), look, t), why = text;
				}
				if (!why.empty())
					break;
				worstClear = fminf(worstClear, r.clear);
				worstAim = fmaxf(worstAim, r.aim);
				worstBend = fmaxf(worstBend, fmaxf(r.bend, r.bendLeft));
				worstTwist = fmaxf(worstTwist, fmaxf(fabsf(r.twist), fabsf(r.twistLeft)));
				if (r.aim > (t > 0.0f ? kAimSlackSwing : kAimSlack))
					snprintf(text, sizeof(text), "the hand is %.1f degrees from the turn wanted (look %.0f, t %.3f)", r.aim, look, t), why = text;
				else if (r.bend > kBendMost + 0.5f || fabsf(r.twist) > kTwistMost + 0.5f || r.bendLeft > kBendMost + 0.5f || fabsf(r.twistLeft) > kTwistMost + 0.5f)
					snprintf(text, sizeof(text), "a wrist past its limit: right %.0f %.0f, left %.0f %.0f (look %.0f, t %.3f)", r.bend, r.twist, r.bendLeft, r.twistLeft, look, t), why = text;
				else if (r.clear < 0.0f)
					snprintf(text, sizeof(text), "the torch goes %.1f units into the head (look %.0f, t %.3f)", -r.clear, look, t), why = text;
				else if (pass == 0 && look == 0.0f && (r.side < kSide - 2.05f || r.side > kSideMost + 1.05f || r.above < kAbove - 1.05f || r.above > kAbove + 3.05f))
					snprintf(text, sizeof(text), "looking level, the fist is %.1f right of the head and %.1f over it", r.side, r.above), why = text;
				memcpy(was, b, sizeof(Bone) * s.n);
				first = false;
			}
		}
		if (!why.empty())
		{
			bad++;
			printf("%s: FAIL %s\n", e.path().string().c_str(), why.c_str());
		}
	}
	printf("%d models, %d with a right arm found, %d failures; the worst: the head %.1f units from the torch, the hand %.1f degrees from "
		   "the turn wanted, a wrist bent %.0f and twisted %.0f degrees; the fist's middle %.2f from the torch's axis and %.2f along it, the "
		   "hand's mean %.2f from the axis\n",
		models, with, bad, worstClear, worstAim, worstBend, worstTwist, worstAcross, worstAlong, worstMean);
	return bad != 0 || with == 0 ? 1 : 0;
}

static int Pose(char** a)
{
	std::vector<unsigned char> d;
	if (!Load(a[0], d))
		return 1;
	const File f = {d.data(), (int)d.size()};
	static Skeleton s;
	static Rig rig;
	static Bone b[kMaxBones + 2];
	FILE* in = fopen(a[1], "rb");
	if (!s.Read(f) || in == nullptr || fread(b, sizeof(Bone), s.n, in) != (size_t)s.n)
		return 1;
	fclose(in);
	rig.Read(f);
	Torch torch;
	Report r;
	if (!PoseOnce(f, rig, (float)atof(a[2]), (float)atof(a[3]), (float)atof(a[4]), b, torch, r))
		return 1;
	TorchBone(torch, b[s.n]);
	const float info[12] = {r.clear, r.bend, r.twist, r.aim, r.side, r.above, r.bendLeft, r.twistLeft, (float)rig.head, 0, 0, 0};
	memcpy(b[s.n + 1], info, sizeof(info));
	FILE* out = fopen(a[5], "wb");
	if (out == nullptr)
		return 1;
	const bool ok = fwrite(b, sizeof(Bone), s.n + 2, out) == (size_t)s.n + 2;
	fclose(out);
	return ok ? 0 : 1;
}

static int Info(int argc, char** argv)
{
	std::vector<unsigned char> d;
	static Rig rig;
	for (int i = 2; i < argc; i++)
	{
		if (!Load(argv[i], d))
			continue;
		const File f = {d.data(), (int)d.size()};
		rig.Read(f);
		printf("%s: right arm %s (upper %d, forearm %d, hand %d, %d fingers%s), left arm %s, head %d (%.1f across), feet %d %d\n", argv[i],
			rig.ok ? "found" : "NOT found", rig.right.upper, rig.right.fore, rig.right.hand, rig.right.fingers, rig.right.soft ? ", soft" : "",
			rig.leftOk ? "found" : "NOT found", rig.head, rig.headSize, rig.footLeft, rig.footRight);
		if (rig.ok)
		{
			const Vec g = rig.along * (kFistAlong * rig.right.handLen) - rig.back * (kFistPalm * rig.right.handLen);
			printf("  the fist in the hand: %.2f to the knuckles, %.2f to the back, %.2f to the little finger (the hand's length %.2f; the guess %.2f %.2f %.2f)\n",
				Dot(rig.fist, rig.along), Dot(rig.fist, rig.back), Dot(rig.fist, rig.pinky), rig.right.handLen, Dot(g, rig.along), Dot(g, rig.back), Dot(g, rig.pinky));
		}
	}
	return 0;
}

int main(int argc, char** argv)
{
	if (argc >= 3 && 0 == strcmp(argv[1], "info"))
		return Info(argc, argv);
	if (argc == 1)
	{
		Rules();
		return s_failed ? 1 : 0;
	}
	if (argc == 3 && 0 == strcmp(argv[1], "player"))
	{
		Rules();
		return Check(argv[2]) | (s_failed ? 1 : 0);
	}
	if (argc == 8 && 0 == strcmp(argv[1], "pose"))
		return Pose(argv + 2);
	printf("flashlightpose_test | player <folder> | pose <model> <bones> <yaw> <look up> <t> <bones out> | info <model> ...\n");
	return 2;
}
