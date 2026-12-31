// msscript: mutants in the dark corners of a roleplay map, and in every other game mode as enemies of both teams. One turns up
// at a spot a player may walk to, never where a person sees it come, and goes for the player it came for. Not on an adv_ map,
// whose monsters are its own (strike.cpp). world.cpp's MSHost_Lurkers says which maps have them.
//
// THE SPOTS AND THE WAYS. addons/msscript/mutants/<map>.txt, which export-map/darkspots.mjs writes, has a roleplay map's: "spot
// <x> <y> <z> [big]", a standing player's origin ("big" has room for the widest mutants), "way <x> <y> <z>", a point between spots, and
// "link <a> <b>", a walk between two of these points. A roleplay map without the file has no mutants. Any other map without
// it learns its points as it is played: the floor players and bots stand on, and their walks from one to the next.
//
// THREE SETS OF RATES. A roleplay map has few and rare ones (msscript_mutants, msscript_mutants_every). A match has more
// (msscript_mutants_match, msscript_mutants_match_every): a third side both teams have to reckon with, but not a flood (the owner,
// 2026-12-15: 12 alive and one every 5 seconds overwhelmed the players in every mode; now 6 and one every 20). Only where the
// match mode plays (ts_matchmode's tsm_enabled 1): a map that plays as the game ships, TS's deathmatch above all (h9_dm_, h9_tdm_,
// the capture game's ctb_ and ctf_, ts_ and any other name: ts_matchmode turns tsm_enabled off there), has none (the owner, 2026-12-15). Wave Survival (an h9_ws_ map,
// tsm_mutants_mode 1) has waves of its own, so it has the roleplay map's rates.
//
//   msscript_mutants <n>            how many may be alive at once, 0 to 32 (default 3); 0: none come in any mode, and those here go
//   msscript_mutants_every <s>      the seconds between two of them, on average (default 240)
//   msscript_mutants_match <n>      a match: how many may be alive at once, 0 to 32 (default 6)
//   msscript_mutants_match_every <s>  a match: the seconds between two of them, on average (default 20)
//   msscript_mutants_spot <n>       how many of those alive may have come at one spot (default 1); 0: no limit. One that dies or
//                                   goes makes room at its spot
//   msscript_mutants_all 0|1        (default 1) 0: on roleplay maps only. Read as a map starts
//   msscript_mutants_strong <pct>   (default 0) that share of those that come, 0 to 100, are of the strongest kinds (the list below),
//                                   picked among them; the rest as before. A map's config sets it (h9_mw_asteroid's), game.cfg puts it
//                                   back to 0 on the next map
//
// THE STRONGEST. addons/msscript/mutants/<map>.strong.ini when that map has one, else addons/msscript/mutants/strong.ini, else the list
// built in here (s_StrongBuiltIn: every kind of 600 health or more). Read as a map starts. One kind a line, its script with or without
// "monsters/", and a number after it if it is to come more or less often than its own weight (the City/Other column below); ";" and
// "//" begin a comment. Only the kinds of s_Kinds can be named: they are the ones loaded on every map (world.cpp's MSHOST_MUTANTS).
//   msscript_mutants_not <words>    (default "ts_") none on a map whose name begins with one of these words, divided by spaces;
//                                   roleplay maps have theirs all the same. Read as a map starts
//   msscript_mutants_log 0|1|2      (default 0) to the server's console: 1, each one that comes (what, where, for whom), dies (by whom)
//                                   or goes (why), and why none comes; 2, every attempt with how many spots each rule refused
//   msscript_mutants_show           the spots, the mutants alive, when the next one is due, and what came of the attempts so far
//   msscript_mutants_now            the next one is due at once (a test)
//   msscript_mutants_clear          those alive go (ts_matchmode, as a round starts)
//
// WHERE ONE COMES. The player it comes for is picked by chance. A spot will do when it is LURK_NEAR to LURK_FAR from him and no nearer to any
// other person, when no person has a clear line to it, and when he can be walked to from it: one on his own floor first, then
// one on another. Only when nobody stands on the net of ways is a spot taken by its distance alone. A match's players are close together,
// so there the ring is wider (MATCH_NEAR, MATCH_FAR), a spot behind a person's back and MATCH_BACK away counts as unseen, and the
// places the teams start from are kept clear.
//
// It goes again when for LURK_ALONE seconds nobody has seen it and nobody can be walked to, or when it has been stuck for LURK_STUCK seconds
// unseen, so that an empty district does not fill the count.
//
// A STRATEGY MAP'S NET (MSHost_Strategy: h9_st_, 36,000 to 44,000 units across). Its file may have up to LURK_NODES_ST points (16,384)
// where any other map's has LURK_NODES_STD (4,096), and its points are found through a grid of LURK_CELL squares (NodeAt, Learn)
// instead of a look at every point. The mutants' and the hunters' walks stay within LURK_WALK (4,500): the mutants come within 4,000
// of a player. Only the soldiers' orders walk farther: MSLurk_LongPath, the net's walks to a point over the whole map, worked out at
// most once a frame and kept for LURK_FIELDS points (the next soldier sent to the same point reads it). Its cost on 16,384 points:
// a few ms for a new point (the nearest first, so each point is settled once), 64 KB kept for each point;
// then a stretch of GD_PATH points is read from it in microseconds. Every other map is as before: the same cap, the same look at
// every point, the same walks.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include <algorithm>
#include <utility>
#include <vector>
#include "lurkers.h"

CBaseEntity *MSHost_Entity(int idx);
void *MSHost_Private(edict_t *pent);
bool MSProbe_Bots(); // monprobe.cpp: bots count as people, in a test

#define LURK_NODES 16384	   // the points a net can hold: a Strategy map's most (LURK_NODES_ST)
#define LURK_NODES_STD 4096 // the points of any other map's net at the most (darkspots.mjs knows the number)
#define LURK_NODES_ST 16384 // of a Strategy map's (A STRATEGY MAP'S NET, above)
#define LURK_WALK_ST 131072.0f // MSLurk_LongPath on a Strategy map: no walk on a map of +/-32,768 is longer
#define LURK_FIELDS 16		   // MSLurk_LongPath's points kept, with their walks
#define LURK_FIELD_OLD 20.0f   // a net that is being learnt grows all the time: its walks are good this long all the same
#define LURK_CELL 384.0f	   // the grid of a Strategy map's net (NodeAt's reach)
#define LURK_CELLS 171		   // across +/-32,768
#define LURK_LINKS 8
#define LURK_HIVE "h9_tsrp_hive"
#define LURK_MAX 32
#define LURK_NEAR 600.0f
#define LURK_FAR 2400.0f
#define LURK_FLOOR 160.0f // no more than this up or down: the same floor
#define LURK_WALK 4500.0f // a longer way than this is no way
#define LURK_LEAVE 3000.0f
#define LURK_ALONE 120.0f
#define LURK_STUCK 45.0f
#define LURK_RETRY 15.0f // no spot would do: looked at again this much later
#define LURK_FEET 32.0f	 // a monster's origin is at its feet, a spot's 36 units over the floor
#define LURK_PATH 48
#define MATCH_NEAR 450.0f
#define MATCH_FAR 4000.0f
#define MATCH_BACK 800.0f
#define MATCH_BOT 256.0f // a bot's eyes do not count, but nothing comes right beside it
#define MATCH_ZONE 1800.0f // this far from a neutral zone's soldiers at the least (Strategy)
#define MATCH_RETRY 1.0f
#define MATCH_ALONE 45.0f
#define MATCH_STUCK 20.0f
#define LEARN_EVERY 0.4f
#define LEARN_APART 144.0f
#define LEARN_SPOT 256.0f
#define LEARN_LINK 400.0f
#define LEARN_START 512.0f // a spot is this far from where players start; nearer where a map has hardly any such floor
#define LEARN_LEAST 256.0f
#define LEARN_STARTS 1024
#define LEARN_ROOM 56.0f // a wide mutant's middle fits this far each way too (darkspots.mjs, BIG_ROOM)

static cvar_t s_Most = {"msscript_mutants", "3", FCVAR_SERVER};
static cvar_t s_Every = {"msscript_mutants_every", "240", 0};
static cvar_t s_MatchMost = {"msscript_mutants_match", "6", FCVAR_SERVER};
static cvar_t s_MatchEvery = {"msscript_mutants_match_every", "20", 0};
static cvar_t s_PerSpot = {"msscript_mutants_spot", "1", 0};
static cvar_t s_All = {"msscript_mutants_all", "1", FCVAR_SERVER};
static cvar_t s_Not = {"msscript_mutants_not", "ts_", 0};
static cvar_t s_Log = {"msscript_mutants_log", "0", 0};
static cvar_t s_Strong = {"msscript_mutants_strong", "0", 0};

