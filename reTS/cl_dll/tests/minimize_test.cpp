// ---- H9 minimized and rolled-up windows: the rules alone (h9_minimize_calc.h), with no engine -------------------------------------------
// And the "^" of the windows that are drawn with no engine: the faction, bank and rank windows (h9_faction_ui.h, h9_bank_ui.h, h9_rank_ui.h)
// and the inventory window with the one beside it (h9_arpinv_ui.h).
//   cmake --build <dir> --target minimize_test --config Release, then run minimize_test
#include "h9_minimize_calc.h"
#include "h9_faction_ui.h"
#include "h9_bank_ui.h"
#include "h9_rank_ui.h"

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

static void Commands()
{
	// h9_minimize and h9_rollup: the newest that can be acted on
	int opened[KINDS] = {};
	bool can[KINDS] = {};
	CHECK(Newest(opened, can, KINDS) == NONE);
	opened[MENU] = 3;
	opened[FACTION] = 5;
	opened[INVENTORY] = 7;
	can[MENU] = can[FACTION] = true;
	CHECK(Newest(opened, can, KINDS) == FACTION);
	can[INVENTORY] = true;
	CHECK(Newest(opened, can, KINDS) == INVENTORY);
	can[INVENTORY] = can[FACTION] = false;
	CHECK(Newest(opened, can, KINDS) == MENU);
	// a kind that never came up is never the newest, whatever it says
	opened[MENU] = 0;
	CHECK(Newest(opened, can, KINDS) == NONE);

	// h9_restore: the one minimized last, wherever it stands on the strip
	Shelf s;
	CHECK(s.Newest() == -1);
	s.Add(MENU, "", "Menu");
	s.Add(BANK, "", "Bank");
	s.Add(RANK, "", "Ranks");
	CHECK(s.Newest() == 2);
	s.Add(MENU, "", "Menu again"); // it keeps its place, and is not minimized anew
	CHECK(s.Newest() == 2);
	s.Remove(RANK, "");
	CHECK(s.Newest() == 1 && s.At(1)->kind == BANK);
}

static void Rules()
{
	// rolled up, a window is its title bar alone
	CHECK(RolledTall(400, 30) == 30);
	CHECK(RolledTall(20, 30) == 20);
	CHECK(RolledTall(400, 0) == 400);
	// a menu answers its number keys only while its rows are seen
	CHECK(MenuTakesKeys(true, false, false));
	CHECK(!MenuTakesKeys(true, true, false));
	CHECK(!MenuTakesKeys(true, false, true));
	CHECK(!MenuTakesKeys(false, false, false));
	// the "_" and the "^" left of the X: the same row and size, apart
	const Rect x = {500, 10, 20, 20};
	const Rect m = ChromeBox(x, 1, 4), r = ChromeBox(x, 2, 4);
	CHECK(m.y == x.y && r.y == x.y && m.w == x.w && r.h == x.h);
	CHECK(m.x + m.w + 4 == x.x && r.x + r.w + 4 == m.x);
}

