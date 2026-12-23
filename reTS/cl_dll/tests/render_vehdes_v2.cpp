// The vehicle designer (h9_vehdes_v2.h) drawn over a CPU stand-in for TriAPI, its messages read as the server writes them, its arithmetic held against
// include\st_factory.inc's stock designs (docs\STRATEGY.txt 8.9.7) and its clicks tried.
//   render_vehdes_v2 <fonts folder> <out folder> <game folder with models> [W H]
#include "cmdui_raster.h"
#include "../h9_vehdes_pics.h"

#include <stdlib.h>
#include <string>

using namespace h9vehdes;

static int s_failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)

static std::string s_game;
static bool ReadGame(const char* path, std::vector<uint8_t>& out)
{
	FILE* f = fopen((s_game + "/" + path).c_str(), "rb");
	if (!f)
		return false;
	fseek(f, 0, SEEK_END);
	out.resize((size_t)ftell(f));
	fseek(f, 0, SEEK_SET);
	const bool ok = fread(out.data(), 1, out.size(), f) == out.size();
	fclose(f);
	return ok;
}
static int Upload(cmdui::Ui& ui, const char* name, int w, int h, const uint8_t* rgba) { return ui.G().Upload(name, w, h, rgba); }

struct Msg
{
	std::vector<uint8_t> b;
	Msg& B(int v) { b.push_back((uint8_t)v); return *this; }
	Msg& W(int v) { return B(v & 255).B((v >> 8) & 255); }
	Msg& T(const char* s) { for (; *s; s++) B(*s); return B(0); }
};
static void Put(Data& d, const Msg& m)
{
	CHECK(m.b.size() <= 180);
	CHECK(ParsePart(d, m.b.data(), (int)m.b.size()));
	// cut short anywhere it is refused and changes nothing that is drawn
	Data t = d;
	CHECK(!ParsePart(t, m.b.data(), (int)m.b.size() - 1));
}

struct Ch { int i, type, cost, hull, wt, top, s[3], plates, heat, secs, only, stock[8]; const char *name, *need, *model; };
static const Ch CH[] = {
	{1, 4, 80, 400, 6, 900, {1, 0, 0}, 2, 150, 12, 0, {1, 2, 1, 0, 0, 1, 0, 0}, "Buggy", "", "models/h9/strategy/st_buggy.mdl"},
	{2, 2, 250, 1200, 20, 600, {1, 2, 0}, 4, 120, 25, 0, {2, 2, 3, 2, 1, 1, 0, 0}, "APC", "", "models/h9/strategy/st_apc.mdl"},
	{3, 1, 300, 1500, 20, 600, {2, 1, 0}, 4, 120, 30, 0, {3, 2, 3, 2, 1, 4, 1, 0}, "Light tank", "Heavy Chassis", "models/h9/strategy/st_tank.mdl"},
	{4, 1, 380, 2200, 32, 480, {3, 1, 0}, 6, 120, 40, 0, {4, 2, 4, 2, 1, 5, 1, 0}, "Medium tank", "Heavy Chassis", "models/h9/strategy/st_tank.mdl"},
	{5, 1, 500, 3000, 48, 380, {3, 2, 1}, 8, 100, 55, 0, {5, 2, 6, 3, 2, 5, 2, 1}, "Heavy tank", "Heavy Hull", "models/h9/strategy/st_tank.mdl"},
	{6, 5, 300, 1000, 24, 400, {3, 1, 0}, 3, 100, 35, 8, {6, 2, 1, 1, 1, 8, 0, 0}, "Artillery", "Ballistics", "models/h9/strategy/st_arty.mdl"},
};
struct Wp { int i, size, cost, wt, heat; const char *name, *need; };
static const Wp WP[] = {{0, 0, 0, 0, 0, "Empty", ""}, {1, 1, 30, 1, 36, "MG", ""}, {2, 2, 80, 3, 90, "Heavy MG", ""}, {3, 1, 60, 2, 60, "Grenade launcher", ""}, {4, 2, 150, 4, 50, "Light cannon", ""},
	{5, 3, 250, 8, 60, "Cannon", ""}, {6, 2, 200, 4, 50, "Missile", "Anti-Armour Rockets"}, {7, 2, 150, 3, 50, "Rocket pod", ""}, {8, 3, 300, 10, 33, "Artillery gun", "Ballistics"}};
