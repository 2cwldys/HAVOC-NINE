// ---- H9 Strategy: the commander's top-down view, drawn --------------------------------------------------------------------------------
// The view's HUD (docs\STRATEGY.txt 15.7) over h9_strategy_draw.h's Painter, so the game (h9_commander_view.cpp) and the previews
// (tests\commander_test.cpp) draw the same pixels: the strip at the top, the minimap (the radar's own drawing, north up, with the camera's
// patch of ground outlined), the buttons with their keys, the info box, the ghost's footprint in its verdict's colour, the marks as dots,
// and the word beside the cursor. Letters are the dot font (h9_racehud_draw.h); the panels are H9's colours, which the game moves to the
// player's own (h9_theme.h), and the sides' and the marks' colours, which stay.
//
// No engine here.
#pragma once

#include <ctype.h>
#include <stdarg.h>

#include "h9_commander_calc.h"
#include "h9_strategy_draw.h"

namespace h9cmd
{
using h9st::Painter;
using h9st::Rgb;

const Rgb OK_GREEN = {70, 235, 110};  // a ghost that may stand
const Rgb BAD_RED = {245, 70, 60};    // one that may not
const Rgb WARN = {240, 176, 48};      // amber: a frame, the reserve, a tool in hand
const int PANEL_ALPHA = 190;

struct Hud
{
	Painter& pt;
	const Layout& l;
	explicit Hud(Painter& p, const Layout& lay) : pt(p), l(lay) {}

	// Text from its left end, its middle at y.
	int TextL(int x, int y, const char* s, int scale, const Rgb& c, int a = 255)
	{
		const int w = racehud::TextW(s, scale);
		pt.Text(x + w / 2, y, s, scale, c, a);
		return x + w;
	}

	// A string cut to what fits in maxW pixels at scale (into out).
	static const char* Fit(const char* in, int maxW, int scale, char* out, int room)
	{
		int n = 0;
		for (; in[n] && n < room - 1; n++)
		{
			if ((n + 1) * 6 * scale - scale > maxW)
				break;
			out[n] = in[n];
		}
		out[n] = 0;
		return out;
	}

	void Panel(const Rect& r, int a = PANEL_ALPHA)
	{
		pt.Fill(r.x, r.y, r.w, r.h, pt.look.dark, a);
		pt.Fill(r.x, r.y, r.w, 1, pt.look.rail, 200);
		pt.Fill(r.x, r.y + r.h - 1, r.w, 1, pt.look.rail, 200);
		pt.Fill(r.x, r.y, 1, r.h, pt.look.rail, 200);
		pt.Fill(r.x + r.w - 1, r.y, 1, r.h, pt.look.rail, 200);
	}

