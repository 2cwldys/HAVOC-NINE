// ---- H9 race and rally HUD in the UI v2 look (cl_h9_match_ui 1) --------------------------------------------------------------------------------
// What h9_racehud_draw.h and h9_rallyhud_draw.h draw, with the command UI's pieces: the same lap, place, checkpoint, clocks, map, speed, gear, revs,
// start lights, notes and results, out of the same models and with the same arithmetic, at the same moments. The two differ as they did: a rally car
// has the checkpoint counter, the gear and the revs, its place and revs only in the views that show the car, the last lap blinking for four seconds,
// and neither lamps nor notes nor a table (its countdown stands in the world, its results are the scoreboard's).
//
// Where: the lap and the place top left, the clocks top right (under the frame counter), the map bottom left, the dial bottom right, all that comes and
// goes along the top's middle. The middle of the screen is the road's.
//
// Pure, as h9_cmdui.h: tests\render_race_v2.cpp draws every scene over the CPU rasteriser and checks that no two pieces meet.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"
#include "h9_racehud_draw.h"
#include "h9_rallyhud_draw.h"

namespace racehud2
{
using racehud::ClampF;
using racehud::ClampI;
using racehud::Dot;
using racehud::Model;
using racehud::RallyModel;
using racehud::Row;

struct Box
{
	float x = 0, y = 0, w = 0, h = 0;
	bool Meets(const Box& o) const { return w > 0 && o.w > 0 && x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
};

constexpr float EDGE_X = 28, MAP = 200;
// The map's plate from above, in pixels of the screen, for what stands over it (the chat).
inline float MapTall(cmdui::Ui& ui) { return ui.S(EDGE_X + MAP); }

// The dial's lit colour: the panels' purple, amber as the tyres let go, red when they slide (racehud::SlipColour's steps).
inline cmdui::Rgb SlipCol(float slip)
{
	slip = ClampF(slip, 0, 1);
	const float k = ClampF(slip < 0.5f ? (slip - 0.15f) / 0.35f : (slip - 0.5f) / 0.3f, 0, 1);
	return slip < 0.5f ? cmdui::Mix(cmdui::PURPLE, cmdui::WARN, k) : cmdui::Mix(cmdui::WARN, cmdui::BAD, k);
}
// How far the revs' ring is lit: HL Rally's needle goes from 15 to 201 and over.
inline float Revs(float rpm) { return ClampF((rpm - 15.0f) / 195.0f, 0, 1); }
constexpr float REV_RED = 0.8f; // from here the ring is red (the box shifts there)

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	const Model& m;
	float now, sv, SW, SH;
	Box card, clocks, map, dial, top; // where each piece was drawn, w 0 when it was not

	Painter(cmdui::Ui& u, const Model& model, float clientTime)
		: ui(u), kit(u), m(model), now(clientTime), sv(clientTime + model.clock), SW((float)u.G().Width()), SH((float)u.G().Height())
	{
	}
	bool DotsFresh() const { return m.haveDots && now - m.dotsAt <= racehud::DOTS_LIFE && now >= m.dotsAt - 0.5f; }
	bool Racing() const { return m.state == RACE_RACING || m.state == RACE_FINISHED; }

	void Plate(const Box& b, float cut = 10)
	{
		kit.SlabGlow(b.x, b.y, b.w, b.h, cut, cmdui::PURPLE_DEEP, 50, 8);
		kit.Slab(b.x, b.y, b.w, b.h, cut, cmdui::BG, 214, &cmdui::EDGE, 230);
	}

