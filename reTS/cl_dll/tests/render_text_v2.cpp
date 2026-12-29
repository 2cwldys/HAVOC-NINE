// The long text's window (h9_longtext_v2.h) and the chat bubble (h9_chatbubble_v2.h) in the new look over a CPU stand-in for TriAPI (cmdui_raster.h),
// and the checks: every line is as wide as it may be at most, no letter of a text is lost, hostile texts end.
//   render_text_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
// Built as a DLL (cl /LD; nothing to start) it exports run(argc, argv).
#include "cmdui_raster.h"
#include "../h9_longtext_v2.h"
#include "../h9_chatbubble_v2.h"

#include <stdlib.h>
#include <string>

using namespace cmdui;

static int s_failed = 0, s_checks = 0;
#define CHECK(x) do { s_checks++; if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)

static std::string Letters(const char* s)
{
	std::string o;
	for (; *s; s++)
		if (*s != ' ')
			o += *s;
	return o;
}

#ifdef _WINDLL
extern "C" __declspec(dllexport) int run(int argc, char** argv)
#else
int main(int argc, char** argv)
#endif
{
	if (argc < 3)
		return 1;
	s_failed = s_checks = 0;
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	const char* back = argc > 3 && argv[3][0] != '-' ? argv[3] : nullptr;
	const auto X = [&](float v) { return floorf(v * W / 640); };
	const auto Y = [&](float v) { return floorf(v * H / 480); };
	{
		RasterGfx g(W, H, argv[1]);
		if (back)
			g.LoadPpm(back);
		Ui ui(g);
		ui.Begin(1.0f);
		const float x = X(112), y = Y(80), w = X(424), h = Y(312);
		longtext::Frame(ui, x, y, w, h, "Welcome");
		const float tx = x + X(16), ty = y + Y(48), tw = w - X(32), th = h - Y(108);
		longtext::Lines(ui, tx, ty, tw, "Welcome to HAVOC 9 -- The Specialists 3.0, heavily modified.\n\nProgressive siege, team elimination and roleplay, on the H9XASH client.\n\nOPEN PAGE below for the full welcome: what the project is, how to make an account, and how to help if you would like to.\n\nhttps://havoc9.org/",
			F_BODY, longtext::TEXT_PX, longtext::LINE_H, TEXT, ty, ty + th);
		longtext::Button(ui, tx, y + h - Y(16) - Y(30), X(100), Y(30), "OK", false);
		g.SavePpm((std::string(argv[2]) + "/text_window_" + std::to_string(W) + ".ppm").c_str());
	}
	RasterGfx g(W, H, argv[1]);
	if (back)
		g.LoadPpm(back);
	Ui ui(g);
	ui.Begin(1.0f);
	const Rgb blue = {90, 150, 235}, lit = {182, 145, 234};
	static const struct
	{
		const char *name, *text;
		Rgb c;
		int tone;
		bool box;
		float k;
	} say[] = {{"Mara Voss", "The lift is dead. Take the stairs behind the bar, I hold the door.", blue, bubble2::TONE_PLAIN, true, 1}, {"", "Is anybody at the starport?", lit, bubble2::TONE_PLAIN, true, 1},
		{"Mara Voss", "hands over a sealed envelope", blue, bubble2::TONE_ACTION, true, 1}, {"Mara Voss", "!! GET AWAY FROM THE PAD !!", blue, bubble2::TONE_SHOUT, true, 1}, {"Mara Voss", "Words alone, over the world", blue, bubble2::TONE_PLAIN, false, 1}, {"Mara Voss", "The large size", blue, bubble2::TONE_PLAIN, true, 1.45f},
		{"", "The smallest", lit, bubble2::TONE_PLAIN, true, 0.62f}};
	float px = 40;
	for (const auto& s : say)
	{
		bubble2::Look l;
		bubble2::Fit(ui, s.name, s.text, 3, s.k, s.box, W * 0.3f, l);
		CHECK(l.w <= W * 0.3f + 1 && l.n > 0);
		const float y = H * 0.4f - l.h;
		bubble2::Paint(ui, l, px, y, s.c, s.tone);
		const Pt tail[3] = {{px + l.w / 2 - ui.S(9), y + l.h}, {px + l.w / 2 + ui.S(9), y + l.h}, {px + l.w / 2, y + l.h + ui.S(9)}};
		ui.Poly(tail, 3, s.c, 255);
		px += l.w + 24;
	}
	g.SavePpm((std::string(argv[2]) + "/text_bubbles_" + std::to_string(W) + ".ppm").c_str());

	// nothing of the words is lost while they fit in five lines; a word without end is broken; what does not fit ends in "..."
	char word[161], text[161];
	memset(word, 'W', 160), word[160] = 0;
	for (int i = 0; i < 160; i++)
		text[i] = i % 9 == 8 ? ' ' : 'n';
	text[159] = 0, text[160] = 0;
	for (float w : {W * 0.3f, W * 0.12f, 60.0f})
		for (const char* t : std::initializer_list<const char*>{word, text, "a", "  a  b ", "", "\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9"})
			for (int lines = 1; lines <= 5; lines++)
			{
				bubble2::Look l;
				bubble2::Fit(ui, word, t, lines, 1, true, w, l);
				CHECK(l.n <= lines);
				std::string all;
				for (int i = 0; i < l.n; i++)
				{
					CHECK(strlen(l.line[i]) <= 3 || ui.TextW(l.line[i], F_BODY, 22) <= w - 2 * ui.S(bubble2::PAD_X) + 1);
					CHECK((((unsigned char)l.line[i][0]) & 0xC0) != 0x80);
					all += Letters(l.line[i]);
				}
				const bool cut = all.size() >= 3 && all.substr(all.size() - 3) == "...";
				CHECK(cut || all == Letters(t));
			}
	for (const char* t : std::initializer_list<const char*>{word, text, "\n\n\n", "a\r\nb", "\t x"})
		CHECK(longtext::Lines(ui, 0, 0, 100, t, F_BODY, 21, 28, TEXT, 0, 100, false) >= ui.S(28));
	CHECK(fabsf(longtext::Lines(ui, 0, 0, 900, "a\r\n\r\nb", F_BODY, 21, 28, TEXT, 0, 100, false) - 3 * ui.S(28)) < 1);
	printf("%s (%d checks)\n", s_failed ? "FAILED" : "render_text_v2: ok", s_checks);
	fflush(stdout);
	return s_failed ? 1 : 0;
}