struct En { int i, pct, power, heat; const char *name, *need; };
static const En EN[] = {{1, 0, 80, 100, "Economy", ""}, {2, 20, 100, 100, "Standard", ""}, {3, 50, 125, 80, "Performance", ""}, {4, 40, 90, 100, "Armoured", ""}, {5, 80, 135, 150, "Fusion", "Energy Weapons"}};

static void Fill(Model& m, int researched)
{
	Data& d = m.t;
	bool first = true;
	for (const Ch& c : CH)
	{
		const bool locked = c.need[0] && !((researched >> c.i) & 1);
		Msg q;
		q.B(OP_PART).B(G_CHASSIS).B(c.i).B((locked ? P_LOCKED : 0) | (first ? P_FIRST : 0)).B(c.type).W(c.cost).W(1000).W(c.hull).B(c.wt).W(c.top);
		q.B(c.s[0]).B(c.s[1]).B(c.s[2]).B(c.plates).W(c.heat).B(c.secs).B(c.only);
		for (int i = 0; i < CELLS; i++)
			q.B(i < 8 ? c.stock[i] : 0);
		q.T(c.name).T(c.need).T(c.model);
		Put(d, q);
		first = false;
	}
	for (const En& e : EN)
		Put(d, Msg().B(OP_PART).B(G_ENGINE).B(e.i).B(e.need[0] ? P_LOCKED : 0).B(e.pct).B(e.power).B(e.heat).T(e.name).T(e.need));
	for (const Wp& w : WP)
		Put(d, Msg().B(OP_PART).B(G_WEAPON).B(w.i).B(w.need[0] && !((researched >> 6) & 1) ? P_LOCKED : 0).B(w.size).W(w.cost).B(w.wt).W(w.heat).W(w.i == 8 ? 1 << 6 : 0xFFFF).T(w.name).T(w.need));
	Put(d, Msg().B(OP_PART).B(G_DEFENCE).B(0).B(0).B(0).W(0).B(0).W(0).W(0xFFFF).T("None").T(""));
	Put(d, Msg().B(OP_PART).B(G_ARMOUR).B(0).B(0).B(0).W(10).B(2).W(150).W(0xFFFF).T("Plate").T(""));
	if ((researched >> 16) & 1) // the reactive plates and the smoke are researched
	{
		Put(d, Msg().B(OP_PART).B(G_DEFENCE).B(1).B(0).B(0).W(60).B(1).W(0).W(0x7E).T("Smoke launchers").T(""));
		Put(d, Msg().B(OP_PART).B(G_ARMOUR).B(1).B(0).B(0).W(20).B(3).W(150).W(0xFFFF).T("Reactive plate").T(""));
		Put(d, Msg().B(OP_PART).B(G_ARMOUR).B(2).B(P_LOCKED).B(0).W(8).B(1).W(75).W(0xFFFF).T("Cage").T("Cage Armour"));
	}
	const struct { int type; const char* model; } look[] = {{1, "models/h9/strategy/st_tank.mdl"}, {2, "models/h9/strategy/st_apc.mdl"}, {4, "models/h9/strategy/st_buggy.mdl"}, {5, "models/h9/strategy/st_arty.mdl"}};
	for (const auto& l : look)
		Put(d, Msg().B(OP_PART).B(G_LOOK).B(0).B(0).B(l.type).T("Stock").T(l.model));
	const struct { bool saved; int d[8]; const char* name; } lib[] = {{false, {1, 2, 1, 0, 0, 1, 0, 0}, "Buggy"}, {false, {2, 2, 3, 2, 1, 1, 0, 0}, "APC"}, {false, {3, 2, 3, 2, 1, 4, 1, 0}, "Light tank"},
		{false, {4, 2, 4, 2, 1, 5, 1, 0}, "Tank"}, {false, {5, 2, 6, 3, 2, 5, 2, 1}, "Heavy tank"}, {false, {6, 2, 1, 1, 1, 8, 0, 0}, "Artillery"}, {true, {4, 3, 3, 1, 1, 4, 1, 0}, "Ortega's Runner"}, {true, {4, 2, 5, 1, 0, 6, 3, 0}, "Tin opener"}};
	int n = 0;
	for (const auto& l : lib)
	{
		Msg q;
		q.B(OP_LIB).B(n++).B(l.saved ? 1 : 0);
		for (int i = 0; i < CELLS; i++)
			q.B(i < 8 ? l.d[i] : 0);
		q.T(l.name);
		CHECK(ParseLib(d, q.b.data(), (int)q.b.size()));
	}
	d.flags = S_COMMANDER | S_ORDERS | S_CUSTOM, d.slotSecs = 3, d.side = 1, d.credits = 11840;
	snprintf(m.sideName, sizeof(m.sideName), "Middle Sea Republic");
}
static void Take(Model& m, std::initializer_list<int> v)
{
	uint8_t d[CELLS] = {};
	int i = 0;
	for (int x : v)
		d[i++] = (uint8_t)x;
	PutDesign(m, d);
}
static bool Press(Model& m, int kind, int index = 0)
{
	Hit h;
	h.kind = kind, h.index = index;
	return Act(m, h);
}

