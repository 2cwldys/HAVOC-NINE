// ---- H9 windows: the rules alone (h9_windows_calc.h), with no engine ------------------------------------------------------------------------
//   cmake --build <dir> --target windows_test --config Release, then run windows_test
#include "h9_windows_calc.h"

#include <stdlib.h>
#include <string>
#include <vector>

using namespace h9win;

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

struct Screen
{
	int w, h;
};
static const Screen kScreens[] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 1024}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {3840, 2160}};

static bool Whole(const Box& b, const Screen& s)
{
	return b.x >= 0 && b.y >= 0 && b.R() <= s.w && b.B() <= s.h;
}

// The desk with a clock and a screen, and the area the HUD leaves free as H9Vgui_SafeArea gives it
struct Rig
{
	Desk d;
	Screen s;
	float now = 10.0f;
	std::vector<Box> extras;
	explicit Rig(Screen screen) : s(screen) {}
	Box Area() const
	{
		const int top = Max(8, s.h * 15 / 1000);
		return {0, top, s.w, s.h - (60 + 7 * 16 + 10) - top};
	}
	void Frame(bool mouse = false, float dt = 0.016f)
	{
		now += dt;
		d.Frame(s.w, s.h, Area(), extras.data(), (int)extras.size(), now, dt, mouse);
	}
};

static void Places()
{
	for (const Screen& s : kScreens)
		for (int w : {40, 200, s.w / 2, s.w})
			for (int h : {20, 150, s.h / 2, s.h})
				for (int i = 0; i <= 8; i++)
					for (int j = 0; j <= 8; j++)
					{
						const Box b = {(s.w - w) * i / 8, (s.h - h) * j / 8, w, h};
						const Place p = PlaceOf(b, s.w, s.h);
						Box back;
						if (!BoxAt(p, w, h, s.w, s.h, back) || abs(back.x - b.x) > 1 || abs(back.y - b.y) > 1 || !Whole(back, s))
						{
							CHECK(!"a place comes back where it was");
							return;
						}
						// on every other screen it is whole, or it has its own place again
						for (const Screen& t : kScreens)
							if (BoxAt(p, w, h, t.w, t.h, back) && !Whole(back, t) && w <= t.w && h <= t.h)
							{
								CHECK(!"a place on another screen");
								return;
							}
					}
	CHECK(true);

	// by a side it stays by that side, on any screen and while it grows
	Box b;
	Place p = PlaceOf({1920 - 300, 1080 - 200, 300, 200}, 1920, 1080);
	CHECK(p.h == 'r' && p.v == 'b');
	CHECK(BoxAt(p, 340, 260, 1280, 720, b) && b.R() == 1280 && b.B() == 720);
	p = PlaceOf({(1920 - 300) / 2, 40, 300, 200}, 1920, 1080);
	CHECK(p.h == 'c' && BoxAt(p, 500, 200, 1920, 1080, b) && b.x == 710);

	// a window that a smaller screen has no room for at that place has its own place again
	p = {'l', 't', 5000, 1000};
	CHECK(BoxAt(p, 800, 300, 1920, 1080, b) && b.x == 960);
	CHECK(!BoxAt(p, 800, 300, 640, 480, b));
	p = {'l', 't', 20000, 0};
	CHECK(!BoxAt(p, 100, 100, 1920, 1080, b));
	p = {0, 't', 0, 0};
	CHECK(!BoxAt(p, 100, 100, 1920, 1080, b));
	// a little over the side is moved in
	p = {'l', 't', 9000, 0};
	CHECK(BoxAt(p, 200, 100, 1920, 1080, b) && b.R() == 1920);
}