// How often each comes against the others, in a city (a roleplay map) and on any other map, 0: never there; the wide and tall
// ones only at a big spot. One that comes on other maps must be in world.cpp's MSHOST_MUTANTS, in cities in MSHOST_MONSTERS.
// The hive's monsters below the first thirteen (models/monsters/lib/hive.mjs) come with their toxic, acid and alpha kinds, each
// rarer than its own; together they are about a third of what comes in a city and a quarter on the other maps. The last three (Rust Hound,
// Gatecrusher, Sand Reaper) are our own; at a wide spot about one time in fifteen it is one of them, at another one in thirty
struct lurkkind_t
{
	const char *Script;
	int City, Other;
	bool Big;
	int Pack; // so many come together, as far as there is room under the limit (0: alone). They count as one in the rates
	int More; // the same on every map that is not a roleplay one (0: Pack)
	int Hive; // 1: only in Hive City (LURK_HIVE), -1: anywhere but there, 0: anywhere
};
static const lurkkind_t s_Kinds[] = {
	{"monsters/leaper_mutant", 120, 120, false},
	{"monsters/crawler_mutant", 100, 100, false},
	{"monsters/stealth_mutant", 80, 80, false},
	{"monsters/zombie", 60, 0, false}, // the adventure maps' Mutant
	{"monsters/burner_mutant", 0, 60, false},
	{"monsters/crawler_mutant_toxic", 40, 40, false},
	{"monsters/shambler_mutant", 40, 40, false},
	{"monsters/stealth_mutant_toxic", 20, 20, false},
	{"monsters/revenant_mutant", 0, 40, true},
	{"monsters/brute_mutant", 0, 40, true},
	{"monsters/brute_mutant_toxic", 0, 20, true},
	{"monsters/ravager_mutant_acid", 0, 20, true},
	{"monsters/ravager_mutant_alpha", 0, 10, true},
	{"monsters/ant_mutant", 16, 16, false},
	{"monsters/ant_mutant_toxic", 5, 5, false},
	{"monsters/ant_mutant_acid", 3, 3, false},
	{"monsters/ant_mutant_alpha", 2, 2, false},
	{"monsters/soldier_ant_mutant", 10, 10, false},
	{"monsters/soldier_ant_mutant_toxic", 3, 3, false},
	{"monsters/soldier_ant_mutant_acid", 2, 2, false},
	{"monsters/soldier_ant_mutant_alpha", 1, 1, false},
	{"monsters/beak_mutant", 10, 10, false},
	{"monsters/beak_mutant_toxic", 3, 3, false},
	{"monsters/beak_mutant_acid", 2, 2, false},
	{"monsters/beak_mutant_alpha", 1, 1, false},
	{"monsters/chumtoad_mutant", 12, 12, false},
	{"monsters/chumtoad_mutant_toxic", 4, 4, false},
	{"monsters/chumtoad_mutant_acid", 2, 2, false},
	{"monsters/chumtoad_mutant_alpha", 2, 2, false},
	{"monsters/demonwing_mutant", 10, 10, false},
	{"monsters/demonwing_mutant_toxic", 3, 3, false},
	{"monsters/demonwing_mutant_acid", 2, 2, false},
	{"monsters/demonwing_mutant_alpha", 1, 1, false},
	{"monsters/big_demonwing_mutant", 8, 8, false},
	{"monsters/big_demonwing_mutant_toxic", 3, 3, false},
	{"monsters/big_demonwing_mutant_acid", 2, 2, false},
	{"monsters/big_demonwing_mutant_alpha", 1, 1, false},
	{"monsters/huge_demonwing_mutant", 3, 3, true},
	{"monsters/huge_demonwing_mutant_toxic", 1, 1, true},
	{"monsters/huge_demonwing_mutant_acid", 1, 1, true},
	{"monsters/huge_demonwing_mutant_alpha", 1, 1, true},
	{"monsters/fire_demonwing_mutant", 2, 2, true},
	{"monsters/fire_demonwing_mutant_toxic", 1, 1, true},
	{"monsters/fire_demonwing_mutant_acid", 1, 1, true},
	{"monsters/fire_demonwing_mutant_alpha", 1, 1, true},
	{"monsters/hunter_mutant", 8, 8, false},
	{"monsters/hunter_mutant_toxic", 3, 3, false},
	{"monsters/hunter_mutant_acid", 2, 2, false},
	{"monsters/hunter_mutant_alpha", 1, 1, false},
	{"monsters/horror_mutant", 6, 6, false},
	{"monsters/horror_mutant_toxic", 2, 2, false},
	{"monsters/horror_mutant_acid", 1, 1, false},
	{"monsters/horror_mutant_alpha", 1, 1, false},
	{"monsters/ravenous_mutant", 6, 6, false},
	{"monsters/ravenous_mutant_toxic", 2, 2, false},
	{"monsters/ravenous_mutant_acid", 1, 1, false},
	{"monsters/ravenous_mutant_alpha", 1, 1, false},
	{"monsters/ember_ravenous_mutant", 4, 4, false},
	{"monsters/ember_ravenous_mutant_toxic", 1, 1, false},
	{"monsters/ember_ravenous_mutant_acid", 1, 1, false},
	{"monsters/ember_ravenous_mutant_alpha", 1, 1, false},
	{"monsters/pale_ravenous_mutant", 4, 4, false},
	{"monsters/pale_ravenous_mutant_toxic", 1, 1, false},
	{"monsters/pale_ravenous_mutant_acid", 1, 1, false},
	{"monsters/pale_ravenous_mutant_alpha", 1, 1, false},
	{"monsters/skeleton_mutant", 5, 5, true},
	{"monsters/skeleton_mutant_toxic", 2, 2, true},
	{"monsters/skeleton_mutant_acid", 1, 1, true},
	{"monsters/skeleton_mutant_alpha", 1, 1, true},
	{"monsters/great_shambler_mutant", 4, 4, true},
	{"monsters/great_shambler_mutant_toxic", 1, 1, true},
	{"monsters/great_shambler_mutant_acid", 1, 1, true},
	{"monsters/great_shambler_mutant_alpha", 1, 1, true},
	{"monsters/tube_mutant", 8, 8, false},
	{"monsters/tube_mutant_toxic", 3, 3, false},
	{"monsters/tube_mutant_acid", 2, 2, false},
	{"monsters/tube_mutant_alpha", 1, 1, false},
	{"monsters/huge_mutant", 3, 3, true},
	{"monsters/huge_mutant_toxic", 1, 1, true},
	{"monsters/huge_mutant_acid", 1, 1, true},
	{"monsters/huge_mutant_alpha", 1, 1, true},
	{"monsters/rust_hound_mutant", 14, 14, false, 5},
	{"monsters/rust_hound_mutant_toxic", 4, 4, false, 4},
	{"monsters/rust_hound_mutant_acid", 3, 3, false, 4},
	{"monsters/rust_hound_mutant_alpha", 1, 1, false, 4},
	{"monsters/gatecrusher_mutant", 6, 6, true},
	{"monsters/gatecrusher_mutant_toxic", 1, 1, true},
	{"monsters/gatecrusher_mutant_acid", 1, 1, true},
	{"monsters/gatecrusher_mutant_alpha", 1, 1, true},
	{"monsters/sand_reaper_mutant", 10, 10, true},
	{"monsters/sand_reaper_mutant_toxic", 3, 3, true},
	{"monsters/sand_reaper_mutant_acid", 2, 2, true},
	{"monsters/sand_reaper_mutant_alpha", 1, 1, true},
	// the heavy mutants: two or three together, outside the cities four or five, the types and strains mixed (HeavyMate); in Hive City all
	// of them too, with little health ($h9heavy(weak)), and the Heavy Mutant Grunt, who is only there
	{"monsters/heavy_mutant", 6, 6, true, 3, 5, 0},
	{"monsters/heavy_mutant_toxic", 1, 1, true, 3, 5, 0},
	{"monsters/heavy_mutant_acid", 1, 1, true, 3, 5, 0},
	{"monsters/heavy_mutant_alpha", 1, 1, true, 3, 5, 0},
	{"monsters/heavy_mutant_crusher", 5, 5, true, 3, 5, 0},
	{"monsters/heavy_mutant_crusher_toxic", 1, 1, true, 3, 5, 0},
	{"monsters/heavy_mutant_crusher_acid", 1, 1, true, 3, 5, 0},
	{"monsters/heavy_mutant_crusher_alpha", 1, 1, true, 3, 5, 0},
	{"monsters/heavy_mutant_ripper", 14, 14, false, 3, 5, 0},
	{"monsters/heavy_mutant_ripper_toxic", 4, 4, false, 3, 5, 0},
	{"monsters/heavy_mutant_ripper_acid", 3, 3, false, 3, 5, 0},
	{"monsters/heavy_mutant_ripper_alpha", 1, 1, false, 3, 5, 0},
	{"monsters/heavy_mutant_hive", 40, 40, false, 3, 0, 1},
	{"monsters/heavy_mutant_hive_toxic", 6, 6, false, 3, 0, 1},
	{"monsters/heavy_mutant_hive_acid", 5, 5, false, 3, 0, 1},
	{"monsters/heavy_mutant_hive_alpha", 2, 2, false, 3, 0, 1},
};
#define LURK_KINDS ((int)(sizeof(s_Kinds) / sizeof(s_Kinds[0])))
// The strongest of them when no strong.ini says otherwise: every one of 600 health or more (docs/MSSCRIPT_MONSTERS.txt's table), as the shipped
// strong.ini has them
static const char *s_StrongBuiltIn[] = {
	"monsters/shambler_mutant", "monsters/stealth_mutant_toxic", "monsters/brute_mutant", "monsters/brute_mutant_toxic",
	"monsters/ravager_mutant_acid", "monsters/ravager_mutant_alpha", "monsters/beak_mutant_alpha",
	"monsters/big_demonwing_mutant_alpha", "monsters/huge_demonwing_mutant", "monsters/huge_demonwing_mutant_toxic",
	"monsters/huge_demonwing_mutant_acid", "monsters/huge_demonwing_mutant_alpha", "monsters/fire_demonwing_mutant",
	"monsters/fire_demonwing_mutant_toxic", "monsters/fire_demonwing_mutant_acid", "monsters/fire_demonwing_mutant_alpha",
	"monsters/hunter_mutant_toxic", "monsters/hunter_mutant_acid", "monsters/hunter_mutant_alpha", "monsters/horror_mutant_toxic",
	"monsters/horror_mutant_acid", "monsters/horror_mutant_alpha", "monsters/ravenous_mutant", "monsters/ravenous_mutant_toxic",
	"monsters/ravenous_mutant_acid", "monsters/ravenous_mutant_alpha", "monsters/ember_ravenous_mutant",
	"monsters/ember_ravenous_mutant_toxic", "monsters/ember_ravenous_mutant_acid", "monsters/ember_ravenous_mutant_alpha",
	"monsters/pale_ravenous_mutant", "monsters/pale_ravenous_mutant_toxic", "monsters/pale_ravenous_mutant_acid",
	"monsters/pale_ravenous_mutant_alpha", "monsters/skeleton_mutant_toxic", "monsters/skeleton_mutant_acid",
	"monsters/skeleton_mutant_alpha", "monsters/great_shambler_mutant", "monsters/great_shambler_mutant_toxic",
	"monsters/great_shambler_mutant_acid", "monsters/great_shambler_mutant_alpha", "monsters/tube_mutant_toxic",
	"monsters/tube_mutant_alpha", "monsters/huge_mutant", "monsters/huge_mutant_toxic", "monsters/huge_mutant_acid",
	"monsters/huge_mutant_alpha", "monsters/gatecrusher_mutant", "monsters/gatecrusher_mutant_toxic",
	"monsters/gatecrusher_mutant_acid", "monsters/gatecrusher_mutant_alpha", "monsters/sand_reaper_mutant",
	"monsters/sand_reaper_mutant_toxic", "monsters/sand_reaper_mutant_acid", "monsters/sand_reaper_mutant_alpha",
	"monsters/heavy_mutant", "monsters/heavy_mutant_toxic", "monsters/heavy_mutant_acid",
	"monsters/heavy_mutant_alpha", "monsters/heavy_mutant_crusher", "monsters/heavy_mutant_crusher_toxic",
	"monsters/heavy_mutant_crusher_acid", "monsters/heavy_mutant_crusher_alpha",
};
// Each kind's place among the strongest on this map: 0 not one of them, -1 with its own weight, else the weight its line gave
static int Weight(const lurkkind_t &K, bool Big);
static int s_StrongW[LURK_KINDS];
static int s_nStrong;
static char s_StrongFrom[96];
static int KindOf(const char *pszName)
{
	for (int i = 0; i < LURK_KINDS; i++)
		if (!stricmp(s_Kinds[i].Script, pszName) || !stricmp(s_Kinds[i].Script + 9, pszName)) // + 9: after "monsters/"
			return i;
	return -1;
}
// A strong.ini: true when it named at least one kind
static bool StrongFile(const char *pszPath)
{
	int Size = 0;
	byte *pFile = g_engfuncs.pfnLoadFileForMe((char *)pszPath, &Size);
	if (!pFile)
		return false;
	memset(s_StrongW, 0, sizeof(s_StrongW));
	s_nStrong = 0;
	const char *p = (const char *)pFile, *End = p + Size;
	while (p < End)
	{
		char Line[160];
		int n = 0;
		for (; p < End && *p != '\n'; p++)
			if (n < (int)sizeof(Line) - 1 && *p != '\r')
				Line[n++] = *p;
		Line[n] = 0;
		p++;
		for (char *c = Line; *c; c++)
			if (*c == ';' || (c[0] == '/' && c[1] == '/'))
			{
				*c = 0;
				break;
			}
		char Name[96];
		int W = -1;
		if (sscanf(Line, "%95s %d", Name, &W) < 1)
			continue;
		int k = KindOf(Name);
		if (k < 0)
		{
			ALERT(at_console, "msscript: %s names %s, which is no mutant that comes (lurkers.cpp's s_Kinds): left out\n", pszPath, Name);
			continue;
		}
		if (!s_StrongW[k])
			s_nStrong++;
		s_StrongW[k] = W < 0 ? -1 : W;
	}
	g_engfuncs.pfnFreeFile(pFile);
	if (!s_nStrong)
		return false;
	strncpy(s_StrongFrom, pszPath, sizeof(s_StrongFrom) - 1);
	s_StrongFrom[sizeof(s_StrongFrom) - 1] = 0;
	return true;
}
static void LoadStrong(const char *pszMap)
{
	char cPath[128];
	_snprintf(cPath, sizeof(cPath) - 1, "addons/msscript/mutants/%s.strong.ini", pszMap);
	cPath[sizeof(cPath) - 1] = 0;
	if (StrongFile(cPath) || StrongFile("addons/msscript/mutants/strong.ini"))
		return;
	memset(s_StrongW, 0, sizeof(s_StrongW));
	s_nStrong = 0;
	for (size_t i = 0; i < sizeof(s_StrongBuiltIn) / sizeof(s_StrongBuiltIn[0]); i++)
	{
		int k = KindOf(s_StrongBuiltIn[i]);
		if (k >= 0 && !s_StrongW[k])
		{
			s_StrongW[k] = -1;
			s_nStrong++;
		}
	}
	strcpy(s_StrongFrom, "the built-in list");
}
// A kind's weight among the strongest, at this spot
static int StrongWeight(int i, bool Big)
{
	if (!s_StrongW[i] || (s_Kinds[i].Big && !Big))
		return 0;
	if (s_Kinds[i].Hive && !Weight(s_Kinds[i], Big))
		return 0; // not on this map
	return s_StrongW[i] < 0 ? Weight(s_Kinds[i], Big) : s_StrongW[i];
}

