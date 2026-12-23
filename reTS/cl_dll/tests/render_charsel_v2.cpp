// The character screen in its new look (h9_charsel_v2.h), drawn by the game's own painter over a CPU stand-in for TriAPI (cmdui_raster.h): the
// room, then the figures (pictures of the player models, <figures>\<model>.fig: width, height, RGBA) where the layout stands them, then the
// words and buttons. It checks as well that everything is on the screen, apart, and hit where it is drawn.
//   cl /std:c++17 /EHsc /I.. render_charsel_v2.cpp ..\h9_cmdui.cpp && render_charsel_v2.exe <fonts folder> <out folder> [figures folder]
#include "cmdui_raster.h"
#include "../h9_charsel_v2.h"

#include <map>
#include <string>
#include <vector>

using namespace mscharsel;

struct Picture
{
	int w = 0, h = 0;
	std::vector<uint8_t> px;
};
static std::string s_figs;
static const Picture& Fig(const char* model)
{
	static std::map<std::string, Picture> all;
	Picture& p = all[model];
	if (!p.w && !s_figs.empty())
		if (FILE* f = fopen((s_figs + "/" + model + ".fig").c_str(), "rb"))
		{
			int d[2];
			if (fread(d, 4, 2, f) == 2)
			{
				p.px.resize((size_t)d[0] * d[1] * 4);
				if (fread(p.px.data(), 1, p.px.size(), f) == p.px.size())
					p.w = d[0], p.h = d[1];
			}
			fclose(f);
		}
	return p;
}
// mode 0 as it is, 1 dark (in play elsewhere), 2 an empty slot's pale violet
static void DrawFigure(RasterGfx& g, const char* model, const Rect& r, int mode)
{
	const Picture& p = Fig(model);
	if (!p.w)
		return;
	const int tex = g.Upload(model, p.w, p.h, p.px.data());
	const float h = (float)r.h, w = h * p.w / p.h, x = r.x + r.w * 0.5f - w * 0.5f, y = (float)r.y;
	const uint8_t c = mode == 1 ? 86 : 255;
	const cmdui::Rgb k = mode == 2 ? cmdui::Rgb{120, 70, 190} : cmdui::Rgb{c, c, c};
	const uint8_t a = mode == 2 ? 110 : 255;
	const cmdui::Vtx v[6] = {{x, y, 0, 0, k.r, k.g, k.b, a}, {x + w, y, 1, 0, k.r, k.g, k.b, a}, {x + w, y + h, 1, 1, k.r, k.g, k.b, a}, {x, y, 0, 0, k.r, k.g, k.b, a},
		{x + w, y + h, 1, 1, k.r, k.g, k.b, a}, {x, y + h, 0, 1, k.r, k.g, k.b, a}};
	g.Tris(tex, v, 6, mode == 2);
}

static void Slot(Model& m, int i, const char* name, const char* role, const char* where, const char* model, int flags, int state = 1)
{
	SlotInfo& s = m.slots[i];
	s.state = state, s.flags = flags;
	snprintf(s.name, sizeof(s.name), "%s", name);
	snprintf(s.title, sizeof(s.title), "%s", role);
	snprintf(s.map, sizeof(s.map), "%s", where);
	snprintf(s.model, sizeof(s.model), "%s", model);
}

