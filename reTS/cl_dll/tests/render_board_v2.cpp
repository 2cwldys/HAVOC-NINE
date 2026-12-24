// The scoreboard (h9_board_v2.h) drawn by its own painter over a CPU stand-in for TriAPI (cmdui_raster.h), and its layout checked for every split of
// up to 128 players at the usual screens: every player has a row or can be scrolled to, and nothing leaves the slab.
//   cl /std:c++17 /EHsc /I.. render_board_v2.cpp ..\h9_cmdui.cpp && render_board_v2.exe <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_board_v2.h"

#include <stdlib.h>
#include <map>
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

// The game's own pictures for the preview, from a ts folder (the environment's H9_TS): the level badges, the class icons and the signs. The
// players' pictures are plain portraits made here.
struct Pics
{
	RasterGfx& g;
	std::string ts;
	struct Px
	{
		int w = 0, h = 0;
		std::vector<unsigned char> rgba;
	};
	std::map<int, Px> src;
	std::map<std::pair<int, int>, int> tex;

	static std::vector<unsigned char> Read(const std::string& path)
	{
		std::vector<unsigned char> d;
		if (FILE* f = fopen(path.c_str(), "rb"))
		{
			unsigned char b[4096];
			for (size_t n; (n = fread(b, 1, sizeof(b), f)) > 0;)
				d.insert(d.end(), b, b + n);
			fclose(f);
		}
		return d;
	}
	static Px Tga(const std::string& path)
	{
		Px p;
		const std::vector<unsigned char> d = Read(path);
		if (d.size() < 18 || d[16] != 32 || (d[2] != 2 && d[2] != 10))
			return p;
		p.w = d[12] | d[13] << 8, p.h = d[14] | d[15] << 8;
		p.rgba.assign((size_t)p.w * p.h * 4, 0);
		size_t at = 18 + d[0], n = 0;
		const size_t all = (size_t)p.w * p.h;
		auto put = [&](size_t from) {
			const size_t x = n % p.w, y = (d[17] & 0x20) ? n / p.w : p.h - 1 - n / p.w;
			unsigned char* o = &p.rgba[(y * p.w + x) * 4];
			o[0] = d[from + 2], o[1] = d[from + 1], o[2] = d[from], o[3] = d[from + 3];
			n++;
		};
		while (n < all && at < d.size())
		{
			size_t run = all;
			bool rle = false;
			if (d[2] == 10)
				rle = (d[at] & 0x80) != 0, run = (d[at] & 0x7f) + 1, at++;
			for (size_t i = 0; i < run && n < all && at + 4 <= d.size(); i++)
			{
				put(at);
				at += rle ? 0 : 4;
			}
			at += rle ? 4 : 0;
		}
		return p;
	}
	void Classes()
	{
		const std::vector<unsigned char> d = Read(ts + "/sprites/tsm_class.spr");
		if (d.size() < 42)
			return;
		const int frames = d[28], colors = d[40] | d[41] << 8;
		size_t at = 42 + colors * 3;
		for (int f = 0; f < frames && at + 20 <= d.size(); f++)
		{
			Px p;
			p.w = d[at + 12] | d[at + 13] << 8, p.h = d[at + 16] | d[at + 17] << 8;
			at += 20;
			if (at + (size_t)p.w * p.h > d.size())
				return;
			for (int i = 0; i < p.w * p.h; i++)
			{
				const int c = d[at + i];
				const unsigned char* q = &d[42 + c * 3];
				p.rgba.insert(p.rgba.end(), {q[0], q[1], q[2], (unsigned char)(c == 255 ? 0 : 255)});
			}
			at += (size_t)p.w * p.h;
			src[IMG_CLASS * 1000 + f + 1] = p;
		}
	}
	static Px Portrait(int id)
	{
		Px p;
		p.w = p.h = 64;
		const int r = 60 + id * 53 % 150, g = 60 + id * 97 % 150, b = 60 + id * 31 % 150;
		for (int y = 0; y < 64; y++)
			for (int x = 0; x < 64; x++)
			{
				const int dx = x - 32, dy = y - 25, sy = y - 66;
				const bool man = dx * dx + dy * dy < 150 || dx * dx * 2 + sy * sy * 2 < 1300;
				p.rgba.insert(p.rgba.end(), {(unsigned char)(man ? 235 : r), (unsigned char)(man ? 215 : g), (unsigned char)(man ? 190 : b), 255});
			}
		return p;
	}
	int Get(int kind, int id, int size)
	{
		const int key = kind * 1000 + id;
		if (!src.count(key))
		{
			static const char* const sign[5] = {"", "h9_link", "h9_unlink", "h9_medal", "h9_helmet"};
			src[key] = kind == IMG_LEVEL ? Tga(ts + "/gfx/vgui/h9_levels/lv-" + std::to_string(id) + ".tga")
				: kind == IMG_BOT		 ? Tga(ts + "/gfx/vgui/h9_bot.tga")
				: kind == IMG_LINK		 ? Tga(ts + "/gfx/vgui/" + sign[id < 0 || id > 4 ? 0 : id] + ".tga")
				: kind == IMG_PICTURE	 ? Portrait(id)
										 : Px();
		}
		const Px& p = src[key];
		if (p.rgba.empty())
			return 0;
		int& t = tex[{key, size}];
		if (!t)
		{
			std::vector<unsigned char> cell;
			Shrink(p.rgba.data(), p.w, p.h, size, cell);
			t = g.Upload("", size, size, cell.data());
		}
		return t;
	}
	static int Image(void* ctx, int kind, int id, int size) { return ((Pics*)ctx)->Get(kind, id, size); }
	void Emblem(int at, const char* name) { src[IMG_EMBLEM * 1000 + at] = Tga(ts + "/gfx/vgui/h9_sides/emblem_" + name + ".tga"); }
};

