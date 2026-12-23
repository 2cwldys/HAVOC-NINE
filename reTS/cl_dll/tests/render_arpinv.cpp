// Draws the ARP inventory and exchange windows for a few situations and screens into a list of drawing operations (one JSON file each), which
// tools\render_arpinv.py turns into pictures. It uses the very InvPainter the game draws with, over a canvas that records instead of drawing:
//   cl /std:c++17 /EHsc /I.. render_arpinv.cpp && render_arpinv.exe <output folder>
#include "../h9_arpinv_draw.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

using namespace arpinv;

// sprites/h9_arpicons.txt as the game reads it: an item's name, a bar, the frame
static std::vector<std::pair<std::string, int>> g_icons;
static void LoadIcons()
{
	const char* path = getenv("ARPICONS_TXT");
	FILE* f = fopen(path ? path : "D:/Downloads/TSM/modelling/arpicons/out/h9_arpicons.txt", "rb");
	if (!f)
		return;
	char line[160];
	while (fgets(line, sizeof(line), f))
	{
		char* bar = strchr(line, '|');
		if (!bar || line[0] == '#')
			continue;
		*bar = 0;
		g_icons.push_back(std::make_pair(std::string(line), atoi(bar + 1)));
	}
	fclose(f);
}

// msscript's own sheet (msscript/icons/ms_icons.spr and .txt, or MSICONS_DIR): its names, and its frames as the engine draws them with SPR_DrawHoles
// (a palette of 256, index 255 a hole). tools/render_arpinv.py draws only H9's atlas, so a frame of this sheet is written as a fill a pixel.
static std::vector<std::pair<std::string, int>> g_msIcons;
static std::vector<unsigned char> g_msSheet;
static void LoadMsIcons()
{
	const char* env = getenv("MSICONS_DIR");
	const std::string dir = env ? env : "../../../msscript/icons";
	FILE* f = fopen((dir + "/ms_icons.txt").c_str(), "rb");
	if (f)
	{
		char line[160];
		while (fgets(line, sizeof(line), f))
		{
			char* bar = strchr(line, '|');
			if (!bar || line[0] == '#')
				continue;
			*bar = 0;
			g_msIcons.push_back(std::make_pair(std::string(line), atoi(bar + 1)));
		}
		fclose(f);
	}
	FILE* s = fopen((dir + "/ms_icons.spr").c_str(), "rb");
	if (s)
	{
		unsigned char buf[4096];
		size_t got;
		while ((got = fread(buf, 1, sizeof(buf), s)) > 0)
			g_msSheet.insert(g_msSheet.end(), buf, buf + got);
		fclose(s);
	}
}

// The HUD font of the game, the engine's creditsfont (valve/gfx.wad, lump CREDITSFONT: 19 pixels high, a width for each character): the scenes that say
// "real font" measure and cut text with it, so that what fits in the picture is what fits in the game. Without the file the font is 8 pixels wide and 12 high.
static int g_fontW[256];
static int g_fontH = 0;
static bool LoadGameFont()
{
	const char* env = getenv("ARP_GFXWAD");
	const char* const tries[2] = {env, "D:/Downloads/TSM/H9XASH/valve/gfx.wad"};
	for (int t = 0; t < 2; t++)
	{
		FILE* f = tries[t] ? fopen(tries[t], "rb") : nullptr;
		if (!f)
			continue;
		std::vector<unsigned char> b;
		unsigned char buf[8192];
		size_t got;
		while ((got = fread(buf, 1, sizeof(buf), f)) > 0)
			b.insert(b.end(), buf, buf + got);
		fclose(f);
		auto i32 = [&](size_t o) { return (int)((unsigned)b[o] | ((unsigned)b[o + 1] << 8) | ((unsigned)b[o + 2] << 16) | ((unsigned)b[o + 3] << 24)); };
		if (b.size() < 12 || memcmp(b.data(), "WAD3", 4) != 0)
			continue;
		const int n = i32(4), table = i32(8);
		for (int k = 0; k < n && table + (size_t)(k + 1) * 32 <= b.size(); k++)
		{
			const size_t e = table + (size_t)k * 32;
			char name[17] = {0};
			memcpy(name, &b[e + 16], 16);
			if (strcmp(name, "CREDITSFONT") != 0)
				continue;
			const size_t at = (size_t)i32(e);
			if (at + 16 + 256 * 4 > b.size())
				continue;
			g_fontH = i32(at + 12);
			for (int c = 0; c < 256; c++)
				g_fontW[c] = (int)(short)(b[at + 16 + c * 4 + 2] | (b[at + 16 + c * 4 + 3] << 8));
			return g_fontH > 0;
		}
	}
	return false;
}
// the width of a character as TSHud_StringWidth counts it: the credit sign (0xA2) as a "c"
static int FontWidth(unsigned char c)
{
	return g_fontW[c == 0xA2 ? 'c' : c];
}

