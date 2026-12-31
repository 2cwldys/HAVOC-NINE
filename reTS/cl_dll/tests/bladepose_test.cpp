/*
bladepose_test.cpp -- the katana's own-view poses (h9_blade_pose.h) on model files as they are on disk

  bladepose_test view <folder>          every v_katana*.mdl and v_*knife.mdl under it: every move of a fight played at 100 frames a second
    Failures: a bone that is no rotation, a blade that jumps, a hand off the grip, a wrist bent past what a wrist does, a pose at rest
    that is not the model's own. Exit code 1.

  With the word knife before the others (bladepose_test knife player <folder>) a knife's poses: guards only, in the left hand.

  bladepose_test clip <model> <script> <out>
    The bones of one model, frame by frame, for a picture: out is n x 3 x 4 floats a frame, 60 frames a second. The script is words:
    L R O T  cut from there, held 0.12 s;  l r o t  the same held 0.8 s;  1 2 3 4  a guard to the left, the right, above, below, 0.8 s,
    hit after 0.45;  x  the next cut is stopped as it lands

  bladepose_test player <folder>        every .mdl under it as a player model: each raise and guard, from each into each, in two directions
    A model without TS's skeleton is listed, not a failure. Failures: a bone that is no rotation, an arm that is stretched, a hand that
    jumps, the left hand off the hilt once the arms are up, a pose that is not the same turned with the model; an arm or the blade through
    his head or his trunk, an elbow behind his back, a wrist past what a wrist does. The head is measured by the skin of head and arms,
    while he looks ahead, up and down and while his run leans and turns him.
  bladepose_test fit <player folder>    looks for hands and elbows that hold each pose so, for BodyOf's table (half a minute)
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

static bool s_one; // the knives' poses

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
		if (!e.is_regular_file() || e.path().extension() != ".mdl" || !(s_one ? name.find("knife") != std::string::npos && name.compare(0, 2, "v_") == 0 : name.compare(0, 8, "v_katana") == 0) || !Load(e.path(), d))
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
			p.m.one = s_one;
			const char* const all = s_one ? "123413243142" : "LROTlrot1234xLxRxOxTxlxrLRLR3R1L2O4T";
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
					for (int h = 0; h < (s_one ? 1 : 2); h++)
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
	p.m.one = s_one;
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
	m.one = s_one;
	const float dt = 0.01f;
	char text[128] = "";
	for (int from = s_one ? 5 : 1; from <= 8; from++)
		for (int to = 0; to <= 8; to = to == 0 && s_one ? 5 : to + 1)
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
					if (m.q >= 1.0f && !s_one)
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
		if (0 == strncmp((const char*)f.p + at + i * 176, s_one ? "knife_idle" : "katana_idle", 32))
		{
			memmove(d.data() + at, d.data() + at + i * 176, 176);
			return true;
		}
	return false;
}

// ---- a body as it can be: how far an arm or the blade is inside the head or the trunk, how wrong the elbows and the wrists are --------

const int kWays = 240;

struct Man
{
	std::vector<unsigned char> d;
	PlayerBlade v;
	Skeleton sk;
	std::string name;
	struct Box { int bone; bool head; Vec lo, hi; };
	std::vector<Box> boxes;
	Vec fingers[2]; // the way of the hand in its own space
	// katana_idle looking ahead, 60 degrees down, 60 up: the sequence has the two ends; then leaned about his hips; then turned as far as a duel in
	// the game has the chest go from there, 7 and 8 with the blade raised, 9 and 10 on guard (TS's own block turns him)
	Bone look[11][kMaxBones];
	struct Point { int bone; Vec at; };
	std::vector<Point> sleeve[2]; // the skin of the arms, right and left
	int head;
	float reach[kWays];          // how far the skin of the head goes each way, in the head's own space

	static const Vec& Way(int k)
	{
		static Vec s_ways[kWays];
		static bool s_made;
		for (int i = 0; i < kWays && !s_made; i++)
			s_ways[i] = Round((i * 97) % kWays); // near ones apart: a point outside is known for one soon
		s_made = true;
		return s_ways[k];
	}
	static Vec Round(int k) // kWays of them, evenly round
	{
		const float z = 1.0f - (2.0f * k + 1.0f) / kWays, a = 2.39996f * k, h = sqrtf(1.0f - z * z);
		return V(h * cosf(a), h * sinf(a), z);
	}
	void ReadSkin(const File& f)
	{
		for (int i = 0; i < kWays; i++)
			reach[i] = -1e9f;
		head = -1;
		for (int i = 0; i < sk.n && head < 0; i++)
			if (0 == strncmp((const char*)f.p + f.I(144) + i * 112, "Bip01 Testa", 32) || 0 == strncmp((const char*)f.p + f.I(144) + i * 112, "Bip01 Head", 32))
				head = i;
		if (head < 0)
			return;
		static unsigned char ofHead[kMaxBones];
		sk.Mark(head, ofHead);
		const Mat inv = T(Rot(look[0][head]));
		for (int p = 0; p < f.I(204); p++)
		{
			const int model = f.I(f.I(208) + p * 76 + 72), count = f.I(model + 80); // the first of each part: what the body shows
			for (int i = 0; i < count; i++)
			{
				const int bone = f.p[f.I(model + 84) + i];
				float a[3];
				memcpy(a, f.p + f.I(model + 88) + i * 12, sizeof(a));
				if (ofHead[bone] != 0)
				{
					const Vec in = inv * (Org(look[0][bone]) + Rot(look[0][bone]) * V(a) - Org(look[0][head]));
					for (int k = 0; k < kWays; k++)
						reach[k] = fmaxf(reach[k], Dot(in, Way(k)));
				}
				for (int h = 0; h < 2; h++)
					if (v.subUpper[h][bone] != 0)
						sleeve[h].push_back({bone, V(a)});
			}
		}
	}
	// How deep the arms are in the head, by their skins; below 0 they are that far from it
	float InHead(const Bone* b, int from) const
	{
		float worst = -99.0f;
		if (head < 0 || reach[0] < -1e8f)
			return worst;
		const Mat inv = T(Rot(b[head]));
		for (int h = from; h < 2; h++)
			for (const Point& x : sleeve[h])
			{
				const Vec l = inv * (Org(b[x.bone]) + Rot(b[x.bone]) * x.at - Org(b[head]));
				float in = 1e9f;
				for (int k = 0; k < kWays && in > worst; k++)
					in = fminf(in, reach[k] - Dot(l, Way(k)));
				worst = fmaxf(worst, in);
			}
		return worst;
	}

	bool Read(const fs::path& p)
	{
		if (!Load(p, d) || !Armed(d))
			return false;
		{
			std::vector<unsigned char> up = d;
			const int at = File{up.data(), (int)up.size()}.I(168);
			int blends, anim;
			memcpy(&blends, up.data() + at + 120, 4);
			memcpy(&anim, up.data() + at + 124, 4);
			static Skeleton a, b;
			if (!a.Read({d.data(), (int)d.size()}))
				return false;
			if (blends > 1)
				anim += a.n * 12;
			memcpy(up.data() + at + 124, &anim, 4);
			if (!b.Read({up.data(), (int)up.size()}))
				return false;
			memcpy(look[1], a.idle, sizeof(look[1]));
			memcpy(look[2], b.idle, sizeof(look[2]));
			for (int i = 0; i < a.n; i++)
			{
				const int k = a.parent[i];
				if (k < 0)
				{
					Set(look[0][i], Mix(Rot(a.idle[i]), Rot(b.idle[i]), 0.5f), (Org(a.idle[i]) + Org(b.idle[i])) * 0.5f);
					continue;
				}
				const Mat ra = T(Rot(a.idle[k])), rb = T(Rot(b.idle[k]));
				const Vec o = (ra * (Org(a.idle[i]) - Org(a.idle[k])) + rb * (Org(b.idle[i]) - Org(b.idle[k]))) * 0.5f;
				Set(look[0][i], Rot(look[0][k]) * Mix(ra * Rot(a.idle[i]), rb * Rot(b.idle[i]), 0.5f), Org(look[0][k]) + Rot(look[0][k]) * o);
			}
		}
		const File f = {d.data(), (int)d.size()};
		if (!sk.Read(f))
			return false;
		static const float s_lean[8][3] = {{14, 0, 0}, {-10, 0, 0}, {0, 12, 0}, {0, -12, 0}, {6, 0, 6}, {6, 0, -6}, {6, 0, 25}, {6, 0, -8}}; // pitch, roll, yaw
		for (int k = 0; k < 8; k++)
		{
			const Mat m = Turn(V(0, 0, 1), s_lean[k][2] * kDeg) * Turn(V(0, 1, 0), s_lean[k][0] * kDeg) * Turn(V(1, 0, 0), s_lean[k][1] * kDeg);
			const Vec hips = Org(look[0][sk.n > 1 ? 1 : 0]);
			for (int i = 0; i < sk.n; i++)
				Set(look[3 + k][i], m * Rot(look[0][i]), hips + m * (Org(look[0][i]) - hips));
		}
		v.Read(f);
		name = p.filename().string();
		if (!v.ok)
			return false;
		ReadSkin(f);
		for (int k = 0; k < f.I(156); k++)
		{
			const int at = f.I(160) + k * 32, group = f.I(at + 4);
			const char* const of = (const char*)d.data() + f.I(144) + f.I(at) * 112;
			if (group < 1 || group > 3 || 0 == strncmp(of, "Bip01 Collo", 11) || 0 == strncmp(of, "Bip01 Neck", 10))
				continue;
			float r[6];
			memcpy(r, d.data() + at + 8, sizeof(r));
			boxes.push_back({f.I(at), group == 1, V(r[0], r[1], r[2]), V(r[3], r[4], r[5])});
		}
		for (int h = 0; h < 2; h++)
		{
			fingers[h] = V(0, 0, 0);
			for (int i = 0; i < sk.n; i++)
				if (sk.parent[i] == v.hand[h])
					fingers[h] = fingers[h] + sk.off[i];
			fingers[h] = Len(fingers[h]) > 0.1f ? Unit(fingers[h]) : V(1, 0, 0);
		}
		return !boxes.empty();
	}
};

struct Wrong // the worst of each: units inside, units inside, units behind, degrees, degrees
{
	float arm, blade, elbow, bend, twist;
	int where;
	float skin; // of the arms in the head
};

static float Outside(const Man& m, const Bone* b, const Man::Box& x, const Vec& p)
{
	const Vec l = T(Rot(b[x.bone])) * (p - Org(b[x.bone]));
	const float s = x.head ? 0.85f : 0.8f; // a box's corners are no body
	const Vec c = (x.lo + x.hi) * 0.5f, h = (x.hi - x.lo) * (0.5f * s), o = l - c;
	const Vec a = V(fabsf(o.x) - h.x, fabsf(o.y) - h.y, fabsf(o.z) - h.z);
	const float in = fminf(fmaxf(a.x, fmaxf(a.y, a.z)), 0.0f);
	return Len(V(fmaxf(a.x, 0), fmaxf(a.y, 0), fmaxf(a.z, 0))) + in;
}

static Wrong Amiss(const Man& m, const Bone* b)
{
	Wrong w = {};
	w.skin = m.InHead(b, s_one ? 1 : 0);
	const PlayerBlade& v = m.v;
	const Vec chest = (Org(b[v.upper[0]]) + Org(b[v.upper[1]])) * 0.5f;
	for (int h = s_one ? 1 : 0; h < 2; h++)
	{
		const Vec S = Org(b[v.upper[h]]), E = Org(b[v.fore[h]]), H = Org(b[v.hand[h]]), F = H + (Rot(b[v.hand[h]]) * m.fingers[h]) * 3.5f;
		for (const auto& x : m.boxes)
			for (int k = 0; k < 24; k++)
			{
				const float t = (k % 8 + 1) / 8.0f;
				if (k < 8 && !x.head && t < 0.7f)
					continue; // the shoulder grows out of the chest
				const Vec p = k < 8 ? S + (E - S) * t : (k < 16 ? E + (H - E) * t : H + (F - H) * t);
				const float in = (x.head ? 2.0f : 1.3f) - Outside(m, b, x, p);
				if (in > w.arm)
					w.arm = in, w.where = h * 10 + (x.head ? 1 : 2);
			}
		w.elbow = fmaxf(w.elbow, (h == 0 ? -7.0f : -5.0f) - (E - chest).x); // he faces +x, his right shoulder back
		const Vec along = Unit(H - E), hand = Rot(b[v.hand[h]]) * m.fingers[h];
		w.bend = fmaxf(w.bend, acosf(fmaxf(-1.0f, fminf(1.0f, Dot(along, hand)))) / kDeg);
		// the turn left between the forearm and the hand, against the rest pose's
		const Mat now = T(Rot(b[v.fore[h]])) * Rot(b[v.hand[h]]), rest = T(Rot(m.sk.rest[v.fore[h]])) * Rot(m.sk.rest[v.hand[h]]), t = now * T(rest);
		const Vec ax = T(Rot(b[v.fore[h]])) * along;
		const Vec q = V(t.m[2][1] - t.m[1][2], t.m[0][2] - t.m[2][0], t.m[1][0] - t.m[0][1]);
		w.twist = fmaxf(w.twist, fabsf(2.0f * atan2f(Dot(q, ax), 1.0f + t.m[0][0] + t.m[1][1] + t.m[2][2])) / kDeg);
	}
	const Mat hr = Rot(b[v.hand[s_one ? 1 : 0]]);
	const Vec tip = Unit(hr * (s_one ? V(0.507f, 0.241f, -0.828f) : V(0.0f, -0.10f, 1.0f))),
		hilt = Org(b[v.hand[s_one ? 1 : 0]]) + hr * (s_one ? V(2.4f, 0.8f, 0.3f) : V(4.4f, 1.5f, 0.0f));
	for (const auto& x : m.boxes)
		for (float s = s_one ? -3.0f : -8.0f; s <= (s_one ? 11.0f : 38.0f); s += 2.0f)
			w.blade = fmaxf(w.blade, 0.8f - Outside(m, b, x, hilt + tip * s));
	return w;
}

static BodyMotion Held(const BodyKey& k)
{
	BodyMotion m = {};
	m.one = s_one;
	m.q = 1.0f;
	m.now.at = V(k.hand);
	m.now.turn = Frame(V(k.tip), V(k.edge));
	for (int h = 0; h < 2; h++)
		m.elbow[h] = Unit(V(k.elbow[h]));
	return m;
}

static const char* const s_pose[8] = {"raise left", "raise right", "raise over", "raise thrust", "guard left", "guard right", "guard over", "guard thrust"};

static int Players(const char* folder)
{
	int models = 0, bad = 0, other = 0;
	std::vector<unsigned char> d;
	static PlayerBlade v;
	static Skeleton sk;
	float most = 0.0f, deepest[8] = {-99, -99, -99, -99, -99, -99, -99, -99};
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
		static Man man;
		man = Man();
		if (why.empty() && man.Read(e.path()))
			for (int pose = s_one ? 4 : 0; pose < 8; pose++)
			{
				memcpy(a, man.look[0], sizeof(Bone) * man.v.n);
				man.v.Apply(Held(s_one ? SmallBodyOf(pose % 4 + 1) : BodyOf(pose % 4 + 1, pose >= 4)), 0.0f, a);
				Wrong w = Amiss(man, a);
				for (int l = 1; l < 11; l++)
				{
					if (l > 6 && (l > 8) != (pose >= 4))
						continue;
					memcpy(a, man.look[l], sizeof(Bone) * man.v.n);
					man.v.Apply(Held(s_one ? SmallBodyOf(pose % 4 + 1) : BodyOf(pose % 4 + 1, pose >= 4)), 0.0f, a);
					w.skin = fmaxf(w.skin, man.InHead(a, s_one ? 1 : 0));
				}
				deepest[pose] = fmaxf(deepest[pose], w.skin);
				char text[200];
				snprintf(text, sizeof(text), "%s: arm %.1f and blade %.1f inside him, skin %.1f in the head, elbow %.1f behind him, wrist bent %.0f turned %.0f",
					s_pose[pose], w.arm, w.blade, w.skin, w.elbow, w.bend, w.twist);
				if (why.empty() && (w.skin > 1.0f || w.arm > 1.0f || w.blade > 1.0f || w.elbow > 1.0f || w.bend > 80.0f || w.twist > 90.0f))
					why = text;
			}
		most = fmaxf(most, off);
		if (!why.empty())
		{
			bad++;
			printf("FAIL %s: %s\n", e.path().filename().string().c_str(), why.c_str());
		}
	}
	for (int pose = s_one ? 4 : 0; pose < 8; pose++)
		printf("%s: skin %.1f in a head at the most\n", s_pose[pose], deepest[pose]);
	printf("%d models, %d with another skeleton, the left hand at most %.2f off the hilt, %d failed\n", models, other, most, bad);
	return bad != 0 || models == 0 ? 1 : 0;
}

const float kBend = 58.0f, kTwist = 58.0f; // degrees

static int Fit(const char* folder)
{
	static const char* const names[] = {"merc", "gordon", "Proletarian_healthy", "seal", "repuheavy", "hel_engineer", "vrd_officer", "XCCPsgts_woodland"};
	std::vector<Man> men;
	for (const char* n : names)
	{
		Man m;
		if (m.Read(fs::path(folder) / n / (std::string(n) + ".mdl")))
			men.push_back(m); // each trunk is much the same, so a few do
	}
	printf("%d men\n", (int)men.size());
	for (const Man& man : men)
	{
		const Wrong w = Amiss(man, man.look[0]);
		printf("%s: TS's own katana_idle: skin", man.name.c_str());
		static Bone t[kMaxBones];
		for (int l = 0; l < 9; l++)
			printf(" %.1f", man.InHead(man.look[l], 0));
		printf(" (raised left");
		for (int l = 0; l < 9; l++)
		{
			memcpy(t, man.look[l], sizeof(Bone) * man.v.n);
			man.v.Apply(Held(BodyOf(1, false)), 0.0f, t);
			printf(" %.1f", man.InHead(t, 0));
		}
		printf(") arm %.1f blade %.1f elbow %.1f bend %.0f twist %.0f\n", w.arm, w.blade, w.elbow, w.bend, w.twist);
	}
	// what each is to look like: the hand, the tip; two ways to hold the ones that lie across
	struct Want { int pose; float hand[3], tip[3]; };
	static const Want s_want[] = {{0, {11, 6, -4}, {-0.36f, 0.44f, 0.82f}}, {1, {7, -10, 0}, {-0.42f, -0.36f, 0.83f}}, {2, {14, -7, 10}, {-0.55f, 0.05f, 0.83f}},
		{3, {4, -9, -5}, {0.97f, 0.20f, 0.10f}}, {4, {13, 6, -4}, {0.18f, -0.10f, 0.98f}}, {5, {12, -10, -4}, {0.18f, 0.10f, 0.98f}},
		{6, {13, -6, 10}, {0.15f, 0.97f, 0.10f}}, {6, {13, 3, 10}, {0.15f, -0.97f, 0.10f}}, {7, {13, -6, -8}, {0.20f, 0.97f, 0.05f}}, {7, {13, 3, -8}, {0.20f, -0.97f, 0.05f}}};
	static const Want s_small[] = {{4, {12, 9, -4}, {0.18f, -0.10f, 0.98f}}, {5, {13, -4, -4}, {0.18f, 0.10f, 0.98f}}, {6, {13, 5, 10}, {0.15f, -0.97f, 0.10f}},
		{7, {13, 5, -8}, {0.20f, -0.97f, 0.05f}}};
	const int only = getenv("FIT") != nullptr ? atoi(getenv("FIT")) : -1; // one pose alone, so that several can be looked for at once
	srand(9);
	auto rnd = []() { return rand() / (float)RAND_MAX * 2.0f - 1.0f; };
	static Bone b[kMaxBones];
	for (const Want* w0 = s_one ? s_small : s_want; w0 != (s_one ? s_small + 4 : s_want + 10); w0++)
	{
		const Want& want = *w0;
		if (only >= 0 && want.pose != only)
			continue;
		const Vec wt = Unit(V(want.tip));
		auto cost = [&](const BodyKey& k, Wrong* worst) {
			const BodyMotion m = Held(k);
			float c = 0.0f;
			Wrong all = {};
			all.skin = -99.0f;
			for (const Man& man : men)
			for (int l : {0, 1, 2, 3, 5, 6, want.pose < 4 ? 7 : 9})
			{
				const float part = l == 0 ? 1.0f : 0.3f;
				memcpy(b, man.look[l], sizeof(Bone) * man.v.n);
				man.v.Apply(m, 0.0f, b);
				if (l > 2) // a lean: the head alone
				{
					const float in = fmaxf(man.InHead(b, s_one ? 1 : 0) + 1.0f, 0.0f);
					c += in * in * 3.0f;
					all.skin = fmaxf(all.skin, in - 1.0f);
					continue;
				}
				const Wrong w = Amiss(man, b);
				const float in = fmaxf(w.skin + 1.0f, 0.0f); // a finger's width between them
				c += in * in * 3.0f;
				all.skin = fmaxf(all.skin, in - 1.0f);
				const float bend = fmaxf(w.bend - kBend, 0.0f), twist = fmaxf(w.twist - kTwist, 0.0f);
				c += part * (w.arm * w.arm * 6.0f + w.blade * w.blade * 6.0f + w.elbow * w.elbow * 2.0f + bend * bend * 0.02f + twist * twist * 0.02f);
				if (l != 0)
					continue;
				all.arm = fmaxf(all.arm, w.arm), all.blade = fmaxf(all.blade, w.blade), all.elbow = fmaxf(all.elbow, w.elbow);
				all.bend = fmaxf(all.bend, w.bend), all.twist = fmaxf(all.twist, w.twist);
			}
			const Vec off = V(k.hand) - V(want.hand);
			const float turn = acosf(fminf(1.0f, Dot(Unit(V(k.tip)), wt))) / kDeg;
			if (worst != nullptr)
				*worst = all;
			const Vec hang = Unit(V(-0.1f, 0.5f, -0.85f)) - Unit(V(k.elbow[1])); // one arm alone can do it in many ways: the one that hangs as an arm does
			return c / men.size() + Dot(off, off) * 0.4f + turn * turn * 0.015f + (s_one ? Dot(hang, hang) * 0.5f : 0.0f);
		};
		BodyKey best = {};
		float at = 1e9f;
		for (int run = 0; run < 14; run++)
		{
			BodyKey k = {};
			for (int i = 0; i < 3; i++)
			{
				k.hand[i] = want.hand[i];
				k.tip[i] = want.tip[i];
				k.edge[i] = rnd();
				k.elbow[0][i] = rnd();
				k.elbow[1][i] = rnd();
			}
			float c = cost(k, nullptr), size = 1.0f;
			for (int n = 0; n < 2000; n++, size *= 0.998f)
			{
				BodyKey t = k;
				for (int i = 0; i < 3; i++)
				{
					t.hand[i] += rnd() * 2.0f * size;
					t.tip[i] += rnd() * 0.15f * size;
					t.edge[i] += rnd() * 0.5f * size;
					t.elbow[0][i] += rnd() * 0.5f * size;
					t.elbow[1][i] += rnd() * 0.5f * size;
				}
				const float tc = cost(t, nullptr);
				if (tc < c)
					k = t, c = tc;
			}
			if (c < at)
				best = k, at = c;
		}
		Wrong w;
		cost(best, &w);
		auto n3 = [](const float* a, bool unit) { Vec u = V(a); if (unit) u = Unit(u); printf("{%.2ff, %.2ff, %.2ff}", u.x, u.y, u.z); };
		printf("%-12s %.2f  skin %.1f arm %.1f blade %.1f elbow %.1f bend %.0f twist %.0f\n	{", s_pose[want.pose], at, w.skin, w.arm, w.blade, w.elbow, w.bend, w.twist);
		n3(best.hand, false), printf(", "), n3(best.tip, true), printf(", "), n3(best.edge, true), printf(", {"), n3(best.elbow[0], true), printf(", "), n3(best.elbow[1], true), printf("}}\n");
	}
	return 0;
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
	m.one = s_one;
	m.Step(atoi(a[4]), atoi(a[5]) == 1, 1.0f);
	if (atoi(a[5]) == 2) // a cut, so many seconds after it was let go
	{
		m.Swing(atoi(a[4]));
		for (float t = 0.0f; t < (float)atof(a[6]) - 0.004f; t += 0.01f)
			m.Step(0, false, 0.01f);
	}
	else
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
	if (argc > 1 && 0 == strcmp(argv[1], "knife"))
		s_one = true, argc--, argv++;
	if (argc == 3 && 0 == strcmp(argv[1], "view"))
		return Check(argv[2]);
	if (argc == 5 && 0 == strcmp(argv[1], "clip"))
		return Clip(argv[2], argv[3], argv[4]);
	if (argc == 3 && 0 == strcmp(argv[1], "player"))
		return Players(argv[2]);
	if (argc == 3 && 0 == strcmp(argv[1], "fit"))
		return Fit(argv[2]);
	if (argc == 8 && 0 == strcmp(argv[1], "stand"))
		return Stand(argv);
	printf("bladepose_test view <folder> | clip <model> <script> <out>\n");
	return 2;
}
