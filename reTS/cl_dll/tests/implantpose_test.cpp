/*
implantpose_test.cpp -- the implant gestures (h9_implantpose_calc.h, h9_implantpose_table.h)

  implantpose_test                 the rules: a use read from two MSImp SHOWs, the slot's gesture, the debounce, the timing
  implantpose_test view <folder>   every v_*.mdl under it: each gesture's sweep from 0 to 1 on the left arm, no bone that is no
                                   rotation, none that jumps (the ctxanim test's own measure)
  implantpose_test player <folder> every .mdl under it as a player model, the same
    A model without a hand to raise is listed, not a failure. Exit code 1 on a failure.

  implantpose_test pose view <gesture> <model> <out.json> <p> [<p> ...]
  implantpose_test pose player <gesture> <model> <out.json> <q> [<out.mdl>]
    For a picture: the model's first frame posed, as an animation SMAK adds to the model (smak sequence-add <model> out.json -o
    posed.mdl, then smak render posed.mdl --seq <name> --frame <n> --view first). One frame per p; the player's at q, facing +x,
    and the model with its hand closed when it has no finger bones. Bones folded out of the picture go far behind the eye.
*/

#include "h9_implantpose_table.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <filesystem>

using namespace h9ip;
namespace fs = std::filesystem;

static int s_fail = 0;
static void Check(bool ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL %s\n", what);
		s_fail++;
	}
}

// ---- the rules ----------------------------------------------------------------------------------------------------------------

static msimp::State Show(float at, int slot0, int flags0, float left0, float total0, float active0, int n = 1, int slot1 = 1, int flags1 = 1,
	float left1 = 0, float total1 = 10, float active1 = 0)
{
	msimp::State s;
	s.Clear();
	s.shown = true;
	s.at = at;
	s.n = n;
	s.m[0].slot = slot0;
	s.m[0].flags = flags0;
	s.m[0].left = left0;
	s.m[0].total = total0;
	s.m[0].active = active0;
	if (n > 1)
	{
		s.m[1].slot = slot1;
		s.m[1].flags = flags1;
		s.m[1].left = left1;
		s.m[1].total = total1;
		s.m[1].active = active1;
	}
	return s;
}

