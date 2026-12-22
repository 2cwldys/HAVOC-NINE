// The Strategy window in the UI v2 look (h9_sttab_v2.h), drawn by the game's own painter over a CPU stand-in for TriAPI (cmdui_raster.h)
// for the screens the owner approved: build, map (with the mark menu), loadout, units, team (a vote), vehicles. Each is a 1920x1080 PPM.
//   cl /std:c++17 /EHsc /I.. render_sttab_v2.cpp ..\h9_cmdui.cpp && render_sttab_v2.exe <fonts folder> <out folder> [backdrop.ppm] [map.ppm]
#include "cmdui_raster.h"
#include "../h9_sttab_v2.h"
#include "../h9_stnote_v2.h"

#include <string>
#include <vector>

using namespace sttab;

static cmdui::Ui* g_ui = nullptr;
static int Measure(const char* s)
{
	return g_ui ? g_ui->TextW(s, cmdui::F_BODY_BOLD, 21) : (int)strlen(s) * 8;
}

struct TabDef
{
	int flags;
	const char* name;
};
struct ChipDef
{
	int tone;
	const char* label;
	const char* value;
};
struct RowDef
{
	int flags, key, progress;
	const char* label;
	const char* note;
	const char* tip;
};

static void Fill(Model& md, int flags, const char* title, const char* sub, const std::vector<TabDef>& tabs, int active, const std::vector<ChipDef>& chips,
	const std::vector<RowDef>& rows)
{
	memset(&md, 0, sizeof(md));
	md.open = true;
	md.flags = flags;
	md.armed = -1;
	md.sel = -1;
	md.openedAt = -10.0f;
	snprintf(md.title, sizeof(md.title), "%s", title);
	snprintf(md.sub, sizeof(md.sub), "%s", sub);
	md.numTabs = (int)tabs.size();
	for (size_t i = 0; i < tabs.size(); i++)
		md.tabs[i].flags = tabs[i].flags, snprintf(md.tabs[i].name, sizeof(md.tabs[i].name), "%s", tabs[i].name);
	md.active = active;
	md.numChips = (int)chips.size();
	for (size_t i = 0; i < chips.size(); i++)
		md.chips[i].tone = chips[i].tone, snprintf(md.chips[i].label, sizeof(md.chips[i].label), "%s", chips[i].label),
		snprintf(md.chips[i].value, sizeof(md.chips[i].value), "%s", chips[i].value);
	md.numRows = (int)rows.size();
	for (size_t i = 0; i < rows.size(); i++)
	{
		Row& r = md.rows[i];
		r.flags = rows[i].flags, r.key = rows[i].key, r.progress = rows[i].progress;
		snprintf(r.label, sizeof(r.label), "%s", rows[i].label);
		snprintf(r.note, sizeof(r.note), "%s", rows[i].note);
		snprintf(r.tip, sizeof(r.tip), "%s", rows[i].tip);
	}
}

