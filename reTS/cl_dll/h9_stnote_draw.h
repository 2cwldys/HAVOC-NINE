// ---- H9 Strategy notices: the drawing --------------------------------------------------------------------------------------------------------
// The toasts and the history list (h9_stnote_calc.h is what they are and where they go), in the look of H9's panels: the dark slab, the
// thin frame and the corner brackets of the Strategy window and the ARP context menu, a rail at the left in the colour of the side the notice
// is about, a pixel icon in a square, the title in capitals, the detail under it, and a thin bar along the bottom for the time it has left.
// An alert's frame flashes red as it comes; a toast that counts up flashes once.
//
// No engine: it draws through a Canvas, which is the engine's blended fill and the HUD font in the game (h9_stnote.cpp) and a recorder in the
// previews (tests\render_stnote.cpp). The purples go through the player's theme colour in the game's canvas, as every H9 panel's do.
// Every colour, alpha and piece of chrome is a token of Style: a new design of H9's panels restyles the notices by its tokens alone.
#pragma once

#include "h9_stnote_calc.h"

namespace h9note
{
struct Canvas
{
	virtual ~Canvas() {}
	virtual void Fill(int x, int y, int w, int h, int r, int g, int b, int a) = 0;
	virtual void Text(int x, int y, int maxX, const char* s, int r, int g, int b, int a) = 0; // stops before a glyph crosses maxX
	virtual int TextW(const char* s) = 0;
	virtual int CharH() = 0;
	virtual int Width() = 0;
	virtual int Height() = 0;
};

struct Col
{
	int r, g, b;
};

// The look, as tokens: every colour, alpha and piece of chrome the toasts and the history are drawn with. The painter takes a Style, so a new
// design of H9's panels restyles the notices by giving another one (or changing DefaultStyle), never by touching the drawing. The shipped
// tokens are H9's purples (the game's canvas moves them to the player's cl_h9_vgui_color) with amber and red for the priorities.
struct Style
{
	Col dark = {14, 10, 24};      // the slab
	Col head = {34, 22, 56};      // the icon's square, the history's heading band, the life bar's track
	Col rail = {133, 98, 178};    // an info toast's frame, the separators
	Col lit = {182, 145, 234};    // the brackets, the headings
	Col det = {166, 154, 192};    // quieter text: ages, the "+N more" line, a collapsed toast's detail
	Col txt = {235, 230, 245};    // the detail
	Col white = {255, 255, 255};
	Col warn = {240, 190, 84};    // a warning: its title, its frame, its wash; the unseen count
	Col alert = {240, 92, 84};    // an alert: its frame, its flash
	Col alertTitle = {255, 120, 110};
	Col alertIcon = {255, 140, 130};
	Col good = {120, 214, 140};   // good news: its title
	Col side1 = {90, 150, 235};   // MSR (h9_strategy_calc.h MSR)
	Col side2 = {226, 92, 72};    // INS
	Col side3 = {240, 216, 36};   // sides 3 and 4 (h9_strategy_calc.h SIDE3_MAP, SIDE4_MAP)
	Col side4 = {112, 200, 58};
	Col badge = {138, 66, 196};   // the count badge, the NOTICES button while open: the player's colour
	int slabA = 222;              // the slab's alpha
	int frameA = 150, frameHotA = 200; // the frame: info, warning and alert
	int washA = 18, washFlashA = 70, infoFlashA = 55; // the priority's wash over the slab, and its flash
	int iconBoxA = 235, iconFrameA = 150;
	int ruleA = 90;               // the line under the title
	int trackA = 200, lifeA = 210; // the life bar
	int historyA = 228;           // the history panel's slab
	bool brackets = true;         // H9's corner brackets
	bool lifeBar = true;
	bool boldTitles = true;       // the title drawn twice, a pixel apart
	bool upperTitles = true;

