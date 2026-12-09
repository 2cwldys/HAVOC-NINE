// Tests of the colours of a notice's lines (h9_notice_lines.h), read with the game's own message reader (common\parsemsg.cpp), as the
// NOTICE and STATUS readers of h9_vgui.cpp read them, and as a game that reads no colours reads the same message. They need no game:
//   cl /std:c++17 /EHsc /I.. /I..\..\common /I..\..\dlls /I..\..\engine /I..\..\public /I..\..\pm_shared test_noticelines.cpp ..\..\common\parsemsg.cpp
//   test_noticelines.exe [<file of H9Vgui messages as hex, one a line>]
// Run it from the tests folder (it reads ..\h9_vgui.cpp and ..\vgui_H9Panel.cpp). Exit 0: every check passed. With a file of messages (the
// server's test run writes one: what ARP_SiegeAlarm really sent) each NOTICE in it is read both ways and printed.
#include "../h9_notice_lines.h"
#include "../h9_theme_math.h"
#include "../h9_customvgui_rules.h"
#include "parsemsg.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

static int g_checks = 0;
static int g_failed = 0;

static void Check(bool ok, const char* what)
{
	g_checks++;
	if (!ok)
	{
		g_failed++;
		printf("FAIL: %s\n", what);
	}
}

// ---- a message as the server's stocks write it (h9_vgui.inc: write_byte, write_short little-endian, write_string with its 0)

struct Msg
{
	std::vector<unsigned char> b;
	void Byte(int v) { b.push_back((unsigned char)(v & 255)); }
	void Short(int v)
	{
		Byte(v & 255);
		Byte((v >> 8) & 255);
	}
	void String(const char* s)
	{
		for (; *s; s++)
			Byte((unsigned char)*s);
		Byte(0);
	}
};

const int OP_NOTICE = 20, OP_STATUS = 21;

// h9vgui_notice_lines (n < 0: h9vgui_notice, which sends no colours)
static Msg NoticeMsg(const char* slot, int style, int r, int g, int b, int hold10, int fade10, const char* text, int n, const int rgb[][3])
{
	Msg m;
	m.Byte(OP_NOTICE);
	m.String(slot);
	m.Byte(style);
	m.Byte(1); // H9V_T
	m.Short(-1);
	m.Byte(r);
	m.Byte(g);
	m.Byte(b);
	m.Byte(hold10);
	m.Byte(fade10);
	m.Short(-1);
	m.String(text);
	if (n >= 0)
	{
		m.Byte(n);
		for (int i = 0; i < n; i++)
		{
			m.Byte(rgb[i][0]);
			m.Byte(rgb[i][1]);
			m.Byte(rgb[i][2]);
		}
	}
	return m;
}

static Msg StatusMsg(const char* slot, int r, int g, int b, const char* text, int n, const int rgb[][3])
{
	Msg m;
	m.Byte(OP_STATUS);
	m.String(slot);
	m.Byte(1);
	m.Byte(r);
	m.Byte(g);
	m.Byte(b);
	m.Short(-1);
	m.String(text);
	if (n >= 0)
	{
		m.Byte(n);
		for (int i = 0; i < n; i++)
		{
			m.Byte(rgb[i][0]);
			m.Byte(rgb[i][1]);
			m.Byte(rgb[i][2]);
		}
	}
	return m;
}

// ---- the readers: the fields in the order h9_vgui.cpp's OpNotice and OpStatus read them (the source check below holds them to it)

struct Read
{
	bool stored; // the reader keeps the notice (it reached its text with every field there)
	int op, style, r, g, b;
	std::string slot, text;
	H9LineColours lines;
};

