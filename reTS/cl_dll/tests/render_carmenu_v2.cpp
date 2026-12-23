// The three rally menus in the new look (h9_carmenu_v2.h) over a CPU stand-in for TriAPI (cmdui_raster.h).
//   render_carmenu_v2 <fonts folder> <out folder> [car.ppm|-] [W H]     car.ppm: what stands in the window the car turns in
// Built as a DLL (cl /LD; nothing to start) it exports run(argc, argv).
#include "cmdui_raster.h"
#include "../h9_carmenu_v2.h"

#include <stdlib.h>
#include <string>

using namespace carmenu2;
using namespace carmenu;

#ifdef _WINDLL
extern "C" __declspec(dllexport) int run(int argc, char** argv)
#else
int main(int argc, char** argv)
#endif
{
	if (argc < 3)
		return 1;
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	const auto save = [&](RasterGfx& g, const char* name) { g.SavePpm((std::string(argv[2]) + "/rally_" + name + "_" + std::to_string(W) + ".ppm").c_str()); };
	Session s;
	s.SetCar(1);
	s.SetMoney(1240);
	s.SetParts(0);
	s.Buy(1);
	int stat[3], total[3];
	{
		RasterGfx g(W, H, argv[1]);
		Ui ui(g);
		ui.Begin(1.0f);
		Painter p(ui);
		p.Ground(carmenu::Box{0, 0, 0, 0});
		p.Title(kMainTitle, "Rally: choose an option on the left");
		static const char* const names[4] = {"Select Car", "Customise", "Spectate", "Race"};
		for (int i = 0; i < 4; i++)
		{
			const char key[2] = {(char)('1' + i), 0};
			p.Button(p.In(MainButton(i)), names[i], i == 3 ? B_HOT : B_NORMAL, key);
		}
		p.Window(p.In(kMotdWindow));
		const Rc m = p.In(MotdScroll());
		longtext::Lines(ui, m.x, m.y, m.w, "Welcome to HAVOC 9 -- The Specialists 3.0, heavily modified.\n\nProgressive siege, team elimination and roleplay, on the H9XASH client.\n\nOPEN PAGE below for the full welcome: what the project is, how to make an account, and how to help if you would like to.\n\nhttps://havoc9.org/",
			F_BODY, 21, 28, TEXT, m.y, m.y + m.h);
		s.Bars(stat, total);
		p.Inventory(stat, total);
		p.Money(s.ShownMoney());
		p.MapInfo("Rally 01\nDesert stage, 3 laps\nBy: H9 (made with SMAK)");
		save(g, "main");
	}
	{
		RasterGfx g(W, H, argv[1]);
		if (argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		Ui ui(g);
		ui.Begin(1.0f);
		Painter p(ui);
		p.Ground(Painter::CarWindowDrawn());
		p.Title(kCarTitle, "Select your car");
		p.Head(kCarMakeLabel, "MAKE");
		p.Head(kCarModelLabel, "MODEL");
		for (int m = 0; m < NumMakes(); m++)
		{
			const char key[2] = {(char)('1' + m), 0};
			p.Button(p.In(CarMakeButton(m)), MakeName(m), m == 1 ? B_SEL : B_NORMAL, key);
		}
		int cls[H9R_NUM_CARS];
		const int n = ModelsOfMake(1, cls, H9R_NUM_CARS);
		for (int i = 0; i < n; i++)
			p.Button(p.In(CarModelButton(i)), g_h9RallyCarShow[cls[i] - 1].model, i == 1 ? B_HOT : B_NORMAL);
		p.Button(p.In(CarCancelButton()), "Cancel", B_NORMAL);
		p.Button(p.In(CarSpectateButton()), "Spectate", B_NORMAL);
		StatsOf(cls[1], stat);
		p.Statistics(stat);
		p.Hint("Click and drag here to turn the car");
		p.Money(s.ShownMoney());
		save(g, "car");
	}
	{
		RasterGfx g(W, H, argv[1]);
		if (argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		Ui ui(g);
		ui.Begin(1.0f);
		Painter p(ui);
		p.Ground(kCustPorthole);
		p.Title(kCustTitle, "Customise your car");
		p.Head(kCustClassLabel, "TYPE");
		p.Head(kCustPartLabel, "PART");
		for (int c = 0; c < H9R_NUM_PART_CLASSES; c++)
		{
			const char key[2] = {(char)('1' + c), 0};
			p.Button(p.In(Painter::ClassDrawn(c)), PartClassName(c), c == 3 ? B_SEL : B_NORMAL, key);
		}
		int parts[kCustChoiceRows];
		const int n = PartsOfClass(3, parts, kCustChoiceRows);
		for (int i = 0; i < n; i++)
			p.Button(p.In(Painter::PartDrawn(CustPartButton(i)), kCustPartsPanel.x, kCustPartsPanel.y), g_h9RallyParts[parts[i]].name, i == 0 ? B_HOT : B_NORMAL);
		p.Button(p.In(Painter::PartDrawn(CustCancelButton()), kCustPartsPanel.x, kCustPartsPanel.y), "Cancel", B_NORMAL);
		char effect[96], cost[96];
		EffectText(parts[0], effect, sizeof(effect));
		CostText(parts[0], cost, sizeof(cost));
		p.PartInfo(g_h9RallyParts[parts[0]].name, effect, cost);
		p.Money(s.ShownMoney());
		save(g, "custom");
	}
	printf("render_carmenu_v2: drawn\n");
	fflush(stdout);
	return 0;
}
