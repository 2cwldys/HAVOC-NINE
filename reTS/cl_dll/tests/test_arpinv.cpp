// Tests of the ARP inventory window's model and clicks (h9_arpinv_model.h, h9_arpinv_ui.h). They need no game:
//   cl /std:c++17 /EHsc /I.. test_arpinv.cpp && test_arpinv.exe
// (g++ -std=c++17 -I.. test_arpinv.cpp works too). Exit 0: every check passed.
#include "../h9_arpinv_draw.h"
#include "../h9_arpinv_icons.h"

#include <stdio.h>
#include <memory>
#include <string>
#include <vector>

using namespace arpinv;

static int g_checks = 0, g_fails = 0;
#define CHECK(cond)                                                                                              \
	do                                                                                                           \
	{                                                                                                            \
		g_checks++;                                                                                              \
		if (!(cond))                                                                                             \
		{                                                                                                        \
			g_fails++;                                                                                           \
			printf("FAIL line %d: %s\n", __LINE__, #cond);                                                       \
		}                                                                                                        \
	} while (0)
#define CHECK_STR(a, b)                                                                                          \
	do                                                                                                           \
	{                                                                                                            \
		g_checks++;                                                                                              \
		if (std::string(a) != std::string(b))                                                                    \
		{                                                                                                        \
			g_fails++;                                                                                           \
			printf("FAIL line %d: \"%s\" != \"%s\"\n", __LINE__, std::string(a).c_str(), std::string(b).c_str()); \
		}                                                                                                        \
	} while (0)

// ---- message builders, written from DESIGN.md section 3 only
struct Msg
{
	std::vector<unsigned char> b;
	Msg& Byte(int v) { b.push_back((unsigned char)v); return *this; }
	Msg& Short(int v) { b.push_back((unsigned char)(v & 255)); b.push_back((unsigned char)((v >> 8) & 255)); return *this; }
	Msg& Long(int v) { for (int i = 0; i < 4; i++) b.push_back((unsigned char)((v >> (8 * i)) & 255)); return *this; }
	Msg& Str(const char* s) { for (; *s; s++) b.push_back((unsigned char)*s); b.push_back(0); return *this; }
	const void* data() const { return b.data(); }
	int size() const { return (int)b.size(); }
};

static void Open(Model& md, int slots, int flags = 4, const char* name = "VOSS, ADRIAN", const char* job = "CADET", int wallet = 500, int bank = 1250)
{
	Msg m;
	m.Byte(INV_OPEN).Byte(flags).Short(slots).Long(wallet).Long(bank).Str(name).Str(job);
	CHECK(md.OnInv(m.data(), m.size(), 1.0f));
}

static void Catalog(Model& md, std::vector<std::pair<int, const char*>> items, int stack = 20)
{
	Msg m;
	m.Byte(INV_CATALOG).Byte((int)items.size());
	for (auto& it : items)
		m.Short(it.first).Short(stack).Byte(0).Str(it.second);
	md.OnInv(m.data(), m.size(), 1.0f);
}

static void Slots(Model& md, int first, std::vector<std::pair<int, int>> cells)
{
	Msg m;
	m.Byte(INV_SLOTS).Short(first).Byte((int)cells.size());
	for (auto& c : cells)
		m.Short(c.first).Short(c.second);
	md.OnInv(m.data(), m.size(), 1.0f);
}

static const int SOUP = 1, PIZZA = 2, KEY = 3, CARD = 4;

static Model Stocked(int slots = 32)
{
	Model md;
	Open(md, slots);
	Catalog(md, {{SOUP, "Soda"}, {PIZZA, "Pizza"}, {KEY, "Rope"}, {CARD, "Permit"}});
	Slots(md, 0, {{SOUP, 6}, {PIZZA, 2}, {0, 0}, {KEY, 1}, {CARD, 1}});
	return md;
}

static std::vector<std::string> Drain(Ui& ui)
{
	std::vector<std::string> v;
	for (int i = 0; i < ui.nout; i++)
		v.push_back(ui.out[i].text);
	ui.nout = 0;
	return v;
}

static InvLayout Lay(const Model& md, const Ui& ui, int sw = 1280, int sh = 720)
{
	return BuildLayout(md, sw, sh, 12, ui.scroll, ui.sScroll, &ui.win);
}

static void Click(Ui& ui, Model& md, int button, int x, int y, float now = 10.0f)
{
	InvLayout L = Lay(md, ui);
	ui.MouseMove(md, L, x, y);
	ui.MouseDown(md, L, button, x, y, now);
	ui.MouseUp(md, L, button, x, y, now);
}

static void Center(const IRect& r, int& x, int& y)
{
	x = r.x + r.w / 2;
	y = r.y + r.h / 2;
}

static void TestWire()
{
	Model md;
	Open(md, 32, 4 | 1);
	CHECK(md.open);
	CHECK(md.slots == 32);
	CHECK(md.credits && md.over && !md.unlimited);
	CHECK_STR(md.name, "VOSS, ADRIAN");
	CHECK_STR(md.job, "CADET");
	CHECK(md.wallet == 500 && md.bank == 1250);

	Catalog(md, {{SOUP, "Soda"}, {PIZZA, "Pizza"}});
	CHECK(md.FindKind(SOUP) && md.FindKind(PIZZA));
	CHECK_STR(md.KindName(SOUP), "Soda");
	CHECK(md.FindKind(SOUP)->stackMax == 20);
	CHECK_STR(md.KindName(99), "ITEM");

	Slots(md, 0, {{SOUP, 6}, {PIZZA, 2}, {0, 0}, {SOUP, 14}});
	CHECK(md.cells[0].kind == SOUP && md.cells[0].n == 6);
	CHECK(md.cells[2].kind == 0 && md.cells[2].n == 0);
	CHECK(md.cells[3].n == 14);
	CHECK(md.Used() == 3);

	// a changed single cell
	Slots(md, 1, {{0, 0}});
	CHECK(md.cells[1].kind == 0 && md.Used() == 2);

	// money
	{
		Msg m;
		m.Byte(INV_MONEY).Long(77).Long(88);
		md.OnInv(m.data(), m.size(), 2.0f);
		CHECK(md.wallet == 77 && md.bank == 88);
	}
	// a description
	{
		Msg m;
		m.Byte(INV_DESC).Short(SOUP).Str("A can of soda.");
		md.OnInv(m.data(), m.size(), 2.0f);
		CHECK(md.FindKind(SOUP)->haveDesc);
		CHECK_STR(md.FindKind(SOUP)->desc, "A can of soda.");
	}
	// a note
	{
		Msg m;
		m.Byte(INV_NOTE).Byte(1).Str("Your inventory is full.");
		md.OnInv(m.data(), m.size(), 3.0f);
		CHECK_STR(md.note, "Your inventory is full.");
		CHECK(md.noteLevel == 1 && md.noteUntil > 3.0f);
	}
	// reserve
	{
		Msg m;
		m.Byte(INV_RESERVE).Short(0).Byte(2).Short(4).Short(0);
		md.OnInv(m.data(), m.size(), 3.0f);
		CHECK(md.cells[0].reserved == 4 && md.cells[1].reserved == 0);
	}
	// close
	{
		Msg m;
		m.Byte(INV_CLOSE);
		md.OnInv(m.data(), m.size(), 4.0f);
		CHECK(!md.open);
	}
	// the server is not believed: truncated, unterminated, out of range, negative, huge
	{
		Model h = Stocked();
		Msg m;
		m.Byte(INV_SLOTS).Short(0).Byte(3).Short(SOUP).Short(5);   // two cells short
		h.OnInv(m.data(), m.size(), 1.0f);
		CHECK(h.msgsBad >= 1);
		CHECK(h.cells[0].n == 5);          // the one complete cell is taken
		CHECK(h.cells[1].n == 2);          // the cells that never came are left as they were
	}
	{
		Model h = Stocked();
		Msg m;
		m.Byte(INV_SLOTS).Short(500).Byte(1).Short(SOUP).Short(5);   // past MAX_CELLS
		h.OnInv(m.data(), m.size(), 1.0f);
		CHECK(h.cells[0].n == 6 && h.slots <= MAX_CELLS);
	}
	{
		Model h = Stocked();
		Msg m;
		m.Byte(INV_SLOTS).Short(0).Byte(1).Short(SOUP).Short(-5);   // a negative count empties the cell
		h.OnInv(m.data(), m.size(), 1.0f);
		CHECK(h.cells[0].kind == 0);
	}
	{
		Model h = Stocked();
		Msg m;
		m.Byte(INV_SLOTS).Short(0).Byte(1).Short(SOUP).Short(30000);   // a huge count is cut
		h.OnInv(m.data(), m.size(), 1.0f);
		CHECK(h.cells[0].n == MAX_COUNT);
	}
	{
		Model h;
		Msg m;
		m.Byte(INV_OPEN).Byte(0).Short(32).Long(1).Long(1);   // no strings
		CHECK(!h.OnInv(m.data(), m.size(), 1.0f));
		CHECK(!h.open && h.msgsBad == 1);
		Msg e;
		CHECK(!h.OnInv(e.data(), e.size(), 1.0f));
		Msg u;
		u.Byte(77);   // an op nobody knows
		CHECK(!h.OnInv(u.data(), u.size(), 1.0f));
		CHECK(h.msgsBad == 3);
	}
	{
		Model h;
		Msg m;
		m.Byte(INV_OPEN).Byte(0).Short(9999).Long(-5).Long(-6).Str("A").Str("B");   // slots cut, negative money zero
		h.OnInv(m.data(), m.size(), 1.0f);
		CHECK(h.slots == MAX_CELLS && h.wallet == 0 && h.bank == 0);
	}
	{
		// a string with control characters and a long one
		Model h;
		std::string longname(80, 'x');
		Msg m;
		m.Byte(INV_OPEN).Byte(0).Short(8).Long(0).Long(0).Str(longname.c_str()).Str("J");
		h.OnInv(m.data(), m.size(), 1.0f);
		CHECK(strlen(h.name) == NAME_LEN - 1);
	}
}

static void TestTradeWire()
{
	Model md = Stocked();
	{
		Msg m;
		m.Byte(TR_INVITE).Byte(12).Str("KANE, MARCUS");
		CHECK(md.OnTrade(m.data(), m.size(), 5.0f));
		CHECK(md.trade.invite && !md.trade.open);
		CHECK_STR(md.trade.inviter, "KANE, MARCUS");
		CHECK(md.trade.inviteUntil > 16.9f && md.trade.inviteUntil < 17.1f);
	}
	{
		Msg m;
		m.Byte(TR_OPEN).Str("KANE, MARCUS").Long(500).Byte(12).Byte(1);
		CHECK(md.OnTrade(m.data(), m.size(), 6.0f));
		CHECK(md.trade.open && md.trade.credits && md.trade.cells == 12 && md.trade.wallet == 500);
		CHECK(!md.trade.invite);   // an open exchange has answered the invitation
	}
	{
		Msg m;
		m.Byte(TR_OFFER).Byte(0).Byte(0).Short(SOUP).Short(4).Str("");
		md.OnTrade(m.data(), m.size(), 6.0f);
		CHECK(md.trade.mine[0].kind == SOUP && md.trade.mine[0].n == 4);
		CHECK_STR(md.trade.mine[0].name, "Soda");   // the name of a kind this client knows
		Msg t;
		t.Byte(TR_OFFER).Byte(1).Byte(2).Short(88).Short(10).Str("Cigarette");
		md.OnTrade(t.data(), t.size(), 6.0f);
		CHECK(md.trade.theirs[2].kind == 88 && md.trade.theirs[2].n == 10);
		CHECK_STR(md.trade.theirs[2].name, "Cigarette");
		Msg bad;
		bad.Byte(TR_OFFER).Byte(0).Byte(12).Short(1).Short(1).Str("");   // index 12 does not exist
		md.OnTrade(bad.data(), bad.size(), 6.0f);
		CHECK(md.msgsBad >= 1);
		Msg e;
		e.Byte(TR_OFFER).Byte(0).Byte(0).Short(0).Short(0).Str("");   // emptied
		md.OnTrade(e.data(), e.size(), 6.0f);
		CHECK(md.trade.mine[0].kind == 0);
	}
	{
		Msg m;
		m.Byte(TR_MONEY).Byte(0).Long(150);
		md.OnTrade(m.data(), m.size(), 6.0f);
		Msg t;
		t.Byte(TR_MONEY).Byte(1).Long(40);
		md.OnTrade(t.data(), t.size(), 6.0f);
		CHECK(md.trade.myMoney == 150 && md.trade.theirMoney == 40);
		Msg s;
		s.Byte(TR_SEAL).Byte(1).Byte(0).Byte(30);
		md.OnTrade(s.data(), s.size(), 7.0f);
		CHECK(md.trade.mySealed && !md.trade.theirSealed);
		CHECK(md.trade.lockUntil > 9.9f && md.trade.lockUntil < 10.1f);
	}
	{
		Msg m;
		m.Byte(TR_CLOSE).Byte(TC_DONE).Str("VOSS RECEIVES: Cigarette x10|KANE RECEIVES: Soda x4");
		md.OnTrade(m.data(), m.size(), 8.0f);
		CHECK(!md.trade.open && md.trade.result && md.trade.reason == TC_DONE);
		CHECK(md.trade.resultUntil > 13.9f);
		CHECK(md.trade.mine[0].kind == 0);   // the offers are gone
	}
	CHECK_STR(CloseReasonText(TC_DONE), "EXCHANGE COMPLETE");
	CHECK_STR(CloseReasonText(TC_YOUR_FULL), "EXCHANGE REFUSED: YOUR INVENTORY IS FULL");
	char buf[32];
	// the credit sign is the single byte 0xA2 (TSHud_DrawString draws it); the literals are split so the escape takes no digit
	FormatMoney(buf, sizeof(buf), 1250, true);
	CHECK_STR(buf, "\xA2" " 1,250");
	FormatMoney(buf, sizeof(buf), 1234567, false);
	CHECK_STR(buf, "$ 1,234,567");
	FormatMoney(buf, sizeof(buf), 0, true);
	CHECK_STR(buf, "\xA2" " 0");
	FormatMoney(buf, sizeof(buf), -5, true);
	CHECK_STR(buf, "\xA2" " 0");
}

static void TestLayout()
{
	const int sizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1366, 768}, {1920, 1080}, {2560, 1440}};
	for (int pass = 0; pass < 2; pass++)
	{
		for (auto& s : sizes)
		{
			Model md = Stocked(pass == 0 ? 32 : 96);
			if (pass == 1)
			{
				Msg m;
				m.Byte(TR_OPEN).Str("KANE, MARCUS").Long(500).Byte(12).Byte(1);
				md.OnTrade(m.data(), m.size(), 1.0f);
			}
			InvLayout L = BuildLayout(md, s[0], s[1], 12, 0);
			char what[64];
			snprintf(what, sizeof(what), "%dx%d trade %d", s[0], s[1], pass);
			const bool inside = L.win.x >= 0 && L.win.y >= 0 && L.win.R() <= s[0] && L.win.B() <= s[1];
			if (!inside)
				printf("  window outside the screen at %s: %d,%d %dx%d\n", what, L.win.x, L.win.y, L.win.w, L.win.h);
			// windows must be on screen unless the screen is smaller than the smallest layout (640x480 with an exchange)
			if (!(pass == 1 && s[0] < 800))
				CHECK(inside);
			if (pass == 1)
			{
				const bool tin = L.twin.R() <= s[0] + 1 && L.twin.B() <= s[1];
				if (!tin)
					printf("  exchange outside the screen at %s\n", what);
				if (s[0] >= 1024)
					CHECK(tin);
				CHECK(L.twin.x >= L.win.R());
			}
			// every visible cell is found at its own centre and the cells do not overlap
			for (int i = L.firstRow * L.cols; i < md.slots && i < (L.firstRow + L.visRows) * L.cols; i++)
			{
				int cx, cy;
				Center(L.CellRect(i), cx, cy);
				CHECK(L.CellAt(cx, cy, md.slots) == i);
				CHECK(L.grid.Has(cx, cy));
			}
			// the buttons are inside their window
			CHECK(L.win.Has(L.xBtn.x + 1, L.xBtn.y + 1));
			if (!L.trade)
			{
				for (int i = 0; i < ACT_BUTTONS; i++)
					CHECK(L.info.Has(L.act[i].x, L.act[i].y) && L.info.Has(L.act[i].R() - 1, L.act[i].B() - 1));
			}
			else
			{
				CHECK(L.twin.Has(L.sealBtn.x, L.sealBtn.y) && L.twin.Has(L.withdrawBtn.R() - 1, L.withdrawBtn.B() - 1));
				CHECK(L.sealBtn.R() <= L.withdrawBtn.x);
				for (int i = 0; i < 12; i++)
				{
					int cx, cy;
					Center(L.OfferRect(0, i), cx, cy);
					CHECK(L.OfferAt(0, cx, cy, 12) == i);
					Center(L.OfferRect(1, i), cx, cy);
					CHECK(L.OfferAt(1, cx, cy, 12) == i);
				}
			}
			// scrolling stays in range
			InvLayout S = BuildLayout(md, s[0], s[1], 12, 999);
			CHECK(S.firstRow == S.totalRows - S.visRows || S.totalRows <= S.visRows);
		}
	}
}

