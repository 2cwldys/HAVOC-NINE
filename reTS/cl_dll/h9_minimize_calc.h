// ---- H9 minimized windows: the rules alone, with no engine ---------------------------------------------------------------------
// An ARP window that the server opened can be minimized with the "_" beside its X: it is hidden, and its server still has it open. Tabs
// along the top of the screen, and a strip in the inventory window, show what is minimized, one each with the window's title, and a press
// on one restores it where it was. The server closing a minimized window (its time ran out, it was answered elsewhere, another window took
// its place) takes it off, and a newer window in the same place is shown as any other. The "^" left of the "_" rolls a window up to its
// title bar where it stands, and the "V" it then shows rolls it down. h9_minimize.cpp is the engine's part; tests\minimize_test.cpp tests
// this file.
#pragma once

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

// What a rolled-up panel keeps of its rows: the run of title rows it opens with (title[i]: row i is a title), its first row when it opens
// with none; never more than it has.
inline int RolledRows(const bool* title, int rows)
{
	int k = 0;
	while (k < rows && title[k])
		k++;
	return k ? k : (rows > 0 ? 1 : 0);
}

// The HUD panels that are rolled up, by key, for as long as the game runs. A map change takes every panel down, and the server sends
// them again: what is rolled up waits the given seconds of the HUD's frames for its panel to come back, and one that has not by then is
// forgotten. A panel that comes back is rolled up as it was.
struct RollSet
{
	static const int MAX = 16;
	char key[MAX][PANEL_KEY_LEN] = {};
	bool seen[MAX] = {};
	int n = 0;
	float settle = 0.0f; // seconds left to wait after a map change, 0 while none is waited for

	int Find(const char* k) const
	{
		for (int i = 0; i < n; i++)
			if (!strncmp(key[i], k ? k : "", PANEL_KEY_LEN - 1))
				return i;
		return -1;
	}
	bool Has(const char* k) const { return k && k[0] && Find(k) >= 0; }

	// Rolled up or down. False when it cannot be kept: no key, or MAX already rolled up.
	bool Set(const char* k, bool rolled)
	{
		if (!k || !k[0])
			return false;
		const int i = Find(k);
		if (!rolled)
		{
			if (i >= 0)
			{
				for (int j = i; j + 1 < n; j++)
				{
					memcpy(key[j], key[j + 1], PANEL_KEY_LEN);
					seen[j] = seen[j + 1];
				}
				n--;
			}
			return true;
		}
		if (i >= 0)
			return true;
		if (n >= MAX)
			return false;
		CopyText(key[n], PANEL_KEY_LEN, k);
		seen[n] = true;
		n++;
		return true;
	}

	void Clear()
	{
		n = 0;
		settle = 0.0f;
	}

	// A new map: every panel rolled up waits to come back
	void MapChange(float wait)
	{
		for (int i = 0; i < n; i++)
			seen[i] = false;
		settle = n ? wait : 0.0f;
	}

	// Its panel is there again
	void Seen(const char* k)
	{
		const int i = Find(k);
		if (i >= 0)
			seen[i] = true;
	}

	// Every frame of the HUD, dt seconds after the last: when the wait has run out, what has not come back is forgotten. How many were.
	int Settle(float dt)
	{
		if (settle <= 0.0f)
			return 0;
		settle -= dt;
		if (settle > 0.0f)
			return 0;
		settle = 0.0f;
		int gone = 0;
		for (int i = n - 1; i >= 0; i--)
			if (!seen[i])
			{
				char k[PANEL_KEY_LEN];
				memcpy(k, key[i], PANEL_KEY_LEN);
				Set(k, false);
				gone++;
			}
		return gone;
	}
};
} // namespace h9min