	Col SideCol(int side) const { return side == 1 ? side1 : (side == 2 ? side2 : (side == 3 ? side3 : (side == 4 ? side4 : lit))); }
	// The accent (the rail, the icon): the side's colour; a note about no side takes its priority's.
	Col Accent(const Note& n) const
	{
		if (n.side >= 1 && n.side <= 4)
			return SideCol(n.side);
		return n.Level() >= LEVEL_ALERT ? alert : (n.Level() == LEVEL_WARN ? warn : ((n.flags & F_GOOD) ? good : lit));
	}
	// The title: red for an alert, amber for a warning, green for good news, else the text's colour.
	Col TitleCol(const Note& n) const
	{
		if (n.Level() >= LEVEL_ALERT)
			return alertTitle;
		if (n.Level() == LEVEL_WARN)
			return warn;
		return (n.flags & F_GOOD) ? good : txt;
	}
	Col FrameCol(const Note& n) const { return n.Level() >= LEVEL_ALERT ? alert : (n.Level() == LEVEL_WARN ? warn : rail); }
};

inline const Style& DefaultStyle()
{
	static const Style s;
	return s;
}

// ---- the icons: 11 x 11 dots each, drawn in whole pixels ------------------------------------------------------------------------------------
struct Icon
{
	const char* rows[ICON_DOTS];
};

inline const Icon& IconOf(int kind)
{
	static const Icon icons[K_COUNT] = {
		// K_INFO
		{{"   #####   ", "  #     #  ", " #   #   # ", "#         #", "#   ##    #", "#    #    #", "#    #    #", "#   ###   #", " #       # ",
			"  #     #  ", "   #####   "}},
		// K_VEHICLE: a tank
		{{"           ", "           ", "   #####   ", "   ########", "   #####   ", " ######### ", "###########", "# # # # # #", " ######### ",
			"           ", "           "}},
		// K_BUILDING: a bunker
		{{"     #     ", "   #####   ", " ######### ", "###########", " #       # ", " # ## ## # ", " # ## ## # ", " #       # ", " #  ###  # ",
			" #  # #  # ", " ######### "}},
		// K_ATTACK: the warning triangle
		{{"     #     ", "    ###    ", "    # #    ", "   # # #   ", "   # # #   ", "  #  #  #  ", "  #     #  ", " #   #   # ", " #       # ",
			"###########", "           "}},
		// K_ZONE: a flag
		{{" #         ", " ########  ", " ######### ", " ########  ", " #######   ", " #         ", " #         ", " #         ", " #         ",
			" #         ", "###        "}},
		// K_NODE: the node's diamond
		{{"     #     ", "    # #    ", "   #   #   ", "  #  #  #  ", " #  ###  # ", "#  #####  #", " #  ###  # ", "  #  #  #  ", "   #   #   ",
			"    # #    ", "     #     "}},
		// K_CREDITS: a coin with the credit sign
		{{"   #####   ", "  #     #  ", " #   #   # ", " #  ###  # ", " # #  #  # ", " # #  #  # ", " # #  #  # ", " #  ###  # ", " #   #   # ",
			"  #     #  ", "   #####   "}},
		// K_RESEARCH: a flask
		{{"   #####   ", "    # #    ", "    # #    ", "    # #    ", "   #   #   ", "  #     #  ", " #       # ", " # ##### # ", "#  #####  #",
			"# ####### #", " ######### "}},
		// K_FACTORY: a gear
		{{"    ###    ", " ## ### ## ", " ######### ", "  ##   ##  ", "###     ###", "###     ###", "###     ###", "  ##   ##  ", " ######### ",
			" ## ### ## ", "    ###    "}},
		// K_SQUAD: three soldiers
		{{"    ###    ", "    ###    ", "##   #   ##", "##  ###  ##", " # ##### # ", "### ### ###", "### ### ###", "### # # ###", "#   # #   #",
			"    # #    ", "           "}},
		// K_COMMAND: the commander's star
		{{"     #     ", "     #     ", "    ###    ", "###########", " ######### ", "  #######  ", "   #####   ", "  ### ###  ", "  ##   ##  ",
			" ##     ## ", " #       # "}},
		// K_VOTE: the ballot box
		{{"        ## ", "       ##  ", "  #   ##   ", "  ## ##    ", "   ###     ", "    #      ", "###########", "#         #", "#  #####  #",
			"#         #", "###########"}},
		// K_LANCE: the beam into its ring
		{{"     #     ", "     #     ", "     #     ", "   #####   ", "  #  #  #  ", " #   #   # ", "#### # ####", " #       # ", "  #     #  ",
			"   #####   ", "           "}},
		// K_MEDIC: the cross
		{{"           ", "    ###    ", "    ###    ", "    ###    ", " ######### ", " ######### ", " ######### ", "    ###    ", "    ###    ",
			"    ###    ", "           "}},
		// K_RESPAWN: a soldier
		{{"    ###    ", "    ###    ", "     #     ", "  #######  ", " #  ###  # ", " #  ###  # ", "    ###    ", "   ## ##   ", "   #   #   ",
			"  ##   ##  ", "           "}},
		// K_MATCH: the trophy
		{{" ######### ", "## ##### ##", "#  #####  #", "## ##### ##", "   #####   ", "    ###    ", "     #     ", "     #     ", "    ###    ",
			"   #####   ", "           "}},
		// K_TRUCK: the command truck
		{{"           ", "           ", "######     ", "###### ##  ", "###### # # ", "###### ####", "###########", "###########", " ##     ## ",
			" ##     ## ", "           "}},
		// K_DENIED: the circle and its bar
		{{"   #####   ", "  #     #  ", " #     ### ", "#     ### #", "#    ###  #", "#   ###   #", "#  ###    #", "# ###     #", " ###     # ",
			"  #     #  ", "   #####   "}},
		// K_KIT: a crate
		{{"           ", " ######### ", " ##     ## ", " # #   # # ", " #  # #  # ", " #   #   # ", " #  # #  # ", " # #   # # ", " ##     ## ",
			" ######### ", "           "}},
		// K_REQUEST: a speech bubble
		{{"           ", " ######### ", "#         #", "# ####### #", "#         #", "# #####   #", "#         #", " ######### ", "   ##      ",
			"  #        ", "           "}},
		// K_DEMOLITION: a charge with its fuse
		{{"        # #", "       #   ", "      #  # ", "   ###     ", "  #####    ", " #######   ", " #######   ", " #######   ", " #######   ",
			"  #####    ", "   ###     "}},
		// K_MORE: a plus over a stack
		{{"           ", "     #     ", "     #     ", "  #######  ", "     #     ", "     #     ", "           ", " ######### ", "           ",
			"###########", "           "}},
		// K_HEADSHOT: a skull
		{{"   #####   ", "  #######  ", " ######### ", " ##  #  ## ", " ##  #  ## ", " ######### ", "  ### ###  ", "   #####   ", "   # # #   ",
			"   #####   ", "           "}},
	};
	return icons[kind >= 0 && kind < K_COUNT ? kind : K_INFO];
}

// ---- text --------------------------------------------------------------------------------------------------------------------------------

inline void Upper(const char* s, char* out, int cap)
{
	int i = 0;
	for (; s[i] && i < cap - 1; i++)
		out[i] = (s[i] >= 'a' && s[i] <= 'z') ? (char)(s[i] - 32) : s[i];
	out[i] = 0;
}

// The text in at most `max` rows no wider than w, broken at spaces (a word wider than a row is cut); the last row ends in ".." when the text
// goes on past it. Returns the rows used.
template <typename Measure>
inline int Wrap(const char* text, int w, char out[][DETAIL_LEN], int max, Measure measure)
{
	int rows = 0;
	const char* p = text;
	while (*p == ' ')
		p++;
	while (*p && rows < max)
	{
		// the longest run that fits, ending at a space if there is one
		char buf[DETAIL_LEN];
		int n = 0, lastSpace = -1;
		while (p[n] && n < DETAIL_LEN - 1)
		{
			buf[n] = p[n];
			buf[n + 1] = 0;
			if (measure(buf) > w)
				break;
			if (p[n] == ' ')
				lastSpace = n;
			n++;
		}
		int take = n;
		if (p[n] && lastSpace > 0)
			take = lastSpace;
		if (take <= 0)
			take = n > 0 ? n : 1;
		Copy(out[rows], DETAIL_LEN, "");
		memcpy(out[rows], p, take);
		out[rows][take] = 0;
		p += take;
		while (*p == ' ')
			p++;
		rows++;
		if (rows == max && *p)
		{
			// more than fits: the last row ends in ".."
			char* row = out[rows - 1];
			int len = (int)strlen(row);
			while (len > 0)
			{
				char t[DETAIL_LEN + 3];
				snprintf(t, sizeof(t), "%s..", row);
				if (measure(t) <= w)
				{
					Copy(row, DETAIL_LEN, t);
					break;
				}
				row[--len] = 0;
			}
		}
	}
	return rows;
}

// How many history lines fit a panel of height h (for the scroll).
inline int HistoryRows(const Metrics& m, int h, bool hint)
{
	const int headH = m.line + m.vpad;
	const int hintH = hint ? m.line + m.vpad : 0;
	const int rowH = 2 * m.line + m.vpad;
	const int room = h - headH - m.vpad - hintH - m.vpad;
	return room > 0 ? room / rowH : 0;
}

// The height of a history panel that shows `rows` lines, with a hint line.
inline int HistoryHeight(const Metrics& m, int rows)
{
	return (m.line + m.vpad) + m.vpad + rows * (2 * m.line + m.vpad) + m.vpad + (m.line + m.vpad);
}

// ---- the painter -------------------------------------------------------------------------------------------------------------------------

struct Painter
{
	Canvas& cv;
	Metrics m;
	Style st;

