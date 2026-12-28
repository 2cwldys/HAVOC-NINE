// The Roleplay and Adventure shop window (h9_arpshop_v2.h), fed with H9Shop as ARP_NPCs sends it and drawn by the game's own painter over a CPU stand-in for
// TriAPI (cmdui_raster.h). Each scene is a PPM. Built as a DLL (nothing to start) or a program:
//   cl /std:c++17 /EHsc /I.. render_arpshop_v2.cpp ..\h9_cmdui.cpp && render_arpshop_v2.exe <H9XASH\ts folder> <msscript\icons folder> <out folder> [part of a scene's name] [backdrop.ppm]
#pragma push_macro("main")
#undef main
#define main inventory_main
#include "render_arpinv_v2.cpp"
#pragma pop_macro("main")
#include "../h9_arpclinic_v2.h"
#include "../h9_minimize_v2.h"

struct Ware
{
	const char* name;
	int price;
};
// with 5% tax, as the server sends them: 10 + 1, 5 + 0, 20 + 1, 29 + 1 ...
static const Ware kStore[] = {{"Soda", 11}, {"Water Bottle", 5}, {"Fries", 21}, {"Milk", 30}, {"Hotdog", 40}, {"Pizza", 50}, {"Hamburger", 70}, {"Pasta", 80}, {"Steak", 90}, {"Cigarette", 11}, {"Lighter", 11},
	{"Zippo Lighter", 50}, {"Flashlight", 40}, {"Spray Can", 50}, {"Small Backpack", 800}, {"Large Backpack", 2500}};
static const Ware kMine[] = {{"Laser Rifle", 1}, {"Plasma Cells Ammo", 240}, {"First Aid Kit", 3}, {"Water Bottle", 4}, {"Hamburger", 2}, {"Flashlight", 1}, {"Zippo Lighter", 1}, {"Iron Ore", 34}, {"Titanium Ore", 6},
	{"Azurite Crystal", 4}, {"Repair Kit", 2}, {"Motorola RAZR", 1}, {"Cigarette", 12}};
static const Ware kGuns[] = {{"Colt M4A1", 900}, {"Beretta 92F", 400}, {"MP5A4", 700}, {"9mm Parabellum Ammo", 60}, {"Desert Eagle", 650}, {"Combat Knife", 90}, {"Mossberg 500", 600}, {"AK47", 850}, {"Barrett M82", 2200}, {"Grenade", 300},
	{"Permitted License", 500}, {"Restricted License", 2000}};

static int IdOf(const char* n)
{
	static const char* names[200];
	static int count = 0;
	for (int i = 0; i < count; i++)
		if (!strcmp(names[i], n))
			return i + 1;
	names[count++] = n;
	return count;
}

static void Mine(Model& md)
{
	Msg o;
	o.Byte(INV_OPEN).Byte(1).Short(40).Long(1240).Long(5000).Str("Voss, Adrian").Str("Cadet");
	md.OnInv(o.b.data(), (int)o.b.size(), 1);
	int i = 0;
	for (const Ware& w : kMine)
	{
		md.SetKind(IdOf(w.name), 20, w.name);
		md.cells[i].kind = IdOf(w.name);
		md.cells[i++].n = w.price;
	}
	md.cells[0].marks = MARK_WIELDED;
	for (const Ware& w : kStore)
		md.SetKind(IdOf(w.name), 20, w.name);
	auto desc = [&](const char* n, const char* t) {
		Kind* k = md.FindKind(IdOf(n));
		if (k)
			snprintf(k->desc, sizeof(k->desc), "%s", t), k->haveDesc = true;
	};
	desc("Hamburger", "A hot meal. Fills you up and gives back a little health.");
	desc("Zippo Lighter", "A windproof lighter.");
	md.carry.shown = true;
	md.carry.load = 225;
	md.carry.cap = 550;
	md.carry.slow = 70;
	md.wallet = 1240;
}

