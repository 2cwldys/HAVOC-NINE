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
	static const char* const icon[] = {"build", "barracks", "refinery", "armory", "factory", "lab", "radio", "depot", "heli", "tower", "tower", "gunner", "spawn"};
	return kind >= 1 && kind < (int)(sizeof(icon) / sizeof(icon[0])) ? icon[kind] : icon[0];
}
const int BLD_RADAR = 6;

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
				snprintf(t, sizeof(t), taking && zn.progress > 0 ? "%s  %d%%" : "%s", sc.names->Of(zn.letter), zn.progress);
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
			near += m.units[i].kind != h9st::UNIT_ENEMY;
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
				const bool over = u.kind == h9st::UNIT_ENEMY || u.kind == h9st::UNIT_COMMANDER || u.kind == h9st::UNIT_TRUCK;
				if (al <= 0 || over != (pass == 1) || !at(u.x, u.y, x, y, ui.S(10)))
					continue;
				const int a = (int)(255 * al);
				const cmdui::Rgb c = cmdui::SideCol(u.side);
				switch (u.kind)
				{
				case h9st::UNIT_ENEMY:
					Foe(x, y, ui.S(9 * z), c, a);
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
					ui.Circle(x, y, ui.S(8.5f * z), cmdui::BG, a);
					ui.Circle(x, y, ui.S(7 * z), cmdui::ORANGE, a);
					ui.Arc(x, y, ui.S(11 * z), 0, 360, 1, cmdui::ORANGE, a * 150 / 255);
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
			}
		}
		// the marks
		for (int i = 0; i < m.nMarks; i++)
		{
			const h9st::Mark& mk = m.marks[i];
			if (!at(mk.x, mk.y, x, y, ui.S(24)))
				continue;
			const cmdui::Rgb c = h9st::v2::MarkCol(mk.kind);
			const float r = ui.S(30 * z);
			static const char* const word[] = {"", "ATTACK", "MOVE", "DEFEND", "YOUR ORDER", "RALLY"};
			ui.Arc(x, y, r, 0, 360, fmaxf(1.5f, ui.S(2)), c, 255);
			if (!tab)
				ui.Text(x, y - r - ui.S(12), word[mk.kind >= 1 && mk.kind <= 5 ? mk.kind : 2], cmdui::F_DISPLAY, 13, c, 255, cmdui::AL_CENTRE, 1.5f, true);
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
		kit.Panel(l.lx, y, w, ui.S(640));
		char t[48];
		ui.Text(x, y + ui.S(36), "MAP", cmdui::F_DISPLAY, 26, cmdui::TEXT, 255, cmdui::AL_LEFT, 4, true, false);
		snprintf(t, sizeof(t), "%s", sd.map);
		for (char* c = t; *c; c++)
			*c = *c >= 'a' && *c <= 'z' ? (char)(*c - 32) : *c;
		ui.Text(r, y + ui.S(36), t, cmdui::F_DISPLAY, 14, cmdui::PURPLE, 255, cmdui::AL_RIGHT, 2, true, false);
		int n = 0, ours = 0, theirs = 0;
		for (int i = 1; i <= h9st::MAX_ZONES; i++)
			if (m.zones[i].have)
				n++, ours += m.side && m.zones[i].owner == m.side, theirs += m.side && m.zones[i].owner == 3 - m.side;
		snprintf(t, sizeof(t), "%d held  -  %d enemy", ours, theirs);
		kit.Caption(x, y + ui.S(75), "ZONES", r, m.side ? t : nullptr);
		if (n)
		{
			// nine rows at the preview's height; a map with more has lower ones
			const float room = 520, step = fminf(57, room / n), h = step - fminf(7, step * 0.13f), size = step > 40 ? 22.0f : (step > 26 ? 18.0f : 14.0f);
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
		kit.Panel(l.rx, y, w, ui.S(476));
		kit.Caption(x, y + ui.S(29), "LEGEND", r);
		static const char* const what[] = {"You, the way you look", "Your side's soldiers", "Your commander", "Your side's vehicles", "Your side's buildings", "Headquarters",
			"A Radar Mast's reach", "Enemies your side has seen", "Seen a moment ago, fading", "Zone being taken", "Commander's marks"};
		for (int i = 0; i < 11; i++)
		{
			const float cy = y + ui.S(66 + i * 37.0f), cx = x + ui.S(18);
			switch (i)
			{
			case 0: Arrow(cx, cy, ui.S(24), 20, cmdui::WHITE); break;
			case 1: ui.Circle(cx, cy, ui.S(6), own, 255); break;
			case 2: ui.Circle(cx, cy, ui.S(7), cmdui::ORANGE, 255); break;
			case 3: ui.Icon("vehicles", cx - ui.S(12), cy - ui.S(12), ui.S(24), own); break;
			case 4: ui.Icon("barracks", cx - ui.S(11), cy - ui.S(11), ui.S(22), own); break;
			case 5: ui.Icon("hq", cx - ui.S(12), cy - ui.S(12), ui.S(24), own); break;
			case 6:
				ui.Circle(cx, cy, ui.S(11), cmdui::GOOD, 30);
				ui.Arc(cx, cy, ui.S(11), 0, 360, fmaxf(1, ui.S(1.5f)), cmdui::GOOD, 200);
				break;
			case 7: Foe(cx, cy, ui.S(9), foe, 255); break;
			case 8: Foe(cx, cy, ui.S(9), foe, 110); break;
			case 9: ui.Arc(cx, cy, ui.S(9), -90, 137, fmaxf(2, ui.S(3)), cmdui::WARN, 255); break;
			case 10: ui.Icon("attack", cx - ui.S(11), cy - ui.S(11), ui.S(22), cmdui::ORANGE); break;
			}
			ui.Text(x + ui.S(48), cy, what[i], cmdui::F_BODY, size, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false, r - x - ui.S(48));
		}
		y += ui.S(500);
		kit.Panel(l.rx, y, w, ui.S(322));
		kit.Caption(x, y + ui.S(29), "KEYS", r);
		const char* const key[6][2] = {{"WHEEL", "zoom to the cursor"}, {"DRAG", "move the map"}, {"CLICK", sd.commander ? "mark or ping" : "ping it for your side"},
			{"HOME", "whole map / where you are"}, {"W A S D", "you keep walking"}, {"N", "close  (ESC too)"}};
		for (int i = 0; i < 6; i++)
		{
			const float ky = y + ui.S(54 + i * 42.0f), kw = kit.Keycap(x, ky, key[i][0], 28, cmdui::ST_NORMAL, 15);
			ui.Text(x + kw + ui.S(12), ky + ui.S(14), key[i][1], cmdui::F_BODY, size, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false, r - x - kw - ui.S(12));
		}
		y += ui.S(346);
		kit.Panel(l.rx, y, w, ui.S(154));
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
		const float len = m * 39.37f / unitsPx, by = y + ui.S(90), b = fmaxf(2, ui.S(3));
		ui.Rect(x, by, len, b, cmdui::TEXT, 255);
		ui.Rect(x, by - ui.S(8), b, ui.S(8) + b, cmdui::TEXT, 255);
		ui.Rect(x + len - b, by - ui.S(8), b, ui.S(8) + b, cmdui::TEXT, 255);
		snprintf(t, sizeof(t), "%d m", m);
		ui.Text(x, by + ui.S(24), t, cmdui::F_MONO, 17, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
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