static Read ReadMsg(Msg& m, bool colours)
{
	Read out;
	memset(&out.lines, 0, sizeof(out.lines));
	out.stored = false;
	BEGIN_READ(m.b.data(), (int)m.b.size());
	out.op = READ_BYTE();
	out.slot = READ_STRING();
	if (out.op == OP_NOTICE)
	{
		out.style = READ_BYTE();
		READ_BYTE();  // anchor
		READ_SHORT(); // y
		out.r = READ_BYTE();
		out.g = READ_BYTE();
		out.b = READ_BYTE();
		READ_BYTE();  // hold
		READ_BYTE();  // fade
		READ_SHORT(); // value
	}
	else
	{
		out.style = READ_BYTE();
		out.r = READ_BYTE();
		out.g = READ_BYTE();
		out.b = READ_BYTE();
		READ_SHORT(); // clock
	}
	out.text = READ_STRING();
	if (!READ_OK())
		return out;
	if (colours)
		h9noticelines::Read(out.lines, READ_BYTE, READ_OK);
	out.stored = true;
	return out;
}

// the colour each line is drawn in, as vgui_H9Panel.cpp's paint gives it (0 0 0 from a line: the text colour, here 1 1 1)
static void LineColour(const Read& rd, int line, int& r, int& g, int& b)
{
	r = rd.r;
	g = rd.g;
	b = rd.b;
	if (h9noticelines::Colour(rd.lines, line, r, g, b) && r == 0 && g == 0 && b == 0)
		r = g = b = 1;
}

static bool Is(const Read& rd, int line, int r, int g, int b)
{
	int lr, lg, lb;
	LineColour(rd, line, lr, lg, lb);
	return lr == r && lg == g && lb == b;
}

static std::string ReadFile(const char* path)
{
	std::string s;
	FILE* f = fopen(path, "rb");
	if (!f)
		return s;
	char buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
		s.append(buf, n);
	fclose(f);
	return s;
}

static int Lines(const std::string& text)
{
	int n = 1;
	for (char c : text)
		n += c == '\n';
	return n;
}

// every NOTICE of a file of messages (hex, one a line), read by this game and by one that reads no colours
static void ReadWire(const char* path)
{
	FILE* f = fopen(path, "rb");
	if (!f)
	{
		printf("no file %s\n", path);
		g_failed++;
		return;
	}
	char line[1024];
	while (fgets(line, sizeof(line), f))
	{
		Msg m;
		for (char* p = line; p[0] && p[1]; p += 2)
		{
			unsigned int v;
			if (sscanf(p, "%2x", &v) != 1)
				break;
			m.Byte((int)v);
		}
		if (m.b.empty())
			continue;
		Read now = ReadMsg(m, true), old = ReadMsg(m, false);
		std::string shown = now.text;
		for (char& c : shown)
			if (c == '\n')
				c = '|';
		printf("WIRE bytes=%d op=%d slot=%s stored=%d old_stored=%d old_text_same=%d rgb=%d,%d,%d colours=%d text=[%s]\n", (int)m.b.size(), now.op,
			now.slot.c_str(), now.stored, old.stored, old.text == now.text, now.r, now.g, now.b, now.lines.count, shown.c_str());
		for (int i = 0; i < Lines(now.text); i++)
		{
			int r, g, b, orr, og, ob;
			LineColour(now, i, r, g, b);
			LineColour(old, i, orr, og, ob);
			printf("WIRE line %d colour=%d,%d,%d old_colour=%d,%d,%d\n", i, r, g, b, orr, og, ob);
		}
	}
	fclose(f);
}

