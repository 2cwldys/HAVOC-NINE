// ---- MS event log: the rules alone (eventlog_calc.h), with no engine --------------------------------------------------------------
//   cmake --build <dir> --target eventlog_test --config Release, then run eventlog_test
//   eventlog_test --render <file.json> <width> <height> writes a sample panel's strips and lines (boxes, colours, texts) for a picture
#include "eventlog_calc.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace mslog;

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

// The HUD font's widths, near enough: narrow letters 4, the rest 7
static int CharW(char c)
{
	return strchr("il.,:;'!|() ", c) ? 4 : 7;
}
static int TextW(const char* t)
{
	int w = 0;
	for (; *t; t++)
		w += CharW(*t);
	return w;
}

// A message as msscript's eventlog.cpp writes it: byte op, byte kind, the string with its end
static int Msg(unsigned char* b, int op, int kind, const char* text)
{
	int n = 0;
	b[n++] = (unsigned char)op;
	if (op == OP_CLEAR)
		return n;
	b[n++] = (unsigned char)kind;
	const int l = (int)strlen(text);
	memcpy(b + n, text, l + 1);
	return n + l + 1;
}

static void TestDecode()
{
	Log log;
	log.Clear();
	unsigned char b[256];
	int n = Msg(b, OP_LINE, KIND_ATTACK, "You attack a Robot Grunt. 3 HITS! 20.4 pierce damage.");
	CHECK(Decode(b, n, 10, log, 1000, TextW));
	CHECK(log.count == 1 && log.lines[0].kind == KIND_ATTACK && log.lines[0].at == 10);
	CHECK(strcmp(log.lines[0].text, "You attack a Robot Grunt. 3 HITS! 20.4 pierce damage.") == 0);
	// a trailing line break and control characters go; two lines are two
	n = Msg(b, OP_LINE, KIND_NORMAL, "You take the supplies\n");
	CHECK(Decode(b, n, 11, log, 1000, TextW) && log.count == 2 && strcmp(log.lines[1].text, "You take the supplies") == 0);
	n = Msg(b, OP_LINE, KIND_BLUE, "Title\nThe text\x01 here ");
	CHECK(Decode(b, n, 12, log, 1000, TextW) && log.count == 4);
	CHECK(strcmp(log.lines[2].text, "Title") == 0 && strcmp(log.lines[3].text, "The text here") == 0);
	// the clear
	n = Msg(b, OP_CLEAR, 0, "");
	CHECK(Decode(b, n, 13, log, 1000, TextW) && log.count == 0);
}

static void TestBad()
{
	Log log;
	log.Clear();
	unsigned char b[300];
	int n = Msg(b, OP_LINE, KIND_NORMAL, "kept");
	CHECK(Decode(b, n, 1, log, 1000, TextW));
	// no end inside the message
	n = Msg(b, OP_LINE, KIND_NORMAL, "abc");
	CHECK(!Decode(b, n - 1, 2, log, 1000, TextW));
	// an unknown kind, an unknown op, too short, too long, none
	n = Msg(b, OP_LINE, KINDS, "x");
	CHECK(!Decode(b, n, 2, log, 1000, TextW));
	b[0] = 9;
	CHECK(!Decode(b, n, 2, log, 1000, TextW));
	CHECK(!Decode(b, 2, 2, log, 1000, TextW));
	CHECK(!Decode(b, MSG_MAX + 1, 2, log, 1000, TextW));
	CHECK(!Decode(nullptr, 5, 2, log, 1000, TextW));
	CHECK(log.count == 1 && strcmp(log.lines[0].text, "kept") == 0);
	// an empty or blank text adds nothing
	n = Msg(b, OP_LINE, KIND_NORMAL, "   \n");
	CHECK(Decode(b, n, 3, log, 1000, TextW) && log.count == 1);
}

