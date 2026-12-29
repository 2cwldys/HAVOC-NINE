// The harness of Roleplay's and Adventure's inventory for broken names: every name a server can send (of items, pictures, tiers, players, jobs, perks,
// recipes), as wrong as it can be, goes through the messages the game reads and is drawn in both looks, in every window there is (inventory, exchange,
// search, bench, menus, a tile held in the hand, rolled up). It needs no game:
//   cl /std:c++17 /EHsc /I.. arpinv_names_test.cpp ..\h9_cmdui.cpp && arpinv_names_test.exe <H9XASH\ts folder> [seed] [rounds]
//
// What draws is strict (StrictGfx, StrictCanvas): a file is asked for by a name that is one of the game's own, every word has an end and only letters
// the font has, every corner is a number, every texture is one that was made, and what Exact switched on is switched off again. Every message ends at a
// page nobody may read, so that a reader that runs past its end stops the harness at once.
//
// Why it is here: 2026-12-29 the game ended when an inventory with a tiered item was opened. No name was broken: h9_arpinv.obj was older than
// h9_cmdui.h and called LoadFile where the source says Exact. The build may not do that again (common/h9_same_headers.h, reTS/CMakeLists.txt); this
// harness holds the other half: whatever the names are, the painter asks for nothing it should not.
#include "cmdui_raster.h"
#include "../h9_arpinv_v2.h"
#pragma push_macro("main")
#undef main
#define main old_main
#include "test_arpinv.cpp"
#pragma pop_macro("main")

#include <math.h>
#include <set>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <sys/mman.h>
#endif

static const char* g_name = ""; // the name being tried, for a failure's line
static void Wrong(const char* what, const char* more = "")
{
	g_checks++;
	if (++g_fails > 40)
		return;
	printf("FAIL %s%s, with the name \"", what, more);
	for (const char* c = g_name; *c && c < g_name + 60; c++)
		(*c >= 32 && *c < 127) ? printf("%c", *c) : printf("\\x%02x", (unsigned char)*c);
	printf("\"\n");
}
#define SURE(cond, what) ((cond) ? (void)g_checks++ : Wrong(what))

// Words on their way to the screen: they end, and the font has every letter
static void Words(const char* s, const char* where)
{
	if ((uintptr_t)s < 256)
		return Wrong("no words at all in ", where);
	size_t n = 0;
	for (; s[n] && n < 1024; n++)
		if (((unsigned char)s[n] < 32 && s[n] != '\n') || ((unsigned char)s[n] > 126 && (unsigned char)s[n] != 0xA2))
			return Wrong("a letter the font has not in ", where);
	SURE(n < 1024, "words without an end");
}

struct StrictGfx : RasterGfx
{
	std::string ts;
	std::set<std::string> asked;
	bool exact = false;
	int tris = 0;
	StrictGfx(int w, int h, const char* t) : RasterGfx(w, h, (std::string(t) + "/resource/fonts/h9ui").c_str()), ts(t) {}
	bool LoadFile(const char* file, std::vector<uint8_t>& out) override
	{
		if ((uintptr_t)file < 256)
		{
			Wrong("a file is asked for with no name");
			return false;
		}
		Words(file, "a file's name");
		const bool ours = !strcmp(file, "sprites/h9_arpicons.spr") || !strcmp(file, "sprites/ms_icons.spr") || !strcmp(file, "sprites/h9_attach.spr") ||
			(!strstr(file, "..") && strlen(file) > 4 && (!strcmp(file + strlen(file) - 4, ".ttf") || !strcmp(file + strlen(file) - 4, ".otf") || !strncmp(file, "resource/fonts/h9ui/", 20)));
		SURE(ours, "a file is asked for that is none of the window's");
		asked.insert(file);
		if (strncmp(file, "sprites/", 8))
			return RasterGfx::LoadFile(file, out);
		const std::string keep = fontDir;
		fontDir = ts + "/sprites";
		const bool ok = RasterGfx::LoadFile(file, out);
		fontDir = keep;
		return ok;
	}
	int Upload(const char* name, int w, int h, const uint8_t* rgba) override
	{
		Words(name, "a texture's name");
		SURE(w > 0 && h > 0 && w <= 8192 && h <= 8192 && rgba, "a texture with no picture");
		return RasterGfx::Upload(name, w, h, rgba);
	}
	void Exact(bool on) override { exact = on; }
	void Tris(int tex, const cmdui::Vtx* v, int n, bool) override // checked, not painted: thousands of windows are drawn here
	{
		bool good = tex >= 0 && tex <= (int)texs.size() && n >= 0 && n % 3 == 0;
		for (int i = 0; good && i < n; i++)
			good = isfinite(v[i].x) && isfinite(v[i].y) && isfinite(v[i].u) && isfinite(v[i].v) && fabsf(v[i].x) < 1e5f && fabsf(v[i].y) < 1e5f;
		SURE(good, "a triangle that is none");
		tris += n / 3;
	}
	int PlainText(int x, int, int, const char* s, cmdui::Rgb) override
	{
		Words(s, "plain words");
		return x;
	}
};