static void Fill(Side& d, int team, int n, int bots, int first, int me, bool commander)
{
	static const char* const who[16] = {"Voss", "Ortega", "Hale", "Kane", "Reyes", "Mori", "Lindqvist", "Osei", "Falk", "Brandt the Unbreakable Warlord", "Ivers", "Nadir", "Pike_77", "Soto [9th]",
		"Wren", "Calder"};
	d.team = team, d.zones = team == 1 ? 3 : 4;
	static const char* const tag[5] = {"", "MSR", "INS", "T3", "TEAM 4"};
	static const char* const name[5] = {"", "Middle Sea Republic", "Insurgents", "Third Team", "The Fourth Team of a Long Name"};
	snprintf(d.tag, sizeof(d.tag), "%s", tag[team]);
	snprintf(d.name, sizeof(d.name), "%s", name[team]);
	for (int i = 0; i < n; i++)
	{
		Row r;
		const int h = (i * 7919 + team * 104729) & 0x7fffffff;
		r.slot = first + i, r.bot = i % 4 == 3 && bots-- > 0;
		if (r.bot)
			snprintf(r.name, sizeof(r.name), "%s %d", team == 1 ? "Enforcer" : "Insurgent", i);
		else
			snprintf(r.name, sizeof(r.name), "%s", who[h % 16]);
		r.score = 230 - i * 3 > 0 ? 230 - i * 3 : 0, r.kills = h % 19, r.deaths = h % 16, r.assists = h % 12, r.ping = 18 + h % 160;
		r.cls = 1 + h % 8, r.level = r.bot || h % 5 == 0 ? -1 : h % 100, r.link = r.bot ? 0 : 1 + h % 2;
		r.me = i == me, r.dead = h % 6 == 1 && !r.me, r.commander = commander && i == 0, r.talking = i == 4, r.killer = team == 2 && i == 2, r.muted = i == 6;
		if (r.me)
			snprintf(r.name, sizeof(r.name), "H9Capture"), r.level = 42;
		if (r.dead)
			snprintf(r.tag, sizeof(r.tag), "DEAD"), r.tagKind = TAG_DEAD;
		else if (h % 7 == 3)
			snprintf(r.tag, sizeof(r.tag), "WAIT"), r.tagKind = TAG_WAIT, r.dead = true;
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

// Who watches, in the foot: each one shown has his career badge and can be clicked, nobody stands over the hints or outside the slab, and one alone is always there.
static int AskedLevel(void* ctx, int kind, int id, int)
{
	if (kind == IMG_LEVEL)
		((std::vector<int>*)ctx)->push_back(id);
	return 0;
}
static Row Watcher(int slot, const char* name, int level)
{
	Row r;
	r.slot = slot, r.level = level;
	snprintf(r.name, sizeof(r.name), "%s", name);
	return r;
}
static void Watchers(const char* fonts)
{
	const int size[][2] = {{1920, 1080}, {1280, 720}, {2560, 1440}, {1024, 768}, {800, 600}};
	for (const auto& z : size)
		for (int n : {1, 2, 5, 40, 128})
		{
			RasterGfx g(z[0], z[1], fonts);
			cmdui::Ui ui(g);
			ui.Begin(1.0f);
			Model m;
			for (int i = 0; i < n; i++)
				m.watchers.push_back(Watcher(i + 1, i % 3 ? "Lindqvist" : "Brandt the Unbreakable Warlord", i % 4 == 3 ? -1 : i % 100));
			const Layout L = Build(ui, m, ui.S(90));
			std::vector<Hit> hits;
			std::vector<int> asked;
			Painter(ui, AskedLevel, &asked, &hits).Draw(m, L);
			CHECK(!hits.empty() && (int)hits.size() <= n);
			if (n <= 2 && z[0] >= 1280)
				CHECK((int)hits.size() == n);
			size_t badges = 0;
			float x = L.X;
			for (size_t i = 0; i < hits.size(); i++)
			{
				const Hit& h = hits[i];
				CHECK(h.slot == (int)i + 1 && h.x >= x && h.x + h.w <= L.X + L.W && h.y >= L.foot - 1 && h.y + h.h <= L.Y + L.H + 1);
				CHECK((h.picture > 0) == (m.watchers[i].level >= 0));
				badges += m.watchers[i].level >= 0;
				x = h.x + h.w;
			}
			CHECK(asked.size() == badges);
		}
}

// One list of everybody (races, EntMod maps): every length of it at the usual screens.
static void LayoutsOne(const char* fonts)
{
	const int size[][2] = {{1920, 1080}, {1280, 720}, {2560, 1440}, {3840, 2160}, {1024, 768}, {1280, 1024}, {2560, 1080}, {5120, 1440}};
	for (const auto& z : size)
	{
		RasterGfx g(z[0], z[1], fonts);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		for (int n = 0; n <= 128; n++)
		{
			Model m;
			m.sides = 1;
			m.side[0].rows.resize(n);
			const Layout L = Build(ui, m, ui.S(90));
			CHECK(L.X >= 0 && L.X + L.W <= z[0] && L.rowH >= 18);
			CHECK(L.each * L.per[0] >= n && L.per[0] <= L.rowsShown + L.scrollMax);
			CHECK(L.y0 + L.rowsShown * L.rowH <= L.foot);
			CHECK(L.each * L.colW <= L.sideW + 0.5f);
		}
	}
}

// Three and four sides: the layout for all kinds of splits at the usual screens, wide ones too.
static void LayoutsMany(const char* fonts)
{
	const int size[][2] = {{1920, 1080}, {1280, 720}, {2560, 1440}, {3840, 2160}, {1024, 768}, {1280, 1024}, {1366, 768}, {1600, 900}, {2560, 1080}, {3440, 1440}, {5120, 1440}};
	for (const auto& z : size)
	{
		RasterGfx g(z[0], z[1], fonts);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		for (int sides = 3; sides <= 4; sides++)
			for (int first = 0; first <= 128; first += 4)
				for (int second = 0; first + second <= 128; second += 8)
				{
					Model m;
					m.sides = sides;
					const int left = 128 - first - second;
					m.side[0].rows.resize(first), m.side[1].rows.resize(second), m.side[2].rows.resize(sides == 3 ? left : left / 2);
					if (sides == 4)
						m.side[3].rows.resize(left - left / 2);
					const Layout L = Build(ui, m, ui.S(90));
					CHECK(L.across * L.bands >= sides && L.across >= 2);
					CHECK(L.y0 + (L.bands - 1) * L.bandStep + L.rowsShown * L.rowH <= L.foot && L.rowH >= 18);
					CHECK(L.X + 14 * L.k + L.across * L.sideW + (L.across - 1) * L.gap <= L.X + L.W);
					CHECK(L.each * L.colW <= L.sideW + 0.5f && L.colW >= 300 * L.k);
					for (int s = 0; s < sides; s++)
					{
						CHECK(L.each * L.per[s] >= (int)m.side[s].rows.size());
						CHECK(L.per[s] <= L.rowsShown + L.scrollMax);
					}
					if (z[1] >= 1080 && z[0] == z[1] * 16 / 9 && sides == 4 && first == 32 && second == 32)
						CHECK(L.scrollMax == 0); // 32 a side at 1080p with nothing hidden
				}
	}
}

static void ShownMany(const char* fonts, const int (&n)[4], int mySide, int me, int W, int H)
{
	RasterGfx g(W, H, fonts);
	cmdui::Ui ui(g);
	ui.Begin(1.0f);
	Model m;
	m.sides = n[3] >= 0 ? 4 : (n[1] < 0 ? 1 : 3);
	int slot = 1, mine = 0;
	for (int s = 0; s < m.sides; s++)
	{
		Fill(m.side[s], m.sides == 1 ? 0 : s + 1, n[s], n[s] / 4, slot, s == mySide ? me : -1, true);
		mine = s == mySide ? slot + me : mine;
		slot += n[s];
	}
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
			CHECK(now.insert(h.slot).second);
			CHECK(h.x >= L.X && h.x + h.w <= L.X + L.W && h.y + h.h <= L.foot + 1);
			all.insert(h.slot);
		}
		CHECK(now.count(mine) == 1); // his own row, always
	}
	CHECK((int)all.size() == slot - 1); // and everybody else can be reached
}

