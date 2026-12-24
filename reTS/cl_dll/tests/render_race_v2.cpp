// The race and rally HUD in the UI v2 look (h9_racehud_v2.h), every scene drawn by its own painter over a CPU stand-in for TriAPI (cmdui_raster.h), and
// checked: no piece on another, none off the screen, the middle of the screen free while racing. A wrong one ends it with 1.
//   render_race_v2 <fonts folder> [<out folder> [backdrop.ppm|-]]
#include "cmdui_raster.h"
#include "../h9_racehud_v2.h"

#include <math.h>
#include <string>

using namespace racehud2;

static int s_bad, s_checked;
#define CHECK(c) (s_checked++, (c) ? (void)0 : (void)(s_bad++, printf("WRONG %s %dx%d line %d: %s\n", s_scene, s_w, s_h, __LINE__, #c)))
static const char* s_scene = "";
static int s_w, s_h;

static const char* const kNames[] = {"Drifter", "xX_DriftKing_Xx", "Lena", "marek.cz", "A Very Long Player Name Indeed", "bot_07", "Nikos", "Q"};

static void Base(Model& m, float now)
{
	m.haveState = m.haveStat = m.haveDots = true;
	m.state = RACE_RACING, m.laps = 3, m.racers = 8, m.countdown = 5, m.t0 = now - 83.45f, m.statAt = now - 0.05f, m.lap = 2, m.place = 3;
	m.speed = m.gauge = 1030, m.slip = 0.05f, m.topSpeed = 1200, m.raceStart = now - 83.456f, m.lapStart = now - 41.203f, m.bestCs = 4211, m.local = 3;
	m.linePoints = m.lineTotal = 60;
	for (int i = 0; i < 60; i++)
	{
		const double a = i * 6.2831853 / 60;
		m.line[i].x = (short)((5000 * cos(a) + 600 * cos(3 * a)) / RACE_HUD_COORD), m.line[i].y = (short)((3200 * sin(a) + 500 * sin(2 * a)) / RACE_HUD_COORD);
	}
	m.cpPoints = m.cpTotal = 6;
	for (int i = 0; i < 6; i++)
		m.cps[i] = m.line[i * 10];
	m.dotsAt = now - 0.1f, m.dotCount = 8;
	static const int places[8] = {4, 1, 3, 2, 5, 6, 7, 8};
	for (int i = 0; i < 8; i++)
	{
		Dot& d = m.dots[i];
		d.index = i + 1, d.place = places[i], d.finished = d.retired = false;
		const int at = (36 - (d.place - 1) * 4 + 60) % 60;
		d.x = m.line[at].x, d.y = m.line[at].y, d.gap = (d.place - 1) * 730;
	}
}

