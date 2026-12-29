// ---- H9 Strategy: the full-screen map in the UI v2 look (previews ui_v2\21, 21b, 21c, 21d) ----------------------------------------------------
// The map's overview as a square with the zones, the side's soldiers, vehicles and buildings, what the side has seen of the enemy and the
// commander's marks, zoomed by the wheel and moved by dragging; beside it the zones, the wave, the credits, the clock, his health, a legend and
// the keys. The Strategy window's Map tab draws the same square (Map alone). What there is to see is the server's feed (h9_strategy_calc.h): an
// enemy, his headquarters and his truck stand here only while st_radar sends them. Pure, as h9_cmdui.h: the engine part gives the overview.
#pragma once

#include "h9_cmdui_kit.h"
#include "h9_marker_v2.h" // MarkCol, MarkIcon
#include "h9_stfx_calc.h"
#include "h9_strategy_calc.h"
#include "h9_supply_calc.h"

#include <vector>

namespace h9map
{
const int GRID = 8; // squares a side: letters across, numbers down
const float ZOOM_MAX = 8.0f, ZOOM_STEP = 1.25f;
enum
{
	OP_ZNAMES = 15 // H9StNote: byte count, then for each zone its letter (a byte) and its name (a string)
};

struct Square // the map on the screen, pixels
{
	float x = 0, y = 0, s = 0;
	bool Has(float px, float py, float in = 0) const { return px >= x + in && px < x + s - in && py >= y + in && py < y + s - in; }
};
struct View // the world shown: its middle and half its width, units
{
	float cx = 0, cy = 0, half = 16000;
};

inline View Whole(const h9st::Model& m, const h9st::Overview& o)
{
	const h9st::View v = h9st::MapView(m, o);
	View w;
	w.cx = v.ox, w.cy = v.oy, w.half = v.range > 1 ? v.range : 1;
	return w;
}
inline void ToScreen(const View& v, const Square& q, float wx, float wy, float& px, float& py)
{
	px = q.x + (wx - v.cx + v.half) / (2 * v.half) * q.s;
	py = q.y + (v.cy + v.half - wy) / (2 * v.half) * q.s;
}
inline void ToWorld(const View& v, const Square& q, float px, float py, float& wx, float& wy)
{
	const float k = 2 * v.half / (q.s > 1 ? q.s : 1);
	wx = v.cx - v.half + (px - q.x) * k;
	wy = v.cy + v.half - (py - q.y) * k;
}
inline float Zoom(const View& v, const View& whole) { return whole.half / v.half; }
// The view kept on the map: no wider than the whole of it, never past its edge.
inline void Keep(View& v, const View& whole)
{
	const float least = whole.half / ZOOM_MAX;
	v.half = v.half > whole.half ? whole.half : (v.half < least ? least : v.half);
	const float room = whole.half - v.half;
	v.cx = h9st::ClampF(v.cx, whole.cx - room, whole.cx + room);
	v.cy = h9st::ClampF(v.cy, whole.cy - room, whole.cy + room);
}
// A step of the wheel: the point of the world under the cursor stays under it.
inline void Wheel(View& v, const View& whole, const Square& q, float px, float py, int steps)
{
	float ax, ay, bx, by;
	ToWorld(v, q, px, py, ax, ay);
	v.half *= powf(ZOOM_STEP, (float)-steps);
	const float least = whole.half / ZOOM_MAX;
	v.half = h9st::ClampF(v.half, least, whole.half);
	ToWorld(v, q, px, py, bx, by);
	v.cx += ax - bx, v.cy += ay - by;
	Keep(v, whole);
}
inline void Drag(View& v, const View& whole, const Square& q, float dx, float dy)
{
	const float k = 2 * v.half / (q.s > 1 ? q.s : 1);
	v.cx -= dx * k, v.cy += dy * k;
	Keep(v, whole);
}
// The whole map, or, when it is the whole already, where he stands at about 2.5 times.
inline void Toggle(View& v, const View& whole, float x, float y)
{
	if (Zoom(v, whole) > 1.01f)
	{
		v = whole;
		return;
	}
	v.half = whole.half / 2.5f;
	v.cx = x, v.cy = y;
	Keep(v, whole);
}
// "E5": the square of the whole map a point lies in.
inline void SquareName(const View& whole, float wx, float wy, char* out, size_t cap)
{
	const int c = h9st::ClampI((int)((wx - whole.cx + whole.half) / (2 * whole.half) * GRID), 0, GRID - 1);
	const int r = h9st::ClampI((int)((whole.cy + whole.half - wy) / (2 * whole.half) * GRID), 0, GRID - 1);
	snprintf(out, cap, "%c%d", 'A' + c, r + 1);
}

struct Names
{
	char of[128][24] = {}; // by the zone's letter
	const char* Of(char letter) const { return letter > 0 ? of[(int)letter] : ""; }
};
inline bool ParseNames(const void* buf, int size, Names& n)
{
	h9st::Reader r(buf, size);
	if (r.Byte() != OP_ZNAMES)
		return false;
	const int count = r.Byte();
	for (int i = 0; i < count && !r.bad; i++)
	{
		const int letter = r.Byte();
		char t[24] = {};
		int k = 0;
		for (int c = r.Byte(); c && !r.bad; c = r.Byte())
			if (k < (int)sizeof(t) - 1 && c >= 32 && c < 127)
				t[k++] = (char)c;
		if (!r.bad && letter > 32 && letter < 127)
			memcpy(n.of[letter], t, sizeof(t));
	}
	return !r.bad;
}

inline const char* BuildingIcon(int kind)
{
	// include\st_api.inc's ST_BLD_*
	static const char* const icon[] = {"build", "barracks", "refinery", "armory", "factory", "lab", "radio", "depot", "heli", "tower", "tower", "gunner", "spawn", "crates", "tower"};
	return kind >= 1 && kind < (int)(sizeof(icon) / sizeof(icon[0])) ? icon[kind] : icon[0];
}
const int BLD_RADAR = 6, BLD_REFINERY = 2, BLD_SUPPLY = 13;
inline const char* BuildingName(int kind)
{
	// st_build.sma's names, by ST_BLD_*
	static const char* const name[] = {"Building", "Barracks", "Refinery", "Armory", "Vehicle Factory", "Research Lab", "Radar Mast", "Repair Depot", "Helipad", "MG Tower", "Anti-Air Tower",
		"Sentry Turret", "Transporter Pad", "Supply Depot", "Anti-Tank Gun"};
	return kind >= 1 && kind < (int)(sizeof(name) / sizeof(name[0])) ? name[kind] : name[0];
}
inline const char* VehicleName(int type)
{
	static const char* const name[] = {"Vehicle", "Tank", "APC", "Command Truck", "Buggy", "Artillery", "Helicopter", "Mech Walker", "Gunship", "Supply Truck", "VTOL Gunship"};
	return type >= 1 && type < (int)(sizeof(name) / sizeof(name[0])) ? name[type] : name[0];
}

// The overview laid in a rectangle of the screen, its texture from (u0, v0) to (u1, v1). False: there is none.
typedef bool (*Backdrop)(void* user, float x, float y, float w, float h, float u0, float v0, float u1, float v1);

struct Scene
{
	const h9st::Model* m = nullptr;
	const h9fx::Fx* fx = nullptr;
	const Names* names = nullptr;
	h9st::Overview ov;
	View whole;
	float now = 0;
	bool me = false; // he stands in the world, at x, y, turned yaw degrees; self: his player number
	int self = 0;
	float x = 0, y = 0, yaw = 0;
	Backdrop backdrop = nullptr;
	void* user = nullptr;
	const h9sup::Model* sup = nullptr;             // the side's supplies; null or empty: the mode has none
	const char* (*playerName)(int slot) = nullptr; // "" or null: not known
	float mx = -1, my = -1;                        // the cursor, for the tooltip and the list's rows; -1 none
};

// "Tailings", "home" or "": where a point is, as the notices say it (the nearest zone, the side's own base is home).
inline const char* WhereName(const Scene& sc, float x, float y)
{
	const h9st::Zone* best = nullptr;
	float d = 0;
	for (int i = 1; i <= h9st::MAX_ZONES; i++)
	{
		const h9st::Zone& z = sc.m->zones[i];
		const float t = (z.x - x) * (z.x - x) + (z.y - y) * (z.y - y);
		if (z.have && (!best || t < d))
			best = &z, d = t;
	}
	return !best ? "" : (best->base && best->base == sc.m->side ? "home" : (sc.names ? sc.names->Of(best->letter) : ""));
}
inline const h9st::Building* BuildingOf(const h9st::Model& m, int handle)
{
	for (int i = 0; i < m.nBuildings; i++)
		if (m.buildings[i].handle == handle)
			return &m.buildings[i];
	return nullptr;
}
// "Barracks at Tailings", "Barracks 2 at Tailings" where two would read the same, "Home base".
inline void PlaceName(const Scene& sc, int place, char* out, size_t cap)
{
	const h9st::Building* b = place > 0 ? BuildingOf(*sc.m, place) : nullptr;
	if (!b)
	{
		snprintf(out, cap, "%s", place == 0 ? "Home base" : "Building");
		return;
	}
	const char* where = WhereName(sc, b->x, b->y);
	int nr = 1;
	for (int i = 0; sc.sup && i < sc.sup->n; i++)
	{
		const h9st::Building* o = BuildingOf(*sc.m, sc.sup->rows[i].place);
		if (o && o != b && o->kind == b->kind && o->handle < b->handle && 0 == strcmp(WhereName(sc, o->x, o->y), where))
			nr++;
	}
	char num[8] = "";
	if (nr > 1)
		snprintf(num, sizeof(num), " %d", nr);
	snprintf(out, cap, "%s%s%s%s", BuildingName(b->kind), num, where[0] ? " at " : "", where);
}

struct Tip
{
	bool on = false;
	float x = 0, y = 0; // the icon
	char title[64] = {}, body[200] = {};
};
// the panels' figures; -1: not known
struct Side
{
	char map[32] = {};
	int wave = -1, credits = -1, clock = -1, hp = -1, armour = 0;
	bool commander = false;
};

struct Layout
{
	Square map;
	float lx, rx, pw, top; // the two columns: their left ends, their width, their top
};
inline Layout Place(cmdui::Ui& ui)
{
	const float s = ui.Scale(), W = ui.G().Width() / s, H = ui.G().Height() / s;
	Layout l;
	float side = H - 80 < 1000 ? H - 80 : 1000;
	l.pw = h9st::ClampF((W - side) / 2 - 48, 300, 412);
	if (side > W - 2 * (l.pw + 48))
		side = W - 2 * (l.pw + 48);
	if (side < 200)
		side = 200;
	l.map.s = floorf(ui.S(side));
	l.map.x = floorf((ui.G().Width() - l.map.s) / 2);
	l.map.y = floorf((ui.G().Height() - l.map.s) / 2);
	l.top = floorf((ui.G().Height() - ui.S(1000)) / 2);
	const float gap = ui.S(24);
	l.lx = l.map.x - gap - ui.S(l.pw);
	l.rx = l.map.x + l.map.s + gap;
	return l;
}

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	Square q;
	View v;
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}

	// ---- shapes cut to the square ------------------------------------------------------------------------------------------------------------
	void Fill(const cmdui::Pt* p, int n, cmdui::Rgb c, int a)
	{
		cmdui::Pt in[80], out[80];
		if (n > 60)
			n = 60;
		memcpy(in, p, sizeof(cmdui::Pt) * n);
		for (int e = 0; e < 4 && n > 0; e++)
		{
			const float lim = e == 0 ? q.x : (e == 1 ? q.x + q.s : (e == 2 ? q.y : q.y + q.s));
			auto side = [&](const cmdui::Pt& t) { return e == 0 ? t.x - lim : (e == 1 ? lim - t.x : (e == 2 ? t.y - lim : lim - t.y)); };
			int k = 0;
			for (int i = 0; i < n; i++)
			{
				const cmdui::Pt &a0 = in[i], &b0 = in[(i + 1) % n];
				const float da = side(a0), db = side(b0);
				if (da >= 0)
					out[k++] = a0;
				if ((da >= 0) != (db >= 0))
				{
					const float t = da / (da - db);
					out[k++] = {a0.x + (b0.x - a0.x) * t, a0.y + (b0.y - a0.y) * t};
				}
			}
			n = k;
			memcpy(in, out, sizeof(cmdui::Pt) * n);
		}
		if (n >= 3)
			ui.Poly(in, n, c, a);
	}
	void Disc(float cx, float cy, float r, cmdui::Rgb c, int a)
	{
		if (q.Has(cx, cy, r + 1))
		{
			ui.Circle(cx, cy, r, c, a);
			return;
		}
		cmdui::Pt p[48];
		for (int i = 0; i < 48; i++)
			p[i] = {cx + cosf(i * 0.1308997f) * r, cy + sinf(i * 0.1308997f) * r};
		Fill(p, 48, c, a);
	}
	void Ring(float cx, float cy, float r, float w, cmdui::Rgb c, int a)
	{
		if (q.Has(cx, cy, r + w))
		{
			ui.Arc(cx, cy, r, 0, 360, w, c, a);
			return;
		}
		// the parts of it on the map, an arc a step
		const int N = 72;
		int from = -1;
		for (int i = 0; i <= N; i++)
		{
			const float t = (i + 0.5f) * 6.2831853f / N;
			const bool in = i < N && q.Has(cx + cosf(t) * r, cy + sinf(t) * r, w);
			if (in && from < 0)
				from = i;
			if (!in && from >= 0)
			{
				ui.Arc(cx, cy, r, from * 360.0f / N, i * 360.0f / N, w, c, a);
				from = -1;
			}
		}
	}
	void Diamond(float x, float y, float r, cmdui::Rgb c, int fill, float w)
	{
		const cmdui::Pt p[4] = {{x, y - r}, {x + r, y}, {x, y + r}, {x - r, y}};
		ui.Poly(p, 4, cmdui::BG, 230);
		ui.Poly(p, 4, c, fill);
		ui.Outline(p, 4, w, c, 255);
	}
	void Plate(float x, float y, float half, const char* icon, cmdui::Rgb c, int a, float edge)
	{
		cmdui::Pt p[8];
		const int n = kit.Shape(p, x - half, y - half, half * 2, half * 2, 4, 4);
		ui.Poly(p, n, cmdui::BG, 225 * a / 255);
		ui.Outline(p, n, edge, c, a);
		ui.Icon(icon, x - half * 0.7f, y - half * 0.7f, half * 1.4f, c, a);
	}
	void Foe(float x, float y, float r, cmdui::Rgb c, int a)
	{
		const cmdui::Pt d[3] = {{x, y - r * 1.25f}, {x + r * 1.3f, y + r * 1.0f}, {x - r * 1.3f, y + r * 1.0f}};
		const cmdui::Pt p[3] = {{x, y - r}, {x + r, y + r * 0.78f}, {x - r, y + r * 0.78f}};
		ui.Poly(d, 3, cmdui::BG, a * 200 / 255);
		ui.Poly(p, 3, c, a);
	}
	void Fang(float x, float y, float r, int a)
	{
		auto put = [&](float k, cmdui::Rgb c, int al) {
			const cmdui::Pt l[3] = {{x - k, y - k * 0.8f}, {x + k * 0.15f, y - k * 0.8f}, {x - k * 0.45f, y + k}};
			const cmdui::Pt q[3] = {{x - k * 0.15f, y - k * 0.8f}, {x + k, y - k * 0.8f}, {x + k * 0.45f, y + k}};
			ui.Poly(l, 3, c, al);
			ui.Poly(q, 3, c, al);
		};
		put(r + fmaxf(1.5f, r * 0.3f), cmdui::BG, a * 200 / 255);
		put(r, {190, 230, 60}, a); // h9st::MUTANT
	}
	void Arrow(float x, float y, float len, float yaw, cmdui::Rgb c)
	{
		const float a = yaw * 3.14159265f / 180.0f, fx = cosf(a), fy = -sinf(a), rx = -fy, ry = fx;
		auto put = [&](float k, cmdui::Rgb col, int al) {
			const float L = len * k;
			const cmdui::Pt tip = {x + fx * L * 0.6f, y + fy * L * 0.6f}, back = {x - fx * L * 0.15f, y - fy * L * 0.15f};
			const cmdui::Pt l = {x - fx * L * 0.45f + rx * L * 0.42f, y - fy * L * 0.45f + ry * L * 0.42f}, r = {x - fx * L * 0.45f - rx * L * 0.42f, y - fy * L * 0.45f - ry * L * 0.42f};
			const cmdui::Pt one[3] = {tip, l, back}, two[3] = {tip, back, r};
			ui.Poly(one, 3, col, al);
			ui.Poly(two, 3, col, al);
		};
		put(1.35f, cmdui::BG, 220);
		put(1.0f, c, 255);
	}

	// ---- the square ---------------------------------------------------------------------------------------------------------------------------
	// tab: the Strategy window's Map tab: smaller, no zone names (the list beside it has them).
	void Map(const Scene& sc, const Square& sq, const View& view, bool tab)
	{
		q = sq, v = view;
		const h9st::Model& m = *sc.m;
		const float k = q.s / (2 * v.half); // pixels a unit
		const float z = tab ? 0.8f : 1.0f;
		ui.Rect(q.x, q.y, q.s, q.s, cmdui::VOIDC, 235);
		if (sc.backdrop && sc.ov.have)
		{
			// the overview may be smaller than the view: only its own square of it
			float u0, v0, u1, v1;
			h9st::OverviewUV(sc.ov, v.cx - v.half, v.cy + v.half, u0, v0);
			h9st::OverviewUV(sc.ov, v.cx + v.half, v.cy - v.half, u1, v1);
			if (sc.backdrop(sc.user, q.x, q.y, q.s, q.s, u0, v0, u1, v1))
				ui.Rect(q.x, q.y, q.s, q.s, cmdui::VOIDC, 56);
		}
		// the grid is the map's own: it moves and grows with it
		const float cell = 2 * sc.whole.half / GRID;
		for (int i = 0; i <= GRID; i++)
		{
			float gx, gy;
			ToScreen(v, q, sc.whole.cx - sc.whole.half + i * cell, sc.whole.cy + sc.whole.half - i * cell, gx, gy);
			if (gx > q.x + 1 && gx < q.x + q.s - 1)
				ui.Rect(floorf(gx), q.y, 1, q.s, cmdui::PURPLE, 44);
			if (gy > q.y + 1 && gy < q.y + q.s - 1)
				ui.Rect(q.x, floorf(gy), q.s, 1, cmdui::PURPLE, 44);
		}
		auto at = [&](float wx, float wy, float& x, float& y, float in) {
			ToScreen(v, q, wx, wy, x, y);
			return q.Has(x, y, in);
		};
		float x, y;
		// a Radar Mast's reach
		if (m.mast > 0)
			for (int i = 0; i < m.nBuildings; i++)
			{
				const h9st::Building& b = m.buildings[i];
				if (b.kind != BLD_RADAR || b.side != m.side || (b.flags & h9st::BLD_FRAME))
					continue;
				at(b.x, b.y, x, y, 0);
				Disc(x, y, m.mast * k, cmdui::GOOD, 12);
				Ring(x, y, m.mast * k, fmaxf(1, ui.S(1.5f)), cmdui::GOOD, 150);
			}
		// the zones' ground
		for (int i = 1; i <= h9st::MAX_ZONES; i++)
		{
			const h9st::Zone& zn = m.zones[i];
			if (!zn.have)
				continue;
			at(zn.x, zn.y, x, y, 0);
			const cmdui::Rgb c = cmdui::SideCol(zn.owner);
			Disc(x, y, zn.radius * k, c, 24);
			Ring(x, y, zn.radius * k, 1, c, 130);
		}
		// the names, under everything that moves
		if (!tab && sc.names)
			for (int i = 1; i <= h9st::MAX_ZONES; i++)
			{
				const h9st::Zone& zn = m.zones[i];
				if (!zn.have || !at(zn.x, zn.y, x, y, ui.S(30)))
					continue;
				const bool taking = Taking(zn);
				char t[40];
				snprintf(t, sizeof(t), taking && zn.progress > 0 ? "%s  %d%%" : (i == m.keyZone ? "%s  x2" : "%s"), sc.names->Of(zn.letter), zn.progress);
				if (!t[0])
					continue;
				const float w = ui.TextW(t, cmdui::F_BODY_BOLD, 19) + ui.S(14), px = h9st::ClampF(x - w / 2, q.x + 2, q.x + q.s - w - 2);
				kit.Slab(px, y + ui.S(32), w, ui.S(23), 4, cmdui::BG, 205);
				ui.Text(px + w / 2, y + ui.S(43.5f), t, cmdui::F_BODY_BOLD, 19, taking ? cmdui::WARN : cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true, false);
			}
		// the nodes, then the buildings (an enemy one only once his side has seen it: the server sends no other)
		const bool blink = ((int)(sc.now * 2.0f)) % 2 == 0;
		for (int i = 1; i <= h9st::MAX_NODES; i++)
		{
			const h9st::Node& n = m.nodes[i];
			if (!n.have || !at(n.x, n.y, x, y, ui.S(8)))
				continue;
			const float r = ui.S(6.5f * z);
			Diamond(x, y, r, n.owner ? cmdui::SideCol(n.owner) : cmdui::WARN, n.owner ? 160 : 40, fmaxf(1, ui.S(1.5f)));
			if (n.state == h9st::NODE_CUTOFF && n.owner)
				ui.Arc(x, y, r + ui.S(4), 0, 360, fmaxf(1.5f, ui.S(2)), cmdui::BAD, blink ? 255 : 130);
		}
		for (int i = 0; i < m.nBuildings; i++)
		{
			const h9st::Building& b = m.buildings[i];
			if (b.kind == 2) // a refinery is its node's diamond, coloured
				continue;
			if (at(b.x, b.y, x, y, ui.S(14)))
				Plate(x, y, ui.S((b.kind >= 9 ? 10.0f : 13.0f) * z), BuildingIcon(b.kind), cmdui::SideCol(b.side), (b.flags & h9st::BLD_FRAME) ? 120 : 255, 1);
		}
		// the side's soldiers and vehicles, above the names and under the zones' letters
		const float since = sc.now - m.unitsAt;
		int near = 0;
		for (int i = 0; i < m.nUnits; i++)
			near += !h9st::UnitSpotted(m.units[i].kind);
		const float dot = ui.S(tab ? 3.5f : (near > 24 && Zoom(v, sc.whole) < 1.5f ? 4.0f : 6.0f));
		for (int pass = 0; pass < 2; pass++)
		{
			if (pass == 1)
				Zones(sc, tab, z);
			for (int i = 0; i < m.nUnits; i++)
			{
				const h9st::Unit& u = m.units[i];
				const float al = h9st::UnitAlpha(u, since, m.hold);
				// first the crowd, then over the letters who matters: the enemy, the commander and the trucks
				const bool over = h9st::UnitSpotted(u.kind) || u.kind == h9st::UNIT_COMMANDER || u.kind == h9st::UNIT_TRUCK;
				if (al <= 0 || over != (pass == 1) || !at(u.x, u.y, x, y, ui.S(10)))
					continue;
				const int a = (int)(255 * al);
				const cmdui::Rgb c = cmdui::SideCol(u.side);
				switch (u.kind)
				{
				case h9st::UNIT_ENEMY:
					Foe(x, y, ui.S(9 * z), c, a);
					break;
				case h9st::UNIT_FOEAI:
					Foe(x, y, ui.S(6 * z), c, a);
					break;
				case h9st::UNIT_MUTANT:
					Fang(x, y, ui.S(8 * z), a);
					break;
				case h9st::UNIT_VEHICLE:
				{
					const float half = dot * 2.1f;
					ui.Circle(x, y, half, cmdui::BG, a * 190 / 255);
					ui.Icon("vehicles", x - half, y - half, half * 2, c, a);
					break;
				}
				case h9st::UNIT_TRUCK:
					Plate(x, y, ui.S(17 * z), "hq", c, a, fmaxf(1.5f, ui.S(2)));
					break;
				case h9st::UNIT_COMMANDER:
					cmdui::Kit(ui).Star(x, y, ui.S(10 * z), c, a); // as over his head
					break;
				case h9st::UNIT_AI:
					ui.Circle(x, y, dot * 0.75f + ui.S(1), cmdui::BG, a * 220 / 255);
					ui.Circle(x, y, dot * 0.75f, c, a);
					break;
				default:
					if (sc.me && u.player == sc.self)
						break; // himself: his arrow
					ui.Circle(x, y, dot + ui.S(1.5f), cmdui::BG, a * 230 / 255);
					ui.Circle(x, y, dot, c, a);
					break;
				}
				if (h9st::OfSquad(m, u) && !(sc.me && u.player == sc.self))
					h9st::v2::Chevron(ui, x, y - dot - ui.S(tab ? 5.0f : 8.0f), ui.S(tab ? 5.0f : 8.0f), a);
			}
		}
		Supplies(sc, tab, z);
		// the marks
		for (int i = 0; i < m.nMarks; i++)
		{
			const h9st::Mark& mk = m.marks[i];
			if (!at(mk.x, mk.y, x, y, ui.S(24)))
				continue;
			const cmdui::Rgb c = h9st::v2::MarkCol(mk.kind);
			const float r = ui.S(30 * z);
			static const char* const word[] = {"", "ATTACK", "MOVE", "DEFEND", "YOUR ORDER", "RALLY", "SQUAD: ATTACK", "SQUAD: DEFEND", "SQUAD: GO"};
			ui.Arc(x, y, r, 0, 360, fmaxf(1.5f, ui.S(2)), c, 255);
			if (!tab)
				ui.Text(x, y - r - ui.S(12), word[mk.kind >= 1 && mk.kind <= h9st::MARK_SQUAD_MOVE ? mk.kind : 2], cmdui::F_DISPLAY, 13, c, 255, cmdui::AL_CENTRE, 1.5f, true);
			ui.Icon(h9st::v2::MarkIcon(mk.kind), x + r * 0.55f, y - r * 1.15f, ui.S(18 * z), c);
		}
		if (sc.fx)
			Effects(*sc.fx, sc.now, k);
		if (sc.me && at(sc.x, sc.y, x, y, ui.S(6)))
			Arrow(x, y, ui.S(28 * z), sc.yaw, cmdui::WHITE);
		// the letters across and the numbers down, over the map's edge
		for (int i = 0; i < GRID; i++)
		{
			float lx, ly;
			ToScreen(v, q, sc.whole.cx - sc.whole.half + (i + 0.5f) * cell, sc.whole.cy + sc.whole.half - (i + 0.5f) * cell, lx, ly);
			char t[4] = {(char)('A' + i), 0};
			if (lx > q.x + ui.S(24) && lx < q.x + q.s - ui.S(10))
				ui.Text(lx, q.y + ui.S(14), t, cmdui::F_MONO, tab ? 14.0f : 17.0f, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true);
			snprintf(t, sizeof(t), "%d", i + 1);
			if (ly > q.y + ui.S(26) && ly < q.y + q.s - ui.S(10))
				ui.Text(q.x + ui.S(12), ly, t, cmdui::F_MONO, tab ? 14.0f : 17.0f, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true);
		}
		cmdui::Pt f[8];
		const int n = kit.Shape(f, q.x, q.y, q.s, q.s, 0, 0);
		ui.Outline(f, n, ui.Hair() + 0.4f, cmdui::EDGE, 255);
	}

	static bool Taking(const h9st::Zone& z) { return z.taker != 0 && z.taker != z.owner; }

	void Zones(const Scene& sc, bool tab, float z)
	{
		for (int i = 1; i <= h9st::MAX_ZONES; i++)
		{
			const h9st::Zone& zn = sc.m->zones[i];
			float x, y;
			if (!zn.have)
				continue;
			ToScreen(v, q, zn.x, zn.y, x, y);
			if (!q.Has(x, y, ui.S(tab ? 16.0f : 24.0f)))
				continue;
			Diamond(x, y, ui.S(20 * z), cmdui::SideCol(zn.owner), zn.owner ? 80 : 30, fmaxf(1.5f, ui.S(2)));
			if (i == sc.m->keyZone)
				Diamond(x, y, ui.S(27 * z), cmdui::WARN, 0, fmaxf(1.5f, ui.S(2.5f)));
			const char t[2] = {zn.letter, 0};
			ui.Text(x, y, t, cmdui::F_DISPLAY, tab ? 14.0f : 18.0f, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true, false);
			if (Taking(zn))
			{
				const float r = ui.S(29 * z), w = fmaxf(2, ui.S(4 * z));
				if (zn.progress > 0)
					ui.Arc(x, y, r, -90, -90 + 3.6f * (zn.progress > 100 ? 100 : zn.progress), w, cmdui::WARN, 255);
				else
				{
					const float s = fmodf(sc.now * 180.0f, 360.0f);
					for (int a = 0; a < 4; a++)
						ui.Arc(x, y, r, s + a * 90, s + a * 90 + 45, w, cmdui::WARN, 255);
				}
			}
		}
	}

	static cmdui::Rgb StockCol(const h9sup::Row& r) { return (r.bits & h9sup::B_IDLE) ? cmdui::MUTED : (h9sup::Level(r) == 0 ? cmdui::BAD : (h9sup::Level(r) == 1 ? cmdui::WARN : cmdui::GOOD)); }

	// Under each own building that stores supplies: a crate, "12/30" and a bar; the trucks with what they carry and a line to where they
	// go; the crates of a lost one.
	void Supplies(const Scene& sc, bool tab, float z)
	{
		if (!sc.sup)
			return;
		const h9st::Model& m = *sc.m;
		const h9sup::Model& s = *sc.sup;
		const bool blink = ((int)(sc.now * 2.5f)) % 2 == 0;
		auto home = [&](float& wx, float& wy) {
			for (int i = 1; i <= h9st::MAX_ZONES; i++)
				if (m.zones[i].have && m.side && m.zones[i].base == m.side)
				{
					wx = m.zones[i].x, wy = m.zones[i].y;
					return true;
				}
			return false;
		};
		auto where = [&](int place, float& wx, float& wy) {
			if (place == 0)
				return home(wx, wy);
			const h9st::Building* b = BuildingOf(m, place);
			if (b)
				wx = b->x, wy = b->y;
			return b != nullptr;
		};
		float x, y, wx, wy;
		for (int i = 0; i < s.nTrucks; i++)
		{
			const h9sup::Truck& t = s.trucks[i];
			if (t.to < 0 || !where(t.to, wx, wy))
				continue;
			float x2, y2;
			ToScreen(v, q, t.x, t.y, x, y);
			ToScreen(v, q, wx, wy, x2, y2);
			const float dx = x2 - x, dy = y2 - y, len = sqrtf(dx * dx + dy * dy), step = ui.S(11);
			for (float d = step * 1.6f; d < len - step; d += step)
			{
				const float px = x + dx * d / len, py = y + dy * d / len;
				if (q.Has(px, py, 3))
					ui.Circle(px, py, fmaxf(1, ui.S(1.6f)), cmdui::ORANGE, 190);
			}
		}
		for (int i = 0; i < s.n; i++)
		{
			const h9sup::Row& r = s.rows[i];
			if (!where(r.place, wx, wy))
				continue;
			ToScreen(v, q, wx, wy, x, y);
			if (!q.Has(x, y, ui.S(14)))
				continue;
			char t[16];
			snprintf(t, sizeof(t), "%d/%d", r.amount, r.cap);
			const float size = tab ? 13.0f : 16.0f, h = ui.S(tab ? 15.0f : 18.0f), ic = ui.S(tab ? 11.0f : 14.0f), w = ui.TextW(t, cmdui::F_MONO, size) + ic + ui.S(9);
			const bool sharp = !r.place && !tab && sc.names; // the base's name stands under its letter
			const float px = h9st::ClampF(x - w / 2, q.x + 2, q.x + q.s - w - 2), py = y + ui.S(r.place ? 15.0f * z : (sharp ? 57.0f : 22.0f));
			if (py + h + ui.S(4) > q.y + q.s)
				continue;
			const cmdui::Rgb c = StockCol(r);
			const int a = h9sup::Level(r) == 0 && !(r.bits & h9sup::B_IDLE) && blink ? 110 : 255;
			kit.Slab(px, py, w, h + ui.S(4), 3, cmdui::BG, 225);
			ui.Icon("crates", px + ui.S(3), py + (h - ic) / 2, ic, c, a);
			ui.Text(px + ic + ui.S(6), py + h / 2, t, cmdui::F_MONO, size, c, a, cmdui::AL_LEFT, 0, true, false);
			ui.Rect(px + ui.S(2), py + h, w - ui.S(4), fmaxf(2, ui.S(2)), cmdui::LINE, 255);
			ui.Rect(px + ui.S(2), py + h, (w - ui.S(4)) * h9sup::Share(r), fmaxf(2, ui.S(2)), c, a);
		}
		for (int i = 0; i < s.nCrates; i++)
		{
			ToScreen(v, q, s.crates[i].x, s.crates[i].y, x, y);
			if (q.Has(x, y, ui.S(12)))
				Plate(x, y, ui.S(10 * z), "crates", cmdui::WARN, 255, 1);
		}
		for (int i = 0; i < s.nTrucks; i++)
		{
			const h9sup::Truck& t = s.trucks[i];
			ToScreen(v, q, t.x, t.y, x, y);
			if (!q.Has(x, y, ui.S(16)))
				continue;
			const float half = ui.S(12 * z);
			Plate(x, y, half, "truck", cmdui::ORANGE, 255, 1);
			char n[8];
			snprintf(n, sizeof(n), "%d", t.load);
			const float w = ui.TextW(n, cmdui::F_MONO, tab ? 13.0f : 15.0f) + ui.S(6), h = ui.S(tab ? 14.0f : 16.0f);
			kit.Slab(x + half - ui.S(4), y - half - h / 2, w, h, 3, cmdui::BG, 235);
			ui.Text(x + half - ui.S(1), y - half, n, cmdui::F_MONO, tab ? 13.0f : 15.0f, t.load > 0 ? cmdui::TEXT : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
		}
	}

	// The own building with a stock nearest to a point of the screen, within its icon; 0 none.
	static int PlaceAt(const h9st::Model& m, const h9sup::Model& s, const View& v, const Square& q, float px, float py, float reach)
	{
		int best = 0;
		float d = reach * reach;
		for (int i = 0; i < s.n; i++)
		{
			const h9st::Building* b = s.rows[i].place > 0 ? BuildingOf(m, s.rows[i].place) : nullptr;
			float x, y;
			if (!b)
				continue;
			ToScreen(v, q, b->x, b->y, x, y);
			const float t = (x - px) * (x - px) + (y - py) * (y - py);
			if (t <= d)
				d = t, best = b->handle;
		}
		return best;
	}

	// What stands under the cursor, in plain words: the icon whose middle is nearest. After Map, whose view and square it uses. It says
	// only what the server sent this side, so nothing of an enemy beyond what the map already shows.
	Tip Find(const Scene& sc, bool tab) const
	{
		Tip tip;
		if (!q.Has(sc.mx, sc.my))
			return tip;
		const h9st::Model& m = *sc.m;
		const float z = tab ? 0.8f : 1.0f;
		float best = 1e9f;
		char t[96];
		auto hit = [&](float wx, float wy, float r) {
			float x, y;
			ToScreen(v, q, wx, wy, x, y);
			const float d = sqrtf((x - sc.mx) * (x - sc.mx) + (y - sc.my) * (y - sc.my));
			if (!q.Has(x, y, 1) || d > ui.S(r * z + 4) || d >= best)
				return false;
			best = d;
			tip = Tip();
			tip.on = true, tip.x = x, tip.y = y;
			return true;
		};
		auto title = [&](const char* s) { snprintf(tip.title, sizeof(tip.title), "%s", s); };
		auto add = [&](const char* s) {
			const size_t n = strlen(tip.body);
			snprintf(tip.body + n, sizeof(tip.body) - n, "%s%s", n ? " " : "", s);
		};
		auto whose = [&](int side) {
			if (!m.side)
				snprintf(t, sizeof(t), "%s.", h9st::SideName(m, side));
			else
				snprintf(t, sizeof(t), side == m.side ? "Yours." : "Enemy (%s).", h9st::SideName(m, side));
			add(t);
		};
		auto seen = [&](int age) {
			if (age > 1)
				snprintf(t, sizeof(t), "Last seen %d s ago.", age), add(t);
			else
				add("Seen now.");
		};
		auto name = [&](int slot, const char* none) {
			const char* s = sc.playerName ? sc.playerName(slot) : nullptr;
			title(s && s[0] ? s : none);
		};
		for (int i = 1; i <= h9st::MAX_ZONES; i++)
		{
			const h9st::Zone& zn = m.zones[i];
			if (!zn.have || !hit(zn.x, zn.y, 20))
				continue;
			const char* n = sc.names ? sc.names->Of(zn.letter) : "";
			snprintf(t, sizeof(t), n[0] ? "Zone %c: %s" : "Zone %c", zn.letter, n);
			title(t);
			if (i == m.keyZone)
				add("The key zone: it counts double.");
			if (zn.base)
				add(m.side ? (zn.base == m.side ? "Your home base." : "The enemy's home base.") : "A home base.");
			if (!zn.owner)
				add("Held by nobody.");
			else
				whose(zn.owner);
			if (Taking(zn))
			{
				const char* who = !m.side ? h9st::SideName(m, zn.taker) : (zn.taker == m.side ? "Your side" : "The enemy");
				if (zn.progress > 0)
					snprintf(t, sizeof(t), "%s is taking it: %d %%.", who, zn.progress);
				else
					snprintf(t, sizeof(t), "%s is taking it.", who);
				add(t);
			}
			if (zn.defended && zn.defenders > 0)
				snprintf(t, sizeof(t), "%d defenders alive.", zn.defenders), add(t);
		}
		for (int i = 1; i <= h9st::MAX_NODES; i++)
		{
			const h9st::Node& n = m.nodes[i];
			if (!n.have || !hit(n.x, n.y, 7))
				continue;
			if (!n.owner)
			{
				title("Resource node");
				add("Free: a Refinery built here brings credits.");
				continue;
			}
			title("Refinery");
			whose(n.owner);
			if (n.state == h9st::NODE_FRAME)
				add("Still being built.");
			else if (n.state == h9st::NODE_CUTOFF)
				add(n.owner == m.side ? "Cut off: no credits until your side holds its zone." : "Cut off from its side.");
			else if (n.owner == m.side)
				add("Brings credits.");
		}
		for (int i = 0; i < m.nBuildings; i++)
		{
			const h9st::Building& b = m.buildings[i];
			if (b.kind == BLD_REFINERY || !hit(b.x, b.y, b.kind >= 9 ? 11.0f : 14.0f))
				continue;
			title(BuildingName(b.kind));
			whose(b.side);
			const bool frame = (b.flags & h9st::BLD_FRAME) != 0;
			if (b.side != m.side || !m.side)
			{
				if (frame)
					add("Still being built.");
				continue;
			}
			if (b.told && b.state == h9st::COND_RAZING)
				add("Being razed.");
			else if (frame && b.told)
				snprintf(t, sizeof(t), "Being built: %d %%. Dim until it is finished.", b.percent), add(t);
			else if (frame)
				add("Being built. Dim until it is finished.");
			else if (b.told && b.percent < 100)
				snprintf(t, sizeof(t), "Damaged: %d %% health.", b.percent), add(t);
			else if (b.told)
				add("Undamaged.");
			if (b.kind == BLD_RADAR && m.mast > 0 && !frame)
				snprintf(t, sizeof(t), "Shows enemies within %d m.", (int)(m.mast / 39.37f + 0.5f)), add(t);
			const h9sup::Row* r = sc.sup ? sc.sup->Of(b.handle) : nullptr;
			const h9sup::Row* home = sc.sup ? sc.sup->Of(0) : nullptr;
			if (!r && home && !frame && (b.kind == 1 || b.kind == 4 || b.kind == 8 || b.kind == BLD_SUPPLY))
				snprintf(t, sizeof(t), "Home stock: %d of %d supplies.", home->amount, home->cap), add(t);
			if (!r || frame)
				continue;
			snprintf(t, sizeof(t), "Supplies %d of %d%s", r->amount, r->cap, !(r->bits & h9sup::B_DEPOT) ? "." : (r->amount >= r->cap ? ", full." : ","));
			add(t);
			if ((r->bits & h9sup::B_DEPOT) && r->amount < r->cap)
				snprintf(t, sizeof(t), "+%d a minute.", r->rate), add(t);
			const h9sup::Row* d = r->depot > 0 ? sc.sup->Of(r->depot) : nullptr;
			if (d)
				snprintf(t, sizeof(t), "From the depot: %d.", d->amount), add(t);
		}
		const float since = sc.now - m.unitsAt;
		for (int i = 0; i < m.nUnits; i++)
		{
			const h9st::Unit& u = m.units[i];
			if (h9st::UnitAlpha(u, since, m.hold) <= 0 || (sc.me && u.player == sc.self && u.player > 0))
				continue;
			const bool big = u.kind == h9st::UNIT_TRUCK || u.kind == h9st::UNIT_VEHICLE;
			if (!hit(u.x, u.y, big ? 14.0f : 8.0f))
				continue;
			switch (u.kind)
			{
			case h9st::UNIT_ENEMY: title("Enemy player"); seen(u.age); break;
			case h9st::UNIT_FOEAI: title(u.side ? "Enemy AI soldier" : "Neutral soldier"); if (!u.side) add("He guards a zone."); seen(u.age); break;
			case h9st::UNIT_MUTANT: title("Mutant"); add("It attacks everybody."); seen(u.age); break;
			case h9st::UNIT_VEHICLE: title(VehicleName(u.type)); whose(u.side); if (m.side && u.side != m.side) seen(u.age); break;
			case h9st::UNIT_TRUCK: title("Command Truck"); whose(u.side); add("The headquarters."); break;
			case h9st::UNIT_COMMANDER: name(u.player, "Commander"); add(u.side == m.side ? "Your commander." : "Commander."); break;
			case h9st::UNIT_AI: title("AI soldier"); whose(u.side); break;
			default: name(u.player, "Soldier"); add(h9st::OfSquad(m, u) ? "In your squad." : m.side ? "On your side." : h9st::SideName(m, u.side)); break;
			}
		}
		if (sc.sup)
		{
			char p[64];
			for (int i = 0; i < sc.sup->nTrucks; i++)
			{
				const h9sup::Truck& k = sc.sup->trucks[i];
				if (!hit(k.x, k.y, 15))
					continue;
				title("Supply Truck");
				snprintf(t, sizeof(t), "Yours. Carries %d of %d.", k.load, k.cap);
				add(t);
				if (k.to >= 0)
					PlaceName(sc, k.to, p, sizeof(p)), snprintf(t, sizeof(t), "Goes to: %s.", p), add(t);
				const char* who = k.driver > 0 && k.driver < 255 && sc.playerName ? sc.playerName(k.driver) : nullptr;
				if (who && who[0])
					snprintf(t, sizeof(t), "Driver: %s.", who), add(t);
				else
					add(k.driver == 255 ? "An AI soldier drives." : "Nobody drives it.");
			}
			for (int i = 0; i < sc.sup->nCrates; i++)
				if (hit(sc.sup->crates[i].x, sc.sup->crates[i].y, 11))
				{
					title("Supply crates");
					snprintf(t, sizeof(t), "%d supplies. A supply truck of either side can take them.", sc.sup->crates[i].amount);
					add(t);
				}
		}
		for (int i = 0; i < m.nMarks; i++)
			if (hit(m.marks[i].x, m.marks[i].y, 26))
			{
				static const char* const word[] = {"Mark", "Attack here", "Move here", "Defend here", "Your order", "Rally point", "Squad: attack here", "Squad: defend here", "Squad: go here"};
				const int k = m.marks[i].kind;
				title(word[k >= 1 && k <= h9st::MARK_SQUAD_MOVE ? k : 0]);
				add(h9st::MarkOfSquad(k) ? "Your squad leader's order." : k == h9st::MARK_ORDER ? "Where your commander sends you." : "Your commander's mark.");
			}
		if (sc.fx)
		{
			for (const h9fx::Strike& s : sc.fx->strikes)
				if (s.have && hit(s.x, s.y, 20))
					title("Orbital Lance"), add(h9fx::Warning(s, sc.now) ? "It strikes here. Get out of the ring." : "It is striking here.");
			for (const h9fx::Ping& p : sc.fx->pings)
				if (p.have && h9fx::PingAlpha(sc.now - p.at) > 0 && hit(p.x, p.y, 12))
				{
					title("Ping");
					const char* who = p.player > 0 && sc.playerName ? sc.playerName(p.player) : nullptr;
					snprintf(t, sizeof(t), "%s points here.", who && who[0] ? who : "Someone of your side");
					add(t);
				}
		}
		if (sc.me && hit(sc.x, sc.y, 12))
			title("You"), add("The arrow points the way you look.");
		return tip;
	}
	// The tooltip beside its icon, inside the square.
	void Show(const Tip& tip)
	{
		if (!tip.on)
			return;
		char lines[6][128];
		float wRef = q.s < ui.S(700) ? 270.0f : 330.0f;
		if (ui.S(wRef) > q.s - ui.S(16))
			wRef = (q.s - ui.S(16)) / ui.Scale();
		const float w = ui.S(wRef), h = ui.S(50) + kit.Wrap(tip.body, cmdui::F_BODY_MED, 19, w - ui.S(28), lines, 6) * ui.S(24), gap = ui.S(24);
		float x = tip.x + gap, y = tip.y - ui.S(16);
		if (x + w > q.x + q.s - ui.S(6))
			x = tip.x - gap - w;
		if (x < q.x + ui.S(6)) // no room beside it: under it or over it
		{
			x = h9st::ClampF(tip.x - w / 2, q.x + ui.S(6), q.x + q.s - w - ui.S(6));
			y = tip.y + gap + h < q.y + q.s - ui.S(6) ? tip.y + gap : tip.y - gap - h;
		}
		y = h9st::ClampF(y, q.y + ui.S(6), q.y + q.s - h - ui.S(6));
		ui.Arc(tip.x, tip.y, ui.S(19), 0, 360, fmaxf(1.5f, ui.S(2)), cmdui::WHITE, 230);
		char up[64];
		snprintf(up, sizeof(up), "%s", tip.title);
		kit.Tooltip(x, y, up, tip.body, nullptr, 0, wRef);
	}

	// With supplies on, the full map has two panels more: SUPPLIES in the right column under the legend, TRUCKS in the left one under the zones.
	// The legend, the keys and the zoom are lower then, and the zones' rows, nothing of them is left out.
	static const int LIST_ROWS = 7, LIST_TRUCKS = 3;
	static constexpr float LEGEND_H = 378, KEYS_H = 242, ZOOM_H = 112, PANEL_GAP = 14, SUP_Y = LEGEND_H + PANEL_GAP, SUP_H = 226, SUP_ROW = 26, TRUCKS_H = 134;
	static bool ListRow(cmdui::Ui& ui, const Layout& l, int i, float& x, float& y, float& w, float& h)
	{
		x = l.rx + ui.S(16), w = ui.S(l.pw - 32), h = ui.S(SUP_ROW - 2), y = l.top + ui.S(SUP_Y + 39 + i * SUP_ROW);
		return i < LIST_ROWS;
	}
	void List(const Scene& sc, const Layout& l, bool commander)
	{
		const h9sup::Model& s = *sc.sup;
		const float x = l.rx + ui.S(24), r = l.rx + ui.S(l.pw - 24);
		int order[h9sup::MAX_ROWS];
		const int n = h9sup::Order(s, order), shown = n > LIST_ROWS ? LIST_ROWS : n;
		char t[64];
		kit.Panel(l.rx, l.top + ui.S(SUP_Y), ui.S(l.pw), ui.S(SUP_H));
		if (n > shown)
			snprintf(t, sizeof(t), "+%d more", n - shown);
		else
			snprintf(t, sizeof(t), "%s", commander ? "click: send a truck" : "");
		kit.Caption(x, l.top + ui.S(SUP_Y + 23), "SUPPLIES", r, t[0] ? t : nullptr);
		for (int i = 0; i < shown; i++)
		{
			const h9sup::Row& row = s.rows[order[i]];
			float bx, by, bw, bh;
			ListRow(ui, l, i, bx, by, bw, bh);
			const bool hot = commander && row.place > 0 && sc.mx >= bx && sc.mx < bx + bw && sc.my >= by && sc.my < by + bh;
			const cmdui::Rgb c = StockCol(row);
			kit.Slab(bx, by, bw, bh, 4, hot ? cmdui::RAISED : cmdui::SURFACE, hot ? 255 : 170, hot ? &cmdui::ORANGE : nullptr, 255);
			PlaceName(sc, row.place, t, sizeof(t));
			char v2[24];
			snprintf(v2, sizeof(v2), "%d/%d", row.amount, row.cap);
			const float mid = by + bh / 2 - ui.S(1.5f), vw = (float)ui.TextW(v2, cmdui::F_MONO, 15);
			ui.Text(bx + ui.S(10), mid, t, cmdui::F_BODY_BOLD, 16, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false, bw - vw - ui.S(30));
			ui.Text(bx + bw - ui.S(10), mid, v2, cmdui::F_MONO, 15, c, 255, cmdui::AL_RIGHT, 0, true, false);
			ui.Rect(bx + ui.S(10), by + bh - ui.S(3), bw - ui.S(20), fmaxf(2, ui.S(2)), cmdui::LINE, 255);
			ui.Rect(bx + ui.S(10), by + bh - ui.S(3), (bw - ui.S(20)) * h9sup::Share(row), fmaxf(2, ui.S(2)), c, 255);
		}
	}
	void Trucks(const Scene& sc, const Layout& l, float y)
	{
		const h9sup::Model& s = *sc.sup;
		const float x = l.lx + ui.S(24), r = l.lx + ui.S(l.pw - 24);
		char t[64];
		kit.Panel(l.lx, y, ui.S(l.pw), ui.S(TRUCKS_H));
		snprintf(t, sizeof(t), s.nTrucks > LIST_TRUCKS ? "%d, +%d more" : (s.nTrucks ? "%d" : "none"), s.nTrucks, s.nTrucks - LIST_TRUCKS);
		kit.Caption(x, y + ui.S(23), "TRUCKS", r, t);
		for (int i = 0; i < s.nTrucks && i < LIST_TRUCKS; i++)
		{
			const h9sup::Truck& k = s.trucks[i];
			const float cy = y + ui.S(53 + i * 30.0f);
			char p[64], v2[24];
			ui.Icon("truck", x - ui.S(2), cy - ui.S(11), ui.S(22), cmdui::ORANGE);
			if (k.to >= 0)
				PlaceName(sc, k.to, p, sizeof(p)), snprintf(t, sizeof(t), "to %s", p);
			else
				snprintf(t, sizeof(t), "%s", k.driver ? "no order" : "nobody drives");
			snprintf(v2, sizeof(v2), "%d/%d", k.load, k.cap);
			ui.Text(x + ui.S(30), cy, t, cmdui::F_BODY_BOLD, 18, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false, r - x - ui.S(44) - ui.TextW(v2, cmdui::F_MONO, 17));
			ui.Text(r, cy, v2, cmdui::F_MONO, 17, k.load ? cmdui::TEXT : cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true, false);
		}
	}
	// The place whose row of the list is under the cursor, 0 none.
	static int ListPlace(cmdui::Ui& ui, const h9sup::Model& s, float mx, float my)
	{
		const Layout l = Place(ui);
		int order[h9sup::MAX_ROWS];
		const int n = h9sup::Order(s, order);
		float x, y, w, h;
		for (int i = 0; i < n && ListRow(ui, l, i, x, y, w, h); i++)
			if (mx >= x && mx < x + w && my >= y && my < y + h)
				return s.rows[order[i]].place;
		return 0;
	}

	// the Orbital Lance's warnings and the side's pings
	void Effects(const h9fx::Fx& fx, float now, float k)
	{
		float x, y;
		for (const h9fx::Strike& s : fx.strikes)
		{
			if (!s.have)
				continue;
			ToScreen(v, q, s.x, s.y, x, y);
			const int a = (int)(255 * h9fx::RingAlpha(s, now));
			const float r = fmaxf(s.ring * k, ui.S(8));
			Disc(x, y, r, cmdui::BAD, a / 4);
			Ring(x, y, r, fmaxf(2, ui.S(2)), cmdui::BAD, a);
			if (h9fx::Warning(s, now) && q.Has(x, y, ui.S(20)))
			{
				char t[8];
				snprintf(t, sizeof(t), "%d", (int)ceilf(h9fx::WarnLeft(s, now)));
				ui.Text(x, y, t, cmdui::F_MONO, 22, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true);
			}
		}
		for (const h9fx::Ping& p : fx.pings)
		{
			if (!p.have)
				continue;
			const float age = now - p.at, al = h9fx::PingAlpha(age);
			ToScreen(v, q, p.x, p.y, x, y);
			if (al <= 0 || !q.Has(x, y, ui.S(16)))
				continue;
			float pa;
			const float t = h9fx::PingPulse(age, pa);
			if (pa > 0)
				Ring(x, y, ui.S(8 + t * 30), fmaxf(1.5f, ui.S(2)), cmdui::TEXT, (int)(220 * pa));
			ui.Icon("ping", x - ui.S(12), y - ui.S(12), ui.S(24), cmdui::TEXT, (int)(255 * al));
		}
	}

	// ---- the screen ---------------------------------------------------------------------------------------------------------------------------
	void Screen(const Scene& sc, const View& view, const Side& sd)
	{
		const Layout l = Place(ui);
		ui.Rect(0, 0, (float)ui.G().Width(), (float)ui.G().Height(), cmdui::VOIDC, 205);
		Map(sc, l.map, view, false);
		Left(sc, l, sd);
		Right(sc, l, sd);
	}

	void Left(const Scene& sc, const Layout& l, const Side& sd)
	{
		const h9st::Model& m = *sc.m;
		const float w = ui.S(l.pw), x = l.lx + ui.S(24), r = l.lx + w - ui.S(24);
		float y = l.top;
		const bool trucks = sc.sup && sc.sup->On();
		const float less = trucks ? TRUCKS_H + PANEL_GAP : 0;
		kit.Panel(l.lx, y, w, ui.S(640 - less));
		char t[48];
		ui.Text(x, y + ui.S(36), "MAP", cmdui::F_DISPLAY, 26, cmdui::TEXT, 255, cmdui::AL_LEFT, 4, true, false);
		snprintf(t, sizeof(t), "%s", sd.map);
		for (char* c = t; *c; c++)
			*c = *c >= 'a' && *c <= 'z' ? (char)(*c - 32) : *c;
		ui.Text(r, y + ui.S(36), t, cmdui::F_DISPLAY, 14, cmdui::PURPLE, 255, cmdui::AL_RIGHT, 2, true, false);
		int n = 0, ours = 0, theirs = 0;
		for (int i = 1; i <= h9st::MAX_ZONES; i++)
			if (m.zones[i].have)
				n++, ours += m.side && m.zones[i].owner == m.side, theirs += m.side && m.zones[i].owner && m.zones[i].owner != m.side;
		snprintf(t, sizeof(t), "%d held  -  %d enemy", ours, theirs);
		kit.Caption(x, y + ui.S(75), "ZONES", r, m.side ? t : nullptr);
		if (n)
		{
			// nine rows at the preview's height; a map with more has lower ones
			const float room = 520 - less, step = fminf(57, room / n), h = step - fminf(7, step * 0.13f), size = step > 40 ? 22.0f : (step > 26 ? 18.0f : 14.0f);
			int row = 0;
			for (int i = 1; i <= h9st::MAX_ZONES; i++)
			{
				const h9st::Zone& z = m.zones[i];
				if (!z.have)
					continue;
				const float ry = y + ui.S(100 + row++ * step), mid = ry + ui.S(h / 2);
				const cmdui::Rgb c = cmdui::SideCol(z.owner);
				kit.Slab(x, ry, r - x, ui.S(h), 6, cmdui::SURFACE, 170);
				const float d = ui.S(fminf(16, h * 0.42f)), dx = x + ui.S(26);
				Diamond(dx, mid, d, c, z.owner ? 80 : 30, fmaxf(1, ui.S(1.5f)));
				const char letter[2] = {z.letter, 0};
				ui.Text(dx, mid, letter, cmdui::F_DISPLAY, step > 40 ? 14.0f : 11.0f, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true, false);
				const bool taking = Taking(z);
				if (taking && z.progress > 0)
					snprintf(t, sizeof(t), "%d%%", z.progress);
				else
					snprintf(t, sizeof(t), "%s", taking ? "TAKING" : (!z.owner ? "NEUTRAL" : (!m.side ? h9st::SideTag(m, z.owner) : (z.owner == m.side ? "OURS" : "ENEMY"))));
				const bool pct = taking && z.progress > 0;
				ui.Text(r - ui.S(12), mid, t, pct ? cmdui::F_MONO : cmdui::F_DISPLAY, pct ? 18.0f : 11.0f, taking ? cmdui::WARN : c, 255, cmdui::AL_RIGHT, pct ? 0 : 1.0f, true, false);
				const char* name = sc.names ? sc.names->Of(z.letter) : "";
				char zone[16];
				if (!name[0])
					snprintf(zone, sizeof(zone), "Zone %c", z.letter), name = zone;
				ui.Text(x + ui.S(56), mid, name, cmdui::F_BODY_BOLD, size, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false, r - x - ui.S(150));
				if (pct && step > 30)
					kit.SegBar(x + ui.S(56), ry + ui.S(h - 8), r - x - ui.S(68), ui.S(3), z.progress / 100.0f, cmdui::WARN, cmdui::LINE, 6, 2);
			}
		}
		if (trucks)
			Trucks(sc, l, y + ui.S(640 - less + PANEL_GAP));
		y += ui.S(664);
		kit.Panel(l.lx, y, w, ui.S(158));
		auto line = [&](int i, const char* what, const char* value, cmdui::Rgb c) {
			const float ly = y + ui.S(38 + i * 42.0f);
			ui.Text(x, ly, what, cmdui::F_DISPLAY, 13, cmdui::MUTED, 255, cmdui::AL_LEFT, 1.5f, true, false);
			ui.Text(r, ly, value, cmdui::F_MONO, 24, c, 255, cmdui::AL_RIGHT, 0, true, false);
		};
		auto clock = [&](int s) { snprintf(t, sizeof(t), s >= 0 ? "%d:%02d" : "--", s / 60, s % 60); };
		clock(sd.wave);
		line(0, "NEXT WAVE", t, sd.wave >= 0 ? cmdui::WARN : cmdui::MUTED);
		if (sd.credits >= 1000)
			snprintf(t, sizeof(t), "\xA2%d,%03d", sd.credits / 1000, sd.credits % 1000);
		else
			snprintf(t, sizeof(t), sd.credits >= 0 ? "\xA2%d" : "--", sd.credits);
		line(1, "TEAM CREDITS", t, cmdui::TEXT);
		clock(sd.clock);
		line(2, "MATCH", t, cmdui::TEXT);
		y += ui.S(182);
		kit.Panel(l.lx, y, w, ui.S(154));
		if (sd.hp >= 0)
		{
			const cmdui::Rgb c = sd.hp > 50 ? cmdui::GOOD : (sd.hp > 25 ? cmdui::WARN : cmdui::BAD);
			ui.Icon("medic", x, y + ui.S(60), ui.S(30), c);
			snprintf(t, sizeof(t), "%d", sd.hp);
			ui.Text(x + ui.S(42), y + ui.S(75), t, cmdui::F_MONO, 42, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false);
			kit.SegBar(x + ui.S(132), y + ui.S(64), r - x - ui.S(132), ui.S(8), sd.hp / 100.0f, c, cmdui::LINE, 8, 2);
			snprintf(t, sizeof(t), "ARMOUR %d", sd.armour);
			ui.Text(x + ui.S(132), y + ui.S(94), t, cmdui::F_MONO, 17, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
		}
		else
			ui.Text(x, y + ui.S(77), "You are not in the field", cmdui::F_BODY, 21, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
	}

	void Right(const Scene& sc, const Layout& l, const Side& sd)
	{
		const float w = ui.S(l.pw), x = l.rx + ui.S(24), r = l.rx + w - ui.S(24), size = l.pw > 380 ? 21.0f : 17.0f;
		const cmdui::Rgb own = cmdui::SideCol(sc.m->side ? sc.m->side : 1), foe = cmdui::SideCol(sc.m->side ? 3 - sc.m->side : 2);
		float y = l.top;
		const bool list = sc.sup && sc.sup->On();
		const float legH = list ? LEGEND_H : 476, legY = list ? 51.0f : 63.0f, legRow = list ? 25.0f : 32.0f, small = list ? fminf(size, 18) : size, cap = list ? 23.0f : 29.0f;
		kit.Panel(l.rx, y, w, ui.S(legH));
		kit.Caption(x, y + ui.S(cap), "LEGEND", r);
		if (list)
			List(sc, l, sd.commander);
		static const char* const what[] = {"You, the way you look", "Your side's soldiers", "Your commander", "Your side's vehicles", "Your side's buildings", "Headquarters",
			"A Radar Mast's reach", "Enemies your side has seen", "Their AI soldiers", "Mutants", "Seen a moment ago, fading", "Zone being taken", "Commander's marks"};
		for (int i = 0; i < 13; i++)
		{
			const float cy = y + ui.S(legY + i * legRow), cx = x + ui.S(18);
			switch (i)
			{
			case 0: Arrow(cx, cy, ui.S(24), 20, cmdui::WHITE); break;
			case 1: ui.Circle(cx, cy, ui.S(6), own, 255); break;
			case 2: kit.Star(cx, cy, ui.S(9), own, 255); break;
			case 3: ui.Icon("vehicles", cx - ui.S(12), cy - ui.S(12), ui.S(24), own); break;
			case 4: ui.Icon("barracks", cx - ui.S(11), cy - ui.S(11), ui.S(22), own); break;
			case 5: ui.Icon("hq", cx - ui.S(12), cy - ui.S(12), ui.S(24), own); break;
			case 6:
				ui.Circle(cx, cy, ui.S(11), cmdui::GOOD, 30);
				ui.Arc(cx, cy, ui.S(11), 0, 360, fmaxf(1, ui.S(1.5f)), cmdui::GOOD, 200);
				break;
			case 7: Foe(cx, cy, ui.S(9), foe, 255); break;
			case 8: Foe(cx, cy, ui.S(6), foe, 255); break;
			case 9: Fang(cx, cy, ui.S(8), 255); break;
			case 10: Foe(cx, cy, ui.S(9), foe, 110); break;
			case 11: ui.Arc(cx, cy, ui.S(9), -90, 137, fmaxf(2, ui.S(3)), cmdui::WARN, 255); break;
			case 12: ui.Icon("attack", cx - ui.S(11), cy - ui.S(11), ui.S(22), cmdui::ORANGE); break;
			}
			ui.Text(x + ui.S(48), cy, what[i], cmdui::F_BODY, small, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false, r - x - ui.S(48));
		}
		y += list ? ui.S(SUP_Y + SUP_H + PANEL_GAP) : ui.S(500);
		kit.Panel(l.rx, y, w, ui.S(list ? KEYS_H : 322));
		kit.Caption(x, y + ui.S(cap), "KEYS", r);
		const char* const key[6][2] = {{"WHEEL", "zoom to the cursor"}, {"DRAG", "move the map"}, {"CLICK", sd.commander ? "mark or ping" : "ping it for your side"},
			{"HOME", "whole map / where you are"}, {"W A S D", "you keep walking"}, {"N", "close  (ESC too)"}};
		for (int i = 0; i < 6; i++)
		{
			const float keyH = list ? 25.0f : 28.0f, ky = y + ui.S(list ? 42 + i * 32.0f : 54 + i * 42.0f), kw = kit.Keycap(x, ky, key[i][0], keyH, cmdui::ST_NORMAL, list ? 14.0f : 15.0f);
			ui.Text(x + kw + ui.S(12), ky + ui.S(keyH / 2), key[i][1], cmdui::F_BODY, small, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false, r - x - kw - ui.S(12));
		}
		y += list ? ui.S(KEYS_H + PANEL_GAP) : ui.S(346);
		kit.Panel(l.rx, y, w, ui.S(list ? ZOOM_H : 154));
		char t[24];
		ui.Text(x, y + ui.S(28), "ZOOM", cmdui::F_DISPLAY, 12, cmdui::MUTED, 255, cmdui::AL_LEFT, 2, true, false);
		snprintf(t, sizeof(t), "%.1fx", Zoom(v, sc.whole));
		ui.Text(r, y + ui.S(30), t, cmdui::F_MONO, 26, cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true, false);
		// the scale bar, in the markers' metres
		const float unitsPx = 2 * v.half / (q.s > 1 ? q.s : 1), most = r - x;
		static const int step[] = {10, 25, 50, 100, 200, 400, 800};
		int m = step[0];
		for (int s : step)
			if (s * 39.37f / unitsPx <= most)
				m = s;
		const float len = m * 39.37f / unitsPx, by = y + ui.S(list ? 68 : 90), b = fmaxf(2, ui.S(3));
		ui.Rect(x, by, len, b, cmdui::TEXT, 255);
		ui.Rect(x, by - ui.S(8), b, ui.S(8) + b, cmdui::TEXT, 255);
		ui.Rect(x + len - b, by - ui.S(8), b, ui.S(8) + b, cmdui::TEXT, 255);
		snprintf(t, sizeof(t), "%d m", m);
		ui.Text(x, by + ui.S(list ? 21 : 24), t, cmdui::F_MONO, 17, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
	}

	// The Map tab's button to the full map, in the square's lower right corner.
	static void ExpandBox(cmdui::Ui& ui, const Square& q, float& x, float& y, float& w, float& h)
	{
		w = ui.S(150), h = ui.S(40);
		x = q.x + q.s - w - ui.S(10), y = q.y + q.s - h - ui.S(10);
	}
	void Expand(const Square& sq, bool hot)
	{
		float x, y, w, h;
		ExpandBox(ui, sq, x, y, w, h);
		kit.Slab(x, y, w, h, 8, hot ? cmdui::RAISED : cmdui::BG, 240, hot ? &cmdui::ORANGE : &cmdui::PURPLE, 255);
		const float mid = y + h / 2, kw = kit.Keycap(x + ui.S(10), mid - ui.S(13), "N", 26, hot ? cmdui::ST_HOT : cmdui::ST_NORMAL, 15);
		ui.Text(x + ui.S(20) + kw, mid, "EXPAND", cmdui::F_DISPLAY, 14, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.0f, true, false);
	}

	// The commander's menu at a click (h9_stfx_calc.h MenuOpen), headed by the square it lies in.
	void Menu(const h9fx::MarkMenu& mm, const View& whole)
	{
		ui.Circle((float)mm.px, (float)mm.py, ui.S(6), cmdui::ORANGE, 255);
		ui.Arc((float)mm.px, (float)mm.py, ui.S(15), 0, 360, ui.S(2), cmdui::ORANGE, 120);
		const float x = (float)mm.x, y = (float)mm.y, w = (float)mm.w, h = (float)mm.H();
		kit.Slab(x, y, w, h, 10, cmdui::VOIDC, 246, &cmdui::EDGE, 255);
		ui.Rect(x + ui.S(10), y, w - ui.S(10), fmaxf(2, ui.S(2)), cmdui::ORANGE, 255);
		char t[24] = "GRID ";
		SquareName(whole, mm.wx, mm.wy, t + 5, sizeof(t) - 5);
		ui.Text(x + ui.S(14), y + mm.headH / 2.0f, t, cmdui::F_DISPLAY, 13, cmdui::MUTED, 255, cmdui::AL_LEFT, 1.5f, true, false);
		for (int i = 0; i < mm.n; i++)
		{
			const float ry = y + mm.headH + i * (float)mm.rowH, mid = ry + mm.rowH / 2.0f;
			const bool on = mm.enabled[i], hot = on && i == mm.hover;
			if (hot)
				kit.Slab(x + ui.S(6), ry + 2, w - ui.S(12), mm.rowH - 4.0f, 6, cmdui::RAISED, 255);
			t[0] = (char)('1' + i), t[1] = 0;
			kit.Keycap(x + ui.S(14), mid - ui.S(13), t, 26, !on ? cmdui::ST_OFF : (hot ? cmdui::ST_HOT : cmdui::ST_NORMAL), 15);
			const h9fx::Rgb c = h9fx::MenuColour(mm.items[i]);
			ui.Circle(x + ui.S(60), mid, ui.S(6), {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b}, on ? 255 : 90);
			ui.Text(x + ui.S(80), mid, h9fx::MenuLabel(mm.items[i]), cmdui::F_BODY_BOLD, 21, on ? cmdui::TEXT : cmdui::FAINT, 255, cmdui::AL_LEFT, 0, true, false);
			if (!on && mm.note[i][0])
				ui.Text(x + w - ui.S(12), mid, mm.note[i], cmdui::F_MONO, 17, cmdui::WARN, 255, cmdui::AL_RIGHT, 0, true, false);
		}
	}
};
} // namespace h9map
