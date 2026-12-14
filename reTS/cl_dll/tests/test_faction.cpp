// The faction window without the game: the message, what a rank may click, the commands, the keys, the lists, the screens it fits.
// Build: cl /std:c++17 /EHsc tests\test_faction.cpp; no other file is needed.

#include "faction_msgs.h"

#include <stdlib.h>

using namespace h9fac;

static int s_good = 0, s_bad = 0;
#define CHECK(x) ((x) ? (void)s_good++ : (void)(s_bad++, printf("FAILED line %d: %s\n", __LINE__, #x)))

struct Flat : h9fac::Canvas
{
	int w = 1280, h = 720, minX = 99999, minY = 99999, maxX = -1, maxY = -1, fills = 0;
	std::string text;
	void Fill(int x, int y, int ww, int hh, const Col&, int a) override
	{
		fills++;
		CHECK(a >= 0 && a <= 255);
		See(x, y, ww, hh);
	}
	void Text(int f, int x, int y, const char* s, const Col&) override
	{
		See(x, y, TextW(f, s), (int)(FONT_DEF[f].size * scale * 1.2f));
		text += s;
		text += '\n';
	}
	// as wide as Verdana, about
	int TextW(int f, const char* s) override { return (int)(strlen(s) * FONT_DEF[f].size * scale * (FONT_DEF[f].bold ? 0.66f : 0.57f)); }
	int Width() override { return w; }
	int Height() override { return h; }
	void See(int x, int y, int ww, int hh)
	{
		if (x < minX) minX = x;
		if (y < minY) minY = y;
		if (x + ww > maxX) maxX = x + ww;
		if (y + hh > maxY) maxY = y + hh;
	}
	bool Says(const char* s) const { return text.find(s) != std::string::npos; }
};

static std::string Paint(Ui& ui, const Model& m, float now = 11.0f)
{
	Flat c;
	ui.Draw(c, m, now);
	return c.text;
}

static const Hit* Find(const Ui& ui, int act, int arg = -1)
{
	for (int i = 0; i < ui.hits; i++)
		if (ui.hit[i].act == act && (arg < 0 || ui.hit[i].arg == arg))
			return &ui.hit[i];
	return nullptr;
}

// Draws, clicks the middle of the thing and gives the command that came of it; "-" when it cannot be clicked
static std::string Click(Ui& ui, const Model& m, int act, int arg = -1)
{
	Paint(ui, m);
	const Hit* h = Find(ui, act, arg);
	if (!h)
		return "-";
	ui.Press(m, h->x + h->w / 2, h->y + h->h / 2);
	ui.Release();
	const std::string s = ui.cmd;
	ui.cmd[0] = 0;
	return s;
}

static void Type(Ui& ui, const char* s)
{
	for (; *s; s++)
		ui.Char(*s);
}

static void Messages()
{
	Model m;
	CHECK(!m.In() && !m.open);
	Drawn(m, 1);
	CHECK(m.open && m.In() && !m.Leader() && m.members == 12 && m.head.ranks == 6 && m.OwnRights() == 31 && m.bad == 0);
	CHECK(!strcmp(m.head.title, "The Black Sun Traders") && m.head.bank == 184500 && m.head.here == 4 && m.head.mark == 77);
	CHECK(!strcmp(m.RankName(3), "Pilot") && !m.RankName(6)[0] && !m.RankName(-1)[0]);

	// by rank, then who is here
	Faction(m, "X", 4, 0, {{"A", 31}, {"B", 0}}, {{"b away", 1, 0}, {"b here", 1, 1}, {"a", 0, 0}}, 0, false);
	CHECK(m.members == 3 && m.member[0].who == 3 && m.member[1].who == 2 && m.member[2].who == 1);

	// nothing of a snapshot is seen before its DONE
	Msg().Byte(1).Byte(4).Byte(0).Byte(2).Byte(6).Byte(0).Short(1).Long(5).Long(5).Long(5).Long(5).Str("Half").To(m);
	CHECK(!strcmp(m.head.title, "X"));
	Msg().Byte(4).Byte(1).Byte(0).To(m);
	CHECK(!strcmp(m.head.title, "Half") && m.members == 3);

	// every cut of a good message is refused or harmless, and so is rubbish
	const std::string good = Msg().Byte(1).Byte(4).Byte(0).Byte(2).Byte(6).Byte(0).Short(1).Long(5).Long(5).Long(5).Long(5).Str("Whole").b;
	for (size_t n = 0; n < good.size(); n++)
	{
		const int bad = m.bad;
		m.OnMessage(good.data(), (int)n, 10);
		CHECK(m.bad == bad + 1);
	}
	srand(5);
	Ui ui;
	ui.own = true;
	for (int i = 0; i < 60000; i++)
	{
		char b[190];
		const int n = 1 + rand() % 189;
		for (int j = 0; j < n; j++)
			b[j] = (char)(rand() % 5 ? rand() : 0);
		b[0] = (char)(1 + rand() % 9);
		m.OnMessage(b, n, 10);
		if (i % 60 == 0)
		{
			ui.Follow(m);
			ui.tab = i / 60 % 2;
			ui.popup = i / 120 % (POP_JOIN + 1);
			Paint(ui, m);
		}
		CHECK(m.members <= MAX_MEMBERS && m.people <= MAX_PEOPLE && m.head.ranks <= MAX_RANKS && m.head.invites <= MAX_INVITES);
	}

	// more than it holds
	m.Clear();
	for (int k = 0; k < 60; k++)
	{
		Msg a;
		a.Byte(3).Byte(k == 0).Byte(5);
		for (int j = 0; j < 5; j++)
			a.Long(k * 5 + j + 1).Byte(1).Str("Somebody");
		a.To(m);
	}
	Msg().Byte(4).Byte(2).Byte(0).To(m);
	CHECK(m.members == MAX_MEMBERS);

	// control characters go, a long name is cut
	Msg().Byte(8).Str("a\x01" "b\nc").To(m);
	CHECK(!strcmp(m.note[1], "abc"));
	Msg().Byte(2).Byte(0).Byte(255).Long(-5).Str("123456789012345678901234567890").To(m);
	Msg().Byte(4).Byte(1).Byte(0).To(m);
	CHECK(strlen(m.head.rank_[0].name) == 24 && m.head.rank_[0].rights == 31 && m.head.rank_[0].pay == 0);

	char t[32];
	Money(t, 32, 184500, true);
	CHECK(!strcmp(t, "\xA2 184,500"));
	Money(t, 32, 2000000000, false);
	CHECK(!strcmp(t, "$2,000,000,000"));
	Money(t, 32, 999, false);
	CHECK(!strcmp(t, "$999"));
	Money(t, 32, (int)0x80000000, false);
	CHECK(!strcmp(t, "-$2,147,483,648"));
}

