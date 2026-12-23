// Draws the Strategy notices (h9_stnote_draw.h) for a few situations into lists of drawing operations (one JSON file each), which
// tools\render_arpinv.py turns into PNGs (or a renderer that lays them over a picture of the game: each file names the picture it was laid out
// for in "bg", and the rects the column kept clear of in "avoid"):
//   cl /std:c++17 /EHsc /I.. render_stnote.cpp && render_stnote.exe <output folder>
// The toasts of each priority, a stack with a merged note and the "more" toast, the slide and the fade, the history (st_notices), the
// Strategy window's NOTICES with the window drawn by its own painter (h9_sttab_ui.h), the commander's top-down view, and the same at
// 2560x1440, 1280x720 and 800x600. ARP_GFXWAD names valve\gfx.wad for the game's HUD font (creditsfont); without it 8 x 12.
#include "../h9_stnote_draw.h"
#include "../h9_sttab_ui.h"
#include "../h9_commander_calc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

static int g_fontW[256];
static int g_fontH = 0;
static bool LoadGameFont()
{
	const char* env = getenv("ARP_GFXWAD");
	FILE* f = env ? fopen(env, "rb") : nullptr;
	if (!f)
		return false;
	std::vector<unsigned char> b;
	unsigned char buf[8192];
	size_t got;
	while ((got = fread(buf, 1, sizeof(buf), f)) > 0)
		b.insert(b.end(), buf, buf + got);
	fclose(f);
	auto i32 = [&](size_t o) { return (int)((unsigned)b[o] | ((unsigned)b[o + 1] << 8) | ((unsigned)b[o + 2] << 16) | ((unsigned)b[o + 3] << 24)); };
	if (b.size() < 12 || memcmp(b.data(), "WAD3", 4) != 0)
		return false;
	const int n = i32(4), table = i32(8);
	for (int k = 0; k < n && table + (size_t)(k + 1) * 32 <= b.size(); k++)
	{
		const size_t e = table + (size_t)k * 32;
		char name[17] = {0};
		memcpy(name, &b[e + 16], 16);
		if (strcmp(name, "CREDITSFONT") != 0)
			continue;
		const size_t at = (size_t)i32(e);
		if (at + 16 + 256 * 4 > b.size())
			continue;
		g_fontH = i32(at + 12);
		for (int c = 0; c < 256; c++)
			g_fontW[c] = (int)(short)(b[at + 16 + c * 4 + 2] | (b[at + 16 + c * 4 + 3] << 8));
		return g_fontH > 0;
	}
	return false;
}
static int CharW(unsigned char c)
{
	return g_fontH > 0 ? g_fontW[c == 0xA2 ? 'c' : c] : 8;
}
static int Measure(const char* s)
{
	int n = 0;
	for (const char* p = s; *p && *p != '\n'; p++)
		n += CharW((unsigned char)*p);
	return n;
}

