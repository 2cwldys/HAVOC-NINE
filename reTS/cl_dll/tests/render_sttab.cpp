// Draws the Strategy tablet (h9_sttab_ui.h) and the Strategy E context menus (the ARP context menu's painter, h9_arpctx_ui.h, with the rows
// st_menu.amxx sends) for a few situations into lists of drawing operations (one JSON file each), which tools\render_arpinv.py turns into PNGs:
//   cl /std:c++17 /EHsc /I.. render_sttab.cpp && render_sttab.exe <output folder>
//   python tools\render_arpinv.py <output folder>
// It uses the very Painters the game draws with, over a canvas that records instead of drawing; the messages are built byte by byte as the
// server sends them (docs\STRATEGY.txt 15.8). ARP_GFXWAD names valve\gfx.wad for the game's HUD font (creditsfont); without it 8 x 12.
#include "../h9_sttab_ui.h"
#include "../h9_stfx_draw.h"
#include "../h9_strategy_draw.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

static int g_fontW[256];
static int g_fontH = 0;
static bool LoadGameFont()
{
	const char* env = getenv("ARP_GFXWAD");
	FILE* f = env ? fopen(env, "rb") : nullptr;
	if (!f)
		return false;
	std::vector<unsigned char> b;
	unsigned char buf[8192];
	size_t got;
	while ((got = fread(buf, 1, sizeof(buf), f)) > 0)
		b.insert(b.end(), buf, buf + got);
	fclose(f);
	auto i32 = [&](size_t o) { return (int)((unsigned)b[o] | ((unsigned)b[o + 1] << 8) | ((unsigned)b[o + 2] << 16) | ((unsigned)b[o + 3] << 24)); };
	if (b.size() < 12 || memcmp(b.data(), "WAD3", 4) != 0)
		return false;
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
	return false;
}
static int FontWidth(unsigned char c)
{
	return g_fontW[c == 0xA2 ? 'c' : c];
}
static int MeasureHook(const char* s)
{
	int n = 0;
	for (const char* p = s; *p && *p != '\n'; p++)
		n += g_fontH > 0 ? FontWidth((unsigned char)*p) : 8;
	return n;
}

struct Recorder : arpctx::CtxCanvas
{
	int w, h;
	std::string out;
	Recorder(int W, int H) : w(W), h(H) {}
	void Fill(int x, int y, int fw, int fh, int r, int g, int b, int a) override
	{
		char b2[96];
		snprintf(b2, sizeof(b2), "[\"f\",%d,%d,%d,%d,%d,%d,%d,%d],\n", x, y, fw, fh, r, g, b, a);
		out += b2;
	}
	void Text(int x, int y, int maxX, const char* s, int r, int g, int b) override
	{
		int cx = x;
		for (const char* p = s; *p && *p != '\n'; p++)
		{
			const int cw = g_fontH > 0 ? FontWidth((unsigned char)*p) : 8;
			if (cx + cw > maxX)
				break;
			const unsigned char c = (unsigned char)*p;
			if (c != ' ')
			{
				char b2[64];
				if (c >= 0x80)
					snprintf(b2, sizeof(b2), "[\"t\",%d,%d,\"\\u00%02x\",%d,%d,%d],\n", cx, y, c, r, g, b);
				else if (c == '"' || c == '\\')
					snprintf(b2, sizeof(b2), "[\"t\",%d,%d,\"\\%c\",%d,%d,%d],\n", cx, y, c, r, g, b);
				else
					snprintf(b2, sizeof(b2), "[\"t\",%d,%d,\"%c\",%d,%d,%d],\n", cx, y, c, r, g, b);
				out += b2;
			}
			cx += cw;
		}
	}
	int TextW(const char* s) override { return MeasureHook(s); }
	int CharH() override { return g_fontH > 0 ? g_fontH : 12; }
	int Width() override { return w; }
	int Height() override { return h; }
};

// The radar's canvas over the recorder: its fills as "f" ops; the overview as one "o" op that tools\render_arpinv.py lays from the
// game's own sprite (gfx/overviews/<map>.spr) with the client's transform (h9_strategy_calc.h FromRadar, OverviewUV).
static const float kEdge = 27904.0f; // gfx/overviews/h9_st_rustwater.txt
struct RadarRec : h9st::Canvas
{
	Recorder& r;
	bool overview;
	RadarRec(Recorder& rec, bool ov) : r(rec), overview(ov) {}
	void Fill(int x, int y, int w, int h, int cr, int cg, int cb, int a) override { r.Fill(x, y, w, h, cr, cg, cb, a); }
	void Icon(int, int, int, int, int, int, int, int) override {}
	bool Backdrop(const h9st::RadarBox& b, const h9st::View& v) override
	{
		if (!overview)
			return false;
		char op[200];
		snprintf(op, sizeof(op), "[\"o\",%d,%d,%d,%.1f,%.1f,%.1f,%.2f,%d,%.1f,\"gfx/overviews/h9_st_rustwater.spr\"],\n", b.cx, b.cy, b.radius, v.ox, v.oy,
			v.range, v.yaw, v.rotate ? 1 : 0, kEdge);
		r.out += op;
		return true;
	}
	int Width() override { return r.w; }
	int Height() override { return r.h; }
};