struct Recorder : InvCanvas
{
	int w, h;
	bool real; // measured and cut with the game's font
	std::string out;
	Recorder(int W, int H, bool realFont = false) : w(W), h(H), real(realFont && g_fontH > 0) {}
	int IconFrame(const char* name) override
	{
		for (size_t i = 0; i < g_icons.size(); i++)
			if (g_icons[i].first == name)
				return g_icons[i].second;
		return -1;
	}
	// A frame of msscript's sheet: the header (40 bytes), the palette's count and 768 bytes, then each frame's 4-byte type, 16-byte header (left, up,
	// width, height) and its pixels. Returns its side (0: no such frame) and where its pixels start.
	static int MsFrame(int n, size_t* pixels)
	{
		size_t at = 42 + 768;
		for (int f = 0; at + 20 <= g_msSheet.size(); f++)
		{
			const unsigned char* h = &g_msSheet[at + 4];
			const int w = h[8] | (h[9] << 8), hh = h[12] | (h[13] << 8);
			if (f == n)
			{
				if (at + 20 + (size_t)w * hh > g_msSheet.size() || w != hh)
					return 0;
				if (pixels)
					*pixels = at + 20;
				return w;
			}
			at += 20 + (size_t)w * hh;
		}
		return 0;
	}
	int MsIconSide(int frame) override { return MsFrame(frame, nullptr); }
	int MsIconFrame(const char* name) override
	{
		for (size_t i = 0; i < g_msIcons.size(); i++)
			if (g_msIcons[i].first == name)
				return g_msIcons[i].second;
		return -1;
	}
	void Icon(int frame, int x, int y) override
	{
		if (frame >= MS_FRAME0)
		{
			// a frame of msscript's sheet (its frames are of several sizes: MsFrame walks them)
			const size_t pal = 42;
			size_t at = 0;
			const int side = MsFrame(frame - MS_FRAME0, &at);
			if (side <= 0)
				return;
			for (int py = 0; py < side; py++)
				for (int px = 0; px < side; px++)
				{
					const int ix = g_msSheet[at + py * side + px];
					if (ix != 255)
						Fill(x + px, y + py, 1, 1, g_msSheet[pal + ix * 3], g_msSheet[pal + ix * 3 + 1], g_msSheet[pal + ix * 3 + 2], 255);
				}
			return;
		}
		char b2[64];
		snprintf(b2, sizeof(b2), "[\"i\",%d,%d,%d],\n", frame, x, y);
		out += b2;
	}
	void Fill(int x, int y, int fw, int fh, int r, int g, int b, int a) override
	{
		char b2[96];
		snprintf(b2, sizeof(b2), "[\"f\",%d,%d,%d,%d,%d,%d,%d,%d],\n", x, y, fw, fh, r, g, b, a);
		out += b2;
	}
	void Text(int x, int y, int maxX, const char* s, int r, int g, int b) override
	{
		if (real)
		{
			// the game's font: a glyph at a time, each where the widths before it put it, and none that crosses maxX
			int cx = x;
			for (const char* p = s; *p && *p != '\n'; p++)
			{
				const int cw = FontWidth((unsigned char)*p);
				if (cx + cw > maxX)
					break;
				char one[2] = {*p, 0};
				if (*p != ' ')
					Glyph(cx, y, one, r, g, b);
				cx += cw;
			}
			return;
		}
		// cut as the engine does: stop before a glyph crosses maxX
		std::string t;
		int cx = x;
		for (const char* p = s; *p && *p != '\n'; p++)
		{
			if (cx + 8 > maxX)
				break;
			t += *p;
			cx += 8;
		}
		std::string esc;
		for (char c : t)
		{
			if (c == '"' || c == '\\')
				esc += '\\';
			if ((unsigned char)c >= 0x80)
			{
				// a byte above 127 is Latin-1 in the HUD text (0xA2 is the credit sign), written as a JSON unicode escape
				char u[8];
				snprintf(u, sizeof(u), "\\u00%02x", (unsigned char)c);
				esc += u;
				continue;
			}
			esc += c;
		}
		char b2[64];
		snprintf(b2, sizeof(b2), "[\"t\",%d,%d,\"", x, y);
		out += b2;
		out += esc;
		snprintf(b2, sizeof(b2), "\",%d,%d,%d],\n", r, g, b);
		out += b2;
	}
	int TextW(const char* s) override
	{
		if (!real)
			return (int)strlen(s) * 8;
		int n = 0;
		for (const char* p = s; *p && *p != '\n'; p++)
			n += FontWidth((unsigned char)*p);
		return n;
	}
	int CharH() override { return real ? g_fontH : 12; }
	int Width() override { return w; }
	int Height() override { return h; }

	// one glyph as an operation of its own
	void Glyph(int x, int y, const char* ch, int r, int g, int b)
	{
		char b2[64];
		const unsigned char c = (unsigned char)ch[0];
		if (c >= 0x80)
		{
			// a byte above 127 is Latin-1 in the HUD text (0xA2 is the credit sign), written as a JSON unicode escape
			snprintf(b2, sizeof(b2), "[\"t\",%d,%d,\"\\u00%02x\",%d,%d,%d],\n", x, y, c, r, g, b);
		}
		else if (c == '"' || c == '\\')
		{
			snprintf(b2, sizeof(b2), "[\"t\",%d,%d,\"\\%c\",%d,%d,%d],\n", x, y, c, r, g, b);
		}
		else
		{
			snprintf(b2, sizeof(b2), "[\"t\",%d,%d,\"%c\",%d,%d,%d],\n", x, y, c, r, g, b);
		}
		out += b2;
	}
};

