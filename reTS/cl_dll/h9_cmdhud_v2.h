// ---- H9 Strategy: the commander's top-down HUD in the UI v2 look (cl_h9_st_ui 1) ---------------------------------------------------------------
// Over the commander's camera (preview ui_v2\11_commander_view): the side's money and works at the top left, ten commands with their keys in two
// rows at the bottom, what a command does over it while the mouse is on it, the minimap in the radar's octagon, and at the bottom right a card of
// what is in hand, selected or picked. The ghost, the marks and the units keep their places on the ground. The objective cluster (h9_sthud_v2.h)
// stays at the top centre.
//
// The clicks go by the same h9cmd::Layout as the old look's: Lay() here only places it. Pure: tests\render_cmdhud_v2.cpp draws it.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"
#include "h9_commander_calc.h"
#include "h9_commander_draw.h" // InfoRows
#include "h9_radar_v2.h"
#include "h9_stfx_calc.h"      // MarkMenu

namespace h9cmd
{
namespace v2
{
inline cmdui::Rgb Col(const h9st::Rgb& c) { return {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b}; }

struct Place
{
	Layout l;
	h9st::RadarBox frame; // the octagon round the minimap
	Rect bar;
};
inline Place Lay(cmdui::Ui& ui)
{
	Place p;
	const int W = ui.G().Width(), H = ui.G().Height();
	p.l = h9cmd::Lay(W, H);
	const float m = ui.S(24);
	// the octagon, then the commands, then the card; a narrow screen shrinks the card first, then the commands
	const float R = ui.S(140);
	p.frame.cx = (int)(m + R), p.frame.cy = (int)(H - m - R), p.frame.radius = (int)R;
	p.l.mini = p.frame;
	p.l.mini.radius = h9st::v2::InnerRadius(ui, p.frame);
	p.l.miniBox = {(int)m, (int)(H - m - 2 * R), (int)(2 * R), (int)(2 * R)};
	const float x0 = m + 2 * R + ui.S(14), right = W - m;
	float card = ui.S(560), bar = ui.S(704);
	if (x0 + bar + ui.S(24) + card > right)
		card = fmaxf(ui.S(300), right - x0 - bar - ui.S(24));
	if (x0 + bar + ui.S(24) + card > right)
		bar = fmaxf(ui.S(380), right - x0 - card - ui.S(24));
	const float bh = ui.S(190), by = H - m - bh, pad = ui.S(12), gap = ui.S(9);
	p.bar = {(int)x0, (int)by, (int)bar, (int)bh};
	p.l.bar = p.bar;
	const float w = (bar - 2 * pad - 4 * gap) / 5, h = (bh - 2 * pad - gap) / 2;
	for (int b = 0; b < BTN_COUNT; b++)
		p.l.buttons[b] = {(int)(x0 + pad + (b % 5) * (w + gap)), (int)(by + pad + (b / 5) * (h + gap)), (int)w, (int)h};
	p.l.info = {(int)(right - card), (int)by, (int)card, (int)bh};
	p.l.top = {(int)m, (int)ui.S(18), (int)ui.S(500), (int)ui.S(86)};
	return p;
}

inline const char* BtnIcon(int b)
{
	static const char* const k[BTN_COUNT] = {"build", "research", "raze", "attack", "defend", "move", "radio", "strike", "close", "skip"};
	return b >= 0 && b < BTN_COUNT ? k[b] : "";
}
inline const char* BtnHelp(int b)
{
	static const char* const k[BTN_COUNT] = {"Pick a building, then click the ground where it goes.", "What your side can learn, its price and its time.",
		"Then click one of your side's buildings. You confirm it before it falls.", "Then click the ground. Your whole side sees an attack mark there.",
		"Then click the ground. Your whole side sees a defend mark there.", "Then click the ground. Your whole side sees a move mark there.",
		"Then click the ground. Your side's spawn point moves toward it.",
		"A beam from orbit on the point you click. Both sides see its ring before it hits. Not near your truck, and only where your side sees.",
		"Takes away every mark of your side.", "Out of the command view, back to your body."};
	return b >= 0 && b < BTN_COUNT ? k[b] : "";
}

// What the card says for what is in hand, and the keys that go with it.
enum { CARD_ROWS, CARD_IDLE, CARD_GHOST, CARD_MARK, CARD_LANCE, CARD_RAZE, CARD_GROUP };
struct Hint
{
	const char* keys; // apart by a bar: each a key cap
	const char* label;
};
inline int Hints(int what, const Hint*& h, const char*& say)
{
	static const Hint idle[] = {{"W|A|S|D", "pan"}, {"WHEEL", "zoom"}, {"CLICK", "select"}, {"DRAG", "select several"}, {"1-9", "pick a group"}, {"CTRL|1-9", "save a group"},
		{"SPACE", "to the truck"}, {"E", "leave"}};
	static const Hint ghost[] = {{"CLICK", "place"}, {"R", "turn"}, {"ESC", "put away"}};
	static const Hint mark[] = {{"CLICK", "put it down"}, {"SHIFT", "keep the tool"}, {"ESC", "drop it"}};
	static const Hint lance[] = {{"CLICK", "strike there"}, {"ESC", "drop it"}};
	static const Hint raze[] = {{"CLICK", "one of your buildings"}, {"ESC", "drop it"}};
	static const Hint group[] = {{"RIGHT CLICK", "move"}, {"CTRL", "attack move"}, {"SHIFT", "queue"}};
	say = "";
	switch (what)
	{
	case CARD_IDLE: h = idle; return 8;
	case CARD_GHOST: h = ghost; return 3;
	case CARD_MARK: h = mark, say = "Your whole side sees it as a dot."; return 3;
	case CARD_LANCE: h = lance, say = "Both sides see the ring before it hits. Not near your truck, and only where your side sees."; return 2;
	case CARD_RAZE: h = raze, say = "You confirm it before it falls."; return 2;
	case CARD_GROUP: h = group; return 3;
	}
	h = nullptr;
	return 0;
}

// a selected unit on the card
struct UnitCard
{
	char name[32] = {};
	const char* what = ""; // "moving"
};
struct Card
{
	int units = 0, group = 0; // selected units: the card shows them
	UnitCard unit[8];
	int shown = 0;
	int bots = 0;
};
inline const char* OrderWord(int o)
{
	return o == ORDER_MOVE ? "moving" : (o == ORDER_ATTACKMOVE ? "attack move" : (o == ORDER_ATTACK ? "attacking" : (o == 0 ? "no order" : "on orders")));
}

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}

