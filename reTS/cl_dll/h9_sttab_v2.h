// ---- H9 Strategy window in the UI v2 look -------------------------------------------------------------------------------------------------
// The same window (h9_sttab_model.h's model, h9_sttab_ui.h's clicks and keys), laid out and drawn in Strategy's own look (h9_cmdui*.h; the
// approved mockups export-weapons\strategy\previews\ui_v2\03-07, 13): the command slab, a heading with the side and the player's role, the
// server's live numbers as readouts, the tabs with their icons (the commander's set apart), the rows with their keys, icons, values and bars,
// the detail of the row under the mouse as a card with its action, and a footer with the keys and the server's answer. The layout fills the
// same sttab::Layout the old look does, so every click, key and the map's mark menu work as before; only the sizes are this look's (the 1080p
// reference times the UI's scale). cl_h9_st_ui 0 draws the old look. Pure: no engine in it.
#pragma once

#include "h9_sttab_ui.h"
#include "h9_cmdui_kit.h"

namespace sttab
{
namespace v2
{
// the look's names, declared here so they win over the old look's of the same name (sttab::GOOD, sttab::Ui ...)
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
using cmdui::ORANGE_HOT;
using cmdui::ORANGE_DIM;
using cmdui::ON_ORANGE;
using cmdui::TEXT;
using cmdui::MUTED;
using cmdui::FAINT;
using cmdui::GOOD;
using cmdui::WARN;
using cmdui::BAD;
using cmdui::SIDE1;
using cmdui::SIDE2;
using cmdui::NEUTRAL;
using cmdui::WHITE;
using cmdui::BLACK;
using cmdui::PANEL_A;
using cmdui::DIM_A;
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

// reference sizes (1080p)
const float WIN_W = 1344, HEAD_H = 60, READ_H = 72, TAB_GAP = 10, TAB_H = 54, FOOT_H = 46, ROW_H = 48, HEAD_ROW_H = 40, BODY_MIN = 516, PADX = 20;

inline const char* TabIcon(const char* name)
{
	static const char* const known[] = {"map", "loadout", "spawn", "team", "build", "vehicles", "research", "units", "raze"};
	char low[TAB_LEN];
	int i = 0;
	for (; name[i] && i < TAB_LEN - 1; i++)
		low[i] = (char)tolower((unsigned char)name[i]);
	low[i] = 0;
	for (const char* k : known)
		if (!strcmp(low, k))
			return k;
	return "info";
}

// an icon for a row from the words of its label (the server's), "" for none
inline const char* RowIcon(const char* label)
{
	struct K
	{
		const char* word;
		const char* icon;
	};
	static const K keys[] = {{"barrack", "barracks"}, {"refiner", "refinery"}, {"armor", "armory"}, {"armour", "armory"}, {"lab", "lab"}, {"factory", "factory"},
		{"depot", "depot"}, {"tower", "tower"}, {"barricade", "barricade"}, {"defence", "barricade"}, {"truck", "truck"}, {"tank", "vehicles"}, {"apc", "truck"},
		{"buggy", "vehicles"}, {"artillery", "shell"}, {"heli", "heli"}, {"vehicle", "vehicles"}, {"design", "build"}, {"research", "research"},
		{"attack", "attack"}, {"defend", "defend"}, {"move", "move"}, {"follow", "follow"}, {"hold", "hold"}, {"release", "release"}, {"group", "units"},
		{"all my", "units"}, {"driver", "seat"}, {"mutiny", "alert"}, {"vote", "check"}, {"commander", "soldier"}, {"request", "vehicles"},
		{"primary", "rifle"}, {"secondary", "loadout"}, {"gadget", "tower"}, {"class", "soldier"}, {"engineer", "soldier"}, {"medic", "medic"},
		{"radio", "radio"}, {"spawn", "spawn"}, {"automatic", "spawn"}, {"raze", "raze"}, {"lance", "strike"}, {"close", "close"}, {"back", "chev"},
		{"apply", "check"}, {"zone", "zone"}, {"credit", "credits"}, {"repair", "repair"}, {"refit", "depot"}, {"cancel", "close"}};
	if (label[0] >= 'A' && label[0] <= 'Z' && label[1] == ' ' && label[2] == ' ')
		return "zone"; // "C  Cooling Towers": the map tab's zones
	char low[LABEL_LEN];
	int i = 0;
	for (; label[i] && i < LABEL_LEN - 1; i++)
		low[i] = (char)tolower((unsigned char)label[i]);
	low[i] = 0;
	for (const K& k : keys)
		if (strstr(low, k.word))
			return k.icon;
	return "";
}

inline Rgb ToneRgb(int tone)
{
	switch (tone)
	{
	case TONE_GOOD: return GOOD;
	case TONE_WARN: return WARN;
	case TONE_BAD: return BAD;
	case TONE_ACCENT: return PURPLE;
	default: return TEXT;
	}
}

// The window's layout in this look: the old look's Layout, so the clicks and keys read it as they always have.
inline Layout BuildLayout(const Model& md, CUi& ui, const IRect& safe)
{
	Layout L;
	const int sw = ui.G().Width(), sh = ui.G().Height();
	L.sw = sw, L.sh = sh;
	L.nTabs = md.numTabs, L.nRows = md.numRows, L.nChips = md.numChips;
	float rowH = ROW_H, headRowH = HEAD_ROW_H;
	auto bodyNeed = [&](float rh, float hh) {
		float b = 16;
		for (int i = 0; i < md.numRows; i++)
			b += (md.rows[i].flags & F_HEAD) ? hh : rh + ((md.rows[i].flags & F_GAP) ? rh / 3 : 0);
		return b;
	};
	auto total = [&](float body) { return HEAD_H + READ_H + TAB_GAP + TAB_H + 4 + body + 10 + FOOT_H; };
	float body = fmaxf(BODY_MIN, bodyNeed(rowH, headRowH));
	const float room = (float)safe.h / ui.Scale() - 8;
	if (total(body) > room)
	{
		rowH = 40, headRowH = 32;
		body = fmaxf(fminf(BODY_MIN, room - total(0)), bodyNeed(rowH, headRowH));
	}
	const int W = (int)fminf(ui.S(WIN_W), (float)sw - 16);
	const int H = (int)fminf(ui.S(total(body)), (float)sh - 4);
	const int x = (sw - W) / 2;
	int y = safe.y + (safe.h - H) / 2;
	if (y < 2)
		y = 2;
	L.panel = IRect(x, y, W, H);
	L.head = IRect(x, y, W, ui.Si(HEAD_H));
	L.chipBar = IRect(x, y + ui.Si(HEAD_H), W, ui.Si(READ_H));
	// the readouts: laid out by the painter; their boxes here are only for completeness
	for (int i = 0; i < md.numChips; i++)
		L.chip[i] = IRect(x + ui.Si(28) + i * ui.Si(200), L.chipBar.y, ui.Si(180), L.chipBar.h);
	const int ty = L.chipBar.B() + ui.Si(TAB_GAP);
	L.tabBar = IRect(x, ty, W, ui.Si(TAB_H) - ui.Si(10));
	{
		int nCmdr = 0;
		for (int i = 0; i < md.numTabs; i++)
			nCmdr += (md.tabs[i].flags & T_CMDR) ? 1 : 0;
		const bool split = nCmdr > 0 && nCmdr < md.numTabs;
		const float gap = ui.S(6), groupGap = split ? ui.S(20) : 0;
		const float inner = W - 2 * ui.S(PADX);
		const float tw = md.numTabs > 0 ? (inner - gap * (md.numTabs - 1) - groupGap) / md.numTabs : 0;
		float tx = x + ui.S(PADX);
		for (int i = 0; i < md.numTabs; i++)
		{
			if (split && i > 0 && (md.tabs[i].flags & T_CMDR) && !(md.tabs[i - 1].flags & T_CMDR))
				tx += groupGap;
			L.tab[i] = IRect((int)tx, ty, (int)tw, L.tabBar.h);
			tx += tw + gap;
		}
	}
	const int bodyY = ty + ui.Si(TAB_H) + ui.Si(4);
	const int footY = y + H - ui.Si(FOOT_H);
	const int bodyH = footY - ui.Si(10) - bodyY;
	L.line = IRect(x, footY, W, ui.Si(FOOT_H));
	L.map = md.MapTab();
	const int bx = x + ui.Si(PADX), bw = W - 2 * ui.Si(PADX);
	int listW = L.map ? bodyH : (int)(bw * 0.62f);
	if (L.map && listW > bw / 2)
		listW = bw / 2;
	L.list = IRect(bx, bodyY, listW, bodyH);
	if (L.map)
		L.mapBox = IRect(bx, bodyY, listW, bodyH);
	const int gapX = ui.Si(24);
	L.detail = IRect(bx + listW + gapX, bodyY, bw - listW - gapX, bodyH);
	const int rx = L.map ? L.detail.x : bx, rw = L.map ? L.detail.w : listW;
	float ry = (float)bodyY + ui.S(4);
	for (int i = 0; i < md.numRows; i++)
	{
		const Row& r = md.rows[i];
		if (r.flags & F_GAP)
			ry += ui.S(rowH / 3);
		const float h = ui.S((r.flags & F_HEAD) ? headRowH : rowH);
		L.row[i] = IRect(rx, (int)ry, rw, (int)h);
		ry += h;
	}
	// the metrics the old look's code still reads (the map's mark menu: its rows and padding)
	L.m.ch = ui.CapH(F_BODY, 21) * 3 / 2;
	L.m.pad = ui.Si(12);
	L.m.gap = ui.Si(10);
	L.m.rowH = ui.Si(42);
	L.m.badge = ui.Si(26);
	L.m.headH = ui.Si(HEAD_H);
	L.m.chipH = ui.Si(READ_H);
	L.m.tabH = L.tabBar.h;
	L.m.lineH = ui.Si(FOOT_H);
	return L;
}

struct Painter
{
	CUi& ui;
	Kit k;
	const Model& md;
	const sttab::Ui& in;
	Layout L;
	float now;
	MapHook mapHook = nullptr;
	void* mapUser = nullptr;

