// The faction, bank and rank windows in the new look (h9_facwin_v2.h) over a CPU stand-in for TriAPI (cmdui_raster.h): pictures, and checks that every
// place that can be clicked is where the old look has it, that every text lies in its window and that no two texts lie on one another.
//   render_facwin_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
// Built as a DLL (cl /LD; nothing to start) it exports run(argc, argv).
#include "cmdui_raster.h"
#include "rank_msgs.h"
#include "../h9_facwin_v2.h"

#include <stdlib.h>

using namespace h9fac;

static int s_failed = 0, s_checks = 0;
static const char* s_scene = "";
static const char *s_fonts, *s_out, *s_back;
#define CHECK(x) do { s_checks++; if (!(x)) { printf("FAILED line %d, %s: %s\n", __LINE__, s_scene, #x); s_failed++; } } while (0)
static int W, H;

// The old look's places, with letters as wide as Verdana's about are
struct Plain : h9fac::Canvas
{
	void Fill(int, int, int, int, const Col&, int) override {}
	void Text(int, int, int, const char*, const Col&) override {}
	int TextW(int f, const char* s) override { return (int)(strlen(s) * FONT_DEF[f].size * scale * (FONT_DEF[f].bold ? 0.66f : 0.57f)); }
	int Width() override { return W; }
	int Height() override { return H; }
};

struct Probe : CanvasV2
{
	struct Said
	{
		int x0, x1, y, h;
		std::string s;
	};
	std::vector<Said> said;
	explicit Probe(cmdui::Ui& u) : CanvasV2(u) {}
	void Fill(int x, int y, int w, int h, const Col& c, int a) override
	{
		if (!c.r && !c.g && !c.b)
			said.clear(); // a question stands over all of it
		CanvasV2::Fill(x, y, w, h, c, a);
	}
	void Text(int f, int x, int y, const char* s, const Col& c) override
	{
		if (*s && (stopY <= 0 || y < stopY))
			said.push_back({x, x + TextW(f, s), y, (int)(FONT_DEF[f].size * scale), s});
		CanvasV2::Text(f, x, y, s, c);
	}
};

template <class T, class M>
static void Shot(const char* name, T& ui, const M& m, const arpinv::IRect& r, bool picture = true)
{
	s_scene = name;
	Plain old;
	ui.Draw(old, m, 11.0f);
	std::vector<Hit> hits(ui.hit, ui.hit + ui.hits);
	RasterGfx g(W, H, s_fonts);
	if (s_back)
		g.LoadPpm(s_back);
	cmdui::Ui u(g);
	u.Begin(1.0f);
	Probe c(u);
	ui.Draw(c, m, 11.0f);
	CHECK((int)hits.size() == ui.hits);
	for (int i = 0; i < ui.hits && i < (int)hits.size(); i++)
		CHECK(!memcmp(&hits[i], &ui.hit[i], sizeof(Hit)));
	for (size_t i = 0; i < c.said.size(); i++)
	{
		const Probe::Said& a = c.said[i];
		if (a.x0 < r.x || a.x1 > r.R() || a.y < r.y || a.y + a.h > r.B())
		{
			CHECK(!"outside the window");
			printf("   \"%s\"\n", a.s.c_str());
		}
		for (size_t j = i + 1; j < c.said.size(); j++)
		{
			const Probe::Said& b = c.said[j];
			if (a.x0 < b.x1 && b.x0 < a.x1 && a.y < b.y + b.h - 2 && b.y < a.y + a.h - 2)
			{
				CHECK(!"on one another");
				printf("   \"%s\" and \"%s\"\n", a.s.c_str(), b.s.c_str());
			}
		}
	}
	if (picture)
		g.SavePpm((std::string(s_out) + "/fac_" + name + "_" + std::to_string(W) + ".ppm").c_str());
}

static arpinv::IRect Of(const Ui& ui)
{
	int x, y, w, h;
	ui.Window(W, H, x, y, w, h);
	return arpinv::IRect(x, y, w, h);
}
// The cursor on the first place of this kind
template <class T, class M>
static void On(T& ui, const M& m, int act, int arg = 0)
{
	for (int i = 0; i < ui.hits; i++)
		if (ui.hit[i].act == act && ui.hit[i].arg == arg)
		{
			const Hit h = ui.hit[i];
			ui.MouseMove(m, h.x + 4, h.y + 4);
			return;
		}
	CHECK(!"no such place");
}

