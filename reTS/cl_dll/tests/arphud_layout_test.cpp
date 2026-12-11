// The ARP HUD's layout with no engine (h9_arphud_layout.h): the OOC panel's fixed frame (its size from the cvars and the screen alone, a message in at most
// cl_h9_arphud_ooc_msglines lines with "...", repeats counted, the newest that fit shown), and the places of the panels: none covers another, at any screen
// size and any place the server gives them.
//   cmake --build <dir> --target arphud_layout_test --config Release, then run arphud_layout_test
#include "../h9_arphud_layout.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

using namespace h9hud;

static int g_checks, g_fails;
#define CHECK(c)                                                       \
	do                                                                 \
	{                                                                  \
		g_checks++;                                                    \
		if (!(c))                                                      \
		{                                                              \
			g_fails++;                                                 \
			printf("FAIL line %d: %s\n", __LINE__, #c);                \
		}                                                              \
	} while (0)

static int Wide8(const char* t) { return (int)strlen(t) * 8; } // a font of 8 pixels a letter

static void TestCvars()
{
	CHECK(OocWidePercent(0) == OOC_WIDE_DEFAULT && OocLines(0) == OOC_LINES_DEFAULT && OocMsgLines(0) == OOC_MSG_DEFAULT); // not set: the defaults
	CHECK(OocWidePercent(5) == OOC_WIDE_MIN && OocWidePercent(90) == OOC_WIDE_MAX && OocWidePercent(20) == 20);
	CHECK(OocLines(1) == OOC_LINES_MIN && OocLines(99) == OOC_LINES_MAX && OocLines(8) == 8);
	CHECK(OocMsgLines(9) == OOC_MSG_MAX && OocMsgLines(1) == 1 && OocMsgLines(3) == 3);
	CHECK(OOC_WIDE_DEFAULT == 26 && OOC_LINES_DEFAULT == 6 && OOC_MSG_DEFAULT == 2);
}

// The frame's width ends short of the middle band at every screen and every percent, and its height is the lines', whatever the text
static void TestFrame()
{
	const int screens[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1366, 768}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
	for (auto& s : screens)
		for (int pct = OOC_WIDE_MIN; pct <= OOC_WIDE_MAX; pct++)
		{
			const int w = OocWide(s[0], 16, pct);
			CHECK(w > 0 && w <= s[0] * pct / 100);
			CHECK(16 + w < s[0] * SIDE_BAND / 100);              // the left column
			CHECK(s[0] - w - 16 > s[0] * (100 - SIDE_BAND) / 100); // the right column
		}
	int shown = 0;
	CHECK(OocTall(20, 26, 6, 6, 6, 1000, &shown) == 6 + 6 + 26 + 6 * 20 && shown == 6);
	CHECK(OocTall(20, 26, 6, 6, 12, 200, &shown) <= 200 && shown == 8); // a short screen: as many lines as it holds
	CHECK(OocTall(20, 26, 6, 6, 3, 10, &shown) == 6 + 6 + 26 + 20 && shown == 1); // never under one line
}

static void TestCollapse()
{
	char out[OOC_MAX_MSGS][OOC_ROW_LEN];
	const char* in[] = {"Bob: hi", "Bob: hi", "Bob: hi", "Ann: yo", "Bob: hi", "Ann: yo", "Ann: yo"};
	const int n = OocCollapse(in, 7, out, OOC_MAX_MSGS);
	CHECK(n == 4);
	CHECK(0 == strcmp(out[0], "Bob: hi (x3)"));
	CHECK(0 == strcmp(out[1], "Ann: yo"));
	CHECK(0 == strcmp(out[2], "Bob: hi")); // not right after the others: a message of its own
	CHECK(0 == strcmp(out[3], "Ann: yo (x2)"));
	const char* other[] = {"Bob: hi", "Ann: hi"}; // the same words from another speaker are another message
	CHECK(OocCollapse(other, 2, out, OOC_MAX_MSGS) == 2);
	CHECK(OocCollapse(in, 0, out, OOC_MAX_MSGS) == 0);
	// a message as long as a row: the count still ends it
	std::string longOne(OOC_ROW_LEN - 1, 'a');
	const char* longs[] = {longOne.c_str(), longOne.c_str()};
	CHECK(OocCollapse(longs, 2, out, OOC_MAX_MSGS) == 1 && strlen(out[0]) < (size_t)OOC_ROW_LEN && strstr(out[0], " (x2)") != nullptr);
}

static void TestWrap()
{
	char rows[OOC_MSG_MAX][OOC_ROW_LEN];
	// short: one row, as it is
	CHECK(OocWrap("Bob: hello there", 200, 2, Wide8, rows) == 1 && 0 == strcmp(rows[0], "Bob: hello there"));
	// two rows' worth fits in two
	CHECK(OocWrap("Bob: one two three four five six", 20 * 8, 2, Wide8, rows) == 2 && !strstr(rows[1], "..."));
	// a huge paste: two rows, the second ending in "...", none wider than the room
	std::string paste = "Spammer: ";
	for (int i = 0; i < 300; i++)
		paste += "spam ";
	const int n = OocWrap(paste.c_str(), 20 * 8, 2, Wide8, rows);
	CHECK(n == 2);
	for (int i = 0; i < n; i++)
		CHECK(Wide8(rows[i]) <= 20 * 8);
	CHECK(n == 2 && strlen(rows[1]) >= 3 && 0 == strcmp(rows[1] + strlen(rows[1]) - 3, "..."));
	// one word wider than a row: cut into rows, and "..." where it is left out
	std::string word(400, 'x');
	const int w = OocWrap(word.c_str(), 10 * 8, 3, Wide8, rows);
	CHECK(w == 3 && Wide8(rows[2]) <= 10 * 8 && strstr(rows[2], "...") != nullptr);
	// one line at most
	CHECK(OocWrap(paste.c_str(), 20 * 8, 1, Wide8, rows) == 1 && strstr(rows[0], "...") != nullptr);
	CHECK(OocWrap("", 100, 2, Wide8, rows) == 0);
}

static void TestNewest()
{
	const int rows[] = {2, 1, 2, 1};
	CHECK(OocFirstShown(rows, 4, 4) == 1);  // the last three: 4 lines; the one before would make 6
	CHECK(OocFirstShown(rows, 4, 6) == 0);
	CHECK(OocFirstShown(rows, 4, 1) == 3);
	CHECK(OocFirstShown(rows, 0, 6) == 0);
}

// The whole panel as SetupOoc lays it out, in rows: whatever the messages, never more rows than the frame's lines, and the newest message is the last row
static int Rows(const std::vector<std::string>& msgs, int lines, int msgLines, int availW, std::string& last)
{
	std::vector<const char*> in;
	for (auto& m : msgs)
		in.push_back(m.c_str());
	static char shown[OOC_MAX_MSGS][OOC_ROW_LEN];
	static char rows[OOC_MAX_MSGS][OOC_MSG_MAX][OOC_ROW_LEN];
	int rowsOf[OOC_MAX_MSGS];
	const int m = OocCollapse(in.data(), (int)in.size(), shown, OOC_MAX_MSGS);
	for (int k = 0; k < m; k++)
		rowsOf[k] = OocWrap(shown[k], availW, msgLines, Wide8, rows[k]);
	int total = 0;
	for (int k = OocFirstShown(rowsOf, m, lines); k < m; k++)
	{
		total += rowsOf[k];
		last = rows[k][rowsOf[k] - 1];
	}
	return total;
}

static void TestPanel()
{
	std::string spam = "Spammer: ";
	for (int i = 0; i < 100; i++)
		spam += "aaaaaaa ";
	std::string last;
	// six people talking: the six lines
	std::vector<std::string> talk = {"A: one", "B: two", "C: three", "D: four", "E: five", "F: six"};
	CHECK(Rows(talk, 6, 2, 200, last) == 6 && last == "F: six");
	// one huge paste among them: two lines of it, and the four before it still there
	talk.push_back(spam);
	CHECK(Rows(talk, 6, 2, 200, last) == 6 && last.size() >= 3 && last.substr(last.size() - 3) == "...");
	// the same line pasted six times: one line, counted
	std::vector<std::string> same(6, "Bob: buy my car");
	CHECK(Rows(same, 6, 2, 200, last) == 1 && last == "Bob: buy my car (x6)");
	// six huge pastes: three of them, two lines each, never more than the frame
	std::vector<std::string> flood;
	for (int i = 0; i < 6; i++)
		flood.push_back(spam + std::to_string(i));
	CHECK(Rows(flood, 6, 2, 200, last) == 6);
	CHECK(Rows(flood, 5, 2, 200, last) == 4); // the newest two that fit whole
	CHECK(Rows(flood, 6, 1, 200, last) == 6);
}

// The panels in the order the HUD places them, at stock places and at every place the server may give, with every size a panel can have: no two overlap,
// and every one placed is inside the safe area.
struct Rect
{
	int x, y, w, h;
};
static bool Overlap(const Rect& a, const Rect& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

static unsigned s_seed = 12345;
static int Rand(int lo, int hi)
{
	s_seed = s_seed * 1103515245u + 12345u;
	return lo + (int)((s_seed >> 16) % (unsigned)(hi - lo + 1));
}

static void Layout(int W, int H, const int px[6], const int py[6], const int tallOf[6], const int wideOf[6], int& placed)
{
	Screen sc;
	sc.w = W;
	sc.h = H;
	sc.sx0 = 0;
	sc.sy0 = 0;
	sc.sx1 = W;
	sc.sy1 = H - H / 12; // the bottom band
	sc.stackBottom = H / 10;
	sc.margin = 16;
	int colBottom[3] = {0, 0, 0};
	std::vector<Rect> got;
	static const int order[6] = {0, 1, 4, 5, 2, 3}; // h9_arphud.cpp's kOrder
	for (int o = 0; o < 6; o++)
	{
		const int i = order[o];
		int x, y;
		if (!PlaceInColumn(sc, ColOf(px[i]), RowOf(py[i]), py[i], wideOf[i], tallOf[i], i == 0 ? H / 8 : 0, colBottom, x, y))
			continue;
		Rect r = {x, y, wideOf[i], tallOf[i]};
		CHECK(r.y >= sc.sy0 && r.y + r.h <= sc.sy1);
		for (const Rect& b : got)
			CHECK(!Overlap(r, b));
		got.push_back(r);
	}
	placed += (int)got.size();
}

static void TestPlaces()
{
	const int screens[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
	int placed = 0;
	for (auto& s : screens)
	{
		const int W = s[0], H = s[1];
		// the widest each may be: a side panel the panels' 24% (the OOC frame its own, short of the middle band), a middle one 24%, the notice 40%
		auto wideFor = [&](int i, int x) {
			const int col = ColOf(x);
			if (i == 3 && col == 1)
				return W * 40 / 100;
			if (i == 2 && col != 1)
				return OocWide(W, 16, OOC_WIDE_MAX);
			if (col == 1)
				return W * 24 / 100;
			return W * 24 / 100 < SideWideMax(W, 16) ? W * 24 / 100 : SideWideMax(W, 16);
		};
		// the stock arp.cfg: HUD 1 top left, HUD 2 (and its WANTED and MECH) top right, HUD 3 (OOC) at the right 40% down, the notice 40% across 70% down
		{
			const int px[6] = {0, 1000, 1000, 400, 1000, 1000}, py[6] = {25, 0, 400, 700, 0, 0};
			for (int big = 0; big < 2; big++)
			{
				int tallOf[6], wideOf[6];
				for (int i = 0; i < 6; i++)
				{
					tallOf[i] = big ? H * 45 / 100 : H / 6;
					wideOf[i] = wideFor(i, px[i]);
				}
				Layout(W, H, px, py, tallOf, wideOf, placed);
			}
		}
		// any place, any size
		for (int t = 0; t < 3000; t++)
		{
			int px[6], py[6], tallOf[6], wideOf[6];
			for (int i = 0; i < 6; i++)
			{
				px[i] = Rand(-1, 1000);
				py[i] = Rand(-1, 1000);
				tallOf[i] = Rand(20, H * 60 / 100);
				wideOf[i] = Rand(40, wideFor(i, px[i]));
			}
			// the WANTED and MECH panels stand where the second HUD does
			px[4] = px[5] = px[1];
			py[4] = py[5] = py[1];
			Layout(W, H, px, py, tallOf, wideOf, placed);
		}
	}
	CHECK(placed > 50000); // most are placed: the rule leaves out only what has no room
	printf("panels placed: %d\n", placed);
}

int main()
{
	TestCvars();
	TestFrame();
	TestCollapse();
	TestWrap();
	TestNewest();
	TestPanel();
	TestPlaces();
	printf("%d checks, %d failed\n", g_checks, g_fails);
	return g_fails ? 1 : 0;
}