static void TestWrap()
{
	Log log;
	log.Clear();
	const char* t = "A Robot Grunt attacks you. (35/25) HIT! 6.8 slash damage.";
	const int room = 150;
	const int added = Add(log, t, KIND_ATTACKED, 0, room, TextW);
	CHECK(added >= 2 && added == log.count);
	// every piece fits, a piece after the first is indented, nothing is lost but the spaces it was cut at
	char joined[512] = "";
	for (int i = 0; i < log.count; i++)
	{
		CHECK(TextW(log.lines[i].text) <= room);
		CHECK(log.lines[i].kind == KIND_ATTACKED);
		const char* p = log.lines[i].text;
		if (i > 0)
		{
			CHECK(p[0] == ' ' && p[1] == ' ' && p[2] != ' ');
			p += 2;
			strcat(joined, " ");
		}
		strcat(joined, p);
	}
	CHECK(strcmp(joined, t) == 0);
	// a word wider than the room is cut where it must be
	log.Clear();
	Add(log, "Supercalifragilisticexpialidocious", KIND_NORMAL, 0, 40, TextW);
	CHECK(log.count > 1);
	for (int i = 0; i < log.count; i++)
		CHECK(TextW(log.lines[i].text) <= 40 || strlen(log.lines[i].text) <= 3);
	// no width function: one line as it comes
	log.Clear();
	CHECK(Add(log, t, KIND_NORMAL, 0, 10, nullptr) == 1 && strcmp(log.lines[0].text, t) == 0);
	// a very long text: every piece is kept, KEEP of them show
	log.Clear();
	char longText[400];
	memset(longText, 0, sizeof(longText));
	for (int i = 0; i < 40; i++)
		strcat(longText, "word ");
	const int pieces = Add(log, longText, KIND_NORMAL, 0, 60, TextW);
	CHECK(pieces > KEEP && log.count == pieces);
	const Shown sh = Showing(log, 0);
	CHECK(sh.n == KEEP && sh.first == log.count - KEEP && !sh.scrolled);
}

static void TestScroll()
{
	Log log;
	log.Clear();
	CHECK(!Scroll(log, true, 0) && !log.scrolled); // nothing to look back at
	for (int i = 0; i < 20; i++)
	{
		char t[32];
		snprintf(t, sizeof(t), "line %d", i);
		Add(log, t, KIND_NORMAL, (float)i, 1000, TextW);
	}
	CHECK(log.count == 20);
	// at 20 s KEEP lines still show: the first PgUp goes a page back
	CHECK(Scroll(log, true, 20) && log.scrolled && log.back == KEEP - 1);
	Shown s = Showing(log, 20);
	CHECK(s.scrolled && s.n == KEEP && s.first == 20 - (KEEP - 1) - KEEP);
	// as far back as there is, no further
	for (int i = 0; i < 10; i++)
		Scroll(log, true, 21);
	CHECK(log.back == 20 - KEEP);
	s = Showing(log, 21);
	CHECK(s.first == 0 && s.n == KEEP);
	// a new line while looking back: the same lines stay in view
	Add(log, "new", KIND_NORMAL, 22, 1000, TextW);
	s = Showing(log, 22);
	CHECK(s.first == 0 && s.n == KEEP && strcmp(log.lines[s.first].text, "line 0") == 0);
	// PgDn back to the newest, then once more: the log is as it was
	for (int i = 0; i < 10 && log.back > 0; i++)
		Scroll(log, false, 23);
	CHECK(log.scrolled && log.back == 0);
	s = Showing(log, 23);
	CHECK(s.first + s.n == log.count && s.n == KEEP);
	Scroll(log, false, 23);
	CHECK(!log.scrolled);
	// long after every line faded: the first PgUp shows the newest again; untouched for SCROLL_IDLE it ends
	CHECK(Showing(log, 200).n == 0);
	CHECK(Scroll(log, true, 200) && log.back == 0);
	s = Showing(log, 200);
	CHECK(s.scrolled && s.n == KEEP && s.first + s.n == log.count);
	CHECK(!Showing(log, 200 + SCROLL_IDLE + 1).scrolled && !log.scrolled);
	// the history holds HISTORY lines, the oldest goes
	log.Clear();
	for (int i = 0; i < HISTORY + 5; i++)
		Add(log, "x", KIND_NORMAL, 0, 1000, TextW);
	CHECK(log.count == HISTORY);
	// a map change empties it
	log.Clear();
	CHECK(log.count == 0 && !log.scrolled);
}

