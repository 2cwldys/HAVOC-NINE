// The Strategy notices alone (h9_stnote_calc.h, h9_stnote_draw.h): H9StNote byte by byte, the merges ("x3"), the rate and its "more" toast,
// the full stack giving way, the history, the sounds, the timing, the wrap of the detail, the icons, and the column on the screen clear of
// the radar, the crosshair, the panels at the top right, the Strategy window and the commander's view, at 800x600 to 2560x1440.
//   cl /std:c++17 /EHsc /I.. stnote_test.cpp && stnote_test.exe
#include "../h9_stnote_calc.h"
#include "../h9_stsum_v2.h"
#include "../h9_stnote_draw.h"
#include "../h9_commander_calc.h"

#include <stdio.h>
#include <string.h>
#include <new>
#include <string>
#include <vector>

static int g_fail = 0, g_pass = 0;
#define CHECK(c)                                                              \
	do                                                                        \
	{                                                                         \
		if (c)                                                                \
			g_pass++;                                                         \
		else                                                                  \
		{                                                                     \
			g_fail++;                                                         \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);              \
		}                                                                     \
	} while (0)

using namespace h9note;

// a message as ts_strategy's st_notify writes it
static std::vector<unsigned char> Msg(int kind, int flags, int side, const char* title, const char* detail, const char* plural)
{
	std::vector<unsigned char> b;
	b.push_back(OP_NOTE);
	b.push_back((unsigned char)kind);
	b.push_back((unsigned char)flags);
	b.push_back((unsigned char)side);
	for (const char* s : {title, detail, plural})
	{
		for (const char* p = s; *p; p++)
			b.push_back((unsigned char)*p);
		b.push_back(0);
	}
	return b;
}

static Note N(int kind, int flags, int side, const char* title, const char* detail = "", const char* plural = "")
{
	Note n;
	memset(&n, 0, sizeof(n));
	n.kind = kind;
	n.flags = flags;
	n.side = side;
	Copy(n.title, sizeof(n.title), title);
	Copy(n.detail, sizeof(n.detail), detail);
	Copy(n.plural, sizeof(n.plural), plural);
	return n;
}

static int Shown(const Feed& f, float now)
{
	int o[SHOW_MAX];
	return f.Order(now, o);
}

static const Toast* FindTitle(const Feed& f, const char* title, float now)
{
	for (const Toast& t : f.t)
		if (t.Alive(now) && 0 == strcmp(t.note.title, title))
			return &t;
	return nullptr;
}