	Painter(Canvas& c, const Metrics& mt, const Style& style = DefaultStyle()) : cv(c), m(mt), st(style) {}

	static int A(float a, float k)
	{
		const int v = (int)(a * k + 0.5f);
		return v < 0 ? 0 : (v > 255 ? 255 : v);
	}
	void Box(int x, int y, int w, int h, const Col& c, int a) { cv.Fill(x, y, w, h, c.r, c.g, c.b, a); }
	void Frame(int x, int y, int w, int h, const Col& c, int a)
	{
		Box(x, y, w, 1, c, a);
		Box(x, y + h - 1, w, 1, c, a);
		Box(x, y, 1, h, c, a);
		Box(x + w - 1, y, 1, h, c, a);
	}
	// the corner brackets of H9's panels, at the right two corners (the rail stands at the left)
	void Brackets(int x, int y, int w, int h, const Col& c, int a, bool left)
	{
		const int len = MaxI(6, m.ch * 2 / 3), t = m.s >= 1.4f ? 3 : 2;
		const int R = x + w, B = y + h;
		Box(R + 1 - len, y - 1, len, t, c, a);
		Box(R - t + 1, y - 1, t, len, c, a);
		Box(R + 1 - len, B - t + 1, len, t, c, a);
		Box(R - t + 1, B + 1 - len, t, len, c, a);
		if (left)
		{
			Box(x - 1, y - 1, len, t, c, a);
			Box(x - 1, y - 1, t, len, c, a);
			Box(x - 1, B - t + 1, len, t, c, a);
			Box(x - 1, B + 1 - len, t, len, c, a);
		}
	}
	void Txt(int x, int y, int maxX, const char* s, const Col& c, int a) { cv.Text(x, y, maxX, s, c.r, c.g, c.b, a); }
	void Bold(int x, int y, int maxX, const char* s, const Col& c, int a)
	{
		cv.Text(x, y, maxX, s, c.r, c.g, c.b, a);
		if (st.boldTitles)
			cv.Text(x + 1, y, maxX + 1, s, c.r, c.g, c.b, a);
	}
	// a title as the style writes it (in capitals as shipped)
	void Title(const char* s, char* out, int cap) const
	{
		if (st.upperTitles)
			Upper(s, out, cap);
		else
			Copy(out, cap, s);
	}

	void DrawIcon(int kind, int x, int y, int px, const Col& c, int a)
	{
		const Icon& ic = IconOf(kind);
		for (int ry = 0; ry < ICON_DOTS; ry++)
		{
			const char* row = ic.rows[ry];
			for (int rx = 0; rx < ICON_DOTS && row[rx]; rx++)
			{
				if (row[rx] != '#')
					continue;
				// a run of dots is one fill
				int run = 1;
				while (rx + run < ICON_DOTS && row[rx + run] == '#')
					run++;
				Box(x + rx * px, y + ry * px, run * px, px, c, a);
				rx += run - 1;
			}
		}
	}