static void TestClicks()
{
	Model md = Stocked();
	Ui ui;
	InvLayout L = Lay(md, ui);
	int x, y;

	// select by a click, no command
	Center(L.CellRect(1), x, y);
	Click(ui, md, 0, x, y, 10.0f);
	CHECK(ui.selected == 1);
	CHECK(Drain(ui).empty());

	// a double click uses it
	Click(ui, md, 0, x, y, 20.0f);
	Click(ui, md, 0, x, y, 20.2f);
	{
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv use 1");
	}
	// two slow clicks do not
	Click(ui, md, 0, x, y, 30.0f);
	Click(ui, md, 0, x, y, 31.0f);
	CHECK(Drain(ui).empty());

	// the X closes
	Center(L.xBtn, x, y);
	Click(ui, md, 0, x, y);
	CHECK(ui.wantClose);
	ui.wantClose = false;

	// right click: the menu of a stack
	Center(L.CellRect(0), x, y);
	Click(ui, md, 1, x, y);
	CHECK(ui.popup == POP_CONTEXT && ui.popupCell == 0);
	{
		// a stack of six: USE, DROP ONE, DROP ALL, SPLIT, SHOW, INFO (there is no give: goods change hands by an exchange)
		CHECK(ui.popupCount == 6);
		CHECK(ui.popupItems[0] == MI_USE && ui.popupItems[2] == MI_DROPALL && ui.popupItems[4] == MI_SHOW && ui.popupItems[5] == MI_INFO);
		CHECK(L.sw >= ui.popupRect.R() && L.sh >= ui.popupRect.B());
	}
	// choose DROP ALL (line 2)
	{
		InvLayout L2 = Lay(md, ui);
		const int px = ui.popupRect.x + 20, py = ui.popupRect.y + 6 + 2 * (L2.m.ch + 8) + 4;
		ui.MouseMove(md, L2, px, py);
		CHECK(ui.popupHover == 2);
		ui.MouseDown(md, L2, 0, px, py, 40.0f);
		ui.MouseUp(md, L2, 0, px, py, 40.0f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv drop 0 6");
		CHECK(ui.popup == POP_NONE);
	}
	// a single item has no DROP ALL and no SPLIT
	Center(L.CellRect(3), x, y);
	Click(ui, md, 1, x, y);
	CHECK(ui.popupCount == 4);   // USE, DROP ONE, SHOW, INFO
	CHECK(ui.popupItems[2] == MI_SHOW);
	// a click outside the menu only closes it
	Click(ui, md, 0, 5, 5);
	CHECK(ui.popup == POP_NONE && Drain(ui).empty());
	// right click on an empty cell opens nothing
	Center(L.CellRect(10), x, y);
	Click(ui, md, 1, x, y);
	CHECK(ui.popup == POP_NONE);
}

static void TestSplit()
{
	Model md = Stocked();
	Ui ui;
	InvLayout L = Lay(md, ui);
	int x, y;
	Center(L.CellRect(0), x, y);
	Click(ui, md, 1, x, y);
	// SPLIT is line 3
	{
		InvLayout L2 = Lay(md, ui);
		const int px = ui.popupRect.x + 20, py = ui.popupRect.y + 6 + 3 * (L2.m.ch + 8) + 4;
		ui.MouseMove(md, L2, px, py);
		ui.MouseDown(md, L2, 0, px, py, 50.0f);
		ui.MouseUp(md, L2, 0, px, py, 50.0f);
	}
	CHECK(ui.popup == POP_SPLIT && ui.splitMax == 5);
	CHECK_STR(ui.splitText, "3");   // half of six
	// type 2, then 4 -> "24" cut to the stack: clamps to 5
	{
		InvLayout L2 = Lay(md, ui);
		ui.Key(md, L2, IK_BACK, 0);
		ui.Key(md, L2, IK_DIGIT, 2);
		ui.Key(md, L2, IK_DIGIT, 4);
		CHECK(ui.SplitValue() == 5);
		ui.Key(md, L2, IK_BACK, 0);
		CHECK(ui.SplitValue() == 2);
		// minus and plus
		const IRect plus = ui.SplitPlus();
		ui.MouseDown(md, L2, 0, plus.x + 2, plus.y + 2, 51.0f);
		ui.MouseUp(md, L2, 0, plus.x + 2, plus.y + 2, 51.0f);
		CHECK(ui.SplitValue() == 3);
		const IRect minus = ui.SplitMinus();
		for (int i = 0; i < 5; i++)
		{
			ui.MouseDown(md, L2, 0, minus.x + 2, minus.y + 2, 51.0f);
			ui.MouseUp(md, L2, 0, minus.x + 2, minus.y + 2, 51.0f);
		}
		CHECK(ui.SplitValue() == 1);
		// OK
		const IRect ok = ui.SplitOk();
		ui.MouseDown(md, L2, 0, ok.x + 2, ok.y + 2, 52.0f);
		ui.MouseUp(md, L2, 0, ok.x + 2, ok.y + 2, 52.0f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv split 0 1 255");
		CHECK(ui.popup == POP_NONE);
	}
	// Enter confirms, ESC cancels
	Click(ui, md, 1, x, y);
	{
		InvLayout L2 = Lay(md, ui);
		const int px = ui.popupRect.x + 20, py = ui.popupRect.y + 6 + 3 * (L2.m.ch + 8) + 4;
		ui.MouseMove(md, L2, px, py);
		ui.MouseDown(md, L2, 0, px, py, 60.0f);
		ui.MouseUp(md, L2, 0, px, py, 60.0f);
		CHECK(ui.popup == POP_SPLIT);
		CHECK(ui.Key(md, L2, IK_ENTER, 0));
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv split 0 3 255");
		Click(ui, md, 1, x, y);
		const int qx = ui.popupRect.x + 20, qy = ui.popupRect.y + 6 + 3 * (L2.m.ch + 8) + 4;
		ui.MouseDown(md, L2, 0, qx, qy, 61.0f);
		ui.MouseUp(md, L2, 0, qx, qy, 61.0f);
		CHECK(ui.popup == POP_SPLIT);
		CHECK(ui.Key(md, L2, IK_ESC, 0));
		CHECK(ui.popup == POP_NONE && !ui.wantClose && Drain(ui).empty());
	}
}

static void TestDrag(Ui& ui, Model& md)
{
	InvLayout L = Lay(md, ui);
	int ax, ay, bx, by;
	Center(L.CellRect(0), ax, ay);
	Center(L.CellRect(2), bx, by);   // empty
	// move a stack to an empty cell
	ui.MouseMove(md, L, ax, ay);
	ui.MouseDown(md, L, 0, ax, ay, 70.0f);
	ui.MouseMove(md, L, ax + 20, ay + 5);
	CHECK(ui.dragging && ui.dragCell == 0);
	ui.MouseMove(md, L, bx, by);
	ui.MouseUp(md, L, 0, bx, by, 70.5f);
	{
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv move 0 2");
	}
	CHECK(!ui.dragging && ui.selected == 2);

	// a click with no movement is no drag
	ui.MouseMove(md, L, ax, ay);
	ui.MouseDown(md, L, 0, ax, ay, 80.0f);
	ui.MouseMove(md, L, ax + 2, ay + 1);
	CHECK(!ui.dragging);
	ui.MouseUp(md, L, 0, ax, ay, 80.1f);
	CHECK(Drain(ui).empty());

	// shift-drag onto an empty cell splits half
	ui.shift = true;
	ui.MouseMove(md, L, ax, ay);
	ui.MouseDown(md, L, 0, ax, ay, 90.0f);
	ui.MouseMove(md, L, ax + 30, ay + 30);
	ui.MouseMove(md, L, bx, by);
	ui.MouseUp(md, L, 0, bx, by, 90.5f);
	{
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv split 0 3 2");
	}
	// shift-drag out of the window drops one
	{
		const int ox = L.win.R() + 40, oy = L.win.y + 40;
		ui.MouseMove(md, L, ax, ay);
		ui.MouseDown(md, L, 0, ax, ay, 91.0f);
		ui.MouseMove(md, L, ax + 30, ay + 30);
		ui.MouseMove(md, L, ox, oy);
		ui.MouseUp(md, L, 0, ox, oy, 91.5f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv drop 0 1");
	}
	ui.shift = false;
	// a plain drag out of the window drops the whole stack
	{
		const int ox = L.win.x - 30, oy = L.win.y + 40;
		ui.MouseMove(md, L, ax, ay);
		ui.MouseDown(md, L, 0, ax, ay, 92.0f);
		ui.MouseMove(md, L, ax - 30, ay + 30);
		ui.MouseMove(md, L, ox, oy);
		ui.MouseUp(md, L, 0, ox, oy, 92.5f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv drop 0 6");
	}
	// a drag that ends on the window's own frame (not out of it, not on a cell) does nothing
	{
		const int fx = L.win.x + 3, fy = L.win.y + 3;
		ui.MouseMove(md, L, ax, ay);
		ui.MouseDown(md, L, 0, ax, ay, 93.0f);
		ui.MouseMove(md, L, ax - 30, ay - 5);
		ui.MouseUp(md, L, 0, fx, fy, 93.5f);
		CHECK(Drain(ui).empty());
	}
	// dragging an empty cell does nothing
	ui.MouseMove(md, L, bx, by);
	ui.MouseDown(md, L, 0, bx, by, 94.0f);
	ui.MouseMove(md, L, bx + 30, by + 30);
	CHECK(!ui.dragging);
	ui.MouseUp(md, L, 0, bx + 30, by + 30, 94.5f);
	CHECK(Drain(ui).empty());
}

static int FakeNear(Near* out, int max)
{
	int n = 0;
	if (max > 0)
	{
		out[n].index = 7;
		strcpy(out[n].name, "KANE, MARCUS");
		n++;
	}
	if (max > 1)
	{
		out[n].index = 12;
		strcpy(out[n].name, "REED, JOHN");
		n++;
	}
	return n;
}

static void TestShow()
{
	g_nearPlayers = FakeNear;
	Model md = Stocked();
	Ui ui;
	InvLayout L = Lay(md, ui);
	int x, y;
	Center(L.CellRect(4), x, y);   // the permit
	// the info panel's SHOW TO ... button (the fifth, a whole row) with the permit selected
	Click(ui, md, 0, x, y, 100.0f);
	CHECK(ui.selected == 4);
	Center(L.act[4], x, y);
	Click(ui, md, 0, x, y, 101.0f);
	// the button takes its row whole
	CHECK(L.act[4].w == 2 * L.act[0].w + L.m.gap && L.act[4].y > L.act[2].y);
	CHECK(ui.popup == POP_PLAYERS && ui.playersFor == MI_SHOW && ui.nearCount == 2);
	{
		InvLayout L2 = Lay(md, ui);
		const int px = ui.popupRect.x + 20, py = ui.popupRect.y + 6 + 1 * (L2.m.ch + 8) + 4;
		ui.MouseMove(md, L2, px, py);
		ui.MouseDown(md, L2, 0, px, py, 102.0f);
		ui.MouseUp(md, L2, 0, px, py, 102.0f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv show 4 12");
		CHECK(ui.popup == POP_NONE);
	}
	// the stack of six, SHOW TO ... with the first of the two players near
	Center(L.CellRect(0), x, y);
	Click(ui, md, 0, x, y, 110.0f);
	Center(L.act[4], x, y);
	Click(ui, md, 0, x, y, 111.0f);
	CHECK(ui.popup == POP_PLAYERS && ui.playersFor == MI_SHOW);
	{
		InvLayout L2 = Lay(md, ui);
		const int px = ui.popupRect.x + 20, py = ui.popupRect.y + 6 + 4;
		ui.MouseMove(md, L2, px, py);
		ui.MouseDown(md, L2, 0, px, py, 112.0f);
		ui.MouseUp(md, L2, 0, px, py, 112.0f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv show 0 7");
	}
	// nobody near: the list says so and a click shows nothing
	g_nearPlayers = nullptr;
	Center(L.act[4], x, y);
	Click(ui, md, 0, x, y, 120.0f);
	CHECK(ui.popup == POP_PLAYERS && ui.nearCount == 0);
	{
		InvLayout L2 = Lay(md, ui);
		const int px = ui.popupRect.x + 20, py = ui.popupRect.y + 6 + 4;
		ui.MouseDown(md, L2, 0, px, py, 121.0f);
		ui.MouseUp(md, L2, 0, px, py, 121.0f);
		CHECK(Drain(ui).empty() && ui.popup == POP_NONE);
	}
	// the info panel's buttons with nothing selected do nothing
	ui.selected = 2;   // an empty cell
	Center(L.act[0], x, y);
	Click(ui, md, 0, x, y, 130.0f);
	CHECK(Drain(ui).empty() && ui.popup == POP_NONE);
	// USE and DROP ALL from the buttons
	ui.selected = 0;
	Center(L.act[0], x, y);
	Click(ui, md, 0, x, y, 140.0f);
	Center(L.act[2], x, y);
	Click(ui, md, 0, x, y, 141.0f);
	{
		auto o = Drain(ui);
		CHECK(o.size() == 2 && o[0] == "h9inv use 0" && o[1] == "h9inv drop 0 6");
	}
	// tidy
	Center(L.tidy, x, y);
	Click(ui, md, 0, x, y, 150.0f);
	{
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv tidy");
	}
}

static void TestExchange()
{
	Model md = Stocked();
	Ui ui;
	// an invitation is answered with the banner's buttons even with the window closed
	{
		Msg m;
		m.Byte(TR_INVITE).Byte(12).Str("KANE, MARCUS");
		md.OnTrade(m.data(), m.size(), 200.0f);
		InvLayout L = Lay(md, ui);
		int x, y;
		Center(L.accept, x, y);
		Click(ui, md, 0, x, y, 201.0f);
		Center(L.decline, x, y);
		Click(ui, md, 0, x, y, 202.0f);
		auto o = Drain(ui);
		CHECK(o.size() == 2 && o[0] == "h9inv x accept" && o[1] == "h9inv x decline");
	}
	{
		Msg m;
		m.Byte(TR_OPEN).Str("KANE, MARCUS").Long(500).Byte(12).Byte(1);
		md.OnTrade(m.data(), m.size(), 210.0f);
	}
	InvLayout L = Lay(md, ui);
	CHECK(L.trade);
	int x, y;
	// drag a stack into an offer cell
	{
		int ax, ay;
		Center(L.CellRect(0), ax, ay);
		Center(L.OfferRect(0, 5), x, y);
		ui.MouseMove(md, L, ax, ay);
		ui.MouseDown(md, L, 0, ax, ay, 211.0f);
		ui.MouseMove(md, L, ax + 20, ay + 20);
		ui.MouseMove(md, L, x, y);
		ui.MouseUp(md, L, 0, x, y, 211.5f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv x offer 0 6 5");
	}
	// into the grid but on a filled cell: the first free one is asked for
	{
		Msg m;
		m.Byte(TR_OFFER).Byte(0).Byte(5).Short(SOUP).Short(6).Str("");
		md.OnTrade(m.data(), m.size(), 212.0f);
		int ax, ay;
		Center(L.CellRect(1), ax, ay);
		Center(L.OfferRect(0, 5), x, y);
		ui.MouseMove(md, L, ax, ay);
		ui.MouseDown(md, L, 0, ax, ay, 213.0f);
		ui.MouseMove(md, L, ax + 20, ay + 20);
		ui.MouseMove(md, L, x, y);
		ui.MouseUp(md, L, 0, x, y, 213.5f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv x offer 1 2 255");
	}
	// the menu of a cell offers OFFER
	{
		Center(L.CellRect(3), x, y);
		Click(ui, md, 1, x, y, 214.0f);
		bool has = false;
		for (int i = 0; i < ui.popupCount; i++)
			has = has || ui.popupItems[i] == MI_OFFER;
		CHECK(has);
		ui.ClosePopup();
	}
	// click an offered cell: it comes back; drag it away: it comes back
	Center(L.OfferRect(0, 5), x, y);
	Click(ui, md, 0, x, y, 215.0f);
	{
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv x take 5");
	}
	{
		const int fx = L.offerMine.x + 3, fy = L.offerMine.y + 3;
		(void)fx; (void)fy;
		Center(L.OfferRect(0, 5), x, y);
		const int tx = L.win.x + 30, ty = L.win.y + 30;
		ui.MouseMove(md, L, x, y);
		ui.MouseDown(md, L, 0, x, y, 216.0f);
		ui.MouseMove(md, L, x - 20, y);
		ui.MouseMove(md, L, tx, ty);
		ui.MouseUp(md, L, 0, tx, ty, 216.5f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv x take 5");
	}
	// the seal: refused before its lock has run out, then taken, then undone
	{
		Msg s;
		s.Byte(TR_SEAL).Byte(0).Byte(0).Byte(30);   // 3 s lock from 220
		md.OnTrade(s.data(), s.size(), 220.0f);
		Center(L.sealBtn, x, y);
		Click(ui, md, 0, x, y, 221.0f);
		CHECK(Drain(ui).empty());
		Click(ui, md, 0, x, y, 223.5f);
		{
			auto o = Drain(ui);
			CHECK(o.size() == 1 && o[0] == "h9inv x seal");
		}
		Msg t;
		t.Byte(TR_SEAL).Byte(1).Byte(0).Byte(0);
		md.OnTrade(t.data(), t.size(), 224.0f);
		Click(ui, md, 0, x, y, 225.0f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv x unseal");
	}
	// the money field: click, type 1 2 5, Enter; the wallet is the limit
	{
		Center(L.myMoney, x, y);
		Click(ui, md, 0, x, y, 230.0f);
		CHECK(ui.editMoney);
		InvLayout L2 = Lay(md, ui);
		for (int i = 0; i < 5; i++)
			ui.Key(md, L2, IK_BACK, 0);
		CHECK(ui.Key(md, L2, IK_DIGIT, 1));
		CHECK(ui.Key(md, L2, IK_DIGIT, 2));
		CHECK(ui.Key(md, L2, IK_DIGIT, 5));
		CHECK(ui.Key(md, L2, IK_ENTER, 0));
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv x money 125");
		Click(ui, md, 0, x, y, 231.0f);
		for (int i = 0; i < 5; i++)
			ui.Key(md, L2, IK_BACK, 0);
		for (int i = 0; i < 6; i++)
			ui.Key(md, L2, IK_DIGIT, 9);
		ui.Key(md, L2, IK_ENTER, 0);
		auto p = Drain(ui);
		CHECK(p.size() == 1 && p[0] == "h9inv x money 500");   // 999999 cut to the wallet
		// the quick buttons
		Center(L.quick[1], x, y);
		Click(ui, md, 0, x, y, 232.0f);
		Center(L.quick[2], x, y);
		Click(ui, md, 0, x, y, 233.0f);
		Center(L.quick[3], x, y);
		Click(ui, md, 0, x, y, 234.0f);
		auto q = Drain(ui);
		CHECK(q.size() == 3 && q[0] == "h9inv x money 100" && q[1] == "h9inv x money 500" && q[2] == "h9inv x money 0");
	}
	// ESC cancels the exchange; WITHDRAW and its X too
	{
		InvLayout L2 = Lay(md, ui);
		CHECK(ui.Key(md, L2, IK_ESC, 0));
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv x cancel");
		Center(L.withdrawBtn, x, y);
		Click(ui, md, 0, x, y, 240.0f);
		Center(L.tx, x, y);
		Click(ui, md, 0, x, y, 241.0f);
		auto p = Drain(ui);
		CHECK(p.size() == 2 && p[0] == "h9inv x cancel" && p[1] == "h9inv x cancel");
	}
	// the exchange is over: the inventory window alone again
	{
		Msg m;
		m.Byte(TR_CLOSE).Byte(TC_YOU_WITHDREW).Str("");
		md.OnTrade(m.data(), m.size(), 250.0f);
		InvLayout L2 = Lay(md, ui);
		CHECK(!L2.trade && L2.info.w > 0);
		CHECK(ui.Key(md, L2, IK_ESC, 0) && ui.wantClose);
	}
}

static void TestScroll()
{
	Model md = Stocked(96);   // twelve rows
	Ui ui;
	InvLayout L = Lay(md, ui);
	CHECK(L.totalRows == 12 && L.visRows == 4);
	int x, y;
	Center(L.scrollDn, x, y);
	Click(ui, md, 0, x, y, 300.0f);
	CHECK(ui.scroll == 1);
	CHECK(Drain(ui).empty());
	InvLayout L2 = Lay(md, ui);
	CHECK(L2.firstRow == 1);
	// a cell of the new first row is reached at its new place
	int cx, cy;
	Center(L2.CellRect(8), cx, cy);
	CHECK(L2.CellAt(cx, cy, md.slots) == 8);
	// the wheel over the window
	ui.mx = L2.grid.x + 4;
	ui.my = L2.grid.y + 4;
	CHECK(ui.Key(md, L2, IK_WHEEL_DOWN, 0));
	CHECK(ui.scroll == 2);
	for (int i = 0; i < 20; i++)
		ui.Key(md, Lay(md, ui), IK_WHEEL_DOWN, 0);
	CHECK(ui.scroll == 8);
	for (int i = 0; i < 20; i++)
		ui.Key(md, Lay(md, ui), IK_WHEEL_UP, 0);
	CHECK(ui.scroll == 0);
	// the wheel with the cursor outside the window is not taken
	ui.mx = 2;
	ui.my = 2;
	CHECK(!ui.Key(md, Lay(md, ui), IK_WHEEL_DOWN, 0));
	// a window with one screen of cells has nothing to scroll and takes no wheel
	Model small = Stocked(32);
	Ui u2;
	u2.mx = Lay(small, u2).grid.x + 4;
	u2.my = Lay(small, u2).grid.y + 4;
	CHECK(!u2.Key(small, Lay(small, u2), IK_WHEEL_DOWN, 0));
}

static void TestEsc()
{
	Model md = Stocked();
	Ui ui;
	InvLayout L = Lay(md, ui);
	// ESC closes a popup first, then the window
	int x, y;
	Center(L.CellRect(0), x, y);
	Click(ui, md, 1, x, y);
	CHECK(ui.popup == POP_CONTEXT);
	CHECK(ui.Key(md, L, IK_ESC, 0));
	CHECK(ui.popup == POP_NONE && !ui.wantClose);
	CHECK(ui.Key(md, L, IK_ESC, 0));
	CHECK(ui.wantClose);
	// digits are not taken outside a text box
	CHECK(!ui.Key(md, L, IK_DIGIT, 3));
	CHECK(!ui.Key(md, L, IK_ENTER, 0));
}

// ---- the search of a handcuffed player (H9Search), written from DESIGN-M5.md sections 2 and 3 only

static void SearchOpen(Model& md, int cells, const char* name = "KANE, MARCUS", int flags = 0)
{
	Msg m;
	m.Byte(SR_OPEN).Byte(flags).Short(cells).Str(name);
	CHECK(md.OnSearch(m.data(), m.size(), 1.0f));
}

static void SearchSlots(Model& md, int first, std::vector<std::pair<int, int>> cells)
{
	Msg m;
	m.Byte(SR_SLOTS).Short(first).Byte((int)cells.size());
	for (auto& c : cells)
		m.Short(c.first).Short(c.second);
	md.OnSearch(m.data(), m.size(), 1.0f);
}

// the searcher's own window (Stocked) and a search of a player with a stack of five, a single and two more, in a grid of `cells`
static Model Searching(int cells = 32)
{
	Model md = Stocked(32);
	SearchOpen(md, cells);
	SearchSlots(md, 0, {{SOUP, 5}, {0, 0}, {PIZZA, 1}, {CARD, 2}});
	return md;
}

static void TestSearchWire()
{
	Model md = Stocked();
	// OPEN: his name (cut to 32 characters), the length of his grid and its capacity bit; his cells start empty
	SearchOpen(md, 40, "A VERY LONG NAME THAT RUNS PAST THE THIRTY-TWO CHARACTERS A NAME MAY HAVE", 1);
	CHECK(md.search.open && md.search.over && md.search.cells == 40);
	CHECK(strlen(md.search.name) == 32);
	CHECK(md.SearchUsed() == 0);
	// SLOTS: a run of his cells, the empty ones with kind 0
	SearchSlots(md, 2, {{SOUP, 5}, {0, 0}, {PIZZA, 1}});
	CHECK(md.search.theirs[2].kind == SOUP && md.search.theirs[2].n == 5);
	CHECK(md.search.theirs[3].kind == 0 && md.search.theirs[3].n == 0);
	CHECK(md.search.theirs[4].kind == PIZZA && md.search.theirs[4].n == 1);
	CHECK(md.SearchUsed() == 2);
	// a cell emptied by a take
	SearchSlots(md, 2, {{0, 0}});
	CHECK(md.search.theirs[2].kind == 0 && md.SearchUsed() == 1);
	// a kind with no count, and a count with no kind, are empty cells
	SearchSlots(md, 5, {{SOUP, 0}, {0, 9}});
	CHECK(md.search.theirs[5].kind == 0 && md.search.theirs[6].kind == 0 && md.SearchUsed() == 1);
	// a cell beyond the grid of OPEN makes the grid longer; one beyond the client's own limit is left out
	SearchSlots(md, 44, {{KEY, 3}});
	CHECK(md.search.cells == 45 && md.search.theirs[44].kind == KEY);
	SearchSlots(md, MAX_CELLS + 3, {{KEY, 3}});
	CHECK(md.search.cells == 45);
	SearchSlots(md, -2, {{KEY, 3}, {KEY, 3}, {PIZZA, 2}});   // the first two are before the grid, the third is cell 0
	CHECK(md.search.theirs[0].kind == PIZZA);
	// a count the client does not believe is cut
	SearchSlots(md, 10, {{SOUP, 32000}});
	CHECK(md.search.theirs[10].n == MAX_COUNT);
	// NOTE: the status row, plain and a warning
	{
		Msg m;
		m.Byte(SR_NOTE).Byte(0).Str("You took 3 Soda.");
		CHECK(!md.OnSearch(m.data(), m.size(), 5.0f));
		CHECK_STR(md.note, "You took 3 Soda.");
		CHECK(md.noteLevel == 0 && md.noteUntil > 5.0f);
		Msg w;
		w.Byte(SR_NOTE).Byte(1).Str("Your inventory is full.");
		md.OnSearch(w.data(), w.size(), 6.0f);
		CHECK_STR(md.note, "Your inventory is full.");
		CHECK(md.noteLevel == 1);
	}
	// a second OPEN replaces the first: another player, or the snapshot again
	SearchOpen(md, 32, "VOSS, ADRIAN");
	CHECK_STR(md.search.name, "VOSS, ADRIAN");
	CHECK(!md.search.over && md.search.cells == 32 && md.SearchUsed() == 0);
	// CLOSE: the window goes with his cells, and the reason is worded for the status row
	{
		SearchSlots(md, 0, {{SOUP, 5}});
		Msg m;
		m.Byte(SR_CLOSE).Byte(SC_FREED);
		CHECK(!md.OnSearch(m.data(), m.size(), 7.0f));
		CHECK(!md.search.open && md.search.cells == 0 && md.SearchUsed() == 0);
		CHECK_STR(md.note, "The search ended: he is free.");
		CHECK(md.noteLevel == 1);
	}
	const int reasons[] = {SC_DIED, SC_LEFT, SC_RANGE, SC_YOU, SC_MAP};
	const char* words[] = {"The search ended: he died.", "The search ended: he left.", "The search ended: you moved away.", "The search ended.", "The search ended."};
	for (int i = 0; i < 5; i++)
	{
		SearchOpen(md, 8);
		Msg m;
		m.Byte(SR_CLOSE).Byte(reasons[i]);
		md.OnSearch(m.data(), m.size(), 8.0f);
		CHECK_STR(md.note, words[i]);
	}
	// closed by the player himself: no words of its own (the note before stays what it was), and a CLOSE with no window says nothing
	md.SetNote("before", 0, 9.0f);
	SearchOpen(md, 8);
	{
		Msg m;
		m.Byte(SR_CLOSE).Byte(SC_YOU_CLOSED);
		md.OnSearch(m.data(), m.size(), 9.5f);
		CHECK(!md.search.open);
		CHECK_STR(md.note, "before");
		md.OnSearch(m.data(), m.size(), 9.6f);
		CHECK_STR(md.note, "before");
	}
	// a SLOTS with no window is ignored
	SearchSlots(md, 0, {{SOUP, 5}});
	CHECK(md.SearchUsed() == 0 && !md.search.open);

	// refused: truncated, an unknown op, a string that does not end, an empty message
	const int bad0 = md.msgsBad;
	{
		Msg m;
		m.Byte(SR_OPEN).Byte(0).Short(8);   // no name
		CHECK(!md.OnSearch(m.data(), m.size(), 1.0f));
		CHECK(!md.search.open);
		Msg u;
		u.Byte(9);
		md.OnSearch(u.data(), u.size(), 1.0f);
		Msg s;
		s.Byte(SR_OPEN).Byte(0).Short(8).Byte('A').Byte('B');   // never ends
		CHECK(!md.OnSearch(s.data(), s.size(), 1.0f));
		CHECK(!md.OnSearch(nullptr, 0, 1.0f));
		SearchOpen(md, 8);
		Msg t;
		t.Byte(SR_SLOTS).Short(0).Byte(3).Short(SOUP).Short(1);   // three cells promised, one and a half sent
		md.OnSearch(t.data(), t.size(), 1.0f);
		Msg n;
		n.Byte(SR_NOTE).Byte(0).Byte('x');   // never ends
		md.OnSearch(n.data(), n.size(), 1.0f);
		Msg c;
		c.Byte(SR_CLOSE);   // no reason
		md.OnSearch(c.data(), c.size(), 1.0f);
		CHECK(md.search.open);   // none of the refused ones closed it
	}
	CHECK(md.msgsBad >= bad0 + 6);
	// what a bad SLOTS had time to set stays within the grid
	CHECK(md.search.theirs[0].kind == SOUP);

	// the window of the searcher's own inventory: a CLOSE of it closes the search too, and its OPEN again leaves the search for the new H9Search OPEN to replace
	Model m2 = Searching();
	CHECK(m2.search.open);
	Open(m2, 32);
	CHECK(m2.search.open && m2.search.theirs[0].kind == SOUP);
	{
		Msg c;
		c.Byte(INV_CLOSE);
		m2.OnInv(c.data(), c.size(), 2.0f);
		CHECK(!m2.open && !m2.search.open && m2.SearchUsed() == 0);
	}
	// a map or a server forgets it
	Model m3 = Searching();
	m3.Clear();
	CHECK(!m3.search.open && m3.msgsSearch == 0 && m3.lastOpSearch == 0);
	// the counters
	Model m4 = Searching();
	CHECK(m4.msgsSearch == 2 && m4.lastOpSearch == SR_SLOTS);
}

static void TestSearchLayout()
{
	const int sizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1366, 768}, {1920, 1080}, {2560, 1440}};
	const int lengths[] = {32, 96, 200};
	for (int len : lengths)
	{
		for (auto& s : sizes)
		{
			Model md = Searching(len);
			char what[64];
			snprintf(what, sizeof(what), "%dx%d, %d cells", s[0], s[1], len);
			InvLayout L = BuildLayout(md, s[0], s[1], 12, 0, 0);
			CHECK(L.search && !L.trade && L.Compact());
			// beside the inventory, on the screen (the smallest screen may not hold the pair)
			const bool inside = L.win.x >= 0 && L.win.y >= 0 && L.swin.R() <= s[0] && L.swin.B() <= s[1] && L.win.B() <= s[1];
			if (!inside)
				printf("  the pair of windows is outside the screen at %s: %d,%d %dx%d and %d,%d %dx%d\n", what, L.win.x, L.win.y, L.win.w, L.win.h, L.swin.x, L.swin.y, L.swin.w, L.swin.h);
			if (s[0] >= 800)
				CHECK(inside);
			CHECK(L.swin.x >= L.win.R());
			CHECK(L.swin.h >= L.win.h);
			// there is no panel of the selected item beside the inventory's grid
			CHECK(L.info.w == 0 && L.info.h == 0);
			// every visible cell of his grid is found at its own centre, and the grids do not meet
			CHECK(L.svisRows >= 1 && L.svisRows <= L.stotalRows);
			for (int i = L.sfirstRow * L.scols; i < md.search.cells && i < (L.sfirstRow + L.svisRows) * L.scols; i++)
			{
				int cx, cy;
				Center(L.SCellRect(i), cx, cy);
				CHECK(L.SCellAt(cx, cy, md.search.cells) == i);
				CHECK(L.sgrid.Has(cx, cy));
				CHECK(L.CellAt(cx, cy, md.slots) == -1);
			}
			CHECK(L.sgrid.x >= L.win.R());
			// the buttons are inside his window, side by side
			CHECK(L.swin.Has(L.sx.x + 1, L.sx.y + 1));
			CHECK(L.swin.Has(L.stakeOne.x, L.stakeOne.y) && L.swin.Has(L.sclose.R() - 1, L.sclose.B() - 1));
			CHECK(L.stakeOne.R() <= L.stakeAll.x && L.stakeAll.R() <= L.sclose.x);
			CHECK(L.sgrid.B() <= L.stakeOne.y && L.stakeOne.B() <= L.sstatus.y && L.sstatus.B() <= L.shint.y);
			CHECK(L.swin.Has(L.shint.x, L.shint.y) && L.swin.B() >= L.shint.B());
			// scrolling stays in range, and the arrows are only where there is something to scroll
			InvLayout S = BuildLayout(md, s[0], s[1], 12, 0, 999);
			CHECK(S.sfirstRow == S.stotalRows - S.svisRows || S.stotalRows <= S.svisRows);
			InvLayout N = BuildLayout(md, s[0], s[1], 12, 0, -5);
			CHECK(N.sfirstRow == 0);
			CHECK((L.stotalRows > L.svisRows) == (L.sscrollUp.w > 0));
			// a cell outside the grid is none
			CHECK(L.SCellAt(0, 0, md.search.cells) == -1);
		}
	}
	// the search takes the place of an exchange that is also flagged open (the server never sends both)
	Model both = Searching();
	{
		Msg m;
		m.Byte(TR_OPEN).Str("KANE, MARCUS").Long(500).Byte(12).Byte(1);
		both.OnTrade(m.data(), m.size(), 1.0f);
	}
	InvLayout B = BuildLayout(both, 1280, 720, 12, 0, 0);
	CHECK(B.search && !B.trade);
	// no search: the layout is what it was
	Model plain = Stocked();
	InvLayout P = BuildLayout(plain, 1280, 720, 12, 0, 0);
	CHECK(!P.search && P.swin.w == 0 && P.info.w > 0 && !P.Compact());
	CHECK(P.SCellAt(P.win.x + 20, P.win.y + 60, 32) == -1);
}

static void TestSearchClicks()
{
	Model md = Searching();   // his cells: 0 five Soda, 1 empty, 2 one Pizza, 3 two Permit
	Ui ui;
	InvLayout L = Lay(md, ui);
	int x, y;

	// select by a click: no command, and his selection is not mine
	Center(L.SCellRect(0), x, y);
	Click(ui, md, 0, x, y, 10.0f);
	CHECK(ui.sSelected == 0 && ui.selected == -1);
	CHECK(Drain(ui).empty());
	CHECK(ui.sHover == 0);
	// a double click takes all of the cell
	Click(ui, md, 0, x, y, 20.0f);
	Click(ui, md, 0, x, y, 20.2f);
	{
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv s take 0 5");
	}
	// two slow clicks do not
	Click(ui, md, 0, x, y, 30.0f);
	Click(ui, md, 0, x, y, 31.0f);
	CHECK(Drain(ui).empty());
	// a click on an empty cell of his selects it and takes nothing, a double click on it neither
	Center(L.SCellRect(1), x, y);
	Click(ui, md, 0, x, y, 40.0f);
	Click(ui, md, 0, x, y, 40.1f);
	CHECK(Drain(ui).empty());

	// the buttons take what is selected: one, or all of it
	Center(L.SCellRect(3), x, y);
	Click(ui, md, 0, x, y, 50.0f);
	CHECK(ui.sSelected == 3);
	Center(L.stakeOne, x, y);
	Click(ui, md, 0, x, y, 51.0f);
	Center(L.stakeAll, x, y);
	Click(ui, md, 0, x, y, 52.0f);
	{
		auto o = Drain(ui);
		CHECK(o.size() == 2 && o[0] == "h9inv s take 3 1" && o[1] == "h9inv s take 3 2");
	}
	// with nothing selected (or an empty cell selected) they do nothing
	Ui none;
	Center(L.stakeOne, x, y);
	Click(none, md, 0, x, y, 60.0f);
	Center(L.stakeAll, x, y);
	Click(none, md, 0, x, y, 61.0f);
	CHECK(Drain(none).empty());
	Center(L.SCellRect(1), x, y);
	Click(none, md, 0, x, y, 62.0f);
	Center(L.stakeAll, x, y);
	Click(none, md, 0, x, y, 63.0f);
	CHECK(Drain(none).empty());

	// a server that knows "h9inv s all" is asked for everything, with nothing selected as well; TAKE ONE stays with the selected one
	{
		Model all = md;
		all.search.takeall = true;
		Ui ua;
		Center(L.stakeAll, x, y);
		Click(ua, all, 0, x, y, 64.0f);
		auto o = Drain(ua);
		CHECK(o.size() == 1 && o[0] == "h9inv s all");
		Center(L.stakeOne, x, y);
		Click(ua, all, 0, x, y, 65.0f);
		CHECK(Drain(ua).empty());
		for (int i = 0; i < MAX_CELLS; i++)
			all.search.theirs[i].kind = 0;
		Center(L.stakeAll, x, y);
		Click(ua, all, 0, x, y, 66.0f);
		CHECK(Drain(ua).empty());
		// a body's money alone is something to take
		all.search.body = true;
		all.search.money = 5;
		const InvLayout withMoney = Lay(all, ua);
		Center(withMoney.stakeAll, x, y);
		Click(ua, all, 0, x, y, 67.0f);
		o = Drain(ua);
		CHECK(o.size() == 1 && o[0] == "h9inv s all");
	}
	// a grade before the name and a word after it do not hide the picture
	{
		IconList list;
		list.Parse("AK47|3\nCombat Knife|4\n");
		CHECK(list.Find("AK47") == 3 && list.Find("Fine AK47") == 3 && list.Find("Worn Combat Knife (equipped)") == 4);
		CHECK(list.Find("Fine") == -1 && list.Find("Finer AK47") == -1 && list.Find("") == -1);
	}

	// the right-click menu of a stack: TAKE ALL, TAKE ONE, TAKE ..., INFO; of a single item: TAKE ALL, INFO; of an empty cell: none
	Ui mu;
	Center(L.SCellRect(0), x, y);
	Click(mu, md, 1, x, y);
	CHECK(mu.popup == POP_CONTEXT && mu.popupTheirs && mu.popupCell == 0 && mu.sSelected == 0);
	CHECK(mu.popupCount == 4 && mu.popupItems[0] == MI_TAKEALL && mu.popupItems[1] == MI_TAKE1 && mu.popupItems[2] == MI_TAKEN && mu.popupItems[3] == MI_INFO);
	CHECK(L.sw >= mu.popupRect.R() && L.sh >= mu.popupRect.B());
	auto choose = [&](Ui& u, int line) {
		InvLayout L2 = Lay(md, u);
		const int px = u.popupRect.x + 20, py = u.popupRect.y + 6 + line * (L2.m.ch + 8) + 4;
		u.MouseMove(md, L2, px, py);
		CHECK(u.popupHover == line);
		u.MouseDown(md, L2, 0, px, py, 70.0f);
		u.MouseUp(md, L2, 0, px, py, 70.0f);
	};
	choose(mu, 1);   // TAKE ONE
	{
		auto o = Drain(mu);
		CHECK(o.size() == 1 && o[0] == "h9inv s take 0 1");
		CHECK(mu.popup == POP_NONE && !mu.popupTheirs);
	}
	Center(L.SCellRect(0), x, y);
	Click(mu, md, 1, x, y);
	choose(mu, 0);   // TAKE ALL
	{
		auto o = Drain(mu);
		CHECK(o.size() == 1 && o[0] == "h9inv s take 0 5");
	}
	Center(L.SCellRect(0), x, y);
	Click(mu, md, 1, x, y);
	choose(mu, 3);   // INFO: the item's own description is asked for, the way the window asks for its own
	{
		auto o = Drain(mu);
		CHECK(o.size() == 1 && o[0] == "h9inv info 1");
	}
	Center(L.SCellRect(2), x, y);
	Click(mu, md, 1, x, y);
	CHECK(mu.popupCount == 2 && mu.popupItems[0] == MI_TAKEALL && mu.popupItems[1] == MI_INFO);
	Click(mu, md, 0, 5, 5);   // a click outside the menu only closes it
	CHECK(mu.popup == POP_NONE && Drain(mu).empty());
	Center(L.SCellRect(1), x, y);
	Click(mu, md, 1, x, y);
	CHECK(mu.popup == POP_NONE);

	// TAKE ...: a box asks how many (all of them to start with), the keys type, OK and Enter take
	Ui bu;
	Center(L.SCellRect(0), x, y);
	Click(bu, md, 1, x, y);
	choose(bu, 2);
	CHECK(bu.popup == POP_SPLIT && bu.popupTheirs && bu.splitMax == 5 && bu.SplitValue() == 5);
	CHECK(bu.Key(md, Lay(md, bu), IK_BACK, 0));
	CHECK(bu.Key(md, Lay(md, bu), IK_DIGIT, 3));
	CHECK(bu.SplitValue() == 3);
	CHECK(bu.Key(md, Lay(md, bu), IK_DIGIT, 9));
	CHECK(bu.SplitValue() == 5);   // 39: more than there is, cut to the stack
	CHECK(bu.Key(md, Lay(md, bu), IK_BACK, 0));
	CHECK(bu.Key(md, Lay(md, bu), IK_BACK, 0));
	CHECK(bu.SplitValue() == 1);   // none typed: at least one
	CHECK(bu.Key(md, Lay(md, bu), IK_DIGIT, 4));
	CHECK(bu.Key(md, Lay(md, bu), IK_ENTER, 0));
	{
		auto o = Drain(bu);
		CHECK(o.size() == 1 && o[0] == "h9inv s take 0 4");
		CHECK(bu.popup == POP_NONE && !bu.popupTheirs);
	}
	Center(L.SCellRect(0), x, y);
	Click(bu, md, 1, x, y);
	choose(bu, 2);
	{
		InvLayout L3 = Lay(md, bu);
		Center(bu.SplitMinus(), x, y);
		Click(bu, md, 0, x, y);
		Center(bu.SplitMinus(), x, y);
		Click(bu, md, 0, x, y);
		CHECK(bu.SplitValue() == 3);
		Center(bu.SplitOk(), x, y);
		Click(bu, md, 0, x, y);
		auto o = Drain(bu);
		CHECK(o.size() == 1 && o[0] == "h9inv s take 0 3");
		(void)L3;
	}
	// CANCEL, and ESC, take nothing
	Center(L.SCellRect(0), x, y);
	Click(bu, md, 1, x, y);
	choose(bu, 2);
	Center(bu.SplitCancel(), x, y);
	Click(bu, md, 0, x, y);
	CHECK(bu.popup == POP_NONE && Drain(bu).empty());
	Center(L.SCellRect(0), x, y);
	Click(bu, md, 1, x, y);
	choose(bu, 2);
	CHECK(bu.Key(md, Lay(md, bu), IK_ESC, 0));
	CHECK(bu.popup == POP_NONE && !bu.wantSearchClose && Drain(bu).empty());
	// my own split is still my own
	Center(L.CellRect(0), x, y);
	Click(bu, md, 1, x, y);
	CHECK(bu.popup == POP_CONTEXT && !bu.popupTheirs);
	bu.ClosePopup();

	// a drag of his tile onto my window takes all of it; with shift, one; anywhere else nothing
	Ui du;
	InvLayout LD = Lay(md, du);
	auto drag = [&](Ui& u, int cell, int toX, int toY, bool shift) {
		static float at = 80.0f;   // each drag a moment of its own: two presses within a third of a second are a double click
		at += 5.0f;
		InvLayout L2 = Lay(md, u);
		int fx, fy;
		Center(L2.SCellRect(cell), fx, fy);
		u.shift = shift;
		u.MouseMove(md, L2, fx, fy);
		u.MouseDown(md, L2, 0, fx, fy, at);
		u.MouseMove(md, L2, fx + 20, fy + 20);   // past DRAG_START: the tile is lifted
		CHECK(u.dragging && u.sDragCell == cell);
		u.MouseMove(md, L2, toX, toY);
		u.MouseUp(md, L2, 0, toX, toY, at + 0.5f);
		CHECK(!u.dragging && u.sDragCell == -1 && u.sPressCell == -1);
		u.shift = false;
	};
	Center(LD.CellRect(6), x, y);
	drag(du, 0, x, y, false);
	{
		auto o = Drain(du);
		CHECK(o.size() == 1 && o[0] == "h9inv s take 0 5");
	}
	drag(du, 0, LD.win.x + 8, LD.win.y + 8, true);
	{
		auto o = Drain(du);
		CHECK(o.size() == 1 && o[0] == "h9inv s take 0 1");
	}
	drag(du, 3, LD.win.x + LD.win.w / 2, LD.win.y + 6, false);
	{
		auto o = Drain(du);
		CHECK(o.size() == 1 && o[0] == "h9inv s take 3 2");
	}
	drag(du, 0, 3, 3, false);   // outside every window: given up
	CHECK(Drain(du).empty());
	Center(LD.SCellRect(5), x, y);
	drag(du, 0, x, y, false);   // dropped on his own window: given up too
	CHECK(Drain(du).empty());
	{
		// an empty cell is not lifted
		Ui eu;
		InvLayout L2 = Lay(md, eu);
		int fx, fy;
		Center(L2.SCellRect(1), fx, fy);
		eu.MouseMove(md, L2, fx, fy);
		eu.MouseDown(md, L2, 0, fx, fy, 90.0f);
		eu.MouseMove(md, L2, fx + 30, fy + 30);
		CHECK(!eu.dragging);
		eu.MouseUp(md, L2, 0, fx + 30, fy + 30, 90.2f);
		CHECK(Drain(eu).empty());
	}

	// the X, CLOSE and ESC end the search: the command, and a sign for the engine part to forget the window
	{
		Ui xu;
		Center(L.sx, x, y);
		Click(xu, md, 0, x, y);
		auto o = Drain(xu);
		CHECK(o.size() == 1 && o[0] == "h9inv s close" && xu.wantSearchClose && !xu.wantClose);
		Ui cu;
		Center(L.sclose, x, y);
		Click(cu, md, 0, x, y);
		o = Drain(cu);
		CHECK(o.size() == 1 && o[0] == "h9inv s close" && cu.wantSearchClose);
		Ui eu;
		CHECK(eu.Key(md, L, IK_ESC, 0));
		o = Drain(eu);
		CHECK(o.size() == 1 && o[0] == "h9inv s close" && eu.wantSearchClose && !eu.wantClose);
		// the inventory window's own X is still its own
		Ui iu;
		Center(L.xBtn, x, y);
		Click(iu, md, 0, x, y);
		CHECK(iu.wantClose && !iu.wantSearchClose && Drain(iu).empty());
	}
	// ESC with a popup open closes the popup first, and the search after it
	{
		Ui pu;
		Center(L.SCellRect(0), x, y);
		Click(pu, md, 1, x, y);
		CHECK(pu.Key(md, L, IK_ESC, 0));
		CHECK(pu.popup == POP_NONE && !pu.wantSearchClose && Drain(pu).empty());
		CHECK(pu.Key(md, L, IK_ESC, 0));
		CHECK(pu.wantSearchClose);
	}
	// EndSearch: what belonged to the search goes, what is mine stays
	{
		Ui eu;
		Center(L.SCellRect(0), x, y);
		Click(eu, md, 0, x, y, 100.0f);
		Center(L.CellRect(1), x, y);
		Click(eu, md, 0, x, y, 101.0f);
		CHECK(eu.sSelected == 0 && eu.selected == 1);
		Center(L.SCellRect(0), x, y);
		Click(eu, md, 1, x, y);
		CHECK(eu.popupTheirs);
		eu.sScroll = 1;
		eu.EndSearch();
		CHECK(eu.sSelected == -1 && eu.sScroll == 0 && eu.popup == POP_NONE && !eu.popupTheirs && eu.selected == 1);
		// a drag of his tile in progress stops
		Ui gu;
		InvLayout L2 = Lay(md, gu);
		int fx, fy;
		Center(L2.SCellRect(0), fx, fy);
		gu.MouseDown(md, L2, 0, fx, fy, 110.0f);
		gu.MouseMove(md, L2, fx + 30, fy + 30);
		CHECK(gu.dragging);
		gu.EndSearch();
		CHECK(!gu.dragging && gu.sDragCell == -1);
	}

	// my own window works as ever beside the search: a double click uses, a drag moves, a menu has USE
	{
		Ui ou;
		Center(L.CellRect(0), x, y);
		Click(ou, md, 0, x, y, 120.0f);
		Click(ou, md, 0, x, y, 120.2f);
		auto o = Drain(ou);
		CHECK(o.size() == 1 && o[0] == "h9inv use 0");
		Center(L.CellRect(0), x, y);
		Click(ou, md, 1, x, y);
		CHECK(ou.popup == POP_CONTEXT && !ou.popupTheirs && ou.popupItems[0] == MI_USE);
		ou.ClosePopup();
		// a tile of mine dropped on his window is not dropped on the floor (it is inside a window)
		InvLayout L2 = Lay(md, ou);
		int fx, fy, tx, ty;
		Center(L2.CellRect(0), fx, fy);
		Center(L2.SCellRect(5), tx, ty);
		ou.MouseMove(md, L2, fx, fy);
		ou.MouseDown(md, L2, 0, fx, fy, 130.0f);
		ou.MouseMove(md, L2, fx + 30, fy);
		ou.MouseMove(md, L2, tx, ty);
		ou.MouseUp(md, L2, 0, tx, ty, 130.5f);
		CHECK(Drain(ou).empty());
		// and one dropped on my own empty cell moves
		Center(L2.CellRect(6), tx, ty);
		ou.MouseMove(md, L2, fx, fy);
		ou.MouseDown(md, L2, 0, fx, fy, 131.0f);
		ou.MouseMove(md, L2, fx + 30, fy);
		ou.MouseUp(md, L2, 0, tx, ty, 131.5f);
		o = Drain(ou);
		CHECK(o.size() == 1 && o[0] == "h9inv move 0 6");
	}

	// the wheel scrolls his grid when the cursor is over his window, mine over mine
	{
		Model big = Searching(128);   // twenty-two rows of six
		Ui su;
		InvLayout LS = Lay(big, su);
		CHECK(LS.stotalRows > LS.svisRows && LS.sscrollUp.w > 0);
		su.mx = LS.sgrid.x + 5;
		su.my = LS.sgrid.y + 5;
		CHECK(su.Key(big, LS, IK_WHEEL_DOWN, 0));
		CHECK(su.sScroll == 1 && su.scroll == 0);
		for (int i = 0; i < 40; i++)
			su.Key(big, Lay(big, su), IK_WHEEL_DOWN, 0);
		{
			InvLayout LE = Lay(big, su);
			CHECK(su.sScroll == LE.stotalRows - LE.svisRows);
			// the cells now shown are reached at their new places, and a click on one takes the right cell
			const int last = big.search.cells - 1;
			SearchSlots(big, last, {{SOUP, 2}});
			Center(LE.SCellRect(last), x, y);
			CHECK(LE.SCellAt(x, y, big.search.cells) == last);
			Click(su, big, 0, x, y, 140.0f);
			Click(su, big, 0, x, y, 140.2f);
			auto o = Drain(su);
			CHECK(o.size() == 1 && o[0] == "h9inv s take 127 2");
		}
		for (int i = 0; i < 40; i++)
			su.Key(big, Lay(big, su), IK_WHEEL_UP, 0);
		CHECK(su.sScroll == 0);
		// the arrows
		Center(LS.sscrollDn, x, y);
		Click(su, big, 0, x, y, 150.0f);
		CHECK(su.sScroll == 1 && Drain(su).empty());
		Center(Lay(big, su).sscrollUp, x, y);
		Click(su, big, 0, x, y, 151.0f);
		CHECK(su.sScroll == 0);
		// over my own window the wheel is mine
		Ui mu2;
		Model big2 = Searching(128);
		Open(big2, 96);
		big2.search = big.search;
		InvLayout LM = Lay(big2, mu2);
		mu2.mx = LM.grid.x + 4;
		mu2.my = LM.grid.y + 4;
		CHECK(mu2.Key(big2, LM, IK_WHEEL_DOWN, 0));
		CHECK(mu2.scroll == 1 && mu2.sScroll == 0);
		// a search of a short grid has nothing to scroll and takes no wheel over its window
		Ui nu;
		InvLayout LN = Lay(md, nu);
		nu.mx = LN.sgrid.x + 4;
		nu.my = LN.sgrid.y + 4;
		CHECK(LN.stotalRows <= LN.svisRows || nu.Key(md, LN, IK_WHEEL_DOWN, 0));
	}
}

// ---- dragging the windows by their title bars

// Press on a point, move to another in steps (the layout is built again between events, as the game does every frame), let go.
static void DragWindow(Ui& ui, Model& md, int fromX, int fromY, int toX, int toY, float now = 20.0f)
{
	InvLayout L = Lay(md, ui);
	ui.MouseMove(md, L, fromX, fromY);
	ui.MouseDown(md, L, 0, fromX, fromY, now);
	const int steps = 4;
	for (int i = 1; i <= steps; i++)
	{
		InvLayout Li = Lay(md, ui);
		ui.MouseMove(md, Li, fromX + (toX - fromX) * i / steps, fromY + (toY - fromY) * i / steps);
	}
	InvLayout Le = Lay(md, ui);
	ui.MouseUp(md, Le, 0, toX, toY, now + 0.5f);
}

static void TestWindowDrag()
{
	// the inventory window follows its title bar
	{
		Model md = Stocked();
		Ui ui;
		InvLayout L0 = Lay(md, ui);
		const int tx = L0.win.x + 40, ty = L0.win.y + 10;
		CHECK(ui.TitleAt(L0, tx, ty) == 0);
		CHECK(ui.TitleAt(L0, L0.xBtn.x + 2, L0.xBtn.y + 2) == -1);   // the X is a button, not a handle
		CHECK(ui.TitleAt(L0, L0.win.x + 40, L0.win.y + L0.m.titleH + 20) == -1);   // under the title bar is the grid
		DragWindow(ui, md, tx, ty, tx - 100, ty + 60);
		InvLayout L1 = Lay(md, ui);
		CHECK(L1.win.x == L0.win.x - 100 && L1.win.y == L0.win.y + 60);
		CHECK(L1.win.w == L0.win.w && L1.win.h == L0.win.h);
		// everything in it moved with it
		CHECK(L1.xBtn.x == L0.xBtn.x - 100 && L1.xBtn.y == L0.xBtn.y + 60);
		CHECK(L1.grid.x == L0.grid.x - 100 && L1.grid.y == L0.grid.y + 60);
		CHECK(L1.tidy.x == L0.tidy.x - 100 && L1.status.y == L0.status.y + 60);
		CHECK(L1.act[2].x == L0.act[2].x - 100 && L1.act[2].y == L0.act[2].y + 60);
		int cx, cy;
		Center(L1.CellRect(3), cx, cy);
		CHECK(L1.CellAt(cx, cy, md.slots) == 3);
		Center(L0.CellRect(3), cx, cy);
		CHECK(L1.CellAt(cx, cy, md.slots) != 3);
		CHECK(Drain(ui).empty());
		CHECK(ui.winDrag == -1 && !ui.down && ui.selected == -1 && !ui.wantClose);
		// a click at the cell's new place selects it
		Center(L1.CellRect(0), cx, cy);
		Click(ui, md, 0, cx, cy, 30.0f);
		CHECK(ui.selected == 0);
		// the window stays where it was put when it is closed and opened again
		ui.Reset();
		InvLayout L2 = Lay(md, ui);
		CHECK(L2.win.x == L1.win.x && L2.win.y == L1.win.y);
		// the X still closes
		Center(L2.xBtn, cx, cy);
		Click(ui, md, 0, cx, cy, 40.0f);
		CHECK(ui.wantClose);
	}
	// it never leaves the screen
	{
		Model md = Stocked();
		Ui ui;
		InvLayout L0 = Lay(md, ui);
		DragWindow(ui, md, L0.win.x + 40, L0.win.y + 10, -4000, -4000);
		InvLayout L1 = Lay(md, ui);
		CHECK(L1.win.x == 0 && L1.win.y == 0);
		DragWindow(ui, md, L1.win.x + 40, L1.win.y + 10, 9000, 9000);
		InvLayout L2 = Lay(md, ui);
		CHECK(L2.win.R() == 1280 && L2.win.B() == 720);
		CHECK(L2.CellAt(L2.CellRect(0).x + 2, L2.CellRect(0).y + 2, md.slots) == 0);
		// the same offset on a smaller screen is brought back inside it
		InvLayout S = BuildLayout(md, 800, 600, 12, 0, 0, &ui.win);
		CHECK(S.win.x >= 0 && S.win.y >= 0 && S.win.R() <= 800 && S.win.B() <= 600);
		int sx, sy;
		Center(S.CellRect(0), sx, sy);
		CHECK(S.CellAt(sx, sy, md.slots) == 0);
	}
	// only the left button, only on the title bar, and a press without a move is a click on nothing
	{
		Model md = Stocked();
		Ui ui;
		InvLayout L0 = Lay(md, ui);
		const int tx = L0.win.x + 40, ty = L0.win.y + 10;
		Click(ui, md, 1, tx, ty, 50.0f);   // a right click on the title
		CHECK(ui.win.dx[0] == 0 && ui.winDrag == -1 && !ui.PopupOpen());
		Click(ui, md, 0, tx, ty, 51.0f);   // a click on the title, no move
		CHECK(ui.win.dx[0] == 0 && ui.win.dy[0] == 0 && ui.winDrag == -1 && Drain(ui).empty());
		// a drag that starts on a cell is the tile drag and moves no window
		int cx, cy;
		Center(L0.CellRect(0), cx, cy);
		DragWindow(ui, md, cx, cy, cx + 90, cy + 40, 52.0f);
		CHECK(ui.win.dx[0] == 0 && ui.win.dy[0] == 0);
	}
	// the exchange window is held by its own title and the inventory stays where it is
	{
		Model md = Stocked();
		Ui ui;
		{
			Msg m;
			m.Byte(TR_OPEN).Str("KANE, MARCUS").Long(500).Byte(12).Byte(1);
			md.OnTrade(m.data(), m.size(), 210.0f);
		}
		InvLayout L0 = Lay(md, ui);
		CHECK(L0.trade);
		const int tx = L0.twin.x + 30, ty = L0.twin.y + 10;
		CHECK(ui.TitleAt(L0, tx, ty) == 1);
		CHECK(ui.TitleAt(L0, L0.tx.x + 2, L0.tx.y + 2) == -1);
		// to the left: the pair of windows fills the screen's width, so the exchange window has no room to move to the right
		DragWindow(ui, md, tx, ty, tx - 70, ty + 25);
		InvLayout L1 = Lay(md, ui);
		CHECK(L1.twin.x == L0.twin.x - 70 && L1.twin.y == L0.twin.y + 25);
		CHECK(L1.win.x == L0.win.x && L1.win.y == L0.win.y);
		CHECK(L1.sealBtn.x == L0.sealBtn.x - 70 && L1.offerMine.y == L0.offerMine.y + 25 && L1.quick[3].x == L0.quick[3].x - 70);
		int cx, cy;
		Center(L1.OfferRect(0, 2), cx, cy);
		CHECK(L1.OfferAt(0, cx, cy, 12) == 2);
		CHECK(Drain(ui).empty() && ui.winDrag == -1);
		// where the two lie over each other the mouse finds the one in front alone
		{
			InvLayout O = L1;
			const int x = O.twin.x + 1, y = O.twin.y + 12;
			CHECK(O.win.Has(x, y));
			const InvLayout A = LayoutAt(O, false, x, y), B = LayoutAt(O, true, x, y);
			CHECK(A.twin.Has(x, y) && !A.win.Has(x, y) && A.CellAt(x, y, md.slots) == -1 && ui.TitleAt(A, x, y) == 1);
			CHECK(B.win.Has(x, y) && !B.twin.Has(x, y) && ui.TitleAt(B, x, y) == 0);
			const InvLayout C = LayoutAt(O, true, O.win.x + 1, y);
			CHECK(C.win.x == O.win.x && C.twin.x == O.twin.x);
		}
		// the buttons of the moved window answer at their new place
		Center(L1.sealBtn, cx, cy);
		Click(ui, md, 0, cx, cy, 60.0f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv x seal");
	}
	// the search window likewise, and its X still closes the search
	{
		Model md = Searching();
		Ui ui;
		InvLayout L0 = Lay(md, ui);
		CHECK(L0.search);
		const int tx = L0.swin.x + 30, ty = L0.swin.y + 10;
		CHECK(ui.TitleAt(L0, tx, ty) == 2);
		CHECK(ui.TitleAt(L0, L0.sx.x + 2, L0.sx.y + 2) == -1);
		DragWindow(ui, md, tx, ty, tx - 40, ty + 33);
		InvLayout L1 = Lay(md, ui);
		CHECK(L1.swin.x == L0.swin.x - 40 && L1.swin.y == L0.swin.y + 33);
		CHECK(L1.win.x == L0.win.x && L1.win.y == L0.win.y);
		CHECK(L1.sgrid.x == L0.sgrid.x - 40 && L1.stakeAll.y == L0.stakeAll.y + 33 && L1.shint.x == L0.shint.x - 40);
		int cx, cy;
		Center(L1.SCellRect(2), cx, cy);
		CHECK(L1.SCellAt(cx, cy, md.search.cells) == 2);
		Click(ui, md, 0, cx, cy, 70.0f);
		CHECK(ui.sSelected == 2);
		CHECK(Drain(ui).empty());
		Center(L1.sx, cx, cy);
		Click(ui, md, 0, cx, cy, 71.0f);
		auto o = Drain(ui);
		CHECK(o.size() == 1 && o[0] == "h9inv s close" && ui.wantSearchClose);
	}
	// the search's own scroll reaches the layout the painter draws, as it does the one the clicks use
	{
		Model md = Searching(96);
		Ui ui;
		ui.sScroll = 2;
		InvLayout L = Lay(md, ui);
		CHECK(L.sfirstRow == 2);
	}
}

// ---- the money of a searched player (H9Search op 5, "h9inv s money <n>")

static void SearchMoney(Model& md, int wallet, float now = 1.0f)
{
	Msg m;
	m.Byte(SR_MONEY).Long(wallet);
	md.OnSearch(m.data(), m.size(), now);
}

static void TestSearchMoney()
{
	// the wire: no money row until the server says what his wallet holds
	{
		Model md = Searching();
		CHECK(md.search.open && md.search.money == -1);
		InvLayout L0 = Lay(md, Ui());
		CHECK(!L0.smoneyOn && L0.smoney.w == 0 && L0.smoneyBtn[0].w == 0);
		SearchMoney(md, 1250);
		CHECK(md.search.money == 1250);
		SearchMoney(md, 40);
		CHECK(md.search.money == 40);
		SearchMoney(md, -5);   // never negative
		CHECK(md.search.money == 0);
		// refused: too short, and with no search open
		const int bad0 = md.msgsBad;
		Msg t;
		t.Byte(SR_MONEY).Byte(1).Byte(2);
		md.OnSearch(t.data(), t.size(), 1.0f);
		CHECK(md.msgsBad == bad0 + 1 && md.search.money == 0);
		Model none = Stocked();
		SearchMoney(none, 99);
		CHECK(!none.search.open && none.search.money == -1);   // nothing is searched, so nothing is kept
		// a second OPEN starts him again: the old wallet is not his
		Msg o;
		o.Byte(SR_OPEN).Byte(0).Short(8).Str("OTHER, PLAYER");
		md.OnSearch(o.data(), o.size(), 2.0f);
		CHECK(md.search.open && md.search.money == -1);
		SearchMoney(md, 700);
		Msg c;
		c.Byte(SR_CLOSE).Byte(1);
		md.OnSearch(c.data(), c.size(), 3.0f);
		CHECK(!md.search.open && md.search.money == -1);
	}
	// the layout: a row for his wallet and three buttons, inside his window, between the take buttons and the status row
	{
		const int sizes[][2] = {{800, 600}, {1024, 768}, {1280, 720}, {1366, 768}, {1920, 1080}};
		for (auto& s : sizes)
		{
			Model md = Searching();
			Model withMoney = Searching();
			SearchMoney(withMoney, 500);
			InvLayout A = BuildLayout(md, s[0], s[1], 12, 0, 0);
			InvLayout B = BuildLayout(withMoney, s[0], s[1], 12, 0, 0);
			CHECK(B.smoneyOn && !A.smoneyOn);
			CHECK(B.swin.Has(B.smoney.x, B.smoney.y) && B.swin.Has(B.smoney.R() - 1, B.smoney.B() - 1));
			CHECK(B.stakeOne.B() <= B.smoney.y && B.smoney.B() <= B.smoneyBtn[0].y);
			CHECK(B.smoneyBtn[0].B() <= B.sstatus.y && B.sstatus.B() <= B.shint.y);
			CHECK(B.smoneyBtn[0].R() <= B.smoneyBtn[1].x && B.smoneyBtn[1].R() <= B.smoneyBtn[2].x);
			CHECK(B.smoneyBtn[2].R() <= B.swin.R() && B.swin.B() >= B.shint.B());
			// the window of the one without money is the same but for that row
			CHECK(B.swin.h >= A.swin.h && B.swin.w == A.swin.w);
			CHECK(B.sgrid.x == A.sgrid.x && B.sgrid.y <= A.sgrid.y);   // the pair is centred as a whole: a taller window starts a little higher
			CHECK(B.win.x == A.win.x || B.swin.h >= A.swin.h);
		}
	}
	// the clicks
	{
		Model md = Searching();
		SearchMoney(md, 1250);
		Ui ui;
		InvLayout L = Lay(md, ui);
		int x, y;
		Center(L.smoneyBtn[0], x, y);
		Click(ui, md, 0, x, y, 80.0f);
		Center(L.smoneyBtn[1], x, y);
		Click(ui, md, 0, x, y, 81.0f);
		Center(L.smoneyBtn[2], x, y);
		Click(ui, md, 0, x, y, 82.0f);
		auto o = Drain(ui);
		CHECK(o.size() == 3 && o[0] == "h9inv s money 10" && o[1] == "h9inv s money 100" && o[2] == "h9inv s money 1250");
		// never more than he holds
		SearchMoney(md, 60);
		L = Lay(md, ui);
		Center(L.smoneyBtn[1], x, y);
		Click(ui, md, 0, x, y, 83.0f);
		Center(L.smoneyBtn[2], x, y);
		Click(ui, md, 0, x, y, 84.0f);
		o = Drain(ui);
		CHECK(o.size() == 2 && o[0] == "h9inv s money 60" && o[1] == "h9inv s money 60");
		// nothing in his wallet: the buttons say nothing
		SearchMoney(md, 0);
		L = Lay(md, ui);
		for (int i = 0; i < 3; i++)
		{
			Center(L.smoneyBtn[i], x, y);
			Click(ui, md, 0, x, y, 85.0f + i);
		}
		CHECK(Drain(ui).empty());
		// the row itself is no button, and a click on it selects nothing
		Center(L.smoney, x, y);
		Click(ui, md, 0, x, y, 90.0f);
		CHECK(Drain(ui).empty() && ui.sSelected == -1 && ui.selected == -1);
		// a game whose server never told the wallet has no such buttons: a click where they would be is a click on the window
		Model old = Searching();
		InvLayout O = Lay(old, ui);
		Center(O.stakeOne, x, y);
		Click(ui, old, 0, x, y + O.m.btnH + 20, 91.0f);   // below the take buttons: nothing there
		CHECK(Drain(ui).empty());
		// dragged with the window: the buttons are where the window is
		SearchMoney(md, 300);
		Ui ui2;
		InvLayout L2 = Lay(md, ui2);
		DragWindow(ui2, md, L2.swin.x + 30, L2.swin.y + 10, L2.swin.x + 10, L2.swin.y + 55);
		InvLayout L3 = Lay(md, ui2);
		CHECK(L3.swin.x == L2.swin.x - 20 && L3.smoneyBtn[2].x == L2.smoneyBtn[2].x - 20 && L3.smoneyBtn[2].y == L2.smoneyBtn[2].y + 45);
		Center(L3.smoneyBtn[0], x, y);
		Click(ui2, md, 0, x, y, 95.0f);
		o = Drain(ui2);
		CHECK(o.size() == 1 && o[0] == "h9inv s money 10");
	}
}

// ---- the drawing: a canvas that counts what the painter asks of it

struct CountCanvas : InvCanvas
{
	int w, h, ch;
	bool pictures; // IconFrame has a frame for every name
	int icons;
	std::vector<std::string> texts;
	CountCanvas(int W, int H, int CH, bool pics) : w(W), h(H), ch(CH), pictures(pics), icons(0) {}
	void Fill(int, int, int, int, int, int, int, int) override {}
	void Text(int, int, int, const char* s, int, int, int) override { texts.push_back(s); }
	int TextW(const char* s) override { return (int)strlen(s) * 8; }
	int CharH() override { return ch; }
	int Width() override { return w; }
	int Height() override { return h; }
	int IconFrame(const char*) override { return pictures ? 5 : -1; }
	void Icon(int, int, int) override { icons++; }
	bool Has(const char* needle) const
	{
		for (const std::string& t : texts)
			if (t.find(needle) != std::string::npos)
				return true;
		return false;
	}
};

// The header of the inventory window words the money as the server does: CREDITS with the credit sign where the money is credits (arp_h9_credits 1), WALLET
// with the dollar sign as stock Apollo RP has it.
static void TestHeaderWords()
{
	const int screens[3][2] = {{1920, 1080}, {800, 600}, {640, 480}};
	for (int s = 0; s < 3; s++)
	{
		for (int credits = 0; credits < 2; credits++)
		{
			Model md;
			Open(md, 32, credits ? 4 : 0);
			Catalog(md, {{SOUP, "Soda"}, {PIZZA, "Pizza"}});
			Slots(md, 0, {{SOUP, 6}, {PIZZA, 2}});
			Ui ui;
			CountCanvas cv(screens[s][0], screens[s][1], 19, false);
			InvPainter p(cv, md, ui, 6.0f);
			p.DrawAll();
			CHECK(cv.Has(credits ? "CREDITS" : "WALLET"));
			CHECK(!cv.Has(credits ? "WALLET" : "CREDITS"));
			if (screens[s][0] >= 1920)
			{
				CHECK(cv.Has(credits ? "CREDITS \xA2 500  BANK \xA2 1,250" : "WALLET $ 500  BANK $ 1,250"));
			}
		}
	}
}

// The tile's picture, in the layouts the game has: the 96 pixel tile of a screen 1000 pixels high or more, the 80 pixel tile of one 700 pixels high or more,
// the 48 pixel tile of a smaller one, with the font of the game (19 pixels: the engine's creditsfont) and a smaller and a taller one. lines is the lines of
// the font the tile gives to the name under the picture.
static void TestPictures()
{
	struct Case
	{
		int w, h, ch, tile, layout, lines;
	};
	const Case cases[] = {
		{1920, 1080, 19, 96, PIC_WITH_NAME, 3}, // the owner's screen
		{2560, 1440, 19, 96, PIC_WITH_NAME, 3},
		{1280, 1024, 19, 96, PIC_WITH_NAME, 3},
		{1600, 900, 19, 80, PIC_WITH_NAME, 2},
		{1280, 720, 19, 80, PIC_WITH_NAME, 2},
		{1280, 720, 12, 80, PIC_WITH_NAME, 3},
		{1024, 768, 19, 80, PIC_WITH_NAME, 2},
		{1920, 1080, 12, 96, PIC_WITH_NAME, 4},
		{800, 600, 19, 48, PIC_ALONE, 0},       // a tile too small for a picture and a line of the font
		{800, 600, 12, 48, PIC_ALONE, 0},
		{640, 480, 19, 48, PIC_ALONE, 0},
		{1280, 720, 48, 80, PIC_ALONE, 0},      // a font taller than the tile can spare
		{1920, 1080, 30, 96, PIC_WITH_NAME, 1}, // and one that leaves a line only
	};
	for (const Case& c : cases)
	{
		const InvMetrics m = MetricsFor(c.h, c.ch);
		CHECK(m.tile == c.tile);
		const IRect tile(0, 0, m.tile, m.tile);
		CHECK(NameLines(tile, c.ch) == c.lines);
		CHECK(PictureLayout(tile, c.ch, true) == c.layout);
		CHECK(PictureLayout(tile, c.ch, false) == PIC_ALONE);
		const IRect offer(0, 0, m.offerTile, m.offerTile);
		CHECK(PictureLayout(offer, c.ch, false) == PIC_ALONE);

		// the whole window: every tile that holds an item draws its picture, and with no picture in the list none does (a monogram)
		for (int pics = 0; pics < 2; pics++)
		{
			Model md = Stocked();
			Ui ui;
			CountCanvas cv(c.w, c.h, c.ch, pics != 0);
			InvPainter p(cv, md, ui, 6.0f);
			p.DrawAll();
			const int filled = md.Used();
			CHECK(cv.icons == (pics ? filled : 0));
			// the name of a tile is drawn beside a picture and left out of a tile that holds it alone
			CHECK(cv.Has("Pizza") == (c.layout == PIC_WITH_NAME || !pics));
		}
	}
	// an exchange: the offers hold pictures too
	{
		Model md = Stocked();
		Msg m;
		m.Byte(TR_OPEN).Str("KANE, MARCUS").Long(500).Byte(12).Byte(1);
		CHECK(md.OnTrade(m.data(), m.size(), 5.0f));
		Msg a;
		a.Byte(TR_OFFER).Byte(0).Byte(0).Short(SOUP).Short(4).Str("");
		md.OnTrade(a.data(), a.size(), 5.0f);
		Ui ui;
		CountCanvas cv(1920, 1080, 19, true);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.icons == md.Used() + 1);
	}
	// an exchange: the other player's offer of an item this player's catalog does not hold is drawn under the name the server sent with it, so that its picture
	// is found; with no name sent it is a monogram
	{
		struct NamedCanvas : CountCanvas
		{
			NamedCanvas(int W, int H, int CH) : CountCanvas(W, H, CH, true) {}
			int IconFrame(const char* name) override { return strcmp(name, "ITEM") == 0 ? -1 : 5; }
		};
		for (int sent = 0; sent < 2; sent++)
		{
			Model md = Stocked();
			Msg m;
			m.Byte(TR_OPEN).Str("KANE, MARCUS").Long(500).Byte(12).Byte(1);
			CHECK(md.OnTrade(m.data(), m.size(), 5.0f));
			Msg a;
			a.Byte(TR_OFFER).Byte(1).Byte(0).Short(777).Short(2).Str(sent ? "Flashlight" : "");
			md.OnTrade(a.data(), a.size(), 5.0f);
			Ui ui;
			NamedCanvas cv(1920, 1080, 19);
			InvPainter p(cv, md, ui, 6.0f);
			p.DrawAll();
			CHECK(cv.icons == md.Used() + (sent ? 1 : 0));
		}
	}
}

// sprites/h9_arpicons.txt as the engine part reads it (IconList), the file the game ships: every name has a frame of the sheet, and the names
// the plugins register resolve.
static std::string ReadFile(const char* const* paths, int n, std::string* found = nullptr)
{
	for (int i = 0; i < n; i++)
	{
		FILE* f = fopen(paths[i], "rb");
		if (!f)
			continue;
		std::string s;
		char buf[4096];
		size_t got;
		while ((got = fread(buf, 1, sizeof(buf), f)) > 0)
			s.append(buf, got);
		fclose(f);
		if (found)
			*found = paths[i];
		return s;
	}
	return std::string();
}

static void TestIconList()
{
	// the reading of the text
	{
		IconList l;
		l.Parse("# the pictures\n// a comment|3\nSoda|64\r\nFirst Aid Kit|68\n\nno bar here\n.50 AE Ammo|35\nbad|-4\nvz. 61 \"Skorpion\"|30");
		CHECK(l.count == 4 && l.refused == 1);
		CHECK(l.Find("Soda") == 64 && l.Find("First Aid Kit") == 68 && l.Find(".50 AE Ammo") == 35 && l.Find("vz. 61 \"Skorpion\"") == 30);
		CHECK(l.Find("soda") == -1 && l.Find("Soda ") == -1 && l.Find("") == -1 && l.Find(nullptr) == -1 && l.Find("bad") == -1);
		// a frame the sheet does not have is not kept: its tile is a monogram, not the sheet's last frame
		l.Parse("A|0\nB|94\nC|95\nD|200", 95);
		CHECK(l.count == 2 && l.refused == 2 && l.Find("B") == 94 && l.Find("C") == -1);
		l.Parse("A|0\nB|94\nC|95\nD|200", -1);
		CHECK(l.count == 4);
		// a name longer than a name is cut as the client's names are, and the list holds no more than it can
		l.Parse("A name that is much longer than thirty two characters|7\n");
		CHECK(l.count == 1 && l.Find("A name that is much longer than") == -1);
		CHECK(strlen(l.entries[0].name) == NAME_LEN - 1);
		std::string big;
		for (int i = 0; i < ICON_NAMES_MAX + 5; i++)
			big += "n" + std::to_string(i) + "|1\n";
		l.Parse(big.c_str());
		CHECK(l.count == ICON_NAMES_MAX && l.refused == 5);
		l.Parse(nullptr);
		CHECK(l.count == 0);
	}
	// the file the game ships
	const char* const txts[] = {"../../../H9XASH/ts/sprites/h9_arpicons.txt", "D:/Downloads/TSM/H9XASH/ts/sprites/h9_arpicons.txt"};
	const char* const sheets[] = {"../../../H9XASH/ts/sprites/h9_arpicons.spr", "D:/Downloads/TSM/H9XASH/ts/sprites/h9_arpicons.spr"};
	std::string where;
	const std::string txt = ReadFile(txts, 2, &where);
	const std::string sheet = ReadFile(sheets, 2);
	if (txt.empty() || sheet.size() < 830)
	{
		printf("SKIP the shipped picture list: sprites/h9_arpicons.txt and .spr not found beside the tests\n");
		return;
	}
	const int frames = (int)((unsigned char)sheet[28] | ((unsigned char)sheet[29] << 8) | ((unsigned char)sheet[30] << 16) | ((unsigned char)sheet[31] << 24));
	CHECK(frames > 0 && frames <= 256 && sheet.compare(0, 4, "IDSP") == 0);
	IconList l;
	l.Parse(txt.c_str(), frames);
	CHECK(l.count > 0 && l.refused == 0);
	CHECK(l.Find("Flashlight") >= 0 && l.Find("Flashlight") < frames);
	CHECK(l.Find("Soda") >= 0 && l.Find("Cuffs") >= 0 && l.Find("Rope") >= 0 && l.Find("Tape") >= 0);
	CHECK(l.Find("PPSh-41") == l.Find("PPSH-41") && l.Find("Laser Rifle") == l.Find("LASER RIFLE") && l.Find("Laser Rifle") >= 0);
	CHECK(l.Find("vz. 61 \"Skorpion\"") >= 0);
	// the first frame of the sheet is a frame of 32 x 32, and the sheet is as long as its frames say
	const int ox = 810;
	CHECK(sheet.size() == (size_t)ox + (size_t)frames * (20 + ICON_PX * ICON_PX));
	printf("the shipped list (%s): %d names for %d frames\n", where.c_str(), l.count, frames);
}

// ---- the names under the pictures, in the game's own font

// The HUD font of the game, the engine's creditsfont (valve/gfx.wad, lump CREDITSFONT: 19 pixels high, a width for each character), to measure and cut text
// as the game does. Without the file the font is 7 pixels wide and 19 high, and the checks that need the real widths are skipped.
static int g_fontW[256];
static int g_fontH = 19;
static bool g_fontReal = false;

static void LoadGameFont()
{
	for (int i = 0; i < 256; i++)
		g_fontW[i] = 7;
	g_fontH = 19;
	g_fontReal = false;
	const char* const paths[] = {"../../../H9XASH/valve/gfx.wad", "D:/Downloads/TSM/H9XASH/valve/gfx.wad"};
	const std::string b = ReadFile(paths, 2);
	if (b.size() < 12 || b.compare(0, 4, "WAD3") != 0)
		return;
	auto i32 = [&](size_t o) { return (int)((unsigned)(unsigned char)b[o] | ((unsigned)(unsigned char)b[o + 1] << 8) | ((unsigned)(unsigned char)b[o + 2] << 16) | ((unsigned)(unsigned char)b[o + 3] << 24)); };
	const int n = i32(4), table = i32(8);
	for (int k = 0; k < n && (size_t)table + (size_t)(k + 1) * 32 <= b.size(); k++)
	{
		const size_t e = (size_t)table + (size_t)k * 32;
		char name[17] = {0};
		memcpy(name, &b[e + 16], 16);
		if (strcmp(name, "CREDITSFONT") != 0)
			continue;
		const size_t at = (size_t)i32(e);
		if (at + 16 + 256 * 4 > b.size())
			continue;
		g_fontH = i32(at + 12);
		for (int c = 0; c < 256; c++)
			g_fontW[c] = (int)(short)((unsigned char)b[at + 16 + c * 4 + 2] | ((unsigned char)b[at + 16 + c * 4 + 3] << 8));
		g_fontReal = g_fontH > 0;
		return;
	}
}

// A canvas that measures and cuts text with that font: cut holds what each call of Text puts on the screen, which stops before the glyph that crosses its edge.
struct FontCanvas : CountCanvas
{
	std::vector<std::string> cut;
	std::vector<int> xs; // where each of them starts
	FontCanvas(int W, int H) : CountCanvas(W, H, g_fontH, true) {}
	static int GlyphW(const char* p) { return g_fontW[(unsigned char)*p == 0xA2 ? 'c' : (unsigned char)*p]; }
	int TextW(const char* s) override
	{
		int n = 0;
		for (const char* p = s; *p && *p != '\n'; p++)
			n += GlyphW(p);
		return n;
	}
	void Text(int x, int, int maxX, const char* s, int, int, int) override
	{
		std::string t;
		int cx = x;
		for (const char* p = s; *p && *p != '\n'; p++)
		{
			if (cx + GlyphW(p) > maxX)
				break;
			t += *p;
			cx += GlyphW(p);
		}
		cut.push_back(t);
		xs.push_back(x);
		texts.push_back(s);
	}
	bool Shows(const char* line) const
	{
		for (const std::string& t : cut)
			if (t == line)
				return true;
		return false;
	}
};

// The room a tile gives its name: the whole name on the tile of a 1080 pixel screen for every name the game ships, and at least most of them on the tile of a
// 720 pixel screen, where a name that does not fit ends in "..." and is never cut off without a sign.
static void TestNamesFit()
{
	LoadGameFont();
	const char* const txts[] = {"../../../H9XASH/ts/sprites/h9_arpicons.txt", "D:/Downloads/TSM/H9XASH/ts/sprites/h9_arpicons.txt"};
	const std::string txt = ReadFile(txts, 2);
	IconList l;
	l.Parse(txt.c_str());
	if (!g_fontReal || l.count == 0)
	{
		printf("SKIP the names under the pictures: valve/gfx.wad or sprites/h9_arpicons.txt not found beside the tests\n");
	}
	else
	{
		struct Screen
		{
			int w, h, lines;
			bool all;
		};
		const Screen screens[] = {{1920, 1080, 3, true}, {2560, 1440, 3, true}, {1280, 720, 2, false}, {1024, 768, 2, false}};
		for (const Screen& s : screens)
		{
			Model md;
			Ui ui;
			FontCanvas cv(s.w, s.h);
			InvPainter p(cv, md, ui, 0.0f);
			const IRect tile(0, 0, p.L.m.tile, p.L.m.tile);
			const int room = NameRoom(tile);
			CHECK(NameLines(tile, cv.CharH()) == s.lines);
			int whole = 0;
			for (int i = 0; i < l.count; i++)
			{
				char nl[8][100];
				const int n = p.WrapName(l.entries[i].name, room, s.lines, nl);
				CHECK(n >= 1 && n <= s.lines);
				std::string joined;
				bool fits = true, dots = false;
				for (int k = 0; k < n; k++)
				{
					joined += (k ? " " : "") + std::string(nl[k]);
					if (cv.TextW(nl[k]) > room)
						fits = false;
					const size_t len = strlen(nl[k]);
					if (len >= 3 && strcmp(nl[k] + len - 3, "...") == 0)
						dots = true;
				}
				bool spelling = false; // another spelling of a picture that has its item's name already
				for (int k = 0; k < i; k++)
					spelling |= l.entries[k].frame == l.entries[i].frame;
				if (spelling || (joined == l.entries[i].name && fits))
					whole++;
				else
				{
					CHECK(dots && fits);
					if (s.all)
						printf("cut on %dx%d: %s\n", s.w, s.h, l.entries[i].name);
				}
			}
			if (s.all)
			{
				CHECK(whole == l.count);
			}
			else
			{
				CHECK(whole * 100 >= l.count * 80);
			}
			printf("a %dx%d screen: tile %d, %d lines, %d of %d names whole\n", s.w, s.h, tile.w, s.lines, whole, l.count);
		}
	}

	// the painter: a name of three words has a line each under the picture, cut by no edge; a tile that holds no picture names its item in the same lines
	for (int pics = 0; pics < 2; pics++)
	{
		Model md;
		Open(md, 32);
		Catalog(md, {{SOUP, "9mm Parabellum Ammo"}, {PIZZA, "Pizza"}});
		Slots(md, 0, {{SOUP, 3}, {PIZZA, 1}});
		Ui ui;
		FontCanvas cv(1920, 1080);
		cv.pictures = pics != 0;
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.Has("Pizza"));
		if (g_fontReal)
		{
			CHECK(cv.Shows("9mm") && cv.Shows("Parabellum") && cv.Shows("Ammo") && cv.Shows("Pizza"));
		}
		// each line is centred under the picture: it starts where half the tile's spare width puts it, and the lines of one name are each centred
		const IRect cell1 = p.L.CellRect(1), cell0 = p.L.CellRect(0);
		bool centred = false, centred0 = true;
		int lines0 = 0;
		for (size_t i = 0; i < cv.cut.size(); i++)
		{
			if (cv.cut[i] == "Pizza" && cv.xs[i] == cell1.x + (cell1.w - cv.TextW("Pizza")) / 2)
				centred = true;
			const bool inCell0 = cv.xs[i] >= cell0.x && cv.xs[i] < cell0.R();
			if (inCell0 && (cv.cut[i] == "9mm" || cv.cut[i] == "Parabellum" || cv.cut[i] == "Ammo"))
			{
				lines0++;
				if (cv.xs[i] != cell0.x + (cell0.w - cv.TextW(cv.cut[i].c_str())) / 2)
					centred0 = false;
			}
		}
		CHECK(centred);
		if (g_fontReal)
		{
			CHECK(lines0 == 3 && centred0);
		}
	}
	// the 80 pixel tile gives two lines, and a name that needs more ends in dots
	{
		Model md;
		Open(md, 32);
		Catalog(md, {{SOUP, "12 Gauge Shells Ammo Pack Box"}});
		Slots(md, 0, {{SOUP, 3}});
		Ui ui;
		FontCanvas cv(1280, 720);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		bool dots = false;
		for (const std::string& t : cv.cut)
			if (t.size() > 3 && t.compare(t.size() - 3, 3, "...") == 0)
				dots = true;
		CHECK(dots);
	}
}

// ---- MSInv: msscript's addition on an adventure map (docs\ARP_INVENTORY.txt, section 5, "MSInv")

// A canvas that keeps what the painter drew in a tier's colour, the pictures it was asked for and from which sheet.
struct MsCanvas : CountCanvas
{
	std::vector<std::string> h9Names, msNames; // the names looked up in each sheet
	std::vector<int> frames;                   // Icon's frames
	int exactFills = 0, exactTexts = 0;
	int exactR = -1, exactG = -1, exactB = -1;
	std::vector<std::string> exactWords;
	bool h9Has = false; // H9's sheet has a frame for "Lockpick" only
	MsCanvas(int W, int H) : CountCanvas(W, H, 19, false) {}
	int IconFrame(const char* name) override
	{
		h9Names.push_back(name);
		if (h9Has && 0 == strcmp(name, "AK47"))
			return 88;
		return (h9Has && 0 == strcmp(name, "Lockpick")) ? 89 : -1;
	}
	int MsIconFrame(const char* name) override
	{
		msNames.push_back(name);
		return 0 == strcmp(name, "AK47") ? 3 : (0 == strcmp(name, "Short Sword") ? 9 : -1);
	}
	// each picture three times, 64, 48 and 32 pixels, from its named frame (as msscript/icons/make_icons.mjs makes the sheet)
	int MsIconSide(int frame) override
	{
		if (frame < 0 || frame >= 12 || small)
			return frame >= 0 && frame < 12 && frame % 3 == 2 ? 32 : 0;
		return 64 - 16 * (frame % 3);
	}
	bool small = false; // a sheet with only the 32 pixel frames
	void Icon(int frame, int, int) override
	{
		icons++;
		frames.push_back(frame);
	}
	void FillExact(int, int, int, int, int r, int g, int b, int) override
	{
		exactFills++;
		exactR = r, exactG = g, exactB = b;
	}
	void TextExact(int, int, int, const char* s, int, int, int) override
	{
		exactTexts++;
		exactWords.push_back(s);
		texts.push_back(s);
	}
	bool HasFrame(int f) const
	{
		for (int x : frames)
			if (x == f)
				return true;
		return false;
	}
};

static const int AK = 961, SWORD = 1001, APPLE = 5;

static void MsTiers(Model& md)
{
	Msg m;
	m.Byte(MS_TIERS).Byte(5);
	const int c[5][3] = {{160, 160, 160}, {60, 220, 60}, {60, 120, 255}, {170, 60, 230}, {255, 200, 40}};
	const char* n[5] = {"Worn", "Sound", "Fine", "Prized", "Singular"};
	for (int i = 0; i < 5; i++)
		m.Byte(c[i][0]).Byte(c[i][1]).Byte(c[i][2]).Str(n[i]);
	md.OnMs(m.data(), m.size(), 1.0f);
}

// An adventure's window: a Fine AK47 in cell 1 (a rolled copy's own number), a Short Sword wielded in cell 0 (its "(equipped)" entry), an Apple in cell 2
static Model Adventure()
{
	Model md;
	Open(md, 32, 4, "Deoroot", "Novice", 500, 0); // msscript's server words its money as credits, as H9 does (flags 4)
	Catalog(md, {{SWORD, "Short Sword (equipped)"}, {AK, "Fine AK47"}, {APPLE, "Apple"}});
	MsTiers(md);
	{
		Msg m;
		m.Byte(MS_HEAD).Byte(3).Short(87).Byte(0).Str("Heavy");
		md.OnMs(m.data(), m.size(), 1.0f);
	}
	{
		Msg m;
		m.Byte(MS_KINDS).Byte(3).Short(SWORD).Byte(0).Str("Short Sword").Short(AK).Byte(3).Str("AK47").Short(APPLE).Byte(0).Str("Apple");
		md.OnMs(m.data(), m.size(), 1.0f);
	}
	Slots(md, 0, {{SWORD, 1}, {AK, 1}, {APPLE, 3}});
	{
		Msg m;
		m.Byte(MS_MARKS).Short(0).Byte(4).Byte(1).Byte(0).Byte(0).Byte(2); // cell 3 is empty: its marker is not kept
		md.OnMs(m.data(), m.size(), 1.0f);
	}
	return md;
}

static void MsDetailOf(Model& md, int id, int rating)
{
	Msg d;
	d.Byte(MS_DETAIL).Short(id).Byte(3).Short(rating).Byte(2).Str("+7% damage").Str("+1.2 health a second, unhurt");
	md.OnMs(d.data(), d.size(), 2.0f);
	Msg p;
	p.Byte(MS_PERK).Short(id).Byte(0).Str("Opening Shot").Str("+80% on the first hit after 3 s");
	md.OnMs(p.data(), p.size(), 2.0f);
	Msg q;
	q.Byte(MS_PERK).Short(id).Byte(1).Str("Bloodrush").Str("+20% for 4 s after a kill");
	md.OnMs(q.data(), q.size(), 2.0f);
	Msg s;
	s.Byte(INV_DESC).Short(id).Str("A rifle of the old wars, loud and sure.");
	md.OnInv(s.data(), s.size(), 2.0f);
}

// Apollo RP's guns (ARP_Inventory with arp_h9_guns_held): MS_ATTACH says what is on each cell's own, a cell another item takes forgets it, the
// search grid has its own, and an item MSInv never named keeps H9's picture
static void TestMsAttach()
{
	const int M4 = 61, SOCOM = 62;
	Model md;
	Open(md, 32);
	Catalog(md, {{M4, "Colt M4A1"}, {SOCOM, "H&K SOCOM MK23"}});
	Slots(md, 0, {{M4, 1}, {M4, 1}, {SOCOM, 1}});
	CHECK(md.CellAttach(md.cells[0]) == 0 && md.cells[0].attach == 0); // not told: the kind's (none)
	{
		Msg m;
		m.Byte(MS_ATTACH).Byte(0).Short(0).Byte(4).Byte(CELL_ATTACH_TOLD | ATTACH_SILENCER | ATTACH_SCOPE).Byte(CELL_ATTACH_TOLD).Byte(CELL_ATTACH_TOLD | ATTACH_LASER).Byte(CELL_ATTACH_TOLD | 1);
		md.OnMs(m.data(), m.size(), 1.0f);
	}
	CHECK(md.msgsBad == 0);
	CHECK(md.CellAttach(md.cells[0]) == (ATTACH_SILENCER | ATTACH_SCOPE)); // two of one gun that differ show apart
	CHECK(md.CellAttach(md.cells[1]) == 0);
	CHECK(md.CellAttach(md.cells[2]) == ATTACH_LASER);
	CHECK(md.cells[3].attach == 0); // an empty cell keeps nothing
	Slots(md, 0, {{SOCOM, 1}});
	CHECK(md.cells[0].attach == 0); // another item: the kind's until it is told
	CHECK(!md.HasMsPicture(M4)); // no KINDS: H9's sheet first
	SearchOpen(md, 4);
	SearchSlots(md, 0, {{M4, 1}});
	{
		Msg m;
		m.Byte(MS_ATTACH).Byte(1).Short(0).Byte(1).Byte(CELL_ATTACH_TOLD | ATTACH_FLASHLIGHT);
		md.OnMs(m.data(), m.size(), 1.0f);
	}
	CHECK(md.CellAttach(md.search.theirs[0]) == ATTACH_FLASHLIGHT); // his, not the searcher's
	{
		Msg m;
		m.Byte(MS_ATTACH).Byte(7).Short(0).Byte(1).Byte(0); // a grid this client does not know
		md.OnMs(m.data(), m.size(), 1.0f);
	}
	CHECK(md.msgsBad == 1);
}

static void TestMsWire()
{
	Model md = Adventure();
	CHECK(md.ms.active && md.msgsBad == 0);
	CHECK(md.ms.tiers == 5);
	CHECK_STR(md.ms.tier[2].name, "Fine");
	CHECK(md.ms.tier[2].r == 60 && md.ms.tier[2].g == 120 && md.ms.tier[2].b == 255);
	CHECK(md.ms.head && md.ms.level == 3 && md.ms.power == 87 && md.ms.cls == 0);
	CHECK_STR(md.ms.className, "Heavy");
	CHECK(md.TierOf(AK) == &md.ms.tier[2]);
	CHECK(md.TierOf(SWORD) == nullptr && md.TierOf(APPLE) == nullptr);
	CHECK_STR(md.PictureName(AK), "AK47");
	CHECK_STR(md.PictureName(SWORD), "Short Sword");
	CHECK(md.cells[0].marks == MARK_WIELDED && md.cells[1].marks == 0 && md.cells[3].marks == 0);
	char shown[NAME_LEN];
	md.ShownName(SWORD, md.cells[0].marks, shown, sizeof(shown));
	CHECK_STR(shown, "Short Sword");
	md.ShownName(SWORD, 0, shown, sizeof(shown)); // no marker: the name as the server gave it
	CHECK_STR(shown, "Short Sword (equipped)");
	md.TileName(AK, 0, shown, sizeof(shown)); // a tile: the tier's word goes
	CHECK_STR(shown, "AK47");
	md.TileName(SWORD, md.cells[0].marks, shown, sizeof(shown)); // plain: as ShownName
	CHECK_STR(shown, "Short Sword");
	md.TileName(APPLE, 0, shown, sizeof(shown));
	CHECK_STR(shown, "Apple");

	// the parts of the rolled one
	CHECK(md.Detail(AK) == nullptr);
	MsDetailOf(md, AK, 132);
	const MsDetail* d = md.Detail(AK);
	CHECK(d && d->rating == 132 && d->nstats == 2 && d->nperks == 2);
	if (d)
	{
		CHECK_STR(d->stats[0], "+7% damage");
		CHECK_STR(d->perkName[1], "Bloodrush");
		CHECK_STR(d->perkText[0], "+80% on the first hit after 3 s");
	}
	CHECK(md.FindKind(AK)->haveDesc);

	// another copy in that cell: the CATALOG names the number afresh, and what was told of the last copy goes
	Catalog(md, {{AK, "Prized AK47"}});
	CHECK(!md.FindKind(AK)->haveDesc && md.Detail(AK) == nullptr);
	CHECK(md.msgsBad == 0);

	// a PERK with no DETAIL before it, cut messages, an op that is not one: refused, nothing changed
	const int bad = md.msgsBad;
	{
		Msg p;
		p.Byte(MS_PERK).Short(APPLE).Byte(0).Str("X").Str("Y");
		md.OnMs(p.data(), p.size(), 3.0f);
		Msg h;
		h.Byte(MS_HEAD).Byte(9).Short(5); // cut short
		md.OnMs(h.data(), h.size(), 3.0f);
		Msg t;
		t.Byte(MS_TIERS).Byte(3).Byte(1).Byte(2); // cut short
		md.OnMs(t.data(), t.size(), 3.0f);
		Msg o;
		o.Byte(77);
		md.OnMs(o.data(), o.size(), 3.0f);
		md.OnMs(nullptr, 0, 3.0f);
	}
	CHECK(md.msgsBad == bad + 5);
	CHECK(md.ms.level == 3 && md.ms.tiers == 5 && md.Detail(APPLE) == nullptr);

	// a marker past the cells the client keeps, and a tier past those it keeps
	{
		Msg m;
		m.Byte(MS_MARKS).Short(MAX_CELLS - 1).Byte(3).Byte(3).Byte(3).Byte(3);
		md.OnMs(m.data(), m.size(), 3.0f);
		Msg k;
		k.Byte(MS_KINDS).Byte(1).Short(APPLE).Byte(200).Str("Apple");
		md.OnMs(k.data(), k.size(), 3.0f);
		CHECK(md.FindKind(APPLE)->tier == MS_TIERS_MAX && md.TierOf(APPLE) == nullptr); // a tier the server did not describe: plain to look at
	}

	// the details kept are the last MS_DETAILS asked about; one let go is asked for again
	Model many = Adventure();
	for (int i = 0; i < MS_DETAILS + 1; i++)
	{
		char nm[16];
		snprintf(nm, sizeof(nm), "Item %d", i);
		Catalog(many, {{100 + i, nm}});
		MsDetailOf(many, 100 + i, 90 + i);
	}
	CHECK(many.Detail(100) == nullptr && !many.FindKind(100)->haveDesc);
	CHECK(many.Detail(101) != nullptr && many.Detail(100 + MS_DETAILS) != nullptr && many.Detail(100 + MS_DETAILS)->rating == 90 + MS_DETAILS);

	// a new map: everything of MSInv goes
	md.Clear();
	CHECK(!md.ms.active && md.ms.tiers == 0 && !md.ms.head && md.ms.cls == -1);
}

// A name of the picture list that ends in a star
static void TestIconStar()
{
	static IconList l;
	l.Parse("# a comment\nShip Deed|5\nShip Deed *|5\nShip Fuel|6\nShip Deed AB-0002|7\n", 8);
	CHECK(l.count == 4 && l.refused == 0);
	CHECK(l.Find("Ship Deed AB-0001") == 5);
	CHECK(l.Find("Ship Deed AB-0002") == 7); // its own name goes first
	CHECK(l.Find("Ship Deed") == 5 && l.Find("Ship Fuel") == 6);
	CHECK(l.Find("Ship Fuels") == -1 && l.Find("Ship") == -1 && l.Find("") == -1);
}

// An adventure's two bags: the switch in the title's place. Their op (7) is IMPLANTS now and no server ever sent it, so a model that has
// them is set by hand here: the switch is drawn and clicked as it was
static void TestMsBags()
{
	Model md = Adventure();
	md.open = true;
	CHECK(BuildLayout(md, 1280, 720, 16, 0).bag[0].w == 0); // not told of two: no switch
	md.ms.bags = true;
	md.ms.bag = 0;
	snprintf(md.ms.bagName[0], MS_TIER_LEN, "GEAR");
	snprintf(md.ms.bagName[1], MS_TIER_LEN, "BELONGINGS");
	InvLayout L = BuildLayout(md, 1280, 720, 16, 0);
	CHECK(L.bag[0].w > 0 && L.bag[1].x >= L.bag[0].R() && L.bag[1].R() < L.xBtn.x && L.bag[1].B() <= L.grid.y);
	Ui ui;
	ui.Reset();
	ui.MouseDown(md, L, 0, L.bag[0].x + 3, L.bag[0].y + 3, 1.0f);
	CHECK(ui.nout == 0); // the one it shows
	ui.MouseDown(md, L, 0, L.bag[1].x + 3, L.bag[1].y + 3, 2.0f);
	CHECK(ui.nout == 1 && ui.winDrag < 0);
	if (ui.nout == 1)
		CHECK_STR(ui.out[0].text, "h9inv bag 1");
	md.search.open = true; // a window beside it: the switch is away
	CHECK(BuildLayout(md, 1280, 720, 16, 0).bag[0].w == 0);
	md.Clear();
	CHECK(!md.ms.bags && md.ms.bag == 0);
}

// ---- implants (MSInv IMPLANTS, msscript/design/implants.md section 8): the body's column of the inventory window
// the window's model is large (its catalog): the tests below keep theirs on the heap
typedef std::unique_ptr<Model> PM;
static const int SANDY = 1101, SCANNER = 1102, PLATING = 1103;

// The IMPLANTS message: doctor, capacity, used, then the seven slots' cell and item
static Msg ImplantsMsg(int doctor, int capacity, int used, std::vector<std::pair<int, int>> slots)
{
	Msg m;
	m.Byte(MS_IMPLANTS).Byte(doctor).Byte(capacity).Byte(used);
	for (int k = 0; k < IMP_SLOTS; k++)
	{
		const std::pair<int, int> s = k < (int)slots.size() ? slots[k] : std::make_pair(-1, 0);
		m.Short(s.first).Short(s.second);
	}
	return m;
}

// The adventure's window with three implants in the cells: the Sandevistan (cell 4) installed in the operating system's slot, the
// plating (cell 5) in the skeleton's, the scanner (cell 6) not installed
static void SetAdventure(Model& m)
{
	m = Adventure();
}
static void SetStocked(Model& m)
{
	m = Stocked();
}
static void Implanted(Model& md, int doctor)
{
	SetAdventure(md);
	Catalog(md, {{SANDY, "Fine Sandevistan"}, {SCANNER, "Scanner"}, {PLATING, "Subdermal Plating"}});
	{
		Msg k;
		k.Byte(MS_KINDS).Byte(3).Short(SANDY).Byte(3).Str("Sandevistan").Short(SCANNER).Byte(0).Str("Scanner").Short(PLATING).Byte(0).Str("Plating");
		md.OnMs(k.data(), k.size(), 1.0f);
	}
	Slots(md, 4, {{SANDY, 1}, {PLATING, 1}, {SCANNER, 1}});
	{
		Msg m;
		m.Byte(MS_MARKS).Short(4).Byte(3).Byte(MARK_INSTALLED).Byte(MARK_INSTALLED).Byte(0);
		md.OnMs(m.data(), m.size(), 1.0f);
	}
	Msg i = ImplantsMsg(doctor, 11, 6, {{4, SANDY}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {5, PLATING}});
	md.OnMs(i.data(), i.size(), 1.0f);
	md.open = true;
}

static void TestMsImplantsWire()
{
	// a roleplay map's window, and an adventure's before IMPLANTS: no column, the layout as it always was
	{
		PM rp_p(new Model); Model& rp = *rp_p; SetStocked(rp);
		CHECK(!rp.ms.imp.told && rp.SlotOfCell(0) == -1);
		const InvLayout a = BuildLayout(rp, 1920, 1080, 19, 0);
		CHECK(!a.bodyOn && a.body.w == 0 && a.grid.x == a.win.x + a.m.pad);
		PM adv_p(new Model); Model& adv = *adv_p; SetAdventure(adv);
		const InvLayout b = BuildLayout(adv, 1920, 1080, 19, 0);
		CHECK(!b.bodyOn && b.grid.x == b.win.x + b.m.pad);
	}
	PM md_p(new Model); Model& md = *md_p; Implanted(md, 0);
	CHECK(md.msgsBad == 0 && md.ms.imp.told && !md.ms.imp.doctor);
	CHECK(md.ms.imp.capacity == 11 && md.ms.imp.used == 6);
	CHECK(md.ms.imp.cell[0] == 4 && md.ms.imp.item[0] == SANDY && md.ms.imp.cell[6] == 5 && md.ms.imp.item[6] == PLATING);
	for (int k = 1; k < 6; k++)
		CHECK(md.ms.imp.cell[k] == -1 && md.ms.imp.item[k] == 0);
	CHECK(md.SlotOfCell(4) == 0 && md.SlotOfCell(5) == 6 && md.SlotOfCell(6) == -1 && md.SlotOfCell(-1) == -1);
	// the installed mark is kept beside the others
	CHECK(md.cells[4].marks == MARK_INSTALLED && md.cells[5].marks == MARK_INSTALLED && md.cells[6].marks == 0);
	{
		Msg m;
		m.Byte(MS_MARKS).Short(4).Byte(1).Byte(MARK_INSTALLED | MARK_WIELDED | 64);
		PM t_p(new Model(md)); Model& t = *t_p;
		t.OnMs(m.data(), m.size(), 1.0f);
		CHECK(t.cells[4].marks == (MARK_INSTALLED | MARK_WIELDED));
	}
	// the doctor's window opens: install mode
	{
		Msg d = ImplantsMsg(1, 11, 6, {{4, SANDY}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {5, PLATING}});
		md.OnMs(d.data(), d.size(), 2.0f);
		CHECK(md.ms.imp.doctor && md.msgsBad == 0);
	}
	// a cell past those the window holds, or an item in no cell (-1), fills nothing; a real cell with item 0 (Apollo RP's own window in
	// use) is filled, and the cell's kind says what it is
	{
		Msg d = ImplantsMsg(1, 11, 6, {{MAX_CELLS, SANDY}, {-1, SCANNER}, {6, 0}, {-5, PLATING}});
		PM t_p(new Model(md)); Model& t = *t_p;
		t.OnMs(d.data(), d.size(), 2.0f);
		CHECK(t.ms.imp.told && t.msgsBad == md.msgsBad);
		for (int k = 0; k < IMP_SLOTS; k++)
			if (k != 2)
				CHECK(t.ms.imp.cell[k] == -1 && t.ms.imp.item[k] == 0 && !t.SlotFilled(k) && t.SlotKind(k) == 0);
		CHECK(t.ms.imp.cell[2] == 6 && t.ms.imp.item[2] == 0 && t.SlotFilled(2) && t.SlotKind(2) == SCANNER && t.SlotOfCell(6) == 2);
		CHECK(t.SlotOfCell(4) == -1);
		// it is shown, dragged out and removed like any other
		const InvLayout L = BuildLayout(t, 1920, 1080, 19, 0);
		Ui ui;
		const IRect arms = L.bodySlot[2];
		ui.MouseDown(t, L, 0, arms.x + 5, arms.y + 5, 1.0f);
		CHECK(ui.selected == 6);
		ui.MouseMove(t, L, arms.x + 30, arms.y + 20);
		CHECK(ui.dragging && ui.dragSlot == 2);
		ui.MouseUp(t, L, 0, L.CellRect(10).x + 5, L.CellRect(10).y + 5, 1.1f);
		auto out = Drain(ui);
		CHECK(out.size() == 1 && out[0] == "ms_implant remove 2");
		MsCanvas cv(1920, 1080);
		InvPainter p(cv, t, ui, 6.0f);
		p.DrawAll();
		int scanners = 0;
		for (const std::string& x : cv.texts)
			if (x == "Scanner")
				scanners++;
		CHECK(scanners >= 2); // its tile in the grid and its row in the column
	}
	// cut short: refused, nothing changed
	{
		Msg d = ImplantsMsg(0, 3, 1, {});
		for (int cut = 1; cut < d.size(); cut++)
		{
			PM t_p(new Model(md)); Model& t = *t_p;
			const int bad = t.msgsBad;
			t.OnMs(d.data(), cut, 3.0f);
			CHECK(t.msgsBad == bad + 1 && t.ms.imp.doctor && t.ms.imp.capacity == 11 && t.ms.imp.item[0] == SANDY);
		}
	}
	// a new map forgets them
	md.Clear();
	CHECK(!md.ms.imp.told && !md.ms.imp.doctor && md.ms.imp.cell[0] == -1 && md.SlotOfCell(4) == -1);
}

static void TestMsImplantsLayout()
{
	const int screens[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1366, 768}, {1600, 900}, {1920, 1080}, {2560, 1440}};
	for (const auto& sc : screens)
	{
		const int sw = sc[0], sh = sc[1];
		PM md_p(new Model); Model& md = *md_p; Implanted(md, 1);
		const InvLayout L = BuildLayout(md, sw, sh, sh >= 700 ? 19 : 14, 0);
		CHECK(L.bodyOn && L.body.w > 0);
		// on the screen, inside the window, left of the grid and never over it or the panel of the selected item
		CHECK(L.win.x >= 0 && L.win.R() <= sw && L.win.y >= 0 && L.win.B() <= sh);
		CHECK(L.body.x >= L.win.x && L.body.R() < L.grid.x && L.body.y >= L.win.y + L.m.titleH && L.body.B() <= L.status.y);
		CHECK(L.info.w == 0 || L.info.x >= L.grid.R());
		// the figure and the seven rows inside it, the rows apart and top to bottom as on a body: head, eyes, nerves, heart, arms, hips, legs
		CHECK(L.bodyFig.x >= L.body.x && L.bodyFig.R() < L.bodySlot[0].x && L.bodyFig.B() <= L.bodyCap.y);
		for (int k = 0; k < IMP_SLOTS; k++)
		{
			const IRect& r = L.bodySlot[k];
			CHECK(r.w > 40 && r.h >= L.m.ch && r.x >= L.body.x && r.R() <= L.body.R() && r.y > L.body.y && r.B() <= L.bodyCap.y);
			for (int j = k + 1; j < IMP_SLOTS; j++)
				CHECK(r.B() <= L.bodySlot[j].y || L.bodySlot[j].B() <= r.y);
		}
		for (int row = 0; row + 1 < IMP_SLOTS; row++)
			CHECK(L.bodySlot[BodyRowSlot(row)].y < L.bodySlot[BodyRowSlot(row + 1)].y);
		CHECK(L.bodyCap.B() <= L.bodyNote.y && L.bodyNote.B() <= L.body.B());
		// each row is found at its middle
		for (int k = 0; k < IMP_SLOTS; k++)
			CHECK(L.SlotAt(L.bodySlot[k].x + L.bodySlot[k].w / 2, L.bodySlot[k].y + L.bodySlot[k].h / 2) == k);
		CHECK(L.SlotAt(L.grid.x + 2, L.grid.y + 2) == -1 && L.CellAt(L.body.x + 2, L.body.y + 2, md.slots) == -1);
	}
	// beside an exchange or a search the column is away, as the panel of the selected item is
	{
		PM md_p(new Model); Model& md = *md_p; Implanted(md, 1);
		md.search.open = true;
		md.search.cells = 12;
		const InvLayout L = BuildLayout(md, 1920, 1080, 19, 0);
		CHECK(!L.bodyOn && L.body.w == 0 && L.SlotAt(L.win.x + 30, L.grid.y + 30) == -1);
	}
	// rolled up: the column goes with the rest under the title bar; dragged: it goes with the window
	{
		PM md_p(new Model); Model& md = *md_p; Implanted(md, 1);
		WinOffsets off;
		off.rollable = true;
		off.rolled[0] = true;
		InvLayout L = BuildLayout(md, 1920, 1080, 19, 0, 0, &off);
		CHECK(L.body.w == 0 && L.bodySlot[0].w == 0);
		const InvLayout A = BuildLayout(md, 1920, 1080, 19, 0);
		WinOffsets mv;
		mv.dx[0] = -40;
		mv.dy[0] = 25;
		const InvLayout B = BuildLayout(md, 1920, 1080, 19, 0, 0, &mv);
		CHECK(B.body.x == A.body.x - 40 && B.body.y == A.body.y + 25 && B.bodySlot[3].y == A.bodySlot[3].y + 25 && B.grid.x - B.body.x == A.grid.x - A.body.x);
	}
}

static void TestMsImplantsClicks()
{
	// install mode: a tile dragged onto the body is installed, an installed one dragged onto the grid comes out, REMOVE in its menu
	{
		PM md_p(new Model); Model& md = *md_p; Implanted(md, 1);
		const InvLayout L = BuildLayout(md, 1920, 1080, 19, 0);
		Ui ui;
		const IRect from = L.CellRect(6); // the scanner
		ui.MouseDown(md, L, 0, from.x + 10, from.y + 10, 1.0f);
		ui.MouseMove(md, L, from.x + 30, from.y + 30);
		CHECK(ui.dragging && ui.dragCell == 6);
		ui.MouseMove(md, L, L.bodySlot[1].x + 5, L.bodySlot[1].y + 5);
		ui.MouseUp(md, L, 0, L.bodySlot[1].x + 5, L.bodySlot[1].y + 5, 1.1f);
		auto out = Drain(ui);
		CHECK(out.size() == 1 && out[0] == "ms_implant install 6");
		// onto the figure, not a row: the body takes it too
		ui.MouseDown(md, L, 0, from.x + 10, from.y + 10, 2.0f);
		ui.MouseMove(md, L, from.x + 30, from.y + 30);
		ui.MouseUp(md, L, 0, L.bodyFig.x + L.bodyFig.w / 2, L.bodyFig.y + L.bodyFig.h / 2, 2.1f);
		out = Drain(ui);
		CHECK(out.size() == 1 && out[0] == "ms_implant install 6");
		// an installed one dragged onto the body is already in: nothing
		const IRect inst = L.CellRect(4);
		ui.MouseDown(md, L, 0, inst.x + 10, inst.y + 10, 3.0f);
		ui.MouseMove(md, L, inst.x + 30, inst.y + 30);
		ui.MouseUp(md, L, 0, L.bodySlot[0].x + 5, L.bodySlot[0].y + 5, 3.1f);
		CHECK(Drain(ui).empty());
		// the operating system's implant dragged out onto the grid
		const IRect os = L.bodySlot[0];
		ui.MouseDown(md, L, 0, os.x + 5, os.y + 5, 4.0f);
		CHECK(ui.selected == 4 && ui.pressSlot == 0); // its cell selected: the panel says what it is
		ui.MouseMove(md, L, os.x + 30, os.y + 20);
		CHECK(ui.dragging && ui.dragSlot == 0);
		ui.MouseUp(md, L, 0, L.CellRect(10).x + 5, L.CellRect(10).y + 5, 4.1f);
		out = Drain(ui);
		CHECK(out.size() == 1 && out[0] == "ms_implant remove 0");
		CHECK(ui.dragSlot == -1 && ui.pressSlot == -1 && !ui.dragging);
		// dragged out to nowhere: given up, never dropped
		ui.MouseDown(md, L, 0, os.x + 5, os.y + 5, 5.0f);
		ui.MouseMove(md, L, os.x + 30, os.y + 20);
		ui.MouseUp(md, L, 0, 2, 2, 5.1f);
		CHECK(Drain(ui).empty());
		// an empty slot cannot be dragged
		const IRect legs = L.bodySlot[3];
		ui.MouseDown(md, L, 0, legs.x + 5, legs.y + 5, 6.0f);
		ui.MouseMove(md, L, legs.x + 40, legs.y + 20);
		CHECK(!ui.dragging);
		ui.MouseUp(md, L, 0, L.grid.x + 5, L.grid.y + 5, 6.1f);
		CHECK(Drain(ui).empty());
		// the right click: REMOVE
		const IRect sk = L.bodySlot[6];
		ui.MouseDown(md, L, 1, sk.x + 5, sk.y + 5, 7.0f);
		CHECK(ui.popup == POP_CONTEXT && ui.popupSlot == 6 && ui.popupCount == 1 && ui.popupItems[0] == MI_REMOVE);
		ui.MouseDown(md, L, 0, ui.popupRect.x + 10, ui.popupRect.y + 10, 7.2f);
		out = Drain(ui);
		CHECK(out.size() == 1 && out[0] == "ms_implant remove 6");
		CHECK(ui.popup == POP_NONE && ui.popupSlot == -1);
		// on an empty slot: no menu
		ui.MouseDown(md, L, 1, legs.x + 5, legs.y + 5, 8.0f);
		CHECK(ui.popup == POP_NONE);
		// a right click on a cell still opens the cell's menu, which knows nothing of slots
		ui.MouseDown(md, L, 1, from.x + 5, from.y + 5, 9.0f);
		CHECK(ui.popup == POP_CONTEXT && ui.popupSlot == -1 && ui.popupCell == 6);
	}
	// no doctor: the column says what is in it and does nothing else
	{
		PM md_p(new Model); Model& md = *md_p; Implanted(md, 0);
		const InvLayout L = BuildLayout(md, 1920, 1080, 19, 0);
		Ui ui;
		const IRect from = L.CellRect(6);
		ui.MouseDown(md, L, 0, from.x + 10, from.y + 10, 1.0f);
		ui.MouseMove(md, L, from.x + 30, from.y + 30);
		ui.MouseUp(md, L, 0, L.bodySlot[1].x + 5, L.bodySlot[1].y + 5, 1.1f);
		CHECK(Drain(ui).empty()); // not dropped either: the body is in the window
		const IRect os = L.bodySlot[0];
		ui.MouseDown(md, L, 0, os.x + 5, os.y + 5, 2.0f);
		CHECK(ui.selected == 4);
		ui.MouseMove(md, L, os.x + 30, os.y + 20);
		CHECK(!ui.dragging);
		ui.MouseUp(md, L, 0, L.grid.x + 5, L.grid.y + 5, 2.1f);
		CHECK(Drain(ui).empty());
		ui.MouseDown(md, L, 1, os.x + 5, os.y + 5, 3.0f);
		CHECK(ui.popup == POP_NONE);
		// a stale menu from install mode does nothing once the doctor is gone
		PM doc_p(new Model); Model& doc = *doc_p; Implanted(doc, 1);
		ui.MouseDown(doc, L, 1, os.x + 5, os.y + 5, 4.0f);
		CHECK(ui.popup == POP_CONTEXT && ui.popupSlot == 0);
		ui.MouseDown(md, L, 0, ui.popupRect.x + 10, ui.popupRect.y + 10, 4.2f);
		CHECK(Drain(ui).empty() && ui.popup == POP_NONE);
	}
}

static void TestMsImplantsDrawing()
{
	// install mode, the operating system's slot under the cursor
	{
		PM md_p(new Model); Model& md = *md_p; Implanted(md, 1);
		Ui ui;
		const InvLayout L = BuildLayout(md, 1920, 1080, 19, 0);
		ui.MouseMove(md, L, L.bodySlot[0].x + 5, L.bodySlot[0].y + 5);
		CHECK(ui.hoverSlot == 0);
		MsCanvas cv(1920, 1080);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.Has("IMPLANTS") && cv.Has("CAPACITY 6 / 11") && cv.Has("DRAG AN IMPLANT HERE"));
		CHECK(cv.Has("OPERATING SYSTEM") && cv.Has("SKELETON") && cv.Has("OPTICS") && cv.Has("EMPTY"));
		CHECK(cv.Has("Sandevistan") && cv.Has("Subdermal Plating"));
		CHECK(!cv.Has("A DOCTOR INSTALLS IMPLANTS"));
		// the installed tiles' marker, beside the picture: the word or its letter
		bool mark = false;
		for (const std::string& t : cv.texts)
			if (t == "I" || t == "INSTALLED")
				mark = true;
		CHECK(mark);
	}
	// no doctor, and more installed than the capacity (a cvar change): the line says who installs, the capacity in the warning's colour
	{
		PM md_p(new Model); Model& md = *md_p; Implanted(md, 0);
		Msg i = ImplantsMsg(0, 4, 6, {{4, SANDY}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {5, PLATING}});
		md.OnMs(i.data(), i.size(), 1.0f);
		Ui ui;
		MsCanvas cv(1920, 1080);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.Has("A DOCTOR INSTALLS IMPLANTS") && cv.Has("CAPACITY 6 / 4"));
		CHECK(!cv.Has("DRAG AN IMPLANT") && !cv.Has("DRAG ONE"));
	}
	// a small screen: the words that fit
	{
		PM md_p(new Model); Model& md = *md_p; Implanted(md, 0);
		Ui ui;
		MsCanvas cv(640, 480);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.Has("6 / 11") && cv.Has("NERVES") && !cv.Has("NERVOUS SYSTEM") && cv.Has("SEE A DOCTOR"));
	}
	// Apollo RP's window: none of it
	{
		PM md_p(new Model); Model& md = *md_p; SetStocked(md);
		Ui ui;
		MsCanvas cv(1920, 1080);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(!cv.Has("IMPLANTS") && !cv.Has("CAPACITY") && !cv.Has("DOCTOR"));
	}
}

static void TestMsDrawing()
{
	// Apollo RP's window: no MSInv, so nothing is drawn in a tier's colour and msscript's sheet is never looked in
	{
		Model md = Stocked();
		Ui ui;
		ui.selected = 0;
		MsCanvas cv(1920, 1080);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.exactFills == 0 && cv.exactTexts == 0 && cv.msNames.empty());
		CHECK(!cv.Has("WIELDED") && !cv.Has("WORN") && !cv.Has("GOLD") && !cv.Has("power"));
		CHECK(cv.Has("CADET") && cv.Has("CREDITS"));
	}
	// the adventure's window
	{
		Model md = Adventure();
		MsDetailOf(md, AK, 132);
		Ui ui;
		ui.selected = 1;
		MsCanvas cv(1920, 1080);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		// the title: the class, level and power in the job's place, the money as credits with H9's credit sign
		CHECK(cv.Has("Heavy, level 3, power 87"));
		CHECK(cv.Has("CREDITS \xA2 500"));
		CHECK(!cv.Has("GOLD"));
		CHECK(!cv.Has("BANK"));
		// the job (a faction rank and its title come as the job) stays in the adventure's title beside the name
		CHECK(cv.Has("Deoroot  |  Novice  |  Heavy, level 3, power 87"));
		// the Fine AK47's border and the panel's words in the tier's colour, as the tier's (never moved by the panels' colour)
		CHECK(cv.exactFills >= 5);
		bool fine = false;
		for (const std::string& w : cv.exactWords)
			if (w == "FINE")
				fine = true;
		CHECK(fine);
		CHECK(cv.Has("RATING 132") && cv.Has("+7% damage") && cv.Has("+1.2 health a second, unhurt"));
		CHECK(cv.Has("Opening Shot") && cv.Has("Bloodrush"));
		CHECK(cv.Has("+80% on the first hit")); // wrapped to the panel
		CHECK(cv.Has("A rifle of the old wars"));
		// the sword wielded: a marker, and its name without "(equipped)"
		// its tile has a picture, so the marker is the letter beside it, never over it
		bool letter = false;
		for (const std::string& t : cv.texts)
			if (t == "E")
				letter = true;
		CHECK(letter);
		CHECK(!cv.Has("(equipped)"));
		// the rolled AK47 has its whole name, its tier's word too, on the tile (which has the lines for it here) and in the panel, which says what the word is
		int wholeAk = 0;
		for (const std::string& t : cv.texts)
			if (t == "Fine AK47")
				wholeAk++;
		CHECK(wholeAk >= 2);
		CHECK(cv.Has("QUALITY:"));
		// the pictures: H9's sheet has none of these, so msscript's is looked in by the names MSInv gave
		// at the size the tile holds: on a large screen a picture larger than H9's 32 pixels
		CHECK(cv.HasFrame(MS_FRAME0 + 3) || cv.HasFrame(MS_FRAME0 + 4));
		CHECK(cv.HasFrame(MS_FRAME0 + 9) || cv.HasFrame(MS_FRAME0 + 10));
		CHECK(!cv.HasFrame(MS_FRAME0 + 5) && !cv.HasFrame(MS_FRAME0 + 11));
		bool akByPicture = false;
		for (const std::string& n : cv.msNames)
			if (n == "AK47")
				akByPicture = true;
		CHECK(akByPicture);
	}
	// a sheet with the small frames only, and a small screen: the picture that fits, never one larger than the tile
	{
		Model md = Adventure();
		Ui ui;
		MsCanvas cv(1920, 1080);
		cv.small = true;
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.HasFrame(MS_FRAME0 + 5) && cv.HasFrame(MS_FRAME0 + 11));
		CHECK(!cv.HasFrame(MS_FRAME0 + 3) && !cv.HasFrame(MS_FRAME0 + 4));
		MsCanvas sm(640, 480);
		InvPainter q(sm, md, ui, 6.0f);
		q.DrawAll();
		CHECK(!sm.HasFrame(MS_FRAME0 + 3) && !sm.HasFrame(MS_FRAME0 + 9)); // a 640 x 480 tile holds no 64 pixel picture
	}
	// on an adventure map msscript's sheet comes first (its AK47, though H9's has one by that name), H9's for a name it has not (the Lockpick)
	{
		Model md = Adventure();
		Catalog(md, {{9, "Lockpick"}});
		Slots(md, 4, {{9, 1}});
		Ui ui;
		MsCanvas cv(1920, 1080);
		cv.h9Has = true;
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.HasFrame(89));
		CHECK(!cv.HasFrame(88));
		CHECK(cv.HasFrame(MS_FRAME0 + 3) || cv.HasFrame(MS_FRAME0 + 4));
		bool h9Ak = false;
		for (const std::string& n : cv.h9Names)
			if (n == "AK47" || n == "Fine AK47" || n == "AK47 (equipped)")
				h9Ak = true;
		CHECK(!h9Ak); // msscript's had it: H9's never asked
	}
	// Apollo RP's window with H9's sheet: H9's pictures only, msscript's never asked
	{
		Model md = Stocked();
		Ui ui;
		MsCanvas cv(1920, 1080);
		cv.h9Has = true;
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.msNames.empty());
		for (int f : cv.frames)
			CHECK(f < MS_FRAME0);
	}
	// the worn armour, the panel of an equipped plain item, and the small screens still draw it (the words that fit)
	{
		Model md = Adventure();
		Msg m;
		m.Byte(MS_MARKS).Short(0).Byte(3).Byte(1).Byte(0).Byte(2);
		md.OnMs(m.data(), m.size(), 3.0f);
		Ui ui;
		ui.selected = 0;
		const int screens[3][2] = {{1920, 1080}, {1280, 720}, {640, 480}};
		for (int s = 0; s < 3; s++)
		{
			MsCanvas cv(screens[s][0], screens[s][1]);
			InvPainter p(cv, md, ui, 6.0f);
			p.DrawAll();
			CHECK(cv.Has("WORN") || cv.Has("ARM") || cv.Has("A"));
			if (s == 0)
			{
				CHECK(cv.Has("WORN") && cv.Has("IN HAND: 1"));
			}
		}
	}
}

