// The recruiters' rank window without the game: the message, what can be taken, its texts, the screens it fits, moving and sizing it.
// Build: cl /std:c++17 /EHsc tests\test_ranks.cpp; no other file is needed.

#include "rank_msgs.h"

#include <math.h>
#include <stdlib.h>

using namespace h9fac;

static int s_good = 0, s_bad = 0;
#define CHECK(x) ((x) ? (void)s_good++ : (void)(s_bad++, printf("FAILED line %d: %s\n", __LINE__, #x)))

static const char* const MSR = "the Middle Sea Republic";
static const char* const INS = "the Insurrection";

struct Flat : h9fac::Canvas
{
	int w = 1280, h = 720, minX = 99999, minY = 99999, maxX = -1, maxY = -1;
	std::string text;
	void Fill(int x, int y, int ww, int hh, const Col&, int) override { See(x, y, ww, hh); }
	void Text(int f, int x, int y, const char* s, const Col&) override
	{
		See(x, y, TextW(f, s), (int)(FONT_DEF[f].size * scale * 1.2f));
		text += s;
		text += '\n';
	}
	int TextW(int f, const char* s) override { return (int)(strlen(s) * FONT_DEF[f].size * scale * (FONT_DEF[f].bold ? 0.66f : 0.57f)); }
	int Width() override { return w; }
	int Height() override { return h; }
	void See(int x, int y, int ww, int hh)
	{
		minX = x < minX ? x : minX;
		minY = y < minY ? y : minY;
		maxX = x + ww > maxX ? x + ww : maxX;
		maxY = y + hh > maxY ? y + hh : maxY;
	}
};

static std::string Paint(RankUi& ui, const RankModel& m, float now = 11.0f, int w = 1280, int h = 720)
{
	Flat c;
	c.w = w;
	c.h = h;
	ui.Draw(c, m, now);
	const arpinv::IRect r = ui.Rect(m, w, h);
	CHECK(r.x >= 0 && r.y >= 0 && r.R() <= w && r.B() <= h);
	CHECK(c.minX >= r.x - 1 && c.minY >= r.y - 1 && c.maxX <= r.R() + 1 && c.maxY <= r.B() + 1);
	return c.text;
}
static bool Says(RankUi& ui, const RankModel& m, const char* s, float now = 11.0f) { return Paint(ui, m, now).find(s) != std::string::npos; }

static std::string Click(RankUi& ui, const RankModel& m, int act, int arg = 0)
{
	Paint(ui, m);
	for (int i = 0; i < ui.hits; i++)
		if (ui.hit[i].act == act && ui.hit[i].arg == arg)
		{
			ui.Press(m, ui.hit[i].x + ui.hit[i].w / 2, ui.hit[i].y + ui.hit[i].h / 2);
			ui.Release();
			const std::string s = ui.cmd;
			ui.cmd[0] = 0;
			return s;
		}
	return "-";
}

// The lines that have a live TAKE
static std::string Live(RankUi& ui, const RankModel& m)
{
	std::string s;
	for (int i = 0; i < RANK_LINES; i++)
	{
		char want[32];
		const std::string got = Click(ui, m, RankUi::R_TAKE, i);
		if (got == "-")
			continue;
		snprintf(want, sizeof(want), "h9rank take %d", i);
		CHECK(got == want);
		s += std::to_string(i) + " ";
	}
	return s;
}

