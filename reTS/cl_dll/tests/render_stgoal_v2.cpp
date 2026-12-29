// The player's next goal and the hints in the UI v2 look (h9_stgoal_v2.h): the messages, the count of the hints seen, the keys in their texts, the
// place at the screen's edge, what the plain view keeps quiet, and pictures over the CPU stand-in for TriAPI (cmdui_raster.h), each a PPM:
//   render_stgoal_v2 [<fonts folder> <out folder> [backdrop.ppm|-] [W H]]
#include "cmdui_raster.h"
#include "../h9_sthud_v2.h"
#include "../h9_stgoal_v2.h"

#include <stdlib.h>
#include <string>

using namespace h9goal;

static int failed;
#define CHECK(x) \
	do \
	{ \
		if (!(x)) \
			failed++, printf("FAILED %d: %s\n", __LINE__, #x); \
	} while (0)

static std::string Msg(std::initializer_list<int> head, const char* a, const char* b)
{
	std::string s;
	for (int v : head)
		s += (char)v;
	s += a, s += '\0';
	s += b, s += '\0';
	return s;
}
static const char* Look(const char* cmd, void*) { return 0 == strcmp(cmd, "+use") ? "f" : (0 == strcmp(cmd, "+forward") ? "UPARROW" : nullptr); }

static void Rules()
{
	Goal g;
	std::string m = Msg({20, 1, 5, 0, 0, 0x18, 0xFC, 0xE8, 0x03, 0x40, 0}, "Capture B", "South Yard");
	CHECK(ParseGoal(m.data(), (int)m.size(), g));
	CHECK(g.kind == G_CAPTURE && g.Place() && g.x == -1000 && g.y == 1000 && g.z == 64 && 0 == strcmp(g.title, "Capture B") && 0 == strcmp(g.line, "South Yard"));
	for (int cut = 0; cut < (int)m.size(); cut++) // cut short: refused, and what he had stays
		CHECK(!ParseGoal(m.data(), cut, g) && g.kind == G_CAPTURE);
	m[1] = 11;
	CHECK(!ParseGoal(m.data(), (int)m.size(), g));
	m = Msg({20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, "", "");
	CHECK(ParseGoal(m.data(), (int)m.size(), g) && !g.Has());
	Hint h;
	m = Msg({21, 2, 4, 8, 1}, "Tank: driver", "{f} {b} drive   {u} out");
	CHECK(ParseHint(m.data(), (int)m.size(), h) && h.id == 2 && h.most == 4 && h.secs == 8 && h.now);
	for (int cut = 0; cut < (int)m.size(); cut++)
		CHECK(!ParseHint(m.data(), cut, h));
	m[1] = 31;
	CHECK(!ParseHint(m.data(), (int)m.size(), h));

	char t[64];
	Keys("{f} {b} drive   {u}, {x} {", t, sizeof(t), Look, nullptr);
	CHECK(0 == strcmp(t, "[UPARROW] [S] drive   [F], {x} {"));
	Keys("{f}{f}{f}{f}{f}{f}{f}{f}", t, 20, Look, nullptr);
	CHECK(strlen(t) < 20);

	char store[HINTS + 1];
	Count(store, "", 3);
	CHECK(strlen(store) == (size_t)HINTS && Seen(store, 3) == 1 && Seen(store, 2) == 0 && Seen(store, 30) == 0);
	char again[HINTS + 1];
	Count(again, store, 3), Count(store, again, 30);
	CHECK(Seen(store, 3) == 2 && Seen(store, 30) == 1);
	CHECK(Seen("0x9", 2) == 0 && Seen("0x9", 3) == 9 && Seen("0x9", 4) == 0 && Seen(nullptr, 1) == 0 && Seen("1", 0) == 0);

	float x, y;
	CHECK(OnScreen(1000, 0, 0, 1, 0.56f, x, y) && x == 0 && y == 0);
	CHECK(OnScreen(1000, 500, 0, 1, 0.56f, x, y) && fabsf(x - 0.5f) < 0.001f);
	CHECK(!OnScreen(1000, 3000, 0, 1, 0.56f, x, y) && fabsf(x - 0.9f) < 0.001f);
	CHECK(!OnScreen(-1000, -10, 0, 1, 0.56f, x, y) && fabsf(x + 0.9f) < 0.001f);
	// all round him: always inside the frame, and no jump except where it goes from one side to the other behind him
	float px = 0, py = 0;
	for (int a = -179; a < 180; a++)
	{
		const float r = a * 3.14159265f / 180;
		OnScreen(2000 * cosf(r), 2000 * sinf(r), 300, 1, 0.56f, x, y);
		CHECK(x >= -0.901f && x <= 0.901f && y >= -0.81f && y <= 0.81f);
		if (a > -179)
			CHECK(fabsf(x - px) < 0.12f && fabsf(y - py) < 0.35f);
		px = x, py = y;
	}

	Cards c;
	Hint a, b;
	a.id = 1, a.secs = 7, b.id = 9, b.secs = 7;
	CHECK(!c.Up(5) && c.Push(a, 5) && c.Up(6));
	CHECK(!c.Push(b, 6) && c.Turn(8) == 0 && c.cur.id == 1);
	CHECK(c.Turn(13) == 9 && c.Up(13) && c.Turn(30) == 0 && !c.Up(30));
	b.now = true;
	CHECK(c.Push(a, 40) && c.Push(b, 41) && c.cur.id == 9);
	c.End(42);
	CHECK(!c.Up(43));

	h9note::Note n;
	memset(&n, 0, sizeof(n));
	n.kind = h9note::K_FACTORY;
	CHECK(Quiet(n));
	n.flags = h9note::F_PERSONAL;
	CHECK(!Quiet(n));
	n.flags = 0, n.kind = h9note::K_INFO;
	CHECK(!Quiet(n));
	snprintf(n.detail, sizeof(n.detail), "Noor has joined the game");
	CHECK(Quiet(n));
	n.detail[0] = 0;
	n.flags = h9note::LEVEL_WARN;
	CHECK(!Quiet(n));
	n.flags = 0, n.kind = h9note::K_ZONE;
	CHECK(!Quiet(n));
}

int main(int argc, char** argv)
{
	Rules();
	if (argc < 3)
	{
		printf(failed ? "%d FAILED\n" : "ok\n", failed);
		return failed ? 1 : 0;
	}
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	static h9st::Model m;
	h9st::Clear(m);
	m.on = true, m.side = 1, m.sides = 2;
	snprintf(m.sideTag[1], sizeof(m.sideTag[1]), "MSR"), snprintf(m.sideTag[2], sizeof(m.sideTag[2]), "INS");
	const int own[10] = {0, 1, 0, 1, 1, 2, 2, 0, 0, 2};
	for (int i = 1; i <= 9; i++)
	{
		h9st::Zone& z = m.zones[i];
		z.have = true, z.letter = (char)('A' + i - 1), z.owner = own[i];
	}
	h9note::Status s;
	s.have = s.ext = true, s.side = 1, s.pool = 11565, s.cls = 2, s.income = 312, s.clock = 760, s.wave = 9, s.wavePeriod = 15;
	struct Shot
	{
		const char* name;
		int kind, flags;
		const char *title, *line;
		float dist;
		const char *hint, *text;
	};
	// the texts as st_guide.sma sends them, the longest among them
	static const Shot shots[] = {
		{"zone", G_CAPTURE, F_PLACE | F_ATZONE, "Capture B", "South Yard", 4700, "Your next goal", "The orange marker shows where to go. The line at the top says what to do there."},
		{"order", G_ATTACK, F_PLACE | F_ORDER, "Attack the mark", "the commander's order", 9100, "Tank: driver", "{f} {b} drive   {l} {r} steer   {j} brake   [2] the gun   {c} camera   {u} out"},
		{"heal", G_HEAL, F_PLACE, "Heal Enforcer 11", "wounded", 420, "Wounded near you", "Take the medpack in hand and press {a} close to him. {A} heals yourself."},
		{"destroy", G_DESTROY, F_PLACE, "Destroy the Vehicle Factory", "it keeps B from being taken (one of several)", 2600, "Helicopter: pilot", "{j} up   {d} down   {f} {b} forward, back   the nose follows the mouse   {u} out: you fall"},
		{"spawn", G_SPAWN, 0, "Pick a spawn point", "click one, or press its number", -1, "Tank: gunner", "{a} fires, the mouse aims   [1] the wheel: a bot there changes places with you   {c} camera   {u} out"},
	};
	for (const Shot& q : shots)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		float y = h9sthud::HudPainter(ui).DrawObjective(m, &s, "rustwater", false, 0.0f);
		h9sthud::Vitals v;
		v.hp = 100, v.armour = 60, v.cls = 2, v.side = 1, v.tag = "MSR", v.haveCredits = v.haveIncome = true, v.credits = 11565, v.income = 312;
		h9sthud::HudPainter(ui).DrawVitals(v);
		Goal t;
		t.kind = q.kind, t.flags = q.flags, t.at = -0.4f;
		snprintf(t.title, sizeof(t.title), "%s", q.title), snprintf(t.line, sizeof(t.line), "%s", q.line);
		Painter p(ui);
		const float under = p.Strip(t, y, q.dist, 0);
		CHECK(under > y && under < y + ui.S(60));
		if (t.Place())
		{
			const bool zone = (q.flags & F_ATZONE) != 0;
			const float mx = W * 0.62f, my = H * 0.42f;
			if (zone)
				h9st::v2::MarkerPainter(ui).Zone(m.zones[2], mx, my, ui.S(60), 1, 0, q.dist);
			p.Marker(t, mx, my, q.dist, zone, ui.S(60) * 0.42f, false, 0, 0, 0.5f);
			float ex, ey;
			OnScreen(-500, zone ? 900.0f : -900.0f, 100, 1, 0.5625f, ex, ey);
			p.Marker(t, (1 + ex) * W / 2, (1 + ey) * H / 2, q.dist, zone, 20, true, ex, ey, 0.5f);
		}
		Hint h;
		h.id = 1;
		snprintf(h.title, sizeof(h.title), "%s", q.hint);
		Keys(q.text, h.text, sizeof(h.text), nullptr, nullptr);
		float tall = 0;
		CHECK(p.CardW(h, &tall) <= ui.S(750) && tall <= ui.S(150));
		p.Card(h, H * 0.80f, 1);
		char name[96];
		snprintf(name, sizeof(name), "/stgoal_%s_%dx%d.ppm", q.name, W, H);
		g.SavePpm((std::string(argv[2]) + name).c_str());
	}
	printf(failed ? "%d FAILED\n" : "ok\n", failed);
	return failed ? 1 : 0;
}
