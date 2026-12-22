// ---- H9 Command UI: the components ------------------------------------------------------------------------------------------------------
// The pieces every Strategy screen is built from, drawn over h9_cmdui.h's Ui: the command slab (chamfered top-left and bottom-right, a faint
// gradient, a fine grid, a one-pixel frame, a soft purple halo, orange ticks on the two square corners), chips, keycaps, buttons, rows, tabs,
// segmented bars, captions, tooltips and plates for text over the world. Sizes are at the 1080p reference; each takes the Ui's scale.
// Pure, as h9_cmdui.h.
#pragma once

#include "h9_cmdui.h"

namespace cmdui
{
enum State
{
	ST_NORMAL = 0,
	ST_HOT,    // under the mouse or the key's row: orange
	ST_SEL,    // chosen: purple
	ST_OFF,    // not available: faint
	ST_DANGER  // destructive: red
};

struct Kit
{
	Ui& ui;
	explicit Kit(Ui& u) : ui(u) {}

	// a chamfered shape's points (corner cuts at the reference size)
	int Shape(Pt* p, float x, float y, float w, float h, float tl, float br, float tr = 0, float bl = 0)
	{
		int n;
		Ui::Chamfer(p, x, y, w, h, ui.S(tl), ui.S(tr), ui.S(br), ui.S(bl), n);
		return n;
	}

