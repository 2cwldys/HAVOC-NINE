// The bank window without the game: the message, the commands, the amount, the screens it fits, moving and sizing it.
// Build: cl /std:c++17 /EHsc tests\test_bank.cpp; no other file is needed.

#include "faction_msgs.h"
#include "../h9_bank_ui.h"

using namespace h9fac;

static int s_good = 0, s_bad = 0;
#define CHECK(x) ((x) ? (void)s_good++ : (void)(s_bad++, printf("FAILED line %d: %s\n", __LINE__, #x)))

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

static std::string Paint(BankUi& ui, const BankModel& m, float now = 11.0f, int w = 1280, int h = 720)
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

static BankModel::Event To(BankModel& m, const Msg& k, float now = 10.0f) { return m.OnMessage(k.b.data(), (int)k.b.size(), now); }
static Msg State(int flags, int wallet, int account, int a = 0, int b = 0)
{
	Msg k;
	k.Byte(1).Byte(flags).Long(wallet).Long(account).Byte(a).Short(10).Byte(b).Short(100);
	return k;
}

static std::string Click(BankUi& ui, const BankModel& m, int act, int arg = 0)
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

static void Type(BankUi& ui, const char* s)
{
	while (ui.typed[0])
		ui.Back();
	for (; *s; s++)
		ui.Char(*s);
}

static void TestMessage()
{
	BankModel m;
	CHECK(To(m, State(0, 5, 6)) == BankModel::EV_STATE && !m.open);
	CHECK(To(m, State(BF_OPEN | BF_CREDITS, 1250, 48300, 1)) == BankModel::EV_OPEN && m.open && m.wallet == 1250 && m.account == 48300 && m.card[0] == 1 && m.card[1] == 0 && m.price[1] == 100);
	CHECK(To(m, State(BF_OPEN, 7, 8)) == BankModel::EV_STATE && m.open && m.wallet == 7);
	CHECK(To(m, Msg().Byte(2).Byte(0).Str("You have deposited \xA2" "250 into your bank account.")) == BankModel::EV_STATE && !strcmp(m.note, "You have deposited \xA2 250 into your bank account.") && !m.refused);
	CHECK(To(m, Msg().Byte(2).Byte(0).Str("Your balance is ¢" "-1000.")) == BankModel::EV_STATE && !strcmp(m.note, "Your balance is ¢ -1000."));
	CHECK(To(m, Msg().Byte(2).Byte(1).Str(std::string(400, '\xA2').c_str())) == BankModel::EV_STATE && strlen(m.note) < NOTE_LEN && m.refused);
	std::string signs;
	for (int i = 0; i < 200; i++)
		signs += "\xA2" "1";
	To(m, Msg().Byte(2).Byte(0).Str(signs.c_str()));
	CHECK(strlen(m.note) < NOTE_LEN);
	// cut short, or unknown: nothing changes
	const std::string whole = State(0, 1, 2).b;
	for (size_t n = 0; n < whole.size(); n++)
		CHECK(m.OnMessage(whole.data(), (int)n, 1.0f) == BankModel::EV_NONE && m.wallet == 7);
	CHECK(To(m, Msg().Byte(9)) == BankModel::EV_NONE && To(m, Msg().Byte(2).Byte(0)) == BankModel::EV_NONE && m.open);
	CHECK(To(m, Msg().Byte(3)) == BankModel::EV_CLOSE && !m.open);
	// the last visit's words are gone when it comes up again
	CHECK(To(m, State(BF_OPEN, 7, 8)) == BankModel::EV_OPEN && !m.note[0]);
}

