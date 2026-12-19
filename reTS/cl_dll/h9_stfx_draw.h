// ---- H9 Strategy: the Orbital Lance and the pings on the radars, and the mark menu in the dot font ------------------------------------
// Over h9_strategy_draw.h's Painter, so the radar (top right), the commander's minimap and the window's map tab show them alike, and the
// previews are what the game draws: a strike's danger as a red ring that pulses while it warns (a cross at its middle, the seconds left beside
// it), each beam as a white flash where it lands, a ping as a cyan diamond with rings that pulse out as it comes. The mark menu the minimap's
// right click opens (h9_stfx_calc.h MarkMenu) in the view's own look. h9_stfx_calc.h has the shapes' arithmetic.
//
// No engine here.
#pragma once

#include "h9_stfx_calc.h"
#include "h9_strategy_draw.h"

namespace h9fx
{
using h9st::Painter;
using h9st::RadarBox;
using h9st::View;

// The strikes, beams and pings of fx on a radar disc b for view v at client time now; inside the disc only (things outside it are left out,
// a strike's ring is cut at the rim).
inline void DrawOnRadar(Painter& pt, const Fx& fx, const View& v, const RadarBox& b, float now)
{
	const int ps = b.radius >= 150 ? 3 : (b.radius >= 80 ? 2 : 1);
	const float k = b.radius / (v.range > 1.0f ? v.range : 1.0f);
	const int oldX = pt.clipX, oldY = pt.clipY, oldR = pt.clipR;
	pt.clipX = b.cx;
	pt.clipY = b.cy;
	pt.clipR = b.radius;
	for (int i = 0; i < MAX_STRIKES; i++)
	{
		const Strike& s = fx.strikes[i];
		if (!s.have)
			continue;
		float px, py;
		h9st::ToRadar(v, b, s.x, s.y, px, py);
		const float a = RingAlpha(s, now);
		const float rr = s.ring * k;
		const float r = rr > 3.0f * ps ? rr : 3.0f * ps;
		pt.Disc(px, py, r, RING_RED, (int)(60 * a));
		pt.Ring(px, py, r + 1, (float)ps + 1, pt.look.dark, (int)(160 * a));
		pt.Ring(px, py, r, (float)ps, RING_RED, (int)(255 * a));
		if (Warning(s, now))
		{
			const float c = ClosingRadius(s, now) * k;
			if (c > r + 1)
				pt.Ring(px, py, c, 1.0f, RING_RED, (int)(150 * a));
			// a cross at the middle, the seconds left beside it
			pt.Fill(h9st::RoundI(px - 3 * ps), h9st::RoundI(py - ps / 2.0f), 6 * ps, ps, RING_HOT, 255);
			pt.Fill(h9st::RoundI(px - ps / 2.0f), h9st::RoundI(py - 3 * ps), ps, 6 * ps, RING_HOT, 255);
			char left[8];
			snprintf(left, sizeof(left), "%d", (int)ceilf(WarnLeft(s, now)));
			pt.Text(h9st::RoundI(px + r + 5 * ps), h9st::RoundI(py), left, ps > 1 ? ps - 1 : 1, RING_HOT, 255);
		}
	}
	for (int i = 0; i < MAX_BEAMS; i++)
	{
		const Beam& bm = fx.beams[i];
		if (!bm.have)
			continue;
		const float age = now - bm.at, f = FlashAlpha(age), e = EmberAlpha(age);
		if (f <= 0.0f && e <= 0.0f)
			continue;
		float px, py;
		if (!h9st::ToRadar(v, b, bm.x, bm.y, px, py))
			continue;
		const float r = bm.blast * k;
		pt.Disc(px, py, (r > 2.0f * ps ? r : 2.0f * ps), BEAM_HALO, (int)(200 * (f > e ? f : e)));
		if (f > 0.0f)
			pt.Disc(px, py, (r > 2.0f * ps ? r : 2.0f * ps) * 0.5f, BEAM_CORE, (int)(255 * f));
	}
	for (int i = 0; i < MAX_PINGS; i++)
	{
		const Ping& p = fx.pings[i];
		if (!p.have)
			continue;
		const float age = now - p.at, a = PingAlpha(age);
		if (a <= 0.0f)
			continue;
		float px, py;
		if (!h9st::ToRadar(v, b, p.x, p.y, px, py))
			h9st::ClipToRim(b, 4.0f * ps, px, py);
		float pa;
		const float t = PingPulse(age, pa);
		if (pa > 0.0f)
			pt.Ring(px, py, 3.0f * ps + t * 12.0f * ps, (float)ps, PING_COL, (int)(220 * pa));
		pt.Diamond(px, py, 3.0f * ps + 1, pt.look.dark, (int)(200 * a));
		pt.Diamond(px, py, 3.0f * ps, PING_COL, (int)(255 * a));
	}
	pt.clipX = oldX;
	pt.clipY = oldY;
	pt.clipR = oldR;
}

// The mark menu in the dot font (the commander's view): a heading "MARK HERE", a row an item with its key or state at the right, the
// hovered row lit, greyed rows dim.
inline void DrawMenuDots(Painter& pt, const MarkMenu& m, int scale)
{
	if (!m.open)
		return;
	const int s = scale > 0 ? scale : 1, pad = 3 * s;
	pt.clipR = 0;
	pt.Fill(m.x - 1, m.y - 1, m.w + 2, m.H() + 2, pt.look.rail, 230);
	pt.Fill(m.x, m.y, m.w, m.H(), pt.look.dark, 235);
	pt.Fill(m.x, m.y, m.w, m.headH, pt.look.rail, 120);
	const char* head = "MARK HERE";
	pt.Text(m.x + pad + racehud::TextW(head, s) / 2, m.y + m.headH / 2, head, s, pt.look.lit, 255);
	for (int i = 0; i < m.n; i++)
	{
		const int y = m.y + m.headH + i * m.rowH, item = m.items[i];
		const bool hot = i == m.hover && m.enabled[i];
		if (hot)
			pt.Fill(m.x + 1, y, m.w - 2, m.rowH, pt.look.rail, 150);
		const Rgb c = m.enabled[i] ? MenuColour(item) : pt.look.det;
		pt.Fill(m.x + pad, y + m.rowH / 2 - s, 2 * s, 2 * s, c, m.enabled[i] ? 255 : 120);
		const char* label = MenuLabel(item);
		pt.Text(m.x + pad * 2 + 2 * s + racehud::TextW(label, s) / 2, y + m.rowH / 2, label, s, m.enabled[i] ? (hot ? pt.look.text : c) : pt.look.det,
			m.enabled[i] ? 255 : 150);
		if (m.note[i][0])
		{
			const int sn = s > 1 ? s - 1 : 1;
			pt.Text(m.x + m.w - pad - racehud::TextW(m.note[i], sn) / 2, y + m.rowH / 2, m.note[i], sn, pt.look.det, 220);
		}
	}
}
} // namespace h9fx
