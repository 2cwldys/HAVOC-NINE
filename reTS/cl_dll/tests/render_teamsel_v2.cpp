// The team select window (h9_teamsel_v2.h) drawn by its own painter over a CPU stand-in for TriAPI (cmdui_raster.h), and its rules checked: which
// side is full, which one auto-assign takes, what a click lands on.
//   cl /std:c++17 /EHsc /I.. render_teamsel_v2.cpp ..\h9_cmdui.cpp && render_teamsel_v2.exe <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_teamsel_v2.h"

#include <stdlib.h>
#include <string>

using namespace h9teamsel;

static int s_failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)

static void Fill(Model& m, int s, const char* tag, const char* name, int players, int humans, const char* cmd, std::initializer_list<const char*> names)
{
	Side& d = m.side[s];
	snprintf(d.tag, sizeof(d.tag), "%s", tag);
	snprintf(d.name, sizeof(d.name), "%s", name);
	snprintf(d.commander, sizeof(d.commander), "%s", cmd);
	d.players = players, d.humans = humans, d.extra = 3, d.haveCommander = true;
	for (const char* n : names)
		if (d.numNames < NAMES)
			snprintf(d.names[d.numNames++], NAME_LEN, "%s", n);
}

static void Rules()
{
	Model m;
	m.side[1].players = 8, m.side[2].players = 10, m.gap = 1;
	CHECK(FullBy(m, 1) == 0 && FullBy(m, 2) == 2);
	CHECK(AutoSide(m, false) == 1 && AutoSide(m, true) == 1);
	m.side[1].players = 10; // level: either takes one more
	CHECK(FullBy(m, 1) == 0 && FullBy(m, 2) == 0);
	m.side[1].humans = 4, m.side[2].humans = 2;
	CHECK(AutoSide(m, false) == 2 && AutoSide(m, true) == 2); // as large: the one with fewer people
	m.side[2].humans = 4;
	CHECK(AutoSide(m, false) == 1 && AutoSide(m, true) == 2);
	m.side[1].players = 11; // one more is as far as it goes
	CHECK(FullBy(m, 1) == 1 && FullBy(m, 2) == 0);
	m.own = 1; // he is that one more: without him they are level, and he may stay or go
	CHECK(FullBy(m, 1) == 0 && FullBy(m, 2) == 0);
	m.own = 0, m.gap = -1;
	CHECK(FullBy(m, 1) == 0); // no rule
	m.gap = 0, m.side[1].players = 10;
	CHECK(FullBy(m, 1) == 1 && FullBy(m, 2) == 1);
}

int main(int argc, char** argv)
{
	Rules();
	if (argc < 3)
	{
		printf("%s\n", s_failed ? "FAILED" : "rules ok");
		return s_failed ? 1 : 0;
	}
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	for (int shot = 0; shot < 3; shot++)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(FitScale(W, H, 1.0f));
		Model m;
		snprintf(m.sub, sizeof(m.sub), "STRATEGY  /  RUSTWATER");
		snprintf(m.foot, sizeof(m.foot), "You can change side until the match starts.  .team opens this again.");
		m.gap = 1;
		if (shot == 0)
		{
			Fill(m, 1, "MSR", "Middle Sea Republic", 8, 2, "", {"Hale", "Ortega"});
			Fill(m, 2, "INS", "Insurgents", 10, 4, "Voss", {"Voss", "Kane", "Reyes", "Mori"});
			m.hover = PICK_ONE;
		}
		else if (shot == 1)
		{
			Fill(m, 1, "MSR", "Middle Sea Republic", 62, 48, "", {"Hale", "Ortega", "Lindqvist", "Falk", "Brandt", "Sato"});
			Fill(m, 2, "INS", "Insurgents", 64, 51, "Voss", {"Voss", "Kane", "Reyes", "Mori", "A very long player name indeed", "Pike"});
			m.hover = PICK_AUTO;
		}
		else
		{
			Fill(m, 1, "MSR", "Middle Sea Republic", 0, 0, "", {});
			Fill(m, 2, "INS", "Insurgents", 1, 0, "", {});
		}
		const Layout L = Build(ui);
		CHECK(L.At(L.card[1].x + 5, L.card[1].y + 50) == PICK_ONE && L.At(L.card[2].x + 5, L.card[2].y + 50) == PICK_TWO);
		CHECK(L.At(L.autoPick.x + 2, L.autoPick.y + 2) == PICK_AUTO && L.At(L.close.x + 2, L.close.y + 2) == PICK_CLOSE && L.At(1, 1) == PICK_NONE);
		CHECK(L.card[1].x >= 0 && L.close.x + L.close.w <= W && L.close.y + L.close.h <= H);
		Painter(ui).Draw(m);
		static const char* const name[3] = {"teamsel", "teamsel_64", "teamsel_empty"};
		char size[32];
		snprintf(size, sizeof(size), "_%dx%d.ppm", W, H);
		g.SavePpm((std::string(argv[2]) + "/" + name[shot] + size).c_str());
	}
	printf("%s\n", s_failed ? "FAILED" : "render_teamsel_v2: ok");
	return s_failed ? 1 : 0;
}
