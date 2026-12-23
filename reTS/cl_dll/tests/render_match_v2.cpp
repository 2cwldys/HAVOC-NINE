// The match modes' bar, wave strip and marks in the UI v2 look (h9_matchhud_v2.h), drawn by their own painter over a CPU stand-in for TriAPI
// (cmdui_raster.h) with the very texts ts_matchmode and the mode plugins send, one picture a mode; and first the rule of who gets the look and the
// reading of the bar, checked: a wrong one ends it with 1.
//   cl /std:c++17 /EHsc /I.. render_match_v2.cpp ..\h9_cmdui.cpp && render_match_v2.exe <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_matchhud_v2.h"
#include "../h9_matchtext_v2.h"

#include <stdlib.h>
#include <string>
#include <vector>

using namespace h9match;

static int s_bad;
#define CHECK(c) ((c) ? (void)0 : (void)(s_bad++, printf("WRONG line %d: %s\n", __LINE__, #c)))
#define SAME(a, b) (0 == strcmp((a), (b)) ? (void)0 : (void)(s_bad++, printf("WRONG line %d: %s is \"%s\", not \"%s\"\n", __LINE__, #a, (a), (b))))

static void CheckRule()
{
	static const struct { const char* map; int said; bool on; } k[] = {
		// the match modes' maps
		{"maps/h9_up_lift.bsp", -1, true}, {"maps/h9_as_neuropolis.bsp", -1, true}, {"maps/h9_siege_meridian.bsp", -1, true}, {"maps/h9_ctf_drainage.bsp", -1, true},
		{"maps/h9_te_bullet.bsp", -1, true}, {"maps/h9_mw_asteroid.bsp", -1, true}, {"maps/h9_ws_wasteland.bsp", -1, true}, {"maps/tsm_yard.bsp", -1, true},
		{"maps/h9_up_lift.bsp", 1, true}, {"maps/ts_lobby.bsp", 1, true}, // the server plays the match mode there
		// TS's own team deathmatch on its own maps, whatever is said
		{"maps/h9_tdm_x.bsp", -1, true}, {"maps/h9_tdm_x.bsp", 0, true}, {"maps/H9_TDM_X.bsp", 0, true},
		// deathmatch, with mp_teamplay or without, and Capture the Briefcase: never
		{"maps/ts_lobby.bsp", -1, false}, {"maps/ts_lobby.bsp", 0, false}, {"maps/ctb_deadheat.bsp", -1, false}, {"maps/ctb_deadheat.bsp", 0, false}, {"maps/h9_dm_x.bsp", -1, false},
		{"maps/h9_dm_x.bsp", 0, false}, {"maps/h9_ctb_x.bsp", -1, false}, {"maps/h9_ctb_x.bsp", 0, false}, {"maps/h9_up_lift.bsp", 0, false},
		// those with a look of their own
		{"maps/h9_st_rustwater.bsp", 1, false}, {"maps/tsrp_neuropolis.bsp", 1, false}, {"maps/h9_tsrp_apollo.bsp", 1, false}, {"maps/rp_x.bsp", -1, false}, {"maps/adv_space.bsp", 1, false},
		{"", 1, false}, {nullptr, 1, false}};
	for (const auto& e : k)
		if (Look(e.map, e.said) != e.on)
			s_bad++, printf("WRONG rule: %s said %d\n", e.map ? e.map : "(none)", e.said);
}

