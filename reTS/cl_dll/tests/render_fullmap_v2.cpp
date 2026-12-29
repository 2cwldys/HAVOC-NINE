// The full-screen map (h9_fullmap_v2.h) drawn over a CPU stand-in for TriAPI, its zoom and drag, its squares and the zones' names tried.
//   render_fullmap_v2 <fonts folder> <out folder> [overview.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_fullmap_v2.h"

#include <stdlib.h>

using namespace h9map;

static int s_failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)
static bool Near(float a, float b, float by) { return fabsf(a - b) <= by; }

struct Pic
{
	RasterGfx* g;
	int tex;
};
static bool Lay(void* user, float x, float y, float w, float h, float u0, float v0, float u1, float v1)
{
	const Pic& p = *(const Pic*)user;
	if (!p.tex)
		return false;
	const cmdui::Vtx v[6] = {{x, y, u0, v0, 255, 255, 255, 255}, {x + w, y, u1, v0, 255, 255, 255, 255}, {x + w, y + h, u1, v1, 255, 255, 255, 255},
		{x, y, u0, v0, 255, 255, 255, 255}, {x + w, y + h, u1, v1, 255, 255, 255, 255}, {x, y + h, u0, v1, 255, 255, 255, 255}};
	p.g->Tris(p.tex, v, 6, false);
	return true;
}

static float Rand() { return (rand() % 2000 - 1000) / 1000.0f; }

static void Fill(h9st::Model& m, Names& names, int crowd)
{
	h9st::Clear(m);
	m.on = true, m.side = 1, m.mast = 4200;
	const struct { char l; int owner, taker, prog, base; float x, y; const char* name; } z[] = {{'A', 1, 0, 0, 1, -8000, -19000, "Southwest Depot"},
		{'B', 1, 0, 0, 0, -13500, -9000, "Pump Station"}, {'C', 1, 2, 45, 0, 1500, -5500, "Cooling Towers"}, {'D', 0, 0, 0, 0, -16500, 3000, "Rail Yard"},
		{'E', 0, 1, 70, 0, 2000, 2500, "Refinery Row"}, {'F', 2, 0, 0, 0, 15500, -2000, "Tank Farm"}, {'G', 2, 0, 0, 0, -3000, 11500, "Substation"},
		{'H', 2, 0, 0, 0, 13000, 9500, "Old Foundry"}, {'I', 2, 0, 0, 2, 7000, 19500, "Northeast Works"}};
	int i = 1;
	for (const auto& s : z)
	{
		h9st::Zone& t = m.zones[i++];
		t.have = true, t.letter = s.l, t.owner = s.owner, t.taker = s.taker, t.progress = s.prog, t.base = s.base, t.x = s.x, t.y = s.y, t.radius = 1100;
		snprintf(names.of[(int)s.l], sizeof(names.of[0]), "%s", s.name);
	}
	const struct { float x, y; int owner, state; } n[] = {{-14800, -12500, 1, h9st::NODE_CUTOFF}, {-3000, -7000, 1, 1}, {6500, 1000, 0, 0}, {11500, 12500, 2, 1}};
	i = 1;
	for (const auto& s : n)
		m.nodes[i].have = true, m.nodes[i].x = s.x, m.nodes[i].y = s.y, m.nodes[i].owner = s.owner, m.nodes[i++].state = s.state;
	const struct { int kind, side, flags; float x, y; } b[] = {{4, 1, 0, -6000, -21500}, {1, 1, 0, -10200, -20800}, {5, 1, 0, -9400, -23500}, {6, 1, 0, -17000, -13000},
		{9, 1, 0, 300, -8200}, {11, 1, h9st::BLD_FRAME, 3600, -7600}, {10, 2, 0, 13800, -4400}, {13, 1, 0, -3500, -24500}, {7, 1, 0, -13500, -23500}};
	for (const auto& s : b)
		m.buildings[m.nBuildings] = {m.nBuildings + 1, s.kind, s.side, s.flags, s.x, s.y}, m.nBuildings++;
	auto unit = [&](int player, int kind, int side, int age, float x, float y) {
		if (m.nUnits < h9st::MAX_UNITS)
			m.units[m.nUnits++] = {player, kind, side, age, x, y, 0};
	};
	unit(1, h9st::UNIT_COMMANDER, 1, 0, -8600, -21300);
	unit(0, h9st::UNIT_TRUCK, 1, 0, -7000, -20500);
	unit(2, h9st::UNIT_MATE, 1, 0, 1700, -6900); // on the name of C: it stands above it
	unit(9, h9st::UNIT_ENEMY, 2, 0, 4800, -3500);
	unit(10, h9st::UNIT_ENEMY, 2, 4, 6400, -500);
	unit(0, h9st::UNIT_MUTANT, 0, 0, 2400, 1500);
	unit(0, h9st::UNIT_MUTANT, 0, 1, 2900, 1900);
	unit(0, h9st::UNIT_FOEAI, 2, 0, 5400, -2500);
	unit(0, h9st::UNIT_FOEAI, 0, 0, 900, -2600);
	const float at[5][2] = {{-8000, -19000}, {-13500, -9500}, {1500, -7000}, {-15500, 500}, {-4000, -7000}};
	for (int k = 0; k < crowd; k++)
		unit(20 + k, k % 9 == 0 ? h9st::UNIT_VEHICLE : h9st::UNIT_MATE, 1, 0, at[k % 5][0] + Rand() * 3500, at[k % 5][1] + Rand() * 3500);
	m.marks[m.nMarks++] = {1, h9st::MARK_ATTACK, 6500, -1500, 0};
	// his squad: three men near C and its leader's order
	unit(30, h9st::UNIT_MATE, 1, 0, 600, -9300);
	unit(31, h9st::UNIT_COMMANDER, 1, 0, -900, -9900);
	h9st::Squad s;
	s.mates.Add(2), s.mates.Add(30), s.mates.Add(31), s.leader = 2, s.order = 2, s.x = 4300, s.y = -10800;
	h9st::PutSquad(m, s, 0);
}