	// ---- top left: the lap, a rally's checkpoint, the place, and a line under them ----
	struct Cell
	{
		const char* cap = "";
		char big[8] = {}, small[12] = {};
		cmdui::Rgb col = cmdui::TEXT;
	};
	void Card(const Cell* c, int n, const char* line, cmdui::Rgb lineCol)
	{
		float w[4], all = ui.S(12);
		for (int i = 0; i < n; i++)
		{
			const float num = ui.TextW(c[i].big, cmdui::F_MONO, 46) + ui.S(4) + ui.TextW(c[i].small, cmdui::F_MONO, 22);
			w[i] = fmaxf(ui.S(92), fmaxf(num, (float)ui.TextW(c[i].cap, cmdui::F_DISPLAY, 13, 1.5f)) + ui.S(26));
			all += w[i];
		}
		card.x = ui.S(EDGE_X), card.y = ui.S(22), card.w = all, card.h = ui.S(line[0] ? 112.0f : 82.0f);
		Plate(card);
		float x = card.x + ui.S(6);
		for (int i = 0; i < n; i++)
		{
			if (i)
				ui.Rect(x, card.y + ui.S(14), 1, ui.S(56), cmdui::LINE, 255);
			const float tx = x + ui.S(13), base = card.y + ui.S(52);
			ui.Text(tx, card.y + ui.S(18), c[i].cap, cmdui::F_DISPLAY, 13, cmdui::MUTED, 255, cmdui::AL_LEFT, 1.5f, true, false);
			const int e = ui.Text(tx, base, c[i].big, cmdui::F_MONO, 46, c[i].col, 255, cmdui::AL_LEFT, 0, true);
			ui.Text(e + ui.S(4), base + ui.S(8), c[i].small, cmdui::F_MONO, 22, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false);
			x += w[i];
		}
		if (!line[0])
			return;
		ui.Rect(card.x + 1, card.y + ui.S(82), card.w - 2, 1, cmdui::LINE, 255);
		ui.Rect(card.x + 1, card.y + ui.S(82), ui.S(18), 1, lineCol, 255);
		ui.Text(card.x + ui.S(19), card.y + ui.S(97), line, cmdui::F_BODY_BOLD, 21, lineCol, 255, cmdui::AL_LEFT, 0, true, false);
	}
	void Place()
	{
		if (!Racing())
			return;
		const bool finished = (m.flags & RACE_SF_FINISHED) != 0, retired = (m.flags & RACE_SF_RETIRED) != 0;
		Cell c[2];
		c[0].cap = "LAP", c[1].cap = "POS";
		snprintf(c[0].big, sizeof(c[0].big), "%d", ClampI(m.lap, 0, 99));
		snprintf(c[0].small, sizeof(c[0].small), "/%d", ClampI(m.laps, 0, 99));
		if (m.place > 0)
			snprintf(c[1].big, sizeof(c[1].big), "%d", ClampI(m.place, 0, 999));
		else
			snprintf(c[1].big, sizeof(c[1].big), "-");
		snprintf(c[1].small, sizeof(c[1].small), "/%d", ClampI(m.racers, 0, 999));
		c[1].col = m.place == 1 ? cmdui::WARN : cmdui::TEXT;
		char line[40] = {};
		cmdui::Rgb lc = cmdui::MUTED;
		if (finished || retired)
			snprintf(line, sizeof(line), "%s", finished ? "FINISHED" : "OUT OF TIME"), lc = finished ? cmdui::GOOD : cmdui::BAD;
		else if (m.place > 1 && DotsFresh())
			for (int i = 0; i < m.dotCount && i < racehud::MAX_DOTS; i++)
				if (m.dots[i].index == m.local && m.dots[i].gap >= 0)
					snprintf(line, sizeof(line), "+%d M", ClampI((int)(m.dots[i].gap * (float)RACE_HUD_GAP / racehud::METRE_UNITS + 0.5f), 0, 9999));
		Card(c, 2, line, lc);
	}
	void RallyPlace(const RallyModel& rm)
	{
		Cell c[3];
		c[0].cap = "LAP", c[1].cap = "CHECKPOINT", c[2].cap = "POS";
		snprintf(c[0].big, sizeof(c[0].big), "%d", ClampI(m.lap, 0, 99));
		snprintf(c[0].small, sizeof(c[0].small), "/%d", ClampI(m.laps, 0, 99));
		snprintf(c[1].big, sizeof(c[1].big), "%d", ClampI(rm.cpCur, 0, 99));
		snprintf(c[1].small, sizeof(c[1].small), "/%d", ClampI(m.cpTotal > 0 ? m.cpTotal : rm.cpTotalNote, 0, 99));
		const int place = m.place > 0 ? ClampI(m.place, 0, 999) : 1;
		char ord[12];
		racehud::Ordinal(ord, sizeof(ord), place);
		snprintf(c[2].big, sizeof(c[2].big), "%d", place);
		snprintf(c[2].small, sizeof(c[2].small), "%s", ord + strlen(c[2].big));
		c[2].col = place == 1 ? cmdui::WARN : cmdui::TEXT;
		Card(c, rm.third ? 3 : 2, "", cmdui::MUTED);
	}