static void TestButtons()
{
	BankModel m;
	BankUi ui;
	To(m, State(BF_OPEN | BF_CREDITS, 1250, 48300));
	ui.Reset();
	std::string t = Paint(ui, m);
	CHECK(t.find("BANK\n") == 0 && t.find("\xA2 1,250") != std::string::npos && t.find("\xA2 48,300") != std::string::npos && t.find("ATM Card") != std::string::npos && t.find("you have none") != std::string::npos);
	CHECK(t.find("FACTION") == std::string::npos && t.find("ROB") == std::string::npos);
	CHECK(Click(ui, m, BankUi::B_IN) == "-" && Click(ui, m, BankUi::B_OUT) == "-");
	CHECK(Click(ui, m, BankUi::B_IN, 1) == "h9bank in all" && Click(ui, m, BankUi::B_OUT, 1) == "h9bank out all");
	for (int i = 0; i < QUICKS; i++)
	{
		char s[16], in[32], out[32];
		snprintf(s, sizeof(s), "%d", QUICK[i]);
		snprintf(in, sizeof(in), "h9bank in %d", QUICK[i]);
		snprintf(out, sizeof(out), "h9bank out %d", QUICK[i]);
		CHECK(Click(ui, m, BankUi::B_QUICK, i).empty() && !strcmp(ui.typed, s));
		CHECK(Click(ui, m, BankUi::B_IN) == in && Click(ui, m, BankUi::B_OUT) == out && !strcmp(ui.typed, s));
	}
	Type(ui, "1250");
	CHECK(Click(ui, m, BankUi::B_IN) == "h9bank in 1250");
	Type(ui, "1251");
	CHECK(Click(ui, m, BankUi::B_IN) == "-" && Click(ui, m, BankUi::B_OUT) == "h9bank out 1251");
	Type(ui, "60000");
	CHECK(Click(ui, m, BankUi::B_IN) == "-" && Click(ui, m, BankUi::B_OUT) == "-");
	// only digits, no 0 in front, nine at most
	Type(ui, "00a-1 .05x");
	CHECK(!strcmp(ui.typed, "105"));
	Type(ui, "99999999999999");
	CHECK(!strcmp(ui.typed, "999999999") && Click(ui, m, BankUi::B_OUT) == "-");
	ui.Back();
	CHECK(!strcmp(ui.typed, "99999999"));
	Type(ui, "");
	ui.Back();
	CHECK(!ui.typed[0]);
	CHECK(Click(ui, m, BankUi::B_CARD, 0) == "h9bank buy 1" && Click(ui, m, BankUi::B_CARD, 1) == "h9bank buy 2");
	CHECK(Click(ui, m, BankUi::B_FACTION) == "-" && Click(ui, m, BankUi::B_ROB) == "-");
	To(m, State(BF_FACTION | BF_ROB, 50, 0));
	CHECK(Click(ui, m, BankUi::B_CARD, 0) == "h9bank buy 1" && Click(ui, m, BankUi::B_CARD, 1) == "-" && Click(ui, m, BankUi::B_OUT, 1) == "-");
	CHECK(Click(ui, m, BankUi::B_FACTION) == "h9bank faction" && Click(ui, m, BankUi::B_ROB) == "h9bank rob" && Paint(ui, m).find("$50") != std::string::npos);
	To(m, State(BF_ROB, 0, -5));
	CHECK(Click(ui, m, BankUi::B_ROB) == "h9bank rob" && Click(ui, m, BankUi::B_IN, 1) == "-" && Click(ui, m, BankUi::B_OUT, 1) == "-");
	// an ATM sells nothing and is not robbed
	To(m, State(BF_ATM | BF_FACTION | BF_ROB, 5000, 5000));
	t = Paint(ui, m);
	CHECK(t.find("ATM\n") == 0 && t.find("Card") == std::string::npos && Click(ui, m, BankUi::B_ROB) == "-" && Click(ui, m, BankUi::B_CARD, 0) == "-" && Click(ui, m, BankUi::B_FACTION) == "h9bank faction");
	// the storage, at both
	CHECK(Click(ui, m, BankUi::B_STORE) == "-" && BankUi::High(m) == 416.0f);
	To(m, State(BF_ATM | BF_STORE, 0, 0));
	CHECK(Click(ui, m, BankUi::B_STORE) == "h9bank store" && BankUi::High(m) == 416.0f);
	To(m, State(BF_ATM | BF_STORE | BF_FACTION, 0, 0));
	CHECK(Click(ui, m, BankUi::B_STORE) == "h9bank store" && Click(ui, m, BankUi::B_FACTION) == "h9bank faction" && BankUi::High(m) == 416.0f);
	To(m, State(BF_STORE | BF_FACTION | BF_ROB, 5000, 5000));
	CHECK(Click(ui, m, BankUi::B_STORE) == "h9bank store" && Click(ui, m, BankUi::B_FACTION) == "h9bank faction" && Click(ui, m, BankUi::B_ROB) == "h9bank rob" && BankUi::High(m) == 524.0f);
	// the server's words, for a while
	To(m, Msg().Byte(2).Byte(1).Str("No such sum."), 20.0f);
	CHECK(Paint(ui, m, 21.0f).find("No such sum.") != std::string::npos && Paint(ui, m, 33.0f).find("No such sum.") == std::string::npos);
	CHECK(!ui.wantClose && Click(ui, m, BankUi::B_CLOSE).empty() && ui.wantClose);
}

