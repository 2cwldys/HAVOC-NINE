// Runs the gore's engine-free parts with no game: the part finder and the cut (dlls/h9_gore_parts.h) on model files as they are on disk,
// the word that tells the clients what a body lacks, the rule (dlls/h9_gore_rule.h) and the flight of a limb (cl_dll/h9_gore_fly.h).
//   gore_test rules                          the word, the rule and the flight
//   gore_test models <folder or .mdl> ...    every .mdl under them: which parts it gives; the last line is N of M
// The exit code is the number of failed checks (rules); the models are counted, not judged.
#include "../../dlls/h9_gore_parts.h"
#if __has_include("../../dlls/h9_gore_rule.h")
#include "../../dlls/h9_gore_rule.h"
#include "../h9_gore_fly.h"
#define HAVE_RULE 1
#endif

#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace h9gore;

static int g_failed = 0, g_checked = 0;
#define CHECK(what) \
	do \
	{ \
		g_checked++; \
		if (!(what)) \
		{ \
			g_failed++; \
			printf("FAILED line %d: %s\n", __LINE__, #what); \
		} \
	} while (0)

static bool ReadWhole(const std::string& path, std::vector<unsigned char>& out)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (f == nullptr)
		return false;
	fseek(f, 0, SEEK_END);
	const long len = ftell(f);
	fseek(f, 0, SEEK_SET);
	out.resize(len > 0 ? len : 0);
	const bool ok = len > 0 && fread(out.data(), 1, len, f) == (size_t)len;
	fclose(f);
	return ok;
}

static void Word()
{
	// every state there is, there and back, and never a bit that a client of 1.70 reads
	int states = 0;
	for (int head = 0; head < 3; head++)
		for (int limbs = 0; limbs < 81; limbs++)
			for (int rest = 0; rest < 4 * BLOOD_N; rest++)
			{
				State a, b;
				memset(&a, 0, sizeof(a));
				a.level[PART_HEAD] = (unsigned char)head;
				for (int p = PART_ARML, k = limbs; p < PART_N; p++, k /= 3)
					a.level[p] = (unsigned char)(k % 3);
				a.blood = (unsigned char)(rest >> 2);
				a.drips = (rest & 1) != 0;
				a.bled = (rest & 2) != 0;
				a.pile = !(a.level[0] == 0 || a.level[1] == 0 || a.level[2] == 0 || a.level[3] == 0 || a.level[4] == 0) && a.bled;
				const int w = PackState(a);
				states++;
				CHECK(((unsigned int)w & WORD_READ_BEFORE) == 0);
				const bool got = UnpackState(w, b);
				CHECK(got == (w != 0));
				CHECK(memcmp(a.level, b.level, sizeof(a.level)) == 0 && a.blood == b.blood && a.drips == b.drips && a.bled == b.bled && a.pile == b.pile);
			}
	State st;
	CHECK(!UnpackState(0, st) && st.Whole());
	CHECK(!UnpackState(-1, st) && st.Whole());
	// the masks of the 1.70 client's own readers (entity.cpp, view.cpp, ts_attachments.cpp)
	CHECK(((WORD_DATA | WORD_CHECK) & (1u | 2u | 4u | 8u | 0x10u | 0xc00u | 0x130c30u | 0x400000u)) == 0);
	// no word made of TS's stunt bits alone (ts_stunt.h: any of the low 24) is taken for a state with something off
	int taken = 0;
	for (unsigned int w = 1; w < (1u << 23); w++)
		if (UnpackState((int)w, st) && !st.Whole())
			taken++;
	CHECK(taken == 0);
	printf("the word: %d states there and back\n", states);

	// the client's own word (OwnWord): his entity state's iuser4 is his stunt bits (HUD_TxferLocalOverrides) but in a packet whose word
	// changed; without it he never saw his own head burst or a limb off until his body lay
	State gone;
	memset(&gone, 0, sizeof(gone));
	gone.level[PART_HEAD] = HEAD_BURST;
	gone.level[PART_ARML] = LEVEL_NEAR;
	gone.bled = true;
	const int lacks = PackState(gone);
	OwnWord own;
	own.Seen(1, 0, 0x10, 100.0f); // alive, diving
	CHECK(own.ent == 1 && own.word == 0);
	own.Seen(1, 0x10, 0, 100.0f); // the dive's bits written into the last state, not a word
	CHECK(own.word == 0);
	own.Seen(1, lacks, 2, 0.0f); // killed: what his body lacks comes once, and his stunt bits are 2 from now on
	CHECK(own.word == lacks);
	const unsigned int stunts[] = {2u, 0x10u, 0xc00u, 0x130c30u, 0x400000u, 0x400002u, 1u | 2u | 4u | 8u, 0x10c10u};
	for (unsigned int s : stunts)
	{
		own.Seen(1, (int)s, 2, -20.0f); // every later state has stunt bits in it, whichever packet it came from
		CHECK(own.word == lacks);
	}
	own.Seen(1, 2, 0, 0.0f); // his stunt bits go to 0 (the last state still has the 2 in it)
	own.Seen(1, 0, 0, 0.0f); // and a 0 in the state now is what he wrote, not a word
	CHECK(own.word == lacks);
	CHECK(own.Seen(1, 0, 0, 100.0f)); // alive again while they were 0: healed, and nothing he lacked stays
	CHECK(own.word == 0);
	State drips;
	memset(&drips, 0, sizeof(drips));
	drips.drips = true;
	drips.blood = BLOOD_GREEN;
	const int bleeding = PackState(drips);
	CHECK(!own.Seen(1, bleeding, 0, 20.0f)); // shot down to 20: the server's drips; a living player's word is kept while he lives
	CHECK(!own.Seen(1, 0, 0, 20.0f));
	CHECK(own.word == bleeding);
	CHECK(own.Seen(1, 0, 0, 100.0f)); // healed to full: the server's 0 is what he wrote (stunt bits 0), but his health went up:
	CHECK(own.word == 0);             // no drips (they stayed on for good)
	own.Seen(1, bleeding, 0, 20.0f);
	CHECK(own.Seen(1, 0, 0, 25.0f) && own.word == 0); // healed a little, still badly hurt: he stops dripping all the same
	own.Seen(1, 2, 2, 0.0f);
	own.Seen(1, 0, 2, 100.0f); // a 0 that is not what he wrote came from the server
	CHECK(own.word == 0);
	own.Seen(1, lacks, 2, 0.0f);
	own.Seen(3, 0, 0, 100.0f); // another entity (another server): nothing of the last one's
	CHECK(own.ent == 3 && own.word == 0);
}

