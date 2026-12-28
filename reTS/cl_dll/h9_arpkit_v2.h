// ---- H9 Command UI: the pieces of the Roleplay and Adventure windows -----------------------------------------------------------------------
// What Apollo RP's and msscript's windows are built from in the new look (cl_h9_arp_ui 1), over h9_cmdui_kit.h's Kit: a window's head with its
// title buttons ("^" rolls it up and turns to a "V", "_" minimizes it to a tab, "X" closes it, as h9_minimize.h has them), the row of figures
// under the head, the foot with its keys, an item's cell, a popup's frame, tabs, and the box with "-" and "+". Sizes are at the 1080p reference;
// x, y, w, h are pixels of the screen. Pure, as h9_cmdui.h: the engine part and the tests draw with the same.
#pragma once

#include "h9_cmdui_kit.h"

#include <ctype.h>

namespace arpkit
{
using namespace cmdui;

const float HEAD_H = 60; // a window's head: the whole of a window that is rolled up
const float READ_H = 72; // the figures under it
const float FOOT_H = 46; // the keys at the bottom

// An item's picture: a frame of a sprite file, or two letters where there is none
struct ItemPic
{
	const char* file;
	int frame;
	char mono[3];
	ItemPic() : file(nullptr), frame(-1) { mono[0] = 0; }
};

// How an item's cell is drawn
struct CellLook
{
	const char* name = nullptr; // null: an empty cell
	int n = 1;
	ItemPic pic;
	int state = ST_NORMAL;       // ST_HOT: under the cursor, ST_SEL: chosen
	const char* mark = nullptr;  // the word in its corner: WIELDED, WORN, HELD ...
	Rgb markCol = GOOD;
	bool dim = false;            // held elsewhere, or not to be had
	const Rgb* tier = nullptr;   // a rolled item's tier: its frame and a breath behind the picture
	const char* price = nullptr;
	Rgb priceCol = WARN;
	float picPx = 64;
	int lines = 2;               // of its name
	int attach = 0;              // what is mounted on a gun, a bit each
};

// One figure of the row under a window's head
struct Read
{
	const char* cap = "";
	char val[48] = "";
	char sub[32] = "";           // small, after it
	Rgb valCol = TEXT, subCol = MUTED;
	float bar = -1;              // 0 to 1: a bar after it
	float notch = -1;            // a mark on the bar
	Rgb barCol = GOOD;
	int keep = 0;                // the least goes first where there is no room
};

struct ArpKit : Kit
{
	explicit ArpKit(Ui& u) : Kit(u) {}

	// a size of text that can still be read on a small screen: px at the reference, never under least pixels
	float P(float px, float least = 11) const { return px * ui.Scale() < least ? least / ui.Scale() : px; }
	int Word(float x, float y, const char* s, int face, float px, Rgb c, int align = AL_LEFT, float track = 0, float maxW = 0, bool halo = false)
	{
		if (maxW > 0)
		{
			char fit[256];
			ui.Fit(fit, sizeof(fit), s, face, px, maxW, track);
			return ui.Text(x, y, fit, face, px, c, 255, align, track, true, halo);
		}
		return ui.Text(x, y, s, face, px, c, 255, align, track, true, halo);
	}

