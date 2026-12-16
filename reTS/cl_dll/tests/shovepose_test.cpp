/*
shovepose_test.cpp -- the shove (h9_shovepose_calc.h, its row H9CA_SHOVE in h9_ctxanim_table.h) on model files as they are on disk

  shovepose_test player <folder>   every .mdl under it as a player model: both arms found, and the sweep from 0 to 1 with the
                                   right hand empty and holding something, facing two ways
  shovepose_test view <folder>     every v_*.mdl under it: the left arm's sweep (or the weapon pushed alone when there is none)
    A model with no arm to push with is listed, not a failure. Failures, each at any step of the sweep: a bone that is no
    rotation; a bone that is no longer as far from its parent as it was (a stretched or broken arm); a bone that moves and is
    not in a pushing arm; a bone that jumps from one step to the next; a pose at 0 that is not the model's own; a pose that is
    not the same turned with the model. And when out: a pushing palm not out in front of the chest, facing forward, the
    fingers up; the hand that holds something turned, or not gone forward; the two hands crossed. Exit code 1.

  shovepose_test pose player <model> <bones> <p> <holds 0|1> <bones out>
  shovepose_test pose view <model> <bones> <p> <bones out>
    One pose of one model, for a picture: bones is n x 3 x 4 floats (the world with the player facing +x, or the view model's
    space), out come the posed ones.
*/

#include "h9_ctxanim_table.h"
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

static const Kind& Row() { return kKinds[H9CA_SHOVE]; }

// the model's first frame turned by yaw degrees about the origin
static void Turned(const Skeleton& s, float yaw, Bone* b)
{
	const Mat r = Turn(V(0, 0, 1), yaw * kDeg);
	for (int i = 0; i < s.n; i++)
		Set(b[i], r * Rot(s.idle[i]), r * Org(s.idle[i]));
}

static std::string Sweep(const Skeleton& s, const h9sh::Rig& r, bool holds, float yaw)
{
	static Bone in[kMaxBones], was[kMaxBones], b[kMaxBones], b0[kMaxBones];
	const size_t bytes = sizeof(Bone) * s.n;
	char text[160];
	Turned(s, yaw, in);
	memcpy(b, in, bytes);
	if (h9sh::Apply(r, Row().player, 0.0f, yaw, holds, b) != 0 || 0 != memcmp(b, in, bytes))
		return "moves at 0";
	const Mat turn = Turn(V(0, 0, 1), yaw * kDeg);
	const Vec fwd = V(cosf(yaw * kDeg), sinf(yaw * kDeg), 0), up = V(0, 0, 1);
	memcpy(was, in, bytes);
	int done = 0;
	for (int step = 1; step <= kSteps; step++)
	{
		const float p = (float)step / kSteps, q = Ease(p);
		memcpy(b, in, bytes);
		done = h9sh::Apply(r, Row().player, q, yaw, holds, b);
		if (done == 0)
			return "does nothing";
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
			const bool arm = ((done & 1) != 0 && r.left.subUpper[i] != 0) || ((done & 2) != 0 && r.right.subUpper[i] != 0);
			if (!arm && 0 != memcmp(b[i], in[i], sizeof(Bone)))
			{
				snprintf(text, sizeof(text), "bone %d moves and is in no pushing arm, at %.3f", i, p);
				return text;
			}
			const float d = Len(Org(b[i]) - Org(was[i]));
			if (d > kJump)
			{
				snprintf(text, sizeof(text), "bone %d jumps %.2f units at %.3f", i, d, p);
				return text;
			}
		}
		// the same pose facing the other way is this one turned
		if (yaw != 0.0f && (step % 20) == 0)
		{
			Turned(s, 0.0f, b0);
			h9sh::Apply(r, Row().player, q, 0.0f, holds, b0);
			for (int i = 0; i < s.n; i++)
				if (RotGap(turn * Rot(b0[i]), Rot(b[i])) > kTurned || Len(turn * Org(b0[i]) - Org(b[i])) > 0.1f)
				{
					snprintf(text, sizeof(text), "bone %d is not the same turned %.0f degrees, at %.3f", i, yaw, p);
					return text;
				}
		}
		memcpy(was, b, bytes);
	}

	// out: each palm in front of the chest, facing forward with the fingers up; what is held gone forward, unturned
	for (int a = 0; a < 2; a++)
	{
		const PlayerArm& arm = a == 0 ? r.left : r.right;
		if ((done & (1 << a)) == 0)
			continue;
		const Vec S = Org(b[arm.upper]), W = Org(b[arm.hand]);
		const float len = Len(Org(in[arm.fore]) - Org(in[arm.upper])) + Len(Org(in[arm.hand]) - Org(in[arm.fore]));
		const char* side = a == 0 ? "left" : "right";
		if (a == 1 && holds)
		{
			if (RotGap(Rot(b[arm.hand]), Rot(in[arm.hand])) > 0.01f)
			{
				snprintf(text, sizeof(text), "the right hand that holds something is turned");
				return text;
			}
			if (Dot(W - Org(in[arm.hand]), fwd) < -0.01f)
			{
				snprintf(text, sizeof(text), "the right hand that holds something goes back");
				return text;
			}
			continue;
		}
		const float out = Dot(W - S, fwd) / len;
		const Vec back = Rot(b[arm.hand]) * arm.back, tips = Rot(b[arm.hand]) * arm.along;
		if (out < 0.45f || Dot(back, fwd) > -0.2f || Dot(tips, up) < 0.2f)
		{
			snprintf(text, sizeof(text), "the %s palm is not pushed out (wrist %.2f arm lengths ahead, its back %.2f forward, the fingers %.2f up)", side,
				out, Dot(back, fwd), Dot(tips, up));
			return text;
		}
	}
	if (done == 3 && !holds)
	{
		const Vec L = Org(b[r.left.hand]), R = Org(b[r.right.hand]);
		const Vec leftWay = V(-fwd.y, fwd.x, 0);
		const float apart = Dot(L - R, leftWay), shoulders = Dot(Org(b[r.left.upper]) - Org(b[r.right.upper]), leftWay);
		if (apart < 0.4f * shoulders)
		{
			snprintf(text, sizeof(text), "the hands are crossed or together (%.1f units apart, the shoulders %.1f)", apart, shoulders);
			return text;
		}
	}
	return std::string();
}

