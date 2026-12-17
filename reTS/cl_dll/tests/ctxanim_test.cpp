/*
ctxanim_test.cpp -- the contextual animations' poses (h9_ctxanim_pose.h, h9_ctxanim_table.h) on model files as they are on disk

  ctxanim_test view <folder>      every v_*.mdl under it: the left arm found, and for each animation the sweep from 0 to 1
  ctxanim_test player <folder>    every .mdl under it as a player model, the same, and the closed hand put back in the file
    A model without a hand to raise is listed, not a failure. Failures: a bone that is no rotation, a bone that jumps from one
    step of the sweep to the next, a pose at 0 that is not the model's own, a file not as it was after the draw. Exit code 1.

  ctxanim_test pose <view|player> <kind> <model> <bones> <p> <bones out> [<model out>]
    One pose of one model, for a picture: bones is n x 3 x 4 floats (the view model's space, or the world with the player
    facing +x); out come the posed ones with the glow's place (3 floats) after them, and the model with the hand closed.
*/

#include "h9_ctxanim_table.h"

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

static bool Save(const char* p, const void* d, size_t n, const void* d2 = nullptr, size_t n2 = 0)
{
	FILE* f = fopen(p, "wb");
	if (f == nullptr)
		return false;
	const bool ok = fwrite(d, 1, n, f) == n && (n2 == 0 || fwrite(d2, 1, n2, f) == n2);
	fclose(f);
	return ok;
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

static const int kSteps = 200;
static const float kJump = 1.5f; // units a bone may go in one step, 1/200 of the way

static std::string Sweep(const Skeleton& s, bool view, const ViewArm& va, const PlayerArm& pa, const Kind& k)
{
	static Bone was[kMaxBones], b[kMaxBones];
	const size_t bytes = sizeof(Bone) * s.n;
	Vec glow;
	memcpy(b, s.idle, bytes);
	if (view ? va.Apply(k.view, 0.0f, b, glow) : pa.Apply(k.player, 0.0f, 0.0f, b, glow))
		return "shows at 0";
	if (0 != memcmp(b, s.idle, bytes))
		return "moves at 0";
	memcpy(was, b, bytes);
	for (int step = 1; step <= kSteps; step++)
	{
		const float p = (float)step / kSteps;
		memcpy(b, s.idle, bytes);
		const bool shows = view ? va.Apply(k.view, p, b, glow) : pa.Apply(k.player, Ease(p), 0.0f, b, glow);
		char text[96];
		for (int i = 0; i < s.n; i++)
		{
			if (!IsRotation(b[i]) && !(view && shows && va.sub[i] != 0 && IsFolded(b[i])))
			{
				snprintf(text, sizeof(text), "bone %d is no rotation at %.3f", i, p);
				return text;
			}
			// a view arm changes its pose out of sight at kSwap
			const bool swap = view && va.sub[i] != 0 && p >= kSwap && p - 1.5f / kSteps < kSwap;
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

static int Check(bool view, const char* folder)
{
	int models = 0, with = 0, soft = 0, bones = 0, bad = 0;
	std::vector<unsigned char> d;
	static ViewArm va;
	static PlayerArm pa;
	static Skeleton s;
	for (const auto& e : fs::recursive_directory_iterator(folder))
	{
		const std::string name = e.path().filename().string();
		if (!e.is_regular_file() || e.path().extension() != ".mdl" || (view && 0 != name.compare(0, 2, "v_")) || !Load(e.path(), d))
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
		if (view)
			va.Read(f);
		else
			pa.Read(f);
		if (view ? !va.ok : !pa.ok)
		{
			printf("%s: no hand to raise\n", e.path().string().c_str());
			continue;
		}
		with++;
		if (!view)
			(pa.soft ? soft : bones)++;
		for (int kind = 1; kind < H9CA_COUNT; kind++)
		{
			std::string why = Sweep(s, view, va, pa, kKinds[kind]);
			if (why.empty() && !view && pa.soft && kKinds[kind].player.fist > 0.0f) // (an open hand, as the shove's, stays open)
			{
				const std::vector<unsigned char> file = d;
				const bool closed = pa.FistBegin(d.data(), kKinds[kind].player, 1.0f);
				const bool changed = file != d;
				if (closed)
					pa.FistEnd(d.data());
				if (!closed || !changed)
					why = "its hand does not close";
				else if (file != d)
					why = "the file is not as it was after the draw";
			}
			if (!why.empty())
			{
				bad++;
				printf("%s: FAIL %s: %s\n", e.path().string().c_str(), kKinds[kind].name, why.c_str());
			}
		}
	}
	printf("%d models, %d with a hand to raise", models, with);
	if (!view)
		printf(" (%d closed by finger bones, %d by the mesh)", bones, soft);
	printf(", %d failures\n", bad);
	return bad != 0 || with == 0 ? 1 : 0;
}

static int Pose(char** a, int n)
{
	const bool view = 0 == strcmp(a[0], "view");
	const int kind = atoi(a[1]);
	const float p = (float)atof(a[4]);
	std::vector<unsigned char> d;
	if (kind <= 0 || kind >= H9CA_COUNT || !Load(a[2], d))
		return 1;
	const File f = {d.data(), (int)d.size()};
	static Skeleton s;
	static ViewArm va;
	static PlayerArm pa;
	static Bone b[kMaxBones];
	FILE* in = fopen(a[3], "rb");
	if (!s.Read(f) || in == nullptr || fread(b, sizeof(Bone), s.n, in) != (size_t)s.n)
		return 1;
	fclose(in);
	Vec glow = V(0, 0, 0);
	bool shows;
	if (view)
	{
		va.Read(f);
		shows = va.Apply(kKinds[kind].view, p, b, glow);
	}
	else
	{
		pa.Read(f);
		shows = pa.Apply(kKinds[kind].player, Ease(p), 0.0f, b, glow);
		if (shows)
			pa.FistBegin(d.data(), kKinds[kind].player, Ease(p));
	}
	if (!Save(a[5], b, sizeof(Bone) * s.n, &glow, shows ? sizeof(glow) : 0) || (n > 6 && !Save(a[6], d.data(), d.size())))
		return 1;
	return 0;
}

int main(int argc, char** argv)
{
	if (argc == 3 && 0 == strcmp(argv[1], "view"))
		return Check(true, argv[2]);
	if (argc == 3 && 0 == strcmp(argv[1], "player"))
		return Check(false, argv[2]);
	if (argc >= 8 && 0 == strcmp(argv[1], "pose"))
		return Pose(argv + 2, argc - 2);
	printf("ctxanim_test view <folder> | player <folder> | pose <view|player> <kind> <model> <bones> <p> <bones out> [<model out>]\n");
	return 2;
}