	Painter(CUi& u, const Model& m, const sttab::Ui& input, float t, const IRect& safe) : ui(u), k(u), md(m), in(input), now(t)
	{
		L = v2::BuildLayout(m, u, safe);
	}

	int DetailRow() const
	{
		if (in.hover >= 0 && in.hover < md.numRows && !(md.rows[in.hover].flags & F_HEAD))
			return in.hover;
		if (md.armed >= 0 && md.armed < md.numRows)
			return md.armed;
		for (int i = 0; i < md.numRows; i++)
			if (md.rows[i].On())
				return i;
		return -1;
	}

	void DrawAll()
	{
		if (!md.open)
			return;
		const IRect& p = L.panel;
		// the world behind dims, so the window reads; then the slab
		ui.Rect(0, 0, (float)L.sw, (float)L.sh, VOIDC, md.TopDown() ? 40 : DIM_A);
		k.Panel((float)p.x, (float)p.y, (float)p.w, (float)p.h, 18);
		DrawHead();
		DrawReadouts();
		DrawTabs();
		if (L.map)
			DrawMapBox();
		for (int i = 0; i < md.numRows; i++)
			DrawRow(i);
		if (!L.map)
			DrawDetail();
		DrawFoot();
		if (L.map && in.menu.open)
			DrawMenu(in.menu);
		// opening: a line sweeps down once
		const float age = now - md.openedAt;
		if (age >= 0.0f && age < 0.18f)
		{
			const float sy = p.y + p.h * age / 0.18f;
			ui.Grad((float)p.x, sy - ui.S(16), (float)p.w, ui.S(16), PURPLE, 0, PURPLE, 70);
			ui.Rect((float)p.x, sy, (float)p.w, ui.Hair() + 1, WHITE, 200);
		}
	}