static void Tabs()
{
	Rect r[8], hint;
	int hidden = -1;
	// in the middle of the top of the screen, as wide as their titles, the hint after them
	const int want[] = {100, 200, 30};
	int fit = TabLayout(1280, 2, 20, want, 3, 48, 256, 4, 8, 150, r, &hidden, &hint);
	CHECK(fit == 3 && hidden == 0);
	CHECK(r[0].w == 100 && r[1].w == 200 && r[2].w == 48);
	CHECK(r[0].y == 2 && r[0].h == 20 && hint.y == 2 && hint.h == 20);
	CHECK(r[1].x == r[0].x + 104 && r[2].x == r[1].x + 204);
	CHECK(hint.w == 150 && hint.x == r[2].x + r[2].w + 4);
	const int left = r[0].x, right = 1280 - (hint.x + hint.w);
	CHECK(left - right >= -1 && left - right <= 1);
	// with a cursor up there is no hint
	fit = TabLayout(1280, 2, 20, want, 3, 48, 256, 4, 8, 0, r, &hidden, &hint);
	CHECK(fit == 3 && hint.w == 0);
	CHECK(r[0].x - (1280 - (r[2].x + r[2].w)) >= -1 && r[0].x - (1280 - (r[2].x + r[2].w)) <= 1);
	// where the tabs and the hint do not all fit, the hint goes first
	fit = TabLayout(400, 2, 20, want, 3, 48, 256, 4, 8, 150, r, &hidden, &hint);
	CHECK(fit == 3 && hidden == 0 && hint.w == 0);
	// a hint wider than the screen is never drawn
	fit = TabLayout(100, 2, 20, want, 0, 48, 256, 4, 8, 150, r, &hidden, &hint);
	CHECK(fit == 0 && hint.w == 0);
	// nothing minimized, a hint alone stays where it fits
	fit = TabLayout(1280, 2, 20, want, 0, 48, 256, 4, 8, 150, r, &hidden, &hint);
	CHECK(fit == 0 && hint.w == 150 && hint.x >= 8);
	// on every screen size the tabs and the hint stay on it and apart, and none is lost uncounted
	for (int w = 120; w <= 3840; w += 97)
	{
		const int many[] = {300, 120, 80, 300, 60, 200, 300, 90};
		for (int k = 0; k <= 8; k++)
		{
			fit = TabLayout(w, 2, 20, many, k, 48, w / 5, 4, 8, 140, r, &hidden, &hint);
			CHECK(fit + hidden == k);
			for (int i = 0; i < fit; i++)
			{
				CHECK(r[i].x >= 8 && r[i].x + r[i].w <= w - 8);
				if (i)
					CHECK(r[i].x >= r[i - 1].x + r[i - 1].w + 4);
			}
			if (hint.w > 0)
			{
				CHECK(hint.x >= 8 && hint.x + hint.w <= w - 8);
				CHECK(!fit || hint.x >= r[fit - 1].x + r[fit - 1].w + 4);
				CHECK(fit == k); // a hint only where every tab fits
			}
		}
	}
}

// ---- the faction, bank and rank windows --------------------------------------------------------------------------------------------

struct NullCanvas : h9fac::Canvas
{
	void Fill(int, int, int, int, const h9fac::Col&, int) override {}
	void Text(int, int, int, const char*, const h9fac::Col&) override {}
	int TextW(int, const char* s) override { return (int)strlen(s) * 7; }
	int Width() override { return 1280; }
	int Height() override { return 720; }
};

template <class U>
static const h9fac::Hit* FindAct(const U& u, int act)
{
	for (int i = 0; i < u.hits; i++)
		if (u.hit[i].act == act)
			return &u.hit[i];
	return nullptr;
}

template <class U>
static bool AllAbove(const U& u, int y)
{
	for (int i = 0; i < u.hits; i++)
		if (u.hit[i].y >= y)
			return false;
	return true;
}