static void CheckReading()
{
	char q[64];
	Where("maps/h9_up_lift.bsp", q, sizeof(q)), SAME(q, "UPLINK  /  LIFT");
	Where("maps/tsm_old_yard.bsp", q, sizeof(q)), SAME(q, "TSM OLD YARD");
	ShortName("Middle Sea Republic", q, sizeof(q)), SAME(q, "MSR");
	ShortName("Insurgents", q, sizeof(q)), SAME(q, "INS");
	ShortName("the Middle Sea Republic", q, sizeof(q)), SAME(q, "MSR");
	ShortName("the Insurrectionists", q, sizeof(q)), SAME(q, "INS");
	ShortName("Thedes", q, sizeof(q)), SAME(q, "THE");
	Bar b = ReadBar("ROUND 2 -- {t}\nMSR 1  --  0 INS", 184);
	SAME(b.head, "ROUND 2"), CHECK(b.clock == 184), CHECK(b.sided), SAME(b.tag[0], "MSR"), SAME(b.count[0], "1"), SAME(b.tag[1], "INS"), SAME(b.count[1], "0"), CHECK(!b.say[0] && !b.other[0]);
	b = ReadBar("ROUND 1 -- {t} -- ZONES 3 - 2\nMSR 0  --  0 INS", 90);
	CHECK(b.figs == 1), SAME(b.fig[0].name, "ZONES"), CHECK(b.fig[0].v[0] == 3 && b.fig[0].v[1] == 2);
	b = ReadBar("MATCH -- {t} -- POINTS 3 - 2  REINFORCEMENTS 40 - 38\nMSR  --  INS", 600);
	CHECK(b.figs == 2), SAME(b.fig[1].name, "REINFORCEMENTS"), CHECK(b.fig[1].v[1] == 38), CHECK(b.sided), SAME(b.tag[1], "INS"), SAME(b.count[1], "");
	b = ReadBar("ROUND 1 -- {t} -- CAPTURES 1 - 0  (FIRST TO 3) -- SUDDEN DEATH\nMSR 0  --  0 INS", 44);
	SAME(b.fig[0].name, "CAPTURES"), SAME(b.foot, "FIRST TO 3"), SAME(b.say, "SUDDEN DEATH");
	b = ReadBar("WAVE 7\nSURVIVORS  --  INFECTED", -1);
	SAME(b.say, "WAVE 7"), CHECK(b.sided), CHECK(!b.head[0]);
	b = ReadBar("WAVE 5 CLEARED -- NEXT WAVE IN {s}\nSURVIVORS  --  INFECTED", 12);
	SAME(b.head, "WAVE 5 CLEARED"), SAME(b.say, "NEXT WAVE IN 12");
	b = ReadBar("ROUND 2 -- STARTING IN {s}\nMSR 1  --  0 INS", 5);
	SAME(b.say, "STARTING IN 5"), SAME(b.head, "ROUND 2");
	b = ReadBar("ROUND 2 WON BY MSR\nMSR 2  --  0 INS -- FIRST TO 5", -1);
	SAME(b.say, "ROUND 2 WON BY MSR"), SAME(b.foot, "FIRST TO 5"), SAME(b.count[0], "2");
	b = ReadBar("ROUND 3 DRAWN\nMSR 2  --  0 INS -- FIRST TO 5", -1);
	SAME(b.say, "ROUND 3 DRAWN");
	b = ReadBar("MSR WINS\nPOINTS 5 - 0  REINFORCEMENTS 12 - 0", -1);
	SAME(b.say, "MSR WINS"), CHECK(b.figs == 2 && !b.sided);
	Tags t;
	Bar live = ReadBar("MATCH -- {t}\nMSR  --  INS", 9);
	t.Learn(live), t.Learn(b);
	CHECK(b.sided), SAME(b.tag[0], "MSR");
	b = ReadBar("MATCH OVER -- INS WINS\nMSR 2  --  3 INS", -1);
	SAME(b.head, "MATCH OVER"), SAME(b.say, "INS WINS"), SAME(b.count[1], "3");
	b = ReadBar("WARMUP -- PLAYERS HELD\nTYPE .ready -- MSR 1/2 -- INS 0/2", -1);
	SAME(b.head, "WARMUP"), SAME(b.say, "PLAYERS HELD"), SAME(b.foot, "TYPE .ready"), SAME(b.count[0], "1/2"), SAME(b.tag[1], "INS"), SAME(b.count[1], "0/2");
	b = ReadBar("WARMUP -- PLAYERS HELD\nWaiting for a player on INS", -1);
	SAME(b.other, "Waiting for a player on INS"), CHECK(!b.sided);
	b = ReadBar("MATCH MODE IDLE\nWaiting for players on two teams", -1);
	SAME(b.say, "MATCH MODE IDLE"), SAME(b.other, "Waiting for players on two teams");
	b = ReadBar("RUN OVER\nTYPE .ready FOR ANOTHER", -1);
	SAME(b.say, "RUN OVER"), SAME(b.foot, "TYPE .ready FOR ANOTHER");
	b = ReadBar("SOMETHING NEW\nthat nobody knows -- of", -1); // a text it does not know stays whole
	SAME(b.say, "SOMETHING NEW");
	CHECK(strstr(b.other, "nobody knows") || strstr(b.tag[0], "nobody knows"));
	b = ReadBar("", -1), b = ReadBar(nullptr, -1), CHECK(!b.say[0]);
	Wave w;
	CHECK(ReadWave("NEXT WAVE IN 12s -- 2 lives left", w)), SAME(w.lead, "NEXT WAVE"), CHECK(w.secs == 12), SAME(w.rest, "2 lives left");
	CHECK(ReadWave("WAVE IN 9s -- REINFORCE IN 5s", w)), SAME(w.lead, "WAVE"), SAME(w.rest, "REINFORCE IN 5s");
	CHECK(ReadWave("RESPAWN WAVE IN 3s", w)), CHECK(!w.rest[0]);
	CHECK(!ReadWave("ANYTHING ELSE", w)), CHECK(!ReadWave(nullptr, w));
}

