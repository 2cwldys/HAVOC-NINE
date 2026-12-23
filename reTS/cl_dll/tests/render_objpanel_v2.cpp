// The objectives, their popup and the key list in the new look (ms\objpanel_v2.h) over a CPU stand-in for TriAPI (cmdui_raster.h): one screen with
// all of them, and the checks: no panel is taller than it may be, every row and box lies inside its panel, a rolled-up one is its title alone.
//   render_objpanel_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
// Built as a DLL (cl /LD; nothing to start) it exports run(argc, argv).
#include "cmdui_raster.h"
#include "../ms/objpanel_v2.h"

#include <stdlib.h>
#include <string>

using namespace msobj2;

static int s_failed = 0, s_checks = 0;
#define CHECK(x) do { s_checks++; if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)

static void Inside(Ui& ui, const Look& l, float maxH)
{
	CHECK(l.h > 0 && l.h <= maxH + 1);
	HudKit kit(ui);
	kit.k = l.k;
	const float avail = l.w - 2 * kit.Z(l.banner ? 20 : PAD_X) + 1;
	for (int i = 1; i < l.n && !l.rolled; i++)
	{
		const ORow& r = l.row[i];
		CHECK(r.y >= l.headH - 1 && r.y + r.h <= l.h + 1);
		if (r.style == R_TEXT || r.style == R_DIM || r.style == R_DONE)
			CHECK(kit.W(r.text, l.banner ? F_BODY_BOLD : F_BODY, l.banner ? 23.0f : 20.0f) <= avail);
	}
	if (l.rolled)
		CHECK(l.h == (int)(l.headH + 0.5f));
	if (l.boxes)
		CHECK(l.roll.x0 > 0 && l.roll.x1 < l.close.x0 && l.close.x1 < l.w && l.close.y0 > 0 && l.close.y1 <= l.h);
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
	RasterGfx g(W, H, argv[1]);
	if (argc > 3 && argv[3][0] != '-')
		g.LoadPpm(argv[3]);
	Ui ui(g);
	ui.Begin(1.0f);
	const int margin = 8, wide = W * 20 / 100 > 200 ? W * 20 / 100 : 200, keysW = W * 22 / 100 > 220 ? W * 22 / 100 : 220, popW = W * 30 / 100 > 260 ? W * 30 / 100 : 260;
	static Look l;

	Rows a;
	a.Add(R_HEAD, "Objectives");
	a.Add(R_DONE, "Reach the upper laboratory");
	a.Add(R_GAP, "");
	a.Add(R_TEXT, "Find the access cards of the science team");
	a.Add(R_COUNT, "2 of 3", "", 2, 3);
	a.Add(R_GAP, "");
	a.Add(R_TEXT, "Shut down the reactor before the crew arrives");
	Fit(ui, a, false, wide, H * 0.45f, false, true, l);
	Inside(ui, l, H * 0.45f);
	Paint(ui, l, (float)(W - l.w - margin), H * 0.28f, false, false);
	Fit(ui, a, false, wide, H * 0.45f, true, true, l);
	Inside(ui, l, H * 0.45f);
	Paint(ui, l, (float)(W - l.w - margin), H * 0.60f, true, false);

	Rows k;
	k.Add(R_HEAD, "Keys");
	int n;
	const msobj::KeyDef* defs = msobj::KeyDefs(n);
	static const char* const bound[] = {"e", "i", nullptr, nullptr, "p", nullptr, "j", "q", "x", "alt", "g", "o", "y", "tab"};
	for (int i = 0; i < n; i++)
	{
		char right[32];
		if (msobj::KeyRow(defs[i], msobj::MODE_ADVENTURE, 2, bound[i], right, sizeof(right)))
			k.Add(R_KEY, defs[i].what, right);
	}
	k.Add(R_GAP, "");
	k.Add(R_DIM, "Type h9_keys in the console to see this again.");
	Fit(ui, k, false, keysW, H * 0.6f, false, true, l);
	Inside(ui, l, H * 0.6f);
	CHECK(l.n >= 16);
	Paint(ui, l, (float)margin, (H - l.h) / 2.0f, false, true);

	float py = H * 0.15f;
	static const struct
	{
		const char *head, *text, *count;
		int have, need, done;
	} pops[3] = {{"NEW OBJECTIVE", "Find the access cards of the science team", "0 of 3", 0, 3, 0}, {"OBJECTIVE UPDATED", "Find the access cards of the science team", "2 of 3", 2, 3, 0},
		{"OBJECTIVE COMPLETE", "Reach the upper laboratory", nullptr, 0, 0, 1}};
	for (const auto& p : pops)
	{
		Rows r;
		r.Add(R_HEAD, p.head, "", p.done);
		r.Add(R_TEXT, p.text);
		if (p.count)
			r.Add(R_COUNT, p.count, "", p.have, p.need);
		Fit(ui, r, true, popW, H * 0.25f, false, false, l);
		Inside(ui, l, H * 0.25f);
		Paint(ui, l, (float)(W - l.w) / 2, py, false, false);
		py += l.h + 12;
	}
	g.SavePpm((std::string(argv[2]) + "/objpanel_" + std::to_string(W) + ".ppm").c_str());

	// texts without end or spaces, and more rows than there is room for
	char longText[msobj::TEXT_MAX], word[msobj::TEXT_MAX];
	memset(word, 'W', sizeof(word)), word[sizeof(word) - 1] = 0;
	for (int i = 0; i < (int)sizeof(longText); i++)
		longText[i] = i % 7 == 6 ? ' ' : 'm';
	longText[sizeof(longText) - 1] = 0;
	Rows h;
	h.Add(R_HEAD, "Objectives");
	for (int i = 0; i < 16; i++)
		h.Add(i & 1 ? R_DONE : R_TEXT, i == 3 ? word : longText);
	for (int b = 0; b < 2; b++)
	{
		Fit(ui, h, b != 0, wide, H * 0.45f, false, !b, l);
		Inside(ui, l, H * 0.45f);
		CHECK(l.n > 4);
	}
	printf("%s (%d checks)\n", s_failed ? "FAILED" : "render_objpanel_v2: ok", s_checks);
	fflush(stdout);
	return s_failed ? 1 : 0;
}
