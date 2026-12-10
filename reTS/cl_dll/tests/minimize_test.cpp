// ---- H9 minimized windows: the rules alone (h9_minimize_calc.h), with no engine ------------------------------------------------------
//   cmake --build <dir> --target minimize_test --config Release, then run minimize_test
#include "h9_minimize_calc.h"

#include <stdio.h>

using namespace h9min;

static int s_fail = 0, s_pass = 0;
#define CHECK(c)                                                \
	do                                                          \
	{                                                           \
		if (c)                                                  \
			s_pass++;                                           \
		else                                                    \
		{                                                       \
			s_fail++;                                           \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
		}                                                       \
	} while (0)

static void Shelving()
{
	Shelf s;
	CHECK(s.n == 0 && !s.At(0));
	// what can be minimized
	CHECK(!s.Add(NONE, "", "x"));
	CHECK(!s.Add(KINDS, "", "x"));
	CHECK(s.Add(MENU, "", "Ship terminal"));
	CHECK(s.Add(BANK, nullptr, "Bank"));
	CHECK(s.Add(PANEL, "orders", "Soldier orders"));
	CHECK(s.n == 3);
	CHECK(s.Has(MENU, "") && s.Has(BANK, "") && s.Has(PANEL, "orders"));
	CHECK(!s.Has(PANEL, "other") && !s.Has(FACTION, ""));
	// the strip: oldest first, with their titles
	CHECK(s.At(0)->kind == MENU && !strcmp(s.At(0)->title, "Ship terminal"));
	CHECK(s.At(1)->kind == BANK && !strcmp(s.At(1)->title, "Bank"));
	CHECK(s.At(2)->kind == PANEL && !strcmp(s.At(2)->id, "orders"));
	CHECK(!s.At(3) && !s.At(-1));
	// minimized again: its place stays, its title is the new one
	CHECK(s.Add(MENU, "", "Gate"));
	CHECK(s.n == 3 && s.At(0)->kind == MENU && !strcmp(s.At(0)->title, "Gate"));
	// a window with no title still has a button that says something
	CHECK(s.Add(RANK, "", ""));
	CHECK(!strcmp(s.At(3)->title, "Window"));
	// a title longer than the button holds is cut, never overrun
	CHECK(s.Add(FACTION, "", "A faction window with a very long title that goes on and on"));
	CHECK(strlen(s.At(4)->title) == TITLE_LEN - 1);
	// restored: off the strip, the others close up in their order
	CHECK(s.Remove(BANK, ""));
	CHECK(!s.Remove(BANK, ""));
	CHECK(s.n == 4 && s.At(1)->kind == PANEL && s.At(2)->kind == RANK);
	// the server closes one that is minimized
	CHECK(s.Remove(PANEL, "orders") && !s.Has(PANEL, "orders"));
	// a new menu takes the place of the minimized one: the old one is gone, the new one is shown
	CHECK(s.RemoveKind(MENU) == 1 && !s.Any(MENU));
	CHECK(s.RemoveKind(MENU) == 0);
	CHECK(s.n == 2 && s.At(0)->kind == RANK && s.At(1)->kind == FACTION);
}

static void Full()
{
	Shelf s;
	char id[8];
	for (int i = 0; i < MAX; i++)
	{
		snprintf(id, sizeof(id), "p%d", i);
		CHECK(s.Add(PANEL, id, id));
	}
	// a full shelf takes no more, and the window stays as it is
	CHECK(!s.Add(MENU, "", "Menu"));
	CHECK(s.n == MAX);
	// one that is there already may still change its title
	CHECK(s.Add(PANEL, "p3", "renamed") && !strcmp(s.At(3)->title, "renamed"));
	CHECK(s.Remove(PANEL, "p0") && s.Add(MENU, "", "Menu"));
	CHECK(s.At(MAX - 1)->kind == MENU);
	// the order goes on: the newest is last
	CHECK(s.At(MAX - 1)->order > s.At(MAX - 2)->order);
}

static void Strip()
{
	Rect r[8];
	int hidden = -1;
	// as wide as their titles want, within the least and the most
	const int want[] = {40, 90, 300};
	int fit = StripLayout(10, 500, 400, 24, want, 3, 60, 160, 6, r, &hidden);
	CHECK(fit == 3 && hidden == 0);
	CHECK(r[0].x == 10 && r[0].w == 60 && r[0].y == 500 && r[0].h == 24);
	CHECK(r[1].x == 76 && r[1].w == 90);
	CHECK(r[2].x == 172 && r[2].w == 160);
	// no button leaves the strip: those that do not fit are left out and counted
	fit = StripLayout(0, 0, 200, 20, want, 3, 60, 160, 6, r, &hidden);
	CHECK(fit == 2 && hidden == 1);
	CHECK(r[1].x + r[1].w <= 200);
	// none fits, none drawn
	fit = StripLayout(0, 0, 40, 20, want, 3, 60, 160, 6, r, &hidden);
	CHECK(fit == 0 && hidden == 3);
	// nothing minimized: nothing to place
	fit = StripLayout(0, 0, 400, 20, want, 0, 60, 160, 6, r, &hidden);
	CHECK(fit == 0 && hidden == 0);
	// on every screen size the buttons stay inside the strip they are given
	for (int w = 120; w <= 3840; w += 97)
	{
		const int many[] = {300, 300, 300, 300, 300, 300, 300, 300};
		fit = StripLayout(5, 5, w, 20, many, 8, 60, 160, 4, r, &hidden);
		CHECK(fit + hidden == 8);
		for (int i = 0; i < fit; i++)
			CHECK(r[i].x >= 5 && r[i].x + r[i].w <= 5 + w);
	}
}

int main()
{
	Shelving();
	Full();
	Strip();
	printf("%d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