static void TestMessage()
{
	RankModel m;
	RankMsr(m);
	CHECK(m.lines == 13 && m.list[12].line == 12 && m.list[8].ladder == 1 && m.list[7].ladder == 0 && m.list[7].need == 350 && m.list[7].pay == 3600 && !strcmp(m.ladder[1], "Medical Division") && !m.open);
	CHECK(RankState(m, RF_MEMBER, 1, 0, 0, 3, "", MSR, "Cadet") == RankModel::EV_STATE && !m.open);
	CHECK(RankState(m, RF_MEMBER | RF_OPEN, 63, 2, 2, 3, "", MSR, "Enforcer II") == RankModel::EV_OPEN && m.open && m.rep == 63 && m.Own() == 2 && m.Next() == 3 && m.strikes == 2 && m.every == 3);
	CHECK(RankState(m, RF_MEMBER, 64, 7, 0, 3, "", MSR, "Lieutenant") == RankModel::EV_STATE && m.open && m.Next() == -1); // the other ladder is no next rank
	// cut short, too many, numbers that cannot be: nothing changes
	const int bad = m.bad;
	Msg state, lines;
	state.Byte(3).Byte(7).Long(5).Byte(1).Byte(1).Byte(1).Str("side").Str("job").Str("why");
	lines.Byte(1).Byte(1).Byte(2).Byte(0).Byte(0).Long(1).Long(2).Str("a").Byte(1).Byte(0).Long(1).Long(2).Str("b");
	for (const Msg* k : {&state, &lines})
		for (size_t n = 0; n < k->b.size(); n++)
			CHECK(m.OnMessage(k->b.data(), (int)n, 1.0f) == RankModel::EV_NONE && m.rep == 64 && m.lines == 13 && !strcmp(m.ladder[0], "The Ministry"));
	CHECK(m.bad == bad + (int)(state.b.size() + lines.b.size()));
	CHECK(To(m, Msg().Byte(1).Byte(1).Byte(1).Byte(64).Byte(0).Long(1).Long(2).Str("a")) == RankModel::EV_NONE);
	CHECK(To(m, Msg().Byte(1).Byte(1).Byte(1).Byte(0).Byte(64).Long(1).Long(2).Str("a")) == RankModel::EV_NONE);
	CHECK(To(m, Msg().Byte(1).Byte(0).Byte(52)) == RankModel::EV_NONE && To(m, Msg().Byte(1).Byte(1).Byte(255)) == RankModel::EV_NONE);
	CHECK(To(m, Msg().Byte(2).Byte(64).Str("x")) == RankModel::EV_NONE && To(m, Msg().Byte(9)) == RankModel::EV_NONE && m.lines == 13);
	// another side's list takes the place of this one, its names too
	RankIns(m);
	CHECK(m.lines == 8 && m.list[0].line == 13 && !m.ladder[0][0] && !m.ladder[1][0]);
	CHECK(To(m, Msg().Byte(4).Byte(1).Str(std::string(400, 'x').c_str())) == RankModel::EV_STATE && strlen(m.note) == NOTE_LEN - 1 && m.refused);
	CHECK(To(m, Msg().Byte(5)) == RankModel::EV_CLOSE && !m.open);
	CHECK(RankState(m, RF_MEMBER | RF_OPEN, 1, 13, 0, 3, "", INS, "Recruit") == RankModel::EV_OPEN && !m.note[0]);

	// any bytes: no crash, and what is drawn stays inside
	srand(7);
	RankUi ui;
	for (int i = 0; i < 20000; i++)
	{
		unsigned char b[192];
		const int n = rand() % 192;
		for (int k = 0; k < n; k++)
			b[k] = (unsigned char)(rand() % (rand() % 3 ? 4 : 256));
		if (n)
			b[0] = (unsigned char)(1 + rand() % 6);
		m.OnMessage(b, n, 1.0f);
		if (i % 20 == 0)
		{
			ui.Open(m);
			Paint(ui, m, 2.0f);
		}
	}
}