	// The strip at the top: credits (amber when within the reserve), income a minute, refineries, buildings and frames, research, the
	// zones in their holders' colours, and on its second line what the view is.
	void Top(const Model& m, const h9st::Model& radar)
	{
		const int s = l.scale, pad = 4 * s;
		pt.clipR = 0;
		pt.Fill(l.top.x, l.top.y, l.top.w, l.top.h, pt.look.dark, PANEL_ALPHA);
		pt.Fill(l.top.x, l.top.y + l.top.h - s, l.top.w, s, pt.look.rail, 220);
		const int y1 = pad + 7 * s / 2, y2 = y1 + 7 * s + pad;
		char text[6][64];
		Rgb col[6];
		int n = 0;
		const State& st = m.st;
		if (!st.have)
		{
			snprintf(text[n], sizeof(text[n]), "WAITING FOR THE SERVER");
			col[n++] = pt.look.det;
		}
		else
		{
			snprintf(text[n], sizeof(text[n]), "%d CR", st.credits);
			col[n++] = st.credits <= st.reserve ? WARN : pt.look.text;
			snprintf(text[n], sizeof(text[n]), "%+d/MIN", st.income);
			col[n++] = st.income > 0 ? OK_GREEN : pt.look.det;
			snprintf(text[n], sizeof(text[n]), "REFINERIES %d/%d", st.refineries, st.nodes);
			col[n++] = pt.look.text;
			snprintf(text[n], sizeof(text[n]), "BUILDINGS %d", st.standing);
			col[n++] = pt.look.text;
			snprintf(text[n], sizeof(text[n]), "FRAMES %d/%d", st.frames, st.framesMax);
			col[n++] = st.frames >= st.framesMax && st.framesMax > 0 ? WARN : pt.look.det;
			if (st.resItem > 0)
				snprintf(text[n], sizeof(text[n]), "RESEARCH %s %d%%", st.resName[0] ? st.resName : "?", st.resPct);
			else
				snprintf(text[n], sizeof(text[n]), "RESEARCH --");
			col[n++] = st.resItem > 0 ? pt.look.lit : pt.look.det;
		}
		// as many as fit, in that order
		int x = pad * 2;
		for (int i = 0; i < n; i++)
		{
			if (x + racehud::TextW(text[i], s) > l.top.w - pad * 2)
				break;
			x = TextL(x, y1, text[i], s, col[i]) + (i == 0 ? 4 : 8) * s;
		}
		// the zones: letters in the holders' colours, amber while being taken; the count held after them
		int zx = l.top.w - pad * 2;
		char held[24];
		if (st.have)
		{
			snprintf(held, sizeof(held), "ZONES %d/%d", st.zonesHeld, st.zones);
			zx -= racehud::TextW(held, s);
			TextL(zx, y2, held, s, pt.look.text);
			zx -= 6 * s;
		}
		for (int i = h9st::MAX_ZONES; i >= 1; i--)
		{
			const h9st::Zone& z = radar.zones[i];
			if (!z.have)
				continue;
			const bool taking = z.taker != 0 && z.taker != z.owner;
			char letter[2] = {z.letter, 0};
			zx -= 6 * s;
			pt.Text(zx + 5 * s / 2, y2, letter, s, taking ? h9st::AMBER : h9st::SideColour(z.owner), 255);
		}
		char view[96];
		char who[32]; // the side's name as the server's cvars have it (tsm_team1_name_h9...), in capitals
		snprintf(who, sizeof(who), "%s", h9st::SideName(radar, m.side));
		for (char* c = who; *c; c++)
			*c = (char)toupper((unsigned char)*c);
		snprintf(view, sizeof(view), "COMMAND VIEW  %s%s", who,
			(m.flags & VIEW_GOD) ? "" : "  -  YOUR BODY STANDS AT THE TRUCK");
		if (pad * 2 + racehud::TextW(view, s) > zx - 4 * s)
			snprintf(view, sizeof(view), "COMMAND VIEW");
		if (pad * 2 + racehud::TextW(view, s) <= zx - 4 * s)
			TextL(pad * 2, y2, view, s, pt.look.det);
	}

	// The minimap: the radar's drawing for the whole field, and the camera's patch of ground (quad: four ground points) outlined on it.
	void Minimap(const h9st::Model& radar, const h9st::View& v, const float quad[4][2], float now)
	{
		pt.clipR = 0;
		pt.Radar(radar, v, l.mini, now);
		pt.clipX = l.mini.cx;
		pt.clipY = l.mini.cy;
		pt.clipR = l.mini.radius;
		float px[4], py[4];
		for (int i = 0; i < 4; i++)
		{
			h9st::ToRadar(v, l.mini, quad[i][0], quad[i][1], px[i], py[i]);
		}
		for (int i = 0; i < 4; i++)
		{
			const int j = (i + 1) % 4;
			pt.Line(px[i], py[i], px[j], py[j], (float)l.scale, h9st::SELF, 230);
		}
		pt.clipR = 0;
	}