static void Members()
{
	Model m;
	Ui ui;
	ui.own = true;
	Drawn(m, 1); // a captain
	ui.Follow(m);
	CHECK(ui.sel == 1);
	CHECK(Click(ui, m, ACT_UP) == "-" && Click(ui, m, ACT_DISMISS) == "-" && Click(ui, m, ACT_LEADER) == "-"); // the leader
	Click(ui, m, ACT_ROW, 2);
	CHECK(ui.sel == 2 && Click(ui, m, ACT_DOWN) == "-" && Click(ui, m, ACT_DISMISS) == "-"); // himself
	Click(ui, m, ACT_ROW, 3);
	CHECK(Click(ui, m, ACT_UP) == "-" && Click(ui, m, ACT_DOWN) == "h9fac down 3"); // nobody is raised to one's own rank
	Click(ui, m, ACT_ROW, 4);
	CHECK(Click(ui, m, ACT_UP) == "h9fac up 4");
	CHECK(Click(ui, m, ACT_LEADER) == "-");
	CHECK(Click(ui, m, ACT_DISMISS) == "" && ui.popup == POP_DISMISS);
	CHECK(Paint(ui, m).find("Is Juno Pike dismissed") != std::string::npos);
	CHECK(Click(ui, m, ACT_ROW, 5) == "-" && Click(ui, m, ACT_END) == "-"); // only the question can be clicked
	CHECK(Click(ui, m, ACT_CANCEL) == "" && ui.popup == POP_NONE);
	Click(ui, m, ACT_DISMISS);
	CHECK(Click(ui, m, ACT_OK) == "h9fac dismiss 4" && ui.popup == POP_NONE);
	CHECK(Click(ui, m, ACT_LEAVE) == "" && Click(ui, m, ACT_OK) == "h9fac leave");
	CHECK(Find(ui, ACT_END) == nullptr);

	// the lowest rank
	ui.Wheel(m, 99);
	CHECK(ui.scroll == 2);
	Click(ui, m, ACT_ROW, 12);
	CHECK(Click(ui, m, ACT_DOWN) == "-" && Click(ui, m, ACT_UP) == "h9fac up 12");

	// a rank without rights: the picked one stays picked when the faction comes again
	ui.Reset();
	ui.own = true;
	Drawn(m, 4);
	ui.Follow(m);
	ui.sel = 11;
	ui.Follow(m);
	CHECK(ui.sel == 11 && Click(ui, m, ACT_UP) == "-" && Click(ui, m, ACT_DISMISS) == "-" && Click(ui, m, ACT_INVITE) == "-");
	Faction(m, "The Black Sun Traders", 4, 4, {{"Leader", 31}, {"Recruit", 0}}, {{"Mara Voss", 0, 1}}, 0, false);
	ui.Follow(m);
	CHECK(ui.sel == 1 && ui.scroll == 0);

	// the leader
	Drawn(m, 0);
	ui.sel = 2;
	CHECK(Click(ui, m, ACT_LEADER) == "" && Click(ui, m, ACT_OK) == "h9fac leader 2");
	CHECK(Click(ui, m, ACT_LEAVE) == "-");

	// inviting
	CHECK(Click(ui, m, ACT_INVITE) == "h9fac people" && Paint(ui, m).find("One moment") != std::string::npos);
	Msg().Byte(7).Byte(1).Byte(0).Byte(1).Short(501).Str("Ann").To(m);
	CHECK(!m.havePeople);
	Msg k;
	k.Byte(7).Byte(0).Byte(1).Byte(12);
	for (int i = 0; i < 12; i++)
		k.Short(40000 + i).Str("Bob");
	CHECK(k.To(m) == Model::EV_PEOPLE && m.people == 13);
	CHECK(Click(ui, m, ACT_PERSON, 0) == "h9fac invite 501" && ui.popup == POP_NONE);
	Click(ui, m, ACT_INVITE);
	ui.Wheel(m, 50);
	CHECK(ui.popScroll == 5 && Click(ui, m, ACT_PERSON, 12) == "h9fac invite 40011");
}

static void Ranks()
{
	Model m;
	Ui ui;
	ui.own = true;
	Drawn(m, 1);
	ui.tab = 1;
	CHECK(Click(ui, m, ACT_BOX) == "-" && Click(ui, m, ACT_RNAME) == "-" && Click(ui, m, ACT_RDEL) == "-" && Click(ui, m, ACT_RADD) == "-");
	Drawn(m, 0);
	CHECK(Click(ui, m, ACT_BOX, 0 * 8) == "-"); // the leader's own rights
	CHECK(Click(ui, m, ACT_BOX, 1 * 8 + 2) == "h9fac right 77 1 2 0");
	CHECK(Click(ui, m, ACT_BOX, 4 * 8 + 3) == "h9fac right 77 4 3 1");
	CHECK(Click(ui, m, ACT_RADD) == "-"); // six of six
	Click(ui, m, ACT_RNAME, 2);
	CHECK(ui.popup == POP_RNAME && !strcmp(ui.typed, "Quartermaster"));
	for (int i = 0; i < 20; i++)
		ui.KeyDown(m, FK_BACK);
	CHECK(!ui.typed[0] && Click(ui, m, ACT_OK) == "-"); // no name, no command
	Type(ui, " A\"; quit%\\  b&c-d'e.f12345678901234567890");
	CHECK(!strcmp(ui.typed, "A quit b&c-d'e.f1234") && strlen(ui.typed) == 20);
	// another change of the ranks meanwhile: the command carries the mark the player saw
	Faction(m, "T", 4, 0, {{"Leader", 31}, {"B", 0}, {"C", 0}}, {{"Mara Voss", 0, 1}}, 0, false, 78);
	ui.KeyDown(m, FK_ENTER);
	CHECK(!strcmp(ui.cmd, "h9fac rname 77 2 \"A quit b&c-d'e.f1234\""));
	ui.cmd[0] = 0;
	Click(ui, m, ACT_RDEL, 1);
	CHECK(ui.popup == POP_RDEL && Click(ui, m, ACT_OK) == "h9fac rdel 78 1");
	Click(ui, m, ACT_RADD);
	Type(ui, "X");
	ui.KeyDown(m, FK_ENTER);
	CHECK(!ui.cmd[0] && ui.popup == POP_RADD);
	Type(ui, "o");
	CHECK(Click(ui, m, ACT_OK) == "h9fac radd \"Xo\"");
	Faction(m, "T", 4, 0, {{"Leader", 31}, {"B", 0}}, {{"Mara Voss", 0, 1}}, 0, false, 79);
	CHECK(Click(ui, m, ACT_RDEL) == "-"); // two ranks stay

	// the pay of the chosen rank: the player's own at first
	ui.Reset();
	ui.own = true;
	ui.tab = 1;
	Drawn(m, 3);
	ui.Follow(m);
	CHECK(Paint(ui, m).find("\xA2 80 a payday") != std::string::npos && Click(ui, m, ACT_RPAY) == "-"); // a pilot sees it
	CHECK(Click(ui, m, ACT_RANK, 1) == "" && Paint(ui, m).find("\xA2 150 a payday") != std::string::npos);
	Drawn(m, 0);
	ui.Follow(m);
	CHECK(ui.rsel == 1);
	ui.KeyDown(m, FK_DOWN);
	CHECK(ui.rsel == 2 && Find(ui, ACT_RPAY) == nullptr);
	CHECK(Click(ui, m, ACT_RPAY) == "" && ui.popup == POP_RPAY && ui.popArg == 2 && !strcmp(ui.typed, "120"));
	Type(ui, "9");
	CHECK(!strcmp(ui.typed, "1209") && Click(ui, m, ACT_OK) == "-"); // more than the most
	for (int i = 0; i < 4; i++)
		ui.KeyDown(m, FK_BACK);
	CHECK(Click(ui, m, ACT_OK) == "-");
	Type(ui, "-a 0;0\"5.");
	CHECK(!strcmp(ui.typed, "0"));
	ui.KeyDown(m, FK_BACK);
	Type(ui, "500");
	Faction(m, "T", 4, 0, {{"Leader", 31}, {"B", 0}}, {{"Mara Voss", 0, 1}}, 0, false, 78);
	ui.Follow(m);
	ui.KeyDown(m, FK_ENTER);
	CHECK(!strcmp(ui.cmd, "h9fac rpay 77 2 500")); // with the mark the player saw
	ui.cmd[0] = 0;
	CHECK(Click(ui, m, ACT_RPAY) == "" && ui.popArg == 1 && !ui.typed[0]); // the rank is gone: the lowest one
	Type(ui, "12345678901");
	CHECK(!strcmp(ui.typed, "1234567"));
	ui.KeyDown(m, FK_ESC);
	ui.KeyDown(m, FK_UP);
	ui.KeyDown(m, FK_UP);
	Click(ui, m, ACT_RPAY, 0);
	Type(ui, "0");
	CHECK(Click(ui, m, ACT_OK) == "h9fac rpay 78 0 0"); // the leader's own rank
	// a server without pay: the tab as it was drawn
	Drawn(m, 0, true, 0);
	CHECK(Click(ui, m, ACT_RANK) == "-" && Click(ui, m, ACT_RPAY) == "-" && Paint(ui, m).find("pay") == std::string::npos);

	// ending it
	Drawn(m, 0);
	Click(ui, m, ACT_END);
	Type(ui, "The Black Sun Trader");
	CHECK(Click(ui, m, ACT_OK) == "-");
	ui.KeyDown(m, FK_BACK);
	Type(ui, "rs");
	CHECK(Click(ui, m, ACT_OK) == "h9fac end \"The Black Sun Traders\"");
	Click(ui, m, ACT_END);
	ui.KeyDown(m, FK_ESC);
	CHECK(ui.popup == POP_NONE && !ui.wantClose);
	ui.KeyDown(m, FK_ESC);
	CHECK(ui.wantClose);
}

