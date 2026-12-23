// Tests of the ARP shop window's message, layout and rules (h9_arpshop_model.h). They need no game:
//   cl /std:c++17 /EHsc /I.. test_arpshop.cpp && test_arpshop.exe
// Exit 0: every check passed.
#include "../h9_arpshop_model.h"

#include <stdlib.h>
#include <memory>
#include <string>
#include <vector>

using namespace arpshop;

static int g_checks = 0, g_fails = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

struct Msg
{
	std::vector<unsigned char> b;
	Msg& Byte(int v) { b.push_back((unsigned char)v); return *this; }
	Msg& Short(int v) { return Byte(v).Byte(v >> 8); }
	Msg& Long(int v) { return Short(v).Short(v >> 16); }
	Msg& Str(const char* s) { while (*s) Byte(*s++); return Byte(0); }
};
static Shop::Event Take(Shop& s, const Msg& m, float now = 1) { return s.OnMessage(m.b.data(), (int)m.b.size(), now); }

struct World
{
	Shop s;
	Ui ui;
	arpinv::Model md;
	Thing th[THINGS_MAX];
	int nt = 0;
	ShopLayout L;
	int sw = 1920, sh = 1080;
	void Lay()
	{
		ui.at.canMin = ui.at.canRoll = true;
		nt = BuildThings(md, s, th, THINGS_MAX);
		arpshop::Lay(L, s, nt, ui.at, sw, sh, 1);
	}
	void Click(const IRect& r, float now)
	{
		ui.Press(s, L, th, nt, r.x + r.w / 2, r.y + r.h / 2, now);
		ui.Release(s, L, now);
		Lay();
	}
	std::string Sent()
	{
		std::string t;
		for (int i = 0; i < ui.nout; i++)
			t += std::string(i ? "; " : "") + ui.out[i];
		ui.nout = 0;
		return t;
	}
};

static void Fill(World& w, int goods = 16)
{
	CHECK(Take(w.s, Msg().Byte(1).Byte(1).Byte(0).Byte(3).Byte(5).Long(1240).Str("General Store")) == Shop::EV_OPEN);
	for (int first = 0; first < goods; first += 7)
	{
		const int n = goods - first < 7 ? goods - first : 7;
		Msg m;
		m.Byte(2).Byte(first).Byte(n).Byte(goods);
		for (int i = first; i < first + n; i++)
			m.Short(100 + i).Byte(0).Long(10 + i * 10).Byte(1).Short(50).Str("Thing");
		CHECK(Take(w.s, m) == Shop::EV_LISTS);
	}
	CHECK(w.s.ngoods == goods);
	w.md.open = true;
	w.md.slots = 40;
	w.md.cells[0].kind = 5, w.md.cells[0].n = 20;
	w.md.cells[3].kind = 5, w.md.cells[3].n = 7; // a second stack of the same
	w.md.cells[4].kind = 9, w.md.cells[4].n = 1;
	CHECK(Take(w.s, Msg().Byte(3).Byte(0).Byte(1).Byte(1).Short(5).Short(27).Long(4).Byte(0)) == Shop::EV_LISTS);
	w.Lay();
}

// Guns of one item with different attachments, and an adventure's rolled pieces: what a tile stands for and what a sale takes
static void TestAttach()
{
	auto p = std::make_unique<World>();
	arpinv::Model& md = p->md;
	const int T = arpinv::CELL_ATTACH_TOLD;
	md.open = true;
	md.SetKind(40, 1, "AK-47"), md.SetKind(301, 1, "AK-47 (Fine)", 1), md.SetKind(302, 1, "AK-47 (Worn)", 8);
	auto put = [&](int cell, int kind, int attach) { md.cells[cell].kind = kind, md.cells[cell].n = 1, md.cells[cell].attach = attach; };
	put(0, 40, T | 9), put(3, 40, T | 1), put(5, 40, T), put(6, 301, 0), put(7, 302, 0), put(8, 301, 0);
	Thing th[THINGS_MAX];
	int n = BuildThings(md, p->s, th, THINGS_MAX);
	CHECK(n == 3);                               // two rolled pieces of one gun are two tiles
	CHECK(th[0].n == 3 && th[0].attach == 0);    // they differ: no sign that is not true of all
	CHECK(th[1].item == 301 && th[1].n == 2 && th[1].attach == 1 && th[2].attach == 8);
	CHECK(AttachSold(md, 40, 1) == 0 && AttachSold(md, 40, 2) == 1 && AttachSold(md, 40, 3) == 9 && AttachSold(md, 40, 99) == 9);
	CHECK(AttachSold(md, 302, 1) == 8 && AttachSold(md, 77, 1) == 0 && AttachSold(md, 40, 0) == 0);
	md.cells[3].attach = md.cells[5].attach = T | 9;
	n = BuildThings(md, p->s, th, THINGS_MAX);
	CHECK(n == 3 && th[0].attach == 9);
}