struct lurknode_t
{
	Vector Origin;
	float Start; // how far the nearest place players start from is (a learned point)
	short Link[LURK_LINKS];
	byte nLinks;
	bool Spot, Big;
};
static lurknode_t s_Nodes[LURK_NODES];
static int s_nNodes, s_nSpots, s_nLinks;
static int s_NodeCap = LURK_NODES_STD; // this map's most points

// A STRATEGY MAP'S NET: each grid square's first point, and each point's next in its square; -1 none. s_Grid off: every point is looked at
static bool s_Grid;
static int s_CellFirst[LURK_CELLS * LURK_CELLS];
static short s_CellNext[LURK_NODES];
static int CellOf(float x)
{
	int c = (int)floor((x + LURK_CELLS * LURK_CELL / 2) / LURK_CELL);
	return c < 0 ? 0 : c >= LURK_CELLS ? LURK_CELLS - 1 : c;
}
static void GridAdd(int Node)
{
	if (!s_Grid)
		return;
	int k = CellOf(s_Nodes[Node].Origin.y) * LURK_CELLS + CellOf(s_Nodes[Node].Origin.x);
	s_CellNext[Node] = (short)s_CellFirst[k];
	s_CellFirst[k] = Node;
}
// The points in the squares within Reach of the point (each once), into pOut; the count, at most Max
static int GridNear(const Vector &At, float Reach, int *pOut, int Max)
{
	int n = 0;
	for (int cy = CellOf(At.y - Reach); cy <= CellOf(At.y + Reach); cy++)
		for (int cx = CellOf(At.x - Reach); cx <= CellOf(At.x + Reach); cx++)
			for (int i = s_CellFirst[cy * LURK_CELLS + cx]; i >= 0 && n < Max; i = s_CellNext[i])
				pOut[n++] = i;
	return n;
}

static bool s_Learn; // no file: the points are learned
static bool s_File;	 // the map has the file
static float s_NextAlso; // MSLurk_LearnAlso's next look
static Vector s_Starts[LEARN_STARTS];
static int s_nStarts; // -1: not looked for yet (the map's entities come after its start)
static int s_WalkedFrom[MAXPLAYERS + 1]; // the point each player stood at last, -1: none
static float s_NextLearn;

struct lurker_t
{
	edict_t *pEdict;
	void *pMonster; // to tell a freed and reused edict from ours
	int Spot;		// where it came: into s_Nodes
	int For;		// the player it came for, then whoever it can walk to
	float Born, LastCompany;
	float NextPath, NextTarget;
	short Path[LURK_PATH]; // the points from it to its target
	int nPath, At;
	float Best, BestAt; // the shortest way it has had to its target, and when
	bool Seen;			// a person has seen it
	char Name[48];
	bool Extra; // one of a pack that counts as one: not counted in the limit
};
static lurker_t s_Live[LURK_MAX];
#define PACK_FOR 8.0f // so long the rest of a pack looks for room near where its first one came
static struct
{
	const char *Kind;
	int Spot, For, Left;
	float Until;
	bool Whole; // the heavy mutants': it comes whole, also over the limit (only its first one counts), and mixed
	int Guns;	// so many of the big gunners are in it
} s_Pack;
static float s_NextAt, s_NextThink, s_NextGuide;

enum
{
	NO_SPOT, // no spot refused: one was taken
	NO_TAKEN,
	NO_NEAR,
	NO_FAR,
	NO_WAY,
	NO_SEEN,
	NO_START,
	NO_ROOM,
	NO_COUNT
};
static const char *s_No[NO_COUNT] = {"", "its own mutant still alive", "too near somebody", "too far", "no way to walk", "in a person's sight", "where a team starts", "no room"};
static int s_Refused[NO_COUNT];						// of this attempt
static int s_Tries, s_Came, s_Died, s_Went;			// of this map
static float s_Since;
static bool s_ToldNone;

static int LogLevel() { return (int)CVAR_GET_FLOAT(s_Log.name); }
static void Tell(int Level, const char *pszFormat, ...)
{
	if (LogLevel() < Level)
		return;
	char cText[512];
	va_list Args;
	va_start(Args, pszFormat);
	int n = _snprintf(cText, sizeof(cText) - 1, "mutants %.0f: ", gpGlobals->time);
	_vsnprintf(cText + n, sizeof(cText) - n - 2, pszFormat, Args);
	va_end(Args);
	cText[sizeof(cText) - 2] = 0;
	strcat(cText, "\n");
	SERVER_PRINT(cText);
}

// Wave Survival's waves are ts_survival's bots. Many mutants would kill them, and so clear its waves
static bool WaveSurvival() { return !strnicmp(STRING(gpGlobals->mapname), "h9_ws_", 6) && CVAR_GET_FLOAT("tsm_mutants_mode") != 0; }
static bool Match() { return MSHost_Mode() == MSMODE_OFF && !WaveSurvival(); }
// Whether the match mode plays this map: ts_matchmode's tsm_enabled, which it turns off on a map that plays as the game ships. A server
// without ts_matchmode has no match mode at all
static bool MatchModeOn()
{
	cvar_t *p = CVAR_GET_POINTER("tsm_enabled");
	return p && p->value != 0;
}
static int Most()
{
	if (Match() && !MatchModeOn())
		return 0; // TS's deathmatch and the other modes as the game ships: no mutants
	int n = (int)CVAR_GET_FLOAT(s_Most.name);
	if (n > 0 && Match())
		n = (int)CVAR_GET_FLOAT(s_MatchMost.name);
	return max(0, min(LURK_MAX, n));
}
static float Every() { return Match() ? max(1.0f, CVAR_GET_FLOAT(s_MatchEvery.name)) : max(10.0f, CVAR_GET_FLOAT(s_Every.name)); }
static float Wait() { return Every() * RANDOM_FLOAT(0.5f, 1.5f); }

static void Link(int a, int b)
{
	lurknode_t &N = s_Nodes[a];
	for (int i = 0; i < N.nLinks; i++)
		if (N.Link[i] == b)
			return;
	if (N.nLinks >= LURK_LINKS)
		return;
	N.Link[N.nLinks++] = (short)b;
	s_nLinks++;
}

