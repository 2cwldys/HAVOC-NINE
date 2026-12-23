// ---- H9 minimized windows: the rules alone, with no engine ---------------------------------------------------------------------
// An ARP window that the server opened can be minimized with the "_" beside its X: it is hidden, and its server still has it open. Tabs
// along the top of the screen, and a strip in the inventory window, show what is minimized, one each with the window's title, and a press
// on one restores it where it was. The server closing a minimized window (its time ran out, it was answered elsewhere, another window took
// its place) takes it off, and a newer window in the same place is shown as any other. The "^" left of the "_" rolls a window up to its
// title bar where it stands, and the "V" it then shows rolls it down. h9_minimize.cpp is the engine's part; tests\minimize_test.cpp tests
// this file.
#pragma once

#include <stdio.h>
#include <string.h>

namespace h9min
{
// What a minimized window is. One of each kind is open at a time, but for the server's panels, which an id tells apart.
enum Kind
{
	NONE = 0,
	MENU,    // an ARP menu: the H9 MENU twin of the server's text menu (arpvgui_show_menu, h9vgui_show_menu)
	PANEL,   // a server's own panel (H9 PANEL)
	FACTION, // the faction window
	BANK,    // the bank and ATM window
	RANK,    // a recruiter's rank window
	TRADE,   // the exchange of goods
	SEARCH,  // the search of a handcuffed player
	INVENTORY, // the inventory window and the one beside it: rolled up, never minimized
	SHOP,    // the shop window
	KINDS
};

const int MAX = 8;        // windows minimized at once
const int ID_LEN = 24;    // an H9 VGUI id, 23 characters
const int TITLE_LEN = 40; // the strip's button, 39 characters

struct Entry
{
	int kind;
	char id[ID_LEN];       // which one of its kind: a server panel's id; "" for the kinds there is one of
	char title[TITLE_LEN]; // what its button says
	int order;             // when it was minimized: the strip goes oldest first
};

inline void CopyText(char* out, int size, const char* in)
{
	int n = 0;
	for (; in && in[n] && n + 1 < size; n++)
		out[n] = in[n];
	out[n] = 0;
}

// The minimized windows.
struct Shelf
{
	Entry e[MAX] = {};
	int n = 0;
	int clock = 0;

	int Find(int kind, const char* id) const
	{
		for (int i = 0; i < n; i++)
			if (e[i].kind == kind && !strcmp(e[i].id, id ? id : ""))
				return i;
		return -1;
	}
	bool Has(int kind, const char* id) const { return Find(kind, id) >= 0; }
	bool Any(int kind) const
	{
		for (int i = 0; i < n; i++)
			if (e[i].kind == kind)
				return true;
		return false;
	}

	// It is minimized. One that is there already keeps its place on the strip and takes the new title. False for no kind, or a full shelf.
	bool Add(int kind, const char* id, const char* title)
	{
		if (kind <= NONE || kind >= KINDS)
			return false;
		int i = Find(kind, id);
		if (i < 0)
		{
			if (n >= MAX)
				return false;
			i = n++;
			e[i].kind = kind;
			CopyText(e[i].id, ID_LEN, id ? id : "");
			e[i].order = ++clock;
		}
		CopyText(e[i].title, TITLE_LEN, title && title[0] ? title : "Window");
		return true;
	}

	// It is restored, or its server closed it. False when it was not minimized.
	bool Remove(int kind, const char* id)
	{
		const int i = Find(kind, id);
		if (i < 0)
			return false;
		for (int k = i; k + 1 < n; k++)
			e[k] = e[k + 1];
		n--;
		return true;
	}

	// Another window of this kind takes the place of the minimized one (a new menu replaces the last): it is shown, and the old is gone.
	// How many were taken off.
	int RemoveKind(int kind)
	{
		int gone = 0;
		for (int i = n - 1; i >= 0; i--)
			if (e[i].kind == kind)
			{
				Remove(e[i].kind, e[i].id);
				gone++;
			}
		return gone;
	}

