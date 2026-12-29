// h9_vgui_mouse.h without the engine: which menu row is under the mouse (the same layout CH9MenuPanel::paint() draws), the double-click
// rule (the same row within the time picks; another row, a row too late, or no row only marks), the system time's bounds, and when a
// menu that asked for the mouse brings the cursor up.
//   cmake --build <dir> --target vgui_mouse_test --config Release, then run vgui_mouse_test (or g++ -std=c++17 vgui_mouse_test.cpp)
#include "../h9_vgui_mouse.h"

#include <stdio.h>

static int g_checks = 0;
static int g_failed = 0;

static void Check(bool ok, const char* what)
{
	g_checks++;
	if (!ok)
	{
		g_failed++;
		printf("FAIL: %s\n", what);
	}
}

int main()
{
	using namespace h9vmouse;

	// A menu with a title: rows 1, 2, a row with no key, 3 (not pressable), a gap then 0 (Exit); keys 1, 2, 3 and 0 taken.
	const Row rows[] = {{1, 0}, {2, 1 /* dim, still pressable */}, {0, 0}, {3, kRowOff}, {10, kRowGap}};
	const int keys = 1 | 2 | 4 | 512;
	Layout l = {10, 20, 210, 24, true, false, keys, rows, 5};
	// the first row starts below the title's row and a third of a row: 20 + 24 + 8 = 52
	Check(RowTop(l, 0) == 52, "the first row is under the title");
	Check(RowAt(l, 50, 51) == 0, "above the first row: nothing");
	Check(RowAt(l, 50, 52) == 1, "the first row's top pixel is row 1");
	Check(RowAt(l, 50, 75) == 1, "the first row's last pixel is row 1");
	Check(RowAt(l, 50, 76) == 2, "the next pixel is row 2 (dim but pressable)");
	Check(RowAt(l, 50, 100 + 5) == 0, "a row without a key is nothing");
	Check(RowAt(l, 50, 124 + 5) == 0, "a not-pressable row (flag 16) is nothing");
	// the Exit row: 148 + half a row of gap = 160
	Check(RowTop(l, 4) == 160, "a gap row starts half a row lower");
	Check(RowAt(l, 50, 150) == 0, "the gap itself is nothing");
	Check(RowAt(l, 50, 160) == 10, "the 0 key's row");
	Check(RowAt(l, 50, 184) == 0, "below the last row: nothing");
	Check(RowAt(l, 6, 60) == 1 && RowAt(l, 213, 60) == 1, "a row reaches 4 pixels past the content box");
	Check(RowAt(l, 5, 60) == 0 && RowAt(l, 214, 60) == 0, "and no further");

	Layout untitled = l;
	untitled.titled = false;
	Check(RowAt(untitled, 50, 20) == 1 && RowAt(untitled, 50, 44) == 2, "without a title the rows start at the top of the box");

	Layout rolled = l;
	rolled.rolled = true;
	Check(RowAt(rolled, 50, 60) == 0, "a rolled-up menu has no choices");

	Layout fewer = l;
	fewer.keys = 1; // the menu takes key 1 alone
	Check(RowAt(fewer, 50, 80) == 0, "a row whose key the menu does not take is nothing");

	// The double-click rule.
	Clicks c;
	const double w = 0.4;
	Check(!Click(c, 1, 10.0, w) && c.marked == 1, "one click marks");
	Check(Click(c, 1, 10.3, w) && c.marked == 0, "a second click on the same row within the time picks, and clears the mark");
	Check(!Click(c, 1, 10.35, w) && c.marked == 1, "a third click marks again");
	Check(!Click(c, 2, 10.5, w) && c.marked == 2, "a click on another row only marks that one");
	Check(!Click(c, 2, 11.0, w) && c.marked == 2, "too slow: it only marks again");
	Check(Click(c, 2, 11.3, w), "and a quick one after it picks");
	Check(!Click(c, 0, 12.0, w) && c.marked == 0, "a click on nothing clears the mark");
	Check(!Click(c, 0, 12.1, w), "two clicks on nothing never pick");
	Clicks back;
	Check(!Click(back, 3, 20.0, w) && !Click(back, 3, 19.9, w), "a clock that went back never picks");
	Clicks button;
	Check(!Click(button, 1000 + 100 * 2 + 5, 1.0, w) && !Click(button, 1000 + 100 * 3 + 5, 1.1, w), "the same button of another panel is another target");

	// One click (cl_h9_menu_doubleclick 0).
	Check(ClickOnce(1, 0.25) && ClickOnce(10, 60.0), "one click picks");
	Check(!ClickOnce(1, 0.0) && !ClickOnce(1, 0.24), "not in the first quarter of a second");
	Check(!ClickOnce(0, 5.0), "a click on nothing picks nothing");
	Check(ClickOnce(1, -30.0), "a clock that went back (a new map) keeps no menu shut");

	// The system's double-click time.
	Check(Window(0) == 0.4, "no system time: 0.4 s");
	Check(Window(500) == 0.5, "Windows' default 500 ms");
	Check(Window(50) == 0.2 && Window(5000) == 1.0, "kept between 0.2 and 1 s");

	// A menu that asked for the mouse.
	Check(MenuWantsCursor(1, true, 1.0f, 1.0f), "a shown menu with the flag brings the cursor up");
	Check(!MenuWantsCursor(0, true, 1.0f, 1.0f), "one without the flag does not");
	Check(!MenuWantsCursor(1, false, 1.0f, 1.0f), "nor one not shown (closed, rolled up, minimized)");
	Check(!MenuWantsCursor(1, true, 0.0f, 1.0f), "cl_h9_npc_cursor 0 keeps it keys-only");
	Check(!MenuWantsCursor(1, true, 1.0f, 0.0f), "cl_h9_vgui_mouse 0 too");
	Check(MenuWantsCursor(3, true, 1.0f, 1.0f), "the flag is bit 0; the client's own numbering (2) does not matter");

	printf("vgui_mouse_test: %d checks, %d failed\n", g_checks, g_failed);
	return g_failed ? 1 : 0;
}