static void ForgetFields();
void MSLurk_MapStart(const char *pszMap)
{
	s_nNodes = s_nSpots = s_nLinks = 0;
	s_NodeCap = MSHost_Strategy() ? LURK_NODES_ST : LURK_NODES_STD;
	s_Grid = MSHost_Strategy();
	memset(s_CellFirst, -1, sizeof(s_CellFirst));
	ForgetFields();
	memset(s_Live, 0, sizeof(s_Live));
	s_NextThink = s_NextGuide = s_NextLearn = 0;
	s_Since = gpGlobals->time;
	s_Tries = s_Came = s_Died = s_Went = 0;
	s_ToldNone = false;
	memset(s_Refused, 0, sizeof(s_Refused));
	for (int i = 0; i <= MAXPLAYERS; i++)
		s_WalkedFrom[i] = -1;
	s_NextAt = gpGlobals->time + Wait();
	s_Learn = false;
	s_File = false;
	s_NextAlso = 0;
	s_nStarts = -1;
	LoadStrong(pszMap);
	if (!MSHost_Lurkers())
		return;
	char cPath[128];
	_snprintf(cPath, sizeof(cPath) - 1, "addons/msscript/mutants/%s.txt", pszMap);
	cPath[sizeof(cPath) - 1] = 0;
	int Size = 0;
	byte *pFile = g_engfuncs.pfnLoadFileForMe(cPath, &Size);
	if (!pFile)
	{
		s_Learn = MSHost_Mode() != MSMODE_RP;
		return;
	}
	const char *p = (const char *)pFile, *End = p + Size;
	int Over = 0; // points past s_NodeCap
	while (p < End)
	{
		char Line[128];
		int n = 0;
		for (; p < End && *p != '\n'; p++)
			if (n < (int)sizeof(Line) - 1 && *p != '\r')
				Line[n++] = *p;
		Line[n] = 0;
		p++;
		float x, y, z;
		int a, b;
		char Room[8] = "";
		bool Spot = sscanf(Line, "spot %f %f %f %7s", &x, &y, &z, Room) >= 3;
		if (Spot || sscanf(Line, "way %f %f %f", &x, &y, &z) == 3)
		{
			if (s_nNodes >= s_NodeCap)
			{
				Over++;
				continue;
			}
			lurknode_t &N = s_Nodes[s_nNodes++];
			memset(&N, 0, sizeof(N));
			N.Origin = Vector(x, y, z);
			N.Start = 1e9f;
			N.Spot = Spot;
			N.Big = !stricmp(Room, "big");
			s_nSpots += Spot;
			GridAdd(s_nNodes - 1);
		}
		else if (sscanf(Line, "link %d %d", &a, &b) == 2 && a >= 1 && b >= 1 && a <= s_nNodes && b <= s_nNodes)
		{
			Link(a - 1, b - 1);
			Link(b - 1, a - 1);
		}
	}
	g_engfuncs.pfnFreeFile(pFile);
	s_File = true;
	ALERT(at_console, "msscript: %d spots for mutants on %s, %d points with %d links\n", s_nSpots, pszMap, s_nNodes, s_nLinks);
	if (Over)
		ALERT(at_console, "msscript: %s has %d points more than the %d a net may hold here: they are left out\n", cPath, Over, s_NodeCap);
}

// A living player in play, bots too
static CBasePlayer *Anyone(int idx)
{
	CBaseEntity *pEnt = idx >= 1 && idx <= gpGlobals->maxClients ? MSHost_Entity(idx) : NULL;
	if (!pEnt || !pEnt->IsPlayer())
		return NULL;
	entvars_t *pev = pEnt->pev;
	return pev->health > 0 && pev->deadflag == DEAD_NO && !MSHost_OutOfPlay(pev) ? (CBasePlayer *)pEnt : NULL;
}
// A person, or a bot in a test: whom the mutants come for on a roleplay map, and whose eyes count everywhere
static CBasePlayer *Someone(int idx)
{
	CBasePlayer *pPlayer = Anyone(idx);
	return pPlayer && (!FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) || MSProbe_Bots()) ? pPlayer : NULL;
}
// A person is on the server, alive or not: a match among bots alone gets no mutants
static bool AnyPerson()
{
	if (MSProbe_Bots())
		return true;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (pEdict && !pEdict->free && pEdict->pvPrivateData && FBitSet(pEdict->v.flags, FL_CLIENT) && !FBitSet(pEdict->v.flags, FL_FAKECLIENT))
			return true;
	}
	return false;
}
// Whom one may come for: in a match either team's players, bots too; never a cloaked one (cloaksight.cpp)
static CBasePlayer *Quarry(int idx)
{
	CBasePlayer *pPlayer = Match() ? Anyone(idx) : Someone(idx);
	return pPlayer && !MSHost_Cloaked(pPlayer->pev) ? pPlayer : NULL;
}

static bool Roomy(const Vector &At)
{
	static const int s_Side[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	for (int i = 0; i < 5; i++)
	{
		Vector Mid = At + Vector(s_Side[i][0] * LEARN_ROOM, s_Side[i][1] * LEARN_ROOM, 0);
		TraceResult tr;
		UTIL_TraceHull(Mid, Mid, ignore_monsters, large_hull, NULL, &tr);
		if (tr.fStartSolid || tr.fAllSolid)
			return false;
	}
	return true;
}
// A body gets from one point to the other in a straight line, over steps: both are a standing player's origin
static bool Straight(const Vector &From, const Vector &To)
{
	TraceResult tr;
	UTIL_TraceHull(From + Vector(0, 0, 4), To + Vector(0, 0, 4), ignore_monsters, head_hull, NULL, &tr);
	return !tr.fStartSolid && !tr.fAllSolid && tr.flFraction >= 1.0f;
}

// The point a body standing there is at: the nearest on its floor it can walk straight to; -1: it is off the net
static int NodeAt(const Vector &At, float Reach = 384.0f)
{
	int Best[4] = {-1, -1, -1, -1};
	float Far[4] = {Reach, Reach, Reach, Reach};
	static int s_Near[LURK_NODES];
	int nNear = s_Grid ? GridNear(At, Reach, s_Near, LURK_NODES) : s_nNodes; // A STRATEGY MAP'S NET: the grid's squares about it
	for (int k0 = 0; k0 < nNear; k0++)
	{
		int i = s_Grid ? s_Near[k0] : k0;
		Vector D = s_Nodes[i].Origin - At;
		if (fabs(D.z) > 72 || fabs(D.x) >= Far[3] || fabs(D.y) >= Far[3])
			continue;
		float Dist = D.Length();
		for (int k = 0; k < 4; k++)
			if (Dist < Far[k])
			{
				for (int m = 3; m > k; m--)
				{
					Far[m] = Far[m - 1];
					Best[m] = Best[m - 1];
				}
				Far[k] = Dist;
				Best[k] = i;
				break;
			}
	}
	for (int k = 0; k < 4; k++)
		if (Best[k] >= 0 && (Far[k] < 40 || Straight(At, s_Nodes[Best[k]].Origin)))
			return Best[k];
	return -1;
}

// How far each point's walk to the one given is, in s_Walk: LURK_WALK or more, there is none
static float s_Walk[LURK_NODES];
static void WalkTo(int Node, float Limit = LURK_WALK)
{
	// the nearest first: each point is settled once. In the order they came in, a Strategy map's 16,000 points were gone over many times each
	static std::vector<std::pair<float, short>> s_Open;
	for (int i = 0; i < s_nNodes; i++)
		s_Walk[i] = 1e9f;
	if (Node < 0)
		return;
	const auto Farther = [](const std::pair<float, short> &a, const std::pair<float, short> &b) { return a.first > b.first; };
	s_Open.clear();
	s_Open.push_back(std::make_pair(0.0f, (short)Node));
	s_Walk[Node] = 0;
	while (!s_Open.empty())
	{
		std::pop_heap(s_Open.begin(), s_Open.end(), Farther);
		const std::pair<float, short> Top = s_Open.back();
		s_Open.pop_back();
		const int n = Top.second;
		if (Top.first > s_Walk[n])
			continue; // a nearer way to it was found since
		const lurknode_t &N = s_Nodes[n];
		for (int i = 0; i < N.nLinks; i++)
		{
			int o = N.Link[i];
			float Far = s_Walk[n] + (s_Nodes[o].Origin - N.Origin).Length();
			if (Far >= s_Walk[o] || Far >= Limit)
				continue;
			s_Walk[o] = Far;
			s_Open.push_back(std::make_pair(Far, (short)o));
			std::push_heap(s_Open.begin(), s_Open.end(), Farther);
		}
	}
}

// Where players start: the map's own places, and the ones ts_matchmode gives the teams (tsm_spawns_<map>.cfg)
static void FindStarts()
{
	s_nStarts = 0;
	static const char *s_Classes[] = {"info_player_start", "info_player_deathmatch", "info_player_team1", "info_player_team2", "info_player_team3", "info_player_team4"};
	char cPath[128];
	_snprintf(cPath, sizeof(cPath) - 1, "addons/amxmodx/configs/tsm_spawns_%s.cfg", STRING(gpGlobals->mapname));
	cPath[sizeof(cPath) - 1] = 0;
	int Size = 0;
	if (byte *pFile = g_engfuncs.pfnLoadFileForMe(cPath, &Size))
	{
		const char *p = (const char *)pFile, *End = p + Size;
		while (p < End && s_nStarts < LEARN_STARTS)
		{
			char Line[128];
			int n = 0, Team;
			for (; p < End && *p != '\n'; p++)
				if (n < (int)sizeof(Line) - 1)
					Line[n++] = *p;
			Line[n] = 0;
			p++;
			Vector At;
			if (sscanf(Line, "tsm_spawn %d %f %f %f", &Team, &At.x, &At.y, &At.z) == 4)
				s_Starts[s_nStarts++] = At;
		}
		g_engfuncs.pfnFreeFile(pFile);
	}
	if (s_nStarts) // they take the place of the map's own
		return;
	for (int c = 0; c < 6; c++)
		for (edict_t *p = FIND_ENTITY_BY_CLASSNAME(NULL, s_Classes[c]); !FNullEnt(p) && s_nStarts < LEARN_STARTS; p = FIND_ENTITY_BY_CLASSNAME(p, s_Classes[c]))
			s_Starts[s_nStarts++] = p->v.origin;
}

// The floor each living player stands on, of the world itself (not of a lift, a door or a ship), and the walk there from where
// he stood a moment ago
static void Learn()
{
	if (s_nStarts < 0)
		FindStarts();
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAXPLAYERS; i++)
	{
		int From = s_WalkedFrom[i];
		CBasePlayer *pPlayer = Anyone(i);
		entvars_t *pev = pPlayer ? pPlayer->pev : NULL;
		if (!pev || pev->waterlevel || pev->movetype != MOVETYPE_WALK)
		{
			s_WalkedFrom[i] = -1;
			continue;
		}
		if (!FBitSet(pev->flags, FL_ONGROUND) || FBitSet(pev->flags, FL_DUCKING)) // in the air for a moment: the walk goes on
			continue;
		if (pev->groundentity && ENTINDEX(pev->groundentity))
		{
			s_WalkedFrom[i] = -1;
			continue;
		}
		Vector At = pev->origin;
		int Here = -1;
		float Best = LEARN_APART;
		bool SpotNear = false;
		static int s_Near[LURK_NODES];
		int nNear = s_Grid ? GridNear(At, LEARN_SPOT, s_Near, LURK_NODES) : s_nNodes; // A STRATEGY MAP'S NET: the grid's squares about him
		for (int k0 = 0; k0 < nNear; k0++)
		{
			int k = s_Grid ? s_Near[k0] : k0;
			float Dist = (s_Nodes[k].Origin - At).Length();
			if (Dist < Best)
			{
				Best = Dist;
				Here = k;
			}
			if (Dist < LEARN_SPOT && s_Nodes[k].Spot)
				SpotNear = true;
		}
		if (Here < 0)
		{
			if (s_nNodes >= s_NodeCap)
				continue;
			Here = s_nNodes++;
			lurknode_t &N = s_Nodes[Here];
			memset(&N, 0, sizeof(N));
			N.Origin = At;
			N.Start = 1e9f;
			for (int k = 0; k < s_nStarts; k++)
				N.Start = min(N.Start, (float)(At - s_Starts[k]).Length());
			N.Spot = s_Learn && !SpotNear && N.Start >= LEARN_LEAST; // learned for MSLurk_LearnAlso only: no spot of the mutants'
			N.Big = N.Spot && Roomy(At);
			s_nSpots += N.Spot;
			GridAdd(Here);
		}
		if (From >= 0 && From != Here && (s_Nodes[From].Origin - s_Nodes[Here].Origin).Length() < LEARN_LINK && Straight(s_Nodes[From].Origin, s_Nodes[Here].Origin))
		{
			Link(From, Here);
			if (s_Nodes[From].Origin.z - s_Nodes[Here].Origin.z < 64) // a long drop is no way back
				Link(Here, From);
		}
		s_WalkedFrom[i] = Here;
	}
}

