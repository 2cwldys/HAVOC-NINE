// ---- H9 faction window: its layout, drawing, clicks and keys ---------------------------------------------------------------------
// The window of a player's faction over a Canvas, with no engine: h9_faction.cpp gives it a VGUI panel, tests\render_faction.cpp a picture
// and tests\test_faction.cpp nothing but widths. Places and sizes are of a 1280 x 720 screen; Scale() takes them to the real one.
//
// The player moves the window by its title bar, as the inventory window, and sizes it at its edges and corners (Place). A larger window has
// longer lists and more room for names, with the same letters; a smaller one is drawn smaller, down to what a screen of 640 x 480 has.
//
// Draw() draws the frame and notes every place that can be clicked, so what is hit is what is seen. A click or a key gives a command for the
// server (Ui::cmd): it is a wish, and what happens is seen when the server sends the faction again. The buttons that the player's rank cannot
// use are dim here, by the same rules as the server's.
#pragma once

#include "h9_faction_model.h"
#include "h9_windows_calc.h"
#include "h9_arpinv_ui.h" // IRect, ShiftWindow: the windows that a player drags

namespace h9fac
{
enum Font
{
	F11,
	F12,
	F12B,
	F13,
	F13B,
	F14,
	F14B,
	F15,
	F15B,
	F16,
	F19B,
	F21B,
	FONTS
};
struct FontDef
{
	int size;
	bool bold;
};
const FontDef FONT_DEF[FONTS] = {{11, false}, {12, false}, {12, true}, {13, false}, {13, true}, {14, false}, {14, true}, {15, false}, {15, true}, {16, false}, {19, true}, {21, true}};

struct Col
{
	int r, g, b;
};
const Col LIT = {182, 145, 234}, RAIL = {133, 98, 178}, DET = {166, 154, 192}, TXT = {235, 230, 245}, OK = {96, 200, 120}, WARN = {236, 204, 84}, BAD = {236, 96, 96};
const Col NIGHT = {10, 7, 18}, HOT = {110, 84, 150}, EDGE = {76, 58, 104}, OFFLINE = {80, 66, 104}, OFFTEXT = {112, 102, 130};

// The new look (cl_h9_arp_ui): what it draws in a way of its own, in pixels. Places, words, clicks and keys are the same in both looks; the rest of
// the new one is in how its Canvas draws a box, a button and a text (h9_facwin_v2.h).
struct NewLook
{
	virtual void Frame(int x, int y, int w, int h, int bar, int lit) = 0; // the window; lit: the HOLD_* edges under the cursor
	virtual void Title(int x, int yMid, int most, const char* s) = 0;
	virtual void Chip(int right, int yMid, const char* s) = 0;
	virtual void TitleButton(int x, int y, int w, int h, char kind, bool hot) = 0; // '^', 'V', '_', 'X'
	virtual void Box(int x, int y, int w, int h, const Col& fill, int a, const Col& line) = 0;
	virtual void Button(int x, int y, int w, int h, const char* s, bool on, bool hot, const Col& c) = 0;
	virtual void Tab(int x, int y, int w, int h, const char* s, bool on, bool hot) = 0;
	virtual void Tick(int x, int y, int side, bool on, bool live) = 0;
	virtual void Dot(int x, int y, int d, const Col& c) = 0;
	virtual void Bar(int x, int y, int w, int h, int ty, int th) = 0;
	virtual void Rule(int x0, int x1, int y, const Col& c) = 0;
	virtual void Progress(int x, int y, int w, int h, float part, const Col& c) = 0;
	virtual void Warning(int x, int yMid, const Col& c) = 0;
	virtual void Foot(int x, int right, int line, int yMid, const char* s, int most) = 0;
};

struct Canvas
{
	NewLook* look = nullptr; // null: the look of these lines and letters
	float scale = 1.0f; // of the letters: FONT_DEF's sizes times this
	int stopY = 0;      // nothing is drawn from this y down: a window rolled up to its title bar (h9_minimize.h); 0 for none
	virtual void Fill(int x, int y, int w, int h, const Col& c, int a) = 0; // a: 255 hides what is behind
	virtual void Text(int font, int x, int y, const char* s, const Col& c) = 0;
	virtual int TextW(int font, const char* s) = 0;
	virtual int Width() = 0;
	virtual int Height() = 0;
};

// 1 on a screen of 1280 x 720, more on a larger one; on a smaller one the window takes nearly all of it
inline float Scale(int w, int h)
{
	const float a = w / 1280.0f, b = h / 720.0f, s = a < b ? a : b;
	if (s >= 1.0f)
		return s;
	const float c = w / 1020.0f, d = h / 600.0f, t = c < d ? c : d;
	return t < 1.0f ? t : 1.0f;
}

// Where the player has put the window: how far from the middle of the screen, how large (0: as large as it is at first), and on which
// screen. On another screen it is as much larger or smaller as everything else is.
struct Place
{
	int dx, dy, w, h, sw, sh;

	void Clear() { dx = dy = w = h = sw = sh = 0; }
	// As it is kept in cl_h9_faction_place; anything else is the place the window has at first
	void Read(const char* s)
	{
		Place p;
		const int most = 16384;
		if (!s || sscanf(s, "%d %d %d %d %d %d", &p.dx, &p.dy, &p.w, &p.h, &p.sw, &p.sh) != 6 || p.sw < 320 || p.sh < 200 || p.sw > most || p.sh > most || p.w < 0 || p.h < 0 ||
			p.w > most || p.h > most || (p.w == 0) != (p.h == 0) || p.dx < -most || p.dy < -most || p.dx > most || p.dy > most)
			p.Clear();
		*this = p;
	}
	void Write(char* out, int size) const
	{
		out[0] = 0;
		if (sw)
			snprintf(out, size, "%d %d %d %d %d %d", dx, dy, w, h, sw, sh);
	}
};

enum Hold
{
	HOLD_LEFT = 1,
	HOLD_RIGHT = 2,
	HOLD_TOP = 4,
	HOLD_LOW = 8,
	HOLD_ALL = 16 // the title bar: the window moves
};

enum Act
{
	ACT_NONE,
	ACT_TAB,
	ACT_ROW,    // arg: who
	ACT_UP,
	ACT_DOWN,
	ACT_DISMISS,
	ACT_LEADER,
	ACT_INVITE,
	ACT_BOX,    // arg: rank * 8 + right
	ACT_RNAME,  // arg: rank
	ACT_RDEL,
	ACT_RADD,
	ACT_RANK,   // arg: rank
	ACT_RPAY,   // arg: rank
	ACT_PLAQUE,
	ACT_LEAVE,
	ACT_END,
	ACT_FOUND,
	ACT_OWN,    // from the list of all to the player's faction
	ACT_ALL,    // and back
	ACT_SIDE,   // an officer: the members of the side his job puts him on
	ACT_JOIN,   // arg: the invitation's place
	ACT_PERSON, // arg: the person's place
	ACT_MODELS,
	ACT_MODEL,  // arg: the model's place and 1, 0 for none
	ACT_OK,
	ACT_CANCEL,
	ACT_RELROW, // arg: side
	ACT_REL,    // arg: what is done, its place in REL_ACT
	ACT_CLOSE,  // the window
	ACT_MIN,    // the window is minimized (h9_minimize.h)
	ACT_ROLL,   // it is rolled up to its title bar, or down again
	ACT_SCROLL
};

enum Popup
{
	POP_NONE,
	POP_INVITE,
	POP_MODEL,
	// a name is typed
	POP_RADD,
	POP_RNAME,
	POP_FOUND,
	POP_RPAY,   // a number is
	POP_END,
	// yes or no
	POP_DISMISS,
	POP_LEADER,
	POP_LEAVE,
	POP_RDEL,
	POP_JOIN,
	POP_WAR
};

enum
{
	DO_WAR,
	DO_FRIENDS,
	DO_PEACE,
	DO_END,
	DO_ACCEPT,
	DO_REFUSE
};
const char* const REL_ACT[] = {"war", "friends", "peace", "end", "accept", "refuse"};

enum KeyId
{
	FK_NONE,
	FK_ESC,
	FK_ENTER,
	FK_BACK,
	FK_UP,
	FK_DOWN,
	FK_PGUP,
	FK_PGDN
};

const int ROWS = 10;     // members seen at once in the smallest list; factions too, without the sides above them
const int SIDE_ROWS = 7; // factions below the sides
const float ROW = 34;    // a line of a list
const int POP_ROWS = 8;  // people seen at once
const int RANK_NAME_MAX = 20, FACTION_NAME_MAX = 24, PAY_MAX = 7;

struct Hit
{
	int x, y, w, h, act, arg;
};

class Ui
{
public:
	bool own;        // the player's faction is shown, else the list of all
	int tab;         // of his faction: 0 members, 1 ranks, 2 relations
	int relSel;      // the side that is picked
	int relScroll;
	int sel;         // who is picked
	int rsel;        // the rank whose pay is shown, -1 for the player's own
	int scroll, popScroll, allScroll;
	int was;         // 0: nothing is known yet, 1: he was in no faction, 2: in one
	int popup;
	int popArg, popMark;
	char popName[NAME_LEN]; // whom or what the popup is about
	char typed[32];
	int mx, my;
	bool drag;       // the scroll bar is held
	int hold;        // HOLD_*: what is held of the window itself
	Place place;     // stays when the window closes
	bool placed;     // it has been put somewhere else: the engine's part keeps it
	int ax, ay;      // how far it makes room for the others while the player has put it nowhere
	bool wantClose;
	bool wantMin = false;     // its "_" was pressed: the engine's part minimizes it
	bool minimizable = false; // the engine's part says whether it has a "_" and a "^" (cl_h9_minimize)
	bool rolled = false;      // rolled up to its title bar: the rest is neither drawn nor clicked (Roll)
	char cmd[96];    // the command for the server, "" for none
	Hit hit[192];
	int hits;