// One recorder for both canvases: the notices' (with alpha: the HUD font is added, so its fade is its colour going dark) and the Strategy
// window's.
struct Recorder : h9note::Canvas, arpctx::CtxCanvas
{
	int w, h;
	std::string out;
	Recorder(int W, int H) : w(W), h(H) {}
	void Fill(int x, int y, int fw, int fh, int r, int g, int b, int a) override
	{
		if (a <= 0 || fw <= 0 || fh <= 0)
			return;
		char b2[96];
		snprintf(b2, sizeof(b2), "[\"f\",%d,%d,%d,%d,%d,%d,%d,%d],\n", x, y, fw, fh, r, g, b, a);
		out += b2;
	}
	void Glyphs(int x, int y, int maxX, const char* s, int r, int g, int b)
	{
		int cx = x;
		for (const char* p = s; *p && *p != '\n'; p++)
		{
			const int cw = CharW((unsigned char)*p);
			if (cx + cw > maxX)
				break;
			const unsigned char c = (unsigned char)*p;
			if (c != ' ')
			{
				char b2[64];
				if (c >= 0x80)
					snprintf(b2, sizeof(b2), "[\"t\",%d,%d,\"\\u00%02x\",%d,%d,%d],\n", cx, y, c, r, g, b);
				else if (c == '"' || c == '\\')
					snprintf(b2, sizeof(b2), "[\"t\",%d,%d,\"\\%c\",%d,%d,%d],\n", cx, y, c, r, g, b);
				else
					snprintf(b2, sizeof(b2), "[\"t\",%d,%d,\"%c\",%d,%d,%d],\n", cx, y, c, r, g, b);
				out += b2;
			}
			cx += cw;
		}
	}
	void Text(int x, int y, int maxX, const char* s, int r, int g, int b, int a) override
	{
		if (a <= 0)
			return;
		Glyphs(x, y, maxX, s, r * a / 255, g * a / 255, b * a / 255);
	}
	void Text(int x, int y, int maxX, const char* s, int r, int g, int b) override { Glyphs(x, y, maxX, s, r, g, b); }
	int TextW(const char* s) override { return Measure(s); }
	int CharH() override { return g_fontH > 0 ? g_fontH : 12; }
	int Width() override { return w; }
	int Height() override { return h; }
};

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

static std::string g_dir;

static void Save(const char* name, Recorder& r, const char* bg, const Scene& sc, const Column& col)
{
	std::string path = g_dir + "/" + name + ".json";
	FILE* f = fopen(path.c_str(), "w");
	if (!f)
	{
		printf("cannot write %s\n", path.c_str());
		exit(1);
	}
	fprintf(f, "{\"w\":%d,\"h\":%d,\"bg\":\"%s\",\"col\":[%d,%d,%d,%d],\"avoid\":[", r.w, r.h, bg, col.x, col.y, col.w, col.bottom - col.y);
	for (int i = 0; i < sc.nAvoid; i++)
		fprintf(f, "%s[%d,%d,%d,%d]", i ? "," : "", sc.avoid[i].x, sc.avoid[i].y, sc.avoid[i].w, sc.avoid[i].h);
	std::string ops = r.out;
	if (!ops.empty())
		ops.resize(ops.size() - 2); // the last ",\n"
	fprintf(f, "],\"ops\":[\n%s\n]}\n", ops.c_str());
	fclose(f);
	printf("wrote %s\n", path.c_str());
}

// The on-foot screen of the game pictures (live\shots\10): the radar where PlaceRadar puts it, the kill feed left of it, the team chat window
// at the left, and (on the picture) the waiting list under the radar, which the column keeps clear of.
static Scene Foot(int W, int H, bool waitPanel)
{
	Scene sc;
	const int d = H * 22 / 100;
	const Rect radar = MakeRect(W - 10 - d, 10, d + 1, d + 1);
	OnFoot(sc, W, H, &radar, radar.x - 12);
	const int safeBottom = H - (60 + 7 * (g_fontH > 12 ? g_fontH : 12) + 10);
	sc.top = H * 15 / 1000 > 8 ? H * 15 / 1000 : 8;
	sc.bottom = sc.bottom < safeBottom ? sc.bottom : safeBottom;
	// the picture is 1280x720: its panels scaled to this screen
	auto S = [&](int x, int y, int w, int h) { return MakeRect(x * W / 1280, y * H / 720, w * W / 1280, h * H / 720); };
	if (waitPanel)
		sc.Avoid(S(1002, 107, 255, 72));  // WAITING FOR A WAVE (tsm.wait)
	sc.Avoid(S(536, 10, 208, 66));        // the match banner (H9 VGUI notices)
	sc.Avoid(S(544, 80, 192, 42));        // the wave countdown
	sc.Avoid(S(16, 257, 332, 219));       // the team chat window
	return sc;
}