	void DrawHead()
	{
		const IRect& p = L.panel;
		const float x = (float)p.x, y = (float)p.y, w = (float)p.w;
		ui.Grad(x + ui.S(18), y + 1, w - ui.S(18) - 1, ui.S(HEAD_H) - 1, RAISED, 200, BG, 0);
		for (int i = 0; i < 2; i++)
		{
			const float cx = x + ui.S(24 + i * 9);
			ui.Line(cx, y + ui.S(18), cx + ui.S(9), y + ui.S(30), ui.S(3), ORANGE, 255);
			ui.Line(cx + ui.S(9), y + ui.S(30), cx, y + ui.S(42), ui.S(3), ORANGE, 255);
		}
		// the title is the server's ("Strategy  //  <side>"): its first part large, the side's name in a chip of the side's colour
		char a[TITLE_LEN], b[TITLE_LEN];
		const char* sl = strstr(md.title, "//");
		if (sl)
		{
			snprintf(a, sizeof(a), "%.*s", (int)(sl - md.title), md.title);
			snprintf(b, sizeof(b), "%s", sl + 2);
		}
		else
			snprintf(a, sizeof(a), "%s", md.title), b[0] = 0;
		Trim(a), Trim(b), Upper(a);
		const float mid = y + ui.S(HEAD_H / 2);
		const int e = ui.Text(x + ui.S(62), mid, a, F_DISPLAY, 24, TEXT, 255, AL_LEFT, 3, true);
		if (b[0])
		{
			const float cw = ui.TextW(b, F_BODY_BOLD, 21) + ui.S(30), sx = e + ui.S(22);
			const Rgb side = SideCol(1);
			k.Slab(sx, y + ui.S(15), cw, ui.S(30), 6, side, 40, &side, 200);
			ui.Rect(sx + 1, y + ui.S(21), ui.S(3), ui.S(18), side, 255);
			ui.Text(sx + ui.S(16), mid, b, F_BODY_BOLD, 21, TEXT, 255, AL_LEFT, 0, true);
		}
		// the close and the role
		float rx = x + w - ui.S(24);
		ui.Text(rx, mid, "ESC", F_MONO, 17, MUTED, 255, AL_RIGHT, 0, true);
		rx -= ui.TextW("ESC", F_MONO, 17) + ui.S(10);
		ui.Icon("close", rx - ui.S(22), mid - ui.S(11), ui.S(22), MUTED);
		rx -= ui.S(46);
		if (md.sub[0])
		{
			char role[TITLE_LEN];
			snprintf(role, sizeof(role), "%s", md.sub);
			Upper(role);
			const bool cmdr = md.Commander();
			const Rgb rc = cmdr ? ORANGE : PURPLE;
			const float rw = ui.TextW(role, F_DISPLAY, 14, 2) + ui.S(30);
			k.Slab(rx - rw, y + ui.S(15), rw, ui.S(30), 6, rc, 36, &rc, 255);
			ui.Text(rx - rw / 2, mid, role, F_DISPLAY, 14, rc, 255, AL_CENTRE, 2, true, false);
		}
	}