// Rustwater as the feed would have it a few minutes into a match (export-map\h9_st_rustwater\plan.mjs's zones and nodes).
static h9st::Model World(int side)
{
	using namespace h9st;
	Model m;
	Clear(m);
	m.on = true;
	m.flags = FLAG_ON | FLAG_RADAR | FLAG_MARKERS;
	m.side = side;
	struct Z
	{
		char l;
		float x, y, r;
		int owner, taker, prog;
	} zs[] = {{'A', -4224, -21632, 2304, 1, 0, -1}, {'B', -11727, 545, 1408, 1, 0, -1}, {'C', -18818, 6273, 1408, 0, 1, 45},
		{'D', -7364, -10909, 1408, 1, 0, -1}, {'E', 0, 0, 1920, 0, 0, -1}, {'F', 7364, 10909, 1408, 2, 0, -1}, {'G', 18818, -6273, 1408, 2, 1, 30},
		{'H', 11727, -545, 1408, 0, 0, -1}, {'I', 4224, 21632, 2304, 2, 0, -1}};
	int i = 1;
	for (const Z& z : zs)
	{
		Zone& q = m.zones[i++];
		q.have = true;
		q.letter = z.l;
		q.x = z.x;
		q.y = z.y;
		q.radius = z.r;
		q.owner = z.owner;
		q.taker = z.taker;
		q.progress = z.prog;
		q.defended = z.owner == 0 && z.taker == 0;
		q.defenders = q.defended ? 4 : 0;
	}
	const float ns[10][3] = {{-5388, -20576, 1}, {-10955, 436, 1}, {-19443, 6551, 0}, {-7891, -11417, 1}, {637, -945, 0}, {-637, 945, 0},
		{7891, 11417, 2}, {19443, -6551, 2}, {10955, -436, 0}, {5388, 20576, 2}};
	for (int n = 0; n < 10; n++)
	{
		Node& q = m.nodes[n + 1];
		q.have = true;
		q.x = ns[n][0];
		q.y = ns[n][1];
		q.owner = (int)ns[n][2];
		q.state = (n == 3) ? NODE_FRAME : NODE_STANDING;
	}
	const float bs[][4] = {{-4224, -20300, 1, BLD_STANDING}, {-3200, -21000, 1, BLD_STANDING}, {-5300, -21900, 1, BLD_FRAME}, {-10600, 900, 1, BLD_STANDING},
		{4224, 20300, 2, BLD_STANDING | BLD_SEEN}};
	for (const auto& q : bs)
	{
		Building& bd = m.buildings[m.nBuildings++];
		bd.x = q[0];
		bd.y = q[1];
		bd.side = (int)q[2];
		bd.flags = (int)q[3];
		bd.kind = 2;
	}
	const float us[][4] = {{-4000, -18500, UNIT_COMMANDER, 80}, {-9800, -2000, UNIT_MATE, 100}, {-10500, -1200, UNIT_MATE, 60}, {-16500, 5200, UNIT_MATE, 120},
		{-17000, 6400, UNIT_AI, 0}, {-6500, -9800, UNIT_VEHICLE, 90}, {-4300, -21500, UNIT_TRUCK, 90}, {-15800, 7600, UNIT_ENEMY, 270}, {1200, 2500, UNIT_ENEMY, 250}};
	for (const auto& q : us)
	{
		Unit& u = m.units[m.nUnits++];
		u.x = q[0];
		u.y = q[1];
		u.kind = (int)q[2];
		u.side = u.kind == UNIT_ENEMY ? 2 : 1;
		u.yaw = q[3];
		u.player = 0;
	}
	m.unitsAt = 2.0f;
	Mark& k = m.marks[m.nMarks++];
	k.kind = MARK_ATTACK;
	k.x = -18818;
	k.y = 6273;
	Mark& k2 = m.marks[m.nMarks++];
	k2.kind = MARK_DEFEND;
	k2.x = -7364;
	k2.y = -10909;
	return m;
}

// The Orbital Lance and the pings on the map (h9_stfx_draw.h), for the shots that show them; empty for the others.
static h9fx::Fx g_fx;
static float g_fxNow = 2.0f;

// The map tab's box: the radar's drawing for the whole field over the overview, the player's arrow where he stands.
struct MapCtx
{
	Recorder* rec;
};
static void MapHookRec(void* user, int x, int y, int w, int h)
{
	using namespace h9st;
	Recorder& r = *((MapCtx*)user)->rec;
	RadarRec cv(r, true);
	Painter pt(cv, Look());
	Model m = World(1);
	Overview o;
	o.have = true;
	o.edge = kEdge;
	const RadarBox b = MapDisc(x, y, w, h);
	View v = MapView(m, o);
	pt.Radar(m, v, b, 2.0f);
	h9fx::DrawOnRadar(pt, g_fx, v, b, g_fxNow);
	float px, py;
	ToRadar(v, b, -9600, -2600, px, py);
	pt.Arrow(px, py, 7.0f * 3 + 2, ScreenHeading(v, 100.0f), pt.look.dark, 220);
	pt.Arrow(px, py, 7.0f * 3, ScreenHeading(v, 100.0f), SELF, 255);
}

// The radar at the top right of a first-person scene, over the overview, turned with the view.
static void RadarAt(Recorder& rec, bool overview)
{
	using namespace h9st;
	RadarRec cv(rec, overview);
	Painter pt(cv, Look());
	Model m = World(1);
	RadarBox b = PlaceRadar(rec.w, rec.h, RADAR_SIZE_DEFAULT);
	View v;
	v.ox = -9600;
	v.oy = -2600;
	v.yaw = 100.0f;
	v.range = 4000;
	v.rotate = true;
	pt.Radar(m, v, b, 2.0f);
}

static void Write(const char* dir, const char* name, Recorder& r)
{
	std::string path = std::string(dir) + "/" + name + ".json";
	FILE* f = fopen(path.c_str(), "wb");
	if (!f)
	{
		printf("cannot write %s\n", path.c_str());
		return;
	}
	fprintf(f, "{\"w\":%d,\"h\":%d,\"ops\":[\n%s[\"f\",0,0,0,0,0,0,0,0]]}\n", r.w, r.h, r.out.c_str());
	fclose(f);
	printf("wrote %s\n", path.c_str());
}

// ---- messages, written from docs\STRATEGY.txt 15.8 only
struct Msg
{
	std::vector<unsigned char> b;
	Msg& Byte(int v)
	{
		b.push_back((unsigned char)v);
		return *this;
	}
	Msg& Str(const char* s)
	{
		for (; *s; s++)
			b.push_back((unsigned char)*s);
		b.push_back(0);
		return *this;
	}
};
struct TabDef
{
	int flags;
	const char* name;
};
struct ChipDef
{
	int tone;
	const char* label;
	const char* value;
};
struct RowDef
{
	int flags, key, progress;
	const char* label;
	const char* note;
	const char* tip;
};

static void Send(sttab::Model& md, const Msg& m)
{
	if (!md.OnMessage(m.b.data(), (int)m.b.size(), 1.0f))
		printf("  (a message was refused: op %d, %d bytes)\n", m.b.empty() ? -1 : m.b[0], (int)m.b.size());
}