// Roleplay's teams and player-made factions: Apollo RP's three teams first, then as many factions as asked for.
static int Groups(Model& m, const std::vector<int>& sizes, int me)
{
	static const char* const name[] = {"Civilians", "Middle Sea Republic", "Insurrection", "The Red Harbour Company", "Kestrel Salvage", "Order of the Long Night", "Free Traders of Xenon", "Dockside 9",
		"Iron Chapel", "Westgate Mutual Aid Society"};
	static const cmdui::Rgb col[4] = {{125, 165, 210}, {200, 90, 70}, {225, 205, 45}, {145, 215, 140}};
	m.sides = 1, m.assists = false;
	int slot = 1;
	for (int i = 0; i < (int)sizes.size(); i++)
	{
		m.groups.emplace_back();
		Side& d = m.groups.back();
		Fill(d, 1 + i % 2, sizes[i], sizes[i] / 4, slot, me >= slot && me < slot + sizes[i] ? me - slot : -1, false);
		for (Row& r : d.rows)
			r.cls = 0;
		d.ownCol = true, d.col = col[i < 3 ? i : 3], d.zones = -1;
		if (i < 10)
			snprintf(d.name, sizeof(d.name), "%s", name[i]);
		else
			snprintf(d.name, sizeof(d.name), "Faction number %d", i);
		slot += sizes[i];
	}
	return slot - 1;
}

