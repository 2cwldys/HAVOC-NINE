// The share of a hit the legs take (h9_leghit_calc.h).
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include "../h9_leghit_calc.h"

static int s_checks, s_wrong;
static void Is(const char* what, float got, float want)
{
	s_checks++;
	if (std::fabs(got - want) > 0.001f)
	{
		s_wrong++;
		printf("WRONG %s: %.2f, not %.2f\n", what, got, want);
	}
}

int main()
{
	const int frag = (1 << 6) | (1 << 12), bullet = 1 << 1, ts = 0x8000000, pellet = 0x2000000 | (1 << 1), club = 1 << 7;
	Is("a frag's 110 on a Strategy map", 110 * h9leg::Share(frag, true, 1.0f), 110);
	Is("a tank shell's 200", 200 * h9leg::Share(frag, true, 1.0f), 200);
	Is("TS's rule back by the cvar", 110 * h9leg::Share(frag, true, 0.5f), 55);
	Is("another map keeps TS's", 110 * h9leg::Share(frag, false, 1.0f), 55);
	for (float cvar : {0.0f, 0.5f, 1.0f})
	{
		Is("a bullet", h9leg::Share(bullet, true, cvar), 0.5f);
		Is("TS's bullet bit", h9leg::Share(ts, true, cvar), 0.5f);
		Is("a pellet", h9leg::Share(pellet, true, cvar), 0.5f);
		Is("a blow", h9leg::Share(club, true, cvar), 0.5f);
		Is("a round that bursts is a round", h9leg::Share(frag | bullet, true, cvar), 0.5f);
	}
	Is("never more than the blast", h9leg::Share(frag, true, 3.0f), 1);
	Is("never less than nothing", h9leg::Share(frag, true, -1.0f), 0);
	printf("%d checks, %d wrong\n", s_checks, s_wrong);
	return s_wrong ? 1 : 0;
}