static void Books()
{
	Book a, b;
	a.Clear();
	a.Set("status", {'l', 't', 83, 1200});
	a.Set("ms.stats", {'c', 't', -40, 900});
	char text[TEXT_LEN];
	a.Write(text, sizeof(text));
	CHECK(!strcmp(text, "status=l83t1200 ms.stats=c-40t900"));
	b.Read(text);
	CHECK(b.count == 2 && b.Find("status") && b.Find("status")->y == 1200 && b.Find("ms.stats")->x == -40 && !b.Find("ms"));
	a.Set("status", {'r', 'b', 1, 2});
	CHECK(a.count == 2 && a.Find("status")->h == 'r');

	b.Read("");
	CHECK(b.count == 0);
	b.Read(nullptr);
	CHECK(b.count == 0);
	b.Read("  rubbish status=l1 =l1t1 x=q1t1 y=l1z1 z=l99999t1 w=l1t1junk UP=l1t1 %s%n=l1t1   good=l1t2  ");
	CHECK(b.count == 1 && b.Find("good") && b.Find("good")->y == 2);
	b.Read("averyveryveryverylongnameofawindow=l1t1 ok=r5b6");
	CHECK(b.count == 1 && b.Find("ok"));

	// too many: the one put longest ago goes; the text always fits its cvar
	a.Clear();
	for (int i = 0; i < KEPT_MAX + 5; i++)
	{
		char key[64];
		snprintf(key, sizeof(key), "a.name.as.long.as.it.can.%d", i + 10);
		a.Set(key, {'c', 'b', -10000, -10000});
	}
	CHECK(a.count == KEPT_MAX && !strcmp(a.kept[0].key, "a.name.as.long.as.it.can.15"));
	a.Write(text, sizeof(text));
	b.Read(text);
	CHECK(b.count == KEPT_MAX);
	char small[40];
	a.Write(small, sizeof(small));
	CHECK(strlen(small) < sizeof(small) && !strchr(small, ' '));
}

static void Room()
{
	const Box area = {0, 0, 1000, 800};
	Box out = {0, 0, 0, 0};
	const Box one[] = {{0, 0, 300, 300}};
	CHECK(FindRoom({100, 250, 200, 100}, area, one, 1, out) && out.x == 100 && out.y == 300 + GAP);
	const Box wall[] = {{0, 0, 300, 800}};
	CHECK(FindRoom({100, 250, 200, 100}, area, wall, 1, out) && out.x == 300 + GAP && out.y == 250);
	const Box all[] = {{0, 0, 1000, 800}};
	CHECK(!FindRoom({100, 250, 200, 100}, area, all, 1, out));
	CHECK(!FindRoom({0, 0, 1200, 100}, area, nullptr, 0, out));

	srand(7);
	for (int k = 0; k < 2000; k++)
	{
		Box taken[10];
		const int n = rand() % 10;
		for (int i = 0; i < n; i++)
			taken[i] = {rand() % 900, rand() % 700, 20 + rand() % 300, 20 + rand() % 300};
		const Box want = {rand() % 800, rand() % 600, 30 + rand() % 300, 30 + rand() % 300};
		if (FindRoom(want, area, taken, n, out) && (!Free(out, taken, n) || !(Around(area, out) == area) || out.w != want.w || out.h != want.h))
		{
			CHECK(!"room that is not free");
			return;
		}
	}
	CHECK(true);
}

// The owner's picture: Apollo RP's status panel under the weapon bar at the top left, and the adventure's skills window, which the server puts
// at the left too. No mouse.
static void Picture()
{
	for (const Screen& s : kScreens)
	{
		Rig r(s);
		const float u = s.h / 480.0f;
		const int status = r.d.Add("status", HUD), stats = r.d.Add("ms.stats", MENU);
		const Box wantA = {8, Max(r.Area().y, 32), (int)(150 * u), (int)(130 * u)};
		Box wantB = {16, 0, Min((int)(288 * u), s.w * 45 / 100), Min((int)(250 * u), s.h * 55 / 100)};
		wantB.y = r.Area().y + (r.Area().h - wantB.h) / 2;
		CHECK(Meet(wantA, wantB)); // the two lie over each other today
		Box a = wantA, b = wantB;
		for (int f = 0; f < 10; f++)
		{
			r.Frame();
			a = r.d.Show(status, wantA);
		}
		CHECK(a == wantA);
		for (int f = 0; f < 200; f++)
		{
			r.Frame();
			a = r.d.Show(status, wantA);
			b = r.d.Show(stats, wantB);
			if (f == 0)
				CHECK(!Meet(a, b) || s.h < 600); // from the first frame on
		}
		const Box cross = {s.w / 2 - s.w * 2 / 100, s.h / 2 - s.h * 3 / 100, s.w * 4 / 100, s.h * 6 / 100};
		CHECK(!Meet(a, b));
		CHECK(Whole(a, s) && Whole(b, s) && !Meet(a, cross) && !Meet(b, cross));
		printf("  %dx%d: status %d,%d %dx%d; skills %d,%d %dx%d (its own place %d,%d)\n", s.w, s.h, a.x, a.y, a.w, a.h, b.x, b.y, b.w, b.h, wantB.x, wantB.y);
		// the skills window shuts: the status panel is in its own place
		for (int f = 0; f < 200; f++)
		{
			r.Frame();
			a = r.d.Show(status, wantA);
		}
		CHECK(a == wantA);
		// h9_customvgui 0: both lie where they did
		r.d.on = false;
		r.Frame();
		CHECK(r.d.Show(status, wantA) == wantA && r.d.Show(stats, wantB) == wantB);
	}
}