	void DrawReadouts()
	{
		const IRect& p = L.panel;
		const IRect& r = L.chipBar;
		ui.Rect((float)p.x + 1, (float)r.y, (float)p.w - 2, 1, LINE, 255);
		ui.Rect((float)p.x + 1, (float)r.B(), (float)p.w - 2, 1, LINE, 255);
		float cx = p.x + ui.S(28);
		for (int i = 0; i < md.numChips; i++)
		{
			const Chip& c = md.chips[i];
			char cap[CHIP_LEN];
			snprintf(cap, sizeof(cap), "%s", c.label);
			Upper(cap);
			const float cw = fmaxf((float)ui.TextW(cap, F_DISPLAY, 12, 2), (float)ui.TextW(c.value, F_MONO, 28));
			if (cx + cw > p.R() - ui.S(28))
				break;
			ui.Text(cx, r.y + ui.S(18), cap, F_DISPLAY, 12, MUTED, 255, AL_LEFT, 2, true, false);
			ui.Text(cx, r.y + ui.S(46), c.value, F_MONO, 28, c.tone == TONE_PLAIN ? TEXT : ToneRgb(c.tone), 255, AL_LEFT, 0, true, false);
			cx += cw + ui.S(26);
			if (i + 1 < md.numChips)
				ui.Rect(cx, r.y + ui.S(14), 1, r.h - ui.S(28), LINE, 255);
			cx += ui.S(26);
		}
	}

