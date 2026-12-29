// How far a round goes on a Strategy map (common/h9_reach.h), without the engine.
#include "../../common/h9_reach.h"

#include <stdio.h>

using namespace h9reach;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}

int main()
{
	for (int c = -1; c < 40; c++)
	{
		Expect(Of(c, kTable, false) == kTable && Through(c, false) == kThrough, "off, or on another map: TS's own");
		Expect(Of(c, kTable, true) >= kTable && Through(c, true) >= kThrough, "never shorter than TS's");
		Expect(Of(c, kTable, true) <= kSniper, "nothing outreaches the sniper rifles");
		Expect(Of(c, 50000, true) == 50000, "a table that says more is believed");
	}
	Expect(Of(8, kTable, true) == kSniper && Through(8, true) == kSniper, "the sniper rifles reach farthest, through a thing too");
	Expect(Of(4, kTable, true) == kRifle && Of(6, kTable, true) == kRifle && Of(13, kTable, true) == kRifle, "rifles and machine guns");
	Expect(Of(1, kTable, true) == kTable && Of(3, kTable, true) == kTable, "a sidearm and a shotgun as they were");
	printf("reach_test: %d checks, %d bad\n", s_checks, s_bad);
	return s_bad != 0;
}