	// The strip's button at position i, oldest first; null past the end.
	const Entry* At(int i) const { return i >= 0 && i < n ? &e[i] : nullptr; }

	// h9_restore: the place of the one minimized last, -1 with none
	int Newest() const
	{
		int best = -1;
		for (int i = 0; i < n; i++)
			if (best < 0 || e[i].order > e[best].order)
				best = i;
		return best;
	}
};

// h9_minimize and h9_rollup act on the newest window they can: opened[k] is when a window of kind k came up last (0: never), can[k] whether
// one is up now and the command may act on it. NONE when there is none.
inline int Newest(const int* opened, const bool* can, int kinds)
{
	int best = NONE;
	for (int k = NONE + 1; k < kinds; k++)
		if (can[k] && opened[k] > 0 && (best == NONE || opened[k] > opened[best]))
			best = k;
	return best;
}

// A rolled-up window is its title bar alone: as tall as the bar, never taller than the whole window.
inline int RolledTall(int full, int bar)
{
	return bar > 0 && bar < full ? bar : full;
}

// An ARP menu answers its number keys only while its rows are seen: rolled up or minimized, the keys are the weapons' again.
inline bool MenuTakesKeys(bool up, bool rolled, bool minimized)
{
	return up && !rolled && !minimized;
}

struct Rect
{
	int x, y, w, h;
};

// The buttons of a title bar from the right: last is the rightmost (the X), and the box k places to its left (1 the "_", 2 the "^") has its
// size, a gap between two.
inline Rect ChromeBox(const Rect& last, int k, int gap)
{
	Rect r = last;
	r.x = last.x - k * (last.w + gap);
	return r;
}

// The strip in a row from x across w: each button as wide as its title wants (want[i], in pixels) within [minW, maxW], gap between two.
// Those that do not fit are left out from the newest on. out[] gets the places of those that fit; *hidden how many are left out. Returns
// how many fit.
inline int StripLayout(int x, int y, int w, int h, const int* want, int n, int minW, int maxW, int gap, Rect* out, int* hidden)
{
	int fit = 0, at = x;
	for (int i = 0; i < n; i++)
	{
		int bw = want[i] < minW ? minW : want[i] > maxW ? maxW : want[i];
		if (at + bw > x + w)
			break;
		out[fit].x = at;
		out[fit].y = y;
		out[fit].w = bw;
		out[fit].h = h;
		fit++;
		at += bw + gap;
	}
	if (hidden)
		*hidden = n - fit;
	return fit;
}

// The tabs along the top of the screen, one for each minimized window, oldest first: a row at y as tall as h, in the middle of a screen sw
// wide, margin in from its sides, each tab as wide as its title wants within [minW, maxW]. hintW: the room for the words after the tabs
// that name the key to press (0: none); *hint gets its place, w 0 when there is none. Where not all fit, the hint goes first, then the tabs
// from the newest on. Returns how many tabs fit.
inline int TabLayout(int sw, int y, int h, const int* want, int n, int minW, int maxW, int gap, int margin, int hintW, Rect* out, int* hidden, Rect* hint)
{
	const int room = sw - 2 * margin;
	if (hint)
		*hint = Rect{0, y, 0, h};
	if (hintW > room)
		hintW = 0;
	int fit = StripLayout(0, y, room - (hintW > 0 ? hintW + gap : 0), h, want, n, minW, maxW, gap, out, hidden);
	if (hintW > 0 && fit < n)
	{
		hintW = 0; // the hint gives its room to the tabs
		fit = StripLayout(0, y, room, h, want, n, minW, maxW, gap, out, hidden);
	}
	const int tabs = fit ? out[fit - 1].x + out[fit - 1].w : 0;
	const int all = tabs + (hintW > 0 ? (fit ? gap : 0) + hintW : 0);
	int x0 = (sw - all) / 2;
	if (x0 < margin)
		x0 = margin;
	for (int i = 0; i < fit; i++)
		out[i].x += x0;
	if (hint && hintW > 0)
		*hint = Rect{x0 + tabs + (fit ? gap : 0), y, hintW, h};
	return fit;
}

// ---- the ARP HUD panels (h9_arphud.cpp) ------------------------------------------------------------------------------------------------
// A HUD panel is rolled up by what it is, not by the slot it is drawn in: its key is its title ("<< Havoc 9 Server >>", "Needs",
// "WANTED"), or "#hud<n>" for one that opens with no title.
const int PANEL_KEY_LEN = 48;

inline void PanelKey(const char* title, int hud, char* out, int size)
{
	if (title && title[0])
		CopyText(out, size, title);
	else if (size > 0)
	{
		const char k[6] = {'#', 'h', 'u', 'd', (char)('0' + (hud < 0 ? 0 : hud > 9 ? 9 : hud)), 0};
		CopyText(out, size, k);
	}
}

// h9_hud_scale: cl_h9_vgui_scale a step bigger (dir 1) or smaller (-1), in tenths, held within [0.5, 2.0]; dir 0 is the normal size, 1.0.
// The step starts from the size the panels are drawn at (UserScale): 0 or less, or not a number, is 1.0, and the rest is held in the range.
const float HUD_SCALE_MIN = 0.5f, HUD_SCALE_MAX = 2.0f;

inline float HudScaleStep(float cur, int dir)
{
	if (dir == 0)
		return 1.0f;
	if (!(cur > 0.0f))
		cur = 1.0f;
	else if (cur < HUD_SCALE_MIN)
		cur = HUD_SCALE_MIN;
	else if (cur > HUD_SCALE_MAX)
		cur = HUD_SCALE_MAX;
	int tenths = (int)(cur * 10.0f + 0.5f) + (dir > 0 ? 1 : -1);
	if (tenths < 5)
		tenths = 5;
	if (tenths > 20)
		tenths = 20;
	return (float)tenths / 10.0f;
}

// What a rolled-up panel keeps of its rows: the run of title rows it opens with (title[i]: row i is a title), its first row when it opens
// with none; never more than it has.
inline int RolledRows(const bool* title, int rows)
{
	int k = 0;
	while (k < rows && title[k])
		k++;
	return k ? k : (rows > 0 ? 1 : 0);
}

// ---- what the player left rolled up or minimized, kept for the next time -------------------------------------------------------------
// The archived cvar cl_h9_minimized keeps it, as cl_h9_windows keeps where the windows lie, so it holds on every server, through map
// changes and in later games, until the player rolls it down or restores it; h9_windows_reset forgets it all. Four marks:
//   MARK_HUD       a HUD panel rolled up, by its key (PanelKey)
//   MARK_CLOSED    a HUD panel closed by its X, by its key: hidden until h9_hud_reopen (independent of MARK_HUD: a closed panel that was rolled
//                  up comes back rolled up)
//   MARK_MINIMIZED a window minimized, by its kind and title (WindowKey): when one of that kind and title comes up, it is minimized at once
//   MARK_ROLLED    a window rolled up, by its kind and title: when one comes up, it is rolled up at once
// The cvar's text: the entries apart by '|', each its mark, ':' and its key ("h:Needs|c:WANTED|m:4/Bank"). A key keeps the printable characters but
// '"', ';', '|' and '\', which a config line or this text would take for something else.
const char MARK_HUD = 'h', MARK_MINIMIZED = 'm', MARK_ROLLED = 'r', MARK_CLOSED = 'c';
const int MEMO_MAX = 32;
const int MEMO_KEY = PANEL_KEY_LEN;
const int MEMO_TEXT = MEMO_MAX * (MEMO_KEY + 3) + 1;

inline bool MemoMark(char m)
{
	return m == MARK_HUD || m == MARK_MINIMIZED || m == MARK_ROLLED || m == MARK_CLOSED;
}

// A key as it is kept: the characters that may be in it, at most MEMO_KEY - 1 of them
inline void MemoKey(const char* in, char* out, int size)
{
	int n = 0;
	for (int i = 0; in && in[i] && n + 1 < size; i++)
	{
		const char c = in[i];
		if (c >= 32 && c < 127 && c != '"' && c != ';' && c != '|' && c != '\\')
			out[n++] = c;
	}
	if (size > 0)
		out[n] = 0;
}

// A window's key: its kind and its title ("4/Bank"); "Window" for one with no title
inline void WindowKey(int kind, const char* title, char* out, int size)
{
	char k[MEMO_KEY + 8];
	const int n = snprintf(k, sizeof(k), "%d/", kind);
	CopyText(k + n, (int)sizeof(k) - n, title && title[0] ? title : "Window");
	MemoKey(k, out, size);
}

struct Memo
{
	char mark[MEMO_MAX] = {};
	char key[MEMO_MAX][MEMO_KEY] = {};
	int n = 0;