static void Take(arpshop::Shop& s, const Msg& m) { s.OnMessage(m.b.data(), (int)m.b.size(), 10); }
static void Open(arpshop::Shop& s, int kind, int flags, const char* who, int tax = 5)
{
	Msg m;
	m.Byte(1).Byte(1).Byte(kind).Byte(flags).Byte(tax).Long(1240).Str(who);
	Take(s, m);
}
template <int N> static void Goods(arpshop::Shop& s, const Ware (&w)[N], bool guns = false)
{
	for (int first = 0; first < N; first += 6)
	{
		const int n = N - first < 6 ? N - first : 6;
		Msg m;
		m.Byte(2).Byte(first).Byte(n).Byte(N);
		for (int i = first; i < first + n; i++)
		{
			const int list = !guns ? 0 : (i < 5 ? 1 : (i < 10 ? 2 : 3));
			m.Short(IdOf(w[i].name)).Byte(list | (i == 3 ? 4 : 0) | (i == 6 ? 8 : 0) | (list == 2 ? 16 : 0)).Long(w[i].price).Byte(guns && i == 3 ? 30 : 1).Short(50).Str(w[i].name);
		}
		Take(s, m);
	}
}
static void Offers(arpshop::Shop& s)
{
	static const Ware pay[] = {{"Water Bottle", 4}, {"Hamburger", 56}, {"Flashlight", 32}, {"Zippo Lighter", 40}, {"Cigarette", 8}};
	Msg m;
	m.Byte(3).Byte(0).Byte(5).Byte(5);
	for (const Ware& p : pay)
	{
		int have = 0;
		for (const Ware& w : kMine)
			if (!strcmp(w.name, p.name))
				have = w.price;
		m.Short(IdOf(p.name)).Short(have).Long(p.price).Byte(0);
	}
	Take(s, m);
}
static void Answer(arpshop::Shop& s, bool ok, const char* t)
{
	Msg m;
	m.Byte(5).Byte(ok).Long(1240).Str(t);
	Take(s, m);
}

static arpshop::ClinicUi* g_clinic = nullptr;
static int g_tabs = 0;
static const char* g_hint = "";
static void Shoot(const char* name, int w, int h, Model& md, arpshop::Shop& s, arpshop::Ui& ui)
{
	if (g_only[0] && !strstr(name, g_only))
		return;
	arpinv::Ui none;
	Model blank;
	NewScene(name, w, h, blank, none, 12.0f); // the backdrop
	arpshop::Thing th[arpshop::THINGS_MAX];
	const int nt = arpshop::BuildThings(md, s, th, arpshop::THINGS_MAX);
	static arpshop::ShopLayout L;
	ui.at.canRoll = ui.at.canMin = true;
	arpshop::Lay(L, s, nt, ui.at, w, h, 1.0f);
	Recorder names(w, h, false);
	InvPainterNew inv(*g_ui, names, md, none, 12.0f);
	arpshop::ShopPainter p(inv, s, ui, L, th, nt, 12.0f);
	if (g_clinic)
	{
		static arpshop::ClinicLayout C;
		arpshop::LayClinic(C, L, md, *g_clinic);
		arpshop::ClinicPainter c(inv, s, ui, L, th, nt, 12.0f, *g_clinic, C);
		c.DrawClinic();
	}
	else
		p.DrawAll();
	if (g_tabs) // the windows minimized: with a cursor on the first, or the key that brings the newest back
	{
		const char* t[] = {"Bank", "The Black Sun Traders", "ARP Items 1/3", "Faction members of the Harbour district"};
		h9min::Rect at[h9min::MAX];
		const int fit = h9min::DrawTabsNew(*g_ui, t, g_tabs, g_hint, g_hint[0] ? -1 : w / 2 - 60, 12, at);
		printf("%d of %d tabs, the first at %d, %d wide\n", fit, g_tabs, at[0].x, at[0].w);
	}
	const std::string path = std::string(g_out) + "/" + name + ".ppm";
	printf("%s %s, scale %.3f, %d x %d tiles\n", name, g_gfx->Save(path.c_str()) ? "written" : "NOT WRITTEN", L.k, L.gcols, L.tcols);
}

