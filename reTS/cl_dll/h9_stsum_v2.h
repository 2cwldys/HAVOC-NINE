// ---- H9 Strategy: the match's summary (docs\STRATEGY.txt 13.4) ------------------------------------------------------------------------------
// As a match ends, one panel in the middle of the screen says who won and why, both sides' numbers, the best three of each side and what the
// player did himself. ts_strategy.sma (sum_send) sends it once, as H9StNote op 22 in parts:
//   part 0       byte 22, byte 0, byte the winner (0 a draw), byte his own side (0 none), byte the rules (1 by tickets), byte seconds it stays,
//                short seconds played, byte sides (2 to 4), then for each: short tickets, byte zones, short kills, byte buildings lost, byte
//                vehicles lost; byte his kills, deaths, zones taken, his place in his side (0 none) and how many it has; string why
//   part 1 to 4  byte 22, byte the side, byte how many (0 to 3), then for each: byte kills, deaths, zones taken, byte 1 himself, string name
//
// Pure, as h9_cmdui.h: tests\render_sthud_v2.cpp draws it, tests\stnote_test.cpp reads its messages. h9_sthud.cpp is the engine's part.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"
#include "h9_stnote_calc.h"
#include "h9_strategy_calc.h"

namespace h9stsum
{
const int OP_SUMMARY = 22;
const int BEST = 3;

struct Side
{
	int tickets = 0, zones = 0, kills = 0, buildings = 0, vehicles = 0;
};
struct Man
{
	int kills = 0, deaths = 0, zones = 0;
	bool me = false;
	char name[32] = {};
};
const int TAIL = 12; // seconds it waits at most for that word
struct Summary
{
	bool have = false, score = false;
	int winner = 0, own = 0, hold = 0, secs = 0, sides = 2;
	Side side[5];
	Man me;
	int place = 0, of = 0;
	char why[96] = {};
	int n[5] = {};
	Man best[5][BEST];
	float at = -1000.0f;
	bool ended = false; // the server has left the match's end
	// for the seconds told, and on until the server says the end is over: the round's own end comes after them, and an empty field stood there
	bool Shown(float now) const { return have && now >= at && now - at < (ended ? hold : hold + TAIL); }
};

inline bool Parse(const void* buf, int size, float now, Summary& io)
{
	if (!buf || size <= 0 || size > h9note::MSG_MAX)
		return false;
	h9note::Reader r(buf, size);
	if (r.Byte() != OP_SUMMARY)
		return false;
	auto word = [&r]() { const int v = r.Byte(); return v | (r.Byte() << 8); };
	const int part = r.Byte();
	if (!r.ok || part > 4)
		return false;
	if (part)
	{
		const int n = r.Byte();
		if (!r.ok || n > BEST || !io.have)
			return false;
		Man m[BEST];
		for (int i = 0; i < n; i++)
		{
			m[i].kills = r.Byte(), m[i].deaths = r.Byte(), m[i].zones = r.Byte(), m[i].me = r.Byte() != 0;
			r.Str(m[i].name, sizeof(m[i].name));
		}
		if (!r.ok)
			return false;
		io.n[part] = n;
		for (int i = 0; i < n; i++)
			io.best[part][i] = m[i];
		return true;
	}
	Summary s;
	s.winner = r.Byte(), s.own = r.Byte(), s.score = r.Byte() == 1, s.hold = r.Byte(), s.secs = word(), s.sides = r.Byte();
	if (r.ok && s.hold == 0 && s.sides == 0)
	{
		io.ended = true;
		return true;
	}
	if (!r.ok || s.sides < 2 || s.sides > 4 || s.winner > s.sides || s.own > s.sides || s.hold > 60)
		return false;
	for (int k = 1; k <= s.sides; k++)
	{
		Side& d = s.side[k];
		d.tickets = word(), d.zones = r.Byte(), d.kills = word(), d.buildings = r.Byte(), d.vehicles = r.Byte();
	}
	s.me.kills = r.Byte(), s.me.deaths = r.Byte(), s.me.zones = r.Byte(), s.place = r.Byte(), s.of = r.Byte();
	r.Str(s.why, sizeof(s.why));
	if (!r.ok)
		return false;
	s.have = true, s.at = now;
	io = s;
	return true;
}

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	explicit Painter(cmdui::Ui& u) : ui(u), kit(u) {}