struct StrictCanvas : InvCanvas
{
	int w, h;
	const IconList &h9, &ms;
	int nh9, nms;
	StrictCanvas(int W, int H, const IconList& a, int na, const IconList& b, int nb) : w(W), h(H), h9(a), ms(b), nh9(na), nms(nb) {}
	void Fill(int, int, int, int, int, int, int, int) override {}
	void Text(int, int, int, const char* s, int, int, int) override { Words(s, "the old look's words"); }
	int TextW(const char* s) override
	{
		Words(s, "measured words");
		return (int)strlen(s) * 7;
	}
	int CharH() override { return 12; }
	int Width() override { return w; }
	int Height() override { return h; }
	int IconFrame(const char* name) override { return Known(h9.Find(name), nh9); }
	int MsIconFrame(const char* name) override { return Known(ms.Find(name), nms); }
	int MsIconSide(int frame) override { return frame >= 0 && frame < nms ? 32 : 0; }
	void Icon(int frame, int, int) override { SURE(frame >= 0 && (frame < nh9 || (frame >= MS_FRAME0 && frame < MS_FRAME0 + nms)), "a picture the sheet has not"); }
	bool AttachIcon(int index, int, int) override
	{
		SURE(index >= 0 && index < TILE_ICONS, "a mark the sheet has not");
		return true;
	}
	static int Known(int f, int n)
	{
		SURE(f >= -1 && f < n, "a frame the sheet has not");
		return f;
	}
};

