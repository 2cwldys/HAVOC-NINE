/*
bladepose_test.cpp -- the katana's own-view poses (h9_blade_pose.h) on model files as they are on disk

  bladepose_test view <folder>          every v_katana*.mdl under it: every move of a fight played at 100 frames a second
    Failures: a bone that is no rotation, a blade that jumps, a hand off the grip, a wrist bent past what a wrist does, a pose at rest
    that is not the model's own. Exit code 1.

  bladepose_test clip <model> <script> <out>
    The bones of one model, frame by frame, for a picture: out is n x 3 x 4 floats a frame, 60 frames a second. The script is words:
    L R O T  cut from there, held 0.12 s;  l r o t  the same held 0.8 s;  1 2 3 4  a guard to the left, the right, above, below, 0.8 s,
    hit after 0.45;  x  the next cut is stopped as it lands

  bladepose_test player <folder>        every .mdl under it as a player model: each raise and guard, from each into each, in two directions
    A model without TS's skeleton is listed, not a failure. Failures: a bone that is no rotation, an arm that is stretched, a hand that
    jumps, the left hand off the hilt once the arms are up, a pose that is not the same turned with the model.
  bladepose_test stand <model> <bones in> <dir 1..4> <guard 0|1> <q> <bones out>
    One pose of one model, for a picture: the bones n x 3 x 4 floats, the player facing +x.
*/

#include "h9_blade_pose.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <filesystem>
#include <functional>

using namespace h9bp;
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

struct Play
{
	h9blade::State s = h9blade::Fresh();
	h9blade::Numbers n = {0.15f, 0.2f, 0.6f};
	Motion m = {};
	bool stop = false;

	void Run(char c, float fps, const std::function<void()>& frame);
};

void Play::Run(char c, float fps, const std::function<void()>& frame)
{
	using namespace h9blade;
	static const char s_quick[] = "?LROT", s_held[] = "?lrot", s_guard[] = "?1234";
	const float dt = 1.0f / fps;
	if (c == 'x')
	{
		stop = true;
		return;
	}
	float hold = 0.0f, until = 0.0f;
	int wish = 0;
	bool guard = false;
	for (int d = 1; d < DIR_COUNT; d++)
	{
		if (c == s_quick[d])
			wish = d, hold = 0.12f, until = 1.1f;
		if (c == s_held[d])
			wish = d, hold = 0.8f, until = 1.9f;
		if (c == s_guard[d])
			wish = d, hold = 0.8f, until = 1.3f, guard = true;
	}
	bool hit = false;
	for (float t = 0.0f; t < until; t += dt)
	{
		Input in = {};
		in.attack = !guard && t < hold;
		in.guard = guard && t < hold;
		in.canCut = in.canGuard = true;
		in.wish = wish;
		in.dt = dt;
		const int ev = h9blade::Step(s, in, n);
		if (ev == EVENT_LAND && stop)
		{
			m.Stopped();
			stop = false;
		}
		if (guard && t >= 0.45f && !hit)
		{
			m.Struck();
			hit = true;
		}
		m.Step(s, n, dt);
		frame();
	}
	s.refused = DIR_NONE;
}

// How far a wrist is bent from the way it is in the idle, degrees; and whether the sawn off end of the forearm is in the picture
static float Bend(const Bone* b, const Skeleton& s, const ViewBlade& v, int h)
{
	const Vec was = T(Rot(s.idle[v.hand[h]])) * (Org(s.idle[v.fore[h]]) - Org(s.idle[v.hand[h]]));
	const Vec is = T(Rot(b[v.hand[h]])) * (Org(b[v.fore[h]]) - Org(b[v.hand[h]]));
	return acosf(fmaxf(-1.0f, fminf(1.0f, Dot(Unit(was), Unit(is))))) / kDeg;
}
static bool SeesElbow(const Bone* b, const ViewBlade& v, int h)
{
	const Vec e = Org(b[v.fore[h]]);
	return e.x > 1.0f && fabsf(e.y) < e.x - 1.0f && fabsf(e.z) < e.x * 0.75f - 1.0f;
}

