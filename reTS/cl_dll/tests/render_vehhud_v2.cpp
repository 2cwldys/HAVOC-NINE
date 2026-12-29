// Strategy's crew HUD (h9_vehhud_v2.h) over the CPU rasteriser.
//   render_vehhud_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_vehhud_v2.h"
#include "../h9_vote_v2.h"

#include <stdlib.h>
#include <string>

using namespace h9vehhud;

// The vote strip: its message read back, drawn as an elected vote, a crowded draft and a mutiny
static int Votes(const char* fonts, const char* out, const char* back, int W, int H)
{
	int bad = 0;
	RasterGfx g(W, H, fonts);
	if (back)
		g.LoadPpm(back);
	cmdui::Ui ui(g);
	ui.Begin(1.0f);
	float y = ui.S(90);
	static const char* const who[4] = {"Voss", "Kane the Unreasonably Long Na", "Ortega", "AI commander"};
	for (int k = 1; k <= 4; k++)
		for (int crowd = 0; crowd < 2; crowd++)
		{
			unsigned char b[256];
			int n = 0;
			auto B = [&](int v) { b[n++] = (unsigned char)v; };
			auto S = [&](const char* s) { do B(*s); while (*s++); };
			const int num = k == 1 || k == 4 ? 0 : (crowd ? 4 : 2);
			B(h9vote::OP_VOTE), B(k), B(crowd ? 2 : 1), B(21), B(0), B(3), B(1), B(k == 4 ? 1 + crowd : 0), S(k == 4 ? "Voss" : ""), B(crowd && num ? 23 : num), B(num);
			for (int i = 0; i < num; i++)
				B(num == 2 && i ? 0 : 7 + i * (i < 3)), B(num == 4 && i == 3 ? 0 : 0), B(i ? 0 : 4), B(i == 0 && crowd), S(num == 2 && i ? who[3] : who[i]);
			h9vote::Vote v;
			for (int cut = 0; cut < n; cut++)
				if (h9vote::Parse(b, cut, v))
					printf("FAIL a cut vote message was taken\n"), bad++;
			if (!h9vote::Parse(b, n, v) || v.num != num || v.left != 21 || n > h9note::MSG_MAX)
				printf("FAIL the vote message %d %d\n", k, crowd), bad++;
			v.at = 10;
			h9vote::Option o[h9vote::KEYS];
			if (h9vote::Options(v, o) > h9vote::KEYS)
				bad++;
			y = h9vote::Painter(ui).Draw(v, 10.5f, y) + ui.S(14);
		}
	char f[300];
	snprintf(f, sizeof(f), "%s/votes_%dx%d.ppm", out, W, H);
	g.SavePpm(f);
	return bad;
}

int main(int argc, char** argv)
{
	if (argc < 3)
		return 2;
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	int bad = Votes(argv[1], argv[2], argc > 3 && argv[3][0] != '-' ? argv[3] : nullptr, W, H);
	for (int shot = 0; shot < 5; shot++)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		Painter p(ui);
		Veh v;
		v.have = true, v.hull = 1000, v.hullMax = 1000, v.seats = shot == 1 ? 8 : 3, v.seat[0] = SEAT_MINE, v.seat[1] = SEAT_TAKEN;
		for (int i = 0; i < FACES; i++)
			v.plate[i] = v.plateMax[i] = 150;
		auto hint = [&](const char* k, const char* w) { snprintf(v.hint[v.hints].key, sizeof(v.hint[0].key), "%s", k), v.hint[v.hints++].what = w; };
		Range r;
		if (shot == 0)
		{
			v.title = "Artillery - Gunner", v.state = "Deployed", v.stateKind = 1, v.guns = 1;
			v.gun[0].name = "Howitzer", v.gun[0].ammo = 20, v.gun[0].ready = 0.4f, v.gun[0].key = "M1";
			hint("Q", "pack up"), hint("M2", "next target"), hint("R", "camera"), hint("E", "out");
			r.title = "OUT OF RANGE", r.kind = 3;
			snprintf(r.line, sizeof(r.line), "12055 / 9000");
			snprintf(r.target, sizeof(r.target), "Target: attack mark");
			p.DrawRange(r);
		}
		if (shot == 1)
		{
			v.title = "Heavy Tank - Gunner", v.state = "Engine stalled", v.stateKind = 3, v.guns = 2, v.hull = 260, v.heat = 82, v.heatWarn = true;
			v.plate[FRONT] = 40, v.plate[LEFT] = 0, v.plate[REAR] = 90;
			v.gun[0].name = "120 mm cannon", v.gun[0].ammo = 0, v.gun[0].key = "M1";
			v.gun[1].name = "Coaxial machine gun", v.gun[1].ammo = 1180, v.gun[1].key = "M2";
			hint("F", "group"), hint("R", "camera"), hint("E", "out");
		}
		if (shot == 2)
			v.title = "APC - Passenger", v.state = "34 km/h", hint("R", "camera"), hint("E", "out");
		if (shot == 3)
		{
			// a helicopter's: six seats, four with a gun, a missile coming, one flare left
			v.title = "Gunship - Pilot", v.state = "96 km/h", v.guns = 1, v.seats = 6, v.threat = 2, v.flares = 1, v.flaresMax = 2;
			for (int i = 0; i < 4; i++)
				v.armed[i] = true;
			v.gun[0].name = "Rocket pods", v.gun[0].ammo = 24, v.gun[0].key = "M1";
			hint("F", "flares"), hint("R", "camera"), hint("E", "out");
		}
		if (shot == 4)
		{
			// an APC's wheel, burning, hit from ahead on the left, four men aboard
			v.title = "APC", v.state = "54 km/h", v.hull = 190, v.fire = true, v.seats = 8;
			static const char* const who[4] = {"Ortega", "Kane the Unreasonably Long Name", "Soldier", "Voss"};
			for (int i = 1; i < 5; i++)
				v.seat[i] = SEAT_TAKEN, v.who[i] = who[i - 1], v.job[i] = i == 1 ? "Gunner" : "Passenger";
			hint("R", "camera"), hint("E", "out");
			p.Hurt(35, 0.8f);
		}
		p.Sight(shot < 2, W / 2.0f + ui.S(shot ? 2.0f : 60.0f), H / 2.0f + ui.S(shot ? 0.0f : 34.0f), shot == 1);
		const float top = p.Draw(v, false);
		if (top < H / 2.0f)
			bad++;
		static const char* const name[5] = {"veh_artillery", "veh_tank", "veh_passenger", "veh_helicopter", "veh_driver"};
		char size[32];
		snprintf(size, sizeof(size), "_%dx%d.ppm", W, H);
		g.SavePpm((std::string(argv[2]) + "/" + name[shot] + size).c_str());
	}
	printf(bad ? "FAILED\n" : "ok\n");
	return bad;
}