static void Drag(BankUi& ui, const BankModel& m, int x, int y, int dx, int dy, int w, int h)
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
	const int kinds[] = {0, BF_ROB, BF_FACTION | BF_ROB, BF_ATM, BF_ATM | BF_FACTION, BF_STORE, BF_STORE | BF_FACTION | BF_ROB, BF_ATM | BF_STORE | BF_FACTION};
	for (auto& s : screens)
		for (int kind : kinds)
		{
			const int w = s[0], h = s[1];
			BankModel m;
			To(m, State(BF_OPEN | BF_CREDITS | kind, 2147483647, -2147483647 - 1, 255, 255));
			To(m, Msg().Byte(2).Byte(1).Str(std::string(150, 'W').c_str()));
			BankUi ui;
			Type(ui, "999999999");
			Paint(ui, m, 11, w, h);
			const arpinv::IRect a = ui.Rect(m, w, h);
			CHECK(!ui.placed && a.x == (w - a.w) / 2 && a.y == (h - a.h) / 2);
			// by its title bar
			Drag(ui, m, a.x + a.w / 2, a.y + a.h / 24, 37, -21, w, h);
			arpinv::IRect b = ui.Rect(m, w, h);
			CHECK(ui.placed && b.w == a.w && b.h == a.h && b.x == (a.x + 37 > w - a.w ? w - a.w : a.x + 37) && b.y == (a.y - 21 < 0 ? 0 : a.y - 21));
			Drag(ui, m, b.x + b.w / 2, b.y + b.h / 24, 99999, 99999, w, h);
			b = ui.Rect(m, w, h);
			CHECK(b.R() == w && b.B() == h);
			Drag(ui, m, b.x + b.w / 2, b.y + b.h / 24, -99999, -99999, w, h);
			b = ui.Rect(m, w, h);
			CHECK(b.x == 0 && b.y == 0);
			// the middle of the window holds nothing
			ui.Press(m, b.x + 4 + b.w / 80, b.y + b.h / 2);
			CHECK(!ui.hold || ui.hold == HOLD_LEFT);
			ui.Release();
			// each edge and corner, out and in: the shape stays, and what is across from it
			for (int e = 1; e < 9; e++)
				for (int out : {1, -1})
				{
					static const int at[][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
					BankUi u;
					Type(u, "999999999");
					Paint(u, m, 11, w, h);
					const int gx = at[e][0], gy = at[e][1];
					Drag(u, m, a.x + (gx < 0 ? 1 : gx > 0 ? a.w - 2 : a.w / 2), a.y + (gy < 0 ? 1 : gy > 0 ? a.h - 2 : a.h / 2), gx * out * w / 12, gy * out * h / 12, w, h);
					const arpinv::IRect r = u.Rect(m, w, h);
					const bool grows = w > 640 || r.w > a.w;
					if (out > 0)
						CHECK(!grows || r.w >= a.w);
					else
						CHECK(r.w <= a.w);
					CHECK(r.w >= 340 && r.w * (int)BankUi::High(m) - r.h * 560 <= 1200 && r.h * 560 - r.w * (int)BankUi::High(m) <= 1200);
					if (out < 0 && r.w != a.w)
						CHECK((gx >= 0 || abs(r.R() - a.R()) <= 1) && (gx <= 0 || abs(r.x - a.x) <= 1) && (gy >= 0 || abs(r.B() - a.B()) <= 1) && (gy <= 0 || abs(r.y - a.y) <= 1));
					// kept and read again: the same window
					char text[64];
					u.place.Write(text, sizeof(text));
					BankUi v;
					v.place.Read(text);
					const arpinv::IRect k = v.Rect(m, w, h);
					CHECK(k.x == r.x && k.y == r.y && k.w == r.w && k.h == r.h);
					// and on every other screen it is whole
					for (auto& o : screens)
						Paint(v, m, 11, o[0], o[1]);
				}
		}
	// the sizes are few
	BankModel m;
	To(m, State(BF_OPEN | BF_FACTION, 1, 1));
	std::vector<int> seen;
	for (int i = 1; i < 3000; i++)
	{
		BankUi u;
		u.place.sw = 1920;
		u.place.sh = 1080;
		u.place.w = u.place.h = i;
		const int w = u.Rect(m, 1920, 1080).w;
		if (seen.empty() || seen.back() != w)
			seen.push_back(w);
	}
	CHECK(seen.size() > 8 && seen.size() < 20);
}

int main()
{
	TestMessage();
	TestButtons();
	TestPlace();
	printf("%d passed, %d failed\n", s_good, s_bad);
	return s_bad != 0;
}