	// the command slab: x y w h in pixels; cut at the reference size
	void Panel(float x, float y, float w, float h, float cut = 14, int alpha = PANEL_A, bool ticks = true, bool glow = true, bool grid = true)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, cut, cut);
		alpha = ui.Ground(alpha);
		if (glow)
			ui.Glow(p, n, PURPLE_DEEP, ui.Ground(46), ui.S(10));
		const Rgb top = Mix(BG, RAISED, 0.55f);
		const Rgb bot = {(uint8_t)(BG.r * 0.85f), (uint8_t)(BG.g * 0.85f), (uint8_t)(BG.b * 0.85f)};
		ui.Poly(p, n, top, alpha, &bot, alpha);
		if (grid && !ui.PlainMode())
		{
			const float step = ui.S(24);
			const float c = ui.S(cut);
			for (float gx = x + step; gx < x + w - 1; gx += step)
			{
				const float y0 = gx < x + c ? y + (c - (gx - x)) : y, y1 = gx > x + w - c ? y + h - (c - (x + w - gx)) : y + h;
				ui.Rect(floorf(gx), y0, 1, y1 - y0, PURPLE, ui.Ground(9));
			}
			for (float gy = y + step; gy < y + h - 1; gy += step)
			{
				const float x0 = gy < y + c ? x + (c - (gy - y)) : x, x1 = gy > y + h - c ? x + w - (c - (y + h - gy)) : x + w;
				ui.Rect(x0, floorf(gy), x1 - x0, 1, PURPLE, ui.Ground(9));
			}
		}
		ui.Outline(p, n, ui.Hair(), EDGE, ui.Frame(235));
		ui.Grad(x + ui.S(cut), y + 1, w - ui.S(cut) - 2, ui.Hair(), PURPLE, 150, PURPLE, 0, true);
		if (ticks)
		{
			const float L = ui.S(12), t = fmaxf(2, ui.S(2)), o = ui.S(3);
			ui.Rect(x + w - L, y - o, L + o, t, ORANGE, 255);
			ui.Rect(x + w + 1, y - o, t, L + o, ORANGE, 255);
			ui.Rect(x - o, y + h + 1, L + o, t, ORANGE, 255);
			ui.Rect(x - o, y + h - L, t, L + o, ORANGE, 255);
			const float c = ui.S(cut);
			ui.Line(x + 2, y + c + 2, x + c + 2, y + 2, t, ORANGE, 220);
			ui.Line(x + w - c - 2, y + h - 2, x + w - 2, y + h - c - 2, t, ORANGE, 220);
		}
	}

	static bool Same(Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
	// a slab without the chrome: for plates, toasts, cards
	void Slab(float x, float y, float w, float h, float cut, Rgb fill, int a, const Rgb* edge = nullptr, int edgeA = 230)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, cut, cut);
		// a plate's or a plain row's ground goes with cl_h9_ui_opacity, and its plain frame; one in a colour that says something does not
		const bool ground = Same(fill, BG) || Same(fill, SURFACE);
		ui.Poly(p, n, fill, ground ? ui.Ground(a) : a);
		if (edge)
			ui.Outline(p, n, ui.Hair(), *edge, ground && (Same(*edge, EDGE) || Same(*edge, LINE)) ? ui.Frame(edgeA) : edgeA);
	}
	void SlabGlow(float x, float y, float w, float h, float cut, Rgb c, int a, float r)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, cut, cut);
		ui.Glow(p, n, c, a, ui.S(r));
	}

	// the number key a row answers to: returns its width
	float Keycap(float x, float y, const char* label, float size = 26, int state = ST_NORMAL, float px = 0)
	{
		px = px > 0 ? px : (size >= 24 ? 16 : 13);
		const float h = ui.S(size);
		const float w = fmaxf(h, (float)ui.TextW(label, F_MONO, px) + ui.S(12));
		Rgb fill = RAISED, edge = EDGE, col = TEXT;
		int fa = 255;
		if (state == ST_HOT)
			fill = ORANGE, edge = ORANGE, col = ON_ORANGE;
		else if (state == ST_SEL)
			fill = PURPLE_DEEP, edge = PURPLE, col = WHITE;
		else if (state == ST_OFF)
			fill = SURFACE, edge = LINE, col = FAINT, fa = 200;
		Slab(x, y, w, h, 5, fill, fa, &edge, 255);
		ui.Text(x + w / 2, y + h / 2, label, F_MONO, px, col, 255, AL_CENTRE, 0, true, false);
		return w;
	}

	// whole segments lit, the last partly
	void SegBar(float x, float y, float w, float h, float frac, Rgb c, Rgb back = LINE, float seg = 4, float gap = 1, int a = 255)
	{
		const float sg = fmaxf(2, ui.S(seg)), gp = fmaxf(1, ui.S(gap));
		const int n = (int)((w + gp) / (sg + gp));
		if (n <= 0)
			return;
		frac = frac < 0 ? 0 : (frac > 1 ? 1 : frac);
		const float lit = frac * n;
		for (int i = 0; i < n; i++)
		{
			const float sx = x + i * (sg + gp);
			if (i < (int)lit)
				ui.Rect(sx, y, sg, h, c, a);
			else if (i < lit)
				ui.Rect(sx, y, sg, h, c, a * 55 / 100);
			else
				ui.Rect(sx, y, sg, h, back, a * 200 / 255);
		}
	}

	// a section caption: tracked capitals, a hairline running on with a short orange lead, and a note at the right end
	void Caption(float x, float y, const char* s, float right = 0, const char* note = nullptr, Rgb c = MUTED, float px = 12)
	{
		const int end = ui.Text(x, y, s, F_DISPLAY, px, c, 255, AL_LEFT, 2.2f, false, false);
		const float mid = y + ui.CapH(F_DISPLAY, px) / 2.0f;
		if (right > 0)
		{
			float rx1 = right;
			if (note && *note)
			{
				ui.Text(right, mid, note, F_MONO, 15, MUTED, 255, AL_RIGHT, 0, true, false);
				rx1 = right - ui.TextW(note, F_MONO, 15) - ui.S(10);
			}
			if (rx1 > end + ui.S(10))
			{
				ui.Rect(end + ui.S(10), floorf(mid), rx1 - end - ui.S(10), 1, LINE, 255);
				ui.Rect(end + ui.S(10), floorf(mid), fminf(ui.S(18), rx1 - end - ui.S(10)), 1, ORANGE, 200);
			}
		}
	}

	// a button: primary (orange), secondary, danger, off; key: the key hint at its right
	void Button(float x, float y, float w, float h, const char* label, int kind, const char* key = nullptr, const char* icon = nullptr, float px = 15)
	{
		Pt p[8];
		const int n = Shape(p, x, y, w, h, 8, 8);
		Rgb col = TEXT, kcol = MUTED;
		if (kind == ST_HOT)
		{
			ui.Glow(p, n, ORANGE, 80, ui.S(8));
			ui.Poly(p, n, ORANGE_HOT, 255, &ORANGE, 255);
			col = ON_ORANGE, kcol = ON_ORANGE;
		}
		else if (kind == ST_DANGER)
		{
			ui.Poly(p, n, BAD, 46);
			ui.Outline(p, n, ui.Hair(), BAD, 230);
			col = BAD, kcol = BAD;
		}
		else if (kind == ST_OFF)
		{
			ui.Poly(p, n, SURFACE, 220);
			ui.Outline(p, n, ui.Hair(), LINE, 255);
			col = FAINT, kcol = FAINT;
		}
		else
		{
			ui.Poly(p, n, RAISED, 220);
			ui.Outline(p, n, ui.Hair(), EDGE, 255);
		}
		const float tw = (float)ui.TextW(label, F_DISPLAY, px, 1.6f);
		const float iw = icon ? ui.S(px + 8) : 0;
		const float kw = key ? ui.TextW(key, F_MONO, 13) + ui.S(24) : 0;
		float cx = x + (w - (iw + tw + kw)) / 2;
		const float mid = y + h / 2;
		if (icon)
			ui.Icon(icon, cx, mid - ui.S(px + 4) / 2, ui.S(px + 4), col);
		ui.Text(cx + iw, mid, label, F_DISPLAY, px, col, 255, AL_LEFT, 1.6f, true, false);
		if (key)
		{
			const float kx = cx + iw + tw + ui.S(10), bw = ui.TextW(key, F_MONO, 13) + ui.S(12);
			Pt k[8];
			const int kn = Shape(k, kx, mid - ui.S(10), bw, ui.S(20), 4, 4);
			ui.Outline(k, kn, ui.Hair(), kcol, 160);
			ui.Text(kx + bw / 2, mid, key, F_MONO, 13, kcol, 255, AL_CENTRE, 0, true, false);
		}
	}

	// a list row: key, icon, label, detail at the right, a chevron when it opens more, a progress bar under it
	void Row(float x, float y, float w, float h, const char* key, const char* label, const char* detail, int state, const char* icon = nullptr, bool more = false,
		const Rgb* detailCol = nullptr, float prog = -1, Rgb progCol = ORANGE)
	{
		const float rh = h - ui.S(6);
		Pt p[8];
		const int n = Shape(p, x, y, w, rh, 8, 8);
		if (state == ST_HOT)
		{
			ui.Poly(p, n, RAISED, 240);
			ui.Grad(x, y, w / 2, rh, ORANGE, 40, ORANGE, 0, true);
			ui.Rect(x, y + ui.S(8), ui.S(3), rh - ui.S(14), ORANGE, 255);
			ui.Outline(p, n, ui.Hair(), ORANGE_DIM, 255);
		}
		else if (state == ST_SEL)
		{
			ui.Poly(p, n, PURPLE_DEEP, 90);
			ui.Rect(x, y + ui.S(8), ui.S(3), rh - ui.S(14), PURPLE, 255);
			ui.Outline(p, n, ui.Hair(), PURPLE, 200);
		}
		else if (state == ST_DANGER)
		{
			ui.Poly(p, n, BAD, 30);
			ui.Outline(p, n, ui.Hair(), BAD, 140);
		}
		else
			ui.Poly(p, n, SURFACE, ui.Ground(state == ST_OFF ? 90 : 150));
		const float mid = y + rh / 2;
		float lx = x + ui.S(12);
		if (key && *key)
			lx += Keycap(lx, mid - ui.S(14), key, 28, state == ST_HOT ? ST_HOT : (state == ST_SEL ? ST_SEL : (state == ST_OFF ? ST_OFF : ST_NORMAL)), 16) + ui.S(14);
		const Rgb tc = state == ST_OFF ? FAINT : (state == ST_DANGER ? BAD : TEXT);
		if (icon)
		{
			const Rgb ic = state == ST_HOT ? ORANGE : (state == ST_OFF ? FAINT : (state == ST_DANGER ? BAD : MUTED));
			ui.Icon(icon, lx, mid - ui.S(12), ui.S(24), ic);
			lx += ui.S(34);
		}
		float rx = x + w - ui.S(14);
		if (more)
		{
			ui.Icon("chev", rx - ui.S(20), mid - ui.S(10), ui.S(20), state == ST_HOT ? ORANGE : MUTED);
			rx -= ui.S(28);
		}
		float dw = 0;
		if (detail && *detail)
		{
			const bool num = (detail[0] >= '0' && detail[0] <= '9') || (unsigned char)detail[0] == 0xA2;
			const int face = num ? F_MONO : F_BODY;
			const Rgb dc = detailCol ? *detailCol : (state == ST_OFF ? FAINT : MUTED);
			dw = (float)ui.TextW(detail, face, num ? 20 : 21);
			ui.Text(rx, mid, detail, face, num ? 20 : 21, dc, 255, AL_RIGHT, 0, true, false);
		}
		char fit[160];
		ui.Fit(fit, sizeof(fit), label, F_BODY, 23, rx - dw - ui.S(16) - lx);
		ui.Text(lx, mid, fit, F_BODY, 23, tc, 255, AL_LEFT, 0, true, false);
		if (prog >= 0)
			SegBar(lx, y + h - ui.S(11), w - (lx - x) - ui.S(14), ui.S(3), prog, progCol, LINE, 6, 2);
	}

	// a tooltip: title, wrapped body, key hints; returns its height
	float Tooltip(float x, float y, const char* title, const char* body, const char* const* keys = nullptr, int nKeys = 0, float wRef = 360)
	{
		const float w = ui.S(wRef);
		char lines[6][128];
		const int nl = Wrap(body, F_BODY_MED, 19, w - ui.S(28), lines, 6);
		const float h = ui.S(50) + nl * ui.S(24) + (nKeys ? ui.S(36) : 0);
		Slab(x, y, w, h, 8, VOIDC, 240, &EDGE, 255);
		ui.Rect(x + ui.S(8), y, w - ui.S(8), fmaxf(2, ui.S(2)), ORANGE, 255);
		ui.Text(x + ui.S(14), y + ui.S(22), title, F_DISPLAY, 14, TEXT, 255, AL_LEFT, 1.2f, true, false);
		for (int i = 0; i < nl; i++)
			ui.Text(x + ui.S(14), y + ui.S(50) + i * ui.S(24), lines[i], F_BODY_MED, 19, MUTED, 255, AL_LEFT, 0, true, false);
		float kx = x + ui.S(14);
		const float ky = y + ui.S(50) + nl * ui.S(24) + ui.S(4);
		for (int i = 0; i + 1 < nKeys * 2; i += 2)
		{
			const float kw = Keycap(kx, ky, keys[i], 22, ST_NORMAL, 13);
			kx = ui.Text(kx + kw + ui.S(6), ky + ui.S(11), keys[i + 1], F_BODY, 18, TEXT, 255, AL_LEFT, 0, true, false) + ui.S(16);
		}
		return h;
	}

	// text over the world on a dark plate
	void Plate(float x, float y, float w, float h, int a = 196) { Slab(x, y, w, h, 6, BG, a); }

	// a five-pointed star about its middle, r to its points
	void Star(float cx, float cy, float r, Rgb c, int a)
	{
		if (a <= 0)
			return;
		if (ui.PlainMode())
		{
			ui.Rect(cx - r / 2, cy - r / 2, r, r, c, a);
			return;
		}
		auto draw = [&](float R, Rgb in, Rgb out, int al) {
			for (int i = 0; i < 5; i++)
			{
				const float t = (-90.0f + 72.0f * i) * 0.0174533f, h = 36.0f * 0.0174533f, q = R * 0.42f;
				const Pt l[3] = {{cx, cy}, {cx + cosf(t - h) * q, cy + sinf(t - h) * q}, {cx + cosf(t) * R, cy + sinf(t) * R}};
				const Pt g[3] = {{cx, cy}, {cx + cosf(t) * R, cy + sinf(t) * R}, {cx + cosf(t + h) * q, cy + sinf(t + h) * q}};
				ui.Poly(l, 3, in, al);
				ui.Poly(g, 3, out, al);
			}
		};
		draw(r * 1.38f, VOIDC, VOIDC, a * 200 / 255);
		draw(r, Mix(c, WHITE, 0.45f), c, a); // its left faces lit, as a badge's
	}

	// words wrapped into lines no wider than w
	int Wrap(const char* s, int face, float px, float w, char (*out)[128], int maxLines)
	{
		int n = 0;
		char cur[128] = "";
		const char* p = s ? s : "";
		while (*p && n < maxLines)
		{
			while (*p == ' ')
				p++;
			const char* e = p;
			while (*e && *e != ' ')
				e++;
			char word[128];
			snprintf(word, sizeof(word), "%.*s", (int)(e - p), p);
			char trial[256];
			snprintf(trial, sizeof(trial), "%s%s%s", cur, cur[0] ? " " : "", word);
			if (cur[0] && ui.TextW(trial, face, px) > w)
			{
				snprintf(out[n++], 128, "%s", cur);
				snprintf(cur, sizeof(cur), "%s", word);
			}
			else
				snprintf(cur, sizeof(cur), "%s", trial);
			p = e;
		}
		if (cur[0] && n < maxLines)
			snprintf(out[n++], 128, "%s", cur);
		return n;
	}
};
} // namespace cmdui