// A person has a clear line to the body standing there. In a match one who looks the other way and is MATCH_BACK away does not see it
static bool InSight(const Vector &Feet, bool Back)
{
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBasePlayer *pPlayer = Someone(i);
		if (!pPlayer)
			continue;
		Vector Eyes = pPlayer->pev->origin + pPlayer->pev->view_ofs, To = Feet + Vector(0, 0, 40) - Eyes;
		if (Back && To.Length() > MATCH_BACK)
		{
			UTIL_MakeVectors(pPlayer->pev->v_angle);
			if (DotProduct(To.Normalize(), gpGlobals->v_forward) < 0)
				continue;
		}
		for (int h = 0; h < 3; h++)
		{
			TraceResult tr;
			UTIL_TraceLine(Eyes, Feet + Vector(0, 0, 8 + h * 32), ignore_monsters, pPlayer->edict(), &tr);
			if (tr.flFraction >= 1.0f)
				return true;
		}
	}
	return false;
}

static CMSMonster *Living(const lurker_t &L)
{
	if (!L.pEdict || L.pEdict->free || MSHost_Private(L.pEdict) != L.pMonster)
		return NULL;
	CBaseEntity *pNow = MSHost_Entity(ENTINDEX(L.pEdict));
	if (!pNow || (void *)pNow != L.pMonster || !pNow->IsMSMonster() || !pNow->IsAlive())
		return NULL;
	return (CMSMonster *)pNow;
}

static int Weight(const lurkkind_t &K, bool Big)
{
	static bool s_Hive;
	static string_t s_Map;
	if (s_Map != gpGlobals->mapname)
	{
		s_Map = gpGlobals->mapname;
		s_Hive = !stricmp(STRING(s_Map), LURK_HIVE);
	}
	if (K.Hive && (K.Hive > 0) != s_Hive)
		return 0;
	return K.Big && !Big ? 0 : MSHost_Mode() == MSMODE_RP ? K.City : K.Other;
}
// By name, as the other cvars here: Metamod registers a copy, so the struct's own value never leaves its default
static float StrongShare() { return CVAR_GET_FLOAT(s_Strong.name); }
// Strong: only the strongest kinds (msscript_mutants_strong's share); none of them fits this spot, then any kind
static const char *PickKind(bool Big)
{
	bool Strong = StrongShare() > 0 && RANDOM_LONG(1, 100) <= (int)StrongShare();
	for (int Pass = Strong ? 0 : 1; Pass < 2; Pass++)
	{
		int Sum = 0;
		for (int i = 0; i < LURK_KINDS; i++)
			Sum += Pass ? Weight(s_Kinds[i], Big) : StrongWeight(i, Big);
		if (!Sum)
			continue;
		int Roll = RANDOM_LONG(1, Sum);
		for (int i = 0; i < LURK_KINDS; i++)
		{
			int W = Pass ? Weight(s_Kinds[i], Big) : StrongWeight(i, Big);
			if (W && (Roll -= W) <= 0)
				return s_Kinds[i].Script;
		}
	}
	return s_Kinds[0].Script;
}

// The living ones that came at this spot
static int AtSpot(int Spot)
{
	int n = 0;
	for (int i = 0; i < LURK_MAX; i++)
		if (s_Live[i].pEdict && s_Live[i].Spot == Spot && Living(s_Live[i]))
			n++;
	return n;
}

// How far from a team's start a spot has to be: LEARN_START, or less on a map with hardly any floor that far from one
bool MSGuards_ZoneNear(const Vector &At, float Dist); // guards.cpp
static float StartRoom()
{
	for (float Room = LEARN_START; Room > LEARN_LEAST; Room -= 64)
	{
		int n = 0;
		for (int i = 0; i < s_nNodes; i++)
			n += s_Nodes[i].Spot && s_Nodes[i].Start >= Room;
		if (n >= 8)
			return Room;
	}
	return LEARN_LEAST;
}

// Which rule refuses a spot for this player, NO_SPOT: none. s_Walk has the walks to him when Net is set
static int Refuse(int Node, CBasePlayer *pFor, bool Net, bool OwnFloor, float Room)
{
	const lurknode_t &S = s_Nodes[Node];
	bool IsMatch = Match();
	Vector Feet = S.Origin - Vector(0, 0, LURK_FEET), Off = S.Origin - pFor->pev->origin;
	float Dist = Off.Length(), Near = IsMatch ? MATCH_NEAR : LURK_NEAR;
	if (Dist > (IsMatch ? MATCH_FAR : LURK_FAR))
		return NO_FAR;
	if (Net && (s_Walk[Node] >= LURK_WALK || (OwnFloor && fabs(Off.z) >= LURK_FLOOR)))
		return NO_WAY;
	if (S.Start < Room)
		return NO_START;
	if (Dist < Near)
		return NO_NEAR;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		if (CBasePlayer *pOther = IsMatch ? Anyone(i) : Someone(i))
			if ((S.Origin - pOther->pev->origin).Length() < (Someone(i) ? Near : MATCH_BOT))
				return NO_NEAR;
	if (IsMatch && MSGuards_ZoneNear(S.Origin, MATCH_ZONE)) // Strategy: not beside the soldiers of a neutral zone
		return NO_NEAR;
	int PerSpot = (int)CVAR_GET_FLOAT(s_PerSpot.name);
	if (PerSpot > 0 && AtSpot(Node) >= PerSpot)
		return NO_TAKEN;
	if (InSight(Feet, IsMatch))
		return NO_SEEN;
	CBaseEntity *pList[4]; // nobody and nothing stands there
	return UTIL_EntitiesInBox(pList, 4, Feet - Vector(48, 48, 8), Feet + Vector(48, 48, 96), FL_MONSTER | FL_CLIENT) ? NO_ROOM : NO_SPOT;
}

// THE HEAVY MUTANTS' PACKS are mixed: who comes along, of any type and any strain. Half of them
// Rippers, a quarter Crushers and a quarter gunners, of whom at most PACK_GUNS are in one pack; in Hive City four in ten are Heavy Mutant Grunts. Roomy: a big one fits there
#define PACK_GUNS 2
static bool IsGunner(const char *pszKind)
{
	const char *psz = !strncmp(pszKind, "monsters/heavy_mutant", 21) ? pszKind + 21 : "_none";
	return !*psz || !strcmp(psz, "_toxic") || !strcmp(psz, "_acid") || !strcmp(psz, "_alpha");
}
const char *MSLurk_HeavyMate(bool Room, int &Guns, bool Hive)
{
	static const char *s_Type[] = {"monsters/heavy_mutant_hive", "monsters/heavy_mutant_ripper", "monsters/heavy_mutant_crusher", "monsters/heavy_mutant"};
	int Roll = RANDOM_LONG(1, 100), Type = Hive && RANDOM_LONG(1, 100) <= 40 ? 0 : Room && Roll > 75 && Guns < PACK_GUNS ? 3 : Room && Roll > 50 ? 2 : 1, Strain = RANDOM_LONG(1, 100);
	static char s_Kind[64];
	_snprintf(s_Kind, sizeof(s_Kind) - 1, "%s%s", s_Type[Type], Strain > 94 ? "_alpha" : Strain > 80 ? "_acid" : Strain > 60 ? "_toxic" : "");
	if (Type == 3)
		Guns++;
	return s_Kind;
}

