// The Roleplay and Adventure inventory's new look (h9_arpinv_v2.h) in every situation render_arpinv.cpp draws the old one in, drawn by the game's own
// painter over a CPU stand-in for TriAPI (cmdui_raster.h). Each is a PPM of the scene's screen. Built as a DLL (nothing to start) or a program:
//   cl /std:c++17 /EHsc /I.. render_arpinv_v2.cpp ..\h9_cmdui.cpp && render_arpinv_v2.exe <H9XASH\ts folder> <msscript\icons folder> <out folder> [part of a scene's name] [backdrop.ppm]
// ARPICONS_TXT, MSICONS_DIR and ARP_GFXWAD name the lists and the font for render_arpinv.cpp's part.
#include "cmdui_raster.h"
#include "../h9_arpinv_v2.h"
#pragma push_macro("main")
#undef main
#define main old_main
#include "render_arpinv.cpp"
#pragma pop_macro("main")

struct GameGfx : RasterGfx
{
	std::string ts, ms;
	GameGfx(int w, int h, const char* t, const char* m) : RasterGfx(w, h, (std::string(t) + "/resource/fonts/h9ui").c_str()), ts(t), ms(m) {}
	bool LoadFile(const char* file, std::vector<uint8_t>& out) override
	{
		if (strncmp(file, "sprites/", 8))
			return RasterGfx::LoadFile(file, out);
		const std::string keep = fontDir;
		fontDir = strstr(file, "ms_icons") ? ms : ts + "/sprites";
		const bool ok = RasterGfx::LoadFile(file, out);
		fontDir = keep;
		return ok;
	}
	bool Save(const char* path) const
	{
		FILE* f = fopen(path, "wb");
		if (!f)
			return false;
		fprintf(f, "P6 %d %d 255\n", W, H);
		std::vector<uint8_t> b(px.size());
		for (size_t i = 0; i < px.size(); i++)
			b[i] = (uint8_t)(px[i] < 0 ? 0 : (px[i] > 255 ? 255 : px[i] + 0.5f));
		fwrite(b.data(), 1, b.size(), f);
		fclose(f);
		return true;
	}
};

static const char *g_ts = "", *g_ms = "", *g_only = "", *g_back = nullptr, *g_out = ".";
static GameGfx* g_gfx = nullptr;
static cmdui::Ui* g_ui = nullptr;

static bool NewScene(const char* name, int w, int h, Model& md, Ui& ui, float now)
{
	if (g_only[0] && !strstr(name, g_only))
		return true;
	if (!g_gfx || g_gfx->W != w || g_gfx->H != h)
	{
		delete g_ui;
		delete g_gfx;
		g_gfx = new GameGfx(w, h, g_ts, g_ms);
		g_ui = new cmdui::Ui(*g_gfx);
	}
	for (size_t i = 0; i < g_gfx->px.size(); i += 3)
		g_gfx->px[i] = 62, g_gfx->px[i + 1] = 66, g_gfx->px[i + 2] = 70;
	g_ui->Begin(1.0f, now);
	const int bk = g_back ? g_gfx->LoadPpmTexture(g_back) : 0;
	if (bk)
	{
		const uint8_t c = 200;
		cmdui::Vtx q[6] = {{0, 0, 0, 0, c, c, c, 255}, {(float)w, 0, 1, 0, c, c, c, 255}, {(float)w, (float)h, 1, 1, c, c, c, 255}, {0, 0, 0, 0, c, c, c, 255}, {(float)w, (float)h, 1, 1, c, c, c, 255}, {0, (float)h, 0, 1, c, c, c, 255}};
		g_gfx->Tris(bk, q, 6, false);
	}
	ui.win.rollable = true;
	Recorder names(w, h, false);
	InvPainterNew p(*g_ui, names, md, ui, now);
	p.DrawAll();
	const std::string path = std::string(g_out) + "/" + name + ".ppm";
	printf("%s %s, scale %.3f\n", name, g_gfx->Save(path.c_str()) ? "written" : "NOT WRITTEN", g_ui->Scale());
	return true;
}

int main(int argc, char** argv)
{
	if (argc < 4)
		return 1;
	g_ts = argv[1], g_ms = argv[2], g_out = argv[3];
	g_only = argc > 4 ? argv[4] : "";
	g_back = argc > 5 && argv[5][0] ? argv[5] : nullptr;
	g_layoutNew = LayoutNew;
	g_scene = NewScene;
	char a0[] = "old";
	char* old[2] = {a0, argv[3]};
	return old_main(2, old);
}