// CHud::VidInit calls its members by name and does not walk the list of HUD elements. A check of the source: CHud::VidInit calls H9ArpInv_VidInit, which calls the
// element's VidInit, which reads the pictures.
static void TestVidInitBridge()
{
	const char* const hudPaths[] = {"../hud.cpp", "D:/Downloads/TSM/reTS/cl_dll/hud.cpp"};
	const char* const invPaths[] = {"../h9_arpinv.cpp", "D:/Downloads/TSM/reTS/cl_dll/h9_arpinv.cpp"};
	const char* const hdrPaths[] = {"../h9_arpinv.h", "D:/Downloads/TSM/reTS/cl_dll/h9_arpinv.h"};
	const std::string hud = ReadFile(hudPaths, 2), inv = ReadFile(invPaths, 2), hdr = ReadFile(hdrPaths, 2);
	if (hud.empty() || inv.empty() || hdr.empty())
	{
		printf("SKIP the VidInit bridge: the client sources are not beside the tests\n");
		return;
	}
	const size_t start = hud.find("void CHud::VidInit()");
	CHECK(start != std::string::npos);
	// the body ends at the first closing brace alone on its line, with the checkout's line ends either way (LF or CRLF)
	size_t end = start == std::string::npos ? start : hud.find("\n}\n", start);
	const size_t endCrlf = start == std::string::npos ? start : hud.find("\n}\r\n", start);
	if (endCrlf != std::string::npos && (end == std::string::npos || endCrlf < end))
		end = endCrlf;
	const std::string body = start == std::string::npos || end == std::string::npos ? std::string() : hud.substr(start, end - start);
	CHECK(body.find("H9ArpInv_VidInit();") != std::string::npos);
	CHECK(hdr.find("void H9ArpInv_VidInit();") != std::string::npos);
	const size_t def = inv.find("void H9ArpInv_VidInit()");
	CHECK(def != std::string::npos);
	CHECK(def != std::string::npos && inv.find("s_Hud.VidInit();", def) != std::string::npos);
	// the element's VidInit reads the pictures
	const size_t vid = inv.find("bool VidInit() override");
	CHECK(vid != std::string::npos);
	CHECK(vid != std::string::npos && inv.find("LoadIcons();", vid) != std::string::npos && inv.find("LoadIcons();", vid) < inv.find("InitHUDData", vid));
}