struct Shot
{
	const char *name, *bar;
	int clock;
	int r, g, b;
	const char* wave;
	std::vector<Mark> marks;
};
static Mark M(const char* label, int owner, int state = 0, int side = 0, int pct = 0)
{
	Mark m;
	snprintf(m.label, sizeof(m.label), "%s", label);
	m.owner = owner, m.state = state, m.side = side, m.pct = pct;
	return m;
}

int main(int argc, char** argv)
{
	CheckRule();
	CheckReading();
	printf(s_bad ? "%d checks WRONG\n" : "rule and reading right\n", s_bad);
	if (argc < 3)
		return s_bad ? 1 : 0;
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	const std::vector<Mark> five = {M("1", 1), M("2", 1), M("3", 0, 1, 2, 63), M("4", 2, 2, 1, 40), M("5", 2)}, points = {M("A", 1), M("B", 1, 1, 2, 35), M("C", 1), M("D", 2), M("E", 2)},
		up = {M("1", 1), M("2", 1), M("3", 1), M("4", 2), M("5", 2), M("UPLINK", 0)};
	const Shot shots[] = {
		{"te_live", "ROUND 2 -- {t}\nMSR 1  --  0 INS", 184, 186, 116, 255, "WAVE IN 9s -- REINFORCE READY", {}},
		{"te_sudden", "ROUND 2 -- {t} -- SUDDEN DEATH\nMSR 1  --  0 INS", 12, 255, 60, 60, nullptr, {}},
		{"te_freeze", "ROUND 2 -- STARTING IN {s}\nMSR 1  --  0 INS", 5, 255, 180, 0, nullptr, {}},
		{"te_won", "ROUND 2 WON BY MSR\nMSR 2  --  0 INS -- FIRST TO 5", -1, 0, 220, 120, nullptr, {}},
		{"uplink", "ROUND 1 -- {t} -- ZONES 3 - 2\nMSR 1  --  2 INS", 262, 186, 116, 255, "NEXT WAVE IN 12s", up},
		{"assault", "MATCH -- {t} -- POINTS 3 - 2  REINFORCEMENTS 140 - 38\nMSR  --  INS", 734, 186, 116, 255, "RESPAWN WAVE IN 6s -- 38 reinforcements left", points},
		{"assault_won", "MATCH OVER -- MSR WINS\nPOINTS 5 - 0  REINFORCEMENTS 87 - 0", -1, 0, 220, 120, nullptr, {}},
		{"ctf", "ROUND 1 -- {t} -- CAPTURES 1 - 0  (FIRST TO 3)\nMSR 0  --  1 INS", 419, 186, 116, 255, "NEXT WAVE IN 12s -- 2 lives left", {M("BASE", 1), M("FLAG", 1), M("CARRIED", 2), M("BASE", 2)}},
		{"survival", "WAVE 7\nSURVIVORS  --  INFECTED", -1, 186, 116, 255, nullptr, {}},
		{"survival_break", "WAVE 5 CLEARED -- NEXT WAVE IN {s}\nSURVIVORS  --  INFECTED", 12, 255, 200, 80, nullptr, {}},
		{"warmup", "WARMUP -- PLAYERS HELD\nTYPE .ready -- MSR 1/2 -- INS 0/2", -1, 186, 116, 255, nullptr, {}},
		{"warmup_reason", "WARMUP -- PLAYERS HELD\nWaiting for a player on INS", -1, 186, 116, 255, nullptr, {}},
		{"idle", "MATCH MODE IDLE\nWaiting for players on two teams", -1, 255, 60, 60, nullptr, {}},
		{"run_over", "RUN OVER\nTYPE .ready FOR ANOTHER", -1, 0, 220, 120, nullptr, {}},
		{"five_points_contested", "MATCH -- {t}\nMIDDLE SEA REPUBLIC GUARD  --  INSURGENTS", 734, 186, 116, 255, nullptr, five},
	};
	Tags tags;
	for (const Shot& s : shots)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		Painter p(ui);
		Bar b = ReadBar(s.bar, s.clock);
		tags.Learn(b);
		float half = 0;
		float y = p.DrawBar(b, s.marks.data(), (int)s.marks.size(), 1, Painter::Accent(s.r, s.g, s.b), 0.4f, ui.S(18), &half);
		if (half * 2 > W || half <= 0)
			s_bad++, printf("WRONG: %s is %d wide\n", s.name, (int)(half * 2));
		Wave w;
		if (s.wave && ReadWave(s.wave, w))
			y = p.DrawWave(w, y, 15);
		// the marks over the world, one each as they come
		for (size_t i = 0; i < s.marks.size(); i++)
			p.WorldMark(s.marks[i], W * (0.2f + 0.12f * i), H * 0.45f, i != 1, 0.4f);
		if (!g.SavePpm((std::string(argv[2]) + "/match_" + s.name + ".ppm").c_str()))
			return 1;
	}
	// the lines TS writes: the kill feed, the chat, its notices, the names, the power-up, the zoom, Siege's objectives
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		TextPainter p(ui);
		KillLine k[4];
		k[0].killer = "Enforcer 6", k[0].victim = "Runner 2", k[0].weapon = "MP5K", k[0].killerSide = 1, k[0].victimSide = 2, k[0].mine = true;
		k[1].killer = "Runner 11", k[1].victim = "Player", k[1].weapon = "Desert Eagle", k[1].killerSide = 2, k[1].victimSide = 1, k[1].me = true;
		k[2].killer = "Enforcer 6", k[2].victim = "Enforcer 9", k[2].killerSide = k[2].victimSide = 1, k[2].teamKill = true;
		k[3].victim = "^1Runner^7 5", k[3].victimSide = 2;
		for (int i = 0; i < 4; i++)
			p.Kill(k[i], W - ui.S(28), ui.S(18) + i * ui.S(TextPainter::KILL_STEP), i == 3 ? 0.5f : 1.0f);
		const float y = H - ui.S(28 + 104 + 12) - 5 * ui.S(TextPainter::CHAT_H);
		p.Chat(ui.S(28), y, "", cmdui::NEUTRAL, "[MATCH] ROUND 2 -- LIVE.", cmdui::TEXT);
		p.Chat(ui.S(28), y + ui.S(TextPainter::CHAT_H), "\x02(TEAM) Enforcer 6", cmdui::SIDE1, " : on my way to the second objective", cmdui::TEXT);
		p.Chat(ui.S(28), y + 2 * ui.S(TextPainter::CHAT_H), "\x02Runner 11", cmdui::SIDE2, " : gg", cmdui::TEXT);
		p.Note(W / 2.0f, H * 0.44f - ui.S(36), cmdui::AL_CENTRE, "The Specialist", cmdui::WARN, 1);
		p.Note(W / 2.0f, H * 0.44f - ui.S(72), cmdui::AL_CENTRE, "Headshot!", cmdui::BAD, 0.6f);
		p.AimName(W / 2.0f, H / 2.0f + ui.S(40), "Runner 11", true, false);
		p.PowerUp("Slow Motion", 14);
		p.Zoom(4);
		p.Objective(W * 0.7f, H * 0.4f, "Destroy the pump", 1);
		p.Objective(W * 0.3f, H * 0.4f, "Destroy the reactor", -1);
		p.Figure(W / 2.0f - 50, H - 58.0f, 44);
		if (!g.SavePpm((std::string(argv[2]) + "/match_text.ppm").c_str()))
			return 1;
	}
	return s_bad ? 1 : 0;
}