	// The count badge at the right of a title: "x3" in the player's band colour. Returns its left edge.
	int Badge(int right, int y, int count, int a)
	{
		char t[12];
		snprintf(t, sizeof(t), "x%d", count);
		const int tw = cv.TextW(t), bw = tw + m.pad, bh = m.ch + 2;
		const int bx = right - bw;
		Box(bx, y - 1, bw, bh, st.badge, A(220, a / 255.0f));
		Txt(bx + (bw - tw) / 2, y, bx + bw, t, st.white, a);
		return bx;
	}

	// The detail rows a toast of width w wants (1 or 2).
	int RowsFor(const Toast& x, int w)
	{
		char rows[2][DETAIL_LEN];
		const int textW = w - m.rail - m.pad - m.icon - m.pad - m.pad;
		Canvas* c = &cv;
		const int n = Wrap(x.shown, textW, rows, 2, [c](const char* s) { return c->TextW(s); });
		return n < 1 ? 1 : n;
	}

	// One toast at (x, y), w wide; `alpha` 0-1, `slide` 0-1 (in from the right), `flash` 0-1.
	void Toast1(const Toast& t, int x, int y, int w, bool compact, float alpha, float slide, float flash, float life)
	{
		if (alpha <= 0.0f)
			return;
		const Note& n = t.note;
		x += (int)((1.0f - slide) * w * 0.45f);
		char rows[2][DETAIL_LEN];
		const int textX = x + m.rail + m.pad + (compact ? 0 : m.icon + m.pad);
		const int right = x + w - m.pad;
		Canvas* c = &cv;
		int nRows = compact ? 0 : Wrap(t.shown, right - textX, rows, 2, [c](const char* s) { return c->TextW(s); });
		if (!compact && nRows < 1)
		{
			nRows = 1;
			rows[0][0] = 0;
		}
		const int h = ToastH(m, nRows, compact);
		const Col acc = st.Accent(n), fr = st.FrameCol(n), tc = st.TitleCol(n);
		const float k = alpha;

		// the slab, the frame, a wash of the priority's colour as it flashes
		Box(x, y, w, h, st.dark, A((float)st.slabA, k));
		if (n.Level() >= LEVEL_WARN)
			Box(x, y, w, h, fr, A(st.washA + st.washFlashA * flash, k));
		else if (flash > 0.0f)
			Box(x, y, w, h, st.lit, A(st.infoFlashA * flash, k));
		Frame(x, y, w, h, fr, A((float)(n.Level() >= LEVEL_WARN ? st.frameHotA : st.frameA), k));
		if (flash > 0.0f && n.Level() >= LEVEL_ALERT)
			Frame(x - 1, y - 1, w + 2, h + 2, st.alert, A(230 * flash, k));
		if (st.brackets)
			Brackets(x, y, w, h, n.Level() >= LEVEL_WARN ? fr : st.lit, A(255, k), false);
		Box(x, y, m.rail, h, acc, A(255, k));

		if (compact)
		{
			// one row: the title, then as much of the detail as fits
			char head[TITLE_LEN];
			Title(n.title, head, sizeof(head));
			const int ty = y + (m.line + m.vpad - m.ch) / 2;
			int bx = right;
			if (t.count > 1)
				bx = Badge(right, ty, t.count, A(255, k)) - m.pad / 2;
			Bold(textX, ty, bx, head, tc, A(255, k));
			const int dx = textX + cv.TextW(head) + 1 + m.pad;
			if (dx < bx)
				Txt(dx, ty, bx, t.shown, st.det, A(255, k));
		}
		else
		{
			// the icon's square
			const int ix = x + m.rail + m.pad, iy = y + m.vpad;
			Box(ix, iy, m.icon, m.icon, st.head, A((float)st.iconBoxA, k));
			Frame(ix, iy, m.icon, m.icon, acc, A((float)st.iconFrameA, k));
			const int ip = (m.icon - m.ipx * ICON_DOTS) / 2;
			DrawIcon(n.kind, ix + ip, iy + ip, m.ipx, n.Level() >= LEVEL_ALERT ? st.alertIcon : acc, A(255, k));

			// the title in capitals, the count at its right, the detail under it
			char head[TITLE_LEN];
			Title(n.title, head, sizeof(head));
			const int ty = y + m.vpad + (m.line - m.ch) / 2;
			int bx = right;
			if (t.count > 1)
				bx = Badge(right, ty, t.count, A(255, k)) - m.pad / 2;
			Bold(textX, ty, bx, head, tc, A(255, k));
			Box(textX, y + m.vpad + m.line - 1, right - textX, 1, st.rail, A((float)st.ruleA, k));
			for (int r = 0; r < nRows; r++)
				Txt(textX, ty + m.line * (r + 1), right, rows[r], st.txt, A(255, k));
		}

		// the time it has left: a thin bar along the bottom
		if (!st.lifeBar)
			return;
		const int by = y + h - m.bar - 1, bw = w - m.rail - 2;
		Box(x + m.rail, by, bw, m.bar, st.head, A((float)st.trackA, k));
		const int lw = (int)(bw * life);
		if (lw > 0)
			Box(x + m.rail, by, lw, m.bar, acc, A((float)st.lifeA, k));
	}

