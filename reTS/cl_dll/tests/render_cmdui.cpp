// The Strategy UI's design sheet, drawn by the game's own code (h9_cmdui.h, h9_cmdui_kit.h) over a CPU stand-in for TriAPI
// (cmdui_raster.h): the colours, the type at its sizes, the components in their states and every icon, at 1920x1080, as a PPM.
//   cl /std:c++17 /EHsc /I.. render_cmdui.cpp ..\h9_cmdui.cpp && render_cmdui.exe <fonts folder> <out.ppm> [plain]
// <fonts folder> holds the .ttf files of resource/fonts/h9ui. "plain" draws it as the web client does (no textures).
#include "cmdui_raster.h"
#include "../h9_cmdui_kit.h"
#include "../h9_cmdui_icons.h"

using namespace cmdui;

// render_cmdui <fonts folder> many: a text in 250 sizes of every face, as many windows of many sizes ask for: none may come out in the plain HUD font.
struct ManyGfx : RasterGfx
{
	int plainTexts = 0, freed = 0, made = 0;
	explicit ManyGfx(const char* fonts) : RasterGfx(640, 1080, fonts) {}
	int PlainText(int x, int, int, const char*, Rgb) override { plainTexts++; return x; }
	int PlainTextW(const char* s) override { plainTexts++; return (int)strlen(s) * 8; }
	int Upload(const char* name, int w, int h, const uint8_t* rgba) override { made++; return RasterGfx::Upload(name, w, h, rgba); }
	void Free(int, const char*) override { freed++; }
};
static int Many(const char* fonts)
{
	ManyGfx g(fonts);
	Ui ui(g);
	int bad = 0;
	// all in one frame: over the limit the nearest size stands in, as wide as the size asked for
	ui.Begin(1.0f, 10.0f);
	for (int px = 10; px < 60; px++)
		for (int f = 0; f < F_COUNT; f++)
		{
			const int w = ui.TextW("35 / 139", f, (float)px), w2 = ui.TextW("35 / 139", f, (float)px * 2);
			ui.Text(10, 100, "35 / 139", f, (float)px, TEXT);
			bad += w <= 0 || w2 < w * 1.7f || w2 > w * 2.3f;
		}
	printf("one frame: %d sizes kept, %d plain texts, %d widths off\n", ui.Atlases(), g.plainTexts, bad);
	bad += g.plainTexts > 0 || ui.Atlases() > 96 || g.freed > 0;
	// one window after the other: the sizes of the windows shut long ago make room
	const int made = g.made;
	for (int t = 0; t < 60; t++)
	{
		ui.Begin(1.0f, 20.0f + t * 3);
		for (int f = 0; f < F_COUNT; f++)
			ui.Text(10, 100, "35", f, 120.0f + t, TEXT);
	}
	printf("in turn: %d made, %d freed, %d kept, %d plain texts\n", g.made - made, g.freed, ui.Atlases(), g.plainTexts);
	bad += g.plainTexts > 0 || ui.Atlases() > 96 || g.made - made != 300 || g.made - g.freed != ui.Atlases();
	ui.Drop();
	bad += ui.Atlases() != 0 || g.made != g.freed;
	printf("%s\n", bad ? "FAILED" : "ok");
	return bad ? 1 : 0;
}