static void FactionWindows()
{
	NullCanvas c;
	{
		h9fac::Model m;
		h9fac::Ui u;
		u.Draw(c, m, 0);
		CHECK(!FindAct(u, h9fac::ACT_ROLL) && !FindAct(u, h9fac::ACT_MIN)); // cl_h9_minimize 0
		u.minimizable = true;
		u.Draw(c, m, 0);
		const h9fac::Hit* roll = FindAct(u, h9fac::ACT_ROLL);
		const h9fac::Hit* min = FindAct(u, h9fac::ACT_MIN);
		const h9fac::Hit* x = FindAct(u, h9fac::ACT_CLOSE);
		CHECK(roll && min && x && c.stopY == 0);
		if (!roll || !min || !x)
			return;
		CHECK(roll->y == min->y && roll->x + roll->w <= min->x && min->x + min->w <= x->x);
		const int hitsWhole = u.hits;
		int wx, wy, ww, wh;
		u.Window(1280, 720, wx, wy, ww, wh);
		CHECK(u.Tall(wh) == wh);
		// "^": rolled up where it stands
		u.Press(m, roll->x + roll->w / 2, roll->y + roll->h / 2);
		CHECK(u.rolled);
		u.Draw(c, m, 0);
		CHECK(c.stopY > wy && c.stopY < wy + wh);
		CHECK(AllAbove(u, c.stopY) && u.hits < hitsWhole);
		CHECK(FindAct(u, h9fac::ACT_ROLL) && FindAct(u, h9fac::ACT_MIN) && FindAct(u, h9fac::ACT_CLOSE));
		int rx, ry, rw, rh;
		u.Window(1280, 720, rx, ry, rw, rh);
		CHECK(rx == wx && ry == wy && rw == ww);
		CHECK(u.Tall(wh) == c.stopY - wy);
		// its title bar still moves it; below the bar is not the window's, and it has no edge to size it by
		CHECK(u.HoldAt(wx + ww / 2, wy + 4 + (c.stopY - wy) / 2) == h9fac::HOLD_ALL);
		CHECK(u.HoldAt(wx + ww / 2, c.stopY + 20) == 0);
		CHECK(u.HoldAt(wx + 1, wy + wh - 2) == 0);
		// "V": rolled down, all of it again
		const h9fac::Hit* v = FindAct(u, h9fac::ACT_ROLL);
		u.Press(m, v->x + v->w / 2, v->y + v->h / 2);
		CHECK(!u.rolled);
		u.Draw(c, m, 0);
		CHECK(c.stopY == 0 && u.hits == hitsWhole);
		// a window that closes forgets it was rolled up
		u.Roll(true);
		u.Reset();
		CHECK(!u.rolled);
	}
	{
		h9fac::BankModel m;
		h9fac::BankUi u;
		u.minimizable = true;
		u.Draw(c, m, 0);
		const h9fac::Hit* roll = FindAct(u, h9fac::BankUi::B_ROLL);
		const h9fac::Hit* min = FindAct(u, h9fac::BankUi::B_MIN);
		CHECK(roll && min && c.stopY == 0);
		if (!roll || !min)
			return;
		CHECK(roll->y == min->y && roll->x + roll->w <= min->x);
		const arpinv::IRect whole = u.Rect(m, 1280, 720);
		u.Press(m, roll->x + roll->w / 2, roll->y + roll->h / 2);
		CHECK(u.rolled);
		u.Draw(c, m, 0);
		CHECK(c.stopY > whole.y && c.stopY < whole.B() && AllAbove(u, c.stopY));
		CHECK(u.Tall(whole.h) < whole.h && FindAct(u, h9fac::BankUi::B_CLOSE));
		u.Reset();
		CHECK(!u.rolled);
	}
	{
		h9fac::RankModel m;
		h9fac::RankUi u;
		u.minimizable = true;
		u.Draw(c, m, 0);
		const h9fac::Hit* roll = FindAct(u, h9fac::RankUi::R_ROLL);
		CHECK(roll && FindAct(u, h9fac::RankUi::R_MIN));
		if (!roll)
			return;
		u.Press(m, roll->x + roll->w / 2, roll->y + roll->h / 2);
		CHECK(u.rolled);
		u.Draw(c, m, 0);
		CHECK(c.stopY > 0 && AllAbove(u, c.stopY) && FindAct(u, h9fac::RankUi::R_ROLL));
	}
}

// ---- the inventory window and the one beside it ------------------------------------------------------------------------------------

