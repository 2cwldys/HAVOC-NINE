// The stamina tube (h9_stamina_bar.h) by its own painter, over a CPU stand-in for TriAPI (cmdui_raster.h), and its liquid's rules.
//   render_stamina <fonts folder> <out.ppm>
#include "cmdui_raster.h"
#include "../h9_stamina_bar.h"

using namespace h9stamina;

static int s_checks, s_failed;
#define CHECK(x) do { s_checks++; if (!(x)) { s_failed++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

int main(int argc, char** argv)
{
	if (argc < 3)
		return 2;
	// the level is the value, at any frame rate, and the surface stays where it can be
	for (float fps : {20.0f, 60.0f, 144.0f, 500.0f})
	{
		Liquid q;
		q.Step(0.01f, 100.0f, 0, 0);
		CHECK(q.level == 1.0f);
		for (float value : {92.0f, 40.0f, 41.0f, 0.0f, -100.0f, 100.0f, 7.0f})
		{
			for (int i = 0; i < fps; i++) // a second of it, thrown about
			{
				q.Step(1.0f / fps, value, i % 40 < 20 ? 1.0f : -1.0f, i % 30 == 0 ? 1.0f : 0.0f);
				for (float h : q.h)
					CHECK(h >= -0.6f && h <= 0.6f);
			}
			CHECK(fabsf(q.level - fmaxf(value, 0.0f) * 0.01f) < 0.0001f);
		}
		for (int i = 0; i < fps * 5; i++)
			q.Step(1.0f / fps, 7.0f, 0, 0);
		for (float h : q.h) // it comes to rest
			CHECK(fabsf(h) < 0.01f);
	}
	printf("%d checks, %d failed\n", s_checks, s_failed);

	const int W = 1240, H = 420;
	RasterGfx g(W, H, argv[1]);
	cmdui::Ui ui(g);
	ui.Begin(1.0f);
	ui.ScaleTo(2.0f);
	ui.Rect(0, 0, W, H, {70, 74, 80}, 255);
	ui.Rect(W / 2.0f, 0, W / 2.0f, H, {150, 146, 138}, 255);
	const float value[8] = {100, 80, 60, 40, 25, 10, 3, -20}, push[8] = {0, 1, -1, 0, 1, 0, 0, 0};
	for (int i = 0; i < 8; i++)
	{
		Liquid q;
		q.Step(0.01f, fminf(100.0f, value[i] + 15), 0, 0);
		q.time = i * 1.7f;
		for (int k = 0; k < 14; k++)
			q.Step(1 / 60.0f, value[i], push[i], k == 6 && i == 3 ? 1.0f : 0.0f);
		for (int k = 0; k < 30; k++)
			q.Step(1 / 60.0f, value[i], push[i], 0);
		Draw(ui, q, 60.0f + i * 150, 60, ui.S(18), ui.S(165), value[i] <= 0);
	}
	g.SavePpm(argv[2]);
	return s_failed != 0;
}