	// The stack: the toasts of the feed, newest on top, in the column; the "+N" line under them when some had no room. `dt` slides them.
	// Returns the bottom of what it drew (0 for nothing).
	int Stack(Feed& f, const Column& col, float now, float dt)
	{
		if (!col.ok)
			return 0;
		int order[SHOW_MAX];
		const int n = f.Order(now, order);
		if (n <= 0)
			return 0;
		int rows[SHOW_MAX], ys[SHOW_MAX];
		bool compact[SHOW_MAX];
		for (int k = 0; k < n; k++)
			rows[k] = RowsFor(f.t[order[k]], col.w);
		int hidden = 0;
		const int shown = h9note::Stack(m, col, rows, n, ys, compact, hidden);
		int bottom = 0;
		for (int k = 0; k < shown; k++)
		{
			Toast& t = f.t[order[k]];
			t.y = Follow(t.y, (float)ys[k], dt);
			const int y = col.y + (int)(t.y + 0.5f);
			Toast1(t, col.x, y, col.w, compact[k], Alpha(t, now), SlideIn(t, now), Flash(t, now), LifeLeft(t, now));
			bottom = y + ToastH(m, rows[k], compact[k]);
		}
		for (int k = shown; k < n; k++)
			f.t[order[k]].y = -1.0f; // comes in again from its place when there is room
		if (hidden > 0)
		{
			char t[48];
			snprintf(t, sizeof(t), "+%d more  (st_notices)", hidden);
			const int y = bottom + m.gap / 2;
			Txt(col.x + col.w - m.pad - cv.TextW(t), y, col.x + col.w, t, st.det, 230);
			bottom = y + m.ch;
		}
		return bottom;
	}

	// The history: a panel in `r` with a heading, then the lines newest first, each its icon, its title in the priority's colour, how long
	// ago at the right, the detail under it; `first` lines are scrolled past. `hint` is the line at the bottom.
	void History(const Feed& f, const Rect& r, float now, int first, const char* hint, bool panel)
	{
		if (panel)
		{
			Box(r.x, r.y, r.w, r.h, st.dark, st.historyA);
			Frame(r.x, r.y, r.w, r.h, st.rail, 200);
			if (st.brackets)
				Brackets(r.x, r.y, r.w, r.h, st.lit, 255, true);
			Box(r.x, r.y, m.rail, r.h, st.lit, 255);
		}
		const int x0 = r.x + (panel ? m.rail : 0) + m.pad, x1 = r.R() - m.pad;
		int y = r.y + m.vpad;
		// the heading
		const int headH = m.line + m.vpad;
		Box(r.x + (panel ? m.rail : 1), r.y + 1, r.w - (panel ? m.rail : 1) - 1, headH, st.head, 220);
		Bold(x0, y + (m.line - m.ch) / 2, x1, "NOTICES", st.lit, 255);
		char sub[40];
		snprintf(sub, sizeof(sub), "%d", f.nHist);
		Txt(x1 - cv.TextW(sub), y + (m.line - m.ch) / 2, x1 + 1, sub, st.det, 255);
		Box(r.x + (panel ? m.rail : 1), r.y + headH, r.w - (panel ? m.rail : 1) - 1, 1, st.lit, 120);
		y = r.y + headH + m.vpad;
		const int hintH = hint && hint[0] ? m.line + m.vpad : 0;
		const int limit = r.B() - hintH - m.vpad;
		const int rowH = 2 * m.line + m.vpad;
		const int ipx = MaxI(1, (2 * m.line - 4) / ICON_DOTS);
		const int iconSq = ipx * ICON_DOTS + 4;
		if (f.nHist == 0)
			Txt(x0, y, x1, "No notices yet.", st.det, 255);
		for (int i = first < 0 ? 0 : first; i < f.nHist && y + rowH <= limit; i++)
		{
			const Line& l = f.hist[i];
			const Col acc = st.Accent(l.note), tc = st.TitleCol(l.note);
			Box(x0, y, 2, rowH - m.vpad, acc, 255);
			Box(x0 + 4, y + (2 * m.line - iconSq) / 2, iconSq, iconSq, st.head, 230);
			DrawIcon(l.note.kind, x0 + 6, y + (2 * m.line - iconSq) / 2 + 2, ipx, acc, 255);
			const int tx = x0 + 4 + iconSq + m.pad;
			char age[12], head[TITLE_LEN];
			Age(age, sizeof(age), now - l.last);
			Title(l.note.title, head, sizeof(head));
			const int aw = cv.TextW(age);
			int right = x1 - aw - m.pad;
			Txt(x1 - aw, y + (m.line - m.ch) / 2, x1 + 1, age, st.det, 255);
			if (l.count > 1)
				right = Badge(right, y + (m.line - m.ch) / 2, l.count, 255) - m.pad / 2;
			Bold(tx, y + (m.line - m.ch) / 2, right, head, tc, 255);
			Txt(tx, y + m.line + (m.line - m.ch) / 2, x1, l.shown, st.txt, 255);
			y += rowH;
			if (i + 1 < f.nHist && y + rowH <= limit)
				Box(tx, y - m.vpad / 2 - 1, x1 - tx, 1, st.rail, 60);
		}
		if (hintH)
		{
			Box(r.x + (panel ? m.rail : 1), r.B() - hintH, r.w - (panel ? m.rail : 1) - 1, 1, st.rail, 160);
			Txt(x0, r.B() - hintH + (hintH - m.ch) / 2, x1, hint, st.det, 255);
		}
	}