	Ui()
	{
		place.Clear();
		placed = false;
		Reset();
	}
	void Reset()
	{
		const Place p = place;
		const bool k = placed;
		memset(this, 0, sizeof(*this));
		place = p;
		placed = k;
		mx = my = -1;
		rsel = -1;
	}

	// The model has changed: what is picked and how far the lists are scrolled stay possible
	void Follow(const Model& m)
	{
		if (m.FindMember(sel) < 0)
			sel = m.members ? m.member[0].who : 0;
		if (m.FindRelation(relSel) < 0)
			relSel = m.rels ? m.rel[0].side : 0;
		if (tab == 2 && !m.Relations())
			tab = 0;
		Scrolls(m);
		if (!m.In())
		{
			rsel = -1;
			own = false;
		}
		else if (was == 1)
			own = true; // he has just joined or made it
		was = m.In() ? 2 : 1;
		if ((popup == POP_FOUND || popup == POP_JOIN) == m.In() || (popup == POP_WAR && !m.Relations()) || (popup == POP_MODEL && (!m.Models() || !m.Leader())))
			Close();
	}

	bool Typing() const { return popup >= POP_RADD && popup <= POP_END; }
	bool Listing() const { return popup == POP_INVITE || popup == POP_MODEL; } // something is picked from a list
	int ListSize(const Model& m) const { return popup == POP_MODEL ? m.modelNum + 1 : m.people; }

	// ---- what the player does

	void MouseMove(const Model& m, int x, int y)
	{
		mx = x;
		my = y;
		if (hold)
			HoldTo(x, y);
		else if (drag)
			DragTo(m, y);
	}

	void Release()
	{
		drag = false;
		hold = 0;
	}

	// Rolled up to its title bar where it stands, or down again: a popup that was open goes, and nothing stays held
	void Roll(bool on)
	{
		if (on && !rolled)
			Close();
		rolled = on;
		Release();
	}

	// The title bar in the units of 1280 x 720: all of a window that is rolled up
	static constexpr float BAR = 64;

	// How tall a window full pixels high is on the screen: its title bar alone while it is rolled up
	int Tall(int full) const
	{
		const int bar = Px(BAR);
		return rolled && bar < full ? bar : full;
	}

	void Press(const Model& m, int x, int y)
	{
		mx = x;
		my = y;
		for (int i = hits - 1; i >= 0; i--)
			if (In(hit[i], x, y))
			{
				const Hit h = hit[i];
				if (h.act == ACT_SCROLL)
				{
					drag = true;
					DragTo(m, y);
				}
				else
					Do(m, h.act, h.arg);
				return;
			}
		hold = HoldAt(x, y);
		m_holdX = x;
		m_holdY = y;
		m_from = Rect(m_sw, m_sh);
	}

	void Wheel(const Model& m, int rows)
	{
		if (Listing())
			popScroll = Clamp(popScroll + rows, 0, ListSize(m) - POP_ROWS);
		else if (popup == POP_NONE && !Own(m))
			allScroll = Clamp(allScroll + rows, 0, m.rows - Seen(m));
		else if (popup == POP_NONE && tab == 0)
			scroll = Clamp(scroll + rows, 0, m.members - Rows());
		else if (popup == POP_NONE && tab == 2)
			relScroll = Clamp(relScroll + rows, 0, m.rels - Rows());
	}

	void KeyDown(const Model& m, int key)
	{
		switch (key)
		{
		case FK_ESC:
			if (popup)
				Close();
			else
				wantClose = true;
			break;
		case FK_ENTER:
			if (popup && !Listing())
				Do(m, ACT_OK, 0);
			break;
		case FK_BACK:
			if (Typing() && typed[0])
				typed[strlen(typed) - 1] = 0;
			break;
		case FK_PGUP:
			Wheel(m, -(popup ? POP_ROWS : Rows()));
			break;
		case FK_PGDN:
			Wheel(m, popup ? POP_ROWS : Rows());
			break;
		case FK_UP:
		case FK_DOWN:
			if (popup || !Own(m))
				Wheel(m, key == FK_UP ? -1 : 1);
			else if (tab == 0 && m.members)
			{
				const int i = Clamp(m.FindMember(sel) + (key == FK_UP ? -1 : 1), 0, m.members - 1);
				sel = m.member[i].who;
				if (i < scroll)
					scroll = i;
				else if (i >= scroll + Rows())
					scroll = i - Rows() + 1;
			}
			else if (tab == 2 && m.rels)
			{
				const int i = Clamp(m.FindRelation(relSel) + (key == FK_UP ? -1 : 1), 0, m.rels - 1);
				relSel = m.rel[i].side;
				if (i < relScroll)
					relScroll = i;
				else if (i >= relScroll + Rows())
					relScroll = i - Rows() + 1;
			}
			else if (tab == 1 && m.head.mostPay)
				rsel = Clamp(Chosen(m) + (key == FK_UP ? -1 : 1), 0, m.head.ranks - 1);
			break;
		}
	}

	// The signs a name can have: the server takes no other
	void Char(int c)
	{
		if (!Typing())
			return;
		const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '\'' || c == '.' || c == '&';
		if (popup == POP_RPAY)
		{
			const int k = (int)strlen(typed);
			if (c < '0' || c > '9' || k >= PAY_MAX || (k == 1 && typed[0] == '0'))
				return;
			typed[k] = (char)c;
			typed[k + 1] = 0;
			return;
		}
		const int n = (int)strlen(typed), most = popup == POP_RADD || popup == POP_RNAME ? RANK_NAME_MAX : FACTION_NAME_MAX;
		if (!ok || n >= most || (c == ' ' && (n == 0 || typed[n - 1] == ' ')))
			return;
		typed[n] = (char)c;
		typed[n + 1] = 0;
	}

	// What the OK button of the popup needs
	bool CanOk(const Model& m) const
	{
		const int n = (int)strlen(typed);
		switch (popup)
		{
		case POP_RADD:
		case POP_RNAME: return n >= 2;
		case POP_FOUND: return n >= 3;
		case POP_RPAY: return n >= 1 && n <= PAY_MAX && Number(typed) <= m.head.mostPay;
		case POP_END: return Same(typed, m.head.title);
		}
		return popup != POP_NONE && !Listing();
	}

	// ---- the picture

	void Draw(Canvas& c, const Model& m, float now)
	{
		m_c = &c;
		hits = 0;
		m_sw = c.Width();
		m_sh = c.Height();
		const arpinv::IRect r = Rect(m_sw, m_sh);
		m_s = c.scale = Letters(r.w, r.h, m_sw, m_sh);
		m_ox = (float)r.x;
		m_oy = (float)r.y;
		m_dw = r.w / m_s - 1000;
		m_dh = r.h / m_s - 580;
		// less than a pixel is none
		if (m_dw * m_s < 1)
			m_dw = 0;
		if (m_dh * m_s < 1)
			m_dh = 0;
		Scrolls(m);
		c.stopY = rolled ? Y(BAR) : 0;

		Back(drag ? 0 : hold ? hold : HoldAt(mx, my));
		if (!Own(m))
			All(m);
		else if (tab == 0)
			Members(m);
		else if (tab == 2 && m.Relations())
			Relations(m);
		else
			Ranks(m);
		Notes(m, now);
		Bottom(m);
		if (popup)
			Pop(m, now);
		EndBar(1000 + m_dw);
	}

	void Window(int w, int h, int& x, int& y, int& ww, int& hh) const
	{
		const arpinv::IRect r = Rect(w, h);
		x = r.x;
		y = r.y;
		ww = r.w;
		hh = r.h;
	}

	// The place the player gave a window of this size is off this screen
	bool OffScreen(int w, int h, int sw, int sh) const
	{
		const float f = place.sw ? Scale(sw, sh) / Scale(place.sw, place.sh) : 0.0f;
		return place.sw && h9win::Off({(sw - w) / 2 + (int)(place.dx * f), (sh - h) / 2 + (int)(place.dy * f), w, h}, sw, sh);
	}