int main(int argc, char** argv)
{
	if (argc == 3 && strcmp(argv[2], "many") == 0)
		return Many(argv[1]);
	if (argc < 3)
	{
		fprintf(stderr, "render_cmdui <fonts folder> <out.ppm> [plain]\n");
		return 2;
	}
	RasterGfx g(1920, 1080, argv[1]);
	g.plainMode = argc > 3 && strcmp(argv[3], "plain") == 0;
	for (size_t i = 0; i < g.px.size(); i += 3)
		g.px[i] = VOIDC.r, g.px[i + 1] = VOIDC.g, g.px[i + 2] = VOIDC.b;
	Ui ui(g);
	ui.Begin(1.0f);
	Kit k(ui);
	for (int x = 0; x < 1920; x += 24)
		ui.Rect((float)x, 0, 1, 1080, PURPLE, 8);
	for (int y = 0; y < 1080; y += 24)
		ui.Rect(0, (float)y, 1920, 1, PURPLE, 8);
	for (int i = 0; i < 2; i++)
		ui.Line(40.0f + i * 12, 34, 52.0f + i * 12, 50, 3.5f, ORANGE, 255), ui.Line(52.0f + i * 12, 50, 40.0f + i * 12, 66, 3.5f, ORANGE, 255);
	int e = ui.Text(90, 50, "H9 STRATEGY  COMMAND UI", F_DISPLAY, 30, TEXT, 255, AL_LEFT, 4, true);
	ui.Text((float)e + 20, 52, "design system v2 - drawn by client.dll's own code", F_BODY, 24, MUTED, 255, AL_LEFT, 0, true);

	// colours
	k.Caption(40, 96, "COLOUR", 900, nullptr, PURPLE, 13);
	struct Sw
	{
		const char* n;
		Rgb c;
	} sw[] = {{"VOID", VOIDC}, {"BG", BG}, {"SURFACE", SURFACE}, {"RAISED", RAISED}, {"LINE", LINE}, {"EDGE", EDGE}, {"PURPLE", PURPLE}, {"ORANGE", ORANGE},
		{"ORANGE HOT", ORANGE_HOT}, {"TEXT", TEXT}, {"MUTED", MUTED}, {"FAINT", FAINT}, {"GOOD", GOOD}, {"WARN", WARN}, {"BAD", BAD}, {"SIDE 1", SIDE1}, {"SIDE 2", SIDE2},
		{"NEUTRAL", NEUTRAL}};
	for (int i = 0; i < 18; i++)
	{
		const float x = 40.0f + (i % 6) * 144, y = 122.0f + (i / 6) * 80;
		const Rgb edge = EDGE;
		k.Slab(x, y, 132, 40, 6, sw[i].c, 255, &edge, 255);
		char hex[16];
		snprintf(hex, sizeof(hex), "#%02X%02X%02X", sw[i].c.r, sw[i].c.g, sw[i].c.b);
		ui.Text(x, y + 52, sw[i].n, F_DISPLAY, 11, TEXT, 255, AL_LEFT, 1.2f, true, false);
		ui.Text(x, y + 68, hex, F_MONO, 15, MUTED, 255, AL_LEFT, 0, true, false);
	}
	// type
	k.Caption(40, 380, "TYPE", 900, nullptr, PURPLE, 13);
	float y = 410;
	struct Ty
	{
		int f;
		float px, tr;
		const char* s;
	} ty[] = {{F_DISPLAY, 24, 3, "WINDOW TITLE 24"}, {F_DISPLAY, 15, 1.5f, "TAB / CAPTION / BUTTON 15"}, {F_DISPLAY, 12, 2, "MICRO CAPTION 12 (MIN)"},
		{F_BODY_BOLD, 25, 0, "Row label and names 23-25"}, {F_BODY_MED, 21, 0, "Descriptions, chat, tooltips 19-22"}, {F_MONO, 42, 0, "\xA2" "2,450  0:09  100"},
		{F_MONO, 20, 0, "costs, timers, keys 15-28"}};
	for (const Ty& t : ty)
	{
		ui.Text(220, y, t.s, t.f, t.px, TEXT, 255, AL_LEFT, t.tr, false, false);
		y += ui.CapH(t.f, t.px) + 22;
	}
	// components
	k.Caption(960, 96, "COMPONENTS", 1880, nullptr, PURPLE, 13);
	k.Panel(960, 124, 300, 150, 14);
	ui.Text(980, 150, "PANEL", F_DISPLAY, 14, TEXT, 255, AL_LEFT, 2, true);
	ui.Text(980, 182, "chamfer, frame, halo, grid, ticks", F_BODY, 18, MUTED, 255, AL_LEFT, 0, true);
	const char* lbl[4] = {"PLACE REFINERY", "CHANGE KIT", "START MUTINY", "APPLY NOW"};
	const int kinds[4] = {ST_HOT, ST_NORMAL, ST_DANGER, ST_OFF};
	for (int i = 0; i < 4; i++)
	{
		char key[4];
		snprintf(key, sizeof(key), "%d", i + 1);
		k.Button(1290, 124.0f + i * 40, 300, 34, lbl[i], kinds[i], key, nullptr, 12);
	}
	float kx = 1610;
	for (int s : {ST_NORMAL, ST_HOT, ST_SEL, ST_OFF})
		kx += k.Keycap(kx, 150, "5", 28, s, 16) + 10;
	k.SegBar(1610, 214, 260, 8, 0.62f, ORANGE, LINE, 6, 2);
	k.SegBar(1610, 232, 260, 8, 0.4f, WARN, LINE, 6, 2);
	k.SegBar(1610, 250, 260, 8, 0.9f, GOOD, LINE, 6, 2);
	const char* rl[5] = {"Barracks", "Refinery  (hover)", "Group 1  (selected)", "Vehicle Factory", "Undeploy the truck"};
	const char* rd[5] = {"\xA2" "350", "\xA2" "300", "4", "Needs a Refinery", "asks twice"};
	for (int i = 0; i < 5; i++)
	{
		char key[4];
		snprintf(key, sizeof(key), "%d", i + 1);
		k.Row(960, 300.0f + i * 48, 600, 48, key, rl[i], rd[i], i == 0 ? ST_NORMAL : (i == 1 ? ST_HOT : (i == 2 ? ST_SEL : (i == 3 ? ST_OFF : ST_DANGER))), "build");
	}
	const char* keys[2] = {"5", "order"};
	k.Tooltip(1580, 300, "TOOLTIP", "Shows after 0.35 s, beside the thing, never over it.", keys, 1, 310);
	// icons
	k.Caption(960, 566, "ICONS", 1880, nullptr, PURPLE, 13);
	int i = 0;
	for (const IconDef& d : kIcons)
	{
		const float x = 960.0f + (i % 18) * 51, yy = 592.0f + (i / 18) * 58;
		ui.Icon(d.name, x + 11, yy, 28, i % 5 ? TEXT : ORANGE);
		ui.Text(x + 25, yy + 40, d.name, F_BODY, 13, FAINT, 255, AL_CENTRE, 0, true, false);
		i++;
	}
	// a halo and an arc
	Pt oct[8];
	int n;
	Ui::Chamfer(oct, 1700, 860, 160, 160, 46, 46, 46, 46, n);
	ui.Glow(oct, n, PURPLE_DEEP, 80, 10);
	ui.Poly(oct, n, BG, 230);
	ui.Outline(oct, n, 1.5f, EDGE, 255);
	ui.Arc(1780, 940, 50, -90, 137, 3, WARN, 255);
	return g.SavePpm(argv[2]) ? 0 : 1;
}
