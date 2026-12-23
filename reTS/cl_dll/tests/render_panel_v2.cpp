// A server's menus, notices and panels in the UI v2 look (h9_panel_v2.h) over a CPU stand-in for TriAPI (cmdui_raster.h), and its sizes checked:
// every menu fits the height it is given, no notice is wider than half the screen.
//   render_panel_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
// Built as a DLL (cl /LD; nothing to start) it exports run(argc, argv).
#include "cmdui_raster.h"
#include "../h9_panel_v2.h"

#include <stdlib.h>
#include <string>

using namespace h9panel;

static int s_failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)

static void Row(H9MenuDef& d, int key, int flags, const char* label, const char* detail = "")
{
	H9MenuRow& r = d.rows[d.numRows++];
	r.key = key, r.flags = flags;
	snprintf(r.label, sizeof(r.label), "%s", label);
	snprintf(r.detail, sizeof(r.detail), "%s", detail);
	if (key)
		d.keys |= 1 << (key - 1);
}
static H9NoticeDef Say(int style, int r, int g, int b, int value, const char* text)
{
	H9NoticeDef n = {};
	n.style = style, n.r = r, n.g = g, n.b = b, n.value = value;
	snprintf(n.text, sizeof(n.text), "%s", text);
	return n;
}

// A second picture: Roleplay's own menus, a list with pages, a question, a bar and the travel vote (its buttons' texts have their key's number already)
static void ArpPage(const char* fonts, const char* back, int W, int H, const std::string& out)
{
	RasterGfx g(W, H, fonts);
	if (back)
		g.LoadPpm(back);
	cmdui::Ui ui(g);
	ui.Begin(1.0f);
	Painter p(ui);
	const int room = H * 80 / 100, wide = W * 38 / 100 - 24, y = H * 34 / 100;
	auto menu = [&](const H9MenuDef& d, int x, int hot) {
		const MenuFit f = FitMenu(ui, d, wide, room, true);
		CHECK(f.w <= wide && f.h <= room);
		p.Menu(d, f, x, y, f.w, f.h, hot, 0, false, x + f.w - f.padX - 2 * f.rowTall);
		p.TitleBox({x + f.w - f.padX - f.rowTall, y + f.padY, x + f.w - f.padX - 2, y + f.padY + f.rowTall - 2}, BOX_MIN, false);
		p.TitleBox({x + f.w - f.padX - 2 * f.rowTall, y + f.padY, x + f.w - f.padX - f.rowTall - 4, y + f.padY + f.rowTall - 2}, BOX_ROLL, false);
	};
	H9MenuDef jobs = {}, heal = {};
	snprintf(jobs.title, sizeof(jobs.title), "ARP Gunshop - 5%% tax 2/3");
	const char* const gun[] = {"Glock-18", "Beretta 92F", "FN Five-seveN", "MP5SD", "UMP", "M4A1", "Combat Knife"};
	const char* const price[] = {"\xA2" "450 +\xA2" "23 tax", "\xA2" "500 +\xA2" "25 tax", "\xA2" "700 +\xA2" "35 tax", "\xA2" "1500 +\xA2" "75 tax", "\xA2" "1400 +\xA2" "70 tax", "\xA2" "2600 +\xA2" "130 tax", "\xA2" "80 +\xA2" "4 tax"};
	for (int i = 0; i < 7; i++)
		Row(jobs, i + 1, 0, gun[i], price[i]);
	Row(jobs, 8, H9V_ROW_GAP, "Back");
	Row(jobs, 9, 0, "More");
	Row(jobs, 10, 0, "Exit");
	menu(jobs, 16, 4);
	snprintf(heal.title, sizeof(heal.title), "Medical help");
	Row(heal, 0, 0, "Mara Voss offers to treat");
	Row(heal, 0, 0, "your wounds.");
	Row(heal, 1, H9V_ROW_GAP, "Accept");
	Row(heal, 2, 0, "Decline");
	menu(heal, W * 30 / 100, 1);

	const H9NoticeDef n = Say(H9V_NOTICE_BAR, 182, 145, 234, 620, "Drilling the lock: 12 s\nHold still");
	NoticeFit f;
	FitNotice(ui, n, W / 2, 0, f);
	p.Notice(n, f, W * 60 / 100, y);

	H9CtrlDef c = {};
	c.used = true;
	const float u = H / 480.0f;
	const int px = W * 60 / 100, py = H * 52 / 100;
	auto ctrl = [&](int type, int font, int key, int x, int yy, int w, int h, const char* s, bool hot) {
		c.type = type, c.font = font, c.key = key, c.value = 700;
		snprintf(c.text, sizeof(c.text), "%s", s);
		p.Control(c, {px + (int)(x * u) + 14, py + (int)(yy * u) + 10, px + (int)((x + w) * u) + 14, py + (int)((yy + h) * u) + 10}, font == H9V_FONT_TITLE, hot, false);
	};
	p.PanelBack(px, py, (int)(270 * u), (int)(90 * u), false);
	ctrl(H9V_CTRL_LABEL, H9V_FONT_TITLE, 0, 0, 0, 258, 14, "Travel to the Asteroid?", false);
	ctrl(H9V_CTRL_LABEL, H9V_FONT_DETAIL, 0, 0, 16, 258, 11, "Anton Reyes is at the exit. Everybody comes along.", false);
	ctrl(H9V_CTRL_BUTTON, H9V_FONT_TEXT, 1, 0, 31, 258, 11, "1. Yes", true);
	ctrl(H9V_CTRL_BUTTON, H9V_FONT_TEXT, 2, 0, 43, 258, 11, "2. No", false);
	ctrl(H9V_CTRL_LABEL, H9V_FONT_DETAIL, 0, 0, 58, 258, 10, "Yes 2, No 0, of 3. 14 seconds", false);
	ctrl(H9V_CTRL_PROGRESS, H9V_FONT_TEXT, 0, 0, 72, 258, 6, "", false);
	// its "^ _ X", as CH9Surface::TitleBoxAt places them
	const int row = (int)(14 * u), side = row - 2, step = side + side / 4, end = px + (int)(258 * u) + 14, top = py + 10 + (row - side) / 2;
	const BoxKind kind[] = {BOX_CLOSE, BOX_MIN, BOX_ROLL};
	for (int i = 0; i < 3; i++)
		p.TitleBox({end - side - i * step, top, end - i * step, top + side}, kind[i], false);
	g.SavePpm(out.c_str());
}