int main(int argc, char** argv)
{
	if (argc < 3)
		return 2;
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	static h9st::Model m;
	static Names names;
	h9st::Overview ov;
	ov.have = true, ov.edge = 27904;

	// the wheel keeps the point under the cursor, the view stays on the map, and the squares are the whole map's
	{
		const View whole = Whole(m, ov);
		Square q;
		q.x = 460, q.y = 40, q.s = 1000;
		View v = whole;
		float ax, ay, bx, by;
		ToWorld(v, q, 700, 900, ax, ay);
		Wheel(v, whole, q, 700, 900, 3);
		ToWorld(v, q, 700, 900, bx, by);
		CHECK(Near(ax, bx, 2) && Near(ay, by, 2) && Zoom(v, whole) > 1.9f);
		float px, py;
		ToScreen(v, q, bx, by, px, py);
		CHECK(Near(px, 700, 0.1f) && Near(py, 900, 0.1f));
		Drag(v, whole, q, 5000, -5000);
		CHECK(Near(v.cx - v.half, -27904, 1) && Near(v.cy - v.half, -27904, 1));
		Wheel(v, whole, q, 700, 900, 40);
		CHECK(Near(Zoom(v, whole), ZOOM_MAX, 0.01f));
		Wheel(v, whole, q, 700, 900, -80);
		CHECK(Near(v.half, whole.half, 0.5f) && Near(v.cx, 0, 1));
		Toggle(v, whole, 27000, 0);
		CHECK(Near(Zoom(v, whole), 2.5f, 0.01f) && Near(v.cx + v.half, 27904, 1));
		Toggle(v, whole, 0, 0);
		CHECK(Near(Zoom(v, whole), 1, 0.001f));
		char t[8];
		SquareName(whole, -27900, 27900, t, sizeof(t));
		CHECK(0 == strcmp(t, "A1"));
		SquareName(whole, 1500, -5500, t, sizeof(t));
		CHECK(0 == strcmp(t, "E5"));
		SquareName(whole, 99999, -99999, t, sizeof(t));
		CHECK(0 == strcmp(t, "H8"));
	}
	// the zones' names as st_menu sends them; one cut short is refused and what came before it kept
	{
		const char msg[] = "\x0F\x02" "ASouthwest Depot\0" "BPump Station";
		Names n;
		CHECK(ParseNames(msg, sizeof(msg), n) && 0 == strcmp(n.Of('A'), "Southwest Depot") && 0 == strcmp(n.Of('B'), "Pump Station") && !n.Of('C')[0]);
		Names c;
		CHECK(!ParseNames(msg, sizeof(msg) - 5, c) && c.Of('A')[0] && !c.Of('B')[0]);
	}
	// the Radar Mast's reach
	{
		const uint8_t msg[] = {h9st::OP_MAST, 0x68, 0x10};
		static h9st::Model t;
		h9st::Clear(t);
		t.on = true;
		CHECK(h9st::Apply(t, msg, 3, 0) && t.mast == 4200 && !h9st::Apply(t, msg, 2, 0) && t.mast == 4200);
	}

	// the supplies: a list in two parts, one whose first part was lost, the trucks, the crates, a new start
	{
		static h9sup::Model s;
		const uint8_t a[] = {11, 1, 2, 0, 0, 200, 0, 200, 0, 0, 0, 255, 255, 5, 0, 4, 0, 30, 0, 2, 3, 13, 0}, b[] = {11, 2, 1, 13, 0, 120, 0, 200, 0, 1, 12, 255, 255};
		CHECK(h9sup::Apply(s, b, sizeof(b)) && !s.On());
		CHECK(h9sup::Apply(s, a, sizeof(a)) && !s.On() && h9sup::Apply(s, b, sizeof(b)) && s.n == 3);
		CHECK(s.Of(5) && s.Of(5)->amount == 4 && s.Of(5)->depot == 13 && s.Of(13)->rate == 12 && s.Of(0)->depot == -1 && !s.Of(7));
		CHECK(h9sup::Level(*s.Of(5)) == 1 && h9sup::Level(*s.Of(13)) == 2);
		int o[h9sup::MAX_ROWS];
		CHECK(h9sup::Order(s, o) == 3 && s.rows[o[0]].place == 5 && s.rows[o[1]].place == 13 && s.rows[o[2]].place == 0);
		CHECK(h9sup::Apply(s, a, sizeof(a) - 3) && s.n == 3); // cut short: the last whole set stays
		const uint8_t t[] = {12, 1, 9, 1, 0x10, 0x27, 0xF0, 0xD8, 40, 0, 60, 0, 0, 0, 5, 0, 255}, c[] = {13, 1, 1, 0, 2, 0, 10, 2};
		CHECK(h9sup::Apply(s, t, sizeof(t)) && s.nTrucks == 1 && s.trucks[0].x == 10000 && s.trucks[0].y == -10000 && s.trucks[0].load == 40 && s.trucks[0].to == 5 && s.trucks[0].driver == 255);
		CHECK(h9sup::Apply(s, c, sizeof(c)) && s.nCrates == 1 && s.crates[0].amount == 10);
		const uint8_t hello[] = {1, 1, 7, 1, 5}, units[] = {7, 3, 0, 0, 0, 0, 0};
		CHECK(!h9sup::Apply(s, units, sizeof(units)) && s.On() && !h9sup::Apply(s, hello, sizeof(hello)) && !s.On() && !s.nTrucks && !s.nCrates);
	}
	// a building's health and building percent, a vehicle's type
	{
		static h9st::Model t;
		h9st::Clear(t);
		t.on = true;
		const uint8_t b[] = {h9st::OP_BUILD, 1, 5, 0, 4, 1 | (3 << 2), 0, 0, 0, 0}, c[] = {h9st::OP_COND, 2, 5, 0, 45, 0, 9, 0, 80, 1}, gone[] = {h9st::OP_BUILD, 1, 5, 0, 4, 1, 0, 0, 0, 0};
		CHECK(h9st::Apply(t, b, sizeof(b), 0) && !t.buildings[0].told && h9st::Apply(t, c, sizeof(c), 0) && t.buildings[0].told && t.buildings[0].percent == 45 && t.buildings[0].state == h9st::COND_FRAME);
		CHECK(h9st::Apply(t, gone, sizeof(gone), 0) && !t.nBuildings && h9st::Apply(t, b, sizeof(b), 0) && !t.buildings[0].told);
		const uint8_t u[] = {h9st::OP_UNITS, 3, 0, 0, 0, 0, 2, 204, 2, 1, 1, 0, 0, 2, 1, 1, 0};
		CHECK(h9st::Apply(t, u, sizeof(u), 0) && t.nUnits == 2 && t.units[0].type == 4 && t.units[0].player == 0 && t.units[1].type == 0 && 0 == strcmp(VehicleName(4), "Buggy") && 0 == strcmp(VehicleName(77), "Vehicle"));
	}

	const char* map = argc > 3 && strcmp(argv[3], "-") ? argv[3] : nullptr;
	for (int shot = 0; shot < 9; shot++)
	{
		srand(9);
		Fill(m, names, shot == 2 ? 57 : 9);
		RasterGfx g(W, H, argv[1]);
		for (size_t i = 0; i < g.px.size(); i++)
			g.px[i] = 60;
		Pic pic = {&g, map ? g.LoadPpmTexture(map) : 0};
		cmdui::Ui ui(g);
		ui.Begin(H / 1080.0f, 1.0f);
		static h9fx::Fx fx;
		fx.pings[0].have = true, fx.pings[0].x = -4000, fx.pings[0].y = -3000, fx.pings[0].at = 9.6f;
		Scene sc;
		sc.m = &m, sc.fx = &fx, sc.names = &names, sc.ov = ov, sc.whole = Whole(m, ov), sc.now = 10;
		m.unitsAt = 9.8f;
		sc.me = true, sc.self = 77, sc.x = -1500, sc.y = -9500, sc.yaw = 60;
		sc.backdrop = Lay, sc.user = &pic;
		static h9sup::Model sup;
		if (shot >= 5)
		{
			sup = h9sup::Model();
			const h9sup::Row rows[] = {{0, 140, 200, 0, 0, -1}, {20, 4, 30, 2, 3, 22}, {21, 0, 30, 4, 0, -1}, {22, 120, 200, 1, 12, -1}, {23, 41, 60, 0, 0, -1}, {24, 12, 30, 0, 1, -1}};
			for (const auto& r : rows)
				sup.rows[sup.n++] = r;
			const struct { int h, kind; float x, y; } b[] = {{20, 1, -13000, -7600}, {21, 1, 600, -4300}, {22, 13, -14600, -10800}, {23, 4, -3600, -8800}, {24, 1, -12200, -10800}};
			for (const auto& t : b)
				m.buildings[m.nBuildings++] = {t.h, t.kind, 1, 0, t.x, t.y, 1, t.h == 23 ? 62 : 100, h9st::COND_DONE};
			for (int i = 0; i < m.nBuildings; i++)
				if (m.buildings[i].flags & h9st::BLD_FRAME)
					m.buildings[i].told = 1, m.buildings[i].percent = 45;
			sup.trucks[sup.nTrucks++] = {900, -7000, -14500, 40, 60, 0, 21, 255};
			sup.trucks[sup.nTrucks++] = {901, -14000, -10000, 0, 60, 22, -1, 0};
			sup.crates[sup.nCrates++] = {4000, -9000, 10, 1};
			sc.sup = &sup;
			sc.playerName = [](int n) { return n == 1 ? "Kenji" : "Enforcer 12"; };
		}
		h9map::Side sd;
		snprintf(sd.map, sizeof(sd.map), "rustwater");
		sd.wave = 14, sd.credits = 11840, sd.clock = 1122, sd.hp = 84, sd.armour = 50, sd.commander = shot == 1;
		View v = sc.whole;
		if (shot == 1 || shot == 3)
			Toggle(v, sc.whole, sc.x, sc.y);
		if (shot == 3)
			m.zones[3].letter = 'C', sd.hp = -1, sd.wave = -1, sd.credits = -1, sd.clock = -1, m.side = 0;
		Painter p(ui);
		if (shot == 4 || shot == 8)
		{
			Square q;
			q.x = 300, q.y = 200, q.s = shot == 8 ? 516.0f * H / 1080 : 640.0f;
			p.Map(sc, q, sc.whole, true);
			p.Expand(q, false);
			if (shot == 8)
			{
				ToScreen(sc.whole, q, 600, -4300, sc.mx, sc.my);
				Tip t = p.Find(sc, true);
				CHECK(t.on && 0 == strcmp(t.title, "Barracks") && strstr(t.body, "Supplies 0 of 30"));
				p.Show(t);
			}
		}
		else
			p.Screen(sc, v, sd);
		if (shot >= 5 && shot < 8)
		{
			sd.commander = true;
			const Square sq = Place(ui).map;
			auto tip = [&](float wx, float wy, const char* title, const char* part) {
				ToScreen(v, sq, wx, wy, sc.mx, sc.my);
				Tip t = p.Find(sc, false);
				if (!t.on || strcmp(t.title, title) || !strstr(t.body, part))
					printf("FAILED tip at %.0f %.0f: \"%s\" / \"%s\", wanted \"%s\" / \"%s\"\n", wx, wy, t.title, t.body, title, part), s_failed++;
				return t;
			};
			tip(-6000, -21500, "Vehicle Factory", "Yours. Home stock: 140 of 200 supplies.");
			tip(-3600, -8800, "Vehicle Factory", "Damaged: 62 % health. Supplies 41 of 60.");
			tip(-14600, -10800, "Supply Depot", "Supplies 120 of 200, +12 a minute.");
			tip(-13000, -7600, "Barracks", "Supplies 4 of 30. From the depot: 120.");
			tip(13800, -4400, "Anti-Air Tower", "Enemy (Side 2).");
			tip(1500, -5500, "Zone C: Cooling Towers", "Yours. The enemy is taking it: 45 %.");
			tip(2000, 2500, "Zone E: Refinery Row", "Held by nobody. Your side is taking it: 70 %.");
			tip(-14800, -12500, "Refinery", "Cut off: no credits until your side holds its zone.");
			tip(6500, 1000, "Resource node", "Free");
			tip(-8600, -21300, "Kenji", "Your commander.");
			tip(6400, -500, "Enemy player", "Last seen 4 s ago.");
			tip(900, -2600, "Neutral soldier", "He guards a zone.");
			tip(2400, 1500, "Mutant", "attacks");
			tip(-7000, -14500, "Supply Truck", "Carries 40 of 60. Goes to: Barracks at Cooling Towers. An AI soldier drives.");
			tip(4000, -9000, "Supply crates", "10 supplies.");
			tip(-1500, -9500, "You", "arrow");
			tip(6500, -1500, "Attack here", "mark");
			sc.mx = sq.x + 3, sc.my = sq.y + 3;
			CHECK(!p.Find(sc, false).on);
			if (shot == 5)
				p.Show(tip(3600, -7600, "Sentry Turret", "Being built: 45 %. Dim until it is finished."));
			else if (shot == 6)
				p.Show(tip(-14600, -10800, "Supply Depot", ""));
			else
				p.Show(tip(-17000, -13000, "Radar Mast", "Shows enemies within 107 m."));
			float bx, by, bw, bh;
			Painter::ListRow(ui, Place(ui), 0, bx, by, bw, bh);
			CHECK(Painter::ListPlace(ui, sup, bx + 5, by + 5) == 21 && Painter::ListPlace(ui, sup, bx - 5, by + 5) == 0);
			float px, py;
			ToScreen(v, sq, 600, -4300, px, py);
			CHECK(Painter::PlaceAt(m, sup, v, sq, px + 3, py, 18) == 21 && Painter::PlaceAt(m, sup, v, sq, px + 60, py + 60, 18) == 0);
		}
		if (shot == 1)
		{
			h9fx::MarkMenu mm;
			h9fx::LanceState st = {};
			float px, py;
			ToScreen(v, Place(ui).map, 5000, -3000, px, py);
			h9fx::MenuOpen(mm, (int)px, (int)py, 5000, -3000, 0, true, true, st, 10, false, 0, 0, W, H, ui.Si(272), ui.Si(44));
			mm.hover = 0;
			p.Menu(mm, sc.whole);
		}
		static const char* const name[] = {"21_full_map", "21b_full_map_zoom_menu", "21d_full_map_64", "21_no_side", "21c_map_tab", "map_tip_frame", "map_tip_depot", "map_tip_mast", "map_tab_tip"};
		char path[512];
		snprintf(path, sizeof(path), "%s/%s_%dx%d.ppm", argv[2], name[shot], W, H);
		CHECK(g.SavePpm(path));
	}
	printf(s_failed ? "%d FAILED\n" : "all passed\n", s_failed);
	return s_failed != 0;
}