	// The side's status panel at (x, y): the commander, the credits, the zones and the refineries as cells in each side's colour, the
	// tickets, and under them what wants the side (a vote, a mutiny, the respawns cut, the hold to total victory). Returns its height.
	int StatusPanel(const Status& s, int x, int y, int w, float now)
	{
		(void)now;
		const Col us = st.SideCol(s.side), them = s.side <= 2 ? st.SideCol(3 - s.side) : st.alert; // of three or four: whichever leads
		struct RowT
		{
			int kind; // 0 text pair, 1 cells, 2 alert line
			const char* label;
			char value[48];
			Col c;
			int a, b, all;
		};
		RowT rows[10];
		int n = 0;
		auto pair = [&](const char* label, const char* value, const Col& c) {
			RowT& r = rows[n++];
			r.kind = 0;
			r.label = label;
			Copy(r.value, sizeof(r.value), value);
			r.c = c;
		};
		auto cells = [&](const char* label, int a, int b, int all) {
			RowT& r = rows[n++];
			r.kind = 1;
			r.label = label;
			snprintf(r.value, sizeof(r.value), "%d - %d", a, b);
			r.a = a;
			r.b = b;
			r.all = all;
			r.c = st.txt;
		};
		auto line = [&](const char* text, const Col& c) {
			RowT& r = rows[n++];
			r.kind = 2;
			r.label = "";
			Copy(r.value, sizeof(r.value), text);
			r.c = c;
		};
		char v[48];
		snprintf(v, sizeof(v), "%d", s.pool);
		pair("CREDITS", v, st.good);
		cells("ZONES", s.zonesUs, s.zonesThem, s.zones);
		cells("REFINERIES", s.nodesUs, s.nodesThem, s.nodes);
		if (s.flags & S_TICKETS)
		{
			snprintf(v, sizeof(v), "%d", s.tickets);
			pair("TICKETS", v, st.txt);
		}
		if (s.vote > 0)
		{
			snprintf(v, sizeof(v), "COMMANDER VOTE  %ds", s.vote);
			line(v, st.warn);
		}
		if (s.mutiny > 0)
		{
			snprintf(v, sizeof(v), "MUTINY VOTE  %ds", s.mutiny);
			line(v, st.alert);
		}
		if (s.flags & S_NO_BARRACKS)
			line("NO BARRACKS: NOBODY RESPAWNS", st.alert);
		else if (s.flags & S_NO_CREDITS)
			line(s.flags & S_NO_SUPPLIES ? "NO SUPPLIES: NOBODY RESPAWNS" : "NO CREDITS: NOBODY RESPAWNS", st.alert);
		if (s.holdUs >= 0)
		{
			snprintf(v, sizeof(v), "TOTAL VICTORY IN %d:%02d", s.holdUs / 60, s.holdUs % 60);
			line(v, st.good);
		}
		if (s.holdThem >= 0)
		{
			snprintf(v, sizeof(v), "ENEMY VICTORY IN %d:%02d", s.holdThem / 60, s.holdThem % 60);
			line(v, st.alert);
		}

		const int headH = m.line + m.vpad;
		const int cellH = MaxI(3, m.ch / 3);
		int h = headH + m.vpad;
		for (int i = 0; i < n; i++)
			h += rows[i].kind == 1 ? m.line + cellH + m.vpad / 2 : m.line;
		h += m.vpad;
		Box(x, y, w, h, st.dark, st.slabA);
		Frame(x, y, w, h, st.rail, st.frameA);
		if (st.brackets)
			Brackets(x, y, w, h, st.lit, 255, true);
		Box(x, y, m.rail, h, us, 255);
		// the heading: the commander
		const int x0 = x + m.rail + m.pad, x1 = x + w - m.pad;
		Box(x + m.rail, y + 1, w - m.rail - 1, headH, st.head, 220);
		const int hy = y + (headH - m.ch) / 2;
		Bold(x0, hy, x1, "COMMANDER", st.lit, 255);
		char name[NAME_LEN + 8];
		if (!s.commander[0])
			Copy(name, sizeof(name), "(empty)");
		else
			snprintf(name, sizeof(name), "%s%s", s.commander, (s.flags & S_YOU_COMMAND) ? " (you)" : "");
		const int nw = cv.TextW(name);
		const int lw = cv.TextW("COMMANDER") + 1 + m.pad;
		Txt(MaxI(x0 + lw, x1 - nw), hy, x1 + 1, name, (s.flags & S_YOU_COMMAND) ? st.warn : (s.commander[0] ? st.txt : st.det), 255);
		Box(x + m.rail, y + headH, w - m.rail - 1, 1, st.lit, 120);
		int cy = y + headH + m.vpad;
		for (int i = 0; i < n; i++)
		{
			const RowT& r = rows[i];
			const int ty = cy + (m.line - m.ch) / 2;
			if (r.kind == 2)
			{
				Box(x0 - m.pad / 2, cy, 2, m.line - 1, r.c, 255);
				Bold(x0, ty, x1, r.value, r.c, 255);
				cy += m.line;
				continue;
			}
			Txt(x0, ty, x1, r.label, st.det, 255);
			const int vw = cv.TextW(r.value);
			if (r.kind == 0)
				Bold(x1 - vw - 1, ty, x1 + 1, r.value, r.c, 255);
			else
				Txt(x1 - vw, ty, x1 + 1, r.value, r.c, 255);
			cy += m.line;
			if (r.kind == 1)
			{
				// one cell a zone (or node): ours from the left, theirs from the right, the free ones grey between
				const int all = r.all > 0 ? r.all : 1, gap = 1, cw = x1 - x0;
				for (int k = 0; k < all; k++)
				{
					const int cx0 = x0 + cw * k / all, cx1 = x0 + cw * (k + 1) / all - gap;
					const Col& c = k < r.a ? us : (k >= all - r.b ? them : st.head);
					Box(cx0, cy, MaxI(1, cx1 - cx0), cellH, c, k < r.a || k >= all - r.b ? 230 : 200);
				}
				cy += cellH + m.vpad / 2;
			}
		}
		return h;
	}

