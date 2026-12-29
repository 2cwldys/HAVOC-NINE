// H9: the mouse on H9 VGUI menus and server panels, its rules alone (no engine, no VGUI), so tests\vgui_mouse_test.cpp can check them.
//
// While the cursor is up (M's ARP menu, I's inventory, or a menu that asked for the mouse at an ARP salesman), a menu's choice is picked
// with a double-click: the first click on a row marks it, a second click on the same row within the system's double-click time picks it,
// exactly as its number key would (CHudMenu::SelectMenuItem, so the server sees the same menuselect). A click elsewhere, on another row,
// or too late only marks. A server panel's button works the same way and sends what its number key sends. docs\H9_VGUI.txt 4d.
#pragma once

namespace h9vmouse
{
// the row flags of h9_vgui.h (H9V_ROW_GAP, H9V_ROW_OFF); h9_vgui.cpp checks they are the same
const int kRowGap = 4;
const int kRowOff = 16;

struct Row
{
	int key;   // 1-10 (10 is the 0 key), 0 for a row without a key
	int flags; // H9V_ROW_*
};

// A menu's rows as CH9MenuPanel::paint() lays them out, in the panel's own pixels: the content box (cx0, cy0, cx1), the height of a row,
// whether it has a title (a row and a third of one above the first row), and each row's gap (half a row above it).
struct Layout
{
	int cx0, cy0, cx1;
	int rowTall;
	bool titled;
	bool rolled; // rolled up: the title's row alone, no choices
	int keys;    // the menu's keys, bit 0 = key 1 ... bit 9 = key 0
	const Row* rows;
	int numRows;
};

// Whether a row can be pressed: it has a key the menu takes, and it is not "not pressable" (H9V_ROW_OFF).
inline bool Pressable(const Row& r, int keys)
{
	return r.key >= 1 && r.key <= 10 && (keys & (1 << (r.key - 1))) != 0 && (r.flags & kRowOff) == 0;
}

// The top of row i (its gap already passed), or of the row after the last for i == numRows.
inline int RowTop(const Layout& l, int i)
{
	int y = l.cy0;
	if (l.titled)
		y += l.rowTall + l.rowTall / 3;
	for (int k = 0; k < i && k < l.numRows; k++)
	{
		if (l.rows[k].flags & kRowGap)
			y += l.rowTall / 2;
		y += l.rowTall;
	}
	if (i < l.numRows && (l.rows[i].flags & kRowGap))
		y += l.rowTall / 2;
	return y;
}

// The key of the pressable row under the point (the panel's own pixels), or 0: no row there, a row without a key, one the menu does not
// take, a "not pressable" row, or a rolled-up panel. A row reaches 4 pixels past the content box on each side, as its highlight does.
inline int RowAt(const Layout& l, int x, int y)
{
	if (l.rolled || l.rows == nullptr || l.rowTall <= 0 || x < l.cx0 - 4 || x >= l.cx1 + 4)
		return 0;
	for (int i = 0; i < l.numRows; i++)
	{
		const int top = RowTop(l, i);
		if (y >= top && y < top + l.rowTall)
			return Pressable(l.rows[i], l.keys) ? l.rows[i].key : 0;
	}
	return 0;
}

// The double-click: what was marked last, and when.
struct Clicks
{
	int marked = 0;      // the row (a menu's key, or a panel's button + 100 * its slot) the last click marked, 0 none
	double at = -1000.0; // when
};

// A click on `target` (0: nothing that can be picked) at `now`. Returns true when it picks: a second click on the marked target within
// `window` seconds. A pick clears the mark (a third click marks again); anything else marks the target (or clears the mark on 0).
inline bool Click(Clicks& s, int target, double now, double window)
{
	if (target != 0 && target == s.marked && now >= s.at && now - s.at <= window)
	{
		s.marked = 0;
		s.at = -1000.0;
		return true;
	}
	s.marked = target;
	s.at = now;
	return false;
}

// A click where one is enough (cl_h9_menu_doubleclick 0): it picks what it is on, except in the first moment after the menu came up (up:
// seconds since), when it is still the shot, or the second half of a double-click, that was meant for what was there before.
const double SETTLE = 0.25;
inline bool ClickOnce(int target, double up)
{
	return target != 0 && (up < 0 || up >= SETTLE);
}

// The system's double-click time in seconds: Windows' GetDoubleClickTime() in milliseconds where there is one (pass it), else 0.4 s;
// kept between 0.2 and 1 s so a strange setting can neither make it impossible nor turn two single clicks a second apart into a pick.
inline double Window(unsigned int systemMs)
{
	if (systemMs == 0)
		return 0.4;
	double s = systemMs / 1000.0;
	return s < 0.2 ? 0.2 : (s > 1.0 ? 1.0 : s);
}

// Whether a menu that asked for the mouse brings the cursor up: its flag (bit 0 of the MENU message's flags), the player's
// cl_h9_npc_cursor and cl_h9_vgui_mouse, and the menu being shown as a panel at all.
inline bool MenuWantsCursor(int menuFlags, bool shown, float npcCursor, float vguiMouse)
{
	return shown && (menuFlags & 1) != 0 && npcCursor != 0.0f && vguiMouse != 0.0f;
}
} // namespace h9vmouse
