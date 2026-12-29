// The radio's plates (h9_radiomsg_v2.h) over a CPU stand-in for TriAPI (cmdui_raster.h).
//   render_radiomsg_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_radiomsg_v2.h"
#include <stdlib.h>
#include <string>

static int s_failed = 0, s_checks = 0;
#define CHECK(x) do { s_checks++; if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)

static h9radio::Line Say(int flags, const char* channel, const char* name, const char* words, float at)
{
	h9radio::Line l;
	l.flags = flags;
	l.at = at;
	snprintf(l.channel, sizeof(l.channel), "%s", channel);
	snprintf(l.name, sizeof(l.name), "%s", name);
	snprintf(l.words, sizeof(l.words), "%s", words);
	return l;
}

int main(int argc, char** argv)
{
	if (argc < 3)
		return 1;
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	const char* const LONG = "All units fall back to the north gate, they have a turret on the bridge and two men on the roof, do not go through the market or anywhere near it";
	h9radio::Stack s;
	s.Add(Say(0, "145.5", "Unknown voice", "Anybody there?", 0));
	s.Add(Say(1, "417.5", "Maximilian Verhoeven", "Copy.", 0.5f));
	s.Add(Say(0, "145.5", "Unknown voice", LONG, 1));
	s.Add(Say(3, "417.5", "Neo", "On my way to the hangar.", 1.5f));
	s.Add(Say(1, "233.1", "A name that has two and thirty c", "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 2));
	CHECK(s.n == 5);

	RasterGfx g(W, H, argv[1]);
	if (argc > 3 && argv[3][0] != '-')
		g.LoadPpm(argv[3]);
	cmdui::Ui ui(g);
	ui.Begin(1.0f);
	int w, h;
	h9radio::Size(ui, s, w, h);
	CHECK(w > 0 && w < W / 2 && h > 0 && h < H * 62 / 100);
	const h9radio::Sizes z = h9radio::Measure(ui);
	static h9radio::Laid laid[h9radio::MOST];
	float tall;
	h9radio::LayAll(ui, s, z, laid, tall);
	for (int i = 0; i < s.n; i++)
	{
		CHECK(laid[i].rows >= 1 && laid[i].rows <= h9radio::ROWS);
		for (int r = 0; r < laid[i].rows; r++)
			CHECK(ui.TextW(laid[i].row[r], cmdui::F_BODY_MED, z.words) <= z.w - z.pad * 2 + 1);
	}
	h9radio::Draw(ui, s, 3.0f, ui.S(28), H * 0.62f - h);
	g.SavePpm((std::string(argv[2]) + "/radio_five.ppm").c_str());

	// a sixth: the oldest goes; each goes when its time is over; a clock that starts again takes them all
	s.Add(Say(0, "100.0", "Neo", "Six.", 3));
	CHECK(s.n == 5 && !strcmp(s.l[4].words, "Six.") && !strcmp(s.l[0].words, "Copy."));
	s.Tidy(3.1f);
	CHECK(s.n == 5);
	s.Tidy(0.5f + h9radio::Life(s.l[0]));
	CHECK(s.n == 4);
	CHECK(h9radio::Alpha(s.l[3], 5) == 1.0f && h9radio::Alpha(s.l[3], 3) == 0.0f);
	s.Tidy(0.0f);
	CHECK(s.n <= 1); // only what came within the last second of a clock that went back is let be
	s.Tidy(100.0f);
	CHECK(s.n == 0);
	printf("%d checks, %d failed\n", s_checks, s_failed);
	return s_failed ? 1 : 0;
}