	void DrawTabs()
	{
		for (int i = 0; i < L.nTabs; i++)
		{
			const IRect& t = L.tab[i];
			const Tab& tb = md.tabs[i];
			const bool act = i == md.active, hot = !act && in.hoverTab == i && tb.On();
			const float sk = ui.S(10);
			Pt q[4] = {{t.x + sk, (float)t.y}, {(float)t.R(), (float)t.y}, {t.R() - sk, (float)t.B()}, {(float)t.x, (float)t.B()}};
			if (act)
			{
				ui.Glow(q, 4, PURPLE, 70, ui.S(8));
				ui.Poly(q, 4, PURPLE_DEEP, 245, &BG, 245);
				ui.Outline(q, 4, ui.Hair(), PURPLE, 255);
				ui.Rect((float)t.x + 2, (float)t.B(), t.w - sk - 2, fmaxf(2, ui.S(3)), ORANGE, 255);
			}
			else
			{
				ui.Poly(q, 4, hot ? RAISED : SURFACE, 220);
				ui.Outline(q, 4, ui.Hair(), hot ? EDGE : LINE, 255);
			}
			char nm[TAB_LEN];
			snprintf(nm, sizeof(nm), "%s", tb.name);
			Upper(nm);
			const Rgb tc = !tb.On() ? FAINT : (act ? TEXT : (hot ? TEXT : MUTED));
			const float lw = (float)ui.TextW(nm, F_DISPLAY, 14, 0.6f), iw = ui.S(28);
			const float ix = t.x + (t.w - lw - iw) / 2 + ui.S(2), mid = t.y + t.h / 2.0f;
			ui.Icon(TabIcon(tb.name), ix, mid - ui.S(11), ui.S(22), act ? ORANGE : ((tb.flags & T_CMDR) && tb.On() ? Mix(MUTED, ORANGE, 0.35f) : tc));
			ui.Text(ix + iw, mid, nm, F_DISPLAY, 14, tc, 255, AL_LEFT, 0.6f, true, false);
			if (tb.flags & T_ALERT)
			{
				ui.Circle(t.R() - ui.S(16), t.y + ui.S(8), ui.S(5), ORANGE, 255);
				ui.Circle(t.R() - ui.S(16), t.y + ui.S(8), ui.S(10), ORANGE, 60);
			}
		}
		// the commander's tabs set apart by a rule
		for (int i = 1; i < L.nTabs; i++)
			if ((md.tabs[i].flags & T_CMDR) && !(md.tabs[i - 1].flags & T_CMDR))
				ui.Rect((L.tab[i - 1].R() + L.tab[i].x) / 2.0f, L.tab[i].y + ui.S(6), 1, L.tab[i].h - ui.S(12), EDGE, 255);
	}