static std::vector<std::vector<int>> GroupCases()
{
	std::vector<std::vector<int>> all = {{1}, {12, 6, 5}, {20, 9, 8, 5, 4, 3, 1}, {40, 20, 18, 12, 9, 8, 7, 6, 4, 3, 1}, {128}, {100, 28}, {1, 100, 1, 1, 25}, {35, 35, 35, 23}, {30, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}};
	all.push_back(std::vector<int>(64, 2)); // the client's most teams, everybody on
	all.push_back(std::vector<int>(64, 1));
	all.push_back(std::vector<int>(25, 5));
	unsigned seed = 9;
	for (int n = 0; n < 24; n++)
	{
		std::vector<int> g;
		int left = 128;
		while (left > 0 && g.size() < 64)
		{
			seed = seed * 1103515245u + 12345u;
			int k = 1 + (int)((seed >> 16) % (4 + n * 2));
			k = k > left ? left : k;
			g.push_back(k), left -= k;
		}
		all.push_back(g);
	}
	return all;
}

// Every split of groups at the usual screens: everybody has a line that can be scrolled to, his own row is always there, nothing leaves the slab,
// and with what fits nothing scrolls.
static void ShownGroups(const char* fonts, int only)
{
	const int size[][2] = {{1920, 1080}, {1280, 720}, {1024, 768}, {800, 600}, {3440, 1440}};
	const std::vector<std::vector<int>> cases = GroupCases();
	for (const auto& z : size)
	{
		if (only >= 0 && &z != &size[only])
			continue;
		RasterGfx g(z[0], z[1], fonts);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		for (size_t c = 0; c < cases.size(); c++)
			for (int who = 0; who < 3; who++)
			{
				Model m;
				int total = 0;
				for (int n : cases[c])
					total += n;
				const int me = who == 0 ? 1 : (who == 1 ? total : total / 2 + 1);
				CHECK(Groups(m, cases[c], me) == total);
				const Layout L = Build(ui, m, ui.S(48));
				CHECK(L.across >= 1 && L.across <= 8 && L.rowH >= 18 && L.y0 + L.rowsShown * L.rowH <= L.foot);
				Model cut = m;
				cut.end = z[1] * 0.9f;
				const Layout C = Build(ui, cut, ui.S(48));
				CHECK(C.Y + C.H <= cut.end && C.y0 + C.rowsShown * C.rowH <= C.foot);
				CHECK(L.X >= 0 && L.X + L.W <= z[0] && L.X + 14 * L.k + L.across * L.colW + (L.across - 1) * L.gap <= L.X + L.W + 0.5f);
				if (total <= 60 && z[1] >= 1080)
					CHECK(L.scrollMax == 0);
				std::vector<int> heads(cases[c].size()), rows(cases[c].size());
				for (int k = 0; k < L.across; k++)
				{
					CHECK((int)L.flow[k].size() <= L.rowsShown + L.scrollMax);
					for (size_t i = 0; i < L.flow[k].size(); i++)
					{
						const Line& l = L.flow[k][i];
						heads[l.group] += l.row == LINE_HEAD, rows[l.group] += l.row >= 0;
						if (l.row == LINE_HEAD)
							CHECK(i + 2 < L.flow[k].size() && L.flow[k][i + 1].row == LINE_HEAD2 && L.flow[k][i + 2].row == 0);
						CHECK(i > 0 || l.row < 0); // no column starts without a name
					}
				}
				for (size_t i = 0; i < cases[c].size(); i++)
					CHECK(heads[i] == 1 && rows[i] == cases[c][i]);
				std::set<int> all;
				std::vector<Hit> hits;
				for (int at = 0; at <= L.scrollMax; at += at + 3 < L.scrollMax && z[0] != 1280 ? 3 : 1)
				{
					m.scroll = (float)at;
					Painter(ui, nullptr, nullptr, &hits).Draw(m, L);
					std::set<int> now;
					for (const Hit& h : hits)
					{
						CHECK(now.insert(h.slot).second);
						CHECK(h.x >= L.X && h.x + h.w <= L.X + L.W && h.y >= L.y0 - 1 && h.y + h.h <= L.foot + 1);
						all.insert(h.slot);
					}
					CHECK(now.count(me) == 1);
				}
				CHECK((int)all.size() == total);
			}
	}
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "render_board_v2 <fonts> <out folder> [backdrop.ppm|-] [W H]\n");
		return 2;
	}
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	// H9_PART 1 to 5: the groups at one screen each, 6: all the rest, so that they can run beside each other; without it, everything
	const int part = getenv("H9_PART") ? atoi(getenv("H9_PART")) : 0;
	if (part >= 1 && part <= 5)
	{
		ShownGroups(argv[1], part - 1);
		printf("%s\n", s_failed ? "render_board_v2: FAILED" : "render_board_v2: ok");
		return s_failed ? 1 : 0;
	}
	if (argc <= 5)
	{
		Layouts(argv[1]);
		Shown(argv[1], 64, 64, 1920, 1080);
		Shown(argv[1], 92, 36, 1920, 1080);
		Shown(argv[1], 64, 64, 1280, 720);
		Shown(argv[1], 127, 1, 1024, 768);
		LayoutsMany(argv[1]);
		Watchers(argv[1]);
		LayoutsOne(argv[1]);
		if (!part)
			ShownGroups(argv[1], -1);
		for (int n : {1, 9, 32, 64, 128})
		{
			const int list[4] = {n, -1, -1, -1};
			for (int me : {0, n / 2, n - 1})
				ShownMany(argv[1], list, 0, me, 1920, 1080), ShownMany(argv[1], list, 0, me, 1280, 720), ShownMany(argv[1], list, 0, me, 1024, 768);
		}
		const int even[4] = {32, 32, 32, 32}, one[4] = {125, 1, 1, 1}, late[4] = {10, 90, 20, 8}, three[4] = {43, 43, 42, -1};
		for (int W2 : {1920, 1024, 3440})
			for (int me : {0, 5, 20, 31})
			{
				const int H2 = W2 == 1920 ? 1080 : (W2 == 1024 ? 768 : 1440);
				ShownMany(argv[1], even, me % 4, me, W2, H2), ShownMany(argv[1], one, 0, me * 4, W2, H2);
				ShownMany(argv[1], late, 1, me * 2 + 20, W2, H2), ShownMany(argv[1], three, 2, me, W2, H2);
			}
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
		Fill(m.side[0], 1, s[0], s[0] / 4, 1, s[0] == 32 ? 0 : s[0] * 2 / 3, true); // 32: he commands
		Fill(m.side[1], 2, s[1], s[1] / 4, 1 + s[0], -1, true);
		snprintf(m.where, sizeof(m.where), "HAVOC 9 Strategy  /  h9_st_rustwater  /  %d of 128", s[0] + s[1]);
		m.watchers = {Watcher(121, "Lindqvist", 12), Watcher(122, "Osei", -1), Watcher(123, "Tamsin", 87)};
		const Layout L = Build(ui, m, ui.S(90));
		std::vector<Hit> hits;
		const char* ts = getenv("H9_TS");
		Pics pics = {g, ts ? ts : ""};
		pics.Classes();
		Painter(ui, ts ? Pics::Image : nullptr, &pics, &hits).Draw(m, L);
		printf("%d v %d at %dx%d: %d + %d columns of %.0f px, %d rows of %.0f px, scrolls %d, %d rows drawn\n", s[0], s[1], W, H, L.cols[0], L.cols[1], L.colW, L.rowsShown, L.rowH, L.scrollMax,
			(int)hits.size());
		char name[64];
		snprintf(name, sizeof(name), "/board_%d_%d_%dx%d.ppm", s[0], s[1], W, H);
		g.SavePpm((std::string(argv[2]) + name).c_str());
	}
	const int more[4][4] = {{10, 11, 10, 9}, {32, 32, 32, 32}, {14, 15, 14, -1}, {50, 20, 30, 28}};
	for (const auto& s : more)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		Model m;
		m.sides = s[3] < 0 ? 3 : 4;
		static const char* const emblem[4] = {"msr", "ins", "hel", "vrd"};
		const char* ts = getenv("H9_TS");
		Pics pics = {g, ts ? ts : ""};
		pics.Classes();
		int slot = 1;
		for (int i = 0; i < m.sides; i++)
		{
			Fill(m.side[i], i + 1, s[i], s[i] / 4, slot, i == 0 ? (s[0] > 30 ? 26 : 2) : -1, true);
			m.side[i].pool = 812 - i * 130, m.side[i].poolMax = 1000, m.side[i].zones = 3 - i / 2;
			snprintf(m.side[i].emblem, sizeof(m.side[i].emblem), "%s", emblem[i]);
			pics.Emblem(i, emblem[i]);
			slot += s[i];
		}
		snprintf(m.where, sizeof(m.where), "HAVOC 9 Strategy  /  h9_st_rustwater  /  %d of 128", slot - 1);
		m.watchers = {Watcher(121, "Lindqvist", 12), Watcher(122, "Osei", -1), Watcher(123, "Tamsin", 87)};
		m.scroll = s[0] == 32 ? 4.0f : 0.0f;
		const Layout L = Build(ui, m, ui.S(90));
		std::vector<Hit> hits;
		Painter(ui, ts ? Pics::Image : nullptr, &pics, &hits).Draw(m, L);
		printf("%d sides (%d ..) at %dx%d: %d across, %d columns each of %.0f px, %d rows of %.0f px, scrolls %d, %d rows drawn\n", m.sides, s[0], W, H, L.across, L.each, L.colW, L.rowsShown, L.rowH,
			L.scrollMax, (int)hits.size());
		char name[64];
		snprintf(name, sizeof(name), "/board_%dsides_%d_%dx%d.ppm", m.sides, s[0], W, H);
		g.SavePpm((std::string(argv[2]) + name).c_str());
	}
	const std::vector<int> rp[4] = {{12, 6, 5}, {14, 9, 8, 5, 4, 3, 1}, {40, 20, 18, 12, 9, 8, 7, 6, 4, 3, 1}, std::vector<int>(40, 3)};
	for (int i = 0; i < 4; i++)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		Model m;
		const int total = Groups(m, rp[i], i == 3 ? 7 : 16);
		snprintf(m.where, sizeof(m.where), "HAVOC 9 Roleplay  /  h9_tsrp_hive  /  %d of 128", total);
		m.kills = false, m.scoreCap = "K";
		m.watchers = {Watcher(126, "Lindqvist", 12), Watcher(127, "Osei", -1)};
		const char* ts = getenv("H9_TS");
		Pics pics = {g, ts ? ts : ""};
		m.scroll = i == 3 ? 5.0f : 0.0f;
		const Layout L = Build(ui, m, ui.S(48));
		Painter(ui, ts ? Pics::Image : nullptr, &pics, nullptr).Draw(m, L);
		printf("%d groups, %d players at %dx%d: %d columns of %.0f px, %d lines of %.0f px, scrolls %d\n", (int)rp[i].size(), total, W, H, L.across, L.colW, L.rowsShown, L.rowH, L.scrollMax);
		char name[64];
		snprintf(name, sizeof(name), "/board_rp%d_%dx%d.ppm", (int)rp[i].size(), W, H);
		g.SavePpm((std::string(argv[2]) + name).c_str());
	}
	printf("%s\n", s_failed ? "render_board_v2: FAILED" : "render_board_v2: ok");
	return s_failed ? 1 : 0;
}