	// The buttons along the bottom: the label over its key; lit while it is the tool in hand (active) or under the cursor (hot); greyed
	// when it cannot work (no st_build: build, research and raze).
	// lanceKey: what the LANCE button says under its name ("[L]", or its cooldown "2:14"; null: "[L]"); lanceOn: it can be used now.
	void Buttons(int hot, int active, bool canBuild, const char* lanceKey = nullptr, bool lanceOn = false)
	{
		const int s = l.scale;
		pt.clipR = 0;
		// one size for every label: the largest the longest fits in
		int sc = s;
		for (int b = 0; b < BTN_COUNT; b++)
			while (sc > 1 && racehud::TextW(ButtonLabel(b), sc) > l.buttons[b].w - 4)
				sc--;
		for (int b = 0; b < BTN_COUNT; b++)
		{
			const Rect& r = l.buttons[b];
			const bool off = (!canBuild && (b == BTN_BUILD || b == BTN_RESEARCH || b == BTN_RAZE)) || (b == BTN_LANCE && !lanceOn);
			const int mark = ButtonMark(b);
			Panel(r, b == active ? 235 : PANEL_ALPHA);
			if (b == active)
				pt.Fill(r.x + 1, r.y + 1, r.w - 2, r.h - 2, pt.look.rail, 120);
			else if (b == hot && !off)
				pt.Fill(r.x + 1, r.y + 1, r.w - 2, r.h - 2, pt.look.rail, 60);
			const Rgb lanceRed = {255, 32, 24}; // the Lance's red (h9_stfx_calc.h RING_RED)
			const Rgb col = off ? pt.look.det : (mark ? h9st::MarkColour(mark) : (b == BTN_LANCE ? lanceRed : pt.look.text));
			char cut[16];
			const char* label = Fit(ButtonLabel(b), r.w - 4, sc, cut, sizeof(cut));
			pt.Text(r.x + r.w / 2, r.y + r.h / 3, label, sc, col, off ? 120 : 255);
			char key[12];
			if (b == BTN_LANCE && lanceKey && lanceKey[0])
				snprintf(key, sizeof(key), "%s", lanceKey);
			else
				snprintf(key, sizeof(key), "[%s]", ButtonKey(b));
			pt.Text(r.x + r.w / 2, r.y + r.h * 3 / 4, key, sc > 1 ? sc - 1 : 1, pt.look.det, off ? 120 : 230);
		}
	}

	// The info box: up to six lines, the first the title.
	void Info(const char* const* lines, const Rgb* colours, int n)
	{
		const int s = l.scale, pad = 4 * s;
		pt.clipR = 0;
		Panel(l.info);
		int y = l.info.y + pad + 7 * s / 2;
		for (int i = 0; i < n && i < 6; i++)
		{
			if (!lines[i] || !lines[i][0])
				continue;
			int sc = i == 0 ? s : (s > 1 ? s - 1 : 1);
			while (sc > 1 && racehud::TextW(lines[i], sc) > l.info.w - 2 * pad)
				sc--;
			char cut[64];
			TextL(l.info.x + pad, y, Fit(lines[i], l.info.w - 2 * pad, sc, cut, sizeof(cut)), sc, colours ? colours[i] : pt.look.text);
			y += 7 * sc + pad;
			if (y > l.info.y + l.info.h - pad)
				break;
		}
	}

	// The ghost's footprint where the screen has its corners: filled faintly and edged in its verdict's colour.
	void Footprint(const float scr[4][2], bool ok, float alpha = 1.0f)
	{
		const Rgb c = ok ? OK_GREEN : BAD_RED;
		const int a = (int)(255 * alpha);
		pt.clipR = 0;
		pt.Tri(scr[0][0], scr[0][1], scr[1][0], scr[1][1], scr[2][0], scr[2][1], c, a * 70 / 255);
		pt.Tri(scr[0][0], scr[0][1], scr[2][0], scr[2][1], scr[3][0], scr[3][1], c, a * 70 / 255);
		for (int i = 0; i < 4; i++)
		{
			const int j = (i + 1) % 4;
			pt.Line(scr[i][0], scr[i][1], scr[j][0], scr[j][1], (float)l.scale + 1, pt.look.dark, a * 3 / 4);
			pt.Line(scr[i][0], scr[i][1], scr[j][0], scr[j][1], (float)l.scale, c, a);
		}
	}

	// A word beside the cursor (the tool in hand, the ghost's verdict).
	void CursorTag(int mx, int my, const char* text, const Rgb& c)
	{
		if (!text || !text[0])
			return;
		const int s = l.scale > 1 ? l.scale - 1 : 1;
		const int w = racehud::TextW(text, s), x = mx + 14 * l.scale, y = my + 10 * l.scale;
		pt.clipR = 0;
		pt.Fill(x - 3 * s, y - 6 * s, w + 6 * s, 12 * s, pt.look.dark, 170);
		TextL(x, y, text, s, c);
	}