static Scene Commander(int W, int H)
{
	Scene sc;
	const h9cmd::Layout l = h9cmd::Lay(W, H);
	TopDown(sc, W, H, MakeRect(l.top.x, l.top.y, l.top.w, l.top.h), MakeRect(l.miniBox.x, l.miniBox.y, l.miniBox.w, l.miniBox.h),
		MakeRect(l.bar.x, l.bar.y, l.bar.w, l.bar.h), MakeRect(l.info.x, l.info.y, l.info.w, l.info.h));
	sc.Avoid(W / 2, 0, W / 2, FEED_LINES * FEED_LINE + 6);
	return sc;
}

static void Priorities(Feed& f)
{
	f.Push(Mk(K_RESEARCH, LEVEL_INFO | F_GOOD, 1, "Research done", "Composite Armour: our vehicles take a quarter less damage."), 0.0f);
	f.Push(Mk(K_ZONE, LEVEL_WARN, 2, "Zone being taken", "Insurgents are taking zone C (Cooling Towers)."), 0.4f);
	f.Push(Mk(K_ATTACK, LEVEL_ALERT, 1, "Base under attack", "Our Vehicle Factory is under attack.", "# of our buildings under attack"), 0.8f);
}

static void Burst(Feed& f)
{
	f.Push(Mk(K_ZONE, LEVEL_INFO | F_GOOD, 1, "Zone captured", "We took zone E (Furnace Nine): we hold 4 of 9."), 0.0f);
	f.Push(Mk(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our Buggy was destroyed.", "# of our vehicles destroyed"), 0.6f);
	f.Push(Mk(K_SQUAD, LEVEL_INFO, 1, "Squad ready", "A squad of 4 soldiers is ready at the Barracks."), 0.7f);
	f.Push(Mk(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our Tank was destroyed by Insurgent 8.", "# of our vehicles destroyed"), 1.0f);
	f.Push(Mk(K_NODE, LEVEL_INFO, 2, "Node lost", "Insurgents took the node at zone G."), 1.1f);
	f.Push(Mk(K_CREDITS, LEVEL_INFO, 1, "Refund", "The factory fell: 600 credits are back in the pool."), 1.15f);
	f.Push(Mk(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our APC was destroyed.", "# of our vehicles destroyed"), 1.4f);
}

static void Many(Feed& f)
{
	float t = 0.0f;
	f.Push(Mk(K_MATCH, LEVEL_INFO, 0, "Match on", "The match is on: hold the wasteland."), t);
	f.Push(Mk(K_COMMAND, LEVEL_INFO, 1, "Commander", "Enforcer 1 commands our side (5 votes)."), t += 25.0f);
	f.Push(Mk(K_BUILDING, LEVEL_INFO | F_GOOD, 1, "Barracks finished", "4 soldiers guard the new Barracks."), t += 40.0f);
	f.Push(Mk(K_ZONE, LEVEL_WARN, 2, "Zone lost", "We lost zone D (Pumpworks) to the Insurgents."), t += 30.0f);
	f.Push(Mk(K_FACTORY, LEVEL_INFO | F_GOOD, 1, "Vehicle ready", "A Tank rolled out of the factory."), t += 22.0f);
	f.Push(Mk(K_VOTE, LEVEL_WARN, 1, "Mutiny vote", "Enforcer 4 starts a mutiny: vote Enforcer 1 out? (.vote)"), t += 14.0f);
	f.Push(Mk(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our Buggy was destroyed.", "# of our vehicles destroyed"), t += 20.0f);
	f.Push(Mk(K_VEHICLE, LEVEL_WARN, 1, "Vehicle lost", "Our APC was destroyed.", "# of our vehicles destroyed"), t += 3.0f);
	f.Push(Mk(K_LANCE, LEVEL_ALERT, 2, "Orbital strike", "ENEMY ORBITAL STRIKE INBOUND: get out of the red ring (6 s)."), t += 18.0f);
	f.Push(Mk(K_RESPAWN, LEVEL_ALERT, 1, "No respawns", "Our last barracks fell: nobody respawns until one is built."), t += 9.0f);
	f.Push(Mk(K_MEDIC, LEVEL_INFO | F_GOOD | F_PERSONAL, 0, "Healed", "Healed Enforcer 6 +40 HP   Medpack 3/4"), t += 6.0f);
}

static void Draw(const char* name, int W, int H, const char* bg, const Scene& sc, void (*fill)(Feed&), float now, bool history = false)
{
	Recorder r(W, H);
	const Metrics m = MetricsFor(W, H, static_cast<h9note::Canvas&>(r).CharH(), 1.0f);
	Feed f;
	f.maxShown = 4;
	fill(f);
	const Column col = Place(sc, m);
	Painter p(r, m);
	if (history)
	{
		p.History(f, MakeRect(col.x, col.y, col.w, MinI(HistoryHeight(m, 8), col.Room())), now, 0, "st_notices closes", true);
	}
	else
	{
		p.Stack(f, col, now, 1.0f);
	}
	Save(name, r, bg, sc, col);
}

// The Strategy window as st_menu sends it on the Research tab, with the notices' button on its line and their history over its body.
static void Tablet(const char* name, int W, int H, const char* bg, bool open)
{
	Recorder r(W, H);
	sttab::g_textW = Measure;
	sttab::Model md;
	md.open = true;
	md.flags = sttab::W_COMMANDER;
	snprintf(md.title, sizeof(md.title), "Strategy // MSR");
	snprintf(md.sub, sizeof(md.sub), "Commander");
	const char* tabs[] = {"Map", "Loadout", "Spawn", "Team", "Build", "Vehicles", "Research", "Units", "Raze"};
	md.numTabs = 9;
	for (int i = 0; i < 9; i++)
	{
		snprintf(md.tabs[i].name, sizeof(md.tabs[i].name), "%s", tabs[i]);
		md.tabs[i].flags = sttab::T_ON | (i == 0 ? sttab::T_MAP : 0) | (i >= 4 ? sttab::T_CMDR : 0);
	}
	md.active = 6;
	md.numChips = 3;
	const char* chips[3][2] = {{"CREDITS", "10915"}, {"ZONES", "2 of 9"}, {"LIVE", "3:12"}};
	for (int i = 0; i < 3; i++)
	{
		snprintf(md.chips[i].label, sizeof(md.chips[i].label), "%s", chips[i][0]);
		snprintf(md.chips[i].value, sizeof(md.chips[i].value), "%s", chips[i][1]);
		md.chips[i].tone = i == 0 ? sttab::TONE_GOOD : sttab::TONE_PLAIN;
	}
	const char* rows[] = {"Composite Armour", "Field Medicine", "Orbital Lance", "Heavy Chassis", "Rapid Training"};
	md.numRows = 5;
	for (int i = 0; i < 5; i++)
	{
		md.rows[i].flags = sttab::F_ON;
		md.rows[i].key = i + 1;
		md.rows[i].progress = i == 0 ? 200 : -1;
		snprintf(md.rows[i].label, sizeof(md.rows[i].label), "%s", rows[i]);
		snprintf(md.rows[i].note, sizeof(md.rows[i].note), "%d cr", 400 + 150 * i);
	}
	sttab::Ui ui;
	ui.Reset();
	const int top = H * 15 / 1000 > 8 ? H * 15 / 1000 : 8;
	const arpctx::IRect safe(0, top, W, H - (60 + 7 * (g_fontH > 12 ? g_fontH : 12) + 10) - top);
	sttab::Painter tp(r, md, ui, 10.0f, safe, 1.0f);
	tp.DrawAll();

	const Metrics m = MetricsFor(W, H, static_cast<h9note::Canvas&>(r).CharH(), 1.0f);
	Feed f;
	Many(f);
	const float now = 260.0f;
	// toasts that came while the window is up stand in the strip at its right, if there is one
	f.Push(Mk(K_ZONE, LEVEL_WARN, 2, "Zone being taken", "Insurgents are taking zone C (Cooling Towers)."), now - 1.5f);
	f.Push(Mk(K_ATTACK, LEVEL_ALERT, 1, "Base under attack", "Our Refinery at zone B is under attack."), now - 1.0f);
	if (open)
		f.unseen = 0;
	Painter p(r, m);
	const arpctx::IRect& a = tp.L.list;
	const arpctx::IRect& b = tp.L.detail;
	const Rect body = MakeRect(a.x, a.y, b.R() - a.x, (a.B() > b.B() ? a.B() : b.B()) - a.y);
	int first = 0;
	p.Tablet(f, body, MakeRect(tp.L.line.x, tp.L.line.y, tp.L.line.w, tp.L.line.h), open, first, now);
	Scene sc = Foot(W, H, true);
	sc.Avoid(tp.L.panel.x - 4, tp.L.panel.y - 4, tp.L.panel.w + 8, tp.L.panel.h + 8);
	const Column col = Place(sc, m);
	p.Stack(f, col, now, 1.0f);
	Save(name, r, bg, sc, col);
}

// One moment of the animation: the newest sliding in, an older one fading, an alert's flash.
static void Motion(Feed& f)
{
	f.Push(Mk(K_TRUCK, LEVEL_INFO, 1, "Truck deployed", "The command truck is deployed: the build area and its income are back."), 0.0f);
	f.Push(Mk(K_NODE, LEVEL_INFO | F_GOOD, 1, "Refinery income", "+120 credits from 3 refineries."), 1.0f);
	f.Push(Mk(K_LANCE, LEVEL_ALERT, 2, "Orbital strike", "ENEMY ORBITAL STRIKE INBOUND: get out of the red ring (6 s)."), 5.2f);
}

// The status panel at the left (what ts_strategy printed there) and two live lines under the crosshair, with the toasts at the right.
static void StatusScene(const char* name, int W, int H, const char* bg)
{
	Recorder r(W, H);
	const Metrics m = MetricsFor(W, H, static_cast<h9note::Canvas&>(r).CharH(), 1.0f);
	Painter p(r, m);
	Status st;
	st.have = true;
	st.side = 1;
	st.flags = S_YOU_COMMAND;
	st.pool = 10915;
	st.zonesUs = 4;
	st.zonesThem = 3;
	st.zones = 9;
	st.nodesUs = 2;
	st.nodesThem = 1;
	st.nodes = 6;
	st.mutiny = 21;
	st.holdThem = 47;
	Copy(st.commander, sizeof(st.commander), "Enforcer 1");
	p.StatusPanel(st, 10, H * 20 / 100, ClampI((int)(300.0f * m.s + 0.5f), 200, MaxI(200, W * 30 / 100)), 5.0f);
	Live slots[LIVE_SLOTS];
	Live a;
	a.used = true;
	a.kind = K_BUILDING;
	a.permille = 450;
	a.until = 5.0f;
	Copy(a.text, sizeof(a.text), "Building the Barracks");
	PutLive(slots, 0, a, 1.0f);
	Live b = a;
	b.kind = K_ZONE;
	b.flags = LEVEL_WARN;
	b.permille = 630;
	Copy(b.text, sizeof(b.text), "Taking zone C (Cooling Towers)");
	PutLive(slots, 1, b, 1.0f);
	p.LiveLines(slots, 5.0f, W / 2, H / 2 + H * 7 / 100);
	Feed f;
	Priorities(f);
	const Scene sc = Foot(W, H, true);
	const Column col = Place(sc, m);
	p.Stack(f, col, 3.0f, 1.0f);
	Save(name, r, bg, sc, col);
}

// The kill feed in the column under the radar, the notices under it, and a routed HUD text (the match mode's banner) as an H9 panel.
static void KillScene(const char* name, int W, int H, const char* bg)
{
	Recorder r(W, H);
	const Metrics m = MetricsFor(W, H, static_cast<h9note::Canvas&>(r).CharH(), 1.0f);
	Painter p(r, m);
	KillFeed kf;
	kf.Add("Enforcer 4", 1, "Insurgent 8", 2, "Tank Cannon", KF_VEHICLE, 1.0f, 6.0f);
	kf.Add("Enforcer 4", 1, "Insurgent 2", 2, "Tank Cannon", KF_VEHICLE, 1.6f, 6.0f);
	kf.Add("Insurgent 5", 2, "Enforcer 6", 1, "M4A1", KF_HEADSHOT, 2.2f, 6.0f);
	kf.Add("Enforcer 1", 1, "Enforcer 2", 1, "team kill", KF_TEAMKILL, 2.6f, 6.0f);
	HudText h;
	Copy(h.name, sizeof(h.name), "TextMessage3");
	Copy(h.text, sizeof(h.text), "MATCH -- STRATEGY\nMSR  --  INS");
	h.x = -1.0f;
	h.y = 0.05f;
	h.r = 200;
	h.g = 170;
	h.b = 255;
	h.hold = 10.0f;
	HudText slots[HUDTEXT_SLOTS];
	PutHudText(slots, h, 0.0f);
	for (const HudText& t : slots)
		p.HudTextPanel(t, 3.0f);
	Feed f;
	Priorities(f);
	Note n;
	RouteLine("[TSM] Next wave in 10 seconds.", false, n);
	f.Push(n, 2.9f);
	Scene sc = Foot(W, H, false);
	const Column col = Place(sc, m);
	Column rest = col;
	rest.y += p.KillRows(kf, col, 3.0f);
	p.Stack(f, rest, 3.0f, 1.0f);
	Save(name, r, bg, sc, col);
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		printf("render_stnote <output folder>\n");
		return 1;
	}
	g_dir = argv[1];
	if (!LoadGameFont())
		printf("(no ARP_GFXWAD: the text is 8 x 12)\n");
	const char* foot = "bg_foot";
	Draw("01_priorities_1920x1080", 1920, 1080, foot, Foot(1920, 1080, true), Priorities, 3.0f);
	Draw("02_alert_flash_1920x1080", 1920, 1080, foot, Foot(1920, 1080, true), Priorities, 1.0f);
	Draw("03_stack_merged_more_1920x1080", 1920, 1080, foot, Foot(1920, 1080, true), Burst, 2.0f);
	Draw("04_slide_and_fade_1920x1080", 1920, 1080, foot, Foot(1920, 1080, false), Motion, 5.31f);
	Draw("05_history_st_notices_1920x1080", 1920, 1080, foot, Foot(1920, 1080, true), Many, 260.0f, true);
	Tablet("06_strategy_window_notices_1920x1080", 1920, 1080, foot, true);
	Tablet("07_strategy_window_button_1920x1080", 1920, 1080, foot, false);
	Draw("08_topdown_1920x1080", 1920, 1080, "bg_topdown", Commander(1920, 1080), Burst, 2.0f);
	Draw("09_priorities_2560x1440", 2560, 1440, foot, Foot(2560, 1440, true), Burst, 2.0f);
	Draw("10_priorities_1280x720", 1280, 720, foot, Foot(1280, 720, true), Burst, 2.0f);
	Draw("11_priorities_800x600", 800, 600, foot, Foot(800, 600, true), Burst, 2.0f);
	Draw("12_topdown_1280x720", 1280, 720, "bg_topdown", Commander(1280, 720), Priorities, 3.0f);
	Tablet("13_strategy_window_notices_1280x720", 1280, 720, foot, true);
	StatusScene("14_status_and_live_1920x1080", 1920, 1080, foot);
	StatusScene("15_status_and_live_800x600", 800, 600, foot);
	KillScene("16_killfeed_router_1920x1080", 1920, 1080, foot);
	KillScene("17_killfeed_router_1280x720", 1280, 720, foot);
	return 0;
}
