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

// The owner's case: ts_matchmode's floating class icon and the name plate over the same head. was: the icon floats over everybody, no plate has
// it; else as h9_stplates.cpp does it. One man, five close together, the commander, one far away, one behind the reach of a plate.
static void Icons(RasterGfx& g, Painter& p, bool was)
{
	const float W = (float)g.Width(), H = (float)g.Height(), f = W / 2; // a field of view of 90
	struct Who { const char* name; const char* sub; int icon; float side, up, dist; int health; bool star, aimed; };
	static const Who who[] = {{"Pvt Ortega", "", 1, -300, 60, 480, 65, false, false}, {"Voss", "", 7, -105, 70, 420, 92, true, false},
		{"Ada", "", 6, 60, 30, 380, 100, false, false}, {"Kane", "", 4, 95, 32, 420, 88, false, false}, {"Hale", "", 5, 150, 26, 400, 71, false, false}, {"Sgt Whitlock", "", 3, 190, 34, 460, 40, false, false},
		{"Marlow", "", 2, 262, 30, 410, 100, false, false}, {"Insurgent 6", "COMBAT ENGINEER", 11, -40, -60, 260, 24, false, true}, {"Reyes", "", 8, -640, 40, 1450, 80, false, false}, {"Too Far", "", 2, 900, 40, 2100, 80, false, false}};
	Item it[16];
	int n = 0;
	for (const Who& w : who)
	{
		Item& i = it[n] = Of(n + 1, w.name, W / 2 + w.side * f / w.dist, H / 2 - w.up * f / w.dist, w.dist, w.health, w.icon > 9 ? 2 : 1);
		i.icon = was ? 0 : w.icon, i.unit = f / w.dist, i.star = w.star, i.aimed = w.aimed, snprintf(i.sub, sizeof(i.sub), "%s", w.sub), n++;
	}
	int shown[MAX_SHOWN];
	p.Pick(it, n, shown);
	for (int k = 0; k < n; k++) // the world is drawn before the plates: 16 units of the world a side, 6 over the plate's foot
	{
		const int px = (int)(16 * f / it[k].dist);
		p.ui.SpriteFrame(H9PLATE_SPRITE, who[k].icon - 1, it[k].x - px / 2.0f, it[k].y - 6 * f / it[k].dist - px / 2.0f, px, (int)(255 * (was ? 1.0f : FloatLeft(it[k]))));
	}
	for (int k = 0; k < n; k++)
		snprintf(it[k].name, sizeof(it[k].name), "%s", who[k].name);
	p.Draw(it, n);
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
	if (argc > 6) // "before" or "after": the class icons alone
	{
		Icons(g, p, !strcmp(argv[6], "before"));
		char file[64];
		snprintf(file, sizeof(file), "/icons_%s_%dx%d.ppm", argv[6], W, H);
		g.SavePpm((std::string(argv[2]) + file).c_str());
		return 0;
	}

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
	Check(ClassOf(0) == 0 && ClassOf(2) == 2 && ClassOf(9) == 9 && ClassOf(10) == 1 && ClassOf(11) == 2, "the other side's icons stand after the first's: the same classes");
	{
		Item two[2] = {Of(1, "Ada", 500, 500, 300, 100), Of(2, "Kane", 510, 505, 400, 100)};
		two[0].icon = 1, two[1].icon = 2;
		int shown[MAX_SHOWN];
		const float bare = (p.Measure(two[0]), two[0].pw);
		const int n = p.Pick(two, 2, shown);
		Check(n == 1 && FloatLeft(two[0]) == 0.0f && FloatLeft(two[1]) == 1.0f, "his plate shows the icon; the one whose plate gave way keeps his over his head");
		two[1].unit = 1.2f, p.Pick(two, 2, shown);
		const auto off = [&](const Item& i, const Item& b) { return i.ax >= b.px + b.pw || i.ax + i.as <= b.px || i.ay >= b.py + b.ph || i.ay + i.as <= b.py; };
		Check(two[1].aside && FloatLeft(two[1]) == 0.0f && two[1].as > 0 && off(two[1], two[0]), "his icon does not lie on the nearer one's plate, and it is not gone");
		two[1].x = 900, p.Pick(two, 2, shown);
		Check(!two[1].aside, "nobody near: nothing is moved");
		static Item crowd[20];
		for (int i = 0; i < 20; i++)
			crowd[i] = Of(i + 1, "Somebody", W * 0.5f + (i % 5) * 34 * k, H * 0.5f + (i / 5) * 9 * k, 300.0f + i * 40, 100), crowd[i].icon = i % 9 + 1, crowd[i].unit = 960 * k / crowd[i].dist, crowd[i].star = i == 7;
		const int got = p.Pick(crowd, 20, shown);
		bool clear = true;
		int moved = 0, over = 0;
		for (int i = 0; i < 20; i++)
		{
			moved += crowd[i].aside;
			const auto fl = p.Floating(crowd[i]);
			for (int j = 0; j < got; j++)
			{
				const Item& b = crowd[shown[j]];
				clear = clear && (!crowd[i].aside || off(crowd[i], b));
				over += crowd[i].alpha <= 0 && !crowd[i].aside && p.Touch(fl, {b.px, b.py, b.pw, b.ph}, 0);
			}
			for (int j = 0; j < i; j++)
				clear = clear && (!crowd[i].aside || !crowd[j].aside || !p.Touch({crowd[i].ax, crowd[i].ay, crowd[i].as, crowd[i].as}, {crowd[j].ax, crowd[j].ay, crowd[j].as, crowd[j].as}, 0));
		}
		Check(clear && moved > 5 && over == 0, "a crowd: no icon on a plate or on another icon, none left out");
		two[0].icon = 0, p.Measure(two[0]);
		Check(bare >= two[0].pw, "the icon has its room");
		Item far2 = Of(3, "Reyes", 100, 100, 2100, 100);
		far2.icon = 1, p.Pick(&far2, 1, shown);
		Check(FloatLeft(far2) == 1.0f, "too far for a plate: the icon floats as before");
		Item none = Of(4, "Nobody", 100, 100, 300, 100);
		p.Pick(&none, 1, shown);
		Check(FloatLeft(none) == 1.0f && none.iw == 0.0f, "no class told: nothing changes");
	}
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
	it[0].icon = 1;
	Item& boss = it[n] = Of(2, "Voss", 640 * k, 330 * k, 450, 92);
	boss.star = true, boss.icon = 7, n++;
	Item& car = it[n] = Of(100, "LIGHT TANK \xB7 Kane", 1130 * k, 415 * k, 600, 100);
	car.car = true, n++;
	Item& apc = it[n] = Of(101, "APC \xB7 Hale", 1500 * k, 420 * k, 900, 41);
	apc.car = apc.star = true, n++;
	Item& aim = it[n] = Of(3, "Sgt Whitlock", 960 * k, 640 * k, 300, 24);
	aim.aimed = true, aim.icon = 2, snprintf(aim.sub, sizeof(aim.sub), "COMBAT ENGINEER"), n++;
	Item& far_ = it[n] = Of(4, "Marlow", 460 * k, 420 * k, 1300, 80);
	far_.icon = 4, n++;
	Item& red = it[n] = Of(5, "Insurgent 6", 1750 * k, 640 * k, 500, 70, 2);
	red.star = true, red.icon = 16, n++;
	Item& tr = it[n] = Of(102, "TANK", 330 * k, 760 * k, 500, 77);
	tr.car = tr.aimed = true, snprintf(tr.sub, sizeof(tr.sub), "Kane driver \xB7 Ada gunner \xB7 AI commander"), n++;
	p.Draw(it, n);
	char size[48];
	snprintf(size, sizeof(size), "/stplates_%dx%d.ppm", W, H);
	g.SavePpm((std::string(argv[2]) + size).c_str());
	printf("%s\n", s_bad ? "stplates: FAILED" : "stplates: all rules hold");
	return s_bad ? 1 : 0;
}