	// The live lines under the crosshair, centred, one under another: an icon, the text, and the bar with its percent.
	void LiveLines(const Live* slots, float now, int cx, int y)
	{
		const int w = ClampI((int)(380.0f * m.s + 0.5f), 220, MaxI(220, cv.Width() * 40 / 100));
		for (int i = 0; i < LIVE_SLOTS; i++)
		{
			const Live& l = slots[i];
			if (!l.Shown(now))
				continue;
			float a = Clamp01((now - l.start) / RISE);
			if (now > l.until)
				a = a < 1.0f - Clamp01((now - l.until) / FADE) ? a : 1.0f - Clamp01((now - l.until) / FADE);
			if (a <= 0.0f)
				continue;
			const int level = l.flags & 3;
			const Col c = level >= LEVEL_ALERT ? st.alert : (level == LEVEL_WARN ? st.warn : ((l.flags & F_GOOD) ? st.good : st.lit));
			const int barH = l.permille >= 0 ? MaxI(3, m.ch / 3) : 0;
			const int h = m.vpad + m.line + (barH ? barH + m.vpad / 2 : 0) + m.vpad;
			const int x = cx - w / 2;
			Box(x, y, w, h, st.dark, A((float)st.slabA, a));
			Frame(x, y, w, h, level >= LEVEL_WARN ? c : st.rail, A((float)st.frameHotA, a));
			Box(x, y, m.rail, h, c, A(255, a));
			const int ipx = MaxI(1, (m.line - 2) / ICON_DOTS);
			const int ix = x + m.rail + m.pad / 2, iy = y + m.vpad + (m.line - ipx * ICON_DOTS) / 2;
			DrawIcon(l.kind, ix, iy, ipx, c, A(255, a));
			const int tx = ix + ipx * ICON_DOTS + m.pad / 2, x1 = x + w - m.pad;
			char pct[8] = "";
			if (l.permille >= 0)
				snprintf(pct, sizeof(pct), "%d%%", l.permille / 10);
			const int pw = pct[0] ? cv.TextW(pct) : 0;
			const int ty = y + m.vpad + (m.line - m.ch) / 2;
			Txt(tx, ty, x1 - pw - m.pad, l.text, st.txt, A(255, a));
			if (pct[0])
				Bold(x1 - pw - 1, ty, x1 + 1, pct, c, A(255, a));
			if (barH)
			{
				const int by = y + m.vpad + m.line + m.vpad / 2, bw = x1 - tx;
				Box(tx, by, bw, barH, st.head, A(220, a));
				const int fw = bw * l.permille / 1000;
				if (fw > 0)
				{
					Box(tx, by, fw, barH, c, A(235, a));
					Box(tx + fw - 1, by, 1, barH, st.white, A(200, a));
				}
			}
			y += h + m.gap;
		}
	}

	// A plugin's HUD text as an H9 panel where the plugin put it: the slab, the rail and the brackets, its lines in its own colour.
	void HudTextPanel(const HudText& t, float now)
	{
		const float a = HudTextAlpha(t, now);
		if (a <= 0.0f)
			return;
		char lines[12][HUDTEXT_LEN / 4];
		int n = 0, widest = 0;
		const char* p = t.text;
		while (*p && n < 12)
		{
			const char* e = p;
			while (*e && *e != '\n')
				e++;
			int len = (int)(e - p);
			if (len > (int)sizeof(lines[0]) - 1)
				len = (int)sizeof(lines[0]) - 1;
			memcpy(lines[n], p, len);
			lines[n][len] = 0;
			const int w = cv.TextW(lines[n]);
			widest = w > widest ? w : widest;
			n++;
			p = *e ? e + 1 : e;
		}
		while (n > 0 && !lines[n - 1][0])
			n--;
		if (n == 0)
			return;
		const int w = widest + m.rail + 2 * m.pad + 2, h = n * m.line + 2 * m.vpad;
		int x, y;
		HudTextPlace(t, cv.Width(), cv.Height(), w, h, x, y);
		// the plugin's colour: the rail, and the text when it reads on the slab
		const Col c = {t.r, t.g, t.b};
		const bool readable = t.r + t.g + t.b > 240;
		Box(x, y, w, h, st.dark, A((float)st.slabA, a));
		Frame(x, y, w, h, st.rail, A((float)st.frameA, a));
		if (st.brackets)
			Brackets(x, y, w, h, st.lit, A(255.0f, a), false);
		Box(x, y, m.rail, h, readable ? c : st.lit, A(255.0f, a));
		for (int i = 0; i < n; i++)
		{
			const int lw = cv.TextW(lines[i]);
			const int lx = t.x == -1.0f ? x + m.rail + (w - m.rail - lw) / 2 : x + m.rail + m.pad;
			Txt(lx, y + m.vpad + i * m.line + (m.line - m.ch) / 2, x + w, lines[i], readable ? c : st.txt, A(255.0f, a));
		}
	}