// ---- what is mounted on a gun: the CATALOG entry's flags byte, the icons down the tile's left edge, the panel's line

static void CatalogFlags(Model& md, int id, const char* name, int flags)
{
	Msg m;
	m.Byte(INV_CATALOG).Byte(1).Short(id).Short(1).Byte(flags).Str(name);
	md.OnInv(m.data(), m.size(), 1.0f);
}

static void TestAttachByte()
{
	Model md;
	Open(md, 32);
	const int GUN = 40, RIFLE = 41;
	CatalogFlags(md, GUN, "Colt M4A1", ATTACH_SILENCER | ATTACH_SCOPE);
	CatalogFlags(md, RIFLE, "AK-47", 0);
	CHECK(md.AttachOf(GUN) == 9);
	CHECK(md.AttachOf(RIFLE) == 0);
	CHECK(md.AttachOf(999) == 0);
	// bits 4 to 7 are not read
	CatalogFlags(md, RIFLE, "AK-47", 0xF0 | ATTACH_LASER);
	CHECK(md.AttachOf(RIFLE) == ATTACH_LASER);
	// the old servers' 0 still reads as nothing mounted
	Catalog(md, {{SOUP, "Soda"}});
	CHECK(md.AttachOf(SOUP) == 0);

	// a description is kept while the entry stays the same, and dropped when what is mounted changes (it says what is mounted)
	Msg d;
	d.Byte(INV_DESC).Short(GUN).Str("With silencer, scope. A carbine.");
	md.OnInv(d.data(), d.size(), 2.0f);
	CHECK(md.FindKind(GUN)->haveDesc);
	CatalogFlags(md, GUN, "Colt M4A1", ATTACH_SILENCER | ATTACH_SCOPE);
	CHECK(md.FindKind(GUN)->haveDesc);
	CatalogFlags(md, GUN, "Colt M4A1", ATTACH_SILENCER);
	CHECK(!md.FindKind(GUN)->haveDesc && md.FindKind(GUN)->desc[0] == 0);
	CHECK(md.AttachOf(GUN) == ATTACH_SILENCER);

	// the words
	char t[64];
	CHECK(AttachText(0, t, sizeof(t)) == 0 && t[0] == 0);
	CHECK(AttachText(ATTACH_SILENCER | ATTACH_SCOPE, t, sizeof(t)) == 2);
	CHECK_STR(t, "Silencer, Scope");
	CHECK(AttachText(15, t, sizeof(t)) == 4);
	CHECK_STR(t, "Silencer, Laser sight, Flashlight, Scope");
	char small[10];
	CHECK(AttachText(15, small, sizeof(small)) == 4 && strlen(small) == sizeof(small) - 1); // cut, never past its end
}

