// Tests of the Strategy tablet's model, clicks, keys and layout (h9_sttab_model.h, h9_sttab_ui.h). They need no game:
//   cl /std:c++17 /EHsc /I.. sttab_test.cpp && sttab_test.exe      (g++ -std=c++17 -I.. sttab_test.cpp works too)
// Exit 0: every check passed. The messages are built from docs\STRATEGY.txt 15.8 only.
#include "../h9_sttab_ui.h"

#include <stdio.h>
#include <string>
#include <vector>

using namespace sttab;

static int g_failed = 0, g_checked = 0;
#define CHECK(what)                                                    \
	do                                                                 \
	{                                                                  \
		g_checked++;                                                   \
		if (!(what))                                                   \
		{                                                              \
			g_failed++;                                                \
			printf("FAILED line %d: %s\n", __LINE__, #what);           \
		}                                                              \
	} while (0)

struct Msg
{
	std::vector<unsigned char> b;
	Msg& Byte(int v)
	{
		b.push_back((unsigned char)v);
		return *this;
	}
	Msg& Str(const char* s)
	{
		for (; *s; s++)
			b.push_back((unsigned char)*s);
		b.push_back(0);
		return *this;
	}
	bool To(Model& md, float now = 1.0f) const { return md.OnMessage(b.data(), (int)b.size(), now); }
};

static Msg Open(int serial, int flags, int tabs, int active, int rows, const char* title = "STRATEGY", const char* sub = "")
{
	Msg m;
	m.Byte(OP_OPEN).Byte(serial).Byte(flags).Byte(tabs).Byte(active).Byte(rows).Str(title).Str(sub);
	return m;
}

// A window of three tabs (the third shut) and five rows: a heading, an ordinary row, a greyed row, a confirm row, and Close on 0.
static void Standard(Model& md, int serial = 5)
{
	Open(serial, W_COMMANDER, 3, 0, 5, "Strategy  //  MSR", "Commander").To(md);
	Msg t;
	t.Byte(OP_TABS).Byte(serial).Byte(0).Byte(3).Byte(T_ON).Str("Loadout").Byte(T_ON | T_ALERT).Str("Team").Byte(T_CMDR).Str("Build");
	t.To(md);
	Msg c;
	c.Byte(OP_CHIPS).Byte(serial).Byte(2).Byte(TONE_GOOD).Str("CREDITS").Str("2450").Byte(9).Str("ZONES").Str("4 of 8");
	c.To(md);
	Msg r;
	r.Byte(OP_ROWS).Byte(serial).Byte(0).Byte(5);
	r.Byte(F_HEAD).Byte(0).Byte(255).Str("Base").Str("");
	r.Byte(F_ON).Byte(1).Byte(100).Str("Barracks").Str("300");
	r.Byte(0).Byte(2).Byte(255).Str("Factory").Str("Needs a Refinery");
	r.Byte(F_ON | F_CONFIRM | F_RED).Byte(3).Byte(255).Str("Raze").Str("");
	r.Byte(F_ON).Byte(10).Byte(255).Str("Close").Str("");
	r.To(md);
	Msg tip;
	tip.Byte(OP_TIP).Byte(serial).Byte(1).Str("A spawn point.");
	tip.To(md);
}

static void TestMessages()
{
	Model md;
	Standard(md);
	CHECK(md.open && md.serial == 5 && md.Commander() && !md.TopDown());
	CHECK(md.numTabs == 3 && md.tabs[1].flags == (T_ON | T_ALERT) && !md.tabs[2].On());
	CHECK(md.numChips == 2 && md.chips[1].tone == TONE_PLAIN); // a tone it does not know is plain
	CHECK(md.numRows == 5 && md.rows[1].progress == 100 && md.rows[0].progress == -1);
	CHECK(!md.rows[0].On()); // a heading is never chosen
	CHECK(strcmp(md.rows[1].tip, "A spawn point.") == 0);
	CHECK(md.RowOfKey(10) == 4 && md.RowOfKey(7) == -1);

	// refused: a serial of 0, too short, too long, rows out of order, another serial's rows, an unknown op
	Model b;
	CHECK(!Open(0, 0, 1, 0, 1).To(b) && !b.open);
	unsigned char shortOpen[] = {OP_OPEN, 3, 0};
	CHECK(!b.OnMessage(shortOpen, sizeof(shortOpen), 1.0f));
	std::vector<unsigned char> big(MSG_MAX + 1, 'a');
	CHECK(!b.OnMessage(big.data(), (int)big.size(), 1.0f));
	Open(9, 0, 1, 0, 3).To(b);
	Msg late;
	late.Byte(OP_ROWS).Byte(9).Byte(1).Byte(1).Byte(F_ON).Byte(1).Byte(255).Str("x").Str("");
	CHECK(!late.To(b) && b.numRows == 0);
	Msg other;
	other.Byte(OP_ROWS).Byte(8).Byte(0).Byte(1).Byte(F_ON).Byte(1).Byte(255).Str("x").Str("");
	CHECK(!other.To(b));
	unsigned char unknown[] = {99, 9};
	CHECK(!b.OnMessage(unknown, sizeof(unknown), 1.0f));

	// more rows than announced, and more than the client keeps, are dropped; long strings are cut; a bad key is none
	Model c;
	Open(4, 0, 1, 0, 40).To(c);
	for (int first = 0; first < 14; first++)
	{
		Msg r;
		r.Byte(OP_ROWS).Byte(4).Byte(c.numRows).Byte(1).Byte(F_ON).Byte(first == 0 ? 77 : 1).Byte(255).Str("a label that is far too long for any row at all").Str("x");
		r.To(c);
	}
	CHECK(c.numRows == ROWS_MAX);
	CHECK((int)strlen(c.rows[0].label) == LABEL_LEN - 1 && c.rows[0].key == 0);

	// a refresh of the same window keeps an armed row; another tab does not
	Model d;
	Standard(d);
	d.armed = 3;
	d.armedUntil = 5.0f;
	Open(5, W_SAME | W_COMMANDER, 3, 0, 5).To(d);
	CHECK(d.refreshed && d.armed == 3);
	Open(5, W_SAME | W_COMMANDER, 3, 1, 5).To(d);
	CHECK(!d.refreshed && d.armed == -1 && d.active == 1);

	// a NOTE of the open window sets the status; another serial's does not; CLOSE of another serial is ignored, 0 closes whatever is up
	Msg note;
	note.Byte(OP_NOTE).Byte(5).Byte(2).Str("Barracks placed.");
	CHECK(note.To(d, 2.0f) && d.HasStatus(2.5f) && d.statusLevel == 2 && !d.HasStatus(9.0f));
	Msg cl;
	cl.Byte(OP_CLOSE).Byte(6).Byte(0);
	CHECK(!cl.To(d) && d.open);
	Msg cl0;
	cl0.Byte(OP_CLOSE).Byte(0).Byte(CLOSE_DONE);
	CHECK(cl0.To(d) && !d.open && d.lastClose == CLOSE_DONE);
}

static void TestClicks()
{
	Model md;
	Standard(md);
	Ui ui;
	// a greyed row says why and sends nothing
	ui.Choose(md, 2, 1.0f);
	CHECK(ui.nout == 0 && md.HasStatus(1.5f) && strcmp(md.status, "Needs a Refinery") == 0 && ui.sound == SND_DENY);
	// a heading does nothing
	ui.Choose(md, 0, 1.0f);
	CHECK(ui.nout == 0);
	// an ordinary row is chosen at once
	ui.Choose(md, 1, 1.0f);
	CHECK(ui.nout == 1 && strcmp(ui.out[0], "sttab pick 5 1") == 0 && ui.sound == SND_CLICK);
	// a confirm row: the first click arms it, the second within the time chooses it
	ui.Reset();
	ui.Choose(md, 3, 1.0f);
	CHECK(ui.nout == 0 && md.IsArmed(3, 1.5f) && ui.sound == SND_ARM);
	ui.Choose(md, 3, 2.0f);
	CHECK(ui.nout == 1 && strcmp(ui.out[0], "sttab pick 5 3") == 0 && md.armed == -1);
	// ... and a second click too late arms it again
	ui.Reset();
	ui.Choose(md, 3, 10.0f);
	ui.Choose(md, 3, 10.0f + CONFIRM_SECONDS + 0.1f);
	CHECK(ui.nout == 0 && md.IsArmed(3, 10.0f + CONFIRM_SECONDS + 0.2f));
	// a right click lets the armed row go, the next closes
	const Layout L = BuildLayout(md, 1280, 720, 19, 1.0f, arpctx::IRect(0, 40, 1280, 600));
	ui.Reset();
	ui.MouseDown(md, L, 1, 10, 10, 20.0f);
	CHECK(md.armed == -1 && !ui.wantClose);
	ui.MouseDown(md, L, 1, 10, 10, 20.0f);
	CHECK(ui.wantClose && strcmp(ui.out[0], "sttab close 5") == 0);

	// tabs: a click on an open tab asks for it, on the shut one or the one on show does nothing
	Model t;
	Standard(t);
	Ui u2;
	const Layout L2 = BuildLayout(t, 1280, 720, 19, 1.0f, arpctx::IRect(0, 40, 1280, 600));
	u2.MouseDown(t, L2, 0, L2.tab[1].x + 2, L2.tab[1].y + 2, 1.0f);
	CHECK(u2.nout == 1 && strcmp(u2.out[0], "sttab tab 5 1") == 0);
	u2.Reset();
	u2.MouseDown(t, L2, 0, L2.tab[2].x + 2, L2.tab[2].y + 2, 1.0f);
	CHECK(u2.nout == 0 && u2.sound == SND_DENY);
	u2.Reset();
	u2.MouseDown(t, L2, 0, L2.tab[0].x + 2, L2.tab[0].y + 2, 1.0f);
	CHECK(u2.nout == 0);
	// a click on a row picks it and sends nothing (TestPick has the rest); a click outside closes
	u2.Reset();
	u2.MouseDown(t, L2, 0, L2.row[1].x + 30, L2.row[1].y + 3, 1.0f);
	CHECK(u2.nout == 0 && t.sel == 1);
	u2.Reset();
	u2.MouseDown(t, L2, 0, 2, 2, 1.0f);
	CHECK(u2.wantClose);

	// keys: a digit picks and once more does it, Tab steps to the next open tab (skipping the shut one, round to the first), the arrows
	// move the pick past headings, Enter does it
	Model k;
	Standard(k);
	Ui u3;
	u3.Key(k, IK_DIGIT, 1, 1.0f);
	CHECK(u3.nout == 0 && k.sel == 1);
	u3.Key(k, IK_DIGIT, 1, 5.0f);
	CHECK(u3.nout == 1 && strcmp(u3.out[0], "sttab pick 5 1") == 0);
	u3.Reset();
	u3.Key(k, IK_DIGIT, 0, 1.0f);
	CHECK(u3.nout == 1 && strcmp(u3.out[0], "sttab pick 5 4") == 0);
	u3.Reset();
	CHECK(k.NextTab(1) == 1 && k.NextTab(-1) == 1);
	k.active = 1;
	CHECK(k.NextTab(1) == 0);
	k.active = 0;
	u3.Key(k, IK_TAB_NEXT, 0, 1.0f);
	CHECK(u3.nout == 1 && strcmp(u3.out[0], "sttab tab 5 1") == 0);
	u3.Reset();
	k.Deselect();
	u3.Key(k, IK_DOWN, 0, 1.0f);
	CHECK(k.sel == 1);
	u3.Key(k, IK_UP, 0, 1.0f);
	CHECK(k.sel == 4); // round past the heading to the last row
	u3.Key(k, IK_ENTER, 0, 1.0f);
	CHECK(u3.nout == 1 && strcmp(u3.out[0], "sttab pick 5 4") == 0);
	u3.Reset();
	u3.Key(k, IK_ESC, 0, 1.0f);
	CHECK(u3.wantClose);
	// a closed window takes nothing
	Model none;
	Ui u4;
	CHECK(!u4.Key(none, IK_DIGIT, 1, 1.0f) && !u4.MouseDown(none, L2, 0, 5, 5, 1.0f));
}

// A window of the vehicles tab: two designs, one the side cannot pay, one to cancel, one that opens a page, Back.
static void Orders(Model& md, int serial, int flags, bool queued)
{
	Open(serial, flags, 2, 1, queued ? 7 : 6, "Strategy  //  MSR", "Commander").To(md);
	Msg t;
	t.Byte(OP_TABS).Byte(serial).Byte(0).Byte(2).Byte(T_ON).Str("Team").Byte(T_ON | T_CMDR).Str("Vehicles");
	t.To(md);
	Msg r;
	r.Byte(OP_ROWS).Byte(serial).Byte(0).Byte(queued ? 7 : 6);
	r.Byte(F_HEAD).Byte(0).Byte(255).Str("Order").Str("");
	if (queued)
		r.Byte(F_ON | F_CONFIRM | F_RED).Byte(9).Byte(40).Str("Buggy for Kane").Str("22 s left");
	r.Byte(F_ON).Byte(1).Byte(255).Str("Buggy").Str("\xA2" "136  45 s");
	r.Byte(F_ON).Byte(2).Byte(255).Str("APC").Str("\xA2" "320 + 10 sup  60 s");
	r.Byte(0).Byte(3).Byte(255).Str("Heavy tank").Str("40 credits short");
	r.Byte(F_ON | F_MORE).Byte(4).Byte(255).Str("Every design").Str("");
	r.Byte(F_ON).Byte(10).Byte(255).Str("Back").Str("");
	r.To(md);
	if (queued)
	{
		Msg v;
		v.Byte(OP_VERBS).Byte(serial).Byte(1).Byte(1).Str("Cancel");
		CHECK(v.To(md));
	}
}

static void TestPick()
{
	const arpctx::IRect safe(0, 40, 1280, 600);
	auto text = [](Model& m, int row, float now) {
		char a[STATUS_LEN], c[12];
		ButtonText(m, row, now, a, sizeof(a), c, sizeof(c));
		return std::string(a) + (c[0] ? "|" : "") + c;
	};
	Model md;
	Orders(md, 7, 0, false);
	Ui ui;
	Layout L = BuildLayout(md, 1280, 720, 19, 1.0f, safe);
	auto at = [&](int row, int button, float now) { ui.MouseDown(md, L, button, L.row[row].x + 30, L.row[row].y + 4, now); };
	auto act = [&](float now) { ui.MouseDown(md, L, 0, L.act.x + L.act.w / 2, L.act.y + L.act.h / 2, now); };
	CHECK(L.act.w > 100 && L.act.x >= L.detail.x && L.act.B() <= L.detail.B() && L.act.R() <= L.detail.R());
	// nothing picked: the button does nothing and says so
	act(1.0f);
	CHECK(ui.nout == 0 && ui.sound == SND_DENY && md.HasStatus(1.1f));
	// one click picks and sends nothing; the mouse over another row lights it and the pick stays
	at(1, 0, 2.0f);
	CHECK(ui.nout == 0 && md.sel == 1);
	ui.MouseMove(md, L, L.row[2].x + 30, L.row[2].y + 4);
	CHECK(ui.hover == 2 && md.sel == 1);
	ui.MouseMove(md, L, L.act.x + 4, L.act.y + 4);
	CHECK(ui.hover == -1 && ui.hoverAct && md.sel == 1);
	CHECK(text(md, 1, 2.0f) == "ORDER BUGGY|136");
	CHECK(text(md, 2, 2.0f) == "ORDER APC|320");
	CHECK(text(md, 3, 2.0f) == "NOT ENOUGH CREDITS: 40 SHORT");
	// the button does it on one click, and again
	act(3.0f);
	CHECK(ui.nout == 1 && strcmp(ui.out[0], "sttab pick 7 1") == 0 && md.sel == 1);
	act(4.0f);
	CHECK(ui.nout == 2);
	// a second click long after picks only; soon after does it; a click on another row in between is no double click
	ui.Reset();
	at(1, 0, 10.0f);
	at(1, 0, 11.0f);
	CHECK(ui.nout == 0);
	at(2, 0, 11.2f);
	CHECK(ui.nout == 0 && md.sel == 2);
	at(1, 0, 11.3f);
	CHECK(ui.nout == 0 && md.sel == 1);
	at(1, 0, 11.5f);
	CHECK(ui.nout == 1 && strcmp(ui.out[0], "sttab pick 7 1") == 0);
	at(1, 0, 11.6f); // a third click is the first of a new pair
	CHECK(ui.nout == 1);
	// a row the side cannot pay can be picked to read it; neither the button nor Enter nor a double click sends anything
	ui.Reset();
	at(3, 0, 20.0f);
	CHECK(md.sel == 3);
	at(3, 0, 20.2f);
	act(21.0f);
	ui.Key(md, IK_ENTER, 0, 22.0f);
	CHECK(ui.nout == 0 && md.HasStatus(22.1f) && strcmp(md.status, "Not enough credits: 40 short") == 0);
	// a row that opens a page, and Back, act on one click and one key
	ui.Reset();
	at(4, 0, 30.0f);
	CHECK(ui.nout == 1 && strcmp(ui.out[0], "sttab pick 7 4") == 0 && md.sel == 3);
	at(5, 0, 31.0f);
	CHECK(ui.nout == 2 && strcmp(ui.out[1], "sttab pick 7 5") == 0);
	ui.Reset();
	ui.Key(md, IK_DIGIT, 4, 32.0f);
	ui.Key(md, IK_DIGIT, 0, 33.0f);
	CHECK(ui.nout == 2);
	// Enter does the row picked
	ui.Reset();
	ui.Key(md, IK_DIGIT, 1, 34.0f);
	CHECK(ui.nout == 0 && md.sel == 1);
	ui.Key(md, IK_ENTER, 0, 35.0f);
	CHECK(ui.nout == 1 && strcmp(ui.out[0], "sttab pick 7 1") == 0);
	// ordered: a row joins the list and every row moves; the pick stays on the Buggy and orders another
	ui.Reset();
	Orders(md, 8, 0, true);
	L = BuildLayout(md, 1280, 720, 19, 1.0f, safe);
	CHECK(md.sel == 2 && strcmp(md.rows[md.sel].label, "Buggy") == 0);
	act(40.0f);
	CHECK(ui.nout == 1 && strcmp(ui.out[0], "sttab pick 8 2") == 0);
	// the refresh twice a second keeps it too
	Orders(md, 8, W_SAME, true);
	CHECK(md.sel == 2);
	// the queued one: its button cancels it, and asks a second click
	ui.Reset();
	at(1, 0, 50.0f);
	CHECK(text(md, 1, 50.0f) == "CANCEL BUGGY FOR KANE" && md.sel == 1);
	act(51.0f);
	CHECK(ui.nout == 0 && md.IsArmed(1, 51.1f) && text(md, 1, 51.1f) == "CLICK AGAIN TO CONFIRM");
	act(52.0f);
	CHECK(ui.nout == 1 && strcmp(ui.out[0], "sttab pick 8 1") == 0);
	// picking another row lets the armed one go
	ui.Reset();
	act(60.0f);
	CHECK(md.IsArmed(1, 60.1f));
	at(2, 0, 60.5f);
	CHECK(!md.IsArmed(1, 60.6f) && ui.nout == 0);
	// a row gone: nothing is picked, and the button does nothing
	at(1, 0, 70.0f);
	Orders(md, 9, 0, false);
	CHECK(md.sel == -1);
	// another tab forgets the pick
	at(1, 0, 71.0f);
	CHECK(md.sel == 1);
	Open(9, 0, 2, 0, 6).To(md);
	CHECK(md.sel == -1 && !md.selLabel[0]);
	// verbs a server sends out of place do no harm
	Msg bad;
	bad.Byte(OP_VERBS).Byte(9).Byte(2).Byte(200).Str("Order").Byte(0);
	CHECK(!bad.To(md));
}

static int Width8(const char* s)
{
	return (int)strlen(s) * 8;
}
static int Width9(const char* s)
{
	return (int)strlen(s) * 9;
}

static void TestLayout()
{
	const int sizes[][2] = {{640, 480}, {800, 600}, {1280, 720}, {1920, 1080}, {3840, 2160}};
	for (const auto& sz : sizes)
	{
		Model md;
		Standard(md);
		// fill it to the most rows, every other with a gap
		Msg o = Open(6, 0, 8, 0, ROWS_MAX);
		o.To(md);
		Msg t;
		t.Byte(OP_TABS).Byte(6).Byte(0).Byte(8);
		const char* names[] = {"Loadout", "Spawn", "Team", "Build", "Vehicles", "Research", "Units", "Raze"};
		for (const char* n : names)
			t.Byte(T_ON).Str(n);
		t.To(md);
		for (int i = 0; i < ROWS_MAX; i++)
		{
			Msg r;
			r.Byte(OP_ROWS).Byte(6).Byte(i).Byte(1).Byte(F_ON | (i % 3 == 2 ? F_GAP : 0)).Byte(i + 1).Byte(255).Str("Row").Str("note");
			r.To(md);
		}
		const int sw = sz[0], sh = sz[1];
		const arpctx::IRect safe(0, sh * 40 / 480, sw, sh - sh * 40 / 480 - sh * 70 / 480);
		const int ch = sh >= 700 ? 19 : 13;
		const Layout L = BuildLayout(md, sw, sh, ch, 1.0f, safe);
		CHECK(L.panel.x >= 0 && L.panel.y >= 0 && L.panel.R() <= sw && L.panel.B() <= sh);
		for (int i = 0; i < md.numRows; i++)
			CHECK(L.row[i].y >= L.list.y && L.row[i].B() <= L.line.y + 1 && L.row[i].R() <= L.detail.x);
		for (int i = 0; i < md.numTabs; i++)
			CHECK(L.tab[i].x >= L.panel.x && L.tab[i].R() <= L.panel.R() && L.tab[i].w > 0);
		CHECK(L.list.R() == L.detail.x && L.detail.R() == L.panel.R());
	}
	// the longest help line the plugins send (95 characters, the most a tip carries) wraps into the detail pane with room above the action
	// line at every screen size: nothing of it is cut (the font's widths: 8 a character at 13 high, about 9 at 19)
	{
		const char* tip = "Pack the truck to drive it. Packed, it is no HQ: no command view, build area or income. Go on.";
		for (const auto& sz : sizes)
		{
			Model md;
			Standard(md);
			const int sw = sz[0], sh = sz[1], ch = sh >= 700 ? 19 : 13;
			const arpctx::IRect safe(0, sh * 40 / 480, sw, sh - sh * 40 / 480 - sh * 70 / 480);
			sttab::g_textW = sh >= 700 ? Width9 : Width8;
			const Layout L = BuildLayout(md, sw, sh, ch, 1.0f, safe);
			const Metrics& m = L.m;
			const int width = L.detail.w - 2 * m.pad;
			char lines[8][TIP_LEN];
			const int n = Wrap(tip, width, lines, 8, sttab::g_textW);
			// the pane: the label, the note, the bar, a gap, then the lines, then the action line at the foot
			const int top = L.detail.y + m.pad + 3 * (m.ch + m.gap / 2) + m.gap / 2;
			const int room = (L.detail.B() - m.pad - m.ch - m.gap / 2 - top) / (m.ch + 2);
			CHECK(n <= room);
			sttab::g_textW = nullptr;
		}
	}
	// the words of a help line fit the width given, and a word too long is cut
	char lines[6][TIP_LEN];
	auto eight = [](const char* s) { return (int)strlen(s) * 8; };
	const int n = Wrap("A spawn point. Click, then place the green ghost with the mouse.", 120, lines, 6, eight);
	CHECK(n >= 3);
	for (int i = 0; i < n; i++)
		CHECK(eight(lines[i]) <= 120);
	const int m = Wrap("Supercalifragilisticexpialidocious", 64, lines, 6, eight);
	CHECK(m >= 1 && eight(lines[0]) <= 64);
}

// The map tab: a window whose one tab is the map (T_MAP), its rows the zones.
static void MapWindow(Model& md, int flags, int serial = 9)
{
	Open(serial, flags, 1, 0, 2, "Strategy  //  MSR", "").To(md);
	Msg t;
	t.Byte(OP_TABS).Byte(serial).Byte(0).Byte(1).Byte(T_ON | T_MAP).Str("Map");
	t.To(md);
	Msg r;
	r.Byte(OP_ROWS).Byte(serial).Byte(0).Byte(2);
	r.Byte(F_ON).Byte(1).Byte(255).Str("A  Firebase Halcyon").Str("ours");
	r.Byte(F_ON).Byte(10).Byte(255).Str("Close").Str("");
	r.To(md);
}

// The test's map: a 10000-unit square round the origin, north up, in the box; z 64 everywhere (a found floor).
static bool TestPick(void*, int bx, int by, int bw, int bh, int mx, int my, float& wx, float& wy, float& wz, bool& haveZ)
{
	const int cx = bx + bw / 2, cy = by + bh / 2, r = (bw < bh ? bw : bh) / 2 - 6;
	if ((mx - cx) * (mx - cx) + (my - cy) * (my - cy) > r * r)
		return false;
	wx = (mx - cx) * 10000.0f / r;
	wy = (cy - my) * 10000.0f / r;
	wz = 64.0f;
	haveZ = true;
	return true;
}

static void TestMapClicks()
{
	const IRect safe(0, 0, 1280, 720);
	// a player: a click on the map pings it for his side, at once
	{
		Model md;
		MapWindow(md, 0);
		Ui ui;
		ui.mapPick = TestPick;
		const Layout L = BuildLayout(md, 1280, 720, 12, 1.0f, safe);
		CHECK(L.map && L.mapBox.w > 100 && L.mapBox.h > 100 && L.list.x <= L.mapBox.x && L.mapBox.R() <= L.list.R());
		const int cx = L.mapBox.x + L.mapBox.w / 2, cy = L.mapBox.y + L.mapBox.h / 2;
		ui.MouseMove(md, L, cx, cy);
		CHECK(ui.mapHot);
		ui.MouseDown(md, L, 0, cx, cy, 1.0f);
		CHECK(!ui.menu.open && ui.nout == 1 && strcmp(ui.out[0], "st_map_ping 0 0 64") == 0 && md.open);
		// outside the disc, in the box's corner: nothing (and the window stays)
		ui.Reset();
		ui.mapPick = TestPick;
		ui.MouseDown(md, L, 0, L.mapBox.x + 1, L.mapBox.y + 1, 1.0f);
		CHECK(ui.nout == 0 && !ui.wantClose);
		// without the engine's pick nothing is sent
		ui.Reset();
		ui.mapPick = nullptr;
		ui.MouseDown(md, L, 0, cx, cy, 1.0f);
		CHECK(ui.nout == 0);
	}
	// the commander: a click opens the mark menu at the point; an item sends its mark; the Lance when it is ready
	{
		Model md;
		MapWindow(md, W_COMMANDER | W_TOPDOWN);
		Ui ui;
		ui.mapPick = TestPick;
		ui.lance.have = true;
		ui.lance.flags = h9fx::F_RESEARCHED | h9fx::F_READY;
		const Layout L = BuildLayout(md, 1280, 720, 12, 1.0f, safe);
		const int cx = L.mapBox.x + L.mapBox.w / 2, cy = L.mapBox.y + L.mapBox.h / 2;
		ui.MouseDown(md, L, 0, cx + 20, cy, 1.0f);
		CHECK(ui.menu.open && ui.nout == 0 && ui.menu.n == 7 && ui.menu.items[4] == h9fx::MM_LANCE && ui.menu.items[5] == h9fx::MM_CAMERA);
		CHECK(ui.menu.x >= L.panel.x && ui.menu.x + ui.menu.w <= L.panel.R() && ui.menu.y + ui.menu.H() <= L.panel.B());
		auto rowY = [&](int k) { return ui.menu.y + ui.menu.headH + k * ui.menu.rowH + ui.menu.rowH / 2; };
		ui.MouseMove(md, L, ui.menu.x + 10, rowY(0));
		CHECK(ui.menu.hover == 0);
		ui.MouseDown(md, L, 0, ui.menu.x + 10, rowY(0), 1.1f);
		char want[40];
		snprintf(want, sizeof(want), "st_map_mark 1 %d 0 64", (int)floorf(20 * 10000.0f / (MinInt(L.mapBox.w, L.mapBox.h) / 2 - 6) + 0.5f));
		CHECK(!ui.menu.open && ui.nout == 1 && strcmp(ui.out[0], want) == 0);
		// the Lance: kind 9
		ui.Reset();
		ui.mapPick = TestPick;
		ui.lance.have = true;
		ui.lance.flags = h9fx::F_RESEARCHED | h9fx::F_READY;
		ui.MouseDown(md, L, 0, cx, cy, 2.0f);
		ui.MouseDown(md, L, 0, ui.menu.x + 10, rowY(4), 2.1f);
		CHECK(ui.nout == 1 && strcmp(ui.out[0], "st_map_mark 9 0 0 64") == 0);
		// the camera row moves the commander's camera and sends nothing
		ui.Reset();
		ui.mapPick = TestPick;
		ui.lance = h9fx::LanceState();
		ui.MouseDown(md, L, 0, cx, cy - 30, 3.0f);
		CHECK(ui.menu.n == 6 && ui.menu.items[4] == h9fx::MM_CAMERA); // the Lance not researched: no row
		ui.MouseDown(md, L, 0, ui.menu.x + 10, rowY(4), 3.1f);
		CHECK(ui.nout == 0 && ui.wantCamera && fabsf(ui.camX) < 1 && ui.camY > 0);
		// ESC and a right click let the menu go, not the window
		ui.Reset();
		ui.mapPick = TestPick;
		ui.MouseDown(md, L, 0, cx, cy, 4.0f);
		CHECK(ui.menu.open);
		CHECK(ui.Key(md, IK_ESC, 0, 4.1f) && !ui.menu.open && !ui.wantClose && ui.nout == 0);
		ui.MouseDown(md, L, 0, cx, cy, 4.2f);
		ui.MouseDown(md, L, 1, cx, cy, 4.3f);
		CHECK(!ui.menu.open && !ui.wantClose);
		// a click beside the menu, off the map: it goes, and the click does what it would (here: nothing, inside the panel)
		ui.MouseDown(md, L, 0, cx, cy, 5.0f);
		ui.MouseDown(md, L, 0, L.line.x + 20, L.line.y + 2, 5.1f);
		CHECK(!ui.menu.open && ui.nout == 0);
		// the Lance cooling: greyed with its time; chosen, it says why and sends nothing
		ui.Reset();
		ui.mapPick = TestPick;
		ui.lance.have = true;
		ui.lance.flags = h9fx::F_RESEARCHED;
		ui.lance.coolUntil = 64.0f;
		ui.MouseDown(md, L, 0, cx, cy, 10.0f);
		CHECK(ui.menu.items[4] == h9fx::MM_LANCE && !ui.menu.enabled[4] && strcmp(ui.menu.note[4], "0:54") == 0);
		ui.MouseDown(md, L, 0, ui.menu.x + 10, rowY(4), 10.1f);
		CHECK(ui.nout == 0 && ui.sound == SND_DENY && md.HasStatus(10.5f) && ui.menu.open);
	}
	// another tab: no map box, a click there does nothing of the map's
	{
		Model md;
		Standard(md);
		Ui ui;
		ui.mapPick = TestPick;
		const Layout L = BuildLayout(md, 1280, 720, 12, 1.0f, safe);
		CHECK(!L.map);
		CHECK(!ui.MapClick(md, L, L.list.x + 40, L.list.y + 200, 1.0f));
	}
}

int main()
{
	TestMessages();
	TestClicks();
	TestPick();
	TestLayout();
	TestMapClicks();
	printf("%d of %d checks passed\n", g_checked - g_failed, g_checked);
	return g_failed ? 1 : 0;
}
