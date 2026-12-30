// The radar of Roleplay and Adventure (h9_arpradar_v2.h, h9_arpradar_calc.h) without the game: its rules checked, and a sheet drawn over a CPU stand-in for
// the engine (cmdui_raster.h).
//   cl /std:c++17 /EHsc /I.. render_arpradar_v2.cpp ..\h9_cmdui.cpp && render_arpradar_v2.exe <fonts> <out.ppm> [map.ppm map.lvl edge cx cy x y z [W H]]
#include "cmdui_raster.h"
#include "../h9_arpradar_v2.h"

#include <stdlib.h>
#include <vector>

using namespace h9arpr;

static int s_checks, s_bad;
static void Check(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAILED: %s\n", what);
}

static void Put(std::vector<unsigned char>& m, int kind, int slot, float x, float y, float z, float yaw)
{
	auto w = [&](float v) { const int s = (int)floorf(v / 4.0f + 0.5f); m.push_back(s & 255), m.push_back((s >> 8) & 255); };
	m.push_back((unsigned char)kind), m.push_back((unsigned char)slot), w(x), w(y), w(z), m.push_back((unsigned char)((int)(yaw * 256 / 360) & 255));
}

static void Rules()
{
	Feed f;
	Check(!f.Live(10), "nothing has come: no radar");
	std::vector<unsigned char> a = {1, 2}, b = {2, 1};
	Put(a, KIND_MATE, 4, 1000, -2000, 8000, 90);
	Put(a, KIND_MONSTER, 0, -100, 200, -4000, 0);
	Put(b, KIND_ENEMY, 9, 12, 16, 20, 180);
	Check(!f.Apply(b.data(), (int)b.size(), 10) && f.n == 0, "a last part without its first is not taken");
	Check(f.Apply(a.data(), (int)a.size(), 10) && f.n == 0 && !f.Live(10), "the first part alone shows nothing yet");
	Check(f.Apply(b.data(), (int)b.size(), 10) && f.n == 3 && f.Live(12.9f) && !f.Live(13.1f), "both parts, and three seconds of life");
	Check(f.blips[0].x == 1000 && f.blips[0].y == -2000 && f.blips[0].z == 8000 && fabsf(f.blips[0].yaw - 90) < 2 && f.blips[0].player == 4, "a place is what was sent");
	Check(!f.Apply(a.data(), (int)a.size() - 1, 11) && f.n == 3, "a message cut short changes nothing");
	unsigned char none[2] = {3, 0};
	Check(f.Apply(none, 2, 12) && f.n == 0 && f.Live(12), "nobody about is a radar too");
	Check(!f.Live(5), "a new map's clock");

	// a file of two levels, 2 x 2 cells: north-west a street (0) under a bridge (400), the rest: only the bridge, only the street, nothing
	std::vector<unsigned char> v = {'H', '9', 'L', 'V', 1, 0, 2, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 200, 67};
	auto floor = [&](float h, int l) { const int s = (int)(h / 4); v.push_back(s & 255), v.push_back((s >> 8) & 255), v.push_back((unsigned char)l); };
	v.push_back(2), floor(0, 0), floor(400, 1);
	v.push_back(1), floor(400, 1);
	v.push_back(1), floor(-40, 0);
	v.push_back(0);
	Levels L;
	Check(L.Load(v.data(), (int)v.size()) && L.count == 2, "a .lvl is read");
	Check(L.At(0.2f, 0.2f, 0) == 0 && L.At(0.2f, 0.2f, 370) == 1 && L.At(0.2f, 0.2f, 350) == 0 && L.At(0.2f, 0.2f, -90) == 0, "under the bridge, on it, on the last step, below everything");
	Check(L.At(0.7f, 0.2f, 0) == 1 && L.At(0.2f, 0.7f, 0) == 0 && L.At(0.7f, 0.7f, 0) == -1 && L.At(1.2f, 0.5f, 0) == -1 && L.At(-0.1f, 0.5f, 0) == -1, "each cell, and off the picture");
	Check(!L.Load(v.data(), (int)v.size() - 1) && L.count == 0 && L.At(0.2f, 0.2f, 0) == -1, "one cut short is not");
	v[4] = 2;
	Check(!L.Load(v.data(), (int)v.size()), "nor one of another version");

	Shown s;
	s.See(-1, 1);
	Check(s.level == -1, "before he has stood anywhere: the one picture");
	s.See(2, 1);
	Check(s.level == 2 && s.Mix(1) == 1.0f, "the first level at once");
	s.See(3, 2), s.See(2, 2.2f), s.See(3, 2.3f), s.See(3, 2.6f);
	Check(s.level == 2, "a stair does not flicker");
	s.See(3, 2.7f);
	Check(s.level == 3 && s.was == 2 && s.Mix(2.7f) < 0.1f && s.Mix(2.9f) > 0.4f && s.Mix(3.2f) == 1.0f, "then it fades over");
	s.See(-1, 4), s.See(-1, 9);
	Check(s.level == 3, "in the air it stays");

	const int sw[4] = {640, 800, 1920, 3840}, sh[4] = {480, 600, 1080, 2160};
	for (int i = 0; i < 4; i++)
	{
		const int side = Side(sw[i], sh[i], 0), shift = BarShift(sw[i], side);
		Check(side >= SIDE_MIN && side * 5 <= sh[i], "a fifth of the screen at most, never tiny");
		Check(8 + shift + 5 * 128 <= sw[i] || shift == 0, "the weapon bar stays on the screen");
		if (sw[i] >= 1920)
			Check(8 + shift >= MARGIN + side, "and is clear of the radar");
		Check(Under(12, 300, MARGIN, MARGIN, side) >= MARGIN + side && Under(sw[i] / 2, sw[i], MARGIN, MARGIN, side) == 0, "a panel at the left starts under it, one elsewhere is free");
	}
	Check(Side(1920, 1080, 0) == 216 && Side(2560, 1440, 0) == 288 && Side(3840, 2160, 0) == 432 && Side(3440, 1440, 0) == 288, "from 1080 lines up a fifth, as before");
	const int lw[7] = {640, 800, 1024, 1280, 1366, 1600, 1920}, lh[7] = {480, 600, 768, 720, 768, 900, 1080};
	for (int i = 0; i < 7; i++)
	{
		const int side = Side(lw[i], lh[i], 0);
		Check(i == 6 || side * 5 < lh[i], "a smaller screen has a smaller share");
		Check(Side(lw[i], lh[i], 30) > side && Side(lw[i], lh[i], 40) > Side(lw[i], lh[i], 30), "the player's size counts on every screen");
		for (int d = Side(lw[i], lh[i], PERCENT_MIN); d <= Side(lw[i], lh[i], PERCENT_MAX); d++)
			if (abs(Side(lw[i], lh[i], floorf(SizeFor(lw[i], lh[i], d) * 10 + 0.5f) / 10) - d) > 1)
			{
				Check(false, "a radar drawn to a size has it");
				break;
			}
	}
	Check(Side(1280, 1024, 0) > Side(1280, 720, 0) && Side(1280, 1024, 0) < Side(1820, 1024, 0), "a narrow screen has a smaller one than a wide one of its height");
	Check(SizeStep(20, 1) == 22 && SizeStep(20, -1) == 18 && SizeStep(40, 1) == 40 && SizeStep(12, -1) == 12 && SizeStep(33.4f, 0) == PERCENT_DEFAULT && SizeStep(21.4f, 1) == 23, "the menu's steps");
	Check(SizeFor(1920, 1080, 5) == PERCENT_MIN && SizeFor(1920, 1080, 9999) == PERCENT_MAX, "and the mouse's ends");
	Check(SizeOf(500) == PERCENT_MAX && SizeOf(1) == PERCENT_MIN && RangeOf(0) == RANGE_DEFAULT && RangeOf(1) == RANGE_MIN, "the cvars are held in their bounds");
	Check(Floor(150) == 1 && Floor(-150) == -1 && Floor(80) == 0, "a table is no other floor");
}

