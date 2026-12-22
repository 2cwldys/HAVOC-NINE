// The scoreboard (h9_board_v2.h) drawn by its own painter over a CPU stand-in for TriAPI (cmdui_raster.h), and its layout checked for every split of
// up to 128 players at the usual screens: every player has a row or can be scrolled to, and nothing leaves the slab.
//   cl /std:c++17 /EHsc /I.. render_board_v2.cpp ..\h9_cmdui.cpp && render_board_v2.exe <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_board_v2.h"

#include <stdlib.h>
#include <set>
#include <string>

using namespace h9board;

static int s_failed = 0;
#define CHECK(x) \
	do \
	{ \
		if (!(x) && s_failed++ < 20) \
			printf("FAILED line %d: %s\n", __LINE__, #x); \
	} while (0)

static void Fill(Side& d, int team, int n, int bots, int first, int me, bool commander)
{
	static const char* const who[16] = {"Voss", "Ortega", "Hale", "Kane", "Reyes", "Mori", "Lindqvist", "Osei", "Falk", "Brandt the Unbreakable Warlord", "Ivers", "Nadir", "Pike_77", "Soto [9th]",
		"Wren", "Calder"};
	d.team = team, d.zones = team == 1 ? 3 : 4;
	snprintf(d.tag, sizeof(d.tag), "%s", team == 1 ? "MSR" : "INS");
	snprintf(d.name, sizeof(d.name), "%s", team == 1 ? "Middle Sea Republic" : "Insurgents");
	for (int i = 0; i < n; i++)
	{
		Row r;
		const int h = (i * 7919 + team * 104729) & 0x7fffffff;
		r.slot = first + i, r.bot = i % 4 == 3 && bots-- > 0;
		if (r.bot)
			snprintf(r.name, sizeof(r.name), "Enforcer %d", i);
		else
			snprintf(r.name, sizeof(r.name), "%s", who[h % 16]);
		r.score = 230 - i * 3 > 0 ? 230 - i * 3 : 0, r.kills = h % 19, r.deaths = h % 16, r.assists = h % 12, r.ping = 18 + h % 160;
		r.cls = 1 + h % 8, r.level = r.bot || h % 5 == 0 ? -1 : h % 100, r.link = r.bot ? 0 : 1 + h % 2;
		r.me = i == me, r.dead = h % 6 == 1 && !r.me, r.commander = commander && i == 0, r.talking = i == 4, r.killer = team == 2 && i == 2, r.muted = i == 6;
		if (r.me)
			snprintf(r.name, sizeof(r.name), "H9Capture");
		if (r.dead)
			snprintf(r.tag, sizeof(r.tag), "DEAD"), r.tagKind = TAG_DEAD;
		else if (h % 9 == 0)
			snprintf(r.tag, sizeof(r.tag), "3K"), r.tagKind = TAG_GOOD;
		d.rows.push_back(r);
	}
}

static void Layouts(const char* fonts)
{
	const int size[][2] = {{1920, 1080}, {1280, 720}, {2560, 1440}, {3840, 2160}, {1024, 768}, {1366, 768}, {1600, 900}};
	for (const auto& z : size)
	{
		RasterGfx g(z[0], z[1], fonts);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		for (int total = 0; total <= 128; total += 8)
			for (int a = 0; a <= total; a += 4)
			{
				Model m;
				m.side[0].rows.resize(a), m.side[1].rows.resize(total - a);
				const Layout L = Build(ui, m, ui.S(90));
				CHECK(L.y0 + L.rowsShown * L.rowH <= L.foot && L.rowH >= 18);
				CHECK((L.cols[0] + L.cols[1]) * L.colW < L.W);
				for (int s = 0; s < 2; s++)
				{
					CHECK(L.cols[s] * L.perCol[s] >= (int)m.side[s].rows.size()); // a place for each
					CHECK(L.perCol[s] <= L.rowsShown + L.scrollMax);              // and it can be reached
				}
				if (z[0] == 1920 && a == total - a)
					CHECK(L.scrollMax == 0); // the design's promise: 64 a side at 1080p with nothing hidden
			}
	}
}

// what the painter shows, row for row, at every scroll position
static void Shown(const char* fonts, int na, int nb, int W, int H)
{
	RasterGfx g(W, H, fonts);
	cmdui::Ui ui(g);
	ui.Begin(1.0f);
	Model m;
	Fill(m.side[0], 1, na, na / 4, 1, na - 1, true);
	Fill(m.side[1], 2, nb, nb / 4, 1 + na, -1, true);
	const Layout L = Build(ui, m, ui.S(90));
	std::vector<Hit> hits;
	std::set<int> all;
	for (int at = 0; at <= L.scrollMax; at++)
	{
		m.scroll = (float)at;
		Painter(ui, nullptr, nullptr, &hits).Draw(m, L);
		std::set<int> now;
		for (const Hit& h : hits)
		{
			CHECK(now.insert(h.slot).second); // never twice at once
			all.insert(h.slot);
		}
		CHECK(now.count(na) == 1); // his own row, always
	}
	CHECK((int)all.size() == na + nb);
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "render_board_v2 <fonts> <out folder> [backdrop.ppm|-] [W H]\n");
		return 2;
	}
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	if (argc <= 5)
	{
		Layouts(argv[1]);
		Shown(argv[1], 64, 64, 1920, 1080);
		Shown(argv[1], 92, 36, 1920, 1080);
		Shown(argv[1], 64, 64, 1280, 720);
		Shown(argv[1], 127, 1, 1024, 768);
	}
	const int split[5][2] = {{10, 9}, {32, 32}, {64, 64}, {80, 20}, {92, 36}};
	for (const auto& s : split)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		Model m;
		Fill(m.side[0], 1, s[0], s[0] / 4, 1, s[0] * 2 / 3, true);
		Fill(m.side[1], 2, s[1], s[1] / 4, 1 + s[0], -1, true);
		snprintf(m.where, sizeof(m.where), "HAVOC 9 Strategy  /  h9_st_rustwater  /  %d of 128", s[0] + s[1]);
		snprintf(m.spectators, sizeof(m.spectators), "Lindqvist, Osei, Tamsin");
		m.numSpectators = 3;
		const Layout L = Build(ui, m, ui.S(90));
		std::vector<Hit> hits;
		Painter(ui, nullptr, nullptr, &hits).Draw(m, L);
		printf("%d v %d at %dx%d: %d + %d columns of %.0f px, %d rows of %.0f px, scrolls %d, %d rows drawn\n", s[0], s[1], W, H, L.cols[0], L.cols[1], L.colW, L.rowsShown, L.rowH, L.scrollMax,
			(int)hits.size());
		char name[64];
		snprintf(name, sizeof(name), "/board_%d_%d_%dx%d.ppm", s[0], s[1], W, H);
		g.SavePpm((std::string(argv[2]) + name).c_str());
	}
	printf("%s\n", s_failed ? "render_board_v2: FAILED" : "render_board_v2: ok");
	return s_failed ? 1 : 0;
}