	// ---- top right: the clocks ----
	struct Clock
	{
		const char* cap = "";
		char v[16] = {};
		cmdui::Rgb col = cmdui::TEXT;
		bool lit = true; // a blinking one is off now and then
	};
	void Rows(const Clock* c, int n)
	{
		float capW = 0, valW = (float)ui.TextW("0:00.00", cmdui::F_MONO, 34);
		for (int i = 0; i < n; i++)
		{
			capW = fmaxf(capW, (float)ui.TextW(c[i].cap, cmdui::F_DISPLAY, 13, 1.5f));
			valW = fmaxf(valW, (float)ui.TextW(c[i].v, cmdui::F_MONO, i ? 25.0f : 34.0f));
		}
		clocks.w = capW + valW + ui.S(52), clocks.h = ui.S(48 + 30.0f * (n - 1) + 10);
		clocks.x = SW - ui.S(EDGE_X) - clocks.w, clocks.y = fmaxf(ui.S(22), (float)racehud::TOP_CLEAR + 4); // the frame counter's place is kept free
		Plate(clocks);
		float y = clocks.y + ui.S(26);
		for (int i = 0; i < n; i++)
		{
			if (i == 1)
				ui.Rect(clocks.x + 1, clocks.y + ui.S(46), clocks.w - 2, 1, cmdui::LINE, 255);
			ui.Text(clocks.x + ui.S(16), y, c[i].cap, cmdui::F_DISPLAY, 13, cmdui::MUTED, 255, cmdui::AL_LEFT, 1.5f, true, false);
			if (c[i].lit)
				ui.Text(clocks.x + clocks.w - ui.S(16), y, c[i].v, cmdui::F_MONO, i ? 25.0f : 34.0f, c[i].col, 255, cmdui::AL_RIGHT, 0, true);
			y += ui.S(i ? 30.0f : 38.0f);
		}
	}
	static void Say(Clock& c, const char* cap, int cs, bool none, cmdui::Rgb col)
	{
		c.cap = cap, c.col = col;
		if (none)
			snprintf(c.v, sizeof(c.v), "-:--.--");
		else
			racehud::FormatTime(c.v, sizeof(c.v), cs);
	}
	void Clocks()
	{
		if (!Racing())
			return;
		const bool finished = (m.flags & RACE_SF_FINISHED) != 0, out = finished || (m.flags & RACE_SF_RETIRED) != 0;
		Clock c[5];
		int n = 0;
		Say(c[n++], "TIME", finished ? m.totalCs : racehud::RunningCs(sv, m.raceStart), false, cmdui::TEXT);
		if (!out)
			Say(c[n++], "LAP", racehud::RunningCs(sv, m.lapStart), false, cmdui::TEXT);
		Say(c[n++], "BEST", m.bestCs, m.bestCs <= 0, cmdui::PURPLE);
		if (!out && m.limitEnd > 0)
		{
			const int left = racehud::RunningCs(m.limitEnd, sv);
			Say(c[n++], "LEFT", left, false, left < 1000 ? cmdui::BAD : cmdui::WARN);
		}
		if (!out && m.state == RACE_FINISHED && m.t0 > 0)
			Say(c[n++], "ENDS", racehud::RunningCs(m.t0, sv), false, cmdui::WARN);
		Rows(c, n);
	}
	void RallyClocks(const RallyModel& rm)
	{
		const bool started = Racing() && m.raceStart > 0 && sv >= m.raceStart;
		Clock c[4];
		int n = 0;
		Say(c[n++], "TOTAL TIME", started ? racehud::RunningCs(sv, m.raceStart) : 0, !started, cmdui::TEXT);
		if (started && racehud::LastLapShown(sv - m.lapStart, rm.lastLapCs))
		{
			Say(c[n], "CURRENT LAP", rm.lastLapCs, false, cmdui::ORANGE);
			c[n++].lit = racehud::LastLapLit(now);
		}
		else
			Say(c[n++], "CURRENT LAP", started && m.lapStart > 0 ? racehud::RunningCs(sv, m.lapStart) : 0, !(started && m.lapStart > 0), cmdui::TEXT);
		Say(c[n++], "BEST LAP", m.bestCs, m.bestCs <= 0, cmdui::PURPLE);
		// the time left, as RallyPainter::TimeLeft has it
		if (m.state == RACE_FINISHED && m.t0 > 0 && sv > m.t0 - 30)
			Say(c[n++], "TIME LEFT", racehud::RunningCs(m.t0, sv), false, cmdui::BAD);
		else if (m.limitEnd > 0 && started)
			Say(c[n++], "TIME LEFT", racehud::RunningCs(m.limitEnd, sv), false, cmdui::BAD);
		else if (m.limitLen > 0 && !started && (m.state == RACE_WAITING || m.state == RACE_COUNTDOWN))
			Say(c[n++], "TIME LEFT", (int)(m.limitLen * 100.0f), false, cmdui::BAD);
		Rows(c, n);
	}