	// What is held when the button goes down here, where nothing else is: an edge, a corner, the title bar
	int HoldAt(int x, int y) const { return m_sw ? HoldIn(Rect(m_sw, m_sh), x, y) : 0; }

protected: // the bank window (h9_bank_ui.h) is drawn and held with the same
	int HoldIn(const arpinv::IRect& r, int x, int y) const
	{
		if (!r.Has(x, y))
			return 0;
		if (rolled) // its title bar moves it, and it has no edges to size it by
			return y < r.y + Px(BAR) ? HOLD_ALL : 0;
		const int n = Px(8) < 6 ? 6 : Px(8), corner = 3 * n;
		const int l = x - r.x, t = y - r.y, g = r.R() - 1 - x, b = r.B() - 1 - y;
		if (l >= n && t >= n && g >= n && b >= n)
			return t < Px(58) ? HOLD_ALL : 0;
		return (l < corner && (l < n || t < n || b < n) ? HOLD_LEFT : g < corner && (g < n || t < n || b < n) ? HOLD_RIGHT : 0) |
			   (t < corner && (t < n || l < n || g < n) ? HOLD_TOP : b < corner && (b < n || l < n || g < n) ? HOLD_LOW : 0);
	}

	Canvas* m_c;
	float m_s, m_ox, m_oy;
	float m_dw, m_dh;       // how much wider and higher than 1000 x 580 the window is, in its units
	int m_sw, m_sh;         // the screen it was drawn on
	int m_holdX, m_holdY;   // where it was taken hold of, and how it lay then
	arpinv::IRect m_from;

	static float Least(int sw, int sh)
	{
		const float a = Scale(sw, sh), b = Scale(640, 480);
		return a < b ? a : b;
	}

	// The letters of a window of this size: the screen's, or the first of some smaller steps that it has the room for
	static float Letters(int w, int h, int sw, int sh)
	{
		const float least = Least(sw, sh);
		float s = Scale(sw, sh);
		while (s > least && (1000 * s > w + 1 || 580 * s > h + 1))
			s *= 0.85f;
		return s < least ? least : s;
	}

	// Where the window lies on a screen: never off it, never larger than it
	arpinv::IRect Rect(int sw, int sh) const
	{
		const float s = Scale(sw, sh), least = Least(sw, sh), f = place.sw ? s / Scale(place.sw, place.sh) : 1.0f;
		const int w = place.w ? Clamp((int)(place.w * f + 0.5f), (int)(1000 * least), sw) : (int)(1000 * s);
		const int h = place.w ? Clamp((int)(place.h * f + 0.5f), (int)(580 * least), sh) : (int)(580 * s);
		arpinv::IRect r((sw - w) / 2, (sh - h) / 2, w, h);
		arpinv::ShiftWindow(r, nullptr, 0, sw, sh, place.sw ? (int)(place.dx * f) : ax, place.sw ? (int)(place.dy * f) : ay);
		return r;
	}

	// The held window follows the cursor
	void HoldTo(int x, int y)
	{
		const int ddx = x - m_holdX, ddy = y - m_holdY;
		arpinv::IRect r = m_from;
		if (hold == HOLD_ALL)
			arpinv::ShiftWindow(r, nullptr, 0, m_sw, m_sh, ddx, ddy);
		else
		{
			const float least = Least(m_sw, m_sh);
			const int lw = (int)(1000 * least), lh = (int)(580 * least);
			int x0 = r.x, y0 = r.y, x1 = r.R(), y1 = r.B();
			if (hold & HOLD_LEFT)
				x0 = Clamp(x0 + ddx, 0, x1 - lw);
			if (hold & HOLD_RIGHT)
				x1 = Clamp(x1 + ddx, x0 + lw, m_sw);
			if (hold & HOLD_TOP)
				y0 = Clamp(y0 + ddy, 0, y1 - lh);
			if (hold & HOLD_LOW)
				y1 = Clamp(y1 + ddy, y0 + lh, m_sh);
			r = arpinv::IRect(x0, y0, x1 - x0, y1 - y0);
		}
		const arpinv::IRect now = Rect(m_sw, m_sh);
		if (r.x == now.x && r.y == now.y && r.w == now.w && r.h == now.h)
			return;
		if (hold != HOLD_ALL || place.w)
		{
			place.w = r.w;
			place.h = r.h;
		}
		place.dx = r.x - (m_sw - r.w) / 2;
		place.dy = r.y - (m_sh - r.h) / 2;
		place.sw = m_sw;
		place.sh = m_sh;
		placed = true;
	}

	// The lines a list has more than in the smallest window
	int More() const { return (int)(m_dh / ROW + 0.001f); }
	int Rows() const { return ROWS + More(); }
	void Scrolls(const Model& m)
	{
		scroll = Clamp(scroll, 0, m.members - Rows());
		popScroll = Clamp(popScroll, 0, ListSize(m) - POP_ROWS);
		allScroll = Clamp(allScroll, 0, m.rows - Seen(m));
		relScroll = Clamp(relScroll, 0, m.rels - Rows());
	}
	int m_trackY, m_trackH; // the scroll bar that is drawn, in pixels

	static int Clamp(int v, int lo, int hi) { return v > hi ? (hi < lo ? lo : hi) : (v < lo ? lo : v); }
	static bool In(const Hit& h, int x, int y) { return x >= h.x && y >= h.y && x < h.x + h.w && y < h.y + h.h; }
	static int Number(const char* s)
	{
		int v = 0;
		for (; *s >= '0' && *s <= '9' && v < 100000000; s++)
			v = v * 10 + *s - '0';
		return v;
	}
	bool Own(const Model& m) const { return own && m.In(); }
	int Seen(const Model& m) const { return (m.sides ? SIDE_ROWS : ROWS) + More(); }
	int Chosen(const Model& m) const { return Clamp(rsel < 0 ? m.head.rank : rsel, 0, m.head.ranks - 1); }
	static char Low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
	static bool Same(const char* a, const char* b)
	{
		for (; *a && Low(*a) == Low(*b); a++, b++)
			;
		return !*a && !*b;
	}

	void Close()
	{
		popup = POP_NONE;
		typed[0] = 0;
		drag = false;
	}

	void Open(int what, int arg, const char* name, int mark)
	{
		popup = what;
		popArg = arg;
		popMark = mark;
		popScroll = 0;
		typed[0] = 0;
		drag = false;
		snprintf(popName, sizeof(popName), "%s", name);
	}

	void DragTo(const Model& m, int y)
	{
		const bool pop = Listing(), rel = Own(m) && tab == 2;
		const int all = pop ? ListSize(m) : rel ? m.rels : Own(m) ? m.members : m.rows, seen = pop ? POP_ROWS : Own(m) ? Rows() : Seen(m);
		if (all <= seen || m_trackH <= 0)
			return;
		const float part = (float)(y - m_trackY) / m_trackH - 0.5f * seen / all;
		(pop ? popScroll : rel ? relScroll : Own(m) ? scroll : allScroll) = Clamp((int)(part * all + 0.5f), 0, all - seen);
	}

