// How long a Strategy soldier needs to kill a person, skill by skill: MSGuard_AimPercent (guards_calc.h) played out burst by burst as
// soldier.script fires them (SHOT_FREQ, SHOT_GAP, the weapon's rounds). Run by soldier_aim.mjs.
#include "../src/plugin/guards_calc.h"
#include <random>
#include <vector>
#include <algorithm>

static int s_Bad;
static void Check(bool Ok, const char *pszWhat)
{
	if (!Ok)
		printf("FAIL %s\n", pszWhat);
	s_Bad += !Ok;
}

static std::mt19937 s_Rand(9);
static float Rnd(float a, float b) { return a + (b - a) * (float)(s_Rand() / 4294967296.0); }

// The seconds until nMen soldiers with an AK-47 have taken 100 health: the middle of 2000 fights. All see him at once
static float Kill(int Skill, int nMen, float Dist, float Speed, bool Air)
{
	msguardaim_t A = MSGuard_AimSkill(Skill);
	std::vector<float> All;
	for (int t = 0; t < 2000; t++)
	{
		std::vector<std::pair<float, float>> Hits; // when, how much
		for (int m = 0; m < nMen; m++)
			for (float b = Rnd(A.ReactMin, A.ReactMax) + Rnd(0, 0.3f); b < 200; b += 1.6f)
				for (int r = 0; r < 3; r++)
					if (Rnd(0, 100) <= MSGuard_AimPercent(A, Dist, Speed, Air, false, b, m))
						Hits.push_back({b + r * 0.12f, 14 * A.Damage});
		std::sort(Hits.begin(), Hits.end());
		float Hp = 100, At = 200;
		for (auto &h : Hits)
			if ((Hp -= h.second) <= 0)
			{
				At = h.first;
				break;
			}
		All.push_back(At);
	}
	std::nth_element(All.begin(), All.begin() + 1000, All.end());
	return All[1000];
}

int main()
{
	MSGuard_SelfTest(Check);
	printf("seconds to kill (AK-47, 100 health, no armour; the middle of 2000 fights)\n");
	printf("%-26s %8s %8s %8s\n", "", "skill 3", "skill 2", "skill 1");
	struct
	{
		const char *pszWhat;
		int nMen;
		float Dist, Speed;
	} Row[] = {{"1 soldier, 250, stands", 1, 250, 0}, {"1 soldier, 800, stands", 1, 800, 0}, {"1 soldier, 800, runs", 1, 800, 300}, {"1 soldier, 1400, stands", 1, 1400, 0},
			   {"6 soldiers, 800, stands", 6, 800, 0}, {"6 soldiers, 800, runs", 6, 800, 300}, {"8 soldiers, 400, stands", 8, 400, 0}};
	for (auto &R : Row)
	{
		float T[4];
		for (int s = 1; s <= 3; s++)
			T[s] = Kill(s, R.nMen, R.Dist, R.Speed, false);
		printf("%-26s %8.1f %8.1f %8.1f\n", R.pszWhat, T[3], T[2], T[1]);
		Check(T[1] > T[2] && T[2] > T[3], R.pszWhat);
	}
	Check(Kill(1, 1, 800, 300, false) > Kill(1, 1, 800, 0, false) * 1.3f, "a runner lives clearly longer");
	if (s_Bad)
		printf("%d failed\n", s_Bad);
	else
		printf("PASS the soldiers' aim\n");
	return s_Bad != 0;
}