static void TestTake()
{
	RankModel m;
	RankUi ui;
	RankMsr(m);
	RankState(m, RF_MEMBER | RF_OPEN | RF_CREDITS, 63, 2, 0, 3, "", MSR, "Enforcer II");
	ui.Open(m);
	CHECK(Live(ui, m) == "0 1 3 8 9 10 11 ");
	CHECK(Says(ui, m, "THE MIDDLE SEA REPUBLIC\n") && Says(ui, m, "THE MINISTRY\n") && Says(ui, m, "MEDICAL DIVISION\n") && Says(ui, m, "YOUR RANK\n") && Says(ui, m, "\xA2 3,600\n"));
	CHECK(Says(ui, m, "Enforcer III is open to you") && Says(ui, m, "63 / 50") && !Says(ui, m, "Innocents") && !Says(ui, m, "dismissed"));
	// the number itself is enough, one less is not
	RankState(m, RF_MEMBER, 50, 2, 0, 3, "", MSR, "Enforcer II");
	CHECK(Live(ui, m) == "0 1 3 8 9 10 11 " && Says(ui, m, "$3,600\n"));
	RankState(m, RF_MEMBER, 49, 2, 0, 3, "", MSR, "Enforcer II");
	CHECK(Live(ui, m) == "0 1 8 9 10 " && Says(ui, m, "Next rank: Enforcer III, 1 more") && Says(ui, m, "49 / 50"));
	// the highest of a ladder
	RankState(m, RF_MEMBER, 2000000000, 12, 0, 3, "", MSR, "M-Ensign");
	CHECK(Live(ui, m) == "0 1 2 3 4 5 6 7 8 9 10 11 " && Says(ui, m, "highest rank of this ladder"));
	// no member, a rank of his superiors, dismissed: none can be taken, and why
	RankState(m, 0, 500, RANK_NONE, 0, 3, "", MSR, "Unemployed");
	CHECK(Live(ui, m) == "" && Says(ui, m, "The ranks are for members. Join first.") && Says(ui, m, "Not a member") && !Says(ui, m, "Unemployed"));
	RankState(m, RF_MEMBER, 500, RANK_NONE, 0, 3, "", MSR, "Captain");
	CHECK(Live(ui, m) == "" && Says(ui, m, "given to you by your superiors") && Says(ui, m, "Captain\n"));
	// the server's reasons: whole in both windows, over two lines where one is too short
	for (const char* side : {MSR, INS})
		for (const char* why : {"You are barred from the Middle Sea Republic.", "The Middle Sea Republic removed you. It may take you back in 7 days.",
				 "The Middle Sea Republic dismissed you for killing innocents. It may take you back in 41 hours."})
		{
			side == MSR ? RankMsr(m) : RankIns(m);
			RankState(m, 0, 500, RANK_NONE, 0, 3, why, side, "Unemployed");
			std::string text = Paint(ui, m);
			for (char& c : text)
				c = c == '\n' ? ' ' : c;
			CHECK(text.find(why) != std::string::npos && Live(ui, m) == "" && !Says(ui, m, "Join first"));
		}
	RankMsr(m);
	RankState(m, RF_MEMBER, 63, 2, 0, 3, "", MSR, "Enforcer II");
	CHECK(!Says(ui, m, "take you back"));
	// what the innocents put at risk
	RankState(m, RF_MEMBER, 63, 2, 2, 3, "", MSR, "Enforcer II");
	CHECK(Says(ui, m, "Innocents killed: 2 of 3. One more costs your rank."));
	RankState(m, RF_MEMBER, 63, 2, 1, 3, "", MSR, "Enforcer II");
	CHECK(Says(ui, m, "Innocents killed: 1 of 3. 2 more cost your rank."));
	RankState(m, RF_MEMBER, 63, 8, 2, 3, "", MSR, "M-Cadet");
	CHECK(Says(ui, m, "One more costs your place: you are dismissed then."));
	RankState(m, RF_MEMBER, 63, 2, 2, 0, "", MSR, "Enforcer II");
	CHECK(!Says(ui, m, "Innocents"));
	// the server's words, for a while
	To(m, Msg().Byte(4).Byte(0).Str("You are Ensign now."), 20.0f);
	CHECK(Says(ui, m, "You are Ensign now.", 21.0f) && !Says(ui, m, "You are Ensign now.", 33.0f));
	CHECK(!ui.wantClose && Click(ui, m, RankUi::R_CLOSE).empty() && ui.wantClose);
	// the Insurrection: one ladder, the lines of the file
	RankIns(m);
	RankState(m, RF_MEMBER, 63, 16, 0, 3, "", INS, "Rebel III");
	CHECK(Live(ui, m) == "13 14 15 " && Says(ui, m, "THE INSURRECTION\nRANKS\n") && Says(ui, m, "Next rank: Partisan, 27 more") && RankUi::Wide(m) < 600);
}