int main(int argc, char** argv)
{
	Rules();
	if (argc >= 3)
	{
		const int W = argc > 12 ? atoi(argv[11]) : 1920, H = argc > 12 ? atoi(argv[12]) : 1080;
		RasterGfx g(W, H, argv[1]);
		int tex = argc > 10 ? g.LoadPpmTexture(argv[3]) : 0;
		h9st::Overview ov;
		h9st::View v;
		v.ox = v.oy = 0, v.yaw = 60, v.range = RANGE_DEFAULT, v.rotate = true;
		float z = 0;
		if (tex)
		{
			ov.have = true, ov.edge = (float)atof(argv[5]), ov.cx = (float)atof(argv[6]), ov.cy = (float)atof(argv[7]);
			v.ox = (float)atof(argv[8]), v.oy = (float)atof(argv[9]), z = (float)atof(argv[10]);
		}
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		Feed f;
		auto add = [&](int kind, float x, float y, float dz, float yaw) { f.blips[f.n++] = {kind, 0, v.ox + x, v.oy + y, z + dz, yaw}; };
		add(KIND_SQUAD, 250, 300, 0, 20), add(KIND_MATE, -500, 200, 0, 200), add(KIND_MATE, -300, 700, 300, 90), add(KIND_MATE, 4000, 1000, 0, 0);
		add(KIND_SOLDIER, -650, -200, 0, 0), add(KIND_KNOWN, 500, -300, 0, 130), add(KIND_STRANGER, 100, -600, 0, 0), add(KIND_ENEMY, 700, 300, -300, 0);
		add(KIND_FOE, 850, 100, 0, 0), add(KIND_MONSTER, -200, -900, 0, 0), add(KIND_MONSTER, -900, -500, 400, 0);
		const int side = getenv("RADAR_SIDE") ? atoi(getenv("RADAR_SIDE")) : Side(W, H, 0);
		h9st::RadarBox box, inner;
		box.radius = side / 2, box.cx = box.cy = MARGIN + side / 2;
		v2::Back(ui, box, inner);
		if (tex)
		{
			std::vector<cmdui::Vtx> t;
			const int SEGS = 48;
			auto put = [&](float px, float py) {
				float wx, wy, u, w;
				h9st::FromRadar(v, inner, px, py, wx, wy);
				h9st::OverviewUV(ov, wx, wy, u, w);
				t.push_back({px, py, u, w, 255, 255, 255, 242});
			};
			for (int i = 0; i < SEGS; i++)
			{
				const float a0 = i * 6.2831853f / SEGS, a1 = (i + 1) * 6.2831853f / SEGS;
				put((float)inner.cx, (float)inner.cy), put(inner.cx + cosf(a0) * inner.radius, inner.cy + sinf(a0) * inner.radius), put(inner.cx + cosf(a1) * inner.radius, inner.cy + sinf(a1) * inner.radius);
			}
			g.Tris(tex, t.data(), (int)t.size(), false);
		}
		v2::Front(ui, box, inner, v, f, z);
		if (getenv("RADAR_CORNER"))
			v2::SizeCorner(ui, box, false);
		Check(g.SavePpm(argv[2]), "the sheet is written");
	}
	printf("%d checks, %d failed\n", s_checks, s_bad);
	return s_bad ? 1 : 0;
}