static int Players(const char* folder)
{
	int models = 0, with = 0, both = 0, bad = 0;
	std::vector<unsigned char> d;
	static Skeleton s;
	static h9sh::Rig r;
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
		for (int holds = 0; holds < 2; holds++)
			for (int y = 0; y < 2; y++)
			{
				const std::string why = Sweep(s, r, holds != 0, y == 0 ? 0.0f : 137.0f);
				if (!why.empty())
				{
					bad++;
					printf("%s: FAIL %s, facing %d: %s\n", e.path().string().c_str(), holds ? "holding" : "empty-handed", y == 0 ? 0 : 137, why.c_str());
				}
			}
	}
	printf("%d models, %d with an arm to push with (%d with both), %d failures\n", models, with, both, bad);
	return bad != 0 || with == 0 ? 1 : 0;
}

// a view model: the left arm's sweep, or the weapon pushed alone
static std::string ViewSweep(const Skeleton& s, const ViewArm& va)
{
	static Bone was[kMaxBones], b[kMaxBones];
	const size_t bytes = sizeof(Bone) * s.n;
	char text[96];
	memcpy(was, s.idle, bytes);
	for (int step = 0; step <= kSteps; step++)
	{
		const float p = (float)step / kSteps;
		memcpy(b, s.idle, bytes);
		Vec glow;
		bool shows = false;
		if (va.ok)
			shows = va.Apply(Row().view, p, b, glow);
		else
			h9sh::ViewJab(Row().view, p, b, s.n);
		if (step == 0 && 0 != memcmp(b, s.idle, bytes))
			return "moves at 0";
		for (int i = 0; i < s.n; i++)
		{
			if (!IsRotation(b[i]) && !(va.ok && shows && va.sub[i] != 0 && IsFolded(b[i])))
			{
				snprintf(text, sizeof(text), "bone %d is no rotation at %.3f", i, p);
				return text;
			}
			const bool swap = va.ok && va.sub[i] != 0 && p >= kSwap && p - 1.5f / kSteps < kSwap; // out of sight
			const float d = Len(Org(b[i]) - Org(was[i]));
			if (!swap && d > kJump)
			{
				snprintf(text, sizeof(text), "bone %d jumps %.2f units at %.3f", i, d, p);
				return text;
			}
		}
		memcpy(was, b, bytes);
	}
	return std::string();
}

static int Views(const char* folder)
{
	int models = 0, arms = 0, bad = 0;
	std::vector<unsigned char> d;
	static Skeleton s;
	static ViewArm va;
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
		const std::string why = ViewSweep(s, va);
		if (!why.empty())
		{
			bad++;
			printf("%s: FAIL %s\n", e.path().string().c_str(), why.c_str());
		}
	}
	printf("%d view models, %d with a left arm to push with, %d failures\n", models, arms, bad);
	return bad != 0 || models == 0 ? 1 : 0;
}

static int Pose(char** a, int n)
{
	const bool view = 0 == strcmp(a[0], "view");
	if (n < (view ? 5 : 6))
		return 2;
	std::vector<unsigned char> d;
	if (!Load(a[1], d))
		return 1;
	const File f = {d.data(), (int)d.size()};
	static Skeleton s;
	static Bone b[kMaxBones];
	FILE* in = fopen(a[2], "rb");
	if (!s.Read(f) || in == nullptr || fread(b, sizeof(Bone), s.n, in) != (size_t)s.n)
		return 1;
	fclose(in);
	const float p = (float)atof(a[3]);
	if (view)
	{
		static ViewArm va;
		va.Read(f);
		Vec glow;
		if (va.ok)
			va.Apply(Row().view, p, b, glow);
		else
			h9sh::ViewJab(Row().view, p, b, s.n);
	}
	else
	{
		static h9sh::Rig r;
		r.Read(f);
		h9sh::Apply(r, Row().player, Ease(p), 0.0f, atoi(a[4]) != 0, b);
	}
	FILE* out = fopen(a[view ? 4 : 5], "wb");
	if (out == nullptr)
		return 1;
	const bool ok = fwrite(b, sizeof(Bone), s.n, out) == (size_t)s.n;
	fclose(out);
	return ok ? 0 : 1;
}

int main(int argc, char** argv)
{
	if (argc == 3 && 0 == strcmp(argv[1], "player"))
		return Players(argv[2]);
	if (argc == 3 && 0 == strcmp(argv[1], "view"))
		return Views(argv[2]);
	if (argc >= 7 && 0 == strcmp(argv[1], "pose"))
		return Pose(argv + 2, argc - 2);
	printf("shovepose_test player <folder> | view <folder> | pose player <model> <bones> <p> <holds> <out> | pose view <model> <bones> <p> <out>\n");
	return 2;
}