static bool Place(lurker_t &L, int Node, int For, bool Net, const char *pszKind = NULL)
{
	const lurknode_t &S = s_Nodes[Node];
	bool First = !pszKind;
	if (First)
		pszKind = PickKind(S.Big);
	CMSMonster *pMonster = MSHost_SpawnMonster(pszKind, S.Origin - Vector(0, 0, LURK_FEET), Vector(0, RANDOM_FLOAT(0, 360), 0));
	if (!pMonster)
	{
		ALERT(at_console, "msscript: %s did not come (a script missing, or not precached: ms_dynamicnpc)\n", pszKind);
		Tell(1, "%s could not be made: a script is missing, or it was not loaded as the map started (ms_dynamicnpc)", pszKind);
		return false;
	}
	edict_t *pEdict = pMonster->edict();
	DROP_TO_FLOOR(pEdict);
	TraceResult tr;
	TRACE_MONSTER_HULL(pEdict, pEdict->v.origin, pEdict->v.origin, ignore_monsters, pEdict, &tr);
	if (tr.fStartSolid || tr.fAllSolid) // too narrow for this one
	{
		UTIL_Remove(pMonster);
		return false;
	}
	memset(&L, 0, sizeof(L));
	L.pEdict = pEdict;
	L.pMonster = pMonster;
	L.Born = L.LastCompany = L.BestAt = gpGlobals->time;
	L.Best = 1e9f;
	L.Spot = Node;
	L.Extra = false;
	L.For = For;
	L.NextTarget = gpGlobals->time + 1.0f; // its script has set itself up by then
	strncpy(L.Name, pMonster->DisplayName(), sizeof(L.Name) - 1);
	s_Came++;
	CBasePlayer *pFor = Quarry(For);
	const Vector &At = pEdict->v.origin;
	float Dist = pFor ? (At - pFor->pev->origin).Length() : 0;
	ALERT(at_console, "msscript: %s lurks at %.0f %.0f %.0f, %.0f units from the nearest player\n", L.Name, At.x, At.y, At.z, Dist);
	Tell(1, "%s (#%d, hp %.0f) comes at %.0f %.0f %.0f (spot %d) for %s, %.0f units away, %s", L.Name, ENTINDEX(pEdict), pMonster->pev->health, At.x, At.y, At.z, Node + 1,
		 pFor ? STRING(pFor->pev->netname) : "nobody", Dist, Net ? UTIL_VarArgs("a walk of %.0f", s_Walk[Node]) : "no way known");
	int Kind = First ? KindOf(pszKind) : -1;
	if (Kind >= 0 && s_Kinds[Kind].Pack > 1)
	{
		s_Pack.Kind = s_Kinds[Kind].Script;
		s_Pack.Spot = Node;
		s_Pack.For = For;
		int Size = MSHost_Mode() != MSMODE_RP && s_Kinds[Kind].More ? s_Kinds[Kind].More : s_Kinds[Kind].Pack;
		s_Pack.Left = Size - 1 - RANDOM_LONG(0, 1);
		s_Pack.Whole = !strncmp(pszKind, "monsters/heavy_mutant", 21); // the heavy mutants' packs come whole: under the limit such a pack is one
		s_Pack.Guns = IsGunner(pszKind) ? 1 : 0;
		s_Pack.Until = gpGlobals->time + PACK_FOR;
	}
	return true;
}

// One more of a pack, at a point beside the spot its first one came at (its links, and theirs), unseen as every other
static bool ComeWithPack(lurker_t &L)
{
	int List[1 + LURK_LINKS + LURK_LINKS * LURK_LINKS], n = 0;
	List[n++] = s_Pack.Spot;
	for (int i = 0; i < n && n < (int)(sizeof(List) / sizeof(List[0])) && i <= LURK_LINKS; i++)
		for (int k = 0; k < s_Nodes[List[i]].nLinks && n < (int)(sizeof(List) / sizeof(List[0])); k++)
		{
			int To = s_Nodes[List[i]].Link[k], j = 0;
			while (j < n && List[j] != To)
				j++;
			if (j >= n && (s_Nodes[To].Origin - s_Nodes[s_Pack.Spot].Origin).Length() < 600.0f)
				List[n++] = To;
		}
	for (int i = 0; i < n; i++)
	{
		Vector Feet = s_Nodes[List[i]].Origin - Vector(0, 0, LURK_FEET);
		CBaseEntity *pList[4];
		if ((Match() && MSGuards_ZoneNear(s_Nodes[List[i]].Origin, MATCH_ZONE)) || InSight(Feet, Match()) || UTIL_EntitiesInBox(pList, 4, Feet - Vector(40, 40, 8), Feet + Vector(40, 40, 72), FL_MONSTER | FL_CLIENT))
			continue;
		if (!s_Pack.Whole)
		{
			if (Place(L, List[i], s_Pack.For, false, s_Pack.Kind))
				return true;
			continue;
		}
		int Guns = s_Pack.Guns;
		const char *pszMate = MSLurk_HeavyMate(Roomy(s_Nodes[List[i]].Origin), Guns, !stricmp(STRING(gpGlobals->mapname), LURK_HIVE));
		if (Place(L, List[i], s_Pack.For, false, pszMate))
		{
			s_Pack.Guns = Guns;
			return true;
		}
	}
	return false;
}

// One mutant, for a player picked by chance, at a spot picked by chance among those that will do for him now
static bool Come(lurker_t &L)
{
	memset(s_Refused, 0, sizeof(s_Refused));
	s_Tries++;
	static short s_Order[LURK_NODES];
	int nSpots = 0, Who[MAXPLAYERS + 1], nWho = 0, Off = 0;
	for (int i = 0; i < s_nNodes; i++)
		if (s_Nodes[i].Spot)
			s_Order[nSpots++] = (short)i;
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAXPLAYERS; i++)
		if (Quarry(i))
			Who[nWho++] = i;
	for (int i = nWho - 1; i > 0; i--)
	{
		int j = RANDOM_LONG(0, i), k = Who[j];
		Who[j] = Who[i];
		Who[i] = k;
	}
	float Room = StartRoom();
	int Rooms = 6; // the bodies tried for room in one attempt
	// his own floor, then any floor he can be walked to from; the distance alone only when nobody is on the net
	for (int Pass = 0; Pass < (Off >= min(nWho, 4) ? 3 : 2); Pass++)
		for (int w = 0; w < nWho && (w < 4 || Pass == 2); w++)
		{
			CBasePlayer *pFor = Quarry(Who[w]);
			bool Net = Pass < 2 && s_nLinks;
			if (Net)
			{
				int Node = NodeAt(pFor->pev->origin);
				if (Node < 0)
				{
					Off += !Pass;
					continue;
				}
				WalkTo(Node);
			}
			else if (Pass < 2)
			{
				Off += !Pass;
				continue;
			}
			for (int i = 0; i < nSpots; i++)
			{
				int j = RANDOM_LONG(i, nSpots - 1);
				short k = s_Order[j];
				s_Order[j] = s_Order[i];
				s_Order[i] = k;
				int No = Refuse(k, pFor, Net, Pass == 0, Room);
				if (No == NO_SPOT)
				{
					if (Place(L, k, Who[w], Net))
					{
						Tell(2, "attempt %d: taken after %d spots refused", s_Tries, i);
						s_ToldNone = false;
						return true;
					}
					No = NO_ROOM;
					if (--Rooms <= 0)
						return false;
				}
				s_Refused[No]++;
			}
		}
	int Level = s_ToldNone ? 2 : 1; // once for a row of attempts that fail, each of them at 2
	s_ToldNone = true;
	if (!nWho)
		Tell(Level, "attempt %d: none comes, %s", s_Tries, Match() ? "nobody is alive" : "no person is alive");
	else if (!nSpots)
		Tell(Level, "attempt %d: none comes, no spots are known", s_Tries);
	else
	{
		char cWhy[256] = "";
		for (int i = 1; i < NO_COUNT; i++)
			if (s_Refused[i])
				_snprintf(cWhy + strlen(cWhy), sizeof(cWhy) - 1 - strlen(cWhy), ", %d %s", s_Refused[i], s_No[i]);
		Tell(Level, "attempt %d: none comes, %d spots for %d players (%d of them off the net)%s", s_Tries, nSpots, nWho, Off, cWhy);
	}
	return false;
}

static void Goes(lurker_t &L, CMSMonster *pMonster, const char *pszWhy)
{
	s_Went++;
	const Vector &At = pMonster->pev->origin;
	Tell(1, "%s (#%d) goes after %.0f s at %.0f %.0f %.0f, hp %.0f: %s%s", L.Name, pMonster->entindex(), gpGlobals->time - L.Born, At.x, At.y, At.z, pMonster->pev->health, pszWhy,
		 L.Seen ? "" : ", never seen by a person");
	UTIL_Remove(pMonster);
	L.pEdict = NULL;
	L.pMonster = NULL;
}

// A monster's death, told to pickups.cpp first
extern void (*g_pfnMSMonsterDied)(CMSMonster *pMonster, entvars_t *pevAttacker); // msmonsterserver.cpp
static void (*s_pfnNextDied)(CMSMonster *pMonster, entvars_t *pevAttacker);
static void Died(CMSMonster *pMonster, entvars_t *pevAttacker)
{
	for (int i = 0; i < LURK_MAX && pMonster; i++)
	{
		lurker_t &L = s_Live[i];
		if (!L.pEdict || L.pMonster != (void *)pMonster)
			continue;
		s_Died++;
		const Vector &At = pMonster->pev->origin;
		char cBy[160] = "nobody (the map, or its own doing)";
		if (pevAttacker && pevAttacker != pMonster->pev && FBitSet(pevAttacker->flags, FL_CLIENT))
			_snprintf(cBy, sizeof(cBy) - 1, "%s%s, %.0f units away", STRING(pevAttacker->netname), FBitSet(pevAttacker->flags, FL_FAKECLIENT) ? " (a bot)" : "", (pevAttacker->origin - At).Length());
		else if (pevAttacker && pevAttacker != pMonster->pev)
		{
			CBaseEntity *pBy = pevAttacker->pContainingEntity ? MSHost_Entity(ENTINDEX(pevAttacker->pContainingEntity)) : NULL;
			_snprintf(cBy, sizeof(cBy) - 1, "%s", pBy && pBy->IsMSMonster() ? ((CMSMonster *)pBy)->DisplayName() : STRING(pevAttacker->classname));
		}
		cBy[sizeof(cBy) - 1] = 0;
		Tell(1, "%s (#%d) dies after %.0f s at %.0f %.0f %.0f, killed by %s%s", L.Name, pMonster->entindex(), gpGlobals->time - L.Born, At.x, At.y, At.z, cBy, L.Seen ? "" : "; no person saw it");
		L.pEdict = NULL; // the spot is free again
		L.pMonster = NULL;
		break;
	}
	if (s_pfnNextDied)
		s_pfnNextDied(pMonster, pevAttacker);
}

