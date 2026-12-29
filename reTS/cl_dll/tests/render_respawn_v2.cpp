// Strategy's respawn screen and the watcher's strip (h9_respawn_v2.h) drawn over the CPU rasteriser, and its two messages read back.
//   render_respawn_v2 <fonts folder> <out folder> [backdrop.ppm|-] [W H]
#include "cmdui_raster.h"
#include "../h9_respawn_v2.h"

#include <stdlib.h>
#include <string>

using namespace h9respawn;

static int s_fail;
static void Check(bool ok, const char* what)
{
	if (!ok)
		printf("FAIL %s\n", what), s_fail++;
}

struct Msg
{
	unsigned char b[256];
	int n = 0;
	Msg& B(int v) { b[n++] = (unsigned char)v; return *this; }
	Msg& S(const char* s) { do b[n++] = (unsigned char)*s; while (*s++); return *this; }
};

int main(int argc, char** argv)
{
	if (argc < 3)
		return 2;
	const int W = argc > 5 ? atoi(argv[4]) : 1920, H = argc > 5 ? atoi(argv[5]) : 1080;
	Model m;
	Msg a, l;
	a.B(OP_SPAWN).B(0).B(0).B(2).B(8).B(41).B(0).S("Ridge").S("MP5SD, Glock-18, Sentry turret, Light vest");
	l.B(OP_SPAWNS).B(5).B(3).B(1).B(0).B('A').S("Base").B(4).B(1).B(2).B('F').S("Slag Works").B(5).B(2).B(0).B('D').S("Dry River").B(6).B(3).B(0).B('C').S("").B(200).B(K_LEADER).B(SP_CLOSED).B(0).S("Under fire");
	Check(ParseSpawn(a.b, a.n, m.info), "the head parses");
	Check(ParseSpawns(l.b, l.n, m.info), "the points parse");
	Check(m.info.num == 5 && m.info.pt[4].kind == K_LEADER && !strcmp(KindName(K_LEADER), "Squad leader") && m.info.metres == 41 && m.info.killer == 8 && m.info.pt[1].state == SP_ENEMY && m.info.pt[3].zone[0] == 0, "what they say");
	for (int cut = 0; cut < l.n; cut++)
		Check(!ParseSpawns(l.b, cut, m.info), "a cut message is refused");
	Check(m.info.num == 5, "a refused message leaves what was there");
	{
		Info z;
		Msg zones;
		zones.B(OP_SPAWNS).B(3).B(103).B(K_ZONE).B(SP_OPEN).B('C').S("Ridge").B(104).B(K_ZONE_FRESH).B(SP_CLOSED).B('D').S("").B(105).B(K_ZONE_TAKEN).B(SP_CLOSED).B('E').S("");
		Check(ParseSpawns(zones.b, zones.n, z) && z.num == 3 && z.pt[0].handle == 103 && z.pt[2].kind == K_ZONE_TAKEN, "held zones parse");
		Check(!strcmp(KindName(K_ZONE), "Held zone") && !strcmp(KindName(K_ZONE_TAKEN), "Held zone") && !strcmp(KindName(3), "Vehicle") && !strcmp(KindName(K_SQUAD), "Squad") && !strcmp(KindName(9), "Spawn point"), "their names");
	}
	Msg many;
	many.B(OP_SPAWNS).B(9);
	Check(!ParseSpawns(many.b, many.n, m.info), "nine points are refused");
	m.side = 1, m.wave = 7, m.wavePeriod = 20, m.waiting = 3, m.playing = true, m.killerSide = 2;
	snprintf(m.killer, sizeof(m.killer), "Insurgent 8");
	snprintf(m.weapon, sizeof(m.weapon), "RPG");
	for (int shot = 0; shot < 5; shot++)
	{
		RasterGfx g(W, H, argv[1]);
		if (argc > 3 && argv[3][0] != '-')
			g.LoadPpm(argv[3]);
		cmdui::Ui ui(g);
		ui.Begin(1.0f);
		Painter p(ui);
		Model x = m;
		Watch w;
		w.name = "Enforcer 6", w.side = 1, w.camera = "First person", w.cards = true, w.menuKey = "CTRL";
		if (shot == 0)
			x.hover = 1;
		if (shot == 1)
		{
			for (int i = 4; i < MAX_POINTS; i++)
				x.info.pt[i] = x.info.pt[i % 4], x.info.pt[i].handle = 10 + i;
			// the last four are held zones: open, an enemy near, just taken, being taken
			const int kind[4] = {K_ZONE, K_ZONE, K_ZONE_FRESH, K_ZONE_TAKEN}, state[4] = {SP_OPEN, SP_ENEMY, SP_CLOSED, SP_CLOSED};
			for (int i = 0; i < 4; i++)
				x.info.pt[4 + i].kind = kind[i], x.info.pt[4 + i].state = state[i];
			x.info.num = MAX_POINTS, x.info.chosen = 14;
		}
		if (shot == 2)
			x.info.blocked = true, x.info.num = 0, x.wave = -1, x.suicide = 1, x.weapon[0] = 0;
		if (shot < 3)
			p.Draw(x, ui.S(78));
		else
		{
			if (shot == 4)
				w.name = "", w.cards = false, w.extra = "You come in with the next wave";
			p.DrawWatch(w);
		}
		const Layout L = Build(ui, x);
		Check(L.panel.y > ui.S(300) && L.panel.y + L.panel.h < H, "the panel is on the screen");
		for (int i = 0; i < L.cards; i++)
			Check(L.At(L.card[i].x + 2, L.card[i].y + 2) == i, "a card answers under the mouse");
		Check(L.At(L.change.x + 2, L.change.y + 2) == HOVER_KIT && L.At(L.watch.x + 2, L.watch.y + 2) == HOVER_WATCH, "the buttons answer");
		static const char* const name[5] = {"respawn", "respawn_nine", "respawn_blocked", "watch", "watch_free"};
		char size[32];
		snprintf(size, sizeof(size), "_%dx%d.ppm", W, H);
		g.SavePpm((std::string(argv[2]) + "/" + name[shot] + size).c_str());
	}
	printf(s_fail ? "%d FAILED\n" : "ok\n", s_fail);
	return s_fail ? 1 : 0;
}
