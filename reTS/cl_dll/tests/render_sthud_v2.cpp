// Strategy's in-fight clusters and the weapon bar in the UI v2 look (h9_sthud_v2.h), drawn by their own painter over a CPU stand-in for TriAPI
// (cmdui_raster.h): on foot, placing, prone and hurt with everything wanting the side, and the bar open. Each picture is a PPM.
//   cl /std:c++17 /EHsc /I.. render_sthud_v2.cpp ..\h9_cmdui.cpp && render_sthud_v2.exe <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_sthud_v2.h"
#include "../h9_stsum_v2.h"

#include <stdlib.h>
#include <string>

using namespace h9sthud;

static void Zone(h9st::Model& m, int i, int owner, int taker, int progress)
{
	h9st::Zone& z = m.zones[i];
	z.have = true, z.letter = (char)('A' + i - 1), z.owner = owner, z.taker = taker, z.progress = progress;
}

// the sprites are the engine's: w<type>.pgm (128 x 48, how bright) of the fonts folder where there is one, else a bar where the picture stands
static std::string s_folder;
static void Picture(void* ctx, int type, float cx, float cy, float w, float h, cmdui::Rgb c, int a)
{
	cmdui::Ui& ui = *(cmdui::Ui*)ctx;
	static unsigned char pix[64][128 * 48];
	static char have[64];
	if (type >= 0 && type < 64 && !have[type])
	{
		have[type] = 2;
		if (FILE* f = fopen((s_folder + "/w" + std::to_string(type) + ".pgm").c_str(), "rb"))
		{
			fseek(f, -128 * 48, SEEK_END);
			have[type] = fread(pix[type], 1, sizeof(pix[type]), f) == sizeof(pix[type]) ? 1 : 2;
			fclose(f);
		}
	}
	if (type < 0 || type >= 64 || have[type] != 1)
	{
		ui.Rect(cx - w * 0.3f, cy - h * 0.12f, w * 0.6f, h * 0.24f, c, a / 2);
		return;
	}
	const int W = (int)(w + 0.5f), H = (int)(h + 0.5f), x0 = (int)(cx - w / 2 + 0.5f), y0 = (int)(cy - h / 2 + 0.5f);
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
		{
			int sum = 0, n = 0;
			for (int v = y * 48 / H; v <= ((y + 1) * 48 - 1) / H; v++)
				for (int u = x * 128 / W; u <= ((x + 1) * 128 - 1) / W; u++)
					sum += pix[type][v * 128 + u], n++;
			ui.Rect((float)(x0 + x), (float)(y0 + y), 1, 1, c, sum / n * a / 255);
		}
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "render_sthud_v2 <fonts> <out folder> [backdrop.ppm|-] [W H]\n");
		return 2;
	}
	s_folder = argv[1];
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	static h9st::Model m;
	h9st::Clear(m);
	m.on = true, m.side = 1;
	snprintf(m.sideName[1], sizeof(m.sideName[1]), "Middle Sea Republic");
	snprintf(m.sideName[2], sizeof(m.sideName[2]), "Insurgents");
	snprintf(m.sideTag[1], sizeof(m.sideTag[1]), "MSR");
	snprintf(m.sideTag[2], sizeof(m.sideTag[2]), "INS");
	const int own[10] = {0, 1, 0, 1, 1, 2, 2, 0, 0, 2};
	for (int i = 1; i <= 9; i++)
		Zone(m, i, own[i], i == 3 ? 2 : 0, i == 3 ? 63 : 0);
	h9note::Status s;
	s.have = s.ext = true, s.side = 1, s.pool = 11565, s.cls = 2, s.income = 312, s.clock = 760, s.wave = 9, s.wavePeriod = 15;
	for (int shot = 0; shot < 4; shot++)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		HudPainter p(ui);
		Vitals v;
		v.hp = 100, v.armour = 60, v.cls = 2, v.side = 1, v.tag = "MSR", v.haveCredits = v.haveIncome = true, v.credits = 11565, v.income = 312;
		Weapon w;
		w.name = "MP5K", w.gun = true, w.clip = 30, w.clipMax = 30, w.reserve = 210, w.mode = "Full Auto", w.ammo = "9 x 19mm", w.attached = 5, w.active = 4;
		h9note::Status st = s;
		if (shot == 1)
			w.placing = "Sentry turret (100 cr)  Click: place  R: turn", w.placeOk = true;
		if (shot == 2)
		{
			v.hp = 18, v.armour = 0, v.stance = 2, w.clip = 3;
			st.waiting = 2, snprintf(st.waitNames, sizeof(st.waitNames), "Enforcer 6, Enforcer 1");
			st.holdThem = 95, st.flags = h9note::S_NO_BARRACKS, st.vote = 25;
		}
		p.DrawObjective(m, &st, "rustwater", true, 0.0f);
		p.DrawVitals(v);
		p.DrawWeapon(w);
		if (shot != 1)
		{
			Bar b;
			auto put = [&](int c, int type, const char* name, int clip, int reserve, int full, bool gun, bool held) {
				Bar::Cell& x = b.cell[c][b.n[c]++];
				x.type = type, x.name = name, x.clip = clip, x.reserve = reserve, x.full = full, x.gun = gun, x.held = held;
			};
			put(0, 48, "Construction kit", 1, -1, 0, false, false);
			put(0, 25, "Combat knife", 1, -1, 0, false, false);
			put(0, 0, "Kung fu", 1, -1, 0, false, false);
			Shield sh;
			sh.have = sh.on = true, sh.left = 74, sh.most = 100;
			ShieldCell(sh, 1000, b.cell[0][b.n[0]++]);
			put(1, 1, "Glock-18", 19, 57, 19, true, false);
			put(2, 7, "MP5K", 30, 210, 30, true, true);
			put(2, 23, "UMP", 8, 75, 25, true, false);
			put(3, 5, "M4A1", 0, 60, 30, true, false);
			b.selCol = std::string(argc > 6 ? argv[6] : "") == "shield" ? 0 : 2, b.selRow = b.selCol ? 1 : 3;
			if (shot == 3)
				p.DrawBar(b, Picture, &ui);
			else
				p.DrawCarried(b, Picture, &ui, shot == 0 ? 1 : 3); // cl_showequipment
		}
		static const char* const name[4] = {"sthud_foot", "sthud_placing", "sthud_hurt", "sthud_bar"};
		char size[32];
		snprintf(size, sizeof(size), "_%dx%d.ppm", W, H);
		g.SavePpm((std::string(argv[2]) + "/" + name[shot] + size).c_str());
	}
	// the match bar where three or four sides play: from the first side, from the third, one out of the match and one about to win, and the most
	// it must carry (16 zones, long names); a spectator, and one with no zones at all
	snprintf(m.sideTag[3], sizeof(m.sideTag[3]), "T3"), snprintf(m.sideTag[4], sizeof(m.sideTag[4]), "TEAM4");
	snprintf(m.sideName[3], sizeof(m.sideName[3]), "Third Team"), snprintf(m.sideName[4], sizeof(m.sideName[4]), "The Fourth");
	const int four[9] = {1, 1, 1, 2, 2, 0, 3, 3, 4};
	int failed = 0;
	for (int shot = 0; shot < 7; shot++)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		m.sides = shot == 0 ? 3 : 4, m.side = shot == 2 ? 3 : (shot == 5 ? 0 : 1);
		memset(m.zones, 0, sizeof(m.zones));
		const int zones = shot == 4 ? 16 : (shot == 6 ? 0 : 9);
		for (int i = 1; i <= zones; i++)
			Zone(m, i, shot == 4 ? 1 + (i - 1) / 4 : (four[i - 1] <= m.sides ? four[i - 1] : 0), i == 3 ? 2 : (i == 6 ? 3 : 0), i == 3 ? 55 : (i == 6 ? 30 : 0));
		if (shot == 4)
			snprintf(m.sideName[3], sizeof(m.sideName[3]), "Third Team of a Very Long Name"), snprintf(m.sideTag[4], sizeof(m.sideTag[4]), "WWWWWWW");
		h9note::Status st = s;
		h9note::Sides sd;
		sd.have = true;
		if (shot == 3)
			sd.out = 2, sd.holding = 4, st.holdThem = 80, st.flags = h9note::S_NO_CREDITS, st.wave = -1;
		HudPainter::More more;
		more.sides = &sd;
		HudPainter(ui).DrawObjective(m, &st, "rustwater", true, 0.0f, 18, true, nullptr, &more);
		const float width = more.width;
		const float free = W - 2 * ui.S(262);
		printf("match bar %d: %d sides, %d zones, %.0f of %.0f px\n", shot, m.sides, zones, width, free);
		if (width > free + 1)
			failed++, printf("FAILED: it runs into the radar\n");
		char name[64];
		snprintf(name, sizeof(name), "/matchbar_%d_%dx%d.ppm", shot, W, H);
		g.SavePpm((std::string(argv[2]) + name).c_str());
	}
	// a match won by tickets: level, the player's side bleeding, the last minute with respawns that cost tickets too, and four sides
	for (int shot = 0; shot < 4; shot++)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		m.sides = shot == 3 ? 4 : 2, m.side = 1;
		snprintf(m.sideName[3], sizeof(m.sideName[3]), "Third Team"), snprintf(m.sideTag[4], sizeof(m.sideTag[4]), "TEAM4");
		memset(m.zones, 0, sizeof(m.zones));
		for (int i = 1; i <= 9; i++)
			Zone(m, i, four[i - 1] <= m.sides ? four[i - 1] : (shot == 1 ? 2 : 0), 0, 0);
		h9note::Status st = s;
		h9note::Sides sd;
		sd.have = sd.score = true, sd.left = shot == 2 ? 47 : 1063;
		const int tk[4][4] = {{284, 291, 0, 0}, {142, 203, 0, 0}, {18, 64, 0, 0}, {284, 91, 160, 12}};
		for (int k = 1; k <= 4; k++)
			sd.tickets[k] = tk[shot][k - 1];
		sd.key = 5;
		sd.bleeds = shot == 1 ? 1 : (shot == 3 ? 10 : 0);
		if (shot == 2)
			st.flags = h9note::S_TICKETS, st.tickets = 412;
		HudPainter::More more;
		more.sides = &sd;
		HudPainter(ui).DrawObjective(m, &st, "rustwater", true, 0.2f, 18, true, nullptr, &more);
		printf("by tickets %d: %.0f of %.0f px\n", shot, more.width, W - 2 * ui.S(262));
		if (more.width > W - 2 * ui.S(262) + 1)
			failed++, printf("FAILED: it runs into the radar\n");
		char name[64];
		snprintf(name, sizeof(name), "/tickets_%d_%dx%d.ppm", shot, W, H);
		g.SavePpm((std::string(argv[2]) + name).c_str());
	}
	// the zone he stands in, in the cluster: contested, being taken, defended, with no wave's strip, with warnings under it, fading, four sides, and
	// beside the commander's FORCE WAVE button
	for (int shot = 0; shot < 9; shot++)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		m.sides = shot == 6 ? 4 : 2, m.side = 1;
		snprintf(m.sideName[3], sizeof(m.sideName[3]), "Third Team"), snprintf(m.sideTag[4], sizeof(m.sideTag[4]), "TEAM4");
		memset(m.zones, 0, sizeof(m.zones));
		const bool taking = shot == 1 || shot == 6;
		for (int i = 1; i <= 9; i++)
			Zone(m, i, four[i - 1] <= m.sides ? four[i - 1] : 0, i == 6 && taking ? m.sides : 0, 45);
		h9note::Status st = s;
		h9note::Live l;
		l.used = true, l.kind = 0, l.flags = taking ? 0 : h9note::LEVEL_WARN, l.permille = taking ? 450 : -1, l.start = 0, l.until = 10;
		static const char* const text[9] = {"ZONE A IS CONTESTED", "ZONE F -- INSURGENTS TAKING IT", "ZONE G IS DEFENDED: 3 LEFT", "ZONE A IS CONTESTED", "ZONE G: DESTROY 12 ENEMY BUILDINGS FIRST", "ZONE A IS CONTESTED",
			"ZONE F -- THE FOURTH TAKING IT", "ZONE G: TAKE A ZONE LINKED TO IT FIRST", "ZONE G: TAKE A ZONE LINKED TO IT FIRST"};
		snprintf(l.text, sizeof(l.text), "%s", text[shot]);
		st.wave = shot == 3 || shot == 8 ? -1 : 14, st.clock = 750;
		if (shot == 4 || shot == 5)
			st.holdThem = 95, st.flags = h9note::S_NO_CREDITS;
		const float now = shot == 5 ? 10.3f : 5.0f;
		HudPainter::More more;
		more.zone = &l;
		if (shot >= 7)
			more.freeHalf = ui.S(170), more.freeFrom = ui.S(18 + 58 + 10 + 64 + 8);
		float end = 0;
		HudPainter p(ui);
		const float with = p.DrawObjective(m, &st, "rustwater", true, now, 18, true, &end, &more);
		if (shot >= 7) // where the button stands
			cmdui::Kit(ui).Slab(W / 2.0f + ui.S(178), end, ui.S(330), ui.S(64), 8, cmdui::BG, 236, &cmdui::EDGE, 255), ui.Text(W / 2.0f + ui.S(246), end + ui.S(20), "FORCE WAVE", cmdui::F_DISPLAY, 14, cmdui::TEXT);
		char name[64];
		snprintf(name, sizeof(name), "/zone_%d_%dx%d.ppm", shot, W, H);
		g.SavePpm((std::string(argv[2]) + name).c_str());
		if (shot != 5)
			continue;
		// it slides away: what is under it moves a little at a time
		float last = with;
		for (float t = 10.0f; t <= 10.7f; t += 1.0f / 60)
		{
			const float at = p.DrawObjective(m, &st, "rustwater", true, t, 18, true, nullptr, &more);
			if (t > 10.0f && fabsf(at - last) > ui.S(5))
				failed++, printf("FAILED: the strips jump %.1f px at %.2f\n", at - last, t);
			last = at;
		}
	}
	// the summary: won, lost, a draw for a spectator, four sides
	for (int shot = 0; shot < 4; shot++)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		m.sides = shot == 3 ? 4 : 2, m.side = 1;
		h9stsum::Summary s;
		s.have = s.score = true, s.at = 0, s.hold = 15, s.secs = 1629, s.sides = m.sides;
		s.winner = shot == 2 ? 0 : (shot == 1 ? 2 : 1), s.own = shot == 2 ? 0 : 1;
		snprintf(s.why, sizeof(s.why), "%s", shot == 1 ? "the other side's base is destroyed (tickets 142 to 88)" : "the other side ran out of tickets (142 to 0)");
		s.me.kills = 7, s.me.deaths = 1, s.me.zones = 3, s.place = shot == 2 ? 0 : 2, s.of = 24;
		for (int k = 1; k <= s.sides; k++)
		{
			s.side[k].tickets = 142 / k, s.side[k].zones = 7 - k, s.side[k].kills = 60 + k, s.side[k].buildings = 3 * k, s.side[k].vehicles = 5;
			s.n[k] = 3;
			for (int i = 0; i < 3; i++)
			{
				h9stsum::Man& b = s.best[k][i];
				b.kills = 12 - i, b.deaths = 3 + i, b.zones = 2, b.me = k == 1 && i == 1 && shot != 2;
				snprintf(b.name, sizeof(b.name), "%s", i == 2 ? "A Very Long Player Name Of 31 ch" : (i ? "Aiden" : "Enforcer 12"));
			}
		}
		h9stsum::Painter(ui).Draw(s, m, 4.0f, ui.S(90));
		char name[64];
		snprintf(name, sizeof(name), "/summary_%d_%dx%d.ppm", shot, W, H);
		g.SavePpm((std::string(argv[2]) + name).c_str());
	}
	return failed ? 1 : 0;
}