	void DrawMapBox()
	{
		const IRect& b = L.mapBox;
		ui.Rect((float)b.x, (float)b.y, (float)b.w, (float)b.h, VOIDC, 235);
		if (mapHook)
			mapHook(mapUser, b.x, b.y, b.w, b.h);
		for (int i = 1; i < 8; i++)
		{
			ui.Rect(b.x + b.w * i / 8.0f, (float)b.y, 1, (float)b.h, PURPLE, 26);
			ui.Rect((float)b.x, b.y + b.h * i / 8.0f, (float)b.w, 1, PURPLE, 26);
		}
		Pt f[8];
		const int n = k.Shape(f, (float)b.x, (float)b.y, (float)b.w, (float)b.h, 14, 14);
		ui.Outline(f, n, ui.Hair() + 0.2f, EDGE, 255);
		for (int i = 0; i < 8; i++)
		{
			char d[4];
			snprintf(d, sizeof(d), "%d", i + 1);
			ui.Text(b.x + b.w * (i + 0.5f) / 8.0f, b.y + ui.S(10), d, F_MONO, 14, MUTED, 255, AL_CENTRE, 0, true);
		}
	}

	void DrawRow(int i)
	{
		const Row& r = md.rows[i];
		const IRect& rr = L.row[i];
		if (r.flags & F_HEAD)
		{
			char h[LABEL_LEN];
			snprintf(h, sizeof(h), "%s", r.label);
			Upper(h);
			k.Caption((float)rr.x, rr.y + rr.h / 2.0f - ui.CapH(F_DISPLAY, 12) / 2.0f, h, (float)rr.R(), r.note);
			return;
		}
		const bool on = r.On(), armed = md.IsArmed(i, now), hot = in.hover == i && on;
		const bool flash = in.flashRow == i && now < in.flashUntil;
		int st = !on ? ST_OFF : (armed ? ST_DANGER : (hot ? ST_HOT : ((r.flags & F_SEL) ? ST_SEL : ((r.flags & F_RED) ? ST_DANGER : ST_NORMAL))));
		char key[4] = "";
		if (r.key >= 1)
			snprintf(key, sizeof(key), "%d", r.key == 10 ? 0 : r.key);
		const char* note = armed ? "CLICK AGAIN" : r.note;
		Rgb nc = armed ? WHITE : ((r.flags & F_SEL) && on ? GOOD : (on ? MUTED : FAINT));
		if (on && !armed && !(r.flags & F_SEL))
		{
			// the map's zones: who holds them in their colour (the server's words)
			if (!strncmp(r.note, "ours", 4))
				nc = SideCol(1);
			else if (!strncmp(r.note, "enemy", 5))
				nc = SideCol(2);
			else if (!strncmp(r.note, "taking", 6) || !strncmp(r.note, "losing", 6))
				nc = WARN;
		}
		const char* ic = RowIcon(r.label);
		const float prog = r.progress >= 0 ? r.progress / 200.0f : -1.0f;
		k.Row((float)rr.x, (float)rr.y, (float)rr.w, (float)rr.h, key, r.label, note, st, ic[0] ? ic : nullptr, (r.flags & F_MORE) != 0, &nc, prog,
			r.progress >= 200 ? GOOD : WARN);
		if (flash)
			k.Slab((float)rr.x, (float)rr.y, (float)rr.w, rr.h - ui.S(6), 8, WHITE, 70);
	}

