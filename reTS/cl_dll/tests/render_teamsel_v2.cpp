// The team select window (h9_teamsel_v2.h) drawn by its own painter over a CPU stand-in for TriAPI (cmdui_raster.h), and its rules checked: which
// side is full, which one auto-assign takes, which key is what, what a click lands on.
//   render_teamsel_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H] [game folder] [more models]
// With a game folder (H9XASH/ts) the cards have their soldiers and emblems (h9_teamsel_pics.h) and three and four sides are drawn too; "more
// models" is a second place for <name>/<name>.mdl. The ready soldier pictures of gfx/vgui/h9_sides are made by
//   render_teamsel_v2 -soldier <game folder> <more models|-> <model> <rifle: 1 of sides 1 and 3, 0 of 2 and 4> <out.tga>
#include "cmdui_raster.h"
#include "../h9_teamsel_v2.h"
#include "../h9_teamsel_pics.h"

#include <stdlib.h>
#include <string>

using namespace h9teamsel;

static int s_failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)

static std::string s_game, s_more;
static bool ReadGame(const char* path, std::vector<uint8_t>& out)
{
	std::string p = s_game + "/" + path;
	FILE* f = fopen(p.c_str(), "rb");
	if (!f && !s_more.empty() && 0 == strncmp(path, "models/player/", 14))
		f = fopen((s_more + "/" + (path + 14)).c_str(), "rb");
	if (!f)
		return false;
	fseek(f, 0, SEEK_END);
	out.resize((size_t)ftell(f));
	fseek(f, 0, SEEK_SET);
	const size_t got = fread(out.data(), 1, out.size(), f);
	fclose(f);
	return got == out.size() && got > 0;
}
// 32-bit, run-length coded, top row first
static bool WriteTga(const char* file, int w, int h, const std::vector<uint8_t>& rgba)
{
	std::vector<uint8_t> o = {0, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, (uint8_t)w, (uint8_t)(w >> 8), (uint8_t)h, (uint8_t)(h >> 8), 32, 0x28};
	const uint32_t* px = (const uint32_t*)rgba.data();
	auto put = [&](uint32_t v) {
		const uint8_t* c = (const uint8_t*)&v;
		o.push_back(c[2]), o.push_back(c[1]), o.push_back(c[0]), o.push_back(c[3]);
	};
	for (int y = 0; y < h; y++, px += w)
		for (int x = 0; x < w;)
		{
			int n = 1;
			while (x + n < w && n < 128 && px[x + n] == px[x])
				n++;
			if (n > 1)
			{
				o.push_back((uint8_t)(0x80 | (n - 1))), put(px[x]);
				x += n;
				continue;
			}
			while (x + n < w && n < 128 && (x + n + 1 >= w || px[x + n] != px[x + n + 1]))
				n++;
			o.push_back((uint8_t)(n - 1));
			for (int i = 0; i < n; i++)
				put(px[x + i]);
			x += n;
		}
	FILE* f = fopen(file, "wb");
	const bool ok = f && fwrite(o.data(), 1, o.size(), f) == o.size();
	if (f)
		fclose(f);
	return ok;
}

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
	CHECK(KeyOf(PICK_SPECTATE, 2) == 3 && KeyOf(PICK_AUTO, 2) == 4 && PickOf(3, 2) == PICK_SPECTATE && PickOf(4, 2) == PICK_AUTO && PickOf(5, 2) == PICK_NONE);
	// four sides: against the smallest of the others
	Model q;
	q.sides = 4, q.gap = 1;
	const int n[5] = {0, 9, 11, 9, 10};
	for (int s = 1; s <= 4; s++)
		q.side[s].players = n[s], q.side[s].humans = 5;
	CHECK(FullBy(q, 1) == 0 && FullBy(q, 2) == 2 && FullBy(q, 3) == 0 && FullBy(q, 4) == 1);
	CHECK(AutoSide(q, 0) == 1 && AutoSide(q, 1) == 3 && AutoSide(q, 2) == 1);
	q.side[3].humans = 4;
	CHECK(AutoSide(q, 0) == 3 && AutoSide(q, 1) == 3);
	q.own = 4; // without him his own is as small as the smallest, with as few people
	CHECK(FullBy(q, 4) == 0 && AutoSide(q, 4) == 3 && AutoSide(q, 5) == 4);
	q.own = 0, q.sides = 3;
	CHECK(FullBy(q, 4) == 0 && PickOf(4, 3) == PICK_NONE && PickOf(3, 3) == PICK_THREE && PickOf(5, 3) == PICK_SPECTATE && PickOf(6, 4) == PICK_AUTO && PickOf(10, 4) == PICK_CLOSE);
	CHECK(KeyOf(PICK_SPECTATE, 4) == 5 && KeyOf(PICK_AUTO, 3) == 6 && KeyOf(PICK_FOUR, 4) == 4 && KeyOf(PICK_CLOSE, 4) == 10);
}

static void Look(Model& m, int s, const char* model, const char* emblem, const char* picture)
{
	Side& d = m.side[s];
	snprintf(d.model, sizeof(d.model), "%s", model), snprintf(d.emblem, sizeof(d.emblem), "%s", emblem), snprintf(d.picture, sizeof(d.picture), "%s", picture);
}