int main(int argc, char** argv)
{
	const int blueWhite[3][3] = {{0, 170, 255}, {255, 255, 255}, {255, 255, 255}};

	// one town: "SIEGE ENABLED" blue, the town white
	{
		Msg m = NoticeMsg("siege.alarm", 1, 0, 170, 255, 50, 15, "SIEGE ENABLED\nPARADISE CITY", 2, blueWhite);
		Read rd = ReadMsg(m, true);
		Check(rd.stored && rd.lines.count == 2, "one town: the notice is kept with 2 colours");
		Check(Is(rd, 0, 0, 170, 255) && Is(rd, 1, 255, 255, 255), "one town: line 0 blue, line 1 white");
		Read old = ReadMsg(m, false);
		Check(old.stored && old.text == rd.text, "one town: a game that reads no colours keeps the notice and its text");
		Check(Is(old, 0, 0, 170, 255) && Is(old, 1, 0, 170, 255), "one town: that game draws both lines in the notice's colour");
	}
	// two towns
	{
		Msg m = NoticeMsg("siege.alarm", 1, 0, 170, 255, 50, 15, "SIEGE ENABLED\nPARADISE CITY\nXENON CITY", 3, blueWhite);
		Read rd = ReadMsg(m, true);
		Check(rd.stored && rd.lines.count == 3 && Is(rd, 0, 0, 170, 255) && Is(rd, 1, 255, 255, 255) && Is(rd, 2, 255, 255, 255),
			"two towns: blue, white, white");
		Check(ReadMsg(m, false).stored, "two towns: a game that reads no colours keeps the notice");
	}
	// a message with no colours (a server that sends none): kept, every line the notice's colour
	{
		Msg m = NoticeMsg("tsm.alarm", 1, 255, 70, 60, 50, 15, "LINE ONE\nLINE TWO", -1, blueWhite);
		Read rd = ReadMsg(m, true);
		Check(rd.stored && rd.lines.count == 0 && Is(rd, 0, 255, 70, 60) && Is(rd, 1, 255, 70, 60), "no colours sent: kept, the notice's colour");
	}
	// n 0
	{
		Msg m = NoticeMsg("x.y", 1, 10, 20, 30, 50, 15, "A\nB", 0, blueWhite);
		Read rd = ReadMsg(m, true);
		Check(rd.stored && rd.lines.count == 0 && Is(rd, 1, 10, 20, 30), "n 0: no colours");
	}
	// n out of range: above 8 is read as none
	{
		int many[9][3];
		for (int i = 0; i < 9; i++)
		{
			many[i][0] = 200;
			many[i][1] = 100;
			many[i][2] = i;
		}
		Msg m = NoticeMsg("x.y", 1, 10, 20, 30, 50, 15, "A\nB", 9, many);
		Read rd = ReadMsg(m, true);
		Check(rd.stored && rd.lines.count == 0 && Is(rd, 0, 10, 20, 30), "n 9 (out of range): no colours, the notice kept");
		Msg m8 = NoticeMsg("x.y", 1, 10, 20, 30, 50, 15, "A\nB", 8, many);
		Read r8 = ReadMsg(m8, true);
		Check(r8.stored && r8.lines.count == 8 && Is(r8, 1, 200, 100, 1), "n 8: every colour read");
		Msg m255 = NoticeMsg("x.y", 1, 10, 20, 30, 50, 15, "A", -1, many);
		m255.Byte(255);
		Check(ReadMsg(m255, true).lines.count == 0, "n 255: no colours");
	}
	// colours cut short: none
	{
		Msg m = NoticeMsg("x.y", 1, 10, 20, 30, 50, 15, "A\nB\nC", 2, blueWhite);
		m.b.pop_back();
		Read rd = ReadMsg(m, true);
		Check(rd.stored && rd.lines.count == 0 && Is(rd, 0, 10, 20, 30), "a colour cut short: no colours, the notice kept");
	}
	// more lines than colours: the lines past n take the notice's colour; colours past the last line are not used
	{
		Msg m = NoticeMsg("x.y", 1, 10, 20, 30, 50, 15, "A\nB\nC\nD", 2, blueWhite);
		Read rd = ReadMsg(m, true);
		Check(Is(rd, 0, 0, 170, 255) && Is(rd, 1, 255, 255, 255) && Is(rd, 2, 10, 20, 30) && Is(rd, 3, 10, 20, 30),
			"4 lines, 2 colours: lines 2 and 3 in the notice's colour");
		Msg m1 = NoticeMsg("x.y", 1, 10, 20, 30, 50, 15, "ONLY", 3, blueWhite);
		Read r1 = ReadMsg(m1, true);
		Check(r1.lines.count == 3 && Is(r1, 0, 0, 170, 255), "1 line, 3 colours: line 0 takes the first");
		int r = 7, g = 8, b = 9;
		Check(!h9noticelines::Colour(r1.lines, -1, r, g, b) && !h9noticelines::Colour(r1.lines, 8, r, g, b) && r == 7 && g == 8 && b == 9,
			"a line outside 0..7 keeps the notice's colour");
	}
	// a line colour 0 0 0 is the text colour, as the notice's own 0 0 0 is
	{
		const int black[1][3] = {{0, 0, 0}};
		Msg m = NoticeMsg("x.y", 1, 10, 20, 30, 50, 15, "A\nB", 1, black);
		Read rd = ReadMsg(m, true);
		Check(Is(rd, 0, 1, 1, 1) && Is(rd, 1, 10, 20, 30), "a line of 0 0 0: the text colour");
	}
	// STATUS reads them the same way
	{
		Msg m = StatusMsg("x.s", 0, 170, 255, "TOP\nNEXT", 2, blueWhite);
		Read rd = ReadMsg(m, true);
		Check(rd.stored && rd.lines.count == 2 && Is(rd, 1, 255, 255, 255), "STATUS: the colours read");
		Check(ReadMsg(m, false).stored, "STATUS: a game that reads no colours keeps it");
		Msg none = StatusMsg("x.s", 0, 170, 255, "TOP\nNEXT", -1, blueWhite);
		Check(ReadMsg(none, true).stored && ReadMsg(none, true).lines.count == 0, "STATUS with no colours: kept");
	}
	// the largest notice ARP_SiegeAlarm sends stays within the server's 188 bytes (h9_vgui.inc's room for the text)
	{
		const int slotLen = 11, colours = 8;
		const int room = 188 - (1 + slotLen + 1 + 12) - 1 - (1 + 3 * colours);
		std::string text(room, 'X');
		int eight[8][3] = {};
		Msg m = NoticeMsg("siege.alarm", 1, 0, 170, 255, 50, 15, text.c_str(), colours, eight);
		Check((int)m.b.size() <= 188, "the longest notice with 8 colours is 188 bytes at most");
		Check(ReadMsg(m, true).lines.count == 8, "and its colours are read");
	}
	// the theme: blue and white are not purples; neither the player's colour nor h9_customvgui 0 moves them
	{
		const h9theme::Shift shifts[3] = {h9theme::ShiftFor(h9theme::SHIPPED_R, h9theme::SHIPPED_G, h9theme::SHIPPED_B),
			h9theme::ShiftFor(h9customvgui::STOCK_R, h9customvgui::STOCK_G, h9customvgui::STOCK_B), h9theme::ShiftFor(40, 160, 255)};
		bool same = true;
		for (const h9theme::Shift& sh : shifts)
		{
			int r = 0, g = 170, b = 255;
			h9theme::Move(sh, r, g, b);
			same = same && r == 0 && g == 170 && b == 255;
			r = g = b = 255;
			h9theme::Move(sh, r, g, b);
			same = same && r == 255 && g == 255 && b == 255;
		}
		Check(same, "0 170 255 and 255 255 255 stay as sent: shipped colour, h9_customvgui 0's grey-blue, a player's colour");
		int r = h9theme::SHIPPED_R, g = h9theme::SHIPPED_G, b = h9theme::SHIPPED_B;
		h9theme::Move(shifts[1], r, g, b);
		Check(!(r == h9theme::SHIPPED_R && g == h9theme::SHIPPED_G && b == h9theme::SHIPPED_B), "while H9's purple moves under h9_customvgui 0");
	}
	// the sources: the two readers read the colours right after their text, and the notice's paint draws each line in its colour
	{
		const std::string vg = ReadFile("../h9_vgui.cpp"), vp = ReadFile("../vgui_H9Panel.cpp"), vh = ReadFile("../h9_vgui.h");
		Check(!vg.empty() && !vp.empty() && !vh.empty(), "the sources are read (run from the tests folder)");
		const char* notice = "\tn.value = READ_SHORT();\n\tReadText(n.text, sizeof(n.text), true);\n\tif (!READ_OK())\n\t\treturn;\n"
							 "\t// After the text, the colours of its lines when the server sends them; a message that ends at the text has none.\n"
							 "\th9noticelines::Read(n.lines, READ_BYTE, READ_OK);\n\tn.clock = -1;\n\tStoreNotice(slot, n);\n";
		Check(vg.find(notice) != std::string::npos, "OpNotice reads the colours after its text, then stores the notice");
		const char* status = "\tn.clock = Max(-1, READ_SHORT());\n\tReadText(n.text, sizeof(n.text), true);\n\tif (!READ_OK())\n\t\treturn;\n"
							 "\th9noticelines::Read(n.lines, READ_BYTE, READ_OK);\n\tn.status = true;\n";
		Check(vg.find(status) != std::string::npos, "OpStatus reads the colours after its text");
		Check(vh.find("H9LineColours lines;") != std::string::npos && vh.find("#define H9V_PROTOCOL 11 ") != std::string::npos,
			"H9NoticeDef keeps them, and the protocol is 11");
		Check(vp.find("if (h9noticelines::Colour(m_Def.lines, m_iLineOf[i], lr, lg, lb) && lr == 0 && lg == 0 && lb == 0)\n\t\t\tH9TextColour(lr, lg, lb);\n"
					  "\t\tText(m_pFont, x, ty, m_szLines[i], lr, lg, lb);") != std::string::npos,
			"the notice's paint draws each line in its own colour");
	}

	// the rows of a notice: ten characters fit in a row here
	{
		char row[6][164];
		int from[6], n = 0;
		auto ten = [](const char* s) { return strlen(s) <= 10; };
		auto all = [](const char*) { return true; };
		Check(h9noticelines::Split("one\ntwo\n", row, from, 6, n, all) && n == 3 && !strcmp(row[0], "one") && !strcmp(row[1], "two") && !row[2][0] &&
				from[0] == 0 && from[1] == 1 && from[2] == 2,
			"lines that fit are the lines of the text");
		Check(h9noticelines::Split("", row, from, 6, n, ten) && n == 1 && !row[0][0], "no text is one empty row");
		Check(h9noticelines::Split("1\n2\n3\n4\n5\n6\n7", row, from, 6, n, ten) && n == 6 && !strcmp(row[5], "6"), "six lines at most, as sent");
		Check(h9noticelines::Split("the ship is in space\nred", row, from, 6, n, ten) && n == 4 && !strcmp(row[0], "the ship") &&
				!strcmp(row[1], "is in") && !strcmp(row[2], "space") && !strcmp(row[3], "red") && from[2] == 0 && from[3] == 1,
			"a wide line goes on in the next row at a space, and the rows know their line");
		h9noticelines::Split("aa bb  cccccccccccccccc d\nred", row, from, 6, n, ten);
		Check(n == 4 && !strcmp(row[0], "aa bb") && !strcmp(row[1], "cccccccccc") && !strcmp(row[2], "cccccc d") && !strcmp(row[3], "red"),
			"a word wider than a row is cut");
		Check(!h9noticelines::Split("aaaaaaaa bbbbbbbb cccccccc dddddddd eeeeeeee ffffffff gggggggg", row, from, 6, n, ten) && n == 6, "more rows than there are: says so");
	}

	if (argc > 1)
		ReadWire(argv[1]);

	printf("%d checks, %d failed\n", g_checks, g_failed);
	return g_failed ? 1 : 0;
}