	int Find(char m, const char* k) const
	{
		char c[MEMO_KEY];
		MemoKey(k, c, sizeof(c));
		if (!c[0])
			return -1;
		for (int i = 0; i < n; i++)
			if (mark[i] == m && !strcmp(key[i], c))
				return i;
		return -1;
	}
	bool Has(char m, const char* k) const { return Find(m, k) >= 0; }

	// Kept (on) or forgotten. False when it cannot be kept: no mark or no key, or MEMO_MAX kept already.
	bool Set(char m, const char* k, bool on)
	{
		char c[MEMO_KEY];
		MemoKey(k, c, sizeof(c));
		if (!MemoMark(m) || !c[0])
			return false;
		const int i = Find(m, c);
		if (!on)
		{
			if (i >= 0)
			{
				for (int j = i; j + 1 < n; j++)
				{
					mark[j] = mark[j + 1];
					memcpy(key[j], key[j + 1], MEMO_KEY);
				}
				n--;
			}
			return true;
		}
		if (i >= 0)
			return true;
		if (n >= MEMO_MAX)
			return false;
		mark[n] = m;
		CopyText(key[n], MEMO_KEY, c);
		n++;
		return true;
	}

	void Clear() { n = 0; }

	// Every entry of one mark forgotten (h9_hud_reopen: MARK_CLOSED), the others kept in their order. How many were forgotten.
	int ClearMark(char m)
	{
		int keep = 0;
		for (int i = 0; i < n; i++)
		{
			if (mark[i] == m)
				continue;
			if (keep != i)
			{
				mark[keep] = mark[i];
				memcpy(key[keep], key[i], MEMO_KEY);
			}
			keep++;
		}
		const int gone = n - keep;
		n = keep;
		return gone;
	}

	// The cvar's text; what does not fit in size is left out, entry by entry
	void Write(char* out, int size) const
	{
		int len = 0;
		if (size > 0)
			out[0] = 0;
		for (int i = 0; i < n; i++)
		{
			const int need = (len ? 1 : 0) + 2 + (int)strlen(key[i]);
			if (len + need + 1 > size)
				break;
			len += snprintf(out + len, size - len, "%s%c:%s", len ? "|" : "", mark[i], key[i]);
		}
	}

	// From the cvar's text: what is not an entry is passed over
	void Read(const char* text)
	{
		Clear();
		const char* p = text ? text : "";
		while (*p)
		{
			const char* end = strchr(p, '|');
			const int len = end ? (int)(end - p) : (int)strlen(p);
			if (len > 2 && p[1] == ':' && MemoMark(p[0]))
			{
				char k[MEMO_KEY];
				const int kl = len - 2 < MEMO_KEY - 1 ? len - 2 : MEMO_KEY - 1;
				memcpy(k, p + 2, kl);
				k[kl] = 0;
				Set(p[0], k, true);
			}
			p += len;
			if (*p == '|')
				p++;
		}
	}
};
} // namespace h9min
