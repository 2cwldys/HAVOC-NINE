// The order of a map change against CBotMapGate (bot_mapgate.h). cl /std:c++17 /EHsc /I ..\src test_bot_mapgate.cpp
#include "bot_mapgate.h"
#include <cstdio>
static int n, bad;
static void is(bool ok, const char* what) { n++; if (!ok) { bad++; std::printf("FAILED: %s\n", what); } }
int main()
{
	CBotMapGate g;
	std::string s;
	is(!g.Ask("a\n"), "server.cfg before the first map: kept");
	is(!g.Next(s), "nothing runs before the map is up");
	g.MapUp();
	is(g.Next(s) && s == "a\n", "the first map runs: it joins");
	is(!g.Next(s), "once only");
	is(g.Ask("b\n") && g.Kept() == 0, "in play: at once");
	// changelevel: ServerDeactivate, worldspawn (the rules deleted, game.cfg and the waiting commands run), ServerActivate
	g.MapDown();
	is(!g.Ask("c\n"), "after ServerDeactivate: kept");
	g.MapDown();
	is(!g.Ask("d\n") && !g.Next(s), "inside worldspawn: kept, nothing runs");
	g.MapUp();
	is(g.Next(s) && s == "c\n", "in their order, first");
	is(g.Next(s) && s == "d\n", "in their order, second");
	g.MapDown();
	for (int i = 0; i < 100; i++) is(!g.Ask("e\n"), "a flood is kept or dropped, never run");
	is(g.Kept() == CBotMapGate::MOST, "no more than MOST kept");
	std::printf("%d checks, %d failed\n", n, bad);
	return bad != 0;
}