// A message whose last byte is the last one before a page that may not be read
struct Fence
{
	unsigned char* at = nullptr;
	size_t page = 65536;
	Fence()
	{
#ifdef _WIN32
		at = (unsigned char*)VirtualAlloc(nullptr, page * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
		DWORD was;
		if (at && !VirtualProtect(at + page, page, PAGE_NOACCESS, &was))
			at = nullptr;
#else
		void* p = mmap(nullptr, page * 2, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (p != MAP_FAILED && 0 == mprotect((char*)p + page, page, PROT_NONE))
			at = (unsigned char*)p;
#endif
	}
	const void* Put(const std::vector<unsigned char>& b)
	{
		unsigned char* p = at + page - b.size();
		if (!b.empty())
			memcpy(p, b.data(), b.size());
		return p;
	}
};
static Fence g_fence;

enum Chan { C_INV, C_MS, C_TRADE, C_SEARCH, C_CRAFT };
struct Sent
{
	Chan c;
	Msg m;
};
static void Give(Model& md, Chan c, const std::vector<unsigned char>& b, float now)
{
	if (b.size() > g_fence.page)
		return;
	const void* p = g_fence.Put(b);
	const int n = (int)b.size();
	switch (c)
	{
	case C_INV: md.OnInv(p, n, now); break;
	case C_MS: md.OnMs(p, n, now); break;
	case C_TRADE: md.OnTrade(p, n, now); break;
	case C_SEARCH: md.OnSearch(p, n, now); break;
	case C_CRAFT: md.OnCraft(p, n, now); break;
	}
}

// Everything a server says, with one name in every place a name has: what stands beside the inventory: 0 nothing, 1 exchange, 2 search, 3 bench
static std::vector<Sent> Everything(const char* nm, int beside, int tier)
{
	std::vector<Sent> v;
	auto Add = [&](Chan c, const Msg& m) { v.push_back({c, m}); };
	Msg open, cat, slots, res, desc, note, carry, tiers, head, kinds, marks, att;
	open.Byte(INV_OPEN).Byte(4).Short(32).Long(500).Long(1250).Str(nm).Str(nm);
	Add(C_INV, open);
	cat.Byte(INV_CATALOG).Byte(4);
	for (int i = 1; i <= 4; i++)
		cat.Short(i).Short(20).Byte(i == 2 ? 15 : 0).Str(i == 4 ? "Soda" : nm);
	Add(C_INV, cat);
	slots.Byte(INV_SLOTS).Short(0).Byte(6);
	for (int i = 0; i < 6; i++)
		slots.Short(i < 4 ? i + 1 : (i == 4 ? 0 : 999)).Short(i + 1); // the last is of a kind nobody named
	Add(C_INV, slots);
	res.Byte(INV_RESERVE).Short(2).Byte(1).Short(1);
	Add(C_INV, res);
	carry.Byte(INV_CARRY).Byte(1).Short(120).Short(300).Byte(60);
	Add(C_INV, carry);
	tiers.Byte(MS_TIERS).Byte(3);
	for (int i = 0; i < 3; i++)
		tiers.Byte(60).Byte(120).Byte(255).Str(i == 1 ? "Fine" : nm);
	Add(C_MS, tiers);
	head.Byte(MS_HEAD).Byte(3).Short(87).Byte(0).Str(nm);
	Add(C_MS, head);
	kinds.Byte(MS_KINDS).Byte(4);
	for (int i = 1; i <= 4; i++)
		kinds.Short(i).Byte(i == 3 ? 0 : tier).Str(nm);
	Add(C_MS, kinds);
	marks.Byte(MS_MARKS).Short(0).Byte(3).Byte(MARK_WIELDED).Byte(MARK_WORN).Byte(0);
	Add(C_MS, marks);
	att.Byte(MS_ATTACH).Byte(0).Short(0).Byte(2).Byte(CELL_ATTACH_TOLD | 15).Byte(CELL_ATTACH_TOLD);
	Add(C_MS, att);
	for (int i = 1; i <= 2; i++)
	{
		Msg d, p0, p1, t;
		d.Byte(MS_DETAIL).Short(i).Byte(tier).Short(132).Byte(3).Str(nm).Str("+7% damage").Str(nm);
		Add(C_MS, d);
		p0.Byte(MS_PERK).Short(i).Byte(0).Str(nm).Str(nm);
		Add(C_MS, p0);
		p1.Byte(MS_PERK).Short(i).Byte(1).Str("Bloodrush").Str(nm);
		Add(C_MS, p1);
		t.Byte(INV_DESC).Short(i).Str(nm);
		Add(C_INV, t);
	}
	note.Byte(INV_NOTE).Byte(1).Str(nm);
	Add(C_INV, note);
	if (beside == 1)
	{
		Msg inv, o;
		inv.Byte(TR_INVITE).Byte(30).Str(nm);
		Add(C_TRADE, inv);
		o.Byte(TR_OPEN).Str(nm).Long(500).Byte(8).Byte(4);
		Add(C_TRADE, o);
		for (int side = 0; side < 2; side++)
			for (int i = 0; i < 3; i++)
			{
				Msg f;
				f.Byte(TR_OFFER).Byte(side).Byte(i).Short(i + 1).Short(2).Str(nm);
				Add(C_TRADE, f);
			}
	}
	if (beside == 2)
	{
		Msg o, s, n;
		o.Byte(SR_OPEN).Byte(0).Short(40).Str(nm);
		Add(C_SEARCH, o);
		s.Byte(SR_SLOTS).Short(0).Byte(4);
		for (int i = 1; i <= 4; i++)
			s.Short(i).Short(i);
		Add(C_SEARCH, s);
		n.Byte(SR_NOTE).Byte(1).Str(nm);
		Add(C_SEARCH, n);
	}
	if (beside == 3)
	{
		Msg o, r, g, e;
		o.Byte(CO_OPEN).Byte(0).Short(3).Byte(40).Byte(4).Str(nm);
		Add(C_CRAFT, o);
		r.Byte(CO_RECIPES).Byte(0).Byte(4);
		for (int i = 0; i < 4; i++)
			r.Short(i + 1).Byte(i % 3).Str(nm).Str(nm);
		Add(C_CRAFT, r);
		g.Byte(CO_GRID);
		for (int i = 0; i < CRAFT_CELLS; i++)
			g.Short(i < 4 ? i + 1 : 0).Short(i < 4 ? 2 : 0);
		Add(C_CRAFT, g);
		e.Byte(CO_RESULT).Byte(1).Short(1).Short(1).Short(2).Short(10).Byte(90).Long(50).Byte(2).Str(nm).Str(nm).Str(nm);
		Add(C_CRAFT, e);
	}
	return v;
}

struct Screen
{
	StrictGfx gfx;
	cmdui::Ui cu;
	StrictCanvas canvas;
	Screen(int w, int h, const char* ts, const IconList& a, int na, const IconList& b, int nb) : gfx(w, h, ts), cu(gfx), canvas(w, h, a, na, b, nb) {}
	void Draw(const Model& md, const Ui& ui, float now, bool newLook)
	{
		g_layoutNew = newLook ? LayoutNew : nullptr;
		if (newLook)
		{
			cu.Begin(1.0f, now);
			InvPainterNew p(cu, canvas, md, ui, now);
			p.DrawAll();
			SURE(!gfx.exact, "a tier's colour stays switched on");
		}
		else
		{
			InvPainter p(canvas, md, ui, now);
			p.DrawAll();
		}
	}
	// the window as a player has it: nothing chosen, each kind of tile chosen and under the mouse, a menu open, a tile in the hand, rolled up
	void Handle(Model& md, bool newLook, float now)
	{
		Ui ui;
		ui.win.rollable = true;
		Draw(md, ui, now, newLook);
		g_layoutNew = newLook ? LayoutNew : nullptr;
		for (int cell = 0; cell < 6; cell++)
		{
			const InvLayout L = BuildLayout(md, gfx.W, gfx.H, 12, ui.scroll, ui.sScroll, &ui.win);
			const IRect r = L.CellRect(cell);
			const int x = r.x + r.w / 2, y = r.y + r.h / 2;
			ui.MouseMove(md, L, x, y);
			ui.MouseDown(md, L, 0, x, y, now);
			ui.MouseUp(md, L, 0, x, y, now);
			ui.nout = 0;
			Draw(md, ui, now, newLook);
		}
		for (int button = 1; button <= 2; button++)
		{
			const InvLayout L = BuildLayout(md, gfx.W, gfx.H, 12, ui.scroll, ui.sScroll, &ui.win);
			const IRect r = L.CellRect(0);
			ui.MouseMove(md, L, r.x + 9, r.y + 9);
			ui.MouseDown(md, L, button, r.x + 9, r.y + 9, now);
			ui.MouseUp(md, L, button, r.x + 9, r.y + 9, now);
			ui.nout = 0;
			Draw(md, ui, now, newLook);
		}
		Ui hand;
		hand.win.rollable = true;
		{
			const InvLayout L = BuildLayout(md, gfx.W, gfx.H, 12, 0, 0, &hand.win);
			const IRect r = L.CellRect(0);
			hand.MouseMove(md, L, r.x + 9, r.y + 9);
			hand.MouseDown(md, L, 0, r.x + 9, r.y + 9, now);
			hand.MouseMove(md, L, r.x + 150, r.y + 90);
			Draw(md, hand, now, newLook);
		}
		Ui up;
		up.win.rollable = true;
		for (bool& b : up.win.rolled)
			b = true;
		Draw(md, up, now, newLook);
	}
};

static bool ReadList(const std::string& path, IconList& list, int frames)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	std::string s;
	char b[4096];
	for (size_t n; (n = fread(b, 1, sizeof(b), f)) > 0;)
		s.append(b, n);
	fclose(f);
	list.Parse(s.c_str(), frames);
	return true;
}
static int SheetFrames(const std::string& path)
{
	FILE* f = fopen(path.c_str(), "rb");
	unsigned char h[32] = {0};
	if (!f)
		return 0;
	const size_t n = fread(h, 1, sizeof(h), f);
	fclose(f);
	return n == sizeof(h) && !memcmp(h, "IDSP", 4) ? h[28] | h[29] << 8 : 0;
}

int main(int argc, char** argv)
{
	if (argc < 2 || !g_fence.at)
	{
		printf("arpinv_names_test <H9XASH\\ts folder> [seed] [rounds]\n");
		return 2;
	}
	const std::string ts = argv[1];
	unsigned seed = argc > 2 ? (unsigned)strtoul(argv[2], nullptr, 10) : 20261229u;
	const int rounds = argc > 3 ? atoi(argv[3]) : 1500;
	IconList h9, ms;
	const int nh9 = SheetFrames(ts + "/sprites/h9_arpicons.spr"), nms = SheetFrames(ts + "/sprites/ms_icons.spr");
	SURE(nh9 > 0 && ReadList(ts + "/sprites/h9_arpicons.txt", h9, nh9) && h9.count > 0, "the game's sheet of pictures cannot be read");
	if (!nms || !ReadList(ts + "/sprites/ms_icons.txt", ms, nms))
		printf("(msscript's sheet is not in this folder: its pictures are left out)\n");

	Screen big(1920, 1080, ts.c_str(), h9, nh9, ms, nms), small(800, 600, ts.c_str(), h9, nh9, ms, nms);

	// ---- names as wrong as can be
	std::vector<std::string> names = {"AK47", "Fine AK47", "", " ", "        ", "Fine", "Fine ", "Fine Fine Fine ", " (equipped)", "x (equipped)", "(", " (", ")", "Fine  (", "*", "Ship Deed *", "**", "-",
		"%s%s%s%s%s%s", "%n%n%n", "%", "%99999d", "\"", "'; quit", "\\", "/", "../../config.cfg", "sprites/h9_arpicons.spr", "sprites/", "NULL", "(null)", "0", "-1", "\n", "\t", "\r\n", "a\nb", "\x01\x02\x03\x04",
		"\x1b[31m", "\x7f", "\x80\x81\xfe\xff", "\xa2", "\xa2\xa2\xa2", "\xc2\xa2", "\xe2\x82\xac", "\xf0\x9f\x98\x80", "\xff", "^1^2^3", "#Cstrike_TitlesTXT", "<b>x</b>", "$(HOME)", std::string(31, 'W'),
		std::string(32, 'W'), std::string(33, 'W'), std::string(200, 'W'), std::string(200, ' '), std::string(200, '\xff'), std::string(190, 'i'), "A B C D E F G H I J K L M N O P Q R S T U V W X Y Z"};
	for (int c = 1; c < 256; c++)
		names.push_back(std::string(1, (char)c) + "x" + (char)c);
	int drawn = 0;
	for (const std::string& n : names)
	{
		g_name = n.c_str();
		for (int beside = 0; beside < 4; beside++)
			for (int tier : {0, 1, 2, 3, 200})
			{
				if (n.size() == 3 && n[1] == 'x' && tier != 2)
					continue; // the 255 single letters: in one tier
				Model md;
				for (const Sent& s : Everything(n.c_str(), beside, tier))
					Give(md, s.c, s.m.b, 1.0f);
				SURE(md.open && md.msgsBad == 0, "a message with this name is not read");
				for (int look = 0; look < 2; look++)
				{
					big.Handle(md, look == 1, 1.5f);
					if (tier == 2)
						small.Handle(md, look == 1, 1.5f);
				}
				drawn++;
			}
	}
	printf("%d windows with %d wrong names in both looks\n", drawn, (int)names.size());

	// ---- a message that ends in the middle of a name, at every byte of it
	int cut = 0;
	for (const char* n : {"Fine AK47", "", "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW"})
		for (int beside = 0; beside < 4; beside++)
		{
			g_name = n;
			const std::vector<Sent> all = Everything(n, beside, 2);
			for (size_t which = 0; which < all.size(); which++)
				for (size_t len = 0; len < all[which].m.b.size(); len += 1 + len / 24)
				{
					Model md;
					for (size_t i = 0; i < all.size(); i++)
					{
						std::vector<unsigned char> b = all[i].m.b;
						if (i == which)
							b.resize(len);
						Give(md, all[i].c, b, 1.0f);
					}
					SURE(md.msgsBad > 0, "a message that ends early is taken for a whole one");
					Ui ui;
					ui.selected = 0;
					big.Draw(md, ui, 1.5f, (cut & 1) != 0);
					cut++;
				}
		}
	printf("%d messages cut short\n", cut);

	// ---- bytes changed, put in and left out at random
	auto Rnd = [&](int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 12) % (unsigned)n); };
	for (int round = 0; round < rounds; round++)
	{
		char label[48];
		snprintf(label, sizeof(label), "round %d of seed %s", round, argc > 2 ? argv[2] : "20261229");
		g_name = label;
		std::vector<Sent> all = Everything(names[Rnd((int)names.size())].c_str(), Rnd(4), Rnd(10));
		Model md;
		for (Sent& s : all)
		{
			std::vector<unsigned char> b = s.m.b;
			for (int k = Rnd(4); k > 0 && !b.empty(); k--)
				switch (Rnd(4))
				{
				case 0: b[Rnd((int)b.size())] = (unsigned char)Rnd(256); break;
				case 1: b.insert(b.begin() + Rnd((int)b.size()), (unsigned char)Rnd(256)); break;
				case 2: b.erase(b.begin() + Rnd((int)b.size())); break;
				default: b[Rnd((int)b.size())] = 255; break;
				}
			Give(md, Rnd(20) ? s.c : (Chan)Rnd(5), b, 1.0f);
		}
		(round % 4 ? big : small).Handle(md, round % 3 != 0, 1.5f);
	}
	printf("%d rounds of changed bytes\n", rounds);

	// ---- the lists that name the pictures
	for (const char* t : {"", "\n\n\n", "x", "x 1", "= = =", "\"", "Soda", "Soda -5", "Soda 99999999999999", "\xff\xff 1", "*\n* 2\n** 3", "Soda\t1\r\nSoda\t1"})
	{
		g_name = t;
		IconList l;
		l.Parse(t, 5);
		for (const std::string& n : names)
			StrictCanvas::Known(l.Find(n.c_str()), 5);
		StrictCanvas::Known(l.Find(nullptr), 5);
	}
	std::string long_ = std::string(5000, 'y') + " 1\n" + std::string(100000, '*');
	IconList l;
	l.Parse(long_.c_str(), 5);
	StrictCanvas::Known(l.Find("y"), 5);

	SURE(big.gfx.tris > 0 && !big.gfx.asked.empty(), "nothing was drawn");
	for (const std::string& f : big.gfx.asked)
		printf("  asked for %s\n", f.c_str());
	big.cu.Drop();
	small.cu.Drop();
	printf("%s: %d checks, %d failed\n", g_fails ? "FAIL" : "PASS", g_checks, g_fails);
	return g_fails ? 1 : 0;
}