struct Found
{
	bool part[PART_N];
	bool lids[PART_N];
	int same, wrong; // two parts with one bone; bones that the model's hit boxes say are another part
};

static bool Look(const std::string& path, bool verbose, Found& f)
{
	std::vector<unsigned char> data;
	static Skel s;
	memset(&f, 0, sizeof(f));
	if (!ReadWhole(path, data) || !BuildSkel(data.data(), (int)data.size(), s))
		return false;
	const Bytes d = {data.data(), (int)data.size()};
	DropBare(d, s);
	static const char* const names[PART_N] = {"head", "left arm", "right arm", "left leg", "right leg"};
	int all = 0;
	EachTriangle(d, 0, [&](const V3*, const int*, int, int) { all++; });
	for (int p = 0; p < PART_N; p++)
		for (int level = LEVEL_NEAR; level >= LEVEL_FAR; level--)
		{
			const int b = s.cut[p][level];
			if (b < 0)
				continue;
			Lid lid[2];
			int tris = 0;
			BuildLids(d, s, 0, b, lid, &tris);
			const bool usable = tris >= 6 && tris < all * 3 / 4 && lid[0].ok;
			if (level == LEVEL_NEAR)
			{
				f.part[p] = usable;
				f.lids[p] = lid[0].ok && lid[1].ok;
			}
			if (verbose)
				printf("    %-9s %s bone %2d %-24.24s %5d of %5d triangles, lids %s %.1f, %s %.1f\n", names[p], level == LEVEL_NEAR ? "near" : "far ", b,
					(const char*)data.data() + d.I32(HDR_BONES) + b * BONE_SIZE, tris, all, lid[0].ok ? "limb" : "NONE", lid[0].ok ? lid[0].radius : 0,
					lid[1].ok ? "body" : "NONE", lid[1].ok ? lid[1].radius : 0);
		}
	for (int p = 0; p < PART_N; p++)
		for (int o = p + 1; o < PART_N; o++)
			f.same += s.cut[p][LEVEL_NEAR] >= 0 && s.cut[o][LEVEL_NEAR] >= 0 && (s.Under(s.cut[p][LEVEL_NEAR], s.cut[o][LEVEL_NEAR]) || s.Under(s.cut[o][LEVEL_NEAR], s.cut[p][LEVEL_NEAR]));
	{
		// the model's own hit boxes say which side is which: 4 the left arm, 5 the right, 6 the left leg, 7 the right
		const int hb = d.I32(HDR_HITBOXES), nh = d.I32(HDR_NUMHITBOXES);
		for (int i = 0; i < nh && d.Has(hb, nh * HITBOX_SIZE); i++)
		{
			const int bone = d.I32(hb + i * HITBOX_SIZE), group = d.I32(hb + i * HITBOX_SIZE + 4);
			static const int groupPart[8] = {-1, PART_HEAD, -1, -1, PART_ARML, PART_ARMR, PART_LEGL, PART_LEGR};
			if (bone >= 0 && bone < s.numbones && group >= 0 && group < 8 && groupPart[group] >= 0 && s.part[bone] != 0 && s.part[bone] != groupPart[group] + 1 && ++f.wrong && verbose)
				printf("    hit box %d (bone %d) says %s, the shape %s\n", i, bone, names[groupPart[group]], names[s.part[bone] - 1]);
		}
	}
	return true;
}