static void MouseAndOrder()
{
	Rig r({1920, 1080});
	const int status = r.d.Add("status", HUD), stats = r.d.Add("ms.stats", MENU), inv = r.d.Add("inv", WINDOW, GRIP_OWN), use = r.d.Add("use", WINDOW, 30);
	const Box wA = {8, 32, 300, 250}, wB = {600, 100, 300, 250}, wI = {1100, 200, 700, 500};
	auto frame = [&](bool mouse = true) {
		r.Frame(mouse);
		r.d.Show(status, wA);
		r.d.Show(stats, wB);
		if (mouse)
			r.d.Show(inv, wI);
	};
	frame();
	frame();
	CHECK(r.d.focus == inv && r.d.Lit(-1) == inv);

	// a click that does not move takes the focus, and the panel stays unplaced
	int hit;
	CHECK(r.d.Press(50, 60, hit) && hit == status && r.d.drag == status && r.d.focus == status);
	r.d.Move(52, 61);
	frame();
	CHECK(r.d.Get(status).box == wA);
	r.d.Release();
	CHECK(!r.d.changed && r.d.book.count == 0 && r.d.Lit(-1) == status);

	// a drag moves it live, the light with it; it is kept when let go
	CHECK(r.d.Press(50, 60, hit));
	for (int k = 1; k <= 20; k++)
	{
		r.d.Move(50 + k * 20, 60 + k * 10);
		frame();
		const Box b = r.d.Get(status).box;
		if (b.x != 8 + k * 20 || b.y != 32 + k * 10)
		{
			CHECK(!"the panel follows the mouse");
			break;
		}
	}
	CHECK(r.d.Lit(-1) == status && r.d.Over(status, stats));
	CHECK(r.d.Get(stats).box == wB); // nothing moves by itself meanwhile
	r.d.Release();
	CHECK(r.d.changed && r.d.Placed(status) && r.d.book.Find("status"));
	frame();
	CHECK(abs(r.d.Get(status).box.x - 408) <= 1 && abs(r.d.Get(status).box.y - 232) <= 1);
	// over the screen's side it stops whole
	r.d.Press(500, 300, hit);
	CHECK(hit == status || hit == stats);
	r.d.Release();

	// a press on the window with its own mouse is that window's, and it comes to the front
	CHECK(!r.d.Press(1200, 300, hit) && hit == inv && r.d.drag < 0 && r.d.focus == inv);
	CHECK(!r.d.Press(1000, 900, hit) && hit == -1 && r.d.focus == inv); // beside everything
	// and one held by its heading: the heading moves it, its rows are its own
	r.Frame(true);
	r.d.Show(use, {900, 600, 200, 200});
	r.d.Show(inv, wI);
	CHECK(r.d.Press(950, 610, hit) && hit == use);
	r.d.Release();
	CHECK(!r.d.Press(950, 700, hit) && hit == use);

	// the top one of two has the click
	Rig q({1920, 1080});
	const int p1 = q.d.Add("a", HUD), p2 = q.d.Add("b", HUD);
	q.d.book.Read("a=l500t500 b=l600t600");
	auto two = [&]() {
		q.Frame(true);
		q.d.Show(p1, {0, 0, 300, 300});
		q.d.Show(p2, {400, 0, 300, 300});
	};
	two();
	const Box a = q.d.Get(p1).box;
	q.d.Press(a.x + 5, a.y + 5, hit);
	CHECK(hit == p1);
	q.d.Release();
	CHECK(q.d.At(a.x + 150, a.y + 150) == p1);
	const Box b = q.d.Get(p2).box;
	q.d.Press(b.R() - 5, b.B() - 5, hit);
	CHECK(hit == p2);
	q.d.Release();
	CHECK(q.d.At(a.x + 150, a.y + 150) == p2);
	// held far past the corner it stays on the screen
	q.d.Press(b.R() - 5, b.B() - 5, hit);
	q.d.Move(9000, 9000);
	two();
	CHECK(q.d.Get(p2).box.R() == 1920 && q.d.Get(p2).box.B() == 1080);
	// the mouse is gone (the window shut while the button was down): it is let go where it is
	q.Frame(false);
	CHECK(q.d.drag < 0 && q.d.focus < 0 && q.d.Placed(p2));

	// the reset
	q.d.ResetPlaces();
	two();
	CHECK(q.d.book.count == 0 && !q.d.Placed(p1) && q.d.changed);
	for (int f = 0; f < 200; f++)
		two();
	CHECK((q.d.Get(p1).box == Box{0, 0, 300, 300}) && (q.d.Get(p2).box == Box{400, 0, 300, 300}));
}

