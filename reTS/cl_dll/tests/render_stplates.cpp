// Strategy's name plates and the commander's star (h9_stplates_v2.h): their rules checked, and a picture drawn by their own painter over a CPU
// stand-in for TriAPI (cmdui_raster.h).
//   cl /std:c++17 /EHsc /I.. render_stplates.cpp ..\h9_cmdui.cpp && render_stplates.exe <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_stplates_v2.h"

#include <stdlib.h>
#include <string>

using namespace h9plate;

static int s_bad;
static void Check(bool ok, const char* what)
{
	if (!ok)
		s_bad++, printf("FAIL %s\n", what);
}
static Item Of(int id, const char* name, float x, float y, float dist, int health, int side = 1)
{
	Item i = {};
	i.id = id, i.plate = true, i.side = side, i.dist = dist, i.x = x, i.y = y, i.clear = 1, i.health = health;
	snprintf(i.name, sizeof(i.name), "%s", name);
	return i;
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "render_stplates <fonts> <out folder> [backdrop.ppm|-] [W H]\n");
		return 2;
	}
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	RasterGfx g(W, H, argv[1]);
	if (argc > 3 && argv[3][0] != '-')
		g.LoadPpm(argv[3]);
	cmdui::Ui ui(g);
	ui.Begin(1.0f);
	Painter p(ui);
	const float k = H / 1080.0f;

	// the rules
	Item a = Of(1, "Ada", 500, 500, 400, 80);
	Check(PlateAlpha(a) == 1.0f, "near: whole");
	a.dist = 1250;
	Check(PlateAlpha(a) > 0.4f && PlateAlpha(a) < 0.6f, "half way: half");
	a.dist = MAN_FAR;
	Check(PlateAlpha(a) == 0.0f, "far: none");
	a.aimed = true;
	Check(PlateAlpha(a) == 1.0f, "far but aimed at: whole");
	a.fog = 0.9f;
	Check(PlateAlpha(a) == 0.0f, "in the haze: none, aimed at or not");
	a.fog = 0, a.dist = 400, a.clear = 0;
	Check(PlateAlpha(a) == 0.0f, "behind a wall: none");
	a.clear = 1, a.star = true, a.aimed = false, a.dist = 3000;
	Check(PlateAlpha(a) == 0.0f && StarAlpha(a) > 0.5f, "the star is seen farther than the name");
	Check(Ease(0, true, 0.09f) > 0.4f && Ease(1, false, 1.0f) == 0.0f && Ease(0.9f, true, 1.0f) == 1.0f, "it comes and goes in a moment");
	Check(FogAt(1000, 500, 1500) == 0.5f && FogAt(100, 500, 1500) == 0.0f && FogAt(1000, 0, 0) == 0.0f, "the haze before him");
	{
		static Item heap[40];
		for (int i = 0; i < 40; i++)
			heap[i] = Of(i + 1, "Somebody", W * 0.5f + (i % 8) * 9 * k, H * 0.5f + (i / 8) * 6 * k, 900.0f - i * 10, 100);
		heap[3].aimed = true;
		int shown[MAX_SHOWN];
		const int n = p.Pick(heap, 40, shown);
		Check(n == 1 && shown[0] == 3, "a heap of people: one label, his at the crosshair");
		for (int i = 0; i < 40; i++)
			heap[i].x = W * (0.05f + 0.1f * (i % 10)), heap[i].y = H * (0.2f + 0.2f * (i / 10)), heap[i].aimed = false;
		const int m = p.Pick(heap, 40, shown);
		bool nearest = m == MAX_SHOWN;
		for (int i = 0; i < m; i++)
			nearest = nearest && shown[i] == 39 - i;
		Check(nearest, "spread out: the nearest eight");
	}
	{
		Item c = Of(9, "LIGHT TANK \xB7 A very long name that goes on and on and does not end", 900, 500, 500, 50);
		c.car = true;
		p.Measure(c);
		Check(c.pw < ui.S(330), "a long name is cut");
	}

	// the picture
	Item it[8];
	int n = 0;
	it[n++] = Of(1, "Pvt Ortega", 295 * k, 320 * k, 500, 65);
	Item& boss = it[n] = Of(2, "Voss", 640 * k, 330 * k, 450, 92);
	boss.star = true, n++;
	Item& car = it[n] = Of(100, "LIGHT TANK \xB7 Kane", 1130 * k, 415 * k, 600, 100);
	car.car = true, n++;
	Item& apc = it[n] = Of(101, "APC \xB7 Hale", 1500 * k, 420 * k, 900, 41);
	apc.car = apc.star = true, n++;
	Item& aim = it[n] = Of(3, "Sgt Whitlock", 960 * k, 640 * k, 300, 24);
	aim.aimed = true, snprintf(aim.sub, sizeof(aim.sub), "COMBAT ENGINEER"), n++;
	Item& far_ = it[n] = Of(4, "Marlow", 460 * k, 420 * k, 1300, 80);
	(void)far_, n++;
	Item& red = it[n] = Of(5, "Insurgent 6", 1750 * k, 640 * k, 500, 70, 2);
	red.star = true, n++;
	Item& tr = it[n] = Of(102, "TANK", 330 * k, 760 * k, 500, 77);
	tr.car = tr.aimed = true, snprintf(tr.sub, sizeof(tr.sub), "Kane driver \xB7 Ada gunner \xB7 AI commander"), n++;
	p.Draw(it, n);
	char size[48];
	snprintf(size, sizeof(size), "/stplates_%dx%d.ppm", W, H);
	g.SavePpm((std::string(argv[2]) + size).c_str());
	printf("%s\n", s_bad ? "stplates: FAILED" : "stplates: all rules hold");
	return s_bad ? 1 : 0;
}
