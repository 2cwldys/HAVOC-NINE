// "Press E to use" beside the crosshair in the new look (h9_usehint_v2.h) over a CPU stand-in for TriAPI (cmdui_raster.h).
//   render_usehint_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_usehint_v2.h"
#include <stdlib.h>
#include <string>

static int s_failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)

int main(int argc, char** argv)
{
	if (argc < 3)
		return 1;
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	const struct { int state; const char* words; const char* key; const char* name; } shots[] = {
		{h9usehint::USABLE, "to use", "E", "use"}, {h9usehint::LOCKED, "Locked", "E", "locked"}, {h9usehint::USABLE, "for implants, 2500 credits", "MOUSE3", "long"}, {h9usehint::USABLE, "to talk", "", "unbound"}};
	for (const auto& shot : shots)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		h9usehint::Said s;
		h9usehint::Set(s, shot.state, shot.words);
		const h9usehint::Box b = h9usehint::Draw(ui, s, shot.key, 1.0f);
		CHECK(b.x > W / 2 + 8 && b.x + b.w < W && b.y > 0 && b.y + b.h < H && b.w > b.h);
		g.SavePpm((std::string(argv[2]) + "/usehint_" + shot.name + ".ppm").c_str());
	}
	printf("%d failed\n", s_failed);
	return s_failed ? 1 : 0;
}