struct AttachCanvas : CountCanvas
{
	bool sheet;
	std::vector<int> idx, xs, ys;
	int squares;
	AttachCanvas(int W, int H, int CH, bool s) : CountCanvas(W, H, CH, true), sheet(s), squares(0) {}
	// every text drawn, one after another with a space between: a line the panel wraps reads whole
	bool Says(const char* needle) const
	{
		std::string all;
		for (const std::string& t : texts)
			all += t + " ";
		return all.find(needle) != std::string::npos;
	}
	bool AttachIcon(int index, int x, int y) override
	{
		if (!sheet)
			return false;
		idx.push_back(index);
		xs.push_back(x);
		ys.push_back(y);
		return true;
	}
	void FillExact(int, int, int w, int h, int, int, int, int) override
	{
		if (w == ATTACH_PX - 4 && h == ATTACH_PX - 4)
			squares++;
	}
};

static void TestAttachWindow(int w, int h, bool sheet);
static void TestAttachPlain();
static void TestAttachRolled();

static void TestAttachLayout()
{
	// the spots: down the left edge under the marker, a second column when one does not hold them all, none past the tile's bottom margin
	struct Case
	{
		int tile, ch;
		bool held, marked;
		int fit; // of the four
	};
	const Case cases[] = {
		{96, 19, false, true, 4},  // the owner's screen, a wielded gun
		{96, 19, false, false, 4},
		{96, 19, true, false, 4},  // held by an exchange: under the HELD word
		{80, 19, false, true, 4},
		{48, 19, false, true, 2},  // a small screen: one row of two
		{48, 19, false, false, 4},
		{48, 19, true, false, 2},
	};
	for (const Case& c : cases)
	{
		const IRect tile(100, 200, c.tile, c.tile);
		int xs[ATTACH_KINDS], ys[ATTACH_KINDS];
		const int top = MarkBottom(tile, c.ch, c.held, c.marked);
		const int n = AttachSpots(tile, top, ATTACH_KINDS, xs, ys);
		CHECK(n == c.fit);
		for (int i = 0; i < n; i++)
		{
			CHECK(xs[i] >= tile.x + 3 && xs[i] + ATTACH_PX <= tile.x + 3 + 2 * ATTACH_PX + 1); // the left edge, two columns at most
			CHECK(ys[i] >= top && ys[i] + ATTACH_PX <= tile.B() - 3);
			if (c.marked)
				CHECK(ys[i] >= tile.y + 2 + c.ch + 2); // under the WIELDED box
			if (c.held)
				CHECK(ys[i] >= tile.y + 4 + c.ch); // under the HELD word
			for (int j = 0; j < i; j++)
				CHECK(xs[i] != xs[j] || ys[i] >= ys[j] + ATTACH_PX); // never over another
		}
	}
	// fewer asked for than fit: as many as asked
	{
		const IRect tile(0, 0, 96, 96);
		int xs[ATTACH_KINDS], ys[ATTACH_KINDS];
		CHECK(AttachSpots(tile, MarkBottom(tile, 19, false, true), 2, xs, ys) == 2);
		CHECK(AttachSpots(tile, MarkBottom(tile, 19, false, true), 0, xs, ys) == 0);
	}

	const int screens[3][2] = {{1920, 1080}, {1280, 720}, {800, 600}};
	for (int s = 0; s < 3; s++)
		for (int sheet = 0; sheet < 2; sheet++)
			TestAttachWindow(screens[s][0], screens[s][1], sheet != 0);
	TestAttachPlain();
	TestAttachRolled();
}

