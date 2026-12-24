// H9: the marker of the katana's directional fight. DrawMark is my own at the crosshair, and an enemy's guard on him: an arrowhead that
// points inward is a cut that comes from there, a bar is a guard there. DrawIncoming is an enemy's cut, around the middle of my screen.
// Pure: h9_cmdui.h's painter, no engine (tests/render_blademarker.cpp draws them to a picture).
#pragma once

#include "h9_blade.h"
#include "h9_cmdui.h"

namespace h9blade
{
struct Mark
{
	int dir;      // as the one who looks at the screen sees it
	bool guard;
	float charge; // 0..1
	float alpha;  // of the direction, 0..1
	float rest;   // of the four dots that say "a katana is here", 0..1
};

inline void DrawMark(cmdui::Ui& ui, float cx, float cy, float r, const Mark& m)
{
	using cmdui::Pt;
	using cmdui::Rgb;
	static const float way[DIR_COUNT][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
	const Rgb dark = {8, 8, 10}, dot = {225, 225, 230}, blue = {90, 190, 255}, amber = {255, 190, 60}, red = {255, 60, 40};
	const float c = m.charge < 0 ? 0 : (m.charge > 1 ? 1 : m.charge);
	for (int d = DIR_LEFT; d < DIR_COUNT; d++)
	{
		const float wx = way[d][0], wy = way[d][1], sx = -wy, sy = wx; // outward, and along the side
		auto at = [&](float out, float along) { return Pt{cx + wx * out + sx * along, cy + wy * out + sy * along}; };
		if (d != m.dir || m.alpha <= 0.0f)
		{
			const float q = r * 0.07f < 1.5f ? 1.5f : r * 0.07f;
			const Pt p[4] = {at(r + q, 0), at(r, q), at(r - q, 0), at(r, -q)};
			ui.Poly(p, 4, dot, (int)(150 * m.rest));
			continue;
		}
		const int a = (int)(255 * m.alpha);
		if (m.guard)
		{
			const float w = r * 0.62f, t = r * 0.13f, o = 1.5f;
			const Pt back[4] = {at(r - t - o, -w - o), at(r + t + o, -w * 0.8f - o), at(r + t + o, w * 0.8f + o), at(r - t - o, w + o)};
			const Pt bar[4] = {at(r - t, -w), at(r + t, -w * 0.8f), at(r + t, w * 0.8f), at(r - t, w)};
			ui.Poly(back, 4, dark, a * 6 / 10);
			ui.Poly(bar, 4, blue, a);
			continue;
		}
		const float k = 0.34f + 0.16f * c, o = 1.8f;
		const Rgb col = cmdui::Mix(amber, red, c);
		const Pt back[3] = {at(r - r * k - o * 2, 0), at(r + r * k + o, r * k + o * 2), at(r + r * k + o, -r * k - o * 2)};
		const Pt tip[3] = {at(r - r * k, 0), at(r + r * k, r * k), at(r + r * k, -r * k)};
		ui.Poly(back, 3, dark, a * 6 / 10);
		ui.Poly(tip, 3, col, a);
	}
}

// An enemy's blow at me: a purple arrow r from the middle, on the side to guard and pointing there. covered: my guard is on that side, and
// the arrow is green. near: 0..1, how soon it comes; the arrow grows and gets brighter with it.
inline void DrawIncoming(cmdui::Ui& ui, float cx, float cy, float r, int dir, float alpha, float near, bool covered)
{
	using cmdui::Pt;
	using cmdui::Rgb;
	static const float way[DIR_COUNT][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
	if (!IsDir(dir) || alpha <= 0.0f)
		return;
	const float wx = way[dir][0], wy = way[dir][1], sx = -wy, sy = wx, k = r * (0.34f + 0.08f * near); // outward, and along the side
	auto at = [&](float out, float along) { return Pt{cx + wx * (r + out) + sx * along, cy + wy * (r + out) + sy * along}; };
	const Rgb dark = cmdui::BG, col = covered ? cmdui::GOOD : cmdui::Mix(cmdui::PURPLE, cmdui::WHITE, 0.25f * near), deep = covered ? cmdui::GOOD : cmdui::PURPLE_DEEP;
	// a chevron: its two arms meet in the point; w how thick, o how much wider all round
	auto chevron = [&](float from, float size, float w, float o, Rgb c, int a) {
		for (int s = -1; s <= 1; s += 2)
		{
			const Pt p[4] = {at(from + size * 0.62f + o, 0), at(from + size * 0.62f - w - o, 0), at(from - w - o, s * (size + o)), at(from + o, s * (size + o))};
			const Pt q[4] = {p[3], p[2], p[1], p[0]};
			ui.Poly(s < 0 ? p : q, 4, c, a);
		}
	};
	const float w = k * 0.42f;
	const int a = (int)(255 * alpha);
	chevron(0, k, w, ui.S(9), deep, a * 45 / 255); // its glow
	chevron(0, k, w, ui.S(5), deep, a * 70 / 255);
	chevron(0, k, w, fmaxf(1.5f, ui.S(3)), dark, a * 230 / 255);
	chevron(0, k, w, 0, col, a);
	chevron(-k * 0.62f, k * 0.72f, w * 0.7f, fmaxf(1.0f, ui.S(2)), dark, a * 170 / 255); // the smaller one behind it
	chevron(-k * 0.62f, k * 0.72f, w * 0.7f, 0, deep, a * 200 / 255);
}
} // namespace h9blade