static int Check(const char* folder)
{
	int models = 0, bad = 0;
	std::vector<unsigned char> d;
	static ViewBlade v;
	static Skeleton sk;
	for (const auto& e : fs::recursive_directory_iterator(folder))
	{
		const std::string name = e.path().filename().string();
		if (!e.is_regular_file() || e.path().extension() != ".mdl" || 0 != name.compare(0, 8, "v_katana") || !Load(e.path(), d))
			continue;
		models++;
		const File f = {d.data(), (int)d.size()};
		v.Read(f);
		sk.Read(f);
		std::string why = v.ok ? "" : "no blade or no hands found";
		float most = 0.0f, worst[2] = {}, turned = 0.0f;
		if (v.ok)
		{
			static Bone was[kMaxBones], b[kMaxBones];
			const size_t bytes = sizeof(Bone) * v.n;
			memcpy(was, sk.idle, bytes);
			Play p;
			const char* const all = "LROTlrot1234xLxRxOxTxlxrLRLR3R1L2O4T";
			for (const char* c = all; *c != 0; c++)
				p.Run(*c, 100.0f, [&]() {
					memcpy(b, sk.idle, bytes);
					v.Apply(p.m.now, p.m.weight, b);
					char text[128] = "";
					if (p.m.stage == STAGE_NONE && 0 != memcmp(b, sk.idle, bytes))
						snprintf(text, sizeof(text), "moved at rest");
					for (int i = 0; i < v.n; i++)
						for (int x = 0; x < 3; x++)
							for (int y = x; y < 3; y++)
							{
								const float q = b[i][0][x] * b[i][0][y] + b[i][1][x] * b[i][1][y] + b[i][2][x] * b[i][2][y];
								if (!(fabsf(q - (x == y ? 1.0f : 0.0f)) < 0.01f))
									snprintf(text, sizeof(text), "bone %d is no rotation", i);
							}
					const float step = Len(Org(b[v.blade]) - Org(was[v.blade]));
					const Vec t0 = Col(Rot(was[v.blade]), 0), t1 = Col(Rot(b[v.blade]), 0);
					const float turn = acosf(fmaxf(-1.0f, fminf(1.0f, Dot(t0, t1)))) / kDeg;
					most = fmaxf(most, step);
					turned = fmaxf(turned, turn);
					if (step > 3.0f || turn > 32.0f)
						snprintf(text, sizeof(text), "the blade jumps %.1f units, %.0f degrees", step, turn);
					for (int h = 0; h < 2; h++)
					{
						worst[h] = fmaxf(worst[h], Bend(b, sk, v, h));
						const Vec mid = V(0.0f, 0.5f, 0.0f), on = T(Rot(b[v.blade])) * (Org(b[v.hand[h]]) - Org(b[v.blade])) - mid, idle = v.handAt[h] - mid;
						if (fabsf(on.x - idle.x) > 0.05f || fabsf(Len(on) - Len(idle)) > 0.05f)
							snprintf(text, sizeof(text), "hand %d is off the grip", h);
						if (SeesElbow(b, v, h))
							snprintf(text, sizeof(text), "the end of forearm %d is in the picture", h);
					}
					if (text[0] != 0 && why.empty())
						why = std::string(text) + " in " + std::string(1, *c);
					memcpy(was, b, bytes);
				});
			if (why.empty() && (worst[0] > 95.0f || worst[1] > 95.0f))
				why = "a wrist is bent too far";
		}
		bad += why.empty() ? 0 : 1;
		printf("%s %s: step %.2f, turn %.1f, wrists %.0f %.0f %s\n", why.empty() ? "ok  " : "FAIL", e.path().parent_path().filename().string().c_str(), most, turned,
			worst[0], worst[1], why.c_str());
	}
	printf("%d models, %d failed\n", models, bad);
	return bad != 0 || models == 0 ? 1 : 0;
}