	// A selection ring round a building (its screen place and size).
	void Selected(float sx, float sy, float r)
	{
		pt.clipR = 0;
		pt.Ring(sx, sy, r + (float)l.scale + 1, (float)l.scale + 2, pt.look.dark, 200);
		pt.Ring(sx, sy, r, (float)l.scale, h9st::SELF, 255);
	}

	// The box being drawn to select units.
	void SelBox(int x0, int y0, int x1, int y1)
	{
		const int ax = x0 < x1 ? x0 : x1, bx = x0 < x1 ? x1 : x0, ay = y0 < y1 ? y0 : y1, by = y0 < y1 ? y1 : y0;
		pt.clipR = 0;
		pt.Fill(ax, ay, bx - ax, by - ay, OK_GREEN, 30);
		pt.Fill(ax, ay, bx - ax, 1, OK_GREEN, 230);
		pt.Fill(ax, by, bx - ax, 1, OK_GREEN, 230);
		pt.Fill(ax, ay, 1, by - ay, OK_GREEN, 230);
		pt.Fill(bx, ay, 1, by - ay + 1, OK_GREEN, 230);
	}

	// An AI unit of the side where the screen has it: a green ring when selected (its group's number beside it), else a faint dot.
	void AiDot(const AiUnit& u, float sx, float sy)
	{
		pt.clipR = 0;
		const float r = 7.0f * l.scale;
		if (u.selected)
		{
			pt.Ring(sx, sy, r + 1, 3.0f, pt.look.dark, 180);
			pt.Ring(sx, sy, r, 2.0f, OK_GREEN, 255);
		}
		else
			pt.Disc(sx, sy, 2.0f * l.scale, OK_GREEN, 110);
		if (u.group > 0)
		{
			char g[4];
			snprintf(g, sizeof(g), "%d", u.group);
			pt.Text(RoundI(sx + r + 3 * l.scale), RoundI(sy - r), g, l.scale > 1 ? l.scale - 1 : 1, u.selected ? OK_GREEN : pt.look.det, 230);
		}
	}

	// The selected units on the minimap.
	void MinimapUnits(const Units& units, const h9st::View& v)
	{
		pt.clipX = l.mini.cx;
		pt.clipY = l.mini.cy;
		pt.clipR = l.mini.radius;
		for (int i = 0; i < units.n; i++)
		{
			if (!units.units[i].selected)
				continue;
			float px, py;
			h9st::ToRadar(v, l.mini, units.units[i].x, units.units[i].y, px, py);
			pt.Square(px, py, (float)l.scale + 1, OK_GREEN, 255);
		}
		pt.clipR = 0;
	}