// the leader's switch beside the tabs, on both of them
static void Plaques()
{
	Model m;
	Ui ui;
	ui.own = true;
	for (int tab = 0; tab < 2; tab++)
	{
		ui.Reset();
	ui.own = true;
		ui.tab = tab;
		const std::vector<RankDef> ranks = {{"Leader", 31}, {"Member", 31}};
		const std::vector<Who> people = {{"Mara Voss", 0, 1}, {"Juno Pike", 1, 1}};
		Faction(m, "T", HF_MEMBER, 0, ranks, people, 0, false);
		CHECK(Paint(ui, m).find("everybody sees it") != std::string::npos && Click(ui, m, ACT_PLAQUE) == "h9fac plaque 0");
		Faction(m, "T", HF_MEMBER | HF_HIDDEN, 0, ranks, people, 0, false);
		CHECK(Paint(ui, m).find("only members see it") != std::string::npos && Click(ui, m, ACT_PLAQUE) == "h9fac plaque 1");
		// nothing else that can be clicked lies under it
		const Hit p = *Find(ui, ACT_PLAQUE);
		for (int i = 0; i < ui.hits; i++)
			CHECK(ui.hit[i].act == ACT_PLAQUE || ui.hit[i].x >= p.x + p.w || ui.hit[i].x + ui.hit[i].w <= p.x || ui.hit[i].y >= p.y + p.h || ui.hit[i].y + ui.hit[i].h <= p.y);
		// a popup is over it
		Click(ui, m, ACT_END);
		CHECK(Click(ui, m, ACT_PLAQUE) == "-");
		ui.KeyDown(m, FK_ESC);
		// a member sees how it stands, whatever the rank may do
		Faction(m, "T", HF_MEMBER | HF_HIDDEN, 1, ranks, people, 0, false);
		CHECK(Paint(ui, m).find("only members see it") != std::string::npos && Click(ui, m, ACT_PLAQUE) == "-");
	}
	Msg().Byte(1).Byte(HF_HIDDEN).Byte(0).Byte(0).Byte(6).Byte(0).Short(0).Long(0).Long(1).Long(500).Long(1).Str("").To(m);
	Msg().Byte(4).Byte(1).Byte(1).To(m);
	ui.Reset();
	ui.own = true;
	CHECK(!m.In() && Paint(ui, m).find("plaques") == std::string::npos && Click(ui, m, ACT_PLAQUE) == "-");
}

static void Outside()
{
	Model m;
	Ui ui;
	Msg().Byte(1).Byte(2).Byte(0).Byte(0).Byte(6).Byte(0).Short(0).Long(0).Long(100000).Long(500).Long(1).Str("").To(m);
	Msg().Byte(6).Byte(2).Long(100007).Str("Test Crew").Long(3).Str("Rust & Co.").To(m);
	Msg().Byte(3).Byte(1).Byte(0).To(m);
	CHECK(Msg().Byte(4).Byte(3).Byte(1).To(m) == Model::EV_OPEN);
	ui.Follow(m);
	CHECK(!m.In() && Paint(ui, m).find("CREATE A FACTION (\xA2 100,000)") != std::string::npos && Click(ui, m, ACT_TAB) == "-");
	CHECK(Click(ui, m, ACT_JOIN, 0) == "" && Click(ui, m, ACT_OK) == "h9fac join 100007");
	Click(ui, m, ACT_FOUND);
	Type(ui, "Deep Sky");
	CHECK(Click(ui, m, ACT_OK) == "h9fac found \"Deep Sky\"");
	// in a faction meanwhile: the question about another one goes
	Click(ui, m, ACT_FOUND);
	Drawn(m, 5);
	ui.Follow(m);
	CHECK(ui.popup == POP_NONE && ui.own && Find(ui, ACT_TAB) == nullptr && Click(ui, m, ACT_TAB, 1) == "" && ui.tab == 1);
	// and a member's question goes when he is none any more
	Click(ui, m, ACT_LEAVE);
	CHECK(ui.popup == POP_LEAVE);
	Msg().Byte(1).Byte(8).Byte(0).Byte(0).Byte(6).Byte(0).Short(0).Long(0).Long(100000).Long(500).Long(1).Str("").To(m);
	Msg().Byte(4).Byte(1).Byte(0).To(m);
	ui.Follow(m);
	CHECK(ui.popup == POP_NONE && Click(ui, m, ACT_FOUND) == "-" && Paint(ui, m).find("Your job's side comes first") != std::string::npos);
	CHECK(Msg().Byte(5).To(m) == Model::EV_CLOSE && !m.open && Msg().Byte(5).To(m) == Model::EV_NONE);
}

static int At(const std::string& text, const char* s)
{
	const size_t n = text.find(s);
	return n == std::string::npos ? -1 : (int)n;
}