	void Do(const Model& m, int act, int arg)
	{
		const int at = m.FindMember(sel);
		switch (act)
		{
		case ACT_TAB: tab = arg; break;
		case ACT_ROW: sel = arg; break;
		case ACT_UP: snprintf(cmd, sizeof(cmd), "h9fac up %d", sel); break;
		case ACT_DOWN: snprintf(cmd, sizeof(cmd), "h9fac down %d", sel); break;
		case ACT_DISMISS:
		case ACT_LEADER:
			if (at >= 0)
				Open(act == ACT_DISMISS ? POP_DISMISS : POP_LEADER, sel, m.member[at].name, 0);
			break;
		case ACT_INVITE:
			Open(POP_INVITE, 0, "", 0);
			snprintf(cmd, sizeof(cmd), "h9fac people");
			break;
		case ACT_BOX:
		{
			const int r = arg >> 3, k = arg & 7;
			if (r < m.head.ranks)
				snprintf(cmd, sizeof(cmd), "h9fac right %d %d %d %d", m.head.mark, r, k, m.head.rank_[r].rights & (1 << k) ? 0 : 1);
			break;
		}
		case ACT_RNAME:
			Open(POP_RNAME, arg, m.RankName(arg), m.head.mark);
			snprintf(typed, sizeof(typed), "%.20s", m.RankName(arg));
			break;
		case ACT_RDEL: Open(POP_RDEL, arg, m.RankName(arg), m.head.mark); break;
		case ACT_RADD: Open(POP_RADD, 0, "", 0); break;
		case ACT_RANK: rsel = arg; break;
		case ACT_RPAY:
			if (arg >= m.head.ranks)
				break;
			Open(POP_RPAY, arg, m.RankName(arg), m.head.mark);
			if (m.head.rank_[arg].pay)
				snprintf(typed, sizeof(typed), "%d", m.head.rank_[arg].pay);
			break;
		case ACT_PLAQUE: snprintf(cmd, sizeof(cmd), "h9fac plaque %d", m.head.flags & HF_HIDDEN ? 1 : 0); break;
		case ACT_LEAVE: Open(POP_LEAVE, 0, m.head.title, 0); break;
		case ACT_END: Open(POP_END, 0, m.head.title, 0); break;
		case ACT_FOUND: Open(POP_FOUND, 0, "", 0); break;
		case ACT_OWN: own = m.In(); break;
		case ACT_ALL: own = false; break;
		case ACT_SIDE: snprintf(cmd, sizeof(cmd), "h9fac side"); break;
		case ACT_JOIN:
			if (arg < m.head.invites)
				Open(POP_JOIN, m.head.invite[arg].num, m.head.invite[arg].title, 0);
			break;
		case ACT_PERSON:
			if (arg < m.people)
				snprintf(cmd, sizeof(cmd), "h9fac invite %d", m.person[arg].userid);
			Close();
			break;
		case ACT_MODELS:
			Open(POP_MODEL, 0, "", 0);
			popScroll = Clamp(m.ModelAt() + 1 - POP_ROWS / 2, 0, ListSize(m) - POP_ROWS);
			break;
		case ACT_MODEL:
			if (arg > 0 && arg <= m.modelNum)
				snprintf(cmd, sizeof(cmd), "h9fac model 1 %s", m.models[arg - 1]);
			else if (arg == 0)
				snprintf(cmd, sizeof(cmd), "h9fac model 0");
			Close();
			break;
		case ACT_RELROW: relSel = arg; break;
		case ACT_REL:
		{
			const int i = m.FindRelation(relSel);
			if (i < 0)
				break;
			if (arg == DO_WAR)
				Open(POP_WAR, relSel, m.rel[i].title, m.rel[i].stand);
			else
				snprintf(cmd, sizeof(cmd), "h9fac rel %d %s %d", relSel, REL_ACT[arg], m.rel[i].stand);
			break;
		}
		case ACT_CANCEL: Close(); break;
		case ACT_CLOSE: wantClose = true; break;
		case ACT_MIN: wantMin = true; break;
		case ACT_ROLL: Roll(!rolled); break;
		case ACT_OK:
			if (!CanOk(m))
				break;
			switch (popup)
			{
			case POP_RADD: snprintf(cmd, sizeof(cmd), "h9fac radd \"%s\"", typed); break;
			case POP_RNAME: snprintf(cmd, sizeof(cmd), "h9fac rname %d %d \"%s\"", popMark, popArg, typed); break;
			case POP_RPAY: snprintf(cmd, sizeof(cmd), "h9fac rpay %d %d %s", popMark, popArg, typed); break;
			case POP_FOUND: snprintf(cmd, sizeof(cmd), "h9fac found \"%s\"", typed); break;
			case POP_END: snprintf(cmd, sizeof(cmd), "h9fac end \"%s\"", typed); break;
			case POP_DISMISS: snprintf(cmd, sizeof(cmd), "h9fac dismiss %d", popArg); break;
			case POP_LEADER: snprintf(cmd, sizeof(cmd), "h9fac leader %d", popArg); break;
			case POP_LEAVE: snprintf(cmd, sizeof(cmd), "h9fac leave"); break;
			case POP_RDEL: snprintf(cmd, sizeof(cmd), "h9fac rdel %d %d", popMark, popArg); break;
			case POP_JOIN: snprintf(cmd, sizeof(cmd), "h9fac join %d", popArg); break;
			case POP_WAR: snprintf(cmd, sizeof(cmd), "h9fac rel %d %s %d", popArg, REL_ACT[DO_WAR], popMark); break;
			}
			Close();
			break;
		}
	}

	// ---- drawing: x and y from the window's corner, in the units of 1280 x 720

	int X(float v) const { return (int)(m_ox + v * m_s + 0.5f); }
	int Y(float v) const { return (int)(m_oy + v * m_s + 0.5f); }
	int Px(float v) const
	{
		const int n = (int)(v * m_s + 0.5f);
		return n < 1 ? 1 : n;
	}

	void Fill(float x, float y, float w, float h, const Col& c, int a) { m_c->Fill(X(x), Y(y), X(x + w) - X(x), Y(y + h) - Y(y), c, a); }
	void HLine(float x0, float x1, float y, const Col& c, int a = 255)
	{
		if (m_c->look)
			m_c->look->Rule(X(x0), X(x1), Y(y), c);
		else
			m_c->Fill(X(x0), Y(y), X(x1) - X(x0), Px(1), c, a);
	}
	void Edge(float x, float y, float w, float h, const Col& c)
	{
		const int x0 = X(x), y0 = Y(y), x1 = X(x + w), y1 = Y(y + h), n = Px(1);
		m_c->Fill(x0, y0, x1 - x0, n, c, 255);
		m_c->Fill(x0, y1 - n, x1 - x0, n, c, 255);
		m_c->Fill(x0, y0 + n, n, y1 - y0 - 2 * n, c, 255);
		m_c->Fill(x1 - n, y0 + n, n, y1 - y0 - 2 * n, c, 255);
	}
	void Box(float x, float y, float w, float h, const Col& fill, int a, const Col& line)
	{
		if (m_c->look)
		{
			m_c->look->Box(X(x), Y(y), X(x + w) - X(x), Y(y + h) - Y(y), fill, a, line);
			return;
		}
		Fill(x, y, w, h, fill, a);
		Edge(x, y, w, h, line);
	}
	// The window's title, and the words at its bottom: line is where the new look rules them off
	void Title(const char* s, float most)
	{
		if (m_c->look)
			m_c->look->Title(X(28), Y(32), (int)(most * m_s), s);
		else
			Text(28, 18, s, LIT, F21B, most);
	}
	void Foot(float y, float line, float right, const char* s, float most = 0)
	{
		if (m_c->look)
			m_c->look->Foot(X(28), X(right), Y(line), Y(y + 8), s, most > 0 ? (int)(most * m_s) : X(right) - X(28));
		else
			Text(28, y, s, DET, F11, most);
	}
	// A tab, or anything else that is one of a few
	void TabBox(float x, float y, float w, float h, const char* s, bool on, bool hot)
	{
		if (m_c->look)
		{
			m_c->look->Tab(X(x), Y(y), X(x + w) - X(x), Y(y + h) - Y(y), s, on, hot);
			return;
		}
		Box(x, y, w, h, on || hot ? HOT : NIGHT, on ? 190 : hot ? 110 : 180, on ? LIT : RAIL);
		Mid(x + w / 2, y + 6, s, on ? TXT : DET, on ? F13B : F13);
	}

	// most: the units it may take, 0 for any; a longer text ends in ..
	void Text(float x, float y, const char* s, const Col& c, int font, float most = 0)
	{
		char cut[NOTE_LEN + 4];
		if (most > 0)
		{
			Fit(cut, sizeof(cut), s, font, most);
			s = cut;
		}
		m_c->Text(font, X(x), Y(y), s, c);
	}
	void Right(float x, float y, const char* s, const Col& c, int font) { m_c->Text(font, X(x) - m_c->TextW(font, s), Y(y), s, c); }
	void Mid(float x, float y, const char* s, const Col& c, int font) { m_c->Text(font, X(x) - m_c->TextW(font, s) / 2, Y(y), s, c); }
	void Fit(char* out, int size, const char* s, int font, float most)
	{
		snprintf(out, size, "%s", s);
		const int room = (int)(most * m_s);
		int n = (int)strlen(out);
		if (m_c->TextW(font, out) <= room)
			return;
		if (n > size - 3)
			n = size - 3;
		while (n > 0)
		{
			memcpy(out + n, "..", 3);
			if (m_c->TextW(font, out) <= room)
				return;
			n--;
		}
		out[0] = 0;
	}

	// The lines a text takes in a width; the next line's y
	float Wrapped(float x, float y, const char* s, const Col& c, int font, float most, float step)
	{
		char line[NOTE_LEN * 2];
		const int room = (int)(most * m_s);
		while (*s)
		{
			int n = 0, good = 0;
			while (s[n] && n < (int)sizeof(line) - 1)
			{
				line[n] = s[n];
				line[n + 1] = 0;
				if (m_c->TextW(font, line) > room && good > 0)
					break;
				n++;
				if (s[n] == ' ' || !s[n])
					good = n;
			}
			if (!good)
				good = n;
			memcpy(line, s, good);
			line[good] = 0;
			Text(x, y, line, c, font);
			y += step;
			s += good;
			while (*s == ' ')
				s++;
		}
		return y;
	}

	bool Add(float x, float y, float w, float h, int act, int arg)
	{
		Hit k = {X(x), Y(y), X(x + w) - X(x), Y(y + h) - Y(y), act, arg};
		if (hits < (int)(sizeof(hit) / sizeof(hit[0])))
			hit[hits++] = k;
		return In(k, mx, my);
	}

	void Button(float x, float y, float w, float h, const char* s, bool on, const Col& c, int act, int arg = 0)
	{
		const bool hot = on && Add(x, y, w, h, act, arg) && (!popup || m_pop);
		if (NewLook* l = m_c->look)
		{
			const int x0 = X(x), y0 = Y(y), w0 = X(x + w) - x0, h0 = Y(y + h) - y0;
			if (y == 18 && w == 28) // the title's own: "" is the one that rolls the window up
				l->TitleButton(x0, y0, w0, h0, s[0] ? s[0] : rolled ? 'V' : '^', hot);
			else
				l->Button(x0, y0, w0, h0, s, on, hot, c);
			return;
		}
		Box(x, y, w, h, hot ? HOT : NIGHT, hot ? 170 : 200, on ? LIT : OFFLINE);
		Mid(x + w / 2, y + h / 2 - 9, s, on ? c : OFFTEXT, F13);
	}