struct Msg
{
	std::vector<unsigned char> b;
	Msg& Byte(int v) { b.push_back((unsigned char)v); return *this; }
	Msg& Short(int v) { b.push_back((unsigned char)(v & 255)); b.push_back((unsigned char)((v >> 8) & 255)); return *this; }
	Msg& Long(int v) { for (int i = 0; i < 4; i++) b.push_back((unsigned char)((v >> (8 * i)) & 255)); return *this; }
	Msg& Str(const char* s) { for (; *s; s++) b.push_back((unsigned char)*s); b.push_back(0); return *this; }
};

static Model Stocked(int slots, bool credits)
{
	Model md;
	{
		Msg m;
		m.Byte(INV_OPEN).Byte(credits ? 4 : 0).Short(slots).Long(500).Long(1250).Str("VOSS, ADRIAN").Str("CADET");
		md.OnInv(m.b.data(), (int)m.b.size(), 1.0f);
	}
	const char* names[] = {"Soda", "Pizza", "Hamburger", "Milk", "Beer", "Cigarette", "Zippo Lighter", "Rope", "Tape", "Flashlight", "First Aid Kit", "Phone Prepaid Card", "Permitted License", "Restricted License"};
	{
		Msg m;
		m.Byte(INV_CATALOG).Byte(14);
		for (int i = 0; i < 14; i++)
			m.Short(i + 1).Short(20).Byte(0).Str(names[i]);
		md.OnInv(m.b.data(), (int)m.b.size(), 1.0f);
	}
	{
		Msg m;
		m.Byte(INV_SLOTS).Short(0).Byte(14);
		const int n[14] = {3, 2, 1, 2, 6, 12, 1, 1, 1, 1, 2, 1, 1, 1};
		for (int i = 0; i < 14; i++)
			m.Short(i + 1).Short(n[i]);
		md.OnInv(m.b.data(), (int)m.b.size(), 1.0f);
	}
	{
		Msg m;
		m.Byte(INV_DESC).Short(4).Str("A box of milk, it heals 15 hunger and, with thirst on, 30 thirst.");
		md.OnInv(m.b.data(), (int)m.b.size(), 1.0f);
		Msg r;
		r.Byte(INV_RESERVE).Short(4).Byte(1).Short(6);
		md.OnInv(r.b.data(), (int)r.b.size(), 1.0f);
	}
	return md;
}

static void OpenTrade(Model& md, float now)
{
	Msg m;
	m.Byte(TR_OPEN).Str("KANE, MARCUS").Long(500).Byte(12).Byte(1);
	md.OnTrade(m.b.data(), (int)m.b.size(), now);
	Msg a;
	a.Byte(TR_OFFER).Byte(0).Byte(0).Short(5).Short(4).Str("");
	md.OnTrade(a.b.data(), (int)a.b.size(), now);
	Msg b;
	b.Byte(TR_OFFER).Byte(0).Byte(1).Short(11).Short(1).Str("");
	md.OnTrade(b.b.data(), (int)b.b.size(), now);
	Msg c;
	c.Byte(TR_OFFER).Byte(1).Byte(0).Short(6).Short(10).Str("Cigarette");
	md.OnTrade(c.b.data(), (int)c.b.size(), now);
	Msg d;
	d.Byte(TR_OFFER).Byte(1).Byte(1).Short(2).Short(2).Str("Pizza");
	md.OnTrade(d.b.data(), (int)d.b.size(), now);
	Msg e;
	e.Byte(TR_MONEY).Byte(0).Long(150);
	md.OnTrade(e.b.data(), (int)e.b.size(), now);
	Msg s;
	s.Byte(TR_SEAL).Byte(0).Byte(1).Byte(0);
	md.OnTrade(s.b.data(), (int)s.b.size(), now);
}

