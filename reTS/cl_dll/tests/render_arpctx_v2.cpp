// Strategy's E context menus in the UI v2 look (h9_arpctx_v2.h), drawn by the game's own painter over a CPU stand-in for TriAPI (cmdui_raster.h),
// with st_menu.amxx's rows: the vehicle held E (the approved mockup 08) and a soldier tapped E (09), and a few more of the menus' states (a frame
// with its red Raze row, a depot with a refusal in the footer, a building whose Raze is armed). Each is a 1920x1080 PPM.
//   cl /std:c++17 /EHsc /I.. render_arpctx_v2.cpp ..\h9_cmdui.cpp && render_arpctx_v2.exe <fonts folder> <out folder> [vehicle backdrop.ppm] [unit backdrop.ppm]
#include "cmdui_raster.h"
#include "../h9_arpctx_v2.h"

#include <string>
#include <vector>

using namespace arpctx;

struct CRow
{
	int flags, key;
	const char* label;
	const char* note;
};

// the menu as the H9Ctx messages leave it
static void Fill(Model& md, const char* title, const char* sub, const std::vector<CRow>& rows)
{
	md.Clear();
	md.open = true;
	md.serial = 7;
	md.openedAt = -10.0f;
	snprintf(md.title, sizeof(md.title), "%s", title);
	snprintf(md.sub, sizeof(md.sub), "%s", sub);
	for (const CRow& r : rows)
	{
		Row& o = md.rows[md.numRows++];
		o.flags = r.flags;
		o.key = r.key;
		snprintf(o.label, sizeof(o.label), "%s", r.label);
		snprintf(o.note, sizeof(o.note), "%s", r.note);
	}
	md.announced = md.numRows;
}

// the game's own crosshair (not this painter's): four ticks and an orange dot, as the mockup has it
static void Crosshair(cmdui::Ui& ui)
{
	const float cx = 960, cy = 540;
	const float t[4][4] = {{-16, -1, 10, 3}, {7, -1, 10, 3}, {-1, -16, 3, 10}, {-1, 7, 3, 10}};
	for (auto& q : t)
	{
		ui.Rect(cx + q[0] - 1, cy + q[1] - 1, q[2] + 2, q[3] + 2, cmdui::BLACK, 150);
		ui.Rect(cx + q[0], cy + q[1], q[2], q[3], cmdui::TEXT, 245);
	}
	ui.Rect(cx - 1, cy - 1, 3, 3, cmdui::ORANGE, 255);
}

