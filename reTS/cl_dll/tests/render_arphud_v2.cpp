// Apollo RP's HUD panels in the new look (h9_arphud_v2.h) over a CPU stand-in for TriAPI (cmdui_raster.h): every panel on one screen, and the checks:
// nothing is wider or taller than it may be, every row and box lies inside its panel, a rolled-up panel is its title alone, the chat's frame never
// follows its text, hostile texts change nothing of that.
//   render_arphud_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H] [scale]
// Built as a DLL (cl /LD; nothing to start) it exports run(argc, argv).
#include "cmdui_raster.h"
#include "../h9_arphud_v2.h"

#include <stdlib.h>
#include <string>

using namespace h9arphud2;

static int s_failed = 0, s_checks = 0;
#define CHECK(x) do { s_checks++; if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); s_failed++; } } while (0)

struct Hud
{
	Seg s[MAX_SEGS];
	int n = 0;
	Hud& Add(int style, const char* text, int value = 0)
	{
		if (n < MAX_SEGS)
		{
			s[n].style = style, s[n].value = value;
			snprintf(s[n].text, sizeof(s[n].text), "%s", text);
			n++;
		}
		return *this;
	}
};

static void Inside(Ui& ui, const Look& l, float maxW, float maxH)
{
	CHECK(l.w > 0 && l.h > 0 && l.w <= maxW + 1 && l.h <= maxH + 1);
	if (!l.rolled)
		for (int i = 0; i < l.n; i++)
			CHECK(l.row[i].y >= 0 && l.row[i].y + (i < l.heads && l.kind == L_PANEL ? 0 : l.row[i].h) <= l.h + 1);
	if (l.boxes)
		CHECK(l.roll.x0 > 0 && l.roll.x1 < l.close.x0 && l.close.x1 < l.w && l.close.y0 > 0 && l.close.y1 <= l.h && l.roll.y1 <= l.h);
	(void)ui;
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
	const float scale = argc > 6 ? (float)atof(argv[6]) : 1.0f;
	ui.ScaleTo(ui.Scale() * scale);
	HudPainter p(ui);
	const float maxW = W * 0.24f, maxH = H * 0.55f;
	static Look l;

	Hud one, needs, want, mech, oxy, chat, note;
	one.Add(SEG_TITLE, "\xAB HAVOC 9 Roleplay \xBB").Add(SEG_GAP, "").Add(SEG_TEXT, "Credits: \xA2" "1240").Add(SEG_TEXT, "Bank: \xA2" "8600").Add(SEG_TEXT, "Payday: 12m");
	one.Add(SEG_TEXT, "Salary: \xA2" "2100/hr").Add(SEG_TEXT, "Job: Engineer");
	needs.Add(SEG_TITLE, "Needs").Add(SEG_NEED, "Hunger", 42).Add(SEG_NEED, "Thirst", 92).Add(SEG_ALERT, "Dehydrated");
	want.Add(SEG_TITLE, "WANTED", 1).Add(SEG_WANTED, "Middle Sea Republic\n\xA2" "4500", WantedValue(3, true, 0)).Add(SEG_WANTED, "The Black Sun Traders\n\xA2" "300", WantedValue(1, false, 2));
	mech.Add(SEG_TITLE, "MECH").Add(SEG_TEXT, "Mech (Heavy)").Add(SEG_BAR, "Health\n640 / 800", 80);
	oxy.Add(SEG_TITLE, "OXYGEN").Add(SEG_TEXT, "Space suit").Add(SEG_BAR, "Air\n23 / 100", 23);
	chat.Add(SEG_TITLE, "[OUT OF CHARACTER]").Add(SEG_TEXT, "Mara Voss: anyone at the starport?").Add(SEG_TEXT, "Dex Halloran: two minutes, I am still at the gate with the cargo");
	chat.Add(SEG_TEXT, "Ilya Kross: ok").Add(SEG_TEXT, "Juno Pike: how do I refuel the ship?").Add(SEG_TEXT, "Juno Pike: how do I refuel the ship?").Add(SEG_TEXT, "Mara Voss: at the pump beside pad 2");
	note.Add(SEG_TEXT, "First Aid Kit x2").Add(SEG_TEXT, "Press use (default e) to pick up");

	int y = 32;
	CHECK(FitPanel(ui, one.s, one.n, maxW, maxH, 0, false, false, true, l) && (scale != 1.0f || (l.heads == 1 && l.n == 6)));
	Inside(ui, l, maxW, maxH);
	p.Paint(l, 16, y, false, false);
	y += l.h + 6;
	const int fullW = l.w;
	CHECK(FitPanel(ui, one.s, one.n, maxW, maxH, 0, false, true, true, l) && l.w == fullW && l.h < (30 + 20 * l.heads) * ui.Scale());
	Inside(ui, l, maxW, maxH);
	p.Paint(l, 16, y, true, false);
	y += l.h + 6;
	CHECK(FitPanel(ui, one.s, one.n, maxW, maxH, 0, true, false, true, l) && l.w < fullW); // the weapon select is open
	Inside(ui, l, maxW, maxH);
	p.Paint(l, 16, y, false, true);
	y += l.h + 6;
	CHECK(FitPanel(ui, one.s + 2, one.n - 2, maxW, maxH, 0, false, false, true, l) && l.heads == 0 && l.boxes); // the title switched off
	Inside(ui, l, maxW, maxH);
	p.Paint(l, 16, y, false, false);

	y = 104;
	for (Hud* h : {&needs, &want, &mech})
	{
		CHECK(FitPanel(ui, h->s, h->n, maxW, maxH, 0, false, false, true, l));
		Inside(ui, l, maxW, maxH);
		p.Paint(l, W - 16 - l.w, y, false, false);
		y += l.h + 6;
	}
	CHECK(l.red == false);
	const int chatW = h9hud::OocWide(W, 16, 26);
	CHECK(FitChat(ui, chat.s, chat.n, chatW, maxH, 6, 2, false, false, true, l) && l.w == chatW && (scale != 1.0f || l.n == 7));
	Inside(ui, l, (float)chatW, maxH);
	p.Paint(l, W - 16 - l.w, y, false, false);
	const int chatH = l.h;
	CHECK(FitChat(ui, chat.s, 1, chatW, maxH, 6, 2, false, false, true, l) && l.h == chatH && l.w == chatW); // empty: the same frame
	CHECK(FitPanel(ui, oxy.s, oxy.n, maxW, maxH, 0, false, false, true, l));
	p.Paint(l, (W - l.w) / 2, 104, false, false);
	CHECK(FitNote(ui, note.s, note.n, W * 0.4f, maxH, l) && l.n == 2);
	Inside(ui, l, W * 0.4f, maxH);
	p.Paint(l, (W - l.w) / 2, H * 82 / 100, false, false);

	// the plaques
	static PlqModel m;
	auto field = [&](int kind, const char* a, const char* b) {
		m.fields[m.count].kind = kind;
		snprintf(m.fields[m.count].label, PLAQUE_LABEL_LEN, "%s", a);
		snprintf(m.fields[m.count++].value, LINE_LEN, "%s", b);
	};
	auto show = [&](int cx, int py) {
		const int w = (int)(W * 0.26f * (m.small ? 0.7f : 1.0f));
		CHECK(FitPlaque(ui, m, w, H * 0.5f, l) && l.w == w);
		Inside(ui, l, (float)w, H * 0.5f);
		p.Paint(l, cx - w / 2, py, false, false);
		return py + l.h + 10;
	};
	auto start = [&](const char* head, bool small_) {
		memset(&m, 0, sizeof(m));
		snprintf(m.head, sizeof(m.head), "%s", head);
		m.small = small_;
	};
	start("BLACK SUN WAREHOUSE", false);
	field(KIND_PLQ_ROW, "OWNER", "MARA VOSS (LEADER)"), field(KIND_PLQ_ROW, "FOR SALE", "\xA2" "12000"), field(KIND_PLQ_TAG, "AFFILIATION", "THE BLACK SUN TRADERS");
	field(KIND_PLQ_SEALED, "STATUS", "SEALED"), field(KIND_PLQ_WARN, "RESTRICTED", "KEYHOLDERS ONLY");
	snprintf(m.hint[m.hints++], LINE_LEN, "Say /buy to purchase");
	int py = show(W * 48 / 100, H * 23 / 100);
	start("DEX HALLORAN", false);
	field(KIND_PLQ_ROW, "JOB", "ENGINEER"), field(KIND_PLQ_ROW, "LEVEL", "7 WANDERER"), field(KIND_PLQ_TAG, "AFFILIATION", "CIVILIAN"), field(KIND_PLQ_WARN, "WANTED", "\xA2" "300");
	py = show(W * 48 / 100, py);
	start("SAND REAPER", true);
	field(KIND_PLQ_ROW, "HEALTH", "310 / 450"), field(KIND_PLQ_WARN, "STANCE", "HOSTILE");
	show(W * 40 / 100, py);
	start("VIKTOR HALE", false);
	field(KIND_PLQ_ROW, "ROLE", "TRADER");
	snprintf(m.hint[m.hints++], LINE_LEN, "Press use (default e) to use");
	show(W * 75 / 100, py + 20);

	// texts as bad as a server can send them
	char big[LINE_LEN], word[LINE_LEN];
	memset(big, 'W', sizeof(big) - 1);
	big[sizeof(big) - 1] = 0;
	for (int i = 0; i < LINE_LEN - 1; i++)
		word[i] = i % 9 == 8 ? ' ' : (char)(33 + (i * 37) % 200);
	word[LINE_LEN - 1] = 0;
	for (int round = 0; round < 3; round++)
	{
		Hud bad;
		bad.Add(SEG_TITLE, round == 1 ? word : big, round);
		for (int i = 0; i < 60; i++)
			bad.Add(i % 7, i % 7 >= SEG_WANTED ? (i % 2 ? "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\n1000000 / 1000000" : "no break") : (round == 2 ? "a: b" : (i % 2 ? big : word)), i * 31 % 101);
		for (int f = 0; f < 4; f++)
		{
			CHECK(FitPanel(ui, bad.s, bad.n, maxW, maxH, 0, (f & 1) != 0, (f & 2) != 0, true, l));
			Inside(ui, l, maxW, maxH);
		}
		CHECK(FitChat(ui, bad.s, bad.n, chatW, maxH, 6, 2, false, false, true, l) && l.h == chatH);
		CHECK(FitNote(ui, bad.s, bad.n, W * 0.4f, maxH, l));
		Inside(ui, l, W * 0.4f, maxH);
		start(big, round == 1);
		for (int i = 0; i < PLAQUE_MAX_FIELDS; i++)
			field(KIND_PLQ_ROW + i % 5, "WWWWWWWWWWWWWWWWWWWWWWWWW", i % 2 ? big : word);
		CHECK(FitPlaque(ui, m, (int)(W * 0.26f), H * 0.5f, l));
		Inside(ui, l, W * 0.26f, H * 0.5f);
	}
	Hud none;
	CHECK(!FitPanel(ui, none.s, 0, maxW, maxH, 0, false, false, true, l) && !FitNote(ui, none.s, 0, maxW, maxH, l));

	char out[64];
	snprintf(out, sizeof(out), "/arphud_%dx%d.ppm", W, H);
	g.SavePpm((std::string(argv[2]) + out).c_str());
	printf("%s (%d checks)\n", s_failed ? "FAILED" : "render_arphud_v2: ok", s_checks);
	fflush(stdout);
	return s_failed ? 1 : 0;
}