#ifdef _WINDLL
extern "C" __declspec(dllexport) int run(int argc, char** argv)
#else
int main(int argc, char** argv)
#endif
{
	if (argc < 3)
		return 1;
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	RasterGfx g(W, H, argv[1]);
	if (argc > 3 && argv[3][0] != '-')
		g.LoadPpm(argv[3]);
	cmdui::Ui ui(g);
	ui.Begin(1.0f);
	Painter p(ui);

	H9MenuDef build = {};
	snprintf(build.title, sizeof(build.title), "Build: 1450 credits");
	snprintf(build.footer, sizeof(build.footer), "Fire places it, reload turns it");
	Row(build, 1, 0, "Barracks", "400");
	Row(build, 2, H9V_ROW_HOT, "Refinery", "600");
	Row(build, 3, H9V_ROW_DIM, "Vehicle Factory", "needs a Refinery");
	Row(build, 4, H9V_ROW_OFF, "Radar Mast", "locked");
	Row(build, 5, H9V_ROW_RED, "Demolish a building");
	Row(build, 0, 0, "Held by your side: 3 of 5");
	Row(build, 9, H9V_ROW_GAP, "More");
	Row(build, 10, 0, "Close");
	H9MenuDef full = {};
	snprintf(full.title, sizeof(full.title), "A menu as long as they come");
	snprintf(full.footer, sizeof(full.footer), "Its footer");
	for (int i = 0; i < H9V_MAX_ROWS; i++)
		Row(full, i < 10 ? i + 1 : 0, i == 9 ? H9V_ROW_GAP : 0, "A row of thirty one characters.", "and a detail as long as it goes");
	const int room = H * 80 / 100, wide = W * 38 / 100 - 24;
	const MenuFit a = FitMenu(ui, build, wide, room, true), b = FitMenu(ui, full, wide, room, true);
	CHECK(a.h <= room && b.h <= room && a.w <= wide && b.w <= wide && a.footer);
	p.Menu(build, a, 16, H * 34 / 100, a.w, a.h, 1, 0, false, 16 + a.w - a.padX - 2 * a.rowTall);
	p.TitleBox({16 + a.w - a.padX - a.rowTall, H * 34 / 100 + a.padY, 16 + a.w - a.padX - 2, H * 34 / 100 + a.padY + a.rowTall - 2}, BOX_MIN, false);
	p.TitleBox({16 + a.w - a.padX - 2 * a.rowTall, H * 34 / 100 + a.padY, 16 + a.w - a.padX - a.rowTall - 4, H * 34 / 100 + a.padY + a.rowTall - 2}, BOX_ROLL, true);
	p.Menu(full, b, W - 16 - b.w, H * 10 / 100, b.w, b.h, 0, 4, false, W - 16 - b.padX);

	const H9NoticeDef say[] = {
		Say(H9V_NOTICE_BANNER, 255, 220, 120, -1, "THE INSURGENTS HOLD EVERY ZONE\nTake one back in 0:45"),
		Say(H9V_NOTICE_TEXT, 0, 0, 0, -1, "You come in with your side's next wave in 12 s"),
		Say(H9V_NOTICE_FLASH, 255, 83, 20, -1, "Round 2"),
		Say(H9V_NOTICE_BAR, 0, 170, 255, 640, "PLANTING THE SATCHEL"),
		Say(H9V_NOTICE_BANNER, 0, 0, 0, -1, "A line of a notice that goes on for a good deal longer than half of the screen is wide and so has to be carried over into the next row of it, to its end."),
	};
	int y = H * 4 / 100;
	for (const H9NoticeDef& n : say)
	{
		NoticeFit f;
		FitNotice(ui, n, W / 2, 0, f);
		CHECK(f.w <= W / 2 && f.lines >= 1 && f.h > 0);
		p.Notice(n, f, (W - f.w) / 2, y);
		y += f.h + 4;
	}

	H9CtrlDef c = {};
	c.used = true, c.type = H9V_CTRL_LABEL, c.font = H9V_FONT_TITLE;
	const float u = H / 480.0f;
	const int px = W / 2 - (int)(100 * u), py = H * 62 / 100;
	auto rect = [&](int x, int yy, int w, int h) { return Rect{px + (int)(x * u) + 14, py + (int)(yy * u) + 10, px + (int)((x + w) * u) + 14, py + (int)((yy + h) * u) + 10}; };
	p.PanelBack(px, py, (int)(200 * u), (int)(110 * u), false);
	snprintf(c.text, sizeof(c.text), "Vote for the next map");
	p.Control(c, rect(0, 0, 186, 14), true, false, false);
	c.type = H9V_CTRL_BUTTON, c.font = H9V_FONT_TEXT, c.key = 1;
	snprintf(c.text, sizeof(c.text), "h9_st_rustwater");
	p.Control(c, rect(0, 20, 186, 16), false, false, false);
	c.key = 2;
	p.Control(c, rect(0, 40, 186, 16), false, true, false);
	c.key = 3, c.flags = 2;
	p.Control(c, rect(0, 60, 186, 16), false, false, false);
	c.type = H9V_CTRL_PROGRESS, c.flags = 0, c.value = 420;
	p.Control(c, rect(0, 84, 186, 8), false, false, false);
	char out[64];
	snprintf(out, sizeof(out), "/panels_%dx%d.ppm", W, H);
	g.SavePpm((std::string(argv[2]) + out).c_str());
	snprintf(out, sizeof(out), "/panels_arp_%dx%d.ppm", W, H);
	ArpPage(argv[1], argc > 3 && argv[3][0] != '-' ? argv[3] : nullptr, W, H, std::string(argv[2]) + out);
	printf("%s\n", s_failed ? "FAILED" : "render_panel_v2: ok");
	return s_failed ? 1 : 0;
}
