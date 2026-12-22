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
		{9, 1, 0, 300, -8200}, {11, 1, h9st::BLD_FRAME, 3600, -7600}, {10, 2, 0, 13800, -4400}};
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
	const float at[5][2] = {{-8000, -19000}, {-13500, -9500}, {1500, -7000}, {-15500, 500}, {-4000, -7000}};
	for (int k = 0; k < crowd; k++)
		unit(20 + k, k % 9 == 0 ? h9st::UNIT_VEHICLE : h9st::UNIT_MATE, 1, 0, at[k % 5][0] + Rand() * 3500, at[k % 5][1] + Rand() * 3500);
	m.marks[m.nMarks++] = {1, h9st::MARK_ATTACK, 6500, -1500, 0};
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

	const char* map = argc > 3 && strcmp(argv[3], "-") ? argv[3] : nullptr;
	for (int shot = 0; shot < 5; shot++)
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
		h9map::Side sd;
		snprintf(sd.map, sizeof(sd.map), "rustwater");
		sd.wave = 14, sd.credits = 11840, sd.clock = 1122, sd.hp = 84, sd.armour = 50, sd.commander = shot == 1;
		View v = sc.whole;
		if (shot == 1 || shot == 3)
			Toggle(v, sc.whole, sc.x, sc.y);
		if (shot == 3)
			m.zones[3].letter = 'C', sd.hp = -1, sd.wave = -1, sd.credits = -1, sd.clock = -1, m.side = 0;
		Painter p(ui);
		if (shot == 4)
		{
			Square q;
			q.x = 300, q.y = 200, q.s = 640;
			p.Map(sc, q, sc.whole, true);
			p.Expand(q, false);
		}
		else
			p.Screen(sc, v, sd);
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
		static const char* const name[] = {"21_full_map", "21b_full_map_zoom_menu", "21d_full_map_64", "21_no_side", "21c_map_tab"};
		char path[512];
		snprintf(path, sizeof(path), "%s/%s_%dx%d.ppm", argv[2], name[shot], W, H);
		CHECK(g.SavePpm(path));
	}
	printf(s_failed ? "%d FAILED\n" : "all passed\n", s_failed);
	return s_failed != 0;
}