	// The kill feed's rows at the top of the column, right-aligned to it: the killer, the weapon (a vehicle's icon before a vehicle's
	// name), the victim, a head mark for a headshot, "+N" for a burst. Returns the height drawn (0 for none).
	int KillRows(const KillFeed& f, const Column& col, float now)
	{
		if (!col.ok)
			return 0;
		const int rowH = m.line + m.vpad / 2 + 2;
		int y = col.y, drawn = 0;
		for (const Kill& x : f.k)
		{
			const float a = KillAlpha(x, now);
			if (a <= 0.0f)
				continue;
			const int right = col.x + col.w;
			const int ipx = MaxI(1, (m.line - 4) / ICON_DOTS);
			char extra[12] = "";
			if (x.count > 1)
				snprintf(extra, sizeof(extra), "+%d", x.count - 1);
			const char* weapon = x.weapon[0] ? x.weapon : ((x.flags & KF_SUICIDE) ? "suicide" : "");
			const bool vehicle = (x.flags & KF_VEHICLE) != 0;
			const bool head = (x.flags & KF_HEADSHOT) != 0;
			// the widths, right to left: [+N] victim [HS] weapon [icon] killer
			const int gap = MaxI(4, m.pad / 2 + 1);
			const int wExtra = extra[0] ? cv.TextW(extra) + gap : 0;
			const int wVictim = cv.TextW(x.victim);
			const int wHead = head ? ipx * ICON_DOTS + gap : 0;
			const int wWeapon = weapon[0] ? cv.TextW(weapon) + gap : 0;
			const int wIcon = vehicle ? ipx * ICON_DOTS + gap : 0;
			const int wKiller = (x.flags & KF_SUICIDE) ? 0 : cv.TextW(x.killer) + gap;
			int w = m.rail + m.pad + wKiller + wIcon + wWeapon + wHead + wVictim + wExtra + m.pad;
			if (w > col.w)
				w = col.w;
			const int x0 = right - w;
			const Col kc = x.killerSide ? st.SideCol(x.killerSide) : st.det;
			const Col vc = x.victimSide ? st.SideCol(x.victimSide) : st.det;
			Box(x0, y, w, rowH, st.dark, A(st.slabA * 0.85f, a));
			Box(x0, y, m.rail, rowH, (x.flags & KF_TEAMKILL) ? st.warn : kc, A(255.0f, a));
			if (now - x.last < 0.4f)
				Box(x0, y, w, rowH, st.lit, A(60.0f * (1.0f - (now - x.last) / 0.4f), a)); // a fresh kill flashes
			int tx = x0 + m.rail + m.pad;
			const int ty = y + (rowH - m.ch) / 2;
			if (wKiller)
			{
				Bold(tx, ty, right, x.killer, kc, A(255.0f, a));
				tx += wKiller;
			}
			if (vehicle)
			{
				DrawIcon(K_VEHICLE, tx, y + (rowH - ipx * ICON_DOTS) / 2, ipx, st.warn, A(255.0f, a));
				tx += wIcon;
			}
			if (wWeapon)
			{
				Txt(tx, ty, right, weapon, (x.flags & KF_TEAMKILL) ? st.warn : st.det, A(255.0f, a));
				tx += wWeapon;
			}
			if (head)
			{
				DrawIcon(K_HEADSHOT, tx, y + (rowH - ipx * ICON_DOTS) / 2, ipx, st.alert, A(255.0f, a));
				tx += wHead;
			}
			Bold(tx, ty, right, x.victim, vc, A(255.0f, a));
			tx += wVictim + gap;
			if (extra[0])
				Bold(tx, ty, right, extra, st.warn, A(255.0f, a));
			y += rowH + 2;
			drawn++;
		}
		return drawn ? y - col.y + m.gap : 0;
	}

	// The Strategy window's part: the NOTICES button at the right of its bottom line (the key N, the word, how many came since the history
	// was last opened, in amber), and while `open` the history over the window's body, scrolled by `first` (kept in range here). Returns the
	// button's rect, for the clicks.
	Rect Tablet(const Feed& f, const Rect& body, const Rect& line, bool open, int& first, float now)
	{
		char count[12] = "";
		if (f.unseen > 0)
			snprintf(count, sizeof(count), "%d", f.unseen > 99 ? 99 : f.unseen);
		const int keyW = cv.TextW("N") + m.pad;
		const int labelW = cv.TextW("NOTICES") + 1;
		const int countW = count[0] ? cv.TextW(count) + m.pad : 0;
		const int w = m.pad / 2 + keyW + m.pad / 2 + labelW + (countW ? m.pad / 2 + countW : 0) + m.pad / 2;
		const int h = MaxI(m.ch + 4, line.h - 6);
		const int x = line.R() - w - m.pad, y = line.y + (line.h - h) / 2 + 1;
		Box(x, y, w, h, open ? st.badge : st.head, 245);
		Frame(x, y, w, h, open ? st.lit : st.rail, 220);
		const int ty = y + (h - m.ch) / 2;
		Box(x + m.pad / 2, y + 2, keyW, h - 4, st.dark, 235);
		Txt(x + m.pad / 2 + (keyW - cv.TextW("N")) / 2, ty, x + m.pad / 2 + keyW, "N", st.lit, 255);
		const int lx = x + m.pad / 2 + keyW + m.pad / 2;
		Bold(lx, ty, lx + labelW, "NOTICES", open ? st.white : st.txt, 255);
		if (countW)
		{
			const int cx = lx + labelW + m.pad / 2;
			Box(cx, y + 2, countW, h - 4, st.warn, 245);
			Txt(cx + m.pad / 2, ty, cx + countW, count, st.dark, 255);
		}
		if (open)
		{
			Box(body.x, body.y, body.w, body.h, st.dark, 250);
			const Rect r = MakeRect(body.x + 2, body.y + 2, body.w - 4, body.h - 4);
			const int rows = HistoryRows(m, r.h, true);
			first = ClampI(first, 0, MaxI(0, f.nHist - rows));
			History(f, r, now, first, "Up, Down or the wheel scroll  --  N or ESC: back to the tab", false);
		}
		return MakeRect(x, y, w, h);
	}
};

} // namespace h9note