static void Rules()
{
	using namespace msimp;
	msimp::State none;
	none.Clear();

	// the slots' gestures
	Check(GestureOfSlot(0) == GESTURE_TEMPLE && GestureOfSlot(1) == GESTURE_TEMPLE, "os and optics touch the temple");
	Check(GestureOfSlot(2) == GESTURE_FIST, "arms clench a fist");
	Check(GestureOfSlot(3) == GESTURE_PALM && GestureOfSlot(4) == GESTURE_PALM, "legs and nervous show the palm");
	Check(GestureOfSlot(5) == GESTURE_CHEST && GestureOfSlot(6) == GESTURE_CHEST, "circulatory and skeleton the chest");
	Check(GestureOfSlot(-1) == GESTURE_NONE && GestureOfSlot(7) == GESTURE_NONE, "no slot, no gesture");
	Check(GestureOfEffect(1) == GESTURE_TEMPLE && GestureOfEffect(2) == GESTURE_NONE && GestureOfEffect(0) == GESTURE_NONE,
		"the Sandevistan's effect touches the temple, others none");
	Check(GestureOfArg("chest") == GESTURE_CHEST && GestureOfArg("5") == GESTURE_CHEST && GestureOfArg(nullptr) == GESTURE_TEMPLE &&
			GestureOfArg("9") == GESTURE_NONE && GestureOfArg("x") == GESTURE_NONE,
		"the test command's argument");

	// ready, then the effect starts and the cooldown restarts: a use
	const msimp::State ready = Show(10.0f, 1, FLAG_READY, 0, 20, 0);
	Check(UsedSlot(ready, Show(12.0f, 1, FLAG_ACTIVE, 20, 20, 10), 12.0f) == 1, "effect and cooldown start: a use of slot 1");
	Check(UsedSlot(ready, Show(12.0f, 1, 0, 20, 20, 0), 12.0f) == 1, "the cooldown alone restarts (no running effect): a use");
	Check(UsedSlot(ready, Show(12.0f, 1, FLAG_ACTIVE, 0, 0, 5), 12.0f) == 1, "the effect alone starts (no cooldown): a use");
	// the 5 s resend with nothing new: no use
	const msimp::State cooling = Show(12.0f, 1, FLAG_ACTIVE, 20, 20, 10);
	Check(UsedSlot(cooling, Show(17.0f, 1, FLAG_ACTIVE, 15.1f, 20, 5.1f), 17.0f) == -1, "a resend counting down is no use");
	Check(UsedSlot(cooling, Show(17.0f, 1, 0, 15.0f, 20, 0), 17.0f) == -1, "the effect over is no use");
	Check(UsedSlot(ready, Show(15.0f, 1, FLAG_READY, 0, 20, 0), 15.0f) == -1, "still ready is no use");
	// used again before the cooldown ran out (a tier with no cooldown left, say): the cooldown jumps back up
	Check(UsedSlot(Show(10.0f, 1, 0, 2.0f, 20, 0), Show(11.0f, 1, FLAG_ACTIVE, 20, 20, 10), 11.0f) == 1, "used again: a use");
	// first seen: the map's first SHOW, an implant just installed
	Check(UsedSlot(none, Show(1.0f, 1, FLAG_ACTIVE, 20, 20, 10), 1.0f) == -1, "the first SHOW is no use");
	Check(UsedSlot(ready, Show(12.0f, 2, FLAG_ACTIVE, 20, 20, 10), 12.0f) == -1, "a slot first seen is no use");
	// the overload locks the actives: no use
	msimp::State over = Show(12.0f, 1, FLAG_BLOCKED, 8, 20, 0);
	Check(UsedSlot(ready, over, 12.0f) == -1, "a blocked meter's restart is no use");
	over.m[0].flags = 0;
	over.loadFlags = LOAD_OVERLOAD;
	Check(UsedSlot(ready, over, 12.0f) == -1, "a restart in overload is no use");
	// two meters: the second used
	const msimp::State two = Show(10.0f, 0, FLAG_READY, 0, 30, 0, 2, 5, FLAG_READY, 0, 15, 0);
	Check(UsedSlot(two, Show(11.0f, 0, FLAG_READY, 0, 30, 0, 2, 5, 0, 15, 15, 0), 11.0f) == 5, "the second meter used: slot 5");
	// the meters' order changed (one removed): matched by slot
	Check(UsedSlot(two, Show(11.0f, 5, FLAG_READY, 0, 15, 0), 11.0f) == -1, "matched by slot, not by place");
	// a late message: the clock gone back is taken as no time gone
	Check(UsedSlot(Show(10.0f, 1, 0, 5.0f, 20, 0), Show(9.0f, 1, 0, 5.2f, 20, 0), 9.0f) == -1, "the clock gone back is no use");

	// the run: debounce and timing
	Run r;
	r.Clear();
	Check(r.Wanted(0.0f, 0.4f) == GESTURE_NONE, "nothing at first");
	Check(r.Start(GESTURE_TEMPLE, 5.0f), "a use starts");
	Check(!r.Start(GESTURE_TEMPLE, 5.2f), "the same use told again does not");
	Check(r.Start(GESTURE_CHEST, 5.25f), "another gesture does");
	Check(r.Start(GESTURE_CHEST, 5.8f), "the same gesture a moment later does");
	Check(r.Wanted(5.9f, 0.4f) == GESTURE_CHEST && r.Wanted(6.21f, 0.4f) == GESTURE_NONE, "wanted for its time");
	Check(r.Wanted(1.0f, 0.4f) == GESTURE_NONE, "a new map's clock: none");
	Check(!r.Start(GESTURE_NONE, 7.0f) && !r.Start(GESTURE_COUNT, 7.0f), "no gesture starts nothing");

	// the table: every row named, its whole time about half a second, and the kinds never the network's
	for (int g = 1; g < GESTURE_COUNT; g++)
	{
		const Row& row = kRows[g];
		char what[96];
		snprintf(what, sizeof(what), "gesture %d: a name, up within its want, 0.4 to 0.65 s in all", g);
		const float all = row.want + row.kind.down;
		Check(row.kind.name != nullptr && row.kind.up > 0.0f && row.kind.up < row.want && all >= 0.4f && all <= 0.65f, what);
		Check(KindOf(g) >= 16 && GestureOf(KindOf(g)) == g && IsKind(KindOf(g)), "a gesture's kind is never sent");
	}
	Check(!IsKind(H9CA_WRIST) && !IsKind(H9CA_THROW) && !IsKind(0) && KindOf(GESTURE_NONE) == 0, "the ctxanim rows are not gestures");
}