	// ---- a window's head
	enum
	{
		TB_CLOSE,
		TB_MIN,
		TB_ROLL,
		TB_UNROLL
	};
	void TitleBtn(float x, float y, float w, float h, int kind, bool hot)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, 5, 5);
		ui.Poly(p, n, hot ? RAISED : SURFACE, 235);
		ui.Outline(p, n, ui.Hair(), hot ? PURPLE : EDGE, 255);
		const Rgb c = hot ? TEXT : MUTED;
		const float mx = x + w / 2, my = y + h / 2, q = h * 0.2f, t = fmaxf(1.5f, ui.S(2));
		if (kind == TB_CLOSE)
		{
			ui.Line(mx - q, my - q, mx + q, my + q, t, c, 255);
			ui.Line(mx + q, my - q, mx - q, my + q, t, c, 255);
		}
		else if (kind == TB_MIN)
			ui.Rect(floorf(mx - q - 1), floorf(my + q - 1), 2 * q + 2, fmaxf(2, ui.S(2)), c, 255);
		else
		{
			const float d = q * 0.55f * (kind == TB_ROLL ? 1 : -1);
			const Pt v[3] = {{mx - q - 1, my + d}, {mx, my - d}, {mx + q + 1, my + d}};
			ui.Stroke(v, 3, t, c, 255);
		}
	}
	// The ground of the head, the two chevrons and the title (none: the caller has something in its place); returns where what follows can begin
	float Head(float x, float y, float w, const char* title, bool rolled, float right)
	{
		const float H = ui.S(HEAD_H);
		ui.Grad(x + ui.S(18), y + 1, w - ui.S(19), H - 1, RAISED, ui.Ground(200), BG, 0);
		for (int i = 0; i < 2; i++)
		{
			const float ox = x + ui.S(24.0f + i * 9);
			const Pt v[3] = {{ox, y + ui.S(18)}, {ox + ui.S(9), y + ui.S(30)}, {ox, y + ui.S(42)}};
			ui.Stroke(v, 3, ui.S(3), ORANGE, 255);
		}
		float e = x + ui.S(62);
		if (title && *title)
		{
			char fit[96];
			ui.Fit(fit, sizeof(fit), title, F_DISPLAY, 24, right - e, 3);
			e = (float)ui.Text(e, y + ui.S(30), fit, F_DISPLAY, 24, TEXT, 255, AL_LEFT, 3, true, true);
		}
		if (!rolled)
			ui.Rect(x + 1, y + H, w - 2, 1, LINE, 255);
		return e;
	}
	// A name on a coloured plate after the title; returns its right end, x when there is no room for it
	float Chip(float x, float y, const char* s, Rgb c, float right)
	{
		if (!s || !*s || right - x < ui.S(70))
			return x;
		char fit[96];
		ui.Fit(fit, sizeof(fit), s, F_BODY_BOLD, 21, right - x - ui.S(30));
		if (strlen(fit) < 5 && strcmp(fit, s))
			return x;
		const float w = ui.TextW(fit, F_BODY_BOLD, 21) + ui.S(30), cy = y + ui.S(15), h = ui.S(30);
		Pt p[8];
		const int n = Shape(p, x, cy, w, h, 6, 6);
		ui.Poly(p, n, c, 40);
		ui.Outline(p, n, ui.Hair(), c, 200);
		ui.Rect(x + 1, cy + ui.S(6), ui.S(3), h - ui.S(7), c, 255);
		ui.Text(x + ui.S(16), y + ui.S(30), fit, F_BODY_BOLD, 21, TEXT, 255, AL_LEFT, 0, true, true);
		return x + w;
	}

	// ---- the row of figures; what the width does not hold goes: the bars first, then the figures that are least
	float ReadW(const Read& r, float barW)
	{
		float w = (float)ui.TextW(r.val, F_MONO, 28);
		if (r.sub[0])
			w += ui.S(10) + ui.TextW(r.sub, F_MONO, P(17));
		if (r.bar >= 0 && barW > 0)
			w += ui.S(14) + ui.S(barW);
		return fmaxf(w, (float)ui.TextW(r.cap, F_DISPLAY, P(12, 9), 2));
	}
	void Reads(float x, float y, float right, const Read* list, int n)
	{
		const float bars[4] = {170, 100, 60, 0};
		bool on[12] = {};
		int left = 0;
		for (int i = 0; i < n && i < 12; i++)
			on[i] = true, left++;
		float barW = 170, gap = 24;
		for (int step = 0;;)
		{
			float w = 0;
			for (int i = 0; i < n && i < 12; i++)
				if (on[i])
					w += ReadW(list[i], barW) + ui.S(gap) * 2;
			if (w - ui.S(gap) * 2 <= right - x || left <= 1)
				break;
			if (step < 6)
			{
				step++;
				barW = bars[step < 3 ? step : 2], gap = step < 3 ? 24.0f : (step < 5 ? 16.0f : 10.0f);
				if (step == 6)
					barW = 0;
				continue;
			}
			int least = -1;
			for (int i = 0; i < n && i < 12; i++)
				if (on[i] && (least < 0 || list[i].keep < list[least].keep))
					least = i;
			on[least] = false;
			left--;
		}
		bool first = true;
		for (int i = 0; i < n && i < 12; i++)
		{
			if (!on[i])
				continue;
			const Read& r = list[i];
			if (!first)
				ui.Rect(floorf(x - ui.S(gap)), y + ui.S(14), 1, ui.S(READ_H - 28), LINE, 255);
			first = false;
			ui.Text(x, y + ui.S(18), r.cap, F_DISPLAY, P(12, 9), MUTED, 255, AL_LEFT, 2, true, false);
			float e = (float)ui.Text(x, y + ui.S(46), r.val, F_MONO, 28, r.valCol, 255, AL_LEFT, 0, true, true);
			if (r.sub[0])
				e = (float)ui.Text(e + ui.S(10), y + ui.S(49), r.sub, F_MONO, P(17), r.subCol, 255, AL_LEFT, 0, true, true);
			if (r.bar >= 0 && barW > 0)
			{
				const float bx = e + ui.S(14), bw = ui.S(barW), cy = y + ui.S(46);
				SegBar(bx, floorf(cy - ui.S(5)), bw, ui.S(10), r.bar, r.barCol, LINE, 6, 2);
				if (r.notch >= 0)
					ui.Rect(floorf(bx + bw * r.notch), floorf(cy - ui.S(10)), fmaxf(2, ui.S(2)), ui.S(20), WARN, 255);
			}
			x += ReadW(r, barW) + ui.S(gap) * 2;
		}
	}

	// ---- the foot: keys and what each does, "KEY|words" one after another; what has no room goes from the last but one on
	void Foot(float x, float y, float w, float h, float right, const char* const* hints, int n)
	{
		(void)h;
		ui.Rect(x + 1, y, w - 2, 1, LINE, 255);
		const float kp = P(15), wp = P(20);
		char key[8][32];
		const char* word[8];
		float ww[8];
		bool on[8];
		n = n > 8 ? 8 : n;
		float all = 0;
		for (int i = 0; i < n; i++)
		{
			const char* bar = strchr(hints[i], '|');
			snprintf(key[i], sizeof(key[i]), "%.*s", bar ? (int)(bar - hints[i]) : 0, hints[i]);
			word[i] = bar ? bar + 1 : hints[i];
			ww[i] = fmaxf(ui.S(26), ui.TextW(key[i], F_MONO, kp) + ui.S(12)) + ui.S(8) + ui.TextW(word[i], F_BODY, wp) + ui.S(22);
			on[i] = true;
			all += ww[i];
		}
		for (int i = n - 2; i >= 0 && all - ui.S(22) > right - x - ui.S(22); i--)
			on[i] = false, all -= ww[i];
		float kx = x + ui.S(22);
		for (int i = 0; i < n; i++)
		{
			if (!on[i])
				continue;
			const float kw = Keycap(kx, y + ui.S(11), key[i], 26, ST_NORMAL, kp);
			ui.Text(kx + kw + ui.S(8), y + ui.S(24), word[i], F_BODY, wp, MUTED, 255, AL_LEFT, 0, true, true);
			kx += ww[i];
		}
	}

	// ---- an item's picture, centred on a point, at px of the reference
	void Item(const ItemPic& p, float cx, float cy, float px, int a = 255)
	{
		int side = ui.Si(px);
		side = side > 128 ? 128 : (side < 4 ? 4 : side);
		if (p.file && p.frame >= 0 && ui.SpriteFrame(p.file, p.frame, floorf(cx - side / 2.0f + 0.5f), floorf(cy - side / 2.0f + 0.5f), side, a))
			return;
		ui.Text(cx, cy, p.mono, F_DISPLAY, px * 0.42f, MUTED, a, AL_CENTRE, 0, true, false);
	}

	// ---- an item's cell
	void Cell(float x, float y, float w, float h, const CellLook& c)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, 8, 8);
		if (!c.name)
		{
			ui.Poly(p, n, VOIDC, 110);
			ui.Outline(p, n, ui.Hair(), c.state == ST_HOT ? PURPLE : LINE, c.state == ST_HOT ? 200 : 170);
			return;
		}
		if (c.state == ST_SEL)
		{
			ui.Glow(p, n, ORANGE, 70, ui.S(6));
			ui.Poly(p, n, RAISED, 245);
			ui.Grad(x + 1, y + ui.S(8), w - 2, h / 2, ORANGE, 46, ORANGE, 0);
		}
		else
			ui.Poly(p, n, c.state == ST_HOT ? RAISED : SURFACE, c.state == ST_HOT ? 235 : 215);
		if (c.tier)
		{
			ui.G().Exact(true);
			ui.Poly(p, n, *c.tier, 34);
			ui.Outline(p, n, fmaxf(ui.Hair(), ui.S(2)), *c.tier, c.dim ? 130 : 255);
			ui.G().Exact(false);
		}
		else
			ui.Outline(p, n, c.state == ST_SEL ? fmaxf(ui.Hair(), ui.S(1.5f)) : ui.Hair(), c.state == ST_SEL ? ORANGE : (c.state == ST_HOT ? PURPLE : (c.mark ? EDGE : LINE)), 255);
		if (c.tier && c.state != ST_NORMAL)
		{
			// a rolled item's frame is its tier's: the choice stands just outside it
			Pt q[8];
			const float o = ui.S(2);
			const int qn = Shape(q, x - o, y - o, w + 2 * o, h + 2 * o, 9, 9);
			ui.Outline(q, qn, c.state == ST_SEL ? fmaxf(2, ui.S(2)) : ui.Hair(), c.state == ST_SEL ? ORANGE : PURPLE, 255);
		}
		// how its name lies: in the size it has, in a smaller one where that makes it fit, on one line more with a smaller picture, and only then cut
		float px = P(16, 10.5f), picPx = c.picPx;
		char ls[5][128];
		int nl = 0, most = c.lines;
		const float room = w - ui.S(8), end = y + h - (c.price ? ui.S(27) : ui.S(3));
		if (c.lines > 0)
		{
			auto fits = [&](float at, int lines) {
				nl = Wrap(c.name, F_BODY, at, room, ls, lines + 1);
				for (int i = 0; i < nl && i <= lines; i++)
					if (ui.TextW(ls[i], F_BODY, at) > room)
						return false;
				return nl <= lines;
			};
			const float least = P(12.5f, 9), little = P(13.5f, 9.8f);
			bool ok = false;
			float at = px;
			for (; !(ok = fits(at, c.lines)) && at - 0.5f >= little; at -= 0.5f)
				;
			if (!ok)
			{
				const float three = fmaxf(least, fminf(px, P(13.5f, 9)));
				for (at = three; !(ok = fits(at, c.lines + 1)) && at - 0.5f >= least; at -= 0.5f)
					;
				const float need = (c.lines + 1) * at * 0.9f, has = (end - y) / ui.Scale() - 10 - picPx;
				if (ok && need > has)
					picPx = fmaxf(picPx * 0.7f, picPx - (need - has));
			}
			if (ok)
				px = at, most = nl;
			else
			{
				px = least;
				fits(px, c.lines); // cut below
			}
		}
		Item(c.pic, x + w / 2, y + ui.S(8) + ui.S(picPx) / 2, picPx, c.dim ? 90 : 255);

		// the word in its corner, and under it what is mounted on a gun
		float ay = y + ui.S(5);
		if (c.mark && *c.mark)
		{
			const float mp = P(14, 10), mw = ui.TextW(c.mark, F_BODY_BOLD, mp) + ui.S(10), mh = fmaxf(ui.S(16), ui.CapH(F_BODY_BOLD, mp) + ui.S(6));
			ui.Rect(floorf(x + ui.S(8)), y + 1, mw, mh, c.markCol, 235);
			ui.Text(x + ui.S(13), y + 1 + mh / 2, c.mark, F_BODY_BOLD, mp, VOIDC, 255, AL_LEFT, 0, true, false);
			ay = y + mh + ui.S(3);
		}
		for (int i = 0; i < 4; i++)
		{
			if (!(c.attach & (1 << i)))
				continue;
			const int side = ui.Si(15) < 12 ? 12 : ui.Si(15);
			ui.SpriteFrame("sprites/h9_attach.spr", i, floorf(x + ui.S(4)), floorf(ay), side, 255);
			ay += side + 1;
		}

		if (c.n > 1)
		{
			char num[12];
			snprintf(num, sizeof(num), "%d", c.n);
			const float np = P(17), nw = ui.TextW(num, F_MONO, np) + ui.S(9), nh = fmaxf(ui.S(19), ui.CapH(F_MONO, np) + ui.S(7));
			ui.Rect(x + w - ui.S(3) - nw, y + ui.S(3), nw, nh, VOIDC, 225);
			ui.Text(x + w - ui.S(7), y + ui.S(3) + nh / 2, num, F_MONO, np, c.dim ? FAINT : TEXT, 255, AL_RIGHT, 0, true, false);
		}

		// its name, under the picture
		if (c.lines > 0)
		{
			const float step = px * ui.Scale() * 0.92f;
			const bool more = nl > most;
			nl = more ? most : nl;
			for (int i = 0; i < nl; i++)
			{
				if (!(more && i == nl - 1) && ui.TextW(ls[i], F_BODY, px) <= room)
					continue;
				int len = (int)strlen(ls[i]);
				char t[140];
				do
					snprintf(t, sizeof(t), "%.*s..", len, ls[i]);
				while (ui.TextW(t, F_BODY, px) > room && --len > 0);
				snprintf(ls[i], sizeof(ls[i]), "%s", t);
			}
			const float top = y + ui.S(8) + ui.S(picPx) + ui.S(2);
			const float mid = (top + end) / 2 - (nl - 1) * step / 2;
			for (int i = 0; i < nl; i++)
				ui.Text(x + w / 2, mid + i * step, ls[i], F_BODY, px, c.dim ? FAINT : TEXT, 255, AL_CENTRE, 0, true, false);
		}
		if (c.price)
		{
			ui.Rect(x + 1, y + h - ui.S(24), w - ui.S(10), 1, LINE, 255);
			const float pw = ui.TextW(c.price, F_MONO, P(17)), most = w - ui.S(8);
			ui.Text(x + w / 2, y + h - ui.S(12), c.price, F_MONO, pw > most ? P(17) * most / pw : P(17), c.priceCol, 255, AL_CENTRE, 0, true, false);
		}
	}
	// a frame round something a dragged tile would land on
	void Aim(float x, float y, float w, float h, Rgb c, float cut = 8)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, cut, cut);
		ui.Glow(p, n, c, 90, ui.S(6));
		ui.Outline(p, n, fmaxf(2, ui.S(2)), c, 255);
	}

	// ---- a popup's frame, and a line of it
	void Pop(float x, float y, float w, float h)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, 12, 12);
		ui.Glow(p, n, PURPLE_DEEP, 80, ui.S(10));
		ui.Poly(p, n, BG, 250);
		ui.Outline(p, n, ui.Hair(), EDGE, 255);
		ui.Rect(x + ui.S(12), y, w - ui.S(12), fmaxf(2, ui.S(2)), ORANGE, 255);
	}
	void PopLine(float x, float y, float w, float h, const char* s, bool hot, Rgb c = TEXT)
	{
		if (hot)
		{
			Pt p[8];
			const float in = ui.S(2);
			const int n = Shape(p, x + in, y + in, w - 2 * in, h - 2 * in, 6, 6);
			ui.Poly(p, n, RAISED, 250);
			ui.Grad(x + in, y + in, w / 2, h - 2 * in, ORANGE, 46, ORANGE, 0, true);
			ui.Rect(x + in, y + ui.S(8), ui.S(3), h - ui.S(16), ORANGE, 255);
		}
		Word(x + ui.S(18), y + h / 2, s, F_BODY, P(22), c, AL_LEFT, 0, w - ui.S(24), true);
	}

	// A minimized window's tab: its title after a chevron that points down
	void Tab(float x, float y, float w, float h, const char* title, bool hot)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, 0, 9, 0, 9);
		ui.Poly(p, n, hot ? RAISED : BG, 235);
		ui.Outline(p, n, ui.Hair(), hot ? PURPLE : EDGE, 255);
		ui.Rect(x, y, w, fmaxf(2, ui.S(2)), ORANGE, 255);
		const float my = y + h / 2 + 1;
		const Pt v[3] = {{x + ui.S(13), my - ui.S(3)}, {x + ui.S(19), my + ui.S(3)}, {x + ui.S(25), my - ui.S(3)}};
		ui.Stroke(v, 3, fmaxf(1.5f, ui.S(2)), ORANGE, 255);
		Word(x + ui.S(36), my, title, F_DISPLAY, P(14, 9), hot ? TEXT : MUTED, AL_LEFT, 1.2f, w - ui.S(46), false);
	}

	// ---- a card, a dark field, a button that keeps its words readable on a small screen
	void Card(float x, float y, float w, float h, float cut = 14)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, cut, cut);
		ui.Poly(p, n, VOIDC, ui.Ground(150));
		ui.Outline(p, n, ui.Hair(), LINE, 255);
	}
	void Field(float x, float y, float w, float h, Rgb edge = LINE)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, 6, 6);
		ui.Poly(p, n, VOIDC, 220);
		ui.Outline(p, n, ui.Hair(), edge, 255);
	}
	void Btn(float x, float y, float w, float h, const char* label, bool on, bool hot, bool primary = false, const char* icon = nullptr, float px = 13, const char* key = nullptr)
	{
		px = P(px, 9);
		const int kind = !on ? ST_OFF : (primary ? ST_HOT : ST_NORMAL);
		// words too long for it are set smaller before they are cut
		char fit[80];
		const float room = w - ui.S(14) - (icon ? ui.S(px + 8) : 0) - (key ? ui.TextW(key, F_MONO, 13) + ui.S(24) : 0);
		while (px * ui.Scale() > 8.5f && ui.TextW(label, F_DISPLAY, px, 1.6f) > room)
			px -= 1;
		ui.Fit(fit, sizeof(fit), label, F_DISPLAY, px, room, 1.6f);
		Button(x, y, w, h, fit, kind, key, icon, px);
		if (on && hot)
		{
			Pt p[8];
			const int n = Shape(p, x, y, w, h, 8, 8);
			ui.Poly(p, n, primary ? WHITE : PURPLE, primary ? 40 : 34);
			ui.Outline(p, n, ui.Hair(), primary ? ORANGE_HOT : PURPLE, 255);
		}
	}
	// a section's caption with a hairline to the right
	void Cap(float x, float yMid, const char* s, float right, const char* note = nullptr, Rgb c = TEXT)
	{
		const float px = P(12, 9);
		const float e = (float)ui.Text(x, yMid, s, F_DISPLAY, px, c, 255, AL_LEFT, 2.2f, true, false);
		float r = right;
		if (note && *note)
		{
			ui.Text(right, yMid, note, F_BODY, P(18), MUTED, 255, AL_RIGHT, 0, true, false);
			r -= ui.TextW(note, F_BODY, P(18)) + ui.S(12);
		}
		if (r > e + ui.S(10))
		{
			ui.Rect(e + ui.S(10), floorf(yMid), r - e - ui.S(10), 1, LINE, 255);
			ui.Rect(e + ui.S(10), floorf(yMid), fminf(ui.S(18), r - e - ui.S(10)), 1, ORANGE, 200);
		}
	}
	// A list's scroll bar between its two arrows (up and dn: their boxes): first of all, shown at once
	void Scroll(float x, float w, float upY, float dnB, float btn, int first, int shown, int all, bool hotUp, bool hotDn)
	{
		if (all <= shown)
			return;
		auto arrow = [&](float ay, bool up, bool on, bool hot) {
			Pt p[8];
			const int n = Shape(p, x, ay, w, btn, 3, 3);
			ui.Poly(p, n, hot && on ? RAISED : SURFACE, 235);
			ui.Outline(p, n, ui.Hair(), hot && on ? PURPLE : (on ? EDGE : LINE), 255);
			const float mx = x + w / 2, my = ay + btn / 2, q = w * 0.24f, d = q * 0.6f * (up ? 1 : -1);
			const Pt v[3] = {{mx - q, my + d}, {mx, my - d}, {mx + q, my + d}};
			ui.Stroke(v, 3, fmaxf(1.5f, ui.S(2)), on ? TEXT : FAINT, 255);
		};
		arrow(upY, true, first > 0, hotUp);
		arrow(dnB - btn, false, first + shown < all, hotDn);
		const float t0 = upY + btn + ui.S(4), t1 = dnB - btn - ui.S(4), tw = fmaxf(3, ui.S(5)), tx = floorf(x + (w - tw) / 2);
		if (t1 - t0 < ui.S(12))
			return;
		ui.Rect(tx, t0, tw, t1 - t0, VOIDC, 200);
		ui.Rect(tx, t0 + (t1 - t0) * first / all, tw, (t1 - t0) * shown / all, EDGE, 255);
	}
	// "-", a number, "+"; the caret while it is typed into
	void Stepper(float x, float y, float w, float h, const char* val, bool caret, bool hotMinus, bool hotPlus, float bw)
	{
		for (int i = 0; i < 2; i++)
		{
			const float bx = i ? x + w - bw : x;
			const bool hot = i ? hotPlus : hotMinus;
			Pt p[8];
			const int n = Shape(p, bx, y, bw, h, 6, 6);
			ui.Poly(p, n, RAISED, 255);
			ui.Outline(p, n, ui.Hair(), hot ? PURPLE : EDGE, 255);
			const float q = h * 0.17f, t = fmaxf(2, ui.S(2)), mx = floorf(bx + bw / 2), my = floorf(y + h / 2);
			ui.Rect(mx - q, my - t / 2, 2 * q, t, TEXT, 255);
			if (i)
				ui.Rect(mx - t / 2, my - q, t, 2 * q, TEXT, 255);
		}
		Field(x + bw + ui.S(8), y, w - 2 * bw - ui.S(16), h);
		const float e = (float)ui.Text(x + bw + ui.S(24), y + h / 2, val, F_MONO, 24, TEXT, 255, AL_LEFT, 0, true, true);
		if (caret && fmodf(ui.Now(), 1.0f) < 0.6f)
			ui.Rect(e + ui.S(3), y + h * 0.22f, fmaxf(2, ui.S(2)), h * 0.56f, ORANGE, 255);
	}

	// ---- words
	// "DROP ALL" as "Drop all", in place
	static void Sentence(char* s)
	{
		for (bool first = true; *s; s++)
		{
			if (isalpha((unsigned char)*s))
			{
				if (!first)
					*s = (char)tolower((unsigned char)*s);
				first = false;
			}
		}
	}
};
} // namespace arpkit