static void TestKeepAndFade()
{
	Log log;
	log.Clear();
	for (int i = 0; i < KEEP + 3; i++)
	{
		char t[32];
		snprintf(t, sizeof(t), "line %d", i);
		Add(log, t, KIND_NORMAL, (float)i, 1000, TextW);
	}
	CHECK(log.count == KEEP + 3); // all kept (HISTORY), KEEP show
	CHECK(Showing(log, KEEP + 2).first == 3 && strcmp(log.lines[3].text, "line 3") == 0 && strcmp(log.lines[KEEP + 2].text, "line 8") == 0);
	// strength: full, fading, gone
	Line l;
	l.at = 100;
	CHECK(Strength(l, 100) == 1 && Strength(l, 100 + LIFE - FADE) == 1);
	CHECK(fabsf(Strength(l, 100 + LIFE - FADE / 2) - 0.5f) < 0.01f);
	CHECK(Strength(l, 100 + LIFE) == 0 && Strength(l, 50) == 0);
	// the first shown: the old ones gone
	CHECK(FirstShown(log, 8 + LIFE + 0.1f) == KEEP + 3);
	CHECK(FirstShown(log, 3 + LIFE + 0.1f) == 4);
	CHECK(FirstShown(log, 8) == 0 && Showing(log, 8).first == 3);
	// a strip's alpha and a faded colour
	CHECK(StripAlpha(KIND_NORMAL, false, 1) == ALPHA_LINE && StripAlpha(KIND_NORMAL, true, 1) == ALPHA_NEW);
	CHECK(StripAlpha(KIND_OBJECTIVE, false, 1) == ALPHA_NEW && StripAlpha(KIND_NORMAL, false, 0) == 0);
	Colour c = Faded({200, 100, 50}, 0.5f);
	CHECK(c.r == 100 && c.g == 50 && c.b == 25);
}

static void TestColours()
{
	// TS's own: text two thirds of the HUD colour, the warning red, the team dot's green
	const Colour n = KindColour(KIND_NORMAL, 150, 175, 255);
	CHECK(n.r == 100 && n.g == 116 && n.b == 170);
	const Colour a = KindColour(KIND_ATTACKED, 150, 175, 255);
	CHECK(a.r == 195 && a.g == 45 && a.b == 45);
	const Colour g = KindColour(KIND_GOOD, 150, 175, 255);
	CHECK(g.g > g.r && g.g > g.b);
	const Colour o = KindColour(KIND_OBJECTIVE, 150, 175, 255);
	CHECK(o.r == 150 && o.b == 255);
	const Colour u = KindColour(KIND_UNABLE, 150, 175, 255);
	CHECK(u.r < n.r && u.b < n.b);
}

