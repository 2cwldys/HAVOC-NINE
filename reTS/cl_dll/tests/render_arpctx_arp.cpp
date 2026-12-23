// Roleplay's and Adventure's E menus in their new look (h9_arpctx_arp.h), drawn by the game's own painter over a CPU stand-in for TriAPI
// (cmdui_raster.h), with ARP_H9Ctx's rows: a person, a page of choices, a shopkeeper, a door, a wounded soldier, a refusal. Each is a PPM.
//   cl /std:c++17 /EHsc /I.. render_arpctx_arp.cpp ..\h9_cmdui.cpp && render_arpctx_arp.exe <fonts folder> <out folder> [backdrop.ppm]
#include "cmdui_raster.h"
#include "../h9_arpctx_arp.h"

#include <string>
#include <vector>

using namespace arpctx;

struct CRow
{
	int flags;
	const char* label;
	const char* note;
};

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "render_arpctx_arp <fonts> <out folder> [backdrop.ppm]\n");
		return 2;
	}
	const int M = F_MORE;
	const std::vector<CRow> person = {{F_ON, "Trade", ""}, {F_ON, "Heal", "uses a First Aid Kit"}, {0, "Search", "Cuff first"}, {0, "Cuff", "Police only"}, {F_ON, "Tie", ""},
		{0, "Tape mouth", "You have no Tape"}, {M, "Fine", "Police only"}, {F_ON | M, "Give money", ""}, {F_ON | M, "Show license or card", ""}};
	const std::vector<CRow> fine = {{F_ON, "$50", ""}, {F_ON, "$100", ""}, {0, "$250", "Cannot pay"}, {0, "$500", "Cannot pay"}, {0, "$1000", "Cannot pay"}, {F_ON | F_GAP, "Back", ""}};
	const std::vector<CRow> shop = {{F_ON, "Speak", "Opens the shop."}, {0, "Heal", "Not wounded"}};
	const std::vector<CRow> door = {{F_ON, "Knock", ""}, {0, "Lock", "Only the owner locks it"}, {F_ON, "Buy", "for sale: \xA2" "12,000"}, {F_ON, "Pay tax", "\xA2" "340 owed"},
		{F_ON, "Electric Lockpick", "opens it at once"}, {F_ON | F_RED | F_GAP, "Seize property", ""}};
	const std::vector<CRow> soldier = {{F_ON, "Heal", "medic"}, {F_ON, "Follow me", ""}, {F_ON, "Stay here", ""}, {F_ON, "Hold fire", ""}};
	const std::vector<CRow> full = {{F_ON, "Trade", ""}, {F_ON, "Heal", "uses a First Aid Kit"}, {F_ON, "Search", ""}, {F_ON, "Free", ""}, {F_ON, "Untie", ""}, {F_ON, "Remove tape", ""},
		{F_ON | M, "Fine", ""}, {F_ON | M, "Give money", ""}, {F_ON | M, "Show license or card", ""}, {F_ON, "Tag to go with you", "Gates and transporters"},
		{F_ON, "Remove from Insurgency", ""}, {F_ON, "Pay your bounty", "\xA2" "2,500"}};
	struct Scene
	{
		const char* file;
		int w, h;
		const char* title;
		const char* sub;
		const std::vector<CRow>* rows;
		int hover;
		const char* status;
	};
	const Scene scenes[] = {{"e_person", 1920, 1080, "Hale, Viktor", "", &person, 0, nullptr}, {"e_fine", 1920, 1080, "Fine", "Kane, Marcus", &fine, 1, nullptr},
		{"e_shopkeeper", 1920, 1080, "Ore Trader", "Health: 100 / 100", &shop, 0, nullptr}, {"e_door", 1920, 1080, "Harbour Street 12", "Owner: Kane, Marcus", &door, 5, nullptr},
		{"e_soldier", 1280, 720, "Private Osei", "Health: 38 / 100", &soldier, 1, nullptr}, {"e_person", 1280, 720, "Hale, Viktor", "", &person, 1, "You cannot heal while your own hands are tied or you are in cuffs."},
		{"e_full", 1280, 720, "Hale, Viktor", "", &full, 9, nullptr}, {"e_full", 640, 480, "Hale, Viktor", "", &full, 2, "Police only"}, {"e_shopkeeper", 640, 480, "Ore Trader", "Health: 100 / 100", &shop, 0, nullptr},
		{"e_person", 800, 600, "Hale, Viktor", "", &person, 0, nullptr}, {"e_person", 3440, 1440, "Hale, Viktor", "", &person, 7, nullptr}};
	int fails = 0;
	for (const Scene& sc : scenes)
	{
		RasterGfx g(sc.w, sc.h, argv[1]);
		if (argc > 3 && argv[3][0])
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f, 5.0f);
		ui.ScaleTo(rp::MenuScale(sc.w, sc.h, 1.0f));
		Model md;
		md.open = true;
		md.serial = 7;
		snprintf(md.title, sizeof(md.title), "%s", sc.title);
		snprintf(md.sub, sizeof(md.sub), "%s", sc.sub);
		for (const CRow& r : *sc.rows)
		{
			Row& o = md.rows[md.numRows++];
			o.flags = r.flags;
			o.key = !strcmp(r.label, "Back") ? 10 : (md.numRows <= 10 ? md.numRows : 0);
			snprintf(o.label, sizeof(o.label), "%s", r.label);
			snprintf(o.note, sizeof(o.note), "%s", r.note);
		}
		if (sc.status)
			md.SetStatus(sc.status, 1, 4.0f);
		arpctx::Ui in;
		in.hover = sc.hover;
		// the crosshair, so the picture shows what the menu leaves free
		ui.Rect(sc.w / 2.0f - 8, sc.h / 2.0f, 17, 1, cmdui::WHITE, 200);
		ui.Rect(sc.w / 2.0f, sc.h / 2.0f - 8, 1, 17, cmdui::WHITE, 200);
		rp::Painter p(ui, md, in, 5.0f, IRect(0, 0, sc.w, sc.h));
		p.DrawAll();
		const CtxLayout& L = p.L;
		bool ok = L.panel.x > sc.w / 2 + 16 && L.panel.R() <= sc.w && L.panel.y >= 0 && L.panel.B() <= sc.h;
		for (int i = 0; i < md.numRows; i++)
			ok = ok && L.RowAt(L.row[i].x + 5, L.row[i].y + 5) == i && L.row[i].B() <= L.line.y + 2 && L.row[i].R() < L.panel.R();
		char f[512];
		snprintf(f, sizeof(f), "%s/%s_%dx%d.ppm", argv[2], sc.file, sc.w, sc.h);
		if (!ok || !g.SavePpm(f))
			fails++;
		printf("%s: panel %d x %d at %d, %d %s\n", f, L.panel.w, L.panel.h, L.panel.x, L.panel.y, ok ? "" : "DOES NOT FIT");
	}
	printf("%s\n", fails ? "FAILED" : "ok");
	return fails ? 1 : 0;
}
