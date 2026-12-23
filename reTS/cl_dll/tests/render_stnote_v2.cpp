// The Strategy notices in the UI v2 look (h9_stnote_v2.h), drawn by the game's own code over the CPU stand-in for TriAPI (cmdui_raster.h):
// the kill feed under the radar with the toasts of each priority under it, a merged toast, the live bars, another plugin's HUD text as a
// panel, the status panel and the history, over a picture of the game (a W x H binary PPM), as PPMs.
//   cl /std:c++17 /EHsc /I.. render_stnote_v2.cpp ..\h9_cmdui.cpp && render_stnote_v2.exe <fonts folder> <bg.ppm or -> <out folder> [W H]
#include "cmdui_raster.h"
#include "../h9_stnote_v2.h"

#include <string>

using namespace h9note;

static Note Mk(int kind, int flags, int side, const char* title, const char* detail, const char* plural = "")
{
	Note n;
	memset(&n, 0, sizeof(n));
	n.kind = kind;
	n.flags = flags;
	n.side = side;
	Copy(n.title, sizeof(n.title), title);
	Copy(n.detail, sizeof(n.detail), detail);
	Copy(n.plural, sizeof(n.plural), plural);
	return n;
}

int main(int argc, char** argv)
{
	if (argc < 4)
	{
		fprintf(stderr, "render_stnote_v2 <fonts folder> <bg.ppm or -> <out folder> [W H]\n");
		return 2;
	}
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	const std::string out = argv[3];
	for (int scene = 0; scene < 2; scene++)
	{
		RasterGfx g(W, H, argv[1]);
		if (strcmp(argv[2], "-") == 0 || !g.LoadPpm(argv[2]))
			for (size_t i = 0; i < g.px.size(); i += 3)
				g.px[i] = 60, g.px[i + 1] = 52, g.px[i + 2] = 48;
		cmdui::Ui ui(g);
		ui.Begin(1.0f, 10.0f);
		Metrics base = MetricsFor(W, H, 16, 1.0f);
		const Metrics m = MetricsV2(base, ui, W);
		V2 v(ui, m);
		// the screen as on foot: the radar at the top right (PlaceRadar, 22% of the height)
		Scene sc;
		const int d = H * 22 / 100;
		const Rect radar = MakeRect(W - 10 - d, 10, d + 1, d + 1);
		OnFoot(sc, W, H, &radar, radar.x - 12);
		sc.bottom = H - (60 + 7 * 16 + 10);
		const Column col = Place(sc, m);
		const float now = 10.0f;
		if (scene == 0)
		{
			KillFeed kf;
			kf.Add("Enforcer 4", 1, "Insurgent 8", 2, "Tank Cannon", KF_VEHICLE, 8.0f, 6.0f);
			kf.Add("Enforcer 4", 1, "Insurgent 2", 2, "Tank Cannon", KF_VEHICLE, 8.6f, 6.0f);
			kf.Add("Insurgent 5", 2, "H9Capture", 1, "M4A1", KF_HEADSHOT, 9.2f, 6.0f);
			kf.Add("H9Capture", 1, "Insurgent 6", 2, "Beretta", 0, 9.6f, 6.0f);
			Feed f;
			f.Push(Mk(K_RESEARCH, LEVEL_INFO | F_GOOD, 1, "Research done", "Composite Armour: our vehicles take less damage."), 6.0f);
			f.Push(Mk(K_ZONE, LEVEL_WARN, 2, "Zone under attack", "Insurgents are taking zone C (Cooling Towers)."), 7.6f);
			f.Push(Mk(K_ATTACK, LEVEL_ALERT, 1, "Base under attack", "Our Vehicle Factory is under attack.", "# of our buildings under attack"), 9.0f);
			f.Push(Mk(K_ATTACK, LEVEL_ALERT, 1, "Base under attack", "Our Refinery is under attack.", "# of our buildings under attack"), 9.5f);
			Column rest = col;
			rest.y += v.KillRows(kf, col, now, "H9Capture");
			v.Stack(f, rest, now, 1.0f);
			Live slots[LIVE_SLOTS];
			Live a;
			a.used = true;
			a.kind = K_BUILDING;
			a.permille = 450;
			a.until = 5.0f;
			Copy(a.text, sizeof(a.text), "Building the Barracks");
			PutLive(slots, 0, a, 9.0f);
			Live b = a;
			b.kind = K_ZONE;
			b.flags = LEVEL_WARN;
			b.permille = 630;
			Copy(b.text, sizeof(b.text), "Zone C -- Insurgents taking it");
			PutLive(slots, 1, b, 9.0f);
			v.LiveLines(slots, now, W / 2.0f, H / 2.0f + H * 8 / 100.0f);
			HudText ht;
			Copy(ht.name, sizeof(ht.name), "TextMessage3");
			Copy(ht.text, sizeof(ht.text), "SIEGE -- HOLD THE GATE\nA HUD text from another plugin");
			ht.x = -1.0f;
			ht.y = 0.16f;
			ht.r = 200, ht.g = 170, ht.b = 255;
			ht.hold = 10.0f;
			HudText slotsH[HUDTEXT_SLOTS];
			PutHudText(slotsH, ht, 5.0f);
			for (const HudText& t : slotsH)
				v.HudTextPanel(t, now);
			Status st;
			st.have = true;
			st.side = 1;
			st.flags = S_YOU_COMMAND;
			st.pool = 10915;
			st.zonesUs = 4, st.zonesThem = 3, st.zones = 9, st.nodesUs = 2, st.nodesThem = 1, st.nodes = 6;
			st.mutiny = 21;
			st.holdThem = 47;
			Copy(st.commander, sizeof(st.commander), "Enforcer 1");
			v.StatusPanel(st, ui.Si(22), H * 20 / 100, ui.Si(360));
		}
		else
		{
			Feed f;
			const char* titles[] = {"Match on", "Commander elected", "Barracks finished", "Zone lost", "Vehicle ready", "Mutiny vote", "Vehicle lost",
				"Orbital strike", "No respawns"};
			const int kinds[] = {K_MATCH, K_COMMAND, K_BUILDING, K_ZONE, K_FACTORY, K_VOTE, K_VEHICLE, K_LANCE, K_RESPAWN};
			const int flags[] = {LEVEL_INFO, LEVEL_INFO | F_GOOD, LEVEL_INFO | F_GOOD, LEVEL_WARN, LEVEL_INFO | F_GOOD, LEVEL_WARN, LEVEL_WARN, LEVEL_ALERT,
				LEVEL_ALERT};
			for (int i = 0; i < 9; i++)
				f.Push(Mk(kinds[i], flags[i], i % 3 == 1 ? 2 : 1, titles[i], "A line of what happened, as the history keeps it."), (float)i * 25.0f);
			v.History(f, MakeRect(col.x, col.y, col.w, MinI(v.HistoryHeight(8), col.Room())), 230.0f, 0, "st_notices closes", true);
		}
		char name[64];
		snprintf(name, sizeof(name), "/v2_%d_%dx%d.ppm", scene, W, H);
		if (!g.SavePpm((out + name).c_str()))
			return 1;
		printf("wrote %s%s\n", out.c_str(), name);
	}
	return 0;
}
