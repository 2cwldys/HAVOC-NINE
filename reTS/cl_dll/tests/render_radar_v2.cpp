// The Strategy radar in the UI v2 octagon (h9_radar_v2.h around h9_strategy_draw.h's Painter::Radar), as the game draws it, over a CPU
// stand-in for the engine (cmdui_raster.h), to check that the frame is clean: no grey ring, no smudge, crisp edges.
//   cl /std:c++17 /EHsc /I.. render_radar_v2.cpp ..\h9_cmdui.cpp && render_radar_v2.exe <fonts> <out.ppm> [backdrop.ppm] [map.ppm]
#include "cmdui_raster.h"
#include "../h9_radar_v2.h"
#include "../h9_strategy_draw.h"

using namespace h9st;

struct RadarCanvas : Canvas
{
	RasterGfx& g;
	int mapTex = 0;
	explicit RadarCanvas(RasterGfx& gg) : g(gg) {}
	void Fill(int x, int y, int w, int h, int r, int gg, int b, int a) override { g.PlainRect(x, y, w, h, {(uint8_t)r, (uint8_t)gg, (uint8_t)b}, a); }
	void Icon(int, int, int, int, int, int, int, int) override {}
	bool Backdrop(const RadarBox& b, const View& v) override
	{
		if (!mapTex)
			return false;
		// the overview round the player: a fan, as the game's (the map's 0..8192 square of world to 0..1)
		const int SEGS = 48;
		std::vector<cmdui::Vtx> t;
		auto uv = [&](float px, float py, float& u, float& w) {
			const float dx = px - b.cx, dy = py - b.cy;
			const float wx = v.ox + dx * v.range / b.radius, wy = v.oy - dy * v.range / b.radius;
			u = (wx + 4096.0f) / 8192.0f, w = (4096.0f - wy) / 8192.0f;
		};
		for (int i = 0; i < SEGS; i++)
		{
			const float a0 = i * 6.2831853f / SEGS, a1 = (i + 1) * 6.2831853f / SEGS;
			float px[3] = {(float)b.cx, b.cx + cosf(a0) * b.radius, b.cx + cosf(a1) * b.radius}, py[3] = {(float)b.cy, b.cy + sinf(a0) * b.radius, b.cy + sinf(a1) * b.radius};
			for (int k = 0; k < 3; k++)
			{
				float u, w;
				uv(px[k], py[k], u, w);
				t.push_back({px[k], py[k], u, w, 255, 255, 255, 235});
			}
		}
		g.Tris(mapTex, t.data(), (int)t.size(), false);
		return true;
	}
	int Width() override { return g.W; }
	int Height() override { return g.H; }
};

int main(int argc, char** argv)
{
	if (argc < 3)
		return 2;
	RasterGfx g(1920, 1080, argv[1]);
	if (argc > 3)
		g.LoadPpm(argv[3]);
	RadarCanvas cv(g);
	if (argc > 4)
		cv.mapTex = g.LoadPpmTexture(argv[4]);
	cmdui::Ui ui(g);
	ui.Begin(1.0f);
	Model m;
	Clear(m);
	m.on = true;
	m.flags = FLAG_RADAR | FLAG_MARKERS;
	m.side = 1;
	const char letters[] = "ABCDE";
	const float zx[] = {-600, -1500, 900, -900, 300}, zy[] = {-2600, -700, -800, -1800, 300};
	const int own[] = {1, 0, 1, 1, 2};
	for (int i = 0; i < 5; i++)
	{
		Zone& z = m.zones[i + 1];
		z.have = true, z.letter = letters[i], z.x = zx[i], z.y = zy[i], z.radius = 260, z.owner = own[i], z.progress = -1;
	}
	m.zones[3].taker = 1, m.zones[3].owner = 0;
	const float ux[] = {-300, -100, -500, 700, 800}, uy[] = {-1500, -1300, -1700, -900, -700};
	for (int i = 0; i < 5; i++)
		m.units[i] = {i + 2, i < 3 ? (int)UNIT_MATE : (int)UNIT_ENEMY, i < 3 ? 1 : 2, 0, ux[i], uy[i], 90.0f};
	m.units[5] = {0, UNIT_MUTANT, 0, 0, -1200, -2400, 0.0f}, m.units[6] = {0, UNIT_MUTANT, 0, 0, -1000, -2500, 0.0f}, m.units[7] = {0, UNIT_FOEAI, 2, 0, 500, -300, 0.0f}, m.units[8] = {0, UNIT_FOEAI, 0, 0, 200, -900, 0.0f};
	m.nUnits = 9;
	View v;
	v.ox = -400, v.oy = -1600, v.yaw = 60, v.range = 2500, v.rotate = true;
	const RadarBox box = PlaceRadar(1920, 1080, RADAR_SIZE_DEFAULT);
	Look look;
	look.framed = true;
	Painter pt(cv, look);
	v2::Back(ui, box);
	RadarBox inner = box;
	inner.radius = v2::InnerRadius(ui, box);
	pt.Radar(m, v, inner, 1.0f);
	v2::Front(ui, box, inner.radius, NorthAngle(v), (int)v.range);
	return g.SavePpm(argv[2]) ? 0 : 1;
}
