// ---- H9 Strategy radar in the UI v2 look: its octagon frame -------------------------------------------------------------------------------
// The radar (h9_strategy_draw.h's Painter::Radar) draws the map, the zones, the side's things and the player in its disc; in the UI v2 look
// it stands in an octagon of the command slab (the approved mockup 01): a clean dark ground in the corners between the disc and the
// octagon, an anti-aliased rim over the disc's stepped edge, the octagon's frame with an orange tick on each flat, north as a chip on the
// rim that turns with the view, and the range on the bottom flat. Nothing is grey or smudged around it: the ground is the slab's own colour
// at the slab's alpha, and the halo is the panels' faint purple. Pure: no engine in it.
#pragma once

#include "h9_cmdui_kit.h"
#include "h9_strategy_calc.h"

namespace h9st
{
namespace v2
{
// the disc's radius inside the octagon whose apothem is the box's radius
inline int InnerRadius(cmdui::Ui& ui, const RadarBox& b)
{
	const int r = b.radius - ui.Si(12);
	return r < 20 ? b.radius : r;
}

inline int Octagon(cmdui::Pt* p, float cx, float cy, float R)
{
	const float h = R * 0.41421356f; // half a side of a regular octagon of apothem R
	p[0] = {cx - h, cy - R}, p[1] = {cx + h, cy - R}, p[2] = {cx + R, cy - h}, p[3] = {cx + R, cy + h};
	p[4] = {cx + h, cy + R}, p[5] = {cx - h, cy + R}, p[6] = {cx - R, cy + h}, p[7] = {cx - R, cy - h};
	return 8;
}

// Before the radar draws: the octagon's ground.
inline void Back(cmdui::Ui& ui, const RadarBox& b)
{
	cmdui::Pt p[8];
	const float R = b.radius - 1.0f;
	Octagon(p, (float)b.cx, (float)b.cy, R);
	ui.Glow(p, 8, cmdui::PURPLE_DEEP, ui.Ground(60), ui.S(10));
	ui.Poly(p, 8, cmdui::BG, ui.Ground(cmdui::PANEL_A));
}

// After it: the rim, the frame and the range (units, 0 none), which stand still, so the game keeps them between frames; then North.
inline void FrontStill(cmdui::Ui& ui, const RadarBox& b, int innerR, int range)
{
	using namespace cmdui;
	Kit k(ui);
	const float cx = (float)b.cx, cy = (float)b.cy, R = b.radius - 1.0f;
	// the disc's rim, anti-aliased, over the stepped edge of its spans
	ui.Arc(cx, cy, innerR + 0.5f, 0, 360, fmaxf(2.0f, ui.S(2)), EDGE, 255);
	ui.Arc(cx, cy, innerR + ui.S(2.5f), 0, 360, 1.0f, BG, 200);
	// the octagon's frame and its ticks
	Pt p[8];
	Octagon(p, cx, cy, R);
	ui.Outline(p, 8, fmaxf(1.5f, ui.Hair() + 0.5f), EDGE, 255);
	const float t = fmaxf(2.0f, ui.S(3)), L = ui.S(16);
	ui.Rect(cx - L / 2, cy - R - t / 2, L, t, ORANGE, 255);
	if (range <= 0)
		ui.Rect(cx - L / 2, cy + R - t / 2, L, t, ORANGE, 255);
	ui.Rect(cx - R - t / 2, cy - L / 2, t, L, ORANGE, 255);
	ui.Rect(cx + R - t / 2, cy - L / 2, t, L, ORANGE, 255);
	// the range on the bottom flat
	if (range > 0)
	{
		char s[16];
		snprintf(s, sizeof(s), "%d", range);
		const float w = ui.TextW(s, F_MONO, 14) + ui.S(16), h = ui.S(18);
		k.Slab(cx - w / 2, cy + R - h / 2, w, h, 4, BG, 245, &EDGE, 255);
		ui.Text(cx, cy + R, s, F_MONO, 14, MUTED, 255, AL_CENTRE, 0, true, false);
	}
}
// north: a chip on the rim, turning with the view. northDeg: its angle on the screen (h9st::NorthAngle)
inline void North(cmdui::Ui& ui, const RadarBox& b, int innerR, float northDeg)
{
	using namespace cmdui;
	const float na = northDeg * 3.14159265f / 180.0f;
	const float nx = b.cx + sinf(na) * innerR, ny = b.cy - cosf(na) * innerR;
	ui.Circle(nx, ny, ui.S(11), BG, 245);
	ui.Arc(nx, ny, ui.S(11), 0, 360, ui.Hair(), EDGE, 255);
	ui.Text(nx, ny, "N", F_DISPLAY, 12, ORANGE, 255, AL_CENTRE, 0, true, false);
}
inline void Front(cmdui::Ui& ui, const RadarBox& b, int innerR, float northDeg, int range)
{
	FrontStill(ui, b, innerR, range);
	North(ui, b, innerR, northDeg);
}
} // namespace v2
} // namespace h9st