	// A triangle in the middle of a w x h box at x, y, its point up or down: the window fonts have no caret
	void Arrow(float x, float y, float w, float h, bool up, const Col& c)
	{
		const int tw = Px(w * 0.5f) > 3 ? Px(w * 0.5f) : 3, th = tw / 2 + 1;
		const int cx = X(x + w / 2), top = Y(y + h / 2) - th / 2;
		for (int row = 0; row < th; row++)
		{
			const int k = up ? row : th - 1 - row, half = (tw / 2) * (k + 1) / th;
			m_c->Fill(cx - half, top + row, half * 2 + 1, 1, c, 255);
		}
	}

	// a tick in a box of 18 x 18
	void Tick(float x, float y, bool on, bool live)
	{
		if (m_c->look)
		{
			m_c->look->Tick(X(x), Y(y), X(x + 18) - X(x), on, live);
			return;
		}
		const Col dim = {90, 76, 116};
		Box(x, y, 18, 18, NIGHT, 220, live ? LIT : dim);
		if (!on)
			return;
		const Col& c = live ? OK : DET;
		const int x0 = X(x + 4), x1 = X(x + 8), x2 = X(x + 14), n = Px(4);
		for (int px = x0; px <= x2; px++)
		{
			const float u = (px - X(x)) / m_s;
			const float v = px <= x1 ? 9 + (u - 4) : 13 - (u - 8) * 1.5f;
			m_c->Fill(px, Y(y + v) - n / 2, 1, n + (px > x1 ? (n + 1) / 3 : 0), c, 255);
		}
	}

	void Dot(float x, float y, const Col& c)
	{
		const int d = Px(8), x0 = X(x), y0 = Y(y);
		if (m_c->look)
		{
			m_c->look->Dot(x0, y0, d, c);
			return;
		}
		for (int i = 0; i < d; i++)
		{
			const float v = (i + 0.5f) / d * 2 - 1;
			int in = 0;
			while (in < d / 2 && ((in + 0.5f) / d * 2 - 1) * ((in + 0.5f) / d * 2 - 1) + v * v > 1.0f)
				in++;
			m_c->Fill(x0 + in, y0 + i, d - 2 * in, 1, c, 255);
		}
	}

	void Bar(float x, float y, float h, int all, int seen, int from)
	{
		m_trackY = Y(y);
		m_trackH = Y(y + h) - Y(y);
		if (!m_c->look)
			Box(x, y, 6, h, NIGHT, 160, EDGE);
		if (all <= seen)
		{
			if (m_c->look)
				m_c->look->Bar(X(x), Y(y), X(x + 6) - X(x), m_trackH, Y(y), m_trackH);
			return;
		}
		float t = h * seen / all;
		if (t < 18)
			t = 18;
		const float ty = y + (h - t) * from / (all - seen);
		if (m_c->look)
			m_c->look->Bar(X(x), Y(y), X(x + 6) - X(x), m_trackH, Y(ty), Y(ty + t) - Y(ty));
		else
			Fill(x, ty, 6, t, RAIL, 220);
		Add(x - 5, y, 18, h, ACT_SCROLL, 0);
	}

	void Back(int at) // at: the edges that the cursor is on, or holds: they are lit
	{
		const Col fill = {26, 20, 40}, white = {255, 255, 255}, line = {60, 46, 84};
		const float W = 1000 + m_dw, H = 580 + m_dh;
		if (m_c->look)
		{
			m_c->look->Frame(X(0), Y(0), X(W) - X(0), Y(H) - Y(0), Y(58) - Y(0), at);
			return;
		}
		const int step = Y(H) - Y(0) > 200 * Px(3) ? (Y(H) - Y(0)) / 200 : Px(3);
		Fill(0, 0, W, H, fill, 226);
		for (int y = Y(0); y < Y(H); y += step)
			m_c->Fill(X(0), y, X(W) - X(0), 1, white, 5);
		Edge(0, 0, W, H, line);
		const int e = Px(2);
		if (at & HOLD_LEFT)
			m_c->Fill(X(0), Y(0), e, Y(H) - Y(0), LIT, 255);
		if (at & HOLD_RIGHT)
			m_c->Fill(X(W) - e, Y(0), e, Y(H) - Y(0), LIT, 255);
		if (at & HOLD_TOP)
			m_c->Fill(X(0), Y(0), X(W) - X(0), e, LIT, 255);
		if (at & HOLD_LOW)
			m_c->Fill(X(0), Y(H) - e, X(W) - X(0), e, LIT, 255);
		const int a = Px(16), n = Px(2);
		for (int k = 0; k < 4; k++)
		{
			const bool right = (k & 1) != 0, low = (k & 2) != 0;
			const int cx = right ? X(W - 8) : X(8), cy = low ? Y(H - 8) : Y(8);
			m_c->Fill(right ? cx - a : cx, low ? cy - n : cy, a, n, LIT, 255);
			m_c->Fill(right ? cx - n : cx, low ? cy - a : cy, n, a, LIT, 255);
		}
	}

	// The end of a window rolled up to its title bar: what is hidden under the bar cannot be clicked, and the lower edge of the frame and its
	// brackets are drawn where the bar ends. W: the window's width in its units.
	void EndBar(float W)
	{
		const int stop = m_c->stopY;
		if (!rolled || stop <= 0)
			return;
		int k = 0;
		for (int i = 0; i < hits; i++)
			if (hit[i].y < stop)
				hit[k++] = hit[i];
		hits = k;
		if (m_c->look) // its frame ends there already
			return;
		const Col line = {60, 46, 84};
		const int a = Px(16), n = Px(2), low = stop - Px(8);
		m_c->Fill(X(0), stop - Px(1), X(W) - X(0), Px(1), line, 255);
		m_c->Fill(X(8), low - n, a, n, LIT, 255);
		m_c->Fill(X(8), low - a, n, a, LIT, 255);
		m_c->Fill(X(W - 8) - a, low - n, a, n, LIT, 255);
		m_c->Fill(X(W - 8) - n, low - a, n, a, LIT, 255);
	}

	// The "^" that rolls the window up, a "V" while it is rolled up, at x in the title's row
	void RollButton(float x, int act)
	{
		Button(x, 18, 28, 28, "", true, TXT, act);
		if (m_c->look)
			return;
		Arrow(x, 18, 28, 28, !rolled, TXT); // up rolls it up, down rolls it down
	}

	void Top(const Model& m, const char* title, const char* line)
	{
		char up[TITLE_LEN + 8];
		int i = 0;
		for (; title[i] && i < (int)sizeof(up) - 1; i++)
			up[i] = title[i] >= 'a' && title[i] <= 'z' ? (char)(title[i] - 32) : title[i];
		up[i] = 0;
		const float wide = m_c->TextW(F12, line) / m_s;
		const float rx = 932 + m_dw - (minimizable ? 64 : 0); // the "^" and the "_" stand left of the X
		Title(up, rx - 28 - 24 - wide);
		const bool central = (m.head.flags & HF_CENTRAL) != 0;
		Right(rx, 16, central ? "HAVOC 9 CENTRAL" : "THIS SERVER ONLY", central ? OK : DET, F12B);
		Right(rx, 33, line, DET, F12);
		if (minimizable)
		{
			RollButton(880 + m_dw, ACT_ROLL);
			Button(912 + m_dw, 18, 28, 28, "_", true, TXT, ACT_MIN);
		}
		Button(944 + m_dw, 18, 28, 28, "X", true, TXT, ACT_CLOSE);
		HLine(28, 972 + m_dw, 58, RAIL);
	}

	void Tabs(const Model& m)
	{
		char line[160], money[32];
		Money(money, sizeof(money), m.head.bank, (m.head.flags & HF_CREDITS) != 0);
		snprintf(line, sizeof(line), "You are %s   |   %d member%s, %d here   |   Bank %s", m.RankName(m.head.rank), m.head.members, m.head.members == 1 ? "" : "s", m.head.here, money);
		Top(m, m.head.title, line);
		for (int t = 0; t < (m.Relations() ? 3 : 2); t++)
		{
			const float x = 28 + t * 138.0f;
			const bool on = t == tab, hot = Add(x, 70, 130, 30, ACT_TAB, t) && !popup;
			TabBox(x, 70, 130, 30, t == 2 ? "RELATIONS" : t ? "RANKS" : "MEMBERS", on, hot);
		}
		Button(472 + m_dw, 70, 148, 30, "< ALL FACTIONS", true, TXT, ACT_ALL);
		Plaque(m, 628 + m_dw, 70);
	}