	// ---- bottom right: the dial ----
	// A ring of segments open at the foot; lit: how much of it, red: from where a lit one is red (over 1: never).
	void Ring(float cx, float cy, float r, float lit, cmdui::Rgb c, float red)
	{
		const int n = 30;
		const float from = 140.0f, sweep = 260.0f / n, wide = ui.S(11);
		for (int i = 0; i < n; i++)
		{
			const float a = from + i * sweep, mid = (i + 0.5f) / n;
			const bool on = mid <= lit;
			ui.Arc(cx, cy, r, a + 1.2f, a + sweep - 1.2f, wide, on ? (mid >= red ? cmdui::BAD : c) : (mid >= red ? cmdui::Mix(cmdui::LINE, cmdui::BAD, 0.35f) : cmdui::LINE), 255);
		}
	}
	void DialBack(float r, float& cx, float& cy)
	{
		const float R = r + ui.S(14);
		cx = SW - ui.S(EDGE_X) - R, cy = SH - ui.S(EDGE_X) - R;
		dial.x = cx - R, dial.y = cy - R, dial.w = dial.h = 2 * R;
		ui.Circle(cx, cy, R, cmdui::BG, ui.Ground(214));
		ui.Arc(cx, cy, R, 0, 180, ui.Hair(), cmdui::EDGE, 230); // in halves: an arc has 64 points at most
		ui.Arc(cx, cy, R, 180, 360, ui.Hair(), cmdui::EDGE, 230);
	}
	void Speed()
	{
		const float top = m.topSpeed > 100 ? m.topSpeed : racehud::TOP_SPEED, r = ui.S(88);
		const bool back = m.speed < -20;
		float cx, cy;
		DialBack(r, cx, cy);
		const cmdui::Rgb c = SlipCol(m.slip);
		Ring(cx, cy, r, ClampF(fabsf(m.gauge) / top, 0, 1), c, 2);
		char t[16];
		snprintf(t, sizeof(t), "%d", ClampI(racehud::SpeedShown(m.speed, m.speedUnits, m.speedFloor), 0, 999));
		ui.Text(cx, cy - ui.S(4), t, cmdui::F_MONO, 66, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true);
		ui.Text(cx, cy + ui.S(42), back ? "REVERSE" : "KM/H", cmdui::F_DISPLAY, 13, back ? cmdui::WARN : cmdui::MUTED, 255, cmdui::AL_CENTRE, 2, true, false);
		if (m.slip > 0.15f) // the slip, also under the number
			ui.Rect(cx - ui.S(30), cy + ui.S(58), ui.S(60), fmaxf(2, ui.S(4)), c, 255);
	}
	void RallySpeed(const RallyModel& rm, float rpm)
	{
		const float r = ui.S(96);
		float cx, cy;
		DialBack(r, cx, cy);
		if (rm.third) // from inside, the car's own dashboard has them
			Ring(cx, cy, r, Revs(rpm), cmdui::PURPLE, REV_RED);
		char t[16];
		snprintf(t, sizeof(t), "%d", racehud::RallySpeedShown(rm.speed3d));
		ui.Text(cx, cy - ui.S(16), t, cmdui::F_MONO, 66, cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true);
		ui.Text(cx, cy + ui.S(20), "KM/H", cmdui::F_DISPLAY, 12, cmdui::MUTED, 255, cmdui::AL_CENTRE, 2, true, false);
		if (rm.reversing || rm.gear == 0)
			snprintf(t, sizeof(t), "%s", rm.reversing ? "R" : "N");
		else
			snprintf(t, sizeof(t), "%d", ClampI(rm.gear, 0, 99));
		const float gw = ui.S(48), gh = ui.S(42), gy = cy + ui.S(38);
		const cmdui::Rgb gc = rm.reversing ? cmdui::WARN : cmdui::ORANGE;
		kit.Slab(cx - gw / 2, gy, gw, gh, 7, cmdui::RAISED, 235, &gc, 255);
		ui.Text(cx, gy + gh / 2, t, cmdui::F_MONO, 32, gc, 255, cmdui::AL_CENTRE, 0, true, false);
	}