int main(int argc, char** argv)
{
	if (argc < 2)
		return printf("render_race_v2 <fonts folder> [<out folder> [backdrop.ppm|-]]\n"), 2;
	static const char* const scenes[] = {"racing", "first", "warmup", "countdown", "go", "wrongway", "finish", "outoftime", "ending", "results", "rally", "rally_inside", "rally_lastlap", "rally_start"};
	static const int sizes[][2] = {{1920, 1080}, {1280, 720}, {1024, 768}, {800, 600}, {2560, 1080}};
	const float now = 500.3f;
	for (const auto& size : sizes)
		for (const char* name : scenes)
		{
			s_scene = name, s_w = size[0], s_h = size[1];
			const std::string sc = name;
			static Model m;
			m = Model();
			Base(m, now);
			RallyModel rm;
			rm.third = true, rm.speed3d = 3 * 142.0f, rm.gear = 3, rm.cpCur = 4;
			float rpm = 120;
			if (sc == "racing")
				m.noteKind = RACE_NOTE_CHECKPOINT, m.noteA = 3, m.noteB = 7, m.noteFlags = RACE_NF_DIFF, m.noteTime = 2317, m.noteDiff = -42, m.noteAt = now - 1;
			else if (sc == "first")
				m.place = 1, m.dots[2].place = 1, m.slip = 0.45f, m.limitEnd = now + 8, m.noteKind = RACE_NOTE_LAP, m.noteA = 1, m.noteB = 3, m.noteFlags = RACE_NF_DIFF | RACE_NF_BEST, m.noteTime = 4105, m.noteDiff = 106, m.noteAt = now - 1;
			else if (sc == "warmup")
				m.state = RACE_WAITING, m.t0 = now + 6.4f, m.speed = m.gauge = 340;
			else if (sc == "countdown")
				m.state = RACE_COUNTDOWN, m.t0 = now + 2.6f, m.speed = m.gauge = 0;
			else if (sc == "go")
				m.t0 = m.raceStart = m.lapStart = now - 0.6f, m.lap = 1, m.bestCs = 0, m.speed = m.gauge = 240;
			else if (sc == "wrongway")
				m.flags = RACE_SF_WRONGWAY, m.speed = m.gauge = -120, m.slip = 0.9f, m.noteKind = RACE_NOTE_CHECKPOINT, m.noteA = 3, m.noteB = 7, m.noteTime = 2317, m.noteAt = now - 1;
			else if (sc == "finish")
				m.flags = RACE_SF_FINISHED, m.place = 1, m.totalCs = 12734, m.state = RACE_FINISHED, m.t0 = now + 21, m.noteKind = RACE_NOTE_FINISH, m.noteA = 1, m.noteB = 8, m.noteTime = 12734, m.noteAt = now - 1;
			else if (sc == "outoftime")
				m.flags = RACE_SF_RETIRED, m.noteKind = RACE_NOTE_OUTOFTIME, m.noteAt = now - 1;
			else if (sc == "ending")
				m.state = RACE_FINISHED, m.t0 = now + 21, m.limitEnd = now + 40;
			else if (sc == "results")
			{
				m.state = RACE_FINISHED, m.resultsUp = true, m.rowLaps = 3, m.rowCount = m.rowTotal = 8, m.rowsAt = now - 2;
				static const int order[8] = {2, 4, 3, 1, 5, 6, 7, 8};
				for (int i = 0; i < 8; i++)
				{
					Row& r = m.rows[i];
					r.place = i + 1, r.index = order[i], r.flags = i < 5 ? RACE_RF_FINISHED : (i == 6 ? RACE_RF_RETIRED : 0), r.lap = i < 5 ? 3 : 2;
					r.total = i < 5 ? 12734 + i * 311 : 0, r.best = i == 7 ? 0 : 4105 + i * 57;
					snprintf(r.name, sizeof(r.name), "%s", kNames[order[i] - 1]);
				}
			}
			else if (sc == "rally_inside")
				rm.third = false, m.limitEnd = now + 30, rm.reversing = true;
			else if (sc == "rally_lastlap")
				m.lapStart = now - 2, rm.lastLapCs = 4100, rpm = 195, m.place = 12;
			else if (sc == "rally_start")
				m.state = RACE_COUNTDOWN, m.t0 = now + 2, m.raceStart = 0, m.lapStart = 0, m.limitLen = 90, m.bestCs = 0, rm.gear = 0, rpm = 15, rm.speed3d = 0, m.lap = 1, rm.cpCur = 1;

			RasterGfx g(size[0], size[1], argv[1]);
			if (argc > 3 && argv[3][0] != '-')
				g.LoadPpm(argv[3]);
			cmdui::Ui ui(g);
			ui.Begin(1.0f, now);
			Painter p(ui, m, now);
			if (sc.compare(0, 5, "rally") == 0)
				p.PaintRally(rm, rpm, false);
			else
				p.Paint();
			const Box* b[] = {&p.card, &p.clocks, &p.map, &p.dial, &p.top};
			for (int i = 0; i < 5; i++)
			{
				if (b[i]->w <= 0)
					continue;
				CHECK(b[i]->x >= 0 && b[i]->y >= 0 && b[i]->x + b[i]->w <= size[0] && b[i]->y + b[i]->h <= size[1]);
				for (int j = i + 1; j < 5; j++)
					CHECK(!b[i]->Meets(*b[j]));
				Box mid; // the road's
				mid.x = size[0] * 0.3f, mid.w = size[0] * 0.4f, mid.y = size[1] * 0.4f, mid.h = size[1] * 0.6f;
				CHECK(!b[i]->Meets(mid));
			}
			CHECK(sc == "results" || p.dial.w > 0);
			CHECK(sc == "results" || p.map.w > 0);
			if (argc > 2 && !g.SavePpm((std::string(argv[2]) + "/race_" + sc + "_" + std::to_string(size[0]) + ".ppm").c_str()))
				return 1;
		}
	printf(s_bad ? "%d of %d checks WRONG\n" : "race pieces right: %d wrong of %d\n", s_bad, s_checked);
	return s_bad ? 1 : 0;
}