static void Inventory()
{
	arpinv::Model md;
	md.open = true;
	md.slots = 16;
	arpinv::Ui ui;
	// no "^" with cl_h9_minimize 0
	arpinv::InvLayout L = arpinv::BuildLayout(md, 1280, 720, 12, 0, 0, &ui.win);
	CHECK(L.roll[0].w == 0);
	ui.win.rollable = true;
	L = arpinv::BuildLayout(md, 1280, 720, 12, 0, 0, &ui.win);
	const arpinv::IRect& r = L.roll[0];
	CHECK(r.w > 0 && r.y == L.xBtn.y && r.h == L.xBtn.h && r.R() <= L.xBtn.x);
	CHECK(r.x >= L.win.x && r.B() <= L.win.y + L.m.titleH);
	// a press on it rolls the window up to its title bar where it stands
	ui.MouseDown(md, L, 0, r.x + r.w / 2, r.y + r.h / 2, 0);
	CHECK(ui.win.rolled[0] && !ui.wantClose && ui.winDrag < 0);
	arpinv::InvLayout R = arpinv::BuildLayout(md, 1280, 720, 12, 0, 0, &ui.win);
	CHECK(R.win.x == L.win.x && R.win.y == L.win.y && R.win.w == L.win.w && R.win.h == L.m.titleH);
	CHECK(R.xBtn.w > 0 && R.roll[0].w > 0 && R.grid.w == 0 && R.tidy.w == 0 && R.info.w == 0);
	CHECK(R.CellAt(L.grid.x + 4, L.grid.y + 4, md.slots) == -1);
	// its title bar still drags it
	ui.MouseDown(md, R, 0, R.win.x + 40, R.win.y + 4, 0);
	CHECK(ui.winDrag == 0);
	ui.MouseUp(md, R, 0, R.win.x + 40, R.win.y + 4, 0);
	ui.MouseMove(md, R, R.win.x + 40, R.win.y + 4);
	// the "V" rolls it down
	ui.MouseDown(md, R, 0, R.roll[0].x + 2, R.roll[0].y + 2, 0);
	CHECK(!ui.win.rolled[0]);
	R = arpinv::BuildLayout(md, 1280, 720, 12, 0, 0, &ui.win);
	CHECK(R.win.h == L.win.h && R.grid.w == L.grid.w);

	// the search window beside it has its own
	md.search.open = true;
	md.search.cells = 12;
	L = arpinv::BuildLayout(md, 1280, 720, 12, 0, 0, &ui.win);
	CHECK(L.search && L.roll[2].w > 0 && L.roll[2].R() <= L.sx.x && L.roll[1].w == 0);
	ui.Roll(2, true);
	R = arpinv::BuildLayout(md, 1280, 720, 12, 0, 0, &ui.win);
	CHECK(R.swin.h == R.m.titleH && R.sgrid.w == 0 && R.sclose.w == 0 && R.sx.w > 0 && R.win.h == L.win.h);
	CHECK(R.SCellAt(L.sgrid.x + 4, L.sgrid.y + 4, md.search.cells) == -1);
	// a window that has closed forgets it was rolled up
	ui.Roll(0, true);
	ui.win.Forget(true, false, true);
	CHECK(ui.win.rolled[0] && ui.win.rolled[2]);
	ui.win.Forget(true, false, false);
	CHECK(ui.win.rolled[0] && !ui.win.rolled[2]);
	ui.win.Forget(false, false, false);
	CHECK(!ui.win.rolled[0]);
	// the exchange window rolls up as well
	md.search.open = false;
	md.trade.open = true;
	md.trade.cells = 8;
	L = arpinv::BuildLayout(md, 1280, 720, 12, 0, 0, &ui.win);
	CHECK(L.trade && L.roll[1].w > 0);
	ui.MouseDown(md, L, 0, L.roll[1].x + 2, L.roll[1].y + 2, 0);
	CHECK(ui.win.rolled[1]);
	R = arpinv::BuildLayout(md, 1280, 720, 12, 0, 0, &ui.win);
	CHECK(R.twin.h == R.m.titleH && R.offerMine.w == 0 && R.sealBtn.w == 0 && R.tx.w > 0);
}

// ---- the ARP HUD panels ------------------------------------------------------------------------------------------------------------