	void Slab(const Rect& r, int a = cmdui::PANEL_A)
	{
		kit.SlabGlow((float)r.x, (float)r.y, (float)r.w, (float)r.h, 12, cmdui::PURPLE_DEEP, 50, 9);
		kit.Slab((float)r.x, (float)r.y, (float)r.w, (float)r.h, 12, cmdui::BG, a, &cmdui::EDGE, 230);
	}

	void Top(const Model& m, const Rect& r)
	{
		Slab(r);
		const State& s = m.st;
		const float x = r.x + ui.S(16), y = (float)r.y;
		ui.Text(x, y + ui.S(17), "COMMAND VIEW", cmdui::F_DISPLAY, 13, cmdui::PURPLE, 255, cmdui::AL_LEFT, 2, true);
		if (!s.have)
		{
			ui.Text(x, y + ui.S(52), "Waiting for the server", cmdui::F_BODY, 21, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
			return;
		}
		char t[64], g[24];
		if (s.resItem > 0)
		{
			snprintf(t, sizeof(t), "%s  %d%%", s.resName[0] ? s.resName : "Research", s.resPct);
			const float rx = (float)(r.x + r.w) - ui.S(14);
			ui.Text(rx, y + ui.S(17), t, cmdui::F_BODY, 18, cmdui::ORANGE, 255, cmdui::AL_RIGHT, 0, true, true, ui.S(230));
			ui.Icon("research", rx - fminf(ui.S(230), (float)ui.TextW(t, cmdui::F_BODY, 18)) - ui.S(24), y + ui.S(8), ui.S(18), cmdui::ORANGE);
		}
		// thousands apart, as the vitals write them
		const int v = s.credits < 0 ? -s.credits : s.credits;
		if (v >= 1000000)
			snprintf(g, sizeof(g), "%d,%03d,%03d", v / 1000000, v / 1000 % 1000, v % 1000);
		else if (v >= 1000)
			snprintf(g, sizeof(g), "%d,%03d", v / 1000, v % 1000);
		else
			snprintf(g, sizeof(g), "%d", v);
		snprintf(t, sizeof(t), "\xA2%s%s", s.credits < 0 ? "-" : "", g);
		const float my = y + ui.S(54);
		float e = (float)ui.Text(x, my, t, cmdui::F_MONO, 30, s.credits <= s.reserve ? cmdui::WARN : cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		snprintf(t, sizeof(t), "%+d/min", s.income);
		e = (float)ui.Text(e + ui.S(14), my, t, cmdui::F_MONO, 17, s.income > 0 ? cmdui::GOOD : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true) + ui.S(18);
		ui.Rect(e, my - ui.S(16), 1, ui.S(32), cmdui::LINE, 255);
		e += ui.S(14);
		auto part = [&](const char* icon, const char* text, cmdui::Rgb c) {
			ui.Icon(icon, e, my - ui.S(11), ui.S(22), cmdui::MUTED);
			e = (float)ui.Text(e + ui.S(27), my, text, cmdui::F_MONO, 19, c, 255, cmdui::AL_LEFT, 0, true) + ui.S(14);
		};
		snprintf(t, sizeof(t), "%d/%d", s.refineries, s.nodes);
		part("refinery", t, cmdui::TEXT);
		snprintf(t, sizeof(t), "%d", s.standing);
		part("hq", t, cmdui::TEXT);
		snprintf(t, sizeof(t), "%d/%d", s.frames, s.framesMax);
		part("build", t, s.framesMax > 0 && s.frames >= s.framesMax ? cmdui::WARN : cmdui::TEXT);
	}

	// lanceWord: its cooldown "2:14", "" when it is ready or not researched
	void Buttons(const Place& p, int hot, int active, bool canBuild, const char* lanceWord, bool lanceOn)
	{
		Slab(p.bar);
		for (int b = 0; b < BTN_COUNT; b++)
		{
			const Rect& r = p.l.buttons[b];
			const bool off = (!canBuild && (b == BTN_BUILD || b == BTN_RESEARCH || b == BTN_RAZE)) || (b == BTN_LANCE && !lanceOn);
			const bool on = b == active;
			const float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h;
			kit.Slab(x, y, w, h, 8, on ? cmdui::RAISED : cmdui::SURFACE, off ? 110 : 235, on ? &cmdui::ORANGE : (b == hot && !off ? &cmdui::PURPLE : &cmdui::LINE), 255);
			if (on)
				ui.Rect(x + ui.S(8), y, w - ui.S(8), fmaxf(2, ui.S(3)), cmdui::ORANGE, 255);
			const int mark = ButtonMark(b);
			const cmdui::Rgb ic = off ? cmdui::FAINT : (mark ? Col(h9st::MarkColour(mark)) : (on || b == BTN_BUILD || b == BTN_LANCE ? cmdui::ORANGE : cmdui::TEXT));
			ui.Icon(BtnIcon(b), x + ui.S(12), y + ui.S(12), ui.S(26), ic);
			const bool wait = b == BTN_LANCE && lanceWord && lanceWord[0];
			ui.Text(x + w - ui.S(11), y + ui.S(22), wait ? lanceWord : ButtonKey(b), cmdui::F_MONO, 15, wait ? cmdui::WARN : cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true);
			ui.Text(x + ui.S(12), y + h - ui.S(18), ButtonLabel(b), cmdui::F_DISPLAY, 14, off ? cmdui::FAINT : cmdui::TEXT, 255, cmdui::AL_LEFT, 1, true, false, w - ui.S(18));
		}
		if (hot >= 0 && hot < BTN_COUNT)
		{
			// what it does, over its button
			char lines[6][128];
			const float w = ui.S(380);
			const int n = kit.Wrap(BtnHelp(hot), cmdui::F_BODY_MED, 19, w - ui.S(28), lines, 6);
			const float h = ui.S(50) + n * ui.S(24) + ui.S(36);
			float x = p.l.buttons[hot].x - ui.S(20);
			if (x + w > ui.G().Width() - ui.S(8))
				x = ui.G().Width() - ui.S(8) - w;
			const char* const keys[2] = {ButtonKey(hot), hot == BTN_LEAVE ? "leave" : (hot == BTN_CLEAR ? "clear" : (ButtonMark(hot) || hot == BTN_LANCE || hot == BTN_RAZE ? "aim" : "open"))};
			kit.Tooltip(x, p.bar.y - h - ui.S(8), ButtonLabel(hot), BtnHelp(hot), keys, 1, 380);
		}
	}

	void MiniBack(const Place& p) { h9st::v2::Back(ui, p.frame); }
	void MiniFront(const Place& p) { h9st::v2::Front(ui, p.frame, p.l.mini.radius, 0, 0); }

	// The rows are written in capitals for the dot font: a sentence of small letters, a capital first and after a double space.
	static void Sentence(char* s)
	{
		bool cap = true;
		for (char* c = s; *c; c++)
		{
			const bool letter = *c >= 'A' && *c <= 'Z';
			const bool lone = (c == s || c[-1] == ' ') && (c[1] == 0 || c[1] == ' ' || c[1] == ',');
			if (letter && !cap && !lone)
				*c += 32;
			if (*c != ' ')
				cap = false;
			else if (c[1] == ' ')
				cap = true;
		}
	}

	// Key caps with what they do, as many to a line as fit; the y under them.
	float KeyLine(const Hint* h, int n, float x, float y, float end)
	{
		float px = x;
		for (int i = 0; i < n; i++)
		{
			char cap[4][16];
			int caps = 0;
			for (const char* s = h[i].keys; *s && caps < 4;)
			{
				const size_t l = strcspn(s, "|");
				snprintf(cap[caps++], sizeof(cap[0]), "%.*s", (int)l, s);
				s += l + (s[l] ? 1 : 0);
			}
			float w = ui.S(8) + ui.TextW(h[i].label, cmdui::F_BODY, 19);
			for (int c = 0; c < caps; c++)
				w += fmaxf(ui.S(24), ui.TextW(cap[c], cmdui::F_MONO, 14) + ui.S(12)) + ui.S(4);
			if (px > x && px + w > end)
				px = x, y += ui.S(32);
			for (int c = 0; c < caps; c++)
				px += kit.Keycap(px, y, cap[c], 24, cmdui::ST_NORMAL, 14) + ui.S(4);
			px = (float)ui.Text(px + ui.S(4), y + ui.S(12), h[i].label, cmdui::F_BODY, 19, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false) + ui.S(20);
		}
		return y + ui.S(32);
	}

	// The card at the bottom right: the picked units, or the rows of InfoFor (its first the title, in its colour).
	void Info(const Rect& r, const InfoRows& rows, const Card& c, int what = CARD_ROWS)
	{
		Slab(r);
		const Hint* hints = nullptr;
		const char* say = "";
		const float x = r.x + ui.S(18), end = (float)(r.x + r.w) - ui.S(18), y = (float)r.y;
		char t[96];
		if (c.units > 0)
		{
			if (c.group > 0)
				snprintf(t, sizeof(t), "GROUP %d", c.group);
			else
				snprintf(t, sizeof(t), "SELECTED");
			const int e = ui.Text(x, y + ui.S(26), t, cmdui::F_DISPLAY, 17, cmdui::TEXT, 255, cmdui::AL_LEFT, 1, true);
			snprintf(t, sizeof(t), "%d bot%s, %d soldier%s", c.bots, c.bots == 1 ? "" : "s", c.units - c.bots, c.units - c.bots == 1 ? "" : "s");
			ui.Text(e + ui.S(14), y + ui.S(26), t, cmdui::F_BODY, 21, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, true, end - e - ui.S(14));
			const int per = r.w > ui.S(440) ? 4 : 2;
			const float gap = ui.S(8), w = (end - x - gap * (per - 1)) / per, h = ui.S(42);
			for (int i = 0; i < c.shown && i < per * 2; i++)
			{
				const float ux = x + (i % per) * (w + gap), uy = y + ui.S(50) + (i / per) * (h + ui.S(6));
				const bool last = i == per * 2 - 1 && c.units > per * 2;
				kit.Slab(ux, uy, w, h, 6, cmdui::SURFACE, 220, &cmdui::LINE, 255);
				if (last)
				{
					snprintf(t, sizeof(t), "+ %d more", c.units - per * 2 + 1);
					ui.Text(ux + w / 2, uy + h / 2, t, cmdui::F_BODY, 19, cmdui::MUTED, 255, cmdui::AL_CENTRE, 0, true);
					break;
				}
				ui.Icon("soldier", ux + ui.S(7), uy + h / 2 - ui.S(10), ui.S(20), cmdui::GOOD);
				char fit[32];
				ui.Fit(fit, sizeof(fit), c.unit[i].name, cmdui::F_BODY_BOLD, 18, w - ui.S(38));
				ui.Text(ux + ui.S(32), uy + ui.S(14), fit, cmdui::F_BODY_BOLD, 18, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false);
				ui.Text(ux + ui.S(32), uy + ui.S(31), c.unit[i].what, cmdui::F_BODY, 15, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false, w - ui.S(38));
			}
			const int n = Hints(CARD_GROUP, hints, say);
			KeyLine(hints, n, x, y + r.h - ui.S(36), end);
			return;
		}
		float ly = y + ui.S(26);
		const int nh = Hints(what, hints, say);
		for (int i = 0; i < (nh ? (what == CARD_GHOST ? 3 : 1) : rows.n); i++)
		{
			if (!rows.rows[i][0])
				continue;
			if (i == 0)
			{
				ui.Text(x, ly, rows.rows[0], cmdui::F_DISPLAY, 16, Col(rows.colours[0]), 255, cmdui::AL_LEFT, 1.2f, true, true, end - x);
				ly += ui.S(34);
				continue;
			}
			snprintf(t, sizeof(t), "%s", rows.rows[i]);
			Sentence(t);
			ui.Text(x, ly, t, cmdui::F_BODY, 20, Col(rows.colours[i]), 255, cmdui::AL_LEFT, 0, true, false, end - x);
			ly += ui.S(26);
		}
		if (say[0])
		{
			char lines[3][128];
			const int n = kit.Wrap(say, cmdui::F_BODY, 20, end - x, lines, 3);
			for (int i = 0; i < n; i++, ly += ui.S(26))
				ui.Text(x, ly, lines[i], cmdui::F_BODY, 20, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		}
		if (nh)
			KeyLine(hints, nh, x, ly - ui.S(8), end);
	}

	// The ghost's box on the ground: its four corners on the screen, the name and price under it, the keys or the reason.
	void Ghost(const float s[4][2], const h9cmd::Ghost& g)
	{
		const bool ok = g.why == 0;
		const cmdui::Rgb c = ok ? cmdui::GOOD : cmdui::BAD;
		cmdui::Pt p[4];
		float cx = 0, bottom = s[0][1], area = 0;
		for (int i = 0; i < 4; i++)
		{
			p[i] = {s[i][0], s[i][1]};
			cx += s[i][0] / 4;
			bottom = fmaxf(bottom, s[i][1]);
		}
		for (int i = 0; i < 4; i++)
			area += p[i].x * p[(i + 1) % 4].y - p[(i + 1) % 4].x * p[i].y;
		if (area < 0) // the shapes are drawn clockwise on the screen
		{
			const cmdui::Pt q = p[1];
			p[1] = p[3], p[3] = q;
		}
		ui.Poly(p, 4, c, 50);
		ui.Outline(p, 4, fmaxf(2, ui.S(2)), c, 255);
		char t[96];
		snprintf(t, sizeof(t), "%s / \xA2%d", g.name[0] ? g.name : "?", g.cost);
		ui.Text(cx, bottom + ui.S(20), t, cmdui::F_BODY_BOLD, 21, c, 255, cmdui::AL_CENTRE, 0, true);
		ui.Text(cx, bottom + ui.S(44), ok ? "Click: place  -  R: turn  -  Right click: cancel" : (g.reason[0] ? g.reason : "Not here"), cmdui::F_BODY, 19,
			ok ? cmdui::TEXT : cmdui::BAD, 255, cmdui::AL_CENTRE, 0, true);
	}

	void CursorTag(int mx, int my, const char* text, cmdui::Rgb c)
	{
		if (!text || !text[0])
			return;
		const float w = ui.TextW(text, cmdui::F_BODY_BOLD, 19) + ui.S(18), h = ui.S(28), x = mx + ui.S(20), y = my + ui.S(14);
		kit.Slab(x, y, w, h, 6, cmdui::BG, 214, &c, 230);
		ui.Text(x + ui.S(9), y + h / 2, text, cmdui::F_BODY_BOLD, 19, c, 255, cmdui::AL_LEFT, 0, true);
	}

	void Selected(float sx, float sy)
	{
		ui.Arc(sx, sy, ui.S(34), 0, 360, fmaxf(2, ui.S(4)), cmdui::BG, 200);
		ui.Arc(sx, sy, ui.S(34), 0, 360, fmaxf(1.5f, ui.S(2)), cmdui::ORANGE, 255);
	}
	void SelBox(int x0, int y0, int x1, int y1)
	{
		const float ax = (float)(x0 < x1 ? x0 : x1), bx = (float)(x0 < x1 ? x1 : x0), ay = (float)(y0 < y1 ? y0 : y1), by = (float)(y0 < y1 ? y1 : y0), t = fmaxf(1, ui.S(1.5f));
		ui.Rect(ax, ay, bx - ax, by - ay, cmdui::GOOD, 26);
		ui.Rect(ax, ay, bx - ax, t, cmdui::GOOD, 230), ui.Rect(ax, by - t, bx - ax, t, cmdui::GOOD, 230);
		ui.Rect(ax, ay, t, by - ay, cmdui::GOOD, 230), ui.Rect(bx - t, ay, t, by - ay, cmdui::GOOD, 230);
	}
	void Unit(const AiUnit& u, float sx, float sy)
	{
		if (u.selected)
		{
			ui.Arc(sx, sy, ui.S(14), 0, 360, fmaxf(2, ui.S(4)), cmdui::BG, 180);
			ui.Arc(sx, sy, ui.S(14), 0, 360, fmaxf(1.5f, ui.S(2)), cmdui::GOOD, 255);
		}
		ui.Circle(sx, sy, ui.S(u.selected ? 4.0f : 3.5f), cmdui::GOOD, u.selected ? 255 : 150);
		if (u.group > 0)
		{
			char g[4];
			snprintf(g, sizeof(g), "%d", u.group);
			ui.Text(sx + ui.S(18), sy - ui.S(12), g, cmdui::F_MONO, 15, u.selected ? cmdui::GOOD : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		}
	}
	void HurtEdge(float alpha)
	{
		if (alpha <= 0)
			return;
		const float W = (float)ui.G().Width(), H = (float)ui.G().Height(), t = ui.S(40);
		const int a = (int)(190 * alpha);
		ui.Rect(0, 0, W, ui.S(5), cmdui::BAD, a), ui.Rect(0, H - ui.S(5), W, ui.S(5), cmdui::BAD, a);
		ui.Grad(0, 0, t, H, cmdui::BAD, a, cmdui::BAD, 0, true), ui.Grad(W - t, 0, t, H, cmdui::BAD, 0, cmdui::BAD, a, true);
	}

	// The menu of a click on a map: what to mark there. Its boxes are the menu's own (h9fx::MenuItemAt answers the clicks).
	void Marks(const h9fx::MarkMenu& m)
	{
		if (!m.open)
			return;
		const float x = (float)m.x, y = (float)m.y, w = (float)m.w, h = (float)m.H();
		kit.SlabGlow(x, y, w, h, 8, cmdui::PURPLE_DEEP, 70, 9);
		kit.Slab(x, y, w, h, 8, cmdui::VOIDC, 244, &cmdui::EDGE, 255);
		ui.Rect(x + ui.S(8), y, w - ui.S(8), fmaxf(2, ui.S(2)), cmdui::ORANGE, 255);
		ui.Text(x + ui.S(12), y + m.headH / 2.0f, "MARK HERE", cmdui::F_DISPLAY, 13, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.4f, true, false, w - ui.S(20));
		for (int i = 0; i < m.n; i++)
		{
			const float ry = y + m.headH + i * m.rowH, mid = ry + m.rowH / 2.0f;
			const bool on = m.enabled[i], hot = i == m.hover && on;
			if (hot)
				kit.Slab(x + 2, ry, w - 4, (float)m.rowH, 5, cmdui::RAISED, 250, &cmdui::ORANGE_DIM, 255);
			const cmdui::Rgb c = on ? Col(h9fx::MenuColour(m.items[i])) : cmdui::FAINT;
			ui.Circle(x + ui.S(16), mid, ui.S(5), c, 255);
			float nw = 0;
			if (m.note[i][0])
			{
				nw = ui.TextW(m.note[i], cmdui::F_MONO, 14) + ui.S(16);
				ui.Text(x + w - ui.S(10), mid, m.note[i], cmdui::F_MONO, 14, cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true);
			}
			char t[48];
			snprintf(t, sizeof(t), "%s", h9fx::MenuLabel(m.items[i]));
			Sentence(t);
			ui.Text(x + ui.S(30), mid, t, cmdui::F_BODY_BOLD, 19, on ? cmdui::TEXT : cmdui::FAINT, 255, cmdui::AL_LEFT, 0, true, false, w - nw - ui.S(36));
		}
	}
};
} // namespace v2
} // namespace h9cmd