static void Resolution()
{
	// put in the corner of a large screen, then a small one and back
	Rig r({2560, 1440});
	const int id = r.d.Add("status", HUD);
	r.d.book.Set("status", PlaceOf({1800, 900, 300, 250}, 2560, 1440));
	r.Frame();
	const Box big = r.d.Show(id, {8, 32, 300, 250});
	CHECK(big.x >= 1799 && big.x <= 1801);
	for (const Screen& s : kScreens)
	{
		r.s = s;
		r.Frame();
		const Box b = r.d.Show(id, {8, 32, 300, 250});
		CHECK(Whole(b, s) && r.d.Placed(id));
	}
	// the place of a wide window lies off a small screen: its own place, and the book still has the other for the large one
	r.d.book.Read("status=l6000t2000");
	r.s = {640, 480};
	r.Frame();
	r.now += 1.0f;
	r.Frame();
	CHECK((r.d.Show(id, {8, 32, 600, 250}) == Box{8, 32, 600, 250}) && !r.d.Placed(id));
	r.s = {2560, 1440};
	r.Frame();
	CHECK(r.d.Show(id, {8, 32, 600, 250}).x == 1536);
}

static void Rules()
{
	// a window that has no room anywhere stays in its own place, and the panels at the side make room for it
	Rig r({1280, 720});
	const int status = r.d.Add("status", HUD), big = r.d.Add("ms.char", MENU);
	const Box wA = {8, 32, 200, 180}, wB = {220, 40, 1040, 480};
	for (int f = 0; f < 3; f++)
	{
		r.Frame();
		r.d.Show(status, wA);
		r.d.Show(big, wB);
	}
	CHECK(r.d.Get(status).box == wA && r.d.Get(big).box == wB);
	const Box wC = {8, 40, 1040, 480};
	for (int f = 0; f < 200; f++)
	{
		r.Frame();
		r.d.Show(status, wA);
		r.d.Show(big, wC);
	}
	CHECK(!Meet(r.d.Get(status).box, r.d.Get(big).box));

	// two windows of one group lie as they are given, beside each other
	Rig g({1280, 720});
	const int a = g.d.Add("inv", WINDOW, GRIP_OWN, 1), b = g.d.Add("trade", WINDOW, GRIP_OWN, 1), h = g.d.Add("status", HUD);
	g.Frame();
	g.d.Show(h, {8, 32, 200, 180});
	CHECK((g.d.Show(a, {300, 100, 300, 300}) == Box{300, 100, 300, 300}));
	CHECK((g.d.Show(b, {500, 100, 300, 300}) == Box{500, 100, 300, 300}));
	CHECK(g.d.Over(b, a));
	g.d.Raise(a);
	CHECK(g.d.Over(a, b) && g.d.Over(b, h));

	// one that looks for room with the window beside it, as one; the panel at the left does not lie under either
	Rig t({1280, 720});
	const int ti = t.d.Add("inv", WINDOW, GRIP_OWN, 1), tt = t.d.Add("trade", WINDOW, GRIP_OWN, 1), th = t.d.Add("status", HUD);
	for (int f = 0; f < 100; f++)
	{
		t.Frame(true);
		const Box both = {150, 150, 900, 300}, at = t.d.Show(ti, both);
		const int dx = at.x - both.x, dy = at.y - both.y;
		t.d.Is(ti, {150 + dx, 150 + dy, 440, 300});
		t.d.Show(tt, {602 + dx, 150 + dy, 448, 300}, 2);
		t.d.Show(th, {8, 120, 200, 180});
	}
	const Box bi = t.d.Get(ti).box, bt = t.d.Get(tt).box, bh = t.d.Get(th).box;
	CHECK(bt.x - bi.x == 452 && bt.y == bi.y && !Meet(bi, bh) && !Meet(bt, bh) && !Meet(bi, bt));
	// the player has put the first one over the second one's own place: that one finds room beside it
	t.d.Put(ti, {600, 100, 440, 300});
	t.now += 1.0f;
	for (int f = 0; f < 3; f++)
	{
		t.Frame(true);
		t.d.Show(ti, {150, 150, 440, 300});
		t.d.Show(tt, {602, 150, 448, 300});
	}
	CHECK(t.d.Get(ti).box.x == 600 && !Meet(t.d.Get(ti).box, t.d.Get(tt).box));

	// a note that a window pushed aside goes back to its own place once the window has closed, while it stays up itself (the
	// look-at plaque under an inventory)
	Rig n({1280, 720});
	const int note = n.d.Add("note", NOTE), inv = n.d.Add("inv", WINDOW, GRIP_OWN);
	const Box wNote = {540, 400, 200, 40}, wInv = {440, 300, 400, 300};
	for (int f = 0; f < 60; f++)
	{
		n.Frame(true);
		n.d.Show(inv, wInv);
		n.d.Show(note, wNote);
	}
	CHECK(!Meet(n.d.Get(note).box, n.d.Get(inv).box));
	for (int f = 0; f < 120; f++)
	{
		n.Frame();
		n.d.Show(note, wNote);
	}
	CHECK(n.d.Get(note).box == wNote);

	// new room is clear of what TS's HUD draws there
	Rig e({1280, 720});
	e.extras = {{0, 0, 640, 100}};
	const int p1 = e.d.Add("a", HUD), p2 = e.d.Add("b", MENU);
	e.Frame();
	e.d.Show(p1, {8, 110, 300, 100});
	const Box b2 = e.d.Show(p2, {8, 120, 300, 90});
	CHECK(!Meet(b2, e.extras[0]) && !Meet(b2, {8, 110, 300, 100}));

	// more names than there are places: H9's own stay
	Desk d;
	for (int i = 0; i < WINS_MAX + 30; i++)
	{
		char key[16];
		snprintf(key, sizeof(key), "k%d", i);
		const int id = d.Add(key, MENU);
		CHECK(id >= 0 && id < WINS_MAX && !strcmp(d.Get(id).key, key));
	}
	CHECK(!strcmp(d.Get(0).key, "k0") && d.Add("k3", HUD) == 3);

	// a storm: many panels that change their sizes, always on the screen and none by itself on the crosshair
	srand(11);
	for (const Screen& s : kScreens)
	{
		Rig w(s);
		int ids[12];
		Box want[12];
		for (int i = 0; i < 12; i++)
		{
			char key[16];
			snprintf(key, sizeof(key), "p%d", i);
			ids[i] = w.d.Add(key, 1 + i % 4);
		}
		bool good = true;
		for (int f = 0; f < 3000; f++)
		{
			if (f % 100 == 0)
				for (Box& b : want)
				{
					b.w = 30 + rand() % (s.w / 4);
					b.h = 20 + rand() % (s.h / 4);
					b.x = rand() % (s.w - b.w);
					b.y = rand() % (s.h - b.h);
				}
			w.Frame(true);
			for (int i = 0; i < 12; i++)
				if ((f / 100 + i) % 3)
				{
					const Box b = w.d.Show(ids[i], want[i]);
					good = good && Whole(b, s);
				}
			int hit;
			if (f % 37 == 0)
				w.d.Press(rand() % s.w, rand() % s.h, hit);
			else if (f % 37 == 20)
				w.d.Release();
			else
				w.d.Move(rand() % s.w, rand() % s.h);
		}
		CHECK(good);
	}
}