static RasterGfx* g_gfx = nullptr;
static int g_mapTex = 0;
static void MapHookFn(void*, int x, int y, int w, int h)
{
	if (!g_mapTex)
		return;
	cmdui::Vtx q[6] = {{(float)x, (float)y, 0.1f, 0.1f, 255, 255, 255, 235}, {(float)(x + w), (float)y, 0.9f, 0.1f, 255, 255, 255, 235},
		{(float)(x + w), (float)(y + h), 0.9f, 0.9f, 255, 255, 255, 235}, {(float)x, (float)y, 0.1f, 0.1f, 255, 255, 255, 235},
		{(float)(x + w), (float)(y + h), 0.9f, 0.9f, 255, 255, 255, 235}, {(float)x, (float)(y + h), 0.1f, 0.9f, 255, 255, 255, 235}};
	g_gfx->Tris(g_mapTex, q, 6, false);
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "render_sttab_v2 <fonts> <out folder> [backdrop.ppm] [map.ppm]\n");
		return 2;
	}
	const std::string out = argv[2];
	const std::vector<TabDef> foot = {{T_ON | T_MAP, "Map"}, {T_ON, "Loadout"}, {T_ON, "Spawn"}, {T_ON | T_ALERT, "Team"}};
	const std::vector<TabDef> cmdr = {{T_ON | T_MAP, "Map"}, {T_ON, "Loadout"}, {T_ON, "Spawn"}, {T_ON, "Team"}, {T_ON | T_CMDR, "Build"},
		{T_ON | T_CMDR | T_ALERT, "Vehicles"}, {T_ON | T_CMDR, "Research"}, {T_ON | T_CMDR, "Units"}, {T_ON | T_CMDR, "Raze"}};
	const std::vector<ChipDef> chips = {{TONE_GOOD, "Credits", "\xA2" "2450"}, {TONE_ACCENT, "Zones", "4 of 9"}, {TONE_PLAIN, "Live", "12:40"}};
	const std::vector<ChipDef> cchips = {{TONE_GOOD, "Credits", "\xA2" "2450"}, {TONE_ACCENT, "Zones", "4 of 9"}, {TONE_PLAIN, "Live", "12:40"},
		{TONE_ACCENT, "Lab", "45%"}, {TONE_ACCENT, "Queue", "2"}};
	struct Scene
	{
		const char* file;
		int flags;
		const char* sub;
		bool commander;
		int active;
		std::vector<RowDef> rows;
		int hover;
		bool menu;
	};
	std::vector<Scene> scenes = {
		{"v2_04_build", W_COMMANDER, "Commander", true, 4,
			{{F_HEAD, 0, -1, "Base", "frames 2 of 4", ""},
				{F_ON, 1, -1, "Barracks", "\xA2" "350   2/4", "A spawn point. Armories and MG Towers need one finished. Click, then place its ghost."},
				{F_ON, 2, -1, "Refinery", "\xA2" "300", "On a free node your side holds: credits every minute. Click, then place its ghost."},
				{F_ON, 3, -1, "Armory", "\xA2" "200   1/3", "Players change their kit here at once and refill. Click, then place its ghost."},
				{F_ON, 4, -1, "Research Lab", "\xA2" "500   0/1", "Researches upgrades. Needs a finished Refinery. Click, then place its ghost."},
				{0, 5, -1, "Vehicle Factory", "Needs a Refinery", "Builds vehicles. Needs a finished Barracks and Refinery."},
				{0, 6, -1, "Repair Depot", "Needs a Factory", "Repairs and refits vehicles on its pad. Needs a Factory."},
				{F_ON, 7, -1, "Supply Depot", "\xA2" "300   0/3", "Makes and stores supplies; trucks take them to buildings that need them."},
				{F_ON | F_MORE | F_GAP, 7, -1, "Defences", "barricades 3 of 40", "The MG Tower and the barricades: an Engineer places them too."},
				{F_ON | F_CONFIRM | F_GAP, 8, -1, "Undeploy the truck", "to drive it", "Pack the truck to drive it. Packed, it is no HQ: no command view, build area or income."},
				{F_ON | F_GAP, 10, -1, "Close", "", ""}},
			2, false},
		{"v2_03_map", W_COMMANDER, "Commander", true, 0,
			{{F_HEAD, 0, -1, "Zones", "2 of 9 held", ""}, {F_ON | F_MORE, 1, -1, "A  Firebase Halcyon", "ours", ""}, {F_ON | F_MORE, 2, -1, "B  The Slag Heaps", "defended", ""},
				{F_ON | F_MORE, 3, -1, "C  Cooling Towers", "taking 63%", ""}, {F_ON | F_MORE, 4, -1, "D  Pumpworks", "ours", ""},
				{F_ON | F_MORE, 5, -1, "E  Furnace Nine", "enemy", ""}, {F_ON | F_MORE, 6, -1, "F  Railhead", "enemy", ""},
				{F_ON | F_MORE, 7, -1, "G  Relay Mast", "defended", ""}, {F_ON | F_MORE, 8, -1, "H  The Tailings", "defended", ""},
				{F_ON | F_MORE, 9, -1, "I  Camp Rustgate", "enemy", ""}},
			3, true},
		{"v2_05_loadout", 0, "Cmdr Voss", false, 1,
			{{F_HEAD, 0, -1, "Class", "next spawn", ""},
				{F_ON | F_MORE | F_SEL, 1, -1, "Combat Engineer", "2 of 3 taken", "Builds and repairs twice as fast; places towers, barricades, his sentry. Click for the list."},
				{F_HEAD | F_GAP, 0, -1, "Kit", "", ""}, {F_ON | F_MORE, 2, -1, "Primary", "MP5SD", "The gun you spawn with. More open as your side finishes research."},
				{F_ON | F_MORE, 3, -1, "Secondary", "Glock-18", "Your sidearm."},
				{F_ON | F_MORE, 4, -1, "Gadget", "Sentry turret", "The Engineer's sentry: place it with .turret or the gadget key."},
				{F_ON | F_MORE, 5, 120, "Armour", "Light vest", "Field Armour research: 60% done. Heavier armour opens when it ends."},
				{F_GAP, 6, -1, "Apply now", "Stand at an Armory", "A changed kit goes on at your next spawn, or at once at an Armory of your side."},
				{F_ON | F_GAP, 10, -1, "Close", "", ""}},
			1, false},
		{"v2_06_units", W_COMMANDER, "Commander", true, 7,
			{{F_HEAD, 0, -1, "Select", "12 AI", ""}, {F_ON, 1, -1, "All my AI", "12", "Selects every bot and soldier of your side."},
				{F_ON | F_SEL, 2, -1, "Group 1", "4", "Ctrl+1 in the command view saves a group."}, {F_ON, 3, -1, "Group 2", "3", ""},
				{F_HEAD | F_GAP, 0, -1, "Order the selection", "4 selected", ""}, {F_ON, 4, -1, "Attack-move to my aim", "", "They fight their way there."},
				{F_ON, 5, -1, "Defend my aim", "", "They hold the ground around the point you look at."}, {F_ON, 6, -1, "Move to my aim", "", "They go there, fighting back only when hit."},
				{F_ON, 7, -1, "Follow me", "", "They stay with you."}, {F_ON, 8, -1, "Hold", "", "They stay where they are."},
				{F_ON, 9, -1, "Release", "", "Back to their own ideas."}, {F_ON | F_GAP, 10, -1, "Close", "", ""}},
			5, false},
		{"v2_07_team_vote", 0, "No commander", false, 3,
			{{F_HEAD, 0, -1, "Commander", "empty chair", ""}, {F_HEAD | F_GAP, 0, -1, "Vote", "18 s left", ""},
				{F_ON, 1, -1, "Stand for commander", "", "Put yourself up for commander: your side votes among those who stand."},
				{F_ON | F_SEL, 2, -1, "Voss", "3 votes, yours", "Your vote for your side's commander. Change it until the vote ends."},
				{F_ON, 3, -1, "Kane", "2 votes", "Your vote for your side's commander. Change it until the vote ends."},
				{F_ON, 4, -1, "Hale", "0 votes", "Your vote for your side's commander. Change it until the vote ends."}, {F_ON | F_GAP, 10, -1, "Close", "", ""}},
			3, false},
		{"v2_13_vehicles", W_COMMANDER, "Commander", true, 5,
			{{F_ON | F_MORE, 9, -1, "Side's vehicles", "5 standing, 1 in trouble", "Every vehicle of your side: health, heat, rounds, stalls."},
				{F_HEAD | F_GAP, 0, -1, "Factory queue", "1 factory", ""}, {F_ON, 1, 70, "Light tank for Kane", "22 s left", "Built one at a time at each factory."},
				{F_HEAD | F_GAP, 0, -1, "Requests", "1 waiting", ""}, {F_ON, 3, -1, "Approve: Buggy", "Hale", "Say yes: built next at the factory."},
				{F_ON | F_RED, 4, -1, "Deny: Buggy", "Hale", "Say no: he is told."}, {F_HEAD | F_GAP, 0, -1, "Order", "", ""},
				{F_ON | F_CONFIRM, 5, -1, "Light tank", "\xA2" "650  40 s", "Paid now from the pool, built at the factory with the shortest queue in 40 s."},
				{F_ON | F_MORE, 7, -1, "Every design", "", "The whole library: the stock designs and your side's saved ones."},
				{F_ON, 8, -1, "Designer", "", "Chassis, engine, armour and weapons, with the live cost and verdict."}, {F_ON | F_GAP, 10, -1, "Close", "", ""}},
			8, false},
	};
	int fails = 0;
	// the order window with the Buggy picked, one with a tank the side cannot pay picked; and the bottom line's longest words beside the
	// NOTICES button at every size, its count at none, 1, 2 and 3 digits: they never meet
	const std::vector<RowDef> designs = {{F_HEAD, 0, -1, "Order", "every design", ""},
		{F_ON, 1, -1, "Buggy", "\xA2" "136  45 s", "Paid now from the pool, built at the factory with the shortest queue in 45 s."},
		{F_ON, 2, -1, "APC", "\xA2" "320 + 10 sup  60 s", "Paid now from the pool, built at the factory with the shortest queue in 60 s."},
		{F_ON, 3, -1, "Light tank", "\xA2" "650  80 s", ""}, {0, 4, -1, "Heavy tank", "240 credits short", "It costs 2390. The side has 2450, and 300 stay kept for respawns."},
		{0, 5, -1, "Artillery truck", "Needs research", ""}, {0, 6, -1, "Transport helicopter", "Needs a Helipad", ""}, {F_ON | F_GAP, 10, -1, "Back", "", ""}};
	const char* says[] = {"Buggy ordered, 45 s", "Not enough credits for the Heavy tank: it costs 2390, and it is 240 short.",
		"The Transport helicopter needs 120 supplies here, and there are 35 in stock now."};
	const int screens[][2] = {{1920, 1080}, {1920, 1009}, {1600, 900}, {1366, 768}, {1280, 720}, {1024, 768}};
	for (int pic = 0; pic < 2; pic++)
		for (const auto& scr : screens)
			for (float scale : {0.75f, 1.0f, 1.25f})
			{
				RasterGfx g(scr[0], scr[1], argv[1]);
				g_gfx = &g;
				g_mapTex = 0;
				cmdui::Ui ui(g);
				ui.Begin(scale, 5.0f);
				g_ui = &ui;
				g_textW = Measure;
				for (int unseen : {0, 7, 42, 250})
					for (int s = 0; s < 3; s++)
					{
						ui.Rect(0, 0, (float)scr[0], (float)scr[1], cmdui::BLACK, 255);
						Model md;
						Fill(md, W_COMMANDER, "Strategy  //  Middle Sea Republic", "Commander", cmdr, 5, cchips, designs);
						md.Select(pic ? 4 : 1);
						md.SetStatus(says[s], s ? 1 : 2, 5.0f);
						sttab::Ui in;
						in.hover = 2;
						in.hoverAct = pic == 0;
						h9note::Feed feed;
						feed.unseen = unseen;
						h9note::V2 v(ui, h9note::MetricsV2(h9note::Metrics(), ui, scr[0]));
						v2::Painter p(ui, md, in, 5.0f, IRect(0, 0, scr[0], scr[1]));
						p.footRoom = v.TabletW(feed, p.L.line.h);
						p.DrawAll();
						int first = 0;
						const h9note::Rect none = h9note::MakeRect(0, 0, 0, 0);
						const h9note::Rect line = h9note::MakeRect(p.L.line.x, p.L.line.y, p.L.line.w, p.L.line.h);
						if (p.L.row[md.numRows - 1].B() > p.L.line.y + 2)
							fails++, printf("ROWS under the line %dx%d scale %.2f\n", scr[0], scr[1], scale);
						const h9note::Rect b = v.Tablet(feed, none, line, false, first, 5.0f);
						if (p.footTextR > b.x - 4 || p.footTextX < p.L.panel.x + 4 || p.footTextR <= p.footTextX)
							fails++, printf("OVERLAP %dx%d scale %.2f unseen %d text %d: %.0f to %.0f, button at %d\n", scr[0], scr[1], scale, unseen, s, p.footTextX,
								p.footTextR, b.x);
						if (scale == 1.0f && ((unseen == 250 && s == 1 + pic && scr[0] <= 1280) || (unseen == 7 && s == pic && scr[1] == 1009)))
						{
							const std::string f = out + "/v2_order" + std::to_string(pic) + "_" + std::to_string(scr[0]) + ".ppm";
							if (!g.SavePpm(f.c_str()))
								fails++;
							printf("%s\n", f.c_str());
						}
					}
			}
	for (Scene& sc : scenes)
	{
		RasterGfx g(1920, 1080, argv[1]);
		g_gfx = &g;
		if (argc > 3)
			g.LoadPpm(argv[3]);
		g_mapTex = argc > 4 ? g.LoadPpmTexture(argv[4]) : 0;
		cmdui::Ui ui(g);
		ui.Begin(1.0f, 5.0f);
		g_ui = &ui;
		g_textW = Measure;
		Model md;
		Fill(md, sc.flags, "Strategy  //  Middle Sea Republic", sc.sub, sc.commander ? cmdr : foot, sc.active, sc.commander ? cchips : chips, sc.rows);
		if (sc.file == std::string("v2_04_build"))
			md.SetStatus("Refinery: click the ground to place its ghost", 2, 5.0f);
		sttab::Ui in;
		in.hover = sc.hover;
		if (!sc.menu)
			md.Select(sc.hover);
		const IRect safe(0, 0, 1920, 1080);
		v2::Painter p(ui, md, in, 5.0f, safe);
		if (sc.menu)
		{
			h9fx::LanceState st = {};
			const IRect& b = p.L.mapBox;
			h9fx::MenuOpen(in.menu, b.x + b.w / 3, b.y + b.h / 3, 0, 0, 0, false, true, st, 5.0f, false, p.L.panel.x, p.L.panel.y, p.L.panel.w, p.L.panel.h,
				Ui::MenuW(p.L), p.L.m.rowH);
			in.menu.hover = 0;
		}
		p.mapHook = MapHookFn;
		p.DrawAll();
		if (p.L.row[md.numRows - 1].B() > p.L.line.y + 2)
			fails++, printf("ROWS under the line: %s\n", sc.file);
		const std::string f = out + "/" + sc.file + ".ppm";
		if (!g.SavePpm(f.c_str()))
			fails++;
		printf("%s\n", f.c_str());
	}
	return fails ? 1 : 0;
}