// ---- the models ---------------------------------------------------------------------------------------------------------------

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

// One gesture posed at p (the view) or q (the player), as h9_ctxanim.cpp does it: the ctxanim pose, then the row's own
static bool PoseAt(const Skeleton& s, bool view, const ViewArm& va, const PlayerArm& pa, int g, float p, Bone* b)
{
	Vec glow;
	memcpy(b, s.idle, sizeof(Bone) * s.n);
	const Row& row = kRows[g];
	if (view)
	{
		const bool shows = va.Apply(row.kind.view, p, b, glow);
		if (shows)
			View(va, g, b);
		return shows;
	}
	const bool shows = pa.Apply(row.kind.player, p, 0.0f, b, glow);
	if (shows)
		Player(pa, g, p, b);
	return shows;
}

static const int kSteps = 200;
static const float kJump = 1.5f;

static std::string Sweep(const Skeleton& s, bool view, const ViewArm& va, const PlayerArm& pa, int g)
{
	static Bone was[kMaxBones], b[kMaxBones];
	if (PoseAt(s, view, va, pa, g, 0.0f, b) || 0 != memcmp(b, s.idle, sizeof(Bone) * s.n))
		return "moves at 0";
	memcpy(was, b, sizeof(Bone) * s.n);
	for (int step = 1; step <= kSteps; step++)
	{
		const float p = (float)step / kSteps;
		const bool shows = PoseAt(s, view, va, pa, g, view ? p : Ease(p), b);
		char text[96];
		for (int i = 0; i < s.n; i++)
		{
			if (!IsRotation(b[i]) && !(view && shows && va.sub[i] != 0 && IsFolded(b[i])))
			{
				snprintf(text, sizeof(text), "bone %d is no rotation at %.3f", i, p);
				return text;
			}
			const bool swap = view && va.sub[i] != 0 && p >= kSwap && p - 1.5f / kSteps < kSwap;
			const float d = Len(Org(b[i]) - Org(was[i]));
			if (!swap && d > kJump)
			{
				snprintf(text, sizeof(text), "bone %d jumps %.2f units at %.3f", i, d, p);
				return text;
			}
		}
		memcpy(was, b, sizeof(Bone) * s.n);
	}
	return std::string();
}

static int Models(bool view, const char* folder)
{
	int models = 0, with = 0, bad = 0;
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
			continue;
		models++;
		if (!s.Read(f))
			continue;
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
		for (int g = 1; g < GESTURE_COUNT; g++)
		{
			const std::string why = Sweep(s, view, va, pa, g);
			if (!why.empty())
			{
				bad++;
				printf("%s: FAIL %s: %s\n", e.path().string().c_str(), kRows[g].kind.name, why.c_str());
			}
		}
	}
	printf("%d models, %d with a hand to raise, %d failures\n", models, with, bad);
	return bad != 0 || with == 0 ? 1 : 0;
}

// ---- a pose for a picture -----------------------------------------------------------------------------------------------------

// a bone's three angles (radians) from its rotation, as Angles() makes it
static void Euler(const Mat& r, float* a)
{
	float sp = -r.m[2][0];
	sp = sp < -1.0f ? -1.0f : (sp > 1.0f ? 1.0f : sp);
	a[1] = asinf(sp);
	if (fabsf(sp) < 0.9999f)
	{
		a[0] = atan2f(r.m[2][1], r.m[2][2]);
		a[2] = atan2f(r.m[1][0], r.m[0][0]);
	}
	else
	{
		a[0] = atan2f(-r.m[1][2], r.m[1][1]);
		a[2] = 0.0f;
	}
}

