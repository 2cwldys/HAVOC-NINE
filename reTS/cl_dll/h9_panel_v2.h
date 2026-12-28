// ---- H9: a server's menus, notices and panels in the UI v2 look --------------------------------------------------------------------------
// What h9_vgui.cpp shows for a server (H9MenuDef, H9NoticeDef, H9PanelDef), drawn with the command UI's pieces in place of the tsm_panel and
// tsm_banner art. The VGUI panels stay: their place, their windows, their boxes, their rows under the mouse and their keys are still theirs
// (vgui_H9Panel.cpp), sized by the Fit functions here and painted by the Painter. It knows nothing of a mode; h9_vgui.cpp says where the look
// is worn.
//
// Pure, as h9_cmdui.h: tests\render_panel_v2.cpp draws it over the CPU rasteriser and checks that everything stays inside its panel.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"
#include "h9_vgui.h"

namespace h9panel
{
inline int MaxI(int a, int b) { return a > b ? a : b; }
inline int MinI(int a, int b) { return a < b ? a : b; }

// ---- sizes -------------------------------------------------------------------------------------------------------------------------------
struct MenuFit
{
	int w = 64, h = 64;
	int padX = 8, padY = 6; // the content box's margins
	int rowTall = 16;       // the title is a row and a third of one, a gap half a row (h9_vgui_mouse.h's Layout)
	float px = 20, detail = 17, title = 15;
	bool footer = false;
};
inline float KeyPx(const MenuFit& f) { return f.px * 0.72f; }
inline int KeyWide(cmdui::Ui& ui, const MenuFit& f) { return MaxI(f.rowTall * 7 / 10, ui.TextW("0", cmdui::F_MONO, KeyPx(f)) + ui.Si(8)); }

inline int MenuRowsTall(const H9MenuDef& d, int rowTall)
{
	int h = d.title[0] ? rowTall + rowTall / 3 : 0;
	for (int i = 0; i < d.numRows; i++)
		h += rowTall + ((d.rows[i].flags & H9V_ROW_GAP) ? rowTall / 2 : 0);
	return h;
}
// The largest rows that fit maxTall; the footer goes before the rows get hard to read. boxes: room for the "^" and the "_" beside the title.
inline MenuFit FitMenu(cmdui::Ui& ui, const H9MenuDef& d, int maxWide, int maxTall, bool boxes)
{
	static const float rows[] = {38, 34, 30, 26, 23, 20};
	const int n = (int)(sizeof(rows) / sizeof(rows[0]));
	MenuFit f;
	f.padX = ui.Si(16), f.padY = ui.Si(12);
	for (int i = 0; i < n; i++)
	{
		f.rowTall = MaxI(10, ui.Si(rows[i]));
		f.px = rows[i] * 0.6f, f.detail = rows[i] * 0.53f, f.title = rows[i] >= 34 ? 15.0f : rows[i] * 0.45f;
		const int need = MenuRowsTall(d, f.rowTall) + 2 * f.padY;
		f.footer = d.footer[0] != 0;
		f.h = need + (f.footer ? f.rowTall : 0);
		if (f.h <= maxTall)
			break;
		if (f.footer && (rows[i] <= 30 || i == n - 1))
		{
			f.footer = false;
			f.h = need;
			if (f.h <= maxTall)
				break;
		}
	}
	int widest = ui.TextW(d.title, cmdui::F_DISPLAY, f.title, 1.6f) + (boxes ? 2 * f.rowTall + f.rowTall / 2 : 0) + ui.Si(6);
	const int key = KeyWide(ui, f) + ui.Si(12);
	for (int i = 0; i < d.numRows; i++)
	{
		const H9MenuRow& r = d.rows[i];
		int w = ui.Si(18) + (r.key ? key : 0) + ui.TextW(r.label, cmdui::F_BODY, f.px);
		if (r.detail[0])
			w += ui.Si(24) + ui.TextW(r.detail, cmdui::F_BODY_MED, f.detail);
		widest = MaxI(widest, w);
	}
	if (f.footer)
		widest = MaxI(widest, ui.TextW(d.footer, cmdui::F_BODY_MED, f.detail));
	f.w = MinI(maxWide, MaxI(ui.Si(320), widest + 2 * f.padX));
	return f;
}

struct NoticeFit
{
	int w = 8, h = 8, lineTall = 16, lines = 0;
	float px = 22;
	bool slab = false, bar = false;
	const char* icon = ""; // a sign left of the words (h9_matchhud_v2.h NoticeIcon), iconW wide
	int iconW = 0;
	char text[6][H9V_NOTICE_LEN] = {};
	int lineOf[6] = {};
};
inline int NoticeFace(const H9NoticeDef& d) { return d.style == H9V_NOTICE_FLASH ? cmdui::F_DISPLAY : cmdui::F_BODY_BOLD; }
inline void FitNotice(cmdui::Ui& ui, const H9NoticeDef& d, int maxWide, int maxTall, NoticeFit& f)
{
	static const float big[] = {34, 28, 23, 18}, small_[] = {23, 21, 19, 17};
	const float* sizes = d.style == H9V_NOTICE_FLASH ? big : small_;
	const int face = NoticeFace(d);
	f.slab = d.style != H9V_NOTICE_FLASH;
	f.bar = d.style == H9V_NOTICE_BAR && d.value >= 0;
	const int padX = ui.Si(f.slab ? 20.0f : 4.0f), padY = ui.Si(f.slab ? 9.0f : 2.0f);
	for (int step = 0; step < 4; step++)
	{
		f.px = sizes[step];
		const bool whole = h9noticelines::Split(d.text, f.text, f.lineOf, 6, f.lines, [&](const char* row) { return ui.TextW(row, face, f.px) <= maxWide - 2 * padX; });
		f.lineTall = ui.Si(f.px * 1.18f);
		f.h = f.lines * f.lineTall + 2 * padY + (f.bar ? ui.Si(14) : 0);
		if (whole && (maxTall <= 0 || f.h <= maxTall))
			break;
	}
	int widest = 0;
	for (int i = 0; i < f.lines; i++)
		widest = MaxI(widest, ui.TextW(f.text[i], face, f.px));
	f.w = MinI(maxWide, MaxI(f.bar ? ui.Si(260) : 0, widest + 2 * padX));
}

// A server panel's margins. Its controls are placed by the panel's own rules (CH9ServerPanel::CtrlRect).
inline void PanelInsets(cmdui::Ui& ui, int& x, int& y) { x = ui.Si(14), y = ui.Si(10); }

// ---- drawing -----------------------------------------------------------------------------------------------------------------------------
struct Rect
{
	int x0, y0, x1, y1;
};
enum BoxKind
{
	BOX_CLOSE,
	BOX_MIN,
	BOX_ROLL
};
struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}

	// a server's own colour; 0 0 0 is the panels' text colour
	static cmdui::Rgb Col(int r, int g, int b) { return r || g || b ? cmdui::Rgb{(uint8_t)r, (uint8_t)g, (uint8_t)b} : cmdui::TEXT; }

	bool live = true; // a cursor is up, so the boxes can be clicked

	// the "X", "_" and "^" of a title's row; up: the caret's point is up
	void TitleBox(const Rect& b, BoxKind k, bool hot, bool up = true)
	{
		const float w = (float)(b.x1 - b.x0), h = (float)(b.y1 - b.y0), cx = b.x0 + w / 2, cy = b.y0 + h / 2, r = floorf(w * 0.2f) + 1, t = fmaxf(1.5f, ui.S(1.8f));
		const cmdui::Rgb c = hot ? cmdui::ON_ORANGE : cmdui::MUTED;
		const float was = ui.Faded();
		if (!live)
			ui.Fade(was * 0.35f); // no cursor is up: it cannot be clicked now
		kit.Slab((float)b.x0, (float)b.y0, w, h, 4, hot ? cmdui::ORANGE : cmdui::RAISED, hot ? 255 : 200, hot ? &cmdui::ORANGE_HOT : &cmdui::EDGE, 220);
		if (k == BOX_CLOSE)
		{
			ui.Line(cx - r, cy - r, cx + r, cy + r, t, c, 255);
			ui.Line(cx - r, cy + r, cx + r, cy - r, t, c, 255);
		}
		else if (k == BOX_MIN)
			ui.Line(cx - r, cy + r, cx + r, cy + r, t, c, 255);
		else
		{
			const float d = up ? 1.0f : -1.0f;
			ui.Line(cx - r, cy + r * 0.5f * d, cx, cy - r * 0.5f * d, t, c, 255);
			ui.Line(cx, cy - r * 0.5f * d, cx + r, cy + r * 0.5f * d, t, c, 255);
		}
		ui.Fade(was);
	}

	// hot and marked: the key of the row under the mouse and of the one a first click marked. titleEnd: where the title's boxes begin.
	void Menu(const H9MenuDef& d, const MenuFit& f, int x, int y, int w, int h, int hot, int marked, bool rolled, int titleEnd)
	{
		const float x0 = (float)x + f.padX, x1 = (float)x + w - f.padX, row = (float)f.rowTall;
		float cy = (float)y + f.padY;
		kit.Panel((float)x, (float)y, (float)w, (float)h, rolled ? 8.0f : 14.0f, cmdui::PANEL_A, !rolled, true, !rolled);
		const char* title = d.title[0] ? d.title : (rolled ? "MENU" : "");
		if (title[0])
		{
			char fit[H9V_TITLE_LEN + 4];
			ui.Fit(fit, sizeof(fit), title, cmdui::F_DISPLAY, f.title, titleEnd - x0 - ui.S(4), 1.6f);
			ui.Text(x0, cy + row / 2, fit, cmdui::F_DISPLAY, f.title, cmdui::TEXT, 255, cmdui::AL_LEFT, 1.6f, true, false);
		}
		if (rolled)
			return;
		if (d.title[0])
		{
			cy += row;
			ui.Rect(x0, floorf(cy + row / 8), x1 - x0, 1, cmdui::LINE, 255);
			ui.Rect(x0, floorf(cy + row / 8), ui.S(28), 1, cmdui::ORANGE, 255);
			cy += f.rowTall / 3;
		}
		for (int i = 0; i < d.numRows; i++)
		{
			const H9MenuRow& r = d.rows[i];
			if (r.flags & H9V_ROW_GAP)
				cy += f.rowTall / 2;
			const bool keyed = r.key >= 1 && r.key <= 10;
			const bool pressable = keyed && (d.keys & (1 << (r.key - 1))) != 0 && (r.flags & H9V_ROW_OFF) == 0;
			const bool under = pressable && (r.key == hot || r.key == marked), on = (r.flags & H9V_ROW_HOT) != 0;
			const bool dim = !pressable || (r.flags & H9V_ROW_DIM) != 0;
			const float rh = row - fmaxf(2, ui.S(4)), mid = cy + rh / 2;
			if (keyed || on)
			{
				cmdui::Pt p[8];
				const int n = kit.Shape(p, x0, cy, x1 - x0, rh, 6, 6);
				if (under)
				{
					ui.Poly(p, n, r.key == marked ? cmdui::ORANGE_DIM : cmdui::RAISED, r.key == marked ? 190 : 240);
					ui.Outline(p, n, ui.Hair(), cmdui::ORANGE, 255);
				}
				else if (on)
				{
					ui.Poly(p, n, cmdui::PURPLE_DEEP, 90);
					ui.Outline(p, n, ui.Hair(), cmdui::PURPLE, 200);
				}
				else if (r.flags & H9V_ROW_RED)
					ui.Poly(p, n, cmdui::BAD, 34);
				else
					ui.Poly(p, n, cmdui::SURFACE, ui.Ground(dim ? 90 : 170));
			}
			float lx = x0 + ui.S(8);
			if (keyed)
			{
				char num[4];
				snprintf(num, sizeof(num), "%d", r.key % 10);
				const float side = floorf(row * 0.7f), kw = (float)KeyWide(ui, f);
				const cmdui::Rgb fill = under ? cmdui::ORANGE : (on ? cmdui::PURPLE_DEEP : (dim ? cmdui::SURFACE : cmdui::RAISED));
				const cmdui::Rgb edge = under ? cmdui::ORANGE : (on ? cmdui::PURPLE : (dim ? cmdui::LINE : cmdui::EDGE));
				kit.Slab(lx, mid - side / 2, kw, side, 4, fill, 255, &edge, 255);
				ui.Text(lx + kw / 2, mid, num, cmdui::F_MONO, KeyPx(f), under ? cmdui::ON_ORANGE : (dim ? cmdui::FAINT : cmdui::TEXT), 255, cmdui::AL_CENTRE, 0, true, false);
				lx += kw + ui.S(12);
			}
			const float rx = x1 - ui.S(8);
			float dw = 0;
			if (r.detail[0])
			{
				dw = ui.TextW(r.detail, cmdui::F_BODY_MED, f.detail) + ui.S(14);
				ui.Text(rx, mid, r.detail, cmdui::F_BODY_MED, f.detail, dim ? cmdui::FAINT : (under ? cmdui::TEXT : cmdui::MUTED), 255, cmdui::AL_RIGHT, 0, true, false);
			}
			const cmdui::Rgb c = (r.flags & H9V_ROW_RED) ? cmdui::BAD : (keyed ? (dim ? cmdui::FAINT : cmdui::TEXT) : cmdui::MUTED);
			char fit[H9V_ROW_TEXT + 4];
			ui.Fit(fit, sizeof(fit), r.label, cmdui::F_BODY, f.px, rx - dw - lx);
			ui.Text(lx, mid, fit, cmdui::F_BODY, f.px, c, 255, cmdui::AL_LEFT, 0, true, false);
			cy += row;
		}
		if (f.footer)
			ui.Text(x0, y + h - f.padY - row / 2, d.footer, cmdui::F_BODY_MED, f.detail, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false, x1 - x0);
	}

	void Notice(const H9NoticeDef& d, const NoticeFit& f, int x, int y)
	{
		const cmdui::Rgb own = Col(d.r, d.g, d.b);
		if (f.slab)
		{
			const bool strong = d.style != H9V_NOTICE_TEXT;
			kit.Slab((float)x, (float)y, (float)f.w, (float)f.h, 8, cmdui::BG, strong ? 222 : 170, strong ? &cmdui::EDGE : nullptr, 230);
			if (strong)
				ui.Rect(x + ui.S(8), (float)y, f.w - ui.S(8), fmaxf(2, ui.S(2)), own, 230);
		}
		if (f.iconW > 0)
			ui.Icon(f.icon, x + ui.S(16), y + (f.lines * f.lineTall + 2 * ui.S(9)) / 2 - ui.S(13), ui.S(26), own);
		float cy = y + ui.S(f.slab ? 9.0f : 2.0f);
		for (int i = 0; i < f.lines; i++)
		{
			int r = d.r, g = d.g, b = d.b;
			h9noticelines::Colour(d.lines, f.lineOf[i], r, g, b);
			ui.Text(x + (f.w + f.iconW) / 2.0f, cy + f.lineTall / 2.0f, f.text[i], NoticeFace(d), f.px, Col(r, g, b), 255, cmdui::AL_CENTRE, 0, true, true);
			cy += f.lineTall;
		}
		if (f.bar)
			kit.SegBar(x + ui.S(20), cy + ui.S(5), f.w - ui.S(40), ui.S(7), d.value / 1000.0f, own);
	}

	// A control's text at the largest size its box has room for, cut with dots only when the smallest does not fit.
	void Label(const Rect& b, const char* s, int font, int align, cmdui::Rgb c)
	{
		static const float px[4] = {21, 15, 18, 30};
		static const int face[4] = {cmdui::F_BODY, cmdui::F_DISPLAY, cmdui::F_BODY_MED, cmdui::F_DISPLAY};
		const int k = font >= 0 && font < 4 ? font : 0;
		const float w = (float)(b.x1 - b.x0), h = (float)(b.y1 - b.y0), track = k == H9V_FONT_TITLE ? 1.4f : 0.0f;
		float p = floorf(fminf(px[k], h / ui.S(1) * 0.95f));
		while (p > 13 && ui.TextW(s, face[k], p, track) > w)
			p -= 1;
		p = fmaxf(p, 11);
		char fit[H9V_CTRL_TEXT + 12];
		ui.Fit(fit, sizeof(fit), s, face[k], p, w + 1, track);
		const float ax = align == 1 ? (b.x0 + b.x1) / 2.0f : (float)(align == 2 ? b.x1 : b.x0);
		ui.Text(ax, (b.y0 + b.y1) / 2.0f, fit, face[k], p, c, 255, align == 1 ? cmdui::AL_CENTRE : (align == 2 ? cmdui::AL_RIGHT : cmdui::AL_LEFT), track, true, false);
	}

	// A button's words without the number of its own key before them ("1. Yes" on key 1): the key stands in its box already
	static const char* Words(const H9CtrlDef& c)
	{
		char own[8];
		const int n = snprintf(own, sizeof(own), "%d. ", c.key % 10);
		return c.key >= 1 && c.key <= 10 && 0 == strncmp(c.text, own, n) ? c.text + n : c.text;
	}

	void Control(const H9CtrlDef& c, const Rect& b, bool title, bool hot, bool marked)
	{
		const bool off = (c.flags & 2) != 0;
		const float x = (float)b.x0, y = (float)b.y0, w = (float)(b.x1 - b.x0), h = (float)(b.y1 - b.y0);
		cmdui::Rgb col = c.a > 0 ? cmdui::Rgb{(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b} : cmdui::TEXT;
		if (off)
			col = cmdui::FAINT;
		if (c.type == H9V_CTRL_PROGRESS)
			kit.SegBar(x, y, w, h, c.value / 1000.0f, c.a > 0 ? col : cmdui::ORANGE);
		else if (c.type == H9V_CTRL_IMAGE)
			kit.Slab(x, y, w, h, 6, cmdui::SURFACE, 150);
		else if (c.type == H9V_CTRL_LABEL)
		{
			Label(b, c.text, c.font, c.align, col);
			if (title)
				ui.Rect(x, y + h, w, 1, cmdui::LINE, 255);
		}
		else if (c.type == H9V_CTRL_BUTTON)
		{
			const bool lit = !off && (hot || marked);
			kit.Slab(x, y, w, h, 6, lit ? (marked ? cmdui::ORANGE_HOT : cmdui::ORANGE) : (off ? cmdui::SURFACE : cmdui::RAISED), off ? 120 : 235,
				lit ? &cmdui::ORANGE_HOT : (off ? &cmdui::LINE : &cmdui::EDGE), 255);
			if (lit)
				col = cmdui::ON_ORANGE;
			Rect in = {b.x0 + ui.Si(8), b.y0, b.x1 - ui.Si(8), b.y1};
			if (c.key >= 1 && c.key <= 10)
			{
				char num[4];
				snprintf(num, sizeof(num), "%d", c.key % 10);
				const float side = floorf(h * 0.72f), px = fminf(15, side / ui.S(1) * 0.72f);
				kit.Slab(x + ui.S(6), y + (h - side) / 2, side, side, 4, cmdui::BG, lit ? 90 : 255, lit ? &cmdui::ON_ORANGE : &cmdui::EDGE, 255);
				ui.Text(x + ui.S(6) + side / 2, y + h / 2, num, cmdui::F_MONO, px, lit ? cmdui::ON_ORANGE : (off ? cmdui::FAINT : cmdui::ORANGE), 255, cmdui::AL_CENTRE, 0, true, false);
				in.x0 = (int)(x + ui.S(6) + side + ui.S(8));
			}
			Label(in, Words(c), c.font == H9V_FONT_TITLE ? H9V_FONT_TEXT : c.font, 1, col);
		}
	}

	void PanelBack(int x, int y, int w, int h, bool rolled)
	{
		kit.Panel((float)x, (float)y, (float)w, (float)h, rolled ? 8.0f : 12.0f, cmdui::PANEL_A, !rolled && h > ui.S(60), true, !rolled);
	}
};
} // namespace h9panel