// Whom it goes for now: its script's own target when that is a player, else the one it came for, else the nearest it can walk to.
// s_Walk has the walks to him afterwards
static CBasePlayer *Hunted(lurker_t &L, CMSMonster *pMonster, int Node)
{
	const char *pszTarget = pMonster->GetFirstScriptVar("NPCATK_TARGET");
	CBaseEntity *pTarget = pszTarget && *pszTarget && strcmp(pszTarget, "unset") && strcmp(pszTarget, "NPCATK_TARGET") ? pMonster->RetrieveEntity(pszTarget) : NULL;
	if (pTarget && pTarget->IsPlayer() && Anyone(pTarget->entindex()) && !MSHost_Cloaked(pTarget->pev))
	{
		WalkTo(NodeAt(pTarget->pev->origin));
		if (Node >= 0 && s_Walk[Node] < LURK_WALK)
			return (CBasePlayer *)pTarget;
	}
	CBasePlayer *pFor = Quarry(L.For);
	if (pFor)
	{
		WalkTo(NodeAt(pFor->pev->origin));
		if (Node >= 0 && s_Walk[Node] < LURK_WALK)
			return pFor;
	}
	if (Node < 0)
		return NULL;
	WalkTo(Node); // from it to everybody: the links go both ways but for the long drops
	int Best = 0;
	float Far = LURK_WALK;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
		if (CBasePlayer *pOther = Quarry(i))
		{
			int At = NodeAt(pOther->pev->origin);
			if (At >= 0 && s_Walk[At] < Far)
			{
				Far = s_Walk[At];
				Best = i;
			}
		}
	if (!Best)
		return NULL;
	L.For = Best;
	pFor = Quarry(Best);
	WalkTo(NodeAt(pFor->pev->origin));
	return s_Walk[Node] < LURK_WALK ? pFor : NULL;
}

// Its way to whom it goes for, over the net; false: there is none
static bool FindPath(lurker_t &L, CMSMonster *pMonster)
{
	Vector At = pMonster->pev->origin + Vector(0, 0, 36);
	int Node = NodeAt(At);
	CBasePlayer *pFor = Hunted(L, pMonster, Node);
	L.nPath = L.At = 0;
	if (!pFor)
		return false;
	if (L.Best > s_Walk[Node] + 64)
	{
		L.Best = s_Walk[Node];
		L.BestAt = gpGlobals->time;
	}
	for (int n = Node; L.nPath < LURK_PATH;)
	{
		L.Path[L.nPath++] = (short)n;
		int Next = -1;
		float Far = s_Walk[n];
		for (int i = 0; i < s_Nodes[n].nLinks; i++)
			if (s_Walk[s_Nodes[n].Link[i]] < Far)
				Far = s_Walk[Next = s_Nodes[n].Link[i]];
		if (Next < 0)
			break;
		n = Next;
	}
	while (L.At + 1 < L.nPath && L.At < 2 && Straight(At, s_Nodes[L.Path[L.At + 1]].Origin)) // not back to a point it has passed
		L.At++;
	return true;
}

// A Gatecrusher (its script's H9_RAMS 1) with nobody in sight goes for a building of either side near it: a Strategy map's (st_build's
// "st_building" and its MG Tower, "turret"). Its script's h9_ram gets the nearest point of it, how far that is, and the building
#define RAM_REACH 900.0f
static bool Rams(CMSMonster *pMonster)
{
	if (!MSHost_Strategy() || strcmp(pMonster->GetFirstScriptVar("H9_RAMS"), "1") || !strcmp(pMonster->GetFirstScriptVar("NPC_CANSEE_TARGET"), "1"))
		return false;
	static const char *s_Class[] = {"st_building", "turret"};
	const Vector &At = pMonster->pev->origin;
	edict_t *pBest = NULL;
	Vector To;
	float Far = RAM_REACH;
	for (int c = 0; c < 2; c++)
		for (edict_t *p = FIND_ENTITY_BY_STRING(NULL, "classname", s_Class[c]); p && !FNullEnt(p); p = FIND_ENTITY_BY_STRING(p, "classname", s_Class[c]))
		{
			if (p->v.takedamage == DAMAGE_NO || p->v.health <= 0 || p->v.solid == SOLID_NOT || FBitSet(p->v.effects, EF_NODRAW))
				continue;
			Vector Near(max(p->v.absmin.x, min(At.x, p->v.absmax.x)), max(p->v.absmin.y, min(At.y, p->v.absmax.y)), At.z);
			float Dist = (Near - At).Length2D();
			if (Dist < Far && p->v.absmin.z < At.z + 160 && p->v.absmax.z > At.z - 64)
			{
				Far = Dist;
				pBest = p;
				To = Near;
			}
		}
	CBaseEntity *pBuilding = pBest ? MSHost_Entity(ENTINDEX(pBest)) : NULL;
	if (!pBuilding)
		return false;
	msstringlist Params;
	Params.add(VecToString(To));
	Params.add(UTIL_VarArgs("%.0f", Far));
	Params.add(EntToString(pBuilding));
	pMonster->SetScriptVar("NPC_LASTSEEN_POS", VecToString(To));
	pMonster->CallScriptEvent("h9_ram", &Params);
	return true;
}

// It is told whom to hunt, and while it does not see him its script walks to the next point of the way instead of straight at
// where he was (base_npc_attack_new.script, NPC_LASTSEEN_POS)
static void Guide(lurker_t &L, CMSMonster *pMonster)
{
	float Now = gpGlobals->time;
	if (!s_nLinks || Now < L.NextTarget)
		return;
	if (!strcmp(pMonster->GetFirstScriptVar("SUSPEND_AI"), "1") || !strcmp(pMonster->GetFirstScriptVar("IS_FLEEING"), "1"))
		return;
	if (Now >= L.NextPath)
	{
		L.NextPath = Now + RANDOM_FLOAT(0.9f, 1.3f);
		if (Rams(pMonster))
		{
			L.LastCompany = L.BestAt = Now; // at work: neither alone nor stuck
			L.NextTarget = Now + 1.3f;
			return;
		}
		FindPath(L, pMonster);
	}
	if (!strcmp(pMonster->GetFirstScriptVar("NPCATK_TARGET"), "unset"))
	{
		CBasePlayer *pFor = Quarry(L.For);
		if (!pFor || !L.nPath)
			return;
		msstringlist Params;
		Params.add(EntToString(pFor));
		Params.add("came_for");
		pMonster->CallScriptEvent("npcatk_settarget", &Params);
		L.NextTarget = Now + 0.5f;
		return;
	}
	if (!L.nPath || !strcmp(pMonster->GetFirstScriptVar("NPC_CANSEE_TARGET"), "1"))
		return;
	Vector Feet = pMonster->pev->origin;
	while (L.At < L.nPath)
	{
		Vector Off = s_Nodes[L.Path[L.At]].Origin - Vector(0, 0, 36) - Feet;
		if (Off.Length2D() > 48 || fabs(Off.z) > 72)
			break;
		L.At++;
	}
	if (L.At >= L.nPath)
		return; // at his own point: the script looks for him itself
	Vector To = s_Nodes[L.Path[L.At]].Origin - Vector(0, 0, 36);
	pMonster->SetScriptVar("NPC_LASTSEEN_POS", VecToString(To));
}

void MSLurk_Think()
{
	float Now = gpGlobals->time;
	if (s_Learn && Now >= s_NextLearn)
	{
		s_NextLearn = Now + LEARN_EVERY;
		Learn();
	}
	if (!s_nSpots)
		return;
	if (g_pfnMSMonsterDied != Died) // pickups.cpp sets its own as each map starts
	{
		s_pfnNextDied = g_pfnMSMonsterDied;
		g_pfnMSMonsterDied = Died;
	}
	if (Now >= s_NextGuide)
	{
		s_NextGuide = Now + 0.2f;
		for (int i = 0; i < LURK_MAX; i++)
			if (s_Live[i].pEdict)
				if (CMSMonster *pMonster = Living(s_Live[i]))
					Guide(s_Live[i], pMonster);
	}
	if (Now < s_NextThink)
		return;
	s_NextThink = Now + 1.0f;
	bool IsMatch = Match();
	int Cap = Most(), Alive = 0, Free = -1;
	for (int i = 0; i < LURK_MAX; i++)
	{
		lurker_t &L = s_Live[i];
		CMSMonster *pMonster = Living(L);
		if (pMonster)
		{
			bool Seen = InSight(pMonster->pev->origin, false), Near = Seen || (s_nLinks && L.nPath);
			for (int p = 1; p <= gpGlobals->maxClients && !Near && !s_nLinks; p++)
				if (CBasePlayer *pPlayer = Quarry(p))
					Near = (pPlayer->pev->origin - pMonster->pev->origin).Length() <= LURK_LEAVE;
			if (Seen && !L.Seen)
				Tell(1, "%s (#%d) is seen for the first time, %.0f s after it came", L.Name, pMonster->entindex(), Now - L.Born);
			L.Seen |= Seen;
			if (Near)
				L.LastCompany = Now;
			bool Buried = !strcmp(pMonster->GetFirstScriptVar("H9_BURIED"), "1"); // the Sand Reaper, waiting under the ground
			if (Seen || Buried || !s_nLinks || !strcmp(pMonster->GetFirstScriptVar("NPC_CANSEE_TARGET"), "1")) // with somebody: it is not stuck
			{
				L.Best = 1e9f;
				L.BestAt = Now;
			}
			if (L.Extra ? !Cap : Alive >= Cap)
				Goes(L, pMonster, Cap ? "more are alive than may be" : "there are to be none");
			else if (Now - L.LastCompany >= (IsMatch ? MATCH_ALONE : LURK_ALONE))
				Goes(L, pMonster, "nobody it can walk to");
			else if (Now - L.BestAt >= (IsMatch ? MATCH_STUCK : LURK_STUCK))
				Goes(L, pMonster, "it came no nearer to anybody");
			else
			{
				Alive += L.Extra ? 0 : 1;
				continue;
			}
		}
		L.pEdict = NULL;
		L.pMonster = NULL;
		if (Free < 0)
			Free = i;
	}
	if (s_Pack.Left > 0 && Cap)
	{
		if (Now > s_Pack.Until || s_Pack.Until > Now + PACK_FOR || s_Pack.Spot >= s_nNodes) // none beside it unseen, or another map's
			s_Pack.Left = 0;
		else if ((s_Pack.Whole || Alive < Cap) && Free >= 0)
		{
			if (ComeWithPack(s_Live[Free]))
			{
				s_Live[Free].Extra = s_Pack.Whole;
				s_Pack.Left--;
			}
			return;
		}
	}
	if (!Cap || Now < s_NextAt)
		return;
	if (Alive >= Cap || Free < 0 || (IsMatch && !AnyPerson())) // the wait starts again once there is room
		s_NextAt = Now + Wait();
	else
		s_NextAt = Now + (Come(s_Live[Free]) ? Wait() : IsMatch ? MATCH_RETRY : LURK_RETRY);
}