static void Tablet(sttab::Model& md, int serial, int wflags, const char* title, const char* sub, const std::vector<TabDef>& tabs, int active,
	const std::vector<ChipDef>& chips, const std::vector<RowDef>& rows)
{
	using namespace sttab;
	Msg o;
	o.Byte(OP_OPEN).Byte(serial).Byte(wflags).Byte((int)tabs.size()).Byte(active).Byte((int)rows.size()).Str(title).Str(sub);
	Send(md, o);
	Msg t;
	t.Byte(OP_TABS).Byte(serial).Byte(0).Byte((int)tabs.size());
	for (const TabDef& d : tabs)
		t.Byte(d.flags).Str(d.name);
	Send(md, t);
	Msg c;
	c.Byte(OP_CHIPS).Byte(serial).Byte((int)chips.size());
	for (const ChipDef& d : chips)
		c.Byte(d.tone).Str(d.label).Str(d.value);
	Send(md, c);
	for (size_t i = 0; i < rows.size();)
	{
		size_t size = 4, cnt = 0;
		while (i + cnt < rows.size())
		{
			const size_t row = 3 + strlen(rows[i + cnt].label) + 1 + strlen(rows[i + cnt].note) + 1;
			if (cnt > 0 && size + row > 188)
				break;
			size += row;
			cnt++;
		}
		Msg r;
		r.Byte(OP_ROWS).Byte(serial).Byte((int)i).Byte((int)cnt);
		for (size_t k = 0; k < cnt; k++)
		{
			const RowDef& d = rows[i + k];
			r.Byte(d.flags).Byte(d.key).Byte(d.progress < 0 ? 255 : d.progress).Str(d.label).Str(d.note);
		}
		Send(md, r);
		i += cnt;
	}
	for (size_t i = 0; i < rows.size(); i++)
		if (rows[i].tip && rows[i].tip[0])
		{
			Msg tp;
			tp.Byte(OP_TIP).Byte(serial).Byte((int)i).Str(rows[i].tip);
			Send(md, tp);
		}
}

static arpctx::IRect Safe(int sw, int sh)
{
	return arpctx::IRect(0, sh * 40 / 480, sw, sh - sh * 40 / 480 - sh * 70 / 480);
}

static void Cursor(Recorder& rec, int x, int y)
{
	for (int i = 0; i < 12; i++)
		rec.Fill(x, y + i, 1 + (i < 8 ? i / 2 : 8 - i / 2), 1, 255, 255, 255, 235);
}

// A rough first-person backdrop: sky, haze and ground, and the HUD strip and radar the Strategy screen has.
static void Backdrop(Recorder& rec, int w, int h)
{
	rec.Fill(0, 0, w, h * 45 / 100, 70, 60, 52, 255);
	rec.Fill(0, h * 45 / 100, w, h - h * 45 / 100, 92, 78, 58, 255);
	for (int i = 0; i < 6; i++)
		rec.Fill(w * i / 6 + 20, h * 30 / 100 - i * 7, w / 9, h * 15 / 100 + i * 7, 54, 48, 44, 255);
	rec.Fill(0, 0, w, 26, 10, 8, 18, 170);
	RadarAt(rec, true);
	rec.Fill(w / 2 - 8, h / 2, 6, 1, 255, 255, 255, 160);
	rec.Fill(w / 2 + 3, h / 2, 6, 1, 255, 255, 255, 160);
}

// A rough top-down backdrop: the commander's view (ground from above, the strip at the top, the minimap and the buttons along the bottom).
static void TopDown(Recorder& rec, int w, int h)
{
	rec.Fill(0, 0, w, h, 84, 72, 52, 255);
	for (int y = 0; y < h; y += 64)
		for (int x = (y / 64) % 2 * 32; x < w; x += 128)
			rec.Fill(x, y, 60, 40, 96, 82, 60, 255);
	rec.Fill(w / 3, h / 4, 220, 26, 64, 60, 58, 255);
	rec.Fill(w / 2 + 120, h / 2 + 60, 40, 40, 60, 90, 200, 200);
	rec.Fill(0, 0, w, 30, 10, 8, 18, 200);
	rec.Fill(12, h - 190, 170, 170, 12, 14, 18, 170);
	for (int i = 0; i < 9; i++)
		rec.Fill(200 + i * 92, h - 44, 84, 30, 34, 22, 56, 220);
}

// A shot's own state of the window's clicks, set once the layout is known (the map's mark menu); null for none.
typedef void (*UiSetup)(sttab::Ui& ui, const sttab::Model& md, const sttab::Layout& L, int& curX, int& curY);

static void Scene(const char* dir, const char* name, int w, int h, sttab::Model& md, int hover, int hoverTab, bool topdown, float now = 2.0f,
	int curX = -1, int curY = -1, UiSetup setup = nullptr)
{
	Recorder rec(w, h);
	if (topdown)
		TopDown(rec, w, h);
	else
		Backdrop(rec, w, h);
	sttab::Ui ui;
	ui.hover = hover;
	ui.hoverTab = hoverTab;
	if (setup)
	{
		const sttab::Layout L0 = sttab::BuildLayout(md, w, h, rec.CharH(), 1.0f, Safe(w, h));
		setup(ui, md, L0, curX, curY);
	}
	sttab::Painter p(rec, md, ui, now, Safe(w, h), 1.0f);
	MapCtx mc = {&rec};
	p.mapHook = MapHookRec;
	p.mapUser = &mc;
	p.DrawAll();
	if (curX >= 0 && setup)
		Cursor(rec, curX, curY);
	else if (hover >= 0 && hover < md.numRows)
		Cursor(rec, p.L.row[hover].x + p.L.row[hover].w / 2, p.L.row[hover].y + p.L.row[hover].h / 2);
	else if (curX >= 0)
		Cursor(rec, curX, curY);
	Write(dir, name, rec);
}

// ---- the E context menus: the ARP menu's own model and painter
struct CRow
{
	int flags, key;
	const char* label;
	const char* note;
};
static void Ctx(const char* dir, const char* name, int w, int h, const char* title, const char* sub, const std::vector<CRow>& rows, int hover,
	const char* status = nullptr)
{
	using namespace arpctx;
	Model md;
	Msg o;
	o.Byte(OP_OPEN).Byte(7).Byte(0).Byte(0).Byte((int)rows.size()).Str(title).Str(sub);
	md.OnMessage(o.b.data(), (int)o.b.size(), 1.0f);
	Msg r;
	r.Byte(OP_ROWS).Byte(7).Byte(0).Byte((int)rows.size());
	for (const CRow& d : rows)
		r.Byte(d.flags).Byte(d.key).Str(d.label).Str(d.note);
	if (!md.OnMessage(r.b.data(), (int)r.b.size(), 1.0f))
		printf("  (ctx rows refused: %d bytes)\n", (int)r.b.size());
	if (status)
		md.SetStatus(status, 1, 1.0f);
	Recorder rec(w, h);
	Backdrop(rec, w, h);
	Ui ui;
	ui.hover = hover;
	arpctx::Painter p(rec, md, ui, 2.0f, IRect(0, h * 136 / 480, w, h - h * 136 / 480 - h * 90 / 480), 1.0f);
	p.DrawAll();
	if (hover >= 0)
		Cursor(rec, p.L.row[hover].x + 40, p.L.row[hover].y + p.L.row[hover].h / 2);
	Write(dir, name, rec);
}