static int Clip(const char* model, const char* script, const char* out)
{
	std::vector<unsigned char> d;
	static ViewBlade v;
	static Skeleton sk;
	if (!Load(model, d))
		return 1;
	const File f = {d.data(), (int)d.size()};
	v.Read(f);
	FILE* o = v.ok && sk.Read(f) ? fopen(out, "wb") : nullptr;
	if (o == nullptr)
		return 1;
	static Bone b[kMaxBones];
	Play p;
	int frames = 0;
	for (const char* c = script; *c != 0; c++)
		p.Run(*c, 60.0f, [&]() {
			memcpy(b, sk.idle, sizeof(Bone) * v.n);
			v.Apply(p.m.now, p.m.weight, b);
			fwrite(b, sizeof(Bone), v.n, o);
			frames++;
		});
	fclose(o);
	printf("%d frames, %d bones, wrists %.0f %.0f\n", frames, v.n, Bend(b, sk, v, 0), Bend(b, sk, v, 1));
	return 0;
}

static std::string Body(const PlayerBlade& v, const Skeleton& sk, float yaw, Bone* last, float* off)
{
	static Bone in[kMaxBones], b[kMaxBones], was[kMaxBones];
	const size_t bytes = sizeof(Bone) * v.n;
	const Mat r = Turn(V(0, 0, 1), yaw * kDeg);
	for (int i = 0; i < v.n; i++)
		Set(in[i], r * Rot(sk.idle[i]), r * Org(sk.idle[i]));
	memcpy(was, in, bytes);
	BodyMotion m = {};
	const float dt = 0.01f;
	char text[128] = "";
	for (int from = 1; from <= 8; from++)
		for (int to = 0; to <= 8; to++)
			for (int half = 0; half < 2; half++)
			{
				const int pose = half == 0 ? from : to;
				for (int k = 0; k < 40; k++)
				{
					m.Step(pose == 0 ? 0 : (pose - 1) % 4 + 1, pose > 4, dt);
					if (pose > 4 && k == 25)
						m.Struck();
					memcpy(b, in, bytes);
					const bool on = v.Apply(m, yaw, b);
					if (!on && 0 != memcmp(b, in, bytes))
						return "moved at rest";
					for (int i = 0; i < v.n; i++)
						for (int x = 0; x < 3; x++)
							for (int y = x; y < 3; y++)
								if (!(fabsf(b[i][0][x] * b[i][0][y] + b[i][1][x] * b[i][1][y] + b[i][2][x] * b[i][2][y] - (x == y ? 1.0f : 0.0f)) < 0.01f))
									snprintf(text, sizeof(text), "bone %d is no rotation", i);
					for (int h = 0; h < 2; h++)
					{
						if (fabsf(Len(Org(b[v.fore[h]]) - Org(b[v.upper[h]])) - Len(Org(in[v.fore[h]]) - Org(in[v.upper[h]]))) > 0.05f ||
							fabsf(Len(Org(b[v.hand[h]]) - Org(b[v.fore[h]])) - Len(Org(in[v.hand[h]]) - Org(in[v.fore[h]]))) > 0.05f)
							snprintf(text, sizeof(text), "arm %d is stretched", h);
						const float step = Len(Org(b[v.hand[h]]) - Org(was[v.hand[h]]));
						if (step > 7.0f)
							snprintf(text, sizeof(text), "hand %d jumps %.1f units from %d to %d", h, step, from, to);
					}
					if (m.q >= 1.0f)
					{
						const float scale = (Len(Org(in[v.fore[0]]) - Org(in[v.upper[0]])) + Len(Org(in[v.hand[0]]) - Org(in[v.fore[0]]))) / 21.72f;
						const Vec hilt = Org(b[v.hand[0]]) + (Rot(b[v.hand[0]]) * V(4.37f, 3.03f, -4.39f)) * scale;
						const float d = Len(Org(b[v.hand[1]]) - hilt);
						*off = fmaxf(*off, d);
						if (d > 0.8f) // the Mechs' arms are the ones that come short, and they hold no katana
							snprintf(text, sizeof(text), "the left hand is %.1f off the hilt in %d", d, pose);
					}
					memcpy(was, b, bytes);
					if (text[0] != 0)
						return text;
				}
			}
	memcpy(last, b, bytes);
	return std::string();
}