// The window: a wielded gun with a silencer and a scope draws those two frames on its tile, in the order of the bits, or a square of each one's colour without
// the sheet; the panel says them. (A model is large: each test of a window has one, alone in its function, so that no frame of the stack holds several.)
static void TestAttachWindow(int w, int h, bool sheet)
{
	{
		{
			Model md;
			Open(md, 32);
			const int GUN = 40;
			CatalogFlags(md, GUN, "Colt M4A1", ATTACH_SILENCER | ATTACH_SCOPE);
			Catalog(md, {{SOUP, "Soda"}});
			Slots(md, 0, {{SOUP, 6}, {GUN, 1}});
			md.cells[1].marks = MARK_WIELDED;
			Ui ui;
			ui.selected = 1;
			AttachCanvas cv(w, h, 19, sheet);
			InvPainter p(cv, md, ui, 6.0f);
			p.DrawAll();
			const IRect r = p.L.CellRect(1);
			// the tile of a small screen has room for two: the check mark and the silencer (the panel names the scope)
			const size_t want = r.w < 64 ? 2 : 3;
			if (sheet)
			{
				CHECK(cv.idx.size() == want && cv.squares == 0);
				if (cv.idx.size() == want)
				{
					CHECK(cv.idx[0] == EQUIP_ICON && cv.idx[1] == 0 && (want < 3 || cv.idx[2] == 3)); // it is wielded: the check mark first
					for (size_t i = 0; i < cv.idx.size(); i++)
						CHECK(r.Has(cv.xs[i], cv.ys[i]) && r.Has(cv.xs[i] + ATTACH_PX - 1, cv.ys[i] + ATTACH_PX - 1) && cv.xs[i] <= r.x + 3 + ATTACH_PX + 1);
				}
			}
			else
			{
				CHECK(cv.idx.empty() && cv.squares == (int)want); // no sheet: a square of each one's colour
			}
			// the label too where the panel has the room for it: a small screen's panel has the names alone
			if (!p.L.Compact())
				CHECK(cv.Says("Silencer, Scope") && (w < 1280 || cv.Says("ATTACHMENTS: Silencer, Scope")));
			CHECK(!cv.Has("ATTACHMENTS: Laser"));
		}
	}
}