// The map tab's pixel of a world point (the hook's own view: Rustwater's overview).
static void MapPixel(const sttab::Layout& L, float wx, float wy, int& px, int& py)
{
	h9st::Overview o;
	o.have = true;
	o.edge = kEdge;
	const h9st::RadarBox b = h9st::MapDisc(L.mapBox.x, L.mapBox.y, L.mapBox.w, L.mapBox.h);
	h9st::Model m = World(1);
	float fx, fy;
	h9st::ToRadar(h9st::MapView(m, o), b, wx, wy, fx, fy);
	px = (int)fx;
	py = (int)fy;
}

// The commander clicked the map between Pumpworks and Furnace Nine: his mark menu, the Orbital Lance under the cursor.
static void MenuReady(sttab::Ui& ui, const sttab::Model& md, const sttab::Layout& L, int& curX, int& curY)
{
	int px, py;
	MapPixel(L, -4200, -6000, px, py);
	h9fx::LanceState st = {true, h9fx::F_RESEARCHED | h9fx::F_READY | h9fx::F_COMMANDER, 0.0f, 600, 592};
	h9fx::MenuOpen(ui.menu, px, py, -4200, -6000, -12, true, true, st, g_fxNow, md.TopDown(), L.panel.x, L.panel.y, L.panel.w, L.panel.h,
		sttab::Ui::MenuW(L), L.m.rowH);
	ui.menu.hover = 4;
	curX = ui.menu.x + ui.menu.w / 2;
	curY = ui.menu.y + ui.menu.headH + 4 * ui.menu.rowH + ui.menu.rowH / 2;
}

// The same in the top-down view, the Lance cooling down: greyed, with its time; CAMERA HERE.
static void MenuCooling(sttab::Ui& ui, const sttab::Model& md, const sttab::Layout& L, int& curX, int& curY)
{
	int px, py;
	MapPixel(L, 2000, 4000, px, py);
	h9fx::LanceState st = {true, h9fx::F_RESEARCHED | h9fx::F_COMMANDER, g_fxNow + 134.0f, 600, 592};
	h9fx::MenuOpen(ui.menu, px, py, 2000, 4000, 0, false, true, st, g_fxNow, md.TopDown(), L.panel.x, L.panel.y, L.panel.w, L.panel.h,
		sttab::Ui::MenuW(L), L.m.rowH);
	ui.menu.hover = 0;
	curX = ui.menu.x + ui.menu.w / 3;
	curY = ui.menu.y + ui.menu.headH + ui.menu.rowH / 2;
}

// A soldier's cursor over the map: the line says a click pings it.
static void PingHover(sttab::Ui& ui, const sttab::Model& md, const sttab::Layout& L, int& curX, int& curY)
{
	MapPixel(L, -6500, 3000, curX, curY);
	ui.mapHot = true;
	(void)md;
}

// An enemy strike warning on Pumpworks, a beam of our own landing on the Railhead, a teammate's ping by the Cooling Towers.
static void FxScene(float now)
{
	h9fx::Clear(g_fx);
	g_fxNow = now;
	unsigned char strike[] = {h9fx::OP_STRIKE, 2, 2, 0, 0, 0, 0, 0, 0, 0x50, 0x02, 60, 7, 30};
	const short sx = -7364, sy = -10909;
	memcpy(strike + 3, &sx, 2);
	memcpy(strike + 5, &sy, 2);
	h9fx::ApplyLance(g_fx, strike, sizeof(strike), now - 2.6f);
	unsigned char beam[] = {h9fx::OP_BEAM, 1, 3, 0, 0, 0, 0, 0, 0, 0x70, 0x17, 0xC0, 0x00};
	const short bx = 7364, by = 10909;
	memcpy(beam + 3, &bx, 2);
	memcpy(beam + 5, &by, 2);
	h9fx::ApplyLance(g_fx, beam, sizeof(beam), now - 0.3f);
	unsigned char ping[] = {h9fx::OP_PING, 4, 0, 0, 0, 0, 0, 0, 0};
	const short qx = -18000, qy = 6300;
	memcpy(ping + 3, &qx, 2);
	memcpy(ping + 5, &qy, 2);
	h9fx::ApplyPing(g_fx, ping, sizeof(ping), now - 0.2f);
}

