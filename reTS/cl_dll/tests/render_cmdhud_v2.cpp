// The commander's top-down HUD (h9_cmdhud_v2.h) over the CPU rasteriser: the ghost in hand, a picked group, nothing selected.
//   render_cmdhud_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_cmdhud_v2.h"
#include "../h9_force_v2.h"

#include <stdlib.h>
#include <string>

using namespace h9cmd;

int main(int argc, char** argv)
{
	if (argc < 3)
		return 2;
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	int bad = 0;
	for (int shot = 0; shot < 3; shot++)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		v2::Painter p(ui);
		const v2::Place at = v2::Lay(ui);
		// nothing overlaps, everything is on the screen
		const Rect r[4] = {at.l.miniBox, at.bar, at.l.info, at.l.top};
		for (int i = 0; i < 4; i++)
		{
			if (r[i].x < 0 || r[i].y < 0 || r[i].x + r[i].w > W || r[i].y + r[i].h > H)
				printf("FAIL box %d is off the screen\n", i), bad++;
			for (int j = i + 1; j < 4; j++)
				if (r[i].x < r[j].x + r[j].w && r[j].x < r[i].x + r[i].w && r[i].y < r[j].y + r[j].h && r[j].y < r[i].y + r[i].h)
					printf("FAIL boxes %d and %d overlap\n", i, j), bad++;
		}
		for (int b = 0; b < BTN_COUNT; b++)
		{
			const Rect& q = at.l.buttons[b];
			if (ButtonAt(at.l, q.x + q.w / 2, q.y + q.h / 2) != b)
				printf("FAIL button %d\n", b), bad++;
		}
		static Model m;
		memset(&m, 0, sizeof(m));
		m.side = 1;
		m.st.have = true, m.st.credits = 11840, m.st.income = 312, m.st.refineries = 2, m.st.nodes = 6, m.st.standing = 7, m.st.frames = 1, m.st.framesMax = 4, m.st.reserve = 300;
		if (shot != 1)
			m.st.resItem = 3, m.st.resPct = 42, snprintf(m.st.resName, sizeof(m.st.resName), "Anti-Armour Rockets");
		static h9st::Model radar;
		h9st::Clear(radar);
		static Units units;
		Clear(units);
		v2::Card c;
		if (shot == 0)
		{
			const float s[4][2] = {{200, 320}, {340, 330}, {335, 420}, {195, 415}};
			m.ghost.kind = 1, m.ghost.cost = 300;
			snprintf(m.ghost.name, sizeof(m.ghost.name), "Refinery");
			p.Ghost(s, m.ghost);
		}
		if (shot == 1)
		{
			c.units = 11, c.bots = 9, c.group = 1, c.shown = 8;
			for (int i = 0; i < 8; i++)
				snprintf(c.unit[i].name, sizeof(c.unit[i].name), i % 3 ? "Enforcer %d" : "Ortega the Long Name", i), c.unit[i].what = v2::OrderWord(i % 4);
			for (int i = 0; i < 4; i++)
			{
				AiUnit u = {1, AI_BOT, i == 0 ? 1 : 0, 1, i < 3, 0, 0};
				p.Unit(u, 800.0f + i * 50, 450.0f + (i % 2) * 40);
			}
			p.SelBox(700, 380, 1010, 560);
			p.CursorTag(1100, 500, "ATTACK", v2::Col(h9st::MarkColour(ButtonMark(BTN_ATTACK))));
		}
		p.Top(m, at.l.top);
		p.MiniBack(at);
		p.MiniFront(at);
		p.Buttons(at, shot == 2 ? BTN_LANCE : -1, shot == 0 ? BTN_BUILD : (shot == 1 ? BTN_ATTACK : -1), shot != 2, "1:52", false);
		p.Info(at.l.info, InfoFor(m, radar, units, TOOL_NONE, 0, -1, h9st::Rgb{242, 232, 247}, h9st::Rgb{154, 134, 168}), c, shot == 0 ? v2::CARD_GHOST : v2::CARD_IDLE);
		h9force::State f;
		f.have = true, f.price = 5000, f.waiting = 7, f.period = 300;
		if (shot == 0)
			f.ready = true;
		if (shot == 1)
			f.ready = true, f.armed = 0;
		if (shot == 2)
			f.left = 112, snprintf(f.why, sizeof(f.why), "Cooling down");
		h9force::Draw(ui, f, W / 2 + ui.S(178), ui.S(114), false, 1.0f);
		// the message as the server writes it
		const unsigned char msg[] = {14, 3, 0xF4, 1, 0, 0, 0x2C, 1, 7, 0};
		h9force::State g2;
		if (!h9force::Parse(msg, sizeof(msg), g2) || g2.price != 5000 || g2.period != 300 || g2.waiting != 7 || !g2.ready || h9force::Parse(msg, 8, g2))
			printf("FAIL the force wave message\n"), bad++;
		if (shot == 2)
			p.HurtEdge(0.7f);
		static const char* const name[3] = {"cmdhud_ghost", "cmdhud_group", "cmdhud_idle"};
		char size[32];
		snprintf(size, sizeof(size), "_%dx%d.ppm", W, H);
		g.SavePpm((std::string(argv[2]) + "/" + name[shot] + size).c_str());
	}
	printf(bad ? "%d FAILED\n" : "ok\n", bad);
	return bad ? 1 : 0;
}