	// ---- bottom left: the lap's line from above, the checkpoints, the racers ----
	void Map()
	{
		if (!racehud::MapShown(m))
			return;
		const float size = floorf(ui.S(MAP)), x = floorf(ui.S(EDGE_X)), y = floorf(SH - ui.S(EDGE_X) - size);
		const int pad = ui.Si(18);
		const racehud::MapFit f = racehud::FitMap(m.line, m.linePoints, (int)x + pad, (int)y + pad, (int)size - 2 * pad, (int)size - 2 * pad);
		if (!f.valid)
			return;
		map.x = x, map.y = y, map.w = map.h = size;
		Plate(map, 14);
		cmdui::Pt p[racehud::MAX_LINE];
		int n = 0;
		for (int i = 0; i < m.linePoints; i++) // points nearer than a pixel and a half to the last add nothing to the line
		{
			int px, py;
			racehud::MapPoint(f, m.line[i].x, m.line[i].y, px, py);
			const float X = px + 0.5f, Y = py + 0.5f;
			if (n && fabsf(p[n - 1].x - X) + fabsf(p[n - 1].y - Y) < 2)
				continue;
			p[n].x = X, p[n++].y = Y;
		}
		if (n >= 3)
		{
			ui.Stroke(p, n, fmaxf(5, ui.S(9)), cmdui::EDGE, 255, true);
			ui.Stroke(p, n, fmaxf(2, ui.S(4)), cmdui::TEXT, 255, true);
		}
		for (int i = m.cpPoints - 1; i >= 0; i--)
		{
			int px, py;
			racehud::MapPoint(f, m.cps[i].x, m.cps[i].y, px, py);
			const float X = px + 0.5f, Y = py + 0.5f;
			if (i == 0) // the start and finish: a chequered square
			{
				const float s = fmaxf(3, floorf(ui.S(5)));
				ui.Rect(X - s - 1, Y - s - 1, 2 * s + 2, 2 * s + 2, cmdui::VOIDC, 255);
				ui.Rect(X - s, Y - s, s, s, cmdui::WHITE, 255);
				ui.Rect(X, Y, s, s, cmdui::WHITE, 255);
			}
			else
				Diamond(X, Y, ui.S(6), cmdui::PURPLE);
		}
		if (!DotsFresh())
			return;
		for (int pass = 0; pass < 3; pass++) // the others, then the first, then the player
			for (int i = 0; i < m.dotCount && i < racehud::MAX_DOTS; i++)
			{
				const Dot& d = m.dots[i];
				const bool own = d.index == m.local, first = d.place == 1 && !own;
				if ((pass == 2) != own || (!own && (pass == 1) != first))
					continue;
				int px, py;
				racehud::MapPoint(f, d.x, d.y, px, py);
				const float r = ui.S(own ? 7.5f : 5.5f);
				ui.Circle(px + 0.5f, py + 0.5f, r + fmaxf(1, ui.S(2)), cmdui::VOIDC, 255);
				ui.Circle(px + 0.5f, py + 0.5f, r, own ? cmdui::GOOD : (first ? cmdui::WARN : cmdui::NEUTRAL), d.finished || d.retired ? 130 : 255);
			}
	}
	void Diamond(float x, float y, float r, cmdui::Rgb c)
	{
		const float b = r + fmaxf(1, ui.S(2));
		const cmdui::Pt o[4] = {{x, y - b}, {x + b, y}, {x, y + b}, {x - b, y}}, q[4] = {{x, y - r}, {x + r, y}, {x, y + r}, {x - r, y}};
		ui.Poly(o, 4, cmdui::VOIDC, 255);
		ui.Poly(q, 4, c, 255);
	}
	// The plate under a map's own picture (128 pixels square, as HL Rally draws it).
	void PictureBack(float x, float y)
	{
		const float e = 7;
		map.x = x - e, map.y = y - e, map.w = map.h = 128 + 2 * e;
		kit.Slab(map.x, map.y, map.w, map.h, 8, cmdui::BG, 214, &cmdui::EDGE, 230);
	}