	// Whether who is not a member reads the faction on the members' plaques: the leader's switch, beside the tabs
	void Plaque(const Model& m, float x, float y)
	{
		const bool leader = m.Leader(), shown = !(m.head.flags & HF_HIDDEN);
		const bool hot = leader && Add(x, y, 344, 30, ACT_PLAQUE, 0) && !popup;
		Box(x, y, 344, 30, hot ? HOT : NIGHT, hot ? 110 : 150, leader ? RAIL : EDGE);
		Tick(x + 10, y + 6, shown, leader);
		Text(x + 38, y + 6, "Shown on plaques", leader ? TXT : DET, F13);
		Right(x + 332, y + 7, shown ? "everybody sees it" : "only members see it", shown ? OK : WARN, F12);
	}

	void Members(const Model& m)
	{
		const float x = 28, y = 116, half = m_dw / 2, wide = 560 + m_dw;
		const int seen = Rows();
		Tabs(m);
		Text(x + 10, y, "NAME", DET, F11);
		Text(x + 270 + half, y, "RANK", DET, F11);
		const Col gone = {90, 82, 104}, away = {120, 110, 140};
		for (int i = 0; i < seen && scroll + i < m.members; i++)
		{
			const Member& k = m.member[scroll + i];
			const float yy = y + 20 + i * ROW;
			const bool on = k.who == sel, hot = Add(x, yy, wide, 30, ACT_ROW, k.who) && !popup;
			Box(x, yy, wide, 30, on || hot ? HOT : NIGHT, on ? 150 : hot ? 80 : 150, on ? LIT : EDGE);
			Dot(x + 12, yy + 11, k.here ? OK : gone);
			Text(x + 32, yy + 6, k.name, TXT, F14, 230 + half);
			Text(x + 270 + half, yy + 6, m.RankName(k.rank), on ? TXT : DET, F14, 225 + half);
			Right(x + wide - 12, yy + 7, k.here ? "here" : "away", k.here ? OK : away, F12);
		}
		Bar(x + wide + 8, y + 20, seen * ROW - 4, m.members, seen, scroll);

		const float sx = x + wide + 40;
		const bool models = m.Models();
		Box(sx, y + 20, 344, models ? 240.0f : 270.0f, NIGHT, 170, RAIL);
		Text(sx + 16, y + 30, "SELECTED", DET, F11);
		const int at = m.FindMember(sel), own = m.head.rank, rights = m.OwnRights();
		const int r = at < 0 ? 0 : m.member[at].rank;
		const bool may = at >= 0 && (rights & RIGHT_PEOPLE) && r > own;
		if (at >= 0)
		{
			char line[64];
			Text(sx + 16, y + 46, m.member[at].name, TXT, F19B, 312);
			snprintf(line, sizeof(line), "%s   |   %s", m.RankName(r), m.member[at].here ? "here now" : "away");
			Text(sx + 16, y + 74, line, DET, F12, 312);
		}
		HLine(sx + 16, sx + 328, y + 96, RAIL);
		Button(sx + 16, y + 112, 150, 32, "PROMOTE", may && r - 1 > own, TXT, ACT_UP);
		Button(sx + 178, y + 112, 150, 32, "DEMOTE", may && r + 1 < m.head.ranks, TXT, ACT_DOWN);
		Button(sx + 16, y + 154, 312, 32, "DISMISS", may, BAD, ACT_DISMISS);
		Button(sx + 16, y + 196, 312, 32, "MAKE LEADER", at >= 0 && own == 0 && r > 0, TXT, ACT_LEADER);
		if (own != 0)
			Text(sx + 16, y + 240, "Only the leader can hand over the faction.", DET, F11, 312);
		Button(sx, y + (models ? 268.0f : 304.0f), 344, 36, "INVITE SOMEBODY ...", (rights & RIGHT_INVITE) != 0, TXT, ACT_INVITE);
		if (models)
			Looks(m, sx, y + 312);
	}

	// The player model of the faction's people: every member reads it, the leader changes it
	void Looks(const Model& m, float x, float y)
	{
		const bool leader = m.Leader(), here = !m.model[0] || m.ModelAt() >= 0;
		Box(x, y, 344, 44, NIGHT, 160, EDGE);
		Text(x + 12, y + 6, here ? "FACTION MODEL" : "FACTION MODEL (NOT ON THIS SERVER)", here ? DET : WARN, F11, leader ? 194.0f : 320.0f);
		Text(x + 12, y + 20, m.model[0] ? m.model : "None", m.model[0] && here ? TXT : DET, F14, leader ? 194.0f : 320.0f);
		if (leader)
			Button(x + 212, y + 8, 120, 28, "CHANGE ...", true, TXT, ACT_MODELS);
	}

	// What the faction is to every other side, and for the leader what can be done about it
	void Relations(const Model& m)
	{
		static const char* const word[] = {"NEUTRAL", "FRIENDS", "AT WAR"};
		const Col tone[] = {DET, OK, BAD};
		const float x = 28, y = 116, half = m_dw / 2, wide = 560 + m_dw;
		const bool leader = m.Leader();
		const int seen = Rows();
		char n[16];
		Tabs(m);
		Text(x + 10, y, "FACTION", DET, F11);
		Right(x + 296 + half, y, "MEMBERS", DET, F11);
		Right(x + wide - 12, y, "RELATION", DET, F11);
		for (int i = 0; i < seen && relScroll + i < m.rels; i++)
		{
			const Relation& k = m.rel[relScroll + i];
			const float yy = y + 20 + i * ROW;
			const bool on = k.side == relSel, hot = Add(x, yy, wide, 30, ACT_RELROW, k.side) && !popup;
			Box(x, yy, wide, 30, on || hot ? HOT : NIGHT, on ? 150 : hot ? 80 : 150, on ? LIT : EDGE);
			Dot(x + 12, yy + 11, tone[k.stand]);
			Text(x + 32, yy + 6, k.title, TXT, F14, 206 + half);
			snprintf(n, sizeof(n), "%d", k.members);
			Right(x + 296 + half, yy + 7, k.Always() ? "by job" : k.members < 0 ? "-" : n, DET, F12);
			if (k.ask)
				Text(x + 312 + half, yy + 7, Asked(k), WARN, F12, 166 + half);
			Right(x + wide - 12, yy + 7, word[k.stand], tone[k.stand], k.stand ? F12B : F12);
		}
		Bar(x + wide + 8, y + 20, seen * ROW - 4, m.rels, seen, relScroll);

		const float sx = x + wide + 40;
		const int at = m.FindRelation(relSel);
		Box(sx, y + 20, 344, 336, NIGHT, 170, RAIL);
		Text(sx + 16, y + 30, "SELECTED", DET, F11);
		HLine(sx + 16, sx + 328, y + 96, RAIL);
		if (at < 0)
			return;
		const Relation& k = m.rel[at];
		char line[64];
		Text(sx + 16, y + 46, k.title, TXT, F19B, 312);
		if (k.Always())
			snprintf(line, sizeof(line), "Members by their job");
		else if (k.members < 0)
			line[0] = 0;
		else
			snprintf(line, sizeof(line), "%d member%s", k.members, k.members == 1 ? "" : "s");
		Text(sx + 16, y + 74, line, DET, F12);
		Right(sx + 328, y + 74, word[k.stand], tone[k.stand], F12B);
		float b = y + 112;
		if (k.ask)
		{
			snprintf(line, sizeof(line), "%s.", Asked(k));
			line[0] = (char)(line[0] - 32);
			Text(sx + 16, b - 4, line, WARN, F12, 312);
			b += 22;
		}
		if (k.ask == ASK_THEY)
		{
			Button(sx + 16, b, 150, 32, "ACCEPT", leader, OK, ACT_REL, DO_ACCEPT);
			Button(sx + 178, b, 150, 32, "REFUSE", leader, TXT, ACT_REL, DO_REFUSE);
			b += 42;
		}
		if (k.stand == REL_WAR && k.ask != ASK_THEY)
		{
			Button(sx + 16, b, 312, 32, "ASK FOR PEACE", leader && !k.ask, TXT, ACT_REL, DO_PEACE);
			b += 42;
		}
		if (k.stand == REL_FRIENDS)
		{
			Button(sx + 16, b, 312, 32, "END THE FRIENDSHIP", leader, BAD, ACT_REL, DO_END);
			b += 42;
		}
		if (k.stand == REL_NEUTRAL)
		{
			if (k.ask != ASK_THEY)
			{
				Button(sx + 16, b, 312, 32, "ASK TO BE FRIENDS", leader && !k.ask, TXT, ACT_REL, DO_FRIENDS);
				b += 42;
			}
			Button(sx + 16, b, 312, 32, "DECLARE WAR", leader, BAD, ACT_REL, DO_WAR);
			b += 42;
		}
		if (!leader)
			Text(sx + 16, b, "Only the leader decides about relations.", DET, F11, 312);
		static const char* const means[] = {
			"Neutral: nothing is agreed. Harming each other is a crime, as with anybody.",
			"Friends: you cannot harm each other.",
			"At war: harming each other is no crime and raises no bounty."};
		HLine(sx + 16, sx + 328, y + 264, EDGE);
		const float w = Wrapped(sx + 16, y + 274, means[k.stand], TXT, F12, 312, 17);
		Wrapped(sx + 16, w + 4, k.stand == REL_NEUTRAL ? "War begins at once. Friendship needs both leaders." : k.stand == REL_WAR ? "Peace needs both leaders." : "Either leader can end it.", DET, F12, 312, 17);
	}