static void Light()
{
	// to another window without a jump, and then on it exactly, also while it moves
	Follow f;
	f.Out();
	const Box a = {100, 100, 300, 200}, b = {1200, 600, 500, 300};
	CHECK(f.Step(1, a, 0.016f) == a);
	Box last = a;
	bool smooth = true;
	for (int i = 0; i < 120; i++)
	{
		const Box n = f.Step(2, b, 0.016f);
		smooth = smooth && abs(n.x - last.x) <= 1100 * 0.16f && abs(n.y - last.y) <= 500 * 0.16f && n.x >= last.x;
		last = n;
	}
	CHECK(smooth && last == b);
	for (int i = 0; i < 50; i++)
	{
		const Box m = {1200 - i * 15, 600 - i * 5, 500, 300};
		CHECK(f.Step(2, m, 0.016f) == m);
	}
	f.Out();
	CHECK(f.Step(3, b, 0.016f) == b);

	// the shape: never on the window, from the wrist to its edge, on every side
	const int sx = 900, sy = 700;
	const Box wins[] = {{700, 100, 400, 300}, {50, 100, 300, 200}, {50, 600, 300, 250}, {1400, 650, 300, 200}, {800, 900, 300, 150}, {1300, 50, 500, 300}, {0, 690, 200, 12}};
	for (const Box& w : wins)
	{
		int n = 0, near_ = 1 << 30, away = 1 << 30;
		bool off = true, fine = true;
		Beam(sx, sy, w, 1920 / 9, 1.0f, [&](int x, int y, int bw, int bh, int al) {
			const Box s = {x, y, bw, bh};
			n++;
			off = off && !Meet(s, w);
			fine = fine && bw > 0 && bh > 0 && al > 0 && al <= 26;
			const int gx = Max(0, Max(w.x - s.R(), s.x - w.R())), gy = Max(0, Max(w.y - s.B(), s.y - w.B()));
			near_ = Min(near_, Max(gx, gy));
			const int ax = Max(0, Max(sx - s.R(), s.x - sx)), ay = Max(0, Max(sy - s.B(), s.y - sy));
			away = Min(away, Max(ax, ay));
		});
		CHECK(n > 20 && n < 600 && off && fine && near_ <= 2 && away <= 4);
	}
	int n = 0;
	auto count = [&](int, int, int, int, int) { n++; };
	Beam(800, 200, wins[0], 200, 1.0f, count); // the wrist is behind the window
	Beam(700, 405, wins[0], 200, 1.0f, count); // and just at its edge
	CHECK(n == 0);
}