static void Cmd_Show()
{
	float Minutes = max(1.0f, gpGlobals->time - s_Since) / 60;
	SERVER_PRINT(UTIL_VarArgs("mutants (%s): at most %d, one every %.0f s on average: %d %s spots on %s, %d points with %d links, the next one due in %.0f s\n",
							  MSHost_Mode() == MSMODE_RP ? "roleplay" : WaveSurvival() ? "Wave Survival, the roleplay rates" : Match() ? "a match" : MSHost_ModeName(), Most(), Every(), s_nSpots,
							  s_Learn ? "learned" : "dark", STRING(gpGlobals->mapname), s_nNodes, s_nLinks, max(0.0f, s_NextAt - gpGlobals->time)));
	SERVER_PRINT(UTIL_VarArgs("  the strongest: %d kinds, from %s; msscript_mutants_strong %.0f percent of those that come\n", s_nStrong, s_StrongFrom, StrongShare()));
	SERVER_PRINT(UTIL_VarArgs("  in %.1f minutes: %d attempts, %d came (%.1f a minute), %d killed, %d went by themselves\n", Minutes, s_Tries, s_Came, s_Came / Minutes, s_Died, s_Went));
	for (int i = 0; i < LURK_MAX; i++)
		if (CMSMonster *pMonster = Living(s_Live[i]))
		{
			const lurker_t &L = s_Live[i];
			CBasePlayer *pFor = Quarry(L.For);
			SERVER_PRINT(UTIL_VarArgs("  #%d %s, hp %.0f, at %.0f %.0f %.0f, came at spot %d %.0f s ago for %s, %s\n", pMonster->entindex(), pMonster->DisplayName(), pMonster->pev->health,
									  pMonster->pev->origin.x, pMonster->pev->origin.y, pMonster->pev->origin.z, L.Spot + 1, gpGlobals->time - L.Born, pFor ? STRING(pFor->pev->netname) : "nobody",
									  L.Seen ? "seen" : "not seen yet"));
		}
}
static void Cmd_Now() { s_NextAt = 0; }
static void Cmd_Clear()
{
	int n = 0;
	for (int i = 0; i < LURK_MAX; i++)
	{
		if (CMSMonster *pMonster = Living(s_Live[i]))
		{
			UTIL_Remove(pMonster);
			n++;
		}
		s_Live[i].pEdict = NULL;
		s_Live[i].pMonster = NULL;
	}
	if (Match())
		s_NextAt = gpGlobals->time + Wait();
	Tell(1, "%d cleared", n);
}

void MSLurk_Register()
{
	CVAR_REGISTER(&s_Most);
	CVAR_REGISTER(&s_Every);
	CVAR_REGISTER(&s_MatchMost);
	CVAR_REGISTER(&s_MatchEvery);
	CVAR_REGISTER(&s_PerSpot);
	CVAR_REGISTER(&s_All);
	CVAR_REGISTER(&s_Not);
	CVAR_REGISTER(&s_Log);
	CVAR_REGISTER(&s_Strong);
	REG_SVR_COMMAND("msscript_mutants_show", Cmd_Show);
	REG_SVR_COMMAND("msscript_mutants_now", Cmd_Now);
	REG_SVR_COMMAND("msscript_mutants_clear", Cmd_Clear);
}

// What lurkers.h lends to others: the net, its walks and the persons' eyes, as the mutants use them
int MSLurk_Points() { return s_nNodes; }
Vector MSLurk_Point(int Node) { return Node >= 0 && Node < s_nNodes ? s_Nodes[Node].Origin : g_vecZero; }
int MSLurk_PointAt(const Vector &At) { return NodeAt(At); }
void MSLurk_WalksTo(int Node) { WalkTo(Node); }
float MSLurk_WalkOf(int Node) { return Node >= 0 && Node < s_nNodes ? s_Walk[Node] : 1e9f; }
bool MSLurk_Straight(const Vector &From, const Vector &To) { return Straight(From, To); }
bool MSLurk_InSight(const Vector &Feet, bool Back) { return InSight(Feet, Back); }
int MSLurk_Path(const Vector &From, const Vector &To, short *pPath, int Max, float &Walk)
{
	Walk = 1e9f;
	int Node = NodeAt(From), Goal = NodeAt(To);
	if (Node < 0 || Goal < 0)
		return 0;
	WalkTo(Goal);
	if (s_Walk[Node] >= LURK_WALK)
		return 0;
	Walk = s_Walk[Node];
	int n = 0;
	for (int At = Node; n < Max;)
	{
		pPath[n++] = (short)At;
		int Next = -1;
		float Far = s_Walk[At];
		for (int i = 0; i < s_Nodes[At].nLinks; i++)
			if (s_Walk[s_Nodes[At].Link[i]] < Far)
				Far = s_Walk[Next = s_Nodes[At].Link[i]];
		if (Next < 0)
			break;
		At = Next;
	}
	return n;
}
Vector MSLurk_WayPoint(const Vector &From, const Vector &To, const short *pPath, int nPath, int &AtPath)
{
	while (AtPath < nPath)
	{
		int Node = pPath[AtPath];
		if (Node < 0 || Node >= s_nNodes)
			break;
		Vector Off = s_Nodes[Node].Origin - From;
		if (Off.Length2D() > 48 || fabs(Off.z) > 72)
			return s_Nodes[Node].Origin;
		AtPath++;
	}
	return To;
}
// MSLurk_LongPath's points: each one's walks from every point of the net (s_Walk as WalkTo left them), as the net was then
struct lurkfield_t
{
	int Goal; // -1: none
	int Nodes, Links; // the net it was worked out on: one that has grown since is worked out again, after LURK_FIELD_OLD seconds
	float Used, Made;
	float Walk[LURK_NODES];
};
static lurkfield_t *s_Fields; // LURK_FIELDS of them, made on the first use
static float s_FieldAt = -1; // when the last one was worked out: one a frame
static void ForgetFields()
{
	for (int i = 0; s_Fields && i < LURK_FIELDS; i++)
		s_Fields[i].Goal = -1;
	s_FieldAt = -1;
}
// The point for a body or an order that is off the net (NodeAt has none): of the six nearest within LURK_OFF, height counted twice, the first
// that can be walked to straight, else the nearest
#define LURK_OFF 1500.0f
static int NodeNear(const Vector &At)
{
	int Node = NodeAt(At);
	if (Node >= 0)
		return Node;
	int Best[6] = {-1, -1, -1, -1, -1, -1};
	float Far[6] = {LURK_OFF, LURK_OFF, LURK_OFF, LURK_OFF, LURK_OFF, LURK_OFF};
	for (int i = 0; i < s_nNodes; i++)
	{
		Vector D = s_Nodes[i].Origin - At;
		if (fabs(D.x) >= Far[5] || fabs(D.y) >= Far[5])
			continue;
		float Dist = D.Length2D() + 2 * fabs(D.z);
		for (int k = 0; k < 6; k++)
			if (Dist < Far[k])
			{
				for (int m = 5; m > k; m--)
				{
					Far[m] = Far[m - 1];
					Best[m] = Best[m - 1];
				}
				Far[k] = Dist;
				Best[k] = i;
				break;
			}
	}
	for (int k = 0; k < 6; k++)
		if (Best[k] >= 0 && Straight(At, s_Nodes[Best[k]].Origin))
			return Best[k];
	return Best[0];
}
float MSLurk_LongWalk() { return MSHost_Strategy() ? LURK_WALK_ST : LURK_WALK; }
int MSLurk_LongPath(const Vector &From, const Vector &To, short *pPath, int Max, float &Walk)
{
	Walk = 1e9f;
	int Node = NodeNear(From), Goal = NodeNear(To);
	if (Node < 0 || Goal < 0)
		return 0;
	if (!s_Fields)
	{
		s_Fields = new lurkfield_t[LURK_FIELDS];
		for (int i = 0; i < LURK_FIELDS; i++)
			s_Fields[i].Goal = -1;
	}
	lurkfield_t *pF = NULL, *pOld = &s_Fields[0];
	for (int i = 0; i < LURK_FIELDS && !pF; i++)
	{
		lurkfield_t &F = s_Fields[i];
		if (F.Goal == Goal && ((F.Nodes == s_nNodes && F.Links == s_nLinks) || (Node < F.Nodes && F.Nodes <= s_nNodes && gpGlobals->time >= F.Made && gpGlobals->time < F.Made + LURK_FIELD_OLD)))
			pF = &F;
		else if (F.Goal < 0 || F.Used < pOld->Used)
			pOld = &F;
	}
	if (!pF)
	{
		if (s_FieldAt == gpGlobals->time)
			return -1; // one was worked out in this frame: ask again in the next
		s_FieldAt = gpGlobals->time;
		WalkTo(Goal, MSLurk_LongWalk());
		pF = pOld;
		pF->Goal = Goal;
		pF->Nodes = s_nNodes;
		pF->Links = s_nLinks;
		pF->Made = gpGlobals->time;
		memcpy(pF->Walk, s_Walk, s_nNodes * sizeof(float));
	}
	pF->Used = gpGlobals->time;
	if (pF->Walk[Node] >= MSLurk_LongWalk())
		return 0;
	Walk = pF->Walk[Node];
	int n = 0;
	for (int At = Node; n < Max;)
	{
		pPath[n++] = (short)At;
		int Next = -1;
		float Far = pF->Walk[At];
		for (int i = 0; i < s_Nodes[At].nLinks; i++)
			if (s_Nodes[At].Link[i] < pF->Nodes && pF->Walk[s_Nodes[At].Link[i]] < Far) // a point learnt since has no walk in it
				Far = pF->Walk[Next = s_Nodes[At].Link[i]];
		if (Next < 0)
			break;
		At = Next;
	}
	return n;
}
void MSLurk_LearnAlso()
{
	if (s_Learn || s_File || gpGlobals->time < s_NextAlso)
		return;
	s_NextAlso = gpGlobals->time + LEARN_EVERY;
	Learn();
}