// any other item has no icon and no such line
static void TestAttachPlain()
{
	{
		Model md = Stocked();
		Ui ui;
		ui.selected = 0;
		AttachCanvas cv(1920, 1080, 19, true);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.idx.empty() && !cv.Has("ATTACHMENTS"));
	}
}

// a rolled gun (MSInv) has the line in its panel too
static void TestAttachRolled()
{
	{
		Model md;
		Open(md, 32);
		const int GUN = 961;
		CatalogFlags(md, GUN, "Fine AK-47", ATTACH_LASER | ATTACH_FLASHLIGHT);
		Slots(md, 0, {{GUN, 1}});
		md.cells[0].marks = MARK_WIELDED;
		Ui ui;
		ui.selected = 0;
		AttachCanvas cv(1920, 1080, 19, true);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.idx.size() == 3 && cv.Says("ATTACHMENTS: Laser sight, Flashlight")); // the check mark of the wielded gun, then the two
		CHECK(cv.idx.size() == 3 && cv.idx[0] == EQUIP_ICON && cv.idx[1] == 1 && cv.idx[2] == 2);
	}
}

// sprites/h9_attach.spr as the build ships it (TSM's sprites\, else the game's folder): five frames of ATTACH_PX square, the four attachments and the check
// mark, each with a picture and a transparent edge
static void TestAttachSheet()
{
	const char* const sheets[] = {"../../../sprites/h9_attach.spr", "../../../H9XASH/ts/sprites/h9_attach.spr", "D:/Downloads/TSM/sprites/h9_attach.spr",
								  "D:/Downloads/TSM/H9XASH/ts/sprites/h9_attach.spr"};
	std::string where;
	const std::string sheet = ReadFile(sheets, 4, &where);
	if (sheet.size() < 40)
	{
		printf("SKIP the shipped attachment sheet: sprites/h9_attach.spr not found beside the tests\n");
		return;
	}
	auto Int = [&](size_t at) { return (int)((unsigned char)sheet[at] | ((unsigned char)sheet[at + 1] << 8) | ((unsigned char)sheet[at + 2] << 16) | ((unsigned char)sheet[at + 3] << 24)); };
	CHECK(sheet.compare(0, 4, "IDSP") == 0 && Int(4) == 2 && Int(12) == 3); // version 2, SPR_ALPHTEST
	CHECK(Int(28) == TILE_ICONS && Int(20) == ATTACH_PX && Int(24) == ATTACH_PX);
	const size_t ox = 810, frame = 20 + ATTACH_PX * ATTACH_PX;
	CHECK(sheet.size() == ox + TILE_ICONS * frame);
	for (int f = 0; f < TILE_ICONS && sheet.size() == ox + TILE_ICONS * frame; f++)
	{
		const size_t at = ox + f * frame;
		CHECK(Int(at) == 0 && Int(at + 12) == ATTACH_PX && Int(at + 16) == ATTACH_PX);
		int solid = 0;
		for (int i = 0; i < ATTACH_PX * ATTACH_PX; i++)
			solid += (unsigned char)sheet[at + 20 + i] != 255;
		CHECK(solid >= 20 && solid <= ATTACH_PX * ATTACH_PX - 12);
		CHECK((unsigned char)sheet[at + 20] == 255); // the corner is transparent
	}
	printf("the shipped attachment sheet (%s): %d frames\n", where.c_str(), Int(28));
}

// An item that is wielded or worn has the check mark (EQUIP_ICON) on its tile, at the top of the left edge under its WIELDED or WORN word, which stays; the
// marks are MSInv MARKS, which the adventure's window and ARP's one inventory both send. An item that is not equipped has none.
static void TestEquipOne(int w, int h, bool sheet);
static void TestEquipNone();
static void TestEquipOldSheet();
static void TestEquipIcon()
{
	const int screens[3][2] = {{1920, 1080}, {1280, 720}, {800, 600}};
	for (int s = 0; s < 3; s++)
		for (int sheet = 0; sheet < 2; sheet++)
			TestEquipOne(screens[s][0], screens[s][1], sheet != 0);
	TestEquipNone();
	TestEquipOldSheet();
}

// armour worn in cell 0, a sword wielded in cell 1, an apple in cell 2: the marks as the server sends them (MS_MARKS), not set by hand
static void TestEquipOne(int w, int h, bool sheet)
{
	{
		Model md;
		Open(md, 32);
		const int VEST = 50, BLADE = 51;
		Catalog(md, {{VEST, "Leather Vest"}, {BLADE, "Short Sword"}, {APPLE, "Apple"}});
		Slots(md, 0, {{VEST, 1}, {BLADE, 1}, {APPLE, 3}});
		Msg m;
		m.Byte(MS_MARKS).Short(0).Byte(3).Byte(MARK_WORN).Byte(MARK_WIELDED).Byte(0);
		md.OnMs(m.data(), m.size(), 1.0f);
		CHECK(md.msgsBad == 0 && md.cells[0].marks == MARK_WORN && md.cells[1].marks == MARK_WIELDED && md.cells[2].marks == 0);
		Ui ui;
		ui.selected = 2;
		AttachCanvas cv(w, h, 19, sheet);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		if (sheet)
		{
			CHECK(cv.idx.size() == 2 && cv.squares == 0);
			for (size_t i = 0; i < cv.idx.size() && i < 2; i++)
			{
				const IRect r = p.L.CellRect((int)i);
				CHECK(cv.idx[i] == EQUIP_ICON);
				CHECK(cv.xs[i] == r.x + 3 && cv.ys[i] == MarkBottom(r, 19, false, true)); // the first spot: the left edge, under the word
				CHECK(r.Has(cv.xs[i], cv.ys[i]) && r.Has(cv.xs[i] + ATTACH_PX - 1, cv.ys[i] + ATTACH_PX - 1));
			}
		}
		else
		{
			CHECK(cv.idx.empty() && cv.squares == 2); // no sheet: a square of the check mark's colour on each
		}
		// the corner's word stays: the whole word, or its letter on a tile too small for it
		auto said = [&](const char* t) {
			for (const std::string& x : cv.texts)
				if (x == t)
					return true;
			return false;
		};
		CHECK(said("WORN") || said("W"));
		CHECK(said("WIELDED") || said("E"));
	}
}