// The corner that changes the size of a square window
static void Sizes()
{
	for (const Screen& s : kScreens)
		for (int put = 0; put < 3; put++) // in its own corner, put at the right side, put at the bottom right
		{
			Rig r(s);
			const int id = r.d.Add("radar", PART);
			int side = 100, hit;
			Box b;
			auto draw = [&](bool mouse) {
				r.Frame(mouse);
				r.d.Corner(id, 20);
				if (r.d.size == id)
					side = Clamp(r.d.side, 60, 200);
				b = r.d.Show(id, {10, 10, side, side});
			};
			draw(true);
			if (put)
				r.d.Put(id, {s.w - 120, put == 2 ? s.h - 120 : 40, side, side});
			draw(true);
			const Box was = b;
			CHECK(r.d.Press(b.x + 50, b.y + 50, hit) && r.d.drag == id && r.d.size < 0); // its middle still moves it
			r.d.Release();
			CHECK(r.d.Press(b.R() - 3, b.B() - 3, hit) && hit == id && r.d.size == id && r.d.drag < 0);
			draw(true);
			CHECK(b == was); // a press alone changes nothing
			r.d.Move(was.R() - 3 + 15, was.B() - 3 + 15);
			draw(true);
			CHECK(b.x == was.x && b.y == was.y && b.w == b.h && b.w == 115);
			r.d.Move(s.w * 2, s.h * 2);
			draw(true);
			CHECK(Whole(b, s) && b.x == was.x && b.y == was.y && b.w > 100);
			r.d.Move(was.x - 500, was.y - 500);
			draw(true);
			CHECK(b.w == 60 && b.x == was.x && b.y == was.y);
			r.d.Release();
			CHECK(r.d.size < 0 && r.d.Placed(id) == (put > 0));
			draw(true);
			CHECK(b.w == 60 && abs(b.x - was.x) <= 1 && abs(b.y - was.y) <= 1); // it stays where it was let go
			CHECK(r.d.Press(b.R() - 3, b.B() - 3, hit) && r.d.size == id);
			draw(false); // the mouse goes back to the game
			CHECK(r.d.size < 0);
			r.d.Forget(id);
			for (int i = 0; i < 90; i++) // it glides back
				draw(false);
			CHECK(!r.d.Placed(id) && b.x == 10 && b.y == 10);
		}
}

int main()
{
	Places();
	Sizes();
	Books();
	Room();
	Picture();
	MouseAndOrder();
	Resolution();
	Rules();
	Light();
	printf("windows_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
