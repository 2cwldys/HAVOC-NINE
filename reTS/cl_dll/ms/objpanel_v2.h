// ---- MS objective panel and the key list in the new look (cl_h9_arp_ui 1) ----------------------------------------------------------------
// objpanel.cpp's three panels (the objectives, the popup of a change, the keys) drawn with the command UI's pieces: the same rows in the same order,
// the same "^" and "X", the same widths and limits. objpanel.cpp still says what they hold, where they stand and for how long; Fit lays one out and
// Paint draws it. Pure, as h9_cmdui.h: tests\render_objpanel_v2.cpp draws it over the CPU rasteriser.
#pragma once

#include "../h9_arphud_v2.h" // HudKit: the panels of Apollo RP's HUD, which these stand among
#include "objpanel_calc.h"

namespace msobj2
{
using namespace cmdui;
using h9arphud2::HudKit;

const int SRC_MAX = 24;  // rows given: the most the list or the keys have
const int ROW_MAX = 40;  // rows drawn, a long text in as many as it needs

enum
{
	R_HEAD,  // the heading; have: a finished one's
	R_TEXT,
	R_DIM,
	R_DONE,
	R_COUNT, // a bar and "1 of 2"
	R_KEY,   // what, and its key at the right
	R_GAP
};
struct Src
{
	int style = R_TEXT, have = 0, need = 0;
	const char* text = "";
	char right[32] = "";
};
struct Rows
{
	Src s[SRC_MAX];
	int n = 0;
	Src* Add(int style, const char* text, const char* right = "", int have = 0, int need = 0)
	{
		if (n >= SRC_MAX)
			return nullptr;
		Src& r = s[n++];
		r.style = style, r.have = have, r.need = need, r.text = text;
		snprintf(r.right, sizeof(r.right), "%s", right);
		return &r;
	}
};
struct ORow
{
	int style, have, need;
	float y, h;
	char text[msobj::TEXT_MAX];
	char right[32];
};
struct Look
{
	int w = 8, h = 8;
	float k = 1, headH = 0;
	bool banner = false, rolled = false, boxes = false;
	h9arphud2::Box4 roll, close;
	int n = 0;
	ORow row[ROW_MAX];
};

const float HEAD = 40, ROW = 27, GAP = 13, PAD_X = 14, PAD_Y = 8;
const float B_HEAD = 34, B_ROW = 28, B_PAD = 9;

// A bound key's name stands on a key; what to type instead ("/menu", "no key") is plain
inline bool OnKey(const char* right)
{
	return right[0] && !(right[0] == '/' && right[1]) && !(right[0] >= 'a' && right[0] <= 'z');
}

// Rows no wider than avail, broken at the spaces; a word wider than a row is cut. Nothing of a text is left out but what ROW_MAX has no room for.
inline void Wrap(Look& l, HudKit& kit, int style, const char* text, float avail, int face, float px, float h)
{
	char cur[msobj::TEXT_MAX] = "";
	const auto put = [&](const char* t)
	{
		if (l.n >= ROW_MAX)
			return;
		ORow& r = l.row[l.n++];
		r.style = style, r.have = r.need = 0, r.y = 0, r.h = h, r.right[0] = 0;
		snprintf(r.text, sizeof(r.text), "%s", t);
	};
	for (const char* p = text; *p;)
	{
		while (*p == ' ')
			p++;
		const char* w = p;
		while (*p && *p != ' ')
			p++;
		const int wl = (int)(p - w);
		if (!wl)
			break;
		char next[msobj::TEXT_MAX * 2];
		snprintf(next, sizeof(next), "%s%s%.*s", cur, cur[0] ? " " : "", wl, w);
		if (cur[0] && (kit.W(next, face, px) > avail || (int)strlen(next) >= msobj::TEXT_MAX))
		{
			put(cur);
			snprintf(next, sizeof(next), "%.*s", wl, w);
		}
		snprintf(cur, sizeof(cur), "%s", next);
		for (int n = (int)strlen(cur); n > 1 && kit.W(cur, face, px) > avail;)
			cur[--n] = 0;
	}
	if (cur[0])
		put(cur);
}

// w: the panel's width; maxH: the most it may be high. The first row is the heading.
inline void Fit(Ui& ui, const Rows& src, bool banner, int w, float maxH, bool rolled, bool boxes, Look& l)
{
	HudKit kit(ui);
	static const float steps[] = {1, 0.9f, 0.8f, 0.7f};
	const auto end = [&]() { return l.n ? l.row[l.n - 1].y + l.row[l.n - 1].h + kit.Z(banner ? B_PAD : PAD_Y) : l.headH; };
	for (float step : steps)
	{
		l = Look();
		l.k = kit.k = step;
		if (step < 1 && l.k * ui.Scale() * 20 < 10)
			l.k = kit.k = fminf(1, 10 / (ui.Scale() * 20));
		l.banner = banner, l.rolled = rolled, l.boxes = boxes, l.w = w;
		l.headH = kit.Z(banner ? B_HEAD + 2 : HEAD);
		const float avail = w - 2 * kit.Z(banner ? 20 : PAD_X), row = kit.Z(banner ? B_ROW : ROW);
		for (int i = 0; i < src.n; i++)
		{
			const Src& s = src.s[i];
			if (s.style == R_GAP)
			{
				if (l.n > 1)
					Wrap(l, kit, R_GAP, "-", avail, F_BODY, 20, kit.Z(GAP));
				continue;
			}
			if (s.style == R_HEAD || s.style == R_COUNT || s.style == R_KEY)
			{
				if (l.n >= ROW_MAX)
					break;
				ORow& r = l.row[l.n++];
				r.style = s.style, r.have = s.have, r.need = s.need, r.y = 0, r.h = s.style == R_HEAD ? 0 : row;
				snprintf(r.text, sizeof(r.text), "%s", s.text);
				snprintf(r.right, sizeof(r.right), "%s", s.right);
				continue;
			}
			Wrap(l, kit, s.style, s.text, avail, banner ? F_BODY_BOLD : F_BODY, banner ? 23.0f : 20.0f, row);
		}
		float y = l.headH + (banner ? 0 : kit.Z(PAD_Y));
		for (int i = 0; i < l.n; i++)
		{
			l.row[i].y = i ? y : 0;
			if (i)
				y += l.row[i].h;
		}
		if (l.n < 2 || end() <= maxH)
			break;
	}
	while (l.n > 1 && end() > maxH)
		l.n--;
	l.h = (int)((rolled || l.n < 2 ? l.headH : end()) + 0.5f);
	const int side = (int)(kit.Z(22) + 0.5f), y = (int)(kit.Z(9) + 0.5f), x1 = l.w - (int)(kit.Z(10) + 0.5f);
	l.close = {x1 - side, y, x1, y + side};
	const int x0 = l.close.x0 - (int)(kit.Z(4) + 0.5f) - side;
	l.roll = {x0, y, x0 + side, y + side};
}

inline void Count(Ui& ui, HudKit& kit, const ORow& r, float k, float x0, float x1, float mid)
{
	const float tw = (float)kit.W(r.text, F_MONO, 19), bh = kit.Z(11), bw = x1 - x0 - tw - kit.Z(14);
	if (bw > kit.Z(12) && r.need > 0)
		kit.SegBar(x0, floorf(mid - bh / 2), bw, bh, (float)r.have / r.need, GOOD, LINE, 7, 2);
	ui.Text(x1, mid, r.text, F_MONO, 19 * k, TEXT, 255, AL_RIGHT, 0, true, true);
}

// live: a cursor is up, so the title row's boxes can be clicked; without one they are dim
inline void Paint(Ui& ui, const Look& l, float x, float y, bool rollHot, bool closeHot, bool live = true)
{
	HudKit kit(ui);
	kit.k = l.k;
	const float w = (float)l.w, cut = (l.banner ? 14 : 10) * l.k, pad = kit.Z(l.banner ? 20 : PAD_X), x0 = x + pad, x1 = x + w - pad;
	const bool done = l.banner && l.n && l.row[0].have;
	const Rgb strip = done ? GOOD : ORANGE;
	kit.Slab(x, y, w, (float)l.h, cut, BG, l.banner ? 222 : 212, &EDGE, 230);
	if (l.banner)
		ui.Grad(x + ui.S(cut), y + 1, w - ui.S(cut) - 1, l.headH, strip, 70, BG, 0);
	ui.Rect(x + ui.S(cut), y, w - ui.S(cut), fmaxf(2, ui.S(2)), strip, 235);
	if (l.n)
	{
		if (l.banner)
			kit.Title(x + (w - kit.TitleW(l.row[0].text, 16)) / 2, y + kit.Z(22), l.row[0].text, 16, strip, 255);
		else
			kit.Title(x0, y + kit.Z(21), l.row[0].text, 14, TEXT, 255);
	}
	if (l.boxes)
	{
		const float was = ui.Faded();
		if (!live)
			ui.Fade(was * 0.35f);
		kit.TitleBtn(x + l.roll.x0, y + l.roll.y0, (float)(l.roll.x1 - l.roll.x0), (float)(l.roll.y1 - l.roll.y0), l.rolled ? HudKit::TB_UNROLL : HudKit::TB_ROLL, rollHot);
		kit.TitleBtn(x + l.close.x0, y + l.close.y0, (float)(l.close.x1 - l.close.x0), (float)(l.close.y1 - l.close.y0), HudKit::TB_CLOSE, closeHot);
		ui.Fade(was);
	}
	if (l.rolled)
		return;
	if (!l.banner)
		ui.Rect(x + 1, floorf(y + l.headH - 1), w - 2, 1, LINE, 255);
	for (int i = 1; i < l.n; i++)
	{
		const ORow& r = l.row[i];
		const float mid = y + r.y + r.h / 2;
		if (r.style == R_GAP)
			continue;
		if (r.style == R_COUNT)
		{
			// the popup's bar is half as wide, in the middle
			const float in = l.banner ? (x1 - x0) / 4 : 0;
			Count(ui, kit, r, l.k, x0 + in, x1 - in, mid);
			continue;
		}
		if (r.style == R_KEY)
		{
			float kx = x1;
			if (OnKey(r.right))
			{
				const float kw = fmaxf(kit.Z(23), (float)kit.W(r.right, F_MONO, 16) + ui.S(12));
				kx = x1 - kw;
				kit.Keycap(kx, floorf(mid - kit.Z(11.5f)), r.right, 23 * l.k, ST_NORMAL, 16 * l.k);
			}
			else
			{
				kx = x1 - kit.W(r.right, F_MONO, 19);
				ui.Text(x1, mid, r.right, F_MONO, 19 * l.k, TEXT, 255, AL_RIGHT, 0, true, true);
			}
			char fit[msobj::TEXT_MAX];
			ui.Fit(fit, sizeof(fit), r.text, F_BODY, 20 * l.k, kx - kit.Z(8) - x0);
			ui.Text(x0, mid, fit, F_BODY, 20 * l.k, MUTED, 255, AL_LEFT, 0, true, true);
			continue;
		}
		const Rgb c = r.style == R_DONE ? GOOD : (r.style == R_DIM ? MUTED : TEXT);
		if (l.banner)
			ui.Text(x + w / 2, mid, r.text, F_BODY_BOLD, 23 * l.k, c, 255, AL_CENTRE, 0, true, true);
		else
			ui.Text(x0, mid, r.text, F_BODY, 20 * l.k, c, 255, AL_LEFT, 0, true, true);
	}
}
} // namespace msobj2