int main(int argc, char** argv)
{
	if (argc < 4)
		return 2;
	s_game = argv[3];
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	char head[96], tip[96];
	{
		static Model m;
		Fill(m, 0x7F);
		// the stock designs cost what the rules sheet says: Buggy 136, Tank 826
		Take(m, {1, 2, 1, 0, 0, 1, 0, 0});
		CHECK(Work(m.t, m.d).cost == 80 + 16 + 30 + 10);
		Take(m, {4, 2, 4, 2, 1, 5, 1, 0});
		const Sum s = Work(m.t, m.d);
		CHECK(s.cost == 826 && s.weight == 18 && s.maxWt == 32 && s.secs == 46 && s.heat == 96 && s.heatOut == 120 && s.over == -1);
		CHECK(s.top == 480 * 969 / 1000 && s.armour[0] == 600 && s.armour[1] == 300 && s.armour[2] == 150);
		CHECK(InLibrary(m.t, m.d) && Judge(m.t, m.d, head, 96, tip, 96) == V_OK);
		// a plate more, a plate too many, the sides count twice
		CHECK(Press(m, HIT_PLUS, 0) && Press(m, HIT_PLUS, 0) && !Press(m, HIT_PLUS, 0));
		CHECK(Press(m, HIT_PLUS, 1) && Work(m.t, m.d).weight == 22);
		// the slot takes its size and smaller, never the artillery's gun
		m.slot = 0;
		CHECK(!Press(m, HIT_PART, 8) && Press(m, HIT_PART, 6));
		m.slot = 1;
		CHECK(!Press(m, HIT_PART, 2) && Press(m, HIT_PART, 3));
		NextSlot(m);
		CHECK(m.slot == 0);
		// the artillery's first slot takes its own gun alone
		CHECK(Press(m, HIT_CHASSIS, 6) && m.d[D_W1] == 8);
		CHECK(!Press(m, HIT_PART, 5) && !Press(m, HIT_PART, 0) == false);
		Take(m, {5, 2, 8, 8, 8, 5, 2, 1});
		CHECK(Judge(m.t, m.d, head, 96, tip, 96) == V_OK && Work(m.t, m.d).weight == 44);
		Take(m, {3, 2, 4, 4, 4, 4, 1, 0});
		CHECK(Judge(m.t, m.d, head, 96, tip, 96) == V_HEAVY);
		// the armour's kind and the smoke: st_factory.inc's own figures (tools\strategy\st_factory.test.mjs has the same ones)
		static Model a;
		Fill(a, 0x1007F);
		Take(a, {4, 2, 4, 2, 1, 5, 1, 0, 1, 1, 0});
		{
			const Sum v = Work(a.t, a.d);
			CHECK(v.cost == 826 + 60 + 90 && v.weight == 9 + 14 + 1 && v.armour[0] == 600);
			CHECK(Judge(a.t, a.d, head, 96, tip, 96) == V_OK);
		}
		a.d[D_ARMOUR] = 2;
		{
			const Sum v = Work(a.t, a.d);
			CHECK(v.cost == 826 + 60 - 18 && v.weight == 9 + 5 + 1 && v.armour[0] == 300);
			CHECK(Judge(a.t, a.d, head, 96, tip, 96) == V_RESEARCH && 0 == strcmp(head, "Needs Cage Armour"));
		}
		// research
		static Model r;
		Fill(r, 0);
		Take(r, {4, 2, 4, 2, 1, 5, 1, 0});
		CHECK(Judge(r.t, r.d, head, 96, tip, 96) == V_RESEARCH && 0 == strcmp(head, "Needs Heavy Chassis"));
		// the state: a refit keeps the chassis
		Msg q;
		q.B(OP_STATE).B(1).B(S_REFIT).B(1).W(1184).B(3);
		for (int k = 0; k < 2; k++)
			for (int v : {4, 2, 4, 2, 1, 5, 1, 0, 0, 0, 0})
				q.B(v);
		bool open = false;
		uint8_t d[CELLS];
		CHECK(ParseState(m.t, q.b.data(), (int)q.b.size(), open, d) && open && m.t.credits == 11840 && m.t.was[0] == 4);
		CHECK(!ParseState(r.t, q.b.data(), (int)q.b.size() - 1, open, d));
		PutDesign(m, d);
		CHECK(!Press(m, HIT_CHASSIS, 1) && !Press(m, HIT_LIB, 0) && Press(m, HIT_LIB, 6));
	}
	static const char* const name[7] = {"vehdes_stock", "vehdes_heavy", "vehdes_locked", "vehdes_load", "vehdes_name", "vehdes_refit", "vehdes_armour"};
	for (int shot = 0; shot < 7; shot++)
	{
		RasterGfx g(W, H, argv[1]);
		cmdui::Ui ui(g);
		ui.Begin(FitScale(W, H, 1.0f));
		PicSet pics(ReadGame, Upload);
		static Model m;
		m = Model();
		Fill(m, shot == 2 ? 0x07 : (shot == 6 ? 0x1007F : 0x7F));
		Take(m, {4, 2, 4, 2, 1, 5, 1, 0});
		if (shot == 0)
			m.hover.kind = HIT_PART, m.hover.index = 4;
		if (shot == 1)
			Take(m, {3, 2, 4, 4, 4, 4, 1, 0});
		if (shot == 2)
			m.t.flags = S_ORDERS;
		if (shot == 3)
			m.mode = M_LOAD, m.hover.kind = HIT_LIB, m.hover.index = 6;
		if (shot == 4)
			Take(m, {4, 3, 3, 1, 1, 4, 1, 0}), m.t.numLib = 6, m.mode = M_NAME, snprintf(m.name, sizeof(m.name), "Ortega's Run");
		if (shot == 5)
			m.t.flags = S_REFIT | S_ORDERS, memcpy(m.t.was, m.d, CELLS), m.d[D_ENGINE] = 3, m.slot = 1;
		if (shot == 6)
			Take(m, {4, 2, 4, 2, 1, 5, 1, 0, 1, 1, 0}), m.slot = SLOT_ARMOUR, m.hover.kind = HIT_PART, m.hover.index = 1;
		Painter p(ui, pics);
		p.Draw(m);
		while (pics.Pump(ui))
			;
		std::fill(g.px.begin(), g.px.end(), 40.0f);
		p.Draw(m);
		CHECK(p.numBox < 128);
		for (int i = 1; i < p.numBox; i++) // every box on the window
			CHECK(p.box[i].x >= p.box[0].x - 1 && p.box[i].y >= p.box[0].y - 1 && p.box[i].x + p.box[i].w <= p.box[0].x + p.box[0].w + 1 && p.box[i].y + p.box[i].h <= p.box[0].y + p.box[0].h + 1);
		char size[32];
		snprintf(size, sizeof(size), "_%dx%d.ppm", W, H);
		g.SavePpm((std::string(argv[2]) + "/" + name[shot] + size).c_str());
	}
	printf(s_failed ? "%d FAILED\n" : "ok\n", s_failed);
	return s_failed ? 1 : 0;
}
