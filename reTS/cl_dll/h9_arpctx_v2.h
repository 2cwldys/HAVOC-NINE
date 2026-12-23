// ---- H9 ARP context menu in Strategy's UI v2 look -------------------------------------------------------------------------------------------
// The E menus of Strategy mode (st_menu.amxx's rows over the ARP context menu's message, h9_arpctx_model.h), laid out and drawn in Strategy's
// own look (h9_cmdui*.h; the approved mockups export-weapons\strategy\previews\ui_v2\08 and 09): a header with the target's icon on a tile of
// its side's colour, its name, the line under it in the side's colour and its health (or progress) as a segmented bar; the rows with their
// keys, icons and notes, the one under the mouse in orange; a footer with the keys or the server's answer; a thin orange leader from the
// crosshair to the menu, and the ring of a completed E hold round the crosshair.
//
// The layout fills the same arpctx::CtxLayout the old look does, so every click and key (h9_arpctx_ui.h's arpctx::Ui) works as before; what
// a row does, whether it is on, and the arming of a costly row ("again to confirm", in red) stay the server's. Only the sizes are this look's
// (the 1080p reference times the UI's scale). Roleplay's menu never comes here: h9_arpctx.cpp draws this only while Strategy is up and
// cl_h9_st_ui is on. Pure: no engine in it (tests\render_arpctx_v2.cpp draws it over a CPU stand-in).
#pragma once

#include "h9_arpctx_ui.h"
#include "h9_cmdui_kit.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>

