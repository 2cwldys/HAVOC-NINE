// The katana's direction markers (h9_blade_marker.h) by their own painter, over a CPU stand-in for TriAPI (cmdui_raster.h).
//   render_blademarker <fonts folder> <out.ppm>
#include "cmdui_raster.h"
#include "../h9_blade_marker.h"

using namespace h9blade;

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "render_blademarker <fonts folder> <out.ppm>\n");
		return 2;
	}
	const int W = 1200, H = 1280;
	RasterGfx g(W, H, argv[1]);
	cmdui::Ui ui(g);
	ui.Begin(1.0f);
	ui.Rect(0, 0, W, H, {70, 74, 80}, 255);
	ui.Rect(0, H / 2.0f, W, H / 2.0f, {150, 146, 138}, 255);
	for (int row = 0; row < 3; row++) // a cut just raised, one fully charged, a guard; the rest state at the left
		for (int d = DIR_NONE; d < DIR_COUNT; d++)
		{
			Mark m = {d, row == 2, row == 1 ? 1.0f : 0.0f, d == DIR_NONE ? 0.0f : 1.0f, 0.45f};
			DrawMark(ui, 120.0f + d * 240, 110.0f + row * 200, row == 1 ? 60.0f : 34.0f, m);
		}
	for (int row = 0; row < 2; row++) // an enemy's cut around the middle: from far and near, and with the guard on its side
		for (int d = DIR_LEFT; d < DIR_COUNT; d++)
			DrawIncoming(ui, 150.0f + (d - 1) * 300, 780.0f + row * 320, 118.0f, d, 1.0f, d * 0.25f, row == 1);
	g.SavePpm(argv[2]);
	return 0;
}