	static const char* Asked(const Relation& k)
	{
		return k.stand == REL_WAR ? (k.ask == ASK_THEY ? "they ask for peace" : "you asked for peace") : (k.ask == ASK_THEY ? "they ask to be friends" : "you asked to be friends");
	}

	void Ranks(const Model& m)
	{
		static const char* const head[RIGHTS][2] = {
			{"Invite", "people"}, {"Promote and", "dismiss"}, {"Take money", "from the bank"}, {"Use the", "ships"}, {"Leader's rooms", "in our towns"}};
		const float x = 28, y = 116, first = 290 + m_dw * 0.2f, step = 112 + m_dw * 0.12f;
		const bool leader = m.Leader();
		Tabs(m);
		Text(x + 10, y + 16, "RANK", DET, F11);
		for (int k = 0; k < RIGHTS; k++)
			for (int j = 0; j < 2; j++)
				Mid(x + first + k * step, y + 2 + j * 14, head[k][j], DET, F11);
		for (int i = 0; i < m.head.ranks; i++)
		{
			const float yy = y + 38 + i * 42;
			const bool paid = m.head.mostPay > 0, on = paid && i == Chosen(m), hot = paid && Add(x, yy, first - 30, 38, ACT_RANK, i) && !popup;
			Box(x, yy, 944 + m_dw, 38, on || hot ? HOT : NIGHT, on ? 150 : hot ? 80 : 160, on ? LIT : EDGE);
			Text(x + 12, yy + 9, m.RankName(i), i ? TXT : LIT, i ? F15 : F15B, first - 68);
			for (int k = 0; k < RIGHTS; k++)
			{
				const bool live = leader && i > 0;
				Tick(x + first - 9 + k * step, yy + 10, i == 0 || (m.head.rank_[i].rights & (1 << k)), live);
				if (live)
					Add(x + first - 19 + k * step, yy, 38, 38, ACT_BOX, i * 8 + k);
			}
			if (i)
			{
				Button(x + 806 + m_dw, yy + 5, 78, 28, "RENAME", leader, TXT, ACT_RNAME, i);
				Button(x + 892 + m_dw, yy + 5, 40, 28, "X", leader && m.head.ranks > 2, BAD, ACT_RDEL, i);
			}
			else
				Right(x + 932 + m_dw, yy + 11, "has every right", DET, F12);
		}
		char line[32];
		Text(x, y + 304, "The highest rank is at the top. A rank never has power over its own or a higher one.", DET, F12);
		Button(x, y + 328, 200, 32, "ADD A RANK ...", leader && m.head.ranks < m.head.mostRanks, TXT, ACT_RADD);
		snprintf(line, sizeof(line), "%d of %d ranks", m.head.ranks, m.head.mostRanks);
		Text(x + 214, y + 336, line, DET, F12);
		if (m.head.mostPay > 0 && m.head.ranks > 0)
			Pay(m, x + 400 + m_dw, y + 325, Chosen(m), leader);
	}

	// What the chosen rank gets on a payday
	void Pay(const Model& m, float x, float y, int r, bool leader)
	{
		char money[32], line[48];
		Money(money, sizeof(money), m.head.rank_[r].pay, (m.head.flags & HF_CREDITS) != 0);
		snprintf(line, sizeof(line), "%s a payday", money);
		Right(x + 544, y - 21, "Click a rank's name to see its pay.", DET, F12);
		Box(x, y, 544, 38, NIGHT, 160, EDGE);
		Text(x + 12, y + 12, "PAY", DET, F11);
		Text(x + 46, y + 9, m.RankName(r), r ? TXT : LIT, r ? F15 : F15B, 190);
		Right(x + (leader ? 394 : 532), y + 10, line, m.head.rank_[r].pay ? OK : DET, F13);
		if (leader)
			Button(x + 406, y + 5, 126, 28, "CHANGE ...", true, TXT, ACT_RPAY, r);
	}

	// All factions, a line each: the sides that are always there, then those that players made, his own first, then who invites him. Who is in none can create one here
	void All(const Model& m)
	{
		const Col tone[] = {DET, {125, 165, 210}, {200, 90, 70}, {225, 205, 45}, {145, 215, 140}}; // the scoreboard's, by team
		const float x = 28, y = 72, wide = 926 + m_dw, part = m_dw * 0.45f;
		const bool job = (m.head.flags & HF_JOB) != 0;
		const int seen = Seen(m);
		char line[96], money[32];
		const char* side = "";
		for (int i = 0; i < m.sides; i++)
			if (m.side[i].team == m.ownSide)
				side = m.side[i].title;
		if (side[0] && m.ownSide)
			snprintf(line, sizeof(line), "You are %s%s%s", m.job, m.job[0] ? ", " : "", side);
		else if (m.In())
			snprintf(line, sizeof(line), "You are %s of %s", m.RankName(m.head.rank), m.head.title);
		else
			snprintf(line, sizeof(line), "You are in no faction");
		Top(m, "Factions", line);
		Text(x + 12, y, "FACTION", DET, F11);
		Text(x + 320 + part, y, "LEADER", DET, F11);
		Right(x + 694 + m_dw, y, "MEMBERS", DET, F11);
		Right(x + 792 + m_dw, y, "HERE NOW", DET, F11);
		float top = y + 20;
		for (int i = 0; i < m.sides; i++, top += ROW)
		{
			const Side& k = m.side[i];
			const bool own = m.ownSide && k.team == m.ownSide;
			const Col& c = tone[k.team >= 0 && k.team < 5 ? k.team : 0];
			Fill(x, top, wide, 30, NIGHT, 150);
			const bool opens = own && (m.head.flags & HF_OFFICER), hot = opens && Add(x, top, wide, 30, ACT_SIDE, 0) && !popup;
			Box(x, top, wide, 30, c, hot ? 140 : own ? 96 : 40, c);
			Fill(x, top, 4, 30, c, 255);
			Text(x + 12, top + 6, k.title, c, F14B, 296 + part);
			Text(x + 320 + part, top + 6, k.leader, DET, F14, 296 + part);
			Count(x + m_dw, top, k.members, k.here);
			if (own)
				Right(x + wide - 12, top + 7, opens ? "MEMBERS  >" : "YOURS", c, F12B);
		}
		if (m.sides)
		{
			Text(x + 12, top + 2, "MADE BY PLAYERS", DET, F11);
			HLine(x + 26 + m_c->TextW(F11, "MADE BY PLAYERS") / m_s, x + wide, top + 9, EDGE);
			top += 22;
		}
		for (int i = 0; i < seen && allScroll + i < m.rows; i++)
		{
			const Listed& k = m.row[allScroll + i];
			const float yy = top + i * ROW;
			const bool hot = k.own && Add(x, yy, wide, 30, ACT_OWN, 0) && !popup;
			Box(x, yy, wide, 30, k.own ? HOT : NIGHT, hot ? 190 : k.own ? 120 : 150, k.own ? LIT : k.invite ? WARN : EDGE);
			Text(x + 12, yy + 6, k.title, k.own ? LIT : TXT, k.own ? F14B : F14, 296 + part);
			Text(x + 320 + part, yy + 6, k.leader, DET, F14, 296 + part);
			Count(x + m_dw, yy, k.members, k.members < 0 ? -1 : k.here);
			if (k.own)
				Right(x + wide - 12, yy + 7, "YOURS  >", LIT, F12B);
			else if (k.invite)
				Button(x + 814 + m_dw, yy + 3, 106, 24, "JOIN", !job, OK, ACT_JOIN, k.invite - 1);
		}
		if (!m.rows)
		{
			Box(x, top, wide, 30, NIGHT, 150, EDGE);
			Text(x + 12, top + 7, m.haveList ? "Nobody has made a faction yet." : "One moment ...", DET, F13);
		}
		Bar(x + wide + 10, top, seen * ROW - 4, m.rows, seen, allScroll);

		if (m.rows && m.factions > m.rows)
			snprintf(line, sizeof(line), "%d factions, %d of them listed", m.factions, m.rows);
		else
			snprintf(line, sizeof(line), "%d faction%s", m.factions, m.factions == 1 ? "" : "s");
		if (m.factions)
			Right(x + wide, y + 372 + m_dh, line, DET, F12);
		if (m.In())
			return;
		Money(money, sizeof(money), m.head.fee, (m.head.flags & HF_CREDITS) != 0);
		snprintf(line, sizeof(line), "CREATE A FACTION (%s)", money);
		Button(x, y + 366 + m_dh, 330, 34, line, !job, TXT, ACT_FOUND);
		if (m.head.invites)
		{
			snprintf(line, sizeof(line), m.head.invites == 1 ? "A faction invites you." : "%d factions invite you.", m.head.invites);
			Text(x + 346, y + 373 + m_dh, line, WARN, F13);
		}
	}

