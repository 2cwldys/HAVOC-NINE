// The hit marker (h9_hitmark_calc.h), without the engine; given a fonts folder and a file it also draws every kind into a PPM picture.
//   hitmark_test [<fonts folder> <out.ppm>]
#include "cmdui_raster.h"
#include "../h9_hitmark_calc.h"

#include <string.h>

using namespace h9hit;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}

int main(int argc, char** argv)
{
	Mark m;
	Expect(!Parse(0, m) && !Parse(8, m) && !Parse(5, m) && !Parse(64, m) && !Parse(-1, m), "bytes that say nothing are refused");
	Expect(Parse(HIT | (2 << 4), m) && m.kind == HIT && m.force == 2, "a hit and its force");
	Expect(Parse(HEAD | KILL | (3 << 4), m) && m.kind == (HEAD | KILL) && m.force == 3, "a kill by the head");

	const int kinds[] = {DULL, ARMOUR, HIT, HEAD, ARMOUR | KILL, HIT | KILL, HEAD | KILL};
	for (int k : kinds)
	{
		float most = 0;
		for (int f = 0; f < 4; f++)
			for (float t = 0; t < Life(k); t += 0.01f)
			{
				const Look l = LookOf(k, f, t);
				float s[STROKES][4];
				const int n = StrokesOf(k, l, s);
				Expect(n == ((k & 7) == ARMOUR ? 8 : 4), "how many strokes");
				for (int i = 0; i < n; i++)
				{
					const float a = sqrtf(s[i][0] * s[i][0] + s[i][1] * s[i][1]), b = sqrtf(s[i][2] * s[i][2] + s[i][3] * s[i][3]);
					Expect(a >= 6.9f && b >= 6.9f, "the aim point stays free");
					most = fmaxf(most, fmaxf(a, b));
				}
				Expect(l.alpha > 0 && l.alpha <= 1, "it shows");
			}
		Expect(most < 40, "it stays small");
		Expect(LookOf(k, 0, Life(k)).alpha == 0 && LookOf(k, 0, -1).alpha == 0, "and goes");
		const Snd s = SoundOf(k);
		Expect(s.volume > 0 && s.volume <= 1 && strstr(s.file, "h9/strategy/hit_") == s.file, "a sound of its own");
	}
	Expect(Life(HIT | KILL) > Life(HIT) && Life(HIT) > Life(DULL), "a kill's stays longest");
	Expect(LookOf(HIT, 3, 0).gap > LookOf(HIT, 0, 0).gap && LookOf(HIT, 3, 0.1f).gap == LookOf(HIT, 0, 0.1f).gap, "a hard hit kicks it wider, for a moment");

	Mark kill;
	kill.kind = HIT | KILL, kill.at = 10;
	Expect(!Replaces(kill, HIT, 10.1f) && Replaces(kill, HIT | KILL, 10.1f) && Replaces(kill, HIT, 10.4f), "a kill's is not wiped by the next round's");
	Expect(Replaces(kill, HIT, 2.0f), "a clock that began again lets it go");
	Mark hit;
	hit.kind = HIT, hit.at = 10;
	Expect(Replaces(hit, DULL, 10.01f), "a hit's is");

	if (argc >= 3)
	{
		const int W = 7 * 110, H = 330;
		RasterGfx g(W, H, argv[1]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		ui.ScaleTo(1.0f);
		ui.Rect(0, 0, W, 110, {60, 66, 60}, 255);
		ui.Rect(0, 110, W, 110, {225, 228, 232}, 255);
		ui.Rect(0, 220, W, 110, {120, 104, 84}, 255);
		for (int row = 0; row < 3; row++)
			for (int i = 0; i < 7; i++)
			{
				const Look l = LookOf(kinds[i], 1, row == 2 ? 0.02f : 0.1f);
				float s[STROKES][4];
				const int n = StrokesOf(kinds[i], l, s);
				const float cx = 55.0f + i * 110, cy = 55.0f + row * 110;
				for (int pass = 0; pass < 2; pass++)
					for (int j = 0; j < n; j++)
						ui.Line(cx + s[j][0], cy + s[j][1], cx + s[j][2], cy + s[j][3], pass ? l.width : l.width + 2,
							pass ? cmdui::Rgb{(uint8_t)l.r, (uint8_t)l.g, (uint8_t)l.b} : cmdui::Rgb{0, 0, 0}, (int)(l.alpha * 235) / (pass ? 1 : 2));
			}
		g.SavePpm(argv[2]);
	}
	printf("%d checks, %d failed\n", s_checks, s_bad);
	return s_bad ? 1 : 0;
}