// A file of 64 lines: every line is on a page, and the window comes up with the page of his rank
static void TestPages()
{
	std::vector<RankDefs> d;
	for (int i = 0; i < 64; i++)
		d.push_back({"A job with a name of 32 letters..", i == 0 || i == 20 || i >= 60 ? 0 : i, 2147483647}); // 20 in three columns, 40 in five, then four of one
	RankModel m;
	RankList(m, d.data(), 64, 0, {std::string(32, 'W').c_str()});
	RankState(m, RF_MEMBER | RF_OPEN, 1000, 63, 0, 3, "", MSR, "x");
	RankUi ui;
	ui.Open(m);
	CHECK(m.lines == 64 && ui.page == 5);
	std::string all;
	for (int p = 5; p > 0; p--)
		CHECK(Click(ui, m, RankUi::R_PAGE, p - 1).empty() && ui.page == p - 1);
	int seen = 0;
	for (int p = 0; p < 6; p++)
	{
		Paint(ui, m);
		for (int i = 0; i < ui.hits; i++)
			seen += ui.hit[i].act == RankUi::R_TAKE;
		Click(ui, m, RankUi::R_PAGE, p + 1);
	}
	CHECK(seen == 63 && ui.page == 5 && Click(ui, m, RankUi::R_PAGE, 6) == "-");
	// a shorter list while it is open
	RankIns(m);
	Paint(ui, m);
	CHECK(ui.page == 0);
}

static void Drag(RankUi& ui, const RankModel& m, int x, int y, int dx, int dy, int w, int h)
{
	Paint(ui, m, 11, w, h);
	ui.Press(m, x, y);
	for (int i = 1; i <= 8; i++)
	{
		ui.MouseMove(m, x + dx * i / 8, y + dy * i / 8);
		Paint(ui, m, 11, w, h);
	}
	ui.Release();
}

static void TestPlace()
{
	const int screens[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 1024}, {1920, 1080}, {2560, 1080}, {3840, 2160}};
	for (auto& s : screens)
		for (int kind = 0; kind < 4; kind++)
		{
			const int w = s[0], h = s[1];
			RankModel m;
			kind & 1 ? RankIns(m) : RankMsr(m);
			RankState(m, RF_MEMBER | RF_OPEN | RF_CREDITS, 1000000, kind & 1 ? 14 : 1, kind & 2 ? 2 : 0, 3, "", kind & 1 ? INS : MSR, "Enforcer I");
			To(m, Msg().Byte(4).Byte(1).Str(std::string(150, 'W').c_str()));
			RankUi ui;
			ui.Open(m);
			Paint(ui, m, 11, w, h);
			const arpinv::IRect a = ui.Rect(m, w, h);
			CHECK(!ui.placed && a.x == (w - a.w) / 2 && a.y == (h - a.h) / 2);
			// by its title bar, and never off the screen
			Drag(ui, m, a.x + a.w / 2, a.y + a.h / 24, 99999, 99999, w, h);
			arpinv::IRect b = ui.Rect(m, w, h);
			CHECK(ui.placed && b.w == a.w && b.h == a.h && b.R() == w && b.B() == h);
			Drag(ui, m, b.x + b.w / 2, b.y + b.h / 24, -99999, -99999, w, h);
			b = ui.Rect(m, w, h);
			CHECK(b.x == 0 && b.y == 0);
			// smaller by a corner: the corner across from it stays, and so does the shape
			Drag(ui, m, b.R() - 2, b.B() - 2, -b.w / 8, -b.h / 8, w, h);
			const arpinv::IRect c = ui.Rect(m, w, h);
			CHECK(c.x == 0 && c.y == 0 && c.w <= b.w && abs(c.w * b.h - c.h * b.w) < 2 * (b.w + b.h));
			// written, and read again
			char text[64];
			RankUi again;
			ui.place.Write(text, sizeof(text));
			again.place.Read(text);
			const arpinv::IRect d = again.Rect(m, w, h);
			CHECK(d.x == c.x && d.y == c.y && d.w == c.w && d.h == c.h);
			// the other side's window, of another width, has letters of the same size
			RankModel o;
			kind & 1 ? RankMsr(o) : RankIns(o);
			const arpinv::IRect e = again.Rect(o, w, h);
			CHECK(fabsf(e.w / RankUi::Wide(o) - c.w / RankUi::Wide(m)) < 0.01f);
			Paint(again, o, 11, w, h);
		}
}

int main()
{
	TestMessage();
	TestTake();
	TestPages();
	TestPlace();
	printf("%d passed, %d failed\n", s_good, s_bad);
	return s_bad ? 1 : 0;
}