	// The members and how many of them are here, in a line of the list; a dash for what is not known
	void Count(float x, float y, int members, int here)
	{
		const Col none = {120, 110, 140};
		char n[16];
		snprintf(n, sizeof(n), "%d", members);
		Right(x + 694, y + 6, members < 0 ? "-" : n, members < 0 ? none : TXT, F14);
		snprintf(n, sizeof(n), "%d", here);
		Right(x + 792, y + 6, here < 0 ? "-" : n, here > 0 ? OK : none, F14);
	}

	void Notes(const Model& m, float now)
	{
		const bool job = (m.head.flags & HF_JOB) != 0;
		if (now - m.noteAt < NOTE_TIME && now >= m.noteAt)
		{
			Text(28, 486 + m_dh, m.note[0], DET, F12, 944 + m_dw);
			Text(28, 504 + m_dh, m.note[1], WARN, F12, 944 + m_dw);
		}
		else if (job && m.In())
			Text(28, 504 + m_dh, "Your job comes first: you stand with its side.", DET, F12);
		else if (job)
			Text(28, 504 + m_dh, "Your job's side comes first: leave that job to join or create a faction.", WARN, F12);
	}

	void Bottom(const Model& m)
	{
		Foot(546 + m_dh, 526 + m_dh, 972 + m_dw - 170, !Own(m) ? (m.In() ? "CLICK YOUR FACTION TO OPEN IT     ESC CLOSES" : "ESC CLOSES") : tab != 1 ? "CLICK A NAME TO PICK IT     ESC CLOSES" : m.Leader() ? "CLICK A BOX TO CHANGE A RIGHT     ESC CLOSES" : "THE LEADER SETS THE RANKS     ESC CLOSES");
		if (!Own(m))
			Button(812 + m_dw, 534 + m_dh, 160, 28, "CLOSE", true, TXT, ACT_CLOSE);
		else if (m.Leader())
			Button(812 + m_dw, 534 + m_dh, 160, 28, "END THE FACTION", true, BAD, ACT_END);
		else
			Button(812 + m_dw, 534 + m_dh, 160, 28, "LEAVE THE FACTION", true, BAD, ACT_LEAVE);
	}

	// ---- what stands over the window: a list, a name to type, a question. Only it can be clicked.

	bool m_pop;

	void Pop(const Model& m, float now)
	{
		const Col dark = {0, 0, 0}, fill = {26, 20, 40}, box = {4, 2, 10};
		char text[200], money[32];
		const char *title = "", *yes = "YES";
		text[0] = 0;
		bool bad = false;
		hits = 0;
		m_pop = true;
		Fill(0, 0, 1000 + m_dw, 580 + m_dh, dark, 130);

		if (popup == POP_MODEL)
		{
			const float x = 270 + m_dw / 2, y = 92 + m_dh / 2, w = 460;
			const int all = ListSize(m), now_ = m.model[0] ? (m.ModelAt() >= 0 ? m.ModelAt() + 1 : -1) : 0;
			Box(x, y, w, 396, fill, 250, LIT);
			Text(x + 20, y + 14, "FACTION MODEL", LIT, F14B);
			for (int i = popScroll; i < popScroll + POP_ROWS && i < all; i++)
			{
				const float yy = y + 46 + (i - popScroll) * 34;
				const bool on = i == now_, hot = Add(x + 20, yy, w - 56, 30, ACT_MODEL, i);
				Box(x + 20, yy, w - 56, 30, on || hot ? HOT : NIGHT, 150, on || hot ? LIT : EDGE);
				Text(x + 34, yy + 6, i ? m.models[i - 1] : "None", i ? TXT : DET, F14, w - 140);
				if (on)
					Right(x + w - 50, yy + 7, "now", OK, F12);
			}
			if (all > POP_ROWS)
				Bar(x + w - 26, y + 46, 268, all, POP_ROWS, popScroll);
			Text(x + 20, y + 350, "Members without a uniform wear it,", DET, F12);
			Text(x + 20, y + 366, "and the faction's bots in a siege.", DET, F12);
			Button(x + w - 140, y + 350, 120, 30, "CANCEL", true, TXT, ACT_CANCEL);
			m_pop = false;
			return;
		}
		if (popup == POP_INVITE)
		{
			const float x = 270 + m_dw / 2, y = 92 + m_dh / 2, w = 460;
			Box(x, y, w, 396, fill, 250, LIT);
			Text(x + 20, y + 14, "INVITE SOMEBODY", LIT, F14B);
			if (!m.havePeople || !m.people)
				Text(x + 20, y + 52, m.havePeople ? "Nobody here is without a faction." : "One moment ...", DET, F13);
			for (int i = 0; i < POP_ROWS && popScroll + i < m.people; i++)
			{
				const float yy = y + 46 + i * 34;
				const bool hot = Add(x + 20, yy, w - 56, 30, ACT_PERSON, popScroll + i);
				Box(x + 20, yy, w - 56, 30, hot ? HOT : NIGHT, 150, hot ? LIT : EDGE);
				Text(x + 34, yy + 6, m.person[popScroll + i].name, TXT, F14, w - 84);
			}
			if (m.people > POP_ROWS)
				Bar(x + w - 26, y + 46, 268, m.people, POP_ROWS, popScroll);
			Button(x + w - 140, y + 350, 120, 30, "CANCEL", true, TXT, ACT_CANCEL);
			m_pop = false;
			return;
		}

		Money(money, sizeof(money), popup == POP_FOUND ? m.head.fee : m.head.bank, (m.head.flags & HF_CREDITS) != 0);
		switch (popup)
		{
		case POP_RADD:
			title = "A NEW RANK";
			yes = "ADD";
			snprintf(text, sizeof(text), "It becomes the lowest rank, without rights. Its name: 2 to 20 letters, digits, spaces and - ' . &");
			break;
		case POP_RNAME:
			title = "ANOTHER NAME";
			yes = "RENAME";
			snprintf(text, sizeof(text), "What is the rank %s called from now on? 2 to 20 letters, digits, spaces and - ' . &", popName);
			break;
		case POP_FOUND:
			title = "CREATE A FACTION";
			yes = "CREATE IT";
			snprintf(text, sizeof(text), "It costs %s. Its name: 3 to 24 letters, digits, spaces and - ' . &", money);
			break;
		case POP_RPAY:
			title = "A RANK'S PAY";
			yes = "SET";
			Money(money, sizeof(money), m.head.mostPay, (m.head.flags & HF_CREDITS) != 0);
			snprintf(text, sizeof(text), "What does everybody with the rank %s get each payday, out of the faction's bank? 0 to %s.", popName, money);
			break;
		case POP_END:
			title = "END THE FACTION";
			yes = "END IT";
			bad = true;
			snprintf(text, sizeof(text), "%s ends for everybody in it, and its bank (%s) goes to you. Type its name to do it.", popName, money);
			break;
		case POP_DISMISS:
			title = "DISMISS";
			yes = "DISMISS";
			bad = true;
			snprintf(text, sizeof(text), "Is %s dismissed from the faction?", popName);
			break;
		case POP_LEADER:
			title = "MAKE LEADER";
			snprintf(text, sizeof(text), "%s becomes the leader, and you take the next rank. Do you want that?", popName);
			break;
		case POP_LEAVE:
			title = "LEAVE THE FACTION";
			yes = "LEAVE";
			bad = true;
			snprintf(text, sizeof(text), "Do you leave %s?", popName);
			break;
		case POP_RDEL:
			title = "REMOVE A RANK";
			yes = "REMOVE";
			bad = true;
			snprintf(text, sizeof(text), "The rank %s goes. Who has it gets the one below it, or the one above when it is the lowest.", popName);
			break;
		case POP_WAR:
			title = "DECLARE WAR";
			yes = "DECLARE WAR";
			bad = true;
			snprintf(text, sizeof(text), "The war with %s begins at once, for both. It ends when both leaders want peace.", popName);
			break;
		case POP_JOIN:
			title = "JOIN";
			yes = "JOIN";
			snprintf(text, sizeof(text), "Do you join %s?", popName);
			break;
		}

		const bool type = Typing();
		const float x = 270 + m_dw / 2, w = 460, h = type ? 206.0f : 166.0f, y = 290 + (m_dh - h) / 2;
		Box(x, y, w, h, fill, 250, LIT);
		Text(x + 20, y + 14, title, LIT, F14B);
		Wrapped(x + 20, y + 42, text, TXT, F13, w - 40, 19);
		if (type)
		{
			char line[40];
			Box(x + 20, y + 106, w - 40, 36, box, 230, LIT);
			snprintf(line, sizeof(line), "%s%s", typed, ((int)(now * 2) & 1) ? "" : "|");
			Text(x + 32, y + 114, line, TXT, F16);
		}
		Button(x + 20, y + h - 48, 204, 32, yes, CanOk(m), bad ? BAD : TXT, ACT_OK);
		Button(x + w - 224, y + h - 48, 204, 32, "CANCEL", true, TXT, ACT_CANCEL);
		m_pop = false;
	}
};
} // namespace h9fac