// The page with all factions
static void All()
{
	const std::vector<FacDef> five = {{"Small", "Ann", 2, 0}, {"Big", "Bob", 9, 0}, {"Alpha", "Cy", 2, 0}, {"Lively", "Di", 3, 2}, {"Test Crew", "Eve", 5, 1}};
	Model m;
	Ui ui;
	NoFaction(m, 2, {});
	ui.Follow(m);
	std::string s = Paint(ui, m);
	CHECK(At(s, "One moment") >= 0 && At(s, "MADE BY PLAYERS") < 0);
	List(m, {});
	Sides(m, 0, "", 2, 255);
	ui.Follow(m);
	s = Paint(ui, m);
	CHECK(m.haveList && m.rows == 0 && m.sides == 2 && m.side[1].here == -1 && m.side[0].members == -1);
	CHECK(At(s, "Nobody has made a faction yet.") > At(s, "Insurgency") && At(s, "Insurgency") > At(s, "Middle Sea Republic") && At(s, "Middle Sea Republic") >= 0);
	CHECK(At(s, "Lord Commander") >= 0 && At(s, "Dissident Leader") >= 0 && At(s, "YOURS") < 0 && At(s, "You are in no faction") >= 0 && At(s, " factions\n") < 0);

	// who is here first, then the size, then the name
	List(m, five);
	s = Paint(ui, m);
	CHECK(m.rows == 5 && m.factions == 5 && At(s, "Lively") < At(s, "Test Crew") && At(s, "Test Crew") < At(s, "Big") && At(s, "Big") < At(s, "Alpha") && At(s, "Alpha") < At(s, "Small"));
	CHECK(At(s, "Middle Sea Republic") < At(s, "Lively") && At(s, "5 factions") >= 0);
	// other factions can do nothing but be read
	for (int i = 0; i < ui.hits; i++)
		CHECK(ui.hit[i].act == ACT_FOUND || ui.hit[i].act == ACT_CLOSE);

	// invitations above them, also of one that is not in the list yet
	NoFaction(m, 2, {{1, "Small"}, {99, "Newest"}});
	ui.Follow(m);
	s = Paint(ui, m);
	CHECK(m.rows == 6 && At(s, "Small") < At(s, "Newest") && At(s, "Newest") < At(s, "Lively") && At(s, "2 factions invite you.") >= 0 && At(s, "Insurgency") < At(s, "Small"));
	CHECK(Click(ui, m, ACT_JOIN, 1) == "" && ui.popup == POP_JOIN && Click(ui, m, ACT_OK) == "h9fac join 99");

	// a job of a side: its line is his, and it opens nothing
	NoFaction(m, 2 | 8, {{1, "Small"}});
	Sides(m, 1, "Soldier", 3, 1);
	ui.Follow(m);
	s = Paint(ui, m);
	CHECK(At(s, "You are Soldier, Middle Sea Republic") >= 0 && At(s, "YOURS") >= 0 && Find(ui, ACT_OWN) == nullptr && Find(ui, ACT_JOIN) == nullptr && Find(ui, ACT_FOUND) == nullptr);
	CHECK(At(s, "MEMBERS  >") < 0 && Find(ui, ACT_SIDE) == nullptr);

	// an officer's opens the side's members, and only his own side's line
	NoFaction(m, 2 | 8 | HF_OFFICER, {});
	Sides(m, 1, "Captain", 3, 1);
	ui.Follow(m);
	s = Paint(ui, m);
	CHECK(At(s, "MEMBERS  >") >= 0 && At(s, "YOURS") < 0 && Click(ui, m, ACT_SIDE) == "h9fac side");
	int lines = 0;
	for (int i = 0; i < ui.hits; i++)
		lines += ui.hit[i].act == ACT_SIDE;
	CHECK(lines == 1);
	Sides(m, 0, "", 3, 1);
	ui.Follow(m);
	s = Paint(ui, m);
	CHECK(At(s, "MEMBERS  >") < 0 && Find(ui, ACT_SIDE) == nullptr);

	// a member: his own stands first, as new as his faction is, and opens
	std::vector<FacDef> all = five;
	all.push_back({"The Old Title", "Nobody", 1, 0, 1});
	Model k;
	Ui u;
	Drawn(k, 3);
	Sides(k, 0, "", 3, 1);
	List(k, all);
	u.Follow(k);
	s = Paint(u, k);
	CHECK(!u.own && k.rows == 6 && k.row[0].own && k.row[0].members == 12 && k.row[0].here == 4 && !strcmp(k.row[0].leader, "Mara Voss") && At(s, "The Old Title") < 0);
	CHECK(At(s, "Insurgency") < At(s, "\nThe Black Sun Traders") && At(s, "You are Pilot of The Black Sun Traders") >= 0 && Find(u, ACT_FOUND) == nullptr);
	CHECK(Click(u, k, ACT_OWN) == "" && u.own && At(Paint(u, k), "Juno Pike") >= 0 && Click(u, k, ACT_ALL) == "" && !u.own);
	// one that the list does not have yet
	List(k, five);
	CHECK(k.rows == 6 && k.row[0].own);
	// in none any more: back to the list, and nothing is his
	u.own = true;
	NoFaction(k, 2, {});
	u.Follow(k);
	CHECK(!u.own && k.rows == 5 && !k.row[0].own);

	// a long one
	static char names[300][32];
	std::vector<FacDef> many;
	for (int i = 0; i < 300; i++)
	{
		snprintf(names[i], 32, i % 5 ? "Faction %d" : "WWWWWWWWWWWWWWWWWWWW%d", i);
		many.push_back({names[i], "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 300 - i, 0});
	}
	List(k, many, 512);
	u.Follow(k);
	CHECK(k.rows == MAX_LIST && k.factions == 512 && At(Paint(u, k), "512 factions, 256 of them listed") >= 0);
	u.Wheel(k, 2);
	CHECK(u.allScroll == 2);
	u.KeyDown(k, FK_DOWN);
	CHECK(u.allScroll == 3);
	for (int i = 0; i < 60; i++)
		u.KeyDown(k, FK_PGDN);
	CHECK(u.allScroll == MAX_LIST - SIDE_ROWS);
	Paint(u, k);
	const Hit* bar = Find(u, ACT_SCROLL);
	CHECK(bar != nullptr);
	if (bar)
	{
		u.Press(k, bar->x + 2, bar->y);
		CHECK(u.allScroll == 0);
		u.Release();
	}
	// on every screen it stays in the window, and no two things to click lie over each other
	NoFaction(k, 3, {{1, "WWWWWWWWWWWWWWWWWWWW0"}, {2, "Faction 1"}, {3, "Faction 2"}, {4, "Faction 3"}});
	u.Follow(k);
	const int size[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1920, 1080}, {3840, 2160}, {3440, 1440}, {1280, 1024}};
	for (const auto& z : size)
	{
		Flat c;
		c.w = z[0];
		c.h = z[1];
		u.Draw(c, k, 11.0f);
		int x, y, w, h;
		u.Window(c.w, c.h, x, y, w, h);
		CHECK(c.minX >= x - 1 && c.minY >= y - 1 && c.maxX <= x + w + 2 && c.maxY <= y + h + 2);
		for (int a = 0; a < u.hits; a++)
			for (int b = a + 1; b < u.hits; b++)
			{
				const Hit &p = u.hit[a], &q = u.hit[b];
				CHECK(p.x + p.w <= q.x || q.x + q.w <= p.x || p.y + p.h <= q.y || q.y + q.h <= p.y);
			}
	}

	// every cut of both messages is refused, and changes nothing
	const std::string sides = Msg().Byte(10).Byte(1).Str("J").Byte(1).Byte(1).Short(5).Byte(1).Str("T").Str("L").b, list = Msg().Byte(9).Byte(1).Byte(1).Short(1).Byte(1).Long(1).Byte(0).Short(1).Byte(1).Str("T").Str("L").b;
	for (const std::string& g : {sides, list})
		for (size_t n = 1; n < g.size(); n++)
		{
			const int bad = k.bad, rows = k.rows;
			k.OnMessage(g.data(), (int)n, 10);
			CHECK(k.bad == bad + 1 && k.rows == rows && k.sides == 2);
		}
	const int bad = k.bad;
	Msg().Byte(10).Byte(0).Str("").Byte(5).To(k);
	CHECK(k.bad == bad + 1);
}

static void Lists()
{
	Model m;
	std::vector<Who> p;
	static char names[100][32];
	for (int i = 0; i < 100; i++)
	{
		snprintf(names[i], 32, "%s %d", i % 7 ? "Member" : "WWWWWWWWWWWWWWWWWWWWWWWWWWW", i);
		p.push_back({names[i], i ? 1 : 0, i % 3 == 0});
	}
	Faction(m, "WWWWWWWWWWWWWWWWWWWWWWWW", 7, 0, {{"WWWWWWWWWWWWWWWWWWWW", 31, 1000000}, {"WWWWWWWWWWWWWWWWWWWW", 0, 1000000}}, p, 2000000000, true, 77, 1000000);
	Msg().Byte(8).Str("A long line of the server: WWWWWWWWWWWWWWWWWWWWWWWWWW has been invited to join WWWWWWWWWWWWWWWWWWWWWWWW, for 5 minutes, and that is all there is to say.").To(m);
	Ui ui;
	ui.own = true;
	ui.Follow(m);
	CHECK(m.members == 100);
	// with the wheel, the keys and the bar
	ui.Wheel(m, 2);
	CHECK(ui.scroll == 2);
	ui.KeyDown(m, FK_PGDN);
	CHECK(ui.scroll == 12);
	ui.KeyDown(m, FK_DOWN);
	CHECK(ui.sel == m.member[1].who && ui.scroll == 1);
	for (int i = 0; i < 200; i++)
		ui.KeyDown(m, FK_DOWN);
	CHECK(ui.sel == m.member[99].who && ui.scroll == 90);
	Paint(ui, m);
	const Hit* bar = Find(ui, ACT_SCROLL);
	CHECK(bar != nullptr);
	if (bar)
	{
		const Hit h = *bar;
		ui.Press(m, h.x + 2, h.y);
		CHECK(ui.drag && ui.scroll == 0);
		ui.MouseMove(m, h.x + 300, h.y + h.h / 2);
		CHECK(ui.scroll >= 43 && ui.scroll <= 47);
		ui.MouseMove(m, 0, 5000);
		CHECK(ui.scroll == 90);
		ui.Release();
		ui.MouseMove(m, 0, 0);
		CHECK(ui.scroll == 90);
	}

	// on every screen all of it is on the screen and in the window, whatever the names, and no two things to click lie over each other
	const int size[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1366, 768}, {1920, 1080}, {2560, 1440}, {3840, 2160}, {3440, 1440}, {1280, 1024}};
	for (const auto& s : size)
		for (int view = 0; view < 2 + POP_JOIN; view++)
		{
			Flat c;
			c.w = s[0];
			c.h = s[1];
			ui.tab = view == 1;
			ui.popup = view < 2 ? POP_NONE : view - 1;
			snprintf(ui.popName, sizeof(ui.popName), "WWWWWWWWWWWWWWWWWWWWWWWW");
			snprintf(ui.typed, sizeof(ui.typed), "WWWWWWWWWWWWWWWWWWWWWWWW");
			ui.Draw(c, m, 11.0f);
			int x, y, w, h;
			ui.Window(c.w, c.h, x, y, w, h);
			const bool in = c.minX >= x - 1 && c.minY >= y - 1 && c.maxX <= x + w + 2 && c.maxY <= y + h + 2 && x >= 0 && y >= 0 && x + w <= c.w && y + h <= c.h;
			if (!in)
				printf("%d x %d view %d: drawn %d %d %d %d, window %d %d %d %d\n", c.w, c.h, view, c.minX, c.minY, c.maxX, c.maxY, x, y, x + w, y + h);
			CHECK(in && c.fills < 1500);
			for (int a = 0; a < ui.hits; a++)
				for (int b = a + 1; b < ui.hits; b++)
				{
					const Hit &p1 = ui.hit[a], &q = ui.hit[b];
					CHECK(p1.x + p1.w <= q.x || q.x + q.w <= p1.x || p1.y + p1.h <= q.y || q.y + q.h <= p1.y);
				}
		}
}

