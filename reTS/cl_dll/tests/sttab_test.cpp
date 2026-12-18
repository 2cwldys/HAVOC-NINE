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
	// a click on a row chooses it; a click outside closes
	u2.Reset();
	u2.MouseDown(t, L2, 0, L2.row[1].x + 30, L2.row[1].y + 3, 1.0f);
	CHECK(u2.nout == 1 && strcmp(u2.out[0], "sttab pick 5 1") == 0);
	u2.Reset();
	u2.MouseDown(t, L2, 0, 2, 2, 1.0f);
	CHECK(u2.wantClose);

	// keys: a digit chooses, Tab steps to the next open tab (skipping the shut one, round to the first), the arrows move the hover past headings
	Model k;
	Standard(k);
	Ui u3;
	u3.Key(k, IK_DIGIT, 1, 1.0f);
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
	u3.Key(k, IK_DOWN, 0, 1.0f);
	CHECK(u3.hover == 1);
	u3.Key(k, IK_UP, 0, 1.0f);
	CHECK(u3.hover == 4); // round past the heading to the last row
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

int main()
{
	TestMessages();
	TestClicks();
	TestLayout();
	printf("%d of %d checks passed\n", g_checked - g_failed, g_checked);
	return g_failed ? 1 : 0;
}