	// ---- top centre: what comes and goes ----
	float topY = 0; // where the next one stands
	void Grow(float x, float y, float w, float h)
	{
		if (top.w <= 0)
		{
			top.x = x, top.y = y, top.w = w, top.h = h;
			return;
		}
		const float r = fmaxf(top.x + top.w, x + w), b = fmaxf(top.y + top.h, y + h);
		top.x = fminf(top.x, x), top.y = fminf(top.y, y), top.w = r - top.x, top.h = b - top.y;
	}
	void Strip(const char* text, const char* icon, cmdui::Rgb c, float px)
	{
		const float w = ui.TextW(text, cmdui::F_DISPLAY, px, 2) + ui.S(68), h = ui.S(px + 20), x = SW / 2 - w / 2, y = topY;
		kit.SlabGlow(x, y, w, h, 8, c, 80, 7);
		kit.Slab(x, y, w, h, 8, cmdui::BG, 226);
		kit.Slab(x, y, w, h, 8, c, 46, &c, 255);
		ui.Icon(icon, x + ui.S(13), y + h / 2 - ui.S(12), ui.S(24), c);
		ui.Text(x + ui.S(46), y + h / 2, text, cmdui::F_DISPLAY, px, cmdui::TEXT, 255, cmdui::AL_LEFT, 2, true);
		Grow(x, y, w, h);
		topY = y + h + ui.S(8);
	}
	void StartLights()
	{
		if (!m.haveState)
			return;
		if (m.state == RACE_WAITING)
		{
			const int left = m.t0 > 0 ? (int)ceilf(m.t0 - sv) : 0;
			if (left <= 0 || left > 999)
				return;
			char t[40];
			snprintf(t, sizeof(t), "RACE STARTS IN %d", left);
			Strip(t, "clock", cmdui::WARN, 17);
			return;
		}
		const racehud::Lamps l = racehud::LampState(m.state, m.t0 - sv, m.countdown, sv - m.t0);
		if (!l.show)
			return;
		const cmdui::Rgb red = {240, 56, 48}, off = {70, 22, 26}, green = {84, 232, 112}; // lamps are lamps, whatever colour the panels have
		const float r = ui.S(15), step = ui.S(46), w = 5 * step + ui.S(20), h = ui.S(52), x = SW / 2 - w / 2, y = topY;
		Box b;
		b.x = x, b.y = y, b.w = w, b.h = h;
		Plate(b);
		for (int i = 0; i < 5; i++)
		{
			const bool on = l.green || i < l.reds;
			const cmdui::Rgb c = l.green ? green : (on ? red : off);
			const float cx = SW / 2 + (i - 2) * step, cy = y + h / 2;
			if (on)
			{
				ui.Circle(cx, cy, r + ui.S(6), c, 40);
				ui.Circle(cx, cy, r + ui.S(3), c, 60);
			}
			ui.Circle(cx, cy, r, c, 255);
			ui.Arc(cx, cy, r, 0, 360, ui.Hair(), cmdui::VOIDC, 255);
		}
		char t[8];
		snprintf(t, sizeof(t), "%d", ClampI(l.number, 0, 99));
		ui.Text(SW / 2, y + h + ui.S(42), l.green ? "GO!" : t, l.green ? cmdui::F_DISPLAY : cmdui::F_MONO, l.green ? 50.0f : 78.0f, l.green ? green : red, 255, cmdui::AL_CENTRE, l.green ? 3.0f : 0.0f, true);
		Grow(x, y, w, h + ui.S(76));
		topY = y + h + ui.S(84);
	}
	void Notes()
	{
		if ((m.flags & RACE_SF_WRONGWAY) != 0)
		{
			const float y = topY;
			if (fmodf(now, 0.6f) < 0.4f)
				Strip("WRONG WAY", "alert", cmdui::BAD, 26);
			topY = y + ui.S(54); // the note under it stays where it is while this blinks
		}
		if (m.noteKind == 0 || now < m.noteAt - 0.5f)
			return;
		const float life = m.noteKind == RACE_NOTE_FINISH ? 5.0f : (m.noteKind == RACE_NOTE_OUTOFTIME ? 4.0f : 3.0f), age = now - m.noteAt;
		if (age >= life)
			return;
		ui.Fade(ClampF((life - age) / racehud::NOTE_FADE, 0, 1));
		char head[48] = {}, value[24] = {}, beside[24] = {};
		cmdui::Rgb hc = cmdui::MUTED, bc = cmdui::TEXT;
		bool before = false; // the word stands before the time
		switch (m.noteKind)
		{
		case RACE_NOTE_CHECKPOINT:
		case RACE_NOTE_LAP:
			if (m.noteKind == RACE_NOTE_CHECKPOINT)
				snprintf(head, sizeof(head), "CHECKPOINT %d/%d", m.noteA, m.noteB);
			else if (m.noteFlags & RACE_NF_BEST)
				snprintf(head, sizeof(head), "LAP %d/%d  /  BEST LAP", m.noteA, m.noteB), hc = cmdui::PURPLE;
			else
				snprintf(head, sizeof(head), "LAP %d/%d", m.noteA, m.noteB);
			racehud::FormatTime(value, sizeof(value), m.noteTime);
			if (m.noteFlags & RACE_NF_DIFF)
			{
				racehud::FormatDiff(beside, sizeof(beside), m.noteDiff);
				bc = m.noteDiff <= 0 ? cmdui::GOOD : cmdui::BAD;
			}
			break;
		case RACE_NOTE_FINISH:
			snprintf(head, sizeof(head), "FINISHED"), hc = cmdui::GOOD;
			racehud::Ordinal(beside, sizeof(beside), m.noteA);
			racehud::FormatTime(value, sizeof(value), m.noteTime);
			bc = m.noteA == 1 ? cmdui::WARN : cmdui::TEXT, before = true;
			break;
		case RACE_NOTE_OUTOFTIME: Strip("OUT OF TIME", "clock", cmdui::BAD, 26); break;
		default: break;
		}
		if (value[0])
		{
			const float vw = (float)ui.TextW(value, cmdui::F_MONO, 42), bw = beside[0] ? ui.TextW(beside, cmdui::F_MONO, 28) + ui.S(16) : 0;
			const float w = fmaxf(vw + bw, (float)ui.TextW(head, cmdui::F_DISPLAY, 14, 1.5f)) + ui.S(44), h = ui.S(82), x = SW / 2 - w / 2, y = topY;
			Box b;
			b.x = x, b.y = y, b.w = w, b.h = h;
			Plate(b);
			ui.Text(SW / 2, y + ui.S(19), head, cmdui::F_DISPLAY, 14, hc, 255, cmdui::AL_CENTRE, 1.5f, true, false);
			const float left = SW / 2 - (vw + bw) / 2, my = y + ui.S(52);
			ui.Text(before ? left + bw : left, my, value, cmdui::F_MONO, 42, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
			ui.Text(before ? left : left + vw + ui.S(16), my, beside, cmdui::F_MONO, 28, bc, 255, cmdui::AL_LEFT, 0, true);
			Grow(x, y, w, h);
		}
		ui.Fade(1);
	}

	// ---- the results: the race is over, there is no road to see ----
	void Results()
	{
		const int most = racehud::TABLE_ROWS, n = m.rowCount < most ? m.rowCount : most;
		int own = -1;
		for (int i = 0; i < m.rowCount && i < racehud::MAX_ROWS; i++)
			if (m.rows[i].index == m.local)
				own = i;
		const float rowH = floorf(ui.S(36)), w = fminf(ui.S(820), SW - ui.S(32)), h = ui.S(104) + n * rowH + ui.S(16), x = floorf(SW / 2 - w / 2), y = floorf(fmaxf(ui.S(24), (SH - h) / 2 - ui.S(30)));
		kit.Panel(x, y, w, h, 16);
		ui.Text(x + ui.S(24), y + ui.S(32), "RACE RESULTS", cmdui::F_DISPLAY, 22, cmdui::TEXT, 255, cmdui::AL_LEFT, 3, true);
		const float cPlace = x + ui.S(64), cName = x + ui.S(84), cBest = x + w - ui.S(26), cTime = cBest - ui.S(160), hy = y + ui.S(74);
		ui.Text(cPlace, hy, "POS", cmdui::F_DISPLAY, 13, cmdui::MUTED, 255, cmdui::AL_RIGHT, 1, true, false);
		ui.Text(cName, hy, "DRIVER", cmdui::F_DISPLAY, 13, cmdui::MUTED, 255, cmdui::AL_LEFT, 1, true, false);
		ui.Text(cTime, hy, "TIME", cmdui::F_DISPLAY, 13, cmdui::MUTED, 255, cmdui::AL_RIGHT, 1, true, false);
		ui.Text(cBest, hy, "BEST LAP", cmdui::F_DISPLAY, 13, cmdui::MUTED, 255, cmdui::AL_RIGHT, 1, true, false);
		ui.Rect(x + ui.S(16), y + ui.S(92), w - ui.S(32), 1, cmdui::LINE, 255);
		ui.Rect(x + ui.S(16), y + ui.S(92), ui.S(18), 1, cmdui::ORANGE, 220);
		float ry = y + ui.S(100);
		for (int i = 0; i < n; i++, ry += rowH)
		{
			const Row& r = m.rows[i == n - 1 && own >= n ? own : i];
			const bool mine = r.index == m.local, first = r.place == 1;
			const float rx = x + ui.S(16), rw = w - ui.S(32), mid = ry + (rowH - 2) / 2;
			if (mine)
			{
				ui.Rect(rx, ry, rw, rowH - 2, cmdui::PURPLE_DEEP, 235);
				ui.Rect(rx, ry, fmaxf(2, ui.S(4)), rowH - 2, cmdui::ORANGE, 255);
			}
			else
				ui.Rect(rx, ry, rw, rowH - 2, cmdui::SURFACE, ui.Ground(i & 1 ? 110 : 190));
			char t[32];
			snprintf(t, sizeof(t), "%d", r.place);
			ui.Text(cPlace, mid, t, cmdui::F_MONO, 24, first ? cmdui::WARN : cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true, false);
			float nameEnd;
			if (r.flags & RACE_RF_FINISHED)
			{
				racehud::FormatTime(t, sizeof(t), r.total);
				ui.Text(cTime, mid, t, cmdui::F_MONO, 23, first ? cmdui::WARN : cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true, false);
				nameEnd = cTime - ui.TextW(t, cmdui::F_MONO, 23);
			}
			else
			{
				snprintf(t, sizeof(t), "%s  LAP %d/%d", (r.flags & RACE_RF_RETIRED) ? "OUT" : "DNF", r.lap, m.rowLaps);
				ui.Text(cTime, mid, t, cmdui::F_BODY_BOLD, 20, cmdui::BAD, 255, cmdui::AL_RIGHT, 0, true, false);
				nameEnd = cTime - ui.TextW(t, cmdui::F_BODY_BOLD, 20);
			}
			char fit[48];
			ui.Fit(fit, sizeof(fit), r.name[0] ? r.name : "?", cmdui::F_BODY_BOLD, 22, nameEnd - ui.S(14) - cName);
			ui.Text(cName, mid, fit, cmdui::F_BODY_BOLD, 22, cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true, false);
			if (r.best > 0)
				racehud::FormatTime(t, sizeof(t), r.best);
			ui.Text(cBest, mid, r.best > 0 ? t : "-:--.--", cmdui::F_MONO, 23, mine ? cmdui::TEXT : (r.best > 0 ? cmdui::PURPLE : cmdui::FAINT), 255, cmdui::AL_RIGHT, 0, true, false);
		}
	}

	void Paint()
	{
		topY = ui.S(22);
		if (racehud::ResultsShown(m, now))
		{
			Results();
			return;
		}
		StartLights();
		if (!racehud::IsRacing(m, now))
			return;
		Place();
		Clocks();
		Map();
		Speed();
		Notes();
	}
	// mapPicture: the map has a picture of its own, drawn by the caller over PictureBack with the racers' squares
	void PaintRally(const RallyModel& rm, float rpm, bool mapPicture)
	{
		RallySpeed(rm, rpm);
		if (racehud::IsRacing(m, now))
		{
			RallyPlace(rm);
			RallyClocks(rm);
		}
		if (!mapPicture)
			Map();
	}
};
} // namespace racehud2
// ---- end H9 race and rally HUD, UI v2 ----------------------------------------------------------------------------------------------------------