// The tall cards: two sides, three, four, four with names, tags, colours and models of a server's own (sides 3 and 4), and pictures that are missing.
static void WithPictures(const char* fonts, const std::string& out, const char* back, int W, int H)
{
	static const char* const name[] = {"teamsel_2", "teamsel_3", "teamsel_4", "teamsel_own", "teamsel_missing", "teamsel_none"};
	for (int shot = 0; shot < 6; shot++)
	{
		RasterGfx g(W, H, fonts);
		if (back && back[0] != '-')
			g.LoadPpm(back);
		cmdui::Ui ui(g);
		SidePics pics(ReadGame);
		cmdui::SideCols().Reset();
		Model m;
		snprintf(m.sub, sizeof(m.sub), "STRATEGY  /  RUSTWATER");
		snprintf(m.foot, sizeof(m.foot), "You can change side until the match starts.  .team opens this again.");
		m.gap = 1, m.sides = shot == 0 || shot >= 4 ? 2 : (shot == 1 ? 3 : 4);
		Fill(m, 1, "MSR", "Middle Sea Republic", 9, 4, "Hale", {"Hale", "Ortega", "Lindqvist", "Falk"});
		Fill(m, 2, "INS", "Insurrectionists", shot == 2 ? 9 : 11, 5, "Voss", {"Voss", "Kane", "Reyes", "Mori", "Pike"});
		Fill(m, 3, "HEL", "Helion Syndicate", 9, 3, "Sato", {"Sato", "Brandt", "Ivers"});
		Fill(m, 4, "VRD", "Verdant Front", 9, 2, "", {"Wren", "Calder"});
		for (int s = 1; s <= m.sides; s++)
			pics.ByTag(m.side[s].tag, m.side[s].model, sizeof(m.side[s].model), m.side[s].emblem, sizeof(m.side[s].emblem));
		m.hover = (Pick)(shot == 3 ? 4 : m.sides == 2 ? 1 : m.sides);
		if (shot == 3)
		{
			snprintf(m.side[3].tag, 24, "WWMO"), snprintf(m.side[3].name, 48, "Wanderers of Memory Moor");
			snprintf(m.side[4].tag, 24, "GDN"), snprintf(m.side[4].name, 48, "Guardians of New Arcadia");
			Look(m, 3, "surpstalker2", "hel", "");
			Look(m, 4, "DGF_Mercenary02_v2", "", "");
			cmdui::SideCols().Set(3, {255, 120, 220}), cmdui::SideCols().Set(4, {20, 60, 90});
		}
		else if (shot == 4)
			Look(m, 1, "no_such_model", "msr", "no_such_picture"), Look(m, 2, "../../x", "", "");
		else if (shot == 5)
			Look(m, 1, "no_such_model", "", ""), Look(m, 2, "", "", "");
		int made = 0;
		bool tall = false;
		do // as the game does it: a picture a frame, the window up all the while
		{
			ui.Begin(FitScale(W, H, 1.0f, m.sides, true));
			tall = WantsTall(ui, m, &pics);
			if (!tall)
				ui.Begin(FitScale(W, H, 1.0f, m.sides, false));
			made++;
		} while (pics.Pump(ui) && made < 50);
		CHECK(made == (shot == 5 ? 2 : shot == 4 ? 4 : shot == 3 ? 8 : m.sides * 2 + 1));
		CHECK(tall == (shot != 5));
		const Layout L = Build(ui, m.sides, tall);
		for (int s = 1; s <= m.sides; s++)
			CHECK(L.At(L.card[s].x + 5, L.card[s].y + 50) == s && L.card[s].x >= 0 && L.card[s].x + L.card[s].w <= W);
		CHECK(L.card[1].y >= 0 && L.close.y + L.close.h <= H && L.At(L.spectate.x + 2, L.spectate.y + 2) == PICK_SPECTATE);
		Painter(ui, &pics).Draw(m);
		char size[32];
		snprintf(size, sizeof(size), "_%dx%d.ppm", W, H);
		g.SavePpm((out + "/" + name[shot] + size).c_str());
	}
	cmdui::SideCols().Reset();
}

int main(int argc, char** argv)
{
	if (argc == 7 && 0 == strcmp(argv[1], "-soldier"))
	{
		s_game = argv[2], s_more = argv[3][0] == '-' ? "" : argv[3];
		const int h = 360, w = (int)(h * SOLDIER_W / SOLDIER_H + 0.5f);
		std::vector<uint8_t> rgba;
		const bool ok = SidePics::DrawModel(ReadGame, argv[4], atoi(argv[5]), w, h, rgba) && WriteTga(argv[6], w, h, rgba);
		printf("%s %s\n", argv[4], ok ? "written" : "FAILED");
		return ok ? 0 : 1;
	}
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
	if (argc > 6)
	{
		s_game = argv[6], s_more = argc > 7 ? argv[7] : "";
		WithPictures(argv[1], argv[2], argv[3], W, H);
	}
	printf("%s\n", s_failed ? "FAILED" : "render_teamsel_v2: ok");
	return s_failed ? 1 : 0;
}