static bool Overlap(const Box& a, const Box& b)
{
	return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static void TestLayout()
{
	const int sizes[][2] = {{640, 480}, {800, 600}, {1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
	for (const auto& sz : sizes)
	{
		const int sw = sz[0], sh = sz[1];
		for (int team = 0; team < 2; team++)
		{
			// TS's boxes: health (8, sh-48, 0x7f x 0x27), the team box above it, the shield bar above those (shieldbar_calc.h)
			const Box health = {8, sh - 0x30, 0x7f, 0x27};
			const Box teamBox = {8, sh - 0x30 - 0x14, 0x7f, 0x13};
			const int top = sh - 0x30 - (team ? 0x14 : 0);
			const Box shield = {8, top - 4 - 8, 0x7f, 8};
			// the free slots and credits boxes to the right of the health box
			const Box slots = {0x88, sh - 0x1c, 0x7f, 0x13};
			const Box credits = {0x88, sh - 0x30, 0x7f, 0x13};
			for (int n = 1; n <= KEEP; n++)
			{
				const Box p = Panel(sw, sh, team != 0, n, 5000);
				CHECK(!Overlap(p, health) && !Overlap(p, shield) && !Overlap(p, slots) && !Overlap(p, credits));
				CHECK(!team || !Overlap(p, teamBox));
				CHECK(p.y > 0 && p.x == LEFT);
				CHECK(p.w <= sw * 2 / 5 + 2 && p.w >= MIN_W);
				CHECK(p.h == n * STEP - 1);
				// its strips inside it, one below another
				for (int i = 0; i < n; i++)
				{
					const Box s = Strip(p, i);
					CHECK(s.y >= p.y && s.y + s.h <= p.y + p.h && s.h == STRIP_H);
				}
				// the bottom strip just above the shield bar
				CHECK(p.y + p.h <= shield.y && shield.y - (p.y + p.h) <= 8);
			}
			// a short line: the panel as wide as TS's boxes
			CHECK(Panel(sw, sh, team != 0, 1, 10).w == MIN_W);
			// the text room fits in the panel
			CHECK(TextRoom(sw) + 2 * TEXT_X + 2 == Panel(sw, sh, team != 0, 1, 99999).w);
		}
	}
}

// A sample for a picture: the lines of a fight, as the owner's screenshots had them
static int Render(const char* path, int sw, int sh)
{
	FILE* f = fopen(path, "w");
	if (!f)
		return 1;
	Log log;
	log.Clear();
	const int room = TextRoom(sw);
	float t = 0;
	Add(log, "Wave 1 of 3", KIND_OBJECTIVE, t += 0.5f, room, TextW);
	Add(log, "A Robot Grunt attacks you. (73/45) HIT! 5.4 pierce damage.", KIND_ATTACKED, t += 0.5f, room, TextW);
	Add(log, "You hit the Robot Grunt 6 times for 41 pierce damage.", KIND_ATTACK, t += 0.5f, room, TextW);
	Add(log, "You've slain a Robot Grunt", KIND_NORMAL, t += 0.5f, room, TextW);
	Add(log, "You become more adept at Primaries.", KIND_NORMAL, t += 0.5f, room, TextW);
	Add(log, "You take the supplies", KIND_NORMAL, t += 0.5f, room, TextW);
	const float now = t + 0.2f;
	const int first = FirstShown(log, now), n = log.count - first;
	int widest = 0;
	for (int i = first; i < log.count; i++)
		if (TextW(log.lines[i].text) > widest)
			widest = TextW(log.lines[i].text);
	const Box p = Panel(sw, sh, false, n, widest);
	const int hr = 150, hg = 175, hb = 255;
	fprintf(f, "{\"w\":%d,\"h\":%d,\"ops\":[\n", sw, sh);
	for (int i = 0; i < n; i++)
	{
		const Line& l = log.lines[first + i];
		const float s = Strength(l, now);
		const Box b = Strip(p, i);
		const Colour c = Faded(KindColour(l.kind, hr, hg, hb), s);
		fprintf(f, "{\"fill\":[%d,%d,%d,%d],\"rgba\":[%d,%d,%d,%d]},\n", b.x, b.y, b.w, b.h, hr, hg, hb, StripAlpha(l.kind, i == n - 1, s));
		fprintf(f, "{\"text\":\"%s\",\"x\":%d,\"y\":%d,\"rgb\":[%d,%d,%d]}%s\n", l.text, b.x + TEXT_X, b.y, c.r, c.g, c.b, i == n - 1 ? "" : ",");
	}
	fprintf(f, "]}\n");
	fclose(f);
	return 0;
}

int main(int argc, char** argv)
{
	if (argc >= 5 && strcmp(argv[1], "--render") == 0)
		return Render(argv[2], atoi(argv[3]), atoi(argv[4]));
	TestDecode();
	TestBad();
	TestWrap();
	TestKeepAndFade();
	TestScroll();
	TestColours();
	TestLayout();
	printf("eventlog_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