	void DrawDetail()
	{
		const int i = DetailRow();
		const IRect& d = L.detail;
		Pt sh[8];
		const int n = k.Shape(sh, (float)d.x, (float)d.y, (float)d.w, (float)d.h, 14, 14);
		ui.Poly(sh, n, VOIDC, 150);
		ui.Outline(sh, n, ui.Hair(), LINE, 255);
		if (i < 0)
			return;
		const Row& r = md.rows[i];
		const bool on = r.On(), armed = md.IsArmed(i, now);
		const float x = (float)d.x, y = (float)d.y, w = (float)d.w;
		// the icon tile
		k.Slab(x + ui.S(20), y + ui.S(20), ui.S(84), ui.S(84), 12, PURPLE_DEEP, 70, &PURPLE, 220);
		const char* ic = RowIcon(r.label);
		ui.Icon(ic[0] ? ic : "info", x + ui.S(34), y + ui.S(34), ui.S(56), on ? TEXT : FAINT, 255, 1.6f);
		char lab[LABEL_LEN];
		snprintf(lab, sizeof(lab), "%s", r.label);
		Upper(lab);
		char fit[LABEL_LEN + 4];
		ui.Fit(fit, sizeof(fit), lab, F_DISPLAY, 21, w - ui.S(144), 1.5f);
		ui.Text(x + ui.S(124), y + ui.S(44), fit, F_DISPLAY, 21, on ? TEXT : FAINT, 255, AL_LEFT, 1.5f, true, false);
		if (r.note[0])
			ui.Text(x + ui.S(124), y + ui.S(78), r.note, F_BODY_BOLD, 21, on ? ((r.flags & F_SEL) ? GOOD : ORANGE) : BAD, 255, AL_LEFT, 0, true, false);
		float yy = y + ui.S(124);
		if (r.progress >= 0)
		{
			char pc[8];
			snprintf(pc, sizeof(pc), "%d%%", r.progress / 2);
			k.SegBar(x + ui.S(22), yy, w - ui.S(110), ui.S(10), r.progress / 200.0f, r.progress >= 200 ? GOOD : WARN, LINE, 8, 2);
			ui.Text(x + w - ui.S(22), yy + ui.S(5), pc, F_MONO, 22, TEXT, 255, AL_RIGHT, 0, true, false);
			yy += ui.S(34);
		}
		if (r.tip[0])
		{
			char lines[7][128];
			const float footRoom = ui.S(96);
			const int nl = k.Wrap(r.tip, F_BODY_MED, 21, w - ui.S(44), lines, 7);
			for (int j = 0; j < nl && yy + ui.S(27) < y + d.h - footRoom; j++, yy += ui.S(27))
				ui.Text(x + ui.S(22), yy + ui.S(10), lines[j], F_BODY_MED, 21, MUTED, 255, AL_LEFT, 0, true, false);
		}
		// what a click does
		const char* act = !on ? "UNAVAILABLE" : (armed ? "CLICK AGAIN TO CONFIRM" : ((r.flags & F_CONFIRM) ? "CLICK TWICE" : ((r.flags & F_MORE) ? "OPEN" : "CHOOSE")));
		const int kind = !on ? ST_OFF : (armed || (r.flags & (F_CONFIRM | F_RED)) ? ST_DANGER : ST_HOT);
		char key[4] = "";
		if (r.key >= 1)
			snprintf(key, sizeof(key), "%d", r.key == 10 ? 0 : r.key);
		k.Button(x + ui.S(20), y + d.h - ui.S(70), w - ui.S(40), ui.S(50), act, kind, key[0] ? key : nullptr, nullptr, 16);
	}

