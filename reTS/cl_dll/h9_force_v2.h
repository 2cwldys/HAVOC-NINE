// ---- H9 Strategy: the commander's FORCE WAVE button --------------------------------------------------------------------------------------------
// He pays, and everybody of his side who waits comes back at once; then it cools down. It stands beside the next wave's clock while he is in the
// command view: price, how many wait, a ring that fills as it cools down, the reason when it is refused. Dear, so it wants a second press within
// CONFIRM_SECS. The server sends its state (H9StNote op 14) to the side's commander on every change and checks the command again.
// Pure: tests\render_cmdhud_v2.cpp draws it.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"
#include "h9_stnote_calc.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace h9force
{
const int OP_FORCE = 14; // byte flags (F_*), short price / 10, short seconds left, short seconds of a cooldown, byte waiting, string why not
const int F_HAVE = 1, F_READY = 2;
const float CONFIRM_SECS = 3.0f;

struct State
{
	bool have = false, ready = false;
	int price = 0, left = 0, period = 0, waiting = 0;
	char why[64] = {};
	float at = 0;        // the client's clock when it came
	float armed = -1000; // the first press
	int Left(float now) const { return left > 0 ? (int)fmaxf(0.0f, ceilf(left - fmaxf(0.0f, now - at))) : 0; }
	bool Armed(float now) const { return ready && now >= armed && now - armed < CONFIRM_SECS; }
};

inline bool Parse(const void* buf, int size, State& st)
{
	if (!buf || size <= 0 || size > h9note::MSG_MAX)
		return false;
	h9note::Reader r(buf, size);
	if (r.Byte() != OP_FORCE)
		return false;
	auto word = [&r]() { const int lo = r.Byte(); return lo | (r.Byte() << 8); };
	State s;
	const int flags = r.Byte();
	s.have = (flags & F_HAVE) != 0;
	s.ready = s.have && (flags & F_READY) != 0;
	s.price = word() * 10;
	s.left = word();
	s.period = word();
	s.waiting = r.Byte();
	r.Str(s.why, (int)sizeof(s.why));
	if (!r.ok || (flags & ~3) || s.left > 32767 || s.period > 32767)
		return false;
	s.armed = st.armed;
	st = s;
	return true;
}

struct Box
{
	float x = 0, y = 0, w = 0, h = 0;
	bool Has(int px, int py) const { return w > 0 && px >= x && px < x + w && py >= y && py < y + h; }
};

inline Box Draw(cmdui::Ui& ui, const State& s, float x, float y, bool hot, float now)
{
	Box b;
	if (!s.have)
		return b;
	cmdui::Kit kit(ui);
	b.x = x, b.y = y, b.w = ui.S(330), b.h = ui.S(64);
	const int left = s.Left(now);
	const bool on = s.ready, armed = s.Armed(now);
	const cmdui::Rgb edge = armed ? cmdui::ORANGE : (on && hot ? cmdui::PURPLE : cmdui::EDGE);
	kit.Slab(x, y, b.w, b.h, 8, armed ? cmdui::RAISED : cmdui::BG, 236, &edge, 255);
	// the ring: full when it may be used, filling while it cools down
	const float cx = x + ui.S(34), cy = y + b.h / 2, r = ui.S(20), t = fmaxf(2, ui.S(3));
	ui.Arc(cx, cy, r, 0, 360, t, cmdui::LINE, 255);
	const float full = left > 0 ? (s.period > 0 ? 1.0f - fminf(1.0f, (float)left / s.period) : 0.0f) : 1.0f;
	if (full > 0.01f)
		ui.Arc(cx, cy, r, -90, -90 + 360 * full, t, on ? cmdui::ORANGE : cmdui::FAINT, 255);
	char l[80];
	if (left > 0)
	{
		snprintf(l, sizeof(l), "%d:%02d", left / 60, left % 60);
		ui.Text(cx, cy, l, cmdui::F_MONO, 13, cmdui::WARN, 255, cmdui::AL_CENTRE, 0, true);
	}
	else
		ui.Icon("spawn", cx - ui.S(12), cy - ui.S(12), ui.S(24), on ? cmdui::ORANGE : cmdui::FAINT);
	const float tx = x + ui.S(68), end = x + b.w - ui.S(12);
	ui.Text(tx, y + ui.S(20), armed ? "PRESS AGAIN" : "FORCE WAVE", cmdui::F_DISPLAY, 14, on ? (armed ? cmdui::ORANGE : cmdui::TEXT) : cmdui::FAINT, 255, cmdui::AL_LEFT, 1.4f, true, false);
	kit.Keycap(end - ui.S(24), y + ui.S(7), "G", 24, on ? cmdui::ST_NORMAL : cmdui::ST_OFF);
	if (on || !s.why[0])
	{
		snprintf(l, sizeof(l), "\xA2%d", s.price);
		const float e = (float)ui.Text(tx, y + ui.S(45), l, cmdui::F_MONO, 19, on ? cmdui::WARN : cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
		snprintf(l, sizeof(l), "%d waiting", s.waiting);
		ui.Text(e + ui.S(14), y + ui.S(45), l, cmdui::F_BODY, 19, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false, end - e - ui.S(14));
	}
	else
		ui.Text(tx, y + ui.S(45), s.why, cmdui::F_BODY, 18, cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true, false, end - tx);
	return b;
}
} // namespace h9force
// ---- end H9 Strategy force wave ----------------------------------------------------------------------------------------------------------------