// A crafting bench beside an inventory of what the trash cans give. what: 0 empty, 1 ready (a repair kit, for three), 2 something missing, 3 at work,
// 4 a pattern with an effect and a price
static Model Bench(int what, float now)
{
	Model md;
	{
		Msg m;
		m.Byte(INV_OPEN).Byte(4).Short(64).Long(500).Long(1250).Str("VOSS, ADRIAN").Str("CADET");
		md.OnInv(m.b.data(), (int)m.b.size(), 1.0f);
	}
	const char* names[] = {"Scrap Metal", "Waste Oil", "Empty Can", "Dirty Rag", "Dead Battery", "Lighter", "Soda", "Tape", "Broken Bottle", "Old Newspaper",
		"Flashlight", "First Aid Kit", "Repair Kit", "Lockpick", "Rope", "Water Bottle"};
	const int kinds = (int)(sizeof(names) / sizeof(names[0]));
	for (int at = 0; at < kinds; at += 8)
	{
		Msg m;
		m.Byte(INV_CATALOG).Byte(8);
		for (int i = at; i < at + 8; i++)
			m.Short(i + 1).Short(20).Byte(0).Str(names[i]);
		md.OnInv(m.b.data(), (int)m.b.size(), 1.0f);
	}
	{
		Msg m;
		m.Byte(INV_SLOTS).Short(0).Byte(12);
		const int n[12] = {14, 3, 9, 5, 2, 1, 4, 2, 6, 3, 1, 1};
		for (int i = 0; i < 12; i++)
			m.Short(i + 1).Short(n[i]);
		md.OnInv(m.b.data(), (int)m.b.size(), 1.0f);
	}
	Craft& c = md.craft;
	c.open = true;
	strcpy(c.name, "Crafting Bench");
	c.level = 12;
	c.levelPct = 40;
	struct R
	{
		const char* name;
		int kind, state;
		const char* need;
	};
	const R list[] = {{"Repair Kit", 13, 0, ""}, {"Flashlight", 11, 0, ""}, {"Field Dressing", 0, 0, ""}, {"Rope", 15, 0, ""}, {"Filtered Water", 16, 0, ""},
		{"Tape", 8, 1, "NEEDS 2 OLD NEWSPAPER"}, {"First Aid Kit", 12, 1, "NEEDS 1 DIRTY RAG"}, {"Lockpick", 14, 2, "CRAFTING 15"},
		{"Electric Lockpick", 14, 2, "CRAFTING 30"}, {"Armor Plate", 1, 2, "CRAFTING 40"}};
	c.nrecipes = (int)(sizeof(list) / sizeof(list[0]));
	for (int i = 0; i < c.nrecipes; i++)
	{
		strcpy(c.recipes[i].name, list[i].name);
		c.recipes[i].kind = list[i].kind;
		c.recipes[i].state = list[i].state;
		strcpy(c.recipes[i].need, list[i].need);
	}
	auto put = [&](int tile, int kind, int n) {
		c.grid[tile].kind = kind;
		c.grid[tile].n = n;
		md.cells[kind - 1].reserved += n;
	};
	if (what == 1 || what == 3)
	{
		put(0, 1, 12);
		put(1, 2, 3);
		put(3, 6, 1);
		c.match = true;
		strcpy(c.what, "Repair Kit");
		c.outKind = 13;
		c.outN = 1;
		c.times = 3;
		c.secs = 8;
		c.chance = 94;
	}
	if (what == 3)
	{
		c.workFrom = now - 5.0f;
		c.workTo = now + 3.0f;
		c.workLeft = 3;
	}
	if (what == 2)
	{
		put(0, 5, 1);
		put(1, 1, 2);
		put(2, 8, 1);
		c.match = true;
		strcpy(c.what, "Lockpick");
		c.outKind = 14;
		c.outN = 1;
		c.times = 1;
		c.secs = 15;
		c.chance = 60;
		c.needLevel = 15;
		strcpy(c.why, "YOUR CRAFTING LEVEL IS TOO LOW");
	}
	if (what == 4)
	{
		put(0, 4, 2);
		put(2, 4, 2);
		put(4, 7, 2);
		c.match = true;
		strcpy(c.what, "Field Dressing");
		strcpy(c.effect, "25 HEALTH");
		c.times = 2;
		c.secs = 4;
		c.chance = 100;
		c.price = 20;
	}
	return md;
}

static void Write(const char* dir, const char* name, Recorder& r, int w, int h)
{
	std::string path = std::string(dir) + "\\" + name + ".json";
	FILE* f = fopen(path.c_str(), "wb");
	if (!f)
	{
		printf("cannot write %s\n", path.c_str());
		return;
	}
	fprintf(f, "{\"w\":%d,\"h\":%d,\"ops\":[\n%s[\"f\",0,0,0,0,0,0,0,0]]}\n", w, h, r.out.c_str());
	fclose(f);
	printf("wrote %s (%d bytes of operations)\n", path.c_str(), (int)r.out.size());
}

// Set by render_arpinv_v2.cpp: it draws the scene in the new look instead
static bool (*g_scene)(const char* name, int w, int h, Model& md, Ui& ui, float now) = nullptr;

static void Scene(const char* dir, const char* name, int w, int h, Model& md, Ui& ui, float now, bool realFont = false)
{
	if (g_scene && g_scene(name, w, h, md, ui, now))
		return;
	Recorder rec(w, h, realFont);
	InvPainter p(rec, md, ui, now);
	p.DrawAll();
	Write(dir, name, rec, w, h);
}

static Near FakeNear1 = {7, "KANE, MARCUS"};
static int NearHook(Near* out, int max)
{
	int n = 0;
	if (max > 0)
		out[n++] = FakeNear1;
	if (max > 1)
	{
		out[n].index = 12;
		strcpy(out[n].name, "REED, JOHN");
		n++;
	}
	return n;
}