static int s_fails = 0, s_checks = 0;
static void Check(bool ok, const char* what, const char* scene)
{
	s_checks++;
	if (!ok)
		s_fails++, printf("FAIL %s: %s\n", scene, what);
}
static bool Apart(const Rect& a, const Rect& b)
{
	return a.w <= 0 || b.w <= 0 || a.R() <= b.x || b.R() <= a.x || a.B() <= b.y || b.B() <= a.y;
}
static void Checks(const Layout& L, const Model& md, int W, int H, const char* scene)
{
	Ui ui;
	memset(&ui, 0, sizeof(ui));
	ui.Reset();
	const int n = Columns(md);
	std::vector<Rect> all;
	for (int i = 0; i < n; i++)
	{
		all.push_back(L.col[i]);
		Check(L.fig[i].y >= L.col[i].y && L.fig[i].B() <= L.col[i].B() && L.fig[i].h > 40, "a figure is not in its card", scene);
		const HitResult h = HitTest(L, md, ui, L.col[i].x + L.col[i].w / 2, L.col[i].y + L.col[i].h / 2);
		Check(!ColumnLive(md, i) || (h.what == HIT_COLUMN && h.index == i), "a card is not hit", scene);
	}
	all.push_back(L.ok), all.push_back(L.back);
	if (md.page == PAGE_SLOTS)
		all.push_back(L.delBtn);
	if (L.leave.w > 0)
		all.push_back(L.leave);
	if (md.page == PAGE_NEW)
		all.push_back(L.nameBox);
	for (size_t i = 0; i < all.size(); i++)
	{
		Check(all[i].x >= 0 && all[i].y >= 0 && all[i].R() <= W && all[i].B() <= H, "off the screen", scene);
		for (size_t j = i + 1; j < all.size(); j++)
			Check(Apart(all[i], all[j]), "two overlap", scene);
	}
	auto mid = [&](const Rect& r) { return HitTest(L, md, ui, r.x + r.w / 2, r.y + r.h / 2).what; };
	Check(mid(L.ok) == HIT_OK && mid(L.back) == HIT_BACK, "a button is not hit", scene);
	Check(md.page != PAGE_NEW || mid(L.nameBox) == HIT_NAME, "the name box is not hit", scene);
	Check(L.leave.w == 0 || mid(L.leave) == HIT_LEAVE, "leave is not hit", scene);
	ui.confirmDel = 0;
	Check(mid(L.yes) == HIT_YES && mid(L.no) == HIT_NO && mid(L.ok) == HIT_NONE && Apart(L.yes, L.no), "the delete question", scene);
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "render_charsel_v2 <fonts> <out folder> [figures]\n");
		return 2;
	}
	s_figs = argc > 3 ? argv[3] : "";
	const char* const cls[CLASSES][4] = {{"Heavy", "RepuHeavyW", "Holds the line in heavy armour. Shrugs off blows and moves slowly. Its shield is the largest and comes back soonest.",
											 "150 health, shield 150, speed 76%, blows 85%. The shield returns 3 s after damage and refills in 2 s."},
		{"Recon", "repughillie", "A light scout and the fastest class. Its bullets hit monsters harder. Its shield is the smallest, and it is the easiest to bring down.",
			"90 health, shield 70, speed 110%, bullets 115%. The shield returns 4 s after damage and refills in 2.5 s."},
		{"Engineer", "RepuHeavyGld", "A combat engineer and medic. Heals the other players standing nearby.",
			"110 health, shield 100, speed 100%, mends all near 2/s. The shield returns 4 s after damage and refills in 2.5 s."}};
	enum
	{
		CENTRAL = 1,
		PLAYING = 2,
		ASK = 4,
		NOTE = 8,
		CLASS = 16,
		BAD_SAVE = 32,
		NO_NAME = 64
	};
	struct Scene
	{
		const char* file;
		int w, h, page, n, sel, how, hover;
	};
	const Scene scenes[] = {
		{"cs_slots", 1920, 1080, PAGE_SLOTS, 3, 0, 0, -1}, {"cs_central", 1920, 1080, PAGE_SLOTS, 2, 0, CENTRAL, -1}, {"cs_delete", 1920, 1080, PAGE_SLOTS, 3, 1, PLAYING | ASK, -1},
		{"cs_eight", 1920, 1080, PAGE_SLOTS, 8, 0, CENTRAL | PLAYING | BAD_SAVE, 6}, {"cs_look", 1920, 1080, PAGE_NEW, 3, 2, 0, -1}, {"cs_class", 1920, 1080, PAGE_NEW, 3, 1, CLASS | CENTRAL, -1},
		{"cs_reclass", 1920, 1080, PAGE_RECLASS, 3, -1, CLASS | NOTE, 0},
		{"cs_slots", 1280, 720, PAGE_SLOTS, 3, 0, NOTE, 2}, {"cs_eight", 1280, 720, PAGE_SLOTS, 8, 2, CENTRAL | PLAYING, -1}, {"cs_look", 1280, 720, PAGE_NEW, 3, 0, NO_NAME, 3}, {"cs_class", 1280, 720, PAGE_NEW, 3, 0, CLASS, -1},
		{"cs_slots", 640, 480, PAGE_SLOTS, 3, 0, PLAYING, -1}, {"cs_eight", 800, 600, PAGE_SLOTS, 8, 0, CENTRAL | PLAYING, -1}, {"cs_class", 640, 480, PAGE_NEW, 3, 2, CLASS, -1}, {"cs_look", 1280, 1024, PAGE_NEW, 3, 1, 0, -1},
		{"cs_slots", 3440, 1440, PAGE_SLOTS, 3, 0, CENTRAL, -1}};
	for (const Scene& sc : scenes)
	{
		Model md;
		md.Clear();
		md.open = true, md.page = sc.page, md.count = sc.n;
		md.flags = ((sc.how & PLAYING) ? 1 : 0) | ((sc.how & CLASS) ? 4 : 8);
		snprintf(md.map, sizeof(md.map), "%s", (sc.how & CLASS) ? "adv_space_asteroid" : "h9_tsrp_hive");
		if (sc.how & CENTRAL)
			snprintf(md.account, sizeof(md.account), "ThomasA");
		Slot(md, 0, "Thomas Anderson", "Engineer, Insurgents", "h9_tsrp_hive", "HF_Officer", 0);
		if (sc.n == 8)
		{
			Slot(md, 1, "Mara Voss", "Doctor, MSR", "In play on Port B", "fem_nh_dust", 4);
			Slot(md, 2, "Dax Kerro", "Smuggler", "The Wandering Star", "RepuHeavy", 0);
			Slot(md, 3, "Bartholomew Featherstone-Hughes", "Independent cargo captain", "adv_space_asteroid", "merc", 0);
			if (sc.how & BAD_SAVE)
				Slot(md, 4, "", "", "", "", 0, 2);
		}
		else if (sc.n == 2)
			Slot(md, 1, "Mara Voss", "Doctor, MSR", "In play on Port B", "fem_nh_dust", 4);
		else
			Slot(md, 1, "Dax Kerro", "Smuggler", "The Wandering Star", "RepuHeavy", 0);
		for (int i = 0; i < CLASSES; i++)
		{
			ClassInfo& c = md.classes[i];
			c.have = true;
			snprintf(c.name, sizeof(c.name), "%s", cls[i][0]);
			snprintf(c.model, sizeof(c.model), "%s", cls[i][1]);
			snprintf(c.desc, sizeof(c.desc), "%s", cls[i][2]);
			snprintf(c.numbers, sizeof(c.numbers), "%s", cls[i][3]);
		}
		Ui in;
		memset(&in, 0, sizeof(in));
		in.Reset();
		in.selSlot = in.selClass = sc.sel;
		if (sc.page == PAGE_NEW && !(sc.how & CLASS))
			in.gender = sc.sel / 2, in.look = sc.sel % 2;
		in.nameFocus = sc.page == PAGE_NEW && !(sc.how & NO_NAME);
		snprintf(in.name, sizeof(in.name), "%s", (sc.how & CLASS) ? "Anton Reyes" : "Elena Marsh");
		if (sc.how & ASK)
			in.confirmDel = sc.sel;
		if (sc.how & NOTE)
			snprintf(md.note, sizeof(md.note), "%s", (sc.how & CLASS) ? "Click one of the three classes" : "That character is in play on another server");

		RasterGfx g(sc.w, sc.h, argv[1]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f, 5.0f);
		ui.ScaleTo(charselv2::Geo(sc.w, sc.h).g);
		const Layout L = charselv2::BuildLayout2(md, sc.w, sc.h, CanLeave(md));
		charselv2::Room(ui).Draw(md, L, Selected(md, in));
		for (int i = 0; i < Columns(md); i++)
			if (sc.page != PAGE_SLOTS)
				DrawFigure(g, ClassPage(md) ? md.classes[i].model : PlainModel(ColumnGender(md, i), ColumnLook(md, i)), L.fig[i], 0);
			else
				DrawFigure(g, md.slots[i].state == 1 ? md.slots[i].model : GenderModel(0), L.fig[i], md.slots[i].state != 1 ? 2 : ((md.slots[i].flags & 4) ? 1 : 0));
		HitResult h = {HIT_NONE, -1};
		if (sc.hover >= 0)
			h = {HIT_COLUMN, sc.hover};
		charselv2::Front(ui, md, in, L, h).DrawAll((sc.how & NOTE) != 0);
		char f[512];
		snprintf(f, sizeof(f), "%s/%s_%dx%d.ppm", argv[2], sc.file, sc.w, sc.h);
		Check(g.SavePpm(f), "not written", f);
	}
	// every number of places, page and usual size of screen
	static const int sizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 800}, {1280, 1024}, {1366, 768}, {1600, 900}, {1920, 1080}, {1920, 1200}, {2560, 1440}, {3440, 1440}, {3840, 2160}, {5120, 1440}};
	for (const auto& z : sizes)
		for (int n = 1; n <= SLOTS; n++)
			for (int page = 0; page < 3; page++)
				for (int fl : {0, 1, 4, 5, 8, 9})
				{
					Model md;
					md.Clear();
					md.page = page, md.count = n, md.flags = fl;
					for (int i = 0; i < CLASSES; i++)
						md.classes[i].have = true;
					char name[64];
					snprintf(name, sizeof(name), "%dx%d page %d places %d flags %d", z[0], z[1], page, n, fl);
					Checks(charselv2::BuildLayout2(md, z[0], z[1], CanLeave(md)), md, z[0], z[1], name);
				}
	printf("%d checks, %d failed\n", s_checks, s_fails);
	return s_fails ? 1 : 0;
}