int main(int argc, char** argv)
{
	using namespace sttab;
	const char* dir = argc > 1 ? argv[1] : ".";
	printf("the game's HUD font: %s\n", LoadGameFont() ? "read (creditsfont)" : "not found, 8 x 12");
	sttab::g_textW = MeasureHook;
	arpctx::g_textW = MeasureHook;

	const std::vector<TabDef> footTabs = {{T_ON | T_MAP, "Map"}, {T_ON, "Loadout"}, {T_ON, "Spawn"}, {T_ON | T_ALERT, "Team"}};
	const std::vector<TabDef> cmdrTabs = {{T_ON | T_MAP, "Map"}, {T_ON, "Loadout"}, {T_ON, "Spawn"}, {T_ON, "Team"}, {T_ON | T_CMDR, "Build"},
		{T_ON | T_CMDR | T_ALERT, "Vehicles"}, {T_ON | T_CMDR, "Research"}, {T_ON | T_CMDR, "Units"}, {T_ON | T_CMDR, "Raze"}};
	// the chips st_menu sends (credits, zones, the clock), and the commander's from st_build (the Lab) and st_factory (the queue)
	const std::vector<ChipDef> chips = {{TONE_GOOD, "CREDITS", "\xA2" "2450"}, {TONE_ACCENT, "ZONES", "4 of 9"}, {TONE_PLAIN, "LIVE", "12:40"}};
	const std::vector<ChipDef> cmdrChips = {{TONE_GOOD, "CREDITS", "\xA2" "2450"}, {TONE_ACCENT, "ZONES", "4 of 9"}, {TONE_PLAIN, "LIVE", "12:40"},
		{TONE_ACCENT, "LAB", "45%"}, {TONE_ACCENT, "QUEUE", "2"}};

	// 1. on foot: the Loadout tab
	{
		Model md;
		Tablet(md, 3, 0, "Strategy  //  MSR", "Cmdr Voss", footTabs, 1, chips,
			{{F_HEAD, 0, -1, "Class", "next spawn", ""},
			 {F_ON | F_MORE | F_SEL, 1, -1, "Combat Engineer", "2 of 3 taken", "Builds and repairs twice as fast; places towers, barricades, his sentry. Click for the list."},
			 {F_HEAD | F_GAP, 0, -1, "Kit", "", ""},
			 {F_ON | F_MORE, 2, -1, "Primary", "MP5SD", "The gun you spawn with. More open as your side finishes research."},
			 {F_ON | F_MORE, 3, -1, "Secondary", "Glock-18", "Your sidearm."},
			 {F_ON | F_MORE, 4, -1, "Gadget", "Sentry turret", "The Engineer's sentry: place it with .turret or the gadget key."},
			 {F_ON | F_MORE, 5, 120, "Armour", "Light vest", "Field Armour research: 60% done. Heavier armour opens when it ends."},
			 {F_GAP, 6, -1, "Apply now", "Stand at an Armory", "A changed kit goes on at your next spawn, or at once at an Armory of your side."},
			 {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		Scene(dir, "01_foot_loadout_1280x720", 1280, 720, md, 1, -1, false);
		Scene(dir, "02_foot_loadout_800x600", 800, 600, md, 3, -1, false);
	}
	// 2. on foot: the class page (a tab and a row: the second click)
	{
		Model md;
		Tablet(md, 4, 0, "Strategy  //  MSR", "Choose a class", footTabs, 1, chips,
			{{F_ON | F_SEL, 1, -1, "Combat Engineer", "2 of 3", "Builds and repairs twice as fast; places MG Towers, barricades and his sentry."},
			 {F_ON, 2, -1, "Assault", "3 of 6", "Rifles and grenades: the front line."},
			 {F_ON, 3, -1, "Marksman", "1 of 2", "A long rifle and the designator."},
			 {0, 4, -1, "Heavy", "Full: 2 of 2", "The side has as many Heavies as the class caps allow."},
			 {F_ON, 5, -1, "Breacher", "0 of 2", "Shotguns and demolition charges for buildings."},
			 {F_ON, 6, -1, "Medic", "1 of 3", "Heals teammates with the medpack (E on a teammate)."},
			 {F_ON, 7, -1, "Officer", "0 of 1", "One for every 8 players: the radio spawn."},
			 {F_ON, 8, -1, "Recon", "0 of 2", "Light and quick, with the motion sensor."},
			 {F_ON | F_GAP, 10, -1, "Back", "", ""}});
		Scene(dir, "03_foot_class_page_1280x720", 1280, 720, md, 5, -1, false);
	}
	// 3. on foot: the Spawn tab
	{
		Model md;
		Tablet(md, 5, 0, "Strategy  //  MSR", "Cmdr Voss", footTabs, 2, chips,
			{{F_ON | F_SEL, 1, -1, "Automatic", "nearest the front", "Respawn at the open point nearest the zone your side is fighting for."},
			 {F_ON, 2, -1, "Barracks - Base", "zone A", "Your side's start barracks."},
			 {0, 3, -1, "Barracks - Slag Works", "Enemy near", "Closed while an enemy stands within 900 units of it."},
			 {F_ON, 4, -1, "Radio - Dry River", "zone D", "The Officer's radio."},
			 {F_ON, 5, 140, "APC - Bulldog", "moving", "Spawn inside the APC while it has a free seat."},
			 {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		Scene(dir, "04_foot_spawn_1280x720", 1280, 720, md, 4, -1, false);
	}
	// 4. on foot: the Team tab as ts_strategy and st_factory write it: a mutiny armed (the second click confirms), a vehicle on order
	{
		Model md;
		Tablet(md, 6, 0, "Strategy  //  MSR", "Cmdr Voss", footTabs, 3, chips,
			{{F_HEAD, 0, -1, "Commander", "Voss", ""},
			 {F_ON | F_CONFIRM | F_RED, 1, -1, "Start a mutiny vote", "", "A majority of your side's humans removes the commander. Use it when he lets the side down."},
			 {F_HEAD | F_GAP, 0, -1, "Vehicles", "", ""},
			 {F_ON | F_MORE, 2, -1, "Request a vehicle", "", "Ask the commander for a vehicle: he approves it in one click."},
			 {0, 3, 60, "Yours: Light tank", "22 s left", "Built at the factory: it is held for you when it rolls out."},
			 {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		md.armed = 1;
		md.armedUntil = 9.0f;
		md.SetStatus("Click again to confirm: Start a mutiny vote", 1, 1.5f);
		Scene(dir, "05_foot_team_mutiny_armed_1280x720", 1280, 720, md, 1, -1, false);
	}
	// 4b. the commander vote: the candidates with their votes, his own marked
	{
		Model md;
		Tablet(md, 7, 0, "Strategy  //  MSR", "No commander", footTabs, 3, chips,
			{{F_HEAD, 0, -1, "Commander", "empty chair", ""},
			 {F_HEAD | F_GAP, 0, -1, "Vote", "18 s left", ""},
			 {F_ON, 1, -1, "Stand for commander", "", "Put yourself up for commander: your side votes among those who stand."},
			 {F_ON | F_SEL, 2, -1, "Voss", "3 votes, yours", "Your vote for your side's commander. Change it until the vote ends."},
			 {F_ON, 3, -1, "Kane", "2 votes", "Your vote for your side's commander. Change it until the vote ends."},
			 {F_ON, 4, -1, "Hale", "0 votes", "Your vote for your side's commander. Change it until the vote ends."},
			 {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		Scene(dir, "05b_foot_team_vote_1280x720", 1280, 720, md, 4, -1, false);
	}
	// 5. the commander on foot: Build
	// as st_build's st_menu_build writes them (its costs and caps: g_kcost, g_kcap; the reasons of menu_why)
	const std::vector<RowDef> buildRows = {
		{F_HEAD, 0, -1, "Base", "frames 2 of 4", ""},
		{F_ON, 1, -1, "Barracks", "\xA2" "350   2/4", "A spawn point. Armories and MG Towers need one finished. Click, then place its ghost."},
		{F_ON, 2, -1, "Refinery", "\xA2" "300", "On a free node your side holds: credits every minute. Click, then place its ghost."},
		{F_ON, 3, -1, "Armory", "\xA2" "200   1/3", "Players change their kit here at once and refill. Click, then place its ghost."},
		{F_ON, 4, -1, "Research Lab", "\xA2" "500   0/1", "Researches upgrades. Needs a finished Refinery. Click, then place its ghost."},
		{0, 5, -1, "Vehicle Factory", "Needs a Refinery", "Builds vehicles. Needs a finished Barracks and Refinery. Click, then place its ghost."},
		{0, 6, -1, "Repair Depot", "Needs a Factory", "Repairs and refits vehicles on its pad. Needs a Factory. Click, then place its ghost."},
		{F_ON | F_MORE | F_GAP, 7, -1, "Defences", "barricades 3 of 40", "The MG Tower and the barricades: an Engineer places them too."},
		{F_ON | F_CONFIRM | F_GAP, 8, -1, "Undeploy the truck", "to drive it", "Pack the truck to drive it. Packed, it is no HQ: no command view, build area or income."},
		{F_ON | F_GAP, 10, -1, "Close", "", ""}};
	{
		Model md;
		Tablet(md, 8, W_COMMANDER, "Strategy  //  MSR", "Commander", cmdrTabs, 4, cmdrChips, buildRows);
		Scene(dir, "06_cmdr_build_1280x720", 1280, 720, md, 1, -1, false);
		Scene(dir, "07_cmdr_build_topdown_1280x720", 1280, 720, md, 2, -1, true);
		Scene(dir, "08_cmdr_build_1920x1080", 1920, 1080, md, 5, 4, false);
	}
	// 6. Vehicles, as st_vehicles and st_factory write it: the side's vehicles first, then the factory's queue, requests and orders
	{
		Model md;
		Tablet(md, 9, W_COMMANDER, "Strategy  //  MSR", "Commander", cmdrTabs, 5, cmdrChips,
			{{F_ON | F_MORE, 9, -1, "Side's vehicles", "5 standing, 1 in trouble", "Every vehicle of your side: health, heat, rounds, stalls."},
			 {F_HEAD | F_GAP, 0, -1, "Factory queue", "1 factory", ""},
			 {F_ON, 1, 70, "Light tank for Kane", "22 s left", "Built one at a time at each factory; it rolls out on the pad in front."},
			 {F_ON, 2, 0, "APC", "waiting", "Built one at a time at each factory; it rolls out on the pad in front."},
			 {F_HEAD | F_GAP, 0, -1, "Requests", "1 waiting", ""},
			 {F_ON, 3, -1, "Approve: Buggy", "Hale  \xA2" "150", "Paid from the pool and built for the player who asked; it is held for him."},
			 {F_ON | F_RED, 4, -1, "Deny: Buggy", "Hale", "Say no: he is told."},
			 {F_HEAD | F_GAP, 0, -1, "Order", "", ""},
			 {F_ON | F_CONFIRM, 5, -1, "Light tank", "\xA2" "650  40 s", "Paid now from the pool, built at the factory with the shortest queue in 40 s."},
			 {F_ON | F_MORE, 7, -1, "Every design", "", "The whole library: the stock designs and your side's saved ones."},
			 {F_ON, 8, -1, "Designer", "", "Chassis, engine, armour and weapons, with the live cost and verdict."},
			 {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		Scene(dir, "09_cmdr_vehicles_1280x720", 1280, 720, md, 0, -1, false);
	}
	// 6b. the side's vehicles (st_vehicles' page): the commander's own truck first, then each vehicle, its health the bar
	{
		Model md;
		Tablet(md, 19, W_COMMANDER, "Strategy  //  MSR", "Commander", cmdrTabs, 5, cmdrChips,
			{{F_HEAD, 0, -1, "Your Truck", "96%  heat 4  ammo 100%  deployed", ""},
			 {F_ON, 1, 148, "Tank  (2 aboard)", "74%  heat 62  ammo 40%", "Its health as the bar; its heat (100 overheats), the rounds left of its emptiest gun, what it is doing."},
			 {F_ON, 2, 176, "Artillery  (1 aboard)", "88%  heat 34  ammo 85%  deployed", "Its health as the bar; its heat (100 overheats), the rounds left of its emptiest gun, what it is doing."},
			 {F_ON, 3, 82, "APC  (3 aboard)", "41%  heat 18  ammo 72%  STALLED", "Its health as the bar; its heat (100 overheats), the rounds left of its emptiest gun, what it is doing."},
			 {F_ON, 4, 200, "Buggy  (empty)", "100%  heat 0  ammo 100%", "Its health as the bar; its heat (100 overheats), the rounds left of its emptiest gun, what it is doing."},
			 {F_ON, 5, 126, "Mech walker  (1 aboard)", "63%  walker", "Its health as the bar; its heat (100 overheats), the rounds left of its emptiest gun, what it is doing."},
			 {F_ON | F_GAP, 10, -1, "Back", "", ""}});
		md.SetStatus("APC at -2210 4410: 41%  heat 18  ammo 72%  STALLED", 0, 1.5f);
		Scene(dir, "09b_cmdr_side_vehicles_1280x720", 1280, 720, md, 3, -1, false);
	}
	// 6c. in a seat: the Team tab with his vehicle's rows (st_vehicles): the artillery's gunner, deployed, on a mark
	{
		Model md;
		Tablet(md, 20, 0, "Strategy  //  MSR", "Cmdr Voss", footTabs, 3, chips,
			{{F_HEAD, 0, -1, "Commander", "Voss", ""},
			 {F_ON | F_CONFIRM | F_RED, 1, -1, "Start a mutiny vote", "", "A majority of your side's humans removes the commander. Use it when he lets the side down."},
			 {F_HEAD | F_GAP, 0, -1, "Your Artillery", "88%  heat 34  ammo 85%  deployed", ""},
			 {F_ON, 2, -1, "Pack up", "deployed", "Raise the legs and the spade to drive (Q in the seat)."},
			 {F_ON, 3, -1, "Next target", "now: mark 2 of 3", "Your aim, then each of your side's attack and order marks in turn (attack2 in the seat)."},
			 {F_ON, 4, -1, "Fire at your aim", "", "Lay the gun on the point you look at."},
			 {F_HEAD | F_GAP, 0, -1, "Vehicles", "", ""},
			 {F_ON | F_MORE, 5, -1, "Request a vehicle", "", "Ask the commander for a vehicle: he approves it in one click."},
			 {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		Scene(dir, "10c_seat_team_artillery_1280x720", 1280, 720, md, 3, -1, false);
	}
	// 6d. the tank's driver laying the turret (two guns: the weapon groups), his engine stalled
	{
		Model md;
		Tablet(md, 21, 0, "Strategy  //  MSR", "Cmdr Voss", footTabs, 3, chips,
			{{F_HEAD, 0, -1, "Commander", "Voss", ""},
			 {F_ON | F_CONFIRM | F_RED, 1, -1, "Start a mutiny vote", "", "A majority of your side's humans removes the commander. Use it when he lets the side down."},
			 {F_HEAD | F_GAP, 0, -1, "Your Tank", "41%  heat 62  ammo 40%  STALLED", ""},
			 {F_ON, 2, -1, "Weapon group", "attack fires both", "What attack fires: your first gun, your second, or both (F in the seat)."},
			 {F_ON, 3, -1, "Restart engine", "stalled", "Turn the starter: it catches more often on a sound hull."},
			 {F_HEAD | F_GAP, 0, -1, "Vehicles", "", ""},
			 {F_ON | F_MORE, 5, -1, "Request a vehicle", "", "Ask the commander for a vehicle: he approves it in one click."},
			 {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		md.SetStatus("The starter turns...", 2, 1.5f);
		Scene(dir, "10d_seat_team_tank_stalled_1280x720", 1280, 720, md, 3, -1, false);
	}
	// 7. Research
	{
		Model md;
		Tablet(md, 10, W_COMMANDER, "Strategy  //  MSR", "Commander", cmdrTabs, 6, cmdrChips,
			{{F_SEL, 1, 200, "Field Armour", "done", "Medium armour for every class."},
			 {F_ON, 2, 90, "Improved Arms", "45%, 38 s", "Under way at the Research Lab."},
			 {0, 3, -1, "Anti-Armour Rockets", "One at a time", "The lab works on one item at a time."},
			 {0, 4, -1, "Demolitions", "One at a time", ""},
			 {0, 5, -1, "Reinforced Barricades", "One at a time", ""},
			 {0, 6, -1, "Heavy Chassis", "One at a time", "Opens the heavy tank."},
			 {0, 7, -1, "Heavy Hull", "Needs Heavy Chassis", ""},
			 {F_ON | F_CONFIRM | F_RED | F_GAP, 8, -1, "Cancel Improved Arms", "\xA2" "160 back", "Stops it: part of the price comes back."},
			 {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		Scene(dir, "10_cmdr_research_1280x720", 1280, 720, md, 1, -1, true);
	}
	// 8. Units
	{
		Model md;
		Tablet(md, 11, W_COMMANDER, "Strategy  //  MSR", "Commander", cmdrTabs, 7, cmdrChips,
			{{F_HEAD, 0, -1, "Select", "12 AI", ""},
			 {F_ON, 1, -1, "All my AI", "12", "Selects every bot and soldier of your side."},
			 {F_ON | F_SEL, 2, -1, "Group 1", "4", "Ctrl+1 in the command view saves a group."},
			 {F_ON, 3, -1, "Group 2", "3", ""},
			 {F_HEAD | F_GAP, 0, -1, "Order the selection", "4 selected", ""},
			 {F_ON, 4, -1, "Attack-move to my aim", "", "They fight their way there."},
			 {F_ON, 5, -1, "Defend my aim", "", "They hold the ground around the point you look at."},
			 {F_ON, 6, -1, "Move to my aim", "", "They go there, fighting back only when hit."},
			 {F_ON, 7, -1, "Follow me", "", "They stay with you."},
			 {F_ON, 8, -1, "Hold", "", "They stay where they are."},
			 {F_ON, 9, -1, "Release", "", "Back to their own ideas."},
			 {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		Scene(dir, "11_cmdr_units_1280x720", 1280, 720, md, 4, -1, false);
	}
	// 9. Raze, a row armed
	{
		Model md;
		Tablet(md, 12, W_COMMANDER, "Strategy  //  MSR", "Commander", cmdrTabs, 8, cmdrChips,
			{{F_ON | F_CONFIRM | F_RED, 1, 200, "Barracks - Base", "\xA2" "150 back", "Razed in 10 s, no explosion. Half its price back."},
			 {F_ON | F_CONFIRM | F_RED, 2, 124, "Refinery - Node C", "\xA2" "200 back", ""},
			 {F_ON | F_CONFIRM | F_RED, 3, 60, "MG Tower - Slag Works", "nothing back", "Under 50% health: nothing comes back."},
			 {F_ON | F_CONFIRM | F_RED, 4, 92, "Barracks frame", "\xA2" "270 back", "An unbuilt frame gives back most of its price."},
			 {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		md.armed = 1;
		md.armedUntil = 9.0f;
		md.SetStatus("Click again to confirm: Refinery - Node C", 1, 1.5f);
		Scene(dir, "12_cmdr_raze_armed_1280x720", 1280, 720, md, 1, -1, true);
	}

	// 10. the map tab: the overview under the radar's drawing, the zones beside it
	const std::vector<RowDef> zoneRows = {
		{F_HEAD, 0, -1, "Zones", "4 of 9 held", ""},
		{F_ON | F_SEL, 1, -1, "A  Firebase Halcyon", "ours", "Its letter is on your radar and the world in its holder's colour; amber while it is being taken."},
		{F_ON | F_SEL, 2, -1, "B  The Slag Heaps", "ours", ""},
		{F_ON, 3, 90, "C  Cooling Towers", "taking 45%", "Your side is taking it."},
		{F_ON | F_SEL, 4, -1, "D  Pumpworks", "ours", ""},
		{F_ON, 5, -1, "E  Furnace Nine", "defended", "Neutral defenders hold it."},
		{F_ON, 6, -1, "F  Railhead", "Insurgents", ""},
		{F_ON, 7, 60, "G  Relay Mast", "taking 30%", ""},
		{F_ON, 8, -1, "H  The Tailings", "neutral", ""},
		{F_ON, 9, -1, "I  Camp Rustgate", "Insurgents", ""},
		{F_ON | F_GAP, 10, -1, "Close", "", ""}};
	{
		Model md;
		Tablet(md, 13, 0, "Strategy  //  MSR", "Cmdr Voss", footTabs, 0, chips, zoneRows);
		Scene(dir, "13_map_tab_1280x720", 1280, 720, md, 3, -1, false);
		Scene(dir, "14_map_tab_1920x1080", 1920, 1080, md, -1, -1, false);
		Scene(dir, "15_map_tab_800x600", 800, 600, md, -1, -1, false);
	}
	{
		Model md;
		std::vector<RowDef> rows = zoneRows;
		for (RowDef& r : rows)
			if (!(r.flags & F_HEAD) && r.key != 10)
				r.flags |= F_MORE;
		Tablet(md, 14, W_COMMANDER, "Strategy  //  MSR", "Commander", cmdrTabs, 0, cmdrChips, rows);
		Scene(dir, "16_cmdr_map_topdown_1280x720", 1280, 720, md, 3, -1, true);
	}
	{
		Model md;
		Tablet(md, 15, W_COMMANDER, "Strategy  //  MSR", "Commander", cmdrTabs, 0, cmdrChips,
			{{F_HEAD, 0, -1, "C  Cooling Towers", "", ""},
			 {F_ON, 1, -1, "Mark: attack it", "red", "The side sees the mark on the radar and as a dot; your selected AI attack-move there."},
			 {F_ON, 2, -1, "Mark: defend it", "blue", "Your selected AI hold the ground around it."},
			 {F_ON, 3, -1, "Mark: rally here", "white", "Where the front is: the default spawn moves toward it."},
			 {F_ON, 4, -1, "Mark: move here", "green", ""},
			 {F_ON | F_GAP, 10, -1, "Back", "", ""}});
		Scene(dir, "17_cmdr_map_zone_marks_1280x720", 1280, 720, md, 1, -1, false);
	}
	// the map's clicks (15.6): the commander's mark menu where he clicked, with the Orbital Lance; an enemy strike's ring and a ping on the map
	{
		Model md;
		std::vector<RowDef> rows = zoneRows;
		for (RowDef& r : rows)
			if (!(r.flags & F_HEAD) && r.key != 10)
				r.flags |= F_MORE;
		std::vector<ChipDef> lanceChips = cmdrChips;
		lanceChips.push_back({TONE_BAD, "LANCE", "READY"}); // the Lance's chip is its red in every state
		Tablet(md, 17, W_COMMANDER, "Strategy  //  MSR", "Commander", cmdrTabs, 0, lanceChips, rows);
		FxScene(2.0f);
		Scene(dir, "19_map_click_menu_1280x720", 1280, 720, md, -1, -1, false, 2.0f, -1, -1, MenuReady);
		Scene(dir, "19a_map_click_menu_1920x1080", 1920, 1080, md, -1, -1, false, 2.0f, -1, -1, MenuReady);
		Model mt;
		lanceChips.back() = {TONE_BAD, "LANCE", "2:14"};
		Tablet(mt, 18, W_COMMANDER | W_TOPDOWN, "Strategy  //  MSR", "Commander", cmdrTabs, 0, lanceChips, rows);
		Scene(dir, "19b_map_click_menu_topdown_cooling_1280x720", 1280, 720, mt, -1, -1, true, 2.0f, -1, -1, MenuCooling);
		Model mp;
		Tablet(mp, 19, 0, "Strategy  //  MSR", "Cmdr Voss", footTabs, 0, chips, zoneRows);
		FxScene(2.0f);
		Scene(dir, "19c_map_ping_soldier_1280x720", 1280, 720, mp, -1, -1, false, 2.0f, -1, -1, PingHover);
		h9fx::Clear(g_fx);
	}
	// the window as it opens: the scan line a tenth of a second in
	{
		Model md;
		Tablet(md, 16, 0, "Strategy  //  MSR", "Cmdr Voss", footTabs, 1, chips,
			{{F_ON | F_MORE | F_SEL, 1, -1, "Combat Engineer", "2 of 3 taken", ""}, {F_ON | F_GAP, 10, -1, "Close", "", ""}});
		Scene(dir, "18_opening_sweep_1280x720", 1280, 720, md, -1, -1, false, 1.1f);
	}

	// ---- E context menus
	Ctx(dir, "20_ctx_vehicle_1280x720", 1280, 720, "LIGHT TANK", "MSR  820/1000", {
		{F_ON, 1, "Drive", "seat free"},
		{F_ON, 2, "Gunner", "seat free"},
		{0, 3, "Passenger", "No passenger seat"},
		{F_ON | F_MORE, 4, "Refit", "at a Depot"},
		{F_ON, 5, "Request repair", "Depot 900 u"}}, 0);
	// as an Engineer sees it: the vehicle's state (st_vehicles) and his quarter-rearm (8.9.4)
	Ctx(dir, "20b_ctx_vehicle_engineer_1280x720", 1280, 720, "TANK", "MSR  2410/3550", {
		{0, 0, "State", "68%  heat 22  ammo 30%"},
		{F_ON, 1, "Drive", "seat free"},
		{0, 2, "Gunner", "Taken"},
		{F_ON, 3, "Second gun", "seat free"},
		{F_ON, 4, "Rearm a quarter", "Engineer"}}, 4);
	Ctx(dir, "20c_ctx_vehicle_rearm_wait_1280x720", 1280, 720, "ARTILLERY", "MSR  1410/1600", {
		{0, 0, "State", "88%  heat 34  ammo 65%  deployed"},
		{0, 1, "Drive", "Taken"},
		{0, 2, "Gunner", "Taken"},
		{0, 3, "Rearm a quarter", "in 18 s"}}, 3, "Rearmed: a quarter of each gun's load.");
	Ctx(dir, "21_ctx_frame_1280x720", 1280, 720, "BARRACKS FRAME", "BUILDING 46%  12 S", {
		{F_ON, 1, "Build it up", "hold E"},
		{F_ON, 2, "Mark it for help", ""},
		{F_ON | F_RED, 3, "Raze", "\xA2" "270 back"}}, 0);
	Ctx(dir, "22_ctx_teammate_heal_1280x720", 1280, 720, "KANE, MARCUS", "ASSAULT  54/100 HP", {
		{F_ON, 1, "Heal", "medpack 3/4"},
		{F_ON, 2, "Give ammo", "Ammo pack"},
		{F_ON, 3, "Follow him", ""}}, 0);
	Ctx(dir, "23_ctx_truck_1280x720", 1280, 720, "COMMAND TRUCK", "DEPLOYED  7600/8000", {
		{F_ON, 1, "Command view", "E"},
		{F_ON, 2, "Strategy menu", "M"},
		{F_ON, 3, "Undeploy", "to drive"},
		{0, 4, "Drive", "Undeploy it first"}}, 0);
	Ctx(dir, "24_ctx_building_cmdr_1280x720", 1280, 720, "VEHICLE FACTORY", "62%  BUILDING LIGHT TANK", {
		{F_ON, 1, "Vehicles", "queue 2"},
		{F_ON | F_MORE, 2, "Request a vehicle", ""},
		{F_ON, 3, "Repair it", "hold E"},
		{F_ON | F_RED, 4, "Raze", "\xA2" "400 back"}}, 3);
	Ctx(dir, "25_ctx_node_1280x720", 1280, 720, "NODE C  SLAG WORKS", "FREE  RICH 1.5X", {
		{F_ON, 1, "Place a refinery", "\xA2" "400"},
		{F_ON, 2, "Mark: capture zone C", ""}}, 0);
	Ctx(dir, "26_ctx_unit_1280x720", 1280, 720, "PVT HALE  AI", "GROUP 2  DEFENDING", {
		{F_ON, 1, "Follow me", ""},
		{F_ON, 2, "Hold here", ""},
		{F_ON, 3, "Defend this spot", ""},
		{F_ON, 4, "Release", ""}}, 1);
	Ctx(dir, "27_ctx_depot_1280x720", 1280, 720, "REPAIR DEPOT", "READY", {
		{F_ON, 1, "Repair my vehicle", "in range"},
		{F_ON | F_MORE, 2, "Refit my vehicle", ""},
		{0, 3, "Raze", "Only the commander"}}, 2, "Only the commander razes, at his truck.");
	return 0;
}