// the mouse pointer over a row
static void Cursor(cmdui::Ui& ui, float x, float y)
{
	cmdui::Pt p[3] = {{x, y}, {x, y + 22}, {x + 15, y + 15}};
	ui.Poly(p, 3, cmdui::WHITE, 255);
	ui.Outline(p, 3, 1, cmdui::BLACK, 255);
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "render_arpctx_v2 <fonts> <out folder> [vehicle backdrop.ppm] [unit backdrop.ppm]\n");
		return 2;
	}
	const std::string out = argv[2];
	// the sides as the server's NAMES op gives them (test data: what tsm_team1_name_h9 says on the mockup's server)
	v2::Sides sides;
	sides.own = 1;
	snprintf(sides.name[1], sizeof(sides.name[1]), "%s", "Middle Sea Republic");
	snprintf(sides.tag[1], sizeof(sides.tag[1]), "%s", "MSR");
	snprintf(sides.name[2], sizeof(sides.name[2]), "%s", "Side 2");
	snprintf(sides.tag[2], sizeof(sides.tag[2]), "%s", "S2");

	struct Scene
	{
		const char* file;
		int bg; // 0 the vehicle's backdrop, 1 the unit's
		const char* title;
		const char* sub;
		std::vector<CRow> rows;
		int hover;
		bool ring;
		const char* status;
	};
	const std::vector<Scene> scenes = {
		// 08: a light tank, held E (st_menu's default heading: "<side's name>  <health>/<max>")
		{"v2_08_e_menu_vehicle", 0, "Light tank  1-24", "Middle Sea Republic  880/1000",
			{{F_ON, 1, "Drive", "seat free"}, {F_ON, 2, "Gunner", "Kane"}, {0, 3, "Passenger", "no passenger seat"}, {F_ON | F_MORE, 4, "Refit", ""},
				{F_ON, 5, "Request repair", "Depot 900 u"}},
			0, true, nullptr},
		// 09: one of the side's AI, tapped E
		{"v2_09_e_menu_unit", 1, "Pvt Hale  AI", "Group 2  Defending  92 HP",
			{{F_ON, 1, "Follow me", ""}, {F_ON, 2, "Hold here", ""}, {F_ON, 3, "Defend this spot", ""}, {F_ON, 4, "Release", ""},
				{F_ON, 5, "Heal him", "medpack 2"}},
			1, false, nullptr},
		// a frame: build progress, the red Raze
		{"v2_21_e_menu_frame", 1, "Barracks frame", "building 46%",
			{{F_ON, 1, "Build it up", "hold E"}, {F_ON, 2, "Mark it for help", ""}, {F_ON | F_RED, 3, "Raze", "\xA2" "270 back"}}, 1, false, nullptr},
		// a depot: a greyed row and the server's refusal in the footer
		{"v2_27_e_menu_depot", 0, "Repair depot", "2400/2400  100%",
			{{F_ON, 1, "Repair my vehicle", "in range"}, {F_ON | F_MORE, 2, "Refit my vehicle", ""}, {0, 3, "Raze", "Only the commander"}}, 1, false,
			"Only the commander razes, at his truck."},
		// a Supply Depot: its store and what it makes; a Barracks with its own and its depot's
		{"v2_28_e_menu_supply_depot", 0, "Supply Depot", "2000/2000  100%", {{0, 0, "Supplies", "120 of 200, +14 a minute"}, {F_ON, 1, "Strategy menu", "M"}}, -1, false, nullptr},
		{"v2_29_e_menu_barracks_stock", 0, "Barracks", "2200/2500  88%",
			{{0, 0, "Supplies", "12 of 30"}, {0, 0, "From the depot", "120"}, {F_ON, 1, "Send a supply truck", "the next free one"}, {F_ON, 2, "Strategy menu", "M"}}, -1, false, nullptr},
		// a factory as the commander sees it, its Raze armed (st_menu's "again to confirm"), an Engineer's state row
		{"v2_24_e_menu_factory_armed", 0, "Vehicle factory", "3100/4000  78%",
			{{0, 0, "State", "62%  building light tank"}, {F_ON, 1, "Vehicles", "queue 2"}, {F_ON | F_MORE, 2, "Request a vehicle", ""},
				{F_ON, 3, "Repair it", "hold E"}, {F_ON | F_RED, 4, "Raze", "again to confirm"}},
			2, false, nullptr},
	};
	int fails = 0;
	for (const Scene& sc : scenes)
	{
		RasterGfx g(1920, 1080, argv[1]);
		if (argc > 3 + sc.bg)
			g.LoadPpm(argv[3 + sc.bg]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f, 5.0f);
		Model md;
		Fill(md, sc.title, sc.sub, sc.rows);
		if (sc.status)
			md.SetStatus(sc.status, 1, 4.0f);
		arpctx::Ui in;
		in.hover = sc.hover;
		const IRect safe(0, 0, 1920, 1080);
		Crosshair(ui);
		v2::Painter p(ui, md, in, 5.0f, safe, sides);
		p.ring = sc.ring ? 1.0f : 0.0f;
		p.DrawAll();
		if (sc.hover >= 0)
		{
			const IRect& r = p.L.row[sc.hover];
			Cursor(ui, r.x + r.w * 0.55f, r.y + r.h * 0.45f);
			// the click lands where it is drawn
			if (p.L.RowAt((int)(r.x + r.w * 0.55f), (int)(r.y + r.h * 0.45f)) != sc.hover)
			{
				printf("  %s: the row under the pointer is not the hovered one\n", sc.file);
				fails++;
			}
		}
		printf("%s: panel %d x %d at %d, %d\n", sc.file, p.L.panel.w, p.L.panel.h, p.L.panel.x, p.L.panel.y);
		const std::string f = out + "/" + sc.file + ".ppm";
		if (!g.SavePpm(f.c_str()))
			fails++;
		printf("%s\n", f.c_str());
	}

	// the reading of the server's heading lines
	struct T
	{
		const char* title;
		const char* sub;
		const char* wantSub;
		int side;
		bool bar, health;
		int pct;
	};
	const T reads[] = {{"Light tank", "Middle Sea Republic  880/1000", "Middle Sea Republic", 1, true, true, 88},
		{"Kane", "54 HP", "", 1, true, true, 54}, {"Kane, Marcus", "Assault  54/100 HP", "Assault", 1, true, true, 54},
		{"Hale", "92 HP  AI", "AI", 1, true, true, 92}, {"Pvt Hale  AI", "Group 2  Defending", "AI  \xB7  Group 2  \xB7  Defending", 1, false, false, 0},
		{"Barracks frame", "building 46%", "building", 1, true, false, 46}, {"Armory", "razing  12 s", "razing  \xB7  12 s", 1, false, false, 0},
		{"Furnace Nine", "Side 2 taking it  63%", "Side 2 taking it", 2, true, false, 63}, {"Pumpworks", "held by nobody", "held by nobody", 0, false, false, 0},
		{"Resource node C", "enemy refinery  rich 1.5x", "enemy refinery  \xB7  rich 1.5x", 2, false, false, 0},
		{"Refinery", "820/1000  82%", "", 1, true, true, 82}};
	for (const T& r : reads)
	{
		Model md;
		Fill(md, r.title, r.sub, {});
		const v2::Target t = v2::ReadTarget(md, sides);
		const int pct = (int)(t.frac * 100 + 0.5f);
		if (strcmp(t.sub, r.wantSub) || t.side != r.side || t.bar != r.bar || (r.bar && (t.health != r.health || pct != r.pct)))
		{
			printf("  read \"%s\" / \"%s\": sub \"%s\" side %d bar %d health %d %d%%\n", r.title, r.sub, t.sub, t.side, t.bar, t.health, pct);
			fails++;
		}
	}
	printf("%s\n", fails ? "FAILED" : "ok");
	return fails ? 1 : 0;
}