	// top: the first free pixel under what stands at the top of the screen. Two sides have a half of the panel each, more a column each.
	void Draw(const Summary& s, const h9st::Model& m, float now, float top)
	{
		using namespace cmdui;
		// a small screen makes everything small (0.71 at 1024 x 768): nothing else is on it now, so this is drawn as large as it fits, up to 1080p's size
		const float was = ui.Scale(), base = s.sides > 2 ? 1240.0f : 900.0f, tall = 510.0f;
		// between the radar and the two clusters at the bottom, which stay
		const float over = fmaxf(top, ui.S(240)), under = ui.S(140);
		const float fits = fminf(1.0f, fminf((ui.G().Width() - 24) / base, (ui.G().Height() - over - under - 12) / tall));
		if (fits > was)
			ui.ScaleTo(fits);
		const float W = fminf(ui.S(base), ui.G().Width() - ui.S(24)), H = ui.S(tall), x = (ui.G().Width() - W) / 2;
		const float y = fmaxf(top + ui.S(10), fminf(ui.S(190), ui.G().Height() - H - under)), cx = x + W / 2, pad = ui.S(28);
		const bool won = s.winner && s.own == s.winner, lost = s.winner && s.own && !won;
		const Rgb tone = won ? GOOD : (lost ? BAD : WARN);
		char t[160], who[40];
		kit.SlabGlow(x, y, W, H, 14, tone, 60, 10);
		kit.Panel(x, y, W, H, 14, 244);
		const char* head = won ? "VICTORY" : (lost ? "DEFEAT" : (s.winner ? "MATCH OVER" : "DRAW"));
		ui.Text(cx, y + ui.S(38), head, F_DISPLAY, 44, tone, 255, AL_CENTRE, 6, true, true);
		snprintf(who, sizeof(who), "%s", s.winner ? h9st::SideName(m, s.winner) : "Nobody");
		snprintf(t, sizeof(t), "%s %s: %s", who, "won", s.why);
		ui.Text(cx, y + ui.S(80), t, F_BODY_BOLD, 22, TEXT, 255, AL_CENTRE, 0, true, false, W - 2 * pad);

		// each side: its name, its numbers, its best three
		const float colW = (W - 2 * pad + ui.S(24)) / s.sides, cw = colW - ui.S(24);
		for (int k = 1; k <= s.sides; k++)
		{
			const float sx = x + pad + (k - 1) * colW, ex = sx + cw;
			const Rgb c = SideCol(k);
			float yy = y + ui.S(106);
			ui.Rect(sx, yy, cw, ui.S(34), c, k == s.own ? 64 : 34);
			ui.Rect(sx, yy, ui.S(4), ui.S(34), c, 255);
			ui.Text(sx + ui.S(14), yy + ui.S(17), h9st::SideName(m, k), F_BODY_BOLD, 21, TEXT, 255, AL_LEFT, 0, true, false, cw - ui.S(90));
			if (k == s.winner)
				ui.Text(ex - ui.S(10), yy + ui.S(17), "WON", F_DISPLAY, 15, GOOD, 255, AL_RIGHT, 1.5f, true);
			yy += ui.S(54);
			auto row = [&](const char* what, int v, bool main = false) { // main: what the match was about
				ui.Text(sx + ui.S(4), yy, what, main ? F_BODY_BOLD : F_BODY, 19, main ? TEXT : MUTED, 255, AL_LEFT, 0, true, false);
				snprintf(t, sizeof(t), "%d", v);
				ui.Text(ex - ui.S(4), yy, t, F_MONO, main ? 26 : 20, main && k == s.winner ? GOOD : TEXT, 255, AL_RIGHT, 0, true, false);
				yy += ui.S(25);
			};
			if (s.score)
				row("Tickets left", s.side[k].tickets, true);
			row("Zones held", s.side[k].zones);
			row("Kills", s.side[k].kills);
			row("Buildings lost", s.side[k].buildings);
			row("Vehicles lost", s.side[k].vehicles);
			yy = y + ui.S(300);
			ui.Rect(sx, yy - ui.S(16), cw, 1, LINE, 255);
			const float z = ex - ui.S(4), d = z - ui.S(62), kx = d - ui.S(72);
			ui.Text(sx + ui.S(4), yy, "BEST", F_DISPLAY, 12, PURPLE, 255, AL_LEFT, 2, true, false);
			ui.Text(kx, yy, "KILLS", F_DISPLAY, 11, MUTED, 255, AL_RIGHT, 1, true, false);
			ui.Text(d, yy, "DEATHS", F_DISPLAY, 11, MUTED, 255, AL_RIGHT, 1, true, false);
			ui.Text(z, yy, "ZONES", F_DISPLAY, 11, MUTED, 255, AL_RIGHT, 1, true, false);
			for (int i = 0; i < s.n[k]; i++)
			{
				const Man& b = s.best[k][i];
				yy += ui.S(25);
				if (b.me)
					ui.Rect(sx, yy - ui.S(12), cw, ui.S(24), ORANGE, 40);
				char fit[40];
				ui.Fit(fit, sizeof(fit), b.name, F_BODY_BOLD, 19, kx - sx - ui.S(48));
				ui.Text(sx + ui.S(4), yy, fit, F_BODY_BOLD, 19, b.me ? ORANGE_HOT : TEXT, 255, AL_LEFT, 0, true, false);
				const int v[3] = {b.kills, b.deaths, b.zones};
				const float at[3] = {kx, d, z};
				for (int q = 0; q < 3; q++)
					snprintf(t, sizeof(t), "%d", v[q]), ui.Text(at[q], yy, t, F_MONO, 18, TEXT, 255, AL_RIGHT, 0, true, false);
			}
		}
		// his own figures, and what comes next
		const float fy = y + H - ui.S(56), by = y + ui.S(396), bh = ui.S(64);
		if (s.place > 0)
		{
			ui.Rect(x + pad, by, W - 2 * pad, bh, ORANGE, 34);
			ui.Rect(x + pad, by, ui.S(4), bh, ORANGE, 255);
			ui.Text(x + pad + ui.S(20), by + bh / 2, "YOU", F_DISPLAY, 24, ORANGE_HOT, 255, AL_LEFT, 3, true, false);
			const char* what[4] = {s.me.kills == 1 ? "KILL" : "KILLS", s.me.deaths == 1 ? "DEATH" : "DEATHS", s.me.zones == 1 ? "ZONE TAKEN" : "ZONES TAKEN", "PLACE IN YOUR SIDE"};
			const int v[3] = {s.me.kills, s.me.deaths, s.me.zones};
			const float from = x + pad + ui.S(120), step = (W - 2 * pad - ui.S(130)) / 4;
			for (int i = 0; i < 4; i++)
			{
				const float mid = from + step * (i + 0.5f);
				if (i < 3)
					snprintf(t, sizeof(t), "%d", v[i]);
				else
					snprintf(t, sizeof(t), "%d of %d", s.place, s.of);
				ui.Text(mid, by + ui.S(24), t, F_MONO, 32, TEXT, 255, AL_CENTRE, 0, true, false);
				ui.Text(mid, by + ui.S(50), what[i], F_DISPLAY, 12, MUTED, 255, AL_CENTRE, 1, true, false);
			}
		}
		const int left = (int)fmaxf(0.0f, s.hold - (now - s.at));
		snprintf(t, sizeof(t), left > 0 ? "The match took %d:%02d. Back to the lobby in %d." : "The match took %d:%02d. Back to the lobby.", s.secs / 60, s.secs % 60, left);
		ui.Text(cx, fy + ui.S(32), t, F_BODY, 18, MUTED, 255, AL_CENTRE, 0, true, false, W - 2 * pad);
		ui.ScaleTo(was);
	}
};
} // namespace h9stsum
// ---- end H9 Strategy summary -----------------------------------------------------------------------------------------------------------------