static void HudPanels()
{
	// a panel is what its title says, not the slot it is in
	char k[PANEL_KEY_LEN];
	PanelKey("<< Havoc 9 Server >>", 0, k, sizeof(k));
	CHECK(!strcmp(k, "<< Havoc 9 Server >>"));
	PanelKey("", 2, k, sizeof(k));
	CHECK(!strcmp(k, "#hud2"));
	PanelKey(nullptr, 4, k, sizeof(k));
	CHECK(!strcmp(k, "#hud4"));
	PanelKey("A title much longer than the room a key has, which goes on and on and on", 0, k, sizeof(k));
	CHECK(strlen(k) == PANEL_KEY_LEN - 1);

	// rolled up, the title rows it opens with stay, else its first row
	const bool a[] = {true, false, false, false};
	CHECK(RolledRows(a, 4) == 1);
	const bool b[] = {true, true, false};
	CHECK(RolledRows(b, 3) == 2);
	const bool c[] = {false, true, false};
	CHECK(RolledRows(c, 3) == 1);
	CHECK(RolledRows(a, 0) == 0);
	const bool d[] = {true, true};
	CHECK(RolledRows(d, 2) == 2);

	// what the player leaves rolled up or minimized, kept in cl_h9_minimized
	Memo m;
	CHECK(!m.Has(MARK_HUD, "Needs") && !m.Has(MARK_HUD, "") && !m.Has(MARK_HUD, nullptr));
	CHECK(m.Set(MARK_HUD, "<< Havoc 9 Server >>", true) && m.Set(MARK_HUD, "Needs", true));
	CHECK(m.Has(MARK_HUD, "<< Havoc 9 Server >>") && m.Has(MARK_HUD, "Needs") && !m.Has(MARK_HUD, "WANTED"));
	CHECK(!m.Has(MARK_ROLLED, "Needs")); // a mark of its own
	CHECK(m.Set(MARK_HUD, "Needs", true) && m.n == 2); // once
	CHECK(!m.Set(MARK_HUD, "", true) && !m.Set('x', "Needs", true) && m.n == 2);
	CHECK(m.Set(MARK_HUD, "Needs", false) && !m.Has(MARK_HUD, "Needs") && m.Has(MARK_HUD, "<< Havoc 9 Server >>"));
	CHECK(m.Set(MARK_HUD, "WANTED", false) && m.n == 1); // forgetting what is not kept is nothing

	// a window's key: its kind and its title
	char wk[MEMO_KEY];
	WindowKey(BANK, "ATM", wk, sizeof(wk));
	CHECK(!strcmp(wk, "4/ATM"));
	WindowKey(MENU, "", wk, sizeof(wk));
	CHECK(!strcmp(wk, "1/Window"));
	CHECK(m.Set(MARK_MINIMIZED, "4/ATM", true) && m.Set(MARK_ROLLED, "1/Dock Master", true));

	// what a config line or the text would take for something else is left out of a key, the same way when it is looked for
	MemoKey("a \"b\"; c|d\\e\tf", wk, sizeof(wk));
	CHECK(!strcmp(wk, "a b cdef"));
	CHECK(m.Set(MARK_HUD, "[ARP \"OOC\"]", true) && m.Has(MARK_HUD, "[ARP OOC]") && m.Has(MARK_HUD, "[ARP \"OOC\"]"));

	// the cvar's text, and back: the same entries, in the same order
	char text[MEMO_TEXT];
	m.Write(text, sizeof(text));
	CHECK(!strcmp(text, "h:<< Havoc 9 Server >>|m:4/ATM|r:1/Dock Master|h:[ARP OOC]"));
	Memo back;
	back.Read(text);
	CHECK(back.n == 4 && back.Has(MARK_HUD, "<< Havoc 9 Server >>") && back.Has(MARK_MINIMIZED, "4/ATM") && back.Has(MARK_ROLLED, "1/Dock Master") &&
		  back.Has(MARK_HUD, "[ARP OOC]"));
	char again[MEMO_TEXT];
	back.Write(again, sizeof(again));
	CHECK(!strcmp(text, again));
	// a text somebody typed: what is not an entry is passed over
	back.Read("h:Needs||x:No|m:|r|m:4/Faction|h:Needs");
	CHECK(back.n == 2 && back.Has(MARK_HUD, "Needs") && back.Has(MARK_MINIMIZED, "4/Faction"));
	back.Read("");
	CHECK(back.n == 0);
	back.Read(nullptr);
	CHECK(back.n == 0);

	// a panel closed by its X: a mark of its own, apart from its roll-up, and kept the same way
	Memo cm;
	CHECK(MemoMark(MARK_CLOSED) && MARK_CLOSED == 'c');
	CHECK(cm.Set(MARK_CLOSED, "WANTED", true) && cm.Has(MARK_CLOSED, "WANTED") && !cm.Has(MARK_HUD, "WANTED"));
	CHECK(cm.Set(MARK_HUD, "WANTED", true) && cm.Has(MARK_HUD, "WANTED") && cm.Has(MARK_CLOSED, "WANTED") && cm.n == 2);
	CHECK(cm.Set(MARK_HUD, "WANTED", false) && cm.Has(MARK_CLOSED, "WANTED") && !cm.Has(MARK_HUD, "WANTED")); // rolled down, still closed
	CHECK(cm.Set(MARK_HUD, "MECH", true) && cm.Set(MARK_CLOSED, "MECH", true) && cm.Set(MARK_CLOSED, "MECH", false) && cm.Has(MARK_HUD, "MECH") &&
		  !cm.Has(MARK_CLOSED, "MECH")); // shown again, still rolled up
	CHECK(cm.Set(MARK_CLOSED, "Needs", true) && cm.Set(MARK_ROLLED, "1/Dock Master", true) && cm.n == 4);
	char ct[MEMO_TEXT];
	cm.Write(ct, sizeof(ct));
	CHECK(!strcmp(ct, "c:WANTED|h:MECH|c:Needs|r:1/Dock Master"));
	Memo cb;
	cb.Read(ct);
	CHECK(cb.n == 4 && cb.Has(MARK_CLOSED, "WANTED") && cb.Has(MARK_HUD, "MECH") && cb.Has(MARK_CLOSED, "Needs") && cb.Has(MARK_ROLLED, "1/Dock Master") &&
		  !cb.Has(MARK_HUD, "WANTED") && !cb.Has(MARK_CLOSED, "MECH"));
	char ct2[MEMO_TEXT];
	cb.Write(ct2, sizeof(ct2));
	CHECK(!strcmp(ct, ct2));
	// a typed text with closed panels: what is not an entry is passed over
	cb.Read("c:Needs|c:|C:WANTED|c|c:<< Havoc 9 Server >>|h:Needs|c:Needs");
	CHECK(cb.n == 3 && cb.Has(MARK_CLOSED, "Needs") && cb.Has(MARK_CLOSED, "<< Havoc 9 Server >>") && cb.Has(MARK_HUD, "Needs") &&
		  !cb.Has(MARK_CLOSED, "WANTED"));
	// h9_hud_reopen: every closed panel forgotten, the rest kept in its order
	CHECK(cm.ClearMark(MARK_CLOSED) == 2 && cm.n == 2 && !cm.Has(MARK_CLOSED, "WANTED") && !cm.Has(MARK_CLOSED, "Needs") && cm.Has(MARK_HUD, "MECH") &&
		  cm.Has(MARK_ROLLED, "1/Dock Master"));
	cm.Write(ct, sizeof(ct));
	CHECK(!strcmp(ct, "h:MECH|r:1/Dock Master"));
	CHECK(cm.ClearMark(MARK_CLOSED) == 0 && cm.n == 2);
	CHECK(cb.ClearMark(MARK_CLOSED) == 2 && cb.n == 1 && cb.Has(MARK_HUD, "Needs"));
	Memo e;
	CHECK(e.ClearMark(MARK_CLOSED) == 0 && e.n == 0);
	// a text with no room writes what fits, entry by entry
	char small[20];
	m.Write(small, sizeof(small));
	CHECK(!strcmp(small, ""));
	char room[40];
	m.Write(room, sizeof(room));
	CHECK(!strcmp(room, "h:<< Havoc 9 Server >>|m:4/ATM"));

	// h9_windows_reset forgets it all
	m.Clear();
	CHECK(m.n == 0 && !m.Has(MARK_HUD, "<< Havoc 9 Server >>"));
	// a full memo keeps the ones it has, and the whole of it fits the cvar's text
	for (int i = 0; i < MEMO_MAX; i++)
	{
		char key[MEMO_KEY];
		snprintf(key, sizeof(key), "p%02d %s", i, "a title as long as a key may be, and on, and on, and");
		CHECK(m.Set(MARK_ROLLED, key, true));
	}
	CHECK(!m.Set(MARK_HUD, "one more", true) && m.n == MEMO_MAX);
	char full[MEMO_TEXT];
	m.Write(full, sizeof(full));
	back.Read(full);
	CHECK(back.n == MEMO_MAX);
}