// The file with katana_idle in the place of its first sequence, for that is the pose the arms leave: false when it has none
static bool Armed(std::vector<unsigned char>& d)
{
	const File f = {d.data(), (int)d.size()};
	const int seqs = f.I(164), at = f.I(168);
	if (seqs <= 0 || seqs > 4096 || !f.Has(at, seqs * 176))
		return false;
	for (int i = 0; i < seqs; i++)
		if (0 == strncmp((const char*)f.p + at + i * 176, "katana_idle", 32))
		{
			memmove(d.data() + at, d.data() + at + i * 176, 176);
			return true;
		}
	return false;
}

static int Players(const char* folder)
{
	int models = 0, bad = 0, other = 0;
	std::vector<unsigned char> d;
	static PlayerBlade v;
	static Skeleton sk;
	float most = 0.0f;
	for (const auto& e : fs::recursive_directory_iterator(folder))
	{
		if (!e.is_regular_file() || e.path().extension() != ".mdl" || !Load(e.path(), d))
			continue;
		Armed(d);
		const File f = {d.data(), (int)d.size()};
		if (!sk.Read(f))
			continue;
		models++;
		v.Read(f);
		if (!v.ok)
		{
			other++;
			printf("own  %s: not TS's skeleton, keeps its own animations\n", e.path().filename().string().c_str());
			continue;
		}
		static Bone a[kMaxBones], b[kMaxBones];
		float off = 0.0f;
		std::string why = Body(v, sk, 0.0f, a, &off);
		if (why.empty())
			why = Body(v, sk, 130.0f, b, &off);
		const Mat r = Turn(V(0, 0, 1), 130.0f * kDeg);
		for (int i = 0; i < v.n && why.empty(); i++)
			if (Len(r * Org(a[i]) - Org(b[i])) > 0.05f)
				why = "is not the same turned with the model";
		most = fmaxf(most, off);
		if (!why.empty())
		{
			bad++;
			printf("FAIL %s: %s\n", e.path().filename().string().c_str(), why.c_str());
		}
	}
	printf("%d models, %d with another skeleton, the left hand at most %.2f off the hilt, %d failed\n", models, other, most, bad);
	return bad != 0 || models == 0 ? 1 : 0;
}

static int Stand(char** a)
{
	std::vector<unsigned char> d;
	static PlayerBlade v;
	static Bone b[kMaxBones];
	if (!Load(a[2], d))
		return 1;
	const File f = {d.data(), (int)d.size()};
	v.Read(f);
	FILE* in = fopen(a[3], "rb");
	if (!v.ok || in == nullptr || fread(b, sizeof(Bone), v.n, in) != (size_t)v.n)
		return 1;
	fclose(in);
	BodyMotion m = {};
	m.Step(atoi(a[4]), atoi(a[5]) != 0, 1.0f);
	m.q = (float)atof(a[6]);
	v.Apply(m, 0.0f, b);
	FILE* out = fopen(a[7], "wb");
	if (out == nullptr)
		return 1;
	fwrite(b, sizeof(Bone), v.n, out);
	fclose(out);
	return 0;
}

int main(int argc, char** argv)
{
	if (argc == 3 && 0 == strcmp(argv[1], "view"))
		return Check(argv[2]);
	if (argc == 5 && 0 == strcmp(argv[1], "clip"))
		return Clip(argv[2], argv[3], argv[4]);
	if (argc == 3 && 0 == strcmp(argv[1], "player"))
		return Players(argv[2]);
	if (argc == 8 && 0 == strcmp(argv[1], "stand"))
		return Stand(argv);
	printf("bladepose_test view <folder> | clip <model> <script> <out>\n");
	return 2;
}