	void DrawFoot()
	{
		const IRect& p = L.panel;
		const IRect& f = L.line;
		ui.Rect((float)p.x + 1, (float)f.y, (float)p.w - 2, 1, LINE, 255);
		const float mid = f.y + f.h / 2.0f;
		float kx = p.x + ui.S(28);
		const char* keys[3][2] = {{"1-9", "select"}, {"TAB", "next tab"}, {"ESC", "close"}};
		for (auto& kk : keys)
		{
			const float kw = k.Keycap(kx, mid - ui.S(13), kk[0], 26, ST_NORMAL, 15);
			kx = ui.Text(kx + kw + ui.S(8), mid, kk[1], F_BODY, 20, MUTED, 255, AL_LEFT, 0, true, false) + ui.S(24);
		}
		const char* say = nullptr;
		Rgb sc = MUTED;
		const char* icon = nullptr;
		if (md.HasStatus(now))
		{
			say = md.status;
			sc = md.statusLevel == 1 ? WARN : (md.statusLevel == 2 ? GOOD : TEXT);
			icon = md.statusLevel == 1 ? "alert" : (md.statusLevel == 2 ? "check" : "info");
		}
		else if (L.map && in.mapHot)
			say = md.Commander() ? kMapHintCmdr : kMapHint;
		else if (L.map && in.hover >= 0 && in.hover < md.numRows && md.rows[in.hover].tip[0])
			say = md.rows[in.hover].tip;
		if (say)
		{
			char fit[STATUS_LEN + 8];
			const float room = p.R() - ui.S(28) - kx - ui.S(40);
			ui.Fit(fit, sizeof(fit), say, F_BODY_BOLD, 21, room);
			const float tw = (float)ui.TextW(fit, F_BODY_BOLD, 21);
			ui.Text(p.R() - ui.S(28), mid, fit, F_BODY_BOLD, 21, sc, 255, AL_RIGHT, 0, true, false);
			if (icon)
				ui.Icon(icon, p.R() - ui.S(28) - tw - ui.S(30), mid - ui.S(11), ui.S(22), sc);
		}
	}

	void DrawMenu(const h9fx::MarkMenu& mm)
	{
		const float cx = (float)mm.px, cy = (float)mm.py;
		ui.Circle(cx, cy, ui.S(6), ORANGE, 255);
		ui.Arc(cx, cy, ui.S(14), 0, 360, ui.S(2), ORANGE, 120);
		const float x = (float)mm.x, y = (float)mm.y, w = (float)mm.w, h = (float)mm.H();
		k.Slab(x, y, w, h, 10, VOIDC, 245, &EDGE, 255);
		ui.Rect(x + ui.S(10), y, w - ui.S(10), fmaxf(2, ui.S(2)), ORANGE, 255);
		ui.Text(x + ui.S(14), y + mm.headH / 2.0f, "MARK HERE", F_DISPLAY, 13, MUTED, 255, AL_LEFT, 1.5f, true, false);
		for (int i = 0; i < mm.n; i++)
		{
			const float ry = y + mm.headH + i * (float)mm.rowH;
			const bool hot = i == mm.hover && mm.enabled[i];
			if (hot)
			{
				k.Slab(x + ui.S(6), ry + 2, w - ui.S(12), mm.rowH - 4.0f, 6, RAISED, 255);
				ui.Rect(x + ui.S(6), ry + ui.S(6), ui.S(3), mm.rowH - ui.S(12), ORANGE, 255);
			}
			const h9fx::Rgb c = h9fx::MenuColour(mm.items[i]);
			const Rgb col = {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b};
			const float mid = ry + mm.rowH / 2.0f;
			ui.Circle(x + ui.S(24), mid, ui.S(6), col, mm.enabled[i] ? 255 : 90);
			ui.Text(x + ui.S(42), mid, h9fx::MenuLabel(mm.items[i]), F_BODY_BOLD, 21, mm.enabled[i] ? TEXT : FAINT, 255, AL_LEFT, 0, true, false);
			if (mm.note[i][0])
				ui.Text(x + w - ui.S(12), mid, mm.note[i], F_MONO, 17, mm.enabled[i] ? MUTED : WARN, 255, AL_RIGHT, 0, true, false);
		}
	}

	static void Upper(char* s)
	{
		for (; *s; s++)
			*s = (char)toupper((unsigned char)*s);
	}
	static void Trim(char* s)
	{
		size_t n = strlen(s);
		while (n && s[n - 1] == ' ')
			s[--n] = 0;
		size_t i = 0;
		while (s[i] == ' ')
			i++;
		if (i)
			memmove(s, s + i, n - i + 1);
	}
};
} // namespace v2
} // namespace sttab