int main(int argc, char** argv)
{
	if (argc < 4)
		return 1;
	g_ts = argv[1], g_ms = argv[2], g_out = argv[3];
	g_only = argc > 4 ? argv[4] : "";
	g_back = argc > 5 && argv[5][0] ? argv[5] : nullptr;
	g_layoutNew = LayoutNew;
	LoadIcons();
	LoadMsIcons();
	static Model md;
	static arpshop::Shop s;
	Mine(md);
	{
		// the doctor's implants
		static Model body;
		body = md;
		static const struct { const char* name; const char* icon; int tier, slot, cost; const char* desc; } imps[] = {{"Fine Chrono Core", "Chrono Core", 3, 0, 5, "Slows all you can see to a crawl while you stay quick."},
			{"Scanner Eye", "Scanner Eye", 0, 1, 2, "Marks enemies in sight through walls and shows what they are."},
			{"Prized Smart Link", "Smart Link", 4, 2, 2, "Locks up to three enemies near a smart gun's crosshair. Shots that would miss bend to one, for less damage."},
			{"Kerenzikov", "Kerenzikov", 0, 4, 4, "A dive or a stunt slows what you see for a moment, not you. Rests a few seconds, adds some neural load."},
			{"Sound Subdermal Plating", "Subdermal Plating", 2, 6, 3, "Alloy plates under the skin. More shield, and you move a little slower."},
			{"Fine Reflex Tuner", "Reflex Tuner", 3, 4, 2, "A hit that leaves you under a quarter health slows what you see for a second. Rests 30 s, adds neural load."}};
		Msg t, m, f;
		t.Byte(1).Byte(5).Byte(170).Byte(170).Byte(170).Str("Worn").Byte(110).Byte(200).Byte(120).Str("Sound").Byte(80).Byte(150).Byte(255).Str("Fine").Byte(180).Byte(90).Byte(255).Str("Prized").Byte(255).Byte(160).Byte(40).Str("Singular");
		body.OnMs(t.b.data(), (int)t.b.size(), 1);
		f.Byte(9).Byte(6);
		m.Byte(7).Byte(0).Byte(20).Byte(7);
		int cells[7] = {-1, -1, -1, -1, -1, -1, -1};
		for (int i = 0; i < 6; i++)
		{
			const int id = IdOf(imps[i].name), cell = 14 + i;
			body.SetKind(id, 1, imps[i].name);
			Kind* k = body.FindKind(id);
			k->tier = imps[i].tier;
			snprintf(k->icon, sizeof(k->icon), "%s", imps[i].icon);
			snprintf(k->desc, sizeof(k->desc), "%s", imps[i].desc);
			k->haveDesc = true;
			body.cells[cell].kind = id;
			body.cells[cell].n = 1;
			if (i == 0 || i == 1)
				cells[imps[i].slot] = cell;
			f.Short(cell).Byte(imps[i].slot).Byte(imps[i].cost);
		}
		for (int c : cells)
			m.Short(c).Short(0);
		body.OnMs(m.b.data(), (int)m.b.size(), 1);
		body.OnMs(f.b.data(), (int)f.b.size(), 1);
		Open(s, 1, 1, "Cloning Officer");
		Msg c;
		c.Byte(9).Byte(1).Long(1000);
		Take(s, c);
		arpshop::Ui ui;
		arpshop::ClinicUi cl;
		g_clinic = &cl;
		Shoot("clinic_start_1920x1080", 1920, 1080, body, s, ui);
		cl.slot = 2, cl.cell = 16;
		Shoot("clinic_install_1920x1080", 1920, 1080, body, s, ui);
		Shoot("clinic_install_1280x720", 1280, 720, body, s, ui);
		Shoot("clinic_install_640x480", 640, 480, body, s, ui);
		cl.slot = 0, cl.cell = 14;
		Answer(s, true, "Prized Smart Link is installed in your arms. You paid $1000.");
		Shoot("clinic_remove_1280x720", 1280, 720, body, s, ui);
		g_clinic = nullptr;
	}
	{
		Open(s, 0, 3, "General Store");
		Goods(s, kStore);
		Offers(s);
		Msg x;
		x.Byte(4).Byte(1).Byte(1).Long(0).Str("Rob");
		Take(s, x);
		Answer(s, true, "You have bought 2 Water Bottle.");
		arpshop::Ui ui;
		ui.Choose(s, 0, 6, 5);
		Msg q;
		q.Byte(7).Byte(0).Short(6).Short(3).Long(210).Short(17);
		Take(s, q);
		ui.n = 3;
		const int sizes[][2] = {{1920, 1080}, {1280, 720}, {1024, 768}, {800, 600}, {640, 480}};
		char name[64];
		for (const auto& z : sizes)
		{
			snprintf(name, sizeof(name), "shop_buy_%dx%d", z[0], z[1]);
			Shoot(name, z[0], z[1], md, s, ui);
		}
		arpshop::Ui sell;
		sell.Choose(s, 1, IdOf("Zippo Lighter"), 5);
		Answer(s, false, "The price has just changed.");
		for (const auto& z : sizes)
		{
			snprintf(name, sizeof(name), "shop_sell_%dx%d", z[0], z[1]);
			Shoot(name, z[0], z[1], md, s, sell);
		}
		sell.Choose(s, 1, IdOf("Iron Ore"), 5);
		Shoot("shop_sell_not_bought_1280x720", 1280, 720, md, s, sell);
		// a tile on its way to the player's things
		arpshop::Ui drag;
		static arpshop::ShopLayout L;
		arpshop::Thing th[arpshop::THINGS_MAX];
		const int nt = arpshop::BuildThings(md, s, th, arpshop::THINGS_MAX);
		arpshop::Lay(L, s, nt, drag.at, 1920, 1080, 1);
		const IRect r = L.GoodRect(5);
		drag.Press(s, L, th, nt, r.x + 10, r.y + 10, 11);
		drag.MouseMove(s, L, L.things.x + 200, L.things.y + 250, 11.1f);
		Shoot("shop_drag_1920x1080", 1920, 1080, md, s, drag);
		ui.at.rolled = true;
		g_tabs = 2, g_hint = "F6 RESTORES";
		Shoot("shop_rolled_1920x1080", 1920, 1080, md, s, ui);
		g_tabs = 4, g_hint = "";
		Shoot("shop_rolled_1280x720", 1280, 720, md, s, ui);
		g_hint = "BIND A KEY TO h9_restore";
		Shoot("shop_rolled_640x480", 640, 480, md, s, ui);
		g_tabs = 0;
	}
	{
		Open(s, 0, 3, "Port Authority");
		Goods(s, kStore);
		Offers(s);
		Msg x;
		x.Byte(4).Byte(4).Byte(1).Long(0).Str("Rob").Byte(5).Long(350).Str("Pay off your bounties").Byte(6).Long(12000).Str("Mech").Byte(7).Long(7500).Str("Sell your mech");
		Take(s, x);
		arpshop::Ui ui;
		Shoot("shop_extras_1920x1080", 1920, 1080, md, s, ui);
		Shoot("shop_extras_800x600", 800, 600, md, s, ui);
	}
	{
		// three guns of one item with different things on them: what would go is said before it goes
		static Model gm;
		static arpshop::Shop gs;
		Mine(gm);
		const int ak = IdOf("AK47"), on[3] = {ATTACH_SILENCER | ATTACH_LASER | ATTACH_FLASHLIGHT | ATTACH_SCOPE, ATTACH_SILENCER | ATTACH_SCOPE, 0};
		gm.SetKind(ak, 1, "AK47");
		for (int i = 0; i < 3; i++)
			gm.cells[20 + i].kind = ak, gm.cells[20 + i].n = 1, gm.cells[20 + i].attach = CELL_ATTACH_TOLD | on[i];
		Open(gs, 0, 3, "Pawn Shop");
		Goods(gs, kStore);
		Msg o;
		o.Byte(3).Byte(0).Byte(1).Byte(1).Short(ak).Short(3).Long(400).Byte(0);
		Take(gs, o);
		arpshop::Ui ui;
		ui.Choose(gs, 1, ak, 5);
		ui.n = 2;
		Shoot("shop_sell_guns_1920x1080", 1920, 1080, gm, gs, ui);
		ui.n = 3;
		Shoot("shop_sell_guns_640x480", 640, 480, gm, gs, ui);
	}
	{
		Open(s, 2, 2, "Gun Shop", 0);
		Goods(s, kGuns, true);
		arpshop::Ui ui;
		ui.Choose(s, 0, 7, 5);
		Shoot("shop_guns_1920x1080", 1920, 1080, md, s, ui);
		ui.Choose(s, 0, 3, 5);
		ui.at.gScroll = 5;
		Shoot("shop_guns_1280x720", 1280, 720, md, s, ui);
	}
	{
		static const Ware med[] = {{"First Aid Kit", 60}, {"Trauma Kit", 200}};
		Open(s, 1, 2, "Dr. Harlan");
		Goods(s, med);
		Msg x;
		x.Byte(4).Byte(3).Byte(2).Long(50).Str("Heal Me").Byte(3).Long(400).Str("Cure addiction").Byte(4).Long(1500).Str("Implants");
		Take(s, x);
		arpshop::Ui ui;
		Shoot("shop_doctor_1920x1080", 1920, 1080, md, s, ui);
	}
	return 0;
}