	// The red edge while his body at the truck is hurt (the sheet does not make the seat a closed one: he can be shot).
	void HurtEdge(float alpha)
	{
		if (alpha <= 0.0f)
			return;
		const int a = (int)(200 * alpha), t = 6 * l.scale;
		pt.clipR = 0;
		pt.Fill(0, 0, pt.W, t, BAD_RED, a);
		pt.Fill(0, pt.H - t, pt.W, t, BAD_RED, a);
		pt.Fill(0, t, t, pt.H - 2 * t, BAD_RED, a);
		pt.Fill(pt.W - t, t, t, pt.H - 2 * t, BAD_RED, a);
	}
};

// The info box's lines for what is in hand or selected. Writes into rows (6 of 64), returns the count; colours set to match.
struct InfoRows
{
	char rows[6][64];
	Rgb colours[6];
	const char* ptrs[6];
	int n;
};

inline void InfoAdd(InfoRows& r, const Rgb& c, const char* fmt, ...)
{
	if (r.n >= 6)
		return;
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(r.rows[r.n], sizeof(r.rows[r.n]), fmt, ap);
	va_end(ap);
	for (char* p = r.rows[r.n]; *p; p++)
		if (*p >= 'a' && *p <= 'z')
			*p = (char)(*p - 'a' + 'A');
	r.colours[r.n] = c;
	r.ptrs[r.n] = r.rows[r.n];
	r.n++;
}

// tool, markKind: the tool in hand; ghost: the server's ghost; units: the side's AI (the selected ones); sel: the selected building of
// the radar's feed (-1 none).
inline InfoRows InfoFor(const Model& m, const h9st::Model& radar, const Units& units, int tool, int markKind, int sel, const Rgb& text, const Rgb& det)
{
	InfoRows r;
	memset(&r, 0, sizeof(r));
	if (m.ghost.kind)
	{
		const bool ok = m.ghost.why == 0;
		InfoAdd(r, text, "PLACE: %s", m.ghost.name[0] ? m.ghost.name : "?");
		InfoAdd(r, det, "%d CREDITS", m.ghost.cost);
		InfoAdd(r, ok ? OK_GREEN : BAD_RED, "%s", m.ghost.reason[0] ? m.ghost.reason : (ok ? "It can stand here." : "Not here."));
		InfoAdd(r, det, "CLICK PLACES IT  RIGHT CLICK OR ESC CANCELS");
		InfoAdd(r, det, ", AND . TURN IT");
		return r;
	}
	if (tool == TOOL_MARK)
	{
		InfoAdd(r, h9st::MarkColour(markKind), "%s MARK", MarkName(markKind));
		InfoAdd(r, det, "CLICK THE GROUND TO PUT IT DOWN");
		InfoAdd(r, det, "SHIFT KEEPS THE TOOL  RIGHT CLICK DROPS IT");
		InfoAdd(r, det, "YOUR SIDE SEES IT AS A DOT");
		return r;
	}
	if (tool == TOOL_LANCE)
	{
		const Rgb red = {255, 32, 24}; // the Lance's red
		InfoAdd(r, red, "ORBITAL LANCE");
		InfoAdd(r, det, "CLICK THE GROUND OR THE MINIMAP TO STRIKE");
		InfoAdd(r, det, "BOTH SIDES SEE THE RING BEFORE IT HITS");
		InfoAdd(r, det, "NOT NEAR YOUR TRUCK, ONLY WHERE YOU SEE");
		InfoAdd(r, det, "RIGHT CLICK OR ESC DROPS IT");
		return r;
	}
	if (tool == TOOL_RAZE)
	{
		InfoAdd(r, WARN, "RAZE");
		InfoAdd(r, det, "CLICK ONE OF YOUR BUILDINGS");
		InfoAdd(r, det, "YOU CONFIRM IT IN THE MENU");
		return r;
	}
	const int picked = SelectedCount(units);
	if (picked > 0)
	{
		int bots = 0;
		for (int i = 0; i < units.n; i++)
			bots += units.units[i].selected && units.units[i].kind == AI_BOT ? 1 : 0;
		InfoAdd(r, OK_GREEN, "%d UNIT%s SELECTED", picked, picked == 1 ? "" : "S");
		InfoAdd(r, det, "%d BOTS, %d SOLDIERS%s", bots, picked - bots, units.group > 0 ? "" : "");
		if (units.group > 0)
			InfoAdd(r, det, "GROUP %d", units.group);
		InfoAdd(r, det, "RIGHT CLICK: MOVE  CTRL: ATTACK-MOVE");
		InfoAdd(r, det, "ENEMY BUILDING: ATTACK  SHIFT: QUEUE");
		InfoAdd(r, det, "CTRL+1-9 SAVES A GROUP, 1-9 PICKS IT");
		return r;
	}
	if (sel >= 0 && sel < radar.nBuildings)
	{
		const h9st::Building& b = radar.buildings[sel];
		InfoAdd(r, h9st::SideColour(b.side), "%s", BuildingName(b.kind));
		InfoAdd(r, det, "%s%s", b.side == radar.side ? "YOURS" : "ENEMY", (b.flags & h9st::BLD_FRAME) ? ", A FRAME" : "");
		InfoAdd(r, det, "AT %d %d", (int)b.x, (int)b.y);
		return r;
	}
	InfoAdd(r, text, "NOTHING SELECTED");
	InfoAdd(r, det, "WASD OR THE EDGES PAN  WHEEL ZOOMS");
	InfoAdd(r, det, "CLICK OR DRAG A BOX: SELECT THE AI");
	InfoAdd(r, det, "B BUILD  R RESEARCH  X RAZE");
	InfoAdd(r, det, "Q F V C MARKS  L LANCE  E LEAVES");
	return r;
}
} // namespace h9cmd