namespace arpctx
{
namespace v2
{
// the look's names, declared here so they win over the old look's of the same name (arpctx::WARN, arpctx::BAD, arpctx::Ui ...)
using cmdui::Rgb;
using cmdui::Pt;
using cmdui::Kit;
using cmdui::Mix;
using cmdui::SideCol;
using cmdui::VOIDC;
using cmdui::BG;
using cmdui::SURFACE;
using cmdui::RAISED;
using cmdui::LINE;
using cmdui::EDGE;
using cmdui::PURPLE;
using cmdui::PURPLE_DEEP;
using cmdui::ORANGE;
using cmdui::ORANGE_DIM;
using cmdui::TEXT;
using cmdui::MUTED;
using cmdui::FAINT;
using cmdui::GOOD;
using cmdui::WARN;
using cmdui::BAD;
using cmdui::NEUTRAL;
using cmdui::WHITE;
using cmdui::F_DISPLAY;
using cmdui::F_BODY_MED;
using cmdui::F_BODY;
using cmdui::F_BODY_BOLD;
using cmdui::F_MONO;
using cmdui::AL_LEFT;
using cmdui::AL_CENTRE;
using cmdui::AL_RIGHT;
using cmdui::ST_NORMAL;
using cmdui::ST_HOT;
using cmdui::ST_SEL;
using cmdui::ST_OFF;
using cmdui::ST_DANGER;
using CUi = cmdui::Ui;

// reference sizes (1080p): the mockup's
const float MENU_W = 440, MENU_W_MAX = 620, HEAD_H = 100, ROW_H = 54, ROW_H_MIN = 40, FOOT_H = 44, ROWS_PAD = 4, INSET = 10;
const float GAP_BIG = 430, GAP_SMALL = 240, GAP_MIN = 90; // from the crosshair to the menu: past a vehicle or a building, past a soldier
const float RING_R = 30;

// the note the server puts on a costly row asked for once (st_menu's arming): the row is red until it is asked again
static const char kArmedNote[] = "again to confirm";

// What the client knows of the sides (h9st::Model's NAMES and the player's own side): the engine part fills it, a test gives its own.
struct Sides
{
	int own = 0;
	char name[3][32] = {};
	char tag[3][8] = {};
};

inline bool HasWordI(const char* hay, const char* needle)
{
	if (!needle[0])
		return false;
	const size_t n = strlen(needle);
	for (const char* p = hay; *p; p++)
	{
		size_t i = 0;
		while (i < n && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
			i++;
		if (i == n)
		{
			// a whole word: not inside another one
			const bool startOk = p == hay || !isalnum((unsigned char)p[-1]);
			const bool endOk = !isalnum((unsigned char)p[n]);
			if (startOk && endOk)
				return true;
		}
	}
	return false;
}

struct IconKey
{
	const char* word;
	const char* icon;
	bool big; // a vehicle or a building: the menu stands further off
};

// the target's icon from the words of its name (the server's), and whether it is a big thing
inline const char* TargetIcon(const char* title, bool* big = nullptr)
{
	static const IconKey keys[] = {{"frame", "build", true}, {"barrack", "barracks", true}, {"refiner", "refinery", true}, {"node", "credits", true},
		{"armor", "armory", true}, {"armour", "armory", true}, {"lab", "lab", true}, {"factory", "factory", true}, {"supply depot", "crates", true}, {"depot", "depot", true},
		{"tower", "tower", true}, {"barricade", "barricade", true}, {"truck", "truck", true}, {"apc", "truck", true}, {"artillery", "shell", true},
		{"heli", "heli", true}, {"walker", "vehicles", true}, {"mech", "vehicles", true}, {"tank", "vehicles", true}, {"buggy", "vehicles", true},
		{"vehicle", "vehicles", true}, {"hq", "hq", true}, {"zone", "zone", true}};
	char low[TITLE_LEN];
	int i = 0;
	for (; title[i] && i < TITLE_LEN - 1; i++)
		low[i] = (char)tolower((unsigned char)title[i]);
	low[i] = 0;
	for (const IconKey& k : keys)
		if (strstr(low, k.word))
		{
			if (big)
				*big = k.big;
			return k.icon;
		}
	if (big)
		*big = false;
	return "soldier"; // a teammate, an AI unit
}

// a row's icon from the words of its label (the server's), "" for none; the more particular words first
inline const char* RowIcon(const char* label)
{
	static const IconKey keys[] = {{"supplies", "crates", false}, {"from the depot", "crates", false}, {"request repair", "repair", false}, {"repair", "repair", false}, {"refit", "depot", false},
		{"rearm", "shell", false}, {"ammo", "shell", false}, {"second gun", "gunner", false}, {"gunner", "gunner", false}, {"gun", "gunner", false},
		{"drive", "seat", false}, {"driver", "seat", false}, {"seat", "seat", false}, {"passenger", "soldier", false}, {"board", "seat", false},
		{"state", "info", false}, {"build", "build", false}, {"mark", "mark", false}, {"raze", "raze", false}, {"heal", "medic", false},
		{"medic", "medic", false}, {"follow", "follow", false}, {"hold", "hold", false}, {"defend", "defend", false}, {"release", "release", false},
		{"attack", "attack", false}, {"move", "move", false}, {"command view", "eye", false}, {"strategy", "map", false}, {"undeploy", "truck", false},
		{"deploy", "truck", false}, {"refinery", "refinery", false}, {"capture", "zone", false}, {"zone", "zone", false}, {"research", "research", false},
		{"vehicle", "vehicles", false}, {"request", "vehicles", false}, {"lab", "lab", false}, {"credit", "credits", false}, {"give", "credits", false},
		{"radio", "radio", false}, {"close", "close", false}, {"back", "chev", false}, {"cancel", "close", false}};
	char low[LABEL_LEN];
	int i = 0;
	for (; label[i] && i < LABEL_LEN - 1; i++)
		low[i] = (char)tolower((unsigned char)label[i]);
	low[i] = 0;
	for (const IconKey& k : keys)
		if (strstr(low, k.word))
			return k.icon;
	return "";
}

// What the header shows, read from the server's two lines: the name, the line under it without its numbers, the side it belongs to, and a
// bar: health ("820/1000", "54/100 HP", "54 HP") or progress ("46%"). The server writes these for the old look: "<side's name>  820/1000",
// "building 46%", "62%  building light tank", "Pvt Hale  AI" over "Group 2  defending".
struct Target
{
	char title[TITLE_LEN];
	char sub[TITLE_LEN * 2];
	int side = 0;
	bool bar = false;    // a bar is drawn
	bool health = false; // it is health (green to red), else progress (orange)
	float frac = 0.0f;
	const char* icon = "soldier";
	bool big = false;
};

inline bool AllDigits(const char* s, size_t n)
{
	if (n == 0)
		return false;
	for (size_t i = 0; i < n; i++)
		if (!isdigit((unsigned char)s[i]))
			return false;
	return true;
}

inline Target ReadTarget(const Model& md, const Sides& sides)
{
	Target t;
	snprintf(t.title, sizeof(t.title), "%s", md.title);
	// the old look's "<name>  AI" heading: the AI goes to the line under it
	bool ai = false;
	{
		const size_t n = strlen(t.title);
		if (n > 4 && !strcmp(t.title + n - 4, "  AI"))
		{
			t.title[n - 4] = 0;
			ai = true;
		}
	}
	t.icon = TargetIcon(t.title, &t.big);

	// the line under it: its parts are split by two spaces; the numbers that are health or progress come out of it into the bar
	char parts[6][TITLE_LEN];
	int np = 0;
	if (ai)
		snprintf(parts[np++], TITLE_LEN, "%s", "AI");
	bool pctSeen = false;
	float pct = 0.0f;
	const char* p = md.sub;
	while (*p && np < 6)
	{
		while (*p == ' ')
			p++;
		if (!*p)
			break;
		const char* e = strstr(p, "  ");
		const size_t len = e ? (size_t)(e - p) : strlen(p);
		char part[TITLE_LEN];
		snprintf(part, sizeof(part), "%.*s", (int)(len < TITLE_LEN - 1 ? len : TITLE_LEN - 1), p);
		p += len;
		// its words, the numbers taken out
		char keep[TITLE_LEN] = "";
		const char* w = part;
		while (*w)
		{
			while (*w == ' ')
				w++;
			if (!*w)
				break;
			const char* we = w;
			while (*we && *we != ' ')
				we++;
			const size_t wl = (size_t)(we - w);
			const char* slash = (const char*)memchr(w, '/', wl);
			bool taken = false;
			if (slash && AllDigits(w, (size_t)(slash - w)) && AllDigits(slash + 1, (size_t)(we - slash - 1)))
			{
				const float a = (float)atof(w), b = (float)atof(slash + 1);
				if (!t.health && b > 0)
				{
					t.health = t.bar = true;
					t.frac = a / b;
				}
				taken = true;
				// "54/100 HP": the HP goes with it
				const char* nx = we;
				while (*nx == ' ')
					nx++;
				if (!strncmp(nx, "HP", 2) && (nx[2] == 0 || nx[2] == ' '))
					we = nx + 2;
			}
			else if (wl > 1 && w[wl - 1] == '%' && AllDigits(w, wl - 1))
			{
				if (!pctSeen)
				{
					pctSeen = true;
					pct = (float)atof(w) / 100.0f;
				}
				taken = true;
			}
			else if (AllDigits(w, wl))
			{
				// "54 HP"
				const char* nx = we;
				while (*nx == ' ')
					nx++;
				if (!strncmp(nx, "HP", 2) && (nx[2] == 0 || nx[2] == ' '))
				{
					if (!t.health)
					{
						t.health = t.bar = true;
						t.frac = (float)atof(w) / 100.0f;
					}
					taken = true;
					we = nx + 2;
				}
			}
			if (!taken)
			{
				const size_t kl = strlen(keep);
				snprintf(keep + kl, sizeof(keep) - kl, "%s%.*s", kl ? " " : "", (int)wl, w);
			}
			w = we;
		}
		if (keep[0])
			snprintf(parts[np++], TITLE_LEN, "%s", keep);
	}
	// a percentage is progress when there is no health (a frame, a factory's order, a zone being taken)
	if (!t.health && pctSeen)
	{
		t.bar = true;
		t.frac = pct;
	}
	t.frac = t.frac < 0 ? 0 : (t.frac > 1 ? 1 : t.frac);
	t.sub[0] = 0;
	for (int i = 0; i < np; i++)
	{
		const size_t l = strlen(t.sub);
		snprintf(t.sub + l, sizeof(t.sub) - l, "%s%s", i ? "  \xB7  " : "", parts[i]);
	}

	// the side: one whose name or tag the line says, the other side's for "enemy", nobody's for "free" and "nobody"; else the player's own
	// (the E menus are for his side's men, vehicles and buildings)
	t.side = sides.own;
	bool named = false;
	for (int s = 1; s <= 2 && !named; s++)
		if (HasWordI(md.sub, sides.name[s]) || HasWordI(md.sub, sides.tag[s]))
			t.side = s, named = true;
	if (!named)
	{
		if (HasWordI(md.sub, "enemy"))
			t.side = sides.own == 1 ? 2 : (sides.own == 2 ? 1 : 0);
		else if (HasWordI(md.sub, "free") || HasWordI(md.sub, "nobody"))
			t.side = 0;
	}
	return t;
}

// The menu's layout in this look: the old look's CtxLayout, so the clicks and keys read it as they always have.
inline CtxLayout BuildLayout(const Model& md, CUi& ui, const IRect& safe, const Sides& sides)
{
	CtxLayout L;
	const int sw = ui.G().Width(), sh = ui.G().Height();
	L.sw = sw, L.sh = sh;
	L.n = md.numRows;
	L.lineOn = true;
	L.subOn = md.sub[0] != 0;
	const Target t = ReadTarget(md, sides);

	// the width: the mockup's, or more for a long row or heading, at most MENU_W_MAX and half the screen
	float need = 0;
	{
		char head[TITLE_LEN];
		Upper(t.title, head, sizeof(head));
		need = fmaxf(need, ui.S(92 + 16) + ui.TextW(head, F_DISPLAY, 19, 1.5f));
		need = fmaxf(need, ui.S(92 + 16) + ui.TextW(t.sub, F_BODY_BOLD, 20));
	}
	for (int i = 0; i < md.numRows; i++)
	{
		const Row& r = md.rows[i];
		const char* ic = RowIcon(r.label);
		float w = ui.S(INSET + 12 + 28 + 14) + (ic[0] ? ui.S(34) : 0) + ui.TextW(r.label, F_BODY, 23) + ui.S(16 + 14 + INSET);
		if (r.note[0])
			w += ui.TextW(r.note, (r.note[0] >= '0' && r.note[0] <= '9') || (unsigned char)r.note[0] == 0xA2 ? F_MONO : F_BODY, 21);
		if (r.flags & F_MORE)
			w += ui.S(28);
		need = fmaxf(need, w);
	}
	const float wMax = fminf(ui.S(MENU_W_MAX), fmaxf(ui.S(MENU_W), sw / 2.0f));
	const int W = (int)fminf(fmaxf(ui.S(MENU_W), need), wMax);

	// the height; rows close up when it is more than the safe area holds, and when even that is too much the menu may stand over the screen
	int gaps = 0;
	for (int i = 0; i < md.numRows; i++)
		if (md.rows[i].flags & F_GAP)
			gaps++;
	auto height = [&](float rh) { return ui.S(HEAD_H + ROWS_PAD + FOOT_H) + ui.S(rh) * (md.numRows + gaps * 0.5f); };
	float rowH = ROW_H;
	IRect area = safe;
	const float room = (float)area.h - ui.S(8);
	if (height(rowH) > room && md.numRows + gaps * 0.5f > 0)
	{
		rowH = (room / ui.Scale() - (HEAD_H + ROWS_PAD + FOOT_H)) / (md.numRows + gaps * 0.5f);
		rowH = fmaxf(ROW_H_MIN, fminf(ROW_H, rowH));
	}
	const int H = (int)ceilf(height(rowH));
	if (H > area.h)
		area = IRect(0, 2, sw, sh - 4);

	// where: right of the crosshair, past the target (a vehicle or a building is bigger than a man), at the crosshair's height; left of it
	// when there is no room; always inside the area
	const float cx = sw / 2.0f;
	const float edge = (float)safe.R() - ui.S(16);
	float x = cx + ui.S(t.big ? GAP_BIG : GAP_SMALL);
	if (x + W > edge)
		x = edge - W;
	if (x < cx + ui.S(GAP_MIN))
	{
		x = cx - ui.S(t.big ? GAP_BIG : GAP_SMALL) - W;
		if (x < safe.x + ui.S(16))
			x = (float)safe.x + ui.S(16);
		if (x + W > cx - ui.S(GAP_MIN))
			x = fminf(cx + ui.S(GAP_MIN), (float)safe.R() - W); // a screen too narrow for either side
	}
	if (x < safe.x)
		x = (float)safe.x;
	int y = sh / 2 - H / 2;
	if (y + H > area.B())
		y = area.B() - H;
	if (y < area.y)
		y = area.y;

	const int px = (int)x;
	L.panel = IRect(px, y, W, H);
	L.title = IRect(px, y, W, ui.Si(HEAD_H));
	float ry = (float)y + ui.S(HEAD_H);
	const int rh = ui.Si(rowH);
	for (int i = 0; i < md.numRows; i++)
	{
		if (md.rows[i].flags & F_GAP)
			ry += ui.S(rowH / 2);
		L.row[i] = IRect(px + ui.Si(INSET), (int)ry, W - 2 * ui.Si(INSET), rh);
		ry += ui.S(rowH);
	}
	L.line = IRect(px, y + H - ui.Si(FOOT_H), W, ui.Si(FOOT_H));
	// the metrics the old look's code still reads (the console's state, the window's grip)
	L.m.ch = ui.CapH(F_BODY, 23) * 3 / 2;
	L.m.pad = ui.Si(16);
	L.m.gap = ui.Si(10);
	L.m.rowH = rh;
	L.m.badge = ui.Si(28);
	L.m.titleH = ui.Si(HEAD_H);
	L.m.lineH = ui.Si(FOOT_H);
	return L;
}

struct Painter
{
	CUi& ui;
	Kit k;
	const Model& md;
	const arpctx::Ui& in;
	Sides sides;
	CtxLayout L;
	Target t;
	float now;
	float ring = 0.0f; // the ring of the E hold that opened the menu round the crosshair: its alpha, 0 for none

	Painter(CUi& u, const Model& m, const arpctx::Ui& input, float time, const IRect& safe, const Sides& s)
		: ui(u), k(u), md(m), in(input), sides(s), now(time)
	{
		L = v2::BuildLayout(m, u, safe, s);
		ShiftLayout(L, input.dx, input.dy);
		t = ReadTarget(m, s);
	}

	void DrawAll()
	{
		if (!md.open)
			return;
		DrawLeader();
		DrawPanel();
		DrawHead();
		for (int i = 0; i < md.numRows; i++)
			DrawRow(i);
		DrawFoot();
		// opening: a line sweeps down once
		const IRect& p = L.panel;
		const float age = now - md.openedAt;
		if (age >= 0.0f && age < 0.18f)
		{
			const float sy = p.y + p.h * age / 0.18f;
			ui.Grad((float)p.x, sy - ui.S(16), (float)p.w, ui.S(16), PURPLE, 0, PURPLE, 70);
			ui.Rect((float)p.x, sy, (float)p.w, ui.Hair() + 1, WHITE, 200);
		}
	}

	// the thin orange line from the crosshair to the menu's header, and the hold's ring
	void DrawLeader()
	{
		const IRect& p = L.panel;
		const float cx = L.sw / 2.0f, cy = L.sh / 2.0f;
		if (ring > 0.0f)
		{
			const int a = (int)(255 * (ring > 1 ? 1 : ring));
			ui.Arc(cx, cy, ui.S(RING_R), 0, 360, ui.S(4), LINE, a * 200 / 255);
			ui.Arc(cx, cy, ui.S(RING_R), -90, 270, ui.S(4), ORANGE, a);
		}
		const float start = ui.S(RING_R + 4), elbow = ui.S(30);
		const float ay = fminf((float)p.y + ui.S(80), (float)p.B() - ui.S(20));
		if (p.x - elbow > cx + start + ui.S(10))
		{
			Pt l[3] = {{cx + start, cy}, {p.x - elbow, cy}, {(float)p.x, ay}};
			ui.Stroke(l, 3, fmaxf(1.0f, ui.S(1.5f)), ORANGE, 200);
		}
		else if (p.R() + elbow < cx - start - ui.S(10))
		{
			Pt l[3] = {{cx - start, cy}, {p.R() + elbow, cy}, {(float)p.R(), ay}};
			ui.Stroke(l, 3, fmaxf(1.0f, ui.S(1.5f)), ORANGE, 200);
		}
	}

	void DrawPanel()
	{
		const IRect& p = L.panel;
		Pt s[8];
		const int n = k.Shape(s, (float)p.x, (float)p.y, (float)p.w, (float)p.h, 14, 14);
		ui.Glow(s, n, PURPLE_DEEP, 40, ui.S(10));
		ui.Poly(s, n, BG, ui.Ground(236));
		ui.Outline(s, n, ui.Hair(), EDGE, ui.Frame(255));
		ui.Rect(p.x + ui.S(14), (float)p.y, p.w - ui.S(14), fmaxf(2, ui.S(2)), ORANGE, 255);
	}

	void DrawHead()
	{
		const IRect& p = L.panel;
		const float x = (float)p.x, y = (float)p.y, w = (float)p.w;
		const Rgb sc = SideCol(t.side);
		k.Slab(x + ui.S(16), y + ui.S(16), ui.S(60), ui.S(60), 8, sc, 40, &sc, 220);
		ui.Icon(t.icon, x + ui.S(24), y + ui.S(24), ui.S(44), TEXT, 255, 1.6f);
		char head[TITLE_LEN], fit[TITLE_LEN + 4];
		Upper(t.title, head, sizeof(head));
		const float tx = x + ui.S(92), room = w - ui.S(92 + 16);
		ui.Fit(fit, sizeof(fit), head, F_DISPLAY, 19, room, 1.5f);
		ui.Text(tx, y + ui.S(t.sub[0] ? 32 : 46), fit, F_DISPLAY, 19, TEXT, 255, AL_LEFT, 1.5f, true); // alone, it takes the sub line's room too
		if (t.sub[0])
		{
			char sfit[sizeof(t.sub) + 4];
			ui.Fit(sfit, sizeof(sfit), t.sub, F_BODY_BOLD, 20, room);
			ui.Text(tx, y + ui.S(60), sfit, F_BODY_BOLD, 20, t.side ? sc : MUTED, 255, AL_LEFT, 0, true);
		}
		if (t.bar)
		{
			const Rgb bc = !t.health ? ORANGE : (t.frac > 0.5f ? GOOD : (t.frac > 0.25f ? WARN : BAD));
			k.SegBar(tx, y + ui.S(78), w - ui.S(92 + 70), ui.S(6), t.frac, bc, LINE, 6, 2);
			char pc[8];
			snprintf(pc, sizeof(pc), "%d%%", (int)(t.frac * 100 + 0.5f));
			ui.Text(x + w - ui.S(16), y + ui.S(81), pc, F_MONO, 18, TEXT, 255, AL_RIGHT, 0, true, false);
		}
	}

	void DrawRow(int i)
	{
		const Row& r = md.rows[i];
		const IRect& rr = L.row[i];
		const bool on = r.On();
		const bool armed = on && !strcmp(r.note, kArmedNote);
		const bool hot = on && in.hover == i;
		const bool line = !on && r.key < 1;
		const int st = line ? ST_NORMAL : !on ? ST_OFF : (armed ? ST_DANGER : (hot ? ST_HOT : ((r.flags & F_RED) ? ST_DANGER : ST_NORMAL)));
		char key[4] = "";
		if (r.key >= 1)
			snprintf(key, sizeof(key), "%d", r.key == 10 ? 0 : r.key);
		const Rgb nc = armed ? WHITE : (line ? TEXT : (on ? MUTED : FAINT));
		const char* ic = RowIcon(r.label);
		// the row's own height, without the gap the next one's F_GAP adds
		k.Row((float)rr.x, (float)rr.y, (float)rr.w, (float)rr.h, key, r.label, r.note, st, ic[0] ? ic : nullptr, (r.flags & F_MORE) != 0, &nc);
	}

	void DrawFoot()
	{
		const IRect& p = L.panel;
		const IRect& f = L.line;
		const float mid = f.y + f.h / 2.0f;
		const float x0 = p.x + ui.S(16), room = p.w - ui.S(32);
		char fit[STATUS_LEN + 8];
		if (md.HasStatus(now))
		{
			const Rgb sc = md.statusLevel ? WARN : TEXT;
			ui.Icon(md.statusLevel ? "alert" : "info", x0, mid - ui.S(10), ui.S(20), sc);
			ui.Fit(fit, sizeof(fit), md.status, F_BODY_BOLD, 19, room - ui.S(28));
			ui.Text(x0 + ui.S(28), mid, fit, F_BODY_BOLD, 19, sc, 255, AL_LEFT, 0, true, false);
			return;
		}
		// what the keys do: "Click or 1-5  ·  ESC closes"
		int lo = 99, hi = 0;
		for (int i = 0; i < md.numRows; i++)
		{
			const int kk = md.rows[i].key; // 1 to 9, 10 for the 0 key
			if (kk >= 1)
				lo = kk < lo ? kk : lo, hi = kk > hi ? kk : hi;
		}
		char hint[64];
		if (hi == 0)
			snprintf(hint, sizeof(hint), "Click a row   \xB7   ESC closes");
		else if (lo == hi)
			snprintf(hint, sizeof(hint), "Click or %d   \xB7   ESC closes", lo % 10);
		else if (hi == 10)
			snprintf(hint, sizeof(hint), "Click or %d-9, 0   \xB7   ESC closes", lo);
		else
			snprintf(hint, sizeof(hint), "Click or %d-%d   \xB7   ESC closes", lo, hi);
		ui.Fit(fit, sizeof(fit), hint, F_BODY, 19, room);
		ui.Text(x0, mid, fit, F_BODY, 19, FAINT, 255, AL_LEFT, 0, true, false);
	}
};
} // namespace v2
} // namespace arpctx