static void Frame(FILE* o, const Skeleton& s, Bone* b)
{
	const Mat id = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
	for (int i = 0; i < s.n; i++)
		if (IsFolded(b[i]))
			Set(b[i], id, V(-2000.0f, 0.0f, 0.0f)); // folded away: far behind the eye
	fprintf(o, "[");
	for (int i = 0; i < s.n; i++)
	{
		Mat r = Rot(b[i]);
		Vec at = Org(b[i]);
		const int p = s.parent[i];
		if (p >= 0)
		{
			r = T(Rot(b[p])) * Rot(b[i]);
			at = T(Rot(b[p])) * (Org(b[i]) - Org(b[p]));
		}
		float a[3];
		Euler(r, a);
		fprintf(o, "%s[%.5f,%.5f,%.5f,%.5f,%.5f,%.5f]", i ? "," : "", at.x, at.y, at.z, a[0], a[1], a[2]);
	}
	fprintf(o, "]");
}

static int Pose(int argc, char** argv)
{
	// pose <view|player> <gesture> <model> <out.json> <p...> [<out.mdl>]
	const bool view = 0 == strcmp(argv[2], "view");
	const int g = GestureOfArg(argv[3]);
	std::vector<unsigned char> d;
	if (g == GESTURE_NONE || !Load(argv[4], d))
		return 1;
	const File f = {d.data(), (int)d.size()};
	static Skeleton s;
	static ViewArm va;
	static PlayerArm pa;
	static Bone b[kMaxBones];
	if (!s.Read(f))
		return 1;
	if (view)
		va.Read(f);
	else
		pa.Read(f);
	if (view ? !va.ok : !pa.ok)
	{
		printf("no hand to raise\n");
		return 1;
	}
	FILE* o = fopen(argv[5], "wb");
	if (o == nullptr)
		return 1;
	fprintf(o, "{\"name\":\"ip_%s\",\"fps\":10,\"loops\":false,\"frames\":[", kRows[g].kind.name);
	int frames = 0;
	const char* modelOut = nullptr;
	for (int i = 6; i < argc; i++)
	{
		if (strstr(argv[i], ".mdl") != nullptr)
		{
			modelOut = argv[i];
			continue;
		}
		const float p = (float)atof(argv[i]);
		PoseAt(s, view, va, pa, g, p, b);
		if (!view && pa.soft)
			pa.FistBegin(d.data(), kRows[g].kind.player, p); // the last q's hand is the one written
		fprintf(o, "%s", frames++ ? "," : "");
		Frame(o, s, b);
	}
	fprintf(o, "]}\n");
	fclose(o);
	if (modelOut != nullptr)
	{
		FILE* m = fopen(modelOut, "wb");
		if (m == nullptr || fwrite(d.data(), 1, d.size(), m) != d.size())
			return 1;
		fclose(m);
	}
	printf("%s: %d frames of %s (%s)\n", argv[5], frames, kRows[g].kind.name, view ? "view" : (pa.soft ? "player, a soft hand" : "player, finger bones"));
	return 0;
}

int main(int argc, char** argv)
{
	if (argc == 3 && 0 == strcmp(argv[1], "view"))
		return Models(true, argv[2]);
	if (argc == 3 && 0 == strcmp(argv[1], "player"))
		return Models(false, argv[2]);
	if (argc >= 7 && 0 == strcmp(argv[1], "pose"))
		return Pose(argc, argv);
	if (argc != 1)
	{
		printf("implantpose_test | view <folder> | player <folder> | pose <view|player> <gesture> <model> <out.json> <p...> [<out.mdl>]\n");
		return 2;
	}
	Rules();
	printf(s_fail ? "%d FAILED\n" : "implantpose_test: all passed\n", s_fail);
	return s_fail ? 1 : 0;
}