// nothing equipped: no check mark; the marks of a cell go with its item
static void TestEquipNone()
{
	{
		Model md = Stocked();
		Ui ui;
		AttachCanvas cv(1920, 1080, 19, true);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.idx.empty());
	}
	{
		// a cell emptied by SLOTS loses its marks, and an item put there later is not marked
		Model md;
		Open(md, 32);
		Catalog(md, {{SOUP, "Soda"}});
		Slots(md, 0, {{SOUP, 1}});
		Msg m;
		m.Byte(MS_MARKS).Short(0).Byte(1).Byte(MARK_WIELDED);
		md.OnMs(m.data(), m.size(), 1.0f);
		CHECK(md.cells[0].marks == MARK_WIELDED);
		Slots(md, 0, {{0, 0}});
		Slots(md, 0, {{SOUP, 1}});
		CHECK(md.cells[0].marks == 0);
		Ui ui;
		AttachCanvas cv(1920, 1080, 19, true);
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.idx.empty());
	}
}

// a sheet of four frames (the one before the check mark): the attachments are pictures, the check mark a square of its colour
struct FourFrames : AttachCanvas
{
	FourFrames() : AttachCanvas(1920, 1080, 19, true) {}
	bool AttachIcon(int index, int x, int y) override { return index < ATTACH_KINDS && AttachCanvas::AttachIcon(index, x, y); }
};
static void TestEquipOldSheet()
{
	{
		Model md;
		Open(md, 32);
		const int GUN = 40;
		CatalogFlags(md, GUN, "Colt M4A1", ATTACH_SCOPE);
		Slots(md, 0, {{GUN, 1}});
		Msg m;
		m.Byte(MS_MARKS).Short(0).Byte(1).Byte(MARK_WIELDED);
		md.OnMs(m.data(), m.size(), 1.0f);
		Ui ui;
		FourFrames cv;
		InvPainter p(cv, md, ui, 6.0f);
		p.DrawAll();
		CHECK(cv.idx.size() == 1 && cv.squares == 1);
		// the scope keeps the second spot: the check mark's square holds the first
		const IRect r = p.L.CellRect(0);
		CHECK(cv.idx.size() == 1 && cv.idx[0] == 3 && cv.ys[0] == MarkBottom(r, 19, false, true) + ATTACH_PX + 1);
	}
}

// ---- the crafting bench (H9Craft) -------------------------------------------------------------------------------------------------

static Model AtBench(int recipes = 20)
{
	Model md = Stocked();
	Msg o;
	o.Byte(CO_OPEN).Byte(0).Short(3).Byte(40).Byte(recipes).Str("Crafting Bench");
	CHECK(md.OnCraft(o.data(), o.size(), 5.0f));
	for (int i = 0; i < recipes; i += 2)
	{
		Msg r;
		r.Byte(CO_RECIPES).Byte(i).Byte(2).Short(SOUP).Byte(CR_READY).Str("Soup").Str("").Short(0).Byte(CR_MISSING | 16).Str("Dressing").Str("2 Clean Cloth");
		CHECK(!md.OnCraft(r.data(), r.size(), 5.0f));
	}
	Msg g;
	g.Byte(CO_GRID).Short(SOUP).Short(4);
	for (int i = 1; i < CRAFT_CELLS; i++)
		g.Short(0).Short(0);
	md.OnCraft(g.data(), g.size(), 5.0f);
	Msg e;
	e.Byte(CO_RESULT).Byte(1).Short(KEY).Short(1).Short(2).Short(8).Byte(90).Long(50).Byte(2).Str("Rope").Str("SOUND 40% / FINE 60%, CONDITION 85%").Str("");
	md.OnCraft(e.data(), e.size(), 5.0f);
	return md;
}

static void TestCraftWire()
{
	Model md = AtBench();
	CHECK(md.msgsBad == 0 && md.craft.open && md.craft.level == 3 && md.craft.levelPct == 40 && md.craft.nrecipes == 20);
	CHECK(!strcmp(md.craft.recipes[19].name, "Dressing") && md.craft.recipes[19].state == CR_MISSING && md.craft.recipes[19].pattern);
	CHECK(md.craft.grid[0].kind == SOUP && md.craft.grid[0].n == 4 && md.CraftUsed() == 1);
	CHECK(md.craft.match && md.craft.outKind == KEY && md.craft.times == 2 && md.craft.chance == 90 && md.craft.price == 50 && md.craft.needLevel == 2);
	CHECK(!strcmp(md.craft.effect, "SOUND 40% / FINE 60%, CONDITION 85%"));
	// the work: ten seconds, two and a half of them done
	Msg w;
	w.Byte(CO_WORK).Short(100).Short(25).Byte(2);
	md.OnCraft(w.data(), w.size(), 20.0f);
	CHECK(md.craft.workFrom > 17.4f && md.craft.workFrom < 17.6f && md.craft.workTo > 27.4f && md.craft.workTo < 27.6f && md.craft.workLeft == 2);
	Msg none;
	none.Byte(CO_WORK).Short(0).Short(0).Byte(0);
	md.OnCraft(none.data(), none.size(), 21.0f);
	CHECK(md.craft.workTo == 0.0f);
	Msg k;
	k.Byte(CO_SKILL).Short(4).Byte(0);
	md.OnCraft(k.data(), k.size(), 21.0f);
	CHECK(md.craft.level == 4 && md.craft.levelPct == 0);
	// a recipe past the ones announced is left out, and a message that ends early changes nothing
	Msg far_;
	far_.Byte(CO_RECIPES).Byte(19).Byte(2).Short(1).Byte(0).Str("A").Str("").Short(1).Byte(0).Str("B").Str("");
	md.OnCraft(far_.data(), far_.size(), 21.0f);
	CHECK(md.msgsBad == 0 && !strcmp(md.craft.recipes[19].name, "A") && md.craft.recipes[20].name[0] == 0);
	Msg cut;
	cut.Byte(CO_GRID).Short(PIZZA).Short(1);
	md.OnCraft(cut.data(), cut.size(), 21.0f);
	CHECK(md.msgsBad == 1 && md.craft.grid[0].kind == SOUP);
	Msg c;
	c.Byte(CO_CLOSE).Byte(1);
	md.OnCraft(c.data(), c.size(), 22.0f);
	CHECK(!md.craft.open && md.craft.nrecipes == 0);
	// what comes after it is of no bench
	Msg g;
	g.Byte(CO_GRID);
	for (int i = 0; i < CRAFT_CELLS; i++)
		g.Short(SOUP).Short(1);
	md.OnCraft(g.data(), g.size(), 23.0f);
	CHECK(md.CraftUsed() == 0 && md.msgsBad == 1);
}

// no two texts of the bench's window lie over each other, with the most there can be to say, on every screen, in a narrow and in a wide font
struct PlaceCanvas : CountCanvas
{
	struct At
	{
		int x, y, w;
		std::string s;
	};
	std::vector<At> at;
	int per = 8;
	PlaceCanvas(int W, int H, int CH) : CountCanvas(W, H, CH, true) {}
	int TextW(const char* s) override { return (int)strlen(s) * per; }
	void Text(int x, int y, int maxX, const char* s, int, int, int) override { at.push_back({x, y, std::min(TextW(s), std::max(0, maxX - x)), s}); }
};

static void TestCraftTextApart()
{
	const int screens[][3] = {{800, 600, 16}, {1024, 768, 16}, {1280, 720, 19}, {1920, 1080, 19}, {2560, 1440, 19}};
	const char* effects[] = {"BY MATERIALS", "SOUND 40% / FINE 60%, CONDITION 85%", "PRIZED 50% / SINGULAR 50%, CONDITION 100%, HEALTH +20", "HUNGER +30", ""};
	for (const auto& scr : screens)
		for (const char* e : effects)
			for (int per = 7; per <= 10; per++)
			{
				Model md = AtBench();
				Msg r;
				r.Byte(CO_RESULT).Byte(1).Short(KEY).Short(1).Short(2).Short(25).Byte(90).Long(250).Byte(8).Str("Rebuild: Laser Rifle").Str(e).Str("");
				md.OnCraft(r.data(), r.size(), 5.0f);
				PlaceCanvas cv(scr[0], scr[1], scr[2]);
				cv.per = per;
				Ui ui;
				InvPainter p(cv, md, ui, 5.0f);
				const InvLayout& L = p.L;
				p.DrawCraft();
				int seen = 0;
				for (size_t i = 0; i < cv.at.size(); i++)
				{
					const auto& a = cv.at[i];
					if (a.x + a.w <= L.cinfo.x || a.x >= L.cinfo.R() || a.y < L.cinfo.y || a.y >= L.cinfo.B())
						continue;
					seen++;
					for (size_t j = i + 1; j < cv.at.size(); j++)
					{
						const auto& b = cv.at[j];
						const bool over = a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + scr[2] && b.y < a.y + scr[2] && !(a.s == b.s && a.y == b.y);
						if (over)
							printf("%dx%d, %d a letter: \"%s\" over \"%s\"\n", scr[0], scr[1], per, a.s.c_str(), b.s.c_str());
						CHECK(!over);
					}
				}
				CHECK(seen >= 3);
				// nor do the words in the two title bars
				cv.at.clear();
				p.DrawInventory();
				for (size_t i = 0; i < cv.at.size(); i++)
					for (size_t j = i + 1; j < cv.at.size(); j++)
					{
						const auto &a = cv.at[i], &b = cv.at[j];
						const int top = L.win.y + L.m.titleH - 8;
						if (a.y < top && b.y < top && a.w && b.w && a.s != b.s)
							CHECK(a.x + a.w <= b.x || b.x + b.w <= a.x);
					}
			}
}

static void TestCraftClicks()
{
	const int screens[][2] = {{800, 600}, {1280, 720}, {1920, 1080}};
	for (const auto& scr : screens)
	{
		Model md = AtBench();
		Ui ui;
		auto lay = [&]() { return BuildLayout(md, scr[0], scr[1], 12, ui.scroll, ui.sScroll, &ui.win, ui.cScroll); };
		float at = 100.0f;
		auto click = [&](int x, int y) {
			const InvLayout L = lay();
			at += 5.0f;
			ui.MouseMove(md, L, x, y);
			ui.MouseDown(md, L, 0, x, y, at);
			ui.MouseUp(md, L, 0, x, y, at);
		};
		auto drag = [&](int x0, int y0, int x1, int y1) {
			const InvLayout L = lay();
			at += 5.0f;
			ui.MouseMove(md, L, x0, y0);
			ui.MouseDown(md, L, 0, x0, y0, at);
			ui.MouseMove(md, L, x1, y1);
			ui.MouseUp(md, L, 0, x1, y1, at);
		};
		auto said = [&](const char* what) {
			auto o = Drain(ui);
			const bool ok = what[0] ? o.size() == 1 && o[0] == what : o.empty();
			if (!ok)
				printf("at %dx%d: wanted \"%s\", said %d: \"%s\"\n", scr[0], scr[1], what, (int)o.size(), o.empty() ? "" : o[0].c_str());
			CHECK(ok);
		};
		InvLayout L = lay();
		CHECK(L.craft && L.cwin.w > 0 && L.Beside() == 3);
		int x, y, tx, ty;
		// the recipes: a click lays one out, the wheel and the buttons go through them
		Center(L.RecipeRect(1), x, y);
		click(x, y);
		said("h9inv c recipe 1");
		CHECK(ui.cSelected == 1);
		if (md.craft.nrecipes > L.cvisRows)
		{
			Center(L.cscrollDn, x, y);
			click(x, y);
			said("");
			CHECK(ui.cScroll == 1 && lay().cfirstRow == 1);
			ui.mx = L.clist.x + 5;
			ui.my = L.clist.y + 5;
			for (int i = 0; i < 40; i++)
				CHECK(ui.Key(md, lay(), IK_WHEEL_DOWN, 0));
			CHECK(lay().cfirstRow == md.craft.nrecipes - L.cvisRows);
			for (int i = 0; i < 40; i++)
				ui.Key(md, lay(), IK_WHEEL_UP, 0);
			CHECK(lay().cfirstRow == 0);
		}
		// a thing from the inventory onto a tile; onto the window beside the tiles: where there is room; with shift one of it
		Center(L.CellRect(1), x, y);
		Center(L.CraftRect(4), tx, ty);
		drag(x, y, tx, ty);
		said("h9inv c put 1 2 4");
		Center(L.chead, tx, ty);
		drag(x, y, tx, ty);
		said("h9inv c put 1 2 255");
		ui.shift = true;
		Center(L.CraftRect(8), tx, ty);
		drag(x, y, tx, ty);
		said("h9inv c put 1 1 8");
		ui.shift = false;
		// what is held already is not put there again
		md.cells[1].reserved = 2;
		drag(x, y, tx, ty);
		said("");
		md.cells[1].reserved = 1;
		// a double click puts it there too, and uses nothing
		{
			const InvLayout N = lay();
			ui.MouseDown(md, N, 0, x, y, at + 10.0f);
			ui.MouseUp(md, N, 0, x, y, at + 10.0f);
			ui.MouseDown(md, N, 0, x, y, at + 10.2f);
			ui.MouseUp(md, N, 0, x, y, at + 10.2f);
			said("h9inv c put 1 1 255");
			at += 20.0f;
		}
		// the tiles: a click takes back, a drag moves, a drag out takes back; an empty tile says nothing
		Center(L.CraftRect(0), x, y);
		click(x, y);
		said("h9inv c back 0 0");
		Center(L.CraftRect(5), tx, ty);
		drag(x, y, tx, ty);
		said("h9inv c move 0 5 0");
		Center(L.CellRect(9), tx, ty);
		drag(x, y, tx, ty);
		said("h9inv c back 0 0");
		CHECK(ui.dragCraft == -1 && ui.pressCraft == -1 && !ui.dragging);
		Center(L.CraftRect(3), x, y);
		click(x, y);
		said("");
		// the buttons
		Center(L.cone, x, y);
		click(x, y);
		said("h9inv c craft 1");
		Center(L.call, x, y);
		click(x, y);
		said("h9inv c craft 2");
		Center(L.cclear, x, y);
		click(x, y);
		said("h9inv c clear");
		// while it is made: the first one stops it, the others and the recipes do nothing
		md.craft.workFrom = 0.0f;
		md.craft.workTo = 10000.0f;
		Center(L.call, x, y);
		click(x, y);
		Center(L.cclear, x, y);
		click(x, y);
		Center(L.RecipeRect(0), x, y);
		click(x, y);
		said("");
		Center(L.cone, x, y);
		click(x, y);
		said("h9inv c stop");
		md.craft.workTo = 0.0f;
		// its title bar moves it and nothing else, "^" rolls it up
		drag(L.cwin.x + 30, L.cwin.y + 4, L.cwin.x + 30, L.cwin.y + 4 + (L.cwin.B() + 10 < scr[1] ? 8 : 0));
		said("");
		// ESC ends the bench and leaves the inventory; its X does the same
		CHECK(ui.Key(md, lay(), IK_ESC, 0) && ui.wantCraftClose && !ui.wantClose);
		said("h9inv c close");
		ui.wantCraftClose = false;
		Center(lay().cx, x, y);
		click(x, y);
		CHECK(ui.wantCraftClose);
		said("h9inv c close");
	}
}


// ---- the load in the title (H9Inv CARRY, op 9): read and refused, its colour, and the words on the title line after the count, inside the bar's width

static void Carry(Model& md, int flags, int load, int cap, int slow)
{
	Msg m;
	m.Byte(INV_CARRY).Byte(flags).Short(load).Short(cap).Byte(slow);
	CHECK(!md.OnInv(m.data(), m.size(), 1.0f));
}

static void TestCarryWire()
{
	Model md = Stocked();
	CHECK(!md.carry.shown);
	Carry(md, 1, 225, 500, 75);
	CHECK(md.carry.shown && md.carry.load == 225 && md.carry.cap == 500 && md.carry.slow == 75);
	CHECK(CarryLevel(md.carry) == 0);
	Carry(md, 1, 375, 500, 75); // 75 percent: yellow from there
	CHECK(CarryLevel(md.carry) == 1);
	Carry(md, 1, 374, 500, 75);
	CHECK(CarryLevel(md.carry) == 0);
	Carry(md, 1, 500, 500, 75);
	CHECK(CarryLevel(md.carry) == 2);
	Carry(md, 1, 650, 500, 75);
	CHECK(CarryLevel(md.carry) == 2);
	Carry(md, 1, 100, 500, 200); // a slow point past 100: never yellow, red at a full load
	CHECK(CarryLevel(md.carry) == 0);
	// cut short: refused, the line as it was
	const int bad = md.msgsBad;
	Msg cut;
	cut.Byte(INV_CARRY).Byte(1).Short(10);
	md.OnInv(cut.data(), cut.size(), 1.0f);
	CHECK(md.msgsBad == bad + 1 && md.carry.load == 100);
	// negative and no capacity: held in range; flags 0 hides it
	Carry(md, 1, -5, 0, 75);
	CHECK(!md.carry.shown && md.carry.load == 0);
	Carry(md, 1, 30, 500, 75);
	Carry(md, 0, 30, 500, 75);
	CHECK(!md.carry.shown);
	// a second OPEN keeps it, a CLOSE and a new window forget it
	Carry(md, 1, 30, 500, 75);
	Open(md, 32);
	CHECK(md.carry.shown);
	Msg close;
	close.Byte(INV_CLOSE);
	md.OnInv(close.data(), close.size(), 1.0f);
	CHECK(!md.carry.shown);
	Carry(md, 1, 30, 500, 75);
	md.Clear();
	CHECK(!md.carry.shown);
	char t[16];
	CarryKg(t, sizeof(t), 225);
	CHECK_STR(t, "22.5");
	CarryKg(t, sizeof(t), 500);
	CHECK_STR(t, "50");
	CarryKg(t, sizeof(t), 3);
	CHECK_STR(t, "0.3");
}

struct CarryCanvas : CountCanvas
{
	struct Put
	{
		int x;
		std::string s;
		int r, g, b;
	};
	std::vector<Put> puts;
	std::vector<IRect> bars; // the dark boxes drawn on the title line: the load's bar
	int fontW;
	void Fill(int x, int y, int w, int h, int r, int g, int b, int a) override
	{
		if (r == DARK.r && g == DARK.g && b == DARK.b && a == 200 && h <= 12)
			bars.push_back(IRect(x, y, w, h));
	}
	CarryCanvas(int W, int H, int fw) : CountCanvas(W, H, 19, false), fontW(fw) {}
	int TextW(const char* s) override { return (int)strlen(s) * fontW; }
	void Text(int x, int y, int maxX, const char* s, int r, int g, int b) override
	{
		puts.push_back({x, s, r, g, b});
		CountCanvas::Text(x, y, maxX, s, r, g, b);
	}
	const Put* Find(const char* needle) const
	{
		for (const Put& p : puts)
			if (p.s.find(needle) != std::string::npos)
				return &p;
		return nullptr;
	}
};

static void TestCarryTitle()
{
	const int screens[4][2] = {{1920, 1080}, {1280, 720}, {800, 600}, {640, 480}};
	for (int s = 0; s < 4; s++)
		for (int fw = 7; fw <= 9; fw += 2)
		{
			Model md;
			Open(md, 64, 4, "ADRIAN VOSS-KELLERMANN", "SENIOR SHIP ENGINEER", 1250000, 99999999);
			Catalog(md, {{SOUP, "Soda"}, {PIZZA, "Pizza"}});
			Slots(md, 0, {{SOUP, 6}, {PIZZA, 2}});
			Ui ui;
			// none sent: no line
			{
				CarryCanvas cv(screens[s][0], screens[s][1], fw);
				InvPainter p(cv, md, ui, 6.0f);
				p.DrawAll();
				CHECK(!cv.Has(" kg"));
			}
			Carry(md, 1, 205, 550, 75);
			CarryCanvas cv(screens[s][0], screens[s][1], fw);
			InvPainter p(cv, md, ui, 6.0f);
			p.DrawAll();
			const CarryCanvas::Put* kg = cv.Find("20.5");
			const CarryCanvas::Put* count = cv.Find("2 / 64");
			CHECK(kg != nullptr && count != nullptr);
			if (!kg || !count)
				continue;
			// on the title line, after the count, and ending before the window's buttons
			CHECK(kg->x > count->x + (int)count->s.size() * fw);
			int right = kg->x + (int)kg->s.size() * fw;
			for (const IRect& b : cv.bars)
				if (b.x >= right && b.x <= right + 8 && b.w == p.CarryBarW())
					right = b.R();
			CHECK(right <= p.ChromeX(0, p.L.xBtn) - 12);
			if (screens[s][1] >= 600)
				CHECK(right > kg->x + (int)kg->s.size() * fw); // the bar has its room from 800 x 600 up
			CHECK(kg->g == OKC.g && kg->r == OKC.r); // green under 75 percent
			if (screens[s][0] >= 1280)
				CHECK(cv.Has("Carry ") && cv.Has("20.5 / 55 kg"));
			// whatever the money's words, they do not run into the load
			const CarryCanvas::Put* money = cv.Find("CREDITS");
			if (money)
			{
				CHECK(money->x >= right + 16);
			}
			// yellow from the slow point, red at a full load
			Carry(md, 1, 420, 550, 75);
			CarryCanvas cy(screens[s][0], screens[s][1], fw);
			InvPainter py(cy, md, ui, 6.0f);
			py.DrawAll();
			const CarryCanvas::Put* y = cy.Find("42");
			CHECK(y && y->r == WARN.r && y->g == WARN.g);
			Carry(md, 1, 600, 550, 75);
			CarryCanvas cr(screens[s][0], screens[s][1], fw);
			InvPainter pr(cr, md, ui, 6.0f);
			pr.DrawAll();
			const CarryCanvas::Put* r = cr.Find("60");
			CHECK(r && r->r == BAD.r && r->g == BAD.g);
		}
	// with an exchange or a search open the window beside it is the inventory's, title and all
	Model md = Stocked();
	Carry(md, 1, 205, 550, 75);
	Msg so;
	so.Byte(SR_OPEN).Byte(0).Short(16).Str("KANE");
	md.OnSearch(so.data(), so.size(), 1.0f);
	Ui ui;
	CarryCanvas cv(1280, 720, 7);
	InvPainter p(cv, md, ui, 6.0f);
	p.DrawAll();
	CHECK(cv.Has("SEARCHING") && cv.Has("20.5"));
}

int main()
{
	TestHeaderWords();
	TestPictures();
	TestIconList();
	TestNamesFit();
	TestVidInitBridge();
	TestWire();
	TestTradeWire();
	TestLayout();
	TestClicks();
	TestSplit();
	{
		Model md = Stocked();
		Ui ui;
		TestDrag(ui, md);
	}
	TestShow();
	TestExchange();
	TestScroll();
	TestEsc();
	TestSearchWire();
	TestSearchLayout();
	TestSearchClicks();
	TestWindowDrag();
	TestSearchMoney();
	TestMsWire();
	TestMsAttach();
	TestIconStar();
	TestMsBags();
	TestMsImplantsWire();
	TestMsImplantsLayout();
	TestMsImplantsClicks();
	TestMsImplantsDrawing();
	TestMsDrawing();
	TestAttachByte();
	TestAttachLayout();
	TestAttachSheet();
	TestEquipIcon();
	TestCraftWire();
	TestCraftTextApart();
	TestCraftClicks();
	TestCarryWire();
	TestCarryTitle();
	printf("%d checks, %d failed\n", g_checks, g_fails);
	return g_fails ? 1 : 0;
}