#ifdef _WINDLL
extern "C" __declspec(dllexport) int run(int argc, char** argv)
#else
int main(int argc, char** argv)
#endif
{
	if (argc < 3)
		return 1;
	s_failed = s_checks = 0;
	s_fonts = argv[1], s_out = argv[2], s_back = argc > 3 && argv[3][0] != '-' ? argv[3] : nullptr;
	W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;

	// ---- the bank and an ATM
	{
		BankModel m;
		BankUi ui;
		ui.minimizable = true;
		Msg k;
		k.Byte(1).Byte(BF_OPEN | BF_CREDITS | BF_FACTION | BF_ROB | BF_STORE).Long(1240).Long(8600).Byte(1).Short(50).Byte(0).Short(120);
		m.OnMessage(k.b.data(), (int)k.b.size(), 0);
		snprintf(ui.typed, sizeof(ui.typed), "250");
		Shot("bank", ui, m, ui.Rect(m, W, H), false);
		On(ui, m, BankUi::B_IN);
		Shot("bank", ui, m, ui.Rect(m, W, H));
		ui.Roll(true);
		Shot("bank_rolled", ui, m, ui.Rect(m, W, H));
		ui.Roll(false);
		m.wallet = 123456789, m.account = 999999999, m.price[0] = m.price[1] = 32000;
		snprintf(m.note, sizeof(m.note), "You have deposited \xA2 999,999,999 into your bank account. Your balance is \xA2 999,999,999 now.");
		m.noteAt = 11;
		snprintf(ui.typed, sizeof(ui.typed), "999999999");
		Shot("bank_full", ui, m, ui.Rect(m, W, H));
		m.flags = BF_ATM | BF_OPEN | BF_CREDITS | BF_FACTION;
		m.wallet = 1240, m.account = 8600, m.refused = true;
		snprintf(m.note, sizeof(m.note), "You don't have that much in your bank account.");
		Shot("atm_refused", ui, m, ui.Rect(m, W, H));
		m.note[0] = 0;
		snprintf(ui.typed, sizeof(ui.typed), "250");
		Shot("atm", ui, m, ui.Rect(m, W, H));
	}
	// ---- the ranks of a side
	{
		RankModel m;
		RankUi ui;
		ui.minimizable = true;
		RankMsr(m);
		RankState(m, 255, 63, 2, 1, 3, "", "Middle Sea Republic", "Enforcer II");
		m.noteAt = -100;
		ui.Open(m);
		Shot("ranks", ui, m, ui.Rect(m, W, H), false);
		On(ui, m, RankUi::R_TAKE, 3);
		Shot("ranks", ui, m, ui.Rect(m, W, H));
		RankModel n;
		RankUi u;
		u.minimizable = true;
		RankIns(n);
		RankState(n, 0, 0, 255, 0, 0, "The ranks are for the members of the Insurgency. Its recruiter takes you in, when no other side has you.", "Insurgency", "");
		u.Open(n);
		Shot("ranks_no_member", u, n, u.Rect(n, W, H));
	}
	// ---- the faction
	Model m;
	Ui ui;
	ui.own = true;
	ui.minimizable = true;
	Drawn(m, 1);
	ui.sel = 4;
	Shot("members", ui, m, Of(ui), false);
	On(ui, m, ACT_UP);
	Shot("members", ui, m, Of(ui));
	ui.mx = ui.my = -1;
	Drawn(m, 0);
	ui.tab = 1, ui.rsel = 1;
	Shot("rights", ui, m, Of(ui));
	ui.popup = POP_RPAY;
	snprintf(ui.popName, sizeof(ui.popName), "Captain");
	snprintf(ui.typed, sizeof(ui.typed), "150");
	Shot("pay", ui, m, Of(ui), false);
	On(ui, m, ACT_OK);
	Shot("pay", ui, m, Of(ui));
	ui.popup = POP_END;
	snprintf(ui.popName, sizeof(ui.popName), "The Black Sun Traders");
	snprintf(ui.typed, sizeof(ui.typed), "The Black");
	Shot("end", ui, m, Of(ui));
	ui.popup = POP_RADD;
	snprintf(ui.typed, sizeof(ui.typed), "Smug");
	Shot("add_rank", ui, m, Of(ui), false);
	ui.popup = POP_NONE, ui.tab = 0;
	{
		Msg k;
		k.Byte(7).Byte(1).Byte(1).Byte(11);
		for (int i = 0; i < 11; i++)
			k.Short(i + 1).Str(i & 1 ? "Orla Finn" : "Maximiliana Wolfeschlegelstein");
		k.To(m);
		ui.popup = POP_INVITE;
		Shot("invite", ui, m, Of(ui));
		ui.popup = POP_NONE;
	}
	Looks(m, "gordon", {"gordon", "agent", "merc", "laurence", "castor", "hitman"});
	ui.Follow(m);
	Shot("members_model", ui, m, Of(ui));
	ui.popup = POP_MODEL;
	Shot("models", ui, m, Of(ui), false);
	ui.popup = POP_NONE;
	std::vector<Who> crowd;
	static char names[100][32];
	for (int i = 0; i < 100; i++)
	{
		snprintf(names[i], 32, i % 9 == 4 ? "Maximiliana Wolfeschlegelstein" : "Member %d", i + 1);
		crowd.push_back({names[i], i == 0 ? 0 : i < 5 ? 1 : 2, i % 4 == 0});
	}
	Model big;
	Faction(big, "The Middle Sea Salvagers", 4 | 8, 1, {{"Leader", 31}, {"Officer of the Watch", 11}, {"Member", 8}}, crowd, 1250000, true);
	Msg().Byte(8).Str("Orla Finn is invited, for 5 minutes.").To(big, 9.0f);
	Msg().Byte(8).Str("Member 7 is now Officer of The Middle Sea Salvagers.").To(big, 10.0f);
	ui.Follow(big);
	ui.scroll = 25, ui.sel = 46;
	Shot("members_100", ui, big, Of(ui));
	// every faction, with the sides above them; and nobody's
	Sides(big, 1, "Enforcer II", 12, 7);
	List(big, {{"The Middle Sea Salvagers", "Maximiliana Wolfeschlegelstein", 100, 25, 1}, {"The Black Sun Traders", "Mara Voss", 12, 4}, {"Rust & Co.", "Dax Kerro", 3, 0}});
	ui.own = false;
	Shot("all", ui, big, Of(ui));
	Model none;
	Ui u;
	u.minimizable = true;
	NoFaction(none, 1 | 2, {{7, "The Black Sun Traders"}, {3, "Rust & Co."}});
	Shot("no_faction", u, none, Of(u));
	printf("%s (%d checks)\n", s_failed ? "FAILED" : "render_facwin_v2: ok", s_checks);
	fflush(stdout);
	return s_failed ? 1 : 0;
}