static void Models(const std::vector<std::string>& args, bool verbose)
{
	std::vector<std::string> files;
	for (const std::string& a : args)
	{
		if (!std::filesystem::is_directory(a))
		{
			files.push_back(a);
			continue;
		}
		for (const auto& e : std::filesystem::recursive_directory_iterator(a))
			if (e.is_regular_file() && e.path().extension() == ".mdl")
				files.push_back(e.path().string());
	}
	std::sort(files.begin(), files.end());
	int models = 0, full = 0, some = 0, none = 0, wrong = 0, same = 0;
	for (const std::string& path : files)
	{
		std::vector<unsigned char> data;
		if (!ReadWhole(path, data) || data.size() < 244 || memcmp(data.data(), "IDST", 4) != 0)
			continue; // a sequence file (IDSQ)
		const Bytes d = {data.data(), (int)data.size()};
		if (d.I32(HDR_NUMBONES) <= 0)
			continue; // a texture file (nameT.mdl)
		models++;
		Found f;
		if (verbose)
			printf("%s\n", path.c_str());
		const bool ok = Look(path, verbose, f);
		int n = 0, lids = 0;
		for (int p = 0; p < PART_N; p++)
			n += f.part[p] ? 1 : 0, lids += f.lids[p] ? 1 : 0;
		if (f.wrong > 0)
		{
			wrong++;
			printf("%s: %d hit boxes say another part\n", path.c_str(), f.wrong);
		}
		if (f.same > 0)
		{
			same++;
			printf("%s: two parts are one\n", path.c_str());
		}
		if (n == PART_N && lids == PART_N && f.same == 0)
		{
			full++;
			continue;
		}
		(n > 0 ? some : none)++;
		printf("%s: %s%s%s%s%s%s%s(%d bones)\n", path.c_str(), ok ? "" : "NOT READ ", f.part[0] ? "head " : "", f.part[1] ? "armL " : "", f.part[2] ? "armR " : "",
			f.part[3] ? "legL " : "", f.part[4] ? "legR " : "", n == 0 ? "no parts " : (lids < n ? "a lid missing " : ""), d.I32(HDR_NUMBONES));
	}
	printf("%d of %d models give a head, two arms and two legs, each with both wounds; %d some of them; %d none\n", full, models, some, none);
	printf("%d models whose hit boxes say another part; %d with two parts that are one\n", wrong, same);
}

#ifdef HAVE_RULE
#include "gore_rule_checks.h"
#include "gore_blood_checks.h"
#endif

int main(int argc, char** argv)
{
	const std::string what = argc > 1 ? argv[1] : "";
	std::vector<std::string> args;
	bool verbose = false;
	for (int i = 2; i < argc; i++)
		if (std::string(argv[i]) == "-v")
			verbose = true;
		else
			args.push_back(argv[i]);
	if (what == "rules")
	{
		Word();
#ifdef HAVE_RULE
		RuleChecks();
		bloodchecks::Run();
#endif
		printf("%d checks, %d failed\n", g_checked, g_failed);
		return g_failed;
	}
	if (what == "models" && !args.empty())
	{
		Models(args, verbose);
		return 0;
	}
	printf("gore_test rules | models [-v] <folder or .mdl> ...\n");
	return 2;
}