int main(int argc, char** argv)
{
	const char* dir = argc > 1 ? argv[1] : ".";
	LoadIcons();
	LoadMsIcons();
	printf("msscript's sheet: %d names, %d bytes\n", (int)g_msIcons.size(), (int)g_msSheet.size());
	const bool font = LoadGameFont();
	printf("the game's HUD font: %s\n", font ? "read (creditsfont)" : "not found, the scenes with it use 8 x 12");
	g_nearPlayers = NearHook;
	g_textW = [](const char* s) { return (int)strlen(s) * 8; };

	// 1. the plain window, credits, a cell selected, one cell held by an exchange
	{
		Model md = Stocked(32, true);
		Ui ui;
		ui.selected = 3;
		ui.hover = 4;
		Msg n;
		n.Byte(INV_NOTE).Byte(0).Str("You have picked up 2 Soda.");
		md.OnInv(n.b.data(), (int)n.b.size(), 5.0f);
		Scene(dir, "01_inventory_1280x720", 1280, 720, md, ui, 6.0f);
		Scene(dir, "02_inventory_800x600", 800, 600, md, ui, 6.0f);
		Scene(dir, "03_inventory_640x480", 640, 480, md, ui, 6.0f);
	}
	// 4. full, cash wording
	{
		Model md = Stocked(14, false);
		Ui ui;
		ui.selected = 5;
		Msg n;
		n.Byte(INV_NOTE).Byte(1).Str("Your inventory is full.");
		md.OnInv(n.b.data(), (int)n.b.size(), 5.0f);
		Scene(dir, "04_inventory_full_cash", 1280, 720, md, ui, 6.0f);
	}
	// 5. the menu of a stack, 6. the split box, 7. the list of players, 8. a tile being dragged out of the window
	{
		Model md = Stocked(32, true);
		Ui ui;
		InvLayout L = BuildLayout(md, 1280, 720, 12, 0);
		const IRect c = L.CellRect(4);
		ui.MouseMove(md, L, c.x + 20, c.y + 20);
		ui.MouseDown(md, L, 1, c.x + 20, c.y + 20, 10.0f);
		ui.MouseMove(md, L, ui.popupRect.x + 20, ui.popupRect.y + 6 + 1 * 20 + 4);
		Scene(dir, "05_context_menu", 1280, 720, md, ui, 11.0f);
		ui.ClosePopup();
		ui.OpenSplit(md, L, 5);
		Scene(dir, "06_split_box", 1280, 720, md, ui, 11.0f);
		ui.ClosePopup();
		ui.selected = 12;
		ui.OpenPlayers(L, 12, MI_SHOW);
		Scene(dir, "07_show_to_list", 1280, 720, md, ui, 11.0f);
		ui.ClosePopup();
		const IRect d = L.CellRect(5);
		ui.shift = false;
		ui.MouseMove(md, L, d.x + 20, d.y + 20);
		ui.MouseDown(md, L, 0, d.x + 20, d.y + 20, 12.0f);
		ui.MouseMove(md, L, L.win.R() + 60, L.win.y + 80);
		Scene(dir, "08_drag_to_drop", 1280, 720, md, ui, 12.5f);
	}
	// 9. the exchange
	{
		Model md = Stocked(32, true);
		OpenTrade(md, 20.0f);
		Ui ui;
		InvLayout L = BuildLayout(md, 1280, 720, 12, 0);
		ui.selected = 1;
		ui.mx = L.sealBtn.x + 10;
		ui.my = L.sealBtn.y + 10;
		Scene(dir, "09_exchange_1280x720", 1280, 720, md, ui, 25.0f);
		Scene(dir, "10_exchange_1024x768", 1024, 768, md, ui, 25.0f);
		Scene(dir, "11_exchange_800x600", 800, 600, md, ui, 25.0f);
		ui.editMoney = true;
		strcpy(ui.moneyText, "12");
		Scene(dir, "12_exchange_money_edit", 1280, 720, md, ui, 25.0f);
		Msg done;
		done.Byte(TR_CLOSE).Byte(TC_DONE).Str("VOSS RECEIVES: Cigarette x10, Pizza x2|KANE RECEIVES: Beer x4, First Aid Kit x1, \xA2" "150");
		md.OnTrade(done.b.data(), (int)done.b.size(), 26.0f);
		Scene(dir, "13_exchange_complete", 1280, 720, md, ui, 27.0f);
	}
	// 14. the invitation, window closed
	{
		Model md = Stocked(32, true);
		md.open = false;
		Msg inv;
		inv.Byte(TR_INVITE).Byte(12).Str("Kane, Marcus");
		md.OnTrade(inv.b.data(), (int)inv.b.size(), 30.0f);
		Ui ui;
		Scene(dir, "14_invitation", 1280, 720, md, ui, 33.0f);
	}
	// 15 to 20. the search of a handcuffed player
	{
		Model md = Stocked(32, true);
		{
			Msg m;
			m.Byte(SR_OPEN).Byte(0).Short(32).Str("KANE, MARCUS");
			md.OnSearch(m.b.data(), (int)m.b.size(), 40.0f);
			Msg s;
			s.Byte(SR_SLOTS).Short(0).Byte(12);
			const int k[12] = {1, 2, 0, 9, 6, 7, 0, 0, 13, 3, 10, 11};
			const int n[12] = {20, 3, 0, 2, 10, 1, 0, 0, 1, 1, 4, 2};
			for (int i = 0; i < 12; i++)
				s.Short(k[i]).Short(n[i]);
			md.OnSearch(s.b.data(), (int)s.b.size(), 40.0f);
			Msg t;
			t.Byte(SR_NOTE).Byte(0).Str("You took 3 Soda.");
			md.OnSearch(t.b.data(), (int)t.b.size(), 41.0f);
			Msg mo;
			mo.Byte(SR_MONEY).Long(1250);
			md.OnSearch(mo.b.data(), (int)mo.b.size(), 41.0f);
		}
		Ui ui;
		InvLayout L = BuildLayout(md, 1280, 720, 12, 0, 0);
		ui.sSelected = 1;
		ui.selected = 4;
		ui.mx = L.SCellRect(3).x + 10;
		ui.my = L.SCellRect(3).y + 10;
		ui.sHover = 3;
		Scene(dir, "15_search_1280x720", 1280, 720, md, ui, 42.0f);
		Scene(dir, "16_search_1024x768", 1024, 768, md, ui, 42.0f);
		Scene(dir, "17_search_800x600", 800, 600, md, ui, 42.0f);
		Scene(dir, "18_search_640x480", 640, 480, md, ui, 42.0f);

		// the menu of a stack of his, and the box that asks how many
		Ui mu;
		const IRect c = L.SCellRect(0);
		mu.MouseMove(md, L, c.x + 20, c.y + 20);
		mu.MouseDown(md, L, 1, c.x + 20, c.y + 20, 50.0f);
		mu.MouseMove(md, L, mu.popupRect.x + 20, mu.popupRect.y + 6 + 1 * 20 + 4);
		Scene(dir, "19_search_menu", 1280, 720, md, mu, 51.0f);
		mu.ClosePopup();
		mu.OpenContextTheirs(md, L, 0, c.x + 20, c.y + 20);
		mu.OpenTake(md, L, 0);
		Scene(dir, "20_search_take_box", 1280, 720, md, mu, 52.0f);

		// one of his tiles dragged onto the inventory
		Ui du;
		const IRect d = L.SCellRect(4);
		du.shift = false;
		du.MouseMove(md, L, d.x + 20, d.y + 20);
		du.MouseDown(md, L, 0, d.x + 20, d.y + 20, 60.0f);
		du.MouseMove(md, L, L.win.x + 200, L.win.y + 150);
		Scene(dir, "21_search_drag", 1280, 720, md, du, 61.0f);

		// the windows dragged by their title bars: the inventory to the left and down, his window up and to the right
		Ui gu;
		gu.win.dx[0] = -120;
		gu.win.dy[0] = 40;
		gu.win.dx[2] = 90;
		gu.win.dy[2] = -30;
		Scene(dir, "27_search_windows_dragged", 1280, 720, md, gu, 62.0f);

		// nothing in his wallet: the buttons are dead
		Model poor = md;
		Msg zero;
		zero.Byte(SR_MONEY).Long(0);
		poor.OnSearch(zero.b.data(), (int)zero.b.size(), 63.0f);
		Ui pu;
		Scene(dir, "28_search_no_money", 1280, 720, poor, pu, 64.0f);
	}
	// 22. a handcuffed player with nothing on him, 23. a long grid over capacity (the arrows), scrolled
	{
		Model md = Stocked(32, true);
		Msg m;
		m.Byte(SR_OPEN).Byte(0).Short(32).Str("REED, JOHN");
		md.OnSearch(m.b.data(), (int)m.b.size(), 70.0f);
		Msg t;
		t.Byte(SR_NOTE).Byte(0).Str("He has nothing on him.");
		md.OnSearch(t.b.data(), (int)t.b.size(), 70.0f);
		Ui ui;
		Scene(dir, "22_search_nothing", 1280, 720, md, ui, 71.0f);

		Model big = Stocked(32, true);
		Msg o;
		o.Byte(SR_OPEN).Byte(1).Short(96).Str("A LONG NAME, ADRIAN VOSS THE SECOND");
		big.OnSearch(o.b.data(), (int)o.b.size(), 72.0f);
		Msg s;
		s.Byte(SR_SLOTS).Short(0).Byte(40);
		for (int i = 0; i < 40; i++)
			s.Short((i % 3 == 2) ? 0 : (i % 14) + 1).Short((i % 3 == 2) ? 0 : 1 + (i * 7) % 15);
		big.OnSearch(s.b.data(), (int)s.b.size(), 72.0f);
		Ui bu;
		bu.sScroll = 2;
		bu.sSelected = 14;
		Scene(dir, "23_search_long_over_capacity", 1280, 720, big, bu, 73.0f);
	}
	// 29 to 32. The owner's screen, with the game's own font (creditsfont, 19 pixels high): the 96 pixel tiles with a picture and the name under it, the header's CREDITS
	// (arp_h9_credits 1) and WALLET with the dollar sign (0), a 48 pixel tile of a screen under 700 pixels high, which holds the picture alone, and an exchange
	{
		Model md = Stocked(32, true);
		Ui ui;
		ui.selected = 9; // the Flashlight
		ui.hover = 3;
		Scene(dir, "29_inventory_1920x1080_credits_real_font", 1920, 1080, md, ui, 6.0f, true);
		Model cash = Stocked(32, false);
		Scene(dir, "30_inventory_1920x1080_cash_real_font", 1920, 1080, cash, ui, 6.0f, true);
		Scene(dir, "31_inventory_800x600_credits_real_font", 800, 600, md, ui, 6.0f, true);
		OpenTrade(md, 20.0f);
		Scene(dir, "32_exchange_1920x1080_real_font", 1920, 1080, md, ui, 25.0f, true);
	}
	// 33 to 36. An adventure map (msscript's MSInv beside H9Inv): rolled gear's tier on its tile's border and in the panel with its rating, stats and perks,
	// the markers of what is wielded and worn, the class, level and power in the title, and msscript's own pictures where H9's sheet has none
	{
		Model md;
		{
			Msg m;
			m.Byte(INV_OPEN).Byte(4).Short(32).Long(1340).Long(0).Str("Deoroot").Str("Novice"); // credits, as msscript's server opens it
			md.OnInv(m.b.data(), (int)m.b.size(), 1.0f);
		}
		struct It
		{
			int id;
			const char* name;
			int tier; // 0 plain, 1 Worn .. 5 Singular
			const char* pic;
			int n, marks;
		};
		// the names msscript's server gives (HAVOC 9's own for Classic's items: msscript/src/plugin/itemmodels.cpp)
		const It items[] = {{961, "Fine AK47 (equipped)", 3, "AK47", 1, 1}, {1001, "Combat Machete (equipped)", 0, "Combat Machete", 1, 1},
			{963, "Prized Light Plate Carrier (equipped)", 4, "Light Plate Carrier", 1, 2}, {964, "Singular Laser Rifle", 5, "Laser Rifle", 1, 0},
			{965, "Worn Combat Knife", 1, "Combat Knife", 1, 0}, {966, "Sound Beretta 92F", 2, "Beretta 92F", 1, 0}, {7, "Ration Bar", 0, "Ration Bar", 4, 0},
			{8, "Trauma Kit", 0, "Trauma Kit", 2, 0}, {9, "Can of Beer", 0, "Can of Beer", 1, 0}, {10, "Bypass Tool", 0, "Bypass Tool", 3, 0},
			{11, "Shock Baton", 0, "Shock Baton", 1, 0}, {12, "Field Medkit", 0, "Field Medkit", 2, 0}, {13, "Heavy Ammo", 0, "Heavy Ammo", 60, 0},
			{14, "Stim Injector", 0, "Stim Injector", 5, 0}, {15, "Thermal Shield Cell", 0, "Thermal Shield Cell", 1, 0}, {16, "Canteen of Rotgut", 0, "Canteen of Rotgut", 1, 0}};
		const int count = (int)(sizeof(items) / sizeof(items[0]));
		{
			Msg m;
			m.Byte(INV_CATALOG).Byte(count);
			for (int i = 0; i < count; i++)
				m.Short(items[i].id).Short(items[i].tier ? 1 : 20).Byte(0).Str(items[i].name);
			md.OnInv(m.b.data(), (int)m.b.size(), 1.0f);
		}
		{
			Msg m;
			m.Byte(MS_TIERS).Byte(5);
			const int c[5][3] = {{160, 160, 160}, {60, 220, 60}, {60, 120, 255}, {170, 60, 230}, {255, 200, 40}};
			const char* n[5] = {"Worn", "Sound", "Fine", "Prized", "Singular"};
			for (int i = 0; i < 5; i++)
				m.Byte(c[i][0]).Byte(c[i][1]).Byte(c[i][2]).Str(n[i]);
			md.OnMs(m.b.data(), (int)m.b.size(), 1.0f);
			Msg h;
			h.Byte(MS_HEAD).Byte(3).Short(87).Byte(0).Str("Heavy");
			md.OnMs(h.b.data(), (int)h.b.size(), 1.0f);
			Msg k;
			k.Byte(MS_KINDS).Byte(count);
			for (int i = 0; i < count; i++)
				k.Short(items[i].id).Byte(items[i].tier).Str(items[i].pic);
			md.OnMs(k.b.data(), (int)k.b.size(), 1.0f);
		}
		{
			Msg s;
			s.Byte(INV_SLOTS).Short(0).Byte(count);
			for (int i = 0; i < count; i++)
				s.Short(items[i].id).Short(items[i].n);
			md.OnInv(s.b.data(), (int)s.b.size(), 1.0f);
			Msg mk;
			mk.Byte(MS_MARKS).Short(0).Byte(count);
			for (int i = 0; i < count; i++)
				mk.Byte(items[i].marks);
			md.OnMs(mk.b.data(), (int)mk.b.size(), 1.0f);
		}
		{
			Msg d;
			d.Byte(MS_DETAIL).Short(961).Byte(3).Short(132).Byte(1).Str("+7% damage");
			md.OnMs(d.b.data(), (int)d.b.size(), 2.0f);
			Msg p;
			p.Byte(MS_PERK).Short(961).Byte(0).Str("Opening Shot").Str("+80% on the first hit after 3 s");
			md.OnMs(p.b.data(), (int)p.b.size(), 2.0f);
			Msg q;
			q.Byte(INV_DESC).Short(961).Str("The Kalashnikov rifle, as reliable as it is loud.");
			md.OnInv(q.b.data(), (int)q.b.size(), 2.0f);
			Msg v;
			v.Byte(MS_DETAIL).Short(963).Byte(4).Short(178).Byte(2).Str("+11% protection").Str("+1.4 health a second, unhurt");
			md.OnMs(v.b.data(), (int)v.b.size(), 2.0f);
			Msg w;
			w.Byte(MS_PERK).Short(963).Byte(0).Str("Last Stand").Str("-30% damage taken below 25% health");
			md.OnMs(w.b.data(), (int)w.b.size(), 2.0f);
			Msg x;
			x.Byte(MS_PERK).Short(963).Byte(1).Str("Fortune").Str("+50% credits from kills");
			md.OnMs(x.b.data(), (int)x.b.size(), 2.0f);
			Msg y;
			y.Byte(INV_DESC).Short(963).Str("A vest of nylon webbing with pouches. It gives little protection.");
			md.OnInv(y.b.data(), (int)y.b.size(), 2.0f);
		}
		Ui ui;
		ui.selected = 0;
		ui.hover = 3;
		Scene(dir, "33_adventure_1920x1080_real_font", 1920, 1080, md, ui, 3.0f, true);
		Scene(dir, "34_adventure_1280x720", 1280, 720, md, ui, 3.0f);
		// 40 to 46. the crafting bench
		{
			Ui bu;
			bu.win.rollable = true;
			const char* what[5] = {"empty", "ready", "level", "working", "pattern"};
			for (int i = 0; i < 5; i++)
			{
				Model b = Bench(i, 50.0f);
				bu.cSelected = i == 0 ? -1 : i == 2 ? 7 : i == 4 ? 2 : 0;
				if (i == 3)
				{
					Msg n;
					n.Byte(INV_NOTE).Byte(0).Str("You made a Repair Kit.   Crafting +20");
					b.OnInv(n.b.data(), (int)n.b.size(), 49.0f);
				}
				char name[64];
				snprintf(name, sizeof(name), "4%d_bench_%s_1920x1080", i, what[i]);
				Scene(dir, name, 1920, 1080, b, bu, 50.0f, true);
			}
			Model b = Bench(1, 50.0f);
			bu.cSelected = 0;
			Scene(dir, "45_bench_1280x720", 1280, 720, b, bu, 50.0f, true);
			Scene(dir, "46_bench_800x600", 800, 600, b, bu, 50.0f, true);
			// crafted gear: the most there is to say of a result
			Craft& g = b.craft;
			strcpy(g.what, "Rebuild: Laser Rifle");
			strcpy(g.effect, "FINE 40% / PRIZED 60%, CONDITION 85%");
			g.needLevel = 8;
			g.price = 250;
			g.secs = 25;
			Scene(dir, "47_bench_gear_1920x1080", 1920, 1080, b, bu, 50.0f, true);
			Scene(dir, "48_bench_gear_1280x720", 1280, 720, b, bu, 50.0f, true);
			Scene(dir, "49_bench_gear_800x600", 800, 600, b, bu, 50.0f, true);
		}
		ui.selected = 2;
		Scene(dir, "35_adventure_armour_1920x1080_real_font", 1920, 1080, md, ui, 3.0f, true);
		Scene(dir, "36_adventure_640x480", 640, 480, md, ui, 3.0f);
		// 50 to 53. the body's column with implants, the load, the two bags, and the windows rolled up
		{
			Model b = md;
			b.slots = 40;
			b.carry.shown = true;
			b.carry.load = 225;
			b.carry.cap = 550;
			b.carry.slow = 70;
			b.ms.imp.told = true;
			b.ms.imp.capacity = 100;
			b.ms.imp.used = 48;
			const char* imp[4] = {"Chrono Core", "Scanner Eye", "Kerenzikov", "Subdermal Plating"};
			const int slot[4] = {0, 1, 4, 6}, tier[4] = {4, 0, 3, 0};
			for (int i = 0; i < 4; i++)
			{
				b.SetKind(1200 + i, 1, imp[i])->tier = tier[i];
				b.cells[16 + i].kind = 1200 + i;
				b.cells[16 + i].n = 1;
				b.cells[16 + i].marks = MARK_INSTALLED;
				b.ms.imp.cell[slot[i]] = 16 + i;
				b.ms.imp.item[slot[i]] = 1200 + i;
			}
			b.cells[0].attach = CELL_ATTACH_TOLD | ATTACH_SILENCER | ATTACH_SCOPE;
			Ui bu;
			bu.win.rollable = true;
			bu.selected = 0;
			bu.hoverSlot = 4;
			Msg n;
			n.Byte(INV_NOTE).Byte(0).Str("You have picked up 6 Titanium Ore.");
			b.OnInv(n.b.data(), (int)n.b.size(), 2.5f);
			Scene(dir, "50_implants_1920x1080", 1920, 1080, b, bu, 3.0f, true);
			Scene(dir, "51_implants_1280x720", 1280, 720, b, bu, 3.0f, true);
			b.ms.bags = true;
			b.ms.bag = 1;
			strcpy(b.ms.bagName[0], "ADVENTURE");
			strcpy(b.ms.bagName[1], "ROLEPLAY");
			Scene(dir, "52_bags_1024x768", 1024, 768, b, bu, 3.0f, true);
			bu.win.rolled[0] = true;
			Scene(dir, "53_rolled_1920x1080", 1920, 1080, b, bu, 3.0f, true);
		}
	}
	return 0;
}