// ---- moving the window by its title bar, sizing it at its edges and corners

static arpinv::IRect Lies(const Ui& ui, int sw, int sh)
{
	arpinv::IRect r;
	ui.Window(sw, sh, r.x, r.y, r.w, r.h);
	return r;
}

// Press on a point, move to another in steps, drawn between them as the game does, let go
static void Haul(Ui& ui, const Model& m, int sw, int sh, int x0, int y0, int x1, int y1)
{
	Flat c;
	c.w = sw;
	c.h = sh;
	ui.Draw(c, m, 11.0f);
	ui.Press(m, x0, y0);
	for (int i = 1; i <= 5; i++)
	{
		ui.MouseMove(m, x0 + (x1 - x0) * i / 5, y0 + (y1 - y0) * i / 5);
		Flat d;
		d.w = sw;
		d.h = sh;
		ui.Draw(d, m, 11.0f);
	}
	ui.Release();
}

static bool Is(const arpinv::IRect& r, int x, int y, int w, int h)
{
	if (r.x == x && r.y == y && r.w == w && r.h == h)
		return true;
	printf("lies at %d %d, %d x %d, not at %d %d, %d x %d\n", r.x, r.y, r.w, r.h, x, y, w, h);
	return false;
}

// All of it is in the window and the window on the screen, and no two things to click, nor one and what holds the window, lie over each other
static void Sound(Ui& ui, const Model& m, int sw, int sh)
{
	Flat c;
	c.w = sw;
	c.h = sh;
	ui.Draw(c, m, 11.0f);
	const arpinv::IRect r = Lies(ui, sw, sh);
	const bool in = c.minX >= r.x - 1 && c.minY >= r.y - 1 && c.maxX <= r.R() + 2 && c.maxY <= r.B() + 2 && r.x >= 0 && r.y >= 0 && r.R() <= sw && r.B() <= sh;
	if (!in)
		printf("%d x %d: drawn %d %d %d %d, window %d %d %d %d\n", sw, sh, c.minX, c.minY, c.maxX, c.maxY, r.x, r.y, r.R(), r.B());
	CHECK(in && c.fills < 2500 && ui.hits < (int)(sizeof(ui.hit) / sizeof(ui.hit[0])));
	for (int a = 0; a < ui.hits; a++)
	{
		const Hit& p = ui.hit[a];
		for (int b = a + 1; b < ui.hits; b++)
		{
			const Hit& q = ui.hit[b];
			CHECK(p.x + p.w <= q.x || q.x + q.w <= p.x || p.y + p.h <= q.y || q.y + q.h <= p.y);
		}
		CHECK(!(ui.HoldAt(p.x, p.y) & 15) && !(ui.HoldAt(p.x + p.w - 1, p.y + p.h - 1) & 15));
	}
}