// ---- h9_hud_scale -----------------------------------------------------------------------------------------------------------------

static bool Near(float a, float b)
{
	return a - b < 0.001f && b - a < 0.001f;
}

static void HudScale()
{
	CHECK(Near(HudScaleStep(1.0f, 1), 1.1f));
	CHECK(Near(HudScaleStep(1.0f, -1), 0.9f));
	CHECK(Near(HudScaleStep(1.4f, 0), 1.0f) && Near(HudScaleStep(0.5f, 0), 1.0f));
	// held within 0.5 to 2.0
	CHECK(Near(HudScaleStep(2.0f, 1), 2.0f) && Near(HudScaleStep(1.95f, 1), 2.0f));
	CHECK(Near(HudScaleStep(0.5f, -1), 0.5f) && Near(HudScaleStep(0.55f, -1), 0.5f));
	// a value set by hand snaps to tenths
	CHECK(Near(HudScaleStep(1.23f, 1), 1.3f) && Near(HudScaleStep(1.27f, -1), 1.2f));
	// from what the panels are drawn at: 0 or less is 1.0, below 0.5 is 0.5, above 2.0 is 2.0
	CHECK(Near(HudScaleStep(0.0f, 1), 1.1f) && Near(HudScaleStep(-3.0f, -1), 0.9f));
	CHECK(Near(HudScaleStep(0.2f, 1), 0.6f) && Near(HudScaleStep(9.0f, -1), 1.9f));
	// ten steps up from 1.0 reach 2.0, and stay
	float f = 1.0f;
	for (int i = 0; i < 12; i++)
		f = HudScaleStep(f, 1);
	CHECK(Near(f, 2.0f));
	for (int i = 0; i < 20; i++)
		f = HudScaleStep(f, -1);
	CHECK(Near(f, 0.5f));
}

int main()
{
	Shelving();
	Full();
	Strip();
	Commands();
	Rules();
	Tabs();
	FactionWindows();
	Inventory();
	HudPanels();
	HudScale();
	printf("%d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