int main()
{
	TestAttach();
	{
		auto p = std::make_unique<World>();
		World& w = *p;
		Fill(w);
		CHECK(w.s.open && w.s.buys && w.s.credits && w.s.tax == 5 && w.s.wallet == 1240 && !strcmp(w.s.who, "General Store"));
		CHECK(w.nt == 2 && w.th[0].item == 5 && w.th[0].n == 27);
		CHECK(w.L.gcols == 6 && w.L.tcols == 5 && w.L.k == 1.0f);

		// a click chooses, and the server is asked how many it can be
		w.Click(w.L.GoodRect(3), 10);
		CHECK(w.ui.mode == 0 && w.ui.row == 3 && w.ui.n == 1 && w.Sent().empty());
		CHECK(w.ui.Sum(w.s) == 40 && w.ui.Most(w.s) == 31);
		w.ui.Tick(w.s, w.th, w.nt, 10.01f);
		CHECK(w.Sent() == "h9shop quote buy 3 1");
		w.ui.Tick(w.s, w.th, w.nt, 10.2f);
		CHECK(w.Sent().empty()); // asked once
		Take(w.s, Msg().Byte(7).Byte(0).Short(3).Short(1).Long(40).Short(12));
		CHECK(w.ui.Most(w.s) == 12);

		// 5: nothing can be ordered before its sum is known
		w.Click(w.L.few[1], 11);
		CHECK(w.ui.n == 5 && w.ui.Sum(w.s) == -1 && !w.ui.Can(w.s, 11));
		w.Click(w.L.order, 11);
		CHECK(w.Sent().empty());
		w.ui.Tick(w.s, w.th, w.nt, 11.05f);
		CHECK(w.Sent().empty()); // the number has not rested yet
		w.ui.Tick(w.s, w.th, w.nt, 11.2f);
		CHECK(w.Sent() == "h9shop quote buy 3 5");
		Take(w.s, Msg().Byte(7).Byte(0).Short(3).Short(5).Long(210).Short(12));
		w.Click(w.L.order, 11.4f);
		CHECK(w.Sent() == "h9shop buy 3 5 210");
		w.Click(w.L.order, 11.5f);
		CHECK(w.Sent().empty()); // one at a time
		CHECK(Take(w.s, Msg().Byte(5).Byte(1).Long(1030).Str("You have bought 5 Thing."), 11.6f) == Shop::EV_ANSWER);
		w.ui.Answered(w.s, 11.6f);
		CHECK(w.s.wallet == 1030 && w.s.done && w.ui.n == 1);

		// typing, the wheel over the card, the slider
		w.ui.KeyDown(w.s, w.L, SK_DIGIT, 1, 12);
		w.ui.KeyDown(w.s, w.L, SK_DIGIT, 2, 12);
		CHECK(w.ui.n == 12);
		w.ui.KeyDown(w.s, w.L, SK_DIGIT, 9, 12);
		CHECK(w.ui.n == w.ui.Most(w.s)); // no more than it can be
		w.ui.KeyDown(w.s, w.L, SK_BACK, 0, 12);
		CHECK(w.ui.n == w.ui.Most(w.s) / 10);
		w.ui.mx = w.L.card.x + 10, w.ui.my = w.L.card.y + 100;
		w.ui.Amount(w.s, 4, 12);
		w.ui.KeyDown(w.s, w.L, SK_WHEEL_UP, 0, 12);
		CHECK(w.ui.n == 5);
		w.ui.Press(w.s, w.L, w.th, w.nt, w.L.slide.x + w.L.slide.w - 1, w.L.slide.y + 5, 12);
		CHECK(w.ui.slide && w.ui.n == w.ui.Most(w.s));
		w.ui.MouseMove(w.s, w.L, w.L.slide.x - 40, w.L.slide.y, 12);
		CHECK(w.ui.n == 1);
		w.ui.Release(w.s, w.L, 12);

		// a double click buys one, whatever number stood there
		w.Click(w.L.GoodRect(6), 20);
		w.ui.Amount(w.s, 3, 20);
		w.Click(w.L.GoodRect(6), 20.2f);
		CHECK(w.Sent() == "h9shop buy 6 1 70");
		w.ui.Answered(w.s, 20.3f);

		// TAB, and his own thing
		w.ui.KeyDown(w.s, w.L, SK_TAB, 0, 21);
		CHECK(w.ui.mode == 1 && !w.ui.Has(w.s));
		w.Click(w.L.ThingRect(0), 21);
		CHECK(w.ui.item == 5 && w.ui.Most(w.s) == 27 && w.ui.Sum(w.s) == 4);
		w.ui.KeyDown(w.s, w.L, SK_ENTER, 0, 21.5f);
		CHECK(w.Sent() == "h9shop sell 5 1 4");
		w.ui.Answered(w.s, 21.6f);
		w.Click(w.L.few[2], 22);
		CHECK(w.ui.n == 27);
		// what he does not buy: no order, no question
		w.Click(w.L.ThingRect(1), 23);
		CHECK(w.ui.item == 9 && !w.ui.Can(w.s, 23));
		w.ui.Tick(w.s, w.th, w.nt, 25);
		w.ui.KeyDown(w.s, w.L, SK_ENTER, 0, 25);
		CHECK(w.Sent().empty());
		// it is gone: no longer chosen
		w.md.cells[4].kind = 0;
		w.Lay();
		w.ui.Tick(w.s, w.th, w.nt, 26);
		CHECK(w.ui.item == 0);

		// dragged onto the shop, and from it
		IRect t = w.L.ThingRect(0);
		w.ui.Press(w.s, w.L, w.th, w.nt, t.x + 5, t.y + 5, 30);
		w.ui.MouseMove(w.s, w.L, w.L.goods.x + 50, w.L.goods.y + 50, 30.1f);
		CHECK(w.ui.DropDoes(w.L) == 2);
		w.ui.Release(w.s, w.L, 30.1f);
		CHECK(w.Sent() == "h9shop sell 5 1 4" && !w.ui.drag);
		w.ui.Answered(w.s, 30.2f);
		t = w.L.GoodRect(0);
		w.ui.Press(w.s, w.L, w.th, w.nt, t.x + 5, t.y + 5, 31);
		w.ui.MouseMove(w.s, w.L, w.L.things.x + 50, w.L.things.y + 50, 31.1f);
		w.ui.Release(w.s, w.L, 31.1f);
		CHECK(w.Sent() == "h9shop buy 0 1 10");
		w.ui.Answered(w.s, 31.2f);
		// dropped anywhere else it does nothing
		w.ui.Press(w.s, w.L, w.th, w.nt, t.x + 5, t.y + 5, 32);
		w.ui.MouseMove(w.s, w.L, 5, 5, 32.1f);
		w.ui.Release(w.s, w.L, 32.1f);
		CHECK(w.Sent().empty());

		// the other rows
		Take(w.s, Msg().Byte(4).Byte(2).Byte(1).Long(0).Str("Rob").Byte(5).Long(350).Str("Pay off your bounties"));
		w.Lay();
		CHECK(w.L.tab[2].w > 0 && w.L.extra[0].w == 0 && w.L.extra[1].w > 0);
		w.Click(w.L.extra[1], 40);
		CHECK(w.Sent() == "h9shop extra 5");
		w.Click(w.L.tab[2], 41);
		CHECK(w.Sent() == "h9shop extra 1");

		// the title's buttons, the title held
		w.Click(w.L.min, 50);
		CHECK(w.ui.wantMin);
		w.Click(w.L.roll, 50);
		CHECK(w.ui.at.rolled && w.L.win.h == 61);
		CHECK(!w.ui.KeyDown(w.s, w.L, SK_DIGIT, 3, 50));
		w.Click(w.L.roll, 50);
		CHECK(!w.ui.at.rolled);
		const int x0 = w.L.win.x;
		w.ui.Press(w.s, w.L, w.th, w.nt, w.L.win.x + 400, w.L.win.y + 20, 51);
		w.ui.MouseMove(w.s, w.L, w.L.win.x + 440, w.L.win.y + 30, 51);
		w.Lay();
		CHECK(w.L.win.x == x0 + 40);
		w.ui.Release(w.s, w.L, 51);
		CHECK(w.ui.KeyDown(w.s, w.L, SK_ESC, 0, 52) && w.ui.wantClose);
		CHECK(Take(w.s, Msg().Byte(6)) == Shop::EV_CLOSE && !w.s.open);
		CHECK(Take(w.s, Msg().Byte(8).Long(5)) == Shop::EV_NONE && w.s.wallet == 1030);
	}
	// every tile can be reached on every screen, and nothing leaves the window
	for (const auto& z : {std::pair<int, int>{1920, 1080}, {2560, 1440}, {3440, 1440}, {1280, 720}, {1280, 1024}, {1024, 768}, {800, 600}, {640, 480}})
	{
		auto p = std::make_unique<World>();
		World& w = *p;
		w.sw = z.first, w.sh = z.second;
		Fill(w, 90);
		const IRect& a = w.L.win;
		CHECK(a.x >= 0 && a.y >= 0 && a.R() <= w.sw && a.B() <= w.sh);
		CHECK(w.L.things.R() < w.L.card.x && w.L.goods.R() < w.L.things.x && w.L.card.R() < a.R() && w.L.goods.B() < a.B() - w.L.S(46));
		CHECK(w.L.tab[0].x > a.x + a.w / 3 && w.L.tab[1].R() < a.R());
		std::vector<bool> seen(90);
		for (int k = 0; k < 40; k++)
		{
			for (int i = 0; i < 90; i++)
			{
				const IRect r = w.L.GoodRect(i);
				if (r.w)
				{
					seen[i] = true;
					CHECK(r.B() <= w.L.goods.B() && w.L.GoodAt(r.x + 1, r.y + 1, 90) == i);
				}
			}
			w.ui.mx = w.L.goods.x + 5, w.ui.my = w.L.goods.y + 5;
			w.ui.KeyDown(w.s, w.L, SK_WHEEL_DOWN, 0, 1);
			w.Lay();
			w.ui.at.gScroll = w.L.firstLine;
		}
		bool all = true;
		for (bool b : seen)
			all = all && b;
		CHECK(all);
	}
	// a gunshop's three lists
	{
		auto p = std::make_unique<World>();
		World& w = *p;
		Take(w.s, Msg().Byte(1).Byte(1).Byte(2).Byte(2).Byte(0).Long(1000).Str("Guns"));
		Msg m;
		m.Byte(2).Byte(0).Byte(4).Byte(4);
		const int list[4] = {1, 1, 2 | 16, 3};
		for (int i = 0; i < 4; i++)
			m.Short(i + 1).Byte(list[i]).Long(100).Byte(1).Short(1).Str("Gun");
		Take(w.s, m);
		w.Lay();
		CHECK(w.L.lines == 6 && w.L.line[0].list == 1 && w.L.line[2].list == 2 && w.L.line[4].list == 3);
		w.Click(w.L.GoodRect(2), 5);
		CHECK(w.ui.row == 2 && !w.ui.Can(w.s, 5)); // no licence
		w.Click(w.L.tab[1], 6);
		CHECK(w.ui.mode == 0); // he buys nothing
	}
	// rubbish in the message
	srand(7);
	for (int k = 0; k < 200000; k++)
	{
		static World w;
		if (k == 0)
			Fill(w);
		unsigned char b[190];
		const int n = rand() % 190;
		for (int i = 0; i < n; i++)
			b[i] = (unsigned char)(rand() & 255);
		if (n)
			b[0] = (unsigned char)(rand() % 9);
		w.s.OnMessage(b, n, 1);
		if (k % 50 == 0)
		{
			w.Lay();
			w.ui.Press(w.s, w.L, w.th, w.nt, rand() % 1920, rand() % 1080, k * 0.1f);
			w.ui.MouseMove(w.s, w.L, rand() % 1920, rand() % 1080, k * 0.1f);
			w.ui.Release(w.s, w.L, k * 0.1f);
			w.ui.Tick(w.s, w.th, w.nt, k * 0.1f);
			CHECK(w.s.ngoods >= 0 && w.s.ngoods <= GOODS_MAX && w.s.noffers <= OFFERS_MAX && w.s.nextras <= EXTRAS_MAX && w.ui.n >= 1 && w.ui.n <= SELL_MOST);
			w.ui.nout = 0;
		}
	}
	printf("%d checks, %d failed\n", g_checks, g_fails);
	return g_fails ? 1 : 0;
}