static void Moving()
{
	{
		// a server that sends neither the list nor the sides: his own faction is there and opens
		Model k;
		Ui ui;
		Drawn(k, 3);
		ui.Follow(k);
		CHECK(!k.haveList && !k.sides && Click(ui, k, ACT_OWN) == "" && ui.own && Paint(ui, k).find("Juno Pike") != std::string::npos);
	}
	Model m;
	Drawn(m, 0);
	Sides(m, 0, "", 3, 1);
	{
		Ui ui;
		ui.own = true;
		CHECK(Is(Lies(ui, 1280, 720), 140, 70, 1000, 580));
		Paint(ui, m);
		CHECK(ui.HoldAt(400, 90) == HOLD_ALL && ui.HoldAt(400, 400) == 0 && ui.HoldAt(100, 90) == 0 && ui.HoldAt(1180, 90) == 0);
		CHECK(ui.HoldAt(141, 400) == HOLD_LEFT && ui.HoldAt(1138, 400) == HOLD_RIGHT && ui.HoldAt(600, 71) == HOLD_TOP && ui.HoldAt(600, 648) == HOLD_LOW);
		CHECK(ui.HoldAt(1138, 648) == (HOLD_RIGHT | HOLD_LOW) && ui.HoldAt(1120, 648) == (HOLD_RIGHT | HOLD_LOW) && ui.HoldAt(1138, 630) == (HOLD_RIGHT | HOLD_LOW));
		CHECK(ui.HoldAt(141, 71) == (HOLD_LEFT | HOLD_TOP) && ui.HoldAt(1138, 71) == (HOLD_RIGHT | HOLD_TOP) && ui.HoldAt(141, 648) == (HOLD_LEFT | HOLD_LOW));

		// it follows the title bar, and everything in it goes with it
		const Hit was = *Find(ui, ACT_INVITE);
		Haul(ui, m, 1280, 720, 400, 90, 350, 130);
		CHECK(Is(Lies(ui, 1280, 720), 90, 110, 1000, 580) && ui.placed && !ui.hold && !ui.cmd[0] && !ui.wantClose);
		Paint(ui, m);
		const Hit is = *Find(ui, ACT_INVITE);
		CHECK(is.x == was.x - 50 && is.y == was.y + 40 && is.w == was.w && is.h == was.h);
		CHECK(Click(ui, m, ACT_INVITE) == "h9fac people");
		ui.KeyDown(m, FK_ESC);
		// it stays there when it is closed and opened again
		ui.Reset();
		CHECK(Is(Lies(ui, 1280, 720), 90, 110, 1000, 580) && !ui.own);
		// never off the screen; the cursor that comes back finds it where it took hold of it
		Haul(ui, m, 1280, 720, 400, 130, -4000, -4000);
		CHECK(Is(Lies(ui, 1280, 720), 0, 0, 1000, 580));
		Haul(ui, m, 1280, 720, 400, 20, 9000, 9000);
		CHECK(Is(Lies(ui, 1280, 720), 280, 140, 1000, 580));
		Paint(ui, m);
		ui.Press(m, 600, 160);
		ui.MouseMove(m, 5000, 160);
		ui.MouseMove(m, 590, 150);
		ui.Release();
		CHECK(Is(Lies(ui, 1280, 720), 270, 130, 1000, 580));
		// a button in the title bar is a button; the button let go moves nothing
		ui.MouseMove(m, 10, 10);
		CHECK(Is(Lies(ui, 1280, 720), 270, 130, 1000, 580));
		CHECK(Click(ui, m, ACT_CLOSE) == "" && ui.wantClose && !ui.hold);
	}
	{
		// a click on the title or on an edge changes nothing
		Ui ui;
		Paint(ui, m);
		ui.Press(m, 400, 90);
		ui.MouseMove(m, 400, 90);
		ui.Release();
		Paint(ui, m);
		ui.Press(m, 1138, 648);
		ui.MouseMove(m, 1138, 648);
		ui.Release();
		char t[64] = "x";
		ui.place.Write(t, sizeof(t));
		CHECK(!ui.placed && !t[0]);
	}
	{
		// larger: the other edges stay, the letters too, and the list is longer
		Model k;
		std::vector<Who> p;
		static char names[100][32];
		for (int i = 0; i < 100; i++)
		{
			snprintf(names[i], 32, "Member %d", i);
			p.push_back({names[i], i ? 1 : 0, 1});
		}
		Faction(k, "T", HF_MEMBER, 0, {{"Leader", 31}, {"B", 0}}, p, 0, false);
		Ui ui;
		ui.own = true;
		ui.Follow(k);
		ui.Wheel(k, 99);
		CHECK(ui.scroll == 90);
		Haul(ui, k, 1280, 720, 600, 648, 600, 716);
		CHECK(Is(Lies(ui, 1280, 720), 140, 70, 1000, 648));
		Flat c;
		ui.Draw(c, k, 11.0f);
		int rows = 0;
		for (int i = 0; i < ui.hits; i++)
			rows += ui.hit[i].act == ACT_ROW;
		CHECK(c.scale == 1.0f && rows == 12 && ui.scroll == 88); // the end of the list stays its end
		ui.KeyDown(k, FK_PGUP);
		CHECK(ui.scroll == 76);
		// every edge
		Haul(ui, k, 1280, 720, 141, 400, 41, 400);
		CHECK(Is(Lies(ui, 1280, 720), 40, 70, 1100, 648));
		Haul(ui, k, 1280, 720, 1138, 400, 1238, 500);
		CHECK(Is(Lies(ui, 1280, 720), 40, 70, 1200, 648));
		Haul(ui, k, 1280, 720, 600, 71, 500, 31);
		CHECK(Is(Lies(ui, 1280, 720), 40, 30, 1200, 688));
		// not over the screen's edge
		Haul(ui, k, 1280, 720, 1238, 716, 9000, 9000);
		CHECK(Is(Lies(ui, 1280, 720), 40, 30, 1240, 690));
		Haul(ui, k, 1280, 720, 41, 31, -900, -900);
		CHECK(Is(Lies(ui, 1280, 720), 0, 0, 1280, 720));
		// smaller, down to what a screen of 640 x 480 has; the corner across from it stays
		Haul(ui, k, 1280, 720, 1278, 718, -900, -900);
		CHECK(Is(Lies(ui, 1280, 720), 0, 0, 627, 363));
		Flat d;
		ui.Draw(d, k, 11.0f);
		CHECK(d.scale == Scale(640, 480));
		Haul(ui, k, 1280, 720, 1, 1, 5000, 5000);
		CHECK(Is(Lies(ui, 1280, 720), 0, 0, 627, 363));
		Haul(ui, k, 1280, 720, 300, 14, 600, 214);
		CHECK(Is(Lies(ui, 1280, 720), 300, 200, 627, 363));
		// and it works there
		CHECK(Click(ui, k, ACT_INVITE) == "h9fac people");
	}
	{
		// as it is kept between two games, and on another screen
		Ui ui;
		Haul(ui, m, 1280, 720, 400, 90, 350, 100);
		char t[64];
		ui.place.Write(t, sizeof(t));
		CHECK(!strcmp(t, "-50 10 0 0 1280 720"));
		Haul(ui, m, 1280, 720, 1088, 658, 1188, 688);
		ui.place.Write(t, sizeof(t));
		CHECK(!strcmp(t, "0 25 1100 610 1280 720"));
		Ui b;
		b.place.Read(t);
		CHECK(Is(Lies(b, 1280, 720), 90, 80, 1100, 610) && Is(Lies(b, 1920, 1080), 135, 119, 1650, 915));
		const arpinv::IRect s = Lies(b, 640, 480);
		CHECK(s.x >= 0 && s.y >= 0 && s.R() <= 640 && s.B() <= 480 && s.w >= 627);
		for (const char* bad : {"", " ", "1", "a b c d e f", "1 2 3 4 5", "0 0 900 0 1280 720", "0 0 -5 -5 1280 720", "0 0 900 500 0 0", "99999999 0 900 500 1280 720", "0 0 900 500 99999 720"})
		{
			b.place.Read(bad);
			b.place.Write(t, sizeof(t));
			CHECK(!t[0] && Is(Lies(b, 1280, 720), 140, 70, 1000, 580));
		}
		b.place.Read(nullptr);
		CHECK(Is(Lies(b, 1280, 720), 140, 70, 1000, 580));
	}

	// every page and every question, in many sizes on many screens
	Model big;
	std::vector<Who> p;
	std::vector<FacDef> many;
	static char names[200][32];
	for (int i = 0; i < 200; i++)
	{
		snprintf(names[i], 32, "%s %d", i % 7 ? "Member" : "WWWWWWWWWWWWWWWWWWWWWWWWW", i);
		if (i < 100)
			p.push_back({names[i], i ? 1 + i % 5 : 0, i % 3 == 0});
		many.push_back({names[i], "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 300 - i, i % 4});
	}
	const char* const w = "WWWWWWWWWWWWWWWWWWWW";
	Faction(big, "WWWWWWWWWWWWWWWWWWWWWWWW", 7, 0, {{w, 31, 1000000}, {w, 0, 1000000}, {w, 0}, {w, 0}, {w, 0}, {w, 0}}, p, 2000000000, true, 77, 1000000);
	Sides(big, 1, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 30, 30);
	List(big, many);
	Model none;
	NoFaction(none, 3, {{1, "WWWWWWWWWWWWWWWWWWWW0"}, {2, "Faction 1"}, {3, "Faction 2"}, {4, "Faction 3"}});
	Sides(none, 0, "", 30, 30);
	List(none, many);
	const int size[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1366, 768}, {1920, 1080}, {3840, 2160}, {3440, 1440}, {1280, 1024}};
	srand(9);
	for (const auto& s : size)
		for (int n = 0; n < 60; n++)
		{
			Ui ui;
			// the corners of what is possible, then anything
			const int ww = n < 4 ? (n & 1 ? s[0] : 1) : 1 + rand() % s[0], hh = n < 4 ? (n & 2 ? s[1] : 1) : 1 + rand() % s[1];
			char t[64];
			snprintf(t, sizeof(t), "%d %d %d %d %d %d", rand() % 2000 - 1000, rand() % 2000 - 1000, ww, hh, s[0], s[1]);
			ui.place.Read(t);
			Sound(ui, none, s[0], s[1]);
			Sound(ui, big, s[0], s[1]);
			ui.own = true;
			Sound(ui, big, s[0], s[1]);
			ui.tab = 1;
			Sound(ui, big, s[0], s[1]);
			ui.popup = 1 + n % POP_JOIN;
			snprintf(ui.popName, sizeof(ui.popName), "WWWWWWWWWWWWWWWWWWWWWWWW");
			Sound(ui, big, s[0], s[1]);
		}
}

// ---- the tab Relations

struct RelDef
{
	int side, bits;
	const char* title;
};

static void Rels(Model& m, const std::vector<RelDef>& all)
{
	for (size_t i = 0; i == 0 || i < all.size(); i += 4)
	{
		const size_t n = all.size() - i < 4 ? all.size() - i : 4;
		Msg k;
		k.Byte(11).Byte(i == 0).Byte(i + 4 >= all.size()).Byte((int)n);
		for (size_t j = i; j < i + n; j++)
			k.Long(all[j].side).Byte(all[j].bits).Str(all[j].title);
		k.To(m);
	}
}

// Faction 1 is the player's; 2 to 6 are the others, so their sides are 102 to 106
static void Related(Model& m, int own, int flags = 4 | 32)
{
	Faction(m, "Own", flags, own, {{"Leader", 31}, {"Officer", 31}, {"Member", 0}}, {{"a", 0, 1}, {"b", 1, 1}, {"c", 2, 0}}, 0, true);
	Sides(m, 0, "", 2, 1);
	List(m, {{"Own", "a", 3, 2, 1}, {"Two", "x", 9, 3}, {"Three", "x", 8, 2}, {"Four", "x", 7, 1}, {"Five", "x", 6, 0}, {"Six", "x", 5, 0}});
}

static std::string Order(const Model& m)
{
	std::string s;
	for (int i = 0; i < m.rels; i++)
		s += std::to_string(m.rel[i].side) + (i + 1 < m.rels ? " " : "");
	return s;
}

static void TestRelations()
{
	// every side but the own one; who waits, wars and friends come first
	{
		Model m;
		Related(m, 0);
		CHECK(m.Relations() && Order(m) == "1 2 102 103 104 105 106");
		CHECK(m.rel[0].Always() && m.rel[0].stand == REL_NEUTRAL && !strcmp(m.rel[1].title, "Insurgency") && m.rel[2].members == 9);
		Rels(m, {{106, 4, "Six"}, {105, REL_WAR, "Five"}, {104, REL_FRIENDS, "Four"}, {2, REL_WAR | 8, "Insurgency"}, {103, REL_WAR | 4, "Three"}});
		CHECK(Order(m) == "1 2 103 106 105 104 102" && m.bad == 0);
		int i = m.FindRelation(2);
		CHECK(i == 1 && m.rel[i].stand == REL_WAR && m.rel[i].ask == ASK_WE);
		i = m.FindRelation(103);
		CHECK(m.rel[i].stand == REL_WAR && m.rel[i].ask == ASK_THEY && m.rel[i].members == 8);
		// a side that the list does not have, with its title
		Rels(m, {{900, REL_WAR, "Far away"}});
		CHECK(Order(m) == "1 2 900 102 103 104 105 106" && m.rel[2].members == -1 && !strcmp(m.rel[2].title, "Far away"));
		Rels(m, {});
		CHECK(Order(m) == "1 2 102 103 104 105 106" && m.rel[0].stand == REL_NEUTRAL);
		// a new list keeps what came about the sides
		Rels(m, {{104, REL_FRIENDS, "Four"}});
		List(m, {{"Own", "a", 3, 2, 1}, {"Two", "x", 9, 3}, {"Three", "x", 8, 2}, {"Four", "x", 70, 1}});
		CHECK(Order(m) == "1 2 104 103 102" || Order(m) == "1 2 104 102 103");
		CHECK(m.rel[2].members == 70 && m.rel[2].stand == REL_FRIENDS);
	}
	// what a message may not have
	{
		Model m;
		Related(m, 0);
		Rels(m, {{102, REL_WAR, "Two"}});
		const int bad = m.bad;
		CHECK(Msg().Byte(11).Byte(1).Byte(1).Byte(1).Long(102).Byte(3).Str("x").To(m) == Model::EV_NONE && m.bad == bad + 1);
		CHECK(Msg().Byte(11).Byte(1).Byte(1).Byte(1).Long(102).Byte(12).Str("x").To(m) == Model::EV_NONE && m.bad == bad + 2);
		CHECK(Msg().Byte(11).Byte(1).Byte(1).Byte(1).Long(0).Byte(1).Str("x").To(m) == Model::EV_NONE && m.bad == bad + 3);
		CHECK(Msg().Byte(11).Byte(1).Byte(1).Byte(9).Long(102).Byte(1).Str("x").To(m) == Model::EV_NONE && m.bad == bad + 4);
		CHECK(Msg().Byte(11).Byte(1).To(m) == Model::EV_NONE && m.bad == bad + 5);
		CHECK(m.rel[2].side == 102 && m.rel[2].stand == REL_WAR);
		for (int i = 0; i < 100; i++)
		{
			Msg k;
			k.Byte(11).Byte(i == 0).Byte(i == 99).Byte(5);
			for (int j = 0; j < 5; j++)
				k.Long(1000 + i * 5 + j).Byte(REL_WAR).Str("A name that is much longer than any title may be here");
			k.To(m);
		}
		CHECK(m.givens == MAX_RELS && m.rels == 7 + MAX_RELS);
	}
	// the tab is there only with the server's flag, and goes with it
	{
		Model m;
		Ui ui;
		Related(m, 0, 4);
		ui.Follow(m);
		ui.own = true;
		CHECK(Click(ui, m, ACT_TAB, 2) == "-" && Paint(ui, m).find("RELATIONS") == std::string::npos);
		Related(m, 0);
		ui.Follow(m);
		CHECK(Click(ui, m, ACT_TAB, 2).empty() && ui.tab == 2 && ui.relSel == 1);
		CHECK(Click(ui, m, ACT_REL, DO_WAR).empty() && ui.popup == POP_WAR);
		Related(m, 0, 4);
		ui.Follow(m);
		CHECK(ui.tab == 0 && ui.popup == POP_NONE);
		NoFaction(m, 0, {});
		ui.Follow(m);
		CHECK(m.rels == 0 && ui.relSel == 0);
	}
	// what the leader can do in each relation, and the commands
	{
		struct
		{
			int bits;
			const char* can; // by DO_*: war friends peace end accept refuse
		} k[] = {{REL_NEUTRAL, "110000"}, {REL_NEUTRAL | 8, "100000"}, {REL_NEUTRAL | 4, "100011"}, {REL_FRIENDS, "000100"}, {REL_WAR, "001000"}, {REL_WAR | 8, "000000"}, {REL_WAR | 4, "000011"}};
		for (int own = 0; own < 3; own++)
			for (auto& c : k)
				for (int side : {1, 104})
				{
					Model m;
					Ui ui;
					Related(m, own);
					Rels(m, {{side, c.bits, side == 1 ? "Middle Sea Republic" : "Four"}});
					ui.Follow(m);
					ui.own = true;
					ui.tab = 2;
					CHECK(Click(ui, m, ACT_RELROW, side).empty() && ui.relSel == side);
					for (int d = 0; d < 6; d++)
					{
						char want[64];
						snprintf(want, sizeof(want), "h9fac rel %d %s %d", side, REL_ACT[d], c.bits & 3);
						std::string got = Click(ui, m, ACT_REL, d);
						if (d == DO_WAR && got.empty())
						{
							CHECK(ui.popup == POP_WAR && Paint(ui, m).find(side == 1 ? "The war with Middle Sea Republic begins" : "The war with Four begins") != std::string::npos);
							got = Click(ui, m, ACT_OK);
							CHECK(ui.popup == POP_NONE);
						}
						CHECK(got == (own == 0 && c.can[d] == '1' ? want : "-"));
					}
					CHECK((Paint(ui, m).find("Only the leader decides") != std::string::npos) == (own != 0));
				}
	}
	// a war that is not declared, the keys, the wheel and the bar
	{
		Model m;
		Ui ui;
		Related(m, 0);
		std::vector<RelDef> far_;
		for (int i = 0; i < 30; i++)
			far_.push_back({1000 + i, REL_WAR, "Far"});
		Rels(m, far_);
		ui.Follow(m);
		ui.own = true;
		ui.tab = 2;
		Click(ui, m, ACT_REL, DO_WAR);
		CHECK(Click(ui, m, ACT_CANCEL).empty() && ui.popup == POP_NONE && !ui.cmd[0]);
		for (int i = 0; i < 12; i++)
			ui.KeyDown(m, FK_DOWN);
		CHECK(ui.relSel == m.rel[12].side && ui.relScroll == 3 && ui.scroll == 0);
		for (int i = 0; i < 99; i++)
			ui.KeyDown(m, FK_DOWN);
		CHECK(ui.relSel == m.rel[36].side && ui.relScroll == 27);
		ui.Wheel(m, -100);
		CHECK(ui.relScroll == 0);
		ui.KeyDown(m, FK_PGDN);
		CHECK(ui.relScroll == ROWS);
		Paint(ui, m);
		const Hit* h = Find(ui, ACT_SCROLL);
		CHECK(h != nullptr);
		if (h)
			ui.Press(m, h->x + h->w / 2, h->y + h->h - 1);
		ui.Release();
		CHECK(ui.relScroll == 27 && ui.scroll == 0 && ui.allScroll == 0);
		ui.relSel = 1005;
		Rels(m, {});
		ui.Follow(m);
		CHECK(ui.relScroll == 0 && ui.relSel == 1);
	}
	// nothing leaves the window, on any screen and in any size
	{
		const int screens[][2] = {{640, 480}, {800, 600}, {1280, 720}, {1920, 1080}, {3840, 2160}};
		for (auto& s : screens)
			for (int n = 0; n < 12; n++)
				for (int own = 0; own < 2; own++)
					for (int bits : {0, 4, 8, 1, 2, 6, 10})
					{
						Model m;
						Ui ui;
						Related(m, own);
						Rels(m, {{104, bits, "WWWWWWWWWWWWWWWWWWWWWWWW"}, {900, bits, "WWWWWWWWWWWWWWWWWWWWWWWW"}});
						ui.Follow(m);
						ui.own = true;
						ui.tab = 2;
						ui.relSel = 900;
						char t[64];
						snprintf(t, sizeof(t), "0 0 %d %d %d %d", 1 + (n & 3) * (s[0] - 1) / 3, 1 + (n >> 2) * (s[1] - 1) / 2, s[0], s[1]);
						if (n)
							ui.place.Read(t);
						Sound(ui, m, s[0], s[1]);
						ui.popup = POP_WAR;
						snprintf(ui.popName, sizeof(ui.popName), "WWWWWWWWWWWWWWWWWWWWWWWW");
						Sound(ui, m, s[0], s[1]);
					}
	}
}

// ---- the faction model

static void TestLooks()
{
	const std::vector<const char*> all = {"proletarian_healthy", "proletarian", "prole_fem", "prole_bfem", "ins_prole_helm", "ins_proletarian", "ins_prole_fem", "ins_prole_bfem"};
	// without models there is no such setting, and the window is as it was
	{
		Model m;
		Ui ui;
		Related(m, 0);
		ui.Follow(m);
		ui.own = true;
		CHECK(!m.Models() && Paint(ui, m).find("FACTION MODEL") == std::string::npos && Click(ui, m, ACT_MODELS) == "-");
		Looks(m, "", {});
		CHECK(!m.Models() && m.bad == 0);
	}
	// the leader picks one, or none; a member reads it
	{
		Model m;
		Ui ui;
		Related(m, 0);
		Looks(m, "", all);
		ui.Follow(m);
		ui.own = true;
		CHECK(m.Models() && m.modelNum == 8 && m.ModelAt() == -1 && !strcmp(m.models[7], "ins_prole_bfem"));
		CHECK(Paint(ui, m).find("FACTION MODEL\nNone\n") != std::string::npos);
		CHECK(Click(ui, m, ACT_MODELS).empty() && ui.popup == POP_MODEL && !ui.Typing() && !ui.CanOk(m));
		CHECK(Click(ui, m, ACT_MODEL, 3) == "h9fac model 1 prole_fem" && ui.popup == POP_NONE);
		Looks(m, "prole_fem", all);
		ui.Follow(m);
		CHECK(m.ModelAt() == 2 && Paint(ui, m).find("FACTION MODEL\nprole_fem\n") != std::string::npos);
		Click(ui, m, ACT_MODELS);
		CHECK(Paint(ui, m).find("now") != std::string::npos);
		CHECK(Click(ui, m, ACT_MODEL, 0) == "h9fac model 0");
		Click(ui, m, ACT_MODELS);
		ui.KeyDown(m, FK_ENTER);
		CHECK(ui.popup == POP_MODEL && !ui.cmd[0]);
		CHECK(Click(ui, m, ACT_CANCEL).empty() && ui.popup == POP_NONE);
		for (int own = 1; own < 3; own++)
		{
			Related(m, own);
			ui.Follow(m);
			CHECK(Paint(ui, m).find("prole_fem") != std::string::npos && Click(ui, m, ACT_MODELS) == "-");
		}
	}
	// the list's end is reached with the wheel, the keys and the bar, and opens where the faction's model is
	{
		Model m;
		Ui ui;
		Related(m, 0);
		static char name[40][16];
		std::vector<const char*> many;
		for (int i = 0; i < 40; i++)
		{
			snprintf(name[i], sizeof(name[i]), "model_%d", i);
			many.push_back(name[i]);
		}
		Looks(m, "model_31", many);
		ui.Follow(m);
		ui.own = true;
		CHECK(m.modelNum == MAX_MODELS && m.ModelAt() == 31);
		Click(ui, m, ACT_MODELS);
		CHECK(ui.popScroll == MAX_MODELS + 1 - POP_ROWS && Click(ui, m, ACT_MODEL, 32) == "h9fac model 1 model_31");
		Click(ui, m, ACT_MODELS);
		ui.Wheel(m, -100);
		CHECK(ui.popScroll == 0);
		ui.KeyDown(m, FK_PGDN);
		CHECK(ui.popScroll == POP_ROWS);
		Paint(ui, m);
		const Hit* h = Find(ui, ACT_SCROLL);
		CHECK(h != nullptr);
		if (h)
			ui.Press(m, h->x + h->w / 2, h->y + h->h - 1);
		ui.Release();
		CHECK(ui.popScroll == MAX_MODELS + 1 - POP_ROWS && ui.scroll == 0);
		// the setting goes while it is open, or he is no leader any more
		Looks(m, "", {});
		ui.Follow(m);
		CHECK(ui.popup == POP_NONE);
		Looks(m, "", all);
		Click(ui, m, ACT_MODELS);
		Related(m, 1);
		ui.Follow(m);
		CHECK(ui.popup == POP_NONE);
	}
	// one that this server does not have
	{
		Model m;
		Ui ui;
		Related(m, 0);
		Looks(m, "elsewhere", all);
		ui.Follow(m);
		ui.own = true;
		CHECK(m.ModelAt() == -1 && Paint(ui, m).find("NOT ON") != std::string::npos);
	}
	// what a message may not have
	{
		Model m;
		Related(m, 0);
		Looks(m, "prole_fem", all);
		int bad = m.bad;
		for (const char* s : {"a b", "a;quit", "a\"b", "../a", "a.mdl", ""})
		{
			CHECK(Msg().Byte(12).Byte(1).Byte(1).Byte(1).Str("").Str(s).To(m) == Model::EV_NONE && m.bad == ++bad);
			if (s[0])
				CHECK(Msg().Byte(12).Byte(1).Byte(1).Byte(1).Str(s).Str("a").To(m) == Model::EV_NONE && m.bad == ++bad);
		}
		CHECK(Msg().Byte(12).Byte(1).Byte(1).Byte(3).Str("").Str("a").To(m) == Model::EV_NONE && m.bad == ++bad);
		CHECK(Msg().Byte(12).To(m) == Model::EV_NONE && m.bad == ++bad);
		CHECK(m.modelNum == 8 && !strcmp(m.model, "prole_fem"));
	}
	// nothing leaves the window, on any screen and in any size
	{
		const char* const w = "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW";
		const int screens[][2] = {{640, 480}, {800, 600}, {1280, 720}, {1920, 1080}, {3840, 2160}};
		for (auto& s : screens)
			for (int n = 0; n < 12; n++)
				for (int own = 0; own < 2; own++)
					for (const char* now : {w, "elsewhere", ""})
					{
						Model m;
						Ui ui;
						Related(m, own);
						Looks(m, now, std::vector<const char*>(20, w));
						ui.Follow(m);
						ui.own = true;
						char t[64];
						snprintf(t, sizeof(t), "0 0 %d %d %d %d", 1 + (n & 3) * (s[0] - 1) / 3, 1 + (n >> 2) * (s[1] - 1) / 2, s[0], s[1]);
						if (n)
							ui.place.Read(t);
						Sound(ui, m, s[0], s[1]);
						ui.popup = POP_MODEL;
						Sound(ui, m, s[0], s[1]);
					}
	}
}

// Room made for the others, and a place that another screen does not have
static void Room()
{
	Ui ui;
	int x, y, w, h, x2, y2;
	ui.Window(1920, 1080, x, y, w, h);
	ui.ax = 40;
	ui.ay = -30;
	ui.Window(1920, 1080, x2, y2, w, h);
	CHECK(x2 == x + 40 && y2 == y - 30);
	CHECK(!ui.OffScreen(w, h, 1920, 1080));
	ui.place.Read("-100 50 0 0 1920 1080"); // put there by the player: the room is not asked for
	ui.Window(1920, 1080, x2, y2, w, h);
	CHECK(x2 == x - 100 && y2 == y + 50 && !ui.OffScreen(w, h, 1920, 1080));
	ui.place.Read("1200 0 1000 580 3440 1440"); // at the right side of a wide screen
	ui.Window(3440, 1440, x2, y2, w, h);
	CHECK(!ui.OffScreen(w, h, 3440, 1440));
	ui.Window(1280, 1024, x2, y2, w, h);
	CHECK(ui.OffScreen(w, h, 1280, 1024));
}

int main()
{
	Room();
	Messages();
	Members();
	Ranks();
	Plaques();
	Outside();
	All();
	Lists();
	Moving();
	TestRelations();
	TestLooks();
	printf("faction window: %d passed, %d FAILED\n", s_good, s_bad);
	return s_bad ? 1 : 0;
}