static void TestParse()
{
	int op;
	Note n;
	auto m = Msg(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our Buggy was destroyed.", "# of our vehicles destroyed");
	CHECK(Parse(m.data(), (int)m.size(), op, n));
	CHECK(op == OP_NOTE && n.kind == K_VEHICLE && n.Level() == LEVEL_WARN && n.side == 1);
	CHECK(0 == strcmp(n.title, "Vehicle lost") && 0 == strcmp(n.detail, "Our Buggy was destroyed.") && 0 == strcmp(n.plural, "# of our vehicles destroyed"));
	// cut short: refused
	CHECK(!Parse(m.data(), (int)m.size() - 1, op, n));
	CHECK(!Parse(m.data(), 3, op, n));
	CHECK(!Parse(nullptr, 10, op, n));
	CHECK(!Parse(m.data(), 0, op, n));
	// out of range
	auto k = Msg(K_MORE, 0, 0, "x", "", "");
	CHECK(!Parse(k.data(), (int)k.size(), op, n)); // the client's own kind is never the server's
	k = Msg(200, 0, 0, "x", "", "");
	CHECK(!Parse(k.data(), (int)k.size(), op, n));
	k = Msg(K_INFO, 3, 0, "x", "", "");
	CHECK(!Parse(k.data(), (int)k.size(), op, n)); // level 3
	k = Msg(K_INFO, 16, 0, "x", "", "");
	CHECK(!Parse(k.data(), (int)k.size(), op, n)); // unknown flag
	k = Msg(K_INFO, 0, 5, "x", "", "");
	CHECK(!Parse(k.data(), (int)k.size(), op, n)); // side 5
	k = Msg(K_INFO, 0, 0, "", "detail", "");
	CHECK(!Parse(k.data(), (int)k.size(), op, n)); // no title
	k = Msg(K_INFO, LEVEL_ALERT | F_GOOD | F_PERSONAL, 2, "ok", "", "");
	CHECK(Parse(k.data(), (int)k.size(), op, n) && n.Level() == LEVEL_ALERT && (n.flags & F_GOOD) && (n.flags & F_PERSONAL));
	// clear
	unsigned char c[1] = {OP_CLEAR};
	CHECK(Parse(c, 1, op, n) && op == OP_CLEAR);
	unsigned char bad[1] = {9};
	CHECK(!Parse(bad, 1, op, n));
	// too long a message, too long strings cut, control bytes made '?'
	std::vector<unsigned char> big(MSG_MAX + 1, 'a');
	CHECK(!Parse(big.data(), (int)big.size(), op, n));
	std::string longTitle(80, 'T');
	k = Msg(K_INFO, 0, 0, longTitle.c_str(), "a\x01" "b", "");
	CHECK(Parse(k.data(), (int)k.size(), op, n) && (int)strlen(n.title) == TITLE_LEN - 1 && 0 == strcmp(n.detail, "a?b"));
}

static void TestMerge()
{
	Feed f;
	float now = 10.0f;
	f.Push(N(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our Buggy was destroyed.", "# of our vehicles destroyed"), now);
	f.Push(N(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our Tank was destroyed.", "# of our vehicles destroyed"), now + 0.5f);
	const int snd = f.Push(N(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our APC was destroyed.", "# of our vehicles destroyed"), now + 1.0f);
	CHECK(Shown(f, now + 1.0f) == 1);
	const Toast* t = FindTitle(f, "Vehicle lost", now + 1.0f);
	CHECK(t && t->count == 3 && 0 == strcmp(t->shown, "3 of our vehicles destroyed"));
	CHECK(snd == SND_NONE); // a merge is quiet
	CHECK(f.merged == 2 && f.received == 3);
	// the hold counts from the last merge
	CHECK(t && t->Alive(now + 1.0f + HoldFor(LEVEL_WARN, 0)));
	// no plural: the latest detail
	Feed g;
	g.Push(N(K_ZONE, LEVEL_INFO, 2, "Zone taken", "Insurgents took zone A."), now);
	g.Push(N(K_ZONE, LEVEL_INFO, 2, "Zone taken", "Insurgents took zone B."), now + 0.2f);
	t = FindTitle(g, "Zone taken", now + 0.2f);
	CHECK(t && t->count == 2 && 0 == strcmp(t->shown, "Insurgents took zone B."));
	// another side or kind is another toast
	g.Push(N(K_ZONE, LEVEL_INFO, 1, "Zone taken", "We took zone C."), now + 0.3f);
	CHECK(Shown(g, now + 0.3f) == 2);
	// a higher level raises the toast and is heard
	Feed h;
	h.Push(N(K_ATTACK, LEVEL_WARN, 1, "Under attack", "Barracks"), now);
	const int s2 = h.Push(N(K_ATTACK, LEVEL_ALERT, 1, "Under attack", "Factory"), now + 2.0f);
	t = FindTitle(h, "Under attack", now + 2.0f);
	CHECK(t && t->note.Level() == LEVEL_ALERT && t->count == 2 && s2 == SND_ALERT);
	// a lower one does not lower it
	h.Push(N(K_ATTACK, LEVEL_INFO, 1, "Under attack", "Depot"), now + 2.5f);
	t = FindTitle(h, "Under attack", now + 2.5f);
	CHECK(t && t->note.Level() == LEVEL_ALERT && t->count == 3);
	// once fading it is not merged into: a new toast comes
	Feed q;
	q.Push(N(K_SQUAD, LEVEL_INFO, 1, "Squad ready"), 0.0f);
	const float late = HoldFor(LEVEL_INFO, 0) + 0.1f;
	q.Push(N(K_SQUAD, LEVEL_INFO, 1, "Squad ready"), late);
	CHECK(Shown(q, late) == 2);
}

static void TestRate()
{
	Feed f;
	f.maxShown = 6;
	const float now = 50.0f;
	const char* titles[] = {"A", "B", "C", "D", "E"};
	int sounds = 0;
	for (int i = 0; i < 5; i++)
		sounds += f.Push(N(K_INFO, LEVEL_INFO, 1, titles[i]), now) != SND_NONE;
	// three toasts, the other two in one "more" toast
	CHECK(Shown(f, now) == 4);
	const Toast* more = FindTitle(f, "MORE NOTICES", now);
	CHECK(more && more->count == 2 && more->note.kind == K_MORE);
	CHECK(more && strstr(more->shown, "+2 more") && strstr(more->shown, "E"));
	CHECK(f.limited == 2);
	CHECK(sounds == 1); // one sound for a burst at one moment (the gap)
	// every one is in the history
	CHECK(f.nHist == 5 && f.unseen == 5);
	// an alert never waits
	f.Push(N(K_LANCE, LEVEL_ALERT, 2, "Orbital strike"), now);
	CHECK(FindTitle(f, "Orbital strike", now) != nullptr);
	// the tokens come back
	f.Push(N(K_INFO, LEVEL_INFO, 1, "F"), now + REFILL + 0.01f);
	CHECK(FindTitle(f, "F", now + REFILL + 0.01f) != nullptr);
	f.Push(N(K_INFO, LEVEL_INFO, 1, "G"), now + REFILL + 0.02f);
	CHECK(FindTitle(f, "G", now + REFILL + 0.02f) == nullptr);
	// a personal note does not spend the side's tokens and is not held back
	Feed p;
	for (int i = 0; i < 3; i++)
		p.Push(N(K_INFO, LEVEL_INFO, 1, titles[i]), now);
	p.Push(N(K_DENIED, LEVEL_INFO | F_PERSONAL, 0, "Cannot build"), now);
	CHECK(FindTitle(p, "Cannot build", now) != nullptr);
	CHECK(p.tokens < 1.0f);
	// opening the history: seen, and the "more" toast goes
	f.Seen(now + 2.0f);
	CHECK(f.unseen == 0 && f.heldBack == 0);
	const Toast* m2 = FindTitle(f, "MORE NOTICES", now + 2.0f + FADE_QUICK + 0.01f);
	CHECK(m2 == nullptr);
}

static void TestFull()
{
	Feed f;
	f.maxShown = 2;
	float now = 0.0f;
	f.Push(N(K_INFO, LEVEL_INFO, 1, "old"), now);
	f.Push(N(K_INFO, LEVEL_INFO, 1, "newer"), now + 0.1f);
	f.Push(N(K_ATTACK, LEVEL_WARN, 1, "warn"), now + 0.2f);
	// the oldest of the lowest gives way, fading quickly
	const Toast* old = FindTitle(f, "old", now + 0.2f);
	CHECK(old && old->dyingAt >= 0.0f);
	CHECK(FindTitle(f, "old", now + 0.2f + FADE_QUICK + 0.01f) == nullptr);
	CHECK(f.Live(now + 0.2f) == 2);
	// two alerts: an info note gives way to them, into "more"
	Feed g;
	g.maxShown = 2;
	g.Push(N(K_LANCE, LEVEL_ALERT, 2, "a1"), now);
	g.Push(N(K_ATTACK, LEVEL_ALERT, 1, "a2"), now);
	g.Push(N(K_INFO, LEVEL_INFO, 1, "small"), now + 3.0f);
	CHECK(FindTitle(g, "small", now + 3.0f) == nullptr);
	CHECK(g.nHist == 3);
	// never more than SHOW_MAX slots, whatever comes
	Feed h;
	h.maxShown = 6;
	char t[8];
	for (int i = 0; i < 40; i++)
	{
		snprintf(t, sizeof(t), "a%d", i);
		h.Push(N(K_ATTACK, LEVEL_ALERT, 1, t), (float)i * 0.01f);
	}
	CHECK(Shown(h, 0.4f) <= SHOW_MAX);
	CHECK(h.nHist == HISTORY);
	CHECK(0 == strcmp(h.hist[0].note.title, "a39"));
}

static void TestHistory()
{
	Feed f;
	f.Push(N(K_ZONE, LEVEL_INFO, 2, "Zone lost", "Zone A"), 0.0f);
	f.Push(N(K_ZONE, LEVEL_INFO, 2, "Zone lost", "Zone B"), 10.0f);
	CHECK(f.nHist == 1 && f.hist[0].count == 2 && 0 == strcmp(f.hist[0].note.detail, "Zone B"));
	f.Push(N(K_ZONE, LEVEL_INFO, 2, "Zone lost", "Zone C"), 10.0f + HISTORY_MERGE + 1.0f);
	CHECK(f.nHist == 2 && f.hist[0].count == 1);
	f.Push(N(K_RESEARCH, LEVEL_INFO, 1, "Research done"), 40.0f);
	CHECK(f.nHist == 3 && 0 == strcmp(f.hist[0].note.title, "Research done"));
	CHECK(f.unseen == 3);
	f.Clear();
	CHECK(f.nHist == 0 && Shown(f, 40.0f) == 0);
}

static void TestSounds()
{
	Feed f;
	CHECK(f.Push(N(K_INFO, LEVEL_INFO, 1, "a"), 0.0f) == SND_INFO);
	CHECK(f.Push(N(K_INFO, LEVEL_INFO, 1, "b"), 0.1f) == SND_NONE); // within the gap
	CHECK(f.Push(N(K_LANCE, LEVEL_ALERT, 1, "c"), 0.15f) == SND_ALERT); // an alert always
	CHECK(f.Push(N(K_ZONE, LEVEL_WARN, 1, "d"), 2.0f) == SND_WARN);
	CHECK(f.Push(N(K_ZONE, LEVEL_INFO | F_GOOD, 1, "e"), 4.0f) == SND_GOOD);
}

static void TestTiming()
{
	Feed f;
	f.Push(N(K_INFO, LEVEL_INFO, 0, "x"), 1.0f);
	const Toast& t = f.t[0];
	CHECK(Alpha(t, 1.0f) == 0.0f);
	CHECK(Alpha(t, 1.0f + RISE) > 0.99f);
	CHECK(Alpha(t, 1.0f + HoldFor(0, 0)) > 0.99f);
	CHECK(Alpha(t, 1.0f + HoldFor(0, 0) + FADE * 0.5f) < 0.6f);
	CHECK(!t.Alive(1.0f + HoldFor(0, 0) + FADE + 0.01f));
	CHECK(SlideIn(t, 1.0f) == 0.0f && SlideIn(t, 1.0f + RISE) > 0.99f);
	CHECK(LifeLeft(t, 1.0f) > 0.99f && LifeLeft(t, 1.0f + HoldFor(0, 0)) < 0.01f);
	CHECK(Flash(t, 1.0f) > 0.9f && Flash(t, 2.0f) == 0.0f);
	CHECK(Follow(-1.0f, 50.0f, 0.016f) == 50.0f);
	const float y = Follow(0.0f, 50.0f, 0.016f);
	CHECK(y > 0.0f && y < 50.0f);
	float z = 0.0f;
	for (int i = 0; i < 60; i++)
		z = Follow(z, 50.0f, 0.016f);
	CHECK(z == 50.0f);
	char a[12];
	Age(a, sizeof(a), 12.4f);
	CHECK(0 == strcmp(a, "12s"));
	Age(a, sizeof(a), 125.0f);
	CHECK(0 == strcmp(a, "2m"));
	// the hold of each priority grows with it; a personal note is short
	CHECK(HoldFor(LEVEL_INFO, 0) < HoldFor(LEVEL_WARN, 0) && HoldFor(LEVEL_WARN, 0) < HoldFor(LEVEL_ALERT, 0));
	CHECK(HoldFor(LEVEL_INFO, F_PERSONAL) < HoldFor(LEVEL_INFO, 0));
}

static int Measure8(const char* s)
{
	return 8 * (int)strlen(s);
}

static void TestWrapAndIcons()
{
	char rows[2][DETAIL_LEN];
	int n = Wrap("Our Vehicle Factory is under attack near zone C.", 160, rows, 2, Measure8);
	CHECK(n == 2);
	CHECK(Measure8(rows[0]) <= 160 && Measure8(rows[1]) <= 160);
	CHECK(0 == strcmp(rows[0], "Our Vehicle Factory"));
	CHECK(strstr(rows[1], "..") != nullptr); // more than two rows: the last ends in ".."
	n = Wrap("short", 160, rows, 2, Measure8);
	CHECK(n == 1 && 0 == strcmp(rows[0], "short"));
	n = Wrap("", 160, rows, 2, Measure8);
	CHECK(n == 0);
	n = Wrap("Averyveryveryverylongwordwithoutspaces", 80, rows, 2, Measure8);
	CHECK(n == 2 && Measure8(rows[0]) <= 80 && Measure8(rows[1]) <= 80);
	for (int k = 0; k < K_COUNT; k++)
	{
		const Icon& ic = IconOf(k);
		int dots = 0;
		for (int r = 0; r < ICON_DOTS; r++)
		{
			CHECK((int)strlen(ic.rows[r]) == ICON_DOTS);
			for (const char* p = ic.rows[r]; *p; p++)
				dots += *p == '#';
		}
		CHECK(dots > 8);
	}
	char out[DETAIL_LEN];
	Note p = N(K_VEHICLE, 0, 1, "t", "d", "# of our vehicles destroyed (#)");
	h9note::Shown(out, sizeof(out), p, 4);
	CHECK(0 == strcmp(out, "4 of our vehicles destroyed (4)"));
	h9note::Shown(out, sizeof(out), p, 1);
	CHECK(0 == strcmp(out, "d"));
}

static bool Overlap(const Rect& a, const Rect& b)
{
	return a.x < b.R() && b.x < a.R() && a.y < b.B() && b.y < a.B();
}

// The stack's rects for n toasts of `rows` rows each in the column.
static std::vector<Rect> StackRects(const Metrics& m, const Column& c, int n, int rows, int& hidden)
{
	int r[SHOW_MAX], ys[SHOW_MAX];
	bool compact[SHOW_MAX];
	for (int i = 0; i < n; i++)
		r[i] = rows;
	const int shown = Stack(m, c, r, n, ys, compact, hidden);
	std::vector<Rect> out;
	for (int i = 0; i < shown; i++)
		out.push_back(MakeRect(c.x, c.y + ys[i], c.w, ToastH(m, rows, compact[i])));
	return out;
}

static void TestLayout()
{
	const int sizes[][2] = {{1920, 1080}, {2560, 1440}, {1280, 720}, {800, 600}, {1024, 768}, {1600, 900}};
	for (auto& sz : sizes)
	{
		const int W = sz[0], H = sz[1];
		const int ch = H >= 1000 ? 16 : 14;
		const Metrics m = MetricsFor(W, H, ch, 1.0f);
		CHECK(m.minW <= m.width && m.width <= W * 36 / 100 + 1 && m.width >= 200);
		CHECK(m.icon >= m.ipx * ICON_DOTS && m.ipx >= 1);
		// the radar as h9_strategy_calc.h PlaceRadar puts it (22% of the height, 10 px in), and the waiting list under it at the right
		const int d = H * 22 / 100;
		const Rect radar = MakeRect(W - 10 - d, 10, d + 1, d + 1);
		const Rect wait = MakeRect(W - 10 - W * 20 / 100, d - 20, W * 20 / 100, H * 10 / 100);
		Scene sc;
		OnFoot(sc, W, H, &radar, radar.x - 12);
		sc.Avoid(wait);
		const Column c = Place(sc, m);
		CHECK(c.ok);
		CHECK(c.x >= 0 && c.x + c.w <= W && c.y >= 0 && c.bottom <= H);
		CHECK(c.w == m.width);
		int hidden = 0;
		const std::vector<Rect> st = StackRects(m, c, 4, 2, hidden);
		CHECK(!st.empty());
		for (const Rect& r : st)
		{
			CHECK(!Overlap(r, radar));
			CHECK(!Overlap(r, wait));
			CHECK(!Overlap(r, sc.avoid[0])); // the crosshair
			CHECK(r.B() <= sc.bottom);
		}
		for (size_t i = 1; i < st.size(); i++)
			CHECK(st[i].y >= st[i - 1].B());
		// the Strategy window in the middle (three fifths, as h9_sttab_ui.h): the column narrows into the strip at its right, or waits
		Scene tab = sc;
		const int tw = W * 3 / 5 > 640 ? W * 3 / 5 : 640;
		const Rect win = MakeRect((W - tw) / 2, H / 8, tw, H * 3 / 4);
		tab.Avoid(win);
		const Column ct = Place(tab, m);
		if (ct.ok)
		{
			CHECK(ct.w >= m.minW && ct.w <= m.width);
			const std::vector<Rect> st2 = StackRects(m, ct, 3, 2, hidden);
			for (const Rect& r : st2)
			{
				CHECK(!Overlap(r, win));
				CHECK(!Overlap(r, radar));
			}
		}
		// a window over the whole width: no column
		Scene full = sc;
		full.Avoid(4, 0, W - 8, H);
		CHECK(!Place(full, m).ok);
		// the commander's top-down view: under its strip, above its info box, clear of its buttons and minimap
		const h9cmd::Layout l = h9cmd::Lay(W, H);
		Scene td;
		TopDown(td, W, H, MakeRect(l.top.x, l.top.y, l.top.w, l.top.h), MakeRect(l.miniBox.x, l.miniBox.y, l.miniBox.w, l.miniBox.h),
			MakeRect(l.bar.x, l.bar.y, l.bar.w, l.bar.h), MakeRect(l.info.x, l.info.y, l.info.w, l.info.h));
		const Column cd = Place(td, m);
		CHECK(cd.ok);
		const std::vector<Rect> st3 = StackRects(m, cd, 4, 2, hidden);
		for (const Rect& r : st3)
		{
			CHECK(r.y >= l.top.y + l.top.h);
			CHECK(!Overlap(r, MakeRect(l.info.x, l.info.y, l.info.w, l.info.h)));
			CHECK(!Overlap(r, MakeRect(l.bar.x, l.bar.y, l.bar.w, l.bar.h)));
		}
	}
	// little room: the stack collapses to one row each, then hides the rest
	const Metrics m = MetricsFor(1920, 1080, 16, 1.0f);
	Column c;
	c.ok = true;
	c.x = 1000;
	c.y = 100;
	c.w = m.width;
	c.bottom = c.y + ToastH(m, 2, false) + ToastH(m, 1, true) * 2 + 2 * m.gap;
	int hidden = 0;
	int r[SHOW_MAX] = {2, 2, 2, 2, 2, 2}, ys[SHOW_MAX];
	bool compact[SHOW_MAX];
	const int shown = Stack(m, c, r, 5, ys, compact, hidden);
	CHECK(shown == 3 && hidden == 2);
	CHECK(!compact[0] && compact[1] && compact[2]);
	CHECK(ys[2] + ToastH(m, 1, true) <= c.Room());
	// scaling: designed at 1080, larger at 1440, smaller at 720; the text's own height never scales
	const Metrics a = MetricsFor(1280, 720, 14, 1.0f), b = MetricsFor(2560, 1440, 16, 1.0f);
	CHECK(a.width < m.width && m.width < b.width);
	CHECK(a.pad <= m.pad && m.pad <= b.pad);
	CHECK(m.width == 440);
}

static void Put(std::vector<unsigned char>& b, int v, int bytes)
{
	for (int i = 0; i < bytes; i++)
		b.push_back((unsigned char)((v >> (8 * i)) & 255));
}

static void TestSides()
{
	const unsigned char b[] = {OP_SIDES, 128, 0, 3, 4, 1, 1};
	Sides s;
	CHECK(ParseSides(b, sizeof(b), s) && s.have && s.commander[1] == 128 && s.commander[2] == 0 && s.zones[1] == 3 && s.zones[2] == 4 && s.gap == 1 && s.running);
	const unsigned char off[] = {OP_SIDES, 0, 5, 0, 0, 255, 0};
	CHECK(ParseSides(off, sizeof(off), s) && s.gap == -1 && !s.running && s.commander[2] == 5);
	const unsigned char ai[] = {OP_SIDES, 0, 255, 0, 0, 255, 0};
	CHECK(ParseSides(ai, sizeof(ai), s) && s.commander[2] == SIDE_AI);
	CHECK(ParseSides(off, sizeof(off), s));
	const unsigned char bad[] = {OP_SIDES, 129, 0, 3, 4, 1, 1};
	CHECK(!ParseSides(bad, sizeof(bad), s) && s.commander[2] == 5); // a slot no game has: the last one stays
	CHECK(!ParseSides(b, sizeof(b) - 1, s));
	const unsigned char four[] = {OP_SIDES, 7, 0, 3, 2, 1, 1, 4, 255, 9, 2, 1}; // the two more sides' own, after the rest
	CHECK(ParseSides(four, sizeof(four), s) && s.commander[1] == 7 && s.commander[3] == SIDE_AI && s.commander[4] == 9 && s.zones[3] == 2 && s.zones[4] == 1);
	CHECK(!ParseSides(four, sizeof(four) - 1, s) && s.commander[4] == 9);
	CHECK(ParseSides(four, sizeof(four), s) && s.out == 0 && s.holding == 0); // a server that does not say who is out
	const unsigned char told[] = {OP_SIDES, 7, 0, 3, 2, 1, 1, 4, 255, 9, 2, 1, 2, 4};
	CHECK(ParseSides(told, sizeof(told), s) && s.out == 2 && s.holding == 4 && s.zones[4] == 1);
	const unsigned char odd[] = {OP_SIDES, 7, 0, 3, 2, 1, 1, 4, 255, 9, 2, 1, 255, 9};
	CHECK(ParseSides(odd, sizeof(odd), s) && s.out == 15 && s.holding == 0);
	CHECK(ParseSides(b, sizeof(b), s) && s.commander[3] == 0 && s.zones[4] == 0 && s.out == 0 && !s.score);
	// a match won by tickets: after the two sides' own, or after the four's
	const unsigned char by2[] = {OP_SIDES, 128, 0, 3, 4, 1, 1, 2, 1, 0x08, 0x07, 1, 0x2C, 0x01, 20, 0};
	CHECK(ParseSides(by2, sizeof(by2), s) && s.score && s.left == 1800 && s.bleeds == 1 && s.tickets[1] == 300 && s.tickets[2] == 20 && s.commander[3] == 0 && s.running);
	const unsigned char key[] = {OP_SIDES, 128, 0, 3, 4, 1, 1, 2, 1, 0x08, 0x07, 1, 0x2C, 0x01, 20, 0, 5};
	CHECK(s.key == 0 && ParseSides(key, sizeof(key), s) && s.key == 5 && s.tickets[2] == 20 && s.left == 1800);
	CHECK(ParseSides(by2, sizeof(by2), s) && s.key == 0);
	{
		// the match's summary: its head, then a side's best
		h9stsum::Summary u;
		const unsigned char early[] = {22, 1, 0};
		CHECK(!h9stsum::Parse(early, sizeof(early), 5.0f, u)); // a side's best before the head
		const unsigned char head[] = {22, 0, 2, 1, 1, 15, 0x5D, 0x06, 2, 0, 0, 3, 61, 0, 4, 5, 88, 0, 6, 70, 0, 2, 5, 7, 1, 3, 2, 24, 'w', 'h', 'y', 0};
		CHECK(h9stsum::Parse(head, sizeof(head), 5.0f, u) && u.winner == 2 && u.own == 1 && u.score && u.secs == 1629 && u.side[2].tickets == 88 && u.side[2].kills == 70 && u.side[1].buildings == 4);
		CHECK(u.me.kills == 7 && u.me.zones == 3 && u.place == 2 && u.of == 24 && 0 == strcmp(u.why, "why") && u.Shown(6.0f) && !u.Shown(4.0f));
		const unsigned char best[] = {22, 2, 2, 9, 1, 2, 0, 'A', 0, 8, 2, 1, 1, 'B', 'c', 0};
		CHECK(h9stsum::Parse(best, sizeof(best), 5.0f, u) && u.n[2] == 2 && u.best[2][1].me && 0 == strcmp(u.best[2][1].name, "Bc") && u.n[1] == 0);
		const int hold = u.hold;
		CHECK(u.Shown(5.0f) && u.Shown(5.0f + hold + h9stsum::TAIL - 0.1f) && !u.Shown(5.0f + hold + h9stsum::TAIL)); // on past its seconds, not for ever
		{
			h9stsum::Summary over = u;
			const unsigned char gone[] = {22, 0, 0, 0, 1, 0, 0, 0, 0};
			CHECK(h9stsum::Parse(gone, sizeof(gone), 9.0f, over) && over.winner == 2 && over.Shown(5.0f + hold - 0.1f) && !over.Shown(5.0f + hold)); // the match left its end
		}
		CHECK(!h9stsum::Parse(best, sizeof(best) - 1, 5.0f, u) && !h9stsum::Parse(head, sizeof(head) - 1, 5.0f, u) && u.winner == 2);
	}
	s.at = 10.0f;
	CHECK(s.Left(10.0f) == 1800 && s.Left(15.5f) == 1795 && s.Left(5000.0f) == 0);
	CHECK(!ParseSides(by2, sizeof(by2) - 1, s) && s.tickets[1] == 300);
	const unsigned char endless[] = {OP_SIDES, 128, 0, 3, 4, 1, 1, 2, 1, 0xFF, 0xFF, 0, 5, 0, 6, 0};
	CHECK(ParseSides(endless, sizeof(endless), s) && s.score && s.Left(99.0f) == -1);
	const unsigned char by4[] = {OP_SIDES, 7, 0, 3, 2, 1, 1, 4, 255, 9, 2, 1, 2, 0, 1, 60, 0, 12, 1, 0, 2, 0, 3, 0, 4, 0};
	CHECK(ParseSides(by4, sizeof(by4), s) && s.score && s.out == 2 && s.bleeds == 12 && s.tickets[4] == 4 && s.left == 60);
	CHECK(ParseSides(told, sizeof(told), s) && !s.score && s.tickets[1] == 0);
}

static void TestStatusAndLive()
{
	std::vector<unsigned char> b;
	b.push_back(OP_STATUS);
	b.push_back(1);
	b.push_back(S_YOU_COMMAND | S_TICKETS);
	Put(b, 123456, 4);
	for (int v : {4, 3, 9, 2, 1, 6})
		b.push_back((unsigned char)v);
	Put(b, 250, 2);
	Put(b, 0, 2);
	Put(b, 17, 2);
	Put(b, -1, 2);
	Put(b, 47, 2);
	for (const char* p = "Enforcer 1"; *p; p++)
		b.push_back((unsigned char)*p);
	b.push_back(0);
	Status st;
	CHECK(ParseStatus(b.data(), (int)b.size(), st));
	CHECK(st.side == 1 && st.pool == 123456 && st.zonesUs == 4 && st.zonesThem == 3 && st.zones == 9 && st.nodes == 6);
	CHECK(st.tickets == 250 && st.vote == 0 && st.mutiny == 17 && st.holdUs == -1 && st.holdThem == 47);
	CHECK(0 == strcmp(st.commander, "Enforcer 1") && (st.flags & S_YOU_COMMAND));
	CHECK(!st.ext && st.wave == -1); // a server without the HUD clusters' part
	{
		std::vector<unsigned char> e = b;
		e.push_back(2);
		Put(e, 312, 2);
		Put(e, 760, 2);
		e.push_back(9);
		e.push_back(10);
		e.push_back(2);
		for (const char* p = "Enforcer 6, Enforcer 1"; *p; p++)
			e.push_back((unsigned char)*p);
		e.push_back(0);
		Status x;
		CHECK(ParseStatus(e.data(), (int)e.size(), x));
		CHECK(x.ext && x.cls == 2 && x.income == 312 && x.clock == 760 && x.wave == 9 && x.wavePeriod == 10 && x.waiting == 2);
		CHECK(0 == strcmp(x.waitNames, "Enforcer 6, Enforcer 1") && x.pool == 123456);
		CHECK(!ParseStatus(e.data(), (int)e.size() - 1, x)); // cut short
		CHECK(!(x.flags & S_NO_SUPPLIES));
		e.push_back(1); // why nobody respawns
		CHECK(ParseStatus(e.data(), (int)e.size(), x) && x.ext && (x.flags & S_NO_SUPPLIES));
		e.back() = 0;
		CHECK(ParseStatus(e.data(), (int)e.size(), x) && !(x.flags & S_NO_SUPPLIES));
		e.pop_back();
		e[b.size() + 5] = 255;
		CHECK(ParseStatus(e.data(), (int)e.size(), x) && x.wave == -1);
	}
	st.at = 5.0f;
	CHECK(st.Shown(5.0f) && st.Shown(7.9f) && !st.Shown(8.1f) && !st.Shown(4.0f));
	Status keep = st;
	CHECK(!ParseStatus(b.data(), (int)b.size() - 1, keep)); // cut short
	CHECK(keep.pool == 123456);                                // and the panel keeps what it had
	std::vector<unsigned char> bad = b;
	bad[1] = 5; // side 5
	CHECK(!ParseStatus(bad.data(), (int)bad.size(), keep));
	bad = b;
	bad[7] = 9; // 9 + 3 zones of 9
	CHECK(!ParseStatus(bad.data(), (int)bad.size(), keep));

	// a live line: slot, kind, flags, permille, hold, text
	auto live = [](int slot, int kind, int flags, int permille, int tenths, const char* text) {
		std::vector<unsigned char> m;
		m.push_back(OP_PROGRESS);
		m.push_back((unsigned char)slot);
		m.push_back((unsigned char)kind);
		m.push_back((unsigned char)flags);
		Put(m, permille, 2);
		m.push_back((unsigned char)tenths);
		for (const char* p = text; *p; p++)
			m.push_back((unsigned char)*p);
		m.push_back(0);
		return m;
	};
	int slot = -1;
	Live l;
	auto m = live(1, K_ZONE, LEVEL_WARN, 630, 8, "Taking zone C");
	CHECK(ParseProgress(m.data(), (int)m.size(), slot, l));
	CHECK(slot == 1 && l.used && l.permille == 630 && l.until > 0.79f && l.until < 0.81f && 0 == strcmp(l.text, "Taking zone C"));
	m = live(0, K_BUILDING, 0, -1, 5, "Hold E");
	CHECK(ParseProgress(m.data(), (int)m.size(), slot, l) && l.permille == -1);
	m = live(4, K_ZONE, 0, 10, 5, "x");
	CHECK(!ParseProgress(m.data(), (int)m.size(), slot, l)); // slot 4
	m = live(0, K_ZONE, 0, 1001, 5, "x");
	CHECK(!ParseProgress(m.data(), (int)m.size(), slot, l)); // over 1000
	m = live(0, K_ZONE, F_PERSONAL, 10, 5, "x");
	CHECK(!ParseProgress(m.data(), (int)m.size(), slot, l)); // a flag a live line has not
	m = live(2, K_BUILDING, 0, 100, 5, "");
	CHECK(ParseProgress(m.data(), (int)m.size(), slot, l) && !l.used); // empty: it ends
	// said again each tick, it keeps its start and runs on
	Live slots[LIVE_SLOTS];
	m = live(1, K_ZONE, LEVEL_WARN, 100, 8, "Taking zone C");
	ParseProgress(m.data(), (int)m.size(), slot, l);
	PutLive(slots, 1, l, 10.0f);
	CHECK(slots[1].start == 10.0f && slots[1].until > 10.79f);
	m = live(1, K_ZONE, LEVEL_WARN, 200, 8, "Taking zone C");
	ParseProgress(m.data(), (int)m.size(), slot, l);
	PutLive(slots, 1, l, 10.5f);
	CHECK(slots[1].start == 10.0f && slots[1].permille == 200 && slots[1].until > 11.29f);
	CHECK(slots[1].Shown(11.3f) && !slots[1].Shown(11.3f + FADE + 0.01f));
	// one that came back after it had gone comes up again
	PutLive(slots, 1, l, 20.0f);
	CHECK(slots[1].start == 20.0f);
}

static void TestRouter()
{
	Note n;
	CHECK(RouteLine("[TSM] Match starts in 10 seconds.\n", false, n));
	CHECK(n.kind == K_MATCH && 0 == strcmp(n.title, "Match") && 0 == strcmp(n.detail, "Match starts in 10 seconds.") && !(n.flags & F_PERSONAL));
	CHECK(RouteLine("\x04[AMXX] \x01" "Admin: map changes", false, n));
	CHECK(0 == strcmp(n.title, "Admin") && 0 == strcmp(n.detail, "Admin: map changes"));
	CHECK(RouteLine("Get out of the red ring\nNOW", true, n));
	CHECK((n.flags & F_PERSONAL) && 0 == strcmp(n.title, "Notice") && 0 == strcmp(n.detail, "Get out of the red ring NOW"));
	CHECK(RouteLine("MG Tower\nattack fires, the mouse aims", true, n)); // a short first line is the heading
	CHECK(0 == strcmp(n.title, "MG Tower") && 0 == strcmp(n.detail, "attack fires, the mouse aims"));
	CHECK(RouteLine("[LANCE] ORBITAL STRIKE INBOUND", false, n) && n.kind == K_LANCE);
	CHECK(RouteLine("[Siege] hold the gate", false, n) && 0 == strcmp(n.title, "Siege"));
	CHECK(RouteLine("[] x", false, n) && 0 == strcmp(n.detail, "[] x"));
	CHECK(!RouteLine("  \n ", false, n));
	CHECK(!RouteLine(nullptr, false, n));
	std::string longLine(400, 'x');
	CHECK(RouteLine(longLine.c_str(), false, n) && (int)strlen(n.detail) == DETAIL_LEN - 1);

	HudText slots[HUDTEXT_SLOTS];
	HudText h;
	Copy(h.name, sizeof(h.name), "TextMessage1");
	Copy(h.text, sizeof(h.text), "CREDITS 100");
	h.x = 0.02f;
	h.y = 0.22f;
	h.in = 0.0f;
	h.hold = 1.1f;
	h.out = 0.1f;
	PutHudText(slots, h, 10.0f);
	CHECK(slots[0].Shown(10.5f) && !slots[0].Shown(11.3f));
	PutHudText(slots, h, 11.0f); // said again, the same: keeps its start, runs on
	CHECK(slots[0].start == 10.0f || slots[0].start == 11.0f);
	CHECK(slots[0].Shown(12.0f));
	Copy(h.text, sizeof(h.text), "CREDITS 120");
	PutHudText(slots, h, 12.0f); // the same channel: replaced, not a second panel
	int shown = 0;
	for (const HudText& x : slots)
		shown += x.Shown(12.1f);
	CHECK(shown == 1 && 0 == strcmp(slots[0].text, "CREDITS 120"));
	HudText o = h;
	Copy(o.name, sizeof(o.name), "TextMessage2");
	o.x = -1.0f;
	o.y = 0.3f;
	PutHudText(slots, o, 12.0f);
	shown = 0;
	for (const HudText& x : slots)
		shown += x.Shown(12.1f);
	CHECK(shown == 2);
	HudText e = o;
	e.text[0] = 0;
	PutHudText(slots, e, 12.2f); // empty: cleared
	shown = 0;
	for (const HudText& x : slots)
		shown += x.Shown(12.3f);
	CHECK(shown == 1);
	for (int i = 0; i < 20; i++) // never more than the slots
	{
		HudText f = h;
		snprintf(f.name, sizeof(f.name), "c%d", i);
		f.x = 0.01f * i;
		PutHudText(slots, f, 13.0f);
	}
	CHECK(slots[HUDTEXT_SLOTS - 1].used);
	HudText fa = h;
	fa.start = 0.0f;
	fa.in = 1.0f;
	fa.hold = 2.0f;
	fa.out = 1.0f;
	fa.used = true;
	CHECK(HudTextAlpha(fa, 0.5f) > 0.49f && HudTextAlpha(fa, 0.5f) < 0.51f && HudTextAlpha(fa, 2.0f) == 1.0f && HudTextAlpha(fa, 3.5f) < 0.51f);
	int x, y;
	HudText pl;
	pl.x = -1.0f;
	pl.y = -1.0f;
	HudTextPlace(pl, 1920, 1080, 200, 100, x, y);
	CHECK(x == 860 && y == 490);
	pl.x = -0.1f; // from the right
	pl.y = 0.9f;
	HudTextPlace(pl, 1920, 1080, 200, 200, x, y);
	CHECK(x == 1528 && y == 1080 - 4 - 200); // kept on the screen
	pl.x = 0.02f;
	pl.y = 0.22f;
	HudTextPlace(pl, 800, 600, 100, 50, x, y);
	CHECK(x == 16 && y == 132);
}

static void TestKillFeedAndSay()
{
	KillFeed f;
	f.Add("Enforcer 4", 1, "Insurgent 8", 2, "Tank Cannon", 0, 10.0f, 6.0f);
	CHECK(f.Shown(10.0f) == 1 && (f.k[0].flags & KF_VEHICLE)); // a vehicle's weapon by its name
	f.Add("Enforcer 4", 1, "Insurgent 2", 2, "Tank Cannon", 0, 11.0f, 6.0f);
	f.Add("Enforcer 4", 1, "Insurgent 5", 2, "Tank Cannon", KF_HEADSHOT, 12.0f, 6.0f);
	CHECK(f.Shown(12.0f) == 1 && f.k[0].count == 3 && 0 == strcmp(f.k[0].victim, "Insurgent 5") && (f.k[0].flags & KF_HEADSHOT));
	f.Add("Enforcer 4", 1, "Insurgent 1", 2, "Tank Cannon", 0, 12.5f, 6.0f);
	CHECK(f.k[0].count == 4 && (f.k[0].flags & KF_HEADSHOT)); // the burst keeps its head mark
	f.Add("Enforcer 4", 1, "Insurgent 3", 2, "Tank Cannon", 0, 12.5f + KILL_MERGE + 0.1f, 6.0f);
	CHECK(f.Shown(17.0f) == 2 && f.k[0].count == 1); // too late: a row of its own
	f.Add("Enforcer 4", 1, "Insurgent 3", 2, "Beretta", 0, 17.2f, 6.0f);
	CHECK(f.k[0].count == 1 && f.Shown(17.2f) == 3); // another weapon: another row
	f.Add("Insurgent 3", 2, "Insurgent 3", 2, "world", KF_SUICIDE, 17.3f, 6.0f);
	f.Add("Insurgent 3", 2, "Insurgent 3", 2, "world", KF_SUICIDE, 17.4f, 6.0f);
	CHECK(f.k[0].count == 1 && f.k[1].count == 1); // suicides never merge
	for (int i = 0; i < 20; i++)
		f.Add("A", 1, "B", 2, i % 2 ? "x" : "y", 0, 20.0f + i, 6.0f);
	CHECK(f.Shown(39.0f) <= KILL_ROWS);
	CHECK(!f.k[0].Shown(39.0f + 6.1f));
	CHECK(KillAlpha(f.k[0], 39.0f) == 0.0f && KillAlpha(f.k[0], 39.5f) > 0.99f);

	CHECK(IsPlayerSay("\x02" "Enforcer 4: hello", 3, "Enforcer 4"));
	CHECK(IsPlayerSay("\x02(TEAM) Enforcer 4: push B", 3, "Enforcer 4"));
	CHECK(!IsPlayerSay("\x04[STRATEGY] \x01" "Our Tank was destroyed.", 3, "Enforcer 4")); // client_print_color under a player's index
	CHECK(!IsPlayerSay("\x02" "Console: server restarts", 0, nullptr)); // a server's say
	CHECK(!IsPlayerSay("\x02Somebody else: forged", 3, "Enforcer 4"));
	CHECK(IsPlayerSay("\x02" "Bob: hi", 5, nullptr) && !IsPlayerSay("plain", 5, "Bob"));
}

// A feed made in memory that held something else shows nothing (its members start empty whatever was there before).
static void TestFresh()
{
	static unsigned char raw[sizeof(Feed) + 16];
	memset(raw, 0xCD, sizeof(raw));
	Feed* f = new (raw) Feed;
	CHECK(Shown(*f, 0.0f) == 0 && Shown(*f, 100.0f) == 0 && f->nHist == 0);
	f->Push(N(K_INFO, LEVEL_INFO, 0, "one"), 1.0f);
	CHECK(Shown(*f, 1.0f) == 1);
	f->~Feed();
}

int main()
{
	TestFresh();
	TestParse();
	TestMerge();
	TestRate();
	TestFull();
	TestHistory();
	TestSounds();
	TestTiming();
	TestWrapAndIcons();
	TestLayout();
	TestSides();
	TestStatusAndLive();
	TestRouter();
	TestKillFeedAndSay();
	printf("stnote_test: %d passed, %d failed\n", g_pass, g_fail);
	return g_fail ? 1 : 0;
}
